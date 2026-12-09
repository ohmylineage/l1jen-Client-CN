// 交付项 7：NPC 与交易。 - **说话：** 点 NPC（不是怪物、物品或角色）就走到它跟前发 `C_NPCTalk`；服务器用页面回（`S_NPCTalkReturn`），在左边的对话框里显示。"link" 链接本地换页
// 不过服务器；"action" 用 `C_NPCAction` 发（"buy"、"sell"、"retrieve"、"teleport …"）。"deposit" 客户端自己解决：用背包打开仓库。 - **商店与仓库：** `S
// _ShopSellList`（买）、`S_ShopBuyList`（卖）与 `S_RetrieveList`（取）在同一窗口里开列表。点一堆问几个（数量对话框；不能堆的加 1），Shift+点击加 10，右键减 1（按 Shi
// ft 就不减）；OK 发 `C_Result`。 - **传送：** 服务器发 `S_Teleport` 并等 `C_Teleport` 才移动角色。 - **魔法导师：** "buyspell" 链接不走 `C_NPCAct
// ion`，而是 `C_SkillBuy`；列表（`S_SkillBuy`）像商店一样选（每行一个法术），OK 发 `C_SkillBuyOK`。
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "app/app.h"
#include "app/item_icon.h"
#include "recursos/fuente_ttf.h"

namespace lin {

namespace {

constexpr int MARGEN = 14, ARRIBA = 30;
constexpr int ANCHO_PAGINA = ui::VENTANA_ANCHO - 2 * MARGEN;
constexpr int ALTO_PAGINA = ui::VENTANA_ALTO - ARRIBA - 12;
// 原版 NPC 对话框（0x43f130 的类，绘制 0x43f7f0）：背景 1355 在 (8,11)，边框 1356，装饰 1101 在 (2,11)，关闭按钮在 (226,15)；滚动条在 x 226，箭头在 y 47与
//  293 上，轨是 1354。
constexpr u32 IMG_NPC_BG = 1355, IMG_NPC_FRAME = 1356, IMG_NPC_ORNAMENT = 1101, IMG_NPC_TRACK = 1354;
constexpr int NPC_CLOSE_X = 226, NPC_CLOSE_Y = 15, NPC_TEXT_Y = 48, NPC_TEXT_H = 251;
// 滚动步长 = 文本行高（0x43c080 / 0x43c0b0 用 0x435370 = 13）
constexpr int NPC_SCROLL_X = 226, NPC_SCROLL_Y = 47, NPC_SCROLL_H = 258, NPC_LINE = 13;

// 原版 HTML 页面的字体样式：类 Arial 字体，无描边（见 `recursos/html.h` 与 `fuente_ttf.cpp`）。
bool original_text(const App& a) { return !a.cfg.ui_simple && a.cfg.fuente_original; }
// 页面控件（ctor 0x43e170）在 0x4589b0 收到矩形 (10,48)-(207,299)；它的排版（0x43b3e0，`SetRect` 在 0x43b4ea）用文本矩形 (left+3, top+3, rig
// ht−7, bottom−3) = (13,51)-(200,296) 作已含控件原点的坐标，而绘制（0x436680 → 0x43cf90）又把控件左边（面板 x + 10）加到每段的 x 上（`RECT(left + ru
// n.x, …)`，0x43d0a4）。于是第一列字形在窗口的 x 10 + 13 = 23，一行在 10 + 200 = 210 处截断（裁剪区向右放宽 9，0x4366c8..0x4366db，让超出部分看得见）。垂直原点是
// 已排版行的 y（51 = 控件顶 48 + 边距 3）再加一次控件顶（48）减去 0x4367cc / 0x436804 里 `OffsetRect` 的 dy −43 − scroll = 窗口 y + 56（第一行，即下面
// 的 `NPC_TEXT_ORIGIN_DY`，比裁剪顶多 5）。裁剪矩形本身不变。
constexpr int HTML_INSET_L = 3, HTML_INSET_T = 3, HTML_INSET_R = 7, HTML_INSET_B = 3;
constexpr int NPC_WIDGET_L = 10, NPC_WIDGET_R = 207;
constexpr int NPC_TEXT_ORIGIN_DY = 51 + 48 - 43 - (48 + HTML_INSET_T);  // 5：首行 y 56，对照裁剪上界 51
constexpr int NPC_TEXT_X = NPC_WIDGET_L + NPC_WIDGET_L + HTML_INSET_L;  // 23：首个字形的列
constexpr int NPC_TEXT_W = (NPC_WIDGET_R - HTML_INSET_R) - (NPC_WIDGET_L + HTML_INSET_L);  // 187：折行宽度
// 对话页面的宽度。
int page_width(const App& a) {
    if (a.cfg.ui_simple) return ANCHO_PAGINA;
    return NPC_TEXT_W;
}
constexpr ObjId LOCAL_NPC = 0xFFFFFFFFu;  // 客户端页面的宿主
constexpr int FILA_TIENDA = 34, FILAS_TIENDA = 6;
constexpr int DISTANCIA_CIERRE = 6;  // 离得更远，对话就关闭
constexpr u32 PRECIO_RETIRO = 30;  // 取走一件物品的 adena（服务端的 C_Result）

// 量一张页面图片的尺寸（给排版器用）。
bool medir_imagen(void* ctx, u32 n, int& w, int& h) {
    const RegionAtlas& r = static_cast<App*>(ctx)->g->img(n);
    if (!r.valida()) return false;
    w = r.w;
    h = r.h;
    return true;
}

// 按 id 打开某个 NPC 页面。
void abrir_pagina(App& a, ObjId npc, std::string_view id, std::string_view datos) {
    std::vector<u8> html;
    std::string nombre = std::string(id) + "-e.html";
    if (!a.rec.texto(nombre, html)) {
        nombre = std::string(id) + ".html";
        if (!a.rec.texto(nombre, html)) {
            // 原版（0x437440）拼 "%s-%c.html"，缺那页就直接返回、不开窗口（0x43a9ca）：NPC 就沉默。只有自创的文本模式界面留一条提示。
            if (!a.cfg.ui_simple) return;
            std::string aviso = "(page \"" + std::string(id) + "\" not found)";
            html.assign(aviso.begin(), aviso.end());
        }
    }
    if (g_traza_html)
        std::fprintf(stderr, "[html %.*s] datos=\"%.*s\"\n%.*s\n", static_cast<int>(id.size()), id.data(), static_cast<int>(datos.size()),
                     datos.data(), static_cast<int>(html.size()), reinterpret_cast<const char*>(html.data()));
    a.npc = npc;
    a.npc_local = false;
    a.npc_pagina = id;
    if (id.substr(0, 7) != "monlist") a.npc_poly = 0;  // 任何其他页面都会退出变身模式（0x6f1e60）
    // 值是 "$N" 的数据（比如 "agpay" 里管家的名字）会翻译。（`datos` 可能是 `a.npc_datos`：本地链接再传同一份。）
    std::string traducidos;
    for (size_t i = 0; i <= datos.size();) {
        const size_t fin = std::min(datos.find(SEPARADOR_DATOS, i), datos.size());
        if (i) traducidos += SEPARADOR_DATOS;
        traducidos += a.desc.resolver(datos.substr(i, fin - i));
        i = fin + 1;
    }
    a.npc_datos = std::move(traducidos);
    a.npc_desplazamiento = 0;
    a.tienda = TipoTienda::NINGUNA;
    maquetar_html({reinterpret_cast<const char*>(html.data()), html.size()}, a.npc_datos, SEPARADOR_DATOS,
                  nombre_personaje(a), page_width(a), medir_imagen, &a, a.npc_html, original_text(a));
}

// 关闭对话。
void cerrar(App& a) {
    a.npc = 0;
    a.npc_local = false;
    a.npc_poly = 0;
    a.tienda = TipoTienda::NINGUNA;
    a.tienda_filas.clear();
    a.tienda_marcada = a.tienda_flecha = -1;
    a.tienda_digitos = 0;
}

}  // 匿名命名空间结束

// 背包里的 adena（物品 "$4"；不是 "$40…"）。
u32 adena_inventario(const App& a) {
    const TablaItems& t = a.mundo.inventario.items;
    for (Slot s = 0; s < t.tamano(); ++s) {
        std::string_view n = nombre_item(a.mundo.inventario, s);
        if (n.substr(0, 2) == "$4" && (n.size() == 2 || n[2] == ' ')) return t.col<I_CANTIDAD>()[s];
    }
    return 0;
}

namespace {

// `window_type` 是原版列表窗口的类型（0x4d1000）；0 表示用 `tipo` 那个。
void abrir_tienda(App& a, ObjId npc, TipoTienda tipo, u8 window_type = 0) {
    static constexpr u8 TYPES[] = {0, 0, 1, 3, 2, 0xf, 0x0b, 0xd};  // 按 TipoTienda
    a.tienda = tipo;
    a.tienda_tipo = window_type ? window_type : TYPES[static_cast<int>(tipo)];
    a.tienda_marcada = a.tienda_flecha = -1;
    a.tienda_digitos = 0;
    a.tienda_npc = npc;
    a.tienda_filas.clear();
    a.tienda_desplazamiento = 0;
    if (tipo == TipoTienda::DEPOSITO) {  // 来自自己的背包，不含已装备的
        const TablaItems& t = a.mundo.inventario.items;
        for (Slot s = 0; s < t.tamano(); ++s) {
            std::string_view n = nombre_item(a.mundo.inventario, s);
            if (item_equipado(n)) continue;
            FilaTienda f;
            f.id = t.ids()[s];
            f.gfx = t.col<I_GFX>()[s];
            f.maximo = t.col<I_CANTIDAD>()[s];
            f.bendicion = t.col<I_BENDICION>()[s];
            f.nombre = n;
            a.tienda_filas.push_back(std::move(f));
        }
    }
}

}  // 匿名命名空间结束

// 页面的一个链接：另一个本地页、仓库，或给服务器的动作。
void abrir_pagina_local(App& a, std::string_view id) {
    const std::string pagina(id);  // `id` 可能指向 a.npc_pagina 内部
    abrir_pagina(a, LOCAL_NPC, pagina, datos_opciones(a));
    a.npc_local = true;
    a.npc_casa = 0;
}

namespace {
// 原版"选项 / 帮助"按钮（0x4569a0 / 0x458360）：那页，已开着就切换（0xee 关掉）。
void alternar_pagina(App& a, std::string_view pagina) {
    if (a.npc_local && a.npc_pagina == pagina) cerrar(a);
    else abrir_pagina_local(a, pagina);
}
}  // 匿名命名空间结束

// 显示/隐藏选项页。
void alternar_opciones(App& a) {
    if (a.cfg.ui_simple) a.ventana_ajustes = !a.ventana_ajustes;
    else alternar_pagina(a, "option1");
}

// 显示/隐藏帮助。
void alternar_ayuda(App& a) {
    if (a.cfg.ui_simple) a.ayuda_teclas = !a.ayuda_teclas;
    else alternar_pagina(a, "help");
}

// Ctrl+C / 手的按钮（0x456a30）：角色是王子（职业 0）时页面是 option2p，否则 option2；那页已开着就关窗口。
void alternar_comunidad(App& a) {
    if (a.cfg.ui_simple) {
        a.ventana_social = !a.ventana_social;
        return;
    }
    const bool principe = a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size()) && a.pjs[static_cast<size_t>(a.pj_sel)].v[PJ_CLASE] == 0;
    const std::string_view pagina = principe ? "option2p" : "option2";
    if (a.npc_local && a.npc_pagina == pagina) cerrar(a);
    else abrir_pagina_local(a, pagina);
}

