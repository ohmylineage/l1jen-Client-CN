#include "app/item_icon.h"
#include "render/icon_aura.h"

namespace lin {

// 绘制物品图标（带数量角标）。
void draw_item_icon(Gpu& gpu, const RegionAtlas& r, int x, int y, float w, float h, u64 key, u8 bless,
                    bool identified) {
    const u8 kind = identified ? bless_kind(bless) : static_cast<u8>(BLESS_NORMAL);
    const float fx = static_cast<float>(x + r.ox), fy = static_cast<float>(y + r.oy);
    const u64 over = key + 1;  // 键的低 24 位是空的：叠在基础图标之上、下一个深度之下
    if (kind == BLESS_CURSED) {
        // 原版：像素 = 图标 / 2 + 0x3800（565），也就是半亮度加一个常数（58, 0, 0）。
        gpu.dibujar_escalado(r, fx, fy, w, h, key, rgba(128, 128, 128));
        gpu.dibujar_escalado(r, fx, fy, w, h, over, rgba(58, 0, 0), Mezcla::SILUETA_ADITIVA);
        return;
    }
    // 受祝福：光晕先提亮下面的，图标再不透明地拷在上面（0x44638a），所以图标本身不提亮：图标在光晕之上。
    const bool aura_on = kind == BLESS_BLESSED && r.aura_dx != 0 && r.w != 0;
    gpu.dibujar_escalado(r, fx, fy, w, h, aura_on ? over : key, BLANCO);
    if (aura_on) {
        // 受祝福，同 2009 客户端（0x445fd0，LUT 0x8f173c：v' = (2v + max) / 3）：图标剪影平移 ±2 px 与 ±1 px 每遍把屏幕朝白提亮三分之一，图标周围 1–2 px的
        // 白光晕。
        RegionAtlas aura = r;
        aura.x = static_cast<u16>(r.x + r.aura_dx);
        aura.w = static_cast<u16>(r.w + AURA_PAD);
        aura.h = static_cast<u16>(r.h + AURA_PAD);
        aura.ox = aura.oy = aura.aura_dx = 0;
        const float sx = w / static_cast<float>(r.w), sy = h / static_cast<float>(r.h);
        const float pad = AURA_PAD / 2;
        gpu.dibujar_escalado(aura, fx - pad * sx, fy - pad * sy, static_cast<float>(aura.w) * sx,
                             static_cast<float>(aura.h) * sy, key, BLANCO, Mezcla::SILUETA);
    }
}

}  // lin 命名空间结束
