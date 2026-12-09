#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include "mundo/mundo.h"
#include "mundo/subida_nivel.h"
#include "mundo/tabla_buffs.h"

namespace lin {

// 清空整个世界的状态：对象表、玩家、聊天与背包。
void Mundo::limpiar() {
    objetos.limpiar();
    jugador = {};
    segmentos.clear();
    indice_segmentos.limpiar();
    puertas_cerradas.limpiar();
    textos.clear();
    inventario.limpiar();
    en_juego = false;
}

// 把一段文本拷进世界的文本池，返回可持久引用的 TextoRef。
TextoRef guardar_texto(Mundo& m, std::string_view t) {
    if (m.textos.size() > MAX_ARENA_TEXTOS)
        compactar_textos(m.textos, [&](auto&& f) {
            for (Slot s = 0; s < m.objetos.tamano(); ++s) {
                f(m.objetos.col<O_NOMBRE>()[s]);
                f(m.objetos.col<O_TITULO>()[s]);
            }
        });
    TextoRef r{static_cast<u32>(m.textos.size()), static_cast<u16>(t.size() > 0xFFFF ? 0xFFFF : t.size())};
    m.textos.insert(m.textos.end(), t.begin(), t.begin() + r.len);
    return r;
}

// 各等级（1..100）所需的累计经验。L1J：`ExpTable._expTable`。
static constexpr i64 EXP_NIVEL[] = {
    0, 125, 300, 500, 750, 1296, 2401, 4096, 6581, 10000, 14661, 20756, 28581, 38436, 50645, 0x10014,
    0x14655, 0x19a24, 0x1fd25, 0x27114, 0x2f7c5, 0x39324, 0x44535, 0x51010, 0x5f5f1, 0x6f920, 0x81c01,
    0x96110, 0xacae1, 0xc5c20, 0xe1791, 0x100010, 0x121891, 0x146420, 0x16e5e1, 0x19a110, 0x1c9901,
    0x1fd120, 0x234cf1, 0x271010, 0x2b1e31, 0x2f7b21, 0x342ac2, 0x393111, 0x3e9222, 0x49b332, 0x60b772,
    0x960cd1, 0x12d4c4e, 0x3539b92, 0x579ead6, 0x7a03a1a, 0x9c6895e, 0xbecd8a2, 0xe1327e6, 0x1039772a,
    0x125fc66e, 0x148615b2, 0x16ac64f6, 0x18d2b43a, 0x1af9037e, 0x1d1f52c2, 0x1f45a206, 0x216bf14a,
    0x2392408e, 0x25b88fd2, 0x27dedf16, 0x2a052e5a, 0x2c2b7d9e, 0x2e51cce2, 0x30781c26, 0x329e6b6a,
    0x34c4baae, 0x36eb09f2, 0x39115936, 0x3b37a87a, 0x3d5df7be, 0x3f844702, 0x41aa9646, 0x43d0e58a,
    0x45f734ce, 0x481d8412, 0x4a43d356, 0x4c6a229a, 0x4e9071de, 0x50b6c122, 0x52dd1066, 0x55035faa,
    0x5729aeee, 0x594ffe32, 0x5b764d76, 0x5d9c9cba, 0x5fc2ebfe, 0x61e93b42, 0x640f8a86, 0x6635d9ca,
    0x685c290e, 0x6a827852, 0x6ca8c796, 0x6ecf16da,
};
static constexpr i32 NIVELES = static_cast<i32>(sizeof(EXP_NIVEL) / sizeof(EXP_NIVEL[0]));

// 当前等级内的经验百分比。
float porcentaje_exp(i32 nivel, i32 exp) {
    if (nivel < 1 || nivel >= NIVELES) return 0.0f;
    i64 base = EXP_NIVEL[nivel - 1], sig = EXP_NIVEL[nivel];
    float p = 100.0f * static_cast<float>(exp - base) / static_cast<float>(sig - base);
    return p < 0 ? 0 : (p > 100 ? 100 : p);
}

// 按等级与倍率换算经验值（用于经验条与升级显示）。
i64 exp_escalada(i32 nivel, i32 exp, i64 escala) {
    if (nivel < 1 || nivel >= NIVELES) return 0;
    const i64 base = EXP_NIVEL[nivel - 1], sig = EXP_NIVEL[nivel];
    return exp < base || sig <= base ? 0 : (exp - base) * escala / (sig - base);
}

// 某类动作的间隔倍率，由加速、勇猛等状态决定。
double factor_intervalo(const EstadoJugador& j, Intervalo t) {
    double f = 1.0;
    if (j.haste == 1) f *= 0.75;
    if (j.haste == 2) f /= 0.75;
    if (j.brave == 1) f *= 0.75;
    if (j.brave == 3) f *= 0.87;
    if (t == Intervalo::CAMINAR && j.brave == 4) f *= 0.75;
    if (t == Intervalo::ATACAR && j.brave == 6) f *= 0.75 * 0.87;
    if (j.tercera) f *= 0.87;
    return f;
}

// 自己这边允许的间隔：取服务端要求与本地估算的较大值。
u32 intervalo_propio(const EstadoJugador& j, Intervalo t, u32 base, u32 ms_encadenar) {
    double minimo = base * factor_intervalo(j, t);  // 服务端要求的间隔
    double ms = minimo * 1.05;
    // 接续的一步可以提前 `ms_encadenar` 开始，服务器按 × 0,97 量。
    if (ms_encadenar) ms = std::max(ms, minimo / 0.97 + ms_encadenar + 1);
    return static_cast<u32>(ms + 0.999);
}

// 把一个视觉特效加入本帧的显示列表。
void agregar_efecto(Mundo& m, const EfectoVisual& e) {
    m.efectos[m.siguiente_efecto] = e;
    m.siguiente_efecto = (m.siguiente_efecto + 1) % MAX_EFECTOS_VISUALES;
}

// 把某格的"效果结束"消息排队（原版客户端：表 +0x10），一秒后显示（见 `eventos_hechizos`）。
static void encolar_fin(EstadoJugador& j, const EfectoActivo& ef, u64 ahora) {
    const int r = ranura_de_efecto_activo(ef.clase, ef.tipo);
    if (r < 0 || !BUFF_FIN_MSG[r] || j.n_fin_pendientes == MAX_FIN_PENDIENTES) return;
    j.fin_pendientes[j.n_fin_pendientes++] = {BUFF_FIN_MSG[r], ahora + 1000};
}

// 移除已经到期的主动效果（到期时清对应的图标格）。
void vencer_efectos(EstadoJugador& j, u64 ahora) {
    for (u32 i = 0; i < j.n_efectos;) {
        if (j.efectos[i].fin <= ahora) {
            encolar_fin(j, j.efectos[i], ahora);
            j.efectos[i] = j.efectos[--j.n_efectos];
        } else {
            ++i;
        }
    }
}

// 记录一个主动效果及其到期时间（同类已在则刷新）。
void poner_efecto_activo(EstadoJugador& j, u8 clase, u8 tipo, i32 segundos, u64 ahora) {
    // haste、brave、力量、敏捷每种只留一个，不管类型（力量药水结束时的类型和开始时不同）；其余按类型各一个。
    const bool unico = clase == EA_HASTE || clase == EA_BRAVE || clase == EA_FUERZA || clase == EA_DESTREZA;
    auto es_este = [&](const EfectoActivo& e) { return e.clase == clase && (unico || e.tipo == tipo); };
    if (segundos > 0) {
        // buff 表的互斥组（+8）：新效果会清掉同组里其他非零的格子。
        const int nueva = ranura_de_efecto_activo(clase, tipo);
        // 原版里设置一个格子是幂等的：同一格子的第二个包替换第一个。
        for (u32 k = 0; k < j.n_efectos && nueva >= 0;) {
            if (!es_este(j.efectos[k]) && ranura_de_efecto_activo(j.efectos[k].clase, j.efectos[k].tipo) == nueva) j.efectos[k] = j.efectos[--j.n_efectos];
            else ++k;
        }
        if (nueva >= 0 && BUFF_GRUPO[nueva]) {
            for (u32 k = 0; k < j.n_efectos;) {
                const int r = ranura_de_efecto_activo(j.efectos[k].clase, j.efectos[k].tipo);
                if (r >= 0 && r != nueva && BUFF_GRUPO[r] == BUFF_GRUPO[nueva] && !es_este(j.efectos[k])) j.efectos[k] = j.efectos[--j.n_efectos];
                else ++k;
            }
        }
    }
    u32 i = 0;
    while (i < j.n_efectos && !es_este(j.efectos[i])) ++i;
    if (segundos <= 0) {
        if (i < j.n_efectos) {
            encolar_fin(j, j.efectos[i], ahora);
            j.efectos[i] = j.efectos[--j.n_efectos];
        }
        return;
    }
    if (i == j.n_efectos) {
        if (j.n_efectos == MAX_EFECTOS_ACTIVOS) return;
        ++j.n_efectos;
    }
    j.efectos[i] = {clase, tipo, ahora + static_cast<u64>(segundos) * 1000};
}

// exe 每个 buff 格存一个字节，[0x81680c + 格子]，格子跑着时是激活（0x4647a0 / 0x464760）。
bool ranura_activa(const EstadoJugador& j, int ranura) {
    for (u32 k = 0; k < j.n_efectos; ++k)
        if (ranura_de_efecto_activo(j.efectos[k].clase, j.efectos[k].tipo) == ranura) return true;
    return false;
}

// 0x464760：静默移除某格图标（没有效果结束消息）。
void quitar_ranura(EstadoJugador& j, int ranura) {
    for (u32 k = 0; k < j.n_efectos;) {
        if (ranura_de_efecto_activo(j.efectos[k].clase, j.efectos[k].tipo) == ranura) j.efectos[k] = j.efectos[--j.n_efectos];
        else ++k;
    }
}

// 自己的 `S_SkillSound` 带图形 870（Cancellation），exe 0x48bc15..0x48bdb4：客户端移除 buff 图标。
void cancelacion_propia(EstadoJugador& j) {
    if (ranura_activa(j, 0x4d)) quitar_ranura(j, 0x4d);
    else if (ranura_activa(j, 0x4e)) quitar_ranura(j, 0x4e);
    if (!ranura_activa(j, 0x2b)) {  // 0x2b 号格（S_SkillSound 0x8ba）亮着时，下面两个区间保持不变
        for (int r = 0xc; r < 0x3b; ++r)
            if (r != 0x2c) quitar_ranura(j, r);
        for (int r = 0x42; r <= 0x48; ++r)
            if (r != 0x46 && r != 0x47) quitar_ranura(j, r);
    }
    for (int r : {3, 0x65, 0x6b, 0x6c, 0x6f, 0x71, 0x72, 0x74, 0x75, 0x78, 0x7b, 0x7c, 0x7d, 0x80, 0x81, 0x84, 0x99}) quitar_ranura(j, r);
    for (int r = 0x53; r <= 0x5a; ++r) quitar_ranura(j, r);
    for (int r = 0x5d; r <= 0x64; ++r) quitar_ranura(j, r);
    for (int r = 0x88; r <= 0x8f; ++r) quitar_ranura(j, r);
    for (int r : {0x51, 0x4f, 0x50})  // 这三个里只亮第一个有效的
        if (ranura_activa(j, r)) {
            quitar_ranura(j, r);
            break;
        }
}

// 点亮一个 buff 图标格，并记下它什么时候灭。
void poner_ranura(EstadoJugador& j, int ranura, i32 segundos, u64 ahora) {
    poner_efecto_activo(j, EA_ICONO, static_cast<u8>(EFECTO_RANURA + ranura), segundos, ahora);
}

// S_PacketBox 的图标：按子类型决定点亮哪一格、亮多久。
void icono_de_caja(EstadoJugador& j, int subtipo, int segundos, const i32 (&extra)[4], int gfx_propio, int clase, u64 ahora) {
    auto poner = [&](int ranura, i32 seg) { poner_efecto_activo(j, EA_ICONO, static_cast<u8>(EFECTO_RANURA + ranura), seg, ahora); };
    switch (subtipo) {
    case 35:  // 变身：精灵 0x16dd-0x16e6 用 0x4b 号格，其他用 0x27；0 清掉所有变身格
        for (int r : {0x27, 0x4b, 0x6d, 0x70, 0x73}) poner(r, 0);
        if (segundos > 0) poner(gfx_propio >= 0x16dd && gfx_propio <= 0x16e6 ? 0x4b : 0x27, segundos);
        break;
    case 36: poner(0x29, segundos); break;  // 禁言
    case 56:  // 第二个 h 在 0xc20-0xc29 时用 0x5c 号格，否则用 0x52；t <= 0 两个都清掉
        poner(0x52, 0);
        poner(0x5c, 0);
        if (segundos > 0) poner(extra[0] >= 0xc20 && extra[0] <= 0xc29 ? 0x5c : 0x52, segundos);
        break;
    case 59: poner(0x87, 0); break;
    case 74: poner(0x4a, segundos); break;
    case 75: poner(0x87, extra[0] > 0 ? 86400 : 0); break;  // 持续到 59 或 n = 0（这个包不带时长）
    case 21: {
        // 每类四个图标，每个 b*16−8 秒：黑暗精灵 0x1f 0x1d 0x1e 0x20，幻术师 b3 → 0x74，其余 0xe 0x11 0xf 0x10。
        static constexpr int OSCURO[4] = {0x1f, 0x1d, 0x1e, 0x20}, OTRAS[4] = {0xe, 0x11, 0xf, 0x10};
        for (int i = 0; i < 4; ++i) {
            const int r = clase == 4 ? OSCURO[i] : (clase == 6 && i == 3) ? 0x74 : OTRAS[i];
            poner(r, extra[i] > 0 ? extra[i] * 16 - 8 : 0);
        }
        break;
    }
    default: break;
    }
}

// 报告等级比 `previo` 高时，在玩家身上播升级效果。
static void efecto_subida_nivel(Mundo& m, i32 previo, u64 ahora) {
    if (!subida_de_nivel(previo, m.jugador.nivel) || m.jugador.id == 0) return;
    EfectoVisual ef;
    ef.gfx = static_cast<GfxId>(GFX_SUBIDA_NIVEL);
    ef.objeto = m.jugador.id;
    ef.inicio = ahora;
    agregar_efecto(m, ef);
}

// 对象步的时长：走路动画（`duracion_paso`）加 0x4cda90 对步的系数：brave 1 与 4 乘 3/4，精灵 wafer（3）乘 7/8，brave 5 乘 3/8，第三加速器乘 29/32，队列里等两步
// 以上时减半。
u16 duracion_paso_objeto(const Mundo& m, Slot s) {
    const TablaObjetos& o = m.objetos;
    u32 ms = duracion_paso(m, o.col<O_GFX>()[s], o.col<O_ESTADO>()[s], o.col<O_VEL>()[s]);
    const u8 brave = o.col<O_BRAVE>()[s];
    if (brave == 1 || brave == 4) ms = ms * 3 / 4;
    else if (brave == 3) ms = ms * 7 / 8;
    else if (brave == 5) ms = ms * 3 / 8;  // 0x4cda90 对每个动作都乘，步伐也算
    if (o.col<O_TERCERA>()[s]) ms = ms * 29 / 32;
    if (o.col<O_COLA>()[s].n >= 2) ms /= 2;
    return static_cast<u16>(std::max<u32>(ms, 1));
}

// 用掉一次快攻次数（快攻次数用尽就恢复正常节奏）。
void gastar_rafaga(TablaObjetos& o, Slot s, i32 accion) {
    if (accion == ACC_ATACAR && o.col<O_RAFAGA>()[s] > 0) --o.col<O_RAFAGA>()[s];
}

void mover_objeto(Mundo& m, const Evento& e, u64 ahora);
void accion_objeto(Mundo& m, const Evento& e, u64 ahora);
void ataque_objeto(Mundo& m, const Evento& e, u64 ahora);

// exe 对忙着的对象把步、动作或攻击排队（`S_MoveCharPacket` 0x484397、`S_AttackPacket` 0x487d80…），而不是截断进行中的动画。自己角色不排队：它的步与攻击在本地预测。
bool encolar(Mundo& m, const Evento& e, u64 ahora) {
    TablaObjetos& o = m.objetos;
    const Slot s = o.buscar(e.id);
    if (s == SIN_SLOT || e.id == m.jugador.id || !ocupado(m, s, ahora)) return false;
    ColaObjeto& c = o.col<O_COLA>()[s];
    if (c.n == MAX_COLA) {  // 落后太多：最老的那条直接播出来腾位置
        const Evento primero = c.e[0];
        std::copy(c.e + 1, c.e + c.n, c.e);
        --c.n;
        switch (primero.tipo) {
        case Ev::MOVER_OBJETO: mover_objeto(m, primero, ahora); break;
        case Ev::ACCION_OBJETO: accion_objeto(m, primero, ahora); break;
        default: ataque_objeto(m, primero, ahora); break;
        }
    }
    Evento& q = o.col<O_COLA>()[s].e[o.col<O_COLA>()[s].n++];
    q = e;
    q.s[0] = q.s[1] = {};  // 这些事件不带文本；帧内存也活不过队列
    return true;
}

// 处理 S_MoveChar：推进对象的目标格、步时长与走路动画。
void mover_objeto(Mundo& m, const Evento& e, u64 ahora) {
    TablaObjetos& o = m.objetos;
    Slot s = o.buscar(e.id);
    if (s == SIN_SLOT) return;
    // 从此刻看到的位置起：上一步没结束（服务器提前发下一步）就从插值位置继续，不跳。
    double x, y;
    posicion_interpolada(m, s, ahora, x, y);
    o.col<O_XANT>()[s] = x;
    o.col<O_YANT>()[s] = y;
    o.col<O_DURMOV>()[s] = duracion_paso_objeto(m, s);
    o.col<O_X>()[s] = static_cast<u16>(e.v[0]);
    o.col<O_Y>()[s] = static_cast<u16>(e.v[1]);
    o.col<O_DIR>()[s] = static_cast<u8>(e.v[2]);
    o.col<O_TMOV>()[s] = ahora;
    o.col<O_ZANCADA>()[s] ^= 1;
    return;
}

// 处理 S_DoAction：给对象播一次动作，并挂进忙碌队列。
void accion_objeto(Mundo& m, const Evento& e, u64 ahora) {
    TablaObjetos& o = m.objetos;
    Slot s = o.buscar(e.id);
    if (s == SIN_SLOT || o.col<O_ESTADO>()[s] == ESTADO_MUERTO) return;  // 尸体不做动作
    if (e.v[0] == ACC_MORIR) {
        o.col<O_ESTADO>()[s] = ESTADO_MUERTO;
        if (e.id == m.jugador.id) m.jugador.muerto = true;
    }
    // 自己的法术在请求时就已显示（预测）：回显不重启它。
    if (e.id == m.jugador.id && o.col<O_ACCION>()[s] == e.v[0] && ahora - o.col<O_TACCION>()[s] < 500) return;
    o.col<O_ACCION>()[s] = static_cast<u8>(e.v[0]);
    o.col<O_TACCION>()[s] = ahora;
    o.col<O_DANO_RAPIDO>()[s] = 0;  // S_DoActionGFX(2) 按完整长度播这次受伤
    gastar_rafaga(o, s, e.v[0]);
    fijar_ritmo(m, s);
    // 门保持开着或关着（城门或塔、受损）：状态存最后一个（见 `elegir_accion`）。
    if (m.sprites && accion_fija(m.sprites->tipo(o.col<O_GFX>()[s]), static_cast<u8>(e.v[0]))) {
        o.col<O_ESTADO>()[s] = static_cast<u8>(e.v[0]);
        o.col<O_ACCION>()[s] = 0xFF;
    }
    return;
}

// 处理攻击动作包：算伤害帧、快攻与受击者的反应。
void ataque_objeto(Mundo& m, const Evento& e, u64 ahora) {
    TablaObjetos& o = m.objetos;
    Slot sa = o.buscar(e.id);
    u64 inicio = ahora;
    if (sa != SIN_SLOT && o.col<O_ESTADO>()[sa] != ESTADO_MUERTO) {
        u8 accion = static_cast<u8>(e.v[AT_ACCION]);
        // 自己的攻击在请求时就已显示（预测）：不被回显重启。
        bool previsto = e.id == m.jugador.id && o.col<O_ACCION>()[sa] == accion && ahora - o.col<O_TACCION>()[sa] < 500;
        if (previsto) {
            inicio = o.col<O_TACCION>()[sa];
        } else {
            o.col<O_ACCION>()[sa] = accion;
            o.col<O_TACCION>()[sa] = ahora;
            o.col<O_DANO_RAPIDO>()[sa] = 0;
            gastar_rafaga(o, sa, e.v[AT_ACCION]);  // 预判的那次攻击已经扣过（见 pantalla_juego.cpp 的 atacar）
            fijar_ritmo(m, sa);
            // 知道目标时攻击者转向它（0x4c64d0 → 0x4cc6c0）；不知道时只用包里的朝向（`S_AttackPacketForNpc` 带目标朝向）。
            o.col<O_DIR>()[sa] = static_cast<u8>(e.v[AT_DIR]);
            if (const Slot st = o.buscar(static_cast<ObjId>(e.v[AT_OBJETIVO])); st != SIN_SLOT && st != sa) {
                const int dx = (o.col<O_X>()[st] > o.col<O_X>()[sa]) - (o.col<O_X>()[st] < o.col<O_X>()[sa]);
                const int dy = (o.col<O_Y>()[st] > o.col<O_Y>()[sa]) - (o.col<O_Y>()[st] < o.col<O_Y>()[sa]);
                for (int d = 0; d < 8; ++d)
                    if ((dx || dy) && DIR_DX[d] == dx && DIR_DY[d] == dy) o.col<O_DIR>()[sa] = static_cast<u8>(d);
            }
        }
    }
    // 命中在攻击的 "!" 帧出现。法术或箭在那里发出并飞到目标。
    u64 impacto = 0;
    if (sa != SIN_SLOT && m.sprites) {
        // 只有攻击（1）与受伤（2）叠加武器姿态（SetAction 0x4c96c0）；缺武器那一行就用动作本身。
        GfxId g = o.col<O_GFX>()[sa];
        const u8 base = static_cast<u8>(e.v[AT_ACCION]);
        u8 accion = base == ACC_ATACAR || base == ACC_DANADO ? static_cast<u8>(base + o.col<O_ESTADO>()[sa]) : base;
        if (!m.sprites->accion(g, accion)) accion = base;
        impacto = m.sprites->ms_hasta_impacto(g, accion);
        if (impacto != TablaSprites::SIN_IMPACTO) {  // 加速、勇猛…… 也会推动「!」这一帧
            const Ritmo rt = ritmo_de(m, sa, accion);
            impacto = static_cast<u32>(u64{impacto} * rt.num / rt.den);
        }
    }
    const bool con_impacto = impacto != TablaSprites::SIN_IMPACTO;
    if (!con_impacto) impacto = 0;
    if (e.v[AT_GFX] > 0) {
        EfectoVisual ef;
        ef.gfx = static_cast<GfxId>(e.v[AT_GFX]);
        ef.dir = static_cast<u8>(e.v[AT_DIR]);
        ef.x0 = e.v[AT_X0];
        ef.y0 = e.v[AT_Y0];
        ef.x1 = e.v[AT_X1];
        ef.y1 = e.v[AT_Y1];
        int celdas = std::max(std::abs(e.v[AT_X1] - e.v[AT_X0]), std::abs(e.v[AT_Y1] - e.v[AT_Y0]));
        ef.vuelo_ms = static_cast<u32>(std::max(1, celdas)) * MS_VUELO_CELDA;
        ef.inicio = inicio + impacto;
        if (m.sprites && m.sprites->flash_de_luz(ef.gfx)) ef.flash = 1;
        agregar_efecto(m, ef);
        impacto += ef.vuelo_ms;
    }
    // 命中时，目标在被击中的那一刻显示受伤。
    Slot so = o.buscar(static_cast<ObjId>(e.v[AT_OBJETIVO]));
    // 抖动只在攻击者的 "!" 帧发生（0x4c8950 → 0x4cbef0）：没有 "!" 的攻击从不抖（法术或箭在其图形到达时抖）。
    if (e.v[AT_GOLPE] && (con_impacto || e.v[AT_GFX] > 0) && so != SIN_SLOT && o.col<O_ESTADO>()[so] != ESTADO_MUERTO) {
        // 若受伤已经在显示（比如攻击补偿预测的、命中时刻还在将来），不要被服务器回显重启。
        const u64 t = o.col<O_TACCION>()[so];
        const bool ya = o.col<O_ACCION>()[so] == ACC_DANADO && (t >= ahora || ahora - t < 300);
        if (!ya) {
            o.col<O_ACCION>()[so] = ACC_DANADO;
            o.col<O_TACCION>()[so] = std::max(ahora, inicio + impacto);
            o.col<O_DANO_RAPIDO>()[so] = 1;  // [+0x11d]：按一半长度播
            fijar_ritmo(m, so);
        }
    }
    return;
}

// 事件总调度：把解码出来的事件按类型应用到世界状态。
void aplicar_eventos(Mundo& m, std::span<const Evento> eventos, u64 ahora) {
    TablaObjetos& o = m.objetos;
    for (const Evento& e : eventos) {
        switch (e.tipo) {
        case Ev::ENTRAR_JUEGO: m.en_juego = true; break;
        case Ev::ESTADO_PROPIO: {
            EstadoJugador& j = m.jugador;
            const i32 nivel_previo = j.nivel;
            j.id = e.id;
            j.nivel = e.v[EP_NIVEL];
            j.exp = e.v[EP_EXP];
            j.fue = e.v[EP_FUE];
            j.int_ = e.v[EP_INT];
            j.sab = e.v[EP_SAB];
            j.des = e.v[EP_DES];
            j.con = e.v[EP_CON];
            j.car = e.v[EP_CAR];
            j.hp = e.v[EP_HP];
            j.hp_max = e.v[EP_HPMAX];
            j.mp = e.v[EP_MP];
            j.mp_max = e.v[EP_MPMAX];
            j.ca = e.v[EP_CA];
            j.comida = e.v[EP_COMIDA];
            j.peso = e.v[EP_PESO];
            j.legal = e.v[EP_LEGAL];
            efecto_subida_nivel(m, nivel_previo, ahora);
            break;
        }
        case Ev::MAPA:
            if (m.mapa != e.v[0]) {
                // 换地图：之前的对象与段都不再有意义。
                ObjId yo = m.jugador.id;
                Slot s = o.buscar(yo);
                bool conservar = s != SIN_SLOT;
                u16 gfx = conservar ? o.col<O_GFX>()[s] : 0;
                o.limpiar();
                m.segmentos.clear();
                m.indice_segmentos.limpiar();
                m.puertas_cerradas.limpiar();
                if (conservar) o.col<O_GFX>()[o.insertar(yo)] = gfx;
            }
            m.mapa = static_cast<MapId>(e.v[0]);
            m.submarino = e.v[1] != 0;
            break;
        case Ev::PONER_OBJETO: {
            const bool existia = o.buscar(e.id) != SIN_SLOT;
            Slot s = o.insertar(e.id);
            const u8 accion_previa = existia ? o.col<O_ACCION>()[s] : u8{0xFF};
            const u64 t_previa = existia ? o.col<O_TACCION>()[s] : 0;
            o.col<O_X>()[s] = static_cast<u16>(e.v[OB_X]);
            o.col<O_Y>()[s] = static_cast<u16>(e.v[OB_Y]);
            o.col<O_XANT>()[s] = o.col<O_X>()[s];
            o.col<O_YANT>()[s] = o.col<O_Y>()[s];
            o.col<O_TMOV>()[s] = 0;
            // 速度字节 8 是第三加速器，不是步速（0x4843fb）。
            o.col<O_VEL>()[s] = e.v[OB_VEL] == 8 ? u8{0} : static_cast<u8>(e.v[OB_VEL]);
            o.col<O_TERCERA>()[s] = e.v[OB_VEL] == 8;
            o.col<O_BRAVE>()[s] = static_cast<u8>(e.v[OB_FLAGS] >> 4 & 7);  // 0x4cceff
            o.col<O_COLA>()[s].n = 0;  // 重新发来的对象（传送、换外观）会丢掉它原本等着做的事
            if (!existia) o.col<O_RAFAGA>()[s] = 0;
            o.col<O_CANTIDAD>()[s] = static_cast<u32>(e.v[OB_CANTIDAD]);
            o.col<O_CLAN>()[s] = static_cast<u32>(e.v[OB_CLAN]);
            if (e.id == m.jugador.id) m.jugador.rango_clan = e.v[OB_RANGO];
            o.col<O_LEGAL>()[s] = static_cast<i16>(e.v[OB_LEGAL]);
            o.col<O_DURMOV>()[s] = duracion_paso(m, static_cast<GfxId>(e.v[OB_GFX]), static_cast<u8>(e.v[OB_ESTADO]),
                                                 o.col<O_VEL>()[s]);
            o.col<O_DIR>()[s] = static_cast<u8>(e.v[OB_DIR]);
            o.col<O_GFX>()[s] = static_cast<u16>(e.v[OB_GFX]);
            o.col<O_ESTADO>()[s] = static_cast<u8>(e.v[OB_ESTADO]);
            // 出现时就是死的（地上的尸体）：直接画死亡的最后帧。
            o.col<O_ACCION>()[s] = e.v[OB_ESTADO] == ESTADO_MUERTO ? ACC_MORIR : 0xFF;
            o.col<O_TACCION>()[s] = 0;
            // 服务器在新状态的 `S_NPCPack` 之前就发 `S_DoActionGFX`（出现/隐藏）：让那个刚发生的动作继续，不要截断。
            if (existia && e.v[OB_ESTADO] != ESTADO_MUERTO && accion_previa != 0xFF && ahora - t_previa < 1500) {
                o.col<O_ACCION>()[s] = accion_previa;
                o.col<O_TACCION>()[s] = t_previa;
            }
            fijar_ritmo(m, s);
            if (e.id == m.jugador.id) m.jugador.muerto = e.v[OB_ESTADO] == ESTADO_MUERTO;
            // 三个 gfx 总是带光 14，不管服务器发什么（原版的 4ccf04）。
            const i32 gfx_luz = e.v[OB_GFX];
            o.col<O_LUZ>()[s] = gfx_luz == 0x17ae || gfx_luz == 0x17b7 || gfx_luz == 0x17ba ? u8{14} : static_cast<u8>(e.v[OB_LUZ]);
            o.col<O_HP>()[s] = static_cast<u8>(e.v[OB_HP]);
            o.col<O_FLAGS>()[s] = static_cast<u8>(e.v[OB_FLAGS]);
            o.col<O_NOMBRE>()[s] = guardar_texto(m, e.s[0]);
            o.col<O_TITULO>()[s] = guardar_texto(m, e.s[1]);
            o.col<O_NIVEL>()[s] = static_cast<u8>(e.v[OB_NIVEL]);
            o.col<O_MASCOTA>()[s] = static_cast<u8>(e.v[OB_MASCOTA]);
            break;
        }
        case Ev::LICOR: {
            if (const Slot sl = o.buscar(e.id); sl != SIN_SLOT && (e.v[0] == 8 || e.v[0] == 0))
                o.col<O_TERCERA>()[sl] = e.v[0] == 8;  // 0x4894a7
            if (e.id != m.jugador.id) break;
            EstadoJugador& j = m.jugador;
            if (e.v[0] == 8 || e.v[0] == 0) j.tercera = e.v[0] == 8;
            if (e.v[0] == 1 || e.v[0] == 0) j.borracho = e.v[0] == 1;
            // 服务器不发第三加速器的时间：是 600 秒（`L1BuffUtil`）。
            if (e.v[0] == 8) poner_efecto_activo(j, EA_TERCERA, 0, 600, ahora);
            if (e.v[0] == 0) poner_efecto_activo(j, EA_TERCERA, 0, 0, ahora);
            break;
        }
        case Ev::ANILLO: {
            const u8 bit = static_cast<u8>(1u << (e.v[0] & 7));
            m.jugador.anillos = static_cast<u8>(e.v[1] ? m.jugador.anillos | bit : m.jugador.anillos & ~bit);
            if (e.v[0] >= 0 && e.v[0] < 6) m.jugador.habilidad[e.v[0]] = static_cast<u8>(e.v[1]);
            break;
        }
        case Ev::NOMBRE_ROSA: {
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT) o.col<O_ROSA>()[s] = e.v[0] > 0 ? ahora + static_cast<u64>(e.v[0]) * 1000 : 0;
            break;
        }
        case Ev::MOVER_OBJETO:
            if (!encolar(m, e, ahora)) mover_objeto(m, e, ahora);
            break;
        case Ev::QUITAR_OBJETO: o.quitar(e.id); break;
        case Ev::CAMBIAR_DIRECCION: {
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT) o.col<O_DIR>()[s] = static_cast<u8>(e.v[0]);
            break;
        }
        case Ev::CAMBIO_FORMA: {
            // Polymorph：换精灵，用它自己的动画与速度（反加速器也一样，它按当前形态的精灵量）。
            Slot s = o.buscar(e.id);
            if (s == SIN_SLOT) break;
            const GfxId anterior = o.col<O_GFX>()[s];
            o.col<O_GFX>()[s] = static_cast<GfxId>(e.v[CF_GFX]);
            // 属性 113：新 gfx 指定一个效果，变成它时在对象上播放。
            if (m.sprites && anterior != o.col<O_GFX>()[s])
                if (const GfxId morfo = m.sprites->morfo(o.col<O_GFX>()[s])) {
                    EfectoVisual ef;
                    ef.gfx = morfo;
                    ef.objeto = e.id;
                    ef.inicio = ahora;
                    agregar_efecto(m, ef);
                }
            if (!e.v[CF_ARMA] && o.col<O_ESTADO>()[s] != ESTADO_MUERTO) o.col<O_ESTADO>()[s] = 0;
            if (!moviendose(m, s, ahora))
                o.col<O_DURMOV>()[s] = duracion_paso(m, o.col<O_GFX>()[s], o.col<O_ESTADO>()[s], o.col<O_VEL>()[s]);
            break;
        }
        case Ev::CAMBIO_VISUAL: {
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT) o.col<O_ESTADO>()[s] = static_cast<u8>(e.v[0]);
            break;
        }
        case Ev::ACCION_OBJETO:
            if (!encolar(m, e, ahora)) accion_objeto(m, e, ahora);
            break;
        case Ev::ATAQUE:
            if (!encolar(m, e, ahora)) ataque_objeto(m, e, ahora);
            break;
        case Ev::HECHIZOS:
            for (int i = 0; i < FILAS_HECHIZOS; ++i) {
                u8 bits = static_cast<u8>(static_cast<u32>(e.v[HZ_FILAS + i / 4]) >> (8 * (i % 4)));
                if (e.v[HZ_AGREGAR]) m.jugador.hechizos[i] |= bits;
                else m.jugador.hechizos[i] &= static_cast<u8>(~bits);
            }
            break;
        case Ev::EFECTO: {
            EfectoVisual ef;
            ef.gfx = static_cast<GfxId>(e.v[EF_GFX]);
            ef.objeto = e.id;
            ef.x0 = ef.x1 = e.v[EF_X];
            ef.y0 = ef.y1 = e.v[EF_Y];
            ef.inicio = ahora;
            if (gfx_con_flash(ef.gfx)) ef.flash = 2;
            if (ef.gfx > 0 && !e.v[EF_AREA]) agregar_efecto(m, ef);  // 范围效果由应用层分发
            // 对象上的 Triple Arrow（4394）与 Foe Slayer（7020）：接下来几次攻击时长三分之一（0x48babd）。
            if (ef.gfx == 0x112a || ef.gfx == 0x1b6c)
                if (const Slot sr = o.buscar(e.id); sr != SIN_SLOT) o.col<O_RAFAGA>()[sr] = ef.gfx == 0x112a ? 4 : 3;
            if (ef.gfx > 0 && !e.v[EF_AREA] && e.id == m.jugador.id && m.jugador.id != 0) {
                // 自己的 `S_SkillSound`：某些图形会启动一个按表时长计的 buff 格（exe 0x48a5c0）。
                if (ef.gfx == 0xbe) {
                    // 图形 0xbe：格子取决于自身精灵（exe 0x48a656）。格子 0x5b 替代 0x26；0x4f、0x50、0x51 与 0x84 互相替代。
                    const Slot yo = o.buscar(m.jugador.id);
                    const u32 sprite = yo == SIN_SLOT ? 0 : o.col<O_GFX>()[yo];
                    const int r = ranura_de_gfx_be(sprite);
                    if (r == 0x5b) poner_ranura(m.jugador, 0x26, 0, ahora);
                    if (r >= 0x4f && r != 0x5b)
                        for (int otro : {0x4f, 0x50, 0x51, 0x84})
                            if (otro != r) poner_ranura(m.jugador, otro, 0, ahora);
                    if (r >= 0) poner_ranura(m.jugador, r, sprite == 0x9d8 ? 300 : segundos_de_ranura(r), ahora);
                } else {
                    int r = ranura_de_skillsound(static_cast<u32>(ef.gfx));
                    if (ef.gfx == 0x1130 && ranura_activa(m.jugador, 0x42)) r = 0x42;
                    else if (ef.gfx == 0x16c1 && ranura_activa(m.jugador, 0x38)) r = 0x38;
                    else if (ef.gfx == 0xf47 && ranura_activa(m.jugador, 0x44)) quitar_ranura(m.jugador, 0x44);
                    else if (ef.gfx == 0x16c5 && ranura_activa(m.jugador, 0x24)) r = -1;
                    if (ef.gfx == 870) cancelacion_propia(m.jugador);
                    if (const i32 seg = segundos_de_ranura(r); seg > 0) poner_ranura(m.jugador, r, seg, ahora);
                    // 起始行（0x48b679 的尾部）：gfx 0x1130 在两个分支都静默；0x16c1 重启格子 0x38 时没有那一行。
                    if (r >= 0 && ef.gfx != 0x1130)
                        if (const u16 msg = mensaje_inicio_ranura(r); msg && m.jugador.n_fin_pendientes < MAX_FIN_PENDIENTES)
                            m.jugador.fin_pendientes[m.jugador.n_fin_pendientes++] = {msg, ahora};
                }
            }
            break;
        }
        case Ev::VELOCIDAD: {
            const u8 tipo = static_cast<u8>(e.v[VE_TIPO]);
            if (e.id == m.jugador.id) {
                EstadoJugador& j = m.jugador;
                (e.v[VE_CLASE] == VE_HASTE ? j.haste : j.brave) = tipo;
                if (e.v[VE_CLASE] == VE_HASTE) poner_efecto_activo(j, EA_HASTE, tipo, tipo ? e.v[VE_SEG] : 0, ahora);
                else if (tipo == 0) {  // 类型 0 会清掉勇猛 2、0x25 与 0x6e 三个格
                    poner_efecto_activo(j, EA_BRAVE, 0, 0, ahora);
                } else {
                    poner_efecto_activo(j, EA_BRAVE, tipo_brave(tipo, j.clase), e.v[VE_SEG], ahora);
                }
            }
            // 别人的步：快或慢（brave 的提前到达并自行接续）。
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT && e.v[VE_CLASE] == VE_HASTE) o.col<O_VEL>()[s] = tipo <= 2 ? tipo : 0;
            if (s != SIN_SLOT && e.v[VE_CLASE] == VE_BRAVE) o.col<O_BRAVE>()[s] = tipo;
            break;
        }
        case Ev::ICONO_EFECTO: {
            if (e.v[IE_CLASE] == IE_CONTEXTO) break;  // 这种情况由应用层处理（需要职业信息）：见 icono_de_caja
            static constexpr u8 CLASES[] = {EA_ESCUDO, EA_AURA, EA_ICONO, EA_FUERZA, EA_DESTREZA, EA_EVA};
            poner_efecto_activo(m.jugador, CLASES[e.v[IE_CLASE]], static_cast<u8>(e.v[IE_TIPO]), e.v[IE_SEG], ahora);
            break;
        }
        case Ev::HP_OBJETO: {
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT) o.col<O_HP>()[s] = static_cast<u8>(e.v[0]);
            break;
        }
        case Ev::LUZ: {
            Slot s = o.buscar(e.id);
            if (s == SIN_SLOT) break;
            // 原版的 sub_4681f0：自己的最小是 5，其 20 是法术 LIGHT（半径 14）；别人的 20 当 5 用。
            int luz = e.v[0];
            if (e.id == m.jugador.id) {
                m.jugador.luz_hechizo = luz == 20;
                luz = luz == 20 ? 14 : std::max(luz, 5);
            } else if (luz == 20) {
                luz = 5;
            }
            o.col<O_LUZ>()[s] = static_cast<u8>(luz);
            break;
        }
        case Ev::HORA_JUEGO: m.hora = e.v[0]; ++m.hora_n; break;
        case Ev::CLIMA: {
            // `S_Weather`（原版的 489c82）：0xTN，类型与强度。每种类型各存各的：服务器发 0x13 然后 0x00，关掉雪、留下雨。强度大于 3 当 0。类型 0x20 L1J 不发，不知道是什
            // 么。
            const int tipo = e.v[0] & 0xF0, n = e.v[0] & 0x0F;
            const u8 intensidad = static_cast<u8>(n <= 3 ? n : 0);
            if (tipo == 0x00) m.nieve = intensidad;
            else if (tipo == 0x10) m.lluvia = intensidad;
            break;
        }
        case Ev::HP: m.jugador.hp = e.v[0]; m.jugador.hp_max = e.v[1]; break;
        case Ev::MP: m.jugador.mp = e.v[0]; m.jugador.mp_max = e.v[1]; break;
        case Ev::EXPERIENCIA: {
            const i32 nivel_previo = m.jugador.nivel;
            m.jugador.nivel = e.v[0];
            m.jugador.exp = e.v[1];
            efecto_subida_nivel(m, nivel_previo, ahora);
            break;
        }
        case Ev::LEGAL: {
            if (e.id == m.jugador.id) m.jugador.legal = e.v[0];
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT) o.col<O_LEGAL>()[s] = static_cast<i16>(e.v[0]);
            break;
        }
        case Ev::CAMBIO_NOMBRE: {
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT) o.col<O_NOMBRE>()[s] = guardar_texto(m, e.s[0]);
            break;
        }
        case Ev::TITULO: {
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT) o.col<O_TITULO>()[s] = guardar_texto(m, e.s[0]);
            break;
        }
        case Ev::CLAN_EMBLEMA_OBJETO: {  // 3.80C 的徽章同步：对象的血盟（徽章）id 变了
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT) o.col<O_CLAN>()[s] = static_cast<u32>(e.v[0]);
            break;
        }
        case Ev::SP_MR: m.jugador.sp = e.v[0]; m.jugador.mr = e.v[1]; break;
        case Ev::DEFENSA: {
            EstadoJugador& j = m.jugador;
            j.ca = e.v[DF_CA];
            j.fuego = e.v[DF_FUEGO];
            j.agua = e.v[DF_AGUA];
            j.viento = e.v[DF_VIENTO];
            j.tierra = e.v[DF_TIERRA];
            break;
        }
        case Ev::ATRIBUTOS: {
            EstadoJugador& j = m.jugador;
            j.fue = e.v[EP_FUE];
            j.int_ = e.v[EP_INT];
            j.sab = e.v[EP_SAB];
            j.des = e.v[EP_DES];
            j.con = e.v[EP_CON];
            j.car = e.v[EP_CAR];
            j.peso = e.v[EP_PESO];
            break;
        }
        // `S_PacketBox` 的注释写"30 步"，但服务器发的和 `S_OwnCharStatus` 一样的 240 量程（核过：同一角色两个包里都是 106）。
        case Ev::PESO: m.jugador.peso = e.v[0]; break;
        case Ev::COMIDA: m.jugador.comida = e.v[0]; break;
        case Ev::PUERTA: {
            const u64 k = (static_cast<u64>(e.v[PU_X]) << 16) | static_cast<u64>(e.v[PU_Y]);
            if (e.v[PU_BLOQUEADA]) m.puertas_cerradas.poner(k, 1);
            else m.puertas_cerradas.quitar(k);
            break;
        }
        case Ev::INVISIBLE: {
            Slot s = o.buscar(e.id);
            if (s == SIN_SLOT) break;
            u8& f = o.col<O_FLAGS>()[s];
            f = static_cast<u8>(e.v[0] ? f | FLAG_INVISIBLE : f & ~FLAG_INVISIBLE);
            break;
        }
        case Ev::RESUCITAR: {
            Slot s = o.buscar(e.id);
            if (s != SIN_SLOT && o.col<O_ESTADO>()[s] == ESTADO_MUERTO) {
                o.col<O_ESTADO>()[s] = 0;  // 紧随其后的 S_CharVisualUpdate 会补上武器
                o.col<O_ACCION>()[s] = 0xFF;
            }
            if (e.id == m.jugador.id) m.jugador.muerto = false;
            break;
        }
        case Ev::VENENO: {
            Slot s = o.buscar(e.id);
            if (s == SIN_SLOT) break;
            u8& f = o.col<O_FLAGS>()[s];
            f = static_cast<u8>((f & ~(FLAG_VENENO | FLAG_CONGELADO)) | (e.v[VE_VERDE] ? FLAG_VENENO : 0) |
                                (e.v[VE_GRIS] ? FLAG_CONGELADO : 0));
            break;
        }
        case Ev::PARALISIS: {
            const u8 t = static_cast<u8>(e.v[0]);
            // 眩晕（22 / 23）与束缚（24 / 25）也显示各自的 buff 格（0x3e、0x3d）。
            if (t == ATURDIDO || t == ATADO) poner_ranura(m.jugador, t == ATURDIDO ? 0x3e : 0x3d, segundos_de_ranura(t == ATURDIDO ? 0x3e : 0x3d), ahora);
            if (t == ATURDIDO + 1 || t == ATADO + 1) poner_ranura(m.jugador, t == ATURDIDO + 1 ? 0x3e : 0x3d, 0, ahora);
            if (t == PARALISIS || t == PARALISIS_2 || t == SUENO || t == CONGELADO || t == ATURDIDO || t == ATADO)
                m.jugador.inmovil = t;
            else if (t != 7 && t == m.jugador.inmovil + 1)
                m.jugador.inmovil = 0;
            break;
        }
        case Ev::MENSAJE_SERVIDOR: {
            // 管格子 0x3f 的消息：0x11e 用 atoi(arg) * 20 秒设置，0x120 清掉，0x99 设表里的默认值。
            const int id = e.v[MS_ID];
            if (id == 0x11e) {
                i32 n = 0;
                for (char ch : e.s[0]) {
                    if (ch < '0' || ch > '9') break;
                    n = std::min(n * 10 + (ch - '0'), 100000);
                }
                poner_ranura(m.jugador, 0x3f, n * 20, ahora);
            } else if (id == 0x120) {
                poner_ranura(m.jugador, 0x3f, 0, ahora);
            } else if (id == 0x99) {
                poner_ranura(m.jugador, 0x3f, segundos_de_ranura(0x3f), ahora);
            }
            break;
        }
        case Ev::CEGUERA: m.jugador.ceguera = static_cast<u8>(e.v[0]); break;
        default: break;
        }
    }
    aplicar_inventario(m.inventario, eventos);
}

