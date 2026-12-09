#include <doctest/doctest.h>
#include "comun.h"
#include "mundo/mundo.h"
#include "proto/comandos.h"
#include "proto/decodificar.h"

using namespace lin;

// 测试：JP 3.63c 的 opcode 表往返。
TEST_CASE("Opcodes JP 3.63c: ida y vuelta de la tabla") {
    TablaOpcodes t;
    REQUIRE(tabla_opcodes("jp363", t));
    CHECK(t.srv(161) == Srv::INITPACKET);
    CHECK(t.srv(122) == Srv::MOVEOBJECT);
    CHECK(t.cli(Cli::MOVECHAR) == 95);
    CHECK(t.cli(Cli::LOGINPACKET) == 57);
    CHECK_FALSE(tabla_opcodes("inexistente", t));
}

// 测试：写入器补到 4 的倍数，以及 C_AuthLogin 的格式。
TEST_CASE("Escritor: relleno a múltiplo de 4 y formato de C_AuthLogin") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Escritor e = cmd::login(t, "ab", "c");
    Bytes b = e.cuerpo();
    REQUIRE(b.size() == 8);
    const u8 esperado[8] = {57, 'a', 'b', 0, 'c', 0, 0, 0};
    CHECK(std::memcmp(b.data(), esperado, 8) == 0);
    CHECK(cmd::lista_personajes(t).cuerpo().size() == 4);
}

// 测试：S_MoveCharPacket 带上一位置。
TEST_CASE("Decodificar: S_MoveCharPacket lleva la posición anterior") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    // id 0x10、x 100、y 200、方向 3（x+1、y+1）
    const u8 p[] = {122, 0x10, 0, 0, 0, 100, 0, 200, 0, 3, 129, 0, 0, 0, 0};
    Arena arena(1024);
    std::vector<Evento> ev;
    REQUIRE(decodificar({p, sizeof p}, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::MOVER_OBJETO);
    CHECK(ev[0].id == 0x10);
    CHECK(ev[0].v[0] == 101);
    CHECK(ev[0].v[1] == 201);
}

TEST_CASE("Decodificar: S_OwnCharAttrDef lee la CA como el original (byte >= 0x28 es negativo)") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    auto ca = [&](u8 byte) {
        const u8 p[] = {15, byte, 1, 2, 3, 4};  // jp363 协议里 15 = OWNCHARATTRDEF
        Arena arena(1024);
        std::vector<Evento> ev;
        REQUIRE(decodificar({p, sizeof p}, t, arena, ev));
        REQUIRE(ev.size() == 1);
        REQUIRE(ev[0].tipo == Ev::DEFENSA);
        return ev[0].v[DF_CA];
    };
    CHECK(ca(0xFA) == -6);
    CHECK(ca(10) == 10);
    CHECK(ca(0x27) == 39);
    CHECK(ca(0x28) == 40 - 256);  // 原版把 0x28..0x7f 这一圈映射到 -216..-129
    CHECK(ca(0x7f) == 127 - 256);
    CHECK(ca(0x80) == -128);
}

// 测试：S_CharPacks 与截断的包。
TEST_CASE("Decodificar: S_CharPacks y paquete truncado") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    std::vector<u8> p = {184, 'Z', 'e', 0, 0, 1, 0, 0x10, 0, 14, 0, 2, 0, 10, 1, 21, 10, 10, 11, 13, 10, 0, 0, 0, 0, 0, 0};
    Arena arena(1024);
    std::vector<Evento> ev;
    REQUIRE(decodificar(p, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::PERSONAJE);
    CHECK(ev[0].s[0] == "Ze");
    CHECK(ev[0].v[PJ_CLASE] == 1);
    CHECK(ev[0].v[PJ_HP] == 14);
    CHECK(ev[0].v[PJ_FUE] == 21);
    ev.clear();
    std::vector<u8> corto = {145, 1, 2};  // OWNCHARSTATUS 被截断
    CHECK_FALSE(decodificar(corto, t, arena, ev));
    CHECK(ev.empty());
}

// 测试：S_NPCPack 与 S_PinkName 的等级。
TEST_CASE("Decodificar: nivel de S_NPCPack y S_PinkName") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(1024);
    std::vector<Evento> ev;
    // `S_NPCPack`：h x、h y、d id、h gfx、c 状态、c 方向、c 光、c 速度、d exp、h 阵营、s "$1"、s ""、c flags、d 0、s、s、c 0、c HP（0xFF）、c 0、c
    //  等级 25、c 0、c 0xFF、c 0xFF。
    const u8 n[] = {3,    0x10, 0x80, 0x20, 0x80, 0x30, 0, 0, 0, 49, 0, 0, 2, 0, 0, 5,    0, 0, 0, 0, 0,
                    '$',  '1',  0,    0,    0,    0,    0, 0, 0, 0, 0,  0, 0xFF, 0, 25, 0, 0xFF, 0xFF};
    REQUIRE(decodificar({n, sizeof n}, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::PONER_OBJETO);
    CHECK(ev[0].v[OB_GFX] == 49);
    CHECK(ev[0].v[OB_NIVEL] == 25);
    CHECK(ev[0].v[OB_MASCOTA] == 0);
    // `S_PetPack`：主人的名字在血盟之后的第二段文本里（NPC 与角色那里是空的）。
    ev.clear();
    const u8 m[] = {3,  // opcode S_CharPack
                    0x10, 0x80,  // h x
                    0x20, 0x80,  // h y
                    1, 0, 0, 0,  // d id
                    0x30, 0,  // h gfx
                    0, 0, 0, 0,  // c 状态、方向、光、速度
                    0, 0, 0, 0,  // d 经验
                    0, 0,  // h 阵营
                    'P', 'e', 't', 0,  // s 名字
                    0,  // s 头衔
                    0,  // c 标志
                    0, 0, 0, 0,  // d 血盟
                    0,  // s null（血盟）
                    'D', 'u', 'e', 'n', 'o', 0,  // s 主人
                    0, 0x50, 0, 9, 0, 0xFF, 0xFF};  // c 0，c HP 80，c 0，c 9 级，c 0，c 0xFF，c 0xFF
    REQUIRE(decodificar({m, sizeof m}, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].v[OB_MASCOTA] == 1);
    CHECK(ev[0].s[1] == "Dueno's");
    CHECK(ev[0].v[OB_HP] == 0x50);
    // `S_PinkName`：d id、d 180 秒。
    ev.clear();
    const u8 r[] = {252, 0x30, 0, 0, 0, 180, 0, 0, 0};
    REQUIRE(decodificar({r, sizeof r}, t, arena, ev));
    CHECK(ev[0].tipo == Ev::NOMBRE_ROSA);
    CHECK(ev[0].id == 0x30);
    CHECK(ev[0].v[0] == 180);
}

// 测试：S_CharReset、S_Liquor、伊娃祝福与 S_Ability。
TEST_CASE("Decodificar: S_CharReset (reiniciar atributos), S_Liquor, Bless of Eva y S_Ability") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(1024);
    std::vector<Evento> ev;
    auto igual = [](Escritor w, std::vector<u8> esperado) {
        REQUIRE(w.cuerpo().size() >= esperado.size());
        CHECK(std::memcmp(w.cuerpo().data(), esperado.data(), esperado.size()) == 0);
    };
    auto uno = [&](std::vector<u8> p) {
        ev.clear();
        REQUIRE(decodificar(p, t, arena, ev));
        REQUIRE(ev.size() == 1);
        return ev[0];
    };
    // 与宠物菜单同一个 opcode（33）：1 开始（法师：hp 12、mp 6、ac 10、最高等级 30）。
    Evento e = uno({33, 1, 12, 0, 6, 0, 10, 30});
    CHECK(e.tipo == Ev::REINICIO);
    CHECK(e.v[RE_TIPO] == 1);
    CHECK(e.v[RE_HP] == 12);
    CHECK(e.v[RE_MAX] == 30);
    // 2：30 级里的第 11 级、hp 80、mp 40、ac 9、属性 8 18 18 7 12 12。
    e = uno({33, 2, 11, 30, 80, 0, 40, 0, 9, 0, 8, 18, 18, 7, 12, 12});
    CHECK(e.v[RE_NIVEL] == 11);
    CHECK(e.v[RE_FUE + 1] == 18);  // 智力
    CHECK(e.v[RE_FUE + 5] == 12);  // 魅力
    e = uno({33, 3, 4});
    CHECK(e.v[RE_PUNTOS] == 4);
    ev.clear();
    std::vector<u8> otro = {33, 0x55, 1};  // 既不是宠物（0x0c）也不是重置：忽略
    REQUIRE(decodificar(otro, t, arena, ev));
    CHECK(ev.empty());
    igual(cmd::reinicio(t, 1, {8, 18, 18, 7, 12, 12}), {236, 1, 8, 18, 18, 7, 12, 12});
    igual(cmd::reinicio(t, 2, {8, 2}), {236, 2, 8, 2});
    e = uno({31, 5, 0, 0, 0, 8});
    CHECK(e.tipo == Ev::LICOR);
    CHECK(e.v[0] == 8);
    e = uno({12, 5, 0, 0, 0, 0x58, 0x02});
    CHECK(e.v[IE_CLASE] == IE_EVA);
    CHECK(e.v[IE_SEG] == 600);
    e = uno({116, 1, 1, 2, 0, 0});
    CHECK(e.tipo == Ev::ANILLO);
    CHECK(e.v[1] == 1);
}

