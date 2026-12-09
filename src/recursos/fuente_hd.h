// HD 文本：给过滤之后文本通道用的字形“场”（见 `docs/fork/hd_text.md`）。一个场是每逻辑像素 `HD_ESCALA` 个 texel 的图，值正好在字形轮廓上穿过 0.5（里面 > 0.5）。GPU 双
// 线性采它并在屏幕空间里 smoothstep 阈值，所以轮廓是与分辨率无关的平滑曲线：任何屏幕缩放都锐利。位图字体把二值遮罩平滑得到它的场（一个隐式曲线矢量化器）；HTML 字面从真实轮廓栅格化。
#pragma once
#include "core/tipos.h"
#include "recursos/imagen.h"

namespace lin {

constexpr int HD_ESCALA = 8;  // 每个逻辑像素占的 texel 数
constexpr int HD_BORDE = 1;  // 字形单元四周留的空边（描边会鼓出去）

// 1 位遮罩的场。`mascara` 是 w*h 个 RGBA 像素（alpha != 0 = 墨；位图字体的格）。`salida` 是 (w + 2 `HD_BORDE`) * `HD_ESCALA` 宽，ox = oy =−
// `HD_BORDE`（逻辑），场在 R、G、B、A（预乘白，上传图集不用特例）。字形没墨返回 false。
bool campo_de_mascara(const ImagenRGBA& mascara, ImagenRGBA& salida);

// 从 8 位覆盖图来的场，图 `w` x `h` texel，位于 `cw` x `ch` 逻辑像素（每个 `HD_ESCALA` texel）的格 (x0, y0) texel。给从轮廓栅格化的字面用。空返回 false。
bool campo_de_cobertura(const u8* cobertura, int w, int h, int x0, int y0, int cw, int ch, ImagenRGBA& salida);

}  // lin 命名空间结束
