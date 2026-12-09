// 交付项 2：选角。图与位置取自 l1j-client 的 `drawmode/draw_char_sel.cpp` 与 `widgets/sdl_animate_button.cpp` / `sdl_char_info.cpp
// `：背景 815.png，4 个格子带每职业每性别的 PNG 动画，数据面板。简单界面（F2）里左边是全部角色的文本列表，右边是所选的那个的动画。
#include "app/app.h"
#include "i18n/textos.h"

namespace lin {

namespace {

// 按（职业 × 2 + 性别）的格子动画：首 PNG、数量、静止与高亮 PNG。
struct AnimRanura {
    u16 primero, cantidad, quieto, resaltado;
};
constexpr AnimRanura ANIM[] = {
    {714, 86, 799, 801},  {629, 82, 711, 713},  // 王子 / 公主
    {378, 71, 449, 451},  {315, 60, 375, 377},  // 骑士
    {245, 67, 312, 314},  {166, 76, 242, 244},  // 精灵
    {531, 95, 626, 628},  {452, 76, 528, 530},  // 法师
    {90, 73, 163, 165},   {25, 62, 87, 89},  // 黑暗精灵
    {841, 65, 906, 907},  {908, 58, 966, 967},  // 龙骑士
    {969, 68, 1037, 1038}, {1039, 87, 1126, 1127},  // 幻术师
};
constexpr AnimRanura ANIM_VACIA = {1, 24, 0, 0};  // “新角色”
constexpr int X_RANURA[4] = {0x013, 0x0b0, 0x14d, 0x1ea};
constexpr int ANCHO_RANURA = 150, ALTO_RANURA = 250;
constexpr int MS_FRAME_RANURA = 67;

// 角色列表项的待机动画。
const AnimRanura& anim_de(const PersonajeLista* p) {
    if (!p) return ANIM_VACIA;
    int i = p->v[PJ_CLASE] * 2 + p->v[PJ_SEXO];
    return (i >= 0 && i < 14) ? ANIM[i] : ANIM_VACIA;
}

// 是否已选中角色。
bool hay_elegido(const App& a) { return a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size()); }

}  // 匿名命名空间结束

// 进入游戏。
void entrar_juego(App& a) {
    enviar(a, cmd::entrar(a.op, a.pjs[a.pj_sel].nombre));
    cambiar_pantalla(a, Pantalla::CARGANDO);
}

namespace {

// 退回登录界面。
void volver_login(App& a) {
    // 同原版，通知（`C_ReturnToLogin`：服务器关掉账号的会话）而不是只切断；客户端再进来时照样重连。
    if (a.red.estado() == EstadoRed::CONECTADA) {
        enviar(a, Escritor(a.op, Cli::RETURNTOLOGIN));
        SDL_Delay(100);  // 留给写线程发出去的时间
    }
    a.red.cerrar();
    a.estado_red_previo = EstadoRed::CERRADA;
    a.esperando = false;
    cambiar_pantalla(a, Pantalla::LOGIN);
}

// 进入创建角色界面。
void nuevo_personaje(App& a) {
    a.nombre_nuevo.clear();
    a.clase_nueva = 0;
    a.sexo_nuevo = 0;
    std::memset(a.extra, 0, sizeof a.extra);
    cambiar_pantalla(a, Pantalla::CREAR);
}

// 简单界面：左边列表（每格一行；空的建角），右边所选那个的动画与数据。删除要点两次。
constexpr int FILA_PJ = 40, LISTA_X = 20, LISTA_Y = 44, LISTA_W = 290, DATOS_X = 330, DATOS_W = 290;

// 简易界面的角色选择。
void seleccion_simple(App& a) {
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 0);
    char t[96];
    g.gpu().rectangulo(0, 0, g.gpu().ancho(), g.gpu().alto(), clave_orden(CAPA_FONDO, 0), ui::COLOR_FONDO_SIMPLE);
    g.texto(tr(Tx::PJ_TITULO), LISTA_X, 18, kt, ui::COLOR_TITULO);
    ui::recuadro(g, LISTA_X, LISTA_Y - 6, LISTA_W, 384);
    ui::recuadro(g, DATOS_X, LISTA_Y - 6, DATOS_W, 384);

