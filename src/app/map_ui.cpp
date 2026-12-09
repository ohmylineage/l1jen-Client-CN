// 世界的地图物品（`S_UseMap`，opcode USEMAP）。用地图物品（id 40373..40390）让服务器发物品的 objid 与地图编号（1..18）。US 2009 客户端（S3EP1U.bin）在 0x48
// e0b0 处理：在背包里找物品（0x44c110），把 `编号 − 1` 存进地图窗口对象（全局 0x816b08，类 vtable 0x4f1aac）并打开它（0x4d0f30）。窗口（绘制 0x46ba90）： - 图是`
// Sprite.pak` 的 `table[编号 − 1]`，在 0x6de444：1296 1305 1307 1309 1303 1312 1311 1302 1304 1295 1293 1306 1308 1310 13
// 01 1294 1292 1417（每张 380x230，除 1294 = 1478x825 与 1301 = 500x320）； - 没有边框：图自己裁到 311x215 的视图（`Sprite.pak` 里 "0.alp"
//  遮罩的尺寸；不复刻它的软边 alpha，只用它的尺寸与为零的像素），画在窗口的位置，窗口从游戏表面的 0,0 开始； - 拖动：从窗口矩形 (54,45) 200x125 里开始的左拖移动窗口（回调 0x46afc0 把鼠标
// 增量加到窗口位置；无限制）； - 在窗口矩形 (39,30)-(245,170) 里的右键双击（`WM_RBUTTONDBLCLK`）关掉它（0x46c1b0）；那里左键或右键按下只是把它带到前面。Escape 没有处理者；-
//  玩家地图就是图显示的那个时，图移动把玩家居中（视图跟着它，限制在图里）并画标记，图 1297 + 框。否则位移为 0、没有标记。框每 250 ms 换 0、1、2（定时器 0xfa，0x46af90）。标记只在严格在视图内、
// 下面遮罩像素不为零时画。它的位置：世界坐标相对每张图的锚点（下表，由 0x46acc0 与 0x46ae30 组）：dx = x − A[n]，dy = y − B[n]；a = dx * 30 / 64，b = dy * 3
// 0 / 64（向零截断）；X = C[n] + a + b，Y = D[n] + (b − a) / 2（图上的像素），左上角画在（窗口 + X − OX[框] − pan_x，窗口 + Y − 图高 − pan_y）。
#include <algorithm>
#include <vector>
#include "app/app.h"
#include "app/mapa_vista.h"