namespace {

constexpr u32 SEG_NO_EXISTE = 0xFFFFFFFFu, SEG_CARGANDO = 0xFFFFFFFEu;

// 分段地图的缓存键：地图 id 与段坐标。
u64 clave_segmento(MapId mapa, int x, int y) {
    return (static_cast<u64>(mapa) << 32) | (static_cast<u64>(x >> 6) << 16) | static_cast<u64>(y >> 6);
}

// 把一个加载好的段放进缓存（会淘汰旧段）。
void guardar_segmento(Mundo& m, u64 k, SegmentoMapa&& s) {
    m.indice_segmentos.poner(k, static_cast<u32>(m.segmentos.size()));
    m.segmentos.push_back(std::move(s));
}

}  // 匿名命名空间结束

// `LIN_MAPAS`：生成地图的目录（见 `generador_mapas/`）。那里有同名 `.mg` 段就用它代替安装里的，不弄脏安装。只在开发时；否则用安装里的 `.s32`（或 `.seg`）。
static std::string ruta_segmento(const Recursos& rec, MapId mapa, int x, int y) {
    if (const char* base = std::getenv("LIN_MAPAS"); base && *base) {
        char seg[48];
        std::snprintf(seg, sizeof seg, "/%u/%04x%04x.mg", static_cast<unsigned>(mapa),
                      (x >> 6) + 0x7E00, (y >> 6) + 0x7E00);
        std::string ruta = base;
        ruta += seg;
        if (std::filesystem::exists(ruta)) return ruta;
    }
    const std::string ruta = rec.ruta_archivo(nombre_segmento(mapa, x, y));
    // 没有 `.s32` 时用旧的 `.seg` 格式：Chaotic Temple 与 Gludio 北部只有这种。
    if (!std::filesystem::exists(ruta)) {
        std::string nombre = nombre_segmento(mapa, x, y);
        nombre.replace(nombre.size() - 3, 3, "seg");
        const std::string seg = rec.ruta_archivo(nombre);
        if (std::filesystem::exists(seg)) return seg;
    }
    return ruta;
}

