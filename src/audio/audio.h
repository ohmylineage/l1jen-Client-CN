// SDL3 上的音频：一个设备与几个绑在它上面的 `SDL_AudioStream`（SDL 负责混音）。 - **音乐：** `sound/music<n>.mp3`，用 `dr_mp3` 在 SDL 的音频线程里一点点解码（
// 流的回调要缺的那部分），可在重复之间有间隔（`music.def` 的 `INTERVAL`）。从帧里喂会在循环停下时切声音，比如切换应用时（macOS 上停 1 秒以上）。 - **效果：** `sound/<id>.wav
// `，第一次用时才加载的缓存；在固定一组流里放（都占着就切最旧的）。 - **环境：** 一个循环声音（`MAIN_SOUND`）在自己的流里，也从它的回调。 - 文件（WAV 与 MP3）在加载线程里打开：帧里从磁盘读会卡（每
// 个声音的第一下、换区）。还没就绪的效果如果 `MS_EFECTO_TARDIO` 内到了就放，否则丢掉（已经不对应动作）。没有音频设备时一切都无声继续。
#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "core/tipos.h"

struct SDL_AudioStream;

namespace lin {

class Audio {
public:
    Audio();
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    // `carpeta_juego` 以 "/" 结尾；文件在 `<目录>sound/`。
    bool abrir(const std::string& carpeta_juego, const std::vector<std::string>& extras = {});
    void cerrar();
    // 音频设备是否已打开。
    bool abierto() const { return dispositivo_ != 0; }

    // 音量 0 到 100。
    void volumenes(int musica, int efectos);

    // 要放的曲子（−1 = 静音）。已经是它在放就什么都不做。`intervalo_s`：重复之间的停顿。
    void musica(i32 n, u32 intervalo_s, u64 ahora_ms);
    // 当前在放的曲子编号（-1 为静音）。
    i32 musica_actual() const { return musica_n_; }
    // 同上，但正在放的曲子先淡出（原版 0x479ed0 + 定时器 0x479dd0：每 50 ms 音量 −8/127，约 0.8 秒），然后新的从满音量开始。重复调用没关系。
    void musica_fundido(i32 n, u32 intervalo_s, u64 ahora_ms);
    // 一个效果，`ganancia` 0 到 1（在效果音量之上）。`solapar`：同一个声音还在放也能开始；`unico`：只在完全没在放时才开始。
    void efecto(u32 id, float ganancia, u64 ahora_ms, bool solapar = false, bool unico = false);
    // 循环的环境声（−1 = 没有）。
    void ambiente(i32 id);

    // 每帧一次：重复间隔之后让音乐重新开始。
    void actualizar(u64 ahora_ms);

    u32 efectos_tocados() const { return efectos_tocados_; }  // 请求过的次数（响不响都算）：给测试和性能统计用
    u32 wavs_cargados() const { return wavs_cargados_; }  // 加载器已经送来的数量（性能统计）

private:
    struct Wav;
    // WAV 已加载就给；否则向加载线程请求并返回 `nullptr`。
    const Wav* wav(u32 id);
    void abrir_mp3(u64 ahora_ms);
    void cerrar_mp3();
    void tocar(u32 id, const Wav* w, float ganancia, u64 ahora_ms, bool solapar = false, bool unico = false);
    void poner_ambiente(const Wav* w);
    void bucle_cargador();
    void recoger_cargados(u64 ahora_ms);
    // 流的回调（音频线程，流已锁）。
    static void alimentar_musica(void* yo, SDL_AudioStream* s, int falta, int total);
    static void alimentar_ambiente(void* yo, SDL_AudioStream* s, int falta, int total);

    std::string carpeta_;
    std::vector<std::string> carpetas_;  // `<游戏目录>/sound/` 加上 `juego_extra=` 给的目录，按查找顺序
    std::string ruta_sonido(const std::string& nombre) const;
    u32 dispositivo_ = 0;
    SDL_AudioStream* stream_musica_ = nullptr;
    SDL_AudioStream* stream_ambiente_ = nullptr;
    static constexpr int N_EFECTOS = 16;
    SDL_AudioStream* streams_[N_EFECTOS] = {};
    u64 inicio_stream_[N_EFECTOS] = {};
    u32 id_stream_[N_EFECTOS] = {};
    std::vector<Wav*> wavs_;  // 按 id：未加载为空指针，不存在时给空 Wav（只在主线程改）
    std::vector<u8> wav_pedido_;  // 按 id：是否已经向加载器请求过

    // 加载线程：请求与结果，带 `mu_`。请求的 MP3 是曲号（−1 无）。
    std::thread cargador_;
    std::mutex mu_;
    std::condition_variable cv_;
    bool salir_ = false;
    std::vector<u32> pedidos_wav_;
    std::vector<std::pair<u32, Wav*>> wavs_listos_;
    i32 pedido_mp3_ = -1;
    i32 mp3_listo_n_ = -1;
    void* mp3_listo_ = nullptr;  // 打开着的 drmp3（不存在则为空），对应 mp3_listo_n_
    bool hay_mp3_listo_ = false;
    bool mp3_cargando_ = false;  // 只有主线程用

    // 已请求但 WAV 还没到的效果。
    struct EfectoPendiente {
        u32 id;
        float ganancia;
        u64 pedido_ms;
    };
    static constexpr int N_PENDIENTES = 8;
    EfectoPendiente pendientes_[N_PENDIENTES] = {};
    int n_pendientes_ = 0;
    i32 ambiente_pendiente_ = -1;  // 请求了环境音但 WAV 还没到

    void* mp3_ = nullptr;  // drmp3 句柄；换它时要锁住 stream_musica_
    std::atomic<bool> mp3_termino_{false};  // 回调置位，主线程据此关闭解码器
    i32 musica_n_ = -1;
    static constexpr i32 SIN_FUNDIDO = -2;
    i32 fundido_n_ = SIN_FUNDIDO;  // 淡出结束后要切到的曲子
    u32 fundido_intervalo_ = 0;
    u64 fundido_ini_ = 0;
    u32 intervalo_s_ = 0;
    u64 reanudar_ms_ = 0;  // 放完了：到这个时刻重新开始（0 = 正在放）
    float pcm_[4096 * 2];

    i32 ambiente_id_ = -1;
    const Wav* ambiente_wav_ = nullptr;  // 循环用的那个 WAV；换它时要锁住 stream_ambiente_
    float vol_musica_ = 0.6f, vol_efectos_ = 0.8f;
    u32 efectos_tocados_ = 0;
    u32 wavs_cargados_ = 0;
};

}  // lin 命名空间结束
