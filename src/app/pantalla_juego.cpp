// 交付项 3 与 4 的游戏内部分。`.s32` 的等距地面、地图物体、按精灵表动画的角色与 NPC、带预测的自身移动，以及界面：简单版（文本、ASCII 风格，默认）或原版下方面板；两种情况都有聊天与状态窗口（F2 切换）。
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <cstring>
#include "app/app.h"
#include "mundo/ataque.h"
#include "mundo/luz.h"

namespace lin {

namespace {

// 头顶 HP/MP 条，用原版客户端的图片（Sprite 包）画：930.img 是空条，931.img / 932.img 是红 / 蓝填充，都是 44x5 带金色边框。填充按当前比例裁剪，同面板上的条。(x, y) 是左上角
// 。
constexpr u32 IMG_OVERHEAD_EMPTY = 930, IMG_OVERHEAD_HP = 931, IMG_OVERHEAD_MP = 932;

// 在角色头顶画一条数值条。
void overhead_bar(Graficos& g, int x, int y, u32 fill_img, i32 value, i32 max) {
    const RegionAtlas& empty = g.img(IMG_OVERHEAD_EMPTY);
    if (empty.valida()) g.gpu().dibujar(empty, x, y, clave_orden(CAPA_EFECTOS, 0));
    RegionAtlas fill = g.img(fill_img);
    if (!fill.valida() || max <= 0) return;
    fill.w = static_cast<u16>(fill.w * std::clamp(value, 0, max) / max);
    if (fill.w > 0) g.gpu().dibujar(fill, x, y, clave_orden(CAPA_EFECTOS, 1));
}


// 攻击：服务器的反加速器也控制 `C_Attack` 之间的间隔（用精灵攻击动画的时长）。同走路一样多给 5 %（`intervalo_propio`，考虑 haste 与 brave）。
constexpr u32 ATAQUE_DESCONOCIDO_MS = 800;
// 若继续走，新一步从上一歩结束处开始（不是检测到的那个帧），这样每步之间没有停顿。仅当延迟小于这个值：于是两次 `C_MoveChar` 的间隔不会低于反加速器接受的（约 660 ms）。
constexpr u64 MS_ENCADENAR_PASO = 10;
// `intervalo_propio` 会算进去：见 `mundo.h`。

// 原版下方面板：位置取自 l1j-client 的 `draw_game.cpp` 与 `chat_window.cpp`，相对原版 640×480 的块（`Vista::hx`、`hy`）。
constexpr int HUD_Y = 366;  // 从这一行往下是面板：点击不会走动
constexpr u32 IMG_PANEL_IZQ = 1028, IMG_PANEL_DER = 1019, IMG_CHAT = 1042, IMG_ENTRADA_CHAT = 1039,
              IMG_CHAT_ADORNO = 1043, IMG_CHAT_ALAS = 1044;
// 游戏时间宝珠（S3EP1U 0x416160，组表 0x500228，界面图片表 0x8f0b1c）：12 组游戏内两小时，{首张图, 帧数, 闪光 x, 闪光 y}；静止图是该组的最后一帧，画在 (295, 359)。
struct GrupoOrbe { u16 primera, frames, x, y; };
constexpr GrupoOrbe ORBE_GRUPOS[12] = {{1237, 2, 305, 381}, {1239, 2, 298, 379}, {1241, 3, 293, 374}, {1244, 2, 292, 367},
                                       {1316, 2, 293, 360}, {1318, 2, 298, 354}, {1213, 2, 305, 352}, {1215, 2, 313, 354},
                                       {1217, 5, 318, 360}, {1222, 3, 319, 367}, {1225, 2, 317, 374}, {1227, 5, 312, 379}};
constexpr int ORBE_X = 295, ORBE_Y = 359;
constexpr u32 IMG_BARRA_EXP = 1029, IMG_BARRA_HP = 1030, IMG_BARRA_MP = 1031;
// 原版聊天记录：size 0 时 top 与 402，行距 12 px，Ctrl+T 的 size 0..3 分别为 5/8/11/14 行（RE_ROUND4 U-A12）。
constexpr int CHAT_PASO_ORIG = 12, CHAT_Y_ORIG = 402;
constexpr int CHAT_X = 124 + 20, CHAT_ANCHO = 342, CHAT_FILAS = 5;
constexpr u64 DUR_COMBATE = 900;  // 浮动战斗文字持续多少毫秒（上浮并淡出）
constexpr int ENTRADA_X = 124 + 30, ENTRADA_Y = 363 + 102;
constexpr size_t MAX_ENTRADA_CHAT = 60;

// 简单界面：底部整宽文本条。自上而下：`CHAT_FILAS` 行聊天、输入行（"> "）与一行带 ASCII 条的状态。
constexpr int MARGEN_SIMPLE = 6;
constexpr int ALTO_PANEL_SIMPLE = 4 + (CHAT_FILAS + 2) * ALTO_GLIFO + 6;
constexpr int CELDAS_BARRA = 8;  // 每条血条几个字符：[########]
constexpr int SEPARACION_SIMPLE = 10;  // 状态行各字段之间（640 px 内放得下）

// 游戏视图随窗口变大（`Gpu::ajustar_vista`）。面板在下面（原版 640 宽居中；简单版整宽），玩家居中在剩下的上方游戏区。
struct Vista {
    int w, h;  // 逻辑尺寸
    int hx, hy;  // 原版 640×480 区块的原点（下方面板）
    int panel_y;  // 从这一行往下是面板：点击不会走动
    int panel_x0, panel_x1;  // ……在这几列之间
    int cx, cy;  // 玩家在屏幕上的格子（菱形左上角 + 24, 12）
};
// 由应用状态算出当前视图参数。
Vista vista(const App& a) {
    Vista v;
    v.w = a.gpu.ancho();
    v.h = a.gpu.alto();
    v.hx = (v.w - 640) / 2;
    v.hy = v.h - 480;
    if (a.cfg.ui_simple) {
        v.panel_y = v.h - ALTO_PANEL_SIMPLE;
        v.panel_x0 = 0;
        v.panel_x1 = v.w;
    } else {
        v.panel_y = v.hy + HUD_Y;
        // 面板横条占满整个宽度（见 dibujar_panel）。窄于设计稿的 640 时装不下：
        // 像以前一样退回居中的 640 块。
        v.panel_x0 = v.w >= 640 ? 0 : (v.w - 640) / 2;
        v.panel_x1 = v.panel_x0 + std::max(v.w, 640);
    }
    v.cx = v.w / 2;
    v.cy = v.panel_y / 2 + 37;  // 在 640×480 带原版面板时是 220，和以前一样
    return v;
}

// 世界逻辑像素下的同一视图。只有地图缩放（简单界面）时世界有自己的比例，GPU 乘 `zoom_mundo` 映射到界面：所以更小的缩放看到更多地图而界面不缩小。没有这个缩放时等于 `vista(a)`。
Vista vista_mundo(const App& a) {
    Vista v = vista(a);
    const float z = a.gpu.zoom_mundo();
    if (z == 1.0f) return v;
    auto m = [z](int x) { return static_cast<int>(std::lround(x / z)); };
    v.w = static_cast<int>(std::ceil(v.w / z));
    v.h = static_cast<int>(std::ceil(v.h / z));
    v.hx = m(v.hx), v.hy = m(v.hy), v.panel_y = m(v.panel_y), v.panel_x0 = m(v.panel_x0), v.panel_x1 = m(v.panel_x1);
    v.cx = m(v.cx), v.cy = m(v.cy);
    return v;
}
// 世界逻辑像素下的指针（用来与世界里已画的东西比较）。
float raton_mundo_x(const App& a) { return a.entrada.mx / a.gpu.zoom_mundo(); }
// 指针在世界里的 y 坐标。
float raton_mundo_y(const App& a) { return a.entrada.my / a.gpu.zoom_mundo(); }

// 世界层的绘制深度（32 位）：脚的屏幕行（23 位，四分之一像素），该行内的顺序（6 位：物体部件自上而下，最后是角色）与子层（3 位）。
constexpr u32 ORDEN_PERSONAJE = 63;
// 按屏幕行与次序算绘制深度。
u32 profundidad(float fila_pantalla, u32 orden, u32 sub) {
    i32 v = static_cast<i32>(fila_pantalla * 4.0f) + (1 << 22);
    return (static_cast<u32>(v < 0 ? 0 : v) << 9) | ((orden & 63) << 3) | (sub & 7);
}

// 原版界面的绘制顺序（帧渲染器 0x465c30，插入 0x460230）：格子按屏幕行（12 px）自上而下，再按屏幕列（24 px）自左而右；每个格子按层序画它的列表。地图部件在自己的格子里、带自己的层字节；角色身体在其格子
// 第 18 层（`.spr` 的脚部）。同一格同层内，地图部件排在对象之后（后加入的条目先画）。`sx`、`sy`：格子左上角。
u32 clave_celda(float sx, float sy, u32 capa, u32 sub) {
    const i32 r = std::clamp(static_cast<i32>(std::floor(sy / 12.0f)) + 512, 0, 1023);
    const i32 c = std::clamp(static_cast<i32>(std::floor(sx / 24.0f)) + 512, 0, 1023);
    return static_cast<u32>(r) << 22 | static_cast<u32>(c) << 12 | std::min<u32>(capa, 255) << 4 | (sub & 15);
}
constexpr u32 CAPA_CUERPO_ORIGINAL = 18;

// 显示哪个动作与从何时开始：死亡就播死亡、停在最后一帧（尸体）；已开始的单次动作（攻击、受伤、死亡）播一次；否则走路或静止、循环。动作带武器变体（动作 + 武器），死亡除外。
struct AccionVisible {
    const RangoAccion* rango = nullptr;
    u64 inicio = 0;
    bool puntual = false;  // 结束后回到走动/站立
    bool bucle = true;
    u8 accion = 0;  // 实际绘制的动作（带武器），用于它的帧节奏（ritmo_de）
};
// 当前该播哪个动作（含待机与走路）。
AccionVisible elegir_accion(const App& a, Slot s, u64 ahora) {
    const TablaObjetos& o = a.mundo.objetos;
    GfxId gfx = o.col<O_GFX>()[s];
    const bool muerto = o.col<O_ESTADO>()[s] == ESTADO_MUERTO;
    const u8 accion = o.col<O_ACCION>()[s];
    u8 arma = muerto ? 0 : o.col<O_ESTADO>()[s];
    AccionVisible v;
    // 门或城堡结构：开、关或受损的最后一个，停在最后一帧（状态记着）。
    if (accion_fija(a.sprites.tipo(gfx), o.col<O_ESTADO>()[s]) && a.sprites.accion(gfx, o.col<O_ESTADO>()[s])) {
        v.rango = a.sprites.accion(gfx, o.col<O_ESTADO>()[s]);
        v.inicio = o.col<O_TACCION>()[s];
        v.bucle = false;
        return v;
    }
    // 开着店的卖家：坐着（动作 70 的最后一帧）。
    if (!muerto && vendedor(a, o.ids()[s]))
        if (const RangoAccion* r = a.sprites.accion(gfx, 70)) {
            v.rango = r;
            v.bucle = false;
            return v;
        }
    u8 base;
    if (muerto) {
        base = ACC_MORIR;
        v.inicio = o.col<O_TACCION>()[s];
        v.bucle = false;
    } else if (accion != 0xFF && ahora >= o.col<O_TACCION>()[s]) {
        base = accion;
        v.inicio = o.col<O_TACCION>()[s];
        v.puntual = true;
        // 只有攻击与受伤叠加武器姿态；其他动作 id 都是绝对的（SetAction 0x4c96c0）：法术（18、19）或手势不该变成别的武器的行。
        if (base != ACC_ATACAR && base != ACC_DANADO) arma = 0;
    } else if (caminando(a.mundo, s, ahora)) {
        base = ACC_CAMINAR;
        v.inicio = o.col<O_TMOV>()[s];
        // 跨步精灵（`list.spz` 111）：走路在 0 与 4 两个半跨之间交替，不论武器。
        if (a.sprites.zancada(gfx)) {
            base = a.sprites.accion_caminar(gfx, o.col<O_ZANCADA>()[s]);
            arma = 0;
        }
    } else {
        base = ACC_QUIETO;
    }
    v.rango = a.sprites.accion(gfx, static_cast<u8>(base + arma));
    v.accion = v.rango ? static_cast<u8>(base + arma) : base;
    // 怪物的状态字节（`S_NPCPack`）是它静止时的动作：exe 把它当作当前动作，且当状态 + 3（静止）没有表时，继续显示该动作的第一条（隐藏姿态，如 Antharas 20，不是沉底的死亡 13）。没有这个，沉底
    // 的怪物会画成站立的静止姿态。
    if (!v.rango && base == ACC_QUIETO && arma > ACC_QUIETO && !muerto && tipo_objeto(a, s) != TIPO_PERSONAJE) {
        if (const RangoAccion* r = a.sprites.accion(gfx, arma)) {
            v.rango = r;
            v.inicio = ahora;
            v.bucle = false;
            return v;
        }
    }
    if (!v.rango) v.rango = a.sprites.accion(gfx, base);
    // TODO（临时补丁）：`sprite_table.txt` 不带这些形态的"静止"。`Text.pak` 的 `list.spz` 有（75/80 已经在用），但它不替换 `sprite_table.txt` 已有的行
    // （见 `fusionar_lista`）。变成没有"静止"的形态的角色（黑暗精灵 52–80）：用别的武器的静止，没有就在走路第一帧站着，原地不迈步。没有静止的对象（比如火盆）确实用走路动画。
    if (!v.rango && base == ACC_QUIETO && !muerto && tipo_objeto(a, s) == TIPO_PERSONAJE) {
        for (int otra_arma : {4, 11, 20, 24, 40, 46, 50, 54, 58, 62})
            if (!v.rango) v.rango = a.sprites.accion(gfx, static_cast<u8>(ACC_QUIETO + otra_arma));
        if (!v.rango) {
            v.rango = a.sprites.accion(gfx, ACC_CAMINAR);
            v.inicio = ahora;
        }
    }
    if (!v.rango) v.rango = a.sprites.accion(gfx, ACC_QUIETO);
    if (!v.rango) v.rango = a.sprites.accion(gfx, ACC_CAMINAR);
    // 既没静止也没走路（完好的哨塔、王冠）：它的第一个动作，静止。
    for (int k = 0; !v.rango && k < 64; ++k) {
        v.rango = a.sprites.accion(gfx, static_cast<u8>(k));
        v.bucle = false;
    }
    return v;
}

// 树荫里的角色（F5）。阴影不画在角色身上：那会把身体高出阴影的部分也压暗。踩在有阴影格子的人画暗一些，比阴影下的地面稍浅（黑加 alpha `ALFA_TRANSLUCIDO`，带镂空）。
constexpr u8 LUZ_EN_SOMBRA = 150;
// 这个位置是否处在阴影里。
bool en_sombra(App& a, int x, int y) {
    const SegmentoMapa* s = segmento_cargado(a.mundo, a.rec, x, y);
    if (!s) return false;
    if (s->sombra.empty()) {
        s->sombra.assign(CELDAS_SEGMENTO, 0);
        bool falta = false;
        for (const TileObjetoMapa& t : s->tiles_objetos) {
            // 边缘物体的部件可能落进相邻段：那些不算。
            if (!pieza_de_suelo(t) || t.y >= CELDAS_SEGMENTO || t.x / 2 >= CELDAS_SEGMENTO) continue;
            bool pendiente = false;
            if (a.g->tile_translucido(t.tile, pendiente)) s->sombra[t.y] |= 1ull << (t.x / 2);
            falta |= pendiente;
        }
        if (falta) {  // 还有 .til 没进内存：稍后重新计算
            s->sombra.clear();
            return false;
        }
    }
    return (s->sombra[y - s->base_y] >> (x - s->base_x)) & 1;
}

// 绘制地面（各段 tile）。
void dibujar_suelo(App& a, double cam_x, double cam_y, double ox, double oy) {
    Graficos& g = *a.g;
    int cx = static_cast<int>(std::lround(cam_x)), cy = static_cast<int>(std::lround(cam_y));
    u64 k = clave_orden(CAPA_SUELO, 0);
    // 按屏幕坐标走：u = dx + dy（24 px 的列），v = dy − dx（12 px 的行），留出从边缘半截进来的菱形的余量。
    const Vista vi = vista_mundo(a);
    const int u_max = vi.w / 2 / 24 + 3, v_min = -(vi.cy / 12 + 4), v_max = (vi.h - vi.cy) / 12 + 4;
    for (int v = v_min; v <= v_max; ++v) {
        for (int u = -u_max; u <= u_max; ++u) {
            if ((u + v) & 1) continue;
            int x = cx + (u - v) / 2, y = cy + (u + v) / 2;
            const SegmentoMapa* s = segmento_cargado(a.mundo, a.rec, x, y);
            if (!s) continue;
            int lx = x - s->base_x, ly = y - s->base_y;
            float sx = static_cast<float>(mundo_px(x, y) + ox);
            float sy = static_cast<float>(mundo_py(x, y) + oy);
            u32 izq = s->suelo_en(lx, ly, 0), der = s->suelo_en(lx, ly, 1);
            g.gpu().dibujar_en(g.medio_tile(izq, false), sx, sy, k);
            g.gpu().dibujar_en(g.medio_tile(der, true), sx + 24, sy, k);
        }
    }
}

// 覆盖屏幕的格子半径（加上从下方探出的高物体）。画包含它的周围 64×64 段，并在每一侧多保留两段在内存（带余量加载，来回走不释放重载）。
int radio_dibujo(const Vista& vi) { return (vi.w / 24 + vi.h / 12) / 2 + 8; }
// 按视图算要加载多少段。
int radio_segmentos(const Vista& vi) { return radio_dibujo(vi) / 64 + 3; }

// 挡住自己角色的地图物体（进屋的屋顶、走过的树后）：若某个立起来的部件在他前面并盖住身体中心，该物体在角色前面的部分画成半透明。用上一帧的角色矩形（`dibujar_personajes` 之后填 `en_pantalla`）。
constexpr u8 ALFA_TAPA = 110;
constexpr int CELDAS_TAPA = 6;  // 遮住角色的物件就在几格之内
constexpr u8 ALFA_SILUETA = 120;
// 失明（`S_CurseBlind`）：世界上一层黑纱，含名字与效果，自己画在上面。带 Floating Eye 能看见一些。
constexpr u32 PROF_CEGUERA = 0xF00000;

// 精灵 / tile 属性的混合。`PROMEDIO`（50 %）与 `OCULTO` 由调用方处理（alpha / 跳过）。
Mezcla mezcla_de(ModoMezcla m) {
    switch (m) {
    case ModoMezcla::PANTALLA: return Mezcla::PANTALLA;
    case ModoMezcla::MULTIPLICAR: return Mezcla::MULTIPLICAR;
    case ModoMezcla::ADITIVA: return Mezcla::ADITIVA;
    default: return Mezcla::NORMAL;
    }
}

// 光 tile（火焰、闪光）以 screen 叠在背景上，杂色是乘法（tile 的类型字节）。
Mezcla mezcla_tile(Graficos& g, u32 tile) {
    bool pendiente = false;
    return mezcla_de(g.tile_modo(tile, pendiente));
}

// 精灵也一样：gfx 的属性 104。50 % 的平均把染色 alpha 减半；隐藏时返回 false。
bool preparar_mezcla(const TablaSprites& t, GfxId gfx, u32& color, Mezcla& mezcla) {
    const ModoMezcla m = t.modo(gfx);
    if (m == ModoMezcla::OCULTO) return false;
    mezcla = mezcla_de(m);
    if (m == ModoMezcla::PROMEDIO) color = (color & 0x00FFFFFFu) | (((color >> 24) / 2) << 24);
    return true;
}

// 原版客户端的屋顶淡出（0xc00 / FUN_00468240）：登记在本玩家格子里的组走向 50 %（类型 0，0..31 中的第 16 层）或隐藏（类型 1，第 31 层）；其余的回到 0。每 50 ms 前进 4 层。
void actualizar_techos(App& a, int cx, int cy, u64 ahora) {
    const Slot sy = a.mundo.objetos.buscar(a.mundo.jugador.id);
    if (sy != SIN_SLOT) {
        cx = a.mundo.objetos.col<O_X>()[sy];
        cy = a.mundo.objetos.col<O_Y>()[sy];
    }
    for (u32 i = 0; i < a.n_techos_fade; ++i) a.techos_fade[i].activo = false;
    if (const SegmentoMapa* s = segmento_cargado(a.mundo, a.rec, cx, cy)) {
        const u32 clave = static_cast<u32>(s->base_x) << 16 | s->base_y;
        for (const TechoMapa& t : techos_en(*s, cx, cy)) {
            u32 i = 0;
            while (i < a.n_techos_fade && !(a.techos_fade[i].segmento == clave && a.techos_fade[i].gid == t.gid)) ++i;
            if (i == a.n_techos_fade) {
                if (i == App::MAX_TECHOS_FADE) continue;
                a.techos_fade[a.n_techos_fade++] = {clave, t.gid, t.tipo, 0, true};
            }
            a.techos_fade[i].activo = true;
            a.techos_fade[i].tipo = t.tipo;
        }
    }
    if (a.techos_proximo_ms == 0 || ahora - a.techos_proximo_ms > 1000) a.techos_proximo_ms = ahora;
    for (int pasos = 0; ahora >= a.techos_proximo_ms && pasos < 20; ++pasos, a.techos_proximo_ms += 50) {
        for (u32 i = 0; i < a.n_techos_fade; ++i) {
            App::TechoFade& f = a.techos_fade[i];
            const int meta = !f.activo ? 0 : f.tipo ? 31 : 16;
            f.nivel = static_cast<u8>(f.nivel < meta ? std::min(meta, f.nivel + 4) : std::max(meta, f.nivel - 4));
        }
    }
    for (u32 i = 0; i < a.n_techos_fade;)
        if (!a.techos_fade[i].activo && a.techos_fade[i].nivel == 0) a.techos_fade[i] = a.techos_fade[--a.n_techos_fade];
        else ++i;
}

// 绘制地图上的物件（门、机关等）。
void dibujar_objetos_mapa(App& a, double cam_x, double cam_y, double ox, double oy) {
    Graficos& g = *a.g;
    int cx = static_cast<int>(cam_x), cy = static_cast<int>(cam_y);
    const Vista vi = vista_mundo(a);
    const App::ObjetoEnPantalla* yo = nullptr;
    a.jugador_tapado = false;
    const bool original = !a.cfg.ui_simple;
    if (original) actualizar_techos(a, cx, cy, a.entrada.ahora_ms);
    for (const App::ObjetoEnPantalla& r : a.en_pantalla)
        if (r.id == a.mundo.jugador.id) yo = &r;
    // 身体中心：帧矩形带边距（武器、斗篷）。
    float cuerpo_x0 = 0, cuerpo_x1 = 0, cuerpo_y0 = 0, cuerpo_y1 = 0;
    if (yo) {
        const float medio = (yo->x0 + yo->x1) / 2, alto = yo->y1 - yo->y0;
        cuerpo_x0 = medio - 8;
        cuerpo_x1 = medio + 8;
        cuerpo_y0 = yo->y0 + alto * 0.25f;
        cuerpo_y1 = yo->y1 - alto * 0.15f;
    }
    const int radio = radio_dibujo(vi), segs = radio / 64 + 1;
    for (int dy = -segs; dy <= segs; ++dy) {
        for (int dx = -segs; dx <= segs; ++dx) {
            const SegmentoMapa* s = segmento_cargado(a.mundo, a.rec, cx + dx * 64, cy + dy * 64);
            if (!s) continue;
            for (const ObjetoMapa& obj : s->objetos) {
                // 整个物体在半径之外：连它的部件都不看。
                const int ox0 = s->base_x + obj.x0, ox1 = s->base_x + obj.x1, oy0 = s->base_y + obj.y0, oy1 = s->base_y + obj.y1;
                if (ox1 < cx - radio || ox0 > cx + radio || oy1 < cy - radio || oy0 > cy + radio) continue;
                const TileObjetoMapa* piezas = s->tiles_objetos.data() + obj.primera;
                // 屋顶组的淡出：整个物体的 alpha（原版界面），0 = 隐藏。
                u8 alfa_techo = 255;
                if (a.n_techos_fade && obj.gid != 0xFFFF) {
                    const u32 clave = static_cast<u32>(s->base_x) << 16 | s->base_y;
                    for (u32 i = 0; i < a.n_techos_fade; ++i) {
                        const App::TechoFade& f = a.techos_fade[i];
                        if (f.segmento == clave && f.gid == obj.gid) alfa_techo = f.nivel >= 31 ? 0 : static_cast<u8>(255 * (32 - f.nivel) / 32);
                    }
                }
                // 盖住角色吗？只有它某个部件在几格内才算。
                bool tapa = false;
                const bool cerca = yo && !original && ox1 >= cx - CELDAS_TAPA && ox0 <= cx + CELDAS_TAPA && oy1 >= cy - CELDAS_TAPA &&
                                   oy0 <= cy + CELDAS_TAPA;
                for (u32 k = 0; cerca && k < obj.cantidad && !tapa; ++k) {
                    const TileObjetoMapa& t = piezas[k];
                    int x = s->base_x + t.x / 2, y = s->base_y + t.y;
                    if (pieza_de_suelo(t) || std::abs(x - cx) > CELDAS_TAPA || std::abs(y - cy) > CELDAS_TAPA) continue;
                    const RegionAtlas& r = g.medio_tile(t.tile, (t.x & 1) != 0);
                    if (!r.valida()) continue;
                    float x0 = static_cast<float>(mundo_px(x, y) + ox) + ((t.x & 1) ? 24 : 0) + r.ox;
                    float y0 = static_cast<float>(mundo_py(x, y) + oy) + r.oy;
                    if (x0 >= cuerpo_x1 || x0 + r.w <= cuerpo_x0 || y0 >= cuerpo_y1 || y0 + r.h <= cuerpo_y0) continue;
                    float fila_pie = static_cast<float>(mundo_py(x, y) + t.base * 12.0) + 12.0f;
                    tapa = profundidad(fila_pie, ORDEN_PERSONAJE - 1 - std::min(62, static_cast<int>(t.base)), t.capa) > yo->profundidad;
                }
                a.jugador_tapado |= tapa;
                for (u32 k = 0; k < obj.cantidad; ++k) {
                    const TileObjetoMapa& t = piezas[k];
                    int x = s->base_x + t.x / 2, y = s->base_y + t.y;
                    if (std::abs(x - cx) > radio || std::abs(y - cy) > radio) continue;
                    float sx = static_cast<float>(mundo_px(x, y) + ox) + ((t.x & 1) ? 24 : 0);
                    float sy = static_cast<float>(mundo_py(x, y) + oy);
                    if (sx < -96 || sx > vi.w + 60 || sy < -96 || sy > vi.h + 80) continue;
                    if (pieza_de_suelo(t)) {
                        // 贴地的（阴影、沙）：画在砖上、按层与行，在所有立起来的东西之下（阴影也是：见 `en_sombra`）。
                        i32 fila = static_cast<i32>(mundo_py(x, y)) + (1 << 20);
                        u32 orden = (static_cast<u32>(t.capa + 1) << 21) | (static_cast<u32>(fila < 0 ? 0 : fila) & 0x1FFFFF);
                        g.gpu().dibujar_en(g.medio_tile(t.tile, (t.x & 1) != 0), sx, sy, clave_orden(CAPA_SUELO, orden), BLANCO,
                                           mezcla_tile(g, t.tile));
                        continue;
                    }
                    // 部件的脚（见 `mapa.h` 的 `COLUMNAS_BASE`）；同一条脚行里，高的部件在前，角色在后。
                    float fila_pie = static_cast<float>(mundo_py(x, y) + t.base * 12.0) + 12.0f;
                    const u32 prof = original ? clave_celda(sx, sy, t.capa, 12)
                                              : profundidad(fila_pie, ORDEN_PERSONAJE - 1 - std::min(62, static_cast<int>(t.base)), t.capa);
                    // 挡住的物体只画在角色前面的部分（屋顶、前墙）：内部与后墙仍不透明。
                    const bool delante = tapa && prof > yo->profundidad;
                    if (alfa_techo == 0) continue;
                    g.gpu().dibujar_en(g.medio_tile(t.tile, (t.x & 1) != 0), sx, sy, clave_orden(CAPA_MUNDO, prof),
                                       delante ? rgba(255, 255, 255, ALFA_TAPA) : alfa_techo != 255 ? rgba(255, 255, 255, alfa_techo) : BLANCO,
                                       mezcla_tile(g, t.tile));
                }
            }
        }
    }
}

// 标题按 x 居中，带它的颜色码（`\fX`）。
void dibujar_titulo(Graficos& g, std::string_view t, float x, float y, u64 clave, u32 normal, bool contorno = false) {
    const bool doble_byte = !es_utf8(t.data(), t.size());
    int ancho = 0;
    recorrer_codigos(t, normal, doble_byte, [&](std::string_view s, u32) { ancho += ancho_texto(s.data(), s.size()); });
    float cx = x - ancho / 2;
    recorrer_codigos(t, normal, doble_byte, [&](std::string_view s, u32 c) {
        cx += contorno ? g.texto_contorno(s, cx, y, clave, c) : g.texto_sombra(s, cx, y, clave, c);
    });
}

// 对象最后说的话，在其名字上方（最多 3 行居中）。去掉服务器加的 "名字: " / "<名字> "，因为名字已经在下面。私店消息（0x4ce3b0）：最多 80 字节；字节 0xff 结束一行并开始下一行，第 0 行在没有它时
// 按 40 字节截断，只保留两行。
void lineas_cartel_tienda(std::string_view t, std::string_view (&lineas)[2]) {
    t = t.substr(0, std::min<size_t>(t.size(), 80));
    const size_t ff = t.find('\xff');
    const size_t fin0 = std::min(ff, std::min<size_t>(t.size(), 40));
    lineas[0] = t.substr(0, fin0);
    std::string_view resto = t.substr(fin0 == ff ? fin0 + 1 : fin0);
    lineas[1] = resto.substr(0, std::min(resto.find('\xff'), std::min<size_t>(resto.size(), 40)));
}

// 原版气泡文本的过滤（0x41a9f0，被 0x41a600 调一次）：`\f` 与 `\b` 带 '0'..'d'、`\i` 带 '0'..'5' 的被去掉（3 字节）；其他反斜杠原样复制，于是 "\\f0f2..." 保留下
// 给懂代码的绘制用的 "\f2..."。
std::string_view filtrar_globo(std::string_view t, char* buf, size_t cap) {
    size_t n = 0;
    for (size_t i = 0; i < t.size() && n < cap; ++i) {
        if (t[i] == '\\' && i + 2 < t.size()) {
            const char c = t[i + 1], x = t[i + 2];
            if (((c == 'f' || c == 'b') && es_codigo_color(x)) || (c == 'i' && x >= '0' && x <= '5')) {
                i += 2;
                continue;
            }
        }
        buf[n++] = t[i];
    }
    return {buf, n};
}

void dibujar_globo(App& a, std::string_view t, float centro_x, float base_y, bool original = false, GloboChat* gl = nullptr, float foot_y = 0,
                   bool quitar_nombre = true) {
    if (t.empty()) return;
    char filtrado[256];
    if (original) t = filtrar_globo(t, filtrado, sizeof filtrado);
    size_t corte = std::min(t.find(": "), t.find("> "));
    if (quitar_nombre && corte != std::string_view::npos && corte < 40) t.remove_prefix(corte + 2);
    // 原版客户端（`S_Say` → 0x41a600）：无框每行 20 字符（6 px），有框 16；行距 12 px。
    const bool caja = a.cfg.globos_comic || (a.cfg.opciones_orig >> OPC_BUBBLE & 1);
    const int ANCHO = original ? (caja ? 96 : 120) : 160;
    constexpr int FILAS = 3;
    std::string_view filas[FILAS];
    int n = 0;
    while (!t.empty() && n < FILAS) {
        size_t c = bytes_que_caben(t.data(), t.size(), ANCHO);
        filas[n++] = t.substr(0, c);
        t.remove_prefix(c);
        while (!t.empty() && t[0] == ' ') t.remove_prefix(1);
    }
    // 原版矩形（S3EP1U 0x419e70 / 0x41a040，`docs/fork/RE_ROUND7.md` 第 1 节）：w = 最宽的对齐行按 6 px 格计，L 行；锚点 (ax, ay) = (屏幕 x +
    //  24, 精灵框顶 − 2)；底边在锚点。
    int rx0 = 0, ry0 = 0, desp = 0, volteado = 0;
    if (original) {
        int cells = 0;
        for (int i = 0; i < n; ++i) cells = std::max(cells, (ancho_texto(filas[i].data(), filas[i].size()) + 5) / 6);
        const int ax = static_cast<int>(centro_x), ay = static_cast<int>(base_y);
        const int half = 3 * cells + (caja ? 5 : 0);
        int left = ax - half, right = ax + half, top = ay - 12 * n - (caja ? 14 : 6), bottom = ay;
        int desp_x = half;  // [+0x394]：指针落在矩形里的位置（越过边界后仍跟着锚点）
        if (left < 0x30) {  // 0x419e70 的水平边界（左移 2 - left，与反汇编一致）
            const int d = 2 - left;
            left += d, right += d;
            desp_x -= d;
            if (desp_x < 8) return;  // 指针离左边界太近：丢弃
        } else if (right > 0x2b0) {
            const int d = right - 0x2b0;
            desp_x += d;
            if (desp_x > (right - left) - 9) return;
            left -= d, right -= d;
        }
        if (top < 0x30) {  // 被压到 sprite 下方（0x419f5e）：top = 框的下边（框 + 0x1c），flag +0x36a = 4
            const int h = bottom - top;
            top = static_cast<int>(foot_y), bottom = top + h;
            volteado = 1;
        }
        desp = desp_x;
        if (top < 0x30 || bottom >= 0x1c9) return;  // 已丢弃，从不显示
        if (gl) {
            gl->x0 = left, gl->x1 = right, gl->y0 = top, gl->y1 = bottom;
            if (!gl->revisado) {  // 新气泡：之前那些矩形严格重叠的气泡永久变灰
                gl->revisado = true;
                for (GloboChat& o : a.chat.globos)
                    if (&o != gl && o.id != 0 && o.con_rect && o.inicio < gl->inicio && o.x0 < gl->x1 && o.y0 < gl->y1 &&
                        gl->x0 < o.x1 && gl->y0 < o.y1)
                        o.gris = true;
            }
            gl->con_rect = true;
        }
        centro_x = static_cast<float>(left + right) / 2;
        rx0 = left, ry0 = top;
        // 文本起点 0x419d3e..：x = left（有框 + 5），y = top（有框 + 5）；倒置时指针下移 6（有框 4）。
        base_y = static_cast<float>(top + 12 * n);  // 文字行从矩形顶部开始（有边框时 +5）
    }
    const int paso = original ? 12 : 14;
    if (caja) {  // 选项 bubbleon（0x41a6c7）：气球边框；无填充时是圆角描边加尾巴；文字带阴影
        int ancho = 0;
        for (int i = 0; i < n; ++i) ancho = std::max(ancho, ancho_texto(filas[i].data(), filas[i].size()));
        const int pad = original ? 5 : 6;
        const int x0 = original ? rx0 : static_cast<int>(centro_x) - ancho / 2 - pad;
        const int w = original ? gl ? gl->x1 - gl->x0 : ancho + 2 * pad : ancho + 2 * pad;
        const int y0 = original ? ry0 : static_cast<int>(base_y) - 14 * n - 6;
        const int h = original ? 12 * n + 10 : 14 * n + 8;
        const int x1 = x0 + w - 1, y1 = y0 + h - 1, cx = static_cast<int>(centro_x);
        const u64 k = clave_orden(CAPA_EFECTOS, 1);
        const u32 borde = rgba(235, 235, 230, 230);
        Gpu& gpu = a.g->gpu();
        gpu.rectangulo(x0 + 3, y0, w - 6, 1, k, borde);  // 各边
        gpu.rectangulo(x0 + 3, y1, w - 6, 1, k, borde);
        gpu.rectangulo(x0, y0 + 3, 1, h - 6, k, borde);
        gpu.rectangulo(x1, y0 + 3, 1, h - 6, k, borde);
        auto punto = [&](int x, int y) { gpu.rectangulo(x, y, 1, 1, k, borde); };
        for (int d = 0; d < 3; ++d) {  // 圆角
            punto(x0 + 2 - d, y0 + d), punto(x1 - 2 + d, y0 + d);
            punto(x0 + 2 - d, y1 - d), punto(x1 - 2 + d, y1 - d);
        }
        punto(cx - 2, y1 + 1), punto(cx + 2, y1 + 1), punto(cx - 1, y1 + 2), punto(cx + 1, y1 + 2), punto(cx, y1 + 3);
    }
    const u32 color_txt = gl && gl->gris ? rgba(148, 148, 148) : rgba(255, 255, 254);
    if (original) {
        // 逐行 0x4334f0：所有行都从同一 x 开始（矩形内左对齐），行距 12 px，1 px 黑描边，气泡的颜色。
        const float tx = static_cast<float>(rx0 + (caja ? 5 : 0));
        const float ty = static_cast<float>(ry0 + (caja ? 5 : 0) + (volteado ? (caja ? 4 : 6) : 0));
        // 像 0x4334f0 一样理解代码：过滤后残留的 `\fX` 给气泡余下部分上色。
        const bool doble = !es_utf8(t.data(), t.size());
        u32 color_fila = color_txt;
        for (int i = 0; i < n; ++i) {
            float x = tx;
            recorrer_codigos(filas[i], color_fila, doble, [&](std::string_view tramo, u32 c) {
                x += a.g->texto_contorno(tramo, x, ty + 12.0f * static_cast<float>(i), clave_orden(CAPA_EFECTOS, 2), c);
                color_fila = c;
            });
        }
        if (!caja) {
            // 说话指针（0x419aeb / 0x419b7f）：9 x 5 的黑三角形上面叠 7 x 4 的气泡色，在文本下（朝下），或气泡被挤到精灵下面时在其上（朝上）。每像素 1 位，MSB 在前。
            const int px = rx0 + desp - 3, h = 12 * n + 6;
            static constexpr u8 FUERA_ABAJO[5][2] = {{0xff, 0x80}, {0x7f, 0x00}, {0x3e, 0x00}, {0x1c, 0x00}, {0x08, 0x00}};
            static constexpr u8 DENTRO_ABAJO[4] = {0xfe, 0x7c, 0x38, 0x10};
            const u64 kp = clave_orden(CAPA_EFECTOS, 1);
            Gpu& gpu = a.g->gpu();
            const int py = ry0;  // 矩形顶部；指针在下方（正常）或上方（反转）
            for (int f = 0; f < 5; ++f)
                for (int c = 0; c < 9; ++c) {
                    const int fila = volteado ? 4 - f : f;
                    if (FUERA_ABAJO[fila][c / 8] >> (7 - c % 8) & 1)
                        gpu.rectangulo(px + c, (volteado ? py : py + h - 5) + f, 1, 1, kp, rgba(0, 0, 0));
                }
            for (int f = 0; f < 4; ++f)
                for (int c = 0; c < 7; ++c)
                    if (DENTRO_ABAJO[volteado ? 3 - f : f] >> (7 - c) & 1)
                        gpu.rectangulo(px + c, (volteado ? py + 1 : py + h - 4) + f, 1, 1, clave_orden(CAPA_EFECTOS, 2), color_txt);
        }
        return;
    }
    for (int i = 0; i < n; ++i) {
        int w = ancho_texto(filas[i].data(), filas[i].size());
        a.g->texto_sombra(filas[i], centro_x - w / 2, base_y - paso * (n - i), clave_orden(CAPA_EFECTOS, 2), color_txt);
    }
}

// (x, y) 处一个血盟徽章（16 x 12）；首次见到某血盟就向服务器请求（`C_Clan`），除非徽章缓存（`Emblem.dat`）已有。
void dibujar_emblema(App& a, u32 clan, float x, float y) {
    Graficos& g = *a.g;
    const RegionAtlas& em = g.emblema(clan);
    if (em.valida()) {
        g.gpu().dibujar_en(em, x, y, clave_orden(CAPA_EFECTOS, 0));
    } else if (std::find(a.emblemas_pedidos.begin(), a.emblemas_pedidos.end(), clan) == a.emblemas_pedidos.end()) {
        a.emblemas_pedidos.push_back(clan);
        enviar(a, cmd::pedir_emblema(a.op, clan));
    }
}

// 当背包里有 "Ring of Sayha"（$431）时为真：exe 让使用者以 50 % 看到其他玩家的隐身身体（flag 0x40，FUN_004cc980）。exe 的条件：`S_Ability` 索引 3 在 1..3
//  之间、没有待处理的传送（已发选定目的地而传送还没发生）且戒指在背包里。l1j-en 从不发能力索引 3，所以那里是关的，同 exe。
bool tiene_anillo_sayha(const Inventario& inv) {
    for (Slot s = 0; s < inv.items.tamano(); ++s) {
        const std::string_view n = nombre_item(inv, s);
        for (std::string_view clave : {std::string_view("$431"), std::string_view("Ring of Sayha")})
            if (n.starts_with(clave) && (n.size() == clave.size() || n[clave.size()] == ' ' || n[clave.size()] == '('))
                return true;
    }
    return false;
}

// exe 的毒脉冲（flag 0x20）：按通道 out = s + ((L * c) >> 4)，c = (0, 4, 0) / 31，L = |12 − tick % 24| + 16，tick 50 ms。这里用精灵上一层
// 平面绿色的加色轮廓近似（exe 加到精灵自己的像素上；轮廓对每个不透明像素加同样的值）。
u32 pulso_veneno(u64 ahora) {
    const int tick = static_cast<int>((ahora / 50) % 24);
    const int nivel = std::abs(12 - tick) + 16;
    return rgba(0, static_cast<u8>(std::min(255, nivel * 4 * 255 / (16 * 31))), 0, 255);
}

void dibujar_personajes(App& a, u64 ahora, double ox, double oy) {
    Graficos& g = *a.g;
    TablaObjetos& o = a.mundo.objetos;
    const u8 habilidad3 = a.mundo.jugador.habilidad[3];
    const bool ve_invisibles = habilidad3 >= 1 && habilidad3 <= 3 && !a.destino.enviado && tiene_anillo_sayha(a.mundo.inventario);
    i32 yo_x = 0, yo_y = 0;
    {
        const Slot sy_ = o.buscar(a.mundo.jugador.id);
        if (sy_ != SIN_SLOT) {
            yo_x = o.col<O_X>()[sy_];
            yo_y = o.col<O_Y>()[sy_];
        }
    }
    const Vista vi = vista_mundo(a);
    const float mx = raton_mundo_x(a), my = raton_mundo_y(a);
    a.en_pantalla.clear();
    a.luces.clear();
    for (Slot s = 0; s < o.tamano(); ++s) {
        // 连续位置（绘制顺序、名字、气泡）与精灵绘制所在的格子：步的起点格，因为走路帧本身已带前进（见 `mundo.h`）。
        double fx, fy;
        posicion_interpolada(a.mundo, s, ahora, fx, fy);
        float sx = static_cast<float>(mundo_px(fx, fy) + ox), sy = static_cast<float>(mundo_py(fx, fy) + oy);
        const bool propio = o.ids()[s] == a.mundo.jugador.id;
        const int radio_luz = radio_de_luz(propio, o.col<O_LUZ>()[s]);
        auto fuera = [&](float mx, float my) { return sx < -mx || sx > vi.w + mx || sy < -my || sy > vi.h + my; };
        // 光的范围比精灵远：从脚下起最多 ±312×±156 px（半径 14）。
        if (radio_luz > 0 ? fuera(360, 200) : fuera(150, 150)) continue;
        // 精灵画在 (spr)，帧再叠加前进到 (vis)，那里是身体可见处。
        double vis_x, vis_y;
        posicion_visible(a.mundo, s, ahora, vis_x, vis_y);
        i32 cx0, cy0;
        origen_paso(a.mundo, s, ahora, cx0, cy0);
        double spr_x = cx0, spr_y = cy0;
        if (o.ids()[s] == a.mundo.jugador.id && !a.cfg.camara_a_saltos) {
            // 平滑相机：自己角色被偏移，让身体处在连续位置，也就是始终居中。
            spr_x += fx - vis_x;
            spr_y += fy - vis_y;
            vis_x = fx;
            vis_y = fy;
        }
        float px = static_cast<float>(mundo_px(spr_x, spr_y) + ox), py = static_cast<float>(mundo_py(spr_x, spr_y) + oy);
        // 可见身体与连续位置之间的垂直差（给名字用）。
        float desfase_y = static_cast<float>(mundo_py(vis_x, vis_y) + oy) - sy;
        // 名字与条锚点。相机跳格时（同原版）贴住可见身体，它随走路帧前进；否则跟随连续位置。
        float ex = sx;
        if (a.cfg.camara_a_saltos) {
            ex = static_cast<float>(mundo_px(vis_x, vis_y) + ox);
            desfase_y = 0;
        }
        // 脚：身体所在格菱形的中心（精灵锚点是其左上角 + (24, 12)）。
        if (radio_luz > 0) {
            a.luces.push_back({radio_luz, static_cast<float>(mundo_px(vis_x, vis_y) + ox) + 24,
                               static_cast<float>(mundo_py(vis_x, vis_y) + oy) + 12});
            if (propio) std::swap(a.luces.front(), a.luces.back());  // 700 的截断不会让它熄灭
        }
        if (fuera(150, 150)) continue;  // 发光但不绘制
        // 别人的隐身身体完全画不出来（无名字、无条、不可点击）除非有 Ring of Sayha。
        if ((o.col<O_FLAGS>()[s] & FLAG_INVISIBLE) && !propio && !ve_invisibles) continue;
        u32 prof = profundidad(static_cast<float>(mundo_py(fx, fy)) + 12.0f, ORDEN_PERSONAJE, 4);
        float celda_sx = 0, celda_sy = 0;  // 原版界面：身体格在屏幕上的角
        if (!a.cfg.ui_simple) {
            const int cx = static_cast<int>(std::lround(fx)), cy = static_cast<int>(std::lround(fy));
            celda_sx = static_cast<float>(mundo_px(cx, cy) + ox), celda_sy = static_cast<float>(mundo_py(cx, cy) + oy);
            prof = clave_celda(celda_sx, celda_sy, CAPA_CUERPO_ORIGINAL, 4);
        }
        // 身体的层：原版把 `.spr` 每个部件登记在自己的格子里（0x4b0350：脚部件在身体格第 18 层，上面的部件每层后退一行、每行 +4 层），所以后面一行的墙也能挡住头。本分支按 12 px 带画这一帧，
        // 每个带对应一层，用这些键。
        auto dibujar_cuerpo = [&](const RegionAtlas& r, GfxId archivo, u16 sub_p, u16 frame_p, bool partes, float x, float y, u32 extra,
                                  u32 col, Mezcla mz) {
            if (a.cfg.ui_simple) return g.gpu().dibujar_en(r, x, y, clave_orden(CAPA_MUNDO, prof + extra), col, mz);
            // `.spr` 自身的部件（0x4b0350）：合成帧中每个部件的矩形，带其格子的键（x 按半格，y 从身体格算起）与自己的层字节。
            bool pend = false;
            const ArchivoSpr* sp = partes ? g.archivo_spr(archivo, sub_p, pend) : nullptr;
            if (sp && frame_p < sp->frames.size() && sp->frames[frame_p].ntiles) {
                const FrameSpr& fr = sp->frames[frame_p];
                const int sc = static_cast<int>(r.escala_texel());
                for (u32 j = 0; j < fr.ntiles; ++j) {
                    const TileDeFrame& t = sp->tiles_frame[fr.primer_tile + j];
                    if (t.tile >= sp->tiles.size() || sp->tiles[t.tile].size() < 4) continue;
                    const Bytes d = sp->tiles[t.tile];
                    int cx_off, cy_off;
                    posicion_tile(t, cx_off, cy_off);
                    const int rx = cx_off + d[0] - r.ox, ry = cy_off + d[1] - r.oy;  // 在合成图里
                    const int x0 = std::max(0, rx), y0 = std::max(0, ry);
                    const int x1 = std::min(static_cast<int>(r.w), rx + d[2]), y1 = std::min(static_cast<int>(r.h), ry + d[3]);
                    if (x1 <= x0 || y1 <= y0) continue;
                    RegionAtlas parte = r;
                    parte.x = static_cast<u16>(r.x + x0 * sc);
                    parte.y = static_cast<u16>(r.y + y0 * sc);
                    parte.w = static_cast<u16>(x1 - x0);
                    parte.h = static_cast<u16>(y1 - y0);
                    parte.ox = static_cast<i16>(r.ox + x0);
                    parte.oy = static_cast<i16>(r.oy + y0);
                    const u32 clave = clave_celda(celda_sx + static_cast<float>(cx_off), celda_sy + static_cast<float>(cy_off), t.h, 4 + extra);
                    g.gpu().dibujar_en(parte, x, y, clave_orden(CAPA_MUNDO, clave), col, mz);
                }
                return;
            }
            // 在格子网格上的 24 x 12 块（每个半格一块，等于一个 `.spr` 部件的格子大小）。
            const float t = y + r.oy, b = t + r.h, l = x + r.ox, d = l + r.w, limite = celda_sy + 12.0f;
            const int sc = static_cast<int>(r.escala_texel());
            const int j0 = static_cast<int>(std::floor((l - celda_sx) / 24.0f)), j1 = static_cast<int>(std::ceil((d - celda_sx) / 24.0f));
            for (int k = 0; k < 16; ++k) {
                const float abajo = k == 0 ? b : limite - 12.0f * static_cast<float>(k - 1);
                const float arriba = std::max(t, limite - 12.0f * static_cast<float>(k));
                if (abajo <= t) break;
                const int corte_arriba = static_cast<int>(std::lround(arriba - t)), corte_abajo = static_cast<int>(std::lround(b - std::min(abajo, b)));
                if (corte_arriba + corte_abajo >= r.h) continue;
                for (int j = j0; j < j1; ++j) {
                    const float izq = std::max(l, celda_sx + 24.0f * static_cast<float>(j)), der = std::min(d, celda_sx + 24.0f * static_cast<float>(j + 1));
                    const int corte_izq = static_cast<int>(std::lround(izq - l)), corte_der = static_cast<int>(std::lround(d - der));
                    if (corte_izq + corte_der >= r.w) continue;
                    RegionAtlas bloque = r;
                    bloque.x = static_cast<u16>(r.x + corte_izq * sc);
                    bloque.w = static_cast<u16>(r.w - corte_izq - corte_der);
                    bloque.ox = static_cast<i16>(r.ox + corte_izq);
                    bloque.y = static_cast<u16>(r.y + corte_arriba * sc);
                    bloque.h = static_cast<u16>(r.h - corte_arriba - corte_abajo);
                    bloque.oy = static_cast<i16>(r.oy + corte_arriba);
                    const u32 clave = clave_celda(celda_sx + 24.0f * static_cast<float>(j), celda_sy - 12.0f * static_cast<float>(k),
                                                  CAPA_CUERPO_ORIGINAL + 4u * static_cast<u32>(k), 4 + extra);
                    g.gpu().dibujar_en(bloque, x, y, clave_orden(CAPA_MUNDO, clave), col, mz);
                }
            }
        };
        GfxId gfx = o.col<O_GFX>()[s];
        const AccionVisible acc = elegir_accion(a, s, ahora);
        const RangoAccion* r = acc.rango;
        float top = sy - 40, pie = sy;  // 脚：sprite 框的下边（框 + 0x1c），下压气泡就从这里开始
        float caja_x0 = ex, caja_x1 = ex + 48;  // sprite 框的矩形，左 / 右（exe 0x4cbf70）
        RegionAtlas rg;
        bool rg_pendiente = false;
        bool frame_vacio = false;  // .spr 存在但这一帧没有 tile：故意不画
        const FrameAccion* frame_cuerpo = nullptr;  // 给衣服各层用（属性 105）
        u16 sub_cuerpo = 0;
        // `pendiente()` 比较方向：在引用上查，复制到 `rg` 之前。
        u16 spr_sub = 0, spr_frame = 0;
        bool spr_partes = false;  // rg 正是这一帧（不是加载期间保留的上一帧）
        auto pedir_frame = [&](u16 sub_pedido, u16 frame) {
            const RegionAtlas& r = g.frame_sprite(a.sprites.gfx_archivos(gfx), sub_pedido, frame);
            rg_pendiente = g.pendiente(r);
            rg = r;
            spr_sub = sub_pedido, spr_frame = frame, spr_partes = !rg_pendiente && rg.valida();
            if (s >= a.last_frames.size()) return;  // 跟踪的对象比实际多：没有回退
            App::LastFrame& last = a.last_frames[s];
            if (!rg_pendiente) {
                if (rg.valida()) last = {o.ids()[s], rg};
            } else if (last.id == o.ids()[s] && last.region.valida()) {
                rg = last.region;  // 加载完成前保留上一帧
                rg_pendiente = false;
            }
        };
        if (r) {
            bool termino = false;
            bool camina = !acc.puntual && acc.bucle && caminando(a.mundo, s, ahora);
            // 0x4cda90 的帧长因子（走路除外，走路跟步时长）：haste、减速、brave、wafer、第三加速器、Triple Arrow、一击半血与尾巴恢复（`ritmo_de`）。
            u64 transcurrido = ahora - acc.inicio;
            if (!camina) {
                const Ritmo rt = ritmo_de(a.mundo, s, acc.accion);
                transcurrido = transcurrido * rt.den / rt.num;
            }
            const FrameAccion* f =
                &a.sprites.frame_en(*r, transcurrido, termino, camina ? o.col<O_DURMOV>()[s] : 0, acc.bucle);
            if (termino && acc.puntual) o.col<O_ACCION>()[s] = 0xFF;  // 一次性动作结束
            sonido_de_frame(a, o.col<O_SONIDO>()[s], *f, vis_x, vis_y, ahora, false, o.col<O_DIR>()[s]);
            u16 sub = static_cast<u16>(f->sub + (r->direccional ? o.col<O_DIR>()[s] : 0));
            frame_cuerpo = f;
            sub_cuerpo = sub;
            i16 sombra = a.sprites.sombra(gfx);
            if (sombra >= 0)
                g.gpu().dibujar_en(g.frame_sprite(static_cast<GfxId>(sombra), sub, f->frame), px, py,
                                   clave_orden(CAPA_MUNDO, prof - 1), rgba(255, 255, 255, 160));
            pedir_frame(sub, f->frame);
            // 没有 tile 的帧（地下的地鼠、走路动作）不是缺精灵。
            if (!rg.valida() && !rg_pendiente) {
                char nombre[32];
                std::snprintf(nombre, sizeof nombre, "%u-%u.spr", static_cast<unsigned>(a.sprites.gfx_archivos(gfx)), static_cast<unsigned>(sub));
                frame_vacio = !a.rec.sprite(nombre).empty();
            }
        } else {
            // 表里没有动作（比如地上物品）：`N-0.spr` 的第一帧。表里没有行的 gfx（更新的怪物）每个子组仍有 8 个朝向：第 0 组按朝向。
            const u16 sub_dir = TablaSprites::sub_sin_fila(o.col<O_DIR>()[s]);
            pedir_frame(sub_dir, 0);
            if (sub_dir != 0 && !rg.valida() && !rg_pendiente) pedir_frame(0, 0);  // 地面物件：只画 "-0"
        }
        bool bajo_puntero = false;
        if (rg.valida()) {
            // `.spr` 的锚点是格子的左上角（用探索者标定：脚落在菱形中心）。
            u32 color = BLANCO;
            if (a.cfg.sombra_personajes && en_sombra(a, static_cast<int>(std::lround(vis_x)), static_cast<int>(std::lround(vis_y))))
                color = rgba(LUZ_EN_SOMBRA, LUZ_EN_SOMBRA, LUZ_EN_SOMBRA);
            // 冰冻：蓝灰色（`S_Poison` 与 `S_CharPack` 的标记）。毒是一层脉动覆盖，画在身体之后。
            if (o.col<O_FLAGS>()[s] & FLAG_CONGELADO) color = rgba(150, 160, 185);
            // 隐身（`S_Invis`，flag 0x100 / 0x40）：自己的身体 50 %；别人的只有带 Ring of Sayha，否则隐藏。
            const bool invisible = o.col<O_FLAGS>()[s] & FLAG_INVISIBLE;
            if (invisible) color = (color & 0x00FFFFFFu) | (127u << 24);
            // 属性 100：本机玩家在其某个矩形里时，物体半透明（50%）。
            if (!propio && a.sprites.tiene_transparencia(gfx) &&
                a.sprites.dentro_transparencia(gfx, yo_x - o.col<O_X>()[s], yo_y - o.col<O_Y>()[s]))
                color = (color & 0x00FFFFFFu) | (((color >> 24) / 2) << 24);
            // 属性 104（火、火盆、法术体：屏幕坐标；标志 0x2：隐藏；0x1：50%…）。
            {
                u32 color_cuerpo = color;
                Mezcla mezcla_cuerpo = Mezcla::NORMAL;
                if (preparar_mezcla(a.sprites, gfx, color_cuerpo, mezcla_cuerpo)) {
                    const GfxId archivo = a.sprites.gfx_archivos(gfx);
                    dibujar_cuerpo(rg, archivo, spr_sub, spr_frame, spr_partes, px, py, 0, color_cuerpo, mezcla_cuerpo);
                    if ((o.col<O_FLAGS>()[s] & FLAG_VENENO) && mezcla_cuerpo == Mezcla::NORMAL)
                        dibujar_cuerpo(rg, archivo, spr_sub, spr_frame, spr_partes, px, py, 4, (pulso_veneno(ahora) & 0x00FFFFFFu) | (color_cuerpo & 0xFF000000u),
                                       Mezcla::SILUETA_ADITIVA);
                }
            }
            // 衣服（属性 105）：在身体之后，同一子精灵与帧，各自带自己的属性 104。同 exe（0x4cbc50），某层文件缺就一层都不画。
            if (const auto ropa = a.sprites.ropa(gfx); frame_cuerpo && !ropa.empty()) {
                RegionAtlas capas[3];  // 第 5-7 个子层叠在身体（4）之上
                GfxId gfx_capa[3];
                size_t n = 0;
                bool todas = true;
                for (GfxId c : ropa) {
                    if (n == std::size(capas)) break;
                    const RegionAtlas& rc = g.frame_sprite(c, sub_cuerpo, frame_cuerpo->frame);
                    if (g.pendiente(rc)) continue;  // 还在加载：这一帧跳过
                    if (!rc.valida()) {
                        char nombre[32];
                        std::snprintf(nombre, sizeof nombre, "%u-%u.spr", static_cast<unsigned>(c), static_cast<unsigned>(sub_cuerpo));
                        if (a.rec.sprite(nombre).empty()) todas = false;
                        continue;
                    }
                    gfx_capa[n] = c;
                    capas[n++] = rc;
                }
                if (todas)
                    for (size_t i = 0; i < n; ++i) {
                        u32 color_capa = color;
                        Mezcla mezcla_capa = Mezcla::NORMAL;
                        if (!preparar_mezcla(a.sprites, gfx_capa[i], color_capa, mezcla_capa)) continue;
                        dibujar_cuerpo(capas[i], gfx_capa[i], sub_cuerpo, frame_cuerpo->frame, true, px, py, 1 + static_cast<u32>(i), color_capa,
                                       mezcla_capa);
                    }
            }
            // 被地图物体遮住：它的剪影也画在最上面（几层半透明叠起来几乎把他藏住）。
            if (a.cfg.ui_simple && o.ids()[s] == a.mundo.jugador.id && a.mundo.jugador.ceguera)  // 失明：只看得见自己
                g.gpu().dibujar_en(rg, px, py, clave_orden(CAPA_EFECTOS, PROF_CEGUERA + 1), color);
            else if (a.jugador_tapado && o.ids()[s] == a.mundo.jugador.id)
                // 下雨时压在其余之上
                g.gpu().dibujar_en(rg, px, py, clave_orden(CAPA_MUNDO, 0xFFFFFFFEu), rgba(255, 255, 255, ALFA_SILUETA));
            top = py + rg.oy - desfase_y;
            caja_x0 = px + rg.ox;
            caja_x1 = caja_x0 + rg.w;
            pie = top + rg.h;
            const float x0 = px + rg.ox, y0 = py + rg.oy, x1 = x0 + rg.w, y1 = y0 + rg.h;
            bajo_puntero = mx >= x0 && mx < x1 && my >= y0 && my < y1;
            a.en_pantalla.push_back({o.ids()[s], x0, y0, x1, y1, prof, 0});  // 尸体也一样：指针落在上面显示 10
        } else {
            // 没有精灵：画一个身体大小的方块，可点选。精灵还在载入（或图集没位置）时不可见；真缺就是洋红。
            const float x0 = static_cast<float>(mundo_px(vis_x, vis_y) + ox) + 12, y0 = static_cast<float>(mundo_py(vis_x, vis_y) + oy) - 22;
            const float x1 = x0 + 24, y1 = y0 + 36;
            // 载入中（一两帧）什么都不画，同原版：不然每个精灵出现时绿色方块会闪。仍可用点击选中。缺就洋红。
            if (!rg_pendiente && !frame_vacio)
                g.gpu().rectangulo(static_cast<int>(x0), static_cast<int>(y0), 24, 36, clave_orden(CAPA_MUNDO, prof), rgba(255, 0, 255, 170));
            top = y0;
            caja_x0 = x0;
            caja_x1 = x1;
            pie = y0 + 36;
            bajo_puntero = mx >= x0 && mx < x1 && my >= y0 && my < y1;
            a.en_pantalla.push_back({o.ids()[s], x0, y0, x1, y1, prof, static_cast<u8>(rg_pendiente ? 1 : frame_vacio ? 0 : 2)});
        }
        // 只缩放地图时，头顶的东西（条、名字、称号、气泡、伤害）按界面尺寸画以便好读：锚点换成界面坐标，GPU 不再缩放它。
        const float z = g.gpu().zoom_mundo();
        if (z != 1.0f) {
            sx = (sx + 24) * z - 24;
            ex = (ex + 24) * z - 24;
            caja_x0 *= z;
            caja_x1 *= z;
            sy *= z;
            top *= z;
            pie *= z;
            g.gpu().sin_zoom_mundo(true);
        }
        const float top_sprite = top;
        // 服务器给了就画血条（`S_HpMeter`：组与宠物；`S_CharPack` 的 % 在 L1J-JP 里对怪物是 0xFF）与名字；攻击目标黄色。
        const bool soy_yo = o.ids()[s] == a.mundo.jugador.id;
        const u8 hp = o.col<O_HP>()[s];
        // 尸体没有条：exe 把死的怪物归为 2（0x4cdd30），只有 0xa 类有条（0x467856）。
        if (hp <= 100 && !soy_yo && o.col<O_ESTADO>()[s] != ESTADO_MUERTO) {
            if (a.cfg.ui_simple) {
                overhead_bar(g, static_cast<int>(ex) + 2, static_cast<int>(top) - 7, IMG_OVERHEAD_HP, hp, 100);
                top -= 8;
            } else {  // exe 0x466c43：在框的矩形居中（x = l + (r - l) / 2 - 21），y = top - 4；名字不移动
                const int izq = static_cast<int>(caja_x0), der = static_cast<int>(caja_x1);
                overhead_bar(g, izq + (der - izq) / 2 - 21, static_cast<int>(top) - 4, IMG_OVERHEAD_HP, hp, 100);
            }
        }
        // 自己的 HP/MP 条（选项）：角色头上两条细条，真实数值。
        if (soy_yo && a.cfg.barra_personaje) {
            const EstadoJugador& j = a.mundo.jugador;
            // 同原版：HP 在上、MP 紧贴其下，共享边框。
            if (a.cfg.ui_simple) {
                overhead_bar(g, static_cast<int>(ex) + 2, static_cast<int>(top) - 11, IMG_OVERHEAD_HP, j.hp, j.hp_max);
                overhead_bar(g, static_cast<int>(ex) + 2, static_cast<int>(top) - 7, IMG_OVERHEAD_MP, j.mp, j.mp_max);
                top -= 12;
            } else {  // exe 0x466ddb：在格子左边，HP 在 top - 12、MP 在 top - 8；名字不移动
                overhead_bar(g, static_cast<int>(ex), static_cast<int>(top) - 12, IMG_OVERHEAD_HP, j.hp, j.hp_max);
                overhead_bar(g, static_cast<int>(ex), static_cast<int>(top) - 8, IMG_OVERHEAD_MP, j.mp, j.mp_max);
            }
        }
        // 漂浮战斗文字（选项）：受到的伤害 / "Miss"，上浮并淡出（`DUR_COMBATE`）。
        if (soy_yo && a.n_textos_combate) {
            u8 w = 0;
            for (u8 i = 0; i < a.n_textos_combate; ++i) {
                App::TextoCombate& f = a.textos_combate[i];
                u64 dt = ahora - f.t0;
                if (dt >= DUR_COMBATE) continue;  // 过期：直接移出，不留空
                std::string_view tx(f.t);
                int tw = ancho_texto(f.t, tx.size());
                // 从名字/条上方开始，上浮 26 px 并淡出。
                float ty = sy - 66 - static_cast<float>(dt) / DUR_COMBATE * 26.0f;
                u8 alfa = static_cast<u8>(255 * (1.0 - static_cast<double>(dt) / DUR_COMBATE));
                g.texto_sombra(tx, ex + 24 - tw / 2, ty, clave_orden(CAPA_EFECTOS, 3), rgba(f.r, f.g, f.b, alfa));
                if (w != i) a.textos_combate[w] = f;
                ++w;
            }
            a.n_textos_combate = w;
        }
        // 名字里任何位置的 "$N" 都解出（"$4 (85)" 是 "Adena (85)"）。地上物品只在指针在上时显示，免得挡住地图。
        char nombre_buf[128];
        std::string_view nombre(nombre_buf, expandir_desc(a.desc, texto(a.mundo, o.col<O_NOMBRE>()[s]), nombre_buf,
                                                          sizeof nombre_buf));
        if (a.sprites.tipo(gfx) == TIPO_ITEM && !bajo_puntero) nombre = {};
        // 原版面板：只标注指针下的与攻击目标。
        if (!a.cfg.ui_simple && !bajo_puntero) nombre = {};
        // 带称号的 NPC：名字以 "Merchant^Nombre" 到达；在正常名字上方显示 "[Merchant]"（同角色称号那条带，更低一点）。
        char titulo_npc_buf[64] = "";
        std::string_view titulo_npc;
        if (auto p = nombre.find('^'); p != std::string_view::npos) {
            int n = std::snprintf(titulo_npc_buf, sizeof titulo_npc_buf, "[%.*s]", static_cast<int>(p), nombre.data());
            titulo_npc = {titulo_npc_buf, std::min(static_cast<size_t>(n), sizeof titulo_npc_buf - 1)};
            nombre = nombre.substr(p + 1);
        }
        if (!nombre.empty()) {
            // 名字与称号走 exe 懂代码的文本绘制（0x4334f0）：`\fX` 颜色，隐藏代码不占位置。
            const bool nombre_doble = !es_utf8(nombre.data(), nombre.size());
            int w = 0;
            recorrer_codigos(nombre, 0, nombre_doble, [&](std::string_view t, u32) { w += ancho_texto(t.data(), t.size()); });
            // 角色（自己有名字；NPC 与怪物以 "$N" 到达）按阵营：守法蓝色、 chaotic 红色、中立白色；PK 期间粉色（`S_PinkName`）。怪物按相对玩家等级（`nivel_relativo`）
            // 。
            const bool personaje = !texto(a.mundo, o.col<O_NOMBRE>()[s]).empty() && texto(a.mundo, o.col<O_NOMBRE>()[s])[0] != '$';
            u32 color = a.cfg.ui_simple ? rgba(200, 220, 255) : BLANCO;
            u32 contorno_nivel = 0;  // 原版界面：怪物等级区间是 1 px 描边，不是填充
            // 原版：所有对象的名字颜色都出自其合法性值（0x4cc140，创建时在 0x4cccb6 设定），含 NPC 与怪物；活着的怪物还带下面的等级段外框。
            if (personaje || !a.cfg.ui_simple) color = ahora < o.col<O_ROSA>()[s] ? rgb555(0x767d) : color_alineamiento(o.col<O_LEGAL>()[s]);
            // 等级段只给活着的怪物：exe 给死的类别 2，不是 0xa（0x4cdd30、0x467856）。
            if (!personaje && o.col<O_NIVEL>()[s] && a.mundo.jugador.nivel && tipo_objeto(a, s) == TIPO_MONSTRUO &&
                     o.col<O_ESTADO>()[s] != ESTADO_MUERTO) {
                static const u32 COLORES[] = {rgba(240, 240, 240), rgba(120, 230, 120), rgba(255, 215, 80), rgba(255, 90, 80)};
                if (a.cfg.ui_simple) color = COLORES[static_cast<int>(nivel_relativo(o.col<O_NIVEL>()[s], a.mundo.jugador.nivel))];
                else contorno_nivel = color_nivel_original(o.col<O_NIVEL>()[s], a.mundo.jugador.nivel);
            }
            if (a.cfg.ui_simple && o.ids()[s] == a.objetivo) color = rgba(255, 230, 90);
            // 名字上方的称号：NPC 的（"Merchant^..."）或角色的（`O_TITULO`）。
            const std::string_view titulo = !titulo_npc.empty()                  ? titulo_npc
                                            : personaje || o.col<O_MASCOTA>()[s] ? texto(a.mundo, o.col<O_TITULO>()[s])
                                                                                 : std::string_view{};
            const bool con_clan = o.col<O_CLAN>()[s] != 0;
            float nombre_x = ex + 24 - w / 2, nombre_y = top - 14, emblema_x = nombre_x - 19, emblema_y = top - 14;
            float titulo_cx = ex + 24, titulo_y = top - 28;
            if (!a.cfg.ui_simple) {
                // 指针下对象的标签框（exe 0x4cc030）：高 14 px（带称号 27）在精灵矩形上方，顶上会出屏就移到下面；宽 max(名字, 称号) + 2，有徽章再 + 18，以精灵矩形居中（自己：
                // 在格子里），且在屏内。名字在框顶 − 3（有称号时 +13），有徽章右移 10；徽章在名字左 20、再上 1 px；称号在框顶 − 3（0x4676bb..0x46758e）。条不会把它往上顶。
                int wt = 0;
                if (!titulo.empty()) {
                    const bool doble = !es_utf8(titulo.data(), titulo.size());
                    recorrer_codigos(titulo, 0, doble, [&](std::string_view t, u32) { wt += ancho_texto(t.data(), t.size()); });
                }
                const float alto = titulo.empty() ? 14.0f : 27.0f;
                float caja_y = top_sprite - alto;
                if (caja_y <= 0) caja_y = pie + 1;
                const float ancho = static_cast<float>(std::max(w, wt) + 2 + (con_clan ? 18 : 0));
                const float centro = soy_yo ? ex + 24 : (caja_x0 + caja_x1) / 2;
                const float l = std::clamp(centro - ancho / 2, 0.0f, std::max(0.0f, static_cast<float>(a.gpu.ancho()) - ancho));
                nombre_x = l + (ancho - static_cast<float>(w)) / 2 + (con_clan ? 10.0f : 0.0f);
                nombre_y = caja_y - 3 + (titulo.empty() ? 0.0f : 13.0f);
                emblema_x = nombre_x - 20;
                emblema_y = nombre_y - 1;
                titulo_cx = l + ancho / 2;
                titulo_y = caja_y - 3;
            }
            if (a.cfg.ui_simple) g.texto_sombra(nombre, nombre_x, nombre_y, clave_orden(CAPA_EFECTOS, 0), color);
            else {
                float x = nombre_x;
                recorrer_codigos(nombre, color, nombre_doble, [&](std::string_view t, u32 c) {
                    x += g.texto_nombre(t, x, nombre_y, clave_orden(CAPA_EFECTOS, 0), c, contorno_nivel);
                });
            }
            if (const Vendedor* v = vendedor(a, o.ids()[s]); a.cfg.ui_simple && v && !v->titulo.empty()) {  // 商店标题
                dibujar_titulo(g, v->titulo, ex + 24, top - 28, clave_orden(CAPA_EFECTOS, 1), rgba(255, 220, 130));
            }
            // 被 True Target 标记：名字上方一个标记与消息。
            if (o.ids()[s] == a.marca_objetivo) {
                const int wm = ancho_texto(a.marca_texto.data(), a.marca_texto.size());
                g.texto_sombra("V", ex + 24 - 3, top - 28, clave_orden(CAPA_EFECTOS, 0), rgba(255, 80, 60));
                if (wm) g.texto_sombra(a.marca_texto, ex + 24 - wm / 2, top - 42, clave_orden(CAPA_EFECTOS, 0), rgba(255, 160, 140));
            }
            // 城堡主人：左边一个王冠（有徽章则在徽章左）。
            if (castillo_de(a, o.ids()[s]))
                dibujar_corona(g, ex + 24 - w / 2 - (o.col<O_CLAN>()[s] ? 19 : 0) - 16, top - 12, clave_orden(CAPA_EFECTOS, 0));
            // 血盟徽章在名字左边（每个血盟请求一次）。
            if (con_clan) dibujar_emblema(a, o.col<O_CLAN>()[s], emblema_x, emblema_y);
            top -= 14;
            if (!titulo.empty()) {
                // 原版：颜色同名字（两者都取 [obj+0x2c]，0x46778e / 0x467a11）；称号的 `\f` 代码替换它。
                dibujar_titulo(g, titulo, titulo_cx, titulo_y, clave_orden(CAPA_EFECTOS, 0), a.cfg.ui_simple ? rgba(230, 200, 130) : color,
                               !a.cfg.ui_simple);
                top -= 14;
            }
        }
        // 没有名字标签时徽章浮在头顶（0x462d60）：格子锚点 + (17, −52)。
        if (nombre.empty() && o.col<O_CLAN>()[s] && !(o.col<O_FLAGS>()[s] & FLAG_INVISIBLE)) {
            const float ay = a.cfg.camara_a_saltos ? static_cast<float>(mundo_py(vis_x, vis_y) + oy) * z : sy;
            dibujar_emblema(a, o.col<O_CLAN>()[s], ex + 17, ay - 52);
        }
        // `checkbmp`：被检查的位图在角色上浮 10 秒（0x4669d1）。
        if (soy_yo && ahora < a.t_vista_emblema) {
            const float ay = a.cfg.camara_a_saltos ? static_cast<float>(mundo_py(vis_x, vis_y) + oy) * z : sy;
            const RegionAtlas& em = g.emblema(Graficos::CLAN_VISTA);
            if (em.valida()) g.gpu().dibujar_en(em, ex - 32, ay - 86, clave_orden(CAPA_EFECTOS, 0));
        }
        if (a.cfg.ui_simple) dibujar_globo(a, a.chat.globo(o.ids()[s], ahora), ex + 24, top);
        else if (const std::string_view dicho = a.chat.globo(o.ids()[s], ahora, soy_yo ? 5000 : 8000); !dicho.empty())
            // 原版：别人 8 秒，自己 5 秒（0x41a530），锚在精灵顶部。
            dibujar_globo(a, dicho, ex + 24, top_sprite - 2, true, a.chat.globo_activo(o.ids()[s], ahora, soy_yo ? 5000 : 8000), pie);
        else if (const Vendedor* v = vendedor(a, o.ids()[s]); v && !v->titulo.empty()) {
            // 私店招牌（0x487140 → 0x4ce3b0、0x41a400）：最多两行，只在自己角色上或市场地图 340 / 350 / 360 / 370 里当气泡，每 5 秒换行（空的第二行跳过）。本分支加
            // ：地图 800，更新服务器的市场（2009 的 exe 里没有）。
            const MapId m = a.mundo.mapa;
            if (soy_yo || m == 340 || m == 350 || m == 360 || m == 370 || m == 800) {
                std::string_view lineas[2];
                lineas_cartel_tienda(v->titulo, lineas);
                const std::string_view linea = !lineas[1].empty() && (ahora / 5000) % 2 ? lineas[1] : lineas[0];
                dibujar_globo(a, linea, ex + 24, top_sprite - 2, true, nullptr, pie, false);
            }
        }
        g.gpu().sin_zoom_mundo(false);
    }
}

// 法术图形（`Mundo::efectos`）：gfx 的动作 0 播一次，在对象上或格子上；弹道飞行期间循环。排序同站在那格的静止角色，比他略高。
void dibujar_efectos(App& a, u64 ahora, double ox, double oy) {
    Graficos& g = *a.g;
    Mundo& m = a.mundo;
    for (EfectoVisual& ef : m.efectos) {
        if (ef.gfx == 0 || ahora < ef.inicio) continue;
        const RangoAccion* r = a.sprites.accion(ef.gfx, 0);
        if (!r) {
            ef.gfx = 0;
            continue;
        }
        const u64 t = ahora - ef.inicio;
        double x = ef.x0, y = ef.y0;
        bool termino = false;
        const FrameAccion* f;
        if (ef.vuelo_ms) {
            if (t >= ef.vuelo_ms) {
                // 到达：接链式图形（爆炸），在目标格。
                EfectoVisual sig;
                sig.gfx = a.sprites.siguiente(ef.gfx);
                sig.x0 = sig.x1 = ef.x1;
                sig.y0 = sig.y1 = ef.y1;
                sig.inicio = ef.inicio + ef.vuelo_ms;
                ef.gfx = 0;
                if (sig.gfx) agregar_efecto(m, sig);
                continue;
            }
            double k = static_cast<double>(t) / ef.vuelo_ms;
            x = ef.x0 + (ef.x1 - ef.x0) * k;
            y = ef.y0 + (ef.y1 - ef.y0) * k;
            f = &a.sprites.frame_en(*r, t, termino, 0, true);
        } else {
            f = &a.sprites.frame_en(*r, t, termino, 0, false);
            if (termino) {
                ef.gfx = 0;
                continue;
            }
            if (ef.objeto) {
                Slot s = m.objetos.buscar(ef.objeto);
                if (s == SIN_SLOT) {
                    ef.gfx = 0;
                    continue;
                }
                posicion_visible(m, s, ahora, x, y);
            }
        }
        sonido_de_frame(a, ef.sonido, *f, x, y, ahora, true);
        // 闪光：从它的发射帧到结束，效果保持最大亮度（0x450650 / 0x450970）。
        if (ef.flash && f - &a.sprites.frame_en(*r, 0, termino, 0, false) >= (ef.flash == 1 ? 2 : 1)) a.flash_luz_frame = a.frame;
        u16 sub = static_cast<u16>(f->sub + (r->direccional ? ef.dir : 0));
        const RegionAtlas& rg = g.frame_sprite(a.sprites.gfx_archivos(ef.gfx), sub, f->frame);
        float px = static_cast<float>(mundo_px(x, y) + ox), py = static_cast<float>(mundo_py(x, y) + oy);
        u32 color_ef = BLANCO;
        Mezcla mezcla_ef = Mezcla::NORMAL;
        if (!preparar_mezcla(a.sprites, ef.gfx, color_ef, mezcla_ef)) continue;
        const u32 prof_ef = a.cfg.ui_simple ? profundidad(static_cast<float>(mundo_py(x, y)) + 12.0f, ORDEN_PERSONAJE, 6)
                                            : clave_celda(px, py, CAPA_CUERPO_ORIGINAL, 6);
        g.gpu().dibujar_en(rg, px, py, clave_orden(CAPA_MUNDO, prof_ef),
                           color_ef, mezcla_ef);
    }
}

// 地图的固定效果（`.s32` 第 8 层，`SegmentoMapa::efectos`）：精灵在其格子里循环，排序同站在那的静止角色，其光（`luz_efecto_mapa`）从菱形中心发出，同物体。在 `dibujar_p
// ersonajes` 之后（它清空 `a.luces`）。
void dibujar_efectos_mapa(App& a, u64 ahora, double ox, double oy) {
    Graficos& g = *a.g;
    const Vista vi = vista_mundo(a);
    for (const SegmentoMapa& seg : a.mundo.segmentos)
        for (const EfectoMapa& e : seg.efectos) {
            const float px = static_cast<float>(mundo_px(e.x, e.y) + ox), py = static_cast<float>(mundo_py(e.x, e.y) + oy);
            auto fuera = [&](float mx, float my) { return px < -mx || px > vi.w + mx || py < -my || py > vi.h + my; };
            if (const int radio = luz_efecto_mapa(e.gfx); radio > 0 && !fuera(360, 200)) a.luces.push_back({radio, px + 24, py + 12});
            if (fuera(150, 150)) continue;
            const RangoAccion* r = a.sprites.accion(e.gfx, ACC_QUIETO);
            if (!r) r = a.sprites.accion(e.gfx, ACC_CAMINAR);
            if (!r) continue;
            bool termino = false;
            const FrameAccion& f = a.sprites.frame_en(*r, ahora, termino, 0, true);
            u32 color = BLANCO;
            Mezcla mezcla = Mezcla::NORMAL;
            if (!preparar_mezcla(a.sprites, e.gfx, color, mezcla)) continue;
            const RegionAtlas& rg = g.frame_sprite(a.sprites.gfx_archivos(e.gfx), f.sub, f.frame);
            const u32 prof = a.cfg.ui_simple ? profundidad(static_cast<float>(mundo_py(e.x, e.y)) + 12.0f, ORDEN_PERSONAJE, 6)
                                             : clave_celda(px, py, CAPA_CUERPO_ORIGINAL, 6);
            g.gpu().dibujar_en(rg, px, py, clave_orden(CAPA_MUNDO, prof), color, mezcla);
        }
}

}  // 匿名命名空间结束

// 自己的钓浮（`pesca_ui.cpp`）：gfx 6299，咬钩 6385，在其格子上循环。
void dibujar_pesca(App& a, u64 ahora, double ox, double oy) {
    const App::Pesca& p = a.pesca;
    if (!p.activa) return;
    const GfxId gfx = p.picada ? 6385 : 6299;
    const RangoAccion* r = a.sprites.accion(gfx, 0);
    if (!r) return;
    bool termino = false;
    const FrameAccion& f = a.sprites.frame_en(*r, ahora - p.inicio, termino, 0, true);
    const RegionAtlas& rg = a.g->frame_sprite(a.sprites.gfx_archivos(gfx), f.sub, f.frame);
    const float px = static_cast<float>(mundo_px(p.x, p.y) + ox), py = static_cast<float>(mundo_py(p.x, p.y) + oy);
    u32 color = BLANCO;
    Mezcla mezcla = Mezcla::NORMAL;
    if (!preparar_mezcla(a.sprites, gfx, color, mezcla)) return;
    a.g->gpu().dibujar_en(rg, px, py, clave_orden(CAPA_MUNDO, clave_celda(px, py, 18, 6)), color, mezcla);
}

namespace {

int direccion_hacia(int dx, int dy) {
    double ang = std::atan2(dy * 2.0, static_cast<double>(dx));  // 反解等距压缩
    int paso = static_cast<int>(std::lround(ang / (3.14159265358979 / 4)));
    return ((3 + paso) % 8 + 8) % 8;
}

int direccion_teclas(const EntradaFrame& e) {
    if (e.arriba && e.derecha) return 2;
    if (e.arriba && e.izquierda) return 0;
    if (e.abajo && e.derecha) return 4;
    if (e.abajo && e.izquierda) return 6;
    if (e.arriba) return 1;
    if (e.abajo) return 5;
    if (e.derecha) return 3;
    if (e.izquierda) return 7;
    return -1;
}

// 攻击目标（相邻或带弓远距离）：自己的动画立即开始（服务器回显不重启它，见 `Ev::ATAQUE`），到结束前不再攻击。箭由回显画（`S_UseArrowSkill` 带其图形与格子：见 `mundo.cpp`）。
void atacar(App& a, Slot yo, Slot obj, u64 ahora) {
    TablaObjetos& o = a.mundo.objetos;
    int dir = direccion_de(o.col<O_X>()[obj] - o.col<O_X>()[yo], o.col<O_Y>()[obj] - o.col<O_Y>()[yo]);
    if (dir >= 0) o.col<O_DIR>()[yo] = static_cast<u8>(dir);
    enviar(a, cmd::atacar(a.op, o.ids()[obj], o.col<O_X>()[obj], o.col<O_Y>()[obj]));
    combate_musica(a, obj, ahora);
    GfxId gfx = o.col<O_GFX>()[yo];
    // 攻击补偿（可选、现场）：不等服务器回显就显示打击——自己的挥击与目标的受击在其命中帧——让高延迟下战斗感觉即时。可能在不中或射程外"打错"；服务器纠正（`mundo.cpp` 不重启进行中的受击）。关闭：动画等回显（同
    // 原版）。超重：服务器拒绝（消息 110）且从不回显，所以也没有本地挥击。任一方在安全区时不打角色：服务器拒绝那次攻击且从不回显，所以原版（总等回显）什么都不显示。
    const bool pvp_seguro = tipo_objeto(a, obj) == TIPO_PERSONAJE &&
                            (tipo_zona_celda(a.mundo, a.rec, o.col<O_X>()[yo], o.col<O_Y>()[yo]) == TipoZona::SEGURA ||
                             tipo_zona_celda(a.mundo, a.rec, o.col<O_X>()[obj], o.col<O_Y>()[obj]) == TipoZona::SEGURA);
    if (a.cfg.compensar_ataque && !sobrecargado(a.mundo.jugador.peso) && !pvp_seguro) {
        o.col<O_ACCION>()[yo] = ACC_ATACAR;
        o.col<O_TACCION>()[yo] = ahora;
        o.col<O_DANO_RAPIDO>()[yo] = 0;
        // 原版的 SetAction(1) 走到这里：回显不再重复消耗（`mundo.cpp`，`ataque_objeto` 带 `previsto`）。
        gastar_rafaga(o, yo, ACC_ATACAR);
        fijar_ritmo(a.mundo, yo);
        if (o.col<O_ESTADO>()[obj] != ESTADO_MUERTO) {
            const u8 acc_ataque = accion_con_arma(a.mundo, yo, ACC_ATACAR);
            u64 impacto = a.sprites.ms_hasta_impacto(gfx, acc_ataque);
            if (impacto == TablaSprites::SIN_IMPACTO) impacto = 0;
            const Ritmo rt = ritmo_de(a.mundo, yo, acc_ataque);  // “!” 会随 haste、brave… 移动，和回显一样
            impacto = impacto * rt.num / rt.den;
            o.col<O_ACCION>()[obj] = ACC_DANADO;
            o.col<O_TACCION>()[obj] = ahora + impacto;
            o.col<O_DANO_RAPIDO>()[obj] = 1;
            fijar_ritmo(a.mundo, obj);
        }
    }
    u32 ms = a.sprites.duracion_ms(gfx, static_cast<u8>(ACC_ATACAR + o.col<O_ESTADO>()[yo]));
    if (ms == 0) ms = a.sprites.duracion_ms(gfx, ACC_ATACAR);
    if (ms == 0) ms = ATAQUE_DESCONOCIDO_MS;
    a.fin_ataque = ahora + intervalo_propio(a.mundo.jugador, Intervalo::ATACAR, ms);
}

// 带预测的自身移动：本地前进并通知服务器（`C_MoveChar` 带起点格）。格子被挡就只转向。

// 传送门（地牢入口、楼梯）：客户端地图里有的（`.s32` 末尾）用 `C_EnterPortal` 请求，同原版（`mover_jugador`）。但服务器有一些客户端没有的（地图 4 的 74 个里 26 个），而且一步的落
// 点是它表里的传送门时也会传送（`C_MoveChar` 先查 `DungeonTable`）。对这些，用键盘或正好点在它上面去进一个被挡的相邻格时，发这一步但不在这里移动：是传送门就传来传送；不是就什么也看不见（服务器取下一步
// 的起点用包里的）。每格每秒一次。
bool intento_portal(App& a, int nx, int ny, int dir, bool teclado, u64 ahora) {
    const u32 celda = static_cast<u32>(nx & 0xFFFF) << 16 | static_cast<u32>(ny & 0xFFFF);
    if (celda == a.celda_intento_portal && ahora < a.t_intento_portal + 1000) return false;
    if (!teclado) {
        // 指针是否在那格上？（世界 px / py 从角色中心反算）
        const Vista vi = vista_mundo(a);
        const double rx = (raton_mundo_x(a) - vi.cx) / 24.0, ry = (raton_mundo_y(a) - vi.cy) / 12.0;
        const int cx = static_cast<int>(std::lround((rx - ry) / 2)), cy = static_cast<int>(std::lround((rx + ry) / 2));
        if (cx != DIR_DX[dir] || cy != DIR_DY[dir]) return false;
    }
    a.celda_intento_portal = celda;
    a.t_intento_portal = ahora;
    return true;
}

// 自己的宠物或召唤（`a.mascotas`，`S_PetCtrlMenu`）：点击跟它说话（其命令菜单），不攻击。按 Ctrl 才攻击。
bool mascota_propia(const App& a, Slot s) {
    if (s == SIN_SLOT || !a.mundo.objetos.col<O_MASCOTA>()[s]) return false;
    const ObjId id = a.mundo.objetos.ids()[s];
    return std::any_of(a.mascotas.begin(), a.mascotas.end(), [id](const Mascota& m) { return m.id == id; });
}

// 别人的宠物（或召唤）单击不攻击：只有 Ctrl。
bool mascota_sin_ctrl(const App& a, Slot s) {
    if (s == SIN_SLOT || !a.mundo.objetos.col<O_MASCOTA>()[s] || a.entrada.ctrl) return false;
    return !mascota_propia(a, s);
}

}  // 匿名命名空间结束

// 原版客户端的对象类别（0x4cdd30），按精灵类型：活怪物 10（死的 2，主人是玩家的宠物 6，别人的宠物 5），角色 5 与 NPC 6 / 12（死的 3），其他类型原样。用来选光标（0x469e40）与，在重叠对象中
// ，选鼠标下的（0x46a450）。
u8 clase_objeto(const App& a, Slot s) {
    const TablaObjetos& o = a.mundo.objetos;
    const bool muerto = o.col<O_ESTADO>()[s] == ESTADO_MUERTO;
    const u8 tipo = tipo_objeto(a, s);
    if (tipo == TIPO_MONSTRUO) return muerto ? 2 : mascota_propia(a, s) ? 6 : o.col<O_MASCOTA>()[s] ? 5 : TIPO_MONSTRUO;
    if (tipo == 5 || tipo == 6 || tipo == 12) return muerto ? 3 : tipo;
    return tipo;
}

namespace {

// 按 gfx 类型决定指针下的目标：物品捡起、怪物攻击、NPC 对话（按 Ctrl 攻击）、其他角色按 Ctrl 或在 PK 模式（"/pk"）攻击。没有就 0（走过去）。
void elegir_objetivo_bajo_puntero(App& a) {
    const TablaObjetos& o = a.mundo.objetos;
    const EntradaFrame& e = a.entrada;
    a.objetivo = objeto_bajo_puntero(a);
    Slot b = a.objetivo ? o.buscar(a.objetivo) : SIN_SLOT;
    u8 tipo = b != SIN_SLOT ? tipo_objeto(a, b) : 0;
    // NPC（不按 Ctrl）：走到它跟前说话，即使松开按键。
    a.hablar_objetivo = b != SIN_SLOT && (es_npc(a, b) || vendedor(a, a.objetivo) || mascota_propia(a, b)) && !e.ctrl;
    const bool forzar = e.ctrl || ((a.modo_pk || a.modo_ataque) && tipo == TIPO_PERSONAJE);
    if (b != SIN_SLOT && tipo != TIPO_ITEM && tipo != TIPO_MONSTRUO && !a.hablar_objetivo && !forzar) a.objetivo = 0;
    if (mascota_sin_ctrl(a, b)) {  // 别的玩家的：只有按住 Ctrl 才攻击
        a.objetivo = 0;
        a.hablar_objetivo = false;
    }
}

void mover_jugador(App& a, u64 ahora) {
    TablaObjetos& o = a.mundo.objetos;
    Slot s = o.buscar(a.mundo.jugador.id);
    const EntradaFrame& e = a.entrada;
    const Vista vi = vista(a);
    bool sobre_panel = (e.my >= vi.panel_y && e.mx >= vi.panel_x0 && e.mx < vi.panel_x1) || sobre_inventario(a) ||
                       sobre_hechizos(a) || sobre_barra(a) || sobre_forma(a) || sobre_cantidad(a) || sobre_tienda(a) || sobre_tablon(a) || sobre_correo(a) || sobre_casas(a) || sobre_mapa(a) || sobre_mascotas(a) || sobre_destino(a) || sobre_npc(a) || a.arrastrando != 0 || a.arrastrando_hechizo != 0 ||
                       a.arrastrando_atajo >= 0 || a.autobuffs.arrastrando >= 0;
    // 目标：按下时指针下的东西，按住期间保持，即使相机移动、指针已不在上面（走过去打它）。按在地上就往指针走，指针经过某个东西时那个成为目标。松开就放弃，A 键（持续攻击）除外。
    bool clic_en_mundo = e.presionado && !a.clic_consumido && !sobre_panel && !sobre_alguna_ventana(a) &&
                         a.ventana_arrastrada < 0;
    // 钓鱼：浮标在外时在世界里点一下会收回（0x469220）。
    if (clic_en_mundo && e.pulsado && clic_pesca(a)) {
        a.clic_consumido = true;
        return;
    }
    // 邀请入队（0x402490）：点击只是选中目标。
    if (a.invitando && clic_en_mundo && e.pulsado) {
        elegir_invitado(a);
        a.clic_consumido = true;
        return;
    }
    // 世界里 Shift+点击：只朝那边转身，不走也不选目标（比如为了面对另一个角色交换）。按住按键也不走。同新点击一样取消在做的事；静止、步中或攻击中不转身。
    if (clic_en_mundo && e.pulsado && e.shift && s != SIN_SLOT && !a.mundo.jugador.muerto) {
        a.hechizo_pendiente = 0;
        a.ataque_sostenido = a.objetivo_fijo = a.hablar_objetivo = false;
        a.objetivo = 0;
        a.clic_consumido = true;
        if (!a.mundo.jugador.inmovil && !moviendose(a.mundo, s, ahora) && ahora >= a.fin_ataque) {
            const u8 d = static_cast<u8>(direccion_hacia(e.mx - vi.cx, e.my - vi.cy));
            o.col<O_DIR>()[s] = d;
            enviar(a, cmd::girar(a.op, d));
        }
        return;
    }
    // 在等步结束之前：按下的那一帧不会丢。
    if (clic_en_mundo && e.pulsado) {
        a.hechizo_pendiente = 0;  // 新的点击取消在路上的法术
        a.ataque_sostenido = false;
        elegir_objetivo_bajo_puntero(a);
        a.objetivo_fijo = a.objetivo != 0;
    }
    // 同原版客户端：在怪物上按下并在下方面板上松开，攻击自己继续（同 A 键）直到在世界里新点一下、走路，或目标死亡/消失。
    const bool released_on_panel = e.my >= vi.panel_y && e.mx >= vi.panel_x0 && e.mx < vi.panel_x1;
    if (e.clic && released_on_panel && a.objetivo && !a.hablar_objetivo) {
        const Slot b = o.buscar(a.objetivo);
        const bool atacable = b != SIN_SLOT && tipo_objeto(a, b) != TIPO_ITEM && !mascota_sin_ctrl(a, b);
        if (sostener_ataque_al_soltar(a.objetivo_fijo, atacable, true)) a.ataque_sostenido = true;
    }
    if (!e.presionado) a.objetivo_fijo = false;
    // A 键（聊天关着时）：攻击目标，或指针下的怪物，直到它死或开始走。
    if (e.tecla_a && a.cfg.chat_con_enter && !a.escribiendo_chat && !a.cantidad.abierto && !escribiendo_en_ventana(a)) {
        ObjId t = a.objetivo && !a.hablar_objetivo ? a.objetivo : objeto_bajo_puntero(a);
        Slot b = t ? o.buscar(t) : SIN_SLOT;
        if (b != SIN_SLOT && !mascota_sin_ctrl(a, b) && !(mascota_propia(a, b) && !e.ctrl) &&
            (tipo_objeto(a, b) == TIPO_MONSTRUO || e.ctrl || ((a.modo_pk || a.modo_ataque) && tipo_objeto(a, b) == TIPO_PERSONAJE))) {
            a.objetivo = t;
            a.hablar_objetivo = false;
            a.ataque_sostenido = true;
        }
    }
    if (s == SIN_SLOT || a.mundo.jugador.muerto || moviendose(a.mundo, s, ahora) || ahora < a.fin_ataque) return;
    if (a.mundo.jugador.inmovil) return;  // 麻痹、睡眠、冰冻…：服务端不会允许
    u64 fin_paso = o.col<O_TMOV>()[s] + o.col<O_DURMOV>()[s];
    u64 inicio_paso = (o.col<O_TMOV>()[s] > 0 && ahora - fin_paso < MS_ENCADENAR_PASO) ? fin_paso : ahora;
    int dir = direccion_teclas(e);
    const int dir_teclas = dir;
    if (dir_teclas >= 0 && a.ataque_sostenido) {  // 用键盘走动会把它打断
        a.ataque_sostenido = false;
        a.objetivo = 0;
    }
    bool ruta = false;
    // 待定法术：朝目标走一步或施放它。
    if (dir < 0 && !clic_en_mundo) {
        int d = paso_hechizo_pendiente(a, s, ahora);
        if (d == -2) return;
        dir = d;
    }
    if (clic_en_mundo && !a.objetivo_fijo) {
        // 按在地上：走路时指针碰到的东西成为目标。
        elegir_objetivo_bajo_puntero(a);
        a.objetivo_fijo = a.objetivo != 0;
    } else if (!e.presionado && !a.hablar_objetivo && !a.ataque_sostenido) {
        a.objetivo = 0;
    }
    Slot obj = a.objetivo ? o.buscar(a.objetivo) : SIN_SLOT;
    if (obj != SIN_SLOT && o.col<O_ESTADO>()[obj] == ESTADO_MUERTO) obj = SIN_SLOT;
    if (obj == SIN_SLOT) {  // 死了或已经不在了
        a.objetivo = 0;
        a.hablar_objetivo = false;
        a.ataque_sostenido = false;
        a.objetivo_fijo = false;
    }
    if (dir < 0 && obj != SIN_SLOT) {
        int dx = o.col<O_X>()[obj] - o.col<O_X>()[s], dy = o.col<O_Y>()[obj] - o.col<O_Y>()[s];
        if (a.hablar_objetivo && std::max(std::abs(dx), std::abs(dy)) <= DISTANCIA_HABLAR_NPC) {
            // 门不对话：开或关（`C_Door`）。
            if (vendedor(a, a.objetivo))
                abrir_tienda_de(a, a.objetivo);
            else if (a.sprites.tipo(o.col<O_GFX>()[obj]) == TIPO_CARTEL)
                abrir_cartel(a, obj);  // 告示牌打开本地页面（exe 0x408300）；服务端忽略对它们的点击
            else if (es_tablon(o.col<O_GFX>()[obj]))
                enviar(a, cmd::tablon(a.op, Cli::BOARD, a.objetivo));
            else if (tipo_objeto(a, obj) == TIPO_PUERTA)
                enviar(a, cmd::puerta(a.op, static_cast<u16>(o.col<O_X>()[obj]), static_cast<u16>(o.col<O_Y>()[obj]), a.objetivo));
            else
                enviar(a, cmd::hablar_npc(a.op, a.objetivo));
            a.objetivo = 0;
            a.hablar_objetivo = false;
            a.clic_consumido = true;  // 按住不放也不会再和他说话
            if (dir < 0 && (dx || dy)) {
                int d = direccion_de(dx, dy);
                if (d >= 0 && o.col<O_DIR>()[s] != d) {
                    enviar(a, cmd::girar(a.op, static_cast<u8>(d)));
                    o.col<O_DIR>()[s] = static_cast<u8>(d);
                }
            }
            return;
        }
        const bool es_item = a.sprites.tipo(o.col<O_GFX>()[obj]) == TIPO_ITEM;
        // 要对话的 NPC 不攻击，即使弓够得到：走过去。
        if (!a.hablar_objetivo && std::max(std::abs(dx), std::abs(dy)) <= (es_item ? 1 : alcance_ataque(o.col<O_ESTADO>()[s]))) {
            if (es_item) {
                // 捡（服务器接受到 3 格）；重试前等一会儿。
                pedir_recoger(a, o.col<O_X>()[obj], o.col<O_Y>()[obj], a.objetivo, o.col<O_CANTIDAD>()[obj]);
                a.fin_ataque = ahora + 400;
                a.objetivo = 0;
            } else {
                atacar(a, s, obj, ahora);
            }
            return;
        }
        dir = direccion_de(dx, dy);  // 还离得远：朝目标走一步
    }
    if (dir < 0 && clic_en_mundo)
        dir = direccion_hacia(e.mx - vi.cx, e.my - vi.cy);  // 玩家永远在 (cx, cy)
    if (dir < 0) return;
    u16 x = o.col<O_X>()[s], y = o.col<O_Y>()[s];
    int nx = x + DIR_DX[dir], ny = y + DIR_DY[dir];
    const u32 celda = static_cast<u32>(nx & 0xFFFF) << 16 | static_cast<u32>(ny & 0xFFFF);
    const bool pasable = celda_pasable(a.mundo, a.rec, nx, ny);
    if (!pasable && es_portal(a.mundo, a.rec, nx, ny) && !(celda == a.celda_intento_portal && ahora < a.t_intento_portal + 1000)) {
        // 客户端地图认识的传送门，在被挡的格子上：同原版用 `C_EnterPortal` 带其格子。（可通行格上一歩就够：`C_MoveChar` 也查它，所以服务器没有的传送门不妨碍踩上去。）
        enviar(a, cmd::entrar_portal(a.op, static_cast<u16>(nx), static_cast<u16>(ny)));
        a.celda_intento_portal = celda;
        a.t_intento_portal = ahora;
        o.col<O_DIR>()[s] = static_cast<u8>(dir);
    } else if (pasable) {
        enviar(a, cmd::mover(a.op, x, y, static_cast<u8>(dir)));
        o.col<O_XANT>()[s] = x;
        o.col<O_YANT>()[s] = y;
        o.col<O_X>()[s] = static_cast<u16>(nx);
        o.col<O_Y>()[s] = static_cast<u16>(ny);
        o.col<O_TMOV>()[s] = inicio_paso;
        o.col<O_ZANCADA>()[s] ^= 1;
        o.col<O_DURMOV>()[s] = static_cast<u16>(intervalo_propio(
            a.mundo.jugador, Intervalo::CAMINAR, duracion_paso(a.mundo, o.col<O_GFX>()[s], o.col<O_ESTADO>()[s], 0),
            MS_ENCADENAR_PASO));
        o.col<O_DIR>()[s] = static_cast<u8>(dir);
    } else if (intento_portal(a, nx, ny, dir, dir_teclas >= 0 || ruta, ahora)) {
        enviar(a, cmd::mover(a.op, x, y, static_cast<u8>(dir)));
        o.col<O_DIR>()[s] = static_cast<u8>(dir);
    } else if (o.col<O_DIR>()[s] != dir) {
        enviar(a, cmd::girar(a.op, static_cast<u8>(dir)));
        o.col<O_DIR>()[s] = static_cast<u8>(dir);
    }
}

}  // 匿名命名空间结束

// F4（原版客户端 0x4087c0）：捡起地图上宽 2 格、下 1 格内的第一个地上物品，最多约每秒一次（原版两次捡之间等 0x3da ms）。
void pick_up_nearby(App& a) {
    TablaObjetos& o = a.mundo.objetos;
    const Slot yo = o.buscar(a.mundo.jugador.id);
    const u64 ahora = a.entrada.ahora_ms;
    if (yo == SIN_SLOT || ahora < a.next_pickup) return;
    const int px = o.col<O_X>()[yo], py = o.col<O_Y>()[yo];
    for (Slot s = 0; s < o.tamano(); ++s) {
        if (s == yo || a.sprites.tipo(o.col<O_GFX>()[s]) != TIPO_ITEM) continue;
        const int x = o.col<O_X>()[s], y = o.col<O_Y>()[s];
        if (std::abs(x - px) > 2 || std::abs(y - py) > 1) continue;
        pedir_recoger(a, x, y, o.ids()[s], o.col<O_CANTIDAD>()[s]);
        a.next_pickup = ahora + 0x3da;
        return;
    }
}

namespace {

// 原版 HUD 的数字字体（S3EP1U 0x431410，字形表 0x501410）：4x6 像素字形，每个 3 字节（每字节两行，先低半字节，位 0 = 最左）。步进：'1' 与 '/' 4 px，'.' 2 px，其余 5
//  px。
constexpr u8 FUENTE_HUD[] = {0x96, 0x99, 0x69, 0x32, 0x22, 0x72, 0x96, 0x68, 0xf1, 0x96, 0x84, 0x69, 0x64, 0x56,
                             0x4f, 0x1f, 0x87, 0x69, 0x16, 0x97, 0x69, 0x8f, 0x44, 0x22, 0x96, 0x96, 0x69, 0x96,
                             0xe9, 0x68, 0x44, 0x22, 0x11, 0x00, 0x00, 0x10, 0x59, 0x24, 0x9a, 0x00, 0x0f, 0x00};

int glifo_hud(char c) {
    if (c >= '0' && c <= '9') return (c - '0') * 3;
    switch (c) {
        case '/': return 0x1e;
        case '.': return 0x21;
        case '%': return 0x24;
        case '-': return 0x27;
        default: return -1;
    }
}

int avance_hud(char c) { return c == '1' || c == '/' ? 4 : c == '.' ? 2 : 5; }

void texto_hud_pasada(Graficos& g, int x, int y, std::string_view t, u64 k, u32 color) {
    for (const char c : t) {
        if (const int o = glifo_hud(c); o >= 0) {
            if (g.texto_hd_para(k)) {  // 高清通道：同一条 4x6 掩码当作平滑场
                u8 filas[6];
                for (int fila = 0; fila < 6; ++fila) filas[fila] = (FUENTE_HUD[o + fila / 2] >> (fila % 2 ? 4 : 0)) & 15;
                g.gpu().dibujar_en(g.glifo_hd_mascara(0x1000 + static_cast<u32>(o), 4, 6, filas), static_cast<float>(x),
                                   static_cast<float>(y), k, color, Mezcla::TEXTO_HD);
                x += avance_hud(c);
                continue;
            }
            for (int fila = 0; fila < 6; ++fila) {
                const u8 bits = (FUENTE_HUD[o + fila / 2] >> (fila % 2 ? 4 : 0)) & 15;
                for (int col = 0; col < 4; ++col)
                    if (bits >> col & 1) g.gpu().rectangulo(x + col, y + fila, 1, 1, k, color);
            }
        }
        x += avance_hud(c);
    }
}

// 下方面板的数字文本：平滑、无阴影。`contorno`（非零）加 HP/MP 数字那样的四向 1 px 描边（0x4b13b8、0x4b15bc）。`derecha` 同原版右对齐：x = 右 − 2 × 长度。
void texto_hud(Graficos& g, int x, int y, std::string_view t, u32 contorno = 0) {
    const u64 k = clave_orden(CAPA_UI_TEXTO, 0);
    if (contorno) {
        texto_hud_pasada(g, x - 1, y, t, k, contorno);
        texto_hud_pasada(g, x + 1, y, t, k, contorno);
        texto_hud_pasada(g, x, y - 1, t, k, contorno);
        texto_hud_pasada(g, x, y + 1, t, k, contorno);
    }
    texto_hud_pasada(g, x, y, t, k, rgba(255, 255, 255));
}

int texto_hud_derecha(Graficos& g, int derecha, int y, std::string_view t, u32 contorno = 0) {
    const int x = derecha - 2 * static_cast<int>(t.size());
    texto_hud(g, x, y, t, contorno);
    return x;
}

// 裁剪到 `w` 像素的条图（刻上的 "Lev"/"Hp"/"Mp" 标签属于 1028 面板）；0 时什么都不画。
void barra(Graficos& g, u32 img, int x, int y, int w) {
    RegionAtlas r = g.img(img);
    if (!r.valida() || w <= 0) return;
    r.w = static_cast<u16>(std::min<int>(r.w, w));
    g.gpu().dibujar(r, x, y, clave_orden(CAPA_UI, 2));
}

// 0x416160 的宝珠。`tm_hour` = 游戏时间 dword 的小时；组 = ((tm_hour + 23) % 24) / 2。新小时为奇数且分钟为 0 时 `S_GameTime` 重排过渡（0x4876c0）；
// t = 自此的毫秒。t < 1350：前一组的最后一帧（首 − 1；1213 → 1319，1316 → 1245）直到 900 ms，之后每 150 ms 一帧，加 screen 混合的闪光 1251 + t/150 在组表
// 位置，且 450 ≤ t < 1050 时在宝珠上画 1244 + t/150。t ≥ 1350：前进的帧；t ≥ (帧数 * 3 + 18) * 50 时标志关闭。
void dibujar_orbe(App& a, int X, int Y) {
    Graficos& g = *a.g;
    const int seg = static_cast<int>(hora_de_juego(a) % 86400);
    const int hora = seg / 3600, minuto = seg / 60 % 60;
    const u64 ahora = a.entrada.ahora_ms;
    if (a.orbe_hora_n != a.mundo.hora_n) {
        a.orbe_hora_n = a.mundo.hora_n;
        if ((hora & 1) && minuto == 0) { a.orbe_anim = true; a.orbe_t0 = ahora; }
    }
    const GrupoOrbe& gr = ORBE_GRUPOS[(hora + 23) % 24 / 2];
    const int ultima = gr.primera + gr.frames - 1, subida = 34 * a.chat_tam, oy = Y + ORBE_Y - subida;
    const u64 k = clave_orden(CAPA_UI, 2), kb = clave_orden(CAPA_UI, 3);
    int img = ultima;
    const u64 t = a.orbe_anim ? ahora - a.orbe_t0 : 0;
    if (a.orbe_anim) {
        if (t < 900) img = gr.primera == 1213 ? 1319 : gr.primera == 1316 ? 1245 : gr.primera - 1;
        else img = std::min<int>(gr.primera + static_cast<int>((t - 900) / 150), ultima);
        if (t >= 1350 && t >= static_cast<u64>(gr.frames * 3 + 18) * 50) a.orbe_anim = false;
    }
    g.gpu().dibujar(g.img(static_cast<u32>(img)), X + ORBE_X, oy, k);
    if (a.orbe_anim && t < 1350) {
        g.gpu().dibujar_en(g.img(1251 + static_cast<u32>(t / 150)), static_cast<float>(X + gr.x), static_cast<float>(Y + gr.y - subida), kb,
                           BLANCO, Mezcla::PANTALLA);
        if (t >= 450 && t < 1050)
            g.gpu().dibujar_en(g.img(1244 + static_cast<u32>(t / 150)), static_cast<float>(X + ORBE_X), static_cast<float>(oy), kb, BLANCO,
                               Mezcla::PANTALLA);
    }
}

// 一张图的切片：源区域（sx, sy, sw, sh）以逻辑像素拉伸到（dx, dy, dw, dh）。
// 面板两侧的柱子不变形：按原尺寸绘制，只拉伸中间部分。
void trozo(Graficos& g, u32 img, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, u64 clave) {
    if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
    RegionAtlas r = g.img(img);
    if (!r.valida()) return;
    const u32 e = r.escala_texel();
    r.x = static_cast<u16>(r.x + static_cast<u32>(sx) * e);
    r.y = static_cast<u16>(r.y + static_cast<u32>(sy) * e);
    r.w = static_cast<u16>(sw);
    r.h = static_cast<u16>(sh);
    g.gpu().dibujar_escalado(r, static_cast<float>(dx), static_cast<float>(dy), static_cast<float>(dw), static_cast<float>(dh), clave);
}
// 九宫格：四个角和四条边的起点保持原样，只有中间和上下边的中段拉伸到 `x0`..`x1`。`izq`/`der`：左右边框宽度；
// `arriba`/`abajo`：上下边框高度。条带铺满整宽时边框也不变形。
void marco_nueve(Graficos& g, u32 img, int x0, int x1, int izq, int der, int arriba, int abajo, int y, u64 clave) {
    RegionAtlas r = g.img(img);
    if (!r.valida() || x1 <= x0) return;
    const int sw = r.w, sh = r.h;
    const int dw = x1 - x0, centro_w = dw - izq - der, centro_h = sh - arriba - abajo;
    if (centro_w < 1 || centro_h < 1) {  // 放不下：整幅按原样
        g.gpu().dibujar(r, x0, y, clave);
        return;
    }
    trozo(g, img, 0, 0, izq, arriba, x0, y, izq, arriba, clave);                             // esquina sup. izq.
    trozo(g, img, sw - der, 0, der, arriba, x1 - der, y, der, arriba, clave);                // sup. der.
    trozo(g, img, izq, 0, sw - izq - der, arriba, x0 + izq, y, centro_w, arriba, clave);     // borde superior
    trozo(g, img, 0, arriba, izq, centro_h, x0, y + arriba, izq, centro_h, clave);           // lado izq.
    trozo(g, img, sw - der, arriba, der, centro_h, x1 - der, y + arriba, der, centro_h, clave);  // lado der.
    trozo(g, img, izq, arriba, sw - izq - der, centro_h, x0 + izq, y + arriba, centro_w, centro_h, clave);  // centro
    trozo(g, img, 0, sh - abajo, izq, abajo, x0, y + sh - abajo, izq, abajo, clave);         // esquina inf. izq.
    trozo(g, img, sw - der, sh - abajo, der, abajo, x1 - der, y + sh - abajo, der, abajo, clave);  // inf. der.
    trozo(g, img, izq, sh - abajo, sw - izq - der, abajo, x0 + izq, y + sh - abajo, centro_w, abajo, clave);  // borde inferior
}

void dibujar_panel(App& a) {
    Graficos& g = *a.g;
    const EstadoJugador& j = a.mundo.jugador;
    const Vista vi = vista(a);
    // 面板横条占满整个视图宽度：左边 1028、右边 1019，背景 1042（中间夹 1044 和 1043，不拉伸）在两者之间
    // 铺开。`D` 是横条相对设计稿 640 宽多出的部分，`XR` 是右侧那一组的原点（这样 `XR + 485` 正落在右边界）；
    // `X` 是左边界。
    const int X = vi.panel_x0, Y = vi.hy;
    const int D = std::max(0, vi.panel_x1 - vi.panel_x0 - 640), XR = X + D;
    // 原版布局（S3EP1U 0x416160）：背景 1042 在 (115,358)，翼 1044 再低一像素，装饰 1043 在 (121,371)，全画在两侧面板（1028 在 (0,368)，1019 在 (485
    // ,366)）之下，面板挡住它们的两端。每次 Ctrl+T 随宝珠上移 34 px（0x416160：y = ... − 34 * [0x7030dc]）。
    const int subida = 34 * a.chat_tam;
    marco_nueve(g, IMG_CHAT, X + 115, XR + 505, 24, 24, 14, 14, Y + 358 - subida, clave_orden(CAPA_UI, 0));
    // 两翼的装饰：横条为 640 时整幅画上；横条变宽时只画居中的那颗球（1044 的两端是窄框垂饰，放不下）。
    const int centro = X + 310 + D / 2;  // 聊天区中心
    if (D == 0) g.gpu().dibujar(g.img(IMG_CHAT_ALAS), X + 115, Y + 359 - subida, clave_orden(CAPA_UI, 0));
    else trozo(g, IMG_CHAT_ALAS, 130, 0, 130, 61, centro - 65, Y + 359 - subida, 130, 61, clave_orden(CAPA_UI, 0));
    // 装饰 1043：只画它上面那条（两侧的涡卷挂在固定宽度的框上），两端固定、中间拉伸。
    trozo(g, IMG_CHAT_ADORNO, 0, 0, 60, 20, X + 121, Y + 371 - subida, 60, 20, clave_orden(CAPA_UI, 0));
    trozo(g, IMG_CHAT_ADORNO, 60, 0, 257, 20, X + 181, Y + 371 - subida, 257 + D, 20, clave_orden(CAPA_UI, 0));
    trozo(g, IMG_CHAT_ADORNO, 317, 0, 60, 20, XR + 438, Y + 371 - subida, 60, 20, clave_orden(CAPA_UI, 0));
    g.gpu().dibujar(g.img(IMG_PANEL_IZQ), X, Y + 368, clave_orden(CAPA_UI, 1));
    g.gpu().dibujar(g.img(IMG_PANEL_DER), XR + 485, Y + 366, clave_orden(CAPA_UI, 1));
    dibujar_teclas_f(a, XR + 485, Y + 366);
    marco_nueve(g, IMG_ENTRADA_CHAT, X + 120, XR + 471, 12, 12, 4, 4, Y + 462, clave_orden(CAPA_UI, 0));  // 它的左端被 1028 盖住
    {
        // F 键的分页条（S3EP1U 0x4b2260，回调 0x456960）：上翻按钮 1021 在 (489,387) 显示 3 页中的下一页，数字 1025 + 页在 (489,414)，下翻按钮 1023 在
        //  (489,429) 显示上一页。
        const u64 kb = clave_orden(CAPA_UI, 2);
        g.gpu().dibujar(g.img(1021), XR + 489, Y + 387, kb);
        g.gpu().dibujar(g.img(1025 + a.pag_f), XR + 489, Y + 414, kb);
        g.gpu().dibujar(g.img(1023), XR + 489, Y + 429, kb);
        if (a.entrada.clic && !a.clic_consumido) {
            const RegionAtlas arriba = g.img(1021), abajo = g.img(1023);
            if (ui::sobre(a.entrada, XR + 489, Y + 387, arriba.w, arriba.h)) cambiar_pagina_f(a, 1);
            else if (ui::sobre(a.entrada, XR + 489, Y + 429, abajo.w, abajo.h)) cambiar_pagina_f(a, -1);
        }
        // 聊天模式 "A" 按钮（全局 0x6f5cf8/0x6f5cf4 = 136, 464）与滚动按钮 1045（0x4594d8：470, 463）。
        g.gpu().dibujar(g.img(1045), XR + 470, Y + 463, kb);
        g.gpu().dibujar(g.img(1041), X + 136, Y + 464, kb);
    }
    dibujar_orbe(a, X + D / 2, Y);  // 宝珠，位于聊天区中央
    dibujar_botones_panel(a, XR, Y);
    // 区域名，左下在面板上，用其类别颜色（`zone3-e.tbl`）。
    const Slot yo = a.mundo.objetos.buscar(j.id);
    if (const ZonaNombre* z = yo == SIN_SLOT ? nullptr
                              : a.zonas.buscar(a.mundo.mapa, a.mundo.objetos.col<O_X>()[yo], a.mundo.objetos.col<O_Y>()[yo])) {
        const u32 c = a.zonas.color(z->clase);
        // 区域名（0x4d2410）：系统比例字体，白字带 1 px 区域类别色描边，字形顶在 y 350。与原版 HUD 截图吻合（"Thebes Desert" 看起来浅褐：细白笔画橙边）。
        const u32 borde = rgba(static_cast<u8>(c >> 16), static_cast<u8>(c >> 8), static_cast<u8>(c));
        const float zx = static_cast<float>(X + 16), zy = static_cast<float>(Y + 348);
        for (const auto& [dx, dy] : {std::pair{-1, 0}, {1, 0}, {0, -1}, {0, 1}})
            g.texto_html(z->nombre, zx + static_cast<float>(dx), zy + static_cast<float>(dy), clave_orden(CAPA_UI_TEXTO, 0), borde);
        g.texto_html(z->nombre, zx, zy, clave_orden(CAPA_UI_TEXTO, 1), BLANCO);
    }
    if (yo != SIN_SLOT) {
        // 区域类型，右下：按角色格左半格的属性。0x4d2410 的区域类型标签（US 分支）：图标表 1226 安全 / 1224 战斗 / 1225 普通 的图片在 (530, 345)，含文字（RE_ROUND7第
        //  3 节；画出来验证过）。
        const TipoZona tz = tipo_zona_celda(a.mundo, a.rec, a.mundo.objetos.col<O_X>()[yo], a.mundo.objetos.col<O_Y>()[yo]);
        g.gpu().dibujar(g.icono(tz == TipoZona::SEGURA ? 1226 : tz == TipoZona::COMBATE ? 1224 : 1225), XR + 530, Y + 345,
                        clave_orden(CAPA_UI_TEXTO, 0));
    }
    char t[48];
    // 等级与 EXP（0x4b0c80）："%2d" 在 (37,391)；40 级以下 "%d.%02d%%" 在 (80,391)，40 级起 "%d.%04d%%" 在 (72,391)。
    {
        const bool alto = j.nivel >= 40;
        const i64 escala = alto ? 1000000 : 10000;
        const i64 e = exp_escalada(j.nivel, j.exp, escala);  // 百分比 * 100（或 * 10000）
        const i64 entero = e / (alto ? 10000 : 100), fraccion = e % (alto ? 10000 : 100);
        std::snprintf(t, sizeof t, "%2d", j.nivel);
        texto_hud(g, X + 37, Y + 391, t);
        std::snprintf(t, sizeof t, alto ? "%d.%04d%%" : "%d.%02d%%", static_cast<int>(entero), static_cast<int>(fraccion));
        texto_hud(g, X + (alto ? 72 : 80), Y + 391, t);
        barra(g, IMG_BARRA_EXP, X + 3, Y + 386, static_cast<int>(std::min<i64>(entero * 129 / 100, 129)));
    }
    // HP 条：按状态的图片（中毒 1357、冰冻 1358，否则 1030）；HP ≤ 0 时不画（0x4b1180）。
    {
        const u32 img = yo == SIN_SLOT ? IMG_BARRA_HP
                        : (a.mundo.objetos.col<O_FLAGS>()[yo] & FLAG_CONGELADO) ? 1358u
                        : (a.mundo.objetos.col<O_FLAGS>()[yo] & FLAG_VENENO)    ? 1357u
                                                                                 : IMG_BARRA_HP;
        if (j.hp > 0 && j.hp_max > 0) barra(g, img, X + 3, Y + 402, std::min(j.hp * 129 / j.hp_max, 129));
        std::snprintf(t, sizeof t, "%d/%d", j.hp, j.hp_max);
        texto_hud_derecha(g, X + 83, Y + 410, t, rgba(181, 82, 74));
        if (j.mp > 0 && j.mp_max > 0) barra(g, IMG_BARRA_MP, X + 3, Y + 423, std::min(j.mp * 129 / j.mp_max, 129));
        std::snprintf(t, sizeof t, "%d/%d", j.mp, j.mp_max);
        texto_hud_derecha(g, X + 83, Y + 429, t, rgba(99, 132, 165));
    }
    // 四个图标框（0x4b0c10 CA、0x4b2970 阵营、0x4b2660 重量、0x4b2800 食物）：数字右对齐在 x = 43 / 109 减每字符 2 px；重量/食物还有裁剪到 43 px 的指示条。
    std::snprintf(t, sizeof t, "%d", j.ca);
    texto_hud_derecha(g, X + 43, Y + 449, t);
    // 阵营图标 1032（< 0）/ 1033（0..500）/ 1034（> 500）在 (70,446)。
    g.gpu().dibujar(g.img(j.legal < 0 ? 1032 : j.legal <= 500 ? 1033 : 1034), X + 70, Y + 446, clave_orden(CAPA_UI, 3));
    std::snprintf(t, sizeof t, "%d", j.legal);
    texto_hud_derecha(g, X + 109, Y + 449, t);
    {
        const int w = std::clamp(j.peso * 43 / 240, 0, 43);
        const int pct = j.peso * 100 / 240;
        RegionAtlas r = g.img(pct < 50 ? 1035 : pct < 83 ? 1036 : 1037);
        if (r.valida() && w > 0) {
            r.w = static_cast<u16>(std::min<int>(r.w, w));
            g.gpu().dibujar(r, X + 22, Y + 464, clave_orden(CAPA_UI, 2));
        }
        std::snprintf(t, sizeof t, "%d%%", pct);
        texto_hud_derecha(g, X + 43, Y + 466, t);
    }
    {
        const int w = std::clamp(j.comida * 43 / 225, 0, 43);
        RegionAtlas r = g.img(j.comida >= 225 ? 1495 : 1038);
        if (r.valida() && w > 0) {
            r.w = static_cast<u16>(std::min<int>(r.w, w));
            g.gpu().dibujar(r, X + 88, Y + 464, clave_orden(CAPA_UI, 2));
        }
        std::snprintf(t, sizeof t, "%d%%", j.comida * 100 / 225);
        texto_hud_derecha(g, X + 109, Y + 466, t);
    }
}

// "[####------]" 文本条，填充部分用 `color`；返回绘制宽度。
int barra_ascii(Graficos& g, float x, float y, float proporcion, u32 color, u64 k) {
    int llenas = static_cast<int>(std::clamp(proporcion, 0.0f, 1.0f) * CELDAS_BARRA + 0.5f);
    char lleno[CELDAS_BARRA + 1] = {}, vacio[CELDAS_BARRA + 1] = {};
    for (int i = 0; i < llenas; ++i) lleno[i] = '#';
    for (int i = 0; i < CELDAS_BARRA - llenas; ++i) vacio[i] = '-';
    int w = g.texto("[", x, y, k, rgba(200, 200, 200));
    w += g.texto(lleno, x + w, y, k, color);
    w += g.texto(vacio, x + w, y, k, rgba(110, 110, 110));
    return w + g.texto("]", x + w, y, k, rgba(200, 200, 200));
}

// 简单界面：底部深色条，一行状态（等级/EXP、HP、MP、CA、阵营、重量、食物）用文本与 ASCII 条。聊天在这行之上（`dibujar_chat`）。
void dibujar_panel_simple(App& a) {
    Graficos& g = *a.g;
    const EstadoJugador& j = a.mundo.jugador;
    const Vista vi = vista(a);
    g.gpu().rectangulo(0, vi.panel_y, vi.w, vi.h - vi.panel_y, clave_orden(CAPA_UI, 0), rgba(0, 0, 0, 170));
    g.gpu().rectangulo(0, vi.panel_y, vi.w, 1, clave_orden(CAPA_UI, 1), rgba(150, 130, 90));
    u64 k = clave_orden(CAPA_UI_TEXTO, 0);
    const u32 rotulo = rgba(214, 190, 140), valor = rgba(255, 255, 254);
    float x = MARGEN_SIMPLE, y = static_cast<float>(vi.h - ALTO_GLIFO - 4);
    char t[48];
    auto campo = [&](const char* r, const char* v) {
        x += g.texto(r, x, y, k, rotulo);
        x += g.texto(v, x, y, k, valor) + SEPARACION_SIMPLE;
    };
    float pexp = porcentaje_exp(j.nivel, j.exp);
    std::snprintf(t, sizeof t, "%d ", j.nivel);
    x += g.texto("Lv ", x, y, k, rotulo);
    x += g.texto(t, x, y, k, valor);
    x += barra_ascii(g, x, y, pexp / 100.0f, rgba(240, 220, 90), k);
    std::snprintf(t, sizeof t, " %.2f%%", pexp);
    x += g.texto(t, x, y, k, valor) + SEPARACION_SIMPLE;
    x += g.texto("HP ", x, y, k, rotulo);
    x += barra_ascii(g, x, y, j.hp_max > 0 ? static_cast<float>(j.hp) / j.hp_max : 0.0f, rgba(230, 70, 60), k);
    std::snprintf(t, sizeof t, " %d/%d", j.hp, j.hp_max);
    x += g.texto(t, x, y, k, valor) + SEPARACION_SIMPLE;
    if (int w = dibujar_indicador_pocion(a, x, y, k)) x += w + SEPARACION_SIMPLE;
    x += g.texto("MP ", x, y, k, rotulo);
    x += barra_ascii(g, x, y, j.mp_max > 0 ? static_cast<float>(j.mp) / j.mp_max : 0.0f, rgba(80, 130, 240), k);
    std::snprintf(t, sizeof t, " %d/%d", j.mp, j.mp_max);
    x += g.texto(t, x, y, k, valor) + SEPARACION_SIMPLE;
    std::snprintf(t, sizeof t, "%d", j.ca);
    campo("AC ", t);
    std::snprintf(t, sizeof t, "%d", j.legal);
    campo("Lawful ", t);
    std::snprintf(t, sizeof t, "%d%%", j.peso * 100 / 240);
    campo("Weight ", t);
    std::snprintf(t, sizeof t, "%d%%", j.comida * 100 / 225);
    campo("Food ", t);
}

// 右下角小地图，大小同聊天区。显示已加载部分的通行性（`segmento_cargado` 不碰磁盘：没探索的是背景），以角色居中，外加每对象一点。`cam_x`/`cam_y` 是相机中心（= 角色格）。
constexpr int MM_CELL = 2;  // 小地图每格多少像素
void dibujar_minimapa(App& a, double cam_x, double cam_y) {
    Graficos& g = *a.g;
    const Vista vi = vista(a);
    // 边长等于聊天区高。简单界面：在条内、按钮右侧；原版界面：面板上，角落。
    const int W = (CHAT_FILAS + 1) * ALTO_GLIFO, H = W;
    const int x0 = vi.w - MARGEN_SIMPLE - W;
    const int y0 = a.cfg.ui_simple ? vi.panel_y + 4 : vi.panel_y - H - 8;
    if (y0 < 0 || x0 < 0) return;
    g.gpu().rectangulo(x0, y0, W, H, clave_orden(CAPA_UI, 3), rgba(10, 12, 10, 205));  // 背景 = 未探索
    g.gpu().rectangulo(x0 - 1, y0 - 1, W + 2, 1, clave_orden(CAPA_UI, 4), rgba(150, 130, 90));
    const int cx = static_cast<int>(std::lround(cam_x)), cy = static_cast<int>(std::lround(cam_y));
    const int cols = W / MM_CELL, rows = H / MM_CELL;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const int wx = cx + c - cols / 2, wy = cy + r - rows / 2;
            const SegmentoMapa* s = segmento_cargado(a.mundo, a.rec, wx, wy);
            if (!s) continue;
            const int lx = wx - s->base_x, ly = wy - s->base_y;
            const bool bloq = (s->atributo_en(lx, ly, 0) & 1) && (s->atributo_en(lx, ly, 1) & 1);
            g.gpu().rectangulo(x0 + c * MM_CELL, y0 + r * MM_CELL, MM_CELL, MM_CELL, clave_orden(CAPA_UI, 4),
                               bloq ? rgba(55, 50, 45) : rgba(90, 110, 85));
        }
    TablaObjetos& o = a.mundo.objetos;
    for (Slot s = 0; s < o.tamano(); ++s) {
        if (!o.ids()[s]) continue;
        const int dx = static_cast<int>(o.col<O_X>()[s]) - cx, dy = static_cast<int>(o.col<O_Y>()[s]) - cy;
        if (std::abs(dx) > cols / 2 || std::abs(dy) > rows / 2) continue;
        u32 col;
        if (o.ids()[s] == a.mundo.jugador.id)
            col = rgba(255, 255, 255);
        else {
            const u8 t = tipo_objeto(a, s);
            col = t == TIPO_MONSTRUO    ? rgba(230, 70, 60)
                  : t == TIPO_PERSONAJE ? rgba(90, 200, 230)
                  : t == TIPO_ITEM      ? rgba(150, 150, 150)
                                        : rgba(230, 210, 90);
        }
        g.gpu().rectangulo(x0 + (cols / 2 + dx) * MM_CELL - 1, y0 + (rows / 2 + dy) * MM_CELL - 1, 3, 3,
                           clave_orden(CAPA_UI, 5), col);
    }
}

}  // 匿名命名空间结束

