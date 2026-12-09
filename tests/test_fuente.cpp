#include <doctest/doctest.h>
#include <string>
#include "recursos/fuente.h"
#include "recursos/fuente_ttf.h"

using namespace lin;

// 测试：区分 UTF-8 与 CP949。
TEST_CASE("es_utf8: distingue UTF-8 de CP949") {
    CHECK(es_utf8("Canción ñ", std::string("Canción ñ").size()));
    CHECK(es_utf8("solo ascii", 10));
    const std::string coreano = "\xB0\xA1";  // 가 在 CP949：后续字节落单
    CHECK_FALSE(es_utf8(coreano.data(), coreano.size()));
    const std::string sobrelargo = "\xC0\xAF";  // '/' 的过长编码
    CHECK_FALSE(es_utf8(sobrelargo.data(), sobrelargo.size()));
}

// 测试：解析码点与它的字节数。
TEST_CASE("largo_utf8: decodifica el punto de código") {
    const std::string e = "é";
    u32 cp = 0;
    CHECK(largo_utf8(e.data(), e.size(), 0, cp) == 2);
    CHECK(cp == 0xE9);
}

// 测试：一个 UTF-8 字符就是一个 TTF 字形。
TEST_CASE("glifos_de_texto: un carácter UTF-8 es un solo glifo TTF") {
    const std::string t = "ñ";
    std::vector<GlifoTexto> g;
    glifos_de_texto(t.data(), t.size(), g);
    REQUIRE(g.size() == 1);
    CHECK(g[0].glifo == GLIFO_TTF_BASE + 0xF1);
    CHECK(g[0].ancho == ancho_ttf(0xF1));
}

// 测试：预算表与直接计算的宽度一致。
TEST_CASE("ancho_ttf: la tabla precalculada y el cálculo directo coinciden") {
    // 字体没有的字符按 '?' 量，不管在不在表里（< 0x800）。
    CHECK(ancho_ttf(0x7FF) == ancho_ttf('?'));  // 表里最后一个（不在 Latin-1 里）
    CHECK(ancho_ttf(0x4E00) == ancho_ttf('?'));  // 表外
    CHECK(ancho_ttf(' ') > 0);
}

// 测试：Departure Mono 11 px 时每个字母前进 7 px（整格）。
TEST_CASE("ancho_ttf: Departure Mono a 11 px avanza 7 px por letra (cuadrícula entera)") {
    // 350 单位前进 x 11 px / 550 em = 正好 7 px。原位图用 6（不是一回事）。
    CHECK(ancho_ttf('a') == 7);
    CHECK(ancho_ttf('M') == 7);
}

// 测试：文本宽度是各字符步进之和。
TEST_CASE("ancho_texto: suma los avances de cada carácter") {
    const std::string t = "ñaé";
    CHECK(ancho_texto(t.data(), t.size()) == ancho_ttf(0xF1) + ancho_ttf('a') + ancho_ttf(0xE9));
}

// 测试：bytes_que_caben 不切开 UTF-8 字符并在空格处截断。
TEST_CASE("bytes_que_caben: no parte un carácter UTF-8 y corta en el espacio") {
    const std::string t = "ñandú ñandú";
    const int limite = ancho_texto(t.data(), 8);  // "ñandú " = 6 个字符
    CHECK(bytes_que_caben(t.data(), t.size(), limite) == 8);
    // 按一个字符截必须至少留一个完整字符（'ñ' 就是 2 字节）。
    CHECK(bytes_que_caben(t.data(), t.size(), 1) == 2);
}

// 测试：渲染的单元是预乘的且带描边。
TEST_CASE("rasterizar_ttf: la celda es premultiplicada y tiene trazo") {
    ImagenRGBA img;
    REQUIRE(rasterizar_ttf(0xE9, img));
    CHECK(img.alto == ALTO_GLIFO);
    CHECK(img.ancho == ancho_ttf(0xE9));
    bool hay_trazo = false, premultiplicado = true;
    for (u32 p : img.px) {
        const u32 a = p >> 24;
        if (a) hay_trazo = true;
        if ((p & 0xFF) != a || ((p >> 8) & 0xFF) != a || ((p >> 16) & 0xFF) != a) premultiplicado = false;
    }
    CHECK(hay_trazo);
    CHECK(premultiplicado);
}

// 有笔画的最高与最低行：É 的波浪号与 g 的下伸不能裁掉。
static bool fila_con_trazo(const ImagenRGBA& img, int fila) {
    for (int x = 0; x < img.ancho; ++x)
        if (img.px[static_cast<size_t>(fila) * img.ancho + x] >> 24) return true;
    return false;
}

// 测试：重音符号与下伸部都在单元内。
TEST_CASE("rasterizar_ttf: la tilde y el descendente caben en la celda") {
    ImagenRGBA acentuada, descendente;
    REQUIRE(rasterizar_ttf(0xC9, acentuada));  // É
    REQUIRE(rasterizar_ttf('g', descendente));
    CHECK(fila_con_trazo(acentuada, 0));  // 重音符号顶到第一行
    // 下伸下到基线之下（em 14 的第 11 行）并在下一行看得见。
    CHECK(fila_con_trazo(descendente, ALTO_GLIFO - 2));
}

// 测试：TTF 字形不需要游戏目录。
TEST_CASE("FuenteBitmap: los glifos TTF no necesitan la carpeta del juego") {
    FuenteBitmap f;
    ImagenRGBA img;
    CHECK(f.rasterizar(GLIFO_TTF_BASE + 'A', img));
    CHECK(img.alto == ALTO_GLIFO);
}

// 测试：原版 HTML 字形是等宽的，单元高 13，不与 TTF 冲突。
TEST_CASE("cara HTML original: proporcional, alto de celda 13 y sin colisión con la TTF") {
    CHECK(ancho_html('i') < ancho_html('M'));
    CHECK(ancho_html(' ') > 0);
    std::vector<GlifoTexto> g;
    glifos_de_texto_html("Hi", 2, g);
    REQUIRE(g.size() == 2);
    CHECK(g[0].glifo == GLIFO_HTML_BASE + 'H');
    CHECK(g[0].ancho + g[1].ancho == ancho_texto_html("Hi", 2));
    ImagenRGBA img;
    REQUIRE(rasterizar_html('H', img));
    CHECK(img.alto == ALTO_LINEA_HTML_ORIGINAL);
    bool tinta = false;
    for (u32 px : img.px) tinta |= px != 0;
    CHECK(tinta);
}

// 测试：粗体（<b>）有自己的步进和单独字形，同一单元。
TEST_CASE("cara HTML en negrita (<b>): avances propios, glifos aparte y misma celda") {
    CHECK(ancho_html('M', true) > ancho_html('M'));
    std::vector<GlifoTexto> g;
    glifos_de_texto_html("Hi", 2, g, true);
    REQUIRE(g.size() == 2);
    CHECK(g[0].glifo == GLIFO_HTML_NEGRITA_BASE + 'H');
    CHECK(g[0].ancho + g[1].ancho == ancho_texto_html("Hi", 2, true));
    ImagenRGBA img, reg;
    REQUIRE(rasterizar_html('a', img, true));
    REQUIRE(rasterizar_html('a', reg));
    CHECK(img.alto == ALTO_LINEA_HTML_ORIGINAL);
    CHECK((img.ancho != reg.ancho || img.px != reg.px));  // 它自己的位图
}
