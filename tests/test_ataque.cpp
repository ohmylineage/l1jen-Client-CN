// 指针移出窗口时的按住攻击（`mundo/ataque.h`）。
#include <doctest/doctest.h>
#include "mundo/ataque.h"

using namespace lin;

// 测试：punto_fuera_de_ventana 的边界情况。
TEST_CASE("punto_fuera_de_ventana: bordes") {
    CHECK_FALSE(punto_fuera_de_ventana(0, 0, 640, 480));
    CHECK_FALSE(punto_fuera_de_ventana(639.5f, 479.5f, 640, 480));
    CHECK(punto_fuera_de_ventana(-1, 10, 640, 480));
    CHECK(punto_fuera_de_ventana(10, -0.5f, 640, 480));
    CHECK(punto_fuera_de_ventana(640, 10, 640, 480));
    CHECK(punto_fuera_de_ventana(10, 480, 640, 480));
}

// 测试：只有固定可攻击目标且指针在外时，松开才保持攻击。
TEST_CASE("sostener_ataque_al_soltar: solo con objetivo fijo atacable y puntero fuera") {
    CHECK(sostener_ataque_al_soltar(true, true, true));
    CHECK_FALSE(sostener_ataque_al_soltar(false, true, true));  // 没有一直按在目标上
    CHECK_FALSE(sostener_ataque_al_soltar(true, false, true));  // NPC 或物品
    CHECK_FALSE(sostener_ataque_al_soltar(true, true, false));  // 在内部松开：放弃
}

TEST_CASE("sobrecargado: threshold 197 on the 0..240 scale (server weight240 >= 197)") {
    CHECK_FALSE(sobrecargado(0));
    CHECK_FALSE(sobrecargado(196));
    CHECK(sobrecargado(197));
    CHECK(sobrecargado(240));
}