// Ctrl+P（S3EP1U 0x402680，非 GM 路径）：建 "<dir>Capture"，存 "<dir>Capture\LinC%04d.bmp"，计数器从 0 起，并用白色（颜色 [0x500528]）打印 "Sa
// ved current screen to <路径>"。GM 路径（flag [0x8ed548] = 1）静默并要求文件名；l1j-en 从不打开那个标志，所以不建模。exe 的 <dir> 是它自己的目录；这里用设置目录。
void tomar_captura(App& a) {
    if (a.cfg.ui_simple) {
        a.gpu.pedir_captura("captura.bmp");
        a.chat.agregar("Screenshot saved: captura.bmp", rgba(255, 200, 120), CHAT_SISTEMA);
        return;
    }
    const std::string cfg = ruta_configuracion();
    const std::string dir = cfg.substr(0, cfg.rfind('/') + 1) + "Capture";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    char nombre[32];
    std::snprintf(nombre, sizeof nombre, "/LinC%04u.bmp", a.capturas++);
    const std::string ruta = dir + nombre;
    a.gpu.pedir_captura(ruta);
    a.chat.agregar("Saved current screen to " + ruta, rgba(255, 255, 255), CHAT_SISTEMA);
}



void enviar_chat(App& a, std::string_view linea) {
    if (linea == "/infracon") {  // 在客户端切换精灵的夜视滤镜；什么都不发送
        a.infracon = !a.infracon;
        return;
    }
    if (comando_social(a, linea)) return;
    EntradaChat c;
    if (!interpretar_entrada(linea, c)) return;
    if (c.susurro) enviar(a, cmd::susurrar(a.op, c.destino, c.texto));
    else enviar(a, cmd::chat(a.op, c.tipo, c.texto));
}

