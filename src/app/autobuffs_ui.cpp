// 自动 buff（`PLAN_JUGABILIDAD.md` 第 4 点）：快捷栏右边六个格，放自己的 buff，结束了自己再放，上面一个 "Auto" 开关（默认关）。从魔法窗口或快捷栏拖法术填进去；格间拖动是排序，右键清空。
// 这是客户端的宏：发的是玩家手放时同样的 `C_UseSkill`，同样的法术间隔，不打断角色正在做的事（等它停）。村庄里不暂停。与自动药水共用一个轮次（`TurnoAuto`）：几个同时到期就一个个来，间隔 `ESPACIO_
// AUTO_MS`。按角色存在 `settings.ini`："autobuffs=Nome:1|43,42,0,0,0,0"（开着与法术）。蓝药（法力）、智慧药、haste 药（普通与大）与 brave 药，以及精灵 waff
// le，从背包或快捷栏拖进来（`POCIONES_AUTO`，id 从 `POCION_AUTO` 起）：用双击的 `C_UseItem` 喝，喝不打断什么，所以走着打着也喝。
#include <charconv>
#include <cstring>
#include "app/app.h"

namespace lin {

namespace {

constexpr int CELDA = CELDA_AUTO, PASO = CELDA + 2;
const u32 VERDE = rgba(90, 170, 90);
constexpr u64 GRACIA_AL_ENTRAR_MS = 5000;

// 放（或 0 清空）一格。在那里请求或放的是别的法术：忘掉。
void poner(App& a, int i, u32 id) {
    AutoBuffs& ab = a.autobuffs;
    if (ab.pidiendo == i) ab.pidiendo = -1;
    if (ab.ultimo == i) ab.ultimo = -1;
    CasilleroAuto& c = ab.c[i];
    c = {};
    if (!id) return;
    c.hechizo = id;
    if (const PocionAuto* p = pocion_auto(id)) {
        c.duracion_ms = p->duracion_s * 1000ull;
        return;
    }
    c.mp = a.hechizos[id].mp;
    c.duracion_ms = a.hechizos[id].duracion_s * 1000ull;
}

// 读自动增益设置。
void cargar(App& a) {
    AutoBuffs& ab = a.autobuffs;
    ab.de = nombre_personaje(a);
    ab.encendido = false;
    ab.arrastrando = ab.pidiendo = ab.ultimo = -1;
    ab.apretado_interruptor = false;
    // 进入时，服务器还开着的 buff 图标会更晚到：不等就会全重放。
    ab.desde_ms = a.entrada.ahora_ms + GRACIA_AL_ENTRAR_MS;
    for (int i = 0; i < CASILLEROS_AUTO; ++i) poner(a, i, 0);
    std::string_view v = valor_de_personaje(a.cfg.autobuffs, ab.de);
    const size_t barra = v.find('|');
    if (barra == std::string_view::npos) return;
    ab.encendido = v.substr(0, barra) == "1";
    v = v.substr(barra + 1);
    for (int i = 0; i < CASILLEROS_AUTO && !v.empty(); ++i) {
        std::string_view t = v.substr(0, v.find(','));
        v = t.size() < v.size() ? v.substr(t.size() + 1) : std::string_view{};
        u32 id = 0;
        std::from_chars(t.data(), t.data() + t.size(), id);
        if (id && (pocion_auto(id) || acepta_autobuff(a.hechizos[id]))) poner(a, i, id);
    }
}

// 保存自动增益设置。
void guardar(App& a) {
    std::string v = a.autobuffs.encendido ? "1|" : "0|";
    for (int i = 0; i < CASILLEROS_AUTO; ++i) {
        v += std::to_string(a.autobuffs.c[i].hechizo);
        if (i + 1 < CASILLEROS_AUTO) v += ',';
    }
    poner_valor_de_personaje(a.cfg.autobuffs, a.autobuffs.de, v);
    guardar_config(a.cfg);
}

// 法术会打断的或不让放的情况：走路、攻击、另一个法术在路上或在等、交换、幽灵模式。
bool ocupado(const App& a, u64 ahora) {
    const EntradaFrame& e = a.entrada;
    const TablaObjetos& o = a.mundo.objetos;
    const Slot s = o.buscar(a.mundo.jugador.id);
    return s == SIN_SLOT || e.presionado || e.medio_presionado || e.arriba || e.abajo || e.izquierda || e.derecha ||
           a.objetivo || a.ataque_sostenido || a.hechizo_pendiente || a.hechizo_apuntando || ahora < a.hechizo_listo_ms ||
           ahora < a.fin_ataque || moviendose(a.mundo, s, ahora) || a.intercambio.abierto ||
           (o.col<O_FLAGS>()[s] & FLAG_FANTASMA);
}

// 格里东西的图标：药水的背包图标或法术的（没有就是 0）。
u16 icono_casillero(const App& a, u32 id) {
    const PocionAuto* p = pocion_auto(id);
    return p ? p->gfx : static_cast<u16>(a.hechizos[id].icono);
}

// 开关行的纵坐标。
int y_interruptor(const App& a) { return a.autobuffs.y - ALTO_GLIFO - 5; }

}  // 匿名命名空间结束

// 指针下的自动增益格。
int autobuff_bajo_puntero(const App& a) {
    if (!a.cfg.usar_autobuffs) return -1;
    const EntradaFrame& e = a.entrada;
    const int dx = e.mx - a.autobuffs.x, dy = e.my - a.autobuffs.y;
    if (dx < 0 || dy < 0 || dx >= ANCHO_AUTO || dy >= CELDA || dx % PASO >= CELDA) return -1;
    return dx / PASO;
}

// 指针是否在自动增益窗口上。
bool sobre_autobuffs(const App& a) {
    if (!a.cfg.usar_autobuffs) return false;
    const EntradaFrame& e = a.entrada;
    const int x = a.autobuffs.x, y = y_interruptor(a);
    return e.mx >= x - 4 && e.mx < x + ANCHO_AUTO + 4 && e.my >= y && e.my < a.autobuffs.y + CELDA + 4;
}

// 在某个格子设置法术。
void poner_autobuff(App& a, int casillero, u32 id) {
    if (casillero < 0 || casillero >= CASILLEROS_AUTO) return;
    if (!pocion_auto(id) && !acepta_autobuff(a.hechizos[id])) {
        a.chat.agregar("Auto-buff: only buffs you can cast on yourself.", rgba(255, 200, 120), CHAT_SISTEMA);
        return;
    }
    for (int i = 0; i < CASILLEROS_AUTO; ++i)  // 一个法术只占一格：直接移动
        if (i != casillero && a.autobuffs.c[i].hechizo == id) poner(a, i, 0);
    poner(a, casillero, id);
    guardar(a);
}

// 在某个格子设置要用的物品。
void poner_autobuff_item(App& a, int casillero, ObjId item) {
    const Slot s = a.mundo.inventario.items.buscar(item);
    const u32 id = s != SIN_SLOT ? pocion_auto_de_item(a.mundo.inventario, s) : 0;
    if (id) poner_autobuff(a, casillero, id);
    else a.chat.agregar("Auto-buff: of the items, only blue, wisdom, haste and brave potions and elven wafers.", rgba(255, 200, 120), CHAT_SISTEMA);
}

// 每帧检查并补上增益。
void procesar_autobuffs(App& a) {
    if (!a.cfg.usar_autobuffs) return;
    AutoBuffs& ab = a.autobuffs;
    if (ab.de != nombre_personaje(a)) cargar(a);
    const u64 ahora = a.entrada.ahora_ms;
    // 请求的：放了（`paso_hechizo_pendiente` 置 `hechizo_lanzado_ms`）或取消了（一次点击）。
    if (ab.pidiendo >= 0) {
        CasilleroAuto& c = ab.c[ab.pidiendo];
        if (a.hechizo_lanzado_ms >= ab.pedido_ms) {
            c.lanzado_ms = a.hechizo_lanzado_ms;
            ab.turno.usado(a.hechizo_lanzado_ms);  // 比要求的时间晚出来：从那一刻起重新计时
            ab.ultimo = ab.pidiendo;
            ab.pidiendo = -1;
        } else if (a.hechizo_pendiente != c.hechizo) {
            ab.pidiendo = -1;
        }
    }
    // 上一个自动 buff 之后又放了别的法术：晚到的"失败"不再是这个的。
    if (ab.ultimo >= 0 && a.hechizo_lanzado_ms > ab.c[ab.ultimo].lanzado_ms) ab.ultimo = -1;
    for (CasilleroAuto& c : ab.c)
        if (c.hechizo && !c.efecto_visto && resta_efecto_de_hechizo(a.mundo.jugador, c.hechizo, ahora)) c.efecto_visto = true;
    if (!ab.encendido || ab.pidiendo >= 0 || ahora < ab.desde_ms || !ab.turno.libre(ahora)) return;
    // 忙时不放法术，但药水照喝：只在药水里选。
    CasilleroAuto libres[CASILLEROS_AUTO];
    const bool sin_hechizos = ocupado(a, ahora);
    for (int k = 0; k < CASILLEROS_AUTO; ++k)
        if (!sin_hechizos || pocion_auto(ab.c[k].hechizo)) libres[k] = ab.c[k];
    const int i = elegir_autobuff(a.mundo.jugador, libres, CASILLEROS_AUTO, ahora);
    if (i < 0) return;
    const u32 id = ab.c[i].hechizo;
    if (const PocionAuto* p = pocion_auto(id)) {
        // 快、没有时限效果（装上的 haste 物品：`S_SkillHaste` 带 -1）：不用。
        if (p->clase == EA_HASTE && a.mundo.jugador.haste == 1 && !resta_efecto_de_hechizo(a.mundo.jugador, id, ahora)) {
            ab.c[i].reintentar_ms = ahora + 1000;
        } else if (const ObjId item = buscar_pocion_auto(a.mundo.inventario, id)) {
            usar_item(a, item);
            ab.c[i].lanzado_ms = ahora;
            ab.turno.usado(ahora);
        } else {
            ab.c[i].reintentar_ms = ahora + ESPERA_FALLO_MS;  // 已经没了：不用每帧再找
        }
        return;
    }
    pedir_hechizo(a, id, a.hechizos[id].con_objetivo ? a.mundo.jugador.id : 0);
    if (a.hechizo_pendiente == id) {
        ab.pidiendo = i;
        ab.pedido_ms = ahora;
        ab.turno.usado(ahora);
    } else {
        ab.c[i].reintentar_ms = ahora + ESPERA_FALLO_MS;  // 不知道：不用每帧再试
    }
}

// 放后不久"MP 不够"（278）或"法术失败"（280）：那格等 `ESPERA_FALLO_MS`，且不再算已放（效果没有）。
void eventos_autobuffs(App& a, const Evento& e) {
    AutoBuffs& ab = a.autobuffs;
    if (e.tipo != Ev::MENSAJE_SERVIDOR || (e.v[MS_ID] != 278 && e.v[MS_ID] != 280) || ab.ultimo < 0) return;
    CasilleroAuto& c = ab.c[ab.ultimo];
    const u64 ahora = a.entrada.ahora_ms;
    if (ahora - c.lanzado_ms < ESPERA_RESPUESTA_MS) {
        c.lanzado_ms = 0;
        c.reintentar_ms = ahora + ESPERA_FALLO_MS;
    }
    ab.ultimo = -1;
}

// 绘制自动增益窗口。
void dibujar_autobuffs(App& a) {
    if (!a.cfg.usar_autobuffs || !a.cfg.ui_simple) return;
    AutoBuffs& ab = a.autobuffs;
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    const u64 ahora = e.ahora_ms;
    const int x0 = ab.x, y = ab.y;
    const u64 kf = clave_orden(CAPA_UI, 5), ki = clave_orden(CAPA_UI, 6), kt = clave_orden(CAPA_UI_TEXTO, 5);
    const bool arrastrando_algo = a.arrastrando || a.arrastrando_hechizo || a.arrastrando_atajo >= 0 || ab.arrastrando >= 0;

    // 第一格上面的开关：绿色为开。
    const int ty = y_interruptor(a), th = ALTO_GLIFO + 3;
    const bool sobre_int = ui::sobre(e, x0, ty, CELDA, th);
    g.gpu().rectangulo(x0, ty, CELDA, th, kf, ab.encendido ? rgba(40, 110, 40, 230) : rgba(20, 18, 15, sobre_int ? 230 : 200));
    g.texto("Auto", static_cast<float>(x0 + (CELDA - ancho_texto("Auto", 4)) / 2), static_cast<float>(ty + 1), kt,
            ab.encendido ? rgba(220, 255, 220) : rgba(160, 150, 130));
    // 只有按钮按在它上面才行：往那里松开拖来的东西不改它。
    if (e.pulsado) ab.apretado_interruptor = sobre_int && !arrastrando_algo;
    if (e.clic && sobre_int && ab.apretado_interruptor) {
        ab.encendido = !ab.encendido;
        guardar(a);
    }
    if (e.clic) ab.apretado_interruptor = false;

    const int bajo = autobuff_bajo_puntero(a);
    const bool trayendo = ((a.arrastrando && e.presionado) || a.arrastrando_hechizo || a.arrastrando_atajo >= 0 || ab.arrastrando >= 0) && bajo >= 0;
    for (int i = 0; i < CASILLEROS_AUTO; ++i) {
        const int x = x0 + i * PASO;
        const CasilleroAuto& c = ab.c[i];
        g.gpu().rectangulo(x, y, CELDA, CELDA, kf, i == bajo ? (trayendo ? rgba(60, 90, 40, 230) : rgba(45, 55, 35, 230)) : rgba(20, 18, 15, 200));
        g.gpu().rectangulo(x, y, CELDA, 1, kf + 1, VERDE);
        g.gpu().rectangulo(x, y + CELDA - 1, CELDA, 1, kf + 1, VERDE);
        g.gpu().rectangulo(x, y, 1, CELDA, kf + 1, VERDE);
        g.gpu().rectangulo(x + CELDA - 1, y, 1, CELDA, kf + 1, VERDE);
        if (!c.hechizo || (i == ab.arrastrando && e.presionado && arrastre_movido(a))) continue;
        const Hechizo& h = a.hechizos[c.hechizo];
        const bool disponible = pocion_auto(c.hechizo) ? buscar_pocion_auto(a.mundo.inventario, c.hechizo) != 0
                                                       : a.mundo.jugador.sabe(c.hechizo) && a.mundo.jugador.mp >= c.mp;
        const u32 color = disponible ? BLANCO : rgba(110, 110, 110);
        if (const u16 icono = icono_casillero(a, c.hechizo)) g.gpu().dibujar(g.icono(icono), x + 1, y + 1, ki, color);
        else g.texto(h.nombre.substr(0, 4), static_cast<float>(x + 2), static_cast<float>(y + 11), kt, color);
        // 效果还剩多少，在格内下方（"29m"、"45s"）。
        if (const u64 resta = (resta_efecto_de_hechizo(a.mundo.jugador, c.hechizo, ahora) + 999) / 1000; resta > 1) {
            char d[24];  // u64 的 20 位数、单位和一个 0
            if (resta >= 60) std::snprintf(d, sizeof d, "%llum", static_cast<unsigned long long>((resta + 59) / 60));
            else std::snprintf(d, sizeof d, "%llus", static_cast<unsigned long long>(resta));
            g.texto_sombra(d, static_cast<float>(x + CELDA - 2 - ancho_texto(d, std::strlen(d))),
                           static_cast<float>(y + CELDA - 1 - ALTO_GLIFO), kt + (2ull << 24), rgba(220, 255, 220));
        }
    }

    // 指针下的名字。
    if (bajo >= 0 && !trayendo && ab.c[bajo].hechizo) {
        const PocionAuto* p = pocion_auto(ab.c[bajo].hechizo);
        const std::string_view n = p ? p->nombre : std::string_view(a.hechizos[ab.c[bajo].hechizo].nombre);
        const int w = ancho_texto(n.data(), n.size());
        const int tx = std::max(4, std::min(e.mx - w / 2, a.gpu.ancho() - w - 4)), tyy = ty - ALTO_GLIFO - 6;
        g.gpu().rectangulo(tx - 4, tyy - 3, w + 8, ALTO_GLIFO + 6, clave_orden(CAPA_UI, 30), rgba(0, 0, 0, 220));
        g.texto(n, static_cast<float>(tx), static_cast<float>(tyy), clave_orden(CAPA_UI_TEXTO, 30), rgba(255, 255, 254));
    }

    // 格间拖动（排序）或拖出去（清空）；右键清空。
    if (e.pulsado && bajo >= 0 && ab.c[bajo].hechizo && !arrastrando_algo) {
        ab.arrastrando = bajo;
        a.arrastre_x0 = e.mx;
        a.arrastre_y0 = e.my;
    }
    if (ab.arrastrando >= 0 && e.presionado && arrastre_movido(a)) {
        if (const u16 icono = icono_casillero(a, ab.c[ab.arrastrando].hechizo))
            g.gpu().dibujar(g.icono(icono), e.mx - 16, e.my - 16, clave_orden(CAPA_ARRASTRE, 0));
    }
    if (e.clic && ab.arrastrando >= 0) {
        const int desde = ab.arrastrando;
        ab.arrastrando = -1;
        if (arrastre_movido(a) && bajo >= 0 && bajo != desde) {
            std::swap(ab.c[desde], ab.c[bajo]);
            if (ab.ultimo == desde) ab.ultimo = bajo;
            else if (ab.ultimo == bajo) ab.ultimo = desde;
            ab.pidiendo = -1;
            guardar(a);
        } else if (arrastre_movido(a) && !sobre_autobuffs(a)) {
            poner(a, desde, 0);
            guardar(a);
        }
    }
    if (e.clic_derecho && bajo >= 0 && ab.c[bajo].hechizo) {
        poner(a, bajo, 0);
        guardar(a);
    }
}

}  // lin 命名空间结束