// 查一个段是不是已经在缓存里，没有返回空。
const SegmentoMapa* segmento_cargado(Mundo& m, const Recursos& rec, int x, int y) {
    if (x < 0 || y < 0) return nullptr;
    const u64 k = clave_segmento(m.mapa, x, y);
    if (const u32* i = m.indice_segmentos.buscar(k)) return *i >= SEG_CARGANDO ? nullptr : &m.segmentos[*i];
    if (!m.cargador) m.cargador = std::make_unique<CargadorSegmentos>();
    m.cargador->pedir(ruta_segmento(rec, m.mapa, x, y), k, x & ~63, y & ~63);
    m.indice_segmentos.poner(k, SEG_CARGANDO);
    return nullptr;
}

// 按玩家位置请求周围的地图段，并释放走远的那些。
void actualizar_segmentos(Mundo& m, int x, int y, int radio) {
    if (m.cargador) {
        m.cargador->recoger(m.segmentos_hechos);
        for (CargadorSegmentos::Hecho& h : m.segmentos_hechos) {
            // 不再需要时（换地图，或用 `segmento()` 就地加载了）就丢弃。
            u32* i = m.indice_segmentos.buscar(h.clave);
            if (!i || *i != SEG_CARGANDO) continue;
            if (h.ok) guardar_segmento(m, h.clave, std::move(h.s));
            else *i = SEG_NO_EXISTE;
        }
        m.segmentos_hechos.clear();
    }
    // 远处的会释放（每个约 100 KB）：最后那个占被走的那个的位置。
    for (size_t i = 0; i < m.segmentos.size();) {
        const SegmentoMapa& s = m.segmentos[i];
        if (std::abs((s.base_x >> 6) - (x >> 6)) <= radio && std::abs((s.base_y >> 6) - (y >> 6)) <= radio) {
            ++i;
            continue;
        }
        m.indice_segmentos.quitar(clave_segmento(m.mapa, s.base_x, s.base_y));
        if (i + 1 < m.segmentos.size()) {
            m.segmentos[i] = std::move(m.segmentos.back());
            m.indice_segmentos.poner(clave_segmento(m.mapa, m.segmentos[i].base_x, m.segmentos[i].base_y), static_cast<u32>(i));
        }
        m.segmentos.pop_back();
    }
}

