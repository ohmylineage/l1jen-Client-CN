// 玩家商店（只在 Giran 市场房间：地图 340、350、360 与 370）。 - **卖家：** 动作 70 带标题的 `S_DoActionGFX`（`S_DoActionShop`）；看见他们坐着，标题在名字上。点一
// 下走到他那里并要他的列表（`C_ShopList`）；`S_PrivateShop` 带来他卖的（类型 0）或他收的（类型 1，只有他需要的自己的物品）。 - **买：** `C_Result` 类型 0 带（顺序, 数量）；
// 卖给他：`C_Result` 类型 1 带自己的物品、数量（3 字节）与顺序。数量用数量对话框问。 - **自己的：** "/shop 标题" 打开窗口来搭；点背包里的物品会问单价并加进去（整堆）；"Open" 打开它（`C_
// Shop` 0），"Close" 关掉。注意：自己的只卖（`C_Shop` 的购买列表是空的）；要用的化再加。
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "app/app.h"
#include "app/item_icon.h"

namespace lin {

namespace {

constexpr int ANCHO = 320, FILA = 36, FILAS = 8;  // FILAS：可见行数（看别人的店或自己的店）
constexpr int FILA_VENTA = ALTO_GLIFO + 6;

// 商店窗口的左边界。
int x_ventana(const App& a) { return (a.gpu.ancho() - ANCHO) / 2; }
// 商店窗口的上边界。
int y_ventana() { return 60; }
// 商店窗口的高度（按行数）。
int alto_ventana(const App& a) {
    const TiendaJugadores& t = a.tienda_pj;
    const int filas = t.vista ? FILAS : std::clamp<int>(static_cast<int>(t.venta.size()), 1, FILAS);
    return 64 + filas * (t.vista ? FILA : FILA_VENTA) + 30;
}

// 从列表里移除某个商人。
void quitar_vendedor(App& a, ObjId id) {
    std::erase_if(a.tienda_pj.vendedores, [&](const Vendedor& v) { return v.id == id; });
}

// 弹出数量/价格询问框。
void preguntar(App& a, u8 modo, ObjId objeto, ObjId item, i32 max, std::string_view titulo, const char* pregunta) {
    DialogoCantidad& d = a.cantidad;
    d = {};
    d.abierto = true;
    d.tienda = modo;
    d.objeto = objeto;
    d.item = item;
    d.titulo.assign(titulo);
    d.accion = pregunta;
    d.min = 1;
    d.max = std::max(max, 1);
    d.valor = 1;
}


}  // 匿名命名空间结束

// 按 id 查商人。
const Vendedor* vendedor(const App& a, ObjId id) {
    for (const Vendedor& v : a.tienda_pj.vendedores)
        if (v.id == id) return &v;
    return nullptr;
}

// 处理商店窗口的输入。
void eventos_tienda(App& a, const Evento& e) {
    TiendaJugadores& t = a.tienda_pj;
    switch (e.tipo) {
    case Ev::ACCION_OBJETO:
        if (e.v[0] == 70) {  // 打开了商店（出现时也一样，如果本来就开着）
            quitar_vendedor(a, e.id);
            t.vendedores.push_back({e.id, std::string(e.s[0])});
        } else if (e.v[0] == ACC_QUIETO) {  // 关掉了
            quitar_vendedor(a, e.id);
            if (t.vista == e.id) t.vista = 0;
        }
        break;
    case Ev::QUITAR_OBJETO:
        quitar_vendedor(a, e.id);
        if (t.vista == e.id) t.vista = 0;
        break;
    case Ev::MAPA:  // 换了地图：上一个地图的商人已经不存在（服务端不发他们的 QUITAR）
        if (static_cast<MapId>(e.v[0]) != a.mundo.mapa) {  // 应用事件排在 aplicar_eventos 之前
            t.vendedores.clear();
            t.vista = 0;
        }
        break;
    case Ev::TIENDA:
        // 别的商店或别的列表：从上面开始。同一个（买了之后）保留位置。
        if (t.vista != e.id || t.tipo != static_cast<u8>(e.v[TP_TIPO])) t.desplaza_vista = 0;
        if (t.vista != e.id) t.grilla[0].clear(), t.grilla[1].clear();
        t.vista = e.id;
        t.tipo = static_cast<u8>(e.v[TP_TIPO]) & 1;
        t.lineas.clear();
        t.grilla[t.tipo].clear();
        break;
    case Ev::TIENDA_LINEA: {
        if (e.id != t.vista) break;
        LineaTiendaVista l;
        l.orden = static_cast<u8>(e.v[TP_ORDEN]);
        l.cantidad = static_cast<u32>(e.v[TP_CANTIDAD]);
        l.precio = static_cast<u32>(e.v[TP_PRECIO]);
        if (t.tipo == 0) {
            l.bendicion = static_cast<u8>(e.v[TP_BENDICION]);
            l.gfx = static_cast<u16>(e.v[TP_GFX]);
            l.nombre.assign(e.s[0]);
        } else {
            // 收什么：服务器发能用的自己的物品；名字与图标用背包的。
            l.mi_item = static_cast<ObjId>(e.v[TP_ITEM]);
            const Slot s = a.mundo.inventario.items.buscar(l.mi_item);
            if (s != SIN_SLOT) {
                l.gfx = a.mundo.inventario.items.col<I_GFX>()[s];
                l.nombre.assign(nombre_item(a.mundo.inventario, s));
            }
        }
        t.grilla[t.tipo].push_back(l);
        t.lineas.push_back(std::move(l));
        break;
    }
    default: break;
    }
}

// 打开某个商人的商店。
void abrir_tienda_de(App& a, ObjId v) {
    enviar(a, cmd::ver_tienda(a.op, 0, v));
    if (!a.cfg.ui_simple) enviar(a, cmd::ver_tienda(a.op, 1, v));  // 原版窗口同时显示两个列表
}

// 处理 /shop 一类命令。
bool comando_tienda(App& a, std::string_view orden, std::string_view arg) {
    if (orden != "shop" && orden != "Shop" && orden != "SHOP") return false;
    TiendaJugadores& t = a.tienda_pj;
    if (t.abierta) {
        enviar(a, cmd::cerrar_tienda(a.op));
        t.abierta = false;
        return true;
    }
    t.armando = true;
    t.vista = 0;
    if (!arg.empty()) t.titulo.assign(arg);
    a.ventana_inventario = true;
    return true;
}

// 点击商店里的一件物品。
bool clic_item_tienda(App& a, ObjId item) {
    TiendaJugadores& t = a.tienda_pj;
    if (!t.armando || t.abierta) return false;
    if (a.cfg.ui_simple) t.rejilla = 0;  // 简易窗口只有出售列表
    const Slot s = a.mundo.inventario.items.buscar(item);
    if (s == SIN_SLOT || item_equipado(nombre_item(a.mundo.inventario, s))) return true;
    char nombre[256];
    const size_t n = expandir_desc(a.desc, nombre_item(a.mundo.inventario, s), nombre, sizeof nombre);
    preguntar(a, t.rejilla ? 4 : 3, 0, item, 2000000000, std::string_view(nombre, n), "Price per unit (adena)");
    return true;
}

// 确认商店的数量输入。
void aceptar_cantidad_tienda(App& a) {
    DialogoCantidad& d = a.cantidad;
    TiendaJugadores& t = a.tienda_pj;
    const u32 valor = static_cast<u32>(d.valor);
    if (d.tienda == 1) {  // 购买：C_Result 类型 0，附带（序号，数量）
        const LineaResultado l{static_cast<u32>(d.item), valor};
        enviar(a, cmd::resultado(a.op, d.objeto, RESULTADO_COMPRA, std::span(&l, 1)));
        enviar(a, cmd::ver_tienda(a.op, t.tipo, d.objeto));  // 更新后的列表
    } else if (d.tienda == 2) {  // 卖给他
        const auto it = std::find_if(t.lineas.begin(), t.lineas.end(), [&](const LineaTiendaVista& x) { return x.mi_item == d.item; });
        if (it != t.lineas.end()) enviar(a, cmd::vender_a_tienda(a.op, d.objeto, d.item, valor, it->orden));
        enviar(a, cmd::ver_tienda(a.op, t.tipo, d.objeto));
    } else if (d.tienda == 3 || d.tienda == 4) {  // 价格：整叠（4 = “Buying item” 那一格；每格最多 8）
        const Slot s = a.mundo.inventario.items.buscar(d.item);
        if (s == SIN_SLOT) return;
        auto& lista = d.tienda == 3 ? t.venta : t.compra;
        std::erase_if(lista, [&](const cmd::LineaTienda& l) { return l.item == d.item; });
        if (lista.size() < 8) lista.push_back({static_cast<u32>(d.item), valor, a.mundo.inventario.items.col<I_CANTIDAD>()[s]});
    }
    d.tienda = 0;
}

// 指针是否在商店窗口上。
bool sobre_tienda(const App& a) {
    const TiendaJugadores& t = a.tienda_pj;
    if (!t.vista && !t.armando) return false;
    if (!a.cfg.ui_simple) {
        const Rect r = rect_ventana(a, IdVentana::TIENDA_PRIV);
        return ui::sobre(a.entrada, r.x, r.y, r.w, r.h);
    }
    return ui::sobre(a.entrada, x_ventana(a), y_ventana(), ANCHO, alto_ventana(a));
}

// 绘制商店窗口（新界面）。
void dibujar_tienda(App& a) {
    TiendaJugadores& t = a.tienda_pj;
    if (!t.vista && !t.armando) return;
    if (!a.cfg.ui_simple) return;  // dibujar_tienda_original，从窗口栈开始
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const int x = x_ventana(a), y = y_ventana(), alto = alto_ventana(a);
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 80), ki = clave_orden(CAPA_UI, 81);
    ui::recuadro(g, x, y, ANCHO, alto, 235);
    char txt[160];

