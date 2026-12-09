// 自动药水：选治疗药（`mundo/autopocion.h`）。
#include <doctest/doctest.h>
#include <string>
#include "mundo/autopocion.h"

using namespace lin;

namespace {
// 加一个那样名字的物品（同服务器发的）与数量。
void agregar(Inventario& inv, ObjId id, std::string_view nombre, u32 cantidad = 10, u16 gfx = 0) {
    const Slot s = inv.items.insertar(id);
    inv.items.col<I_CANTIDAD>()[s] = cantidad;
    inv.items.col<I_GFX>()[s] = gfx;
    inv.items.col<I_NOMBRE>()[s] = {static_cast<u32>(inv.textos.size()), static_cast<u16>(nombre.size())};
    inv.textos.insert(inv.textos.end(), nombre.begin(), nombre.end());
}
}  // 匿名命名空间结束

// 测试：名字开头的 $N。
TEST_CASE("numero_de_nombre: el $N del principio") {
    CHECK(numero_de_nombre("$1251 (12)") == 1251);
    CHECK(numero_de_nombre("$26") == 26);
    CHECK(numero_de_nombre("Red Potion") == 0);
    CHECK(numero_de_nombre("$") == 0);
}

// 测试：药水族按浓缩、古老、普通的顺序优先。
TEST_CASE("elegir_pocion: familias en orden condensada, antigua, normal") {
    Inventario inv;
    agregar(inv, 1, "$26 (10)");  // 普通红药
    agregar(inv, 2, "$2575 (10)");  // 古老红药
    CHECK(elegir_pocion(inv, 90, 100).id == 2);
    CHECK(elegir_pocion(inv, 90, 100).demora_ms == 500);
    agregar(inv, 3, "$1251 (10)");  // 浓缩红药
    CHECK(elegir_pocion(inv, 90, 100).id == 3);
    CHECK(elegir_pocion(inv, 90, 100).demora_ms == 1000);
}

// 测试：按缺多少选颜色。
TEST_CASE("elegir_pocion: el color según lo que falta") {
    Inventario inv;
    agregar(inv, 1, "$1251");  // 红（阈值 35）
    agregar(inv, 2, "$1252");  // 橙（60）
    agregar(inv, 3, "$1253");  // 透明（90）
    CHECK(elegir_pocion(inv, 41, 100).id == 1);  // 差 59
    CHECK(elegir_pocion(inv, 40, 100).id == 2);  // 差 60
    CHECK(elegir_pocion(inv, 11, 100).id == 2);  // 差 89
    CHECK(elegir_pocion(inv, 10, 100).id == 3);  // 差 90
}

// 测试：古老药水的阈值不一样。
TEST_CASE("elegir_pocion: las medias de la antigua son otras") {
    Inventario inv;
    agregar(inv, 1, "$2575");
    agregar(inv, 2, "$2576");
    agregar(inv, 3, "$2577");
    CHECK(elegir_pocion(inv, 69, 100).id == 1);  // 差 31
    CHECK(elegir_pocion(inv, 68, 100).id == 2);  // 差 32
    CHECK(elegir_pocion(inv, 43, 100).id == 3);  // 差 57
}

// 测试：没有对应颜色时先取小的再取大的。
TEST_CASE("elegir_pocion: sin el color, primero uno menor y después uno mayor") {
    Inventario inv;
    agregar(inv, 1, "$1251");  // 只有红药和透明药
    agregar(inv, 3, "$1253");
    CHECK(elegir_pocion(inv, 40, 100).id == 1);  // 差 60（橙）：用红药，不是透明的
    Inventario solo_grande;
    agregar(solo_grande, 3, "$1253");
    CHECK(elegir_pocion(solo_grande, 90, 100).id == 3);  // 差 10（红）：只有这一种
}

// 测试：没有治疗药水就什么都不选。
TEST_CASE("elegir_pocion: sin pociones de curación, ninguna") {
    Inventario inv;
    agregar(inv, 1, "$1251", 0);  // 没有数量
    agregar(inv, 2, "Arrow (100)");
    CHECK(elegir_pocion(inv, 10, 100).id == 0);
}

// 测试：名字里没有 $N（3.80C）时按图标判断。
TEST_CASE("elegir_pocion: sin $N en el nombre (3.80C), por el ícono") {
    Inventario inv;
    agregar(inv, 1, "\xc2\xa1 (10)", 10, 80);  // 普通红药，中文名字
    agregar(inv, 2, "\xc2\xa2 (3)", 3, 536);  // 浓缩透明药
    CHECK(elegir_pocion(inv, 10, 100).id == 2);
    CHECK(elegir_pocion(inv, 95, 100).id == 2);  // 浓缩的排在普通之前，即使只差一点
    Inventario mithril;
    agregar(mithril, 5, "\xc2\xa3", 1, 1161);  // 黑秘银溶液：与古老红药同图标
    CHECK(elegir_pocion(mithril, 10, 100).id == 0);
    agregar(mithril, 6, "\xc2\xa4 (10)", 10, 1161);  // 叠起来的古老红药
    CHECK(elegir_pocion(mithril, 10, 100).id == 6);
    Inventario con_n;
    agregar(con_n, 7, "Arrow (100)", 100, 80);  // 另一个没有 $N 但图标是药水的名字：也算
    agregar(con_n, 8, "$1000", 1, 536);  // 有 $N 但不是药水：不看图标
    CHECK(elegir_pocion(con_n, 10, 100).id == 7);
}