namespace lin {

namespace {

constexpr int MAP_COUNT = 18;
// 每个地图编号的 `Sprite.pak` 图（索引 = 编号 − 1），原版表在 0x6de444。
constexpr u32 MAP_IMAGE[MAP_COUNT] = {1296, 1305, 1307, 1309, 1303, 1312, 1311, 1302, 1304,
                                      1295, 1293, 1306, 1308, 1310, 1301, 1294, 1292, 1417};
// 按图索引的世界–图锚点：{A, B, C, D}。A、B：世界的格 x、y（0x816a78、0x816a7c，由 0x46acc0 定）；C、D：那格在图上的像素（0x8169e8、0x8169ec，由 0x46ae30 定
// ）。
struct Anchor {
    int a, b, c, d;
};
constexpr Anchor ANCHOR[MAP_COUNT] = {
    {32632, 32983, 221, 93},  {32560, 32726, 125, 151}, {33014, 32785, 143, 128}, {32655, 32523, 218, 182},
    {33136, 32244, 188, 93},  {32865, 33251, 252, 74},  {32865, 33251, 38, 152},  {33136, 32244, 1, 149},
    {33505, 32735, 177, 115}, {32818, 32745, 195, 110}, {32688, 32870, 220, 110}, {33443, 33493, 200, 160},
    {33714, 32498, 264, 136}, {34035, 32178, 102, 108}, {34217, 33134, 278, 138}, {32614, 32696, 284, 562},
    {32753, 32905, 191, 129}, {32280, 33066, 98, 175}};
constexpr int MARKER_IMAGE = 1297, MARKER_FRAMES = 3, MARKER_MS = 250;
constexpr int MARKER_OX[MARKER_FRAMES] = {11, 6, 7};  // 0x46ba90 处的 ebp-0x20..
constexpr int DEFAULT_MASK_W = 311, DEFAULT_MASK_H = 215;
// 相对窗口的矩形：拖动（0x46b0db 的参数）与关/开（0x46c1b0）。
constexpr int DRAG_X = 54, DRAG_Y = 45, DRAG_W = 200, DRAG_H = 125;
constexpr int HIT_X0 = 39, HIT_Y0 = 30, HIT_X1 = 245, HIT_Y1 = 170;

struct Mask {
    int w = DEFAULT_MASK_W, h = DEFAULT_MASK_H;
    std::vector<u8> px;  // 空：每个像素都算
};

// 当前的地图掩码。
const Mask& mask(const App& a) {
    static Mask m;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        const Bytes b = a.rec.sprite("0.alp");  // u16 w，u16 h，然后是 w*h 字节的 alpha
        if (b.size() >= 4) {
            const int w = b[0] | b[1] << 8, h = b[2] | b[3] << 8;
            if (w > 0 && h > 0 && b.size() >= 4 + static_cast<size_t>(w) * h) {
                m.w = w;
                m.h = h;
                m.px.assign(b.begin() + 4, b.begin() + 4 + static_cast<size_t>(w) * h);
            }
        }
    }
    return m;
}

// 玩家地图显示在图 `idx` 里吗？（0x46bbb3 / 0x46bf3c）
bool player_on_picture(MapId map, int idx) {
    switch (map) {
    case 4: return idx != 9 && idx != 10 && idx != 0 && idx != 16 && idx != 17;
    case 0x44: return idx == 9;
    case 0x45: return idx == 10;
    case 0x130: return idx == 16;
    case 0: return idx == 0;
    case 0x1b8: return idx == 17;
    default: return false;
    }
}

// 每张图的原始尺寸（`Sprite.pak`）：只有 1301（索引 14）= 500×320 与 1294（15）= 1478×825，其余都是 380×230。
struct TamPic {
    int w, h;
};
TamPic tam_pic(int idx) {
    if (idx == 14) return {500, 320};
    if (idx == 15) return {1478, 825};
    return {380, 230};
}

// 30 * v 除以 64 的截断除法，同原版的 `cdq / and 0x3f / add / sar 6`。
int scale30(int v) {
    const int p = v * 30;
    return (p + (p < 0 ? 63 : 0)) >> 6;
}

struct Marker {
    bool on_map = false;
    int x = 0, y = 0;  // 图片像素
};

// 由索引造一个地图标记。
Marker marker_of(const App& a, int idx, bool forzar = false) {
    Marker r;
    if (!forzar && !player_on_picture(a.mundo.mapa, idx)) return r;
    const TablaObjetos& o = a.mundo.objetos;
    const Slot s = o.buscar(a.mundo.jugador.id);
    if (s == SIN_SLOT) return r;
    const Anchor& k = ANCHOR[idx];
    const int px = scale30(o.col<O_X>()[s] - k.a), py = scale30(o.col<O_Y>()[s] - k.b);
    const int d = py - px;
    r.on_map = true;
    r.x = k.c + py + px;
    r.y = k.d + d / 2;  // C++ 的整数除法向零截断，和原版一致
    return r;
}

}  // 匿名命名空间结束

// 玩家现在在图 `idx` 里吗？（`player_on_picture` 是原版的表；没登记的地图按坐标挑最近的图。）
int indice_mapa_actual(const App& a) {
    for (int i = 0; i < MAP_COUNT; ++i)
        if (player_on_picture(a.mundo.mapa, i)) return i;
    const TablaObjetos& o = a.mundo.objetos;
    const Slot s = o.buscar(a.mundo.jugador.id);
    if (s == SIN_SLOT) return -1;
    int mejor = -1;
    i64 mejor_d = 0;
    for (int i = 0; i < MAP_COUNT; ++i) {
        const Anchor& k = ANCHOR[i];
        const TamPic t = tam_pic(i);
        const int px = scale30(o.col<O_X>()[s] - k.a), py = scale30(o.col<O_Y>()[s] - k.b);
        const int x = k.c + py + px, y = k.d + (py - px) / 2;
        if (x < 0 || x >= t.w || y < 0 || y >= t.h) continue;
        const i64 dx = x - t.w / 2, dy = y - t.h / 2;
        const i64 d = dx * dx + dy * dy;
        if (mejor < 0 || d < mejor_d) {
            mejor = i;
            mejor_d = d;
        }
    }
    return mejor;
}

