#include <doctest/doctest.h>
#include <chrono>
#include <thread>
#include "comun.h"
#include "plataforma/archivo_mapeado.h"
#include "mundo/mundo.h"
#include "mundo/tabla_buffs.h"
#include "mundo/subida_nivel.h"

using namespace lin;

// 造一个位置事件。
static Evento poner(ObjId id, int x, int y, std::string_view nombre) {
    Evento e{};
    e.tipo = Ev::PONER_OBJETO;
    e.id = id;
    e.v[OB_X] = x;
    e.v[OB_Y] = y;
    e.v[OB_GFX] = 0;
    e.s[0] = nombre;
    return e;
}

// 测试：批量放上、移动（带插值）与移除对象。
TEST_CASE("Mundo: poner, mover (con interpolación) y quitar objetos en lote") {
    Mundo m;
    Evento mov{};
    mov.tipo = Ev::MOVER_OBJETO;
    mov.id = 7;
    mov.v[0] = 11;
    mov.v[1] = 20;
    mov.v[2] = 2;
    Evento ev[] = {poner(7, 10, 20, "Guardia"), poner(8, 5, 5, "Otro"), mov};
    aplicar_eventos(m, ev, 1000);
    REQUIRE(m.objetos.tamano() == 2);
    Slot s = m.objetos.buscar(7);
    REQUIRE(s != SIN_SLOT);
    CHECK(texto(m, m.objetos.col<O_NOMBRE>()[s]) == "Guardia");
    CHECK(m.objetos.col<O_X>()[s] == 11);
    CHECK(moviendose(m, s, 1000 + DURACION_PASO_MS / 2));
    double x, y;
    posicion_interpolada(m, s, 1000 + DURACION_PASO_MS / 2, x, y);
    CHECK(x == doctest::Approx(10.5f));
    posicion_interpolada(m, s, 1000 + DURACION_PASO_MS, x, y);
    CHECK(x == doctest::Approx(11.0f));
    CHECK_FALSE(moviendose(m, s, 1000 + DURACION_PASO_MS));

    Evento q{};
    q.tipo = Ev::QUITAR_OBJETO;
    q.id = 8;
    Evento ev2[] = {q};
    aplicar_eventos(m, ev2, 2000);
    CHECK(m.objetos.tamano() == 1);
    CHECK(m.objetos.buscar(8) == SIN_SLOT);
    CHECK(m.objetos.buscar(7) != SIN_SLOT);
}

// 测试：换地图清掉对象，只留玩家。
TEST_CASE("Mundo: cambio de mapa descarta los objetos salvo el jugador") {
    Mundo m;
    Evento st{};
    st.tipo = Ev::ESTADO_PROPIO;
    st.id = 1;
    Evento ev[] = {st, poner(1, 3, 3, "Yo"), poner(2, 4, 4, "NPC")};
    aplicar_eventos(m, ev, 0);
    Evento mapa{};
    mapa.tipo = Ev::MAPA;
    mapa.v[0] = 4;
    Evento ev2[] = {mapa};
    aplicar_eventos(m, ev2, 0);
    CHECK(m.mapa == 4);
    CHECK(m.objetos.tamano() == 1);
    CHECK(m.objetos.buscar(1) != SIN_SLOT);
}

// 测试：一步的时长取自精灵的走路动画。
TEST_CASE("Mundo: el paso dura lo que la animación de caminar del sprite") {
    // gfx 0：走路 = 9 帧 × 4 tick（1440 ms，青蛙）；gfx 1："110 36" → 24 tick = 640 ms。
    const char reg[] = "?16 0 1 9 0 0 4 0 1 4> 0 2 4<41 0 3 4 0 4 4> 0 5 4 0 6 4 0 7 4> 0 8 4" "\0"
                       "48 110 36 0 1 12 0 0 2 0 1 2 0 2 2 0 3 2 0 4 2 0 5 2 0 6 2 0 7 2 0 8 2 0 9 2 0 10 2 0 11 2";
    TablaSprites sp;
    REQUIRE(sp.cargar(std::vector<u8>(reg, reg + sizeof reg - 1)));
    Mundo m;
    m.sprites = &sp;
    CHECK(duracion_paso(m, 0, 0, 0) == 1440);
    CHECK(duracion_paso(m, 1, 0, 0) == 640);
    CHECK(duracion_paso(m, 0, 0, 1) == 1080);  // haste
    CHECK(duracion_paso(m, 99, 0, 0) == DURACION_PASO_MS);

    Evento ev[] = {poner(5, 10, 10, "Rana")};
    aplicar_eventos(m, ev, 0);
    Slot s = m.objetos.buscar(5);
    CHECK(m.objetos.col<O_DURMOV>()[s] == 1440);
}

