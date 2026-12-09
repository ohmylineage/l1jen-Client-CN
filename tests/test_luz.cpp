#include <doctest/doctest.h>
#include "comun.h"
#include "mundo/luz.h"
#include "mundo/mundo.h"
#include "recursos/imagen.h"
#include "recursos/pak.h"

using namespace lin;

// 某钟点的一天分钟（为了像游戏里那样读用例）。
static int hm(int h, int m = 0) { return h * 60 + m; }

// 测试：露天，正午全白天，午夜全黑。
TEST_CASE("Luz: al aire libre, día pleno a mediodía y noche a medianoche") {
    CHECK(nivel_ambiente(0, hm(12), 1, false) == 15);
    CHECK(nivel_ambiente(0, hm(0), 1, false) == 7);
    CHECK(nivel_ambiente(0, hm(0), 172, false) == 7);
    CHECK(nivel_ambiente(4, hm(12), 364, false) == 15);
}

// 测试：一月天亮得比六月晚。
TEST_CASE("Luz: enero amanece más tarde que junio") {
    // 5:00 一月是夜，六月已经是亮（满）。
    CHECK(nivel_ambiente(0, hm(5), 1, false) < 15);
    CHECK(nivel_ambiente(0, hm(5), 172, false) == 15);
}

// 测试：日出的过渡单调上升。
TEST_CASE("Luz: la transición del amanecer sube de forma monótona") {
    int previo = -1;
    for (int m = hm(6, 30); m <= hm(8, 0); m += 5) {
        int n = nivel_ambiente(0, m, 1, false);
        CHECK(n >= previo);
        previo = n;
    }
    CHECK(previo == 15);
}

// 测试：下雨在过渡里降一档，全白天时不降。
TEST_CASE("Luz: lluvia baja un punto en la transición y no de día pleno") {
    // 过渡中间等级是 14，下雨降到 13。
    CHECK(nivel_ambiente(0, hm(4, 10), 172, false) == 14);
    CHECK(nivel_ambiente(0, hm(4, 10), 172, true) == 13);
    CHECK(nivel_ambiente(0, hm(12), 1, true) == 15);
}

// 测试：1 月 1 日 7:20 得到 13。
TEST_CASE("Luz: 1 de enero a las 7:20 queda en 13") {
    CHECK(nivel_ambiente(0, hm(7, 20), 1, false) == 13);
}

// 测试：封闭地牢不管时间都保持自己的亮度。
TEST_CASE("Luz: mazmorras cerradas siguen su nivel sin importar la hora") {
    CHECK(nivel_ambiente(1, hm(12), 1, false) == 3);  // 关灯区域，通用值（D2：二进制里的那个）
    CHECK(nivel_ambiente(1, hm(0), 1, false) == 3);
    CHECK(nivel_ambiente(0x4000, hm(12), 1, false) == 3);  // 房屋
    CHECK(nivel_ambiente(75, hm(12), 1, false) == 12);
    CHECK(nivel_ambiente(430, hm(12), 1, false) == 14);
    CHECK(nivel_ambiente(72, hm(12), 1, false) == 5);
    CHECK(nivel_ambiente(5143, hm(0), 1, false) == 15);
}

// 测试：封闭地图与露天。
TEST_CASE("Luz: mapas cerrados y aire libre") {
    CHECK(mapa_oscuro(1));
    CHECK(mapa_oscuro(3));
    CHECK(mapa_oscuro(0x4000));
    CHECK_FALSE(mapa_oscuro(0));
    CHECK_FALSE(mapa_oscuro(4));
}

// 测试：LIGHT 法术加 5，上限 15。
TEST_CASE("Luz: el hechizo LIGHT suma 5 con tope 15") {
    CHECK(nivel_con_luz_hechizo(7) == 12);
    CHECK(nivel_con_luz_hechizo(12) == 15);
    CHECK(nivel_con_luz_hechizo(15) == 15);
}

// 测试：波纹在 -6..6 px 之间，每 100 列重复。
TEST_CASE("Luz: la ola se mueve entre -6 y 6 px y repite cada 100 columnas") {
    for (int fase = 0; fase < 100; fase += 7)
        for (int x = 0; x < 300; ++x) {
            int d = desplazamiento_ola(x, fase);
            CHECK(d >= -6);
            CHECK(d <= 6);
            CHECK(d == desplazamiento_ola(x + 100, fase));
        }
    CHECK(desplazamiento_ola(0, 0) == 0);
    CHECK(desplazamiento_ola(25, 0) >= 5);  // 峰值：sin(pi/2) * AMPLITUD_OLA（6）
}

// 测试：醉酒的晃动在 -3..3 px，每 100 行重复。
TEST_CASE("Luz: el vaivén de la borrachera va de -3 a 3 px y repite cada 100 filas") {
    for (int fase = 0; fase < 100; fase += 9)
        for (int f = 0; f < 300; ++f) {
            int d = desplazamiento_borracho(f, fase);
            CHECK(d >= -3);
            CHECK(d <= 3);
            CHECK(d == desplazamiento_borracho(f + 100, fase));
        }
}

