// 游戏窗口：每个在哪、拖标题栏移动（位置存在 `settings.ini`，"ventanas="）、打开它们的按钮（Options 开设置，`ajustes_ui.cpp`）。 - **不移动时**每个都在原来的位置：背包贴右
// 边框，状态与法术在它左边（看哪几个开着），NPC 对话框在左边。 - **按钮：** 原版界面用面板上的（1005–1012.img：魔法、状态、选项、背包，各有高亮版）；简单界面用聊天输入行上的文本按钮。
#include <algorithm>
#include <charconv>
#include <cstring>
#include <filesystem>
#include "app/app.h"
#include "proto/comandos.h"

namespace lin {

namespace {

constexpr std::string_view NOMBRES[] = {"estado", "inventario", "hechizos", "npc", "salida", "social", "intercambio", "volumen", "hpmp", "tiendapriv", "lista", "mascota", "destino", "cartel", "cocina"};
static_assert(std::size(NOMBRES) == static_cast<size_t>(IdVentana::CANTIDAD));
static_assert(static_cast<int>(IdVentana::CANTIDAD) == 15, "App::orden_ventanas se inicializa con 0..14");
constexpr int ANCHO_SALIDA = 200, ALTO_SALIDA = 120;
// 原版退出窗口（客户端绘制 0x4a1570，构建 0x4a1180）：背景 1058 在 (7,7)，边框 1059，装饰 1060 在 (0,6)，关闭按钮在 (108,11)，按钮 Restart 1063 / Quit1
// 065 / Cancel 1067（hover +1）在 x 31、y 34/52/70。
constexpr int EXIT_W = 130, EXIT_H = 112;
constexpr int SEPARACION = 4, MARGEN = 7;
constexpr int PASO_LUGAR = 8;  // 试放窗口位置时每次尝试之间隔的像素

// 窗口 id 转数组下标。
int indice(IdVentana v) { return static_cast<int>(v); }

// 住在客户端弹出列表（0x4d0f30：最多 4 个开着，第 5 个关最旧的）里、共用 0x47bcd0 拖拽区的原版界面窗口：背包、状态、法术书、交换，以及宠物背包只在列表里。
bool original_listed(const App& a, IdVentana v) {
    if (a.cfg.ui_simple) return false;
    return v == IdVentana::ESTADO || v == IdVentana::INVENTARIO || v == IdVentana::HECHIZOS || v == IdVentana::INTERCAMBIO ||
           v == IdVentana::MASCOTA || v == IdVentana::COCINA;
}
// 这个窗口能不能拖动（原版风格）。
bool original_draggable(const App& a, IdVentana v) { return original_listed(a, v) && v != IdVentana::MASCOTA; }
constexpr int MAX_LISTED_WINDOWS = 4;
// 拖拽区的矩形（0x47bcd0），相对窗口：背包/状态 (0,5,191,25)，交换宽 199，法术书 (6,9,197,29)。
Rect original_drag_handle(IdVentana v) {
    if (v == IdVentana::HECHIZOS) return {6, 9, 197, 29};
    return {0, 5, v == IdVentana::INTERCAMBIO ? 199 : 191, 25};
}

// 从 settings.ini 读窗口位置。
void cargar_posiciones(App& a) {
    a.ventanas_cargadas = true;
    for (int i = 0; i < indice(IdVentana::CANTIDAD); ++i) {
        std::string_view v = valor_de_personaje(a.cfg.ventanas, NOMBRES[i]);
        size_t coma = v.find(',');
        if (v.empty() || coma == std::string_view::npos) continue;
        PosVentana& p = a.pos_ventanas[i];
        std::from_chars(v.data(), v.data() + coma, p.x);
        std::from_chars(v.data() + coma + 1, v.data() + v.size(), p.y);
        p.movida = true;
    }
}

// 把窗口位置写回 settings.ini。
void guardar_posiciones(App& a) {
    for (int i = 0; i < indice(IdVentana::CANTIDAD); ++i) {
        const PosVentana& p = a.pos_ventanas[i];
        if (p.movida) poner_valor_de_personaje(a.cfg.ventanas, NOMBRES[i], std::to_string(p.x) + ',' + std::to_string(p.y));
    }
    guardar_config(a.cfg);
}

// 原来的位置（没移动过）。贴右边框的背包、状态与法术依次往左叠：每个在前面那些（开着且在原位）的左边（移走了就腾出它的位置）。
Rect por_defecto(const App& a, IdVentana v) {
    const int y = ui::VENTANA_Y;
    // 原版客户端带边框的窗口用边框图的尺寸。
    auto ancho = [&](IdVentana o) {
        if (!uses_original_frame(a, o)) return ui::VENTANA_ANCHO;
        return o == IdVentana::HECHIZOS ? SPELLBOOK_WINDOW_W : ORIGINAL_WINDOW_W;
    };
    const int w = ancho(v), h = !uses_original_frame(a, v) ? ui::VENTANA_ALTO : v == IdVentana::HECHIZOS ? SPELLBOOK_WINDOW_H : ORIGINAL_WINDOW_H;
    auto ocupa = [&](bool abierta_, IdVentana o) {
        const PosVentana& p = a.pos_ventanas[indice(o)];
        return abierta_ && !p.movida && !p.colocada ? ancho(o) + SEPARACION : 0;
    };
    // 贴屏幕右边那一叠的右边界。
    const int der_inv = a.gpu.ancho() - MARGEN;
    const int der_estado = der_inv - ocupa(a.ventana_inventario, IdVentana::INVENTARIO);
    const int der_hechizos = der_estado - ocupa(a.ventana_estado, IdVentana::ESTADO);
    if (!a.cfg.ui_simple && (v == IdVentana::INVENTARIO || v == IdVentana::ESTADO || v == IdVentana::HECHIZOS)) {
        // 原版默认值（0x44cf6a、0x4aefcb）：背包在 640−190，法术书在 640−207，状态在 0；以及 640×480 块的 0，在更宽的视图里居中（我们的标题条在视图之上，不在里面）。
        const int hx = (a.gpu.ancho() - 640) / 2;
        return {hx + (v == IdVentana::INVENTARIO ? 640 - ORIGINAL_WINDOW_W : v == IdVentana::HECHIZOS ? 640 - SPELLBOOK_WINDOW_W : 0),
                0, w, h};
    }
    switch (v) {
    case IdVentana::INVENTARIO: return {der_inv - w, y, w, h};
    case IdVentana::ESTADO: return {der_estado - w, y, w, h};
    case IdVentana::HECHIZOS: return {der_hechizos - w, y, w, h};
    case IdVentana::NPC:
        if (!a.cfg.ui_simple) {
            int nw, nh;
            original_npc_size(a, nw, nh);
            return {MARGEN, y, nw, nh};
        }
        return {MARGEN, y, w, h};
    case IdVentana::SALIDA:
        if (!a.cfg.ui_simple) return {(a.gpu.ancho() - EXIT_W) / 2, a.gpu.alto() / 3, EXIT_W, EXIT_H};
        return {(a.gpu.ancho() - ANCHO_SALIDA) / 2, a.gpu.alto() / 3, ANCHO_SALIDA, ALTO_SALIDA};
    case IdVentana::SOCIAL: return rect_social(a);
    case IdVentana::INTERCAMBIO: return rect_intercambio(a);
    case IdVentana::VOLUMEN: return rect_volumen(a);
    case IdVentana::HPMP: return rect_hpmp_flotante(a);
    case IdVentana::TIENDA_PRIV: return rect_tienda_original(a);
    case IdVentana::LISTA: return rect_lista_orig(a);
    case IdVentana::MASCOTA: return rect_mascota_orig(a);
    case IdVentana::DESTINO: return rect_destino_orig(a);
    case IdVentana::CARTEL: return rect_cartel(a);
    case IdVentana::COCINA: return rect_cocina(a);
    default: return {0, y, w, h};
    }
}

// 这个窗口是否打开。
bool abierta(const App& a, IdVentana v) {
    switch (v) {
    case IdVentana::ESTADO: return a.ventana_estado;
    case IdVentana::INVENTARIO: return a.ventana_inventario;
    case IdVentana::HECHIZOS: return a.ventana_hechizos;
    case IdVentana::NPC: return a.npc || a.tienda != TipoTienda::NINGUNA;
    case IdVentana::SALIDA: return a.ventana_salida;
    case IdVentana::SOCIAL: return a.ventana_social;
    case IdVentana::INTERCAMBIO: return a.intercambio.abierto;
    case IdVentana::VOLUMEN: return a.ventana_volumen;
    case IdVentana::HPMP: return hpmp_flotante_abierta(a);
    case IdVentana::TIENDA_PRIV: return tienda_original_abierta(a);
    case IdVentana::LISTA: return a.lista.abierta && !a.cfg.ui_simple;
    case IdVentana::MASCOTA: return mascota_orig_abierta(a);
    case IdVentana::DESTINO: return destino_orig_abierto(a);
    case IdVentana::CARTEL: return a.cartel.abierto;
    case IdVentana::COCINA: return cocina_abierta(a);
    default: return false;
    }
}

// 两个矩形是否相交。
bool solapan(const Rect& a, const Rect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

// 指针是否在某个窗口内。
bool contiene_puntero(const App& a, IdVentana v) {
    if (!abierta(a, v)) return false;
    Rect r = rect_ventana(a, v);
    return ui::sobre(a.entrada, r.x, r.y, r.w, r.h);
}

// 指针下最上面开着的（索引），或 −1。
int ventana_bajo_puntero(const App& a) {
    for (int i = indice(IdVentana::CANTIDAD) - 1; i >= 0; --i)
        if (contiene_puntero(a, static_cast<IdVentana>(a.orden_ventanas[i]))) return a.orden_ventanas[i];
    return -1;
}

// 把窗口提到最前。
void al_frente(App& a, IdVentana v) {
    u8* o = a.orden_ventanas;
    u8* fin = o + indice(IdVentana::CANTIDAD);
    std::rotate(std::find(o, fin, static_cast<u8>(v)), std::find(o, fin, static_cast<u8>(v)) + 1, fin);
}

// 没移动过就打开的窗口放哪：不挡别的开着的就用原位；否则从右上往左下扫（在快捷栏之上）找第一个空位。都没有就用原位（并在最前）。
void colocar(App& a, IdVentana v) {
    PosVentana& p = a.pos_ventanas[indice(v)];
    p.colocada = false;
    if (original_draggable(a, v)) return;  // 原版从不把窗口挪开
    if (p.movida || v == IdVentana::HPMP) return;  // 浮动血蓝条总是从顶部居中出现
    const Rect r = rect_ventana(a, v);
    auto libre = [&](const Rect& c) {
        for (int i = 0; i < indice(IdVentana::CANTIDAD); ++i) {
            const IdVentana o = static_cast<IdVentana>(i);
            if (o != v && o != IdVentana::HPMP && abierta(a, o) && solapan(c, rect_ventana(a, o))) return false;
        }
        return true;
    };
    if (libre(r)) return;
    const int abajo = a.barra_y > r.h ? a.barra_y - SEPARACION : a.gpu.alto();
    for (int y = ui::VENTANA_Y; y + r.h <= abajo; y += PASO_LUGAR) {
        for (int x = a.gpu.ancho() - r.w - MARGEN; x >= MARGEN; x -= PASO_LUGAR) {
            if (!libre({x, y, r.w, r.h})) continue;
            p.x = x;
            p.y = y;
            p.colocada = true;
            return;
        }
    }
}

// 像它自己的 X 那样关列表里的窗口（交换会在服务器取消）。
void cerrar_listada(App& a, IdVentana v) {
    switch (v) {
    case IdVentana::ESTADO: a.ventana_estado = false; break;
    case IdVentana::INVENTARIO: a.ventana_inventario = false; break;
    case IdVentana::HECHIZOS: a.ventana_hechizos = false; break;
    case IdVentana::MASCOTA: a.ventana_mascota = false; break;
    case IdVentana::COCINA: a.cocina.abierta = false; break;
    case IdVentana::INTERCAMBIO: enviar(a, cmd::cancelar_intercambio(a.op)); break;
    default: break;
    }
}

// 0x4d0f30：新开的窗口放到 4 格列表最前；列表满了就关最旧的（堆叠顺序最靠后的）。
void limitar_abiertas(App& a, IdVentana nueva) {
    int abiertas = 0;
    for (int i = 0; i < indice(IdVentana::CANTIDAD); ++i) {
        const IdVentana o = static_cast<IdVentana>(i);
        abiertas += original_listed(a, o) && abierta(a, o);
    }
    for (int k = 0; k < indice(IdVentana::CANTIDAD) && abiertas > MAX_LISTED_WINDOWS; ++k) {
        const IdVentana o = static_cast<IdVentana>(a.orden_ventanas[k]);  // 从后往前
        if (o == nueva || !original_listed(a, o) || !abierta(a, o)) continue;
        cerrar_listada(a, o);
        --abiertas;
    }
}

}  // 匿名命名空间结束

// 有没有任何窗口打开。
bool alguna_ventana_abierta(const App& a) {
    for (int i = 0; i < indice(IdVentana::CANTIDAD); ++i)
        // 浮动血蓝条始终存在
        if (static_cast<IdVentana>(i) != IdVentana::HPMP && abierta(a, static_cast<IdVentana>(i))) return true;
    return false;
}

// 关掉 config 里列出的那些窗口。
void close_listed_windows(App& a) {
    a.ventana_estado = a.ventana_inventario = a.ventana_hechizos = a.ventana_salida = false;
    if (!a.cfg.ui_simple && a.intercambio.abierto) enviar(a, cmd::cancelar_intercambio(a.op));  // Esc 取消挂起的交易
}

// 保存所有窗口的位置。
void guardar_posiciones_ventanas(App& a) { guardar_posiciones(a); }

// 每帧更新窗口状态（层级、位置）。
void actualizar_ventanas(App& a) {
    if (!a.ventanas_cargadas) cargar_posiciones(a);
    for (int i = 0; i < indice(IdVentana::CANTIDAD); ++i) {
        const IdVentana v = static_cast<IdVentana>(i);
        const bool ab = abierta(a, v);
        if (ab && !a.ventana_abierta_antes[i]) {
            colocar(a, v);
            al_frente(a, v);
            if (original_listed(a, v)) limitar_abiertas(a, v);
        }
        if (!ab) a.pos_ventanas[i].colocada = false;
        a.ventana_abierta_antes[i] = ab;
    }
    a.ventana_arriba = ventana_bajo_puntero(a);
    if (a.entrada.pulsado && a.ventana_arriba >= 0) al_frente(a, static_cast<IdVentana>(a.ventana_arriba));
    // 窗口里右键双击就关（WM_RBUTTONDBLCLK，背包 0x44d1b0 → 0x4d1200）。
    if (a.entrada.doble_derecho && a.ventana_arriba >= 0 && original_draggable(a, static_cast<IdVentana>(a.ventana_arriba))) {
        cerrar_listada(a, static_cast<IdVentana>(a.ventana_arriba));
        a.entrada.doble_derecho = a.entrada.clic_derecho = false;
        a.clic_consumido = true;
    }
}

// 某个窗口的矩形。
Rect rect_ventana(const App& a, IdVentana v) {
    Rect r = por_defecto(a, v);
    const PosVentana& p = a.pos_ventanas[indice(v)];
    if ((p.movida || p.colocada) && original_draggable(a, v)) {
        // 原版保持拖过的窗口整个在屏内（0x47bd90）。
        r.x = std::clamp(p.x, 0, std::max(0, a.gpu.ancho() - r.w));
        r.y = std::clamp(p.y, 0, std::max(0, a.gpu.alto() - r.h));
    } else if (p.movida || p.colocada) {
        // 标题栏始终在屏内（系统窗口缩小或缩放变化时窗口可能留在外面）。
        r.x = std::clamp(p.x, 40 - r.w, a.gpu.ancho() - 40);
        r.y = std::clamp(p.y, 0, a.gpu.alto() - ui::ALTO_TITULO);
    }
    return r;
}

// 指针是否在这个窗口上。
bool sobre_ventana(const App& a, IdVentana v) { return ventana_bajo_puntero(a) == indice(v); }

// 窗口里的滚动条。
void barra_scroll_ventana(App& a, ui::BarraScroll& st, int x, int y, int alto, u32 total, u32 visibles, u32& pos,
                          u64 clave, bool sobre_lista) {
    ui::barra_scroll(*a.g, a.entrada, st, x, y, 10, alto, total, visibles, pos, clave, sobre_lista);
    if (st.presionada) a.clic_consumido = true;  // 和拖动窗口时一样：不会走动
}

// 指针是否落在任何一个窗口上。
bool sobre_alguna_ventana(const App& a) { return ventana_bajo_puntero(a) >= 0; }

// 开始拖动某个窗口。
void arrastrar_ventana(App& a, IdVentana v) {
    if (!a.ventanas_cargadas) cargar_posiciones(a);
    const EntradaFrame& e = a.entrada;
    Rect r = rect_ventana(a, v);
    PosVentana& p = a.pos_ventanas[indice(v)];
    // 从标题栏取，除关闭按钮（最后 30 px）。原版窗口只取 ctor 的拖拽矩形（0x47bcd0）减关闭按钮。
    Rect grab{r.x, r.y, r.w - 30, ui::ALTO_TITULO};
    const bool original = original_draggable(a, v);
    if (original) {
        const Rect hr = original_drag_handle(v);
        grab = {r.x + hr.x, r.y + hr.y, std::min(hr.w, r.w - 30) - hr.x, hr.h};
    }
    if (e.pulsado && a.ventana_arrastrada < 0 && ui::sobre(e, grab.x, grab.y, grab.w, grab.h)) {
        a.ventana_arrastrada = indice(v);
        a.arrastre_dx = e.mx - r.x;
        a.arrastre_dy = e.my - r.y;
        a.clic_consumido = true;  // 不会走动
    }
    if (a.ventana_arrastrada != indice(v)) return;
    if (e.presionado) {
        p.x = e.mx - a.arrastre_dx;
        p.y = e.my - a.arrastre_dy;
        if (original) {
            p.x = std::clamp(p.x, 0, std::max(0, a.gpu.ancho() - r.w));
            p.y = std::clamp(p.y, 0, std::max(0, a.gpu.alto() - r.h));
        }
        p.movida = true;
        p.colocada = false;
    } else {
        a.ventana_arrastrada = -1;
        guardar_posiciones(a);
    }
}

// 设置窗口那个；它挡住别的窗口时对正在画的窗口不透明（否则会透过它的底看到下面的字）。
u8 opacidad_ventanas(const App& a) {
    if (!a.cfg.ui_simple) {  // 原版：选项 [0x6e1008] = 31、20、13 或 7（从 31 里减），由选项页的“alpha”动作设定
        static constexpr u8 PASOS[4] = {255, 165, 107, 58};
        return PASOS[std::clamp(a.cfg.alpha_orig, 0, 3)];
    }
    return a.ventana_sobre_otra ? 255 : static_cast<u8>(std::clamp(a.cfg.opacidad_ventanas, 60, 255));
}

// 这个窗口是否挡住了别的窗口。
bool tapa_a_otra(const App& a, IdVentana v) {
    const Rect r = rect_ventana(a, v);
    for (int i = 0; i < indice(IdVentana::CANTIDAD) && a.orden_ventanas[i] != indice(v); ++i) {
        const IdVentana o = static_cast<IdVentana>(a.orden_ventanas[i]);
        if (abierta(a, o) && solapan(r, rect_ventana(a, o))) return true;
    }
    return false;
}

// 底条按钮（ctor 0x47c6d0，绘制 0x47c760）：静止时 id `n`，指针在上或按下时第二个（n + 1）（hover 置 +0x2d，按下 +0x2c：都选 id +0x4c / 第一个 + 1）。邮件按钮是
// 简单美术，切换邮件窗口（`correo_ui.cpp`）。静止美术是基础文件版（`Graficos::img_base`）。
static bool boton_panel(App& a, u32 n, int x, int y, bool mono = true) {
    Graficos& g = *a.g;
    const RegionAtlas reposo = mono ? g.img_base(n) : g.img(n);
    const bool encima = ui::sobre(a.entrada, x, y, reposo.w, std::max<int>(reposo.h, 16));
    const u64 k = clave_orden(CAPA_UI, 1);
    if (encima) {
        g.gpu().dibujar(g.img(n + 1), x, y, k);
    } else {
        g.gpu().dibujar(reposo, x, y, k);
    }
    return encima && a.entrada.clic;
}

// 底条上的帮助（帮助管理器 [0x8f0b6c]，在 0x4bc1ef.. 武装的项：矩形 {l, t, r, b}（r、b 不含），锚点 x，`string-e` 索引）。指针要在矩形里停 700 ms（0x2bc，定时器 0
// x4ba8e0 → 0x4bb830）；点击隐藏并重新武装等待（0x4bbb50）。绘制 0x4bb8f0：宽 142（22 个 6 px 格 + 10），或单行时 6 * 长 + 21（更窄的话；原文如此）；高 12 * 行
// 数 + 10；在（锚点 x, 478），左移到能在 640 里放下，并在底条之上（460 − h），因为会超过 480；填充压暗 50%（0x49a440），2 px 斜面浅灰 23/31（上、左）与灰 15/31（下、右），
// 白字在 (x + 5, y + 5)，12 px 步进。
struct HintBoton { int l, r, ancla_x; u16 texto; };
constexpr HintBoton HINTS_PANEL[8] = {{491, 506, 495, 613}, {506, 525, 495, 1250}, {526, 543, 516, 614}, {544, 562, 537, 615},
                                      {563, 579, 558, 616}, {580, 600, 579, 617}, {601, 617, 600, 618}, {618, 639, 621, 619}};

// 在光标旁显示底部面板的提示。
static void hint_panel(App& a, int vx, int vy) {
    int idx = -1;
    const int mx = a.entrada.mx - vx, my = a.entrada.my - vy;
    if (my >= 460 && my < 478)
        for (int i = 0; i < 8; ++i)
            if (mx >= HINTS_PANEL[i].l && mx < HINTS_PANEL[i].r) idx = i;
    const u64 ahora = a.entrada.ahora_ms;
    if (idx != a.hint_boton || (idx >= 0 && a.entrada.clic)) {
        a.hint_boton = idx;
        a.hint_t0 = ahora;
    }
    if (idx < 0 || !(a.cfg.opciones_orig >> OPC_TOOLTIP & 1) || ahora - a.hint_t0 < 700) return;
    std::string_view t = a.mensajes.linea(HINTS_PANEL[idx].texto);
    if (t.empty()) return;
    std::string_view filas[8];
    int n = 0;
    while (!t.empty() && n < 8) {
        const size_t c = bytes_que_caben(t.data(), t.size(), 22 * 6);
        if (c == 0) break;
        filas[n++] = t.substr(0, c);
        t.remove_prefix(c);
        while (!t.empty() && t[0] == ' ') t.remove_prefix(1);
    }
    if (n == 0) return;
    int w = 142;
    if (n == 1) w = std::min(w, 6 * static_cast<int>(filas[0].size()) + 21);
    w &= ~3;
    const int h = 12 * n + 10;
    int x = HINTS_PANEL[idx].ancla_x, y = 478;
    if (x + w > 640) x = 640 - w;
    if (y + h > 480) y = 460 - h;
    x += vx, y += vy;
    Gpu& gpu = a.g->gpu();
    const u64 kf = clave_orden(CAPA_UI, 30), kt = clave_orden(CAPA_UI_TEXTO, 30);
    const u32 claro = rgba(189, 189, 189), oscuro = rgba(123, 123, 123);
    gpu.rectangulo(x, y, w, h, kf, rgba(0, 0, 0, 128));
    gpu.rectangulo(x, y, w - 1, 1, kf, claro);
    gpu.rectangulo(x + 1, y + 1, w - 2, 1, kf, claro);
    gpu.rectangulo(x, y + 1, 1, h - 1, kf, claro);
    gpu.rectangulo(x + 1, y + 2, 1, h - 2, kf, claro);
    gpu.rectangulo(x + 1, y + h - 1, w - 1, 1, kf, oscuro);
    gpu.rectangulo(x + 2, y + h - 2, w - 2, 1, kf, oscuro);
    gpu.rectangulo(x + w - 1, y, 1, h - 1, kf, oscuro);
    gpu.rectangulo(x + w - 2, y + 1, 1, h - 2, kf, oscuro);
    for (int i = 0; i < n; ++i)
        a.g->texto_sombra(filas[i], static_cast<float>(x + 5), static_cast<float>(y + 5 + 12 * i), kt, rgba(255, 255, 254));
}

// 绘制底部面板的按钮。
void dibujar_botones_panel(App& a, int x, int y) {
    // 原版底条（S3EP1U 0x459595..0x45980a）：640×480 屏幕 y=460 处八个按钮；x 是 491 帮助、507 邮件、527 状态、544 魔法、563 背包、580 社交、601 选项、6
    // 18 退出。
    constexpr int BY = 460;
    if (boton_panel(a, 1017, x + 491, y + BY)) alternar_ayuda(a);
    if (boton_panel(a, 1585, x + 507, y + BY, false)) {
        if (a.correo.abierto) a.correo.abierto = a.correo.escribiendo = false;
        else comando_correo(a, "mail");
    }
    if (boton_panel(a, 1007, x + 527, y + BY)) a.ventana_estado = !a.ventana_estado;
    if (boton_panel(a, 1005, x + 544, y + BY)) a.ventana_hechizos = !a.ventana_hechizos;
    if (boton_panel(a, 1011, x + 563, y + BY)) a.ventana_inventario = !a.ventana_inventario;
    if (boton_panel(a, 1015, x + 580, y + BY)) alternar_comunidad(a);
    if (boton_panel(a, 1009, x + 601, y + BY)) alternar_opciones(a);
    if (boton_panel(a, 1013, x + 618, y + BY)) a.ventana_salida = !a.ventana_salida;
    hint_panel(a, x, y);
}

// 简单界面：6 个按钮，2 列 × 3 行，在小地图左边。
static constexpr std::string_view BOTONES_INF[6] = {"Magic", "Status", "Items", "Social", "Options", "Exit"};
// 第 i 个底部面板开关的状态。
static bool* boton_inf_abierta(App& a, int i) {
    switch (i) {
    case 0: return &a.ventana_hechizos;
    case 1: return &a.ventana_estado;
    case 2: return &a.ventana_inventario;
    case 3: return &a.ventana_social;
    case 4: return &a.ventana_ajustes;
    default: return &a.ventana_salida;
    }
}
// 底部按钮的列数。
static int col_botones_inf() {
    int w = 0;
    for (std::string_view t : BOTONES_INF) w = std::max(w, ancho_texto(t.data(), t.size()) + 10);
    return w;
}

int ancho_botones_texto() { return 2 * col_botones_inf() + 4; }  // 两列区块的宽度

// 画按钮块，右边界在 `x_der`、顶在 `y_top`。返回左边界。
int dibujar_botones_texto(App& a, int x_der, int y_top) {
    const int cw = col_botones_inf(), fh = ALTO_GLIFO + 4;
    const int x0 = x_der - (2 * cw + 4);
    for (int i = 0; i < 6; ++i) {
        const int bx = x0 + (i / 3) * (cw + 4), by = y_top + (i % 3) * (fh + 2);
        if (ui::boton_texto(*a.g, a.entrada, BOTONES_INF[i], bx, by, cw, fh)) {
            bool* abierta = boton_inf_abierta(a, i);
            *abierta = !*abierta;
        }
    }
    return x0;
}

// 小窗口（按键、退出）的带标题框与 "[x]"。关闭时返回 true。
static bool recuadro(App& a, Rect r, std::string_view titulo) {
    Graficos& g = *a.g;
    const u8 op = opacidad_ventanas(a);
    g.gpu().rectangulo(r.x, r.y, r.w, r.h, clave_orden(CAPA_UI, 10), rgba(10, 8, 6, op));
    g.gpu().rectangulo(r.x + 1, r.y + 1, r.w - 2, ui::ALTO_TITULO - 2, clave_orden(CAPA_UI, 11),
                       rgba(40, 32, 22, static_cast<u8>(std::min(255, op + 60))));
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 10);
    g.texto(titulo, static_cast<float>(r.x + 8), static_cast<float>(r.y + 6), kt, rgba(214, 190, 140));
    g.texto("[x]", static_cast<float>(r.x + r.w - 26), static_cast<float>(r.y + 6), kt, rgba(255, 255, 254));
    return (a.entrada.clic && ui::sobre(a.entrada, r.x + r.w - 28, r.y + 2, 26, 20)) || a.entrada.escape;
}

// 绘制按键帮助面板。
void dibujar_ayuda_teclas(App& a) {
    if (!a.ayuda_teclas) return;
    static constexpr const char* FILAS[][2] = {
        {"F1", "This help"},
        {"F2", "Simple / original interface"},
        {"F3 / Shift+F3", "Debug overlay / FPS counter"},
        {"F4 / Shift+F4", "Pick up a nearby item (simple UI: camera) / shade in shadows"},
        {"F5-F12 / Ctrl+1..8", "Use the assigned spell or item (Alt+F10 = F10)"},
        {"Shift+F5", "Cycle scaling filter (integer/xBR/FSR/CRT)"},
        {"Ctrl+P / Shift+F12", "Screenshot (Capture/LinC0000.bmp, simple UI: captura.bmp)"},
        {"Shift+click", "Turn that way (to face someone)"},
        {"1..0 / Alt+1..0", "Shortcut bar (spells, items)"},
        {"Enter", "Open chat / send (Esc: cancel)"},
        {"A", "Keep attacking the target (until it dies or you walk)"},
        {"Ctrl+click", "Force attack (NPCs, other players)"},
        {"/pk", "PK mode: clicking a player attacks"},
        {"/exclude Name", "Block / unblock a player (no name: list)"},
        {"/buddy, /addbuddy, /delbuddy", "Buddy list"},
        {"Middle click", "Select bar slot / use it on target"},
        {"Ctrl+I / A / S", "Inventory / status / magic"},
        {"Tab / M", "Inventory / map of the area (new keys; Tab or M again closes)"},
        {"Ctrl+C / V / Q / H", "Social / options / restart-quit / this help"},
        {"Ctrl+T / Ctrl+O / Ctrl+X", "Chat size (4 steps) / chat colours / PK attack mode (original UI)"},
        {"Ctrl+Y / Ctrl+Z", "GM only: pick a target, send opcode 83 (Z repeats)"},
        {"Ctrl +/- / Ctrl 0", "Zoom in / out / auto"},
        {"Arrows, mouse", "Walk; click a monster to attack"},
        {"Ctrl+click", "Attack a player or NPC"},
        {"Enter / Esc", "Send chat / close window"},
    };
    const int n = static_cast<int>(sizeof FILAS / sizeof FILAS[0]);
    // 按文本自适应的列：键那列量它最长的一项；说明占剩下的（160 到 300 px 之间），放不下的分多行。用新字体时会溢出。
    auto partir = [](std::string_view t, int ancho, auto&& f) {
        while (!t.empty()) {
            size_t k = bytes_que_caben(t.data(), t.size(), ancho);
            if (k == 0) k = t.size();
            f(t.substr(0, k));
            t = t.substr(k);
            while (!t.empty() && t.front() == ' ') t.remove_prefix(1);
        }
    };
    int col_tecla = 0, col_desc = 0;
    for (int i = 0; i < n; ++i) {
        col_tecla = std::max(col_tecla, ancho_texto(FILAS[i][0], std::strlen(FILAS[i][0])));
        col_desc = std::max(col_desc, ancho_texto(FILAS[i][1], std::strlen(FILAS[i][1])));
    }
    col_tecla += 16;
    const int ancho_desc = std::clamp(std::min(col_desc, a.gpu.ancho() - 20 - col_tecla - 24), 160, 300);
    const int ancho_total = col_tecla + ancho_desc + 24;
    constexpr int ALTO_LINEA = ALTO_GLIFO + 4, ENTRE_FILAS = 4;
    int renglones_total = 0;
    for (int i = 0; i < n; ++i) {
        int lineas = 0;
        partir(FILAS[i][1], ancho_desc, [&](std::string_view) { ++lineas; });
        renglones_total += std::max(1, lineas);
    }
    Rect r{(a.gpu.ancho() - ancho_total) / 2, 60, ancho_total,
           ui::ALTO_TITULO + 14 + renglones_total * ALTO_LINEA + n * ENTRE_FILAS};
    if (recuadro(a, r, "Keys (F1)") || a.entrada.escape) {
        a.ayuda_teclas = false;
        return;
    }
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 10);
    int linea = 0;
    for (int i = 0; i < n; ++i) {
        const int primera = linea;
        partir(FILAS[i][1], ancho_desc, [&](std::string_view t) {
            const float y = static_cast<float>(r.y + ui::ALTO_TITULO + 8 + linea * ALTO_LINEA + i * ENTRE_FILAS);
            if (linea == primera) a.g->texto(FILAS[i][0], static_cast<float>(r.x + 12), y, kt, rgba(255, 230, 120));
            a.g->texto(t, static_cast<float>(r.x + 12 + col_tecla), y, kt, rgba(230, 220, 190));
            ++linea;
        });
        if (linea == primera) ++linea;  // 空行：和计算时一样占一行
    }
}