// M：打开当前地图（整幅图等比例放大，居中）；再按一次关掉。服务器发来的地图物品不受影响。
void alternar_mapa(App& a) {
    MapaItem& m = a.mapa_item;
    if (m.numero && m.por_tecla) {
        m = {};
        return;
    }
    const int idx = indice_mapa_actual(a);
    if (idx < 0) return;
    const TamPic t = tam_pic(idx);
    const int alto_util = std::max(320, a.gpu.alto() - 120);  // 底下留给面板带
    const int esc = escala_mapa(a.gpu.ancho(), alto_util, t.w, t.h);
    m = {};
    m.numero = idx + 1;
    m.por_tecla = true;
    m.escala = esc;
    m.x = std::max(0, (a.gpu.ancho() - t.w * esc) / 2);
    m.y = std::max(0, (alto_util - t.h * esc) / 2);
}

// 处理地图窗口的输入。
void eventos_mapa(App& a, const Evento& e) {
    if (e.tipo != Ev::USAR_MAPA) return;
    MapaItem& m = a.mapa_item;
    const int n = e.v[0];
    if (n < 1 || n > MAP_COUNT) return;
    m = {};  // 窗口开在游戏画面的 0,0
    m.numero = n;
    m.objeto = e.id;
}

// 指针是否在地图窗口上。
bool sobre_mapa(const App& a) {
    const MapaItem& m = a.mapa_item;
    if (!m.numero) return false;
    if (m.arrastrando) return true;
    if (m.por_tecla) {
        const TamPic t = tam_pic(m.numero - 1);
        return ui::sobre(a.entrada, m.x, m.y, t.w * std::max(1, m.escala), t.h * std::max(1, m.escala));
    }
    return ui::sobre(a.entrada, m.x + HIT_X0, m.y + HIT_Y0, HIT_X1 - HIT_X0, HIT_Y1 - HIT_Y0) ||
           ui::sobre(a.entrada, m.x + DRAG_X, m.y + DRAG_Y, DRAG_W, DRAG_H);
}

