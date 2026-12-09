// Ogre（gfx 1020；Contaminated Ogre 5687 是它的别名）：死亡动作要解得出来，每个方向的死亡帧要在安装里。没有 `LINEAGE_DIR` 跳过。
#include <doctest/doctest.h>
#include <cstdio>
#include "comun.h"
#include "recursos/pak.h"
#include "recursos/sprites.h"
#include "recursos/tabla_sprites.h"

using namespace lin;

// 测试：Gfx 1020（Ogre）的死亡动作可解析且各帧存在（没有游戏目录时跳过）。
TEST_CASE("Gfx 1020 (Ogre): la acción morir resuelve y sus frames existen" * doctest::skip(carpeta_juego().empty())) {
    TablaSprites t;
    if (!t.cargar_archivo("datos/sprite_table.txt") && !t.cargar_archivo("../../datos/sprite_table.txt")) return;
    Recursos r;
    REQUIRE(r.abrir(carpeta_juego()));
    for (GfxId gfx : {GfxId{1020}, GfxId{5687}}) {
        CAPTURE(gfx);
        const RangoAccion* m = t.accion(gfx, ACC_MORIR);
        REQUIRE(m);
        CHECK(m->cantidad == 7);  
        // 倒下按顺序走文件的帧并停在最后（躺着）。
        for (u32 i = 0; i < m->cantidad; ++i) {
            CHECK(t.frame(m->primer + i).sub == 40);
            CHECK(t.frame(m->primer + i).frame == i);
        }
        const RangoAccion* dano = t.accion(gfx, ACC_DANADO);
        REQUIRE(dano);
        CHECK(dano->cantidad == 3);
        CHECK(t.accion(gfx, ACC_QUIETO) != nullptr);
        CHECK(t.duracion_ms(gfx, ACC_MORIR) > 0);
        for (u8 d = 0; d < 8; ++d)
            for (u32 i = 0; i < m->cantidad; ++i) {
                const FrameAccion& f = t.frame(m->primer + i);
                char n[48];
                std::snprintf(n, sizeof n, "%u-%u.spr", static_cast<unsigned>(t.gfx_archivos(gfx)),
                              static_cast<unsigned>(f.sub + (m->direccional ? d : 0)));
                CAPTURE(n);
                ArchivoSpr spr;
                REQUIRE(spr.abrir(r.sprite(n)));
                CAPTURE(f.frame);
                REQUIRE(f.frame < spr.frames.size());
                CHECK(spr.frames[f.frame].ntiles > 0);
            }
    }
}

// 测试：sprite 表里死亡这一行把起始帧转到末尾。
TEST_CASE("Tabla de sprites: la fila morir gira el frame inicial al final") {
    // 表的行先把文件的最后一帧列出（"8 1 4 40 3 6 40 0 5 40 1 4 40 2 4"）：原样播尸体又起来。走路保留旋转（是循环）。
    const char reg[] = "?48 0 1 4 0 0 3 0 1 3 0 2 3 0 3 3 8 1 4 40 3 6 40 0 5 40 1 4 40 2 4 102 10";
    std::vector<u8> t(reg, reg + sizeof reg - 1);
    TablaSprites s;
    REQUIRE(s.cargar(t));
    const RangoAccion* m = s.accion(0, ACC_MORIR);
    REQUIRE(m);
    REQUIRE(m->cantidad == 4);
    for (u32 i = 0; i < 4; ++i) CHECK(s.frame(m->primer + i).frame == i);
    CHECK(s.frame(m->primer + 3).duracion == 6);
    const RangoAccion* c = s.accion(0, ACC_CAMINAR);
    REQUIRE(c);
    CHECK(s.frame(c->primer).frame == 0);
}