// polymorph 的 "monlist" 页（`Text.pak`；monlist0..9 链接是子页）：动作就是怪物名。原版的默认动作处理者（0x40c855..0x40c97b）发它并关窗口，作为带自己 id 的 `C_
// NPCAction`（Shape Change，状态 1），或作为使用物品的回答（卷轴，状态 2）。"none" 是 Release 按钮；原版为它发空名字，这个服务器要那个词。
void accion_polimorfia(App& a, std::string_view accion) {
    const std::string nombre(accion);
    if (a.npc_poly == 2) enviar(a, cmd::usar_item_texto(a.op, a.forma_item, nombre));
    else enviar(a, cmd::accion_npc(a.op, a.mundo.jugador.id, nombre));
    cerrar(a);
}

// 用变形卷轴打开变身界面。
void abrir_polimorfia(App& a, ObjId pergamino) {
    abrir_pagina_local(a, "monlist");
    a.npc_poly = 2;
    a.forma_item = pergamino;
}

// 执行一个链接或动作。
void activar(App& a, std::string_view vinculo, bool es_enlace) {
    if (vinculo.empty()) return;
    if (a.npc_poly && !es_enlace) {
        accion_polimorfia(a, vinculo);
        return;
    }
    if (a.npc_local) {  // 客户端页面：链接打开页面，动作是客户端自己的命令
        if (es_enlace) abrir_pagina_local(a, vinculo);
        else accion_comunidad(a, vinculo);
        return;
    }
    if (es_enlace) {
        abrir_pagina(a, a.npc, vinculo, a.npc_datos);
    } else if (vinculo == "create") {  // bpledge2：客户端请求名字（文本 83）并自己发 C_CreateClan
        accion_comunidad(a, vinculo);
        cerrar(a);
    } else if (vinculo == "buyspell") {
        enviar(a, cmd::pedir_magia(a.op, a.npc));
    } else if (vinculo == "fix") {  // 铁匠：损坏武器的列表（S_FixWeaponList）
        enviar(a, cmd::armas_a_reparar(a.op));
    } else if (vinculo == "deposit") {
        abrir_tienda(a, a.npc, TipoTienda::DEPOSITO);
    } else if (vinculo == "deposit-pledge") {  // 血盟仓库（窗口类型 4，C_Result 类型 4）
        abrir_tienda(a, a.npc, TipoTienda::DEPOSITO, 4);
    } else if (vinculo == "deposit-elven") {  // 精灵仓库（窗口类型 8）
        abrir_tienda(a, a.npc, TipoTienda::DEPOSITO, 8);
    } else if (vinculo.substr(0, 6) == "raise-") {  // RaiseAttr：提升一项属性（C_Attr 479）
        enviar(a, cmd::subir_atributo(a.op, vinculo.substr(6)));
        cerrar(a);
    } else if (vinculo == "asktime") {  // 总管：下次攻城日期（castillos_ui.cpp）
        enviar(a, cmd::fecha_asedio(a.op));
    } else if (a.npc_casa && (vinculo == "map" || vinculo == "apply")) {  // 拍卖布告栏：和房屋一起
        enviar(a, cmd::accion_npc(a.op, a.npc, vinculo, std::to_string(a.npc_casa)));
    } else {
        enviar(a, cmd::accion_npc(a.op, a.npc, vinculo));
    }
}

