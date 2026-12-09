// 交付项 1：登录画面。位置与图取自 l1j-client 的 `drawmode/draw_login.cpp`：背景 814.png，框 59.img，按钮 53/65/55/57（+1 = 高亮）。简单界面（F2）里是自家
//  logo 下的文本框（`settings.ini` 的 "logo" 选项）。账号上面是 `settings.ini` 的服务器菜单（"servidor="）；连接时按所选服务器的协议选 opcode 表。账号按服务器记；密
// 码不记。
#include <algorithm>
#include "app/app.h"
#include "i18n/textos.h"

namespace lin {

namespace {

// 把 `t` 按词切成不超过 `ancho` 像素的行（单个字符不切）并对每行调 `f`。'\n' 是另一行；空行给一个空行。
template <class F>
void renglones(std::string_view t, int ancho, F&& f) {
    while (true) {
        const size_t fin = t.find('\n');
        std::string_view linea = t.substr(0, fin);
        do {
            size_t k = linea.empty() ? 0 : bytes_que_caben(linea.data(), linea.size(), ancho);
            if (k == 0) k = linea.size();
            f(linea.substr(0, k));
            linea = linea.substr(k);
            while (!linea.empty() && linea.front() == ' ') linea.remove_prefix(1);
        } while (!linea.empty());
        if (fin == std::string_view::npos) return;
        t = t.substr(fin + 1);
    }
}

// 滚轮与 PgUp/PgDn 之后的最上一行，限制在 [0, 总数 − 可见]。
int desplazar(const EntradaFrame& e, int actual, int total, int visibles) {
    int s = actual - e.rueda * 2;
    if (e.pagina_arriba) s -= visibles;
    if (e.pagina_abajo) s += visibles;
    return std::clamp(s, 0, std::max(0, total - visibles));
}

// 本安装 `59.img` 的框比 l1j-client 里低几像素。
constexpr int X_CAJAS = 520, Y_USUARIO = 340, Y_CLAVE = 362, ANCHO_CAJA = 100;
constexpr int X_BOTONES = 0x213;

// 登录错误码对应的提示。
const char* motivo_login(int codigo) {
    switch (codigo) {
    case 7: return tr(Tx::LOGIN_ERR_CUENTA_EXISTE);
    case 8: return tr(Tx::LOGIN_ERR_CLAVE);
    case 22: return tr(Tx::LOGIN_ERR_EN_USO);
    default: return tr(Tx::LOGIN_ERR_RECHAZO);
    }
}

}  // 匿名命名空间结束

// 开始登录流程。
void iniciar_login(App& a) {
    if (a.usuario.empty() || a.clave.empty() || a.esperando) return;
    const Servidor& sv = servidor_elegido(a.cfg);
    if (!tabla_opcodes(sv.protocolo, a.op)) {
        a.aviso = std::string(tr(Tx::LOGIN_ERR_PROTOCOLO)) + sv.protocolo;
        return;
    }
    a.aviso.clear();
    a.esperando = true;
    if (!sv.lanzador.empty()) {  // 先起服务端的启动器，它会打印本地代理的端口
        a.lanzador.iniciar(sv.lanzador);
        return;
    }
    a.red.iniciar(sv.host, sv.puerto, a.op);  // 连上后先发版本号与登录
    a.estado_red_previo = EstadoRed::CONECTANDO;
}

// 读取启动器输出的代理端口。
void atender_lanzador(App& a) {
    u16 puerto = 0;
    if (!a.lanzador.terminado(puerto)) return;
    if (puerto == 0) {
        a.aviso = tr(Tx::LOGIN_ERR_LANZADOR);
        a.esperando = false;
        return;
    }
    a.red.iniciar(servidor_elegido(a.cfg).host, puerto, a.op);
    a.estado_red_previo = EstadoRed::CONECTANDO;
}

namespace {

// 简单界面的 logo："logo" 选项的 PNG 缩小到放得进框，或文字标题。
void dibujar_logo(App& a, int x, int y, int w, int h) {
    Graficos& g = *a.g;
    if (!a.cfg.logo.empty()) {
        static const std::string carpeta_config = ruta_configuracion().substr(0, ruta_configuracion().rfind('/') + 1);
        const std::string ruta = a.cfg.logo[0] == '/' ? a.cfg.logo : carpeta_config + a.cfg.logo;
        const RegionAtlas& r = g.png_archivo(ruta);
        if (r.valida()) {
            const float esc = std::min({1.0f, static_cast<float>(w) / r.w, static_cast<float>(h) / r.h});
            const float lw = r.w * esc, lh = r.h * esc;
            g.gpu().dibujar_escalado(r, x + (w - lw) / 2, y + (h - lh) / 2, lw, lh, clave_orden(CAPA_UI, 1));
            return;
        }
    }
    ui::texto_centrado(g, "L I N E A G E", x, y + h / 2 - 8, w, ui::COLOR_TITULO);
}

}  // 匿名命名空间结束

// 处理登录界面的输入。
void eventos_login(App& a, const Evento& e) {
    switch (e.tipo) {
    case Ev::RESULTADO_LOGIN:
        if (e.v[0] == 0 && servidor_elegido(a.cfg).usuario != a.usuario) {  // 账号留给下次用
            servidor_elegido(a.cfg).usuario = a.usuario;
            guardar_config(a.cfg);
        }
        if (e.v[0] != 0) {
            a.aviso = motivo_login(e.v[0]);
            a.esperando = false;
            a.red.cerrar();
            a.estado_red_previo = EstadoRed::CERRADA;
        }
        break;
    case Ev::NOTICIAS:
        a.noticias.assign(e.s[0]);
        a.mostrando_noticias = true;
        a.scroll_texto = 0;
        break;
    default: break;
    }
}

// 绘制登录界面。
void frame_login(App& a) {
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const bool simple = a.cfg.ui_simple;
    // 账号与密码框：`59.img` 里的，或简单界面的。
    const int x_cajas = simple ? 290 : X_CAJAS, y_usuario = simple ? 266 : Y_USUARIO, y_clave = simple ? 294 : Y_CLAVE;
    const int ancho_caja = simple ? 130 : ANCHO_CAJA;
    const int y_servidor = simple ? 238 : Y_USUARIO - 58, x_servidor = simple ? x_cajas : X_CAJAS - 30;
    const Servidor& sv = servidor_elegido(a.cfg);
    char pie[160];
    std::snprintf(pie, sizeof pie, "%s:%u  %s", sv.host.c_str(), sv.puerto, sv.protocolo.c_str());
    if (simple) {
        g.gpu().rectangulo(0, 0, g.gpu().ancho(), g.gpu().alto(), clave_orden(CAPA_FONDO, 0), ui::COLOR_FONDO_SIMPLE);
        dibujar_logo(a, 40, 24, 560, 190);
        ui::recuadro(g, 190, 222, 260, 168);  // 留出设置按钮的位置，下方是提示
        // 标签贴在它框的左边（不是固定 x）："Mot de passe" 不碰字段。
        auto etiqueta = [&](Tx clave, int y) {
            const std::string_view t = tr(clave);
            g.texto(t, x_cajas - 10 - ancho_texto(t.data(), t.size()), y, clave_orden(CAPA_UI_TEXTO, 0), ui::COLOR_TITULO);
        };
        etiqueta(Tx::LOGIN_SERVIDOR, y_servidor);
        etiqueta(Tx::LOGIN_CUENTA, y_usuario);
        etiqueta(Tx::LOGIN_CLAVE, y_clave);
        ui::texto_centrado(g, pie, 0, 440, 640, rgba(120, 110, 90));
        ui::texto_centrado(g, tr(Tx::UI_F2_ORIGINAL), 0, 456, 640, rgba(120, 110, 90));
    } else {
        g.gpu().dibujar(g.png(814), 0, 0, clave_orden(CAPA_FONDO, 0));
        // 左边的羊皮纸上的欢迎文本（`intro-e.tbl`）：切成放得进羊皮纸的行，用滚轮或 PgUp/PgDn 滚（否则最后几行会出去）。
        constexpr int X = 34, Y = 59, ANCHO = 190, VISIBLES = 16;
        int total = 0;
        for (size_t i = 0; i < a.intro.cantidad(); ++i) renglones(a.intro.linea(i), ANCHO, [&](std::string_view) { ++total; });
        if (!a.mostrando_noticias) a.scroll_texto = desplazar(e, a.scroll_texto, total, VISIBLES);
        int n = 0;
        for (size_t i = 0; i < a.intro.cantidad(); ++i)
            renglones(a.intro.linea(i), ANCHO, [&](std::string_view r) {
                if (n >= a.scroll_texto && n < a.scroll_texto + VISIBLES)
                    g.texto(r, X, Y + ALTO_GLIFO * (n - a.scroll_texto), clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 255, 254));
                ++n;
            });
        ui::imagen(g, 59, 0x1a9, 0x138);
        g.texto_sombra(tr(Tx::LOGIN_SERVIDOR), static_cast<float>(x_servidor - 46), static_cast<float>(y_servidor), clave_orden(CAPA_UI_TEXTO, 0),
                       rgba(214, 190, 140));
        g.texto_sombra(pie, static_cast<float>(x_servidor), static_cast<float>(y_servidor + 17), clave_orden(CAPA_UI_TEXTO, 0),
                       rgba(200, 190, 160));
    }
    // 服务器菜单先走：打开时点击与 Escape 归它。
    bool bloqueado = a.esperando || a.mostrando_noticias;
    if (!bloqueado) {
        std::vector<std::string> nombres;
        for (const Servidor& s : a.cfg.servidores) nombres.push_back(s.nombre);
        if (ui::desplegable(g, e, nombres, a.cfg.servidor, a.menu_servidores, x_servidor, y_servidor, simple ? ancho_caja : ancho_caja + 30)) {
            a.usuario = servidor_elegido(a.cfg).usuario;  // 那个服务器的账号
            a.clave.clear();
            a.aviso.clear();
            guardar_config(a.cfg);
        }
    }

