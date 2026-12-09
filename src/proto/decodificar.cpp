// 格式取自 L1J-JP 3.63c 的 `S_*.java` 类，并用 `herramientas/prueba_login.py` 对本地服务器验证过。
#include "proto/decodificar.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include "recursos/big5.h"

namespace lin {

namespace {

struct Lector : LectorBinario {
    Arena* arena;
    PerfilProtocolo perfil;
    // 读一个字节（u8）。
    u8 c() { return u8_(); }
    // 读一个小端 u16。
    u16 h() { return u16_(); }
    // 读一个小端 u32。
    u32 d() { return u32_(); }
    // N 字节小端转 i32：宽度由协议档给出，不看版本。
    i32 leer(u8 n) {
        u32 v = 0;
        for (u8 i = 0; i < n; ++i) v |= static_cast<u32>(c()) << (8 * i);
        return static_cast<i32>(v);
    }
    // 生命与魔力：宽度由协议档决定（3.63 前 2 字节，3.80C 里 4 字节）。
    i32 vida() { return leer(perfil.bytes_vida); }
    // 以 `\0` 结尾的 CP949 字符串，复制到本帧的 arena。
    std::string_view s() {
        size_t ini = pos;
        while (pos < datos.size() && datos[pos] != 0) ++pos;
        std::string_view v(reinterpret_cast<const char*>(datos.data() + ini), pos - ini);
        if (pos < datos.size()) ++pos;
        else error = true;
        if (perfil.texto_big5) {
            static thread_local std::string utf8;
            big5_a_utf8(v, utf8);
            return arena->copiar(utf8);
        }
        return arena->copiar(v);
    }
};

using Decodificador = bool (*)(Lector&, Evento&);

// 自身角色的 CA，同原版的显示（0x4b0c16、0x4b4ce2、0x4b3b09）：字节 [0x8f07df] 带符号扩展，然后把 ≥ 0x28 的都减 0x100，于是协议里 0x28..0x7f 读成 −216..−1
// 29，而不是 +40..+127。
int ca_original(u8 b) { return b >= 0x28 ? static_cast<int>(b) - 256 : b; }

// 不认识的包：读完就丢，返回 false。
bool ignorar(Lector&, Evento& e) { e.tipo = Ev::IGNORADO; return true; }

// `S_ServerVersion`：c c d d d d d c c c d d h
bool version(Lector& l, Evento& e) { e.tipo = Ev::VERSION_SERVIDOR; l.c(); e.v[0] = l.c(); return true; }
// `S_LoginResult`：c 原因（0 正常，8 账号/密码，22 账号使用中，7 已存在）
bool login(Lector& l, Evento& e) { e.tipo = Ev::RESULTADO_LOGIN; e.v[0] = l.c(); return true; }
// 服务器公告文本（S_Message）。
bool noticias(Lector& l, Evento& e) { e.tipo = Ev::NOTICIAS; e.s[0] = l.s(); return true; }
// `S_CharAmount`：c 数量，c 上限
bool cantidad(Lector& l, Evento& e) { e.tipo = Ev::CANTIDAD_PERSONAJES; e.v[0] = l.c(); e.v[1] = l.c(); return true; }
// `S_CharPacks` / `S_NewCharPacket`：s 名字、s 血盟、c 职业、c 性别、h 阵营、h hp、h mp、c ca、c 等级、c 力、c 敏、c 体、c 智、c 魅、c 精、c 0、d 生日、c
//  校验
bool personaje(Lector& l, Evento& e) {
    e.tipo = (e.origen == Srv::NEWCHARPACK) ? Ev::PERSONAJE_NUEVO : Ev::PERSONAJE;
    e.s[0] = l.s();
    e.s[1] = l.s();
    e.v[PJ_CLASE] = l.c();
    e.v[PJ_SEXO] = l.c();
    e.v[PJ_LEGAL] = static_cast<i16>(l.h());
    e.v[PJ_HP] = l.h();
    e.v[PJ_MP] = l.h();
    e.v[PJ_CA] = ca_original(l.c());
    e.v[PJ_NIVEL] = l.c();
    e.v[PJ_FUE] = l.c();
    e.v[PJ_DES] = l.c();
    e.v[PJ_CON] = l.c();
    e.v[PJ_SAB] = l.c();
    e.v[PJ_CAR] = l.c();
    e.v[PJ_INT] = l.c();
    e.v[PJ_GM] = l.quedan(1) ? l.c() : 0;  // 「是管理员」字节（S_CharPacks）：用来打开 GM 快捷键
    return true;
}
// `S_CharCreateStatus`：c 原因（2 正常，6 已存在，9 名字无效，21 分配/数量）
bool crear(Lector& l, Evento& e) { e.tipo = Ev::RESULTADO_CREAR; e.v[0] = l.c(); return true; }
// 角色被删除的回执。
bool borrado(Lector& l, Evento& e) { e.tipo = Ev::PERSONAJE_BORRADO; e.v[0] = l.c(); return true; }
// 进入世界成功的回执。
bool entrar(Lector&, Evento& e) { e.tipo = Ev::ENTRAR_JUEGO; return true; }
// 被服务器断开（带原因码）。
bool desconexion(Lector&, Evento& e) { e.tipo = Ev::DESCONECTADO; return true; }
// `S_OwnCharStatus`：d id、c 等级、d exp、c 力 精 智 体 魅、h hp/hpmax mp mpmax、c ca、d 时间、c 食物、c 重量、h 阵营、c 火 水 风 地、d 死亡数
bool estado(Lector& l, Evento& e) {
    e.tipo = Ev::ESTADO_PROPIO;
    e.id = l.d();
    e.v[EP_NIVEL] = l.c();
    e.v[EP_EXP] = static_cast<i32>(l.d());
    for (int i = EP_FUE; i <= EP_CAR; ++i) e.v[i] = l.c();
    e.v[EP_HP] = l.vida();
    e.v[EP_HPMAX] = l.vida();
    e.v[EP_MP] = l.vida();
    e.v[EP_MPMAX] = l.vida();
    e.v[EP_CA] = ca_original(l.c());
    l.d();
    e.v[EP_COMIDA] = l.c();
    e.v[EP_PESO] = l.c();
    e.v[EP_LEGAL] = static_cast<i16>(l.h());
    return true;
}
// `S_MapID`：h 地图、c 水下（后面 8 个字节为 0）。`S_WarTime` 用同一个 opcode（150）：h 6、s 时区、c c c、6 ×（d 时间、c 0）。靠长度区分（`S_MapID` 11 字节）
// 。时间：从 1997-01-01 17:00（本地）起的分钟，减 1200，除以 182（`S_WarTime.java`）；返回从 1970-01-01 00:00 起的分钟。
constexpr i32 MINUTOS_1997 = 9862 * 1440 + 17 * 60;  // 1997-01-01 17:00 距 1970 年的秒数
// `S_WarTime`：h 数量（最多 6）、s 时区、c c c、数量 ×（d 时间、c 0）。在 s3ep1 / tw380 是独立 opcode。
bool tiempo_guerra(Lector& l, Evento& e) {
    e.tipo = Ev::FECHA_ASEDIO;
    const int n = std::min<int>(l.h(), 6);
    e.s[0] = l.s();
    l.c();
    l.c();
    l.c();
    int validas = 0;
    for (int i = 0; i < n && !l.error; ++i) {
        // 按 i64 读；装不进 i32 的日期（服务器给了荒谬值）直接丢弃，而不是截成另一个乱日期。
        const i64 m = MINUTOS_1997 + 1200 + static_cast<i64>(static_cast<i32>(l.d())) * 182;
        l.c();
        if (m >= INT32_MIN && m <= INT32_MAX) e.v[FA_MINUTOS + validas++] = static_cast<i32>(m);
    }
    e.v[FA_N] = validas;
    return !l.error;
}
// 地图变更：地图 id 与坐标（含水下标记）。
bool mapa(Lector& l, Evento& e) {
    if (l.quedan(30)) return tiempo_guerra(l, e);  // jp363 共用这个 opcode：按长度区分
    e.tipo = Ev::MAPA;
    e.v[0] = l.h();
    e.v[1] = l.c();
    return true;
}
// `S_*Pack`（角色、NPC、门…）：h x、h y、d id、h gfx、c 状态/武器、c 方向、c 光、c 速度、d exp、h 阵营、s 名字、s 称号、c flags、d 血盟、s 血盟、s ?、c ?、c hp
// %
bool poner(Lector& l, Evento& e) {
    e.tipo = Ev::PONER_OBJETO;
    e.v[OB_X] = l.h();
    e.v[OB_Y] = l.h();
    e.id = l.d();
    e.v[OB_GFX] = l.h();
    e.v[OB_ESTADO] = l.c();
    e.v[OB_DIR] = l.c() & 7;
    e.v[OB_LUZ] = l.c();
    e.v[OB_VEL] = l.c();
    e.v[OB_CANTIDAD] = static_cast<i32>(l.d());
    e.v[OB_LEGAL] = static_cast<i16>(l.h());
    e.s[0] = l.s();
    e.s[1] = l.s();
    e.v[OB_FLAGS] = l.c();
    e.v[OB_CLAN] = static_cast<i32>(l.d());
    l.s();
    const std::string_view dueno = l.s();  // 宠物或召唤物的名字（其他对象为空）
    e.v[OB_MASCOTA] = dueno.empty() ? 0 : 1;
    if (!dueno.empty()) {  // 同原版：「安德洛墨达的」冠在名字前
        char* p = l.arena->reservar_arreglo<char>(dueno.size() + 2);
        if (!p) return false;  // 本帧内存已用完
        std::memcpy(p, dueno.data(), dueno.size());
        std::memcpy(p + dueno.size(), "'s", 2);
        e.s[1] = {p, dueno.size() + 2};
    }
    e.v[OB_RANGO] = l.c() >> 4;
    e.v[OB_HP] = l.c();
    l.c();
    e.v[OB_NIVEL] = l.c();  // S_NPCPack 给等级；S_OtherCharPacks 给 0
    l.error = false;  // 各种变体（门、宠物……）只在末尾不同；读到这里已经够用
    return true;
}
// `S_MoveCharPacket`：d id、h x、h y（**之前**的位置）、c 方向
bool mover(Lector& l, Evento& e) {
    e.tipo = Ev::MOVER_OBJETO;
    e.id = l.d();
    int x = l.h(), y = l.h(), dir = l.c() & 7;
    e.v[0] = x + DIR_DX[dir];
    e.v[1] = y + DIR_DY[dir];
    e.v[2] = dir;
    return true;
}
// 对象从视野里移除。
bool quitar(Lector& l, Evento& e) { e.tipo = Ev::QUITAR_OBJETO; e.id = l.d(); return true; }
// 对象转向。
bool direccion(Lector& l, Evento& e) { e.tipo = Ev::CAMBIAR_DIRECCION; e.id = l.d(); e.v[0] = l.c() & 7; return true; }
// 光照信息。
bool luz(Lector& l, Evento& e) { e.tipo = Ev::LUZ; e.id = l.d(); e.v[0] = l.c(); return true; }
// 游戏时间。
bool hora(Lector& l, Evento& e) { e.tipo = Ev::HORA_JUEGO; e.v[0] = static_cast<i32>(l.d()); return true; }
// 天气（雪/雨强度）。
bool clima(Lector& l, Evento& e) { e.tipo = Ev::CLIMA; e.v[0] = l.c(); return true; }
// 自己的 HP 变化。
bool hp(Lector& l, Evento& e) { e.tipo = Ev::HP; e.v[0] = l.vida(); e.v[1] = l.vida(); return true; }
// 自己的 MP 变化。
bool mp(Lector& l, Evento& e) { e.tipo = Ev::MP; e.v[0] = l.vida(); e.v[1] = l.vida(); return true; }
// `S_ServerMessage` / `S_BlueMessage`：h 消息 id（`string-e.tbl`）、c n、n × s 参数（只存 2 个；L1J 没有用更多的）。
bool mensaje(Lector& l, Evento& e) {
    e.tipo = Ev::MENSAJE_SERVIDOR;
    e.v[MS_ID] = l.h();
    int n = l.c();
    e.v[MS_NARGS] = n < 2 ? n : 2;
    e.v[MS_AZUL] = e.origen == Srv::BLUEMESSAGE;
    for (int i = 0; i < n && !l.error; ++i) {
        std::string_view a = l.s();
        if (i < 2) e.s[i] = a;
    }
    return true;
}
// `S_ChatPacket` / `S_NpcChatPacket`（NORMALCHAT、NPCSHOUT）：c 类型、d id、s 文本（喊话另加 h x、h y）。`S_ChatPacket` / `S_SystemMe
// ssage`（GLOBALCHAT）：c 类型、s 文本。`S_ChatPacket` 类型 16（WHISPERCHAT）：s 发送者、s 文本。
bool chat(Lector& l, Evento& e) {
    e.tipo = Ev::CHAT;
    if (e.origen == Srv::WHISPERCHAT) {
        e.v[0] = CHAT_SUSURRO;
        e.s[1] = l.s();
        e.s[0] = l.s();
        return true;
    }
    e.v[0] = l.c();
    if (e.origen != Srv::GLOBALCHAT) e.id = l.d();
    e.s[0] = l.s();
    if (e.v[0] == CHAT_GRITO && e.origen != Srv::GLOBALCHAT && l.quedan(4)) {  // 喊话会带说话者所在的格子
        e.v[CH_X] = l.h();
        e.v[CH_Y] = l.h();
        e.v[CH_CON_POS] = 1;
    }
    return true;
}
// `S_Exp`：c 等级、d 累计经验
bool experiencia(Lector& l, Evento& e) { e.tipo = Ev::EXPERIENCIA; e.v[0] = l.c(); e.v[1] = static_cast<i32>(l.d()); return true; }
// `S_Lawful`：d id、h 阵营、d 0
bool legal(Lector& l, Evento& e) { e.tipo = Ev::LEGAL; e.id = l.d(); e.v[0] = static_cast<i16>(l.h()); return true; }
// `S_SpMr`：c 装备加的 SP、c 装备加的 MR
bool sp_mr(Lector& l, Evento& e) { e.tipo = Ev::SP_MR; e.v[0] = static_cast<i8>(l.c()); e.v[1] = static_cast<i8>(l.c()); return true; }
// `S_OwnCharAttrDef`：c CA、c 火、c 水、c 风、c 地
bool defensa(Lector& l, Evento& e) {
    e.tipo = Ev::DEFENSA;
    e.v[DF_CA] = ca_original(l.c());
    for (int i = DF_FUEGO; i <= DF_TIERRA; ++i) e.v[i] = static_cast<i8>(l.c());
    return true;
}
// `S_OwnCharStatus2`：c 力 精 智 体 魅、c 重量（0–240）。索引同 `ESTADO_PROPIO`。
bool atributos(Lector& l, Evento& e) {
    e.tipo = Ev::ATRIBUTOS;
    for (int i = EP_FUE; i <= EP_CAR; ++i) e.v[i] = l.c();
    e.v[EP_PESO] = l.c();
    return true;
}
// `S_PacketBox`：c 子类型，数据按子类型。目前：重量（10，240 的量程）与食物（11，0–225）；效果图标：`S_SkillIconAura`（0x16：c 法术索引、h 秒）与 L1J 为有时长的效果发的`
// S_SkillIconGFX`（34 蓝药水、40 Immune to Harm：h 秒）以及 `S_SkillIconWisdomPotion`（0x39：c 0x2c、h 秒 / 4）；攻城（0–4）：见下。
constexpr int AURA_MALDICION = 221;
constexpr int CAJA_AURA = 0x16, CAJA_POCION_AZUL = 34, CAJA_INMUNE = 40, CAJA_SABIDURIA = 0x39;
constexpr int CAJA_PESCA = 55;  // FISHING：鱼咬钩（exe 0x49184c → 0x4918fb）
constexpr int CAJA_CLASES = 21, CAJA_POLIMORFO = 35, CAJA_SIN_CHAT = 36, CAJA_56 = 56, CAJA_QUITA_87 = 59, CAJA_74 = 74, CAJA_75 = 75;
constexpr int CAJA_DUELO = 5, CAJA_NIVEL = 12, CAJA_ELFO = 15, CAJA_ALCALDE = 23, CAJA_LOGOUT = 42,
              CAJA_SIN_REINICIO = 43, CAJA_COLISEO = 49, CAJA_COCINA = 52;
// 只带一句 `string-e.tbl` 文本的子类型，转成 `MENSAJE_SERVIDOR`（id 对文本表核过：130 "cannot restart while in combat"、672/673 物品等级限制、67
// 8–683 精灵之魂、764 新村长、1045–1047 Battle Coliseum）。12：c 最小、c 最大（l1j-en 发 0 与最高等级）：超过上限 → 673 带数字；15：c n：1 精灵之魂消散（678）；
// 2..5 火/水/风/地之力（679 + 元素）；23：s 名字；43：无实体；49：c id：1 开始、2 取消、3 结束。
void caja_mensaje(Lector& l, Evento& e, int sub) {
    static constexpr const char* ELEMENTOS[] = {"fire", "water", "wind", "earth"};  // string-e.tbl 680-683
    e.tipo = Ev::MENSAJE_SERVIDOR;
    e.v[MS_NARGS] = 0;
    if (sub == CAJA_SIN_REINICIO) {
        e.v[MS_ID] = 130;
    } else if (sub == CAJA_ALCALDE) {
        e.v[MS_ID] = 764;
        e.s[0] = l.s();
        e.v[MS_NARGS] = 1;
    } else if (sub == CAJA_NIVEL) {
        l.c();  // 等级下限：l1j-en 只发「超过上限」的情况，下限要靠自己的等级
        const int maximo = l.c();
        char* p = l.arena->reservar_arreglo<char>(4);
        if (maximo == 0 || !p) { e.tipo = Ev::IGNORADO; return; }
        const int n = std::snprintf(p, 4, "%d", maximo);
        e.v[MS_ID] = 673;
        e.s[0] = {p, static_cast<size_t>(n)};
        e.v[MS_NARGS] = 1;
    } else if (sub == CAJA_ELFO) {
        const int n = l.c();
        if (n == 1) {
            e.v[MS_ID] = 678;
        } else if (n >= 2 && n <= 5) {
            e.v[MS_ID] = 679;
            e.s[0] = ELEMENTOS[n - 2];
            e.v[MS_NARGS] = 1;
        } else {
            e.tipo = Ev::IGNORADO;
        }
    } else {  // CAJA_COLISEO
        const int id = l.c();
        if (id < 1 || id > 3) e.tipo = Ev::IGNORADO;
        else e.v[MS_ID] = id == 1 ? 1045 : id == 2 ? 1047 : 1046;
    }
}
// S_PacketBox：按子类型点亮/熄灭各种图标格。
bool caja(Lector& l, Evento& e) {
    int sub = l.c();
    if (sub == 10 || sub == 11) {
        e.tipo = sub == 10 ? Ev::PESO : Ev::COMIDA;
        e.v[0] = l.c();
    } else if (sub == CAJA_AURA) {
        e.tipo = Ev::ICONO_EFECTO;
        e.v[IE_CLASE] = IE_AURA;
        e.v[IE_TIPO] = l.c();
        e.v[IE_SEG] = l.h();
        // 光晕 221 带一个字节选格子（S3EP1U 0x4904b8）：2 Yahee 诅咒、1 Barlog 诅咒、6 第三个格子；其他值什么都不显示。折进类型成 221 / 222 / 223。
        if (e.v[IE_TIPO] == AURA_MALDICION) {
            const int extra = l.quedan(1) ? l.c() : 0;
            if (extra == 2) e.v[IE_TIPO] = AURA_MALDICION;
            else if (extra == 1) e.v[IE_TIPO] = AURA_MALDICION + 1;
            else if (extra == 6) e.v[IE_TIPO] = AURA_MALDICION + 2;
            else e.tipo = Ev::IGNORADO;
        }
    } else if (sub == CAJA_PESCA) {
        e.tipo = Ev::PESCA_PICADA;
    } else if (sub == CAJA_POCION_AZUL || sub == CAJA_INMUNE) {
        e.tipo = Ev::ICONO_EFECTO;
        e.v[IE_CLASE] = IE_ICONO;
        e.v[IE_TIPO] = sub;
        e.v[IE_SEG] = l.h();
    } else if (sub == CAJA_SABIDURIA) {
        e.tipo = Ev::ICONO_EFECTO;
        e.v[IE_CLASE] = IE_ICONO;
        e.v[IE_TIPO] = sub;
        l.c();
        e.v[IE_SEG] = l.h() * 4;
    } else if (sub == CAJA_DUELO) {
        // d 对手 id（0 = 决斗结束）、d 自己 id
        const u32 id = l.d();
        e.tipo = id ? Ev::DUELO : Ev::IGNORADO;
        e.id = id;
    } else if (sub == CAJA_NIVEL || sub == CAJA_ELFO || sub == CAJA_ALCALDE || sub == CAJA_SIN_REINICIO || sub == CAJA_COLISEO) {
        caja_mensaje(l, e, sub);
    } else if (sub == CAJA_CLASES || sub == CAJA_POLIMORFO || sub == CAJA_SIN_CHAT || sub == CAJA_56 || sub == CAJA_QUITA_87 ||
               sub == CAJA_74 || sub == CAJA_75) {
        // 格子取决于自身精灵或职业的 buff 图标：在 `icono_de_caja`（`mundo.cpp`）里定。21：c b0..b3（每个时长 b*16−8 秒）；35 polymorph、36 禁言、74：h
        //  秒；56：h 秒、[h]；59：h 0（移除）；75：c n（0 移除）。
        e.tipo = Ev::ICONO_EFECTO;
        e.v[IE_CLASE] = IE_CONTEXTO;
        e.v[IE_TIPO] = sub;
        if (sub == CAJA_CLASES) {
            for (int i = 0; i < 4; ++i) e.v[IE_EXTRA + i] = l.c();
        } else if (sub == CAJA_75) {
            e.v[IE_EXTRA] = l.c();
        } else {
            e.v[IE_SEG] = static_cast<i16>(l.h());
            if (sub == CAJA_56 && l.quedan(2)) e.v[IE_EXTRA] = l.h();
        }
    } else if (sub == CAJA_COCINA) {
        // `COOK_WINDOW`（S3EP1U 0x49135f）：d 常数、c 1（0 时 exe 回 `C_ItemUse`，从不发）、c 阶段 − 1。
        l.d();
        e.tipo = Ev::COCINA;
        e.v[0] = l.c();
        e.v[1] = l.c();
    } else if (sub == CAJA_LOGOUT) {
        e.tipo = Ev::VOLVER_PERSONAJES;  // 回到角色选择界面并保留列表
    } else if (sub <= 4) {
        // 攻城：0 开始、1 结束、2 继续（c 城堡、h 0）；3 先手与 4 占用（其余没有）。
        e.tipo = Ev::ASEDIO;
        e.v[GU_TIPO] = sub;
        if (sub <= 2) e.v[GU_CASTILLO] = l.c();
    } else {
        e.tipo = Ev::IGNORADO;
    }
    return true;
}
// `S_DoActionGFX`：d id、c 动作。`S_DoActionShop`（动作 70，开着的店）：另有标题。
constexpr int ACC_TIENDA = 70;
constexpr int ACC_PESCA = 71;  // S_Fishing（ActionCodes.ACTION_Fishing）
// S_DoAction：对象播放一个动作。
bool accion(Lector& l, Evento& e) {
    e.tipo = Ev::ACCION_OBJETO;
    e.id = l.d();
    e.v[0] = l.c();
    if (e.v[0] == ACC_TIENDA && l.quedan(1)) e.s[0] = l.s();
    if (e.v[0] == ACC_PESCA && l.quedan(4)) {  // S_Fishing：浮标的 h x、h y（后面还有 d 0、h 0）
        e.v[1] = l.h();
        e.v[2] = l.h();
    }
    l.error = false;  // 称号可能不带 \0
    return true;
}
// `S_CharVisualUpdate`：d id、c 武器/状态
bool visual(Lector& l, Evento& e) { e.tipo = Ev::CAMBIO_VISUAL; e.id = l.d(); e.v[0] = l.c(); return true; }

// `S_AttackPacket` / `S_AttackMissPacket` / `S_AttackPacketForNpc` / `S_UseAttackSkill` / `S_UseArrowSkill`：c 动作、d攻
// 击者、d 目标、命中（0 = 未中；宽度看档：3.3c 前 2 字节，US 2009 为 1）、c 方向，余下按变体：近身命中或未中 5 字节（目标位置与标记）；法术或箭：d 序号、h 弹道图形、c 用途（6 法术、127 箭
// ）、h x、h y（攻击者）、h x、h y（目标）与 5 个 0 字节。攻击者收到自己那份，但收不到目标的 `S_DoActionGFX` 受伤：客户端从命中推出。
bool ataque(Lector& l, Evento& e) {
    e.tipo = Ev::ATAQUE;
    e.v[AT_ACCION] = l.c();
    e.id = l.d();
    e.v[AT_OBJETIVO] = static_cast<i32>(l.d());
    e.v[AT_GOLPE] = l.leer(l.perfil.bytes_golpe_ataque) != 0;
    e.v[AT_DIR] = l.c() & 7;
    if (l.quedan(4 + 2 + 1 + 8)) {
        l.d();
        e.v[AT_GFX] = l.h();
        l.c();
        e.v[AT_X0] = l.h();
        e.v[AT_Y0] = l.h();
        e.v[AT_X1] = l.h();
        e.v[AT_Y1] = l.h();
    }
    return true;
}

// `S_AddSkill` / `S_DelSkill`：c 头（32、50 或 100，看有多少等级）、28 行位（行 = 法术等级；位 c = 法术 行*8+c+1）与填充。
bool hechizos(Lector& l, Evento& e) {
    e.tipo = Ev::HECHIZOS;
    e.v[HZ_AGREGAR] = e.origen == Srv::ADDSKILL;
    l.c();
    for (int i = 0; i < FILAS_HECHIZOS; ++i)
        e.v[HZ_FILAS + i / 4] |= static_cast<i32>(static_cast<u32>(l.c()) << (8 * (i % 4)));
    l.error = false;  // 末尾填充在不同版本里不一样
    return true;
}
// `S_SkillSound`：d 对象、h 图形（另有填充）
bool efecto_objeto(Lector& l, Evento& e) {
    e.tipo = Ev::EFECTO;
    e.id = l.d();
    e.v[EF_GFX] = l.h();
    return true;
}
// `S_EffectLocation`：h x、h y、h 图形
bool efecto_celda(Lector& l, Evento& e) {
    e.tipo = Ev::EFECTO;
    e.v[EF_X] = l.h();
    e.v[EF_Y] = l.h();
    e.v[EF_GFX] = l.h();
    return true;
}
// `S_SkillHaste` / `S_SkillBrave`：d 对象、c 类型、h 秒
bool velocidad(Lector& l, Evento& e) {
    e.tipo = Ev::VELOCIDAD;
    e.id = l.d();
    e.v[VE_CLASE] = e.origen == Srv::SKILLHASTE ? VE_HASTE : VE_BRAVE;
    e.v[VE_TIPO] = l.c();
    e.v[VE_SEG] = l.h();
    return true;
}
// `S_ChangeShape`：d 对象、h gfx、h 29（收了武器则 0）
bool forma(Lector& l, Evento& e) {
    e.tipo = Ev::CAMBIO_FORMA;
    e.id = l.d();
    e.v[CF_GFX] = l.h();
    e.v[CF_ARMA] = l.h() != 0;
    return true;
}
// `S_ShowHTML`（`S_NPCTalkReturn`、`S_ShowPolyList`、`S_NoSell`…）：d 对象、s 页面 id，有数据则 h 1、h n、n × s（页面里的 `<var src="#N">
// `）。数据合到 s[1]。
bool html(Lector& l, Evento& e) {
    e.tipo = Ev::HTML;
    e.id = l.d();
    e.s[0] = l.s();
    // `S_Party` / `S_Pledge` 发 h 1 或 2 与数据个数；没数据时 h 0、h 0。`S_AuctionBoardRead`（"agsel"）：s 房屋、h 9 与数据，没有那个 h 1。
    int n = -1;
    if (e.s[0] == "agsel" && l.quedan(3)) {
        const std::string_view casa = l.s();
        // 只收数字，最多 9 位（装得进 i32）。否则 0 = 没有房屋：一个相近的数字会是另一套真房屋，"map"/"apply" 就发错了。
        const bool numero = !casa.empty() && casa.size() <= 9 &&
                            std::all_of(casa.begin(), casa.end(), [](char c) { return c >= '0' && c <= '9'; });
        for (char c : numero ? casa : std::string_view{}) e.v[HT_CASA] = e.v[HT_CASA] * 10 + (c - '0');
        n = l.h();
    } else if (l.quedan(4) && l.h() != 0) {
        n = l.h();
    }
    if (n >= 0) {
        n = std::min(n, 16);
        std::string_view datos[16];
        size_t total = 0;
        for (int i = 0; i < n; ++i) {
            const size_t ini = l.pos;
            while (l.pos < l.datos.size() && l.datos[l.pos] != 0) ++l.pos;
            datos[i] = {reinterpret_cast<const char*>(l.datos.data()) + ini, l.pos - ini};
            total += datos[i].size();
            ++l.pos;
        }
        // `S_Pledge` 发 3 个数据（血盟、在线、全部；名字用空格分隔），但 "pledge"/"pledgeM" 页读 5 个：#0 血盟、#1 数量与在线名字、#3 与 #4 全部的名字。数量由客户端数。
        char cuentas[2][8] = {};
        if (n == 3 && e.s[0].starts_with("pledge")) {
            for (int j = 0; j < 2; ++j) {
                int c = 0;
                for (size_t i = 0; i < datos[j + 1].size(); ++i)
                    c += datos[j + 1][i] != ' ' && (i == 0 || datos[j + 1][i - 1] == ' ');
                int m = std::snprintf(cuentas[j], sizeof cuentas[j], "%d", c);
                total += static_cast<size_t>(m);
            }
            datos[4] = datos[2];
            datos[3] = {cuentas[1], std::strlen(cuentas[1])};
            datos[2] = datos[1];
            datos[1] = {cuentas[0], std::strlen(cuentas[0])};
            n = 5;
        }
        char* p = l.arena->reservar_arreglo<char>(total + static_cast<size_t>(n));
        if (!p) return false;
        size_t k = 0;
        for (int i = 0; i < n; ++i) {
            if (i) p[k++] = SEPARADOR_DATOS;
            for (char c : datos[i]) p[k++] = c;
        }
        e.s[1] = {p, k};
        e.v[HT_DATOS] = n;
    }
    l.error = false;  // S_NoSell 等变体结尾不同
    return true;
}
// `S_MessageYN`：[h 0][d 问题编号] h 类型（`string-e.tbl`）、1 到 3 × s 参数。US 2009 没有 h 0 也没有编号（协议档给 0，编号就用不上：它的简短回复只回类型）；类型在最
// 前。
bool pregunta(Lector& l, Evento& e) {
    e.tipo = Ev::PREGUNTA;
    l.saltar(l.perfil.bytes_pre_pregunta);
    e.v[PR_NUMERO] = l.leer(l.perfil.bytes_numero_pregunta);
    e.v[PR_TIPO] = l.h();
    if (l.quedan(1)) e.s[0] = l.s();
    if (l.quedan(1)) e.s[1] = l.s();
    l.error = false;
    return true;
}
// `S_Trade`：s 与谁
bool intercambio_abrir(Lector& l, Evento& e) {
    e.tipo = Ev::INTERCAMBIO_ABRIR;
    e.s[0] = l.s();
    return true;
}
// `S_TradeAddItem`：c 一侧（0 自己、1 对方）、h gfx、s 名字、c 祝福、c 0
bool intercambio_item(Lector& l, Evento& e) {
    e.tipo = Ev::INTERCAMBIO_ITEM;
    e.v[IN_LADO] = l.c();
    e.v[IN_GFX] = l.h();
    e.s[0] = l.s();
    e.v[IN_BENDICION] = l.c();
    l.error = false;
    return true;
}
// `S_TradeStatus`：c 0 完成、1 取消
bool intercambio_fin(Lector& l, Evento& e) {
    e.tipo = Ev::INTERCAMBIO_FIN;
    e.v[IN_CANCELADO] = l.c();
    return true;
}
// `S_CharTitle`：d 角色、s 称号。`S_ChangeName`：d 对象 id、s 名字（可能是 "$nnnn"，绘制时同所有物品名一样解出）
bool cambio_nombre(Lector& l, Evento& e) {
    e.tipo = Ev::CAMBIO_NOMBRE;
    e.id = l.d();
    e.s[0] = l.s();
    return true;
}
// 对象称号变化。
bool titulo(Lector& l, Evento& e) {
    e.tipo = Ev::TITULO;
    e.id = l.d();
    e.s[0] = l.s();
    return true;
}
// `S_Emblem`：d 血盟、384 字节（16 × 12 像素 RGB555）、c 0、h 0
bool emblema(Lector& l, Evento& e) {
    e.tipo = Ev::EMBLEMA;
    e.id = l.d();
    if (!l.quedan(BYTES_EMBLEMA)) return false;
    char* p = l.arena->reservar_arreglo<char>(BYTES_EMBLEMA);
    if (!p) return false;
    std::memcpy(p, l.datos.data() + l.pos, BYTES_EMBLEMA);
    l.saltar(BYTES_EMBLEMA);
    e.s[0] = {p, BYTES_EMBLEMA};
    l.error = false;
    return true;
}
// `S_SkillBuy`：d 100、h n、n × d 法术索引（skill id − 1），即还没学的
bool magia_en_venta(Lector& l, Evento& e) {
    e.tipo = Ev::MAGIA_EN_VENTA;
    l.d();
    int n = l.h();
    for (int i = 0; i < n && !l.error; ++i) {
        u32 k = l.d();
        if (k < 64) e.v[MV_MASCARA + k / 32] |= static_cast<i32>(1u << (k % 32));
    }
    return true;
}
// `S_Door`：h x、h y、c 方向（0 ／、1 ＼）、c 0 可通行 / 1 不可
bool puerta(Lector& l, Evento& e) {
    e.tipo = Ev::PUERTA;
    e.v[PU_X] = l.h();
    e.v[PU_Y] = l.h();
    l.c();
    e.v[PU_BLOQUEADA] = l.c() != 0;
    return true;
}
// `S_Paralysis`：c 子类型（2/3 麻痹、4/5 麻痹 2、7 传送等待结束、10/11 睡眠、12/13 冰冻、22/23 眩晕、24/25 束缚；成对的是开始与结束）
bool paralisis(Lector& l, Evento& e) { e.tipo = Ev::PARALISIS; e.v[0] = l.c(); return true; }
// `S_Poison`：d 对象、c 绿（毒）、c 灰（冰冻）
bool veneno(Lector& l, Evento& e) {
    e.tipo = Ev::VENENO;
    e.id = l.d();
    e.v[VE_VERDE] = l.c();
    e.v[VE_GRIS] = l.c();
    return true;
}
// `S_CurseBlind`：h 0 看得见、1 失明、2 带 Floating Eye 失明
bool ceguera(Lector& l, Evento& e) { e.tipo = Ev::CEGUERA; e.v[0] = l.h(); return true; }
// `S_InputAmount`：d 对象、d 价格、d 初始、d 最小、d 最大、h ?，文本按谁发：`S_HowManyMake` "request"、动作；`S_ApplyAuction`/`S_SellHouse` "a
// gapply"、"agapply N"；`S_HowManyKey`（客栈）：页、h 1、h 2、s NPC、s 价格。返回动作：第一个是 "request" 或它的前缀就用第二个文本；否则用第一个。
bool pedir_cantidad(Lector& l, Evento& e) {
    e.tipo = Ev::PEDIR_CANTIDAD;
    e.id = l.d();
    e.v[PC_PRECIO] = static_cast<i32>(l.d());
    e.v[PC_INICIAL] = static_cast<i32>(l.d());
    e.v[PC_MIN] = static_cast<i32>(l.d());
    e.v[PC_MAX] = static_cast<i32>(l.d());
    l.h();
    std::string_view s1 = l.s();
    if (l.error) return false;
    std::string_view s2 = l.quedan(1) ? l.s() : std::string_view{};
    const bool segundo = s1 == "request" || (s2.size() > s1.size() && s2.substr(0, s1.size()) == s1 && s2[s1.size()] == ' ');
    e.s[0] = segundo ? s2 : s1;
    if (!segundo && l.quedan(4)) {  // 旅店：h 1（已按第二个文本读过），h 2，s NPC
        l.h();
        e.s[1] = l.s();
    }
    l.error = false;
    return true;
}
// `S_PetCtrlMenu`：c 0x0c、h ?、d 0 进 / 1 出、d 宠物，进时还有 h 地图、h 0、h x、h y、s 名字。第一个字节不同时就是 `S_CharReset`（同一个编号），忽略。
bool mascota(Lector& l, Evento& e) {
    const u8 sub = l.c();
    if (sub >= 1 && sub <= 3) {
        // `S_CharReset`（同 opcode）：1 h hp、h mp、c ac、c 最高等级；2 c 等级、c 最大、h hp、h mp、h ac、6 × c 属性；3 c 灵药点。
        e.tipo = Ev::REINICIO;
        e.v[RE_TIPO] = sub;
        if (sub == 1) {
            e.v[RE_HP] = l.vida();
            e.v[RE_MP] = l.vida();
            e.v[RE_AC] = l.c();
            e.v[RE_MAX] = l.c();
            e.v[RE_NIVEL] = 1;
        } else if (sub == 2) {
            e.v[RE_NIVEL] = l.c();
            e.v[RE_MAX] = l.c();
            e.v[RE_HP] = l.vida();
            e.v[RE_MP] = l.vida();
            e.v[RE_AC] = l.h();
            for (int i = 0; i < 6; ++i) e.v[RE_FUE + i] = l.c();
        } else {
            e.v[RE_PUNTOS] = l.c();
        }
        return true;
    }
    if (sub == 0x3c && l.perfil.texto_big5) {  // 3.80C 的 S_CharSynAck 徽章同步：d 对象，d 徽章 id
        e.tipo = Ev::CLAN_EMBLEMA_OBJETO;
        e.id = l.d();
        e.v[0] = static_cast<i32>(l.d());
        return true;
    }
    if (sub != 0x0c) {
        e.tipo = Ev::IGNORADO;
        return true;
    }
    e.tipo = Ev::MASCOTA;
    l.h();
    e.v[MA_AGREGAR] = l.d() == 0;
    e.id = l.d();
    if (e.v[MA_AGREGAR]) {
        l.h();
        l.h();
        l.h();
        l.h();
        e.s[0] = l.s();
    }
    return true;
}
// `S_SelectTarget`：d 宠物、c 0、c 0、c 2
bool elegir_objetivo_mascota(Lector& l, Evento& e) { e.tipo = Ev::ELEGIR_OBJETIVO_MASCOTA; e.id = l.d(); return true; }
// `S_TrueTarget`：d 目标、d 标记者、s 消息
bool marca_objetivo(Lector& l, Evento& e) {
    e.tipo = Ev::MARCA_OBJETIVO;
    e.id = l.d();
    l.d();
    e.s[0] = l.s();
    return true;
}
// `S_Bookmarks`：s 名字、h 地图、d id（L1J-JP 另有 h x、h y；l1j-en/s3ep1 在 id 后结束）。每个书签一个；全在登录时。
bool marcador(Lector& l, Evento& e) {
    e.tipo = Ev::MARCADOR;
    e.s[0] = l.s();
    e.v[MK_MAPA] = l.h();
    e.id = l.d();
    if (l.quedan(4)) {
        e.v[MK_X] = l.h();
        e.v[MK_Y] = l.h();
    }
    return true;
}
// `S_Teleport`：c 0、c 0x40、d 角色
bool teletransporte(Lector& l, Evento& e) {
    e.tipo = Ev::TELETRANSPORTE;
    l.c();
    l.c();
    e.id = l.d();
    return true;
}
// `S_SkillIconShield`：h 秒、c 类型（5 Shield、3 Shadow Armor、7 Earth Bless、10 Iron Skin、6 Earth Skin）
bool icono_escudo(Lector& l, Evento& e) {
    e.tipo = Ev::ICONO_EFECTO;
    e.v[IE_CLASE] = IE_ESCUDO;
    e.v[IE_SEG] = l.h();
    e.v[IE_TIPO] = l.c();
    return true;
}
// `S_Strup`：h 秒（0 = 结束）、c 力、c 重量（/240）、c 类型、d 0。`S_Dexup` 一样但没有重量。类型 5 Enchant Mighty/Dexterity、2 Dress Mighty/Dext
// erity，药水是其他值。
bool fuerza_destreza(Lector& l, Evento& e) {
    e.tipo = Ev::ICONO_EFECTO;
    e.v[IE_CLASE] = e.origen == Srv::STRUP ? IE_FUERZA : IE_DESTREZA;
    e.v[IE_SEG] = l.h();
    l.c();
    if (e.origen == Srv::STRUP) l.c();
    e.v[IE_TIPO] = l.c();
    return true;
}
// `S_PinkName`：d id、d 秒（攻击另一个玩家时 180；0 = 结束）。
bool nombre_rosa(Lector& l, Evento& e) { e.tipo = Ev::NOMBRE_ROSA; e.id = l.d(); e.v[0] = static_cast<i32>(l.d()); return true; }
// `S_Liquor`：d id、c 类型（1 醉酒：画面摇晃；8 第三加速器，600 秒；0 结束）。
bool licor(Lector& l, Evento& e) { e.tipo = Ev::LICOR; e.id = l.d(); e.v[0] = l.c(); return true; }
// `S_SkillIconBlessOfEva`：d id、h 秒（水下呼吸）。
bool bendicion_eva(Lector& l, Evento& e) {
    e.tipo = Ev::ICONO_EFECTO;
    e.v[IE_CLASE] = IE_EVA;
    e.v[IE_TIPO] = 0;
    e.id = l.d();
    e.v[IE_SEG] = l.h();
    return true;
}
// `S_Ability`：c 类型（1 传送控制戒指、5 召唤控制戒指）、c 是否戴上。
bool anillo(Lector& l, Evento& e) { e.tipo = Ev::ANILLO; e.v[0] = l.c(); e.v[1] = l.c(); return true; }
// `S_Sound`：c 重复、h 声音（`sound/<n>.wav`）。
bool sonido(Lector& l, Evento& e) { e.tipo = Ev::SONIDO; l.c(); e.v[0] = l.h(); return true; }
// 以 0 0 结尾的 UTF-16LE 文本（邮件）转到 arena 的 ASCII：其余变成 '?'。
std::string_view texto_utf16(Lector& l) {
    char buf[1024];
    size_t n = 0;
    while (l.quedan(2)) {
        const u16 c = l.h();
        if (c == 0) break;
        if (n < sizeof buf) buf[n++] = c == '\r' ? ' ' : c < 0x80 ? static_cast<char>(c) : '?';
    }
    return l.arena->copiar({buf, n});
}
// `S_BoardRead`：d 主题、s 作者、s 标题、s 日期、s 正文。
bool tablon_leer(Lector& l, Evento& e) {
    e.tipo = Ev::TABLON_LEER;
    e.id = l.d();
    const std::string_view autor = l.s(), titulo = l.s(), fecha = l.s();
    e.s[1] = l.s();
    char buf[256];
    const int m = std::snprintf(buf, sizeof buf, "%.*s  %.*s  %.*s", static_cast<int>(autor.size()), autor.data(),
                                static_cast<int>(fecha.size()), fecha.data(), static_cast<int>(titulo.size()), titulo.data());
    e.s[0] = l.arena->copiar({buf, static_cast<size_t>(std::clamp(m, 0, static_cast<int>(sizeof buf) - 1))});
    return true;
}
// `S_Mail`（列表除外，在 `decodificar`）：c 类型，按类型：0x10–0x12 d 信 + UTF-16 文本；0x20/0x21 c 已投递；0x30–0x32 与 0x40 d 信、c 1；0x50 d
//  信、c 自己的副本、s 发送者、UTF-16 主题。
bool correo(Lector& l, Evento& e) {
    e.tipo = Ev::CORREO;
    const int t = l.c();
    e.v[CO_TIPO] = t;
    if (t >= 0x10 && t <= 0x12) {
        e.id = l.d();
        e.s[1] = texto_utf16(l);
    } else if (t == 0x20 || t == 0x21) {
        e.v[CO_OK] = l.quedan(1) ? l.c() : 0;  // l1j-en 只发类型，而且只在信箱满时才发
    } else if ((t >= 0x30 && t <= 0x32) || t == 0x40 || t == 0x41) {
        e.id = l.d();
    } else if (t == 0x50) {
        e.id = l.d();
        e.v[CO_ENVIADA] = l.c();
        e.s[0] = l.s();
        e.s[1] = texto_utf16(l);
    } else {
        e.tipo = Ev::IGNORADO;
    }
    return true;
}
// `S_HpMeter`：d id、c HP 百分比（0xFF = 隐藏血条）。L1J-JP 只给队伍与宠物发；别人的百分比来自 `S_CharPack`。
bool hp_objeto(Lector& l, Evento& e) { e.tipo = Ev::HP_OBJETO; e.id = l.d(); e.v[0] = l.c(); return true; }

// `S_InvList` 与 `S_AddItem` 的物品：d id、h 催化、c 用途、c 次数、h 背包图标、c 祝福（0 受祝福、1 普通、2 诅咒、3 未鉴定；+128 封印）、d 数量、c 已鉴定、s 显示名、c n
//  + n 字节属性、c 10、d 0、d 0、h 0。c n + n 字节属性（`L1ItemInstance.getStatusBytes`；没鉴定就 0）进 arena。
std::string_view atributos_item(Lector& l) {
    const Bytes b = l.tomar(l.c());
    return l.arena->copiar({reinterpret_cast<const char*>(b.data()), b.size()});
}
// 解析一条物品记录（S_AddItem 的公共部分）。
bool leer_item(Lector& l, Evento& e) {
    e.tipo = Ev::ITEM;
    e.id = l.d();
    l.saltar(l.perfil.bytes_catalizador_item);
    e.v[IT_USO] = l.c();
    e.v[IT_CARGAS] = l.c();
    e.v[IT_GFX] = l.h();
    e.v[IT_BENDICION] = l.c();
    e.v[IT_CANTIDAD] = static_cast<i32>(l.d());
    e.v[IT_IDENTIFICADO] = l.c();
    e.s[0] = l.s();
    e.s[1] = atributos_item(l);
    l.saltar(l.perfil.bytes_cola_item);
    return true;
}
// 物品改名（打磨/命名）。
bool item_nombre(Lector& l, Evento& e) { e.tipo = Ev::ITEM_NOMBRE; e.id = l.d(); e.s[0] = l.s(); return true; }
// `S_ItemAmount` / `S_ItemStatus`：d id、s 名字、d 数量、c n + n 字节属性
bool item_cantidad(Lector& l, Evento& e) {
    e.tipo = Ev::ITEM_CANTIDAD;
    e.id = l.d();
    e.s[0] = l.s();
    e.v[IT_CANTIDAD] = static_cast<i32>(l.d());
    e.s[1] = atributos_item(l);
    return true;
}
// `S_IdentifyDesc`（用鉴定卷轴时）：h 物品说明，然后是 `S_ServerMessage` 那套（h 消息 134–138、c n、n 段文本：名字、伤害或防御、重量…）。
bool identificado(Lector& l, Evento& e) {
    l.h();
    return mensaje(l, e);
}
// `S_Invis`：d id（自己角色）、c 1 隐身 / 0 可见。别人收到的是 `S_RemoveObject`。
bool invisible(Lector& l, Evento& e) { e.tipo = Ev::INVISIBLE; e.id = l.d(); e.v[0] = l.c(); return true; }
// `S_Resurrection`：d 谁复活、c 类型、d 谁让它复活、d 职业。发给他和看得见的人。
bool resucitar(Lector& l, Evento& e) { e.tipo = Ev::RESUCITAR; e.id = l.d(); return true; }
// S_DeleteInventoryItem：物品从背包里删掉。
bool item_quitar(Lector& l, Evento& e) { e.tipo = Ev::ITEM_QUITAR; e.id = l.d(); return true; }
// S_ItemBless：物品的祝福状态。
bool item_bendicion(Lector& l, Evento& e) { e.tipo = Ev::ITEM_BENDICION; e.id = l.d(); e.v[IT_BENDICION] = l.c(); return true; }

// `S_HouseMap`：d 布告栏、d 房屋。
bool casa_mapa(Lector& l, Evento& e) { e.tipo = Ev::CASA_MAPA; e.id = l.d(); e.v[0] = static_cast<i32>(l.d()); return true; }
// `S_UseMap`：d 对象 objid、d 地图编号（1..18；原版客户端按字节读）。
bool usar_mapa(Lector& l, Evento& e) { e.tipo = Ev::USAR_MAPA; e.id = l.d(); e.v[0] = static_cast<i32>(l.d()); return true; }
// `S_War`：c 类型、s 血盟 1、s 血盟 2。
bool guerra(Lector& l, Evento& e) {
    e.tipo = Ev::GUERRA;
    e.v[GU_TIPO] = l.c();
    e.s[0] = l.s();
    e.s[1] = l.s();
    return true;
}
// `S_CastleMaster`：c 城堡（0 = 已没有）、d 角色。
bool senor_castillo(Lector& l, Evento& e) {
    e.tipo = Ev::SENOR_CASTILLO;
    e.v[0] = l.c();
    e.id = l.d();
    return true;
}
// `S_TaxRate`：d 角色、c 最小（10）、c 最大（50）。`S_Deposit`：d 角色。`S_Drawal`：d 角色、d 城堡资金。
bool fondos_castillo(Lector& l, Evento& e) {
    e.tipo = Ev::CASTILLO_FONDOS;
    e.id = l.d();
    if (e.origen == Srv::TAXRATE) {
        e.v[CF_TIPO] = CF_TASA;
        e.v[CF_A] = l.c();
        e.v[CF_B] = l.c();
    } else if (e.origen == Srv::DRAWAL) {
        e.v[CF_TIPO] = CF_RETIRAR;
        e.v[CF_B] = static_cast<i32>(l.d());
    } else {
        e.v[CF_TIPO] = CF_DEPOSITAR;
    }
    return true;
}

constexpr Decodificador TABLA[] = {
    ignorar,  // 未知
    ignorar,  // INITPACKET：初始包（由网络线程处理）
    version, login, noticias, cantidad, personaje, personaje, crear, borrado, entrar, desconexion,
    estado, mapa, poner, mover, quitar, direccion, luz, hora, clima, mensaje, hp, mp,
    chat,  // NORMALCHAT：普通聊天
    chat,  // GLOBALCHAT：全体聊天
    visual,
    teletransporte,  // TELEPORT：传送
    accion,
    sp_mr,
    defensa,  // OWNCHARATTRDEF：自身属性定义
    titulo,  // CHARTITLE：人物称号
    experiencia,  // EXP：经验值
    legal,  // LAWFUL：阵营值
    chat,  // WHISPERCHAT：私聊
    chat,  // NPCSHOUT：NPC 喊话
    atributos,  // OWNCHARSTATUS2：自身状态
    caja,  // PACKETBOX：图标框
    mensaje,  // BLUEMESSAGE：蓝字公告
    ataque,  // ATTACKPACKET：攻击包
    hp_objeto,  // HPMETER：血条信息
    ignorar,  // INVLIST：背包列表（多个事件，见 decodificar）
    leer_item,  // ADDITEM：增加物品
    item_quitar,  // DELETEINVENTORYITEM：删除背包物品
    item_nombre,  // ITEMNAME：物品改名
    item_cantidad,  // ITEMAMOUNT / ITEMSTATUS：数量与状态
    item_bendicion,  // ITEMCOLOR：物品颜色
    hechizos,  // ADDSKILL：增加法术
    hechizos,  // DELSKILL：删除法术
    efecto_objeto,  // SKILLSOUNDGFX：技能音效/特效
    efecto_celda,  // EFFECTLOCATION：效果位置
    velocidad,  // SKILLHASTE：加速
    velocidad,  // SKILLBRAVE：勇猛
    icono_escudo,  // SKILLICONSHIELD：护盾图标
    ignorar,  // RANGESKILLS：范围技能（多个事件，见 decodificar）
    forma,  // POLY：变身
    html,  // SHOWHTML：显示 HTML 页
    ignorar,  // SHOWSHOPBUYLIST：商店购买列表（多个事件）
    ignorar,  // SHOWSHOPSELLLIST：商店出售列表
    ignorar,  // SHOWRETRIEVELIST：取回列表
    pregunta,  // YES_NO：是/否询问
    intercambio_abrir,  // TRADE：交易
    intercambio_item,  // TRADEADDITEM：交易加物品
    intercambio_fin,  // TRADESTATUS：交易状态
    emblema,  // EMBLEM：血盟徽章
    magia_en_venta,  // SKILLBUY：法术购买列表
    puerta,  // DOOR：门
    paralisis,  // PARALYSIS：麻痹
    veneno,  // POISON：中毒
    ceguera,  // CURSEBLIND：失明诅咒
    pedir_cantidad,  // INPUTAMOUNT：输入数量
    mascota,  // PETCTRL：宠物控制
    elegir_objetivo_mascota,  // SELECTTARGET：选择目标
    marca_objetivo,  // TRUETARGET：真实目标
    marcador,  // BOOKMARKS：传送标记
    ignorar,  // SELECTLIST：选择列表（多个事件）
    identificado,  // IDENTIFYDESC：鉴定描述
    invisible,  // INVIS：隐身
    resucitar,  // RESURRECTION：复活
    fuerza_destreza,  // STRUP：力量提升
    fuerza_destreza,  // DEXUP：敏捷提升
    nombre_rosa,  // PINKNAME：粉名
    licor,  // LIQUOR：酒
    bendicion_eva,  // BLESSOFEVA：伊娃祝福
    anillo,  // ABILITY：能力值
    sonido,  // SOUND：声音
    ignorar,  // PRIVATESHOPLIST：私人商店列表（多个事件）
    ignorar,  // BOARD：公告板（多个事件）
    tablon_leer,  // BOARDREAD：读公告板
    correo,  // MAIL：邮件（各列表见 decodificar）
    ignorar,  // HOUSELIST：房屋列表（多个事件）
    casa_mapa,  // HOUSEMAP：房屋地图
    guerra,  // WAR：战争
    senor_castillo,  // CASTLEMASTER：城主
    fondos_castillo,  // TAXRATE：税率
    fondos_castillo,  // DEPOSIT：存入
    fondos_castillo,  // DRAWAL：取出
    usar_mapa,  // USEMAP：使用地图
    mensaje,  // REDMESSAGE：红字公告
    ignorar,  // CLANNAME：血盟名
    ignorar,  // CLANATTENTION：血盟公告
    cambio_nombre,  // CHANGENAME：改名
    tiempo_guerra,  // WARTIME：战争时间
};
static_assert(sizeof(TABLA) / sizeof(TABLA[0]) == static_cast<size_t>(Srv::CANTIDAD));

}  // 匿名命名空间结束

// 解码入口：按 opcode 查表调用解码函数，产出事件。
bool decodificar(Bytes cuerpo, const TablaOpcodes& tabla, Arena& arena, std::vector<Evento>& salida) {
    if (cuerpo.empty()) return false;
    Evento e{};
    e.origen = tabla.srv(cuerpo[0]);
    e.extra = cuerpo[0];
    Lector l;
    l.datos = cuerpo.subspan(1);
    l.arena = &arena;
    l.perfil = tabla.perfil;
    if (e.origen == Srv::PETCTRL && cuerpo.size() > 1 && cuerpo[1] == 42) {
        // `S_BookmarkLoad`（同 `S_CharReset` 的 opcode，子类型 42）：进入时所有书签。c 42、c 105、c 0、c 2、104 × c（索引或 0xff）、c 100、c 0、
        // c n、c 0；以及 n ×（h x、h y、s 名字、h 地图、d id）。每个书签一个事件，同 `S_Bookmarks`。
        l.c();
        for (int i = 0; i < 3 + l.perfil.marcadores_ranuras + 2; ++i) l.c();
        const int n = l.c();
        l.c();
        for (int i = 0; i < n && !l.error; ++i) {
            Evento m = e;
            m.tipo = Ev::MARCADOR;
            m.v[MK_X] = l.h();
            m.v[MK_Y] = l.h();
            m.s[0] = l.s();
            m.v[MK_MAPA] = l.h();
            m.id = l.d();
            if (!l.error) salida.push_back(m);
        }
        return !l.error;
    }
    if (e.origen == Srv::INVLIST) {
        // `S_InvList`：c n + n 件物品。清空背包再填满。
        int n = l.c();
        Evento vaciar = e;
        vaciar.tipo = Ev::INVENTARIO_VACIAR;
        salida.push_back(vaciar);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento it = e;
            leer_item(l, it);
            if (!l.error) salida.push_back(it);
        }
        return !l.error;
    }
    if (e.origen == Srv::SELECTLIST) {
        // `S_FixWeaponList`：d 每点价格（200）、h n、n ×（d 武器、c 损伤）。是一张商店列表（属于正在说话的 NPC），里面是损坏的武器。
        Evento lista = e;
        lista.tipo = Ev::LISTA_TIENDA;
        const u32 precio = l.d();
        const int n = l.h();
        lista.v[LT_TIPO] = LISTA_REPARAR;
        lista.v[LT_CANTIDAD] = n;
        if (l.error) return false;
        salida.push_back(lista);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento it = e;
            it.tipo = Ev::ITEM_TIENDA;
            it.id = l.d();
            it.v[IT_CANTIDAD] = l.c();
            it.v[TI_PRECIO] = static_cast<i32>(precio * static_cast<u32>(it.v[IT_CANTIDAD]));
            if (!l.error) salida.push_back(it);
        }
        return !l.error;
    }
    if (e.origen == Srv::SHOWSHOPBUYLIST || e.origen == Srv::SHOWSHOPSELLLIST || e.origen == Srv::SHOWRETRIEVELIST) {
        // 商店与仓库的列表：每件物品一个 `LISTA_TIENDA` 与一个 `ITEM_TIENDA`。`S_ShopSellList`（NPC 卖的）：d npc、h n、n ×（d 索引、h gfx、d 价格、s
        //  名字、c 长度 + 属性）、h 货币；`S_ShopBuyList`（NPC 收的）：d npc、h n、n ×（d 物品 id、d 价格）、h 货币；`S_RetrieveList`（仓库）：d npc、h
        //  n、c 3、n ×（d id、c 0、h gfx、c 祝福、d 数量、c 已鉴定、s 名字）、d 30（每件价格）…
        Evento lista = e;
        lista.tipo = Ev::LISTA_TIENDA;
        lista.id = l.d();
        int n = l.h();
        lista.v[LT_TIPO] = e.origen == Srv::SHOWSHOPBUYLIST ? LISTA_COMPRA
                           : e.origen == Srv::SHOWSHOPSELLLIST ? LISTA_VENTA : LISTA_RETIRO;
        lista.v[LT_CANTIDAD] = n;
        // 仓库：c 3；宠物背包（`S_PetInventory`，物品格式相同）：c 0x0b。
        if (e.origen == Srv::SHOWRETRIEVELIST) {
            lista.v[LT_ALMACEN] = l.c();
            if (lista.v[LT_ALMACEN] == 0x0b) lista.v[LT_TIPO] = LISTA_MASCOTA;
        }
        if (l.error) return false;
        salida.push_back(lista);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento it = e;
            it.tipo = Ev::ITEM_TIENDA;
            it.id = l.d();
            it.v[IT_CANTIDAD] = 1;
            if (e.origen == Srv::SHOWSHOPBUYLIST) {
                it.v[IT_GFX] = l.h();
                it.v[TI_PRECIO] = static_cast<i32>(l.d());
                it.v[IT_BENDICION] = 1;  // 商店不发这个值：按普通处理（0 会是祝福）
                it.s[0] = l.s();
                it.s[1] = atributos_item(l);  // 状态字节：工具提示里的属性行
            } else if (e.origen == Srv::SHOWSHOPSELLLIST) {
                it.v[TI_PRECIO] = static_cast<i32>(l.d());
            } else {
                l.c();
                it.v[IT_GFX] = l.h();
                it.v[IT_BENDICION] = l.c();
                it.v[IT_CANTIDAD] = static_cast<i32>(l.d());
                it.v[IT_IDENTIFICADO] = l.c();
                it.s[0] = l.s();
            }
            if (!l.error) salida.push_back(it);
        }
        return !l.error;
    }
    if (e.origen == Srv::PACKETBOX && l.quedan(1) &&
        (l.datos[0] == 104 || l.datos[0] == 105 || l.datos[0] == 106 || l.datos[0] == 110 || (l.datos[0] >= 17 && l.datos[0] <= 19))) {
        // 队伍（`S_Party`）与被屏蔽者的 `S_PacketBox`，含多个事件：104：c n、队长（d id、s 名字、c hp、d 地图、h x、h y）与 n 个成员、c 0；105：新成员（d id、s
        //  名字、d 地图、h x、h y）；106：新队长（d id、h 0）后跟一个 110（服务器不切 switch）；110：c n、n ×（d id、d 地图、h x、h y）、c 0：位置，客户端不用；17：
        // c n、n × s（屏蔽列表）；18 / 19：s 加入 / 移除。
        const int sub = l.c();
        auto miembro = [&](bool con_hp, bool lider) {
            Evento m = e;
            m.tipo = Ev::GRUPO;
            m.v[GR_TIPO] = GR_MIEMBRO;
            m.id = l.d();
            m.s[0] = l.s();
            m.v[GR_HP] = con_hp ? l.c() : 0xFF;
            m.v[GR_LIDER] = lider;
            l.d();
            l.h();
            l.h();
            if (!l.error) salida.push_back(m);
        };
        if (sub == 104) {
            const int n = l.c();
            Evento v = e;
            v.tipo = Ev::GRUPO;
            v.v[GR_TIPO] = GR_VACIAR;
            salida.push_back(v);
            for (int i = 0; i <= n && !l.error; ++i) miembro(true, i == 0);
        } else if (sub == 105) {
            miembro(false, false);
        } else if (sub == 106) {
            Evento m = e;
            m.tipo = Ev::GRUPO;
            m.v[GR_TIPO] = GR_LIDER_NUEVO;
            m.id = l.d();
            salida.push_back(m);
        } else if (sub == 17) {
            const int n = l.c();
            for (int i = 0; i < n && !l.error; ++i) {
                Evento b = e;
                b.tipo = Ev::BLOQUEADO;
                b.v[0] = 1;
                b.s[0] = l.s();
                if (!l.error) salida.push_back(b);
            }
        } else if (sub == 18 || sub == 19) {
            Evento b = e;
            b.tipo = Ev::BLOQUEADO;
            b.v[0] = sub == 18;
            b.s[0] = l.s();
            salida.push_back(b);
        }
        l.error = false;  // 110 与其余 106：用不到的位置
        return true;
    }
    if (e.origen == Srv::BOARD) {
        // `S_Board`：c 0、d 布告栏、d 编号（首页是 0x7FFFFFFF，另带 c 0、h 300：发帖费用）、c n、n ×（d 主题、s 作者、s 日期、s 标题）。
        l.c();
        Evento cab = e;
        cab.tipo = Ev::TABLON;
        cab.id = l.d();
        const u32 numero = l.d();
        const int n = l.c();
        if (numero == 0x7FFFFFFF) {
            l.c();
            l.h();
        }
        if (l.error) return false;
        salida.push_back(cab);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento t = e;
            t.tipo = Ev::TABLON_TEMA;
            t.id = l.d();
            const std::string_view autor = l.s(), fecha = l.s();
            t.s[1] = l.s();
            char buf[160];
            const int m = std::snprintf(buf, sizeof buf, "%.*s  %.*s", static_cast<int>(autor.size()), autor.data(),
                                        static_cast<int>(fecha.size()), fecha.data());
            t.s[0] = arena.copiar({buf, static_cast<size_t>(std::clamp(m, 0, static_cast<int>(sizeof buf) - 1))});
            if (!l.error) salida.push_back(t);
        }
        return true;
    }
    if (e.origen == Srv::HOUSELIST) {
        // `S_HouseList`：d 布告栏、h n、n ×（d 房屋、s 名字、h 面积、c 月、c 日、d 价格）。
        Evento cab = e;
        cab.tipo = Ev::CASAS;
        cab.id = l.d();
        const int n = l.h();
        if (l.error) return false;
        salida.push_back(cab);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento c = e;
            c.tipo = Ev::CASA;
            c.id = l.d();
            c.s[0] = l.s();
            c.v[CS_AREA] = l.h();
            c.v[CS_MES] = l.c();
            c.v[CS_DIA] = l.c();
            c.v[CS_PRECIO] = static_cast<i32>(l.d());
            if (!l.error) salida.push_back(c);
        }
        return !l.error;
    }
    if (e.origen == Srv::MAIL && l.quedan(1) && l.datos[0] <= 2) {
        // `S_Mail` 列表（类型 0 普通、1 血盟、2 已保存）：c 类型、h n、n ×（d 信、c 已读、d 日期、c 1 若是某人发的、s 对方、以 0 0 结尾的 UTF-16 主题）。
        Evento cab = e;
        cab.tipo = Ev::CORREO;
        cab.v[CO_TIPO] = l.c();
        const int n = l.h();
        if (l.error) return false;
        salida.push_back(cab);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento c = cab;
            c.v[CO_LISTA] = 1;
            c.id = l.d();
            c.v[CO_LEIDA] = l.c();
            if (l.perfil.correo_ymd) {
                // 字节 aa mm dd → 那天 12:00 UTC 的秒（列表只显示日期）
                int y = 2000 + l.c();
                const int mo = l.c(), d = l.c();
                if (mo <= 2) --y;  // days_from_civil：年份从三月算起
                const int era = y / 400, yoe = y - era * 400;
                const int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
                const int days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
                c.v[CO_FECHA] = days * 86400 + 43200;
            } else {
                c.v[CO_FECHA] = static_cast<i32>(l.d());
                c.v[CO_ENVIADA] = l.c();
            }
            c.s[0] = l.s();
            c.s[1] = texto_utf16(l);
            if (!l.error) salida.push_back(c);
        }
        return true;
    }
    if (e.origen == Srv::PRIVATESHOPLIST) {
        // `S_PrivateShop`：c 类型、d 卖家、h n。类型 0（卖）：n ×（c 顺序、c 祝福、h gfx、d 数量、d 价格、s 名字、c 0）。类型 1（收）：每件对他有用的自己的物品，c 顺序、d
        //  自己的物品、d 数量、d 价格。
        Evento cab = e;
        cab.tipo = Ev::TIENDA;
        cab.v[TP_TIPO] = l.c();
        cab.id = l.d();
        const int n = l.h();
        if (l.error) return false;
        salida.push_back(cab);
        for (int i = 0; l.quedan(1) && !l.error && (cab.v[TP_TIPO] == 1 || i < n); ++i) {
            Evento li = e;
            li.tipo = Ev::TIENDA_LINEA;
            li.id = cab.id;
            li.v[TP_ORDEN] = l.c();
            if (cab.v[TP_TIPO] == 0) {
                li.v[TP_BENDICION] = l.c();
                li.v[TP_GFX] = l.h();
                li.v[TP_CANTIDAD] = static_cast<i32>(l.d());
                li.v[TP_PRECIO] = static_cast<i32>(l.d());
                li.s[0] = l.s();
                l.c();
            } else {
                li.v[TP_ITEM] = static_cast<i32>(l.d());
                li.v[TP_CANTIDAD] = static_cast<i32>(l.d());
                li.v[TP_PRECIO] = static_cast<i32>(l.d());
            }
            if (!l.error) salida.push_back(li);
        }
        return true;
    }
    if (e.origen == Srv::RANGESKILLS) {
        // `S_RangeSkill`：c 动作、d 施法者、h x、h y、c 方向、d 序号、h 图形、c 类型、h 0、h n、n ×（d 目标、c 标记）。施法者做那个动作。图形：类型 0（施法者周围的范围：To
        // rnado、Fire Storm、Blizzard、Freezing Blizzard）只放一次，在施法者身上（精灵本身就带 4 个龙卷风，或覆盖全屏的暴风雪）；否则放在每个目标上。
        Evento acc = e;
        acc.tipo = Ev::ACCION_OBJETO;
        acc.v[0] = l.c();
        acc.id = l.d();
        const int cx = l.h(), cy = l.h();
        Evento dir = e;
        dir.tipo = Ev::CAMBIAR_DIRECCION;
        dir.id = acc.id;
        dir.v[0] = l.c() & 7;
        l.d();
        int gfx = l.h();
        const int tipo = l.c();
        l.h();
        int n = l.h();
        if (l.error) return false;
        salida.push_back(dir);
        salida.push_back(acc);
        if (tipo == 0) {
            Evento ef = e;
            ef.tipo = Ev::EFECTO;
            ef.id = acc.id;
            ef.v[EF_GFX] = gfx;
            ef.v[EF_X] = cx;
            ef.v[EF_Y] = cy;
            ef.v[EF_AREA] = 1;
            salida.push_back(ef);
            l.saltar(static_cast<size_t>(n) * 5);
            return !l.error;
        }
        for (int i = 0; i < n && !l.error; ++i) {
            Evento ef = e;
            ef.tipo = Ev::EFECTO;
            ef.id = l.d();
            ef.v[EF_GFX] = gfx;
            l.c();
            if (!l.error) salida.push_back(ef);
        }
        return !l.error;
    }
    bool ok = TABLA[static_cast<int>(e.origen)](l, e) && !l.error;
    if (ok && e.tipo != Ev::IGNORADO) salida.push_back(e);
    return ok;
}

}  // lin 命名空间结束
