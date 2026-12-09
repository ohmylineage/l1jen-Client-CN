// 原版音量窗口（选项页的 `volume` 动作）：0x4a9cd0 建的客户端类，0x4aa3b0 画（S3EP1U.bin）。 - 框图 1197 在 (0,0)，半透明背景 1198 在 (8,11)，关闭按钮 969 在
//  (182,19)； - 四个标签（文本 792、793、794、1016）在 x 25，y 60 / 95 / 135 / 175；标题那个有自己的颜色； - 三个水平滑条，范围 0..100、步 1（滚动条类 0x47cd
// 80）：条 1269（141 px，带 MIN / MAX 标记）在 x 30，箭头 1270 在 x 24 与 172，钮 1272 沿条滑；行在 y 106 / 146 / 190，回调 0x4a9bf0（音乐）、0x4a
// 9af0（效果）、0x4a9b70（第三个值，[0x6e42b8]；本分支没有音频通道给它，只记住）； - OK 按钮 1274 在 (82,265) 关掉它（0x4a9c80）。
#include <algorithm>
#include "app/app.h"

namespace lin {

namespace {

constexpr u32 IMG_FRAME = 1197, IMG_BACK = 1198, IMG_CLOSE = 969, IMG_BAR = 1269, IMG_ARROW = 1270, IMG_THUMB = 1272,
              IMG_OK = 1274;
constexpr int VOL_W = 204, VOL_H = 292;
constexpr int SLIDER_Y[3] = {106, 146, 190}, THUMB_X0 = 30, ARROW_L = 24, ARROW_R = 172;
constexpr int LABEL_Y[4] = {60, 95, 135, 175}, LABEL_X = 25;
constexpr int LABEL_STR[4] = {792, 793, 794, 1016};

const u64 KEY_BACK = clave_orden(CAPA_UI, 10), KEY_FRAME = clave_orden(CAPA_UI, 11), KEY_CTRL = clave_orden(CAPA_UI, 16),
          KEY_TEXT = clave_orden(CAPA_UI_TEXTO, 16);

// 第 i 个音量值（可写）。
int& valor(App& a, int i) { return i == 0 ? a.cfg.volumen_musica : i == 1 ? a.cfg.volumen_efectos : a.volumen_tercero; }

}  // 匿名命名空间结束

// 音量窗口的位置。
Rect rect_volumen(const App& a) { return {(a.gpu.ancho() - VOL_W) / 2, a.gpu.alto() / 4, VOL_W, VOL_H}; }

// 绘制音量窗口。
void dibujar_volumen(App& a) {
    if (!a.ventana_volumen) return;
    arrastrar_ventana(a, IdVentana::VOLUMEN);
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const Rect r = rect_ventana(a, IdVentana::VOLUMEN);
    g.gpu().dibujar(g.img(IMG_BACK), r.x + 8, r.y + 11, KEY_BACK, rgba(255, 255, 255, opacidad_ventanas(a)));
    g.gpu().dibujar(g.img(IMG_FRAME), r.x, r.y, KEY_FRAME);
    const bool sobre_cierre = ui::sobre(e, r.x + 182, r.y + 19, 14, 14);
    g.gpu().dibujar(g.img(IMG_CLOSE), r.x + 182, r.y + 19, KEY_CTRL, sobre_cierre ? rgba(255, 255, 255) : rgba(200, 200, 200));
    if (sobre_cierre && e.clic) a.ventana_volumen = false;
    for (int i = 0; i < 4; ++i) {
        const std::string_view t = a.mensajes.linea(LABEL_STR[i]);
        g.texto_sombra(t, static_cast<float>(r.x + LABEL_X), static_cast<float>(r.y + LABEL_Y[i]), KEY_TEXT,
                       i == 0 ? rgba(255, 230, 120) : rgba(255, 255, 254));
    }
    const int bar_w = g.img(IMG_BAR).w, thumb_w = g.img(IMG_THUMB).w, track_w = std::max(1, bar_w - thumb_w);
    for (int i = 0; i < 3; ++i) {
        int& v = valor(a, i);
        const int y = r.y + SLIDER_Y[i];
        g.gpu().dibujar(g.img(IMG_BAR), r.x + THUMB_X0, y, KEY_CTRL - 1);
        const bool izq = ui::sobre(e, r.x + ARROW_L, y, 6, 14), der = ui::sobre(e, r.x + ARROW_R, y, 6, 14);
        g.gpu().dibujar(g.img(IMG_ARROW), r.x + ARROW_L, y + 2, KEY_CTRL, izq ? rgba(255, 255, 255) : rgba(200, 200, 200));
        g.gpu().dibujar(g.img(IMG_ARROW), r.x + ARROW_R, y + 2, KEY_CTRL, der ? rgba(255, 255, 255) : rgba(200, 200, 200));
        const int tx = r.x + THUMB_X0 + v * track_w / 100;
        g.gpu().dibujar(g.img(IMG_THUMB), tx, y + 2, KEY_CTRL);
        const bool sobre_pista = ui::sobre(e, r.x + THUMB_X0, y, bar_w, 14);
        int nuevo = v;
        if (e.pulsado && izq) nuevo = v - 1;  // 箭头按钮：步长 1（0x47d460 / 0x47d470）
        else if (e.pulsado && der) nuevo = v + 1;
        else if (e.pulsado && sobre_pista) a.volumen_arrastre = i;
        if (a.volumen_arrastre == i) {
            if (e.presionado || e.pulsado) nuevo = (e.mx - (r.x + THUMB_X0) - thumb_w / 2) * 100 / std::max(1, track_w);
            else a.volumen_arrastre = -1;
        }
        nuevo = std::clamp(nuevo, 0, 100);
        if (nuevo != v) {
            v = nuevo;
            aplicar_volumenes(a);
            a.clic_consumido = true;
        }
        if (a.volumen_arrastre == i) a.clic_consumido = true;
    }
    const RegionAtlas ok = g.img(IMG_OK);
    const bool sobre_ok = ui::sobre(e, r.x + 82, r.y + 265, ok.w, ok.h);
    g.gpu().dibujar(ok, r.x + 82, r.y + 265, KEY_CTRL, sobre_ok ? rgba(255, 255, 255) : rgba(200, 200, 200));
    if (sobre_ok && e.clic) {
        a.ventana_volumen = false;
        guardar_config(a.cfg);
    }
    if (!a.ventana_volumen) a.volumen_arrastre = -1;
}

}  // lin 命名空间结束