// 取一格所在的段：缓存命中就用，否则现场加载。
const SegmentoMapa* segmento(Mundo& m, const Recursos& rec, int x, int y) {
    if (x < 0 || y < 0) return nullptr;
    const u64 k = clave_segmento(m.mapa, x, y);
    if (const u32* i = m.indice_segmentos.buscar(k); i && *i != SEG_CARGANDO)
        return *i == SEG_NO_EXISTE ? nullptr : &m.segmentos[*i];
    std::vector<u8> datos;
    SegmentoMapa s;
    const std::string ruta = ruta_segmento(rec, m.mapa, x, y);
    bool ok = leer_archivo(ruta, datos) && decodificar_segmento(ruta, datos, x & ~63, y & ~63, s);
    // Linux：目录可能是 "map" 也可能是 "Map"；`leer_archivo` 用 `ruta_real` 解决。
    if (!ok) {
        m.indice_segmentos.poner(k, SEG_NO_EXISTE);
        return nullptr;
    }
    guardar_segmento(m, k, std::move(s));
    return &m.segmentos.back();
}

// 这一格能不能走（看地形与阻挡物件）。
bool celda_pasable(Mundo& m, const Recursos& rec, int x, int y) {
    const SegmentoMapa* s = segmento(m, rec, x, y);
    if (!s) return false;
    if (m.puertas_cerradas.buscar((static_cast<u64>(x) << 16) | static_cast<u64>(y))) return false;
    int lx = x - s->base_x, ly = y - s->base_y;
    // 属性的位 0 = 半格阻塞（对服务器地图核过）。
    return !((s->atributo_en(lx, ly, 0) & 1) && (s->atributo_en(lx, ly, 1) & 1));
}

