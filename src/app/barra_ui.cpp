// 快捷栏（同原版：Alt+1..Alt+0）。底部中间十个格，在面板上。从法术窗口（Alt+S）拖法术或从背包（Alt+I）拖物品填进去；格间拖动是移动，右键或拖到外面就清空。点击或 Alt+数字使用：法术（要目标就等点击）或物
// 品（同背包里双击）。中键点一格选中它（金色框；再按一次放开），中键在世界里就把选中的用在指针下的东西上，同原版；按住则重复。法术显示还要等多久才能放下一个。按角色存在 `settings.ini`（"barra="；选中的后面
// 带 "*"）。分页（`cfg.paginas_barra`）：右边一个 "^ 数字 v" 选择器、栏上滚轮切换可见页；按键、点击与拖拽都作用于它。选中的属于某一页，中键即使那页不在眼前也能用。
#include <charconv>
#include <cstring>
#include "app/app.h"

namespace lin {

namespace {

constexpr int CELDA = 36, SEPARACION = 2, PASO = CELDA + SEPARACION;
constexpr int ANCHO_BARRA = CASILLEROS_BARRA * PASO - SEPARACION;
constexpr int MOVIMIENTO_ARRASTRE = 4;  // 超过这个像素数才算拖动
// 页码选择器：栏的右边，一格高。
constexpr int SEPARACION_SELECTOR = 8, ANCHO_SELECTOR = 18;

// 快捷栏有几页。
int paginas(const App& a) { return std::clamp(a.cfg.paginas_barra, 1, PAGINAS_BARRA_MAX); }
// 所有页加起来的总宽。
int ancho_total(const App& a) { return ANCHO_BARRA + (paginas(a) > 1 ? SEPARACION_SELECTOR + ANCHO_SELECTOR : 0); }
// 当前显示的那一组快捷键。
Atajo* visible(App& a) { return a.barra[a.pagina_barra]; }

// 从配置加载快捷栏。
void cargar_barra(App& a) {
    a.barra_de = nombre_personaje(a);
    for (auto& pagina : a.barra)
        for (Atajo& b : pagina) b = {};
    a.casillero_elegido = -1;
    a.pagina_barra = 0;
    const std::string_view valor = valor_de_personaje(a.cfg.barra, a.barra_de);
    for (int pg = 0; pg < PAGINAS_BARRA_MAX; ++pg) {
        std::string_view v = parte_de_valor(valor, pg);  // 没有 "/"（旧格式）：只取第一段
        for (int i = 0; i < CASILLEROS_BARRA && !v.empty(); ++i) {
            std::string_view t = v.substr(0, v.find(','));
            v = t.size() < v.size() ? v.substr(t.size() + 1) : std::string_view{};
            if (t.size() < 2) continue;
            if (t.back() == '*') a.casillero_elegido = pg * CASILLEROS_BARRA + i;
            const char* p = t.data() + 1;
            const char* fin = t.data() + t.size();
            Atajo& b = a.barra[pg][i];
            if (t[0] == 'h') {
                b.tipo = TipoAtajo::HECHIZO;
                std::from_chars(p, fin, b.id);
            } else if (t[0] == 'i') {
                b.tipo = TipoAtajo::ITEM;
                auto r = std::from_chars(p, fin, b.gfx);
                if (r.ptr < fin && *r.ptr == ':') std::from_chars(r.ptr + 1, fin, b.id);
            }
        }
    }
}

// 到最后有东西的一页（末尾空页不写）。
void guardar_barra(App& a) {
    int ultima = 0;
    for (int pg = 0; pg < PAGINAS_BARRA_MAX; ++pg)
        for (const Atajo& b : a.barra[pg])
            if (b.tipo != TipoAtajo::VACIO) ultima = pg;
    std::string v;
    for (int pg = 0; pg <= ultima; ++pg) {
        if (pg) v += '/';
        for (int i = 0; i < CASILLEROS_BARRA; ++i) {
            const Atajo& b = a.barra[pg][i];
            if (b.tipo == TipoAtajo::HECHIZO) v += 'h' + std::to_string(b.id);
            else if (b.tipo == TipoAtajo::ITEM) v += 'i' + std::to_string(b.gfx) + ':' + std::to_string(b.id);
            else v += '0';
            if (pg * CASILLEROS_BARRA + i == a.casillero_elegido) v += '*';
            if (i + 1 < CASILLEROS_BARRA) v += ',';
        }
    }
    poner_valor_de_personaje(a.cfg.barra, a.barra_de, v);
    guardar_config(a.cfg);
}

// 选中的，或 `nullptr`（没有，或在不显示的那一页）。
Atajo* elegido(App& a) {
    const int g = a.casillero_elegido;
    if (g < 0 || g / CASILLEROS_BARRA >= paginas(a)) return nullptr;
    return &a.barra[g / CASILLEROS_BARRA][g % CASILLEROS_BARRA];
}

// 格里物品在背包里的格子：按 id，或（已不在时）同 gfx 的另一个（该格改跟那个 id）。
Slot item_de(App& a, Atajo& b) {
    const TablaItems& t = a.mundo.inventario.items;
    Slot s = t.buscar(b.id);
    if (s != SIN_SLOT) return s;
    for (Slot i = 0; i < t.tamano(); ++i) {
        if (t.col<I_GFX>()[i] == b.gfx) {
            b.id = t.ids()[i];
            guardar_barra(a);
            return i;
        }
    }
    return SIN_SLOT;
}

// 使用一个快捷键。
void usar_atajo(App& a, Atajo& b) {
    if (b.tipo == TipoAtajo::HECHIZO) {
        pedir_hechizo(a, b.id, 0);
    } else if (b.tipo == TipoAtajo::ITEM) {
        Slot s = item_de(a, b);
        if (s != SIN_SLOT) usar_item(a, a.mundo.inventario.items.ids()[s]);
    }
}

// 中键点一格：选中它（再按放开）。
void elegir_casillero(App& a, int c) {
    const int g = a.pagina_barra * CASILLEROS_BARRA + c;
    a.casillero_elegido = a.casillero_elegido == g || visible(a)[c].tipo == TipoAtajo::VACIO ? -1 : g;
    guardar_barra(a);
}

// 中键在世界里按下：用选中的，按住时一能就重复（法术等到期；物品每 `MS_REPETIR_ITEM`）。要目标的法术打向当时指针下的东西（包括自己）；那里没东西就像 1–0 键：等着点目标，这次按下的其余部分不再做事（否则会重
// 复"选目标"）。
constexpr u64 MS_REPETIR_ITEM = 500;

// 使用选中的那个。
void usar_elegido(App& a) {
    Atajo* el = elegido(a);
    if (!el || a.medio_sin_objetivo || sobre_barra(a) || sobre_alguna_ventana(a)) return;
    const u64 ahora = a.entrada.ahora_ms;
    Atajo& b = *el;
    if (b.tipo == TipoAtajo::HECHIZO) {
        if (a.hechizo_pendiente || ahora < a.hechizo_listo_ms) return;  // 有一个在路上，或在等
        if (!a.hechizos[b.id].con_objetivo) pedir_hechizo(a, b.id, 0);
        else if (ObjId obj = objeto_bajo_puntero(a, true)) pedir_hechizo(a, b.id, obj);
        else a.medio_sin_objetivo = true, pedir_hechizo(a, b.id, 0);
    } else if (b.tipo == TipoAtajo::ITEM && ahora >= a.t_repetir_medio + MS_REPETIR_ITEM) {
        a.t_repetir_medio = ahora;
        usar_atajo(a, b);
    }
}

// 按住键时会打向自己的法术：要目标且不是攻击的（治疗、可以给别人的 buff）。
bool sobre_si_al_mantener(const App& a, const Atajo& b) {
    return b.tipo == TipoAtajo::HECHIZO && a.hechizos[b.id].con_objetivo && !a.hechizos[b.id].de_ataque;
}

// 这一帧按下 1–0（或 Alt+数字）。还按着时，系统重复不会再次给"按住就打自己"的法术要目标。
void usar_numero(App& a, int n) {
    Atajo& b = visible(a)[n - 1];
    App::TeclaMantenida& m = a.tecla_mantenida;
    if (!sobre_si_al_mantener(a, b)) {
        usar_atajo(a, b);
        return;
    }
    if (m.numero == n) return;  // 重复
    m = {n, b.id, a.entrada.ahora_ms, false};
    usar_atajo(a, b);  // 像一次点击：继续等目标
}

// 按着键过了 `cfg.ms_mantener_tecla`：取消等目标并打向自己，法术到期且 MP 够就重复。松开停止重复（已请求的照常放）。
void mantener_numero(App& a) {
    App::TeclaMantenida& m = a.tecla_mantenida;
    if (!m.numero) return;
    if (!(a.entrada.numeros_mantenidos & (1u << (m.numero - 1)))) {
        m = {};
        return;
    }
    const u64 ahora = a.entrada.ahora_ms;
    if (!m.sobre_si) {
        if (ahora < m.desde_ms + static_cast<u64>(a.cfg.ms_mantener_tecla)) return;
        m.sobre_si = true;
        if (a.hechizo_apuntando == m.hechizo) a.hechizo_apuntando = 0;
    }
    if (a.hechizo_pendiente || ahora < a.hechizo_listo_ms || a.mundo.jugador.mp < a.hechizos[m.hechizo].mp) return;
    pedir_hechizo(a, m.hechizo, a.mundo.jugador.id);
}

// 格的图标（没有就是空区域）。
const RegionAtlas& icono_atajo(App& a, const Atajo& b) {
    static const RegionAtlas vacia;
    if (b.tipo == TipoAtajo::HECHIZO && a.hechizos[b.id].icono) return a.g->icono(a.hechizos[b.id].icono);
    if (b.tipo == TipoAtajo::ITEM) return a.g->icono(b.gfx);
    return vacia;
}

}  // 匿名命名空间结束

// 这次拖动有没有真的移动。
bool arrastre_movido(const App& a) {
    return std::abs(a.entrada.mx - a.arrastre_x0) > MOVIMIENTO_ARRASTRE || std::abs(a.entrada.my - a.arrastre_y0) > MOVIMIENTO_ARRASTRE;
}

// 当前角色的名字。
std::string_view nombre_personaje(const App& a) {
    return a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size()) ? std::string_view(a.pjs[a.pj_sel].nombre)
                                                                        : std::string_view{};
}