namespace {

// 选中总额：要付的（买、取）或收到的（卖）。
u64 total(const App& a) {
    u64 t = 0;
    for (const FilaTienda& f : a.tienda_filas) {
        if (a.tienda == TipoTienda::RETIRO) t += f.elegido ? PRECIO_RETIRO : 0;
        else t += static_cast<u64>(f.precio) * f.elegido;
    }
    return t;
}

// 确认（对话按钮）。
void confirmar(App& a) {
    if (a.tienda == TipoTienda::MASCOTA || a.tienda == TipoTienda::REPARAR) {
        cerrar(a);
        return;
    }
    if (a.tienda == TipoTienda::MAGIA) {
        u32 indices[64];
        size_t n = 0;
        for (const FilaTienda& f : a.tienda_filas)
            if (f.elegido && n < 64) indices[n++] = f.id;
        if (n) enviar(a, cmd::aprender_magia(a.op, {indices, n}));
        cerrar(a);
        return;
    }
    LineaResultado lineas[255];
    size_t n = 0;
    for (const FilaTienda& f : a.tienda_filas)
        if (f.elegido && n < 255) lineas[n++] = {f.id, f.elegido};
    // 窗口类型就是 `C_Result` 的类型（0 买、1 卖、2 / 4 / 8 存、3 / 5 / 9 取）。
    if (n) enviar(a, cmd::resultado(a.op, a.tienda_npc, static_cast<TipoResultado>(a.tienda_tipo), {lineas, n}));
    cerrar(a);
}

// 商品列表中某一行的名字。
size_t nombre_fila(const App& a, const FilaTienda& f, char* buf, size_t cap) {
    return expandir_desc(a.desc, f.nombre, buf, cap);
}

// 与 NPC 的距离（格）。
int distancia_npc(const App& a) {
    const TablaObjetos& o = a.mundo.objetos;
    Slot yo = o.buscar(a.mundo.jugador.id), n = o.buscar(a.tienda != TipoTienda::NINGUNA ? a.tienda_npc : a.npc);
    if (yo == SIN_SLOT || n == SIN_SLOT) return 1 << 20;
    return std::max(std::abs(o.col<O_X>()[yo] - o.col<O_X>()[n]), std::abs(o.col<O_Y>()[yo] - o.col<O_Y>()[n]));
}

// 绘制对话页面。
void dibujar_pagina(App& a, int x0, int y0) {
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    const PaginaHtml& p = a.npc_html;
    const bool simple = a.cfg.ui_simple;
    const bool orig_text = original_text(a);
    const int left = simple ? MARGEN : NPC_TEXT_X;
    const int top = simple ? ARRIBA : NPC_TEXT_Y + (orig_text ? HTML_INSET_T : 0);
    const int view_h = simple ? ALTO_PAGINA : NPC_TEXT_H - (orig_text ? HTML_INSET_T + HTML_INSET_B : 0);
    // 原版页面对象（0x43c080 / 0x43c0b0）：上/下行的按键把位移 [+0x74] 移一行文字，位移停在内容高 [+0x78] 减一行的位置，所以范围是 高 − 13（不是 高 − 视口）。这里只在内容超出视
    // 口时才有滚动条。
    const int max_desp = simple ? std::max(0, p.alto - view_h) : (p.alto > view_h ? p.alto - NPC_LINE : 0);
    if (!simple) {  // 滚动条以文本行为单位工作
        if (draw_original_frame(a, x0, y0, IMG_NPC_BG, 8, 11, IMG_NPC_FRAME, NPC_CLOSE_X, NPC_CLOSE_Y)) {
            cerrar(a);
            return;
        }
        draw_original_overlay(a, x0 + 2, y0 + 11, IMG_NPC_ORNAMENT);
        u32 line = static_cast<u32>(std::clamp(a.npc_desplazamiento, 0, max_desp) / NPC_LINE);
        const u32 prev = line;
        original_scrollbar(a, a.scroll.tienda, x0 + NPC_SCROLL_X, y0 + NPC_SCROLL_Y, NPC_SCROLL_H,
                           static_cast<u32>(max_desp / NPC_LINE + 1), 1, line, false,
                           IMG_NPC_TRACK, -2);
        if (line != prev) a.npc_desplazamiento = static_cast<int>(line) * NPC_LINE;
    }
    // 原版页面没有滚轮处理者（0x20a 的处理者属于别的控件）；本分支让滚轮每格滚一行。
    if (sobre_npc(a) && e.rueda) a.npc_desplazamiento = std::clamp(a.npc_desplazamiento - e.rueda * NPC_LINE, 0, max_desp);
    a.npc_desplazamiento = std::clamp(a.npc_desplazamiento, 0, max_desp);
    const int ox = x0 + left, oy = y0 + top + (orig_text ? NPC_TEXT_ORIGIN_DY : 0) - a.npc_desplazamiento;
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 12), ki = clave_orden(CAPA_UI, 13);
    const ElementoHtml* bajo = nullptr;
    // 原版：指针下链接的**所有词**都变绿，不只是指向的那个（0x43d2a2 比较每段的链接索引与 hover 的）。
    int sobre_vinculo = -1;
    if (orig_text) {
        for (const ElementoHtml& el : p.elementos)
            if (el.vinculo_len && e.my >= y0 + top && e.my < y0 + top + view_h && ui::sobre(e, ox + el.x, oy + el.y - 1, el.w, el.h + 2)) sobre_vinculo = static_cast<int>(el.vinculo_ofs);
    }
    for (const ElementoHtml& el : p.elementos) {
        const int x = ox + el.x, y = oy + el.y;
        // 按页面矩形裁剪：原版界面里元素要整个放得进（0x4367e5..0x436816，图片 0x4360f0）。
        const int view_top = y0 + top, view_bottom = view_top + view_h;
        const int text_h = orig_text ? ALTO_LINEA_HTML_ORIGINAL : ALTO_GLIFO;
        const int el_h = el.tipo == ElementoHtml::Tipo::IMAGEN ? el.h : text_h;
        if (simple) {  // 分支的窗口：按首行试探，高一点的按钮也不会丢
            if (y < view_top - 2 || y + text_h > view_bottom + 2) continue;
        } else if (y < view_top || y + el_h > view_bottom) {
            // 原版：文本段与 `<img>` 图片（返回按钮 331 就是）只在整块放得进页面矩形时才画；跨边界的图会被跳过，不裁剪（0x4361b9..0x436240）。
            continue;
        }
        const bool encima = el.vinculo_len && ui::sobre(e, x, y - 1, el.w, el.h + 2) && (simple || (e.my >= view_top && e.my < view_bottom));
        if (encima) bajo = &el;
        if (el.tipo == ElementoHtml::Tipo::IMAGEN) {
            // 按钮：`N.img`，指针在上时用 `N+1`，但只在尺寸相同时。`N+1` 不总是高亮变体（"back" 的是一张无关的精灵）。
            const RegionAtlas base = g.img(el.imagen);  // 拷贝一份：加载 N+1 可能挤掉缓存
            // 原版界面：exe 只画 `<img>` 的 src 图，有没有 hover 都一样（0x4360f0 → 0x4991e0 的 blit，用 [img + 0x18]；没有 N+1，没有高亮）。"N+1
            //  同尺寸"的假定是简单界面的。
            const RegionAtlas hover = (encima && simple) ? g.img(el.imagen + 1) : base;
            const bool use_hover = hover.valida() && hover.w == base.w && hover.h == base.h;
            RegionAtlas r = use_hover ? hover : base;
            const int cut_top = simple ? std::max(0, view_top - y) : 0;  // 只在简易界面：原版从不裁剪
            if (cut_top) {  // 裁剪区域（rect 用 texel；w/h/oy 是逻辑值）
                const int sc = static_cast<int>(r.escala_texel());
                r.y = static_cast<u16>(r.y + cut_top * sc);
                r.h = static_cast<u16>(std::max(0, r.h - cut_top));
                r.oy = static_cast<i16>(r.oy + cut_top);
            }
            g.gpu().dibujar(r, x, y, ki);
        } else {
            if (orig_text) {  // 没有下划线：客户端从不打开样式里的下划线标志
                const bool verde = el.vinculo_len && static_cast<int>(el.vinculo_ofs) == sobre_vinculo;
                g.texto_html(p.texto(el), static_cast<float>(x), static_cast<float>(y), kt, verde ? COLOR_SOBRE_HTML_ORIGINAL : el.color, el.negrita);
            } else {
                g.texto(p.texto(el), static_cast<float>(x), static_cast<float>(y), kt, encima ? rgba(255, 255, 254) : el.color);
                if (el.vinculo_len) g.gpu().rectangulo(x, y + ALTO_GLIFO, el.w, 1, ki, el.color);
            }
        }
    }
    // 原版页面上的光标（HTML 视图 0x436d60，命中测试 0x436fd0）：在链接 / 按钮 / 内嵌控件上为 3，否则 1。
    if (!simple && ui::sobre(e, x0 + left, y0 + top, NPC_TEXT_W, view_h)) a.cursor_html = bajo ? 3 : 1;
    if (simple && max_desp > 0) {  // 滚动条
        int h = ALTO_PAGINA * ALTO_PAGINA / p.alto, yb = y0 + ARRIBA + (ALTO_PAGINA - h) * a.npc_desplazamiento / max_desp;
        g.gpu().rectangulo(x0 + ui::VENTANA_ANCHO - 8, yb, 3, h, ki, rgba(160, 130, 80, 200));
    }
    if (bajo) {
        // S3EP1U 的页面标签表里没有 `tooltip` 属性（标签表 0x503604：action、link、src、bg、fg…）；原版不显示任何提示。
        std::string_view ayuda = simple ? p.ayuda(*bajo) : std::string_view{};
        if (!ayuda.empty()) {
            int w = ancho_texto(ayuda.data(), ayuda.size());
            g.gpu().rectangulo(e.mx + 10, e.my + 14, w + 8, ALTO_GLIFO + 6, clave_orden(CAPA_UI, 30), rgba(0, 0, 0, 220));
            g.texto(ayuda, static_cast<float>(e.mx + 14), static_cast<float>(e.my + 17), clave_orden(CAPA_UI_TEXTO, 30));
        }
        if (e.clic) activar(a, p.vinculo(*bajo), bajo->es_enlace);
    }
}