    if (e.clic && ui::sobre(e, x_cajas - 4, y_usuario - 4, ancho_caja + 8, 20)) a.foco = 0;
    if (e.clic && ui::sobre(e, x_cajas - 4, y_clave - 4, ancho_caja + 8, 20)) a.foco = 1;
    if (e.tab) a.foco ^= 1;
    EntradaFrame sin_texto = e;
    sin_texto.ntexto = 0;
    sin_texto.retroceso = false;
    const EntradaFrame& ec = bloqueado ? sin_texto : e;
    auto caja = simple ? ui::campo : ui::caja_texto;
    if (caja(g, ec, a.usuario, x_cajas, y_usuario, ancho_caja, a.foco == 0, false, 20)) a.foco = 1;
    bool enter_clave = caja(g, ec, a.clave, x_cajas, y_clave, ancho_caja, a.foco == 1, true, 20);

    bool login = enter_clave;
    if (simple) {
        login |= ui::boton_texto(g, e, tr(Tx::LOGIN_ENTRAR), 206, 326, 108, 20);
        if (ui::boton_texto(g, e, tr(Tx::LOGIN_SALIR), 326, 326, 108, 20)) a.salir = true;
        if (ui::boton_texto(g, e, tr(Tx::UI_AJUSTES), 266, 350, 108, 20)) a.ventana_ajustes = true;
    } else {
        login |= ui::boton(g, e, 53, X_BOTONES, 0x183);
        ui::boton(g, e, 65, X_BOTONES, 0x195);  // 新账号：L1J 在首次登录时自己创建
        ui::boton(g, e, 55, X_BOTONES, 0x1a8);  // 选项：和 2009 版登录一样什么都不做（设置窗口只在简易界面里有）
        if (ui::boton(g, e, 57, X_BOTONES, 0x1c2)) a.salir = true;
    }
    if (e.escape && !a.mostrando_noticias) a.salir = true;
    if (login && !bloqueado) iniciar_login(a);