// 指针下的格子编号。
int casillero_bajo_puntero(const App& a) {
    const EntradaFrame& e = a.entrada;
    int dx = e.mx - a.barra_x, dy = e.my - a.barra_y;
    if (dx < 0 || dy < 0 || dx >= ANCHO_BARRA || dy >= CELDA || dx % PASO >= CELDA) return -1;
    return dx / PASO;
}

// 快捷格与选择器（不含自动 buff：只有那里滚轮才翻页）。
static bool sobre_atajos(const App& a) {
    const EntradaFrame& e = a.entrada;
    return e.mx >= a.barra_x - 4 && e.mx < a.barra_x + ancho_total(a) + 4 && e.my >= a.barra_y - 4 && e.my < a.barra_y + CELDA + 4;
}

// 指针是否在快捷栏上。
bool sobre_barra(const App& a) { return sobre_atajos(a) || sobre_autobuffs(a) || sobre_boton_pocion(a); }

// 把快捷键放到某个格子。
void poner_atajo(App& a, int casillero, Atajo atajo) {
    if (casillero < 0 || casillero >= CASILLEROS_BARRA) return;
    visible(a)[casillero] = atajo;
    if (atajo.tipo == TipoAtajo::VACIO && a.casillero_elegido == a.pagina_barra * CASILLEROS_BARRA + casillero)
        a.casillero_elegido = -1;
    guardar_barra(a);
}