    const int ranuras = std::min(9, std::max(a.max_pj, static_cast<int>(a.pjs.size())));
    for (int i = 0; i < ranuras; ++i) {
        const int y = LISTA_Y + i * FILA_PJ;
        const PersonajeLista* p = i < static_cast<int>(a.pjs.size()) ? &a.pjs[i] : nullptr;
        const bool encima = ui::sobre(e, LISTA_X + 4, y, LISTA_W - 8, FILA_PJ - 4);
        if (i == a.pj_sel || encima)
            g.gpu().rectangulo(LISTA_X + 4, y, LISTA_W - 8, FILA_PJ - 4, clave_orden(CAPA_UI, 3),
                               i == a.pj_sel ? rgba(90, 70, 40, 230) : rgba(50, 40, 28, 230));
        if (p) {
            g.texto(p->nombre, LISTA_X + 12, y + 5, kt, ui::COLOR_TEXTO);
            std::snprintf(t, sizeof t, tr(Tx::PJ_LINEA), p->v[PJ_NIVEL], nombre_clase(p->v[PJ_CLASE]),
                          p->clan.empty() ? "" : "  -  ", p->clan.c_str());
            g.texto(t, LISTA_X + 12, y + 20, kt, rgba(170, 160, 140));
        } else {
            g.texto(tr(Tx::PJ_NUEVO), LISTA_X + 12, y + 12, kt, encima ? ui::COLOR_TITULO : rgba(120, 110, 90));
        }
        if (encima && e.clic) {
            if (!p) return nuevo_personaje(a);
            if (a.pj_sel != i) a.t_anim = e.ahora_ms;
            a.pj_sel = i;
            a.confirmar_borrado = false;
        }
    }

    if (hay_elegido(a)) {
        const PersonajeLista& p = a.pjs[a.pj_sel];
        const AnimRanura& an = anim_de(&p);
        const u32 imagen = an.primero + static_cast<u32>((e.ahora_ms - a.t_anim) / MS_FRAME_RANURA % an.cantidad);
        g.gpu().dibujar(g.png(imagen), DATOS_X + (DATOS_W - ANCHO_RANURA) / 2, LISTA_Y - 20, clave_orden(CAPA_UI, 4));
        ui::texto_centrado(g, p.nombre, DATOS_X, LISTA_Y + 226, DATOS_W, ui::COLOR_TITULO);
        const struct { const char* n; int v; } datos[] = {
            {"HP", p.v[PJ_HP]},     {"STR", p.v[PJ_FUE]}, {"MP", p.v[PJ_MP]},   {"DEX", p.v[PJ_DES]},
            {"AC", p.v[PJ_CA]},     {"CON", p.v[PJ_CON]}, {tr(Tx::PJ_LEGAL), p.v[PJ_LEGAL]}, {"WIS", p.v[PJ_SAB]},
            {tr(Tx::PJ_NIVEL), p.v[PJ_NIVEL]}, {"CHA", p.v[PJ_CAR]}, {"", 0},             {"INT", p.v[PJ_INT]},
        };
        for (int k = 0; k < 12; ++k) {
            if (!*datos[k].n) continue;
            const int x = DATOS_X + 24 + (k % 2) * 140, y = LISTA_Y + 248 + (k / 2) * 16;
            g.texto(datos[k].n, x, y, kt, rgba(170, 160, 140));
            std::snprintf(t, sizeof t, "%d", datos[k].v);
            g.texto(t, x + 60, y, kt, ui::COLOR_TEXTO);
        }
    } else {
        ui::texto_centrado(g, tr(Tx::PJ_ELEGIR), DATOS_X, LISTA_Y + 170, DATOS_W, rgba(120, 110, 90));
    }

