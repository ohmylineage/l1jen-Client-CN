#include <algorithm>
#include <cstdlib>
#include <utility>
#include "recursos/mapa.h"

namespace lin {

// 给出地图坐标对应的 .seg 文件名。
std::string nombre_segmento(MapId mapa, int x, int y) {
    char n[64];
    std::snprintf(n, sizeof n, "map/%u/%04x%04x.s32", mapa, (x >> 6) + 0x7E00, (y >> 6) + 0x7E00);
    return n;
}

// 块的屏幕行（以格）与半列：y − x/2 与 x + 2y（见 `mapa.h`）。
static int fila_pieza(const TileObjetoMapa& t) { return t.y - t.x / 2; }
// 这一块占的列（按类型算宽度）。
static int columna_pieza(const TileObjetoMapa& t) { return t.x + 2 * t.y; }

// 对对象的每块：对象在它那列及邻列的最低行，不计地板块。对象只有几十块：O(n²) 够。
static void calcular_bases(TileObjetoMapa* p, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        int c = columna_pieza(p[i]), fila = fila_pieza(p[i]), base = fila;
        if (pieza_de_suelo(p[i])) {
            p[i].base = 0;
            continue;
        }
        for (size_t j = 0; j < n; ++j)
            if (!pieza_de_suelo(p[j]) && std::abs(columna_pieza(p[j]) - c) <= COLUMNAS_BASE)
                base = std::max(base, fila_pieza(p[j]));
        p[i].base = static_cast<i8>(std::min(base - fila, 127));
    }
}

// `.s32` 与 `.seg`（旧格式，有些段还在用：地图 4 的 Chaotic Temple 与 Gludio 北部）走同样的路径；`.seg` 的 tile 是 u16（同值：til << 8 | subtile）、属性
//  u8、第一块的条目 4 字节，`.til` 列表长 u8（见 `DESCUBRIMIENTOS.md`）。
static bool decodificar_s32_o_seg(Bytes datos, int base_x, int base_y, SegmentoMapa& s, bool seg) {
    constexpr size_t CELDAS = CELDAS_SEGMENTO * CELDAS_SEGMENTO;
    LectorBinario l{datos};
    auto tile = [&]() -> u32 { return seg ? l.u16_() : l.u32_(); };
    s.base_x = static_cast<u16>(base_x);
    s.base_y = static_cast<u16>(base_y);
    s.suelo.resize(CELDAS * 2);
    for (u32& v : s.suelo) v = tile();
    // 第二层地板：铺在地板上的透明地块（见 `mapa.h`）。
    std::vector<TileObjetoMapa> encima;
    const u16 n = l.u16_();
    for (u16 i = 0; i < n && !l.error; ++i) {
        TileObjetoMapa t;
        t.x = l.u8_();
        t.y = l.u8_();
        t.capa = 0;
        t.base = 0;
        t.tile = tile() & 0xFFFFFF;
        if (t.x < 2 * CELDAS_SEGMENTO && t.y < CELDAS_SEGMENTO) encima.push_back(t);
    }
    s.atributos.resize(CELDAS * 2);
    for (u16& v : s.atributos) v = seg ? l.u8_() : l.u16_();
    if (l.error) return false;
    s.tiles_objetos.clear();
    s.objetos.clear();
    u32 nobj = l.u32_();
    for (u32 i = 0; i < nobj && !l.error; ++i) {
        const u16 gid = l.u16_();
        int ntiles = l.u16_();
        size_t inicio = s.tiles_objetos.size();
        for (int j = 0; j < ntiles && !l.error; ++j) {
            u8 x = l.u8_(), y = l.u8_();
            if (x == 0xCD && y == 0xCD) {
                l.saltar(5);
                --j;
                --ntiles;
                continue;
            }
            TileObjetoMapa t;
            t.x = x;
            t.y = y;
            t.capa = l.u8_();
            t.base = 0;
            t.tile = tile();
            s.tiles_objetos.push_back(t);
        }
        calcular_bases(s.tiles_objetos.data() + inicio, s.tiles_objetos.size() - inicio);
        if (s.tiles_objetos.size() == inicio) continue;
        ObjetoMapa o{static_cast<u32>(inicio), static_cast<u32>(s.tiles_objetos.size() - inicio), 255, 255, 0, 0, gid};
        for (size_t k = inicio; k < s.tiles_objetos.size(); ++k) {
            const TileObjetoMapa& t = s.tiles_objetos[k];
            o.x0 = std::min<u8>(o.x0, t.x / 2);
            o.x1 = std::max<u8>(o.x1, t.x / 2);
            o.y0 = std::min(o.y0, t.y);
            o.y1 = std::max(o.y1, t.y);
        }
        s.objetos.push_back(o);
    }
    if (!encima.empty()) {
        ObjetoMapa o{static_cast<u32>(s.tiles_objetos.size()), static_cast<u32>(encima.size()), 255, 255, 0, 0};
        for (const TileObjetoMapa& t : encima) {
            o.x0 = std::min<u8>(o.x0, t.x / 2);
            o.x1 = std::max<u8>(o.x1, t.x / 2);
            o.y0 = std::min(o.y0, t.y);
            o.y1 = std::max(o.y1, t.y);
        }
        s.tiles_objetos.insert(s.tiles_objetos.end(), encima.begin(), encima.end());
        s.objetos.push_back(o);
    }
    // 后面的也是可选的：没有传送点或断了的段不让其余失效。
    s.portales.clear();
    // 屋顶记录：u8 x（半格）、u8 y、u16 gid、u8 类型；落在段外的丢掉。
    s.techos.clear();
    const u32 n_techos = l.u32_();
    for (u32 i = 0; i < n_techos && !l.error; ++i) {
        if (!l.quedan(5)) {  // 截断：后面的内容（.til 与传送点）会从别处读到
            l.error = true;
            break;
        }
        const u8 x = l.u8_(), y = l.u8_();
        const u16 gid = l.u16_();
        const u8 tipo = l.u8_();
        if (x / 2 < CELDAS_SEGMENTO && y < CELDAS_SEGMENTO && tipo <= 1) s.techos.push_back({static_cast<u8>(x / 2), y, gid, tipo});
    }
    std::sort(s.techos.begin(), s.techos.end(), [](const TechoMapa& a, const TechoMapa& b) {
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    });
    l.saltar(seg ? l.u8_() : static_cast<size_t>(l.u32_()) * 4);  // 它用到的 .til
    const u16 nportales = !l.error && l.quedan(2) ? l.u16_() : 0;  // 屋顶截断，且不含传送点
    for (u16 i = 0; i < nportales && !l.error; ++i) {
        l.saltar(l.u8_());  // 名字
        const u8 x = l.u8_(), y = l.u8_();
        const u16 mapa = l.u16_();
        l.saltar(4);
        if (!l.error) s.portales.push_back({static_cast<u8>(x / 2), y, mapa});
    }
    s.efectos.clear();
    const u16 nefectos = !l.error && l.quedan(2) ? l.u16_() : 0;
    const size_t extra = (nefectos & 0x8000) ? 4 : 0;
    for (u16 i = 0; i < (nefectos & 0x7FFF) && l.quedan(6 + extra); ++i) {
        const u16 gfx = l.u16_(), x = l.u16_(), y = l.u16_();
        l.saltar(extra);
        s.efectos.push_back({gfx, x, y});
    }
    return true;  // 对象段是可选的：这里出错不影响地面
}