    if (simple) {
        if (a.esperando && !a.mostrando_noticias) ui::texto_centrado(g, tr(Tx::LOGIN_CONECTANDO), 0, 372, 640, rgba(255, 230, 150));
        if (!a.aviso.empty()) ui::texto_centrado(g, a.aviso, 0, 372, 640, rgba(255, 120, 100));
    } else {
        if (a.esperando && !a.mostrando_noticias) g.texto(tr(Tx::LOGIN_CONECTANDO), 0x1b8, 0x128, clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 230, 150));
        if (!a.aviso.empty()) g.texto_sombra(a.aviso, 0x1a9, 0x128, clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 120, 100));
    }

    // 服务器新闻（`S_CommonNews`）：收到后才会请求角色列表。在表单之上（连文本与按钮），并且不透明。
    if (a.mostrando_noticias) {
        const int x = 150, y = 120, w = 340, h = 220;
        g.gpu().nivel_ventana(31);
        ui::recuadro(g, x, y, w, h, 255);
        // 新闻：切成放得进框的行；高度给 OK 按钮留位置。
        const int ancho = w - 20, visibles = (h - 40) / ALTO_GLIFO;
        int total = 0;
        renglones(a.noticias, ancho, [&](std::string_view) { ++total; });
        a.scroll_texto = desplazar(e, a.scroll_texto, total, visibles);
        int n = 0;
        renglones(a.noticias, ancho, [&](std::string_view r) {
            if (n >= a.scroll_texto && n < a.scroll_texto + visibles)
                g.texto(r, x + 10, y + 10 + ALTO_GLIFO * (n - a.scroll_texto), clave_orden(CAPA_UI_TEXTO, 10), rgba(255, 255, 254));
            ++n;
        });
        if (ui::boton_texto(g, e, "OK", x + w / 2 - 40, y + h - 26, 80, 18) || e.enter) {
            a.mostrando_noticias = false;
            enviar(a, cmd::lista_personajes(a.op));
        }
        g.gpu().nivel_ventana(0);
    }
}

}  // lin 命名空间结束
