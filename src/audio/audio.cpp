#include "audio/audio.h"
#include "plataforma/archivo_mapeado.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO_DEFAULT_ALLOCATOR_WARNING
#include "dr_mp3.h"
#include "plataforma/archivo_mapeado.h"

namespace lin {

namespace {

constexpr SDL_AudioSpec SALIDA = {SDL_AUDIO_F32, 2, 44100};
constexpr u64 MS_MISMO_EFECTO = 60;  // 同一音效在这个时间内不重复播（群体打击时用）
constexpr u64 MS_EFECTO_TARDIO = 250;  // 音效超过这个时间还没加载好就不再播
constexpr u32 MAX_ID_WAV = 20000;

// 把 drmp3 句柄还原成解码器指针。
drmp3* mp3(void* p) { return static_cast<drmp3*>(p); }

// 关闭并释放 drmp3 解码器。
void liberar_mp3(void* p) {
    if (!p) return;
    drmp3_uninit(mp3(p));
    delete mp3(p);
}

}  // 匿名命名空间结束

struct Audio::Wav {
    SDL_AudioSpec spec{};
    u8* datos = nullptr;  // `SDL_LoadWAV` 给的数据
    u32 bytes = 0;
};

Audio::Audio() = default;
// 析构：关掉设备、释放解码器和缓冲区。
Audio::~Audio() { cerrar(); }

// 把音效名拼成完整路径（先游戏目录，再 `juego_extra=` 给的目录）。
std::string Audio::ruta_sonido(const std::string& nombre) const {
    std::error_code ec;
    for (const std::string& c : carpetas_) {
        const std::string r = ruta_real(c + nombre);
        if (std::filesystem::exists(r, ec)) return r;
    }
    return ruta_real(carpeta_ + nombre);
}

// 打开音频设备，按搜索顺序记住声音目录，并起加载线程。
bool Audio::abrir(const std::string& carpeta_juego, const std::vector<std::string>& extras) {
    carpeta_ = carpeta_juego + "sound/";
    carpetas_ = {carpeta_};
    for (const std::string& e : extras)
        if (!e.empty()) carpetas_.push_back(e + (e.back() == '/' ? "sound/" : "/sound/"));
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "audio: %s\n", SDL_GetError());
        return false;
    }
    dispositivo_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &SALIDA);
    if (!dispositivo_) {
        std::fprintf(stderr, "audio: sin dispositivo (%s)\n", SDL_GetError());
        return false;
    }
    stream_musica_ = SDL_CreateAudioStream(&SALIDA, &SALIDA);
    stream_ambiente_ = SDL_CreateAudioStream(&SALIDA, &SALIDA);
    SDL_SetAudioStreamGetCallback(stream_musica_, alimentar_musica, this);
    SDL_SetAudioStreamGetCallback(stream_ambiente_, alimentar_ambiente, this);
    SDL_BindAudioStream(dispositivo_, stream_musica_);
    SDL_BindAudioStream(dispositivo_, stream_ambiente_);
    for (SDL_AudioStream*& s : streams_) {
        s = SDL_CreateAudioStream(&SALIDA, &SALIDA);
        SDL_BindAudioStream(dispositivo_, s);
    }
    volumenes(static_cast<int>(vol_musica_ * 100), static_cast<int>(vol_efectos_ * 100));
    SDL_ResumeAudioDevice(dispositivo_);
    pedidos_wav_.reserve(64);
    wavs_listos_.reserve(64);
    salir_ = false;
    cargador_ = std::thread(&Audio::bucle_cargador, this);
    return true;
}

// 关闭设备、停线程、清掉所有缓存的声音。
void Audio::cerrar() {
    if (cargador_.joinable()) {
        {
            std::lock_guard<std::mutex> lk(mu_);
            salir_ = true;
        }
        cv_.notify_one();
        cargador_.join();
    }
    // 加载线程留下的没被收的。
    for (auto& [id, w] : wavs_listos_) {
        SDL_free(w->datos);
        delete w;
    }
    wavs_listos_.clear();
    pedidos_wav_.clear();
    if (hay_mp3_listo_) liberar_mp3(mp3_listo_);
    mp3_listo_ = nullptr;
    hay_mp3_listo_ = false;
    mp3_cargando_ = false;
    n_pendientes_ = 0;
    ambiente_pendiente_ = -1;

    if (dispositivo_) SDL_CloseAudioDevice(dispositivo_);  // 先关设备：回调就不会再跑了
    cerrar_mp3();
    if (dispositivo_) {
        for (SDL_AudioStream*& s : streams_) {
            SDL_DestroyAudioStream(s);
            s = nullptr;
        }
        SDL_DestroyAudioStream(stream_musica_);
        SDL_DestroyAudioStream(stream_ambiente_);
        stream_musica_ = stream_ambiente_ = nullptr;
        dispositivo_ = 0;
    }
    for (Wav*& w : wavs_) {
        if (w) SDL_free(w->datos);
        delete w;
        w = nullptr;
    }
    wav_pedido_.clear();
}