// 测试：按等级与掩码算每格亮度。
TEST_CASE("Luz: brillo por celda según nivel y máscara") {
    CHECK(brillo_lut(15, 0) == 31);
    CHECK(brillo_lut(15, 255) == 31);
    CHECK(brillo_lut(7, 0) == 18);  // 夜间环境
    CHECK(brillo_lut(7, 255) == 31);  // 掩码全满：没有黑暗
    CHECK(brillo_lut(7, 128) > brillo_lut(7, 64));  // 掩码越多越亮
    u8 r, g, b;
    CHECK(tinte_mapa(430, r, g, b));
    CHECK(r == 203);
    CHECK_FALSE(tinte_mapa(1, r, g, b));
}

// 测试：精灵与黑暗精灵的夜视按条件生效。
TEST_CASE("Luz: infravisión de elfo y elfo oscuro según las condiciones") {
    CHECK(modo_vision(2, true, 7, false, false) == Vision::ELFO);
    CHECK(modo_vision(4, true, 7, false, false) == Vision::ELFO_OSCURO);
    CHECK(modo_vision(1, true, 7, false, false) == Vision::NINGUNA);  // 别的职业
    // "/infracon" 关：只有 `S_Ability` 4 = 1 给（职业 4 保留自己的滤镜，其他用精灵的）。
    CHECK(modo_vision(2, true, 7, false, false, false, 0) == Vision::NINGUNA);
    CHECK(modo_vision(1, true, 7, false, false, false, 1) == Vision::ELFO);
    CHECK(modo_vision(4, true, 7, false, false, false, 1) == Vision::ELFO_OSCURO);
    CHECK(modo_vision(1, true, 7, false, false, true, 1) == Vision::NINGUNA);
    CHECK(modo_vision(2, false, 7, false, false) == Vision::NINGUNA);  // 选项关闭
    CHECK(modo_vision(2, true, 15, false, false) == Vision::NINGUNA);  // 白天
    CHECK(modo_vision(2, true, 7, true, false) == Vision::NINGUNA);  // 水下
    CHECK(modo_vision(4, true, 7, false, true) == Vision::NINGUNA);  // 失明
}

// 测试：S_MapID 记录水下模式。
TEST_CASE("Mundo: S_MapID guarda el modo submarino") {
    Mundo m;
    Evento e{};
    e.tipo = Ev::MAPA;
    e.v[0] = 63;
    e.v[1] = 1;
    Evento ev[] = {e};
    aplicar_eventos(m, ev, 1000);
    CHECK(m.mapa == 63);
    CHECK(m.submarino);
    e.v[0] = 0;
    e.v[1] = 0;
    Evento otro[] = {e};
    aplicar_eventos(m, otro, 1000);
    CHECK_FALSE(m.submarino);
}

// 测试：一年中的第几天由游戏时钟算出。
TEST_CASE("Luz: el día del año sale de la hora de juego") {
    const i32 dia = 86400;
    CHECK(dia_del_anio(0) == 0);
    CHECK(dia_del_anio(dia - 1) == 0);
    CHECK(dia_del_anio(31 * dia) == 31);  // 1970 年 2 月 1 日
    CHECK(dia_del_anio(364 * dia) == 364);  // 1970 年 12 月 31 日
    CHECK(dia_del_anio(365 * dia) == 0);  // 1971 年 1 月 1 日
    CHECK(dia_del_anio((730 + 60) * dia) == 60);  // 1972 年 3 月 1 日，闰年
    CHECK(dia_del_anio(125570204) == 357);  // 一个真实的 S_GameTime：1973 年 12 月 24 日
}

// 测试：各对象掩码的半径。
TEST_CASE("Luz: radio de la máscara de cada objeto") {
    CHECK(radio_de_luz(false, 0) == 0);
    CHECK(radio_de_luz(true, 0) == 5);  // S_OwnCharPack 发 0
    CHECK(radio_de_luz(true, 3) == 5);
    CHECK(radio_de_luz(true, 11) == 11);
    CHECK(radio_de_luz(false, 11) == 11);
    CHECK(radio_de_luz(false, 15) == 14);  // source.lmp 的 15 号掩码是空的
}