// 这一格的区域类型（普通、安全、战斗等）。
TipoZona tipo_zona_celda(Mundo& m, const Recursos& rec, int x, int y) {
    const SegmentoMapa* s = segmento(m, rec, x, y);
    if (!s) return TipoZona::NORMAL;
    return tipo_zona_de_atributo(s->atributo_en(x - s->base_x, y - s->base_y, 0));
}

// 这一格是不是传送点。
bool es_portal(Mundo& m, const Recursos& rec, int x, int y) {
    const SegmentoMapa* s = segmento(m, rec, x, y);
    if (!s) return false;
    for (const PortalMapa& p : s->portales)
        if (s->base_x + p.x == x && s->base_y + p.y == y) return true;
    return false;
}

// 复活/重开：重置玩家状态（对应 C_Restart）。
void reiniciar_jugador(Mundo& m) {
    TablaObjetos& o = m.objetos;
    ObjId yo = m.jugador.id;
    Slot s = o.buscar(yo);
    u16 gfx = s != SIN_SLOT ? o.col<O_GFX>()[s] : 0;
    o.limpiar();
    if (s != SIN_SLOT) {
        Slot n = o.insertar(yo);
        o.col<O_GFX>()[n] = gfx;
        o.col<O_ACCION>()[n] = 0xFF;
    }
    m.jugador.muerto = false;
    m.jugador.inmovil = 0;
    m.jugador.ceguera = 0;
}