    if (t.vista) {
        // 别人的商店：卖的或收的；点一行问几个。
        const Slot sv = a.mundo.objetos.buscar(t.vista);
        char nombre[64];
        const size_t nn = sv != SIN_SLOT ? expandir_desc(a.desc, texto(a.mundo, a.mundo.objetos.col<O_NOMBRE>()[sv]), nombre, sizeof nombre) : 0;
        std::snprintf(txt, sizeof txt, "Shop of %.*s", static_cast<int>(nn), nombre);
        g.texto(txt, static_cast<float>(x + 10), static_cast<float>(y + 8), kt, ui::COLOR_TITULO);
        if (ui::boton_texto(g, e, "Sells", x + 10, y + 28, 70, 18)) enviar(a, cmd::ver_tienda(a.op, 0, t.vista));
        if (ui::boton_texto(g, e, "Buys", x + 86, y + 28, 70, 18)) enviar(a, cmd::ver_tienda(a.op, 1, t.vista));
        g.texto(t.tipo == 0 ? "It sells:" : "It buys (your items):", static_cast<float>(x + 166), static_cast<float>(y + 31), kt,
                rgba(170, 160, 140));
        if (t.lineas.empty()) g.texto("Nothing.", static_cast<float>(x + 12), static_cast<float>(y + 64), kt, ui::COLOR_TEXTO);
        // 可见的行走滚轮或条翻；条在右边。
        const u32 total = static_cast<u32>(t.lineas.size());
        barra_scroll_ventana(a, t.barra_vista, x + ANCHO - 12, y + 56, FILAS * FILA, total, FILAS, t.desplaza_vista,
                             clave_orden(CAPA_UI, 82), sobre_tienda(a));
        for (u32 k = 0; k < FILAS && t.desplaza_vista + k < total; ++k) {
            const size_t i = t.desplaza_vista + k;
            const LineaTiendaVista& l = t.lineas[i];
            const int fy = y + 56 + static_cast<int>(k) * FILA;
            const bool encima = ui::sobre(e, x + 8, fy, ANCHO - 26, FILA - 2);
            g.gpu().rectangulo(x + 8, fy, ANCHO - 26, FILA - 2, clave_orden(CAPA_UI, 80), encima ? rgba(60, 50, 35, 230) : rgba(28, 24, 20, 230));
            if (l.gfx) draw_item_icon(g.gpu(), g.icono(l.gfx), x + 10, fy + 1, ki, l.bendicion);
            char nom[256];
            const size_t n = expandir_desc(a.desc, l.nombre, nom, sizeof nom);
            g.texto({nom, n}, static_cast<float>(x + 48), static_cast<float>(fy + 4), kt, bless_kind(l.bendicion) == BLESS_BLESSED ? rgba(255, 230, 120) : ui::COLOR_TEXTO);
            char mil[32];
            std::snprintf(txt, sizeof txt, "%s adena  x%u", con_miles(l.precio, mil, sizeof mil), l.cantidad);
            g.texto(txt, static_cast<float>(x + 48), static_cast<float>(fy + 18), kt, rgba(255, 220, 130));
            if (encima && e.clic) {
                if (t.tipo == 0) preguntar(a, 1, t.vista, l.orden, static_cast<i32>(l.cantidad), {nom, n}, "Buy how many?");
                else preguntar(a, 2, t.vista, l.mi_item, static_cast<i32>(l.cantidad), {nom, n}, "Sell how many?");
            }
        }
        if (ui::boton_texto(g, e, "Close", x + ANCHO - 86, y + alto - 26, 76, 20) || e.escape) {
            t.vista = 0;
            e.escape = false;
        }
        return;
    }