// 点商店某行的处理，简单列表与原版网格共用：修理、宠物包、堆的数量对话框与简单的选择 +1 / −1。`hover` 表示指针是否在该行上。
void row_click(App& a, int i, bool hover, std::string_view name) {
    const EntradaFrame& e = a.entrada;
    FilaTienda& f = a.tienda_filas[static_cast<size_t>(i)];
    const bool encima = hover;
    if (encima && e.clic && a.tienda == TipoTienda::REPARAR && f.precio) {
        // 修这件武器（`C_SelectList`；服务器收费并清掉损伤）。
        enviar(a, cmd::reparar_arma(a.op, f.id, a.tienda_npc));
        f.precio = 0;
        f.nombre += " (repaired)";
        return;
    }
    if (encima && e.clic && a.tienda == TipoTienda::MASCOTA) {
        // 使用或装备宠物的物品（按它的行）并重新请求列表。
        enviar(a, cmd::usar_item_mascota(a.op, a.tienda_npc, static_cast<u8>(i)));
        enviar(a, cmd::inventario_mascota(a.op, a.tienda_npc));
        return;
    }
    if (encima && e.clic && !e.shift && f.maximo > 1 && a.tienda != TipoTienda::MAGIA) {
        // 一堆里：数量对话框（输入数字；0 把它从列表去掉）。
        DialogoCantidad& d = a.cantidad;
        d = {};
        d.abierto = true;
        d.tienda = CANTIDAD_FILA_NPC;
        d.objeto = a.tienda_npc;
        d.item = static_cast<ObjId>(i);
        d.titulo.assign(name);
        d.accion = "How many? (0: none)";
        d.min = 0;
        d.max = static_cast<i32>(f.maximo);
        d.valor = f.elegido ? static_cast<i32>(f.elegido) : 1;
        if (a.tienda == TipoTienda::COMPRA || a.tienda == TipoTienda::VENTA) d.precio = static_cast<i32>(f.precio);
        a.entrada.clic = false;  // 让这次点击不落到对话按钮上
        return;
    }
    if (encima && e.clic) f.elegido = std::min(f.maximo, f.elegido + (e.shift ? (f.maximo > 10 ? 10u : f.maximo) : 1u));
    if (encima && e.clic_derecho) f.elegido = e.shift ? 0 : (f.elegido ? f.elegido - 1 : 0);
}


// US 2009 客户端的原版列表窗口（S3EP1U）：NPC 的商店（买与卖）、仓库、宠物包、法术列表与武器修理列表都是同一个窗口类（0x4f55d8，ctor 0x4bef40，绘制 0x4bf690），其类型（0x4d10
// 00）只改按钮美术与文本。更早的 4x2 网格窗口（边框 1284，ctor 0x42dc30）是玩家商店（"Selling item" / "Buying item"），不是 NPC 商店。背景 1099 在 (8,11)，
// 边框 1100，装饰 1101 在 (2,11)，关闭 (225,15)，"Adena:" 标签 1106 在 (29,31)，金额在 (80,31)；面板 (24,44)-(225,304)：7 行 36 px 从 (25,
// 51) 起（0x4be220）；滚动条 1354（上 974 在 (225,47)，轨在 y 55，下 972 在 (226,293)，钮 976）；行（0x4bd250）：图标在行原点，名字在 (+38,+3)，选中数量右对
// 齐到 +176、y +19，夹在箭头 556（左）与 554（右，+180）之间，价格在左箭头左边、带 adena 货币 325；按钮在 y 306：买 1109 / 卖 1107 / OK 1114 在 x 79，取消 11
// 11 在 x 131（按下用 id + 1 的美术）。
constexpr u32 IMG_LIST_BG = 1099, IMG_LIST_FRAME = 1100, IMG_LIST_ORNAMENT = 1101, IMG_LIST_LABEL = 1106, IMG_LIST_TRACK = 1354;
constexpr u32 IMG_BUY = 1109, IMG_SELL = 1107, IMG_OK = 1114, IMG_CANCEL = 1111, IMG_COIN = 325, IMG_ROW_MARK = 536;
constexpr u32 IMG_ARROW_RIGHT = 554, IMG_ARROW_LEFT = 556;  // +1：按下
constexpr int LIST_CLOSE_X = 225, LIST_CLOSE_Y = 15, LIST_ROWS = 7, LIST_ROW_H = 36, LIST_ROW_X = 25, LIST_ROW_Y = 51;
constexpr int LIST_PANE_X = 24, LIST_PANE_Y = 44, LIST_PANE_W = 201, LIST_PANE_H = 260;
constexpr int LIST_SCROLL_X = 225, LIST_SCROLL_Y = 47, LIST_SCROLL_H = 258;
constexpr int LIST_BTN_Y = 306, LIST_BTN_X = 79, LIST_CANCEL_X = 131;
constexpr int ARROW_SIDE = 12;  // 数量箭头的可点击边长（0x4be0..：12 x 12 的矩形）

// 文本颜色 0x8f0f34[]：0 受祝福（255,246,180）、1 普通白、2 诅咒红、3 未鉴定灰；在 0x4d16bc 设。
u32 state_color(u8 state) {
    static constexpr u16 PALETTE[] = {0x7fd6, 0x7fff, 0x5ca7, 0x5ef7};
    return rgb555(PALETTE[state & 3]);
}

// 原版数字文本：千位分隔（0x44f4f0）。
const char* digits(u64 v, char* buf, size_t n) { return con_miles(v, buf, n); }

// 数量箭头，同 0x4bd840（左）与 0x4bd8a0（右）：数量在 0 与堆大小之间回绕（商店行没有堆限制，但每串点击上限 1000，是 0x4bddd1 里压入的类型 0 上限），价格 10 000 000 以上只允许一
// 个。
void step_amount(const App& a, FilaTienda& f, bool increase) {
    const bool buying = a.tienda == TipoTienda::COMPRA;
    const u32 stack = buying ? 0u : f.maximo, cap = buying ? 1000u : 0u;
    u32 n = f.elegido;
    if (increase) {
        ++n;
        if (stack && n > stack) n = 0;
        if (cap && n > cap) n = n == cap + 1 ? 0 : cap;
    } else if (n) {
        --n;
    } else if (stack) {
        n = stack;
    }
    if (cap && n > cap) n = cap;
    if (f.precio >= 10000000u && n > 1) n = increase ? 0 : 1;
    if (buying && f.precio >= 1000000u && n > 10) n = 10;
    f.elegido = n;
}