// 绘制退出确认。
void dibujar_salida(App& a) {
    if (!a.ventana_salida) return;
    arrastrar_ventana(a, IdVentana::SALIDA);
    Rect r = rect_ventana(a, IdVentana::SALIDA);
    if (!a.cfg.ui_simple) {
        if (draw_original_frame(a, r.x, r.y, 1058, 7, 7, 1059, 108, 11)) a.ventana_salida = false;
        draw_original_overlay(a, r.x, r.y + 6, 1060);
        // Esc 菜单（0x4a1180）：按钮 1 = 死了就重启（`C_RESTART`）/ 活着就换角色（`C_CHANGECHAR`，战斗中 15 秒内拒绝，文本 130）；按钮 2 = 退出（战斗中 15 秒内
        // 拒绝，除死了或在安全区，文本 131）；按钮 3 关闭。`RE_ROUND4` 第 5 节。
        const bool muerto = a.mundo.jugador.muerto;
        const bool combate = a.t_combate && a.entrada.ahora_ms < a.t_combate + 15000;
        auto aviso = [&](size_t id) { a.chat.agregar(a.mensajes.linea(id), rgba(255, 255, 255), CHAT_SISTEMA); };
        if (draw_original_button(a, r.x + 31, r.y + 34, 1063, 1064)) {
            if (muerto) {
                reiniciar(a);
                a.ventana_salida = false;
            } else if (combate) {
                aviso(130);
            } else {
                enviar(a, cmd::cambiar_personaje(a.op));
                a.ventana_salida = false;
            }
        } else if (draw_original_button(a, r.x + 31, r.y + 52, 1065, 1066)) {
            const Slot yo = a.mundo.objetos.buscar(a.mundo.jugador.id);
            const bool segura = yo != SIN_SLOT && tipo_zona_celda(a.mundo, a.rec, a.mundo.objetos.col<O_X>()[yo],
                                                                  a.mundo.objetos.col<O_Y>()[yo]) == TipoZona::SEGURA;
            if (!muerto && !segura && combate) aviso(131);
            else a.salir = true;  // cerrar_app 会发 C_QUITGAME
        } else if (draw_original_button(a, r.x + 31, r.y + 70, 1067, 1068)) {
            a.ventana_salida = false;
        }
        return;
    }
    if (recuadro(a, r, "Exit")) {
        a.ventana_salida = false;
        return;
    }
    // Restart：回到区域的返回点（也能用来离开本安装没有的地图）。服务器把 HP 留在角色等级。
    if (ui::boton_texto(*a.g, a.entrada, "Restart (back to town)", r.x + 12, r.y + 32, r.w - 24, 20)) {
        reiniciar(a);
        a.ventana_salida = false;
    }
    // 换角色（`C_ChangeChar`）：服务器把角色取出并发列表。
    if (ui::boton_texto(*a.g, a.entrada, "Character select", r.x + 12, r.y + 60, r.w - 24, 20)) {
        enviar(a, cmd::cambiar_personaje(a.op));
        a.ventana_salida = false;
    }
    if (ui::boton_texto(*a.g, a.entrada, "Quit game", r.x + 12, r.y + 88, r.w - 24, 20)) a.salir = true;
}

// 提示新地图的名字（切换到某地图时）。
void avisar_mapa(App& a, MapId mapa) {
    char t[160];
    std::snprintf(t, sizeof t, "map/%u", mapa);
    std::error_code ec;
    if (std::filesystem::is_directory(a.rec.ruta_archivo(t), ec)) return;
    std::snprintf(t, sizeof t,
                  "The server sent you to map %u, which this game installation does not have. Use Exit > Restart to go back.",
                  mapa);
    a.chat.agregar(t, rgba(255, 120, 100), CHAT_SISTEMA);
}

}  // lin 命名空间结束