    // 自己的：要卖什么、标题与开/关。
    std::snprintf(txt, sizeof txt, "My shop: %s", t.titulo.empty() ? "(no title: /shop <title>)" : t.titulo.c_str());
    g.texto(txt, static_cast<float>(x + 10), static_cast<float>(y + 8), kt, ui::COLOR_TITULO);
    g.texto(t.abierta ? "Open. /shop again or Close to close it." : "Click an inventory item to sell it (asks the price).",
            static_cast<float>(x + 10), static_cast<float>(y + 30), kt, rgba(170, 160, 140));
    const u32 total = static_cast<u32>(t.venta.size());
    barra_scroll_ventana(a, t.barra_venta, x + ANCHO - 12, y + 56, FILAS * FILA_VENTA, total, FILAS, t.desplaza_venta,
                         clave_orden(CAPA_UI, 82), sobre_tienda(a));
    int fy = y + 56;
    for (u32 k = 0; k < FILAS && t.desplaza_venta + k < total; ++k, fy += FILA_VENTA) {
        const size_t i = t.desplaza_venta + k;
        const Slot s = a.mundo.inventario.items.buscar(t.venta[i].item);
        char nom[256];
        const size_t n = s != SIN_SLOT ? expandir_desc(a.desc, nombre_item(a.mundo.inventario, s), nom, sizeof nom) : 0;
        char mil[32];
        std::snprintf(txt, sizeof txt, "%.*s  - %s adena", static_cast<int>(n), nom, con_miles(t.venta[i].precio, mil, sizeof mil));
        g.texto(txt, static_cast<float>(x + 12), static_cast<float>(fy), kt, ui::COLOR_TEXTO);
        if (!t.abierta && ui::boton_texto(g, e, "x", x + ANCHO - 44, fy - 2, 20, ALTO_GLIFO + 4)) {
            t.venta.erase(t.venta.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    }
    const int by = y + alto - 26;
    if (!t.abierta && !t.venta.empty() && ui::boton_texto(g, e, "Open", x + ANCHO - 170, by, 76, 20)) {
        enviar(a, cmd::abrir_tienda(a.op, t.venta, t.titulo));
        t.abierta = true;
    }
    if (ui::boton_texto(g, e, t.abierta ? "Close shop" : "Cancel", x + ANCHO - 86, by, 76, 20)) {
        if (t.abierta) enviar(a, cmd::cerrar_tienda(a.op));
        t.abierta = false;
        t.armando = false;
    }
}


// ---- 原版窗口（ctor 0x42dc30，绘制 0x42dfd0 / 网格 0x42eec0，OK 回调 0x42d8f0；S3EP1U.bin）---- - 半透明背景 1283 在 (7,7)，边框 1284，装饰1
// 285 在 (−2,11)（"Selling item" / "Buying item" 标签是美术的一部分），关闭 1061 在 (174,18)，拖拽区 (1,5,198,20)； - 两个 4 x 2 格、步进 34 的
// 网格，x 43，y 51（卖）与 145（买）；占着的格在 (−1,−1) 画标记 696 与它物品的图标；指针下的格显示带物品名与价格的框（0x42f0a0..0x42f698）； - 两个 150 x 12 的编辑框在 (
// 34,224) 与 (34,241)：商店标题，每个最多 40 字符（0x42da5f）；OK 1289（hover 1291）在 (46,258) 打开商店（`C_Shop`，购买列表在卖出列表之后），取消 1286（hov
// er 1288）在 (109,258) 关。同一窗口的买家那一侧显示商店卖与收的（`S_PrivateShop` 类型 0 与 1）；点一格问几个。未核实：exe 怎么给新物品选网格（本分支：最后点过的网格，默认卖出）、去一行
// （本分支：商店没开时点它的格）与标题两行的合并。
namespace {

constexpr u32 IMG_BG = 1283, IMG_FRAME = 1284, IMG_ORN = 1285, IMG_MARK = 696, IMG_X = 1061, IMG_OK = 1289, IMG_CANCEL = 1286;
constexpr int GRID_X = 43, GRID_Y[2] = {51, 145}, CELL = 34, COLS = 4, ROWS = 2, TITLE_X = 34, TITLE_Y[2] = {224, 241};
constexpr int TITLE_W = 150, TITLE_H = 12, MAX_TITLE = 40, BTN_OK_X = 46, BTN_CANCEL_X = 109, BTN_Y = 258;

}  // 匿名命名空间结束

// 原版商店窗口是否打开。
bool tienda_original_abierta(const App& a) { return !a.cfg.ui_simple && (a.tienda_pj.vista || a.tienda_pj.armando); }

// 原版商店窗口的矩形。
Rect rect_tienda_original(const App& a) {
    const RegionAtlas f = a.g ? a.g->img(IMG_FRAME) : RegionAtlas{};
    return {(a.gpu.ancho() - f.w) / 2, 60, f.w, f.h};
}

// 绘制原版商店窗口。
void dibujar_tienda_original(App& a) {
    if (!tienda_original_abierta(a)) return;
    TiendaJugadores& t = a.tienda_pj;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    arrastrar_ventana(a, IdVentana::TIENDA_PRIV);
    const Rect r = rect_ventana(a, IdVentana::TIENDA_PRIV);
    const u64 kb = clave_orden(CAPA_UI, 10), kf = clave_orden(CAPA_UI, 11), ko = clave_orden(CAPA_UI, 15),
              kc = clave_orden(CAPA_UI, 16), kt = clave_orden(CAPA_UI_TEXTO, 16), kicon = clave_orden(CAPA_UI, 14);
    g.gpu().dibujar(g.img(IMG_BG), r.x + 7, r.y + 7, kb, rgba(255, 255, 255, opacidad_ventanas(a)));
    g.gpu().dibujar(g.img(IMG_FRAME), r.x, r.y, kf);
    g.gpu().dibujar(g.img(IMG_ORN), r.x - 2, r.y + 11, ko);
    const bool propia = t.armando && !t.vista;
    const bool sobre_x = ui::sobre(e, r.x + 174, r.y + 18, 14, 14);
    g.gpu().dibujar(g.img(IMG_X), r.x + 174, r.y + 18, kc, sobre_x ? rgba(255, 255, 255) : rgba(200, 200, 200));
    bool cerrar = (sobre_x && e.clic) || e.escape;

    // 两个网格格的内容：每格那一行的名字、价格与图标。
    struct Celda {
        bool ocupada = false;
        u16 gfx = 0;
        u8 bendicion = 0;
        u32 precio = 0, cantidad = 0;
        std::string nombre;
        int linea = -1;
    };
    Celda celdas[2][COLS * ROWS];
    auto desde_propia = [&](const std::vector<cmd::LineaTienda>& v, Celda* c) {
        for (size_t i = 0; i < v.size() && i < COLS * ROWS; ++i) {
            const Slot s = a.mundo.inventario.items.buscar(v[i].item);
            if (s == SIN_SLOT) continue;
            char nom[256];
            const size_t n = expandir_desc(a.desc, nombre_item(a.mundo.inventario, s), nom, sizeof nom);
            c[i] = {true, static_cast<u16>(a.mundo.inventario.items.col<I_GFX>()[s]), 0, v[i].precio, v[i].cantidad,
                    std::string(nom, n), static_cast<int>(i)};
        }
    };
    if (propia) {
        desde_propia(t.venta, celdas[0]);
        desde_propia(t.compra, celdas[1]);
    } else {
        for (int gr = 0; gr < 2; ++gr)
            for (size_t i = 0; i < t.grilla[gr].size() && i < COLS * ROWS; ++i) {
                const LineaTiendaVista& l = t.grilla[gr][i];
                char nom[256];
                const size_t n = expandir_desc(a.desc, l.nombre, nom, sizeof nom);
                celdas[gr][i] = {true, l.gfx, l.bendicion, l.precio, l.cantidad, std::string(nom, n), static_cast<int>(i)};
            }
    }
    const Celda* sobre = nullptr;
    int sobre_x_c = 0, sobre_y_c = 0;
    for (int gr = 0; gr < 2; ++gr) {
        for (int i = 0; i < COLS * ROWS; ++i) {
            const int cx = r.x + GRID_X + (i % COLS) * CELL, cy = r.y + GRID_Y[gr] + (i / COLS) * CELL;
            const Celda& c = celdas[gr][i];
            if (c.ocupada) {
                g.gpu().dibujar(g.img(IMG_MARK), cx - 1, cy - 1, kicon - 1);
                if (c.gfx) draw_item_icon(g.gpu(), g.icono(c.gfx), cx, cy, kicon, c.bendicion);
            }
            if (!ui::sobre(e, cx, cy, CELL - 2, CELL - 2) || sobre_cantidad(a)) continue;
            if (c.ocupada) sobre = &c, sobre_x_c = cx, sobre_y_c = cy;
            if (!e.clic) continue;
            if (propia) {
                t.rejilla = static_cast<u8>(gr);
                if (c.ocupada && !t.abierta) {
                    auto& v = gr ? t.compra : t.venta;
                    v.erase(v.begin() + c.linea);
                }
            } else if (c.ocupada) {  // 买家：这一行要几个（出售格里的是卖出的，购买格里的是买入的）
                const LineaTiendaVista& l = t.grilla[gr][static_cast<size_t>(c.linea)];
                if (gr == 0) preguntar(a, 1, t.vista, l.orden, static_cast<i32>(l.cantidad), c.nombre, "Buy how many?");
                else preguntar(a, 2, t.vista, l.mi_item, static_cast<i32>(l.cantidad), c.nombre, "Sell how many?");
            }
        }
        if (propia && t.rejilla == gr)  // 接收背包下一个物品的格子
            g.gpu().rectangulo(r.x + GRID_X - 3, r.y + GRID_Y[gr] - 3, COLS * CELL + 4, 2, kicon - 2, rgba(255, 220, 130, 160));
    }
    // 标题：自己商店的编辑框，买家则是卖家标题的文本。
    if (propia) {
        std::string* campos[2] = {&t.titulo, &t.titulo2};
        for (int i = 0; i < 2; ++i) {
            if (ui::sobre(e, r.x + TITLE_X, r.y + TITLE_Y[i], TITLE_W, TITLE_H + 2) && e.clic) t.foco = i;
            ui::caja_texto(g, e, *campos[i], r.x + TITLE_X + 2, r.y + TITLE_Y[i], TITLE_W - 4, t.foco == i && !t.abierta, false, MAX_TITLE);
        }
    } else if (const Vendedor* v = vendedor(a, t.vista)) {
        g.texto_sombra(v->titulo, static_cast<float>(r.x + TITLE_X + 2), static_cast<float>(r.y + TITLE_Y[0] + 1), kt, rgba(255, 255, 254));
    }
    // hover 框：名字与价格（0x42f0a0..）。
    if (sobre) {
        char mil[32], precio[64];
        std::snprintf(precio, sizeof precio, "%s adena", con_miles(sobre->precio, mil, sizeof mil));
        const int w = std::max(ancho_texto(sobre->nombre.data(), sobre->nombre.size()), ancho_texto(precio, std::strlen(precio))) + 10;
        const int bx = std::min(sobre_x_c, r.x + r.w - w), by = sobre_y_c + CELL;
        g.gpu().rectangulo(bx, by, w, 2 * ALTO_GLIFO + 8, clave_orden(CAPA_UI, 30), rgba(8, 8, 12, 235));
        g.texto_sombra(sobre->nombre, static_cast<float>(bx + 5), static_cast<float>(by + 3), clave_orden(CAPA_UI_TEXTO, 30), rgba(255, 255, 254));
        g.texto_sombra(precio, static_cast<float>(bx + 5), static_cast<float>(by + 5 + ALTO_GLIFO), clave_orden(CAPA_UI_TEXTO, 30), rgba(255, 220, 130));
    }
    // OK 打开商店（买家窗口没有 OK：点格就买）；取消关掉。
    if (propia) {
        const bool puede = !t.abierta && (!t.venta.empty() || !t.compra.empty());
        if (puede && draw_original_button(a, r.x + BTN_OK_X, r.y + BTN_Y, IMG_OK, IMG_OK + 2)) {
            std::string titulo = t.titulo;
            if (!t.titulo2.empty()) titulo += (titulo.size() < MAX_TITLE ? " " : "") + t.titulo2;
            enviar(a, cmd::abrir_tienda(a.op, t.venta, titulo, t.compra));
            t.abierta = true;
        }
    }
    if (draw_original_button(a, r.x + BTN_CANCEL_X, r.y + BTN_Y, IMG_CANCEL, IMG_CANCEL + 2)) cerrar = true;
    if (cerrar) {
        e.escape = false;
        if (t.vista) t.vista = 0;
        else {
            if (t.abierta) enviar(a, cmd::cerrar_tienda(a.op));
            t.abierta = false;
            t.armando = false;
        }
    }
}

}  // lin 命名空间结束
