// 事件：服务器每个包变成一个固定大小的 POD `Evento`，在帧开始时批量应用。文本是指向本帧内存池的视图（到它重置前有效）。
#pragma once
#include <string_view>
#include <vector>
#include "core/arena.h"
#include "proto/opcodes.h"

namespace lin
{

    enum class Ev : u8
    {
        DESCONECTADO,
        VERSION_SERVIDOR,
        RESULTADO_LOGIN,
        NOTICIAS,
        CANTIDAD_PERSONAJES,
        PERSONAJE,
        RESULTADO_CREAR,
        PERSONAJE_NUEVO,
        PERSONAJE_BORRADO,
        ENTRAR_JUEGO,
        ESTADO_PROPIO,
        MAPA,
        PONER_OBJETO,
        MOVER_OBJETO,
        QUITAR_OBJETO,
        CAMBIAR_DIRECCION,
        LUZ,
        HORA_JUEGO,
        CLIMA,
        HP,
        MP,
        MENSAJE_SERVIDOR,
        CHAT,
        ACCION_OBJETO,
        CAMBIO_VISUAL,
        EXPERIENCIA,
        LEGAL,
        SP_MR,
        DEFENSA,
        ATRIBUTOS,
        PESO,
        COMIDA,
        ATAQUE,
        HP_OBJETO,
        INVENTARIO_VACIAR,
        ITEM,
        ITEM_QUITAR,
        ITEM_NOMBRE,
        ITEM_CANTIDAD,
        ITEM_BENDICION,
        HECHIZOS,
        EFECTO,
        VELOCIDAD,
        ICONO_EFECTO,
        CAMBIO_FORMA,
        HTML,
        TELETRANSPORTE,
        LISTA_TIENDA,
        ITEM_TIENDA,
        PREGUNTA,
        INTERCAMBIO_ABRIR,
        INTERCAMBIO_ITEM,
        INTERCAMBIO_FIN,
        TITULO,
        EMBLEMA,
        MAGIA_EN_VENTA,
        PUERTA,
        PARALISIS,
        VENENO,
        CEGUERA,
        PEDIR_CANTIDAD,
        MASCOTA,
        ELEGIR_OBJETIVO_MASCOTA,
        MARCA_OBJETIVO,
        MARCADOR,
        INVISIBLE,
        RESUCITAR,
        NOMBRE_ROSA,
        LICOR,
        ANILLO,
        REINICIO,
        GRUPO,
        BLOQUEADO,
        SONIDO,
        TIENDA,
        TIENDA_LINEA,
        TABLON,
        TABLON_TEMA,
        TABLON_LEER,
        CORREO,
        CASAS,
        CASA,
        CASA_MAPA,
        GUERRA,
        ASEDIO,
        SENOR_CASTILLO,
        CASTILLO_FONDOS,
        FECHA_ASEDIO,
        USAR_MAPA,
        CLAN_EMBLEMA_OBJETO,
        DUELO,
        VOLVER_PERSONAJES, // S_PacketBox 5（id = 对手）与 42
        CAMBIO_NOMBRE,     // S_ChangeName：id = 对象，s[0] = 新名字
        COCINA,            // S_PacketBox 52（COOK_WINDOW）：v[0] = 子类型（1 = 打开），v[1] = 烹饪书页 - 1
        PESCA_PICADA,      // S_PacketBox 55（FISHING）：自己的浮标上出现咬钩
        IGNORADO,
    };

    // `Evento::v` 里按类型的索引（在 `decodificar.cpp` 里每个包的旁边有说明）。
    struct Evento
    {
        Ev tipo;
        Srv origen;
        u16 extra;
        u32 id;
        i32 v[16];
        std::string_view s[2];
    };
    static_assert(sizeof(Evento) <= 112, "Evento debe seguir siendo pequeño y POD");