    const int by = 444;
    if ((ui::boton_texto(g, e, tr(Tx::PJ_ENTRAR), DATOS_X, by, 92, 22) || e.enter) && hay_elegido(a)) return entrar_juego(a);
    if (ui::boton_texto(g, e, tr(a.confirmar_borrado ? Tx::PJ_SEGURO : Tx::PJ_BORRAR), DATOS_X + 99, by, 92, 22) && hay_elegido(a)) {
        if (a.confirmar_borrado) enviar(a, cmd::borrar_personaje(a.op, a.pjs[a.pj_sel].nombre));
        a.confirmar_borrado = !a.confirmar_borrado;
    }
    if (ui::boton_texto(g, e, tr(Tx::UI_VOLVER), DATOS_X + 198, by, 92, 22) || e.escape) return volver_login(a);
    g.texto(tr(Tx::UI_F2_ORIGINAL), LISTA_X, by + 5, kt, rgba(120, 110, 90));
}

// 回选角画面：丢掉上一个角色的（从游戏用 `C_ChangeChar` 回来或断线后也用：服务器会重发城堡领主、攻城与徽章）。
void volver_a_personajes(App& a) {
    a.mundo.limpiar();
    a.tienda_pj.vendedores.clear();
    a.tienda_pj.vista = 0;
    a.castillos = {};
    a.emblemas_pedidos.clear();
    emblemas_abrir(a);  // 这个服务器的缓存（Emblem.dat）
    a.pj_sel = -1;
    a.pagina = 0;
    a.esperando = false;
    cambiar_pantalla(a, Pantalla::PERSONAJES);
}

}  // 匿名命名空间结束

// 职业编号对应的名字。
const char* nombre_clase(int c) {
    // 顺序是包里的职业顺序（王子到幻术师）。
    static const Tx n[] = {Tx::CLASE_PRINCIPE, Tx::CLASE_CABALLERO, Tx::CLASE_ELFO, Tx::CLASE_MAGO,
                           Tx::CLASE_ELFO_OSCURO, Tx::CLASE_CABALLERO_DRAGON, Tx::CLASE_ILUSIONISTA};
    return (c >= 0 && c < 7) ? tr(n[c]) : "?";
}

// 处理选角色界面的输入。
void eventos_personajes(App& a, const Evento& e) {
    switch (e.tipo) {
    case Ev::CANTIDAD_PERSONAJES:
        a.cantidad_pj = e.v[0];
        a.max_pj = e.v[1];
        a.pjs.clear();
        volver_a_personajes(a);
        break;
    case Ev::VOLVER_PERSONAJES:
        // `S_PacketBox` 42：l1j-en 只用它答 `C_NewCharSelect`；客户端保留登录时收到的列表。没有存下的列表（从没到过选角）就忽略。
        if (a.pjs.empty()) break;
        a.ventana_salida = false;
        volver_a_personajes(a);
        break;
    case Ev::PERSONAJE:
    case Ev::PERSONAJE_NUEVO: {
        PersonajeLista p;
        p.nombre.assign(e.s[0]);
        p.clan.assign(e.s[1]);
        std::memcpy(p.v, e.v, sizeof p.v);
        a.pjs.push_back(std::move(p));
        if (e.tipo == Ev::PERSONAJE_NUEVO) {
            a.pj_sel = static_cast<int>(a.pjs.size()) - 1;
            a.t_anim = a.entrada.ahora_ms;
            cambiar_pantalla(a, Pantalla::PERSONAJES);
        }
        break;
    }
    case Ev::PERSONAJE_BORRADO:
        if (a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())) a.pjs.erase(a.pjs.begin() + a.pj_sel);
        a.pj_sel = -1;
        break;
    case Ev::ENTRAR_JUEGO:
        a.mascotas.clear();  // 本次会话里来的靠 S_PetCtrlMenu（书签靠 S_Bookmarks）
        a.marcadores.clear();
        if (clase_personaje(a) != 2) a.telcon = false;  // /telcon 只有精灵能跨登录保留
        a.mascota_eligiendo = 0;
        a.es_gm = hay_elegido(a) && a.pjs[static_cast<size_t>(a.pj_sel)].v[PJ_GM] != 0;
        a.gm_apuntando = 0;
        a.gm_repeticiones = 0;
        a.chat_tam = 0;
        a.paleta_chat = false;
        cambiar_pantalla(a, Pantalla::JUEGO);
        break;
    default: break;
    }
}