// 一步的时长：取精灵走路动画的长度，再按速度修正。
u16 duracion_paso(const Mundo& m, GfxId gfx, u8 arma, u8 velocidad) {
    if (arma == ESTADO_MUERTO) arma = 0;
    u32 ms = 0;
    if (m.sprites) {
        ms = m.sprites->duracion_ms(gfx, static_cast<u8>(ACC_CAMINAR + arma));
        if (ms == 0) ms = m.sprites->duracion_ms(gfx, ACC_CAMINAR);
    }
    if (ms == 0) ms = DURACION_PASO_MS;
    if (velocidad == 1) ms = ms * 3 / 4;
    else if (velocidad == 2) ms = ms * 4 / 3;
    return static_cast<u16>(ms < 0xFFFF ? ms : 0xFFFF);
}

// 基础动作叠上当前武器的动作变体。
u8 accion_con_arma(const Mundo& m, Slot s, u8 base) {
    const TablaObjetos& o = m.objetos;
    const u8 estado = o.col<O_ESTADO>()[s];
    if ((base != ACC_ATACAR && base != ACC_DANADO) || estado == ESTADO_MUERTO) return base;
    const u8 a = static_cast<u8>(base + estado);
    return !m.sprites || m.sprites->accion(o.col<O_GFX>()[s], a) ? a : base;
}

