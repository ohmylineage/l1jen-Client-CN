#include <doctest/doctest.h>
#include "recursos/fuente_hd.h"
#include "recursos/fuente_ttf.h"

using namespace lin;

namespace {
// 取场里某点的值。
int campo(const ImagenRGBA& f, int x, int y) { return static_cast<int>(f.px[static_cast<size_t>(y) * f.ancho + x] & 0xFF); }
}  // 匿名命名空间结束

// 测试：位图掩码的 HD 场（尺寸、边距、描边等级）。
TEST_CASE("HD field of a bitmap mask: size, margin, outline level") {
    ImagenRGBA m;
    m.preparar(4, 4);
    for (int y = 0; y < 4; ++y)
        for (int x = 1; x < 3; ++x) m.px[y * 4 + x] = 0xFFFFFFFFu;  // 2 px 宽的竖条
    ImagenRGBA f;
    REQUIRE(campo_de_mascara(m, f));
    CHECK(f.ancho == (4 + 2 * HD_BORDE) * HD_ESCALA);
    CHECK(f.alto == (4 + 2 * HD_BORDE) * HD_ESCALA);
    CHECK(f.ox == -HD_BORDE);
    const int y = f.alto / 2;
    CHECK(campo(f, 0, y) < 32);  // 空边距
    CHECK(campo(f, f.ancho - 1, y) < 32);
    CHECK(campo(f, f.ancho / 2, y) > 200);  // 在竖条内
    // 轮廓（128 级）在 x = 1 离像素边不到一个 texel（+ 边距）。
    const int borde = (1 + HD_BORDE) * HD_ESCALA;
    CHECK(campo(f, borde - 2, y) < 128);
    CHECK(campo(f, borde + 2, y) > 128);
}

// 测试：空掩码没有墨迹。
TEST_CASE("HD field: blank mask has no ink") {
    ImagenRGBA m, f;
    m.preparar(6, 12);
    CHECK_FALSE(campo_de_mascara(m, f));
}

// 测试：HTML 字形的 HD 场来自真实轮廓。
TEST_CASE("HD field of the HTML face comes from real outlines") {
    ImagenRGBA f;
    REQUIRE(rasterizar_html_hd('M', f));
    CHECK(f.ancho == (ancho_html('M') + 2 * HD_BORDE) * HD_ESCALA);
    bool dentro = false;
    for (u32 p : f.px) dentro |= (p & 0xFF) == 0xFF;
    CHECK(dentro);
    CHECK_FALSE(rasterizar_html_hd(' ', f));
}