void empujar_texto_combate(App& a, const char* t, u8 r, u8 g, u8 b) {
    constexpr u8 N = sizeof a.textos_combate / sizeof a.textos_combate[0];
    if (a.n_textos_combate >= N) {  // 丢掉最旧的
        std::memmove(a.textos_combate, a.textos_combate + 1, (N - 1) * sizeof a.textos_combate[0]);
        a.n_textos_combate = N - 1;
    }
    App::TextoCombate& f = a.textos_combate[a.n_textos_combate++];
    std::snprintf(f.t, sizeof f.t, "%s", t);
    f.t0 = a.entrada.ahora_ms;
    f.r = r, f.g = g, f.b = b;
}

namespace {

// 聊天放哪：记录（x, y, 宽；`CHAT_FILAS` 行）、输入框与鼠标滚轮滚动的区域。
struct AreaChat {
    int x, y, ancho;
    int entrada_x, entrada_y, entrada_ancho;
    int zona_x, zona_y, zona_w, zona_h;
};
AreaChat area_chat(const App& a) {
    const Vista vi = vista(a);
    if (a.cfg.ui_simple) {
        const int y = vi.panel_y + 4, entrada_y = y + CHAT_FILAS * ALTO_GLIFO;
        // 右边：方形小地图（边长 = 聊天区高）+ 按钮块，两侧各留 8 px 缝隙。聊天占左边剩下的。
        const int lado = (CHAT_FILAS + 1) * ALTO_GLIFO;
        const int ancho = std::max(80, vi.w - 2 * MARGEN_SIMPLE - lado - 16 - ancho_botones_texto());
        return {MARGEN_SIMPLE, y, ancho, MARGEN_SIMPLE + 12, entrada_y, ancho - 12,
                0, vi.panel_y, MARGEN_SIMPLE + ancho, vi.h - vi.panel_y};
    }
    const int X = vi.panel_x0, Y = vi.hy;
    const int D = std::max(0, vi.panel_x1 - vi.panel_x0 - 640);  // 横条相对 640 设计稿多出的部分
    const int extra = CHAT_PASO_ORIG * 3 * a.chat_tam;  // Ctrl+T 把日志往上加高，每步 3 行（36 px）（0x421330）
    return {X + CHAT_X, Y + CHAT_Y_ORIG - extra, CHAT_ANCHO + D, X + ENTRADA_X, Y + ENTRADA_Y, 330 + D, X + 124, Y + 363 - extra, 390 + D, 117 + extra};
}

// 原版 Ctrl+O（0x456dc3）：16 个颜色样本（2 行 8 个，步进 17 px）在输入框上方。点击把颜色码 "\fX" 写进聊天行（回调 0x434090）；Esc 关闭。
void dibujar_paleta_chat(App& a) {
    if (!a.paleta_chat || a.cfg.ui_simple) return;
    constexpr char CODIGOS[16] = {'0', '9', '5', 'R', 'F', 'E', 'B', '4', '>', '7', '3', '=', '2', 'U', '1', 'Z'};
    EntradaFrame& e = a.entrada;
    const Vista vi = vista(a);
    const int x0 = vi.hx + 237, y0 = vi.hy + 424 - 2 * 17 - 6;
    if (e.escape) {
        a.paleta_chat = false;
        e.escape = false;
        return;
    }
    const u64 k = clave_orden(CAPA_UI, 6);
    a.gpu.rectangulo(x0, y0, 8 * 17 + 4, 2 * 17 + 4, k, rgba(20, 18, 15, 235));
    for (int i = 0; i < 16; ++i) {
        const int x = x0 + 4 + (i % 8) * 17, y = y0 + 3 + (i / 8) * 17;
        a.gpu.rectangulo(x, y, 16, 16, k + 1, color_codigo(CODIGOS[i], rgba(255, 255, 255)));
        if (e.clic && ui::sobre(e, x, y, 16, 16) && a.chat_entrada.size() + 3 <= MAX_ENTRADA_CHAT) {
            a.chat_entrada += '\\';
            a.chat_entrada += 'f';
            a.chat_entrada += CODIGOS[i];
            if (a.cfg.chat_con_enter) a.escribiendo_chat = true;
        }
    }
}

// 原版聊天滚动条（S3EP1U 0x4599ea，ctor 0x47cd80）：滑轨 1047 在 (470,401)，上箭头 974 在 (470,393)，下箭头 972 在 (471,449)，滑块 976（15x16，x
// =469）在 51 px 的滑轨上。看到最新行时滑块在底部；箭头走一行，滑轨与滑块可拖，滚轮在 `dibujar_chat` 里处理。
void dibujar_barra_chat(App& a, u32 total, int filas) {
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const Vista vi = vista(a);
    const int X = vi.panel_x0 + std::max(0, vi.panel_x1 - vi.panel_x0 - 640) + 470, Y = vi.hy;
    // size n 让滑轨图（1047 + n）与上箭头向上变大，每级 36 px；下箭头不动。
    const int TRACK_Y = 401 - 36 * a.chat_tam, TRACK_H = 51 + 36 * a.chat_tam;
    constexpr int THUMB_H = 16;
    const int LIBRE = TRACK_H - THUMB_H;
    const u32 max = total > static_cast<u32>(filas) ? total - static_cast<u32>(filas) : 0;
    a.chat_desplazamiento = std::min(a.chat_desplazamiento, max);
    const bool sobre_sube = ui::sobre(e, X, Y + 393 - 36 * a.chat_tam, 12, 10), sobre_baja = ui::sobre(e, X + 1, Y + 449, 11, 12);
    if (e.pulsado && sobre_sube && a.chat_desplazamiento < max) ++a.chat_desplazamiento;
    if (e.pulsado && sobre_baja && a.chat_desplazamiento > 0) --a.chat_desplazamiento;
    auto thumb_y = [&] {
        return Y + TRACK_Y + (max ? LIBRE - static_cast<int>(static_cast<i64>(LIBRE) * a.chat_desplazamiento / max) : LIBRE);
    };
    if (e.pulsado && max && ui::sobre(e, X - 1, Y + TRACK_Y, 15, TRACK_H)) {
        const int ty = thumb_y();
        a.chat_barra_agarre = ui::sobre(e, X - 1, ty, 15, THUMB_H) ? e.my - ty : THUMB_H / 2;
        a.clic_consumido = true;
    }
    if (a.chat_barra_agarre >= 0) {
        if (e.presionado && max) {
            const int arriba = std::clamp(e.my - a.chat_barra_agarre - (Y + TRACK_Y), 0, LIBRE);
            a.chat_desplazamiento = static_cast<u32>((static_cast<i64>(LIBRE - arriba) * max + LIBRE / 2) / LIBRE);
        } else {
            a.chat_barra_agarre = -1;
        }
    }
    const u64 kb = clave_orden(CAPA_UI, 2);
    g.gpu().dibujar(g.img(1047 + a.chat_tam), X, Y + TRACK_Y, kb);
    g.gpu().dibujar(g.img(sobre_sube && e.presionado ? 975 : 974), X, Y + 393 - 36 * a.chat_tam, kb);
    g.gpu().dibujar(g.img(sobre_baja && e.presionado ? 973 : 972), X + 1, Y + 449, kb);
    g.gpu().dibujar(g.img(976), X - 1, thumb_y(), kb);
}

// 原版聊天窗口的鼠标处理（S3EP1U 0x41f680，区域 0x4f1740）：双击聊天某行取指针下的词（0x41f980：字母、数字与 ≥ 0x80 的字节；点在分隔符上取紧随其后的词）。左键双击（WM_LBUTTONDB
// LCLK）把 "词 " 加到输入行（0x445010）；右键双击（WM_RBUTTONDBLCLK）把该行换成 "/exclude 词"（前缀，文本 0x5004c0、0x445090）。行是关着的时候（Enter 聊天）用它
// 打开（回调 0x407e50）。记录不存发送者：词从行文本取，同原版。
bool es_letra_chat(char c) { return std::isalnum(static_cast<unsigned char>(c)) || static_cast<unsigned char>(c) >= 0x80; }

std::string_view palabra_en(std::string_view t, size_t col) {
    size_t ini = col;
    if (col < t.size() && es_letra_chat(t[col])) {
        while (ini > 0 && es_letra_chat(t[ini - 1])) --ini;
    } else {
        ini = col + 1;
    }
    if (ini >= t.size()) return {};
    size_t fin = ini;
    while (fin < t.size() && es_letra_chat(t[fin])) ++fin;
    return t.substr(ini, fin - ini);
}

// 像素列 px 下的那一行的字节（这里的字形不是等宽，所以按各自宽度遍历）。
size_t byte_en_pixel(std::string_view t, int px) {
    size_t i = 0;
    while (i < t.size()) {
        const size_t w = static_cast<u8>(t[i]) >= 0x81 && i + 1 < t.size() ? 2 : 1;
        if (ancho_texto(t.data(), i + w) > px) break;
        i += w;
    }
    return i;
}

void clic_doble_chat(App& a, std::string_view palabra, bool derecho) {
    if (palabra.empty()) return;
    const bool cerrada = a.cfg.chat_con_enter && !a.escribiendo_chat;
    if (derecho || cerrada) a.chat_entrada.clear();
    if (derecho) a.chat_entrada += "/exclude ";
    a.chat_entrada.append(palabra);
    if (!derecho) a.chat_entrada += ' ';
    if (a.chat_entrada.size() > MAX_ENTRADA_CHAT) a.chat_entrada.resize(MAX_ENTRADA_CHAT);
    if (a.cfg.chat_con_enter) a.escribiendo_chat = true;
}

// 记录（最后几行，按宽对齐）与输入框，同原版始终有焦点：打字，Enter 发送；Esc 清空；滚轮或 Page Up / Page Down 滚动。
void dibujar_chat(App& a) {
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const AreaChat ac = area_chat(a);
    u32 n = a.chat.cantidad();
    const int filas = CHAT_FILAS + (a.cfg.ui_simple ? 0 : 3 * a.chat_tam);
    if (!ui::sobre(e, ac.zona_x, ac.zona_y, ac.zona_w, ac.zona_h)) rueda_teclas_f(a);
    int paso = (ui::sobre(e, ac.zona_x, ac.zona_y, ac.zona_w, ac.zona_h) ? e.rueda : 0) + (e.pagina_arriba ? filas : 0) -
               (e.pagina_abajo ? filas : 0);
    i64 d = static_cast<i64>(a.chat_desplazamiento) + paso;
    a.chat_desplazamiento = static_cast<u32>(std::clamp<i64>(d, 0, n > static_cast<u32>(filas) ? n - static_cast<u32>(filas) : 0));

    if (!a.cfg.ui_simple) dibujar_barra_chat(a, n, filas);
    u64 kt = clave_orden(CAPA_UI_TEXTO, 0);
    const int pitch = a.cfg.ui_simple ? ALTO_GLIFO : CHAT_PASO_ORIG;
    std::string_view visibles[CHAT_FILAS + 9] = {};  // 已绘制各行的文字，用于双击
    int fila = filas - 1;
    for (u32 i = a.chat_desplazamiento; i < n && fila >= 0; ++i) {
        const LineaChat& l = a.chat.reciente(i);
        std::string_view t = a.chat.texto(l);
        std::string_view partes[8];
        int k = 0;
        while (!t.empty() && k < 8) {
            // 喊话以 12 px 的方向图标开头（exe 的 "\d<n>" 码），占第一行的位置。
            size_t c = bytes_que_caben(t.data(), t.size(), ac.ancho - (k == 0 && l.dir >= 0 ? 12 : 0));
            partes[k++] = t.substr(0, c);
            t.remove_prefix(c);
            while (!t.empty() && t[0] == ' ') t.remove_prefix(1);
        }
        // 颜色码 `\fX`（与隐藏的 `\b \i \k \j \c`）同 exe 的文本绘制（0x4334f0）解释：颜色传给后面被对齐的行。
        const bool doble = !es_utf8(l.texto, l.largo);
        u32 color_fila[8];
        u32 color = l.color;
        for (int p = 0; p < k; ++p) {
            color_fila[p] = color;
            recorrer_codigos(partes[p], color, doble, [&](std::string_view, u32 c) { color = c; });
            // 恰在行末的代码同样改变下一行的颜色。
            for (size_t j = 0; j + 2 < partes[p].size(); ++j)
                if (partes[p][j] == '\\' && partes[p][j + 1] == 'f' && j + 3 == partes[p].size() && es_codigo_color(partes[p][j + 2]))
                    color = color_codigo(partes[p][j + 2], l.color);
        }
        for (int p = k - 1; p >= 0 && fila >= 0; --p, --fila) {
            const bool icono = p == 0 && l.dir >= 0;
            if (icono) g.gpu().dibujar(g.img(605 + static_cast<u32>(l.dir)), ac.x, ac.y + fila * pitch, kt);
            float x = static_cast<float>(ac.x + (icono ? 12 : 0));
            recorrer_codigos(partes[p], color_fila[p], doble, [&](std::string_view tramo, u32 c) {
                x += g.texto_sombra(tramo, x, static_cast<float>(ac.y + fila * pitch), kt, c);
            });
            visibles[fila] = partes[p];
        }
    }
    if ((e.doble_izquierdo || e.doble_derecho) && e.mx >= ac.x && e.mx < ac.x + ac.ancho && e.my >= ac.y - 4) {
        const int r = std::max(0, e.my - ac.y) / pitch;
        if (r < filas) {
            const std::string_view t = visibles[r];
            clic_doble_chat(a, palabra_en(t, byte_en_pixel(t, e.mx - ac.x)), e.doble_derecho);
        }
    }
    if (a.chat_desplazamiento > 0) g.texto_sombra("^", ac.x + ac.ancho - 6, ac.y, kt, rgba(255, 220, 120));
    dibujar_paleta_chat(a);

    // 输入行。开"Enter 聊天"时关着直到按 Enter（于是按键是动作）；Enter 发送并关闭，Esc 清空并关闭（且不到窗口）。
    const bool con_enter = a.cfg.chat_con_enter;
    if (con_enter && !a.escribiendo_chat && e.enter && !escribiendo_en_ventana(a)) {
        a.escribiendo_chat = true;
        e.enter = false;
    }
    const bool abierta = !con_enter || a.escribiendo_chat;
    if (a.cfg.ui_simple) g.texto(">", ac.entrada_x - 12, ac.entrada_y, kt, abierta ? rgba(214, 190, 140) : rgba(110, 100, 80));
    if (a.chat_prompt.activo && !a.escribiendo_chat) a.escribiendo_chat = true;  // 输入框接住这一行（0x4451d0）
    // 没有可删的字符时，Esc 继续传给各窗口
    if (abierta && e.escape && (con_enter || !a.chat_entrada.empty() || a.chat_prompt.activo)) {
        if (a.chat_prompt.activo) cancelar_prompt(a);
        a.chat_entrada.clear();
        if (con_enter) a.escribiendo_chat = false;
        e.escape = false;
    }
    if (!abierta) {
        g.texto("Enter: chat", ac.entrada_x, ac.entrada_y, kt, rgba(110, 100, 80));
    } else if (ui::caja_texto(g, e, a.chat_entrada, ac.entrada_x, ac.entrada_y, ac.entrada_ancho, true, false, MAX_ENTRADA_CHAT)) {
        if (a.chat_prompt.activo) confirmar_prompt(a, a.chat_entrada);
        else if (!a.chat_entrada.empty()) enviar_chat(a, a.chat_entrada);
        a.chat_entrada.clear();
        a.chat_desplazamiento = 0;
        if (con_enter) a.escribiendo_chat = false;
    }
}

void dibujar_estado(App& a) {
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    // 待办：没认出原版状态窗口；用 `ui::ventana` 的边框。
    arrastrar_ventana(a, IdVentana::ESTADO);
    const Rect rv = rect_ventana(a, IdVentana::ESTADO);
    const int ESTADO_X = rv.x, ESTADO_Y = rv.y;
    if (uses_original_frame(a, IdVentana::ESTADO)) return draw_original_status(a, ESTADO_X, ESTADO_Y);
    if (ui::ventana(g, e, a.cfg.ui_simple, ESTADO_X, ESTADO_Y, "Status", opacidad_ventanas(a))) a.ventana_estado = false;
    // 两个标签页，同原版：属性与装备。
    if (ui::boton_texto(g, e, "Status", ESTADO_X + 20, ESTADO_Y + ui::VENTANA_ALTO - 24, 96, 18)) a.pestana_estado = 0;
    if (ui::boton_texto(g, e, "Equipment", ESTADO_X + 128, ESTADO_Y + ui::VENTANA_ALTO - 24, 96, 18)) a.pestana_estado = 1;
    if (a.pestana_estado == 1) return dibujar_equipo(a, ESTADO_X, ESTADO_Y);

    const EstadoJugador& j = a.mundo.jugador;
    Slot s = a.mundo.objetos.buscar(j.id);
    std::string_view nombre = s != SIN_SLOT ? texto(a.mundo, a.mundo.objetos.col<O_NOMBRE>()[s]) : std::string_view{};
    int clase = (a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())) ? a.pjs[a.pj_sel].v[PJ_CLASE] : -1;