// 算这次动作的节奏（分子/分母，按动作与武器）。
Ritmo ritmo_accion(const Mundo& m, Slot s, u8 accion) {
    const TablaObjetos& o = m.objetos;
    Ritmo r;
    auto por = [&r](u32 num, u32 den) { r.num *= num, r.den *= den; };
    if (o.col<O_COLA>()[s].n >= 2) por(1, 2);  // 恢复一个队列
    // [+0x11d]：一次攻击的伤害减半，用武器那一行，缺了就用伤害那一行（`accion_con_arma`）。
    if (o.col<O_DANO_RAPIDO>()[s] && o.col<O_ACCION>()[s] == ACC_DANADO &&
        (accion == static_cast<u8>(o.col<O_ESTADO>()[s] + ACC_DANADO) || accion == ACC_DANADO))
        por(1, 2);
    // Triple Arrow / Foe Slayer 的快速攻击：剑、斧、弓、矛与双手剑的攻击行。
    if (o.col<O_RAFAGA>()[s] > 0 && (accion == 5 || accion == 12 || accion == 21 || accion == 25 || accion == 51)) por(1, 3);
    if (o.col<O_TERCERA>()[s]) por(29, 32);
    if (o.col<O_VEL>()[s] == 1) por(3, 4);
    else if (o.col<O_VEL>()[s] == 2) por(2, 1);
    // Brave：药水（1）乘 3/4、精灵 wafer（3）乘 7/8、blood lust（6）在动作上乘 3/4；Holy Walk（4）只加快步。
    switch (o.col<O_BRAVE>()[s]) {
    case 1: case 6: por(3, 4); break;
    case 3: por(7, 8); break;
    case 5: por(3, 8); break;
    default: break;
    }
    return r;
}

