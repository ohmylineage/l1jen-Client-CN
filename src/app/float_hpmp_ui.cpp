// 原版客户端 HP/MP 浮窗（只在原版界面）：0x4b56c0 建（vtable 0x4f53cc），0x4b5c60 画（S3EP1U.bin），Ctrl+R（0x456d26）与选项动作 `showfloathpmp`（字
// 节 [0x6ddf90]，默认 1）切换。 - 框图 1330 + 3 * 样式（样式 0..2，[0x8169b0]）在屏幕上方居中（x = 320 − w / 2，y = 0）； - HP 条 1331 + 3 * 样式与
//  MP 条 1332 + 3 * 样式在 (20, 0)，按 hp / hpmax 与 mp / mpmax 裁宽；中毒时 HP 条是图 1345 + 2 * 样式，冻结时 1346 + 2 * 样式（0x4b5d2e）； -
//  "%d/%d" 居中在条上 y 6（HP）与 23（MP）：描边色 0x5949 / 0x3214（RGB555）周围一像素，中间白 0x7fff（调 0x431390）； - 样式按钮 1339（hover 1341）在(
// 0,7) 轮换样式（0x4b5250）；关闭 1342（hover 1344）在 (w − 16, 12) 关掉选项（0x4b56b0）；窗口其余是拖拽区，限制 y <= 430（0x4b51d0）。
#include <cstdio>
#include <cstring>
#include "app/app.h"

