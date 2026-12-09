// 交付项 6.5：法术。L1J-JP 3.63c 的包（`S_*.java` 的格式，以及本地服务器实际发出的 `S_AddSkill` 与 `S_SkillIconShield` 字节）、世界与客户端数据。
#include <doctest/doctest.h>
#include "comun.h"
#include "mundo/mundo.h"
#include "mundo/tabla_buffs.h"
#include "proto/comandos.h"
#include "proto/decodificar.h"
#include "plataforma/rutas.h"
#include "recursos/hechizos.h"

using namespace lin;

namespace {
struct Decodificador {
    TablaOpcodes t;
    Arena arena{4096};
    std::vector<Evento> ev;
    // 构造一个解码器（带 arena）。
    Decodificador() { tabla_opcodes("jp363", t); }
    // 用字节列表解出一个包。
    const std::vector<Evento>& operator()(std::initializer_list<u8> p) {
        std::vector<u8> b(p);
        ev.clear();
        REQUIRE(decodificar({b.data(), b.size()}, t, arena, ev));
        return ev;
    }
};
}  // 匿名命名空间结束

// 测试：S_AddSkill、S_DelSkill 与 C_UseSkill。
TEST_CASE("Hechizos: S_AddSkill, S_DelSkill y C_UseSkill") {
    Decodificador d;
    // 王子的 `.addskill`：1 与 2 级全满，第 15 行（王子）。
    auto& ev = d({48, 32, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::HECHIZOS);
    Mundo m;
    aplicar_eventos(m, ev, 0);
    CHECK(m.jugador.sabe(1));  // 次级治疗（Lesser Heal）
    CHECK(m.jugador.sabe(4));  // 能量弹（Energy Bolt）
    CHECK(m.jugador.sabe(16));
    CHECK_FALSE(m.jugador.sabe(17));
    CHECK(m.jugador.sabe(113));  // 真实目标（True Target，第 15 行）
    CHECK(m.jugador.sabe(120));
    // `S_DelSkill` 删 Energy Bolt（第 1 行，第 3 位）。
    auto& ev2 = d({18, 32, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    aplicar_eventos(m, ev2, 0);
    CHECK_FALSE(m.jugador.sabe(4));
    CHECK(m.jugador.sabe(3));

    // `C_UseSkill`：Energy Bolt（id 4：第 0 行，第 3 列）对 (32691, 32864) 的 0x1002abfa；Shield 无目标。
    Escritor eb = cmd::usar_hechizo(d.t, 4, 0x1002abfa, 32691, 32864);  // Bytes 指向它自己的缓冲
    Bytes b = eb.cuerpo();
    const u8 esperado[] = {115, 0, 3, 0xfa, 0xab, 0x02, 0x10, 0xB3, 0x7F, 0x60, 0x80, 0};
    REQUIRE(b.size() == sizeof esperado);
    CHECK(std::memcmp(b.data(), esperado, sizeof esperado) == 0);
    Escritor es = cmd::usar_hechizo(d.t, 3, 0, 0, 0);
    Bytes s = es.cuerpo();
    REQUIRE(s.size() == 4);
    CHECK(s[1] == 0);
    CHECK(s[2] == 2);
}

// 测试：S_UseAttackSkill 带投掷物，伤害随它到达。
TEST_CASE("Hechizos: S_UseAttackSkill lleva el proyectil y el daño llega con él") {
    Decodificador d;
    // 动作 18，施法者 0x10，目标 0x20，打击 6，方向 2，序列，gfx 167，类型 6，从 (100, 200) 到 (104, 200)，0 里 5 字节。
    auto& ev = d({142, 18, 0x10, 0, 0, 0, 0x20, 0, 0, 0, 6, 0, 2, 1, 0, 0, 0, 167, 0, 6, 100, 0, 200, 0, 104, 0, 200, 0,
                  0, 0, 0, 0, 0});
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].v[AT_GFX] == 167);
    CHECK(ev[0].v[AT_X0] == 100);
    CHECK(ev[0].v[AT_X1] == 104);
    CHECK(ev[0].v[AT_Y1] == 200);
    // 近身打击不带投射物。
    auto& g = d({142, 1, 0x10, 0, 0, 0, 0x20, 0, 0, 0, 1, 0, 3, 0, 0, 0, 0, 0});
    CHECK(g[0].v[AT_GFX] == 0);

    Mundo m;
    Evento p1{}, p2{};
    p1.tipo = p2.tipo = Ev::PONER_OBJETO;
    p1.id = 0x10;
    p2.id = 0x20;
    p1.v[OB_X] = 100;
    p2.v[OB_X] = 104;
    p1.v[OB_Y] = p2.v[OB_Y] = 200;
    Evento poner[] = {p1, p2};
    aplicar_eventos(m, poner, 0);
    Evento ataque = d({142, 18, 0x10, 0, 0, 0, 0x20, 0, 0, 0, 6, 0, 2, 1, 0, 0, 0, 167, 0, 6, 100, 0, 200, 0, 104, 0, 200,
                       0, 0, 0, 0, 0, 0})[0];
    Evento lote[] = {ataque};
    aplicar_eventos(m, lote, 1000);
    const EfectoVisual& ef = m.efectos[0];
    CHECK(ef.gfx == 167);
    CHECK(ef.vuelo_ms == 4 * MS_VUELO_CELDA);
    CHECK(ef.dir == 2);
    Slot so = m.objetos.buscar(0x20);
    CHECK(m.objetos.col<O_ACCION>()[so] == ACC_DANADO);
    CHECK(m.objetos.col<O_TACCION>()[so] == ef.inicio + ef.vuelo_ms);
}

// 测试辅助：某个 buff 格在跑吗？（exe 的 [0x81680c + 格] 字节）。
static bool ranura_activa_para_prueba(const EstadoJugador& j, int r) {
    for (u32 k = 0; k < j.n_efectos; ++k)
        if (ranura_de_efecto_activo(j.efectos[k].clase, j.efectos[k].tipo) == r) return true;
    return false;
}

// 测试：效果、haste、brave 与图标。
TEST_CASE("Hechizos: efectos, haste, brave e íconos") {
    Decodificador d;
    Mundo m;
    m.jugador.id = 0x10015306;
    // Shield（gfx 221 = 0xdd）的 `S_SkillSound` 在玩家身上，同服务器发的。
    auto& e1 = d({232, 0x06, 0x53, 0x01, 0x10, 0xdd, 0, 0, 0, 0, 0, 0, 0});
    REQUIRE(e1[0].tipo == Ev::EFECTO);
    aplicar_eventos(m, e1, 500);
    CHECK(m.efectos[0].gfx == 221);
    CHECK(m.efectos[0].objeto == 0x10015306);
    // `S_SkillIconShield`：1800 秒，类型 5（Shield）。
    auto& e2 = d({69, 0x08, 0x07, 0x05, 0, 0, 0, 0});
    aplicar_eventos(m, e2, 1000);
    REQUIRE(m.jugador.n_efectos == 1);
    CHECK(m.jugador.efectos[0].clase == EA_ESCUDO);
    CHECK(m.jugador.efectos[0].tipo == 5);
    CHECK(m.jugador.efectos[0].fin == 1000 + 1800 * 1000);
    // 自己的 `S_SkillHaste`（300 秒）之后它的结束。
    auto& e3 = d({149, 0x06, 0x53, 0x01, 0x10, 1, 0x2c, 0x01});
    aplicar_eventos(m, e3, 2000);
    CHECK(m.jugador.haste == 1);
    CHECK(m.jugador.n_efectos == 2);
    auto& e4 = d({149, 0x06, 0x53, 0x01, 0x10, 0, 0, 0});
    aplicar_eventos(m, e4, 3000);
    CHECK(m.jugador.haste == 0);
    CHECK(m.jugador.n_efectos == 1);
    // Aura（`S_PacketBox` 0x16）：法术索引与秒数。
    auto& e5 = d({40, 0x16, 113, 0x10, 0x0e});
    aplicar_eventos(m, e5, 4000);
    REQUIRE(m.jugador.n_efectos == 2);
    CHECK(m.jugador.efectos[1].clase == EA_AURA);
    CHECK(m.jugador.efectos[1].tipo == 113);
    // `S_Strup`（Enchant Mighty：1200 秒，STR 21，重 30，类型 5）与 `S_Dexup`（精灵那个的结束，类型 2）。
    auto& e7 = d({120, 0xb0, 0x04, 21, 30, 5, 0, 0, 0, 0});
    aplicar_eventos(m, e7, 4500);
    REQUIRE(m.jugador.n_efectos == 3);
    CHECK(m.jugador.efectos[2].clase == EA_FUERZA);
    CHECK(m.jugador.efectos[2].tipo == 5);
    CHECK(m.jugador.efectos[2].fin == 4500 + 1200 * 1000);
    auto& e8 = d({28, 0, 0, 18, 2, 0, 0, 0, 0});
    REQUIRE(e8[0].tipo == Ev::ICONO_EFECTO);
    CHECK(e8[0].v[IE_CLASE] == IE_DESTREZA);
    CHECK(e8[0].v[IE_TIPO] == 2);
    auto& e9 = d({120, 0, 0, 18, 30, 5, 0, 0, 0, 0});  // Enchant Mighty 结束
    aplicar_eventos(m, e9, 4600);
    CHECK(m.jugador.n_efectos == 2);
    vencer_efectos(m.jugador, 1000 + 1800 * 1000);
    CHECK(m.jugador.n_efectos == 1);
    // `S_RangeSkill` 类型 0（施法者周围的区域，同 Tornado）：施法者做动作，图形只在它身上出现一次（不是每个目标上）。
    auto& e6 = d({16, 18, 0x10, 0, 0, 0, 100, 0, 200, 0, 3, 1, 0, 0, 0, 0x78, 0x17, 0, 0, 0, 2, 0, 0x20, 0, 0, 0, 0x20, 0x21,
                  0, 0, 0, 0x20});
    REQUIRE(e6.size() == 3);
    CHECK(e6[0].tipo == Ev::CAMBIAR_DIRECCION);
    CHECK(e6[1].tipo == Ev::ACCION_OBJETO);
    CHECK(e6[1].v[0] == 18);
    CHECK(e6[2].tipo == Ev::EFECTO);
    CHECK(e6[2].id == 0x10);
    CHECK(e6[2].v[EF_GFX] == 6008);
    CHECK(e6[2].v[EF_AREA] == 1);  // 由 app 按法术分配到施法者的格子里
    CHECK(e6[2].v[EF_X] == 100);
}

// 测试：haste 与 brave 下的自身间隔。
TEST_CASE("Hechizos: intervalos propios con haste y brave") {
    EstadoJugador j;
    CHECK(intervalo_propio(j, Intervalo::CAMINAR, 640, 10) == 672);
    CHECK(intervalo_propio(j, Intervalo::HECHIZO, 1480) == 1554);
    j.haste = 1;
    j.brave = 1;
    // 640 × 0,75 × 0,75 = 360 ms：95 % 不足以连上步（× 0,97 且早 10 ms）。
    u32 paso = intervalo_propio(j, Intervalo::CAMINAR, 640, 10);
    CHECK((paso - 10) * 0.97 >= 360);
    CHECK(paso < 400);
    j.brave = 4;  // 快速行走：只在走路时
    CHECK(intervalo_propio(j, Intervalo::ATACAR, 800) == 630);
    {
        EstadoJugador k;
        k.tercera = true;  // 第三个加速器（S_Liquor 8）：× 0.87
        CHECK(factor_intervalo(k, Intervalo::ATACAR) == doctest::Approx(0.87));
    }
    j.haste = 2;  // 慢
    CHECK(intervalo_propio(j, Intervalo::ATACAR, 750) == 1050);
}

// 测试：目标按客户端法术表决定。
TEST_CASE("Hechizos: objetivo según la ficha del cliente") {
    CHECK_FALSE(hechizo_con_objetivo("Caster", false));
    CHECK(hechizo_con_objetivo("PC/NPC", true));
    CHECK(hechizo_con_objetivo("Caster or 1 Clan Member", false));
    CHECK_FALSE(hechizo_con_objetivo("Area of Effect of 8 Cells From Caster", true));
    CHECK(hechizo_con_objetivo("Area of Effect Within 10 cells", true));  // 闪电风暴：有射程
    CHECK_FALSE(hechizo_con_objetivo("Area of Effect Within 4 Cells of Caster", false));  // 龙卷风
    CHECK_FALSE(hechizo_con_objetivo("Any weapon", true));
    CHECK_FALSE(hechizo_con_objetivo("Every player in your party", false));
}

// 测试：原版客户端的数据（没有游戏目录时跳过）。
TEST_CASE("Hechizos: datos del cliente original" * doctest::skip(carpeta_juego().empty())) {
    Recursos r;
    REQUIRE(r.abrir(carpeta_juego()));
    TablaHechizos h;
    REQUIRE(h.cargar(r));
    CHECK(h[1].nombre == "Lesser Heal");
    CHECK(h[1].con_objetivo);
    CHECK_FALSE(h[1].de_ataque);
    CHECK(h[3].nombre == "Shield");
    CHECK_FALSE(h[3].con_objetivo);
    CHECK(h[3].mp == 8);
    CHECK(h[4].nombre == "Energy Bolt");
    CHECK(h[4].con_objetivo);
    CHECK(h[4].de_ataque);
    CHECK(h[4].mp == 3);
    CHECK(h[4].alcance == 10);
    CHECK(h[4].gfx == 167);
    CHECK(h[17].demora_ms == 500);  // 闪电
    CHECK(h[43].nombre == "Haste");
    CHECK_FALSE(h[53].con_objetivo);  // 龙卷风：围绕施法者
    CHECK_FALSE(h[59].con_objetivo);  // 暴风雪
    CHECK_FALSE(h[70].con_objetivo);  // 火焰风暴
    CHECK_FALSE(h[80].con_objetivo);  // 冰封暴风雪
    CHECK(h[65].con_objetivo);  // 闪电风暴：以目标为中心的范围
    CHECK(h[74].con_objetivo);  // 陨石术
    CHECK(h[53].reparto == Hechizo::AREA_CUATRO);
    CHECK(h[53].area == 4);
    CHECK(h[59].reparto == Hechizo::AREA_LLENA);
    CHECK(h[59].area == 10);
    // 附魔武器或盔甲：物品在 `C_UseSkill` 里；buff 带自己的时长。
    CHECK(h[12].sobre_item == Hechizo::SOBRE_ARMA);  // 附魔武器
    CHECK(h[12].duracion_s == 1800);
    CHECK(h[21].sobre_item == Hechizo::SOBRE_ARMADURA);  // 祝福盔甲
    CHECK(h[48].sobre_arma_actual);  // 祝福武器：已装备的那件
    CHECK(h[48].sobre_item == Hechizo::SIN_ITEM);
    CHECK(h[42].icono != 0);  // 强健附魔
    CHECK_FALSE(h[24].existe());  // 索引 23 不在 spelldesc-e.tbl 里
}

// 测试：settings.ini 里按角色保存的快捷键。
TEST_CASE("Atajos: valores por personaje en settings.ini") {
    std::string o;
    poner_valor_de_personaje(o, "Charla", "h3,i80:123,0");
    poner_valor_de_personaje(o, "Prueba", "0,h4");
    CHECK(valor_de_personaje(o, "Charla") == "h3,i80:123,0");
    CHECK(valor_de_personaje(o, "Prueba") == "0,h4");
    poner_valor_de_personaje(o, "Charla", "h1");  // 只替换自己的
    CHECK(valor_de_personaje(o, "Charla") == "h1");
    CHECK(valor_de_personaje(o, "Prueba") == "0,h4");
    CHECK(valor_de_personaje(o, "Otro").empty());
    CHECK(valor_de_personaje(o, "Char").empty());
}

// 测试：S_ChangeShape 改变精灵与每步时长。
TEST_CASE("Polymorph: S_ChangeShape cambia el sprite y la duración del paso") {
    Decodificador d;
    // 同服务器发的：Charla 变成 death knight（gfx 0x0ec8 = 3784），保留武器。
    auto& ev = d({164, 0x06, 0x53, 0x01, 0x10, 0xc8, 0x0e, 0x1d, 0, 0, 0, 0});
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == Ev::CAMBIO_FORMA);
    CHECK(ev[0].v[CF_GFX] == 3784);
    CHECK(ev[0].v[CF_ARMA] == 1);

    TablaSprites sprites;
    // 两个精灵：0 号走 4 帧每帧 4 tick（640 ms），1 号走 4 帧每帧 2 tick（320 ms）。
    std::string tabla = std::string("x") + "1 0 1 4 0 0 4 0 1 4 0 2 4 0 3 4" + '\0' + "1 0 1 4 0 0 2 0 1 2 0 2 2 0 3 2" + '\0';
    REQUIRE(sprites.cargar(std::vector<u8>(tabla.begin(), tabla.end())));
    Mundo m;
    m.sprites = &sprites;
    Evento p{};
    p.tipo = Ev::PONER_OBJETO;
    p.id = 7;
    p.v[OB_ESTADO] = 4;  // 拿剑
    Evento poner[] = {p};
    aplicar_eventos(m, poner, 0);
    Slot s = m.objetos.buscar(7);
    CHECK(m.objetos.col<O_DURMOV>()[s] == 640);
    Evento f{};
    f.tipo = Ev::CAMBIO_FORMA;
    f.id = 7;
    f.v[CF_GFX] = 1;
    f.v[CF_ARMA] = 0;  // 把武器摘了
    Evento lote[] = {f};
    aplicar_eventos(m, lote, 1000);
    CHECK(m.objetos.col<O_GFX>()[s] == 1);
    CHECK(m.objetos.col<O_ESTADO>()[s] == 0);
    CHECK(m.objetos.col<O_DURMOV>()[s] == 320);

    // `S_ShowHTML` "monlist"（Shape Change）与各回答。
    auto& h = d({119, 0x06, 0x53, 0x01, 0x10, 'm', 'o', 'n', 'l', 'i', 's', 't', 0, 0, 0, 0});
    REQUIRE(h.size() == 1);
    CHECK(h[0].tipo == Ev::HTML);
    CHECK(h[0].s[0] == "monlist");
    Escritor u = cmd::usar_item_texto(d.t, 0x10, "death knight");
    Bytes bu = u.cuerpo();
    CHECK(bu[0] == 44);
    CHECK(std::string_view(reinterpret_cast<const char*>(bu.data()) + 5) == "death knight");
    Escritor n = cmd::accion_npc(d.t, 0x10015306, "death knight");
    Bytes bn = n.cuerpo();
    CHECK(bn[0] == 37);
    CHECK(bn[1] == 0x06);
    CHECK(std::string_view(reinterpret_cast<const char*>(bn.data()) + 5) == "death knight");
}