// 列表提示的双色框与 50 % 压暗（0x4be41e..0x4be576）：宽 142 px，在面板 x + 10 处（y 阈值是屏幕坐标），名字行在 +5 / +5 + 12 k。列表的 hover 框（0x49a440 把
// 下面像素压暗一半，然后 0x498720 的八行：上左 2 px 亮斜面（色 [0x50050c] = 189），下右 2 px 暗斜面（[0x500514] = 123），每层比上一层往里一像素）。`details`：物品属
// 性行（`S_ShopSellList` 的状态字节）。
void draw_list_tooltip(App& a, int x0, int row_y, const char* line1, const char* line2, u32 color, std::string_view details = {}) {
    Graficos& g = *a.g;
    char det[1024];
    const size_t nd = describir_atributos(details, det, sizeof det);
    int lines = line2[0] ? 2 : 1;
    for (std::string_view rest(det, nd); !rest.empty(); ++lines) rest.remove_prefix(std::min(std::min(rest.find('\n'), rest.size()) + 1, rest.size()));
    const int h = 12 * lines + 10, w = 142, x = x0 + 34;
    int top = row_y + 32 > 300 ? row_y - 12 : row_y + 32;
    if (top > 157) top = std::max(10, top - 12 * (lines - 1) - 22);
    else top = std::min(top - 33, 330 - h);
    draw_original_hover_box(a, x, top, w, h);
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 30);
    g.texto_sombra(line1, static_cast<float>(x + 5), static_cast<float>(top + 5), kt, color);
    int y = top + 17;
    if (line2[0]) g.texto_sombra(line2, static_cast<float>(x + 5), static_cast<float>(y), kt, color), y += 12;
    for (std::string_view rest(det, nd); !rest.empty();) {
        const size_t end = std::min(rest.find('\n'), rest.size());
        g.texto_sombra(rest.substr(0, end), static_cast<float>(x + 5), static_cast<float>(y), kt, rgba(255, 255, 254));
        y += 12;
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
}

// 一到两行的名字：第二行从第一行在 `width` 内留下的最后一个空格开始。
void split_name(std::string_view name, int width, char* l1, char* l2, size_t cap) {
    size_t cut = name.size();
    while (cut > 0 && ancho_texto(name.data(), cut) > width) {
        const size_t sp = name.rfind(' ', cut - 1);
        cut = sp == std::string_view::npos || sp == 0 ? cut - 1 : sp;
    }
    const size_t n1 = std::min(cut, cap - 1);
    std::memcpy(l1, name.data(), n1);
    l1[n1] = 0;
    size_t start = cut;
    while (start < name.size() && name[start] == ' ') ++start;
    const size_t n2 = std::min(name.size() - start, cap - 1);
    std::memcpy(l2, name.data() + start, n2);
    l2[n2] = 0;
}

