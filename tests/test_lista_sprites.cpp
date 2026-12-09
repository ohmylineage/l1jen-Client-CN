// 客户端的纯文本精灵表（`TW13032701.txt`、`list.spz`）：读、与 `sprite_table.txt` 合并、对着 `.pak` 验证。用真表的没有它就跳过：`LISTA_SPRITES=<文件>`，或`
// LINEAGE_DIR` 带 `TW13032701.txt` / `list.spz`。（改自 fxd0h 分支。）
#include <doctest/doctest.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include "comun.h"
#include "recursos/pak.h"
#include "recursos/sprites.h"
#include "recursos/tabla_sprites.h"

using namespace lin;

namespace {

// 列表文件的路径。
std::string ruta_lista() {
    if (const char* e = std::getenv("LISTA_SPRITES"); e && *e) return e;
    const std::string j = carpeta_juego();
    if (j.empty()) return {};
    for (const char* rel : {"TW13032701.txt", "list.spz", "spritelist/list.spz"})
        if (std::filesystem::exists(j + rel)) return j + rel;
    return {};
}

// 加载 sprite 表。
bool cargar_tabla(TablaSprites& t) {
    return t.cargar_archivo("datos/sprite_table.txt") || t.cargar_archivo("../../datos/sprite_table.txt");
}

// 按资源建一个帧计数器。
ContadorFrames contador_de(const Recursos& rec) {
    return [&rec](GfxId g, u16 sub) {
        char n[32];
        std::snprintf(n, sizeof n, "%u-%u.spr", g, sub);
        return contar_frames_spr(rec.sprite(n));
    };
}

}  // 匿名命名空间结束

// 测试：客户端表里的动作、属性、粘连后缀与同一行的条目。
TEST_CASE("tabla del cliente: acciones, atributos, sufijos pegados y entradas en una línea") {
    TablaSprites t;
    ResumenLista r;
    const char* txt =
        "12414 0 41211\n"
        "#7 8=5 primero\n"
        "\t0.walk(1 2,0.0:2 0.1:3<478<479)\n"
        "\t3.breath(1 10.8.9:4 8.0:4)\n"  // 有些行里逗号写成了 '.'
        "\t8.death(1 3,40.2:5 40.0:5[191 40.1:5)\n"
        "\t101.shadow(9)\n\t102.type(10)\n\t113.morph(5000)\n"
        "#8 1 misma linea 0.walk(1 1,0.0:2!) 110.framerate(12) 1.attack(1 1,8.0:3]77)\n"
        "#9 1 solo atributos\n\t102.type(0)\n\t100.see(1 0 -2 4 0)\n";
    CHECK(t.fusionar_lista(txt, r));
    CHECK(r.nuevos == 2);
    CHECK(r.atributos == 1);  // #9：只有类型，因为空表里没有它
    CHECK(t.tipo(9) == 0);
    // 属性 100：x 以半格（0..4 → 格 0..2），y 以格（−2..0），相对对象。
    CHECK(t.dentro_transparencia(9, 0, -2));
    CHECK(t.dentro_transparencia(9, 2, 0));
    CHECK_FALSE(t.dentro_transparencia(9, 3, 0));
    CHECK_FALSE(t.dentro_transparencia(9, 0, 1));
    CHECK_FALSE(t.tiene_transparencia(7));
    CHECK(t.gfx_archivos(7) == 5);
    CHECK(t.sombra(7) == 9);
    CHECK(t.tipo(7) == 10);
    CHECK(t.morfo(7) == 5000);
    CHECK(t.morfo(8) == 0);
    const RangoAccion* w = t.accion(7, ACC_CAMINAR);
    REQUIRE(w);
    CHECK(w->cantidad == 2);
    CHECK(t.frame(w->primer + 1).n_sonidos == 2);  // "<478<479"：两个都保留，每次显示随机选一个
    CHECK(t.frame(w->primer + 1).sonido == 478);
    CHECK(t.frame(w->primer + 1).sonido_mas[0] == 479);
    CHECK(t.frame(w->primer + 1).modo_sonido[0] == SONIDO_SOLAPA);
    const RangoAccion* b = t.accion(7, ACC_QUIETO);
    REQUIRE(b);
    CHECK(b->cantidad == 2);
    CHECK(t.frame(b->primer).sub == 8);
    CHECK(t.frame(b->primer).frame == 9);
    const RangoAccion* m = t.accion(7, ACC_MORIR);
    REQUIRE(m);
    CHECK(t.frame(m->primer).frame == 0);  // 死亡从 0 到 n-1，最后停在尸体
    CHECK(t.frame(m->primer + 2).frame == 2);
    REQUIRE(t.accion(8, ACC_CAMINAR));
    CHECK(t.frame(t.accion(8, ACC_CAMINAR)->primer).impacto);
    REQUIRE(t.accion(8, ACC_ATACAR));
    CHECK(t.accion(8, ACC_ATACAR)->velocidad == 12);
    CHECK(t.accion(9, ACC_CAMINAR) == nullptr);
}