namespace lin {

namespace {

constexpr u32 IMG_FRAME = 1330, IMG_STYLE_BTN = 1339, IMG_STYLE_BTN_HOVER = 1341, IMG_CLOSE = 1342, IMG_CLOSE_HOVER = 1344;
// 外框高 34：上面 HP 格 18（血条图 1331，130x18），下面 MP 格 16（1332，130x16）。
// 两条都在各自的格子里绘制：HP 在 0，MP 在 18（图本身带高度，所以 MP 不能放在 0）。
constexpr int BAR_X = 20, HP_BAR_Y = 0, MP_BAR_Y = 18, HP_TEXT_Y = 6, MP_TEXT_Y = 23, MAX_Y = 0x1ae;

const u64 KEY_FRAME = clave_orden(CAPA_UI, 11), KEY_BAR = clave_orden(CAPA_UI, 12), KEY_CTRL = clave_orden(CAPA_UI, 16),
          KEY_TEXT = clave_orden(CAPA_UI_TEXTO, 16);

}  // 匿名命名空间结束

// 浮动血蓝条是否显示。
bool hpmp_flotante_abierta(const App& a) {
    return !a.cfg.ui_simple && (a.cfg.opciones_orig >> OPC_FLOATHPMP & 1) && a.pantalla == Pantalla::JUEGO &&
           a.mundo.jugador.hp_max > 0;
}

// 浮动血蓝条的位置。
Rect rect_hpmp_flotante(const App& a) {
    const int w = a.g ? a.g->img(IMG_FRAME + 3 * a.hpmp_estilo).w : 0, h = a.g ? a.g->img(IMG_FRAME + 3 * a.hpmp_estilo).h : 0;
    return {(a.gpu.ancho() - w) / 2, 0, w, h};
}

// 绘制浮动血蓝条。
void dibujar_hpmp_flotante(App& a) {
    if (!hpmp_flotante_abierta(a)) return;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const EstadoJugador& j = a.mundo.jugador;
    Rect r = rect_ventana(a, IdVentana::HPMP);
    PosVentana& p = a.pos_ventanas[static_cast<int>(IdVentana::HPMP)];
    // 拖动区：样式按钮右边的全部（窗口 (22,1) 处那个 0x88 字节的控件）。
    const bool sobre_cierre = ui::sobre(e, r.x + r.w - 16, r.y + 12, 12, 12), sobre_estilo = ui::sobre(e, r.x, r.y + 7, 22, 22);
    if (e.pulsado && a.ventana_arrastrada < 0 && ui::sobre(e, r.x + 22, r.y + 1, r.w - 22, 33) && !sobre_cierre) {
        a.ventana_arrastrada = static_cast<int>(IdVentana::HPMP);
        a.arrastre_dx = e.mx - r.x;
        a.arrastre_dy = e.my - r.y;
        a.clic_consumido = true;
    }
    if (a.ventana_arrastrada == static_cast<int>(IdVentana::HPMP)) {
        if (e.presionado) {
            p.x = e.mx - a.arrastre_dx;
            p.y = std::clamp(e.my - a.arrastre_dy, 0, MAX_Y);
            p.movida = true;
            r.x = p.x, r.y = p.y;
        } else {
            a.ventana_arrastrada = -1;
            guardar_posiciones_ventanas(a);
        }
    }
    g.gpu().dibujar(g.img(IMG_FRAME + 3 * a.hpmp_estilo), r.x, r.y, KEY_FRAME);
    const Slot yo = a.mundo.objetos.buscar(j.id);
    const u8 flags = yo != SIN_SLOT ? a.mundo.objetos.col<O_FLAGS>()[yo] : 0;
    const u32 hp_img = flags & FLAG_CONGELADO ? IMG_FRAME + 16 + 2 * a.hpmp_estilo
                       : flags & FLAG_VENENO  ? IMG_FRAME + 15 + 2 * a.hpmp_estilo
                                              : IMG_FRAME + 1 + 3 * a.hpmp_estilo;
    auto bar = [&](u32 img, i32 v, i32 max, int by, int ty, u32 outline) {
        RegionAtlas reg = g.img(img);
        if (!reg.valida()) return;
        const int full = reg.w;
        if (v > 0) {
            // 0x4b5dd6：value * width / max
            reg.w = static_cast<u16>(std::clamp<i64>(static_cast<i64>(v) * full / max, 0, full));
            if (reg.w > 0) g.gpu().dibujar(reg, r.x + BAR_X, r.y + by, KEY_BAR);
        }
        char t[24];
        std::snprintf(t, sizeof t, "%d/%d", v, max);
        const int w = ancho_texto(t, std::strlen(t));
        const float cx = static_cast<float>(r.x + BAR_X + full / 2 - w / 2), y = static_cast<float>(r.y + ty);
        for (int d = -1; d <= 1; d += 2) {
            g.texto(t, cx + d, y, KEY_TEXT, outline);
            g.texto(t, cx, y + d, KEY_TEXT, outline);
        }
        g.texto(t, cx, y, KEY_TEXT + 1, rgb555(0x7fff));
    };
    if (j.hp_max > 0) bar(hp_img, j.hp, j.hp_max, HP_BAR_Y, HP_TEXT_Y, rgb555(0x5949));
    if (j.mp_max > 0) bar(IMG_FRAME + 2 + 3 * a.hpmp_estilo, j.mp, j.mp_max, MP_BAR_Y, MP_TEXT_Y, rgb555(0x3214));
    g.gpu().dibujar(g.img(sobre_estilo ? IMG_STYLE_BTN_HOVER : IMG_STYLE_BTN), r.x, r.y + 7, KEY_CTRL);
    g.gpu().dibujar(g.img(sobre_cierre ? IMG_CLOSE_HOVER : IMG_CLOSE), r.x + r.w - 16, r.y + 12, KEY_CTRL);
    if (e.clic && sobre_estilo) {
        a.hpmp_estilo = static_cast<u8>((a.hpmp_estilo + 1) % 3);  // 0x4b5250
        a.clic_consumido = true;
    } else if (e.clic && sobre_cierre) {
        a.cfg.opciones_orig &= ~(1 << OPC_FLOATHPMP);  // 0x4b56b0
        guardar_config(a.cfg);
        a.clic_consumido = true;
    }
}

}  // lin 命名空间结束