    u64 kt = clave_orden(CAPA_UI_TEXTO, 10);
    u32 rotulo = rgba(214, 190, 140), valor = rgba(255, 255, 254);
    int x = ESTADO_X + 20, y = ESTADO_Y + 34;
    g.texto_sombra(nombre, x, y, kt, rgba(255, 230, 160));
    g.texto_sombra(clase >= 0 ? nombre_clase(clase) : "", x + 120, y, kt, valor);
    y += 20;
    char t[48];
    auto par = [&](int col, const char* r, const char* v) {
        g.texto(r, x + col, y, kt, rotulo);
        g.texto(v, x + col + 48, y, kt, valor);
    };
    auto fila_num = [&](const char* r1, int v1, const char* r2, int v2) {
        char a1[16], a2[16];
        std::snprintf(a1, sizeof a1, "%d", v1);
        std::snprintf(a2, sizeof a2, "%d", v2);
        par(0, r1, a1);
        par(110, r2, a2);
        y += 15;
    };
    std::snprintf(t, sizeof t, "%.2f%%", porcentaje_exp(j.nivel, j.exp));
    std::snprintf(t + 24, sizeof t - 24, "%d", j.nivel);
    par(0, "Level", t + 24);
    par(110, "Exp", t);
    y += 15;
    std::snprintf(t, sizeof t, "%d/%d", j.hp, j.hp_max);
    par(0, "HP", t);
    y += 15;
    std::snprintf(t, sizeof t, "%d/%d", j.mp, j.mp_max);
    par(0, "MP", t);
    y += 21;
    fila_num("STR", j.fue, "CON", j.con);
    fila_num("DEX", j.des, "INT", j.int_);
    fila_num("WIS", j.sab, "CHA", j.car);
    y += 6;
    fila_num("AC", j.ca, "MR", j.mr);
    fila_num("SP", j.sp, "Lawful", j.legal);
    y += 6;
    fila_num("Fire", j.fuego, "Water", j.agua);
    fila_num("Wind", j.viento, "Earth", j.tierra);
    y += 6;
    std::snprintf(t, sizeof t, "%d%%", j.peso * 100 / 240);
    std::snprintf(t + 24, sizeof t - 24, "%d%%", j.comida * 100 / 225);
    par(0, "Weight", t);
    par(110, "Food", t + 24);
}