// 切换快捷栏页码。
void cambiar_pagina_barra(App& a, int pagina) {
    const int n = paginas(a);
    a.pagina_barra = (pagina % n + n) % n;
}

// Alt+n 给自己精灵的手势动作（`C_ExtraCommand` 66 Think、67 Aggress、68 Salute、69 Cheer），0 = 没有。标准精灵：Alt+1..4 → 68、69、67、66；特殊游戏
// ：Alt+1..3 → 67、68、69。其余什么都不做。
static int accion_emote(int n, u32 gfx) {
    // 标准人形精灵（exe 0x456b30）与按键处理者加的两段精灵范围。
    static constexpr u32 HUMANOS[] = {0, 1, 0x3d, 0x30, 0x8a, 0x25, 0xae2, 0xaec, 0x2de, 0x4a2, 0x1a02, 0x1a05, 0x1a0f, 0x19fa};
    bool humano = (gfx >= 0x1aa6 && gfx <= 0x1aeb) || (gfx >= 0x1be3 && gfx <= 0x1bfe);
    for (u32 h : HUMANOS) humano = humano || gfx == h;
    const bool solo_alt1 = gfx == 0xea6 || gfx == 0xebf || gfx == 0xf12;
    const bool especial = gfx == 0x17ce || gfx == 0x17c0 || gfx == 0x1a57 || gfx == 0x1a58 || gfx == 0x1a5a || gfx == 0x1a5b ||
                          gfx == 0x1a5d || gfx == 0x1a5e || gfx == 0x1a60 || gfx == 0x1a61;
    const bool estandar = humano;
    if (solo_alt1) return n == 1 ? 68 : 0;
    if (especial) return n <= 3 ? 66 + n : 0;
    if (!estandar) return 0;
    static constexpr int ESTANDAR[4] = {68, 69, 67, 66};
    return ESTANDAR[n - 1];
}