// 测试：给了计数器后，去掉不存在的帧与别名。
TEST_CASE("tabla del cliente: con un contador, se quitan los frames y alias que no están en los .pak") {
    TablaSprites t;
    ResumenLista r;
    // gfx 20 指向 30 的文件，那些不存在：回到自己的。它的动作用帧 0 与 5，而 20-0.spr 有 3 张图：只剩 0。gfx 21 没文件：跳过。
    const char* txt = "#20 1=30 a\n\t0.walk(0 2,0.0:2 0.5:2)\n#21 1 b\n\t0.walk(0 1,0.0:2)\n";
    const ContadorFrames contador = [](GfxId g, u16 sub) { return g == 20 && sub == 0 ? 3u : 0u; };
    CHECK(t.fusionar_lista(txt, r, &contador));
    CHECK(r.nuevos == 1);
    CHECK(r.recortados == 1);
    CHECK(t.gfx_archivos(20) == 20);
    REQUIRE(t.accion(20, ACC_CAMINAR));
    CHECK(t.accion(20, ACC_CAMINAR)->cantidad == 1);
    CHECK(t.accion(21, ACC_CAMINAR) == nullptr);
}

// 测试：已在 sprite_table.txt 里的 gfx 保留自己的数据。
TEST_CASE("tabla del cliente: los gfx que ya estaban en sprite_table.txt conservan sus filas" *
          doctest::skip(ruta_lista().empty())) {
    TablaSprites antes, despues;
    REQUIRE(cargar_tabla(antes));
    REQUIRE(cargar_tabla(despues));
    ResumenLista r;
    REQUIRE(despues.fusionar_lista_archivo(ruta_lista(), r));
    MESSAGE("tabla del cliente: " << r.nuevos << " nuevos, " << r.atributos << " solo atributos, " << r.reemplazados
                                  << " ya estaban, " << r.omitidos << " omitidos");
    for (GfxId gfx : {GfxId{1020}, GfxId{61}, GfxId{1112}}) {
        CAPTURE(gfx);
        for (u32 a = 0; a < 256; ++a) {
            const RangoAccion *x = antes.accion(gfx, static_cast<u8>(a)), *y = despues.accion(gfx, static_cast<u8>(a));
            REQUIRE((x == nullptr) == (y == nullptr));
            if (x) CHECK(x->cantidad == y->cantidad);
        }
    }
}

// 测试：用 .pak 校验，每个新帧都真实存在（没有游戏目录时跳过）。
TEST_CASE("tabla del cliente: validada contra los .pak, cada frame nuevo existe" *
          doctest::skip(ruta_lista().empty() || carpeta_juego().empty())) {
    Recursos rec;
    REQUIRE(rec.abrir(carpeta_juego()));
    const ContadorFrames contador = contador_de(rec);
    TablaSprites t;
    REQUIRE(cargar_tabla(t));
    const size_t antes = t.cantidad_gfx();
    ResumenLista r;
    REQUIRE(t.fusionar_lista_archivo(ruta_lista(), r, &contador));
    MESSAGE("nuevos " << r.nuevos << ", sin archivo o redirigidos " << r.sin_archivo << ", con frames quitados " << r.recortados);
    CHECK(r.nuevos > 1000);
    // Young gilian（8913）：`sprite_table.txt` 里没有，现在会走。
    const RangoAccion* w = t.accion(8913, ACC_CAMINAR);
    REQUIRE(w);
    CHECK(w->cantidad > 1);
    u32 malos = 0;
    for (GfxId g = static_cast<GfxId>(antes); g < t.cantidad_gfx(); ++g)
        for (u32 id = 0; id < 256; ++id)
            if (const RangoAccion* x = t.accion(g, static_cast<u8>(id)))
                for (u32 i = 0; i < x->cantidad; ++i) {
                    const FrameAccion& f = t.frame(x->primer + i);
                    const u32 c = contador(t.gfx_archivos(g), f.sub);
                    if (c > 0 && f.frame >= c) ++malos;
                }
    CHECK(malos == 0);
}
