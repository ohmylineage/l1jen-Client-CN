// 传送书签。 - 聊天里 "/bookmark 名字" 记住所在的地方（`C_AddBookmark`）；服务器用 `S_Bookmarks` 确认，进入游戏时也把全部发来。 - 用受祝福的传送卷轴（用途 29）或用有已存书签的
//  Teleport / Mass Teleport 法术时选目的地：其中一个或 "Random"。右键点书签删除（`C_DeleteBookmark`）；Esc 取消。
#include "app/app.h"

namespace lin {

namespace {

constexpr u32 HECHIZO_TELEPORT = 5, HECHIZO_MASS_TELEPORT = 69;
constexpr int ANCHO = 240, FILA = ALTO_GLIFO + 10, TITULO = 22, FILAS_VISIBLES = 6;

// 高度固定：放不下的行用条或滚轮翻。
int alto_ventana() { return TITULO + 4 + FILAS_VISIBLES * FILA + 6; }

// 窗口位置：拖过的那个，或打开时居中。
void posicion(const App& a, int& x, int& y) {
    x = a.destino.x < 0 ? (a.gpu.ancho() - ANCHO) / 2 : a.destino.x;
    y = a.destino.y;
}

// 忽略大小写比较两个字符串。
bool igual_sin_mayusculas(std::string_view x, std::string_view y) {
    if (x.size() != y.size()) return false;
    for (size_t i = 0; i < x.size(); ++i)
        if ((x[i] | 0x20) != (y[i] | 0x20)) return false;
    return true;
}

// 去选的目的地（书签，或 `nullptr` 时随机）。
void ir(App& a, const Marcador* m) {
    ElegirDestino& d = a.destino;
    if (!a.cfg.ui_simple) d.enviado = true;  // 窗口一直留着到真正传送为止（0x418d84，在 0x4623aa 关闭）
    else d.abierto = false;
    // 没有坐标的行（x = y = 0，l1j-en 发的）用当前地图（0x418b50）。
    const u16 mapa = m ? (m->x == 0 && m->y == 0 ? static_cast<u16>(a.mundo.mapa) : m->mapa) : 0;
    const u32 id = m ? m->id : 0;
    if (d.item) {
        enviar(a, cmd::usar_teleport(a.op, d.item, mapa, id));
    } else {
        a.destino_mapa = mapa;
        a.destino_marcador = id;
        a.destino_elegido = true;
        pedir_hechizo(a, d.hechizo, 0);
    }
}

}  // 匿名命名空间结束

// 这个法术是不是传送。
bool es_hechizo_teleport(u32 id) { return id == HECHIZO_TELEPORT || id == HECHIZO_MASS_TELEPORT; }

// 处理书签窗口的输入。
void eventos_marcadores(App& a, const Evento& e) {
    if (e.tipo == Ev::TELETRANSPORTE || e.tipo == Ev::MAPA) a.destino.abierto = false;  // 传送已完成
    if (e.tipo != Ev::MARCADOR) return;
    auto it = std::find_if(a.marcadores.begin(), a.marcadores.end(), [&](const Marcador& m) { return m.id == e.id; });
    if (it == a.marcadores.end()) it = a.marcadores.insert(a.marcadores.end(), Marcador{});
    it->id = e.id;
    it->mapa = static_cast<u16>(e.v[MK_MAPA]);
    it->x = static_cast<u16>(e.v[MK_X]);
    it->y = static_cast<u16>(e.v[MK_Y]);
    it->nombre.assign(e.s[0]);
}

// 按消息 id 发一条提示。
static void aviso_cadena(App& a, int id) {
    a.chat.agregar(a.mensajes.linea(static_cast<size_t>(id)), rgba(255, 230, 120), CHAT_SISTEMA);
}

// 拒绝书签的地图（0x406df0）：文本 0xd6。
static bool mapa_sin_marcadores(u32 m) {
    return m == 2 || m == 5 || m == 6 || m == 0x53 || m == 0x54 || m == 0x1be || m == 0x1bf || (m >= 8 && m <= 0xf) || m == 0x12 ||
           m == 0x14 || m == 0x15;
}

// 把当前位置记为书签。
void marcar_lugar_aqui(App& a, std::string_view nombre) {
    if (nombre.empty()) return;
    if (nombre.size() > 27) return aviso_cadena(a, 0xcc);
    if (mapa_sin_marcadores(a.mundo.mapa)) return aviso_cadena(a, 0xd6);
    enviar(a, cmd::marcar_lugar(a.op, nombre));
}

// 处理 /bookmark 一类命令。
bool comando_marcador(App& a, std::string_view orden, std::string_view nombre) {
    if (igual_sin_mayusculas(orden, "bookmark")) {
        // 没名字：原版打开它的文本询问（文本 0x246，回调 0x40d240）；写下的名字走同一条路。
        if (nombre.empty()) abrir_prompt_marcador(a);
        else marcar_lugar_aqui(a, nombre);
        return true;
    }
    if (igual_sin_mayusculas(orden, "delbookmark")) {
        auto it = std::find_if(a.marcadores.begin(), a.marcadores.end(), [&](const Marcador& m) { return m.nombre == nombre; });
        if (it == a.marcadores.end()) {
            a.chat.agregar("/delbookmark: there is no bookmark with that name.", rgba(255, 230, 120), CHAT_SISTEMA);
        } else {
            enviar(a, cmd::borrar_marcador(a.op, nombre));
            a.marcadores.erase(it);
        }
        return true;
    }
    return false;
}

// 选择传送目的地（法术或卷轴）。
bool elegir_destino(App& a, ObjId item, u32 hechizo) {
    // 只在戴着 Ring of Teleport Control（`S_Ability` 1，`jugador.anillos` 第 1 位）时；否则随机。原版客户端（0x409690、0x4ac830）只要戴着戒指就打开书
    // 签窗口，即使没有书签。50 级以上精灵开着 /telcon 也打开（0x409690：职业 == 2 && 等级 >= 50 && telcon）。受祝福卷轴（唯一带 item 来的，`inventario_ui.cp
    // p`）总是可选，不用戒指。
    const bool control = item || (a.mundo.jugador.anillos & 2) || (a.telcon && clase_personaje(a) == 2 && a.mundo.jugador.nivel >= 50);
    if (!control || (a.marcadores.empty() && a.cfg.ui_simple)) return false;
    a.destino = ElegirDestino{};
    a.destino.abierto = true;
    a.destino.item = item;
    a.destino.hechizo = hechizo;
    return true;
}

// 指针是否在目的地列表上。
bool sobre_destino(const App& a) {
    if (!a.cfg.ui_simple) return sobre_ventana(a, IdVentana::DESTINO);
    int x = 0, y = 0;
    posicion(a, x, y);
    return a.destino.abierto && ui::sobre(a.entrada, x, y, ANCHO, alto_ventana());
}

// 绘制目的地列表（新界面）。
void dibujar_destino(App& a) {
    ElegirDestino& d = a.destino;
    if (!d.abierto || !a.cfg.ui_simple) return;  // 原版界面把它画成带框窗口（见 dibujar_destino_orig）
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const u64 kf = clave_orden(CAPA_UI, 3), kt = clave_orden(CAPA_UI_TEXTO, 3);
    int x = 0, y = 0;
    posicion(a, x, y);
    // 拖标题（关闭按钮不在范围内）。
    const int alto = alto_ventana();
    if (e.pulsado && ui::sobre(e, x, y, ANCHO - 22, TITULO)) {
        d.arrastrando = true;
        d.dx = e.mx - x;
        d.dy = e.my - y;
    }
    if (d.arrastrando) {
        a.clic_consumido = true;  // 指针移出窗口也不会走动
        if (!e.presionado) {
            d.arrastrando = false;
            e.clic = false;  // 贴着屏幕边缘时松手可能落到某一行上
        } else {
            x = std::clamp(e.mx - d.dx, 0, std::max(0, a.gpu.ancho() - ANCHO));
            y = std::clamp(e.my - d.dy, 0, std::max(0, a.gpu.alto() - alto));
        }
    }
    d.x = x;
    d.y = y;

    ui::recuadro(g, x, y, ANCHO, alto, 240);
    g.gpu().rectangulo(x, y, ANCHO, TITULO, kf + (1u << 24), rgba(44, 34, 24, 240));
    g.texto("Teleport to...", static_cast<float>(x + 8), static_cast<float>(y + 5), kt, ui::COLOR_TITULO);
    const bool cerrar_boton = ui::boton_texto(g, e, "x", x + ANCHO - 20, y + 3, 16, 16);

    // 行：书签或最后的 "Random"。窗口上滚轮翻行。
    const u32 total = static_cast<u32>(a.marcadores.size()) + 1;
    const int ry = y + TITULO + 4, rancho = ANCHO - 8 - 24;
    barra_scroll_ventana(a, d.barra, x + ANCHO - 14, ry, FILAS_VISIBLES * FILA, total, FILAS_VISIBLES, d.desplaza,
                         clave_orden(CAPA_UI, 4), sobre_destino(a));
    const Marcador* elegido = nullptr;
    bool azar = false, borrado = false;
    for (int f = 0; f < FILAS_VISIBLES; ++f) {
        const size_t i = d.desplaza + static_cast<size_t>(f);
        if (i >= total) break;
        const int fy = ry + f * FILA;
        const bool encima = ui::sobre(e, x + 8, fy, rancho, FILA - 2);
        g.gpu().rectangulo(x + 8, fy, rancho, FILA - 2, kf, encima ? rgba(60, 50, 35, 230) : rgba(28, 24, 20, 230));
        if (i == a.marcadores.size()) {
            g.texto("Random", static_cast<float>(x + 14), static_cast<float>(fy + 5), kt, rgba(170, 160, 140));
            azar |= encima && e.clic;
            continue;
        }
        const Marcador& m = a.marcadores[i];
        g.texto(m.nombre, static_cast<float>(x + 14), static_cast<float>(fy + 5), kt, ui::COLOR_TEXTO);
        if (encima && e.clic) elegido = &m;
        if (encima && e.clic_derecho) {  // 删掉它
            enviar(a, cmd::borrar_marcador(a.op, m.nombre));
            a.marcadores.erase(a.marcadores.begin() + static_cast<std::ptrdiff_t>(i));
            borrado = true;
            break;
        }
    }

    const bool cancelar = e.escape || (e.clic_derecho && !borrado) || cerrar_boton;
    e.escape = false;
    if (elegido || azar) ir(a, elegido);
    else if (cancelar || a.marcadores.empty()) d.abierto = false;
}

// 原版界面：S3EP1U.bin 的书签列表窗口。带 Ring of Teleport Control（`S_Ability` 1）用传送就打开（0x409690 卷轴、0x4ac830 法术）；点名字就用那个书签发使用（0x4
// 18b50 → 0x418d62 `cdhhh`：对象，然后 `S_Bookmarks` 行的三个词；法术发 0x500320 `ccchhh`）。类：窗口 ctor 0x419040，绘制 0x419360，行列表 0x41
// 8a50（矩形 (23,46)-(174,260)，行 12 px，行在 (25,49)，最多 17 行）。 - 半透明背景 978 在 (8,11)，边框 979，装饰 980 在 (2,11) 在行上，关闭 969 在 (
// 182,19)； - 滚动条（0x47cd80）：轨 971 在 (176,60)，上箭头在 (176,52)，下箭头在 (177,239)，范围 0..数量-1（不到 3 行时 0..2）； - 没标题、没 Random 行
// 、没按钮：名字用纯色 0x5ef7（聊天段 0x432aa0），点中的行在 145 px 上染色，同 NPC 列表（0x498d90）；关窗口取消，Esc 关掉。
bool destino_orig_abierto(const App& a) { return !a.cfg.ui_simple && a.destino.abierto; }

// 原版目的地窗口的矩形。
Rect rect_destino_orig(const App& a) { return rect_lista_orig(a); }

// 绘制原版目的地窗口。
void dibujar_destino_orig(App& a) {
    ElegirDestino& d = a.destino;
    if (!destino_orig_abierto(a)) return;
    constexpr u32 IMG_BG = 978, IMG_FRAME = 979, IMG_ORNAMENT = 980, IMG_CLOSE = 969;
    constexpr int CLOSE_X = 182, CLOSE_Y = 19, ROWS = 17, ROW_H = 12, ROW_X = 25, ROW_Y = 49, TINT_W = 145;
    constexpr int HIT_L = 23, HIT_T = 46, HIT_R = 174, HIT_B = 260;
    constexpr int SCROLL_X = 176, SCROLL_Y = 52, SCROLL_H = 199;
    arrastrar_ventana(a, IdVentana::DESTINO);
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const Rect r = rect_ventana(a, IdVentana::DESTINO);
    const u64 kb = clave_orden(CAPA_UI, 10), kf = clave_orden(CAPA_UI, 11), km = clave_orden(CAPA_UI, 12), kc = clave_orden(CAPA_UI, 16),
              kt = clave_orden(CAPA_UI_TEXTO, 16);
    g.gpu().dibujar(g.img(IMG_BG), r.x + 8, r.y + 11, kb, rgba(255, 255, 255, opacidad_ventanas(a)));
    g.gpu().dibujar(g.img(IMG_FRAME), r.x, r.y, kf);
    const bool sobre_cierre = ui::sobre(e, r.x + CLOSE_X, r.y + CLOSE_Y, 14, 14);
    g.gpu().dibujar(g.img(IMG_CLOSE), r.x + CLOSE_X, r.y + CLOSE_Y, kc, sobre_cierre ? rgba(255, 255, 255) : rgba(200, 200, 200));
    if ((sobre_cierre && e.clic) || e.escape) {
        d.abierto = false;
        e.escape = false;
        return;
    }
    const u32 total = static_cast<u32>(a.marcadores.size());
    // 选中行（否则指针下那行）上按 Del / Backspace 问删不删（文本 0x34e）。
    if ((e.suprimir || e.retroceso) && !a.escribiendo_chat && !d.enviado) {
        int fila = d.sel;
        if (fila < 0 && ui::sobre(e, r.x + HIT_L, r.y + HIT_T, HIT_R - HIT_L, HIT_B - HIT_T))
            fila = static_cast<int>(std::min<u32>(d.desplaza, total ? total - 1 : 0)) + (e.my - (r.y + HIT_T)) / ROW_H;
        if (fila >= 0 && static_cast<u32>(fila) < total) abrir_prompt_borrar_marcador(a, a.marcadores[static_cast<size_t>(fila)].id);
        e.suprimir = e.retroceso = false;
    }
    // 条每步滚一行，到最后一行为止（原版范围是 数量-1，不到 3 行时 2）。
    const bool sobre_lista = sobre_ventana(a, IdVentana::DESTINO);
    original_scrollbar(a, d.barra, r.x + SCROLL_X, r.y + SCROLL_Y, SCROLL_H, std::max<u32>(total, 3) + ROWS - 1, ROWS, d.desplaza,
                       sobre_lista, 0, -2);
    const u32 primero = std::min(d.desplaza, total ? total - 1 : 0);
    // 点一行：命中行从画的行往上 3 px 开始（列表矩形顶 46 对文本 49）。
    if (sobre_lista && e.clic && !d.enviado && ui::sobre(e, r.x + HIT_L, r.y + HIT_T, HIT_R - HIT_L, HIT_B - HIT_T)) {
        const u32 i = primero + static_cast<u32>((e.my - (r.y + HIT_T)) / ROW_H);
        if (i < total) {
            d.sel = static_cast<int>(i);
            ir(a, &a.marcadores[i]);
        }
    }
    for (int k = 0; k < ROWS && primero + static_cast<u32>(k) < total; ++k) {
        const u32 i = primero + static_cast<u32>(k);
        const int y = r.y + ROW_Y + k * ROW_H;
        if (d.sel == static_cast<int>(i)) g.gpu().rectangulo(r.x + ROW_X, y, TINT_W, ROW_H, km, rgba(0, 0, 85), Mezcla::PANTALLA);
        g.texto(a.marcadores[i].nombre, static_cast<float>(r.x + ROW_X), static_cast<float>(y), kt, rgb555(0x5ef7));
    }
    draw_original_overlay(a, r.x + 2, r.y + 11, IMG_ORNAMENT);
}

}  // lin 命名空间结束