// 测试：按武器算射程，箭飞到目标。
TEST_CASE("Flechas: alcance por arma y la flecha vuela hasta el objetivo") {
    CHECK(alcance_ataque(ARMA_ARCO) == 18);
    CHECK(alcance_ataque(ARMA_GUANTELETE) == 18);
    CHECK(alcance_ataque(ARMA_LANZA) == 2);
    CHECK(alcance_ataque(4) == 1);  // 剑
    CHECK(alcance_ataque(0) == 1);
    // `S_UseArrowSkill` 同服务器发的：动作 1，Charla（0x10015306）对哥布林，打击 6，方向 1，序列，箭 66、127，从 (32691, 32864) 到 (32695, 32860)，
    // 0 里 5 字节。
    TablaOpcodes t;
    tabla_opcodes("jp363", t);
    Arena arena(1024);
    std::vector<Evento> ev;
    const u8 p[] = {142, 1, 0x06, 0x53, 0x01, 0x10, 0xab, 0xad, 0x02, 0x10, 6, 0, 1, 7, 0, 0, 0, 66, 0, 127,
                    0xB3, 0x7F, 0x60, 0x80, 0xB7, 0x7F, 0x5C, 0x80, 0, 0, 0, 0, 0};
    REQUIRE(decodificar({p, sizeof p}, t, arena, ev));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].v[AT_GFX] == 66);
    CHECK(ev[0].v[AT_X1] == 32695);
    CHECK(ev[0].v[AT_Y1] == 32860);
    Mundo m;
    Evento p1{}, p2{};
    p1.tipo = p2.tipo = Ev::PONER_OBJETO;
    p1.id = 0x10015306;
    p2.id = 0x1002adab;
    p1.v[OB_X] = 32691;
    p1.v[OB_Y] = 32864;
    p2.v[OB_X] = 32695;
    p2.v[OB_Y] = 32860;
    Evento poner[] = {p1, p2, ev[0]};
    aplicar_eventos(m, poner, 5000);
    CHECK(m.efectos[0].gfx == 66);
    CHECK(m.efectos[0].vuelo_ms == 4 * MS_VUELO_CELDA);
    CHECK(m.efectos[0].dir == 1);
}