// 测试：原版的 S_Light 规则。
TEST_CASE("Mundo: reglas de S_Light del original") {
    Mundo m;
    auto poner = [&](ObjId id, int gfx, int luz) {
        Evento e{};
        e.tipo = Ev::PONER_OBJETO;
        e.id = id;
        e.v[OB_GFX] = gfx;
        e.v[OB_LUZ] = luz;
        e.s[0] = "x";
        Evento ev[] = {e};
        aplicar_eventos(m, ev, 1000);
    };
    auto luz = [&](ObjId id, int valor) {
        Evento e{};
        e.tipo = Ev::LUZ;
        e.id = id;
        e.v[0] = valor;
        Evento ev[] = {e};
        aplicar_eventos(m, ev, 1000);
        return static_cast<int>(m.objetos.col<O_LUZ>()[m.objetos.buscar(id)]);
    };
    m.jugador.id = 1;
    poner(1, 100, 0);
    poner(2, 100, 0);
    CHECK(luz(1, 3) == 5);  // 自己的，最小 5
    CHECK(luz(1, 8) == 8);
    CHECK_FALSE(m.jugador.luz_hechizo);
    CHECK(luz(1, 20) == 14);  // LIGHT 法术
    CHECK(m.jugador.luz_hechizo);
    CHECK(luz(1, 13) == 13);
    CHECK_FALSE(m.jugador.luz_hechizo);
    CHECK(luz(2, 3) == 3);  // 其余没有最小值
    CHECK(luz(2, 20) == 5);
    CHECK_FALSE(m.jugador.luz_hechizo);
    poner(3, 0x17ae, 0);  // 带固定光的 gfx
    CHECK(m.objetos.col<O_LUZ>()[m.objetos.buscar(3)] == 14);
}

// 测试：S_Weather 分别记录雪与雨。
TEST_CASE("Mundo: S_Weather guarda la nieve y la lluvia por separado") {
    Mundo m;
    auto clima = [&](int valor) {
        Evento e{};
        e.tipo = Ev::CLIMA;
        e.v[0] = valor;
        Evento ev[] = {e};
        aplicar_eventos(m, ev, 1000);
    };
    clima(0x13);
    clima(0x00);  // 下雨后服务端发的：不是关掉它
    CHECK(m.lluvia == 3);
    CHECK(m.nieve == 0);
    clima(0x02);
    CHECK(m.nieve == 2);
    CHECK(m.lluvia == 3);
    clima(0x00);
    clima(0x10);  // 服务端为转晴发的
    CHECK(m.nieve == 0);
    CHECK(m.lluvia == 0);
    clima(0x14);  // 强度超范围：0
    CHECK(m.lluvia == 0);
}

// 测试：1416.img 上部是蓝的（B 大于 R）。
TEST_CASE("Agua: 1416.img es azul arriba (B mayor que R)") {
    const std::string dir = carpeta_juego();
    if (dir.empty()) return;  // 没有游戏安装
    Recursos rec;
    REQUIRE(rec.abrir(dir));
    ImagenRGBA img;
    REQUIRE(decodificar_img(rec.sprite("1416.img"), img));
    // 中间那列，有颜色的像素（透明是 0）：总体 B 超过 R（0xAABBGGRR）。
    long r = 0, b = 0;
    for (int y = 0; y < img.alto; ++y) {
        const u32 p = img.px[static_cast<size_t>(y) * img.ancho + img.ancho / 2];
        if (!p) continue;
        r += p & 0xFF;
        b += (p >> 16) & 0xFF;
    }
    CHECK(b > r);
}

// 测试：day_phase 在黎明与黄昏切线，夜晚跨过午夜。
TEST_CASE("Luz: day_phase splits the day at dawn and dusk and wraps the night over midnight") {
    const DayPhase noon = day_phase(hm(12), 1);
    CHECK_FALSE(noon.night);
    CHECK(noon.elapsed > 0);
    CHECK(noon.elapsed < noon.length);
    const DayPhase midnight = day_phase(0, 1);
    CHECK(midnight.night);
    CHECK(midnight.elapsed > 0);
    CHECK(midnight.elapsed < midnight.length);
    const DayPhase late = day_phase(hm(23, 59), 1);
    CHECK(late.night);
    CHECK(late.elapsed < midnight.elapsed);  // 夜晚从黄昏开始，所以 23:59 比 00:00 更早属于它
}

// 测试：地图固定效果的半径（原版 .s32 加载器里的表）。
TEST_CASE("Luz: radio de los efectos fijos del mapa (tabla del cargador de .s32 del original)") {
    CHECK(luz_efecto_mapa(3442) == 5);  // 点光范围 5……13
    CHECK(luz_efecto_mapa(3444) == 9);
    CHECK(luz_efecto_mapa(3446) == 13);
    CHECK(luz_efecto_mapa(1886) == 14);  // 火盆
    CHECK(luz_efecto_mapa(1893) == 7);  // 火光一
    CHECK(luz_efecto_mapa(1909) == 5);  // 蒸汽
    CHECK(luz_efecto_mapa(3550) == 11);  // 大火
    CHECK(luz_efecto_mapa(3552) == 8);  // 小火
    CHECK(luz_efecto_mapa(1522) == 13);  // 街灯
    CHECK(luz_efecto_mapa(2196) == 0);  // 范围之外
    CHECK(luz_efecto_mapa(3996) == 0);  // 海草：会绘制但不发光
}