// Ctrl/Cmd + 与 − 改缩放（缩放更小 = 更多地图）；Ctrl/Cmd 0 回到自动（能装下 640×480 的最大值，同原版）。存进 `settings.ini`，从下一帧起生效（帧开始时 `Gpu::ajusta
// r_vista`）。
void cambiar_zoom(App& a) {
    int z = a.entrada.zoom;
    // 固定视图时缩放只是地图的，两种界面都是：网格仍是 640×480。
    if (z == 0) return;
    int maxima = a.gpu.vista_fija() ? a.gpu.escala() : a.gpu.escala_maxima();
    int actual = a.cfg.zoom > 0 ? std::min(a.cfg.zoom, maxima) : maxima;
    int nuevo = z == 2 ? 0 : std::clamp(actual + z, 1, maxima);
    if (nuevo == maxima) nuevo = 0;  // 上限是自动的那个：跟随窗口
    if (nuevo == a.cfg.zoom) return;
    a.cfg.zoom = nuevo;
    guardar_config(a.cfg);
}

// 死亡提示与重启按钮（`C_Restart`）。待办：原版对话框。窗口从后到前，每个在自己的层（`Gpu::nivel_ventana`）。指针下不是最上面的那些收不到指针，所以它们的按钮不会被别的窗口的点击碰到；拖东西时除外：
// 松手由拖出来的那个窗口处理。