// 每帧更新快捷栏状态。
void procesar_barra(App& a) {
    if (a.barra_de != nombre_personaje(a)) cargar_barra(a);
    // 页数少了（选项）时，可见页变成剩下的最后一页。
    a.pagina_barra = std::min(a.pagina_barra, paginas(a) - 1);
    // 栏或选择器上滚轮：往上下一页（同 "^"）。
    if (a.entrada.rueda && paginas(a) > 1 && sobre_atajos(a)) cambiar_pagina_barra(a, a.pagina_barra + a.entrada.rueda);
    // 原版快捷栏的 1–0 / Alt+1–0 键：只有简单界面（原版界面没有那条栏）。
    if (!a.cfg.ui_simple) {
        // 原版界面：Alt+1..4 是手势（按键处理，`RE_ROUND3.md`）：按自己精灵发 `C_ExtraCommand` 66..69，自己的精灵立刻做动作（服务器只是转给别人）。
        const int n = a.entrada.alt_numero;
        const Slot yo = a.mundo.objetos.buscar(a.mundo.jugador.id);
        if (n >= 1 && n <= 4 && yo != SIN_SLOT && a.op.perfil.bytes_numero_pregunta == 0 && !a.mundo.jugador.muerto) {
            const u32 gfx = a.mundo.objetos.col<O_GFX>()[yo];
            const int accion = accion_emote(n, gfx);
            if (accion) {
                enviar(a, cmd::emote(a.op, static_cast<u8>(accion)));
                a.mundo.objetos.col<O_ACCION>()[yo] = static_cast<u8>(accion);
                a.mundo.objetos.col<O_TACCION>()[yo] = a.entrada.ahora_ms;
                fijar_ritmo(a.mundo, yo);
            }
        }
        return mantener_numero(a);
    }
    if (a.entrada.alt_numero) usar_numero(a, a.entrada.alt_numero);
    // 不带 Alt 的 1–0：聊天关着（聊天用 Enter 开）且没有别的文本框开着。
    if (a.entrada.numero && a.cfg.chat_con_enter && !a.escribiendo_chat && !escribiendo_en_ventana(a) && !a.cantidad.abierto)
        usar_numero(a, a.entrada.numero);
    mantener_numero(a);
    if (int c = casillero_bajo_puntero(a); a.entrada.clic_medio && c >= 0) elegir_casillero(a, c);
    if (a.entrada.medio_presionado) usar_elegido(a);
    else a.medio_sin_objetivo = false;
}