// 绘制原版风格的列表。
void draw_list_original(App& a, int x0, int y0) {
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 14), ki = clave_orden(CAPA_UI, 13), km = clave_orden(CAPA_UI, 12), kc = clave_orden(CAPA_UI, 16);
    if (draw_original_frame(a, x0, y0, IMG_LIST_BG, 8, 11, IMG_LIST_FRAME, LIST_CLOSE_X, LIST_CLOSE_Y)) {
        cerrar(a);
        return;
    }
    draw_original_overlay(a, x0 + 2, y0 + 11, IMG_LIST_ORNAMENT);
    const bool free_pointer = !sobre_cantidad(a);
    const int n = static_cast<int>(a.tienda_filas.size());
    const bool pane_hover = ui::sobre(e, x0 + LIST_PANE_X, y0 + LIST_PANE_Y, LIST_PANE_W, LIST_PANE_H) && free_pointer;
    original_scrollbar(a, a.scroll.tienda, x0 + LIST_SCROLL_X, y0 + LIST_SCROLL_Y, LIST_SCROLL_H, static_cast<u32>(n), LIST_ROWS,
                       a.tienda_desplazamiento, pane_hover, IMG_LIST_TRACK, -2);
    char b1[40], b2[40], b3[40];
    // 合计（0x4be800 把价格乘数量，0x4be830 数有数量的行）。
    u64 total_price = 0;
    u32 chosen_rows = 0;
    for (const FilaTienda& f : a.tienda_filas) {
        total_price += static_cast<u64>(f.precio) * f.elegido;
        chosen_rows += f.elegido ? 1u : 0u;
    }
    const u64 adena = adena_inventario(a);
    const bool fee = a.tienda == TipoTienda::RETIRO;
    const u64 amount = fee ? static_cast<u64>(chosen_rows) * PRECIO_RETIRO : total_price;
    // 行。
    const bool show_price = true;  // 0x4bd250 的 flag [+0x95]：由列表构造函数（0x4bd980）设定，只有类型 0x10 会关掉
    int hover_row = -1;
    bool hover_arrow = false;
    char tip1[160] = "", tip2[160] = "";
    u32 tip_color = state_color(1);
    int tip_y = 0;
    std::string tip_details;
    const int first = static_cast<int>(a.tienda_desplazamiento);
    // 指针下的行（移动处理 0x4be19e）：exe 画行时按 36 间距、算指针行时按 34 除，于是提示的行会偏（这里保留）；需要图标的列（行的 x 13..48）。
    int hover_idx = -1;
    if (free_pointer && e.mx >= x0 + LIST_ROW_X && e.mx < x0 + LIST_ROW_X + 36 && e.my >= y0 + LIST_ROW_Y) {
        const int k = (e.my - (y0 + LIST_ROW_Y)) / 34;
        if (k < LIST_ROWS && first + k < n) hover_idx = first + k;
    }
    for (int k = 0; k < LIST_ROWS; ++k) {
        const int idx = first + k;
        if (idx >= n) break;
        FilaTienda& f = a.tienda_filas[static_cast<size_t>(idx)];
        const int rx = x0 + LIST_ROW_X, ry = y0 + LIST_ROW_Y + k * LIST_ROW_H;
        const u32 color = state_color(f.bendicion);
        digits(f.elegido, b1, sizeof b1);
        const int num_w = ancho_texto(b1, std::strlen(b1));
        const int num_x = rx + 180 - num_w - 4, ay = ry + 19;
        const int left_x = num_x - 13, right_x = rx + 180;
        const bool over_row = ui::sobre(e, x0 + LIST_PANE_X, ry - 2, LIST_PANE_W, LIST_ROW_H) && free_pointer;
        const bool over_left = ui::sobre(e, left_x, ay, ARROW_SIDE, ARROW_SIDE) && free_pointer;
        const bool over_right = ui::sobre(e, right_x, ay, ARROW_SIDE, ARROW_SIDE) && free_pointer;
        // 0x498d90 配表 0x8f133c（在 0x4d1649 拼：蓝 → 每像素 (2 * 蓝 + 31) / 3，红绿不动）：(0,0,85) 的 screen 混合在 8 位通道上正好给出那个结果。
        if (f.elegido) g.gpu().rectangulo(x0 + 24, ry - 2, 192, 34, km, rgba(0, 0, 85), Mezcla::PANTALLA);
        if (idx == a.tienda_marcada) g.gpu().dibujar(g.img(IMG_ROW_MARK), rx - 2, ry - 2, km);
        draw_item_icon(g.gpu(), g.icono(f.gfx), rx, ry, ki, f.bendicion);
        char name[256];
        const size_t m = nombre_fila(a, f, name, sizeof name);
        char l1[160], l2[160];
        split_name({name, m}, 140, l1, l2, sizeof l1);
        g.texto_sombra(l1, static_cast<float>(rx + 38), static_cast<float>(ry + 3), kt, color);
        // 第二行与价格共用高度：在货币前停（最多 16 个字符，0x4bd808）。
        size_t n2 = std::strlen(l2);
        const int limit = (show_price ? left_x - 4 - ancho_texto(digits(f.precio, b2, sizeof b2), std::strlen(b2)) - 4 - 13 : left_x) - (rx + 38);
        while (n2 > 0 && ancho_texto(l2, n2) > limit) --n2;
        l2[n2] = 0;
        if (l2[0]) g.texto_sombra(l2, static_cast<float>(rx + 38), static_cast<float>(ry + 17), kt, color);
        // 数量与箭头。
        g.texto_sombra(b1, static_cast<float>(num_x), static_cast<float>(ay), kt, color);
        const bool held_left = a.tienda_flecha == idx * 2 && e.presionado && over_left;
        const bool held_right = a.tienda_flecha == idx * 2 + 1 && e.presionado && over_right;
        g.gpu().dibujar(g.img(IMG_ARROW_LEFT + (held_left ? 1 : 0)), left_x, ay, kc);
        g.gpu().dibujar(g.img(IMG_ARROW_RIGHT + (held_right ? 1 : 0)), right_x, ay, kc);
        if (show_price) {
            const u64 price = f.precio;
            digits(price, b2, sizeof b2);
            const int price_w = ancho_texto(b2, std::strlen(b2));
            const int price_x = left_x - price_w - 4;
            u32 price_color = color;
            if (a.tienda == TipoTienda::REPARAR) {  // 0xd / 0xe 类型按数值大小给价格上色（0x4bd637）
                static constexpr u16 STEPS[] = {0x7fd6, 0x63b6, 0x5a36, 0x5fbc, 0x509e, 0x5e8d};
                static constexpr u64 LIMITS[] = {10000, 100000, 1000000, 10000000, 100000000};
                int s = 0;
                while (s < 5 && price >= LIMITS[s]) ++s;
                price_color = s == 0 ? color : rgb555(STEPS[s]);
            }
            g.texto_sombra(b2, static_cast<float>(price_x), static_cast<float>(ay), kt, price_color);
            g.gpu().dibujar(g.img(IMG_COIN), price_x - 13, ay, kc);
        }
        // 指针：图标列显示提示；按住箭头开始连发；按住行则标记它。
        if (over_row && (e.pulsado || e.clic)) a.tienda_digitos = 0;  // 面板上的鼠标事件会清掉已写的数量（0x4be177）
        if (over_row && e.pulsado) a.tienda_marcada = idx;
        if (e.pulsado && over_left) a.tienda_flecha = idx * 2;
        if (e.pulsado && over_right) a.tienda_flecha = idx * 2 + 1;
        // 在箭头上松开才生效（0x4bdd9d）；只作为松开注入的点击（没看到按下）也算。
        if (e.clic && (a.tienda_flecha == idx * 2 || a.tienda_flecha < 0) && over_left) step_amount(a, f, false);
        if (e.clic && (a.tienda_flecha == idx * 2 + 1 || a.tienda_flecha < 0) && over_right) step_amount(a, f, true);
        if (over_left || over_right) hover_arrow = true;
        if (free_pointer && idx == hover_idx) {
            hover_row = idx;
            tip_details = f.atributos;
            std::snprintf(tip1, sizeof tip1, "%s", l1);
            std::snprintf(tip2, sizeof tip2, "%s", l2);
            tip_color = color;
            tip_y = ry;
        }
        // 宠物包与修理列表在行上单击就生效（本分支的流程：箭头对它们不适用）。
        if (over_row && !over_left && !over_right && e.clic && (a.tienda == TipoTienda::MASCOTA || a.tienda == TipoTienda::REPARAR))
            row_click(a, idx, true, {name, m});
    }
    if (e.clic || !e.presionado) a.tienda_flecha = -1;
    // adena 标签与金额（0x4bf8e0..0x4bfc5d）："total/adena"，adena 不够时红色。
    {
        g.gpu().dibujar(g.img(IMG_LIST_LABEL), x0 + 29, y0 + 31, kc);
        digits(amount, b1, sizeof b1);
        digits(adena, b2, sizeof b2);
        const bool pair = a.tienda == TipoTienda::COMPRA || a.tienda == TipoTienda::MAGIA || a.tienda == TipoTienda::REPARAR || fee;
        std::snprintf(b3, sizeof b3, pair ? "%s/%s" : "%s", b1, b2);
        g.texto_sombra(b3, static_cast<float>(x0 + 80), static_cast<float>(y0 + 31), kt, state_color(pair && amount > adena ? 2 : 0));
    }
    // 仓库容量："%d/150" 个人（类型 3）、"/200" 血盟（5）、"/100" 精灵（9），在 (193,309)（0x4bfc78）。
    if (a.tienda == TipoTienda::RETIRO && (a.tienda_tipo == 3 || a.tienda_tipo == 5 || a.tienda_tipo == 9)) {
        std::snprintf(b3, sizeof b3, "%d/%d", n, a.tienda_tipo == 3 ? 150 : a.tienda_tipo == 5 ? 200 : 100);
        g.texto_sombra(b3, static_cast<float>(x0 + 193), static_cast<float>(y0 + 309), kt, state_color(0));
    }
    if (hover_row >= 0 && !hover_arrow && tip1[0]) draw_list_tooltip(a, x0, tip_y, tip1, tip2, tip_color, tip_details);
    // 按钮：按住时用按下的美术（0x47c2d0 的按钮没有 hover 美术）。
    auto button = [&](int x, u32 image) {
        const RegionAtlas base = g.img(image);
        const bool over = ui::sobre(e, x0 + x, y0 + LIST_BTN_Y, base.w, base.h) && free_pointer;
        g.gpu().dibujar(over && e.presionado ? g.img(image + 1) : base, x0 + x, y0 + LIST_BTN_Y, kc);
        return over && e.clic;
    };
    const u32 confirm_image = a.tienda == TipoTienda::COMPRA || a.tienda == TipoTienda::MAGIA ? IMG_BUY
                              : a.tienda == TipoTienda::VENTA                                  ? IMG_SELL
                                                                                               : IMG_OK;
    if (button(LIST_BTN_X, confirm_image)) confirmar(a);
    else if (button(LIST_CANCEL_X, IMG_CANCEL)) cerrar(a);
}

}  // 匿名命名空间结束

// 列表面板的按键（0x4be860，从窗口 0x4bf630 的第 10 格进来）：有标记行时数字拼数量（acc * 10 + d），Backspace 去掉最后一位（acc / 10）；Enter 丢掉。数量饱和在该行上限：堆
// 大小，否则列表上限（买时 1000），取两者较小；买一行 1 000 000 以上时为 10（0x4be8cb..0x4be937）。数字不进快捷栏与聊天行。
void teclas_lista_tienda(App& a) {
    if (a.cfg.ui_simple || a.tienda == TipoTienda::NINGUNA || a.tienda_marcada < 0 ||
        a.tienda_marcada >= static_cast<int>(a.tienda_filas.size()) || a.cantidad.abierto)
        return;
    EntradaFrame& e = a.entrada;
    FilaTienda& f = a.tienda_filas[static_cast<size_t>(a.tienda_marcada)];
    const bool buying = a.tienda == TipoTienda::COMPRA;
    const u32 stack = buying ? 0u : f.maximo, cap = buying ? 1000u : 0u;
    u32 limite = stack ? (cap ? std::min(stack, cap) : stack) : cap;
    if (buying && f.precio >= 1000000 && limite > 10) limite = 10;
    bool cambio = false;
    int w = 0;
    for (int i = 0; i < e.ntexto; ++i) {
        const char c = e.texto[i];
        if (c >= '0' && c <= '9') {
            a.tienda_digitos = a.tienda_digitos * 10 + static_cast<u32>(c - '0');
            if (limite && a.tienda_digitos > limite) a.tienda_digitos = limite;
            if (a.tienda_digitos > 99999999u) a.tienda_digitos = 99999999u;
            cambio = true;
        } else {
            e.texto[w++] = c;
        }
    }
    e.ntexto = w;
    e.texto[w] = 0;
    if (e.retroceso) {
        a.tienda_digitos /= 10;
        e.retroceso = false;
        cambio = true;
    }
    if (e.enter) e.enter = false;
    e.numero = 0;
    if (cambio) f.elegido = a.tienda_digitos;
}