// 把当前动作的节奏固定下来记进对象，之后不再重算。
void fijar_ritmo(Mundo& m, Slot s) {
    TablaObjetos& o = m.objetos;
    const u8 base = o.col<O_ACCION>()[s];
    if (base == 0xFF) {
        o.col<O_RITMO>()[s] = 0;
        return;
    }
    const Ritmo r = ritmo_accion(m, s, accion_con_arma(m, s, base));
    // num ≤ 29·2·7 = 406，den ≤ 2·2·3·32·4·8 = 12288：16 位装得下
    o.col<O_RITMO>()[s] = (r.num << 16) | (r.den & 0xFFFF);
}

// 取某个动作的节奏；没固定过就现算。
Ritmo ritmo_de(const Mundo& m, Slot s, u8 accion) {
    const TablaObjetos& o = m.objetos;
    const u32 fijo = o.col<O_RITMO>()[s];
    const u8 base = o.col<O_ACCION>()[s];
    if (fijo && base != 0xFF && accion == accion_con_arma(m, s, base)) return {fijo >> 16, fijo & 0xFFFF};
    return ritmo_accion(m, s, accion);
}

namespace {
// 进行中单次动作的结束（没有或不知道时 0），带其帧系数。
u64 fin_accion(const Mundo& m, Slot s) {
    const TablaObjetos& o = m.objetos;
    const u8 base = o.col<O_ACCION>()[s];
    if (base == 0xFF || !m.sprites || o.col<O_ESTADO>()[s] == ESTADO_MUERTO) return 0;
    const u8 accion = accion_con_arma(m, s, base);
    const RangoAccion* r = m.sprites->accion(o.col<O_GFX>()[s], accion);
    if (!r || r->velocidad == 0) return 0;
    const Ritmo rt = ritmo_de(m, s, accion);
    return o.col<O_TACCION>()[s] + u64{m.sprites->ticks(*r)} * 1000 * rt.num / (u64{r->velocidad} * rt.den);
}
}  // 匿名命名空间结束

// 对象是否还忙（当前动作或队列没走完）。
bool ocupado(const Mundo& m, Slot s, u64 ahora) {
    const TablaObjetos& o = m.objetos;
    if (o.col<O_COLA>()[s].n > 0 || moviendose(m, s, ahora)) return true;
    // 还没开始的动作（等攻击者 "!" 的抖动）不占对象。
    return o.col<O_TACCION>()[s] <= ahora && ahora < fin_accion(m, s);
}

// 推进忙碌队列：前一个动作结束就接着做下一个。
void avanzar_colas(Mundo& m, u64 ahora) {
    TablaObjetos& o = m.objetos;
    for (Slot s = 0; s < o.tamano(); ++s) {
        while (o.col<O_COLA>()[s].n > 0) {
            // 下一个从当前结束处开始，于是步与步之间没有停顿。
            const u64 fin_paso = o.col<O_TMOV>()[s] + o.col<O_DURMOV>()[s];
            const u64 fa = o.col<O_TACCION>()[s] <= ahora ? fin_accion(m, s) : 0;
            const u64 fin = std::max(fin_paso, fa);
            if (fin > ahora) break;
            ColaObjeto& c = o.col<O_COLA>()[s];
            const Evento e = c.e[0];
            std::copy(c.e + 1, c.e + c.n, c.e);
            --c.n;
            const u64 t = std::max(fin, ahora > 1000 ? ahora - 1000 : u64{0});
            const ObjId id = o.ids()[s];
            switch (e.tipo) {
            case Ev::MOVER_OBJETO: mover_objeto(m, e, t); break;
            case Ev::ACCION_OBJETO: accion_objeto(m, e, t); break;
            default: ataque_objeto(m, e, t); break;
            }
            if (o.buscar(id) != s) break;  // 处理函数从不移除对象，但以防万一
        }
    }
}

// 是否正在走（还没走到目标格）。
bool caminando(const Mundo& m, Slot s, u64 ahora) {
    const TablaObjetos& o = m.objetos;
    return o.col<O_TMOV>()[s] > 0 && ahora < o.col<O_TMOV>()[s] + o.col<O_DURMOV>()[s] * 5u / 4u;
}

// 是否在移动（走路或带位移的动作）。
bool moviendose(const Mundo& m, Slot s, u64 ahora) {
    const TablaObjetos& o = m.objetos;
    return ahora < o.col<O_TMOV>()[s] + o.col<O_DURMOV>()[s];
}

// 这一步的起点（格子坐标），移动动画从这里插值。
void origen_paso(const Mundo& m, Slot s, u64 ahora, i32& x, i32& y) {
    const TablaObjetos& o = m.objetos;
    x = o.col<O_X>()[s];
    y = o.col<O_Y>()[s];
    if (moviendose(m, s, ahora)) {
        u8 d = o.col<O_DIR>()[s] & 7;
        x -= DIR_DX[d];
        y -= DIR_DY[d];
    }
}

// 当前动画帧的插值进度（0..1）。
double fraccion_frame(const Mundo& m, Slot s, u64 ahora) {
    if (!moviendose(m, s, ahora)) return 0.0;
    const TablaObjetos& o = m.objetos;
    const u64 transcurrido = ahora - o.col<O_TMOV>()[s], duracion = o.col<O_DURMOV>()[s];
    const RangoAccion* r = nullptr;
    if (m.sprites) {
        const GfxId gfx = o.col<O_GFX>()[s];
        if (m.sprites->zancada(gfx)) r = m.sprites->accion(gfx, m.sprites->accion_caminar(gfx, o.col<O_ZANCADA>()[s]));
        if (!r) r = m.sprites->accion(gfx, static_cast<u8>(ACC_CAMINAR + o.col<O_ESTADO>()[s]));
        if (!r) r = m.sprites->accion(gfx, ACC_CAMINAR);
    }
    u32 total = r ? m.sprites->ticks(*r) : 0;
    if (total == 0) return static_cast<double>(transcurrido * 4 / duracion) / 4.0;
    // 与 `TablaSprites::frame_en` 同一个整数算式，周期 = 步时长，使可见帧与这个小数在同一刻变化。
    u64 tt = transcurrido * total / duracion;
    u64 acumulado = 0;
    for (u32 i = 0; i < r->cantidad; ++i) {
        u32 d = m.sprites->frame(r->primer + i).duracion;
        if (tt < acumulado + d) return static_cast<double>(acumulado) / total;
        acumulado += d;
    }
    return 0.0;
}

// 屏幕上要画的位置（已按帧插值）。
void posicion_visible(const Mundo& m, Slot s, u64 ahora, double& x, double& y) {
    i32 x0, y0;
    origen_paso(m, s, ahora, x0, y0);
    double avance = fraccion_frame(m, s, ahora);
    u8 d = m.objetos.col<O_DIR>()[s] & 7;
    x = x0 + avance * DIR_DX[d];
    y = y0 + avance * DIR_DY[d];
}

// 平滑插值后的位置（给摄像机与绘制排序用）。
void posicion_interpolada(const Mundo& m, Slot s, u64 ahora, double& x, double& y) {
    const TablaObjetos& o = m.objetos;
    double t = 1.0;
    if (moviendose(m, s, ahora)) {
        t = static_cast<double>(ahora - o.col<O_TMOV>()[s]) / o.col<O_DURMOV>()[s];
    }
    x = o.col<O_XANT>()[s] + (o.col<O_X>()[s] - o.col<O_XANT>()[s]) * t;
    y = o.col<O_YANT>()[s] + (o.col<O_Y>()[s] - o.col<O_YANT>()[s]) * t;
}

}  // lin 命名空间结束