// 测试：sprite 表里的 ']N' 后缀解析成生成的特效，不被吞掉。
TEST_CASE("sprite table: the ']N' frame suffix is parsed as a spawned effect, not swallowed") {
    TablaSprites sprites;
    // 动作 0：三帧，第二帧放效果 3586（挖地的鼹鼠），第三帧一个声音。
    std::string tabla = std::string("x") + "1 0 1 3 56 12 2 56 12 2]3586 56 12 2[1209" + '\0';
    REQUIRE(sprites.cargar(std::vector<u8>(tabla.begin(), tabla.end())));
    const RangoAccion* r = sprites.accion(0, 0);
    REQUIRE(r != nullptr);
    REQUIRE(r->cantidad == 3);
    CHECK(sprites.frame(r->primer).efecto == 0);
    CHECK(sprites.frame(r->primer + 1).efecto == 3586);
    CHECK(sprites.frame(r->primer + 2).efecto == 0);
    CHECK(sprites.frame(r->primer + 2).sonido == 1209);
}

// 测试：原版客户端的法术书格子表。
TEST_CASE("Hechizos: spellbook slot tables of the original client") {
    CHECK(spellbook_skill_id(3, 0) == 1);
    CHECK(spellbook_skill_id(3, 79) == 80);
    CHECK(spellbook_skill_id(3, 80) == 0);
    CHECK(spellbook_skill_id(1, 8) == 87);  // 骑士替换第 2 页签
    CHECK(spellbook_skill_id(1, 10) == 88);
    CHECK(spellbook_skill_id(1, 11) == 12);
    CHECK(spellbook_skill_id(0, 48) == 113);
    CHECK(spellbook_skill_id(2, 98) == 179);
    CHECK(spellbook_skill_id(4, 20) == 109);
    CHECK(spellbook_skill_id(4, 21) == 0);
    CHECK(spellbook_skill_id(4, 36) == 111);
    CHECK(spellbook_skill_id(5, 14) == 195);
    CHECK(spellbook_skill_id(6, 19) == 220);
    CHECK(spellbook_max_scroll(2) == 21);
}