// 查这个位置上的屋顶（用于遮挡）。
std::span<const TechoMapa> techos_en(const SegmentoMapa& s, int x, int y) {
    const int lx = x - s.base_x, ly = y - s.base_y;
    if (lx < 0 || ly < 0 || lx >= CELDAS_SEGMENTO || ly >= CELDAS_SEGMENTO) return {};
    const auto cmp = [](const TechoMapa& t, std::pair<int, int> k) { return t.y != k.second ? t.y < k.second : t.x < k.first; };
    auto it = std::lower_bound(s.techos.begin(), s.techos.end(), std::make_pair(lx, ly), cmp);
    auto fin = it;
    while (fin != s.techos.end() && fin->x == lx && fin->y == ly) ++fin;
    return it == fin ? std::span<const TechoMapa>{} : std::span<const TechoMapa>{&*it, static_cast<size_t>(fin - it)};
}

// 解码 S32 段（地面 + 属性）。
bool decodificar_s32(Bytes datos, int base_x, int base_y, SegmentoMapa& s) {
    return decodificar_s32_o_seg(datos, base_x, base_y, s, false);
}

// 解码 SEG 段（地面 + 对象 + 传送点）。
bool decodificar_seg(Bytes datos, int base_x, int base_y, SegmentoMapa& s) {
    return decodificar_s32_o_seg(datos, base_x, base_y, s, true);
}