// 测试：在上一步中途到达的步进排队，从那时开始。
TEST_CASE("Mundo: un paso que llega a mitad del anterior espera en la cola y empieza donde termina el actual") {
    Mundo m;
    Evento ev[] = {poner(7, 10, 10, "Orco")};
    aplicar_eventos(m, ev, 0);
    Evento mov{};
    mov.tipo = Ev::MOVER_OBJETO;
    mov.id = 7;
    mov.v[0] = 11;
    mov.v[1] = 10;
    mov.v[2] = 2;
    Evento lote1[] = {mov};
    aplicar_eventos(m, lote1, 1000);
    Slot s = m.objetos.buscar(7);
    const u64 medio = 1000 + DURACION_PASO_MS / 2;
    double x0, y0;
    posicion_interpolada(m, s, medio, x0, y0);
    CHECK(x0 == doctest::Approx(10.5));
    // 下一个在步中到：exe 排队（对象忙），当前这一步不截断。
    mov.v[0] = 12;
    Evento lote2[] = {mov};
    aplicar_eventos(m, lote2, medio);
    CHECK(ocupado(m, s, medio));
    avanzar_colas(m, medio);
    double x1, y1;
    posicion_interpolada(m, s, medio, x1, y1);
    CHECK(x1 == doctest::Approx(x0));
    // 第一步结束后几毫秒，排队的从那结束点开始，无停顿。
    const u64 fin = 1000 + DURACION_PASO_MS;
    avanzar_colas(m, fin + 5);
    CHECK(m.objetos.col<O_X>()[s] == 12);
    CHECK(m.objetos.col<O_TMOV>()[s] == fin);
    posicion_interpolada(m, s, fin + DURACION_PASO_MS, x1, y1);
    CHECK(x1 == doctest::Approx(12.0));
    // 走路动画还多走四分之一格（下一个包通常来得晚）。
    CHECK(caminando(m, s, fin + DURACION_PASO_MS + DURACION_PASO_MS / 8));
    CHECK_FALSE(moviendose(m, s, fin + DURACION_PASO_MS + DURACION_PASO_MS / 8));
    CHECK_FALSE(caminando(m, s, fin + DURACION_PASO_MS * 2));
}

// 测试：0x4cda90 的帧系数（haste、brave、wafer、Triple Arrow）。
TEST_CASE("Mundo: factores de cuadro de 0x4cda90 (haste, brave, wafer, Triple Arrow)") {
    Mundo m;
    Evento ev[] = {poner(7, 10, 10, "Orco")};
    aplicar_eventos(m, ev, 0);
    const Slot s = m.objetos.buscar(7);
    auto f = [&](u8 accion) {
        const Ritmo r = ritmo_accion(m, s, accion);
        return static_cast<double>(r.num) / r.den;
    };
    CHECK(f(1) == doctest::Approx(1.0));
    m.objetos.col<O_VEL>()[s] = 1;
    CHECK(f(1) == doctest::Approx(0.75));
    m.objetos.col<O_VEL>()[s] = 0;
    m.objetos.col<O_BRAVE>()[s] = 3;
    CHECK(f(1) == doctest::Approx(0.875));
    m.objetos.col<O_BRAVE>()[s] = 4;  // 神圣行走：只对走路
    CHECK(f(1) == doctest::Approx(1.0));
    m.objetos.col<O_BRAVE>()[s] = 0;
    // Triple Arrow：带效果 4 个，每次攻击少一个，带弓的攻击行里三分之一的长度（21）。
    Evento efecto{};
    efecto.tipo = Ev::EFECTO;
    efecto.id = 7;
    efecto.v[EF_GFX] = 4394;
    Evento lote[] = {efecto};
    aplicar_eventos(m, lote, 100);
    CHECK(m.objetos.col<O_RAFAGA>()[s] == 4);
    CHECK(f(21) == doctest::Approx(1.0 / 3));
    CHECK(f(1) == doctest::Approx(1.0));
}

