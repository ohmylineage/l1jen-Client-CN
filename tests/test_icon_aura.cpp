// 图标里祝福的光晕（`render/icon_aura.h`）：不透明剪影的膨胀，无 GPU。
#include <doctest/doctest.h>
#include "render/icon_aura.h"

using namespace lin;

namespace {
// 取某点的 alpha。
u32 alpha_at(const ImagenRGBA& a, int x, int y) { return a.px[static_cast<size_t>(y) * a.ancho + x] >> 24; }
}

// 测试：单个像素膨胀成半径 1 和 2 的十字。
TEST_CASE("Aura: single pixel dilates as a plus of radius 1 and 2") {
    ImagenRGBA icon;
    icon.preparar(5, 5);
    icon.px[2 * 5 + 2] = 0xFF112233u;  // 中心；在 9x9 的光环里落在 (4, 4)
    ImagenRGBA aura;
    build_bless_aura(icon, aura);
    REQUIRE(aura.ancho == 9);
    REQUIRE(aura.alto == 9);
    // exe 0x446099..：±2 与 ±1 px 的十字平移，没有中心；每遍朝白三分之一。
    CHECK(alpha_at(aura, 4, 4) == 0);  // 在图标下面，图标画在上面
    CHECK(alpha_at(aura, 5, 4) == 85);
    CHECK(alpha_at(aura, 4, 3) == 85);
    CHECK(alpha_at(aura, 6, 4) == 85);
    CHECK(alpha_at(aura, 4, 2) == 85);
    CHECK(alpha_at(aura, 5, 5) == 0);  // 对角线邻居不在十字膨胀里
    CHECK(alpha_at(aura, 7, 4) == 0);
    CHECK(aura.px[4 * 9 + 6] == (0x00FFFFFFu | (85u << 24)));  // 白色
}

// 测试：透明图标给出空光环，合成图保留图标。
TEST_CASE("Aura: transparent icon gives an empty aura, composite keeps the icon") {
    ImagenRGBA icon;
    icon.preparar(4, 3);
    ImagenRGBA aura;
    build_bless_aura(icon, aura);
    for (u32 p : aura.px) CHECK((p >> 24) == 0u);
    icon.px[0] = 0xFF0000FFu;
    agregar_aura(icon);
    CHECK(icon.ancho == 12);
    CHECK(icon.alto == 7);
    CHECK(icon.px[0] == 0xFF0000FFu);
    CHECK(alpha_at(icon, 4 + 2 + 1, 2) == 85);  // 光环图从 x = w = 4 开始；在像素右边 1 px
}

// 测试：两遍在 5/9 处叠加。
TEST_CASE("Aura: both passes overlap at 5/9") {
    ImagenRGBA icon;
    icon.preparar(5, 5);
    icon.px[2 * 5 + 1] = icon.px[2 * 5 + 2] = icon.px[2 * 5 + 3] = 0xFF112233u;  // 一行 3 px；光环 (3..5, 4)
    ImagenRGBA aura;
    build_bless_aura(icon, aura);
    CHECK(alpha_at(aura, 4, 3) == 85);  // 中间之上：只有 ±1 那一遍（±2 碰不到上面）
    CHECK(alpha_at(aura, 4, 4) == 85);  // 中间像素（图标下面）：只有 1 px 的邻接不透明
    CHECK(alpha_at(aura, 2, 4) == 142);  // 光环行的左端：离 (3,4) 1 px，离 (4,4) 2 px
}
