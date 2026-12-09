// 世界的光、水与视野（`PLAN_LUZ_AGUA.md`，F3 到 F5b）。每帧在 `CAPA_EFECTOS` 以下的内容上选一个效果：水下：蓝染（1416.img，按行）与波；精灵或黑暗精灵在黑暗里：视野滤镜（替代光）；
// 夜晚与地牢：亮度图，带屏上角色的光。每个效果都能在配置里关（`cfg.efecto_*`）。
#include <algorithm>
#include <cmath>
#include <cstring>
#include "app/app.h"
#include "mundo/luz.h"
#include "recursos/imagen.h"

namespace lin {

namespace {

constexpr int CELDA = 2;  // 每格多少逻辑像素（原版光照只有半分辨率）
constexpr int DIA = 86400;  // 一个游戏日有多少秒（S_GameTime）

// `source.lmp`：16 个 u32 偏移、16 对 i32 (宽, 高) 与数据。半径 r 的遮罩是第 r 项（半径 14 = 312 × 156 格）。
struct Mascara {
    const u8* px;
    int w, h;
};

// 读取 .lmp 光照掩码。
bool leer_mascara(Bytes lmp, int radio, Mascara& m) {
    if (radio < 0 || radio > 15 || lmp.size() < 192) return false;
    u32 off;
    i32 w, h;
    std::memcpy(&off, lmp.data() + 4 * radio, 4);
    std::memcpy(&w, lmp.data() + 64 + 8 * radio, 4);
    std::memcpy(&h, lmp.data() + 68 + 8 * radio, 4);
    if (w <= 0 || h <= 0 || off + static_cast<size_t>(w) * h > lmp.size()) return false;
    m = {lmp.data() + off, w, h};
    return true;
}

// 遮罩是半分辨率：每格一项，不是每像素。以脚的格 (cx, cy) 为中心，与已有的取最大。
void estampar(std::vector<u8>& mascara, int bw, int bh, const Mascara& m, int cx, int cy) {
    const int izq = cx - m.w / 2, arr = cy - m.h / 2;
    const int x0 = std::max(0, izq), x1 = std::min(bw - 1, izq + m.w - 1);
    const int y0 = std::max(0, arr), y1 = std::min(bh - 1, arr + m.h - 1);
    for (int y = y0; y <= y1; ++y) {
        const int my = y - arr;
        for (int x = x0; x <= x1; ++x) {
            u8& d = mascara[static_cast<size_t>(y) * bw + x];
            d = std::max(d, m.px[static_cast<size_t>(my) * m.w + (x - izq)]);
        }
    }
}

// `1416.img` 一行有颜色像素的平均（透明的、值 0 不算）。整行透明为 0。
u32 color_de_fila(const ImagenRGBA& img, int y) {
    u32 sr = 0, sg = 0, sb = 0, n = 0;
    for (int x = 0; x < img.ancho; ++x) {
        const u32 p = img.px[static_cast<size_t>(y) * img.ancho + x];
        if (!p) continue;
        sr += p & 0xFF;
        sg += (p >> 8) & 0xFF;
        sb += (p >> 16) & 0xFF;
        ++n;
    }
    return n ? rgba(static_cast<u8>(sr / n), static_cast<u8>(sg / n), static_cast<u8>(sb / n)) : 0;
}

// 水的逐行颜色（渐变是竖的）。透明行取上一行的，最上面那些取第一个有数据的（否则会没染色）。只加载一次；图不在就是白的（不染）。
void cargar_agua_filas(App& a) {
    ImagenRGBA img;
    if (!decodificar_img(a.rec.sprite("1416.img"), img) || img.alto <= 0) {
        a.agua_filas.assign(1, BLANCO);
        return;
    }
    u32 primero = 0;
    for (int y = 0; y < img.alto && !primero; ++y) primero = color_de_fila(img, y);
    u32 anterior = primero ? primero : BLANCO;
    a.agua_filas.resize(img.alto);
    for (int y = 0; y < img.alto; ++y) {
        const u32 c = color_de_fila(img, y);
        if (c) anterior = c;
        a.agua_filas[y] = anterior;
    }
}

// 绘制水面效果（醉酒时可带扭曲）。
void aplicar_agua(App& a, u64 ahora, int w, int h, int fase_borracho) {
    if (a.cfg.efecto_agua_tinte) {
        static const u8 uno = 255;
        a.gpu.multiplicar_mundo(&uno, 1, 1, std::max(w, h) + 1, BLANCO, a.agua_filas.data(),
                                static_cast<int>(a.agua_filas.size()));
    }
    // 波每 50 ms 进一列，5 秒一轮（见 `desplazamiento_ola`）。
    const int fase_ola = a.cfg.efecto_agua_ola ? static_cast<int>((ahora / 50) % 100) : -1;
    a.gpu.reemplazar_mundo(fase_ola, 0, fase_borracho);
}

// 每格亮度：屏上各光的遮罩最大值上叠等级的 LUT。
void aplicar_oscuridad(App& a, int nivel, u32 color, int w, int h) {
    const int bw = (w + CELDA - 1) / CELDA, bh = (h + CELDA - 1) / CELDA;
    const size_t n = static_cast<size_t>(bw) * bh;
    a.luz_mascara.assign(n, 0);
    // 光在内容坐标；遮罩盖窗口网格，按世界的逻辑像素（世界缩放时，界面原点 = 原点 / 缩放）。
    const float z = a.gpu.zoom_mundo();
    const float ox = a.gpu.origen_x() / z, oy = a.gpu.origen_y() / z;

    const Bytes lmp = a.rec.sprite("source.lmp");
    int suma_radios = 0;
    for (const App::LuzEnPantalla& l : a.luces) {
        if ((suma_radios += l.radio) >= 700) break;  // 原版的上限；自己的光源排在列表最前
        Mascara mk;
        if (!leer_mascara(lmp, l.radio, mk)) continue;
        estampar(a.luz_mascara, bw, bh, mk, static_cast<int>(std::lround((l.x + ox) / CELDA)),
                 static_cast<int>(std::lround((l.y + oy) / CELDA)));
    }

    a.luz_brillo.resize(n);
    u8 brillo[256];
    for (int m = 0; m < 256; ++m) brillo[m] = static_cast<u8>(brillo_lut(nivel, m) * 255 / 31);
    for (size_t i = 0; i < n; ++i) a.luz_brillo[i] = brillo[a.luz_mascara[i]];
    a.gpu.multiplicar_mundo(a.luz_brillo.data(), bw, bh, CELDA, color);
}

}  // 匿名命名空间结束

// 每帧准备光源列表。
void preparar_luz(App& a) {
    cargar_agua_filas(a);
    a.luces.reserve(512);
    // 本窗口最大视图需要的（缩放 x1）。只有之后变大的窗口才重新申请，且只一次。
    int pw = 0, ph = 0;
    if (a.ventana) SDL_GetWindowSizeInPixels(a.ventana, &pw, &ph);
    if (pw <= 0 || ph <= 0) return;
    const int bw = (pw + CELDA - 1) / CELDA, bh = (ph + CELDA - 1) / CELDA;
    const size_t n = static_cast<size_t>(bw) * bh;
    a.luz_mascara.reserve(n);
    a.luz_brillo.reserve(n);
    a.gpu.reservar_brillo(bw, bh);
}

// 按 0x4bad30 读的游戏时钟：`S_GameTime` 的无符号 dword，>= 2^31 的值在 0x879e0800 里先加过（模 2^32），然后 `gmtime`。天体、光照等级、状态窗口指示与氛围都用这同一个
// 值。
i64 hora_de_juego(const App& a) {
    if (a.hora_forzada >= 0) return a.hora_forzada;
    const u32 crudo = static_cast<u32>(a.mundo.hora);
    return crudo >= 0x80000000u ? static_cast<u32>(crudo + 0x879e0800u) : crudo;
}

// 按昼夜与光源把光照算到画面上。
void aplicar_luz(App& a, u64 ahora) {
    const Mundo& m = a.mundo;
    // 按世界的逻辑像素，世界缩放时盖的比界面网格多。
    const float z = a.gpu.zoom_mundo();
    const int w = static_cast<int>(std::ceil(a.gpu.grid_ancho() / z)), h = static_cast<int>(std::ceil(a.gpu.grid_alto() / z));
    // 醉酒（`S_Liquor` 1）：世界逐行摇晃；与波、视野同一遍。
    const int fase_borracho = m.jugador.borracho ? static_cast<int>((ahora / 50) % 100) : -1;
    if (m.submarino) {
        aplicar_agua(a, ahora, w, h, fase_borracho);
        return;
    }

    const i64 hora = hora_de_juego(a);
    const int seg = static_cast<int>(hora % DIA);
    const bool lluvia = m.nieve > 0 || m.lluvia > 0;
    int nivel = nivel_ambiente(m.mapa, seg / 60, dia_del_anio(hora), lluvia);
    if (m.jugador.luz_hechizo) nivel = nivel_con_luz_hechizo(nivel);
    // 原版：失明没有叠图；世界按光照等级 0 画（0x4626c0）。
    if (m.jugador.ceguera && !a.cfg.ui_simple) nivel = 0;
    // 闪光效果强制最亮（持续期间昼夜更新跳过）；失明在之后画。
    else if (a.flash_luz_frame && a.frame - a.flash_luz_frame <= 1) nivel = 15;

    // 精灵与黑暗精灵：视野替代光（没有光也没有亮度图）。
    const int clase = (a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())) ? a.pjs[a.pj_sel].v[PJ_CLASE] : -1;
    const Vision vis = modo_vision(static_cast<u8>(clase < 0 ? 255 : clase), a.cfg.efecto_infravision, nivel, false,
                                   m.jugador.ceguera, a.infracon, m.jugador.habilidad[4]);
    if (vis != Vision::NINGUNA) {
        a.gpu.reemplazar_mundo(-1, vis == Vision::ELFO ? 1 : 2, fase_borracho);
        return;
    }

    if (fase_borracho >= 0) a.gpu.reemplazar_mundo(-1, 0, fase_borracho);
    u8 tr = 255, tg = 255, tb = 255;
    const bool tinte = tinte_mapa(m.mapa, tr, tg, tb);
    const u32 color = tinte ? rgba(tr, tg, tb) : BLANCO;
    if (!(a.cfg.efecto_luz && nivel < 15)) {
        // 白天，或光关掉：只有地图染色，一格盖整个视图。
        if (tinte) {
            static const u8 uno = 255;
            a.gpu.multiplicar_mundo(&uno, 1, 1, std::max(w, h) + 1, color);
        }
        return;
    }
    aplicar_oscuridad(a, nivel, color, w, h);
}

}  // lin 命名空间结束