void dibujar_ventanas(App& a) {
    EntradaFrame& e = a.entrada;
    const int mx = e.mx, my = e.my;
    const bool arrastre = a.arrastrando || a.arrastrando_hechizo || a.arrastrando_atajo >= 0 || a.ventana_arrastrada >= 0;
    // Esc 关闭所有窗口。NPC 与社交窗口画的时候自己处理（设置是模态的：`app.cpp`）；对话框、聊天与在选目标的法术或宠物先把它吃掉。卷轴在等目标时，Esc 只取消那个（`inventario_ui.cpp`）。
    // 拖东西时不关：松手由拖出来的窗口处理。交换也不关：那会把 trade 留在开着。
    if (e.escape && !a.usar_sobre && !arrastre) {
        // 原版：Esc 且没开着东西时显示退出菜单（0x457352）。
        const bool abierta_alguna = alguna_ventana_abierta(a);
        close_listed_windows(a);
        if (!a.cfg.ui_simple && !abierta_alguna) a.ventana_salida = true;
    }
    for (int i = 0; i < static_cast<int>(IdVentana::CANTIDAD); ++i) {
        const IdVentana v = static_cast<IdVentana>(a.orden_ventanas[i]);
        if (!arrastre && a.ventana_arriba >= 0 && a.ventana_arriba != static_cast<int>(v)) e.mx = e.my = -10000;
        a.gpu.nivel_ventana(static_cast<u32>(i + 1));
        a.ventana_sobre_otra = tapa_a_otra(a, v);
        switch (v) {
        case IdVentana::ESTADO: if (a.ventana_estado) dibujar_estado(a); break;
        case IdVentana::INVENTARIO: if (a.ventana_inventario) dibujar_inventario(a); break;
        case IdVentana::HECHIZOS: if (a.ventana_hechizos) dibujar_hechizos(a); break;
        case IdVentana::NPC: dibujar_npc(a); break;
        case IdVentana::SALIDA: dibujar_salida(a); break;
        case IdVentana::SOCIAL: dibujar_social(a); break;
        case IdVentana::INTERCAMBIO: dibujar_intercambio(a); break;
        case IdVentana::VOLUMEN: dibujar_volumen(a); break;
        case IdVentana::HPMP: dibujar_hpmp_flotante(a); break;
        case IdVentana::TIENDA_PRIV: dibujar_tienda_original(a); break;
        case IdVentana::LISTA: dibujar_lista_orig(a); break;
        case IdVentana::MASCOTA: dibujar_mascota_orig(a); break;
        case IdVentana::DESTINO: dibujar_destino_orig(a); break;
        case IdVentana::CARTEL: dibujar_cartel(a); break;
        case IdVentana::COCINA: dibujar_cocina(a); break;
        default: break;
        }
        e.mx = mx;
        e.my = my;
    }
    a.ventana_sobre_otra = false;
    a.gpu.nivel_ventana(0);
}