// 测试：动作的系数在开始时定下，一次打击的伤害随帧走。
TEST_CASE("Mundo: el factor de una acción se fija al empezar y el daño de un golpe va a la mitad sin la fila del arma") {
    Mundo m;
    Evento ev[] = {poner(7, 10, 10, "Orco")};
    aplicar_eventos(m, ev, 0);
    const Slot s = m.objetos.buscar(7);
    auto& o = m.objetos;
    // 没有精灵表时的打击伤害：`accion_con_arma` 自己回到伤害行（2），也走一半。
    o.col<O_ESTADO>()[s] = 20;
    o.col<O_ACCION>()[s] = ACC_DANADO;
    o.col<O_TACCION>()[s] = 100;
    o.col<O_DANO_RAPIDO>()[s] = 1;
    fijar_ritmo(m, s);
    Ritmo r = ritmo_de(m, s, ACC_DANADO);
    CHECK(static_cast<double>(r.num) / r.den == doctest::Approx(0.5));
    // 动作中途到的 haste 不改它的因子（动画不跳）；下一次动作才用。
    o.col<O_VEL>()[s] = 1;
    r = ritmo_de(m, s, accion_con_arma(m, s, ACC_DANADO));  // 实际绘制的动作
    CHECK(static_cast<double>(r.num) / r.den == doctest::Approx(0.5));
    o.col<O_DANO_RAPIDO>()[s] = 0;
    o.col<O_ACCION>()[s] = ACC_ATACAR;
    fijar_ritmo(m, s);
    r = ritmo_de(m, s, ACC_ATACAR);
    CHECK(static_cast<double>(r.num) / r.den == doctest::Approx(0.75));
    // Brave 5 也缩短步。
    const u16 paso = duracion_paso_objeto(m, s);
    o.col<O_BRAVE>()[s] = 5;
    CHECK(duracion_paso_objeto(m, s) == paso * 3 / 8);
}

// 测试：自己预测攻击的回声不会再次消耗 Triple Arrow。
TEST_CASE("Mundo: el eco de un ataque propio predicho no vuelve a gastar Triple Arrow") {
    Mundo m;
    m.jugador.id = 7;
    Evento ev[] = {poner(7, 10, 10, "Yo")};
    aplicar_eventos(m, ev, 0);
    const Slot s = m.objetos.buscar(7);
    auto& o = m.objetos;
    o.col<O_RAFAGA>()[s] = 4;
    // 预测（攻击，`pantalla_juego.cpp`）：开始时用掉一个。
    o.col<O_ACCION>()[s] = ACC_ATACAR;
    o.col<O_TACCION>()[s] = 1000;
    gastar_rafaga(o, s, ACC_ATACAR);
    CHECK(o.col<O_RAFAGA>()[s] == 3);
    Evento at{};
    at.tipo = Ev::ATAQUE;
    at.id = 7;
    at.v[AT_ACCION] = ACC_ATACAR;
    Evento lote[] = {at};
    aplicar_eventos(m, lote, 1100);  // 回声 100 ms 后到：同一次攻击
    CHECK(o.col<O_RAFAGA>()[s] == 3);
    aplicar_eventos(m, lote, 3000);  // 一次新的（非预测的）攻击会消耗
    CHECK(o.col<O_RAFAGA>()[s] == 2);
}

// 测试：精灵从起始格绘制，帧提供偏移。
TEST_CASE("Mundo: el sprite se dibuja desde la celda de origen y el frame aporta el avance") {
    // 没有精灵表：4 个相同帧，推进 0、¼、½、¾ 格。
    Mundo m;
    Evento ev[] = {poner(3, 10, 10, "Yo")};
    aplicar_eventos(m, ev, 0);
    Evento mov{};
    mov.tipo = Ev::MOVER_OBJETO;
    mov.id = 3;
    mov.v[0] = 11;  // 方向 2：x + 1，y 不变
    mov.v[1] = 10;
    mov.v[2] = 2;
    Evento lote[] = {mov};
    aplicar_eventos(m, lote, 1000);
    Slot s = m.objetos.buscar(3);
    const u64 d = DURACION_PASO_MS;
    i32 x, y;
    origen_paso(m, s, 1000 + d / 2, x, y);
    CHECK(x == 10);
    CHECK(y == 10);
    CHECK(fraccion_frame(m, s, 1000) == doctest::Approx(0.0));
    CHECK(fraccion_frame(m, s, 1000 + d / 4) == doctest::Approx(0.25));
    CHECK(fraccion_frame(m, s, 1000 + d / 2 + 1) == doctest::Approx(0.5));
    CHECK(fraccion_frame(m, s, 1000 + d - 1) == doctest::Approx(0.75));
    // 步结束：画在新格，帧不前进。
    origen_paso(m, s, 1000 + d, x, y);
    CHECK(x == 11);
    CHECK(fraccion_frame(m, s, 1000 + d) == doctest::Approx(0.0));
}