// 绘制地图窗口。
void dibujar_mapa_item(App& a) {
    MapaItem& m = a.mapa_item;
    if (!m.numero) return;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const int idx = m.numero - 1;
    const RegionAtlas full = g.img(MAP_IMAGE[idx]);  // 拷贝一份：其他加载可能挤掉缓存
    if (!full.valida()) return;  // 还在加载
    const Mask& mk = mask(a);
    const u64 kf = clave_orden(CAPA_UI, 76);

    // 用 M 打开的：整幅图按等比例放大，不裁遮罩窗口。拖动任意处、右键双击关掉。
    if (m.por_tecla) {
        const int s = std::max(1, m.escala);
        const int sw = full.w * s, sh = full.h * s;
        if (e.doble_derecho && ui::sobre(e, m.x, m.y, sw, sh)) {
            m = {};
            return;
        }
        if (e.pulsado && ui::sobre(e, m.x, m.y, sw, sh)) {
            m.arrastrando = true;
            m.ult_x = e.mx;
            m.ult_y = e.my;
        }
        if (m.arrastrando && e.presionado) {
            m.x += e.mx - m.ult_x;
            m.y += e.my - m.ult_y;
            m.ult_x = e.mx;
            m.ult_y = e.my;
        }
        if (!e.presionado) m.arrastrando = false;
        // 边框：整幅图没有遮罩的软边，靠它和游戏画面分开。
        g.gpu().rectangulo(m.x - 2, m.y - 2, sw + 4, 4, kf, rgba(24, 18, 12, 230));
        g.gpu().rectangulo(m.x - 2, m.y + sh - 2, sw + 4, 4, kf, rgba(24, 18, 12, 230));
        g.gpu().rectangulo(m.x - 2, m.y - 2, 4, sh + 4, kf, rgba(24, 18, 12, 230));
        g.gpu().rectangulo(m.x + sw - 2, m.y - 2, 4, sh + 4, kf, rgba(24, 18, 12, 230));
        g.gpu().rectangulo(m.x - 2, m.y - 2, sw + 4, 1, kf + 1, rgba(150, 122, 70));
        g.gpu().rectangulo(m.x - 2, m.y + sh + 1, sw + 4, 1, kf + 1, rgba(150, 122, 70));
        g.gpu().dibujar_escalado(full, static_cast<float>(m.x), static_cast<float>(m.y), static_cast<float>(sw),
                                 static_cast<float>(sh), kf + 2);
        const Marker pm = marker_of(a, idx, true);
        if (!pm.on_map) return;
        const int vx = pm.x * s, vy = pm.y * s;
        if (vx <= 0 || vx >= sw || vy <= 0 || vy >= sh) return;
        const int frame = static_cast<int>(e.ahora_ms / MARKER_MS % MARKER_FRAMES);
        RegionAtlas mr = g.img(MARKER_IMAGE + frame);
        if (!mr.valida()) return;
        mr.ox = mr.oy = 0;
        mr.aura_dx = 0;
        g.gpu().dibujar_escalado(mr, static_cast<float>(m.x + vx - MARKER_OX[frame] * s),
                                 static_cast<float>(m.y + vy - mr.h * s), static_cast<float>(mr.w * s),
                                 static_cast<float>(mr.h * s), kf + 3);
        return;
    }

    // 命中矩形里的右键双击关掉它；那里的任何按下都被吃掉（`sobre_mapa`）。
    if (e.doble_derecho && ui::sobre(e, m.x + HIT_X0, m.y + HIT_Y0, HIT_X1 - HIT_X0, HIT_Y1 - HIT_Y0)) {
        m = {};
        return;
    }
    // 拖动：按鼠标增量移动窗口（无限制，同 0x46afc0）。
    if (e.pulsado && ui::sobre(e, m.x + DRAG_X, m.y + DRAG_Y, DRAG_W, DRAG_H)) {
        m.arrastrando = true;
        m.ult_x = e.mx;
        m.ult_y = e.my;
    }
    if (m.arrastrando && e.presionado) {
        m.x += e.mx - m.ult_x;
        m.y += e.my - m.ult_y;
        m.ult_x = e.mx;
        m.ult_y = e.my;
    }
    if (!e.presionado) m.arrastrando = false;

    // 位移：玩家的地图是这张图时把他居中；否则 0。
    const Marker pm = marker_of(a, idx);
    int pan_x = 0, pan_y = 0;
    if (pm.on_map) {
        pan_x = std::clamp(pm.x - mk.w / 2, 0, std::max(0, full.w - mk.w));
        pan_y = std::clamp(pm.y - mk.h / 2, 0, std::max(0, full.h - mk.h));
    }
    // 图透过遮罩（软边）可见的部分，只在视图移动时重做。
    if (!mk.px.empty()) {
        const RegionAtlas& part = g.img_mascara(MAP_IMAGE[idx], pan_x, pan_y, mk.px.data(), mk.w, mk.h);
        if (!part.valida()) return;  // 仍在生成
        g.gpu().dibujar(part, m.x, m.y, kf + 1);
    } else {
        RegionAtlas part = full;  // 没有掩码文件：直接裁剪
        const u32 k = full.escala_texel();
        part.x = static_cast<u16>(full.x + static_cast<u32>(pan_x) * k);
        part.y = static_cast<u16>(full.y + static_cast<u32>(pan_y) * k);
        part.w = static_cast<u16>(std::min(mk.w, full.w - pan_x));
        part.h = static_cast<u16>(std::min(mk.h, full.h - pan_y));
        part.ox = part.oy = 0;
        part.aura_dx = 0;
        g.gpu().dibujar(part, m.x, m.y, kf + 1);
    }

    if (!pm.on_map) return;
    const int vx = pm.x - pan_x, vy = pm.y - pan_y;  // 标记用视图坐标
    if (vx <= 0 || vx >= mk.w || vy <= 0 || vy >= mk.h) return;
    if (!mk.px.empty() && mk.px[static_cast<size_t>(vy) * mk.w + vx] == 0) return;
    const int frame = static_cast<int>(e.ahora_ms / MARKER_MS % MARKER_FRAMES);
    RegionAtlas mr = g.img(MARKER_IMAGE + frame);
    if (!mr.valida()) return;
    mr.ox = mr.oy = 0;
    mr.aura_dx = 0;
    g.gpu().dibujar(mr, m.x + vx - MARKER_OX[frame], m.y + vy - mr.h, kf + 2);
}

}  // lin 命名空间结束