// 绘制快捷栏。
void dibujar_barra(App& a, int y) {
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    // 快捷格、选择器、自动 buff 与自动药水按钮（用到的那些），居中；视图比全部更窄时靠左。一行放不下（固定视图 640）时 Auto 格放在栏上方，右对齐。
    const int ancho_autos = (a.cfg.usar_autobuffs ? SEPARACION_AUTO + ANCHO_AUTO : 0) +
                            (a.cfg.usar_autopocion ? SEPARACION_AUTO + CELDA_AUTO : 0);
    const bool dos_filas = ancho_autos > 0 && ancho_total(a) + ancho_autos > a.gpu.ancho() - 4;
    a.barra_x = std::max(2, (a.gpu.ancho() - ancho_total(a) - (dos_filas ? 0 : ancho_autos)) / 2);
    a.autobuffs.x = dos_filas ? a.barra_x + ancho_total(a) - (ancho_autos - SEPARACION_AUTO)
                              : a.barra_x + ancho_total(a) + SEPARACION_AUTO;
    a.autobuffs.y = a.autopocion.y = dos_filas ? y - CELDA_AUTO - ALTO_GLIFO - 8 : y + (CELDA - CELDA_AUTO);
    a.autopocion.x = a.cfg.usar_autobuffs ? a.autobuffs.x + ANCHO_AUTO + SEPARACION_AUTO : a.autobuffs.x;
    Atajo* pagina = visible(a);
    a.barra_y = y;
    // 原版面板：不画快捷栏与 Auto 格（键盘快捷仍然有效）；把它们移出屏幕，也就不收点击。`barra_y` 保留（窗口用）。
    if (!a.cfg.ui_simple) {
        a.barra_x = a.autobuffs.x = a.autopocion.x = -10000;
        return;
    }
    const u64 kf = clave_orden(CAPA_UI, 5), ki = clave_orden(CAPA_UI, 6), kt = clave_orden(CAPA_UI_TEXTO, 5);
    const int bajo = casillero_bajo_puntero(a);
    // 正往栏里拖东西：高亮目标格。
    const bool trayendo = (a.arrastrando && e.presionado) || a.arrastrando_hechizo || a.arrastrando_atajo >= 0;
    for (int i = 0; i < CASILLEROS_BARRA; ++i) {
        const int x = a.barra_x + i * PASO;
        const Atajo& b = pagina[i];
        u32 fondo = i == bajo ? (trayendo ? rgba(90, 75, 30, 230) : rgba(60, 50, 35, 230)) : rgba(20, 18, 15, 200);
        g.gpu().rectangulo(x, y, CELDA, CELDA, kf, fondo);
        if (a.pagina_barra * CASILLEROS_BARRA + i == a.casillero_elegido) {
            const u32 oro = rgba(240, 200, 80);
            constexpr int B = 3;  // 比指针高亮更粗
            g.gpu().rectangulo(x, y, CELDA, B, kf + 1, oro);
            g.gpu().rectangulo(x, y + CELDA - B, CELDA, B, kf + 1, oro);
            g.gpu().rectangulo(x, y, B, CELDA, kf + 1, oro);
            g.gpu().rectangulo(x + CELDA - B, y, B, CELDA, kf + 1, oro);
        }
        if (i != a.arrastrando_atajo || !arrastre_movido(a)) {
            const RegionAtlas& ic = icono_atajo(a, b);
            // 不会的法术或 MP 不够，或物品已不在：压暗。
            bool disponible = true;
            if (b.tipo == TipoAtajo::HECHIZO)
                disponible = a.mundo.jugador.sabe(b.id) && a.mundo.jugador.mp >= a.hechizos[b.id].mp;
            u32 cantidad = 0;
            if (b.tipo == TipoAtajo::ITEM) {
                Slot s = a.mundo.inventario.items.buscar(b.id);
                if (s == SIN_SLOT) {
                    for (Slot k = 0; k < a.mundo.inventario.items.tamano() && s == SIN_SLOT; ++k)
                        if (a.mundo.inventario.items.col<I_GFX>()[k] == b.gfx) s = k;
                }
                disponible = s != SIN_SLOT;
                if (s != SIN_SLOT) cantidad = a.mundo.inventario.items.col<I_CANTIDAD>()[s];
            }
            const u32 color = disponible ? BLANCO : rgba(110, 110, 110);
            if (b.tipo == TipoAtajo::HECHIZO) dibujar_espera_hechizo(a, x + 2, y + 2, CELDA - 4, CELDA - 4);
            if (ic.valida()) {
                g.gpu().dibujar(ic, x + 2, y + 2, ki, color);
            } else if (b.tipo == TipoAtajo::HECHIZO) {  // 没有图标：用名字的前几个字
                std::string_view n = a.hechizos[b.id].nombre.substr(0, 5);
                g.texto(n, static_cast<float>(x + 3), static_cast<float>(y + 12), kt, color);
            }
            if (cantidad > 1) {
                char c[16];
                std::snprintf(c, sizeof c, "%u", cantidad);
                g.texto_sombra(c, static_cast<float>(x + CELDA - 2 - ancho_texto(c, std::strlen(c))),
                               static_cast<float>(y + CELDA - 1 - ALTO_GLIFO), kt + (2ull << 24), rgba(255, 255, 254));
            }
        }
        char n[4];
        std::snprintf(n, sizeof n, "%d", (i + 1) % 10);
        g.texto_sombra(n, static_cast<float>(x + 2), static_cast<float>(y + 1), kt + (2ull << 24), rgba(255, 230, 120));
    }

    // 页码选择器："^" 在上（下一页），数字，下面 "v"（上一页）。点上/下半个；拖拽松开时不响应。
    if (paginas(a) > 1) {
        const int sx = a.barra_x + ANCHO_BARRA + SEPARACION_SELECTOR;
        const bool sobre_sel = ui::sobre(e, sx, y, ANCHO_SELECTOR, CELDA);
        g.gpu().rectangulo(sx, y, ANCHO_SELECTOR, CELDA, kf, sobre_sel ? rgba(60, 50, 35, 230) : rgba(20, 18, 15, 200));
        const u32 claro = rgba(230, 220, 190);
        auto centrado = [&](std::string_view t, int ty, u32 color) {
            g.texto(t, static_cast<float>(sx + (ANCHO_SELECTOR - ancho_texto(t.data(), t.size())) / 2), static_cast<float>(ty), kt, color);
        };
        char n[12];  // 任何 int 都放得下（gcc 用更窄的类型会报警）
        std::snprintf(n, sizeof n, "%d", a.pagina_barra + 1);
        // 箭头：同一个 4 行三角（7, 5, 3, 1 px），上面的翻转（字体里没有箭头，"^" 与 "v" 又不像）。
        for (int f = 0; f < 4; ++f) {
            const int w = 7 - 2 * f, fx = sx + (ANCHO_SELECTOR - w) / 2;
            g.gpu().rectangulo(fx, y + 6 - f, w, 1, kf + 1, claro);  // 向上：尖角朝上
            g.gpu().rectangulo(fx, y + CELDA - 7 + f, w, 1, kf + 1, claro);  // 向下：尖角朝下
        }
        centrado(n, y + (CELDA - ALTO_GLIFO) / 2, rgba(255, 230, 120));
        // 数字旁的金点：选中的在别的页（中键照样用）。
        if (elegido(a) && a.casillero_elegido / CASILLEROS_BARRA != a.pagina_barra)
            g.gpu().rectangulo(sx + ANCHO_SELECTOR - 4, y + CELDA / 2 - 1, 3, 3, kf + 1, rgba(240, 200, 80));
        if (e.clic && sobre_sel && a.arrastrando_atajo < 0 && !a.arrastrando_hechizo && !a.arrastrando)
            cambiar_pagina_barra(a, a.pagina_barra + (e.my < y + CELDA / 2 ? 1 : -1));
    }

    // 指针下的名字。
    if (bajo >= 0 && !trayendo && pagina[bajo].tipo != TipoAtajo::VACIO) {
        Atajo& b = pagina[bajo];
        char buf[256];
        size_t m = 0;
        if (b.tipo == TipoAtajo::HECHIZO) {
            std::string_view nh = a.hechizos[b.id].nombre;
            m = std::min(nh.size(), sizeof buf);
            std::memcpy(buf, nh.data(), m);
        } else if (Slot s = item_de(a, b); s != SIN_SLOT) {
            m = expandir_desc(a.desc, nombre_item(a.mundo.inventario, s), buf, sizeof buf);
        }
        int w = ancho_texto(buf, m);
        // 用 max/min 而不是 clamp：名字比视图宽时边界会反过来。
        int tx = std::max(4, std::min(e.mx - w / 2, a.gpu.ancho() - w - 4)), ty = y - ALTO_GLIFO - 6;
        g.gpu().rectangulo(tx - 4, ty - 3, w + 8, ALTO_GLIFO + 6, clave_orden(CAPA_UI, 30), rgba(0, 0, 0, 220));
        g.texto({buf, m}, static_cast<float>(tx), static_cast<float>(ty), clave_orden(CAPA_UI_TEXTO, 30), rgba(255, 255, 254));
    }

    // 从一格拖：移到另一格，或拖到外面清空。不拖就是点击使用。
    if (e.pulsado && bajo >= 0 && pagina[bajo].tipo != TipoAtajo::VACIO) {
        a.arrastrando_atajo = bajo;
        a.arrastre_x0 = e.mx;
        a.arrastre_y0 = e.my;
    }
    if (a.arrastrando_atajo >= 0 && e.presionado && arrastre_movido(a)) {
        const RegionAtlas& ic = icono_atajo(a, pagina[a.arrastrando_atajo]);
        g.gpu().dibujar(ic, e.mx - 16, e.my - 16, clave_orden(CAPA_ARRASTRE, 0));
    }
    if (e.clic && a.arrastrando_atajo >= 0) {
        int desde = a.arrastrando_atajo;
        a.arrastrando_atajo = -1;
        if (!arrastre_movido(a)) {
            if (bajo == desde) usar_atajo(a, pagina[desde]);
        } else if (bajo >= 0) {
            std::swap(pagina[desde], pagina[bajo]);
            const int base = a.pagina_barra * CASILLEROS_BARRA;
            if (a.casillero_elegido == base + desde) a.casillero_elegido = base + bajo;
            else if (a.casillero_elegido == base + bajo) a.casillero_elegido = base + desde;
            guardar_barra(a);
        } else if (int ab = autobuff_bajo_puntero(a); ab >= 0) {  // 把法术或药水复制到某个自动增益格
            if (pagina[desde].tipo == TipoAtajo::HECHIZO) poner_autobuff(a, ab, pagina[desde].id);
            else if (pagina[desde].tipo == TipoAtajo::ITEM) poner_autobuff_item(a, ab, pagina[desde].id);
        } else if (!sobre_barra(a)) {
            poner_atajo(a, desde, {});
        }
    }
    if (e.clic_derecho && bajo >= 0) poner_atajo(a, bajo, {});
}

}  // lin 命名空间结束