// 测试：攻击、命中帧的伤害、死亡、尸体与重置。
TEST_CASE("Mundo: ataque, daño en el frame de impacto, muerte, cadáver y reinicio") {
    // gfx 0（攻击者）：攻击 = 4 帧每帧 4 tick，命中（"!"）在第三帧 → 8 tick * 1000 / 24 = 333 ms。
    const char reg[] = "?16 1 1 4 24 0 4 24 1 4 24 2 4! 24 3 4";
    TablaSprites sp;
    REQUIRE(sp.cargar(std::vector<u8>(reg, reg + sizeof reg - 1)));
    CHECK(sp.ms_hasta_impacto(0, ACC_ATACAR) == 333);
    Mundo m;
    m.sprites = &sp;
    m.jugador.id = 1;
    Evento ev[] = {poner(1, 10, 10, "Yo"), poner(2, 11, 10, "Orco")};
    aplicar_eventos(m, ev, 0);
    Slot yo = m.objetos.buscar(1), orco = m.objetos.buscar(2);

    Evento at{};
    at.tipo = Ev::ATAQUE;
    at.id = 1;
    at.v[AT_OBJETIVO] = 2;
    at.v[AT_ACCION] = ACC_ATACAR;
    at.v[AT_GOLPE] = 1;
    at.v[AT_DIR] = 2;
    Evento l1[] = {at};
    aplicar_eventos(m, l1, 1000);
    CHECK(m.objetos.col<O_ACCION>()[yo] == ACC_ATACAR);
    CHECK(m.objetos.col<O_DIR>()[yo] == 2);
    CHECK(m.objetos.col<O_ACCION>()[orco] == ACC_DANADO);
    CHECK(m.objetos.col<O_TACCION>()[orco] == 1333);  // 当打击到达时

    // 未命中：目标不反应。
    m.objetos.col<O_ACCION>()[orco] = 0xFF;
    at.v[AT_GOLPE] = 0;
    Evento l2[] = {at};
    aplicar_eventos(m, l2, 3000);
    CHECK(m.objetos.col<O_ACCION>()[orco] == 0xFF);

    // 兽人死了：留在尸体，不再反应。
    Evento muere{};
    muere.tipo = Ev::ACCION_OBJETO;
    muere.id = 2;
    muere.v[0] = ACC_MORIR;
    Evento l3[] = {muere};
    aplicar_eventos(m, l3, 4000);
    CHECK(m.objetos.col<O_ESTADO>()[orco] == ESTADO_MUERTO);
    Evento dano{};
    dano.tipo = Ev::ACCION_OBJETO;
    dano.id = 2;
    dano.v[0] = ACC_DANADO;
    Evento l4[] = {dano};
    aplicar_eventos(m, l4, 5000);
    CHECK(m.objetos.col<O_ACCION>()[orco] == ACC_MORIR);

    // 出现时就死了的尸体（`S_CharPack` 里状态 8）。
    Evento cad = poner(3, 12, 12, "Cadáver");
    cad.v[OB_ESTADO] = ESTADO_MUERTO;
    Evento l5[] = {cad};
    aplicar_eventos(m, l5, 6000);
    CHECK(m.objetos.col<O_ACCION>()[m.objetos.buscar(3)] == ACC_MORIR);

    // 玩家死了又被复活（`S_Resurrection`）：又活着，不重启。
    muere.id = 1;
    Evento l6[] = {muere};
    aplicar_eventos(m, l6, 7000);
    CHECK(m.jugador.muerto);
    Evento revive{};
    revive.tipo = Ev::RESUCITAR;
    revive.id = 1;
    Evento l7[] = {revive};
    aplicar_eventos(m, l7, 7500);
    CHECK_FALSE(m.jugador.muerto);
    CHECK(m.objetos.col<O_ESTADO>()[yo] == 0);

    // 隐身（`S_Invis`）与重新可见。
    Evento invis{};
    invis.tipo = Ev::INVISIBLE;
    invis.id = 1;
    invis.v[0] = 1;
    Evento l8[] = {invis};
    aplicar_eventos(m, l8, 7600);
    CHECK((m.objetos.col<O_FLAGS>()[yo] & FLAG_INVISIBLE) != 0);
    invis.v[0] = 0;
    Evento l9[] = {invis};
    aplicar_eventos(m, l9, 7700);
    CHECK((m.objetos.col<O_FLAGS>()[yo] & FLAG_INVISIBLE) == 0);

    // 粉色名字（`S_PinkName`）180 秒与它的结束。
    Evento rosa{};
    rosa.tipo = Ev::NOMBRE_ROSA;
    rosa.id = 1;
    rosa.v[0] = 180;
    Evento l11[] = {rosa};
    aplicar_eventos(m, l11, 7800);
    CHECK(m.objetos.col<O_ROSA>()[yo] == 7800 + 180 * 1000);
    rosa.v[0] = 0;
    Evento l12[] = {rosa};
    aplicar_eventos(m, l12, 7900);
    CHECK(m.objetos.col<O_ROSA>()[yo] == 0);

    // 又死了并重启：除它之外全丢弃。
    Evento l10[] = {muere};
    aplicar_eventos(m, l10, 8000);
    CHECK(m.jugador.muerto);
    reiniciar_jugador(m);
    CHECK_FALSE(m.jugador.muerto);
    CHECK(m.objetos.tamano() == 1);
    CHECK(m.objetos.buscar(1) != SIN_SLOT);
}