namespace {

// 绘制商店页。
void dibujar_tienda(App& a, int x0, int y0) {
    if (!a.cfg.ui_simple) return draw_list_original(a, x0, y0);
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 12), kf = clave_orden(CAPA_UI, 12), ki = clave_orden(CAPA_UI, 13);
    const int n = static_cast<int>(a.tienda_filas.size());
    barra_scroll_ventana(a, a.scroll.tienda, x0 + ui::VENTANA_ANCHO - 12, y0 + ARRIBA, FILAS_TIENDA * FILA_TIENDA,
                         static_cast<u32>(n), FILAS_TIENDA, a.tienda_desplazamiento, clave_orden(CAPA_UI, 14), sobre_npc(a));
    char buf[256];
    for (int k = 0; k < FILAS_TIENDA; ++k) {
        int i = static_cast<int>(a.tienda_desplazamiento) + k;
        if (i >= n) break;
        FilaTienda& f = a.tienda_filas[static_cast<size_t>(i)];
        const int x = x0 + MARGEN, y = y0 + ARRIBA + k * FILA_TIENDA, w = ui::VENTANA_ANCHO - 2 * MARGEN;
        const bool encima = ui::sobre(e, x, y, w, FILA_TIENDA - 2) && !sobre_cantidad(a);  // 对话框画在最上面
        g.gpu().rectangulo(x, y, w, FILA_TIENDA - 2, kf, f.elegido ? rgba(80, 64, 20, 230) : encima ? rgba(60, 50, 35, 230) : rgba(28, 24, 20, 230));
        draw_item_icon(g.gpu(), g.icono(f.gfx), x + 1, y, ki, f.bendicion);
        size_t m = nombre_fila(a, f, buf, sizeof buf);
        const u8 b = bless_kind(f.bendicion);
        u32 color = b == BLESS_BLESSED ? rgba(255, 230, 120) : b == BLESS_CURSED ? rgba(255, 110, 100) : rgba(255, 255, 254);
        // 名字一行（放不下就截断），下面价格与选中数量。
        while (m > 0 && ancho_texto(buf, m) > w - 40) --m;
        g.texto({buf, m}, static_cast<float>(x + 38), static_cast<float>(y + 3), kt, color);
        char linea[64], m1[32];
        if (a.tienda == TipoTienda::DEPOSITO || a.tienda == TipoTienda::RETIRO || a.tienda == TipoTienda::MASCOTA)
            std::snprintf(linea, sizeof linea, "x%u", f.maximo);
        else if (a.tienda == TipoTienda::REPARAR)
            std::snprintf(linea, sizeof linea, "Damage %u: %s adena", f.maximo, con_miles(f.precio, m1, sizeof m1));
        else
            std::snprintf(linea, sizeof linea, "%s adena", con_miles(f.precio, m1, sizeof m1));
        g.texto(linea, static_cast<float>(x + 38), static_cast<float>(y + 17), kt, rgba(170, 160, 140));
        if (f.elegido) {
            std::snprintf(linea, sizeof linea, "%u", f.elegido);
            g.texto(linea, static_cast<float>(x + w - 6 - ancho_texto(linea, std::strlen(linea))), static_cast<float>(y + 17), kt,
                    rgba(255, 230, 120));
        }
        row_click(a, i, encima, {buf, m});
    }
    const int yp = y0 + ARRIBA + FILAS_TIENDA * FILA_TIENDA + 4;
    char pie[96], m1[32], m2[32];
    const u64 t = total(a);
    switch (a.tienda) {
    case TipoTienda::MAGIA:
        if (a.tienda_filas.empty()) {
            std::snprintf(pie, sizeof pie, "Nothing to learn now");
            break;
        }
        [[fallthrough]];
    case TipoTienda::COMPRA: std::snprintf(pie, sizeof pie, "Total %s / %s adena", con_miles(t, m1, sizeof m1), con_miles(adena_inventario(a), m2, sizeof m2)); break;
    case TipoTienda::VENTA: std::snprintf(pie, sizeof pie, "You get %s adena", con_miles(t, m1, sizeof m1)); break;
    case TipoTienda::RETIRO: std::snprintf(pie, sizeof pie, "Fee %s adena (30 each)", con_miles(t, m1, sizeof m1)); break;
    case TipoTienda::MASCOTA: std::snprintf(pie, sizeof pie, a.tienda_filas.empty() ? "The pet carries nothing" : "Click: use or equip"); break;
    case TipoTienda::REPARAR: std::snprintf(pie, sizeof pie, a.tienda_filas.empty() ? "No damaged weapons" : "Click a weapon to repair it"); break;
    default: std::snprintf(pie, sizeof pie, "Click: amount  Shift: +10  Right: -1"); break;
    }
    g.texto(pie, static_cast<float>(x0 + MARGEN), static_cast<float>(yp), kt, rgba(214, 190, 140));
    if (ui::boton_texto(g, e, "OK", x0 + MARGEN, yp + 18, 90, 18)) confirmar(a);
    if (ui::boton_texto(g, e, "Cancel", x0 + ui::VENTANA_ANCHO - MARGEN - 90, yp + 18, 90, 18)) cerrar(a);
}

}  // 匿名命名空间结束

// 某个格子里对象是什么类型。
u8 tipo_objeto(const App& a, Slot s) {
    const GfxId gfx = a.mundo.objetos.col<O_GFX>()[s];
    const u8 tipo = a.sprites.tipo(gfx);
    const bool sin_tabla = tipo == 0 && !a.sprites.accion(gfx, ACC_QUIETO) && !a.sprites.accion(gfx, ACC_CAMINAR);
    // 别的玩家变身或用了这张表不认识的 gfx：仍是角色。玩家带自己的名字且等级 0；怪物与 NPC 是 "$N" 或它们的等级。
    if (sin_tabla || tipo == TIPO_MONSTRUO) {
        const TablaObjetos& o = a.mundo.objetos;
        const std::string_view crudo = texto(a.mundo, o.col<O_NOMBRE>()[s]);
        if (!crudo.empty() && crudo[0] != '$' && crudo.find('^') == std::string_view::npos && o.col<O_NIVEL>()[s] == 0 &&
            !o.col<O_MASCOTA>()[s])
            return TIPO_PERSONAJE;
    }
    // 精灵表里没有该 gfx（画成洋红方块）：比本安装新的怪物，于是能攻击它；村庄 NPC 除外，他们叫 "Oficio^Nombre"（"Storage^Dorin"）并且是说话的。
    if (sin_tabla && s != a.mundo.objetos.buscar(a.mundo.jugador.id) &&
        a.desc.resolver(texto(a.mundo, a.mundo.objetos.col<O_NOMBRE>()[s])).find('^') == std::string_view::npos)
        return TIPO_MONSTRUO;
    // 攻城：城门是门；哨塔与王冠点击攻击（王冠是"打"下来的：`C_Attack`，服务器调它的 onAction）。
    if (tipo == TIPO_ESTRUCTURA) return a.sprites.accion(gfx, ACC_ABRIR) ? TIPO_PUERTA : u8{TIPO_MONSTRUO};
    if (gfx == GFX_CORONA) return TIPO_MONSTRUO;
    return tipo;
}

// 某个格子是不是 NPC。
bool es_npc(const App& a, Slot s) {
    u8 tipo = tipo_objeto(a, s);
    return tipo != TIPO_MONSTRUO && tipo != TIPO_ITEM && tipo != TIPO_PERSONAJE && s != a.mundo.objetos.buscar(a.mundo.jugador.id);
}

