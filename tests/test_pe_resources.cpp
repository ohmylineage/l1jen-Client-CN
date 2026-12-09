// PE 资源读法：测试里拼一个合成的 PE，有 `LINEAGE_DIR` 时加真光标。
#include <doctest/doctest.h>
#include <cstring>
#include "comun.h"
#include "plataforma/archivo_mapeado.h"
#include "recursos/pe_resources.h"

using namespace lin;

namespace {

// 写一个 16 位小端。
void put16(std::vector<u8>& b, size_t o, u32 v) { b[o] = v & 255; b[o + 1] = (v >> 8) & 255; }
// 写一个 32 位小端。
void put32(std::vector<u8>& b, size_t o, u32 v) { put16(b, o, v & 0xFFFF); put16(b, o + 2, v >> 16); }

// 一个 ".rsrc" 节（rva 0x1000，原始 0x200），类型 1 / id 5 / 语言 0x409 → 一个 8x2、1 bpp 的光标。
std::vector<u8> make_pe() {
    std::vector<u8> b(0x200 + 0x200, 0);
    b[0] = 'M'; b[1] = 'Z';
    put32(b, 0x3C, 0x80);
    put32(b, 0x80, 0x4550);
    put16(b, 0x86, 1);  // 节
    put16(b, 0x94, 0xE0);  // 可选头长度
    const size_t opt = 0x98;
    put16(b, opt, 0x10B);
    put32(b, opt + 96 + 16, 0x1000);  // 资源目录 RVA
    const size_t sec = opt + 0xE0;
    put32(b, sec + 8, 0x200); put32(b, sec + 12, 0x1000); put32(b, sec + 16, 0x200); put32(b, sec + 20, 0x200);
    const size_t r = 0x200;
    put16(b, r + 14, 1); put32(b, r + 16, 1); put32(b, r + 20, 0x80000018);  // 类型 1 → 目录 @0x18
    put16(b, r + 0x18 + 14, 1); put32(b, r + 0x18 + 16, 5); put32(b, r + 0x18 + 20, 0x80000030);  // id 5
    put16(b, r + 0x30 + 14, 1); put32(b, r + 0x30 + 16, 0x409); put32(b, r + 0x30 + 20, 0x48);  // 语言
    put32(b, r + 0x48, 0x1100); put32(b, r + 0x4C, 4 + 40 + 8 + 16);  // 数据项
    const size_t d = 0x300;  // RVA 0x1100 的原始数据
    put16(b, d, 1); put16(b, d + 2, 1);  // 热点
    put32(b, d + 4, 40); put32(b, d + 8, 8); put32(b, d + 12, 2 * 2);  // w=8，h=2*2（XOR+AND）
    put16(b, d + 16, 1); put16(b, d + 18, 1);
    put32(b, d + 4 + 40 + 4, 0x00FFFFFF);  // 调色板：黑、白
    const size_t xr = d + 4 + 40 + 8, an = xr + 8;
    // 行自下而上：第 0 行（底）= XOR 0xF0 AND 0x0F；第 1 行（顶）= XOR 0xFF AND 0xFF。
    b[xr] = 0xF0;     b[an] = 0x0F;
    b[xr + 4] = 0xFF; b[an + 4] = 0xFF;
    return b;
}

}  // 匿名命名空间结束

// 测试：合成的光标资源。
TEST_CASE("PE resources: synthetic cursor") {
    std::vector<u8> pe = make_pe();
    PeCursor c;
    REQUIRE(pe_load_cursor(pe, 5, c));
    CHECK(c.width == 8);
    CHECK(c.height == 2);
    CHECK(c.hot_x == 1);
    CHECK(c.hot_y == 1);
    CHECK(c.pixels[0] == PePixel::INVERT);  // 上行：xor 1，and 1
    CHECK(c.pixels[8] == PePixel::WHITE);  // 下行：xor 1，and 0
    CHECK(c.pixels[12] == PePixel::TRANSPARENT);  // xor 0，and 1
    CHECK(!pe_load_cursor(pe, 6, c));
    CHECK(pe_find_resource(pe, 2, 5).empty());
    // 截断或坏掉的条目失败而不卡住。
    for (size_t n : {size_t{0}, size_t{10}, size_t{0x90}, size_t{0x210}, size_t{0x2A0}, size_t{0x30C}}) {
        std::vector<u8> cut(pe.begin(), pe.begin() + static_cast<long>(n));
        CHECK(!pe_load_cursor(cut, 5, c));
    }
}

// 测试：原版光标（没有游戏目录时跳过）。
TEST_CASE("PE resources: original cursors" * doctest::skip(carpeta_juego().empty())) {
    ArchivoMapeado f;
    REQUIRE(f.abrir(ruta_real(carpeta_juego() + "S3EP1U.bin")));
    for (u32 id = 1; id <= 17; ++id) {
        PeCursor c;
        REQUIRE(pe_load_cursor(f.datos(), id, c));
        CHECK(c.width == 32);
        CHECK(c.height == 32);
        CHECK(c.hot_x < 32);
        CHECK(c.hot_y < 32);
    }
}