// 测试：背包的列表、添加、数量、名字（装备中）与移除。
TEST_CASE("Inventario: lista, agregar, cantidad, nombre (equipado) y quitar") {
    Mundo m;
    auto item = [](ObjId id, u16 gfx, u32 cant, std::string_view nombre) {
        Evento e{};
        e.tipo = Ev::ITEM;
        e.id = id;
        e.v[IT_GFX] = gfx;
        e.v[IT_CANTIDAD] = static_cast<i32>(cant);
        e.v[IT_USO] = USO_ARMA;
        e.s[0] = nombre;
        return e;
    };
    Evento vaciar{};
    vaciar.tipo = Ev::INVENTARIO_VACIAR;
    Evento l1[] = {vaciar, item(1, 34, 1, "$1"), item(2, 80, 5, "$2 (5)")};
    aplicar_eventos(m, l1, 0);
    const TablaItems& t = m.inventario.items;
    REQUIRE(t.tamano() == 2);
    CHECK(t.col<I_GFX>()[t.buscar(1)] == 34);

    Evento cant{};
    cant.tipo = Ev::ITEM_CANTIDAD;
    cant.id = 2;
    cant.v[IT_CANTIDAD] = 4;
    cant.s[0] = "$2 (4)";
    Evento nom{};
    nom.tipo = Ev::ITEM_NOMBRE;
    nom.id = 1;
    nom.s[0] = "$1 ($9)";
    Evento l2[] = {cant, nom};
    aplicar_eventos(m, l2, 0);
    CHECK(t.col<I_CANTIDAD>()[t.buscar(2)] == 4);
    CHECK(nombre_item(m.inventario, t.buscar(2)) == "$2 (4)");
    CHECK(item_equipado(nombre_item(m.inventario, t.buscar(1))));
    CHECK_FALSE(item_equipado(nombre_item(m.inventario, t.buscar(2))));

    Evento quitar{};
    quitar.tipo = Ev::ITEM_QUITAR;
    quitar.id = 2;
    Evento l3[] = {quitar};
    aplicar_eventos(m, l3, 0);
    CHECK(t.tamano() == 1);
    Evento l4[] = {vaciar};
    aplicar_eventos(m, l4, 0);
    CHECK(t.tamano() == 0);
}

// 测试：文本 arena 压缩后名字不变。
TEST_CASE("Mundo: la arena de textos se compacta y los nombres siguen iguales") {
    Mundo m;
    Evento e = poner(1, 10, 10, "Primero");
    aplicar_eventos(m, std::span(&e, 1), 0);
    // 重复改称号：每次都加文本直到超限。
    std::string titulo(200, 'x');
    for (int i = 0; i * titulo.size() < MAX_ARENA_TEXTOS + 1000; ++i) {
        Evento t{};
        t.tipo = Ev::PONER_OBJETO;
        t.id = 2;
        t.v[OB_X] = 11;
        t.v[OB_Y] = 11;
        t.s[0] = "Segundo";
        t.s[1] = titulo;
        aplicar_eventos(m, std::span(&t, 1), 0);
    }
    CHECK(m.textos.size() < MAX_ARENA_TEXTOS);
    const TablaObjetos& o = m.objetos;
    CHECK(texto(m, o.col<O_NOMBRE>()[o.buscar(1)]) == "Primero");
    CHECK(texto(m, o.col<O_NOMBRE>()[o.buscar(2)]) == "Segundo");
    CHECK(texto(m, o.col<O_TITULO>()[o.buscar(2)]) == titulo);
}