// 处理 NPC 对话窗口的输入。
void eventos_npc(App& a, const Evento& e) {
    switch (e.tipo) {
    case Ev::HTML:
        if (!a.cfg.ui_simple && es_pagina_lista(e.s[0])) {  // 队伍 / 血盟 / 好友：各有自己的窗口（0x497240、0x4b92f0、0x419040）
            abrir_lista_orig(a, e.s[0], e.s[1]);
            break;
        }
        if (e.s[0] == "monlist" && a.cfg.ui_simple) break;  // 变身（Shape Change），简易界面：forma_ui.cpp
        if (e.s[0].empty()) {
            if (a.npc == e.id) cerrar(a);
            break;
        }
        abrir_pagina(a, e.id, e.s[0], e.s[1]);
        a.npc_casa = static_cast<u32>(e.v[HT_CASA]);
        if (e.s[0] == "monlist" && e.id == a.mundo.jugador.id) {  // 变身（Shape Change）：回应是带自己 id 的 C_NPCAction
            a.npc_poly = 1;
            a.forma_item = 0;
        }
        break;
    case Ev::TELETRANSPORTE:
        if (e.id == a.mundo.jugador.id) {
            enviar(a, cmd::teletransporte(a.op));
            cerrar(a);
        }
        break;
    case Ev::LISTA_TIENDA: {
        static constexpr TipoTienda TIPOS[] = {TipoTienda::COMPRA, TipoTienda::VENTA, TipoTienda::RETIRO, TipoTienda::MASCOTA,
                                               TipoTienda::REPARAR};
        static_assert(std::size(TIPOS) == LISTA_REPARAR + 1);
        if (a.npc == 0) a.npc = e.id;
        // 修理那个不带 NPC：是正在说话的铁匠。
        const TipoTienda tipo = TIPOS[e.v[LT_TIPO]];
        abrir_tienda(a, e.v[LT_TIPO] == LISTA_REPARAR ? a.npc : e.id, tipo,
                     tipo == TipoTienda::RETIRO && e.v[LT_ALMACEN] ? static_cast<u8>(e.v[LT_ALMACEN]) : u8{0});
        break;
    }
    case Ev::MAGIA_EN_VENTA: {
        // 服务器价格（`C_SkillBuyOK`）：1 级 100 adena、2 级 400、3 级 900（k / 8 = 等级 − 1）。
        abrir_tienda(a, a.npc, TipoTienda::MAGIA);
        for (u32 k = 0; k < 64; ++k) {
            if (!(static_cast<u32>(e.v[MV_MASCARA + k / 32]) >> (k % 32) & 1)) continue;
            const Hechizo& h = a.hechizos[k + 1];
            FilaTienda f;
            f.id = k;
            f.gfx = h.icono;
            f.maximo = 1;
            f.bendicion = 1;
            f.precio = 100 * (k / 8 + 1) * (k / 8 + 1);
            f.nombre = h.existe() ? std::string(h.nombre) : "Spell " + std::to_string(k + 1);
            a.tienda_filas.push_back(std::move(f));
        }
        break;
    }
    case Ev::ITEM_TIENDA: {
        FilaTienda f;
        f.id = e.id;
        f.precio = static_cast<u32>(e.v[TI_PRECIO]);
        if (a.tienda == TipoTienda::VENTA || a.tienda == TipoTienda::REPARAR) {  // 只有 id 和价格：其余从背包取
            Slot s = a.mundo.inventario.items.buscar(e.id);
            if (s == SIN_SLOT) break;
            f.gfx = a.mundo.inventario.items.col<I_GFX>()[s];
            f.maximo = a.tienda == TipoTienda::REPARAR ? static_cast<u32>(e.v[IT_CANTIDAD]) : a.mundo.inventario.items.col<I_CANTIDAD>()[s];
            f.bendicion = a.mundo.inventario.items.col<I_BENDICION>()[s];
            f.nombre = nombre_item(a.mundo.inventario, s);
            f.atributos = atributos_item(a.mundo.inventario, s);
        } else {
            f.gfx = static_cast<u16>(e.v[IT_GFX]);
            f.maximo = a.tienda == TipoTienda::COMPRA ? 9999 : static_cast<u32>(e.v[IT_CANTIDAD]);
            // 商店不发状态：正常
            f.bendicion = a.tienda == TipoTienda::COMPRA ? u8{1} : static_cast<u8>(e.v[IT_BENDICION]);
            f.nombre = e.s[0];
            f.atributos = e.s[1];
            if (a.tienda == TipoTienda::MASCOTA && e.v[IT_IDENTIFICADO] >= 2) f.nombre += " (worn)";  // 2/3：已装备
        }
        a.tienda_filas.push_back(std::move(f));
        break;
    }
    default: break;
    }
}

// 原版对话窗口的尺寸。
void original_npc_size(const App& a, int& w, int& h) {
    const bool shop = a.tienda != TipoTienda::NINGUNA;
    w = shop ? SHOP_WINDOW_W : NPC_WINDOW_W;
    h = shop ? SHOP_WINDOW_H : NPC_WINDOW_H;
}

// 指针是否在 NPC 窗口上。
bool sobre_npc(const App& a) { return sobre_ventana(a, IdVentana::NPC); }

// 每帧推进 NPC 对话状态。
void procesar_npc(App& a, u64 /*ahora*/) {
    if (a.npc_local) return;
    if ((a.npc || a.tienda != TipoTienda::NINGUNA) && distancia_npc(a) > DISTANCIA_CIERRE) cerrar(a);
}

// 绘制 NPC 对话框。
void dibujar_npc(App& a) {
    if (!a.npc && a.tienda == TipoTienda::NINGUNA) return;
    Graficos& g = *a.g;
    char titulo[96] = "";
    if (a.tienda != TipoTienda::NINGUNA) {
        static const char* NOMBRES[] = {"", "Buy", "Sell", "Retrieve", "Deposit", "Learn magic", "Pet's bag", "Repair"};
        static_assert(std::size(NOMBRES) == static_cast<size_t>(TipoTienda::REPARAR) + 1);
        std::snprintf(titulo, sizeof titulo, "%s", NOMBRES[static_cast<int>(a.tienda)]);
    } else if (Slot s = a.mundo.objetos.buscar(a.npc); s != SIN_SLOT) {
        size_t n = expandir_desc(a.desc, texto(a.mundo, a.mundo.objetos.col<O_NOMBRE>()[s]), titulo, sizeof titulo - 1);
        titulo[n] = 0;
    }
    arrastrar_ventana(a, IdVentana::NPC);
    const Rect rv = rect_ventana(a, IdVentana::NPC);
    if (a.entrada.escape) {
        cerrar(a);
        return;
    }
    // 原版商店画自己的边框；其他窗口还用通用的。
    if (!a.cfg.ui_simple) {
    } else if (ui::ventana(g, a.entrada, a.cfg.ui_simple, rv.x, rv.y, titulo, opacidad_ventanas(a))) {
        cerrar(a);
        return;
    }
    if (a.tienda != TipoTienda::NINGUNA) dibujar_tienda(a, rv.x, rv.y);
    else dibujar_pagina(a, rv.x, rv.y);
}

// 原版的悬停框。
void draw_original_hover_box(App& a, int x, int top, int w, int h) {
    Graficos& g = *a.g;
    const u64 kb = clave_orden(CAPA_UI_TEXTO, 28), kl = clave_orden(CAPA_UI_TEXTO, 29);
    g.gpu().rectangulo(x, top, w, h, kb, rgba(0, 0, 0, 200));  // 压在下方的行文字上（exe 把这些像素连同文字一起压暗一半）
    const u32 light = rgba(189, 189, 189), dark = rgba(123, 123, 123);
    g.gpu().rectangulo(x, top, w - 1, 1, kl, light);
    g.gpu().rectangulo(x + 1, top + 1, w - 2, 1, kl, light);
    g.gpu().rectangulo(x, top + 1, 1, h - 1, kl, light);
    g.gpu().rectangulo(x + 1, top + 2, 1, h - 2, kl, light);
    g.gpu().rectangulo(x + 1, top + h - 1, w - 1, 1, kl, dark);
    g.gpu().rectangulo(x + 2, top + h - 2, w - 2, 1, kl, dark);
    g.gpu().rectangulo(x + w - 1, top, 1, h - 1, kl, dark);
    g.gpu().rectangulo(x + w - 2, top + 1, 1, h - 2, kl, dark);
}

// 按物品状态给列表项上色（原版）。
u32 original_item_color(u8 state) { return state_color(state); }

}  // lin 命名空间结束