// 设置音乐与效果音量（0..100），立即生效。
void Audio::volumenes(int musica, int efectos) {
    vol_musica_ = std::clamp(musica, 0, 100) / 100.0f;
    vol_efectos_ = std::clamp(efectos, 0, 100) / 100.0f;
    if (!dispositivo_) return;
    SDL_SetAudioStreamGain(stream_musica_, vol_musica_);
    SDL_SetAudioStreamGain(stream_ambiente_, vol_efectos_ * 0.7f);
}

// 加载线程：打开请求的 WAV 与 MP3，把结果留给 `recoger_cargados`。
void Audio::bucle_cargador() {
    std::vector<u32> lote;
    for (;;) {
        i32 tema = -1;
        {
            std::unique_lock<std::mutex> lk(mu_);
            cv_.wait(lk, [&] { return salir_ || !pedidos_wav_.empty() || pedido_mp3_ >= 0; });
            if (salir_) return;
            lote.swap(pedidos_wav_);
            tema = pedido_mp3_;
            pedido_mp3_ = -1;
        }
        if (tema >= 0) {
            char nombre[32];
            std::snprintf(nombre, sizeof nombre, "music%d.mp3", tema);
            auto* m = new drmp3;
            // 有些文件名首字母大写（`Music1012.mp3`）：macOS 文件系统不分大小写。Linux 上 `ruta_real` 不分大小写找。
            if (!drmp3_init_file(m, ruta_sonido(nombre).c_str(), nullptr)) {
                delete m;
                m = nullptr;
            }
            std::lock_guard<std::mutex> lk(mu_);
            if (hay_mp3_listo_) liberar_mp3(mp3_listo_);  // 上一个还没收走的曲子：已经不要了
            mp3_listo_ = m;
            mp3_listo_n_ = tema;
            hay_mp3_listo_ = true;
        }
        for (u32 id : lote) {
            Wav* w = new Wav;
            char ruta[64];
            std::snprintf(ruta, sizeof ruta, "%u.wav", id);
            if (!SDL_LoadWAV(ruta_sonido(ruta).c_str(), &w->spec, &w->datos, &w->bytes)) w->bytes = 0;
            std::lock_guard<std::mutex> lk(mu_);
            wavs_listos_.emplace_back(id, w);
        }
        lote.clear();
    }
}

// 按 id 取音效；没有就记下并交给加载线程，先把空 Wav 占位。
const Audio::Wav* Audio::wav(u32 id) {
    if (id >= MAX_ID_WAV || !cargador_.joinable()) return nullptr;
    if (id < wavs_.size() && wavs_[id]) return wavs_[id]->bytes ? wavs_[id] : nullptr;
    if (id >= wav_pedido_.size()) wav_pedido_.resize(id + 1, 0);
    if (!wav_pedido_[id]) {
        wav_pedido_[id] = 1;
        {
            std::lock_guard<std::mutex> lk(mu_);
            pedidos_wav_.push_back(id);
        }
        cv_.notify_one();
    }
    return nullptr;
}

// 收下加载线程送来的声音，并处理请求超时的音效。
void Audio::recoger_cargados(u64 ahora_ms) {
    void* m = nullptr;
    i32 n = -1;
    bool hay_mp3 = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        for (auto& [id, w] : wavs_listos_) {
            if (id >= wavs_.size()) wavs_.resize(id + 1, nullptr);
            wavs_[id] = w;
            ++wavs_cargados_;
        }
        wavs_listos_.clear();
        if (hay_mp3_listo_) {
            m = mp3_listo_;
            n = mp3_listo_n_;
            hay_mp3 = true;
            mp3_listo_ = nullptr;
            hay_mp3_listo_ = false;
        }
    }
    // 等 WAV 的效果：及时到的就放；太旧丢掉。
    int k = 0;
    for (int i = 0; i < n_pendientes_; ++i) {
        const EfectoPendiente& p = pendientes_[i];
        if (ahora_ms - p.pedido_ms > MS_EFECTO_TARDIO) continue;
        const bool llego = p.id < wavs_.size() && wavs_[p.id];
        if (!llego) {
            pendientes_[k++] = p;
        } else if (const Wav* w = wavs_[p.id]; w->bytes) {
            tocar(p.id, w, p.ganancia, p.pedido_ms);
        }
    }
    n_pendientes_ = k;
    if (ambiente_pendiente_ >= 0 && ambiente_pendiente_ == ambiente_id_) {
        const u32 id = static_cast<u32>(ambiente_pendiente_);
        if (id < wavs_.size() && wavs_[id]) {
            poner_ambiente(wavs_[id]->bytes ? wavs_[id] : nullptr);
            ambiente_pendiente_ = -1;
        }
    }
    if (hay_mp3) {
        if (n != musica_n_ || !mp3_cargando_) {
            liberar_mp3(m);  // 另一个曲子已经请求过：这个用不上
        } else {
            mp3_cargando_ = false;
            if (!m) {
                reanudar_ms_ = ahora_ms + 60000;  // 曲子不存在：不要每帧重试
            } else {
                const SDL_AudioSpec spec = {SDL_AUDIO_F32, static_cast<int>(mp3(m)->channels), static_cast<int>(mp3(m)->sampleRate)};
                SDL_LockAudioStream(stream_musica_);
                SDL_SetAudioStreamFormat(stream_musica_, &spec, nullptr);
                mp3_termino_ = false;
                mp3_ = m;
                SDL_UnlockAudioStream(stream_musica_);            }
        }
    }
}