// 测试：段在加载线程里，远处的会释放（没有游戏目录时跳过）。
TEST_CASE("Mundo: segmentos en el hilo de carga y liberación de los lejanos" * doctest::skip(carpeta_juego().empty())) {
    Recursos rec;
    REQUIRE(rec.abrir(carpeta_juego()));
    Mundo m;
    m.mapa = 2005;
    const int x = 32691, y = 32864;
    CHECK(segmento_cargado(m, rec, x, y) == nullptr);  // 向线程请求
    const SegmentoMapa* s = nullptr;
    for (int i = 0; i < 500 && !s; ++i) {
        actualizar_segmentos(m, x, y, 2);
        s = segmento_cargado(m, rec, x, y);
        if (!s) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    REQUIRE(s);
    // 同当场加载的那个。
    std::vector<u8> datos;
    SegmentoMapa directo;
    REQUIRE(leer_archivo(carpeta_juego() + nombre_segmento(2005, x, y), datos));
    REQUIRE(decodificar_s32(datos, x & ~63, y & ~63, directo));
    CHECK(s->suelo == directo.suelo);
    CHECK(s->tiles_objetos.size() == directo.tiles_objetos.size());
    // 物品覆盖所有部件、连着，它的矩形包含它们。
    u32 siguiente = 0;
    for (const ObjetoMapa& o : s->objetos) {
        CHECK(o.primera == siguiente);
        siguiente += o.cantidad;
        for (u32 k = o.primera; k < o.primera + o.cantidad; ++k) {
            const TileObjetoMapa& t = s->tiles_objetos[k];
            CHECK((t.x / 2 >= o.x0 && t.x / 2 <= o.x1 && t.y >= o.y0 && t.y <= o.y1));
        }
    }
    CHECK(siguiente == s->tiles_objetos.size());
    // 远的一个当场加载；以第一个为中心半径 2 更新时它被释放，第一个仍能按它的键找到。
    REQUIRE(segmento(m, rec, x + 64 * 3, y));
    CHECK(m.segmentos.size() == 2);
    actualizar_segmentos(m, x, y, 2);
    CHECK(m.segmentos.size() == 1);
    CHECK(segmento_cargado(m, rec, x, y) == &m.segmentos[0]);
    CHECK(segmento_cargado(m, rec, x + 64 * 3, y) == nullptr);  // 再次请求
}

// 测试：把物品移到另一格（手动排序）。
TEST_CASE("Inventario: mover ítems a otra celda (orden a mano)") {
    Inventario inv;
    auto ids = [&] { return std::vector<ObjId>(inv.items.ids().begin(), inv.items.ids().end()); };
    for (ObjId id = 1; id <= 5; ++id) inv.items.insertar(id);
    const ObjId uno[] = {2};
    mover_items(inv, uno, 4);  // 向前：落在目标之后
    CHECK(ids() == std::vector<ObjId>{1, 3, 4, 2, 5});
    const ObjId varios[] = {5, 3};
    mover_items(inv, varios, 1);  // 向后，按表里的顺序：在目标之前
    CHECK(ids() == std::vector<ObjId>{3, 5, 1, 4, 2});
    mover_items(inv, varios, 5);  // 目标本身也在移动：什么都不做
    CHECK(ids() == std::vector<ObjId>{3, 5, 1, 4, 2});
    for (ObjId id = 1; id <= 5; ++id) CHECK(inv.items.ids()[inv.items.buscar(id)] == id);
}

// 测试：S_InvList 后恢复保存的顺序。
TEST_CASE("Inventario: el orden guardado vuelve tras S_InvList") {
    Inventario inv;
    Evento vaciar{};
    vaciar.tipo = Ev::INVENTARIO_VACIAR;
    aplicar_inventario(inv, std::span(&vaciar, 1));
    CHECK(inv.recien_cargado);
    for (ObjId id = 1; id <= 5; ++id) inv.items.insertar(id);
    // 9 已经不在了（卖了），4 出现两次；1 与 3 是新的：按它们的顺序放最后。
    const ObjId guardado[] = {5, 9, 2, 4, 4};
    ordenar_por_ids(inv, guardado);
    CHECK(std::vector<ObjId>(inv.items.ids().begin(), inv.items.ids().end()) == std::vector<ObjId>{5, 2, 4, 1, 3});
    for (ObjId id = 1; id <= 5; ++id) CHECK(inv.items.ids()[inv.items.buscar(id)] == id);
}

// 测试：鉴定后物品的属性（getStatusBytes）文本。
TEST_CASE("Inventario: atributos de un ítem identificado (getStatusBytes) en texto") {
    char buf[512];
    // 武器：伤害 6/8、铁、重 30、+3、双手、骑士、STR +1。
    const u8 arma[] = {1, 6, 8, 11, 30, 0, 0, 0, 2, 3, 4, 7, 2, 8, 1};
    size_t n = describir_atributos({reinterpret_cast<const char*>(arma), sizeof arma}, buf, sizeof buf);
    CHECK(std::string_view(buf, n) ==
          "Damage 6 (small) / 8 (large)\nMaterial: iron\nWeight 30\nEnchant +3\nTwo-handed\nUsable by: Knight\nSTR +1");
    // 盔甲：AC 4、皮、无等级、重 15、所有职业、MR 10、抗睡 5。
    const u8 armadura[] = {19, 4, 7, 0xFF, 15, 0, 0, 0, 7, 0x7F, 15, 10, 0, 15, 5, 0, 33, 3};
    n = describir_atributos({reinterpret_cast<const char*>(armadura), sizeof armadura}, buf, sizeof buf);
    CHECK(std::string_view(buf, n) ==
          "AC 4\nMaterial: leather\nWeight 15\nUsable by: all classes\nMR +10\nSleep resistance +5");
    // 未鉴定（空）与小缓冲：不溢出。
    CHECK(describir_atributos({}, buf, sizeof buf) == 0);
    n = describir_atributos({reinterpret_cast<const char*>(arma), sizeof arma}, buf, 8);
    CHECK(n < 8);
}

// 测试：原版提示框的各行（名字 23 列，属性 22 列……）。
TEST_CASE("Inventario: lineas del tooltip original (nombre a 23 columnas, atributos a 22)") {
    LineasTip t;
    armar_tooltip_item("Dagger", "Damage 1 (small) / 1 (large)\nMaterial: iron\nWeight 12", t);
    CHECK(t.nombre == 1);
    CHECK(t.n == 5);  // 28 列的伤害行被分成两段
    CHECK(std::string_view(t.texto[0]) == "Dagger");
    CHECK(std::string_view(t.texto[1]) == "Damage 1 (small) / 1");
    CHECK(std::string_view(t.texto[2]) == "(large)");
    CHECK(std::string_view(t.texto[4]) == "Weight 12");
    armar_tooltip_item("+7 Blessed Sword of Destruction", {}, t);
    CHECK(t.nombre == 2);
    CHECK(t.n == 2);
    CHECK(std::string_view(t.texto[0]) == "+7 Blessed Sword of");
    CHECK(std::string_view(t.texto[1]) == "Destruction");
    armar_tooltip_item("Ring", {}, t);
    CHECK(t.n == 1);
}

// 测试：门与城堡结构停在最后一帧的动作。
TEST_CASE("Puertas y estructuras de castillo: acciones que se quedan en su último frame") {
    CHECK(accion_fija(TIPO_PUERTA, ACC_ABRIR));
    CHECK(accion_fija(TIPO_ESTRUCTURA, 35));  // 塔被摧毁
    CHECK(accion_fija(TIPO_ESTRUCTURA, 37));  // 城门被摧毁
    CHECK_FALSE(accion_fija(TIPO_ESTRUCTURA, 0));
    CHECK_FALSE(accion_fija(TIPO_ESTRUCTURA, 38));
    CHECK_FALSE(accion_fija(0, ACC_ABRIR));  // 角色在“打开”后不会停在原地
}

// 测试：自己升级只有等级真的变了才触发 2127 效果。
TEST_CASE("Mundo: la subida de nivel propia dispara el efecto 2127 solo si el nivel ya se conocía") {
    CHECK_FALSE(subida_de_nivel(0, 5));  // 第一个状态包 / 登录
    CHECK_FALSE(subida_de_nivel(5, 5));
    CHECK_FALSE(subida_de_nivel(6, 5));  // 掉级
    CHECK(subida_de_nivel(5, 6));

    Mundo m;
    Evento st{};
    st.tipo = Ev::ESTADO_PROPIO;
    st.id = 77;
    st.v[EP_NIVEL] = 5;
    Evento exp{};
    exp.tipo = Ev::EXPERIENCIA;
    exp.v[0] = 6;
    exp.v[1] = 100;
    Evento ev1[] = {st};
    aplicar_eventos(m, ev1, 1000);
    CHECK(m.efectos[0].gfx == 0);  // 第一个状态：没有效果
    Evento ev2[] = {exp};
    aplicar_eventos(m, ev2, 2000);
    CHECK(m.efectos[0].gfx == GFX_SUBIDA_NIVEL);
    CHECK(m.efectos[0].objeto == 77);
}

// 测试：orden_inventario 装备优先，其余按服务端顺序。
TEST_CASE("orden_inventario: lo equipado primero, el resto en el orden del servidor") {
    Mundo m;
    auto item = [](ObjId id, std::string_view nombre) {
        Evento e{};
        e.tipo = Ev::ITEM;
        e.id = id;
        e.v[IT_USO] = USO_ARMA;
        e.s[0] = nombre;
        return e;
    };
    Evento vaciar{};
    vaciar.tipo = Ev::INVENTARIO_VACIAR;
    Evento l[] = {vaciar, item(1, "$1"), item(2, "$2 ($9)"), item(3, "$3"), item(4, "$4 ($117)"), item(5, "$5")};
    aplicar_eventos(m, l, 0);
    const TablaItems& t = m.inventario.items;
    Slot orden[8];
    REQUIRE(orden_inventario(m.inventario, orden, 8) == 5);
    const ObjId esperado[] = {2, 4, 1, 3, 5};
    for (int i = 0; i < 5; ++i) CHECK(t.ids()[orden[i]] == esperado[i]);
    CHECK(orden_inventario(m.inventario, orden, 3) == 3);  // 封顶
    CHECK(t.ids()[orden[0]] == 2);
}

// 测试：由左半格属性推区域类型。
TEST_CASE("Zone type from the left-half cell attribute") {
    CHECK(tipo_zona_de_atributo(0) == TipoZona::NORMAL);
    CHECK(tipo_zona_de_atributo(1) == TipoZona::NORMAL);  // 只被封
    CHECK(tipo_zona_de_atributo(65) == TipoZona::NORMAL);
    CHECK(tipo_zona_de_atributo(4) == TipoZona::SEGURA);
    CHECK(tipo_zona_de_atributo(5) == TipoZona::SEGURA);
    CHECK(tipo_zona_de_atributo(8) == TipoZona::COMBATE);
    CHECK(tipo_zona_de_atributo(12) == TipoZona::SEGURA);  // 两位都设：服务端说是安全区
    CHECK(std::string_view(rotulo_zona(TipoZona::SEGURA)) == "Safety zone");
    CHECK(std::string_view(rotulo_zona(TipoZona::COMBATE)) == "Combat zone");
    CHECK(std::string_view(rotulo_zona(TipoZona::NORMAL)) == "Normal zone");
}

// 测试：icono_de_caja 按精灵与包体类型选 S_PacketBox 的增益格。
TEST_CASE("icono_de_caja: S_PacketBox buff icons pick their slot from the sprite and the class") {
    EstadoJugador j{};
    const i32 nada[4] = {};
    auto tiene = [&](int ranura) {
        for (u32 i = 0; i < j.n_efectos; ++i)
            if (j.efectos[i].clase == EA_ICONO && j.efectos[i].tipo == EFECTO_RANURA + ranura) return true;
        return false;
    };
    icono_de_caja(j, 35, 600, nada, 0x16de, 0, 1000);  // 变身成 0x16dd-0x16e6 范围内的精灵
    CHECK(tiene(0x4b));
    CHECK_FALSE(tiene(0x27));
    icono_de_caja(j, 35, 600, nada, 0x100, 0, 1000);  // 另一个精灵：由另一格替换它
    CHECK(tiene(0x27));
    CHECK_FALSE(tiene(0x4b));
    icono_de_caja(j, 35, 0, nada, 0x100, 0, 2000);  // t 0 表示移除
    CHECK(j.n_efectos == 0);
    icono_de_caja(j, 36, 60, nada, 0, 0, 1000);
    CHECK(tiene(0x29));
    icono_de_caja(j, 36, 0, nada, 0, 0, 1000);
    CHECK(j.n_efectos == 0);
    const i32 espejo[4] = {0, 0, 0, 3};  // 职业图标：b3 = 3 → 40 秒
    icono_de_caja(j, 21, 0, espejo, 0, 6, 0);  // 幻术师：b3 → 格 0x74
    REQUIRE(j.n_efectos == 1);
    CHECK(tiene(0x74));
    CHECK(j.efectos[0].fin == 40000);
    icono_de_caja(j, 21, 0, nada, 0, 6, 0);
    CHECK(j.n_efectos == 0);
    icono_de_caja(j, 21, 0, espejo, 0, 4, 0);  // 黑暗精灵：b3 → 格 0x20
    CHECK(tiene(0x20));
    const i32 n3[4] = {3, 0, 0, 0};
    icono_de_caja(j, 75, 0, n3, 0, 0, 0);  // n = 3 > 0：格 0x87 直到 59 把它去掉
    CHECK(tiene(0x87));
    icono_de_caja(j, 59, 0, nada, 0, 0, 0);
    CHECK_FALSE(tiene(0x87));
}

// 测试：S_ChangeName 重命名对象。
TEST_CASE("S_ChangeName renames the object") {
    Mundo m;
    std::vector<Evento> ev{poner(5, 1, 1, "Old")};
    aplicar_eventos(m, ev, 0);
    Evento e{};
    e.tipo = Ev::CAMBIO_NOMBRE;
    e.id = 5;
    e.s[0] = "$1234";
    ev = {e};
    aplicar_eventos(m, ev, 0);
    const Slot s = m.objetos.buscar(5);
    REQUIRE(s != SIN_SLOT);
    CHECK(texto(m, m.objetos.col<O_NOMBRE>()[s]) == "$1234");
}

// 测试：增益开始的行来自 S_SkillSound 尾部（RE_ROUND7）。
TEST_CASE("buff start lines come from the S_SkillSound tail (RE_ROUND7)") {
    CHECK(mensaje_inicio_ranura(0x42) == 0x42a);  // gfx 0x16c1：string-e 1066
    CHECK(mensaje_inicio_ranura(0x38) == 0);  // 静默
    CHECK(mensaje_inicio_ranura(0x40) == 0x413);
    CHECK(mensaje_inicio_ranura(0x99) == 0x5a5);
}