// 测试：增益的互斥组与结束消息。
TEST_CASE("Hechizos: buff exclusion groups and end messages") {
    EstadoJugador j;
    poner_efecto_activo(j, EA_ESCUDO, 5, 100, 0);  // 格 4，组 5
    poner_efecto_activo(j, EA_ESCUDO, 6, 100, 0);  // 格 6，同组：会替换
    CHECK(j.n_efectos == 1);
    CHECK(j.efectos[0].tipo == 6);
    poner_efecto_activo(j, EA_AURA, 147, 100, 0);  // 格 18，组 1：无关
    CHECK(j.n_efectos == 2);
    poner_efecto_activo(j, EA_AURA, 147, 0, 1000);  // 移除它会排队它的结束消息（格 18 → 索引 723）
    CHECK(j.n_fin_pendientes == 1);
    CHECK(j.fin_pendientes[0].msg == 723);
}

// 测试：SkillBrave、SkillSound、Paralysis 与 ServerMessage 带来的增益格。
TEST_CASE("Buff slots from SkillBrave, SkillSound, Paralysis and ServerMessage") {
    Mundo m;
    m.jugador.id = 7;
    m.jugador.clase = 3;  // 法师
    Evento brave{};
    brave.tipo = Ev::VELOCIDAD;
    brave.id = 7;
    brave.v[VE_CLASE] = VE_BRAVE;
    brave.v[VE_TIPO] = 4;
    brave.v[VE_SEG] = 60;
    aplicar_eventos(m, std::span<const Evento>(&brave, 1), 0);
    REQUIRE(m.jugador.n_efectos == 1);
    CHECK(ranura_de_efecto_activo(m.jugador.efectos[0].clase, m.jugador.efectos[0].tipo) == 0x2a);
    brave.v[VE_TIPO] = 0;
    aplicar_eventos(m, std::span<const Evento>(&brave, 1), 0);
    CHECK(m.jugador.n_efectos == 0);

    Evento par{};
    par.tipo = Ev::PARALISIS;
    par.v[0] = 24;  // 绑定
    aplicar_eventos(m, std::span<const Evento>(&par, 1), 0);
    CHECK(m.jugador.n_efectos == 1);
    par.v[0] = 25;
    aplicar_eventos(m, std::span<const Evento>(&par, 1), 0);
    CHECK(m.jugador.n_efectos == 0);

    Evento msg{};
    msg.tipo = Ev::MENSAJE_SERVIDOR;
    msg.v[MS_ID] = 0x11e;
    msg.s[0] = "3";
    aplicar_eventos(m, std::span<const Evento>(&msg, 1), 1000);
    REQUIRE(m.jugador.n_efectos == 1);
    CHECK(m.jugador.efectos[0].fin == 1000 + 60000);
    msg.v[MS_ID] = 0x120;
    aplicar_eventos(m, std::span<const Evento>(&msg, 1), 1000);
    CHECK(m.jugador.n_efectos == 0);

    Evento snd{};
    snd.tipo = Ev::EFECTO;
    snd.id = 7;
    snd.v[EF_GFX] = 0x8ed;  // 格 0x10
    aplicar_eventos(m, std::span<const Evento>(&snd, 1), 0);
    CHECK(m.jugador.n_efectos == 1);
    CHECK(ranura_de_efecto_activo(m.jugador.efectos[0].clase, m.jugador.efectos[0].tipo) == 0x10);

    // 图 0xbe 按自己精灵选格；Bless of Eva（opcode 0x11）是 0xb 格。
    m.jugador.n_efectos = 0;
    const Slot yo = m.objetos.insertar(7);
    m.objetos.col<O_GFX>()[yo] = 0x9aa;
    snd.v[EF_GFX] = 0xbe;
    aplicar_eventos(m, std::span<const Evento>(&snd, 1), 0);
    REQUIRE(m.jugador.n_efectos == 1);
    CHECK(ranura_de_efecto_activo(m.jugador.efectos[0].clase, m.jugador.efectos[0].tipo) == 0x50);
    CHECK(ranura_de_efecto_activo(EA_EVA, 0) == 0xb);

    // 0x1130 / 0x16c1 启动 0x38 / 0x42 格并在跑时切到另一格（标记字节在 0x48acd4 / 0x48ad4f）。
    m.jugador.n_efectos = 0;
    auto activa = [&](int r) { return ranura_activa_para_prueba(m.jugador, r); };
    snd.v[EF_GFX] = 0x16c1;
    aplicar_eventos(m, std::span<const Evento>(&snd, 1), 0);
    CHECK(activa(0x42));
    snd.v[EF_GFX] = 0x1130;
    aplicar_eventos(m, std::span<const Evento>(&snd, 1), 0);
    CHECK(activa(0x42));
    CHECK(!activa(0x38));
    // Cancellation（图 870）静默去掉列出的格，但保留 0x46 / 0x47 范围的成员与其余。
    m.jugador.n_efectos = 0;
    snd.v[EF_GFX] = 0x8e8;  // 格 0x1c
    aplicar_eventos(m, std::span<const Evento>(&snd, 1), 0);
    REQUIRE(activa(0x1c));
    snd.v[EF_GFX] = 870;
    aplicar_eventos(m, std::span<const Evento>(&snd, 1), 0);
    CHECK(m.jugador.n_efectos == 0);
}