// 在一个空闲（或最旧）的流上播放音效，带增益与重复策略。
void Audio::tocar(u32 id, const Wav* w, float ganancia, u64 ahora_ms, bool solapar, bool unico) {
    int libre = -1, viejo = 0;
    for (int i = 0; i < N_EFECTOS; ++i) {
        const bool ocupado = SDL_GetAudioStreamQueued(streams_[i]) > 0;
        if (ocupado && id_stream_[i] == id && (unico || (!solapar && ahora_ms - inicio_stream_[i] < MS_MISMO_EFECTO))) return;
        if (!ocupado && libre < 0) libre = i;
        if (inicio_stream_[i] < inicio_stream_[viejo]) viejo = i;
    }
    const int i = libre >= 0 ? libre : viejo;
    SDL_ClearAudioStream(streams_[i]);
    SDL_SetAudioStreamFormat(streams_[i], &w->spec, nullptr);
    SDL_SetAudioStreamGain(streams_[i], std::min(1.0f, ganancia) * vol_efectos_);
    SDL_PutAudioStreamData(streams_[i], w->datos, static_cast<int>(w->bytes));
    inicio_stream_[i] = ahora_ms;
    id_stream_[i] = id;
}

// 播放效果音：过滤同一时刻的重复请求，再交给 `tocar`。
void Audio::efecto(u32 id, float ganancia, u64 ahora_ms, bool solapar, bool unico) {
    if (!dispositivo_ || ganancia <= 0.01f || vol_efectos_ <= 0) {
        ++efectos_tocados_;  // 照样计数：测试是静音跑的
        return;
    }
    ++efectos_tocados_;
    if (const Wav* w = wav(id)) {
        tocar(id, w, ganancia, ahora_ms, solapar, unico);
        return;
    }
    // 还在加载（或不存在：加载线程会说）。到了就放，及时的话。
    if (id >= MAX_ID_WAV || (id < wavs_.size() && wavs_[id])) return;  // 已经知道它不存在，不必再查
    for (int i = 0; i < n_pendientes_; ++i)
        if (pendientes_[i].id == id) return;  // 同一批打击只要一个
    if (n_pendientes_ < N_PENDIENTES) pendientes_[n_pendientes_++] = {id, ganancia, ahora_ms};
}

// 把循环环境音挂到它自己的流上。
void Audio::poner_ambiente(const Wav* w) {
    SDL_LockAudioStream(stream_ambiente_);
    SDL_ClearAudioStream(stream_ambiente_);
    ambiente_wav_ = w;
    if (w) SDL_SetAudioStreamFormat(stream_ambiente_, &w->spec, nullptr);
    SDL_UnlockAudioStream(stream_ambiente_);
}

// 切到某个环境音（-1 关掉）；WAV 还没到时先记下。
void Audio::ambiente(i32 id) {
    if (id == ambiente_id_) return;
    ambiente_id_ = id;
    if (!dispositivo_) return;
    const Wav* w = id >= 0 ? wav(static_cast<u32>(id)) : nullptr;
    // 还在加载时静掉上一个，到了再开始（`recoger_cargados`）。
    ambiente_pendiente_ = id >= 0 && !w ? id : -1;
    poner_ambiente(w);
}

// 环境音流的回调：把循环 WAV 的数据喂给 SDL。
void Audio::alimentar_ambiente(void* yo, SDL_AudioStream* s, int, int) {
    // 剩不到一半时把循环重新入队。
    const Wav* w = static_cast<Audio*>(yo)->ambiente_wav_;
    if (w && SDL_GetAudioStreamQueued(s) < static_cast<int>(w->bytes / 2)) SDL_PutAudioStreamData(s, w->datos, static_cast<int>(w->bytes));
}