// 失明与麻痹、睡眠、冰冻等提示（世界顶部居中）。
void dibujar_estados_alterados(App& a, int w, int h) {
    const EstadoJugador& j = a.mundo.jugador;
    if (j.ceguera && a.cfg.ui_simple) {  // 遮罩画在世界里：地图缩放时用它自己的逻辑像素
        const float z = a.gpu.zoom_mundo();
        a.g->gpu().rectangulo(0, 0, static_cast<int>(std::ceil(w / z)), static_cast<int>(std::ceil(h / z)), clave_orden(CAPA_EFECTOS, PROF_CEGUERA), rgba(0, 0, 0, j.ceguera == 2 ? 200 : 245));
    }
    const char* t = nullptr;
    switch (j.inmovil) {
    case PARALISIS: case PARALISIS_2: t = "Paralyzed"; break;
    case SUENO: t = "Asleep"; break;
    case CONGELADO: t = "Frozen"; break;
    case ATURDIDO: t = "Stunned"; break;
    case ATADO: t = "Bound"; break;
    default: break;
    }
    if (a.modo_pk) {  // PK 模式提示，右上角
        a.g->gpu().rectangulo(w - 40, 40, 32, ALTO_GLIFO + 8, clave_orden(CAPA_UI, 20), rgba(110, 20, 20, 220));
        a.g->texto_sombra("PK", static_cast<float>(w - 32), 44.0f, clave_orden(CAPA_UI_TEXTO, 20), rgba(255, 210, 200));
    }
    if (!t) return;
    const int tw = ancho_texto(t, std::strlen(t));
    a.g->gpu().rectangulo(w / 2 - tw / 2 - 8, 40, tw + 16, ALTO_GLIFO + 8, clave_orden(CAPA_UI, 20), rgba(60, 20, 20, 210));
    a.g->texto_sombra(t, static_cast<float>(w / 2 - tw / 2), 44.0f, clave_orden(CAPA_UI_TEXTO, 20), rgba(255, 200, 160));
}

void dibujar_muerte(App& a) {
    if (!a.mundo.jugador.muerto) {
        a.t_muerte = 0;  // 复活了也一样（S_Resurrection）
        return;
    }
    if (!a.cfg.ui_simple) {  // 原版：没有死亡对话框，直接弹 Esc 菜单（0x457620）；它的按钮 1 是重开
        if (a.t_muerte == 0) {
            a.t_muerte = a.entrada.ahora_ms;
            a.ventana_salida = true;
        }
        return;
    }
    Graficos& g = *a.g;
    const Vista vi = vista(a);
    const int w = 200, h = 64, x = vi.w / 2 - w / 2, y = vi.panel_y / 2 - h / 2;
    g.gpu().rectangulo(x, y, w, h, clave_orden(CAPA_UI, 20), rgba(10, 8, 6, 235));
    g.gpu().rectangulo(x, y, w, 1, clave_orden(CAPA_UI, 21), rgba(150, 130, 90));
    g.gpu().rectangulo(x, y + h - 1, w, 1, clave_orden(CAPA_UI, 21), rgba(150, 130, 90));
    const char* t = "You have died.";
    g.texto(t, x + (w - ancho_texto(t, std::strlen(t))) / 2, y + 12, clave_orden(CAPA_UI_TEXTO, 20), rgba(255, 120, 100));
    bool pedir = ui::boton_texto(g, a.entrada, "Restart", x + w / 2 - 40, y + 34, 80, 18);
    if (a.t_muerte == 0) a.t_muerte = a.entrada.ahora_ms;
    if (pedir) reiniciar(a);
}

// 旁观模式（自己角色的幽灵标志）：返回按钮（`C_ExitGhost`），顶部居中。
void dibujar_espectador(App& a) {
    const Slot s = a.mundo.objetos.buscar(a.mundo.jugador.id);
    if (s == SIN_SLOT || !(a.mundo.objetos.col<O_FLAGS>()[s] & FLAG_FANTASMA)) return;
    const Vista vi = vista(a);
    if (ui::boton_texto(*a.g, a.entrada, "Leave spectator mode", vi.w / 2 - 80, 70, 160, 20)) enviar(a, Escritor(a.op, Cli::EXITGHOST));
}

void dibujar_depuracion(App& a) {
    Graficos& g = *a.g;
    Slot s = a.mundo.objetos.buscar(a.mundo.jugador.id);
    char t[200];
    std::snprintf(t, sizeof t, "%.0f fps  cpu %.2f ms (max %.2f, decod %.2f)  asign %llu  %u inst  %u draw  %zu obj  %u pag  %dx%d x%d  mapa %u (%u,%u)",
                  a.fps, a.ms_cpu, a.ms_cpu_max, a.ms_decod, static_cast<unsigned long long>(a.asign_frame_max), a.gpu.instancias_ultimo_frame(), a.gpu.llamadas_ultimo_frame(), a.mundo.objetos.tamano(),
                  a.gpu.paginas_usadas(), a.gpu.ancho(), a.gpu.alto(), a.gpu.escala(), a.mundo.mapa, s != SIN_SLOT ? a.mundo.objetos.col<O_X>()[s] : 0,
                  s != SIN_SLOT ? a.mundo.objetos.col<O_Y>()[s] : 0);
    g.texto_sombra(t, 4, 4, clave_orden(CAPA_UI_TEXTO, 0), rgba(180, 255, 180));
}

