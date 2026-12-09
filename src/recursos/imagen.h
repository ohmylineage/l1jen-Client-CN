// 把游戏图解成 RGBA8。解出来的图是临时的：上传到 GPU 图集后缓冲给下一张用。
#pragma once
#include <vector>
#include "core/tipos.h"

namespace lin {

struct ImagenRGBA {
    u16 ancho = 0, alto = 0;
    i16 ox = 0, oy = 0;  // 绘制时相对锚点的偏移
    std::vector<u32> px;  // 0xAABBGGRR（内存里是 R,G,B,A 顺序）

    // 按尺寸准备好缓冲。
    void preparar(u16 w, u16 h) {
        ancho = w;
        alto = h;
        ox = oy = 0;
        px.assign(static_cast<size_t>(w) * h, 0);
    }
    // 是否为空图。
    bool vacia() const { return ancho == 0 || alto == 0; }
};

// 游戏的 RGB555（0RRRRRGGGGGBBBBB）→ 不透明的 RGBA8。
inline u32 rgb555(u16 c) {
    u32 r = (c >> 10) & 31, g = (c >> 5) & 31, b = c & 31;
    r = (r << 3) | (r >> 2);
    g = (g << 3) | (g >> 2);
    b = (b << 3) | (b >> 2);
    return r | (g << 8) | (b << 16) | 0xFF000000u;
}

// `.img`：u16 宽、u16 高、u16 ?、u16 透明色，然后 宽×高 个 RGB555 像素。
bool decodificar_img(Bytes datos, ImagenRGBA& salida);
// `.png`：有些是 "mangled" 的（签名 \x89PNX 与链式 XOR 0x52）；解之前先修。`fondo_negro` 时黑变透明（`quitar_fondo_negro`）；自家的图（logo）自带 alph
// a。
bool decodificar_png(Bytes datos, ImagenRGBA& salida, bool fondo_negro = true);
// 纯黑 → 透明，并与它相连的暗处（辉光）→ 半透明（见 `imagen.cpp`）。
void quitar_fondo_negro(ImagenRGBA& img);

}  // lin 命名空间结束
