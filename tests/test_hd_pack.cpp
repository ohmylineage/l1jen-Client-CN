// HD 界面包（`recursos/hd_pack.h`）：清单解析、逻辑/texel 对应、预乘 alpha、HD 光晕。
#include <doctest/doctest.h>
#include "recursos/hd_pack.h"
#include "render/atlas.h"
#include "render/icon_aura.h"

using namespace lin;

// 测试：清单条目、重名与变体。
TEST_CASE("HdPack: manifest entries, duplicates and variants") {
    HdPack p;
    p.leer_manifest(
        "name\tsha\tw\th\tox\toy\tduplicate_of\n"
        "img_7\taa\t10\t20\t-3\t4\t\n"
        "tbt_9\tbb\t32\t32\t0\t0\timg_7\n"
        "img_7h\tcc\t5\t5\t0\t0\t\n");
    CHECK(p.cantidad() == 2);  // "img_7h" 不可寻址
    u16 w, h;
    i16 ox, oy;
    REQUIRE(p.info(HdPack::Tipo::IMG, 7, w, h, ox, oy));
    CHECK(w == 10);
    CHECK(h == 20);
    CHECK(ox == -3);
    CHECK(oy == 4);
    CHECK(p.info(HdPack::Tipo::TBT, 9, w, h, ox, oy));
    CHECK_FALSE(p.info(HdPack::Tipo::TBT, 7, w, h, ox, oy));
    ImagenRGBA out;
    CHECK_FALSE(p.cargar(HdPack::Tipo::IMG, 7, out, 100, 100));  // 没有文件：干净地回退
    CHECK_FALSE(p.cargar(HdPack::Tipo::IMG, 7, out, 39, 100));  // 宽 40 texel 放不进
}

// 测试：预乘 alpha。
TEST_CASE("HdPack: premultiplied alpha") {
    ImagenRGBA img;
    img.preparar(2, 1);
    img.px[0] = 0x80FFFFFFu;  // a = 128，白色
    img.px[1] = 0xFF102030u;  // 不透明：不变
    premultiplicar(img);
    CHECK((img.px[0] >> 24) == 0x80u);
    CHECK((img.px[0] & 255) == 128);
    CHECK(img.px[1] == 0xFF102030u);
}

// 测试：HD 区域的逻辑尺寸、裁剪宽度的 texel 映射。
TEST_CASE("HD region: logical size, texel mapping of clipped width") {
    RegionAtlas r;
    r.x = 100;
    r.w = 50;  // 逻辑
    r.hd = 4;
    CHECK(r.escala_texel() == 4);
    CHECK(r.texel_w(30) == 120);  // 裁到 30 逻辑 px 的条子采样 120 texel
    CHECK(hd_texels(r.w, 4) == 200);
    RegionAtlas n;
    CHECK(n.escala_texel() == 1);
    CHECK(n.texel_w(30) == 30);
}

// 测试：HD 缩放下的光环有边距与半径。
TEST_CASE("Aura at HD scale: padding and radius scale") {
    ImagenRGBA icon;
    icon.preparar(8, 8);
    icon.px[4 * 8 + 4] = 0xFF000000u;
    ImagenRGBA aura;
    build_bless_aura(icon, aura, 4);
    CHECK(aura.ancho == 8 + 16);
    CHECK((aura.px[(4 + 8) * 24 + 4 + 8] >> 24) == 0u);  // 中心：在图标下面
    CHECK((aura.px[(4 + 8) * 24 + 4 + 8 + 4] >> 24) == 85u);  // 1 逻辑 px 处
    CHECK((aura.px[(4 + 8) * 24 + 4 + 8 + 8] >> 24) == 85u);  // 离开 2 逻辑 px
    agregar_aura(icon, 4);
    CHECK(icon.ancho == 2 * 8 + 16);
    CHECK(icon.alto == 8 + 16);
}
