// 交付项 10：按区域的音乐、环境声与动画的声音。 - **音乐：** 游戏外是登录的（`music.def` 的 "Login"）；里面是角色所在区域的（每半秒重算），死了时是 "Death"。 - **环境：** 区域的 `
// MAIN_SOUND` 循环，以及每个 `ONE_SOUND` 组里每多少秒随机来一个（组间隔的一半到一倍半之间）。昼或夜按游戏时间（`S_GameTime`；夜是 6:00–17:59 之外，同 `L1GameTime`）。
//  - **动画：** 精灵表里带声音的帧（"[n" 或 "<n"）开始画时就响；离角色越远越轻（20 格就没了）。
#include <cstdlib>
#include "app/app.h"

namespace lin {

namespace {

constexpr i32 SONIDO_AGUA = 330;  // 水下环境音（原版客户端里的 0x14a）

constexpr u64 MS_ZONA = 500;
constexpr double CELDAS_SILENCIO = 20;
// 本版（2005）的隐藏之谷是地图 69 的副本，`music.def` 与 `envsound.def` 指的是那个。
MapId mapa_de_sonido(MapId m) { return m == 2005 ? 69 : m; }

// 随机排一个下次播放的时间。
u64 al_azar(u64 intervalo_ms) { return intervalo_ms / 2 + static_cast<u64>(std::rand()) % (intervalo_ms + 1); }

}  // 匿名命名空间结束

// 加载全部音效与音乐。
void cargar_sonidos(App& a) {
    a.rec.texto("music.def", a.texto_music_def);
    a.rec.texto("envsound.def", a.texto_envsound_def);
    a.sonidos.cargar({reinterpret_cast<const char*>(a.texto_music_def.data()), a.texto_music_def.size()},
                     {reinterpret_cast<const char*>(a.texto_envsound_def.data()), a.texto_envsound_def.size()});
    if (a.sonidos.musica.empty()) LIN_LOG("Aviso: no se encontró music.def (música por zona)");
    if (!a.audio.abrir(a.cfg.carpeta_juego, a.cfg.carpetas_extra)) LIN_LOG("Aviso: sin audio");
    aplicar_volumenes(a);
}

// 按设置调整各路音量。
void aplicar_volumenes(App& a) {
    if (a.mudo) a.audio.volumenes(0, 0);
    else a.audio.volumenes(a.cfg.volumen_musica, a.cfg.volumen_efectos);
}

namespace {
constexpr u64 MS_COMBATE = 15000;  // 0x3a98：最后一次战斗后战斗音乐还会播这么久

// 置位 = 关闭（0x7030f0）
bool combate_activado(const App& a) { return !(a.cfg.opciones_orig & (1 << OPC_COMBATMUSIC)); }
// 战斗音乐是否应该响。
bool suena_pista_combate(const App& a) {
    const i32 n = a.audio.musica_actual();
    return n >= 0 && (n == a.sonidos.musica_caza || n == a.sonidos.musica_pk);
}
}  // 匿名命名空间结束

// 0x4c53a0：每次战斗事件（玩家攻击或施法到 `objetivo`，或有人攻击玩家）刷新战斗钟。对角色响 PK 曲（"PlayrtKilling"），否则狩猎曲；已经在放就不重启。
void combate_musica(App& a, Slot objetivo, u64 ahora) {
    a.t_combate = ahora;
    if (!combate_activado(a) || a.pantalla != Pantalla::JUEGO || suena_pista_combate(a)) return;
    const bool pj = objetivo != SIN_SLOT && tipo_objeto(a, objetivo) == TIPO_PERSONAJE;
    const i32 pista = pj ? a.sonidos.musica_pk : a.sonidos.musica_caza;
    if (pista < 0) return;
    a.pista_combate = pista;
    a.audio.musica(pista, 0, ahora);
}

// 每帧推进音乐与音效状态。
void actualizar_sonido(App& a, u64 ahora) {
    if (a.pantalla == Pantalla::LOGIN || a.pantalla == Pantalla::PERSONAJES || a.pantalla == Pantalla::CREAR) {
        a.audio.musica(a.sonidos.musica_login, 0, ahora);
        a.audio.ambiente(-1);
        a.ambiente = nullptr;
        a.ambiente_agua = false;  // 否则回到水下时听不出变化，也就不会响
    } else if (a.pantalla == Pantalla::JUEGO && ahora >= a.t_zona_sonido + MS_ZONA) {
        a.t_zona_sonido = ahora;
        const TablaObjetos& o = a.mundo.objetos;
        Slot yo = o.buscar(a.mundo.jugador.id);
        if (yo != SIN_SLOT) {
            const MapId mapa = mapa_de_sonido(a.mundo.mapa);
            const i32 x = o.col<O_X>()[yo], y = o.col<O_Y>()[yo];
            if (o.col<O_ESTADO>()[yo] == ESTADO_MUERTO && a.sonidos.musica_muerte >= 0) {
                a.audio.musica(a.sonidos.musica_muerte, 0, ahora);
            } else if (a.t_combate && ahora < a.t_combate + MS_COMBATE && combate_activado(a) && suena_pista_combate(a)) {
                // 打着：战斗曲一直到最后一个事件后 15 秒（或选项关掉）。
            } else if (const ZonaMusica* z = a.sonidos.musica_en(mapa, x, y)) {
                // 回区域的音乐：战斗曲先淡出（0x479ed0）。
                if (suena_pista_combate(a)) a.audio.musica_fundido(z->musica, z->intervalo_s, ahora);
                else a.audio.musica(z->musica, z->intervalo_s, ahora);
            } else if (suena_pista_combate(a)) {
                a.audio.musica_fundido(-1, 0, ahora);
            } else {
                a.audio.musica(-1, 0, ahora);
            }
            // 水下响循环的水声（声音 330，来自 `sub_4891e0`），代区域的环境。
            const u32 hora = static_cast<u32>(hora_de_juego(a)) % 86400 / 3600;
            const bool agua = a.mundo.submarino;
            const AmbienteZona* amb = agua ? nullptr : a.sonidos.ambiente_en(mapa, x, y, hora < 6 || hora >= 18);
            if (amb != a.ambiente || agua != a.ambiente_agua) {
                a.ambiente = amb;
                a.ambiente_agua = agua;
                a.audio.ambiente(agua ? SONIDO_AGUA : amb ? amb->principal : -1);
                for (u32 i = 0; amb && i < amb->n_grupos && i < 8; ++i) {
                    const GrupoSonido& g = a.sonidos.grupos[a.sonidos.grupos_ambiente[amb->primer_grupo + i]];
                    a.proximo_ambiente[i] = ahora + al_azar(g.intervalo_s * 1000ull);
                }
            }
        }
    }
    // 零散的环境声。
    if (a.pantalla == Pantalla::JUEGO && a.ambiente) {
        for (u32 i = 0; i < a.ambiente->n_grupos && i < 8; ++i) {
            if (ahora < a.proximo_ambiente[i]) continue;
            const GrupoSonido& g = a.sonidos.grupos[a.sonidos.grupos_ambiente[a.ambiente->primer_grupo + i]];
            if (g.cantidad) a.audio.efecto(a.sonidos.ids_grupos[g.primero + static_cast<u32>(std::rand()) % g.cantidad], 0.6f, ahora);
            a.proximo_ambiente[i] = ahora + al_azar(std::max<u64>(g.intervalo_s, 5) * 1000ull);
        }
    }
    a.audio.actualizar(ahora);
}

// 播放动作帧带的音效。
void sonido_de_frame(App& a, u32& ultimo, const FrameAccion& f, double x, double y, u64 ahora, bool sonar_primero, u8 dir) {
    const u32 indice = static_cast<u32>(&f - &a.sprites.frame(0)) + 1;
    if (indice == ultimo) return;
    const bool primero = ultimo == 0 && !sonar_primero;
    ultimo = indice;
    if (primero) return;
    // 后缀 "]N"（鼹鼠前进时翻土）：图 N 在对象的格出生。效果本身（`sonar_primero`）不串别的。
    if (f.efecto && !sonar_primero) {
        EfectoVisual ef;
        ef.gfx = f.efecto;
        ef.dir = dir;
        ef.x0 = ef.x1 = x;
        ef.y0 = ef.y1 = y;
        ef.inicio = ahora;
        agregar_efecto(a.mundo, ef);
    }
    if (f.n_sonidos == 0) return;
    // 每帧最多 3 个 id：每次显示那帧随机选一个。
    const u32 k = f.n_sonidos > 1 ? static_cast<u32>(std::rand()) % f.n_sonidos : 0;
    const i32 id = k == 0 ? f.sonido : f.sonido_mas[k - 1];
    if (id < 0) return;
    const u8 modo = f.modo_sonido[k];
    double d = 0;
    const TablaObjetos& o = a.mundo.objetos;
    if (Slot yo = o.buscar(a.mundo.jugador.id); yo != SIN_SLOT)
        d = std::max(std::abs(x - o.col<O_X>()[yo]), std::abs(y - o.col<O_Y>()[yo]));
    const float ganancia = static_cast<float>(1.0 - d / CELDAS_SILENCIO);
    a.audio.efecto(static_cast<u32>(id), ganancia, ahora, modo == SONIDO_SOLAPA, modo == SONIDO_UNICO);
}

}  // lin 命名空间结束
