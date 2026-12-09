// 背包图标里祝福的光晕，同原版客户端的做法（S3EP1 `FUN_00445ac0` 在 0x445ac0）。原版把图标不透明剪影扩 2 px 下面的每个屏幕像素朝白提 1/3（x' = (2x + 255) / 3），再在扩1
//  px 的下面来一次。扩 1 px 的像素被提两次，也就是 alpha 1 − (2/3)² = 5/9 的白层；2 px 的环只一次（alpha 1/3）。光晕就是这层预先算成图（白，带那些 alpha），用 `Mezcla
// ::SILUETA` 一次画。膨胀 = 剪影平移 (±d, 0) 与 (0, ±d) 再与它自己并起来。
#pragma once
#include "recursos/imagen.h"

namespace lin {

constexpr int AURA_PAD = 4;  // 光晕图每边比图标大 2 像素

// 给 `icon` 配 (w + 4) x (h + 4) 的光晕（图标在 (2, 2)）。`scale` > 1：HD 图标（每个逻辑像素 scale texel）；填充与膨胀半径跟着缩。
void build_bless_aura(const ImagenRGBA& icon, ImagenRGBA& aura, int scale = 1);
// 把 `img`（w x h）换成 (2w + 4) x (h + 4) 的图：图标在 (0, 0)，光晕在 (w, 0)。
void agregar_aura(ImagenRGBA& img, int scale = 1);

}  // lin 命名空间结束