// Shift+F3 的计数器：时间含整帧；F3 另外给 CPU 的时间。
void dibujar_fps(App& a) {
    if (a.fps <= 0) return;  // 还没过测量开始后的第一秒
    char t[32];
    const int n = std::snprintf(t, sizeof t, "%.0f fps  %.1f ms", a.fps, 1000.0f / a.fps);
    a.g->texto_sombra(t, static_cast<float>(a.gpu.ancho() - ancho_texto(t, static_cast<size_t>(n)) - 6), 4,
                      clave_orden(CAPA_UI_TEXTO, 0), rgba(180, 255, 180));
}

// 光标：法术在等目标时是圆圈；怪物上（或 Ctrl 时别的角色、NPC，即攻击它）是剑；否则是手（界面上也是）。待用的 "Select a target."（0x469f1f）：exe 的 setter 0x402490 把用途
// 存在 [0x81654c]、射程在 [0x816548]，除射程外重试的法术外，所有调用者都是 15；目标（指针下对象，没有就是格子）在射程内当 |dx| ≤ 射程且 |dy| ≤ 射程（exe 把 x 复制后与 2 × 射程
// 比）。
constexpr int PENDING_USE_RANGE = 15;
bool pending_target_in_range(App& a, ObjId id) {
    const TablaObjetos& o = a.mundo.objetos;
    const Slot me = o.buscar(a.mundo.jugador.id);
    if (me == SIN_SLOT) return false;
    const int ox = o.col<O_X>()[me], oy = o.col<O_Y>()[me];
    int tx, ty;
    const Slot s = id ? o.buscar(id) : SIN_SLOT;
    if (s != SIN_SLOT) {
        tx = o.col<O_X>()[s];
        ty = o.col<O_Y>()[s];
    } else {  // 没有对象：指针下的格子（用世界像素坐标从角色中心反推）
        const Vista vi = vista_mundo(a);
        const double rx = (raton_mundo_x(a) - vi.cx) / 24.0, ry = (raton_mundo_y(a) - vi.cy) / 12.0;
        tx = ox + static_cast<int>(std::lround((rx - ry) / 2));
        ty = oy + static_cast<int>(std::lround((rx + ry) / 2));
    }
    return std::abs(tx - ox) <= PENDING_USE_RANGE && std::abs(ty - oy) <= PENDING_USE_RANGE;
}

// 原版界面的选择器（0x469e40，`docs/fork/RE_HUD.md`）：在 16 个光标状态中选一个。本分支没有 tile 标志、类型 7 / 13 的数据、选定法术的快捷方式与"忙"动作层，所以状态 14、16 与
//  8 的快捷变体从不被选中（RE_ROUND6）。
void elegir_cursor_original(App& a, u64 ahora) {
    // exe 的 setter 0x477c90 是持久的：一个状态保持到另一个处理者设另一个。`seguir` 保留最后一个。
    auto poner = [&](int estado) {
        a.cursor_estado_orig = estado;
        if (a.cursores[static_cast<int>(cursor_estado(estado))]) a.cursor = cursor_estado(estado);
    };
    auto seguir = [&] { poner(a.cursor_estado_orig); };
    const int html = a.cursor_html;
    a.cursor_html = 0;  // 绘制时页面会重新设置它
    const bool alt = (SDL_GetModState() & SDL_KMOD_ALT) != 0;  // [0x702dd5]；Ctrl 是 [0x702dd6]（0x456bb0）
    const bool ataque = a.modo_ataque, pk = a.modo_pk;  // Ctrl+X [0x703105]，选项 "pk" [0x6f1dac]
    const Vista vi = vista(a);
    const bool sobre_ventana = sobre_alguna_ventana(a);
    const bool sobre_hud = !sobre_ventana && (a.entrada.my >= vi.panel_y || sobre_barra(a));
    if (a.gm_apuntando) return poner(11);
    // 把背包物品拖过拖拽阈值（网格 0x44f306 / 0x44f48b）：处处 5；世界里放到可去的对象上（0x469e74：0x4cdfc0，角色 / NPC / 活怪物）13，否则 5。
    if (a.arrastrando) {
        if (sobre_ventana || sobre_hud) return poner(5);
        const ObjId id = objeto_bajo_puntero(a, false, false);
        const Slot s = id ? a.mundo.objetos.buscar(id) : SIN_SLOT;
        const u8 c = s != SIN_SLOT ? clase_objeto(a, s) : 0;
        return poner(c == 5 || c == 6 || c == 10 || c == 12 ? 13 : 5);
    }
    // 窗口先于世界拿鼠标（派发 0x4576e0）。NPC 页面：文本上 1，链接上 3（0x436f8a 0x436f9f）；按钮、网格、列表行、编辑框与滚动条：3（0x4133e3、0x45208a、0x4be1a9、0
    // x4c3d9f、0x4223c3）。带选择回调的背包网格（在等所选对象的卷轴，0x44f3a5）：在上面时 9。
    if (sobre_ventana && a.usar_sobre && lin::sobre_ventana(a, IdVentana::INVENTARIO)) return poner(9);
    if (sobre_ventana) return poner(html ? html : 3);
    if (sobre_hud) {
        // 下方面板：聊天记录 1（0x41f8ef）；其按钮、快捷格与编辑行 3（0x41c02a、0x4b1cd8、0x4c3d9f）。
        const AreaChat ac = area_chat(a);
        if (ui::sobre(a.entrada, ac.zona_x, ac.zona_y, ac.zona_w, ac.zona_h)) return poner(1);
        return poner(3);
    }
    // 指针下格子是地图传送门（tile 标志 2，从 `.s32` 的传送门记录在 0x460ddc 设定）且那里没对象、也没待处理：14，在对象选择器之前（0x469792）。
    const bool pendiente = a.hechizo_apuntando || a.mascota_eligiendo || a.item_apuntando;
    auto portal_bajo_puntero = [&] {
        const TablaObjetos& o = a.mundo.objetos;
        const Slot me = o.buscar(a.mundo.jugador.id);
        if (me == SIN_SLOT) return false;
        const Vista vm = vista_mundo(a);
        const double rx = (raton_mundo_x(a) - vm.cx) / 24.0, ry = (raton_mundo_y(a) - vm.cy) / 12.0;
        const int tx = o.col<O_X>()[me] + static_cast<int>(std::lround((rx - ry) / 2));
        const int ty = o.col<O_Y>()[me] + static_cast<int>(std::lround((rx + ry) / 2));
        return es_portal(a.mundo, a.rec, tx, ty);
    };
    if (!pendiente && !objeto_bajo_puntero(a, false, true) && portal_bajo_puntero()) return poner(14);
    if (a.pesca.activa) return poner(16);  // 浮标在外面时的鱼竿（0x469e53）
    if (pendiente) {
        // 射程内的目标：目标圈（8），或按 Ctrl 或 pk 选项时 15（0x469f85）；射程外：11（0x46a344）。
        if (!pending_target_in_range(a, objeto_bajo_puntero(a))) return poner(11);
        return poner(a.entrada.ctrl || pk ? 15 : 8);
    }
    const ObjId id = objeto_bajo_puntero(a, false, true);
    const Slot s = id ? a.mundo.objetos.buscar(id) : SIN_SLOT;
    // 按住 Ctrl，有对象或没有（0x469fb1）：Alt 7、攻击模式 15，否则 6。
    if (a.entrada.ctrl) return poner(alt ? 7 : ataque ? 15 : 6);
    if (s == SIN_SLOT) return poner(3);
    if (vendedor(a, id)) return poner(4);  // 私人商店（对象字节 +4，0x46a060）：4
    const TablaObjetos& o = a.mundo.objetos;
    const bool yo = id == a.mundo.jugador.id;
    switch (clase_objeto(a, s)) {  // 跳转表 0x46a358
    case 2: case 3: return poner(10);  // 尸体：10（攻击模式拿法术武器时是 8，未建模）
    case 4: case 14: case 15: return poner(9);
    case 7: case 13: return poner(14);
    case 6: case 12: return poner(ataque && pk ? 15 : 4);  // NPC / 自己的宠物：嘴唇；15 需要攻击模式且开 pk（0x46a1ed）
    case TIPO_MONSTRUO:  // 0x46a09f：Alt 7；攻击模式：pk 时 15，否则 8；不然是剑 6
        if (yo) return poner(3);
        return poner(alt ? 7 : ataque ? (pk ? 15 : 8) : 6);
    case 5: case 11: {  // 别人的角色或宠物（0x46a27a）
        if (yo) return poner(ataque ? (pk ? 15 : 8) : 3);
        // 粉色那个（被标记 PK，+0x50）是目标：Alt 7、攻击模式 8 / 15，否则剑 6。
        if (ahora < o.col<O_ROSA>()[s]) return poner(alt ? 7 : ataque ? (pk ? 15 : 8) : 6);
        if (ataque) return poner(pk ? 15 : 8);
        if (pk) return poner(15);
        // 两个都没有：没有 setter；之前剩的嘴唇 / 剑变成 3（0x46a31e）。
        if (a.cursor_estado_orig == 4 || a.cursor_estado_orig == 6) return poner(3);
        return seguir();
    }
    default: return poner(3);  // 物件 9、门 8（按 tile flag 的分支未建模），其余
    }
}

void elegir_cursor(App& a, u64 ahora) {
    if (!a.cfg.ui_simple) return elegir_cursor_original(a, ahora);
    if (a.hechizo_apuntando || a.mascota_eligiendo || a.item_apuntando || a.gm_apuntando) {
        a.cursor = Cursor::OBJETIVO;
        return;
    }
    const Vista vi = vista(a);
    if (a.entrada.my >= vi.panel_y || sobre_alguna_ventana(a) || sobre_barra(a)) return;
    ObjId id = objeto_bajo_puntero(a);
    Slot s = id ? a.mundo.objetos.buscar(id) : SIN_SLOT;
    if (s == SIN_SLOT) return;
    // 玩家的店：クリック走到他跟前并请求列表。按 Ctrl 就攻击他。
    if (vendedor(a, id) && !a.entrada.ctrl) {
        a.cursor = Cursor::MONEDA;
        return;
    }
    u8 tipo = tipo_objeto(a, s);
    const bool propia = mascota_propia(a, s) && !a.entrada.ctrl;  // 不按 Ctrl 时是自己和她说话（不攻击）
    if ((tipo == TIPO_MONSTRUO && !mascota_sin_ctrl(a, s) && !propia) || (a.entrada.ctrl && tipo != TIPO_ITEM) ||
        (a.modo_pk && tipo == TIPO_PERSONAJE))
        a.cursor = Cursor::ESPADA;
    else if ((es_npc(a, s) || propia) && tipo != TIPO_PUERTA && !mascota_sin_ctrl(a, s))  // 不按 Ctrl 时点击是和他说话
        a.cursor = Cursor::LABIOS;
}

}  // 匿名命名空间结束

void reiniciar(App& a) {
    enviar(a, cmd::reiniciar(a.op));
    reiniciar_jugador(a.mundo);
    a.objetivo = 0;
    a.hablar_objetivo = false;
    a.fin_ataque = 0;
    a.t_muerte = 0;
}

// 指针下的活对象（多个时最前面的），用上一帧的矩形。
ObjId objeto_bajo_puntero(const App& a, bool incluir_propio, bool incluir_muertos) {
    const float mx = raton_mundo_x(a), my = raton_mundo_y(a);  // 这些矩形在世界坐标里
    const TablaObjetos& o = a.mundo.objetos;
    const App::ObjetoEnPantalla* mejor = nullptr;
    int mejor_clase = -1;
    for (const App::ObjetoEnPantalla& r : a.en_pantalla) {
        if ((r.id == a.mundo.jugador.id && !incluir_propio) || mx < r.x0 || mx >= r.x1 || my < r.y0 || my >= r.y1) continue;
        const Slot s = o.buscar(r.id);
        if (s == SIN_SLOT || (!incluir_muertos && o.col<O_ESTADO>()[s] == ESTADO_MUERTO)) continue;
        // 原版界面（0x469d90 用 0x46a450 排序命中）：自己的角色在最后，然后按对象类别高的在前（怪物 > NPC > 角色 > 尸体）；简单界面取最前面的。
        const int clase = a.cfg.ui_simple ? 0 : r.id == a.mundo.jugador.id ? -2 : clase_objeto(a, s);
        if (!mejor || clase > mejor_clase || (clase == mejor_clase && r.profundidad > mejor->profundidad)) {
            mejor = &r;
            mejor_clase = clase;
        }
    }
    return mejor ? mejor->id : 0;
}

// 由 (dx, dy)（分量截到 −1..1）得出的方向（0–7）；(0, 0) 时 −1。
int direccion_de(int dx, int dy) {
    dx = (dx > 0) - (dx < 0);
    dy = (dy > 0) - (dy < 0);
    for (int d = 0; d < 8; ++d)
        if (DIR_DX[d] == dx && DIR_DY[d] == dy) return d;
    return -1;
}


void dibujar_captura(App& a) {
    // 非交互渲染（`LIN_RENDER`）：画以指定格子为中心的地图，过几帧后（让图集把 tile 传上去，同探索者）存 PNG 并退出。
    const Vista vi = vista_mundo(a);
    const double cam_x = a.render.x, cam_y = a.render.y;
    segmento(a.mundo, a.rec, a.render.x, a.render.y);  // 第一帧就强制加载中间段（同步）
    const double ox = vi.cx - 24 - mundo_px(cam_x, cam_y);
    const double oy = vi.cy - 12 - mundo_py(cam_x, cam_y);
    actualizar_segmentos(a.mundo, a.render.x, a.render.y, radio_segmentos(vi));
    dibujar_suelo(a, cam_x, cam_y, ox, oy);
    dibujar_objetos_mapa(a, cam_x, cam_y, ox, oy);
    if (a.frames_en_pantalla >= 45) {
        a.gpu.pedir_captura(a.render.salida);
        a.salir = true;
    }
}

// 原版的 GM 快捷键 Ctrl+Y / Ctrl+Z（0x409430 / 0x409380）："Select a target."（文本 179），然后把点到的对象 id 用 opcode 83（cd）发出。Ctrl+Z 每
//  1.5 秒重发，再 20 次（定时器 0x409320）。
void procesar_gm_apuntado(App& a, u64 ahora) {
    EntradaFrame& e = a.entrada;
    if (a.gm_apuntando) {
        if (!a.es_gm || e.clic_derecho || e.escape) {
            a.gm_apuntando = 0;
            e.escape = false;
        } else if (e.pulsado && !sobre_alguna_ventana(a) && !sobre_barra(a)) {
            a.clic_consumido = true;
            const ObjId obj = objeto_bajo_puntero(a, true);
            if (obj && a.mundo.objetos.buscar(obj) != SIN_SLOT) {
                enviar(a, cmd::inventario_mascota(a.op, obj));
                a.gm_objetivo = a.gm_apuntando == 2 ? obj : 0;
                a.gm_repeticiones = 0;
                a.gm_proximo_ms = ahora + 1500;
            }
            a.gm_apuntando = 0;  // 点地面即取消
        }
    }
    if (a.gm_objetivo && ahora >= a.gm_proximo_ms) {
        enviar(a, cmd::inventario_mascota(a.op, a.gm_objetivo));
        a.gm_proximo_ms = ahora + 1500;
        if (++a.gm_repeticiones >= 20) a.gm_objetivo = 0;
    }
}

void frame_juego(App& a) {
    Graficos& g = *a.g;
    u64 ahora = a.entrada.ahora_ms;
    if (a.pantalla == Pantalla::CARGANDO || !a.mundo.en_juego) {
        g.texto("Cargando...", a.gpu.ancho() / 2 - 30, a.gpu.alto() / 2 - 6, clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 255, 254));
        return;
    }
    if (a.entrada.alt_c) a.ventana_estado = !a.ventana_estado;
    if (a.entrada.alt_i) a.ventana_inventario = !a.ventana_inventario;
    // Tab：开关背包（新增的快捷键；原版客户端没用它）。留给真正用它的窗口：
    // 布告栏用 Tab 换焦点，文本框和聊天也占着键盘。
    if (a.entrada.tab && !a.tablon.id && !escribiendo_en_ventana(a) && !a.escribiendo_chat)
        a.ventana_inventario = !a.ventana_inventario;
    // M：开关地图（整幅图等比例放大；再按一次关掉）。打字时不抢。
    if (a.entrada.tecla_m && !escribiendo_en_ventana(a) && !a.escribiendo_chat) alternar_mapa(a);
    switch (a.entrada.atajo_ctrl) {  // 原版客户端：Ctrl+字母打开对应窗口
    case 'I': a.ventana_inventario = !a.ventana_inventario; break;
    case 'A': a.ventana_estado = !a.ventana_estado; break;
    case 'S': a.ventana_hechizos = !a.ventana_hechizos; break;
    case 'Q': a.ventana_salida = !a.ventana_salida; break;
    case 'C': alternar_comunidad(a); break;
    case 'V': alternar_opciones(a); break;
    case 'H': alternar_ayuda(a); break;
    case 'P':  // 原版：截图（BMP）存到 Capture 目录
        tomar_captura(a);
        break;
    // 只有原版界面才有这些（Ctrl+R：见下；Ctrl+M 在美版客户端的快捷键表里没有处理函数）。
    case 'X':  // 攻击模式：反转本地字节 [0x703105]（0x456e30），静默、不发包
        if (!a.cfg.ui_simple) a.modo_ataque = !a.modo_ataque;
        break;
    case 'T':  // 循环切换聊天窗口大小（0x421330）
        if (!a.cfg.ui_simple) a.chat_tam = static_cast<u8>((a.chat_tam + 1) % 4);
        break;
    case 'O':  // 聊天颜色调色板（0x456dc3）
        if (!a.cfg.ui_simple) a.paleta_chat = !a.paleta_chat;
        break;
    case 'R':  // 浮动血蓝条：反转选项字节 [0x6ddf90]（0x456d26）
        if (!a.cfg.ui_simple) a.cfg.opciones_orig ^= 1 << OPC_FLOATHPMP, guardar_config(a.cfg);
        break;
    case 'Y': case 'Z':  // 仅 GM：选一个目标，发 opcode 83（Ctrl+Z 重复）
        if (!a.cfg.ui_simple && a.es_gm) {
            a.gm_apuntando = a.entrada.atajo_ctrl == 'Y' ? 1 : 2;
            a.chat.agregar("Select a target.", rgba(255, 230, 120), CHAT_SISTEMA);
        }
        break;
    default: break;
    }

    cambiar_zoom(a);
    const Vista vi = vista(a);
    // 先移动再算镜头，这样刚开始一步的那一帧里
    // 镜头和角色用的是同一个位置。玩家永远在正中。
    actualizar_ventanas(a);
    procesar_hechizos(a, ahora);
    procesar_item_apuntado(a);
    procesar_gm_apuntado(a, ahora);
    procesar_mascotas(a);
    teclas_lista_tienda(a);  // 在快捷栏和聊天行抢数字键之前
    procesar_barra(a);
    if (a.cfg.ui_simple) {  // 自动增益与自动喝药的宏：只在简易界面
        procesar_autopocion(a);  // 排在自动增益之前：两者都到点时先治疗
        procesar_autobuffs(a);
    }
    procesar_npc(a, ahora);
    elegir_cursor(a, ahora);
    mover_jugador(a, ahora);
    Slot s = a.mundo.objetos.buscar(a.mundo.jugador.id);
    double cam_x = 0, cam_y = 0;
    if (s != SIN_SLOT) {
        // 世界 → 屏幕的带小数位移：GPU 把它映射到最近的实像素（1 / 逻辑像素的缩放），于是相机平滑移动、整个世界一起位移。
        if (a.cfg.camara_a_saltos) posicion_visible(a.mundo, s, ahora, cam_x, cam_y);
        else posicion_interpolada(a.mundo, s, ahora, cam_x, cam_y);
    }
    // 世界 → 屏幕的位移是小数：GPU 把它落到最近的像素
    // （1/逻辑像素的比例），所以镜头平滑移动，整个世界一起跟着动。
    const Vista vm = vista_mundo(a);  // 世界，用它自己的逻辑像素（仅地图缩放）
    double ox = vm.cx - 24 - mundo_px(cam_x, cam_y);
    double oy = vm.cy - 12 - mundo_py(cam_x, cam_y);

    actualizar_segmentos(a.mundo, static_cast<int>(cam_x), static_cast<int>(cam_y), radio_segmentos(vm));
    dibujar_suelo(a, cam_x, cam_y, ox, oy);
    dibujar_objetos_mapa(a, cam_x, cam_y, ox, oy);
    dibujar_personajes(a, ahora, ox, oy);
    dibujar_efectos_mapa(a, ahora, ox, oy);
    dibujar_efectos(a, ahora, ox, oy);
    dibujar_pesca(a, ahora, ox, oy);
    aplicar_luz(a, ahora);
    dibujar_clima(a, vm.w, vm.panel_y, ahora);
    dibujar_estados_alterados(a, vi.w, vi.h);
    a.teclas_f_y = -1;  // 绘制原版面板时由 dibujar_panel 定位
    if (a.cfg.ui_simple) {
        dibujar_panel_simple(a);
        // 两列按钮，紧挨在小地图左边（lado = 聊天区的高度）。
        const int lado = (CHAT_FILAS + 1) * ALTO_GLIFO;
        dibujar_botones_texto(a, vi.w - MARGEN_SIMPLE - lado - 8, vi.panel_y + 10);
    } else {
        dibujar_panel(a);
    }
    dibujar_barra(a, vi.panel_y - 36 - 6);
    if (a.cfg.ui_simple) {  // 客户端的宏，原版客户端里没有
        dibujar_autobuffs(a);
        dibujar_boton_pocion(a);
    }
    dibujar_mascotas(a);
    if (a.cfg.ui_simple) dibujar_grupo(a);  // 额外的分支：原版没有常驻队伍列表（S_Party 是打开一个页面）
    // 商店、布告栏和邮件压在其他窗口之上（第 30 层）；数量对话框在最上面。
    a.gpu.nivel_ventana(30);
    dibujar_tienda(a);
    dibujar_tablon(a);
    dibujar_correo(a);
    dibujar_casas(a);
    dibujar_mapa_item(a);
    a.gpu.nivel_ventana(0);
    dibujar_castillos(a);
    a.gpu.nivel_ventana(NIVEL_SOBRE_VENTANAS);
    dibujar_forma(a);
    dibujar_pregunta(a);
    a.gpu.nivel_ventana(NIVEL_SOBRE_VENTANAS);
    dibujar_cantidad(a);
    a.gpu.nivel_ventana(0);
    dibujar_reinicio(a);
    dibujar_destino(a);
    if (a.cfg.ui_simple) dibujar_minimapa(a, cam_x, cam_y);  // 原版面板没有小地图
    a.gpu.nivel_ventana(0);
    dibujar_chat(a);
    dibujar_ventanas(a);
    dibujar_efectos_activos(a, ahora);
    // 对话框与提示：压在所有窗口之上。
    a.gpu.nivel_ventana(NIVEL_SOBRE_VENTANAS);
    dibujar_ayuda_teclas(a);
    dibujar_muerte(a);
    dibujar_espectador(a);
    if (a.cfg.mostrar_fps) dibujar_fps(a);
    a.gpu.nivel_ventana(0);
    if (a.depuracion) dibujar_depuracion(a);
}

}  // lin 命名空间结束
