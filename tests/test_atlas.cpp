// 图集打包与按页的 LRU 替换（`render/atlas.h`），无 GPU。
#include <doctest/doctest.h>
#include "render/atlas.h"

using namespace lin;

// 测试：图集里的架子分配在一页内。
TEST_CASE("Atlas: estantes dentro de una página") {
    EmpaquetadoAtlas a(64, 3);
    RegionAtlas r1, r2, r3;
    REQUIRE(a.reservar(20, 20, 1, r1));
    REQUIRE(a.reservar(20, 20, 1, r2));
    CHECK(r1.pagina == 0);
    CHECK(r2.pagina == 0);
    CHECK(r2.x == 21);  // 靠右，带 1 px 边距
    CHECK(r2.y == r1.y);
    REQUIRE(a.reservar(20, 20, 1, r3));  // 63 px：正好放得下
    CHECK(r3.y == 0);
    CHECK_FALSE(a.reservar(64, 10, 1, r3));  // 比页还宽（含边距）
}

// 测试：cabe 判断图片（含边距）是否有机会放下。
TEST_CASE("Atlas: cabe dice si una imagen entra alguna vez (con su margen)") {
    EmpaquetadoAtlas a(2048, 2);
    CHECK(a.cabe(2047, 2047));
    CHECK_FALSE(a.cabe(2048, 10));  // 页的大小：加上边距永远放不进
    CHECK_FALSE(a.cabe(10, 70000));  // 超过 u16：不截断
    RegionAtlas r;
    CHECK(a.reservar(2047, 2047, 1, r));
    CHECK_FALSE(a.reservar(2048, 1, 1, r));
}

// 测试：所有页都在本帧绘制时，帧末清空。
TEST_CASE("Atlas: si todas las páginas se dibujan en el frame, al terminarlo se vacía la menos dibujada") {
    EmpaquetadoAtlas a(32, 3);  // 31×31 的图填满一页
    RegionAtlas r;
    REQUIRE(a.reservar(31, 31, 1, r));
    REQUIRE(a.reservar(31, 31, 2, r));
    REQUIRE(a.reservar(31, 31, 3, r));
    a.fin_de_frame();
    CHECK(a.tomar_reemplazada() == -1);  // 放得下：没有要清的
    // 第 4 帧：第 1 页被画很多次、第 2 页一次；新东西进不去。
    for (int i = 0; i < 5; ++i) a.usar(1, 4);
    a.usar(2, 4);
    CHECK_FALSE(a.reservar(31, 31, 4, r));
    CHECK(a.tomar_reemplazada() == -1);  // 帧中途不清
    a.fin_de_frame();
    CHECK(a.tomar_reemplazada() == 2);  // 最少绘制的那个
    REQUIRE(a.reservar(31, 31, 5, r));  // 下一帧就放得进了
    CHECK(r.pagina == 2);
    CHECK(a.reemplazos() == 1);
}

// 测试：页满时替换最久未用的那页。
TEST_CASE("Atlas: con las páginas llenas se reemplaza la usada hace más tiempo") {
    EmpaquetadoAtlas a(32, 3);  // 31×31 的图填满一页
    RegionAtlas r;
    REQUIRE(a.reservar(31, 31, 1, r));
    CHECK(r.pagina == 0);
    REQUIRE(a.reservar(31, 31, 2, r));
    CHECK(r.pagina == 1);
    REQUIRE(a.reservar(31, 31, 3, r));
    CHECK(r.pagina == 2);
    CHECK(a.tomar_reemplazada() == -1);
    CHECK(a.paginas_usadas() == 3);

    // 第 10 帧：第 1 页在第 5 帧画过、第 2 页在第 3 帧。换第 2 页。
    a.usar(1, 5);
    REQUIRE(a.reservar(31, 31, 10, r));
    CHECK(r.pagina == 2);
    CHECK(a.tomar_reemplazada() == 2);
    CHECK(a.tomar_reemplazada() == -1);  // 只报告一次

    // 第 0 页即使最旧也不换：现在轮到第 1 页。
    REQUIRE(a.reservar(31, 31, 11, r));
    CHECK(r.pagina == 1);
    CHECK(a.tomar_reemplazada() == 1);
    CHECK(a.reemplazos() == 2);
}

// 测试：本帧绘制过的页绝不被替换。
TEST_CASE("Atlas: nunca se reemplaza una página dibujada en el frame actual") {
    EmpaquetadoAtlas a(32, 2);
    RegionAtlas r;
    REQUIRE(a.reservar(31, 31, 1, r));
    REQUIRE(a.reservar(31, 31, 1, r));
    a.usar(1, 7);
    CHECK_FALSE(a.reservar(31, 31, 7, r));  // 第 1 页在本帧的列表里，第 0 页是固定的
    CHECK(a.tomar_reemplazada() == -1);
    REQUIRE(a.reservar(31, 31, 8, r));  // 下一帧才行
    CHECK(r.pagina == 1);
}