// 测试：分组与封锁（S_PacketBox）、S_Sound 及其命令。
TEST_CASE("Decodificar: grupo y bloqueados (S_PacketBox), S_Sound y sus comandos") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(1024);
    std::vector<Evento> ev;
    auto igual = [](Escritor w, std::vector<u8> esperado) {
        REQUIRE(w.cuerpo().size() >= esperado.size());
        CHECK(std::memcmp(w.cuerpo().data(), esperado.data(), esperado.size()) == 0);
    };
    // 104：除队长外一个成员（"A"，100 %）与 "B"（0 %）。
    std::vector<u8> lista = {40, 104, 1, 1, 0, 0, 0, 'A', 0, 100, 4, 0, 0, 0, 1, 0, 2, 0,
                             2, 0, 0, 0, 'B', 0, 0, 4, 0, 0, 0, 1, 0, 2, 0, 0};
    REQUIRE(decodificar(lista, t, arena, ev));
    REQUIRE(ev.size() == 3);
    CHECK(ev[0].v[GR_TIPO] == GR_VACIAR);
    CHECK(ev[1].id == 1);
    CHECK(ev[1].s[0] == "A");
    CHECK(ev[1].v[GR_LIDER] == 1);
    CHECK(ev[1].v[GR_HP] == 100);
    CHECK(ev[2].s[0] == "B");
    CHECK(ev[2].v[GR_LIDER] == 0);
    // 105：新成员，无血量。
    ev.clear();
    std::vector<u8> nuevo = {40, 105, 3, 0, 0, 0, 'C', 0, 4, 0, 0, 0, 1, 0, 2, 0};
    REQUIRE(decodificar(nuevo, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].s[0] == "C");
    CHECK(ev[0].v[GR_HP] == 0xFF);
    // 106：新队长，后面跟位置（110）。
    ev.clear();
    std::vector<u8> lider = {40, 106, 3, 0, 0, 0, 0, 0, 1, 3, 0, 0, 0, 4, 0, 0, 0, 1, 0, 2, 0, 0};
    REQUIRE(decodificar(lider, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].v[GR_TIPO] == GR_LIDER_NUEVO);
    CHECK(ev[0].id == 3);
    // 17：屏蔽列表；19：移除了一个。
    ev.clear();
    std::vector<u8> bloq = {40, 17, 2, 'X', 0, 'Y', 0};
    REQUIRE(decodificar(bloq, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[1].s[0] == "Y");
    ev.clear();
    std::vector<u8> quitado = {40, 19, 'X', 0};
    REQUIRE(decodificar(quitado, t, arena, ev));
    CHECK(ev[0].tipo == Ev::BLOQUEADO);
    CHECK(ev[0].v[0] == 0);
    // 重量照旧（同一个包的另一个子类型）。
    ev.clear();
    std::vector<u8> peso = {40, 10, 120};
    REQUIRE(decodificar(peso, t, arena, ev));
    CHECK(ev[0].tipo == Ev::PESO);
    // `S_Sound`：c 重复、h 声音。
    ev.clear();
    std::vector<u8> son = {84, 0, 0xb5, 0x01};
    REQUIRE(decodificar(son, t, arena, ev));
    CHECK(ev[0].tipo == Ev::SONIDO);
    CHECK(ev[0].v[0] == 437);
    igual(cmd::bloquear(t, "X"), {101, 'X', 0});
    igual(cmd::amigos(t), {60});
    igual(cmd::amigo(t, true, "Y"), {99, 'Y', 0});
    igual(cmd::amigo(t, false, "Y"), {211, 'Y', 0});
    igual(cmd::grupo_chat(t, 0, "Z"), {113, 0, 'Z', 0});
    igual(cmd::grupo_chat(t, 2), {113, 2});
}