// 绘制选角色界面。
void frame_personajes(App& a) {
    Graficos& g = *a.g;
    Gpu& gpu = g.gpu();
    EntradaFrame& e = a.entrada;

    if (a.cfg.ui_simple) return seleccion_simple(a);
    gpu.dibujar(g.png(815), 0, 0, clave_orden(CAPA_FONDO, 0));
    for (int i = 0; i < 4; ++i) {
        int idx = a.pagina * 4 + i;
        const PersonajeLista* p = idx < static_cast<int>(a.pjs.size()) ? &a.pjs[idx] : nullptr;
        bool disponible = p || idx < a.max_pj;
        if (!disponible) continue;
        const AnimRanura& an = anim_de(p);
        bool encima = ui::sobre(e, X_RANURA[i], 0, ANCHO_RANURA, ALTO_RANURA);
        bool seleccionado = (idx == a.pj_sel);
        u32 imagen;
        if (seleccionado || (!p && encima)) {
            u64 t = (a.entrada.ahora_ms - a.t_anim) / MS_FRAME_RANURA;
            imagen = an.primero + static_cast<u32>(t % an.cantidad);
        } else {
            imagen = encima ? an.resaltado : an.quieto;
        }
        gpu.dibujar(g.png(imagen), X_RANURA[i], 0, clave_orden(CAPA_UI, 0));
        if (encima && e.clic) {
            if (p) {
                if (a.pj_sel != idx) a.t_anim = a.entrada.ahora_ms;
                a.pj_sel = idx;
            } else {
                return nuevo_personaje(a);
            }
        }
    }

    // 所选角色的数据面板（`sdl_char_info.cpp`）。
    if (hay_elegido(a)) {
        const PersonajeLista& p = a.pjs[a.pj_sel];
        u64 k = clave_orden(CAPA_UI_TEXTO, 0);
        u32 c = rgba(255, 255, 254);
        char t[32];
        auto num = [&](int v, int x, int y) {
            std::snprintf(t, sizeof t, "%d", v);
            g.texto(t, x, y, k, c);
        };
        g.texto(p.nombre, 167, 297, k, c);
        g.texto(p.clan, 167, 316, k, c);
        g.texto(nombre_clase(p.v[PJ_CLASE]), 167, 340, k, c);
        num(p.v[PJ_LEGAL], 167, 360);
        num(p.v[PJ_HP], 167, 397);
        num(p.v[PJ_MP], 167, 419);
        num(p.v[PJ_CA], 167, 441);
        num(p.v[PJ_NIVEL], 403, 315);
        num(p.v[PJ_FUE], 403, 350);
        num(p.v[PJ_DES], 403, 369);
        num(p.v[PJ_CON], 403, 387);
        num(p.v[PJ_SAB], 404, 405);
        num(p.v[PJ_CAR], 403, 423);
        num(p.v[PJ_INT], 404, 442);
    }

    // 按钮：翻页、进入、返回、删除。
    int paginas = (std::max(a.max_pj, static_cast<int>(a.pjs.size())) + 3) / 4;
    if (ui::boton(g, e, 0x6e5, 0x0f7, 0x10b) && a.pagina > 0) --a.pagina;
    if (ui::boton(g, e, 0x6e7, 0x16c, 0x10b) && a.pagina + 1 < paginas) ++a.pagina;
    bool entrar = ui::boton(g, e, 0x334, 0x20d, 0x185) || (e.enter && a.pj_sel >= 0);
    if (entrar && hay_elegido(a)) return entrar_juego(a);
    if (ui::boton(g, e, 0x336, 0x20d, 0x19a) || e.escape) return volver_login(a);
    if (ui::boton(g, e, 0x134, 0x20d, 0x1b5) && hay_elegido(a))
        enviar(a, cmd::borrar_personaje(a.op, a.pjs[a.pj_sel].nombre));
}

}  // lin 命名空间结束
