// 界面的 TTF 字体（Departure Mono，Latin-1），用 `stb_truetype` 栅格化。界面文本是 UTF-8，用它画；服务器文本（CP949）仍用游戏的位图字体（`recursos/fuente.h`
// ）。字形是 `ALTO_GLIFO` 像素高的格，基线在同一行，所以共用的绘制（`Graficos::texto`）不变。
#pragma once
#include "core/tipos.h"
#include "recursos/imagen.h"

namespace lin {

// 图集里字形的空间：base + Unicode 码位。各 base 相隔 0x200000，比最大码位（0x10FFFF）大：间隔 0x100000 时，一个空间的第 15、16 平面会踩到下一个。界面的 TTF 字形。
constexpr u32 GLIFO_TTF_BASE = 0x200000;
// HTML 页面字面的字形（原版客户端是 Arial）。
constexpr u32 GLIFO_HTML_BASE = 0x400000;
// 同一字面的粗体（<b>；替 GDI 的 Arial Bold，有自己的前进）。
constexpr u32 GLIFO_HTML_NEGRITA_BASE = 0x600000;
static_assert(GLIFO_HTML_BASE - GLIFO_TTF_BASE > 0x10FFFF && GLIFO_HTML_NEGRITA_BASE - GLIFO_HTML_BASE > 0x10FFFF);
// 原版界面里 HTML 页面的行高（13 号字体的 `tmHeight`）。
constexpr int ALTO_LINEA_HTML_ORIGINAL = 13;
int ancho_html(u32 codepunto, bool negrita = false);
bool rasterizar_html(u32 codepunto, ImagenRGBA& salida, bool negrita = false);
// 从真实轮廓来的 HD 字段（`recursos/fuente_hd.h`）；没墨的字形 false。
bool rasterizar_html_hd(u32 codepunto, ImagenRGBA& salida, bool negrita = false);

// 字符的前进，像素（比例）。字体没有的字符画成 '?'。
int ancho_ttf(u32 codepunto);
// 预乘的 RGBA 格（白带 alpha），宽为前进、高为 `ALTO_GLIFO`。
bool rasterizar_ttf(u32 codepunto, ImagenRGBA& salida);

}  // lin 命名空间结束