// 测试：玩家商店的 S_DoActionShop、S_PrivateShop 与命令。
TEST_CASE("Tienda de jugadores: S_DoActionShop, S_PrivateShop y comandos") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(1024);
    std::vector<Evento> ev;
    auto igual = [](Escritor w, std::vector<u8> esperado) {
        REQUIRE(w.cuerpo().size() >= esperado.size());
        CHECK(std::memcmp(w.cuerpo().data(), esperado.data(), esperado.size()) == 0);
    };
    // 带动作 70 与标题的 `S_DoActionGFX`。
    std::vector<u8> sentado = {218, 5, 0, 0, 0, 70, 'V', 'e', 'n', 'd', 'o', 0};
    REQUIRE(decodificar(sentado, t, arena, ev));
    CHECK(ev[0].tipo == Ev::ACCION_OBJETO);
    CHECK(ev[0].v[0] == 70);
    CHECK(ev[0].s[0] == "Vendo");
    // `S_PrivateShop` 类型 0：一行（顺序 0、祝福 1、gfx 34、3 个 500、"$1"、0）。
    ev.clear();
    std::vector<u8> vende = {190, 0, 5, 0, 0, 0, 1, 0, 0, 1, 34, 0, 3, 0, 0, 0, 0xf4, 1, 0, 0, '$', '1', 0, 0};
    REQUIRE(decodificar(vende, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[0].tipo == Ev::TIENDA);
    CHECK(ev[0].id == 5);
    CHECK(ev[1].v[TP_GFX] == 34);
    CHECK(ev[1].v[TP_CANTIDAD] == 3);
    CHECK(ev[1].v[TP_PRECIO] == 500);
    CHECK(ev[1].s[0] == "$1");
    // 类型 1：（顺序 2、自己的物品 9、4 个 100）。
    ev.clear();
    std::vector<u8> compra = {190, 1, 5, 0, 0, 0, 1, 0, 2, 9, 0, 0, 0, 4, 0, 0, 0, 100, 0, 0, 0};
    REQUIRE(decodificar(compra, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[1].v[TP_ORDEN] == 2);
    CHECK(ev[1].v[TP_ITEM] == 9);
    const cmd::LineaTienda venta[] = {{9, 500, 3}};
    igual(cmd::abrir_tienda(t, venta, "Vendo"), {16, 0, 1, 0, 9, 0, 0, 0, 0xf4, 1, 0, 0, 3, 0, 0, 0, 0, 0, 'V', 'e', 'n', 'd', 'o', 0});
    igual(cmd::cerrar_tienda(t), {16, 1});
    igual(cmd::ver_tienda(t, 1, 5), {193, 1, 5, 0, 0, 0});
    igual(cmd::vender_a_tienda(t, 5, 9, 2, 3), {40, 5, 0, 0, 0, 1, 1, 0, 9, 0, 0, 0, 2, 0, 0, 3});
}

// 测试：布告栏与邮件的 S_Board、S_BoardRead、S_Mail 与命令。
TEST_CASE("Tablón y correo: S_Board, S_BoardRead, S_Mail y comandos") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(2048);
    std::vector<Evento> ev;
    auto igual = [](Escritor w, std::vector<u8> esperado) {
        REQUIRE(w.cuerpo().size() >= esperado.size());
        CHECK(std::memcmp(w.cuerpo().data(), esperado.data(), esperado.size()) == 0);
    };
    // 第一页：c 0、d 布告栏 7、d 0x7FFFFFFF、c 1、c 0、h 300、（d 3、"Ana"、"1/2"、"Hola"）。
    std::vector<u8> pag = {64, 0, 7, 0, 0, 0, 0xff, 0xff, 0xff, 0x7f, 1, 0, 0x2c, 1,
                           3, 0, 0, 0, 'A', 'n', 'a', 0, '1', '/', '2', 0, 'H', 'o', 'l', 'a', 0};
    REQUIRE(decodificar(pag, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[0].tipo == Ev::TABLON);
    CHECK(ev[0].id == 7);
    CHECK(ev[1].id == 3);
    CHECK(ev[1].s[0] == "Ana  1/2");
    CHECK(ev[1].s[1] == "Hola");
    // 下一页：没有 c 0 与 h 300。
    ev.clear();
    std::vector<u8> sig = {64, 0, 7, 0, 0, 0, 3, 0, 0, 0, 1, 2, 0, 0, 0, 'B', 0, 'd', 0, 'T', 0};
    REQUIRE(decodificar(sig, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[1].id == 2);
    ev.clear();
    std::vector<u8> leer = {56, 3, 0, 0, 0, 'A', 'n', 'a', 0, 'H', 'o', 'l', 'a', 0, '1', '/', '2', 0, 'x', 'y', 0};
    REQUIRE(decodificar(leer, t, arena, ev));
    CHECK(ev[0].tipo == Ev::TABLON_LEER);
    CHECK(ev[0].s[0] == "Ana  1/2  Hola");
    CHECK(ev[0].s[1] == "xy");
    // `S_Mail` 列表：类型 0，一封信（d 9、已读 0、日期、收到、"Ana"、UTF-16 的主题 "Hi"）。
    ev.clear();
    std::vector<u8> lista = {1, 0, 1, 0, 9, 0, 0, 0, 0, 1, 0, 0, 0, 0, 'A', 'n', 'a', 0, 'H', 0, 'i', 0, 0, 0};
    REQUIRE(decodificar(lista, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[1].id == 9);
    CHECK(ev[1].s[0] == "Ana");
    CHECK(ev[1].s[1] == "Hi");
    // l1j-en classic（s3ep1）的列表：d id、c 已读、c 年、c 月、c 日、s 发送者、主题；以及只有 0x20 的回复（收件箱已满）。
    TablaOpcodes t2;
    tabla_opcodes("s3ep1", t2);
    ev.clear();
    std::vector<u8> lista2 = {127, 0, 1, 0, 9, 0, 0, 0, 0, 26, 11, 20, 'A', 'n', 'a', 0, 'H', 0, 'i', 0, 0, 0};
    REQUIRE(decodificar(lista2, t2, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[1].id == 9);
    CHECK(ev[1].v[CO_FECHA] == 1795176000);
    CHECK(ev[1].s[0] == "Ana");
    CHECK(ev[1].s[1] == "Hi");
    ev.clear();
    std::vector<u8> lleno = {127, 0x20};
    REQUIRE(decodificar(lleno, t2, arena, ev));
    CHECK(ev[0].v[CO_OK] == 0);
    // 信正文（0x10）与新信提醒（0x50）。
    ev.clear();
    std::vector<u8> texto = {1, 0x10, 9, 0, 0, 0, 'o', 0, 'k', 0, 0, 0};
    REQUIRE(decodificar(texto, t, arena, ev));
    CHECK(ev[0].v[CO_TIPO] == 0x10);
    CHECK(ev[0].s[1] == "ok");
    ev.clear();
    std::vector<u8> nueva = {1, 0x50, 9, 0, 0, 0, 0, 'A', 'n', 'a', 0, 'H', 0, 'i', 0, 0, 0};
    REQUIRE(decodificar(nueva, t, arena, ev));
    CHECK(ev[0].v[CO_TIPO] == 0x50);
    CHECK(ev[0].v[CO_ENVIADA] == 0);
    CHECK(ev[0].s[0] == "Ana");
    igual(cmd::tablon(t, Cli::BOARD, 7), {73, 7, 0, 0, 0});
    igual(cmd::tablon(t, Cli::BOARDREAD, 7, 3), {59, 7, 0, 0, 0, 3, 0, 0, 0});
    igual(cmd::escribir_tablon(t, 7, "T", "x"), {14, 7, 0, 0, 0, 'T', 0, 'x', 0});
    igual(cmd::correo(t, 0), {22, 0});
    igual(cmd::correo(t, 0x10, 9), {22, 0x10, 9, 0, 0, 0});
    igual(cmd::escribir_correo(t, false, "Ana", "Hi", "x"), {22, 0x20, 0, 0, 'A', 'n', 'a', 0, 'H', 0, 'i', 0, 0, 0, 'x', 0, 0, 0});
}

// 测试：S_AttackPacket、S_HpMeter、C_Attack 与 C_Restart。
TEST_CASE("Combate: S_AttackPacket, S_HpMeter, C_Attack y C_Restart") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(1024);
    std::vector<Evento> ev;
    // `S_AttackPacket`：动作 1、攻击者 0x10、目标 0x20、命中 1、方向 3，再加 5 字节。
    const u8 a[] = {142, 1, 0x10, 0, 0, 0, 0x20, 0, 0, 0, 1, 0, 3, 0, 0, 0, 0, 0};
    REQUIRE(decodificar({a, sizeof a}, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::ATAQUE);
    CHECK(ev[0].id == 0x10);
    CHECK(ev[0].v[AT_OBJETIVO] == 0x20);
    CHECK(ev[0].v[AT_ACCION] == 1);
    CHECK(ev[0].v[AT_GOLPE] == 1);
    CHECK(ev[0].v[AT_DIR] == 3);
    ev.clear();
    const u8 h[] = {128, 0x20, 0, 0, 0, 55};
    REQUIRE(decodificar({h, sizeof h}, t, arena, ev));
    CHECK(ev[0].tipo == Ev::HP_OBJETO);
    CHECK(ev[0].v[0] == 55);

    Escritor e = cmd::atacar(t, 0x20, 32691, 32864);
    Bytes b = e.cuerpo();
    const u8 esperado[] = {68, 0x20, 0, 0, 0, 0xB3, 0x7F, 0x60, 0x80, 0, 0, 0};
    REQUIRE(b.size() == sizeof esperado);
    CHECK(std::memcmp(b.data(), esperado, sizeof esperado) == 0);
    Escritor r = cmd::reiniciar(t);
    CHECK(r.cuerpo()[0] == 71);
}

namespace {
// `S_InvList` / `S_AddItem` 格式的物品。
void poner_item(std::vector<u8>& p, u32 id, u8 uso, u16 gfx, u32 cantidad, const char* nombre) {
    auto d = [&](u32 v) { for (int i = 0; i < 4; ++i) p.push_back(static_cast<u8>(v >> (8 * i))); };
    d(id);
    p.insert(p.end(), {0, 0, uso, 0, static_cast<u8>(gfx), static_cast<u8>(gfx >> 8), 0});
    d(cantidad);
    p.push_back(1);
    for (const char* c = nombre; *c; ++c) p.push_back(static_cast<u8>(*c));
    p.push_back(0);
    p.insert(p.end(), {2, 0xAA, 0xBB});  // 2 字节属性
    p.insert(p.end(), {10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
}
}  // 匿名命名空间结束

// 测试：S_InvList（多事件）、S_AddItem、S_ItemAmount 与命令。
TEST_CASE("Ítems: S_InvList (varios eventos), S_AddItem, S_ItemAmount y comandos") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(4096);
    std::vector<Evento> ev;
    std::vector<u8> p = {180, 2};
    poner_item(p, 0x11, 1, 34, 1, "$1 ($9)");
    poner_item(p, 0x22, 59, 80, 5, "$2");
    REQUIRE(decodificar(p, t, arena, ev));
    REQUIRE(ev.size() == 3);
    CHECK(ev[0].tipo == Ev::INVENTARIO_VACIAR);
    CHECK(ev[1].tipo == Ev::ITEM);
    CHECK(ev[1].id == 0x11);
    CHECK(ev[1].v[IT_GFX] == 34);
    CHECK(ev[1].s[0] == "$1 ($9)");
    CHECK(ev[1].s[1] == std::string_view("\xAA\xBB", 2));  // 各属性
    CHECK(ev[2].id == 0x22);
    CHECK(ev[2].v[IT_USO] == 59);
    CHECK(ev[2].v[IT_CANTIDAD] == 5);

    ev.clear();
    p = {63};
    poner_item(p, 0x33, 0, 5, 1000, "$4");
    REQUIRE(decodificar(p, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::ITEM);
    CHECK(ev[0].v[IT_CANTIDAD] == 1000);

    ev.clear();
    std::vector<u8> c = {127, 0x22, 0, 0, 0, '$', '2', 0, 4, 0, 0, 0, 0};
    REQUIRE(decodificar(c, t, arena, ev));
    CHECK(ev[0].tipo == Ev::ITEM_CANTIDAD);
    CHECK(ev[0].v[IT_CANTIDAD] == 4);
    CHECK(ev[0].s[1].empty());  // 未鉴定

    // 已鉴定物品的 `S_ItemStatus`（与 `S_ItemAmount` 同一个编号）：带属性。
    ev.clear();
    c = {127, 0x22, 0, 0, 0, '$', '2', 0, 1, 0, 0, 0, 3, 19, 2, 11};
    REQUIRE(decodificar(c, t, arena, ev));
    CHECK(ev[0].s[1] == std::string_view("\x13\x02\x0b", 3));

    // `S_IdentifyDesc`：h 说明，然后同 `S_ServerMessage`（h 135、c 2、名字、防御）。
    ev.clear();
    std::vector<u8> id = {43, 0x10, 0, 135, 0, 2, '$', '3', 0, '2', '+', '1', 0};
    REQUIRE(decodificar(id, t, arena, ev));
    CHECK(ev[0].tipo == Ev::MENSAJE_SERVIDOR);
    CHECK(ev[0].v[MS_ID] == 135);
    CHECK(ev[0].s[1] == "2+1");

    Escritor u = cmd::usar_item(t, 0x22);
    Bytes bu = u.cuerpo();
    const u8 eu[] = {44, 0x22, 0, 0, 0, 0, 0, 0};
    REQUIRE(bu.size() == sizeof eu);
    CHECK(std::memcmp(bu.data(), eu, sizeof eu) == 0);
    Escritor r = cmd::recoger(t, 1, 2, 0x33, 1000);
    Bytes br = r.cuerpo();
    const u8 er[] = {188, 1, 0, 2, 0, 0x33, 0, 0, 0, 0xE8, 0x03, 0, 0, 0, 0, 0};
    REQUIRE(br.size() == sizeof er);
    CHECK(std::memcmp(br.data(), er, sizeof er) == 0);
    CHECK(cmd::soltar(t, 1, 2, 0x33, 1).cuerpo()[0] == 54);
}

// 测试：提问、交易、称号、徽章、血盟页面与命令。
TEST_CASE("Social: preguntas, intercambio, título, emblema, página del clan y comandos") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(4096);
    std::vector<Evento> ev;
    std::vector<u8> p = {155, 0, 0, 7, 0, 0, 0, 0xB9, 0x03, 'C', 'h', 'a', 'r', 'l', 'a', 0};
    REQUIRE(decodificar(p, t, arena, ev));
    CHECK(ev[0].tipo == Ev::PREGUNTA);
    CHECK(ev[0].v[PR_NUMERO] == 7);
    CHECK(ev[0].v[PR_TIPO] == 953);
    CHECK(ev[0].s[0] == "Charla");

    ev.clear();
    p = {77, 'P', 'r', 'u', 'e', 'b', 'a', 0};
    REQUIRE(decodificar(p, t, arena, ev));
    CHECK(ev[0].tipo == Ev::INTERCAMBIO_ABRIR);
    CHECK(ev[0].s[0] == "Prueba");
    ev.clear();
    p = {86, 1, 0x2C, 0x01, '$', '2', '3', '4', 0, 1, 0};
    REQUIRE(decodificar(p, t, arena, ev));
    CHECK(ev[0].tipo == Ev::INTERCAMBIO_ITEM);
    CHECK(ev[0].v[IN_LADO] == 1);
    CHECK(ev[0].v[IN_GFX] == 300);
    CHECK(ev[0].s[0] == "$234");
    CHECK(ev[0].v[IN_BENDICION] == 1);
    ev.clear();
    p = {239, 1};
    REQUIRE(decodificar(p, t, arena, ev));
    CHECK(ev[0].tipo == Ev::INTERCAMBIO_FIN);
    CHECK(ev[0].v[IN_CANCELADO] == 1);

    ev.clear();
    p = {202, 0x10, 0, 0, 0, 'J', 'e', 'f', 'e', 0};
    REQUIRE(decodificar(p, t, arena, ev));
    CHECK(ev[0].tipo == Ev::TITULO);
    CHECK(ev[0].id == 0x10);
    CHECK(ev[0].s[0] == "Jefe");

    ev.clear();
    p = {50, 0x20, 0, 0, 0};
    for (size_t i = 0; i < BYTES_EMBLEMA; ++i) p.push_back(static_cast<u8>(i));
    p.insert(p.end(), {0, 0, 0});
    REQUIRE(decodificar(p, t, arena, ev));
    CHECK(ev[0].tipo == Ev::EMBLEMA);
    CHECK(ev[0].id == 0x20);
    REQUIRE(ev[0].s[0].size() == BYTES_EMBLEMA);
    CHECK(static_cast<u8>(ev[0].s[0][383]) == 383 % 256);

    // `S_Pledge`：3 个数据，页面按 5 个读（带数量）。
    ev.clear();
    p = {119, 1, 0, 0, 0};
    for (const char* s : {"pledge", "\x01", "\x03", "Clan", "", "Ana Beto "}) {
        if (s[0] == '\x01' || s[0] == '\x03') {
            p.insert(p.end(), {static_cast<u8>(s[0]), 0});
            continue;
        }
        for (const char* c = s; *c; ++c) p.push_back(static_cast<u8>(*c));
        p.push_back(0);
    }
    REQUIRE(decodificar(p, t, arena, ev));
    CHECK(ev[0].tipo == Ev::HTML);
    CHECK(ev[0].s[0] == "pledge");
    CHECK(ev[0].v[HT_DATOS] == 5);
    CHECK(ev[0].s[1] == std::string_view("Clan\x01" "0\x01\x01" "2\x01" "Ana Beto "));

    Escritor r = cmd::responder(t, 7, 953, true);
    const u8 er[] = {61, 0xB9, 0x03, 7, 0, 0, 0, 0xB9, 0x03, 1, 0};
    Bytes br = r.cuerpo();
    REQUIRE(br.size() >= sizeof er);
    CHECK(std::memcmp(br.data(), er, sizeof er) == 0);
    Escritor o = cmd::ofrecer_item(t, 0x22, 3);
    const u8 eo[] = {241, 0x22, 0, 0, 0, 3, 0, 0, 0};
    Bytes bo = o.cuerpo();
    REQUIRE(bo.size() >= sizeof eo);
    CHECK(std::memcmp(bo.data(), eo, sizeof eo) == 0);
    CHECK(cmd::aceptar_intercambio(t).cuerpo()[0] == 110);
    CHECK(cmd::cancelar_intercambio(t).cuerpo()[0] == 167);
    CHECK(cmd::invitar_grupo(t, 1).cuerpo()[0] == 166);
    {  // C_LoginToServerOK：c 哪个、c 开关（选项页的聊天选项）；邀请类型的字节
        Escritor oc = cmd::opcion_chat(t, 6, true);
        CHECK(oc.cuerpo()[1] == 6);
        CHECK(oc.cuerpo()[2] == 1);
        CHECK(cmd::invitar_grupo(t, 1, 1).cuerpo()[1] == 1);
    }
    CHECK(cmd::crear_clan(t, "X").cuerpo()[0] == 154);
    u8 emblema[BYTES_EMBLEMA] = {};
    Escritor em = cmd::subir_emblema(t, emblema);
    CHECK(em.cuerpo()[0] == 107);
    CHECK(em.cuerpo().size() >= 1 + BYTES_EMBLEMA);
}

// 测试：魔法师的 S_SkillBuy、C_SkillBuy 与 C_SkillBuyOK。
TEST_CASE("Maestro de magia: S_SkillBuy, C_SkillBuy y C_SkillBuyOK") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(1024);
    std::vector<Evento> ev;
    std::vector<u8> p = {222, 100, 0, 0, 0, 3, 0, 1, 0, 0, 0, 2, 0, 0, 0, 40, 0, 0, 0};
    REQUIRE(decodificar(p, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::MAGIA_EN_VENTA);
    CHECK(static_cast<u32>(ev[0].v[MV_MASCARA]) == 0b110u);
    CHECK(static_cast<u32>(ev[0].v[MV_MASCARA + 1]) == 1u << 8);

    Escritor c = cmd::pedir_magia(t, 0x1003F87F);
    const u8 ec[] = {173, 0x7F, 0xF8, 0x03, 0x10};
    REQUIRE(c.cuerpo().size() >= sizeof ec);
    CHECK(std::memcmp(c.cuerpo().data(), ec, sizeof ec) == 0);
    const u32 indices[] = {1, 2};
    Escritor ok = cmd::aprender_magia(t, indices);
    const u8 eo[] = {207, 2, 0, 1, 0, 0, 0, 2, 0, 0, 0};
    REQUIRE(ok.cuerpo().size() >= sizeof eo);
    CHECK(std::memcmp(ok.cuerpo().data(), eo, sizeof eo) == 0);
}

// 测试：门、异常状态、数量与宠物的解码、应用与命令。
TEST_CASE("Puertas, estados alterados, cantidad y mascotas: decodificar, aplicar y comandos") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(4096);
    std::vector<Evento> ev;
    auto uno = [&](std::vector<u8> p) {
        ev.clear();
        REQUIRE(decodificar(p, t, arena, ev));
        REQUIRE(ev.size() == 1);
        return ev[0];
    };
    // Talking Island 客栈的门（来自跟踪记录）：(32597, 32935)，关着，然后打开。
    Evento e = uno({35, 0x55, 0x7f, 0xa7, 0x80, 0x00, 0x01});
    CHECK(e.tipo == Ev::PUERTA);
    CHECK(e.v[PU_X] == 32597);
    CHECK(e.v[PU_Y] == 32935);
    CHECK(e.v[PU_BLOQUEADA] == 1);
    Mundo m;
    aplicar_eventos(m, std::span(&e, 1), 0);
    CHECK(m.puertas_cerradas.buscar((32597ull << 16) | 32935));
    e = uno({35, 0x55, 0x7f, 0xa7, 0x80, 0x00, 0x00});
    aplicar_eventos(m, std::span(&e, 1), 0);
    CHECK(!m.puertas_cerradas.buscar((32597ull << 16) | 32935));

    // `S_Paralysis`：睡眠（10）与其结束（11）；结束别的状态不会移除它。
    e = uno({165, 10});
    CHECK(e.tipo == Ev::PARALISIS);
    aplicar_eventos(m, std::span(&e, 1), 0);
    CHECK(m.jugador.inmovil == SUENO);
    e = uno({165, 3});
    aplicar_eventos(m, std::span(&e, 1), 0);
    CHECK(m.jugador.inmovil == SUENO);
    e = uno({165, 11});
    aplicar_eventos(m, std::span(&e, 1), 0);
    CHECK(m.jugador.inmovil == 0);

    // `S_Poison` 在一个对象上：先绿后灰。
    Evento p{};
    p.tipo = Ev::PONER_OBJETO;
    p.id = 77;
    aplicar_eventos(m, std::span(&p, 1), 0);
    e = uno({93, 77, 0, 0, 0, 1, 0});
    CHECK(e.tipo == Ev::VENENO);
    aplicar_eventos(m, std::span(&e, 1), 0);
    CHECK(m.objetos.col<O_FLAGS>()[m.objetos.buscar(77)] == FLAG_VENENO);
    e = uno({93, 77, 0, 0, 0, 0, 1});
    aplicar_eventos(m, std::span(&e, 1), 0);
    CHECK(m.objetos.col<O_FLAGS>()[m.objetos.buscar(77)] == FLAG_CONGELADO);

    // `S_CurseBlind`（来自跟踪：Blinding Potion）。
    e = uno({238, 1, 0});
    CHECK(e.tipo == Ev::CEGUERA);
    aplicar_eventos(m, std::span(&e, 1), 0);
    CHECK(m.jugador.ceguera == 1);

    // `S_InputAmount`：`S_HowManyMake` 返回动作（第二个文本）；`S_HowManyKey` 返回页面。
    std::vector<u8> fab = {253, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 5, 0, 0, 0, 0, 0};
    for (char c : std::string_view("request")) fab.push_back(static_cast<u8>(c));
    fab.push_back(0);
    for (char c : std::string_view("make1")) fab.push_back(static_cast<u8>(c));
    fab.push_back(0);
    e = uno(fab);
    CHECK(e.tipo == Ev::PEDIR_CANTIDAD);
    CHECK(e.id == 9);
    CHECK(e.v[PC_MIN] == 1);
    CHECK(e.v[PC_MAX] == 5);
    CHECK(e.s[0] == "make1");
    std::vector<u8> llave = {253, 9, 0, 0, 0, 44, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 8, 0, 0, 0, 0, 0,
                             'i', 'n', 'n', '2', 0, 1, 0, 2, 0, 'S', 'e', 'l', 'e', 'n', 'a', 0, '3', '0', '0', 0};
    e = uno(llave);
    CHECK(e.v[PC_PRECIO] == 300);
    CHECK(e.v[PC_MAX] == 8);
    CHECK(e.s[0] == "inn2");
    CHECK(e.s[1] == "Selena");

    // `S_PetCtrlMenu`：进（带名字）与出；第一个字节不同（`S_CharReset`）就忽略。
    e = uno({33, 0x0c, 3, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0x10, 0x7f, 0x20, 0x80, 'D', 'o', 'g', 0});
    CHECK(e.tipo == Ev::MASCOTA);
    CHECK(e.id == 5);
    CHECK(e.v[MA_AGREGAR] == 1);
    CHECK(e.s[0] == "Dog");
    e = uno({33, 0x0c, 0, 0, 1, 0, 0, 0, 5, 0, 0, 0});
    CHECK(e.v[MA_AGREGAR] == 0);
    ev.clear();
    std::vector<u8> reinicio = {33, 0x01, 12, 0, 6, 0, 10, 30};
    REQUIRE(decodificar(reinicio, t, arena, ev));
    CHECK(ev[0].tipo == Ev::REINICIO);  // S_CharReset（同一编号）：不是宠物
    e = uno({177, 5, 0, 0, 0, 0, 0, 2});
    CHECK(e.tipo == Ev::ELEGIR_OBJETIVO_MASCOTA);
    CHECK(e.id == 5);

    // 命令。
    auto igual = [](Escritor w, std::vector<u8> esperado) {
        REQUIRE(w.cuerpo().size() >= esperado.size());
        CHECK(std::memcmp(w.cuerpo().data(), esperado.data(), esperado.size()) == 0);
    };
    igual(cmd::puerta(t, 32597, 32934, 0x100359d7), {199, 0x55, 0x7f, 0xa6, 0x80, 0xd7, 0x59, 0x03, 0x10});
    igual(cmd::dar_item(t, 5, 1, 2, 7, 3), {244, 5, 0, 0, 0, 1, 0, 2, 0, 7, 0, 0, 0, 3, 0, 0, 0});
    igual(cmd::cantidad(t, 9, 2, "make1"), {109, 9, 0, 0, 0, 2, 0, 0, 0, 0, 'm', 'a', 'k', 'e', '1', 0});
    igual(cmd::inventario_mascota(t, 5), {217, 5, 0, 0, 0});
    igual(cmd::borrar_item(t, 0x33, 2), {209, 0x33, 0, 0, 0, 2, 0, 0, 0});
    igual(cmd::usar_item_sobre(t, 0x33, 0x44), {44, 0x33, 0, 0, 0, 0x44, 0, 0, 0});
    // Wand of Polymorph（useType spell_long）：d 物品、d 目标、h x、h y（`C_UseItem.java`）。
    igual(cmd::usar_item_apuntado(t, 0x33, 0x44, 0x7f55, 0x80a6), {44, 0x33, 0, 0, 0, 0x44, 0, 0, 0, 0x55, 0x7f, 0xa6, 0x80});
    // 变身卷轴或带 Ring of Polymorph Control 的魔杖：d 对象、s 怪物名。
    igual(cmd::usar_item_texto(t, 0x33, "orc"), {44, 0x33, 0, 0, 0, 'o', 'r', 'c', 0});
    igual(Escritor(t, Cli::EXITGHOST), {210});
    igual(Escritor(t, Cli::RETURNTOLOGIN), {218});
    igual(cmd::entrar_portal(t, 32686, 33376), {249, 0xAE, 0x7F, 0x60, 0x82});

    // `S_Invis`（d id、c 类型）与 `S_Resurrection`（d 谁、c 类型、d 谁复活的、d 职业）。
    std::vector<u8> inv = {57, 5, 0, 0, 0, 1};
    ev.clear();
    REQUIRE(decodificar(inv, t, arena, ev));
    CHECK(ev[0].tipo == Ev::INVISIBLE);
    CHECK(ev[0].id == 5);
    CHECK(ev[0].v[0] == 1);
    std::vector<u8> res = {227, 5, 0, 0, 0, 0, 6, 0, 0, 0, 1, 0, 0, 0};
    ev.clear();
    REQUIRE(decodificar(res, t, arena, ev));
    CHECK(ev[0].tipo == Ev::RESUCITAR);
    CHECK(ev[0].id == 5);
    igual(cmd::usar_item_mascota(t, 5, 2), {213, 0, 5, 0, 0, 0, 2});
    igual(cmd::objetivo_mascota(t, 5, 77), {155, 5, 0, 0, 0, 0, 77, 0, 0, 0});
}

// 测试：修武器、书签与换角色的解码与命令。
TEST_CASE("Reparar armas, marcadores y cambiar de personaje: decodificar y comandos") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(4096);
    std::vector<Evento> ev;
    // 跟踪里的 `S_FixWeaponList`：每点 200，1 件武器（0x10015307）损伤 3。
    std::vector<u8> fix = {208, 0xc8, 0, 0, 0, 1, 0, 0x07, 0x53, 0x01, 0x10, 3};
    REQUIRE(decodificar(fix, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[0].tipo == Ev::LISTA_TIENDA);
    CHECK(ev[0].v[LT_TIPO] == LISTA_REPARAR);
    CHECK(ev[1].tipo == Ev::ITEM_TIENDA);
    CHECK(ev[1].id == 0x10015307u);
    CHECK(ev[1].v[IT_CANTIDAD] == 3);
    CHECK(ev[1].v[TI_PRECIO] == 600);
    // `S_Bookmarks`：s 名字、h 地图、d id、h x、h y。
    ev.clear();
    std::vector<u8> bm = {11, 'B', 'o', 's', 'q', 'u', 'e', 0, 4, 0, 1, 0, 0, 0, 0x56, 0x7f, 0xe8, 0x80};
    REQUIRE(decodificar(bm, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::MARCADOR);
    CHECK(ev[0].s[0] == "Bosque");
    CHECK(ev[0].v[MK_MAPA] == 4);
    CHECK(ev[0].id == 1);
    CHECK(ev[0].v[MK_X] == 32598);
    CHECK(ev[0].v[MK_Y] == 33000);
    // l1j-en（s3ep1）在 id 后就结束：没有 x、y。
    ev.clear();
    std::vector<u8> bm2 = {11, 'B', 'o', 's', 'q', 'u', 'e', 0, 4, 0, 1, 0, 0, 0};
    REQUIRE(decodificar(bm2, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::MARCADOR);
    CHECK(ev[0].id == 1);

    auto igual = [](Escritor w, std::vector<u8> esperado) {
        REQUIRE(w.cuerpo().size() >= esperado.size());
        CHECK(std::memcmp(w.cuerpo().data(), esperado.data(), esperado.size()) == 0);
    };
    igual(cmd::cambiar_personaje(t), {237});
    igual(cmd::armas_a_reparar(t), {106});
    igual(cmd::reparar_arma(t, 0x10015307, 0x1003fa8b), {238, 0x07, 0x53, 0x01, 0x10, 0x8b, 0xfa, 0x03, 0x10});
    igual(cmd::rango_clan(t, 2, "Ana"), {78, 1, 2, 'A', 'n', 'a', 0});
    igual(cmd::proponer(t, false), {185, 0});
    igual(cmd::proponer(t, true), {185, 1});
    igual(cmd::duelo(t), {47});
    igual(cmd::ver_pk(t), {137});
    igual(cmd::invitar_chat(t, "Ana"), {166, 2, 'A', 'n', 'a', 0});
    igual(cmd::marcar_lugar(t, "Plaza"), {134, 'P', 'l', 'a', 'z', 'a', 0});
    igual(cmd::borrar_marcador(t, "Plaza"), {223, 'P', 'l', 'a', 'z', 'a', 0});
    igual(cmd::usar_teleport(t, 9, 4, 1), {44, 9, 0, 0, 0, 4, 0, 1, 0, 0, 0});
    igual(cmd::hechizo_teleport(t, 5, 4, 1), {115, 0, 4, 4, 0, 1, 0, 0, 0});
}

// 测试：城堡与房屋的 S_HouseList、S_HouseMap、S_War、S_CastleMaster 等。
TEST_CASE("Castillos y casas: S_HouseList, S_HouseMap, S_War, S_CastleMaster, fondos, S_WarTime y comandos") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(2048);
    std::vector<Evento> ev;
    auto igual = [](Escritor w, std::vector<u8> esperado) {
        REQUIRE(w.cuerpo().size() >= esperado.size());
        CHECK(std::memcmp(w.cuerpo().data(), esperado.data(), esperado.size()) == 0);
    };
    // `S_HouseList`：布告栏 7，一套房（262145、"Casa"、面积 78、11/2、100000）。
    std::vector<u8> lista = {24, 7, 0, 0, 0, 1, 0, 0x01, 0, 4, 0, 'C', 'a', 's', 'a', 0, 78, 0, 11, 2, 0xa0, 0x86, 1, 0};
    REQUIRE(decodificar(lista, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[0].tipo == Ev::CASAS);
    CHECK(ev[0].id == 7);
    CHECK(ev[1].tipo == Ev::CASA);
    CHECK(ev[1].id == 262145);
    CHECK(ev[1].s[0] == "Casa");
    CHECK(ev[1].v[CS_AREA] == 78);
    CHECK(ev[1].v[CS_MES] == 11);
    CHECK(ev[1].v[CS_DIA] == 2);
    CHECK(ev[1].v[CS_PRECIO] == 100000);
    ev.clear();
    std::vector<u8> mapa = {44, 7, 0, 0, 0, 0x01, 0, 4, 0};
    REQUIRE(decodificar(mapa, t, arena, ev));
    CHECK(ev[0].tipo == Ev::CASA_MAPA);
    CHECK(ev[0].v[0] == 262145);
    // `S_UseMap`（jp363 的 opcode 100）：物品 objid 0x01020304，地图编号 16。
    ev.clear();
    std::vector<u8> usemap = {100, 4, 3, 2, 1, 16, 0, 0, 0};
    REQUIRE(decodificar(usemap, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::USAR_MAPA);
    CHECK(ev[0].id == 0x01020304);
    CHECK(ev[0].v[0] == 16);
    {
        TablaOpcodes us;  // 2009 年美版客户端：S3EP1U.bin 的第 14 号处理函数
        tabla_opcodes("s3ep1", us);
        ev.clear();
        std::vector<u8> usmap = {14, 4, 3, 2, 1, 16, 0, 0, 0};
        REQUIRE(decodificar(usmap, us, arena, ev));
        REQUIRE(ev.size() == 1);
        CHECK(ev[0].tipo == Ev::USAR_MAPA);
        CHECK(ev[0].v[0] == 16);
        auto igual_us = [](Escritor w, std::vector<u8> esperado) {
            REQUIRE(w.cuerpo().size() >= esperado.size());
            CHECK(std::memcmp(w.cuerpo().data(), esperado.data(), esperado.size()) == 0);
        };
        // s3ep1 的 opcode 26 是 `S_WarTime`（不是 MapID）；73 是 `S_MapID`："hc" 地图 4、水下 1，后面是填充。
        ev.clear();
        std::vector<u8> uswar = {26, 6, 0, 'J', 'S', 'T', 0, 0, 0, 0};
        for (u32 i = 0; i < 6; ++i) {
            const u32 v = 86204 + 4 * i;
            for (int b = 0; b < 4; ++b) uswar.push_back(static_cast<u8>(v >> (8 * b)));
            uswar.push_back(0);
        }
        REQUIRE(decodificar(uswar, us, arena, ev));
        CHECK(ev[0].tipo == Ev::FECHA_ASEDIO);
        CHECK(ev[0].v[FA_N] == 6);
        ev.clear();
        std::vector<u8> usmapid = {73, 4, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0};
        REQUIRE(decodificar(usmapid, us, arena, ev));
        CHECK(ev[0].tipo == Ev::MAPA);
        CHECK(ev[0].v[0] == 4);
        // `S_PacketBox`（62）的消息子类型转成服务器消息；5 是决斗，42 是退出登录。
        auto caja_us = [&](std::vector<u8> b) {
            ev.clear();
            REQUIRE(decodificar(b, us, arena, ev));
        };
        // `S_ChangeName`（38）：d id、s 名字；`S_CharReset`（27）子类型 3：c 剩余灵药点。
        caja_us({38, 4, 3, 2, 1, '$', '1', '2', '3', '4', 0});
        REQUIRE(ev.size() == 1);
        CHECK(ev[0].tipo == Ev::CAMBIO_NOMBRE);
        CHECK(ev[0].id == 0x01020304);
        CHECK(ev[0].s[0] == "$1234");
        caja_us({27, 3, 7});
        REQUIRE(ev.size() == 1);
        CHECK(ev[0].tipo == Ev::REINICIO);
        CHECK(ev[0].v[RE_PUNTOS] == 7);
        caja_us({62, 43});
        REQUIRE(ev.size() == 1);
        CHECK(ev[0].tipo == Ev::MENSAJE_SERVIDOR);
        CHECK(ev[0].v[MS_ID] == 130);
        caja_us({62, 12, 0, 45});  // 等级限制：l1j-en 发最小 0、最大 45
        CHECK(ev[0].v[MS_ID] == 673);
        CHECK(ev[0].s[0] == "45");
        caja_us({62, 15, 3});
        CHECK(ev[0].v[MS_ID] == 679);
        CHECK(ev[0].s[0] == "water");
        caja_us({62, 15, 1});
        CHECK(ev[0].v[MS_ID] == 678);
        caja_us({62, 23, 'G', 'l', 'u', 'd', 'i', 'o', 0});
        CHECK(ev[0].v[MS_ID] == 764);
        CHECK(ev[0].s[0] == "Gludio");
        caja_us({62, 49, 3});
        CHECK(ev[0].v[MS_ID] == 1046);
        caja_us({62, 5, 4, 3, 2, 1, 8, 7, 6, 5});
        CHECK(ev[0].tipo == Ev::DUELO);
        CHECK(ev[0].id == 0x01020304);
        caja_us({62, 5, 0, 0, 0, 0, 8, 7, 6, 5});  // id 0：决斗结束，没有可显示的
        CHECK(ev.empty());
        caja_us({62, 42});
        CHECK(ev[0].tipo == Ev::VOLVER_PERSONAJES);
        caja_us({62, 52, 0xdb, 0x31, 0xdf, 0x02, 1, 3});  // COOK_WINDOW：无用 dword，c 1，阶段 4（值 3）
        CHECK(ev[0].tipo == Ev::COCINA);
        CHECK(ev[0].v[0] == 1);
        CHECK(ev[0].v[1] == 3);
        caja_us({62, 35, 0x58, 0x02});  // 变身图标，600 秒
        CHECK(ev[0].tipo == Ev::ICONO_EFECTO);
        CHECK(ev[0].v[IE_CLASE] == IE_CONTEXTO);
        CHECK(ev[0].v[IE_TIPO] == 35);
        CHECK(ev[0].v[IE_SEG] == 600);
        caja_us({62, 21, 0, 0, 0, 2});  // 职业图标：b3 = 2
        CHECK(ev[0].v[IE_TIPO] == 21);
        CHECK(ev[0].v[IE_EXTRA + 3] == 2);
        caja_us({62, 56, 5, 0, 0x21, 0x0c});  // t = 5，带第二个 h 0xc21
        CHECK(ev[0].v[IE_SEG] == 5);
        CHECK(ev[0].v[IE_EXTRA] == 0xc21);
        caja_us({62, 75, 4});
        CHECK(ev[0].v[IE_EXTRA] == 4);
        igual_us(cmd::rango_clan(us, 3, "Ana"), {78, 1, 3, 'A', 'n', 'a', 0});
        igual_us(cmd::proponer(us, false), {22, 0});
        igual_us(cmd::proponer(us, true), {22, 1});
        igual_us(cmd::duelo(us), {3});
        igual_us(cmd::ver_pk(us), {70});
        igual_us(cmd::emote(us, 0x44), {38, 0x44});  // C_ExtraCommand
        igual_us(cmd::invitar_chat(us, "Ana"), {130, 2, 'A', 'n', 'a', 0});
    }
    // `S_War` 1："A" 对 "B" 宣战。`S_CastleMaster`：城堡 1、角色 5。
    ev.clear();
    std::vector<u8> war = {123, 1, 'A', 0, 'B', 0, 66, 1, 5, 0, 0, 0};
    REQUIRE(decodificar(std::span<const u8>(war).first(6), t, arena, ev));
    REQUIRE(decodificar(std::span<const u8>(war).subspan(6), t, arena, ev));
    CHECK(ev[0].tipo == Ev::GUERRA);
    CHECK(ev[0].v[GU_TIPO] == 1);
    CHECK(ev[0].s[1] == "B");
    CHECK(ev[1].tipo == Ev::SENOR_CASTILLO);
    CHECK(ev[1].id == 5);
    CHECK(ev[1].v[0] == 1);
    // 攻城：`S_PacketBox` 0（开始，城堡 4）与 4（占用）。
    ev.clear();
    std::vector<u8> asedio = {40, 0, 4, 0, 0};
    REQUIRE(decodificar(asedio, t, arena, ev));
    std::vector<u8> ocupado = {40, 4};
    REQUIRE(decodificar(ocupado, t, arena, ev));
    CHECK(ev[0].tipo == Ev::ASEDIO);
    CHECK(ev[0].v[GU_CASTILLO] == 4);
    CHECK(ev[1].v[GU_TIPO] == 4);
    // `S_TaxRate`、`S_Deposit` 与 `S_Drawal`。
    ev.clear();
    std::vector<u8> tasa = {72, 5, 0, 0, 0, 10, 50}, dep = {203, 5, 0, 0, 0}, ret = {224, 5, 0, 0, 0, 0x10, 0x27, 0, 0};
    REQUIRE(decodificar(tasa, t, arena, ev));
    REQUIRE(decodificar(dep, t, arena, ev));
    REQUIRE(decodificar(ret, t, arena, ev));
    CHECK(ev[0].v[CF_TIPO] == CF_TASA);
    CHECK(ev[0].v[CF_B] == 50);
    CHECK(ev[1].v[CF_TIPO] == CF_DEPOSITAR);
    CHECK(ev[2].v[CF_TIPO] == CF_RETIRAR);
    CHECK(ev[2].v[CF_B] == 10000);
    // `S_WarTime`（`S_MapID` 的 opcode）：2026-11-01 20:00 按服务器的公式算出 86204。
    ev.clear();
    std::vector<u8> fecha = {150, 6, 0, 'J', 'S', 'T', 0, 0, 0, 0};
    for (u32 i = 0; i < 6; ++i) {
        const u32 v = 86204 + 4 * i;
        for (int b = 0; b < 4; ++b) fecha.push_back(static_cast<u8>(v >> (8 * b)));
        fecha.push_back(0);
    }
    REQUIRE(decodificar(fecha, t, arena, ev));
    CHECK(ev[0].tipo == Ev::FECHA_ASEDIO);
    CHECK(ev[0].v[FA_N] == 6);
    CHECK(ev[0].s[0] == "JST");
    CHECK(std::abs(ev[0].v[FA_MINUTOS] - 29892720) < 182);
    // `S_MapID` 仍是地图。
    ev.clear();
    std::vector<u8> mapid = {150, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    REQUIRE(decodificar(mapid, t, arena, ev));
    CHECK(ev[0].tipo == Ev::MAPA);
    CHECK(ev[0].v[0] == 4);
    // 命令。"agsel"：房屋在数据之前，没有那个 h 1。
    ev.clear();
    std::vector<u8> agsel = {119, 7, 0, 0, 0, 'a', 'g', 's', 'e', 'l', 0, '2', '6', '2', '1', '4', '5', 0, 2, 0, 'C', 0, 'G', 0};
    REQUIRE(decodificar(agsel, t, arena, ev));
    CHECK(ev[0].tipo == Ev::HTML);
    CHECK(ev[0].v[HT_CASA] == 262145);
    CHECK(ev[0].v[HT_DATOS] == 2);
    CHECK(ev[0].s[1] == "C\x01G");
    // 不是数字（或太长）的房屋变成 0：不会发成另一套相近的房屋。
    for (const char* mala : {"12a3", "1234567890"}) {
        ev.clear();
        std::vector<u8> p = {119, 7, 0, 0, 0, 'a', 'g', 's', 'e', 'l', 0};
        for (const char* c = mala; *c; ++c) p.push_back(static_cast<u8>(*c));
        p.insert(p.end(), {0, 2, 0, 'C', 0, 'G', 0});
        REQUIRE(decodificar(p, t, arena, ev));
        CHECK(ev[0].v[HT_CASA] == 0);
    }
    // `S_WarTime` 里装不进 i32 的值（×182）：那个日期被丢弃，其余保留。
    ev.clear();
    std::vector<u8> fecha_mala = {150, 2, 0, 'J', 'S', 'T', 0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0x7F, 0};
    for (int b = 0; b < 4; ++b) fecha_mala.push_back(static_cast<u8>(86204u >> (8 * b)));
    // 第二个日期的 c 0 与填充：`S_WarTime` 有 30 字节或更多（否则是 `S_MapID`）。
    fecha_mala.insert(fecha_mala.end(), {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    REQUIRE(fecha_mala.size() - 1 >= 30);
    REQUIRE(decodificar(fecha_mala, t, arena, ev));
    CHECK(ev[0].tipo == Ev::FECHA_ASEDIO);
    CHECK(ev[0].v[FA_N] == 1);
    CHECK(std::abs(ev[0].v[FA_MINUTOS] - 29892720) < 182);
    igual(cmd::accion_npc(t, 7, "map", "262145"), {37, 7, 0, 0, 0, 'm', 'a', 'p', 0, '2', '6', '2', '1', '4', '5', 0});
    igual(cmd::guerra(t, cmd::GUERRA_DECLARAR, "B"), {235, 0, 'B', 0});
    igual(cmd::tasa_castillo(t, 5, 20), {200, 5, 0, 0, 0, 20});
    igual(cmd::fondos_castillo(t, true, 5, 100), {35, 5, 0, 0, 0, 100, 0, 0, 0});
    igual(cmd::fondos_castillo(t, false, 5, 100), {192, 5, 0, 0, 0, 100, 0, 0, 0});
    igual(cmd::fecha_asedio(t), {4});
    igual(cmd::responder_texto(t, 3, 512, "Casa"), {61, 0, 2, 3, 0, 0, 0, 0, 2, 1, 0, 'C', 'a', 's', 'a', 0});
}

// 测试：3.80C（tw380）的 opcode、4 字节 HP 与 S_Door。
TEST_CASE("3.80C (tw380): opcodes, vida en 4 bytes y S_Door") {
    TablaOpcodes t;
    REQUIRE(tabla_opcodes("tw380", t));
    CHECK(t.cable_init == 150);
    CHECK(t.cli(Cli::LOGINPACKET) == 119);
    CHECK(t.srv(87) == Srv::CHARPACK);
    Arena arena(1024);
    std::vector<Evento> ev;
    // `S_HPUpdate`（225）：d 1234、d 2000。
    std::vector<u8> hp = {225, 0xd2, 0x04, 0, 0, 0xd0, 0x07, 0, 0};
    REQUIRE(decodificar(hp, t, arena, ev));
    CHECK(ev[0].tipo == Ev::HP);
    CHECK(ev[0].v[0] == 1234);
    CHECK(ev[0].v[1] == 2000);
    // `S_Door`（209）：h x、h y、c 方向、c 0x41（不可通行）。
    ev.clear();
    std::vector<u8> puerta = {209, 0x10, 0x80, 0x20, 0x80, 1, 0x41};
    REQUIRE(decodificar(puerta, t, arena, ev));
    CHECK(ev[0].tipo == Ev::PUERTA);
    CHECK(ev[0].v[PU_BLOQUEADA] == 1);
    // 3.63 里生命仍是 2 字节。
    TablaOpcodes j;
    REQUIRE(tabla_opcodes("jp363", j));
    ev.clear();
    std::vector<u8> hp363 = {42, 0xd2, 0x04, 0xd0, 0x07};
    REQUIRE(decodificar(hp363, j, arena, ev));
    CHECK(ev[0].v[1] == 2000);
}

// 测试：S_MessageYN 的长格式（jp363）与短格式（s3ep1）。
TEST_CASE("Decodificar y responder S_MessageYN: forma larga (jp363) y corta (s3ep1)") {
    Arena arena(1024);
    std::vector<Evento> ev;
    // jp363：包长 155，h 0、d 编号=1337、h 类型=953、s "Ensayo"
    TablaOpcodes jp;
    tabla_opcodes("jp363", jp);
    const u8 largo[] = {155, 0, 0, 0x39, 0x05, 0, 0, 0xb9, 0x03, 'E', 'n', 's', 'a', 'y', 'o', 0};
    REQUIRE(decodificar({largo, sizeof largo}, jp, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::PREGUNTA);
    CHECK(ev[0].v[PR_NUMERO] == 1337);
    CHECK(ev[0].v[PR_TIPO] == 953);
    CHECK(ev[0].s[0] == "Ensayo");
    // 长回答：h 类型、d 编号、h 类型、h 是
    Escritor r = cmd::responder(jp, 1337, 953, true);
    const u8 esp_largo[] = {jp.cli(Cli::ATTR), 0xb9, 0x03, 0x39, 0x05, 0, 0, 0xb9, 0x03, 1, 0};
    CHECK(std::memcmp(r.cuerpo().data(), esp_largo, sizeof esp_largo) == 0);

    // s3ep1：包长 105，h 类型=953、s "Ensayo"（没有 h 0 与编号）
    ev.clear();
    TablaOpcodes s3;
    tabla_opcodes("s3ep1", s3);
    const u8 corto[] = {105, 0xb9, 0x03, 'E', 'n', 's', 'a', 'y', 'o', 0};
    REQUIRE(decodificar({corto, sizeof corto}, s3, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::PREGUNTA);
    CHECK(ev[0].v[PR_TIPO] == 953);
    CHECK(ev[0].s[0] == "Ensayo");
    // 短回答：h 类型、c 是
    Escritor rc = cmd::responder(s3, 0, 953, true);
    const u8 esp_corto[] = {s3.cli(Cli::ATTR), 0xb9, 0x03, 1};  // opcode + h 类型 + c 是 = 正好 4 字节
    REQUIRE(rc.cuerpo().size() == 4);
    CHECK(std::memcmp(rc.cuerpo().data(), esp_corto, sizeof esp_corto) == 0);
    // tw380（L1JGO-Whale）能解长问题但答得短：[h 类型][c 是]
    TablaOpcodes tw;
    REQUIRE(tabla_opcodes("tw380", tw));
    Escritor rt = cmd::responder(tw, 1337, 223, true);
    const u8 esp_tw[] = {tw.cli(Cli::ATTR), 223, 0, 1};
    REQUIRE(rt.cuerpo().size() == 4);
    CHECK(std::memcmp(rt.cuerpo().data(), esp_tw, sizeof esp_tw) == 0);
}

// 测试：3.0 美版 2009（s3ep1）的 opcode 表与打招呼。
TEST_CASE("3.0 English / US 2009 (s3ep1): tabla de opcodes y saludo") {
    TablaOpcodes t;
    REQUIRE(tabla_opcodes("s3ep1", t));
    CHECK(t.cable_init == 125);  // 打招呼：opcode 0x7D
    CHECK(t.perfil.bytes_vida == 2);  // HP 2 字节，像 3.63
    CHECK(t.perfil.bytes_catalizador_item == 0);  // S_AddItem/S_InvList 没有催化剂字段……
    CHECK(t.perfil.bytes_cola_item == 0);  // ……也没有 3.63/3.80 的 11 字节固定尾部
    CHECK(t.perfil.bytes_pre_pregunta == 0);  // S_MessageYN 没有 h 0……
    CHECK(t.perfil.bytes_numero_pregunta == 0);  // ……也没有编号（类型在最前面充当编号）
    CHECK(t.perfil.bytes_golpe_ataque == 1);  // S_AttackPacket：命中/未中 1 字节（writeC），不是 2
    CHECK(t.srv(1) == Srv::CHARPACK);  // S_CharPack = 1
    CHECK(t.srv(89) == Srv::SERVERVERSION);
    CHECK(t.srv(63) == Srv::LOGINRESULT);
    CHECK(t.srv(116) == Srv::LOGINTOGAME);  // S_Unknown1
    CHECK(t.srv(82) == Srv::DOOR);  // S_Attribute
    CHECK(t.cli(Cli::LOGINPACKET) == 113);
    CHECK(t.cli(Cli::MOVECHAR) == 15);
    CHECK(t.cli(Cli::PARTYLIST) == 77);

    // US 2009 的 `S_AttackPacket`（ATTACKPACKET = 包长 35）：命中在 1 字节里。命中，方向 3。
    Arena arena(1024);
    std::vector<Evento> ev;
    const u8 golpe[] = {35, 1, 0x10, 0, 0, 0, 0x20, 0, 0, 0, 1, 3, 0, 0, 0, 0, 0};
    REQUIRE(decodificar({golpe, sizeof golpe}, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::ATAQUE);
    CHECK(ev[0].id == 0x10);
    CHECK(ev[0].v[AT_OBJETIVO] == 0x20);
    CHECK(ev[0].v[AT_GOLPE] == 1);
    CHECK(ev[0].v[AT_DIR] == 3);
    // 带方向的未中（命中 0、方向 4）：按 2 字节读会变成 0x0400（假"命中"），方向取自下一个字节；按协议档的 1 字节宽度就正确判为未中。
    ev.clear();
    const u8 fallo[] = {35, 1, 0x10, 0, 0, 0, 0x20, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0};
    REQUIRE(decodificar({fallo, sizeof fallo}, t, arena, ev));
    CHECK(ev[0].v[AT_GOLPE] == 0);
    CHECK(ev[0].v[AT_DIR] == 4);

    CHECK(tabla_opcodes("inexistente", t) == false);
}

// 测试：S_BookmarkLoad（opcode 33，子类型 42）进入时给出全部书签。
TEST_CASE("S_BookmarkLoad (opcode 33, subtipo 42): todos los marcadores al entrar") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(4096);
    std::vector<Evento> ev;
    // c 33、c 42、c 105、c 0、c 2、104 × c（书签索引，之后 0xff）、c 100、c 0、c 2、c 0。
    std::vector<u8> carga = {33, 42, 105, 0, 2};
    for (int i = 0; i < 104; ++i) carga.push_back(i < 2 ? static_cast<u8>(i) : 0xff);
    carga.insert(carga.end(), {100, 0, 2, 0});
    // "Plaza" 在 (100, 200)、地图 4、书签 0x10015307（h 是小端）。
    carga.insert(carga.end(), {100, 0, 200, 0, 'P', 'l', 'a', 'z', 'a', 0, 4, 0, 0x07, 0x53, 0x01, 0x10});
    // "Casa" 在 (1, 2)、地图 0x40、书签 5。
    carga.insert(carga.end(), {1, 0, 2, 0, 'C', 'a', 's', 'a', 0, 0x40, 0, 5, 0, 0, 0});
    REQUIRE(decodificar(carga, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[0].tipo == Ev::MARCADOR);
    CHECK(ev[0].id == 0x10015307u);
    CHECK(ev[0].v[MK_MAPA] == 4);
    CHECK(ev[0].v[MK_X] == 100);
    CHECK(ev[0].v[MK_Y] == 200);
    CHECK(std::string(ev[0].s[0]) == "Plaza");
    CHECK(ev[1].tipo == Ev::MARCADOR);
    CHECK(ev[1].id == 5);
    CHECK(ev[1].v[MK_MAPA] == 0x40);
    CHECK(ev[1].v[MK_X] == 1);
    CHECK(ev[1].v[MK_Y] == 2);
    CHECK(std::string(ev[1].s[0]) == "Casa");
    // 没有书签：没有事件，包其余部分不解释。
    ev.clear();
    std::vector<u8> vacio = {33, 42, 105, 0, 2};
    for (int i = 0; i < 104; ++i) vacio.push_back(0xff);
    vacio.insert(vacio.end(), {100, 0, 0, 0});
    REQUIRE(decodificar(vacio, t, arena, ev));
    CHECK(ev.empty());
}

// 测试：骑士 .addskill 的 S_AddSkill：8 个通用法术与 5 个职业技能。
TEST_CASE("S_AddSkill de .addskill de un caballero: los 8 hechizos generales y las 5 habilidades de clase") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    // `L1AddSkill`（骑士，最高法术等级 1）：头 32，第 1 级 = 255，骑士行 10/11 = 192、7，其余 16 行为 0，然后 2 × writeD(0)。
    std::vector<u8> p = {48, 32, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0, 192, 7};
    p.insert(p.end(), 16 + 8, 0);
    Arena arena(1024);
    std::vector<Evento> ev;
    REQUIRE(decodificar(p, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::HECHIZOS);
    Mundo m;
    aplicar_eventos(m, ev, 0);
    for (u32 id = 1; id <= 8; ++id) CHECK(m.jugador.sabe(id));
    CHECK_FALSE(m.jugador.sabe(9));
    CHECK_FALSE(m.jugador.sabe(86));
    // 87 Shock Stun、88 Reduction Armor（行 10 位 6、7）；89 Bounce Attack、90 Solid Carriage、91 Counter Barrier（行 11 位 0..
    // 2）。
    for (u32 id = 87; id <= 91; ++id) CHECK(m.jugador.sabe(id));
    CHECK_FALSE(m.jugador.sabe(92));
    CHECK_FALSE(m.jugador.sabe(113));
    // Counter Barrier 的 `C_UseSkill`：行 11、列 2。
    Escritor e = cmd::usar_hechizo(t, 91, 0, 0, 0);  // Bytes 指向写入器内部
    Bytes b = e.cuerpo();
    REQUIRE(b.size() == 4);
    CHECK(b[1] == 11);
    CHECK(b[2] == 2);
}

#include "recursos/big5.h"
// 测试：Big5 转 UTF-8：ASCII 不变、成对 Big5 转换、落单字节变 '?'。
TEST_CASE("Big5 a UTF-8: ASCII intacto, par Big5 convertido, byte suelto '?'") {
    std::string s;
    lin::big5_a_utf8(std::string_view("ab\xA7\x41\xA6\x6E", 6), s);  // ab + U+4F60（你）+ U+597D（好）
    CHECK(s == "ab\xE4\xBD\xA0\xE5\xA5\xBD");
    lin::big5_a_utf8(std::string_view("a\x80", 2), s);
    CHECK(s == "a?");
}

// l1j-en classic（s3ep1，包长 8）服务器发来的真实 `S_InvList`，用 `traza on` 抓的：数量 1，然后是 d id、c 用途、c 0、h gfx、c 祝福、d 数量、c 已鉴定、s 名字、
// c nattr（没有催化，也没有固定尾部）。药水的用途类型是 0（"normal"）；所以原版界面把它排在 "Miscellaneous"，不在装备里。
TEST_CASE("s3ep1: S_InvList (bytes reales de l1j-en) y filtros de pestanas del inventario original") {
    TablaOpcodes t;
    REQUIRE(tabla_opcodes("s3ep1", t));
    Arena arena(4096);
    std::vector<Evento> ev;
    const u8 inv[] = {8, 2,
                      0x31, 0x1b, 0x0f, 0x00, 0x00, 0x00, 0x4f, 0x00, 0x01, 0x05, 0x00, 0x00, 0x00, 0x01, '$', '7', 0, 0,
                      0x32, 0x1b, 0x0f, 0x00, 0x01, 0x00, 0x23, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x01, '$', '8', 0, 0};
    REQUIRE(decodificar({inv, sizeof inv}, t, arena, ev));
    REQUIRE(ev.size() == 3);
    CHECK(ev[1].id == 0x0f1b31);
    CHECK(ev[1].v[IT_USO] == 0);
    CHECK(ev[1].v[IT_GFX] == 79);
    CHECK(ev[1].v[IT_CANTIDAD] == 5);
    CHECK(ev[2].v[IT_USO] == 1);  // 匕首：武器
    CHECK(ev[2].v[IT_GFX] == 35);

    const std::string dir = carpeta_juego();
    if (dir.empty()) return;
    Recursos rec;
    REQUIRE(rec.abrir(dir));
    TablaTexto q, desc;
    REQUIRE(q.cargar(rec, "itemquest.tbl"));
    REQUIRE(desc.cargar(rec, "desc-e.tbl"));
    std::vector<ItemMision> quest;
    cargar_item_quest(q, quest);
    REQUIRE(quest.size() > 500);
    CHECK(quest[1].gfx == 2265);  // "2265 499"：阿图巴图腾
    CHECK(quest[1].desc == 499);
    CHECK(item_de_mision(quest, desc, 2265, "$499"));
    CHECK(item_de_mision(quest, desc, 2265, "Totem of Atuba (2)"));
    CHECK_FALSE(item_de_mision(quest, desc, 79, "Potion of Bravery (5)"));
    CHECK_FALSE(item_de_mision(quest, desc, 2265, "$500"));
}

// 测试：AC 低于 -128（S_OwnCharAttrDef）与商店列表的祝福。
TEST_CASE("CA bajo -128 (S_OwnCharAttrDef) y bendición de la lista de una tienda") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(1024);
    std::vector<Evento> ev;
    // `S_OwnCharAttrDef`：c CA、c 火、水、风、地。writeC(-129) = 0x7f；原版就是这么读的。
    const u8 def[] = {15, 0x7f, 0xf6, 0, 0, 0};
    REQUIRE(decodificar({def, sizeof def}, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].v[DF_CA] == -129);
    CHECK(ev[0].v[DF_FUEGO] == -10);
    ev.clear();
    const u8 def2[] = {15, 0xf3, 0, 0, 0, 0};  // -13 和 39 保持不变
    REQUIRE(decodificar({def2, sizeof def2}, t, arena, ev));
    CHECK(ev[0].v[DF_CA] == -13);
    // `S_ShopSellList`：d npc、h n、（d 索引、h gfx、d 价格、s 名字、c 长度 + 属性）、h 货币。没有祝福字节：物品是普通（1），不是受祝福（0）。
    const u8 tienda[] = {254, 7, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0x10, 0, 50, 0, 0, 0, 'X', 0, 0, 0, 0};
    ev.clear();
    REQUIRE(decodificar({tienda, sizeof tienda}, t, arena, ev));
    REQUIRE(ev.size() == 2);
    CHECK(ev[1].tipo == Ev::ITEM_TIENDA);
    CHECK(ev[1].v[IT_BENDICION] == BLESS_NORMAL);
}

// 测试：钓鱼的 S_Fishing、S_PacketBox 55 与 C_FishClick。
TEST_CASE("Fishing: S_Fishing, S_PacketBox 55 and C_FishClick") {
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(1024);
    std::vector<Evento> ev;
    // 动作 71（ACTION_Fishing）的 `S_DoActionGFX`：d id、c 71、h x、h y、d 0、h 0（`S_Fishing.java`）。
    std::vector<u8> pesca = {218, 5, 0, 0, 0, 71, 0x55, 0x7f, 0xa6, 0x80, 0, 0, 0, 0, 0, 0};
    REQUIRE(decodificar(pesca, t, arena, ev));
    CHECK(ev[0].tipo == Ev::ACCION_OBJETO);
    CHECK(ev[0].v[0] == 71);
    CHECK(ev[0].v[1] == 0x7f55);
    CHECK(ev[0].v[2] == 0x80a6);
    Escritor w = cmd::click_pesca(t, true);
    REQUIRE(w.cuerpo().size() >= 2);  // 补齐到块大小
    CHECK(w.cuerpo()[0] == 26);
    CHECK(w.cuerpo()[1] == 1);
    TablaOpcodes us;
    tabla_opcodes("s3ep1", us);
    CHECK(cmd::click_pesca(us, false).cuerpo()[0] == 125);
}

// 测试：Big5（tw380）往返，0xFF 不越界。
TEST_CASE("Big5 (tw380): ida y vuelta, y el byte 0xFF no se sale de la tabla") {
    std::string u;
    big5_a_utf8("\xB4\xFA\xB8\xD5 ok", u);  // 測試 ok
    CHECK(u == "\xE6\xB8\xAC\xE8\xA9\xA6 ok");
    std::vector<u8> b;
    utf8_a_big5(u, b);
    CHECK(std::string(b.begin(), b.end()) == "\xB4\xFA\xB8\xD5 ok");
    big5_a_utf8("\xFE\xFF", u);  // 第二个字节不在 0x40..0xFE：不是字符
    CHECK(u == "??");
    b.clear();
    utf8_a_big5("\xF0\x9F\x98\x80", b);  // 没有 Big5 码
    CHECK(std::string(b.begin(), b.end()) == "?");
}

// 测试：tw380 下写入器的字符串用 Big5。
TEST_CASE("Escritor: en tw380 las cadenas salen en Big5") {
    TablaOpcodes tw, jp;
    REQUIRE(tabla_opcodes("tw380", tw));
    REQUIRE(tabla_opcodes("jp363", jp));
    Escritor e(tw, Cli::WHO);
    e.s("\xE6\xB8\xAC\xE8\xA9\xA6");  // 測試
    Bytes cuerpo = e.cuerpo();
    REQUIRE(cuerpo.size() >= 6);
    CHECK(cuerpo[1] == 0xB4);
    CHECK(cuerpo[2] == 0xFA);
    CHECK(cuerpo[5] == 0);
    Escritor j(jp, Cli::WHO);
    j.s("abc");
    CHECK(j.cuerpo()[1] == 'a');
}

// 测试：该协议版本里没有的命令编号不会发出去。
TEST_CASE("Escritor: un comando sin número en esta versión del protocolo no se manda") {
    TablaOpcodes jp, us;
    REQUIRE(tabla_opcodes("jp363", jp));
    REQUIRE(tabla_opcodes("s3ep1", us));
    CHECK_FALSE(cmd::barco(jp, 4, 1, 2).definido());  // C_Ship 只在 s3ep1 里有
    CHECK(cmd::barco(us, 4, 1, 2).definido());
    CHECK(us.tiene(Cli::BOOKMARK));  // 它的编号是 0，但确实存在
    CHECK(us.cli(Cli::BOOKMARK) == 0);
}
