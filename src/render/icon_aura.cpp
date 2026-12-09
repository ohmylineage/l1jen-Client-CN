#include "render/icon_aura.h"

namespace lin {

namespace {
constexpr u32 ALPHA_OUTER = 85;  // 255 / 3
constexpr u32 ALPHA_INNER = 142;  // 255 * 5 / 9

// (x, y) 的左、右、上、下 d 处（不是中心）有图标的不透明像素吗？这就是 exe 的十字遮罩平移（0x446099..0x4461fa：遮罩平移 ±d px，不带中心）。
bool hit_at(const ImagenRGBA& icon, int x, int y, int d) {
    auto opaque = [&](int ix, int iy) {
        return ix >= 0 && iy >= 0 && ix < icon.ancho && iy < icon.alto &&
               (icon.px[static_cast<size_t>(iy) * icon.ancho + ix] >> 24) != 0;
    };
    return opaque(x - d, y) || opaque(x + d, y) || opaque(x, y - d) || opaque(x, y + d);
}
}  // 匿名命名空间结束

// 按原版算法生成祝福光晕图（膨胀 + 半透明白层）。
void build_bless_aura(const ImagenRGBA& icon, ImagenRGBA& aura, int scale) {
    const int w = icon.ancho, h = icon.alto, pad = AURA_PAD * scale;
    aura.preparar(static_cast<u16>(w + pad), static_cast<u16>(h + pad));
    for (int y = 0; y < h + pad; ++y)
        for (int x = 0; x < w + pad; ++x) {
            const int ix = x - pad / 2, iy = y - pad / 2;
            // 两遍各自朝白提亮 1/3（LUT 0x8f173c）：先 ±2 px 的遮罩，再 ±1 px 的。
            const int passes = (hit_at(icon, ix, iy, 2 * scale) ? 1 : 0) + (hit_at(icon, ix, iy, scale) ? 1 : 0);
            const u32 a = passes == 2 ? ALPHA_INNER : passes == 1 ? ALPHA_OUTER : 0;
            aura.px[static_cast<size_t>(y) * aura.ancho + x] = 0x00FFFFFFu | (a << 24);
        }
}

// 把光晕拼到图标右侧，得到图标 + 光晕的整图。
void agregar_aura(ImagenRGBA& img, int scale) {
    if (img.vacia()) return;
    const int w = img.ancho, h = img.alto, pad = AURA_PAD * scale;
    ImagenRGBA aura;
    build_bless_aura(img, aura, scale);
    ImagenRGBA out;
    out.preparar(static_cast<u16>(2 * w + pad), static_cast<u16>(h + pad));
    out.ox = img.ox;
    out.oy = img.oy;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) out.px[static_cast<size_t>(y) * out.ancho + x] = img.px[static_cast<size_t>(y) * w + x];
    for (int y = 0; y < aura.alto; ++y)
        for (int x = 0; x < aura.ancho; ++x)
            out.px[static_cast<size_t>(y) * out.ancho + w + x] = aura.px[static_cast<size_t>(y) * aura.ancho + x];
    img = static_cast<ImagenRGBA&&>(out);
}

}  // lin 命名空间结束
