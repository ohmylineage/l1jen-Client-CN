#include <doctest/doctest.h>
#include "app/mapa_vista.h"
#include "render/vista.h"

using namespace lin;

// 测试：固定视图的适配系数与内部缩放。
TEST_CASE("vista fija: factor de ajuste y escala interna") {
    CHECK(factor_ajuste(1280, 960, 640, 480) == doctest::Approx(2.0f));
    CHECK(factor_ajuste(1000, 700, 640, 480) == doctest::Approx(1.4583f).epsilon(0.001));
    CHECK(escala_interna(1.4583f, true) == 1);
    CHECK(escala_interna(1.4583f, false) == 2);
    CHECK(escala_interna(2.0f, true) == 2);
    CHECK(escala_interna(2.0f, false) == 2);  // 正好适配时不向上取整
    CHECK(escala_interna(0.7f, false) == 1);
    CHECK(escala_interna(0.7f, true) == 1);
    CHECK(escala_interna(9.0f, false) == 4);
}

// 测试：带黑边的矩形。
TEST_CASE("vista fija: rectángulo con letterbox") {
    // 16:9 窗口，4:3 网格：左右黑边，高度受限。
    RectVista r = rect_vista(1920, 1080, 640, 480, false);
    CHECK(r.h == 1080);
    CHECK(r.w == 1440);
    CHECK(r.x == 240);
    CHECK(r.y == 0);
    // 整数模式：最大的整数倍，居中。
    r = rect_vista(1920, 1080, 640, 480, true);
    CHECK(r.w == 1280);
    CHECK(r.h == 960);
    CHECK(r.x == 320);
    CHECK(r.y == 60);
    // 高窗口：上下黑带。
    r = rect_vista(800, 1000, 640, 480, false);
    CHECK(r.w == 800);
    CHECK(r.h == 600);
    CHECK(r.y == 200);
    // 比网格还小：整数模式回到分数缩放。
    r = rect_vista(320, 240, 640, 480, true);
    CHECK(r.w == 320);
    CHECK(r.h == 240);
    // 带标题条时网格是 640 x 504。
    r = rect_vista(1000, 700, 640, 504, false);
    CHECK(r.h == 700);
    CHECK(r.w == 889);
    CHECK(r.x == 55);
}

// 测试：窗口坐标转网格坐标。
TEST_CASE("vista fija: ventana -> cuadrícula") {
    const RectVista r = rect_vista(1920, 1080, 640, 480, false);  // 1440x1080，x=240
    int gx = 0, gy = 0;
    pixel_a_grilla(240.0f, 0.0f, r, 640, 480, gx, gy);
    CHECK(gx == 0);
    CHECK(gy == 0);
    pixel_a_grilla(240.0f + 1439.0f, 1079.0f, r, 640, 480, gx, gy);
    CHECK(gx == 639);
    CHECK(gy == 479);
    pixel_a_grilla(960.0f, 540.0f, r, 640, 480, gx, gy);  // 窗口中心 = 网格中心
    CHECK(gx == 320);
    CHECK(gy == 240);
    pixel_a_grilla(10.0f, 10.0f, r, 640, 480, gx, gy);  // 在黑色边框上：不在网格里
    CHECK(gx < 0);
    pixel_a_grilla(1900.0f, 10.0f, r, 640, 480, gx, gy);
    CHECK(gx >= 640);
}

TEST_CASE("vista amplia: escala de la interfaz = la del sistema") {
    // 4K 屏且没有 DPI（报告里的情形）：界面 1:1，窗口显示更多地图。
    CHECK(escala_sistema(1919, 1919, 2) == 1);
    CHECK(escala_sistema(3840, 3840, 2) == 1);
    // HiDPI：每个点 2 个物理像素，和系统一致（不是“能放下的最大”，那在这里会是 3）。
    CHECK(escala_sistema(3840, 1920, 3) == 2);
    CHECK(escala_sistema(1920, 1920, 1) == 1);
    // 窗口比最小网格还小时以窗口为准（不会超出窗口）。
    CHECK(escala_sistema(800, 800, 1) == 1);
    CHECK(escala_sistema(1000, 500, 1) == 1);
    // 没有以点为单位的尺寸时 DPI 未知。
    CHECK(escala_sistema(1280, 0, 2) == 1);
    CHECK(escala_sistema(0, 640, 2) == 1);
}

TEST_CASE("mapa: la imagen entera se escala en proporción y por números enteros") {
    using lin::escala_mapa;
    // 4K 无 DPI 缩放（1919×2124）带面板横条：380×230 的图能放大到 ×4（1520×920）。
    CHECK(escala_mapa(1919, 2004, 380, 230) == 4);
    // 同一窗口换大图（1478×825）只能放进 ×1。
    CHECK(escala_mapa(1919, 2004, 1478, 825) == 1);
    // 小窗口：绝不低于 1（地图就按 380×230 显示）。
    CHECK(escala_mapa(640, 360, 380, 230) == 1);
    // 以最紧的那一边为准：高度不够就限制宽度。
    CHECK(escala_mapa(1900, 240, 380, 230) == 1);
    // 坏数据不会崩。
    CHECK(escala_mapa(1919, 2004, 0, 0) == 1);
}
