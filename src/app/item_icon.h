// 按原版客户端的祝福状态画物品图标（S3EP1 的 `FUN_00445ac0` 在 0x445ac0）。
#pragma once
#include "mundo/inventario.h"
#include "render/gpu.h"

namespace lin {

// 在 (x, y) 画一个 w x h 逻辑像素的背包图标（这里加上图集区域的位移）。`bless` 是 `S_AddItem` / `S_InvList` `S_ItemColor` 协议里的原值。原版只在图标上显示祝福状态，
// 从不在名字上： - 受祝福（0）：白光，内部提亮加剪影周围 1–2 px 的光晕（预先算的 aura）； - 被诅咒（2）：图标半亮度加一个恒定的暗红（58, 0, 0）（565 模式里的 16 位色 0x3800）； - 普
// 通（1）与未鉴定（3，或 `identified` 为 false）：平的图标。 ​`key` 是平图标的绘制顺序键；提亮/染色那几遍正好在上面。
void draw_item_icon(Gpu& gpu, const RegionAtlas& r, int x, int y, float w, float h, u64 key, u8 bless,
                    bool identified = true);
inline void draw_item_icon(Gpu& gpu, const RegionAtlas& r, int x, int y, u64 key, u8 bless, bool identified = true) {
    draw_item_icon(gpu, r, x, y, static_cast<float>(r.w), static_cast<float>(r.h), key, bless, identified);
}

}  // lin 命名空间结束