    // `PERSONAJE` / `PERSONAJE_NUEVO` 的字段（角色列表）。
    enum : int
    {
        PJ_CLASE,
        PJ_SEXO,
        PJ_LEGAL,
        PJ_HP,
        PJ_MP,
        PJ_CA,
        PJ_NIVEL,
        PJ_FUE,
        PJ_DES,
        PJ_CON,
        PJ_SAB,
        PJ_CAR,
        PJ_INT,
        PJ_GM
    };
    // `PONER_OBJETO` 的字段。`OB_CANTIDAD`：`S_CharPack` 的 "exp" 字段，在地面物品（`S_DropItem`）里是数量。`OB_CLAN`：血盟 id（0 无血盟；用来请求它的徽章）。
    // `OB_RANGO`：血盟阶级（主人名字后那个字节的高半字节；4 = 王子，0xb = 无血盟）。`OB_NIVEL`：怪物等级（角色里是 0）。`OB_MASCOTA`：带主人名字时为 1（`S_PetPack`、`S_Su
    // mmonPack`）：玩家的宠物或召唤。自己角色与 NPC 是空的。
    enum : int
    {
        OB_X,
        OB_Y,
        OB_GFX,
        OB_ESTADO,
        OB_DIR,
        OB_LUZ,
        OB_VEL,
        OB_LEGAL,
        OB_FLAGS,
        OB_HP,
        OB_CANTIDAD,
        OB_CLAN,
        OB_NIVEL,
        OB_MASCOTA,
        OB_RANGO
    };
    // `ESTADO_PROPIO` 的字段。
    enum : int
    {
        EP_NIVEL,
        EP_EXP,
        EP_FUE,
        EP_INT,
        EP_SAB,
        EP_DES,
        EP_CON,
        EP_CAR,
        EP_HP,
        EP_HPMAX,
        EP_MP,
        EP_MPMAX,
        EP_CA,
        EP_COMIDA,
        EP_PESO,
        EP_LEGAL
    };
    // `DEFENSA` 的字段（`S_OwnCharAttrDef`）：AC 与元素抗性。
    enum : int
    {
        DF_CA,
        DF_FUEGO,
        DF_AGUA,
        DF_VIENTO,
        DF_TIERRA
    };
    // `MENSAJE_SERVIDOR` 的字段：`string-e.tbl` 里的 id、参数个数（s[0]、s[1]），以及是不是蓝色消息（`S_BlueMessage`，同格式）。
    enum : int
    {
        MS_ID,
        MS_NARGS,
        MS_AZUL
    };
    // `ITEM` 的字段（id = 物品 id，s[0] = 可见名字，带 "$N" 与后缀如 " ($9)"）。`ITEM_CANTIDAD` 用 `IT_CANTIDAD` 与 s[0]；`ITEM_BENDICION` 用`
    // IT_BENDICION`。`ITEM` 与 `ITEM_CANTIDAD`：s[0] 名字，s[1] 属性字节（未鉴定则空）。
    enum : int
    {
        IT_USO,
        IT_CARGAS,
        IT_GFX,
        IT_BENDICION,
        IT_CANTIDAD,
        IT_IDENTIFICADO
    };
    // `ATAQUE` 的字段（id = 攻击者）：目标、攻击者的动作、是否命中与它的方向。攻击法术（`S_UseAttackSkill`）与箭（`S_UseArrowSkill`）还带投射物的图形（`AT_GFX`，没有为 0）以
    // 及起点与终点的格。
    enum : int
    {
        AT_OBJETIVO,
        AT_ACCION,
        AT_GOLPE,
        AT_DIR,
        AT_GFX,
        AT_X0,
        AT_Y0,
        AT_X1,
        AT_Y1
    };
    // `HECHIZOS`（`S_AddSkill` / `S_DelSkill`）：`HZ_AGREGAR`（1）或去掉（0），从 `HZ_FILAS` 起是 `FILAS_HECHIZOS` 行按位的行，每整数 4 字节打包（第
    //  r 行、第 c 位 = 法术 r*8+c+1）。
    constexpr int FILAS_HECHIZOS = 28;
    enum : int
    {
        HZ_AGREGAR,
        HZ_FILAS
    };
    // `EFECTO`（`S_SkillSound`、`S_EffectLocation`、`S_RangeSkill`）：对象（id）或格（id = 0）上的图形。`EF_AREA`：施法者周围区域法术的图形（`S_RangeSk
    // ill` 类型 0），在它的格（`EF_X`、`EF_Y`）：由客户端按法术分布（`hechizos_ui.cpp` 的 `dibujar_area`）。
    enum : int
    {
        EF_GFX,
        EF_X,
        EF_Y,
        EF_AREA
    };
    // `VELOCIDAD`（`S_SkillHaste` / `S_SkillBrave`；id = 对象）：类（`VE_HASTE` 或 `VE_BRAVE`）、类型（haste：0 普通、1 快、2 慢；brave：0 无、1
    //  药水、3 精灵 waffle、4 快步、6 bloodlust）与持续秒数（发给别人时为 0）。
    enum : int
    {
        VE_CLASE,
        VE_TIPO,
        VE_SEG
    };
    enum : int
    {
        VE_HASTE,
        VE_BRAVE
    };
    // `ICONO_EFECTO`（`S_SkillIconShield`、`S_SkillIconAura`、`S_SkillIconGFX`）：类、类型与秒数（0 = 结束）。`IE_CONTEXTO`（要自己精灵或职业才能选格
    // 的 `S_PacketBox` 图标子类型，见 `mundo.h` 的 `icono_de_caja`）：`IE_TIPO` = 子类型（21、35、36、56、59、74、75），`IE_SEG` = 秒，`IE_EXTRA
    // …` = 额外字节（21：b0..b3；56：第二个 h；75：n）。
    enum : int
    {
        IE_CLASE,
        IE_TIPO,
        IE_SEG,
        IE_EXTRA
    };
    // `GRUPO`（`S_PacketBox` 104–110）：`GR_TIPO` `GR_VACIAR`（整个列表到）、`GR_MIEMBRO`（e.id、s[0] 名字、`GR_HP` 按 % 或 0xFF、`GR_LIDE
    // R`）、`GR_LIDER_NUEVO`（e.id）。`BLOQUEADO`（`S_PacketBox` 17–19）：s[0] 名字，v[0] 1 加了 / 0 去了。`SONIDO`（`S_Sound`）：v[0] 声音。
    enum : int
    {
        GR_TIPO,
        GR_HP,
        GR_LIDER
    };
    // `TIENDA`（`S_PrivateShop`）：e.id 卖家，`TP_TIPO` 0 卖的 / 1 收的；然后每行一个 `TIENDA_LINEA`：`TP_ORDEN`、`TP_CANTIDAD`、`TP_PRECIO
    // `，卖的还有 `TP_GFX`、`TP_BENDICION` 与 s[0] 名字；收的还有 `TP_ITEM`，可以卖给他的自己的物品。动作 70（商店打开）的 `ACCION_OBJETO`：s[0] 标题。`TABLON`
    // （`S_Board`）：e.id 布告栏；每个主题一个 `TABLON_TEMA`：e.id 主题，s[0] "作者 日期"，s[1] 标题。`TABLON_LEER`（`S_BoardRead`）：e.id 主题，s[0]"
    // 作者 日期 标题"，s[1] 正文。`CORREO`（`S_Mail`）：`CO_TIPO` 包的子类型（0–2 列表：每封信一个 `CORREO` 且 `CO_LISTA` = 1；0x10–0x12 正文；0x20/0x2
    // 1 发送结果在 `CO_OK`；0x30–0x32 与 0x40 删了或存了；0x50 新信提示，`CO_ENVIADA` = 是自己那封的副本）。e.id 信，`CO_LEIDA`、`CO_FECHA`（秒）、`CO_ENV
    // IADA`，s[0] 对方（寄件人或收件人），s[1] 主题或正文。`CASAS`（`S_HouseList`）：e.id 拍卖栏；每栋房一个 `CASA`：e.id 房，s[0] 名字，`CS_AREA`、`CS_MES`与
    //  `CS_DIA`（拍卖截止）与 `CS_PRECIO`（当前出价）。`CASA_MAPA`（`S_HouseMap`）：e.id 栏，v[0] 房。`USAR_MAPA`（`S_UseMap`）：e.id 地图物品，v[0]
    //  地图编号（1..18）。
    enum : int
    {
        CS_AREA,
        CS_MES,
        CS_DIA,
        CS_PRECIO
    };
    // `GUERRA`（`S_War`）：`GU_TIPO`（1 宣战、2 投降、3 结束、4 胜、6/7 结盟、8 "与…交战"），s[0] 与 s[1] 是血盟。`ASEDIO`（`S_PacketBox` 0–4）：`GU_T
    // IPO`（0 开始、1 结束、2 继续、3 主动、4 被占）与 `GU_CASTILLO`（1–8；3 与 4 时为 0）。
    enum : int
    {
        GU_TIPO,
        GU_CASTILLO
    };
    // `SENOR_CASTILLO`（`S_CastleMaster`）：e.id 角色，v[0] 城堡（0 = 已不是领主）。`CASTILLO_FONDOS`：e.id 角色；`CF_TIPO` `CF_TASA`（`S_Ta
    // xRate`：`CF_A` 最低、`CF_B` 最高）、`CF_DEPOSITAR`（`S_Deposit`）或 `CF_RETIRAR`（`S_Drawal`：`CF_B` 资金）。
    enum : int
    {
        CF_TIPO,
        CF_A,
        CF_B
    };
    enum : int
    {
        CF_TASA,
        CF_DEPOSITAR,
        CF_RETIRAR
    };
    // `FECHA_ASEDIO`（`S_WarTime`）：`FA_N` 时间从 `FA_MINUTOS` 起，自 Unix 纪元算的分钟（服务器本地时间）；s[0] 时区。
    enum : int
    {
        FA_N,
        FA_MINUTOS
    };
    enum : int
    {
        CO_TIPO,
        CO_LISTA,
        CO_LEIDA,
        CO_FECHA,
        CO_ENVIADA,
        CO_OK
    };
    enum : int
    {
        TP_TIPO,
        TP_ORDEN,
        TP_CANTIDAD,
        TP_PRECIO,
        TP_GFX,
        TP_BENDICION,
        TP_ITEM
    };
    enum : int
    {
        GR_VACIAR,
        GR_MIEMBRO,
        GR_LIDER_NUEVO
    };
    // `REINICIO`（`S_CharReset`，用 Candle of Reminiscence 重置属性）：`RE_TIPO` 1 开始（`RE_HP`、`RE_MP`、`RE_AC`、`RE_MAX`），2 每步之后的状
    // 态（`RE_NIVEL`、`RE_MAX`、`RE_HP`、`RE_MP`、`RE_AC` 与从 `RE_FUE` 起的 6 个属性：力、智、智、敏、体、魅），3 还差多少灵药点（`RE_PUNTOS`）。
    enum : int
    {
        RE_TIPO,
        RE_NIVEL,
        RE_MAX,
        RE_HP,
        RE_MP,
        RE_AC,
        RE_FUE,
        RE_PUNTOS = RE_FUE + 6
    };
    enum : int
    {
        IE_ESCUDO,
        IE_AURA,
        IE_ICONO,
        IE_FUERZA,
        IE_DESTREZA,
        IE_EVA,
        IE_CONTEXTO
    };
    // `CAMBIO_FORMA`（`S_ChangeShape`；id = 对象）：新 gfx 与是否保留武器（0 = 拿掉了）。
    enum : int
    {
        CF_GFX,
        CF_ARMA
    };
    // `HTML`（`S_NPCTalkReturn` / `S_ShowHTML`；id = 显示它的对象）：s[0] = 页面 id（`Text.pak` 里的 "<id>-e.html"；"monlist"：Shape Cha
    // nge 的形态列表），s[1] = 替换 `<var src="#N">` 的数据，用 `SEPARADOR_DATOS` 分隔；`HT_DATOS` = 有几个。"agsel"（`S_AuctionBoardRead`，拍卖
    // 栏里的一栋房）还带房：`HT_CASA`。
    constexpr char SEPARADOR_DATOS = '\x01';
    enum : int
    {
        HT_DATOS,
        HT_CASA
    };
    // `TELETRANSPORTE`（`S_Teleport`；id = 角色）：服务器等 `C_Teleport` 才移动它。`LISTA_TIENDA`（id = NPC）打开列表：`LT_TIPO`（`TipoLista`）
    // 与 `LT_CANTIDAD`；后面跟同样多的 `ITEM_TIENDA`（id = 商店里的索引或物品 id，`IT_GFX`、`TI_PRECIO`、`IT_CANTIDAD`、`IT_BENDICION`、s[0] =名
    // 字）。`LT_ALMACEN`：`S_Retrieve*List` 的仓库字节（3 个人、5 血盟、9 精灵；0x0b 宠物包），商店为 0。
    enum : int
    {
        LT_TIPO,
        LT_CANTIDAD,
        LT_ALMACEN
    };
    // `LISTA_REPARAR`（`S_SelectList` / `S_FixWeaponList`）：损坏的武器；`IT_CANTIDAD` = 损伤，`TI_PRECIO` = 修它花多少（每点 200 adena）。
    enum TipoLista : u8
    {
        LISTA_COMPRA,
        LISTA_VENTA,
        LISTA_RETIRO,
        LISTA_MASCOTA,
        LISTA_REPARAR
    };
    constexpr int TI_PRECIO = 6; // 在 Evento::v 里，排在 IT_* 各字段之后
    // `PREGUNTA`（`S_MessageYN`）：一个是/否问题。`PR_NUMERO` 与 `PR_TIPO`（`string-e.tbl` 里的 id：252 交换、953/954 队伍、97 入盟…）在回答里回传（`C
    // _Attr`）；s[0]、s[1] = 消息参数。
    enum : int
    {
        PR_NUMERO,
        PR_TIPO
    };
    // `INTERCAMBIO_ABRIR`（`S_Trade`；s[0] = 和谁）、`INTERCAMBIO_ITEM`（`S_TradeAddItem`：`IN_LADO` 0 自己的、1 对方的；`IN_GFX`、`IN_B
    // ENDICION`、s[0] = 带数量的名字）与 `INTERCAMBIO_FIN`（`S_TradeStatus`：`IN_CANCELADO`）。
    enum : int
    {
        IN_LADO,
        IN_GFX,
        IN_BENDICION
    };
    // `MAGIA_EN_VENTA`（`S_SkillBuy`）：魔法导师能教的法术，作索引掩码（索引 i = 技能 id i + 1）：0–31 位在 `MV_MASCARA`，32–63 在 `MV_MASCARA + 1`。
    enum : int
    {
        MV_MASCARA
    };
    enum : int
    {
        IN_CANCELADO
    };
    // `TITULO`（`S_CharTitle`；id = 角色，s[0] = 称号）。`EMBLEMA`（`S_Emblem`；id = 血盟，s[0] = 384 字节：16 × 12 像素 RGB555）。
    constexpr size_t BYTES_EMBLEMA = 384;
    // `PUERTA`（`S_Door`）：某个门（`PU_X`、`PU_Y`）的格能通过或不能（`PU_BLOQUEADA`）。
    enum : int
    {
        PU_X,
        PU_Y,
        PU_BLOQUEADA
    };
    // `PARALISIS`（`S_Paralysis`）：v[0] = 子类型（见 `mundo.h` 的 `Paralisis`）。`VENENO`（`S_Poison`；id = 对象）：`VE_VERDE`（中毒）与 `VE
    // _GRIS`（冰冻）。`CEGUERA`（`S_CurseBlind`）：v[0] 0 看得见、1 瞎、2 带 Floating Eye 的瞎。
    enum : int
    {
        VE_VERDE,
        VE_GRIS
    };
    // `PEDIR_CANTIDAD`（`S_InputAmount`；id = NPC 或对象）：`PC_PRECIO`、`PC_INICIAL`、`PC_MIN`、`PC_MAX` 与 s[0] = 随数量（`C_Amount`
    // ）回传的动作，s[1] = NPC 的名字（有的话）。
    enum : int
    {
        PC_PRECIO,
        PC_INICIAL,
        PC_MIN,
        PC_MAX
    };
    // `MASCOTA`（`S_PetCtrlMenu`；id = 宠物）：`MA_AGREGAR`（1 进列表，0 出），s[0] = 名字。`ELEGIR_OBJETIVO_MASCOTA`（`S_SelectTarget`；i
    // d = 宠物）：服务器要求选攻击谁。`MARCA_OBJETIVO`（`S_TrueTarget`；id = 被标记的目标，s[0] = 消息）。
    enum : int
    {
        MA_AGREGAR
    };
    // `MARCADOR`（`S_Bookmarks`；id = 书签，s[0] = 名字）：记下的传送地点。
    enum : int
    {
        MK_MAPA,
        MK_X,
        MK_Y
    };
    // `CHAT`：v[0] = 服务器的聊天类型（`TipoChat`），id = 说话的人（不知道为 0），s[0] = 服务器已拼好的文本（"名字: 你好"），s[1] = 发送者（只有私聊）。Shouts（类型 2）还带说话
    // 者的格：`CH_X` / `CH_Y` 有值时 `CH_CON_POS` = 1。
    enum : int
    {
        CH_X = 1,
        CH_Y,
        CH_CON_POS
    };
    enum TipoChat : u8
    {
        CHAT_NORMAL = 0,
        CHAT_GRITO = 2,
        CHAT_GLOBAL = 3,
        CHAT_CLAN = 4,
        CHAT_SISTEMA = 9, // 9 也是发出私聊后的回显
        CHAT_GRUPO = 11,
        CHAT_COMERCIO = 12,
        CHAT_ALIANZA = 13,
        CHAT_GRUPO_CHAT = 14,
        CHAT_SUSURRO = 16,
    };

} // lin 命名空间结束
