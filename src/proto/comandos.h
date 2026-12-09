// 客户端 → 服务器的包。在复用缓冲里组装，再排进网络线程。
#pragma once
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>
#include "proto/opcodes.h"
#include "recursos/big5.h"

namespace lin {

class Escritor {
public:
    Escritor(const TablaOpcodes& t, Cli op) : definido_(t.tiene(op)), big5_(t.perfil.texto_big5) { buf_.push_back(t.cli(op)); }
    // 该协议版本里没有这个命令时返回 false：`enviar()` 就不发（否则会带着别包（0 号）的编号发出去）。
    bool definido() const { return definido_; }
    // 追加一个字节。
    Escritor& c(u8 v) { buf_.push_back(v); return *this; }
    // 追加一个小端 u16。
    Escritor& h(u16 v) { c(static_cast<u8>(v)); return c(static_cast<u8>(v >> 8)); }
    // 追加一个小端 u32。
    Escritor& d(u32 v) { h(static_cast<u16>(v)); return h(static_cast<u16>(v >> 16)); }
    // 以 `\0` 结尾的字符串。台湾 3.80C 服务器上文本是 Big5：读的时候已转成 UTF-8（`decodificar.cpp`），所以发回去时要再转回 Big5（私聊、交换、血盟里的名字…）。
    Escritor& s(std::string_view t) {
        if (big5_) {
            utf8_a_big5(t, buf_);
            return c(0);
        }
        buf_.insert(buf_.end(), t.begin(), t.end());
        return c(0);
    }
    // 包体补到 4 的倍数（同原版客户端的 `mySend`；加密要求 4 字节对齐）。
    Bytes cuerpo() {
        while (buf_.size() < 4 || buf_.size() % 4) buf_.push_back(0);
        return buf_;
    }

private:
    std::vector<u8> buf_;
    bool definido_ = true;
    bool big5_ = false;
};

// `C_Result` 的类型：0 买（物品 = 商店列表里的索引）、1 卖、2 存仓库、3 取。仓库的类型用原版客户端的窗口类型：4 / 5 血盟仓库、8 / 9 精灵仓库（S3EP1U 0x4d1000；L1J 服务器在 `
// C_Result` 里读它们）。
enum TipoResultado : u8 { RESULTADO_COMPRA = 0, RESULTADO_VENTA = 1, RESULTADO_DEPOSITO = 2, RESULTADO_RETIRO = 3 };
struct LineaResultado {
    u32 item, cantidad;
};

namespace cmd {
// 格式：L1J-JP 3.63c 的 `C_*.java`。
inline Escritor version(const TablaOpcodes& t) { return Escritor(t, Cli::CLIENTVERSION); }
// C_Login：账号与密码。
inline Escritor login(const TablaOpcodes& t, std::string_view usuario, std::string_view clave) {
    Escritor e(t, Cli::LOGINPACKET);
    e.s(usuario).s(clave);
    return e;
}
// C_CharList：请求角色列表。
inline Escritor lista_personajes(const TablaOpcodes& t) { return Escritor(t, Cli::COMMONCLICK); }
// `C_CreateChar`：s 名字、c 职业、c 性别、c 力、c 敏、c 体、c 智、c 魅、c 精
Escritor crear_personaje(const TablaOpcodes& t, std::string_view nombre, u8 clase, u8 sexo, const u8 stats[6]);
// C_DelChar：按名字删除角色。
inline Escritor borrar_personaje(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::DELETECHAR);
    e.s(nombre);
    return e;
}
// C_EnterWorld：按名字进入世界。
inline Escritor entrar(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::LOGINTOSERVER);
    e.s(nombre);
    return e;
}
// `C_MoveChar`：h x、h y（出发格）、c 方向
inline Escritor mover(const TablaOpcodes& t, u16 x, u16 y, u8 dir) {
    Escritor e(t, Cli::MOVECHAR);
    e.h(x).h(y).c(dir);
    return e;
}
// C_ChangeHeading：转向某个方向。
inline Escritor girar(const TablaOpcodes& t, u8 dir) {
    Escritor e(t, Cli::CHANGEHEADING);
    e.c(dir);
    return e;
}
// C_KeepAlive：保活心跳。
inline Escritor mantener_vivo(const TablaOpcodes& t) { return Escritor(t, Cli::KEEPALIVE); }
// `C_Chat`：c 类型（`TipoChat`）、s 文本。服务器组装 "名字: 文本" 并发回给说话者，所以客户端不显示本地回显。
inline Escritor chat(const TablaOpcodes& t, u8 tipo, std::string_view texto) {
    Escritor e(t, Cli::CHAT);
    e.c(tipo).s(texto);
    return e;
}
// `C_Attack`：d 目标、h x、h y（目标格；打空时为 0）
inline Escritor atacar(const TablaOpcodes& t, u32 objetivo, u16 x, u16 y) {
    Escritor e(t, Cli::ATTACK);
    e.d(objetivo).h(x).h(y);
    return e;
}
// `C_Restart`：无包体。服务器把角色送回重开点，HP = 等级。
inline Escritor reiniciar(const TablaOpcodes& t) { return Escritor(t, Cli::RESTART); }
// `C_UseItem`：d 物品，药水、武器与盔甲再加 c 0。其他用途（传送卷轴、魔杖…）带别的字段：随各自交付项来。
inline Escritor usar_item(const TablaOpcodes& t, u32 item) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).c(0);
    return e;
}
// 带已选菜谱的烹饪书 `C_UseItem`（S3EP1U 0x4d3900，"cdcc"）：d 对象、c 1（cookStatus）、c 菜谱。
inline Escritor cocinar(const TablaOpcodes& t, u32 item, u8 receta) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).c(1).c(receta);
    return e;
}
// `C_PickUpItem` / `C_DropItem`：h x、h y、d 物品、d 数量（捡：3 格以内）
inline Escritor recoger(const TablaOpcodes& t, u16 x, u16 y, u32 item, u32 cantidad) {
    Escritor e(t, Cli::PICKUPITEM);
    e.h(x).h(y).d(item).d(cantidad);
    return e;
}
// C_DropItem：在地上丢下物品。
inline Escritor soltar(const TablaOpcodes& t, u16 x, u16 y, u32 item, u32 cantidad) {
    Escritor e(t, Cli::DROPITEM);
    e.h(x).h(y).d(item).d(cantidad);
    return e;
}
// `C_UseSkill`：c 行、c 列（skill id = 行 * 8 + 列 + 1），有目标时再加 d 目标、h x、h y。无目标时包只有 4 字节，服务器不多读。（传送、火墙与召集血盟带别的字段：还没用。）
inline Escritor usar_hechizo(const TablaOpcodes& t, u32 id, u32 objetivo, u16 x, u16 y) {
    Escritor e(t, Cli::USESKILL);
    e.c(static_cast<u8>((id - 1) / 8)).c(static_cast<u8>((id - 1) % 8));
    if (objetivo) e.d(objetivo).h(x).h(y);
    return e;
}
// 变身卷轴的 `C_UseItem`（用途 16）：d 物品、s 怪物（同服务器的 `PolyTable`；"none" 回普通形态）。用在别的物品上的（鉴定、附魔武器或盔甲）：d 物品、d 目标。
inline Escritor usar_item_sobre(const TablaOpcodes& t, u32 item, u32 objetivo) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).d(objetivo);
    return e;
}
// 指向对象或格子的物品 `C_UseItem`（useType 5、17、39：魔杖、法术卷轴）：d 对象、d 目标、h x、h y。
inline Escritor usar_item_apuntado(const TablaOpcodes& t, u32 item, u32 objetivo, u16 x, u16 y) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).d(objetivo).h(x).h(y);
    return e;
}
// C_UseItemText：对物品输入一段文字（如命名）。
inline Escritor usar_item_texto(const TablaOpcodes& t, u32 item, std::string_view texto) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).s(texto);
    return e;
}
// `C_NPCAction`：d 对象、s 动作。Shape Change 这样回应 "monlist"（带自己的 id）。拍卖布告栏还带房屋："select"、"map" 与 "apply" + s 编号。
inline Escritor accion_npc(const TablaOpcodes& t, u32 objeto, std::string_view accion, std::string_view casa = {}) {
    Escritor e(t, Cli::NPCACTION);
    e.d(objeto).s(accion);
    if (!casa.empty()) e.s(casa);
    return e;
}
// `C_NPCTalk`：d NPC。服务器用它的页面回（`S_NPCTalkReturn`）。
inline Escritor hablar_npc(const TablaOpcodes& t, u32 npc) {
    Escritor e(t, Cli::NPCTALK);
    e.d(npc);
    return e;
}
// `C_Result`：d NPC、c 类型、c 数量、c 0、数量 ×（d 物品、d 数量）。
inline Escritor resultado(const TablaOpcodes& t, u32 npc, TipoResultado tipo, std::span<const LineaResultado> lineas) {
    Escritor e(t, Cli::RESULT);
    e.d(npc).c(tipo).c(static_cast<u8>(lineas.size())).c(0);
    for (const LineaResultado& l : lineas) e.d(l.item).d(l.cantidad);
    return e;
}
// 代码 479 的 `C_Attr`（`S_BonusStats`，"RaiseAttr" 页，51 级起）：c 1（是）与要加的属性（"str"、"dex"、"con"、"int"、"wis"、"cha"）。那页的链接是 "r
// aise-str"…：客户端把它们翻成这个包（`C_NPCAction` 不认）。
constexpr u16 ATTR_SUBIR_ATRIBUTO = 479;
// C_Attr：加一点属性（STR/DEX/CON/INT/WIS/CHA）。
inline Escritor subir_atributo(const TablaOpcodes& t, std::string_view atributo) {
    Escritor e(t, Cli::ATTR);
    e.h(ATTR_SUBIR_ATRIBUTO).c(1).s(atributo);
    return e;
}
// 作为 `S_MessageYN` 回答的 `C_Attr`：h 类型、d 编号、h 类型、h 1 是 / 0 否。类型出现两次：`C_Attr` 用第二个来选问题，但战争相关的（217 接受、221 投降、222 结束）拿第一
// 个比；那里是 0 时，接受战争什么都不做。
inline Escritor responder(const TablaOpcodes& t, u32 numero, u16 tipo, bool si) {
    Escritor e(t, Cli::ATTR);
    e.h(tipo);
    // 长格式（3.63/3.80）：重复编号与类型，用 2 字节答。短格式（US 2009，协议档里没编号）：回答 1 字节，类型就够选问题了。
    if (t.perfil.bytes_numero_pregunta && !t.perfil.respuesta_corta) e.d(numero).h(tipo).h(si ? 1 : 0);
    else e.c(si ? 1 : 0);
    return e;
}
// 带文本的 `C_Attr`（`S_MessageYN` 要名字时：512 是房屋名）：h 类型、d 编号、h 类型、h 1、s 文本。
inline Escritor responder_texto(const TablaOpcodes& t, u32 numero, u16 tipo, std::string_view texto) {
    Escritor e(t, Cli::ATTR);
    e.h(tipo).d(numero).h(tipo).h(1).s(texto);
    return e;
}
// 城堡。`C_War`：c 类型（0 宣战、2 投降、3 结束）、s 血盟。
enum TipoGuerra : u8 { GUERRA_DECLARAR = 0, GUERRA_RENDIRSE = 2, GUERRA_TERMINAR = 3 };
// C_War：宣战/投降相关的血盟操作。
inline Escritor guerra(const TablaOpcodes& t, TipoGuerra tipo, std::string_view clan) {
    Escritor e(t, Cli::WAR);
    e.c(tipo).s(clan);
    return e;
}
// `C_Ship`（s3ep1）：h 目的地地图、h x、h y。原版（0x4a6750..0x4a6bc8）从船那幕的定时器发它。
inline Escritor barco(const TablaOpcodes& t, u16 mapa, u16 x, u16 y) {
    Escritor e(t, Cli::SHIP);
    e.h(mapa).h(x).h(y);
    return e;
}
// `C_Rank` 子类型 2 / 3 / 4：同盟列表 / 加入 / 退出（Whale 读 c 子类型、c 等级、s 名字；s3ep1 只读 c 子类型）。
inline Escritor alianza(const TablaOpcodes& t, u8 sub, std::string_view clan = {}) {
    Escritor e(t, Cli::RANK);
    e.c(sub);
    if (t.perfil.bytes_numero_pregunta) e.c(0).s(clan);  // 2009 美服客户端只发 `cc`（加入即面对面）
    return e;
}
// `C_Rank` 子类型 1（/rank）：c 1、c rank、s 名字。
inline Escritor rango_clan(const TablaOpcodes& t, u8 rango, std::string_view nombre) {
    Escritor e(t, Cli::RANK);
    e.c(1).c(rango).s(nombre);
    return e;
}
// `C_ExtraCommand`（s3ep1）：c 动作 id（Alt+1 / 2 / 3 发 0x44 / 0x45 / 0x43）。
inline Escritor emote(const TablaOpcodes& t, u8 accion) {
    Escritor e(t, Cli::EXTCOMMAND);
    e.c(accion);
    return e;
}
// `C_Propose`：c 0 向面前的角色求婚，c 1 离婚。
inline Escritor proponer(const TablaOpcodes& t, bool divorcio) {
    Escritor e(t, Cli::PROPOSE);
    e.c(divorcio ? 1 : 0);
    return e;
}
// `C_Fight`（/duel，面前的角色）与 `C_CheckPK`（/checkpk）：只有 opcode。
inline Escritor duelo(const TablaOpcodes& t) { return Escritor(t, Cli::FIGHT); }
// C_CheckPk：查看 PK 状态。
inline Escritor ver_pk(const TablaOpcodes& t) { return Escritor(t, Cli::CHECKPK); }
// `C_CreateParty` 类型 2（/chatinvite）：s 名字（邀请进聊天组）。
inline Escritor invitar_chat(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::CREATEPARTY);
    e.c(2).s(nombre);
    return e;
}
// `C_TaxRate`：d 角色、c 税率（10–50）。
inline Escritor tasa_castillo(const TablaOpcodes& t, u32 personaje, u8 tasa) {
    Escritor e(t, Cli::TAXRATE);
    e.d(personaje).c(tasa);
    return e;
}
// `C_Deposit` / `C_Drawal`：d 角色、d 数量（存入或取出城堡资金）。
inline Escritor fondos_castillo(const TablaOpcodes& t, bool depositar, u32 personaje, u32 cantidad) {
    Escritor e(t, depositar ? Cli::DEPOSIT : Cli::DRAWAL);
    e.d(personaje).d(cantidad);
    return e;
}
// `C_ChangeWarTime`：没数据；服务器用 `S_WarTime` 回下次攻城的日期。
inline Escritor fecha_asedio(const TablaOpcodes& t) { return Escritor(t, Cli::CHANGEWARTIME); }
// 队伍。`C_CreateParty`：c 0（普通分配；1 自动）、d 受邀角色。
inline Escritor invitar_grupo(const TablaOpcodes& t, u32 personaje, u8 tipo = 0) {
    Escritor e(t, Cli::CREATEPARTY);
    e.c(tipo).d(personaje);
    return e;
}
// `C_LoginToServerOK`：c 哪个（0 世界聊天、2 私聊、6 交易聊天）、c 1 收 / 0 拒（选项页里的聊天开关）。
inline Escritor opcion_chat(const TablaOpcodes& t, u8 que, bool recibir) {
    Escritor e(t, Cli::LOGINTOSERVEROK);
    e.c(que).c(recibir ? 1 : 0);
    return e;
}
inline Escritor ver_grupo(const TablaOpcodes& t) { return Escritor(t, Cli::PARTYLIST); }  // S_Party 的「party」页
// C_PartyControl：退出队伍。
inline Escritor dejar_grupo(const TablaOpcodes& t) { return Escritor(t, Cli::LEAVEPARTY); }
// C_PartyControl：把某人踢出队伍。
inline Escritor echar_del_grupo(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::BANPARTY);
    e.s(nombre);
    return e;
}
// 交换。`C_Trade` 不带对谁：服务器取面前的角色（自己朝向的那一格，面对面，`FaceToFace`）。之后 `C_TradeAddItem`（d 物品、d 数量）、`C_TradeOK` 与 `C_TradeCance
// l`。
inline Escritor pedir_intercambio(const TablaOpcodes& t) { return Escritor(t, Cli::TRADE); }
// C_Trade：把物品放进交易窗口。
inline Escritor ofrecer_item(const TablaOpcodes& t, u32 item, u32 cantidad) {
    Escritor e(t, Cli::TRADEADDITEM);
    e.d(item).d(cantidad);
    return e;
}
// C_TradeOK：确认交易。
inline Escritor aceptar_intercambio(const TablaOpcodes& t) { return Escritor(t, Cli::TRADEADDOK); }
// C_TradeCancel：取消交易。
inline Escritor cancelar_intercambio(const TablaOpcodes& t) { return Escritor(t, Cli::TRADEADDCANCEL); }
// 血盟。创建（s 名字；只有王子，30 000 adena）、加入（与自己的王子面对面，无包体）、退出、踢人（s 名字）、看成员（`S_Pledge` 的 "pledge"）与请求某血盟的徽章（d 血盟 → `S_Emblem`
// ）。
inline Escritor crear_clan(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::CREATECLAN);
    e.s(nombre);
    return e;
}
// C_Pledge：申请加入血盟。
inline Escritor entrar_clan(const TablaOpcodes& t) { return Escritor(t, Cli::JOINCLAN); }
// C_Pledge：退出当前血盟。
inline Escritor dejar_clan(const TablaOpcodes& t) { return Escritor(t, Cli::LEAVECLAN); }
// C_Pledge：把成员踢出血盟。
inline Escritor echar_del_clan(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::BANCLAN);
    e.s(nombre);
    return e;
}
// C_Pledge：查看血盟信息。
inline Escritor ver_clan(const TablaOpcodes& t) { return Escritor(t, Cli::PLEDGE); }
// C_Emblem：请求某血盟的徽章。
inline Escritor pedir_emblema(const TablaOpcodes& t, u32 clan) {
    Escritor e(t, Cli::CLAN);
    e.d(clan);
    return e;
}
// `C_Emblem`：384 字节（16 × 12 像素 RGB555）：自己血盟的徽章（只有王子）。
inline Escritor subir_emblema(const TablaOpcodes& t, std::span<const u8> datos) {
    Escritor e(t, Cli::EMBLEM);
    for (u8 b : datos) e.c(b);
    return e;
}
// 魔法导师。`C_SkillBuy`：d NPC（其页面的 "buyspell" 链接）；服务器用 `S_SkillBuy` 回。`C_SkillBuyOK`：h n、n × d 索引（skill id − 1）。
inline Escritor pedir_magia(const TablaOpcodes& t, u32 npc) {
    Escritor e(t, Cli::SKILLBUY);
    e.d(npc);
    return e;
}
// 按法术索引一次学多个（一条请求里给索引列表）。
inline Escritor aprender_magia(const TablaOpcodes& t, std::span<const u32> indices) {
    Escritor e(t, Cli::SKILLBUYOK);
    e.h(static_cast<u16>(indices.size()));
    for (u32 i : indices) e.d(i);
    return e;
}
// `C_Door`：h x、h y、d 门（开或关；上锁的消耗钥匙）。
inline Escritor puerta(const TablaOpcodes& t, u16 x, u16 y, u32 id) {
    Escritor e(t, Cli::DOOR);
    e.h(x);
    e.h(y);
    e.d(id);
    return e;
}
// `C_DeleteInventoryItem`：d 物品、d 数量（背包的垃圾桶；0 会是整堆）。
inline Escritor borrar_item(const TablaOpcodes& t, u32 item, u32 cantidad) {
    Escritor e(t, Cli::DELETEINVENTORYITEM);
    e.d(item).d(cantidad);
    return e;
}
// `C_EnterPortal`：传送门格子的 h x、h y（服务器在其地图的 `DungeonTable` 里查）。`C_FishClick`：浮标有咬钩时 c 1（exe 0x469220）。
inline Escritor click_pesca(const TablaOpcodes& t, bool picada) {
    Escritor e(t, Cli::FISHCLICK);
    e.c(picada ? 1 : 0);
    return e;
}
// C_Portal：踩上传送点。
inline Escritor entrar_portal(const TablaOpcodes& t, u16 x, u16 y) {
    Escritor e(t, Cli::ENTERPORTAL);
    e.h(x).h(y);
    return e;
}
// `C_CharReset`（重置属性）：1 + 6 项初始（力、精、智、敏、体、魅）；2 + 步（0 升一级、7 十级、1–6 一级且在该属性加一点、8 + 属性结束）；3 + 6 项最终（分完灵药点之后）。
inline Escritor reinicio(const TablaOpcodes& t, u8 etapa, std::initializer_list<u8> datos) {
    Escritor e(t, Cli::CHARRESET);
    e.c(etapa);
    for (u8 v : datos) e.c(v);
    return e;
}
// `C_Exclude`：s 名字（屏蔽或解除：服务器用 `S_PacketBox` 18 或 19 回）。
inline Escritor bloquear(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::EXCLUDE);
    e.s(nombre);
    return e;
}
// `C_Buddy`（好友列表：`S_Buddy`，"buddy" 页）、`C_AddBuddy` / `C_DeleteBuddy`：s 名字。
inline Escritor amigos(const TablaOpcodes& t) { return Escritor(t, Cli::BUDDYLIST); }
// C_Friend：添加/删除好友。
inline Escritor amigo(const TablaOpcodes& t, bool agregar, std::string_view nombre) {
    Escritor e(t, agregar ? Cli::ADDBUDDY : Cli::DELETEBUDDY);
    e.s(nombre);
    return e;
}
// `C_ChatParty`（聊天组）：0 + s 名字踢人，1 退出，2 显示列表。
inline Escritor grupo_chat(const TablaOpcodes& t, u8 tipo, std::string_view nombre = {}) {
    Escritor e(t, Cli::CHATPARTY);
    e.c(tipo);
    if (tipo == 0) e.s(nombre);
    return e;
}
// 玩家商店。`C_Shop`：c 0、h n 卖、n ×（d 物品、d 价格、d 数量）、h n 收（同上）、以及标题（后面的字节：在 `S_DoActionShop` 里重复给别人）；c 1 关店。
struct LineaTienda {
    u32 item, precio, cantidad;
};
inline Escritor abrir_tienda(const TablaOpcodes& t, std::span<const LineaTienda> venta, std::string_view titulo,
                             std::span<const LineaTienda> compra = {}) {
    Escritor e(t, Cli::SHOP);
    e.c(0).h(static_cast<u16>(venta.size()));
    for (const LineaTienda& l : venta) e.d(l.item).d(l.precio).d(l.cantidad);
    e.h(static_cast<u16>(compra.size()));
    for (const LineaTienda& l : compra) e.d(l.item).d(l.precio).d(l.cantidad);
    e.s(titulo);
    return e;
}
// 关闭商店窗口。
inline Escritor cerrar_tienda(const TablaOpcodes& t) {
    Escritor e(t, Cli::SHOP);
    e.c(1);
    return e;
}
// `C_ShopList`：c 类型（0 他卖的、1 他收的）、d 卖家。回 `S_PrivateShop`。
inline Escritor ver_tienda(const TablaOpcodes& t, u8 tipo, u32 vendedor) {
    Escritor e(t, Cli::SHOPLIST);
    e.c(tipo).d(vendedor);
    return e;
}
// 卖给他（`C_Result` 类型 1）：d 卖家、c 1、c 1、c 0、d 自己的物品、3 字节数量（readCH）、c 顺序。买是 `C_Result` 类型 0，每行（顺序、数量）。
inline Escritor vender_a_tienda(const TablaOpcodes& t, u32 vendedor, u32 item, u32 cantidad, u8 orden) {
    Escritor e(t, Cli::RESULT);
    e.d(vendedor).c(RESULTADO_VENTA).c(1).c(0).d(item);
    e.c(static_cast<u8>(cantidad)).c(static_cast<u8>(cantidad >> 8)).c(static_cast<u8>(cantidad >> 16)).c(orden);
    return e;
}
// 村庄布告栏。`C_Board`：d 布告栏（回 `S_Board`，第一页）。`C_BoardBack`：d 布告栏、d 最后看到的主题（下一页）。`C_BoardRead`：d 布告栏、d 主题（`S_BoardRead`）
// 。`C_BoardWrite`：d 布告栏、s 标题、s 正文（花 300 adena）。`C_BoardDelete`：d 布告栏、d 主题。
inline Escritor tablon(const TablaOpcodes& t, Cli c, u32 tablon_id, u32 tema = 0) {
    Escritor e(t, c);
    e.d(tablon_id);
    if (c != Cli::BOARD) e.d(tema);
    return e;
}
// C_BoardWrite：在公告板上发帖。
inline Escritor escribir_tablon(const TablaOpcodes& t, u32 tablon_id, std::string_view titulo, std::string_view texto) {
    Escritor e(t, Cli::BOARDWRITE);
    e.d(tablon_id).s(titulo).s(texto);
    return e;
}
// 邮件。`C_Mail`：c 类型；0–2 打开那个收件箱；0x10–0x12 + d 信 读；0x30–0x32 + d 删；0x40 + d 保存；0x20（50 adena）或 0x21（给血盟，1000 adena）+h
//  0 + s 收件人（或血盟）+ 主题与 UTF-16LE 正文，各自以 0 0 结尾。
inline Escritor correo(const TablaOpcodes& t, u8 tipo, u32 carta = 0) {
    Escritor e(t, Cli::MAIL);
    e.c(tipo);
    if (tipo >= 0x10) e.d(carta);
    return e;
}
// C_Mail：写信（可发给血盟）。
inline Escritor escribir_correo(const TablaOpcodes& t, bool al_clan, std::string_view a_quien, std::string_view asunto,
                                std::string_view texto) {
    Escritor e(t, Cli::MAIL);
    e.c(al_clan ? 0x21 : 0x20).h(0).s(a_quien);
    for (std::string_view parte : {asunto, texto}) {
        for (char ch : parte) e.c(static_cast<u8>(ch)).c(0);
        e.c(0).c(0);
    }
    return e;
}
// `C_GiveItem`：d 给谁（NPC 或宠物）、h x、h y（不用）、d 物品、d 数量。
inline Escritor dar_item(const TablaOpcodes& t, u32 objetivo, u16 x, u16 y, u32 item, u32 cantidad) {
    Escritor e(t, Cli::GIVEITEM);
    e.d(objetivo);
    e.h(x);
    e.h(y);
    e.d(item);
    e.d(cantidad);
    return e;
}
// `C_Amount`：d 对象（`S_InputAmount` 那个）、d 数量、c 0、s 动作。
inline Escritor cantidad(const TablaOpcodes& t, u32 objeto, u32 n, std::string_view accion) {
    Escritor e(t, Cli::AMOUNT);
    e.d(objeto);
    e.d(n);
    e.c(0);
    e.s(accion);
    return e;
}
// `C_PetMenu`：d 宠物（回 `S_PetInventory`）。
inline Escritor inventario_mascota(const TablaOpcodes& t, u32 mascota) {
    Escritor e(t, Cli::PETMENU);
    e.d(mascota);
    return e;
}
// `C_UsePetItem`：c ?（在 `S_PetEquipment` 里返回）、d 宠物、c 其背包的行。
inline Escritor usar_item_mascota(const TablaOpcodes& t, u32 mascota, u8 fila) {
    Escritor e(t, Cli::USEPETITEM);
    e.c(0);
    e.d(mascota);
    e.c(fila);
    return e;
}
// `C_SelectTarget`：d 宠物、c 0、d 目标（回答 `S_SelectTarget`）。
inline Escritor objetivo_mascota(const TablaOpcodes& t, u32 mascota, u32 objetivo) {
    Escritor e(t, Cli::SELECTTARGET);
    e.d(mascota);
    e.c(0);
    e.d(objetivo);
    return e;
}
// `C_ChangeChar`：无数据。退出角色回到角色列表。
inline Escritor cambiar_personaje(const TablaOpcodes& t) { return Escritor(t, Cli::CHANGECHAR); }
// `C_FixWeaponList`：无数据（铁匠的 "fix" 链接；回 `S_FixWeaponList`）。
inline Escritor armas_a_reparar(const TablaOpcodes& t) { return Escritor(t, Cli::FIXWEAPONLIST); }
// `C_SelectList`：d 武器、d 铁匠（3 格以内；每点损伤 200 adena）。
inline Escritor reparar_arma(const TablaOpcodes& t, u32 arma, u32 npc) {
    Escritor e(t, Cli::SELECTLIST);
    e.d(arma);
    e.d(npc);
    return e;
}
// `C_AddBookmark` / `C_DeleteBookmark`：s 名字。
inline Escritor marcar_lugar(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::BOOKMARK);
    e.s(nombre);
    return e;
}
// C_DelBookmark：删除一个传送标记。
inline Escritor borrar_marcador(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::BOOKMARKDELETE);
    e.s(nombre);
    return e;
}
// 传送卷轴的 `C_UseItem`（用途 6 与 29）：d 物品、h 地图、d 书签（0 = 随机）。
inline Escritor usar_teleport(const TablaOpcodes& t, u32 item, u16 mapa, u32 marcador) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).h(mapa).d(marcador);
    return e;
}
// Teleport / Mass Teleport 的 `C_UseSkill`：c 行、c 列、h 地图、d 书签。
inline Escritor hechizo_teleport(const TablaOpcodes& t, u32 id, u16 mapa, u32 marcador) {
    Escritor e(t, Cli::USESKILL);
    e.c(static_cast<u8>((id - 1) / 8)).c(static_cast<u8>((id - 1) % 8));
    e.h(mapa).d(marcador);
    return e;
}
// `C_Title`：s 角色、s 称号（自己 40 级起；王子给血盟成员）。
inline Escritor poner_titulo(const TablaOpcodes& t, std::string_view personaje, std::string_view titulo) {
    Escritor e(t, Cli::TITLE);
    e.s(personaje).s(titulo);
    return e;
}
// `C_Who`：s 名字（空：有多少人在线）。
inline Escritor quien(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::WHO);
    e.s(nombre);
    return e;
}
// `C_Teleport`：无包体。回答 `S_Teleport`：服务器这时才移动角色。
inline Escritor teletransporte(const TablaOpcodes& t) { return Escritor(t, Cli::TELEPORT); }
// `C_ChatWhisper`：s 收件人、s 文本
inline Escritor susurrar(const TablaOpcodes& t, std::string_view destino, std::string_view texto) {
    Escritor e(t, Cli::CHATWHISPER);
    e.s(destino).s(texto);
    return e;
}
}  // cmd 命名空间结束

}  // lin 命名空间结束
