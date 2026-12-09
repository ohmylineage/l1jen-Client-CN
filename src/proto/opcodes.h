// Opcodes：代码用内部 id；线上号随协议版本变，用一张表翻译（`PLAN_CLIENTE.md` §4.2）。
#pragma once
#include <string_view>
#include "core/tipos.h"

namespace lin {

// 服务器 → 客户端（L1J 的名字）。
enum class Srv : u8 {
    DESCONOCIDO = 0,
    INITPACKET, SERVERVERSION, LOGINRESULT, COMMONNEWS, CHARAMOUNT, CHARLIST, NEWCHARPACK,
    NEWCHARWRONG, DETELECHAROK, LOGINTOGAME, DISCONNECT, OWNCHARSTATUS, MAPID, CHARPACK,
    MOVEOBJECT, REMOVE_OBJECT, CHANGEHEADING, LIGHT, GAMETIME, WEATHER, SERVERMSG, HPUPDATE,
    MPUPDATE, NORMALCHAT, GLOBALCHAT, CHARVISUALUPDATE, TELEPORT, DOACTIONGFX, SPMR,
    OWNCHARATTRDEF, CHARTITLE, EXP, LAWFUL, WHISPERCHAT, NPCSHOUT, OWNCHARSTATUS2, PACKETBOX,
    BLUEMESSAGE, ATTACKPACKET, HPMETER, INVLIST, ADDITEM, DELETEINVENTORYITEM, ITEMNAME, ITEMAMOUNT,
    ITEMCOLOR, ADDSKILL, DELSKILL, SKILLSOUNDGFX, EFFECTLOCATION, SKILLHASTE, SKILLBRAVE, SKILLICONSHIELD,
    RANGESKILLS, POLY, SHOWHTML, SHOWSHOPBUYLIST, SHOWSHOPSELLLIST, SHOWRETRIEVELIST,
    YES_NO, TRADE, TRADEADDITEM, TRADESTATUS, EMBLEM, SKILLBUY,
    DOOR, PARALYSIS, POISON, CURSEBLIND, INPUTAMOUNT, PETCTRL, SELECTTARGET, TRUETARGET,
    BOOKMARKS, SELECTLIST, IDENTIFYDESC, INVIS, RESURRECTION, STRUP, DEXUP, PINKNAME, LIQUOR, BLESSOFEVA, ABILITY, SOUND, PRIVATESHOPLIST, BOARD, BOARDREAD, MAIL,
    HOUSELIST, HOUSEMAP, WAR, CASTLEMASTER, TAXRATE, DEPOSIT, DRAWAL, USEMAP,
    REDMESSAGE, CLANNAME, CLANATTENTION, CHANGENAME,
    WARTIME,
    CANTIDAD
};

// 客户端 → 服务器。
enum class Cli : u8 {
    CLIENTVERSION, LOGINPACKET, COMMONCLICK, NEWCHAR, DELETECHAR, LOGINTOSERVER, MOVECHAR,
    CHANGEHEADING, KEEPALIVE, QUITGAME, CHAT, CHATWHISPER, ATTACK, RESTART, USEITEM, PICKUPITEM,
    DROPITEM, USESKILL, NPCACTION, NPCTALK, RESULT, TELEPORT, ATTR,
    CREATEPARTY, PARTYLIST, LEAVEPARTY, BANPARTY, TRADE, TRADEADDITEM, TRADEADDOK, TRADEADDCANCEL,
    CREATECLAN, JOINCLAN, LEAVECLAN, BANCLAN, TITLE, PLEDGE, WHO, CLAN, EMBLEM, SKILLBUY, SKILLBUYOK,
    DOOR, GIVEITEM, AMOUNT, PETMENU, USEPETITEM, SELECTTARGET,
    CHANGECHAR, FIXWEAPONLIST, SELECTLIST, BOOKMARK, BOOKMARKDELETE, DELETEINVENTORYITEM,
    EXITGHOST, RETURNTOLOGIN, ENTERPORTAL, CHARRESET, EXCLUDE, BUDDYLIST, ADDBUDDY, DELETEBUDDY, CHATPARTY, SHOP, SHOPLIST,
    BOARD, BOARDREAD, BOARDNEXT, BOARDWRITE, BOARDDELETE, MAIL,
    WAR, TAXRATE, DEPOSIT, DRAWAL, CHANGEWARTIME,
    LOGINTOSERVEROK,  // C_LoginToServerOK（聊天选项）：c 类型，c 开关
    SHIP,  // C_Ship（s3ep1 33）：h 目标地图，h x，h y；坐船到岸时由客户端发
    PROPOSE,  // C_Propose：c 0 求婚，c 1 离婚
    FIGHT,  // C_Fight（/duel）：无包体
    CHECKPK,  // C_CheckPK（/checkpk）：无包体
    EXTCOMMAND,  // C_ExtraCommand（s3ep1 38）：c 动作，服务端会当作 S_DoActionGFX 转发
    RANK,  // C_Rank：c 子类型（1 排名，2 联盟列表，3 加入，4 退出），c 等级，s 名字
    FISHCLICK,  // C_FishClick：c 是否咬钩（服务端忽略它，自己判时机）
    CANTIDAD
};

// 包体格式里随版本变的参数（opcode 号在表里）。所有版本差异都表达为这里的一个数据，而不是解码器里的 `if`（见 `docs/analisis/PLAN_MULTIVERSION.md`）。每个字段以 3.63c 的值开
// 头，那是基准。
struct PerfilProtocolo {
    u8 bytes_vida = 2;  // 生命与魔力的字段宽度（S_OwnCharStatus、S_HPUpdate、S_MPUpdate）；3.80C 是 4
    // 物品体（`S_AddItem`、`S_InvList`）：3.63/3.80 在类型前放一个 h 魔法触媒字段（2 字节），并以固定尾巴结束（c 10、d 0、d 0、h 0 = 11 字节）；US 2009 两样都没
    // 有。
    u8 bytes_catalizador_item = 2;
    u8 bytes_cola_item = 11;
    // 是/否询问（`S_MessageYN`）与它的回答（`C_Attr`）。3.63/3.80 先放一个 h 0 与一个带问题号的 d，回答用 2 字节的号+类型+回答；US 2009 只发类型，回答用 1 字节（类型够选
    // 问题）。见 `pregunta` 与 `responder`：有号 = 长格式；没号（0）= 短格式。
    u8 bytes_pre_pregunta = 2;
    u8 bytes_numero_pregunta = 4;
    // 攻击包里打击/命中字段的宽度（`S_AttackPacket` 及各变体）：3.0c/US 2009 用 1 字节（`writeC`），3.3c 起用 2 字节（`writeH`；见 jp363 的 `S_Attack
    // Packet.java` 注释，它保留了两种）。宽度读错会让方向错位，把未命中当成命中。
    u8 bytes_golpe_ataque = 2;
    // 服务器文本的编码：Big5（台湾 3.80C）解码时转 UTF-8；false = 原样 CP949。
    bool texto_big5 = false;
    u8 rango_principe = 4;  // 王子自身血盟等级的 nibble（3.80C 是 10）；0xb = 没有血盟
    u8 marcadores_ranuras = 104;  // S_BookmarkLoad 的槽位字节数（3.80C 是 127）
    // L1JGO-Whale（tw380）把 `C_Attr` 的回答读作 [h 类型][c 回答]，虽然 `S_MessageYN` 来的是长格式：开着这个，`responder` 发短回答（长回答会让所有回答都读成"否"
    // ）。
    bool respuesta_corta = false;
    // `S_Mail` 列表的行：l1j-en classic（US 2009）发 `d id, c 已读, c 年, c 月, c 日, s 寄件人, 主题`（每行都是收到的信）；L1J-JP / Whale 发 `d i
    // d, c 已读, d unix 时间, c 自己的副本, s 对方, 主题`。
    bool correo_ymd = false;
};

struct TablaOpcodes {
    Srv srv_de_cable[256];  // 线上编号 → 内部枚举
    u8 cable_de_cli[static_cast<int>(Cli::CANTIDAD)];  // 内部枚举 → 线上编号
    // 这个版本里命令有号。不能只判 线上号 != 0：0 也是有效的（s3ep1 的 BOOKMARK）。
    bool cli_definido[static_cast<int>(Cli::CANTIDAD)];
    u8 cable_init;  // 初始包的 opcode（不加密）
    PerfilProtocolo perfil;  // 这一版协议各包体的格式

    // 线上编号转内部 Srv（没有则返回无效值）。
    Srv srv(u8 cable) const { return srv_de_cable[cable]; }
    // 内部 Cli 转线上编号。
    u8 cli(Cli c) const { return cable_de_cli[static_cast<int>(c)]; }
    // 这个版本的协议里有没有这条客户端包。
    bool tiene(Cli c) const { return cli_definido[static_cast<int>(c)]; }
};

// 可用版本："jp363"（L1J-JP 3.63c）、"tw380"（台湾 3.80C，L1JGO-Whale）与 "s3ep1"（3.0 English / US 2009，l1j-en/classic）。待办：从 `doc
// s/analisis/opcodes` 的 `opcodes.txt` 加载其余的（s3ep1、kr380…）。
bool tabla_opcodes(std::string_view version, TablaOpcodes& salida);

const char* nombre_srv(Srv s);

}  // lin 命名空间结束