// 音乐流的回调：调用时补解码出缺的那段 MP3 数据。
void Audio::alimentar_musica(void* yo, SDL_AudioStream* s, int falta, int) {
    Audio& a = *static_cast<Audio*>(yo);
    if (!a.mp3_ || a.mp3_termino_) return;
    drmp3* m = mp3(a.mp3_);
    // SDL 要的再加四分之一秒余量。
    const int bytes_seg = static_cast<int>(m->sampleRate * m->channels * sizeof(float));
    const int meta = std::max(falta, 0) + bytes_seg / 4;
    while (SDL_GetAudioStreamQueued(s) < meta) {
        const u64 cap = sizeof a.pcm_ / sizeof a.pcm_[0] / m->channels;
        const u64 n = drmp3_read_pcm_frames_f32(m, cap, a.pcm_);
        if (n == 0) {
            a.mp3_termino_ = true;
            return;
        }
        SDL_PutAudioStreamData(s, a.pcm_, static_cast<int>(n * m->channels * sizeof(float)));
    }
}

// 关掉当前音乐解码器，回到静音。
void Audio::cerrar_mp3() {
    if (!mp3_) return;
    if (stream_musica_) SDL_LockAudioStream(stream_musica_);
    void* viejo = mp3_;
    mp3_ = nullptr;
    mp3_termino_ = false;
    if (stream_musica_) SDL_UnlockAudioStream(stream_musica_);
    liberar_mp3(viejo);
}

// 向加载线程要当前曲子；`recoger_cargados` 在它打开后接到流上。
void Audio::abrir_mp3(u64) {
    cerrar_mp3();
    reanudar_ms_ = 0;
    mp3_cargando_ = musica_n_ >= 0 && cargador_.joinable();
    if (!mp3_cargando_) return;
    {
        std::lock_guard<std::mutex> lk(mu_);
        pedido_mp3_ = musica_n_;
    }
    cv_.notify_one();
}

// 切到第 n 首曲子（-1 静音）；同一首正在放就什么都不做。
void Audio::musica(i32 n, u32 intervalo_s, u64 ahora_ms) {
    if (fundido_n_ != SIN_FUNDIDO) {  // 直接切换会取消正在进行的淡出
        fundido_n_ = SIN_FUNDIDO;
        if (stream_musica_) SDL_SetAudioStreamGain(stream_musica_, vol_musica_);
    }
    if (n == musica_n_) return;
    musica_n_ = n;
    intervalo_s_ = intervalo_s;
    if (!dispositivo_) return;
    cerrar_mp3();  // 先关掉 mp3 再清空：否则回调会把上一个曲子的数据塞进来
    SDL_ClearAudioStream(stream_musica_);
    abrir_mp3(ahora_ms);
}

// 带淡出的换曲：先降音量再切，然后恢复。
void Audio::musica_fundido(i32 n, u32 intervalo_s, u64 ahora_ms) {
    if (n == musica_n_) {  // 正在放的就是目标：取消任何淡出
        musica(n, intervalo_s, ahora_ms);
        return;
    }
    if (!dispositivo_ || musica_n_ < 0 || !mp3_) {  // 没有声音在放：直接切换
        musica(n, intervalo_s, ahora_ms);
        return;
    }
    if (fundido_n_ == n) return;
    fundido_n_ = n;
    fundido_intervalo_ = intervalo_s;
    fundido_ini_ = ahora_ms;
}

// 每帧调用：处理循环间隔、淡出进度和待播的曲子。
void Audio::actualizar(u64 ahora_ms) {
    if (!dispositivo_) return;
    if (fundido_n_ != SIN_FUNDIDO) {
        constexpr u64 MS_FUNDIDO = 800;
        const u64 dt = ahora_ms - fundido_ini_;
        if (dt >= MS_FUNDIDO) {
            const i32 n = fundido_n_;
            musica(n, fundido_intervalo_, ahora_ms);  // 恢复音量
        } else {
            SDL_SetAudioStreamGain(stream_musica_, vol_musica_ * (1.0f - static_cast<float>(dt) / MS_FUNDIDO));
        }
    }
    recoger_cargados(ahora_ms);
    // 音乐与环境由它们的回调喂；这里处理曲子结束与重新开始。
    if (mp3_ && mp3_termino_) {
        cerrar_mp3();
        reanudar_ms_ = ahora_ms + static_cast<u64>(intervalo_s_) * 1000;
    } else if (!mp3_ && !mp3_cargando_ && musica_n_ >= 0 && reanudar_ms_ && ahora_ms >= reanudar_ms_) {
        abrir_mp3(ahora_ms);
    }
}

}  // lin 命名空间结束