// 解码 MG 段（地面 + 对象，无传送点）。
bool decodificar_mg(Bytes datos, int base_x, int base_y, SegmentoMapa& s) {
    constexpr int N = CELDAS_SEGMENTO;
    constexpr int N_CLASES = 4;  // 水平、垂直、拐角、内角（见 generador_mapas）
    LectorBinario l{datos};
    if (l.u8_() != 'M' || l.u8_() != 'G' || l.u8_() != '0' || l.u8_() != '3') return false;
    l.u16_();  // 文件里的 base_x
    l.u16_();  // 文件里的 base_y（照 decodificar_s32 的做法用传进来的参数）
    // 地板调色板：几对 (左, 右)；每个地板格的字节选一个（重复少）。
    const u16 n_piso = l.u16_();
    if (n_piso == 0 || l.error) return false;
    std::vector<u32> piso_izq(n_piso), piso_der(n_piso);
    for (u16 i = 0; i < n_piso; ++i) { piso_izq[i] = l.u32_(); piso_der[i] = l.u32_(); }
    // 每个朝向类一个墙图章（相对块：dx 半格，dy 格）。
    std::vector<TileObjetoMapa> estampa[N_CLASES];
    for (int c = 0; c < N_CLASES; ++c) {
        const u16 n = l.u16_();
        estampa[c].reserve(n);
        for (u16 i = 0; i < n; ++i) {
            const u8 dx = l.u8_(), dy = l.u8_(), capa = l.u8_();
            const u32 tile = l.u32_();
            estampa[c].push_back({dx, dy, capa, 0, tile});
        }
    }
    if (l.error) return false;
    s.base_x = static_cast<u16>(base_x);
    s.base_y = static_cast<u16>(base_y);
    s.suelo.resize(static_cast<size_t>(N) * N * 2);
    s.atributos.assign(static_cast<size_t>(N) * N * 2, 0);
    s.tiles_objetos.clear();
    s.objetos.clear();
    s.portales.clear();
    // 第一遍：读网格。每格 1 字节：第 7 位 = 墙；第 0–6 位 = 地板索引（地板格）或墙类（墙格）。地板与碰撞。
    std::vector<u8> cel(static_cast<size_t>(N) * N);
    for (size_t i = 0; i < cel.size(); ++i) {
        const u8 b = l.u8_();
        cel[i] = b;
        if (b & 0x80) {  // 墙
            s.atributos[i * 2] = 1;
            s.atributos[i * 2 + 1] = 1;
            s.suelo[i * 2] = piso_izq[0];  // 墙下方的地面（基本看不到）
            s.suelo[i * 2 + 1] = piso_der[0];
        } else {
            const u16 p = (b & 0x7F) < n_piso ? (b & 0x7F) : 0;
            s.suelo[i * 2] = piso_izq[p];
            s.suelo[i * 2 + 1] = piso_der[p];
        }
    }
    if (l.error) return false;
    // 第二遍：每个墙格盖它**自己**那一类的石头，但**只**盖落在外一个墙格上的块（遮罩）。这样石头不侵进走道、结构看得出来。每格是它自己的对象，玩家的遮挡才是局部的。
    auto es_pared = [&](int x, int y) { return x >= 0 && x < N && y >= 0 && y < N && (cel[static_cast<size_t>(y) * N + x] & 0x80); };
    for (int ly = 0; ly < N; ++ly) {
        for (int lx = 0; lx < N; ++lx) {
            if (!es_pared(lx, ly)) continue;
            const int clase = cel[static_cast<size_t>(ly) * N + lx] & 0x7F;
            const std::vector<TileObjetoMapa>& est = estampa[clase < N_CLASES ? clase : 0];
            if (est.empty()) continue;
            const u32 inicio = static_cast<u32>(s.tiles_objetos.size());
            u8 x0 = 63, y0 = 63, x1 = 0, y1 = 0;
            for (const TileObjetoMapa& e : est) {
                const int cx = lx + e.x / 2, cy = ly + e.y;  // 这一块落到哪一格
                if (!es_pared(cx, cy)) continue;
                const u8 px = static_cast<u8>(lx * 2 + e.x), py = static_cast<u8>(cy);
                s.tiles_objetos.push_back({px, py, e.capa, 0, e.tile});
                x0 = std::min<u8>(x0, px / 2); x1 = std::max<u8>(x1, px / 2);
                y0 = std::min<u8>(y0, py);     y1 = std::max<u8>(y1, py);
            }
            const u32 n = static_cast<u32>(s.tiles_objetos.size()) - inicio;
            if (!n) continue;
            calcular_bases(s.tiles_objetos.data() + inicio, n);
            s.objetos.push_back({inicio, n, x0, y0, x1, y1});
        }
    }
    return !l.error;
}

// 按扩展名分派到对应的解码函数。
bool decodificar_segmento(std::string_view ruta, Bytes datos, int base_x, int base_y, SegmentoMapa& s) {
    if (ruta.size() >= 3 && ruta.substr(ruta.size() - 3) == ".mg")
        return decodificar_mg(datos, base_x, base_y, s);
    if (ruta.size() >= 4 && ruta.substr(ruta.size() - 4) == ".seg")
        return decodificar_seg(datos, base_x, base_y, s);
    return decodificar_s32(datos, base_x, base_y, s);
}

}  // lin 命名空间结束
