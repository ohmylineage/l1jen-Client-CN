// 按列式表格的游戏状态，以及改变它的各系统。网络事件在帧开头成批应用（`aplicar_eventos`）。插值位置与动画帧是状态与时间的纯函数：没有每帧更新的逐对象动画状态。
#pragma once
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "core/tabla_soa.h"
#include "mundo/cargador_segmentos.h"
#include "mundo/inventario.h"
#include "proto/eventos.h"
#include "recursos/hechizos.h"
#include "recursos/mapa.h"
#include "recursos/pak.h"
#include "recursos/tabla_sprites.h"

namespace lin {

// 对象的忙碌队列（exe 0x4cb080 / 0x4cb8a0 `IsBusy`）：对象还在做动作或走步时到的 `S_MoveCharPacket`、`S_DoActionGFX` 与 `S_AttackPacket` 在这里
// 等，结束后再跑。
constexpr u32 MAX_COLA = 8;
struct ColaObjeto {
    u8 n = 0;
    Evento e[MAX_COLA];
};

// 对象表（角色、NPC、怪物、门…）的列。
enum ColObjeto : size_t {
    O_X, O_Y,  // 当前格子（移动中则是目标格）
    O_XANT, O_YANT,  // 上一段路开始的位置（格子，带小数）
    O_TMOV,  // 上一段路的起始时刻（毫秒）
    O_DURMOV,  // 这段路的时长（毫秒）：取它精灵的走路动画长度
    O_DIR, O_GFX, O_ESTADO,  // 状态 = 当前武器（加到基础动作上），或 ESTADO_MUERTO
    O_ACCION, O_TACCION,  // 一次性动作（攻击、受伤……）及其起始时刻（可能在未来）；0xFF = 没有
    O_LUZ, O_HP, O_FLAGS,  // HP 百分比（S_CharPack、S_HpMeter；0xFF = 未知）
    O_VEL,  // S_CharPack 的速度：0 正常，1 快（加速），2 慢
    O_CANTIDAD,  // 地上的物品：数量（用来一次捡完）
    O_CLAN,  // 血盟 id（0 表示没有）：用来画徽章
    O_LEGAL,  // 阵营（名字颜色）
    O_SONIDO,  // 最后画出的动画帧（下标 + 1；0 = 没有）：它的声音只响一次
    O_NOMBRE, O_TITULO,
    O_NIVEL,  // 来自 S_CharPack（怪物才有；角色为 0）：名字颜色
    O_MASCOTA,  // 1 表示它是玩家的宠物或召唤物（会带主人名字）
    O_ROSA,  // 粉名（S_PinkName：攻击过别的玩家）持续到这个时刻（毫秒）
    O_ZANCADA,  // 步子奇偶：list.spz 属性 111（跨步）的精灵在走路动作 0 与 4 之间交替
    O_DANO_RAPIDO,  // 1：这次受伤来自攻击包里的那一击，只按一半长度播（exe [+0x11d]）
    O_BRAVE,  // 勇猛状态（exe [+0x25]）：S_CharPack 的 state >> 4 & 7，或 S_SkillBrave 的类型
    O_TERCERA,  // 第三个加速器（exe [+0x127]）：S_CharPack 的速度 8 或 S_Liquor 8
    O_RAFAGA,  // 还剩几次快攻（exe [+0x120]）：三连箭 4、屠魔 3；每次攻击 -1
    O_COLA,  // 等当前动作结束后再做的动作、攻击与步伐（exe 的忙碌队列）
    O_RITMO,  // 当前一次性动作的节奏系数，开始时固定（num << 16 | den；0 = 未固定）：见 fijar_ritmo
};
using TablaObjetos = TablaSoa<u16, u16, double, double, u64, u16, u8, u16, u8, u8, u64, u8, u8, u8, u8, u32, u32, i16, u32,
                              TextoRef, TextoRef, u8, u8, u64, u8, u8, u8, u8, u8, ColaObjeto, u32>;

// 自己角色上有时长的效果（计划里的 "Buffs" 模块）：haste、brave、护盾…。`EA_*` 类别与类型来自报告它的包（见 `eventos.h` 的 `ICONO_EFECTO` 与 `VELOCIDAD`）。`E
// A_FUERZA` / `EA_DESTREZA`：`S_Strup` / `S_Dexup`（类型 5 Enchant Mighty/Dexterity、2 Dress、其他为药水）。`EA_HECHIZO`：客户端自己登记
// （类型 = 法术 id），用于武器或盔甲上的 buff——那些服务器不发图标。`EA_TERCERA`：第三加速器（`S_Liquor` 8）；`EA_EVA`：Bless of Eva（水下呼吸）。
enum ClaseEfecto : u8 { EA_HASTE, EA_BRAVE, EA_ESCUDO, EA_AURA, EA_ICONO, EA_FUERZA, EA_DESTREZA, EA_HECHIZO, EA_TERCERA, EA_EVA };
struct EfectoActivo {
    u8 clase, tipo;
    u64 fin;  // 毫秒
};
constexpr u32 MAX_EFECTOS_ACTIVOS = 24;
// 等待轮到的效果结束聊天消息（buff 表 +0x10）：在 `due` 毫秒后打印，除非服务器发了同样的文本。
struct FinEfectoPendiente {
    u16 msg;
    u64 due;
};
constexpr u32 MAX_FIN_PENDIENTES = 6;

// 自己角色的状态（计划里的 "Player" 模块）。由 `S_OwnCharStatus` 与各局部包更新（HP、MP、EXP、阵营、SP/MR、防御、属性、重量、食物）。
struct EstadoJugador {
    ObjId id = 0;
    i32 rango_clan = 0xb;  // 自己角色包里的血盟等级（4 = 王子，0xb = 无）
    i32 nivel = 0, exp = 0, fue = 0, int_ = 0, sab = 0, des = 0, con = 0, car = 0;
    i32 hp = 0, hp_max = 0, mp = 0, mp_max = 0, ca = 0, legal = 0;
    i32 comida = 0;  // 0–225（225 = 吃饱）
    i32 peso = 0;  // 0–240（240 = 满负重）
    i32 sp = 0, mr = 0;  // 装备与魔法带来的加成（S_SpMr）
    bool muerto = false;  // 已经收到死亡动作；按 C_Restart 复活（见 reiniciar_jugador）
    i32 fuego = 0, agua = 0, viento = 0, tierra = 0;
    u8 hechizos[FILAS_HECHIZOS] = {};  // S_AddSkill：行 = 等级，第 c 位 = 法术 行*8+c+1
    u8 haste = 0;  // 0 正常，1 快，2 慢（S_SkillHaste）
    u8 brave = 0;  // 0 无，1 药水，3 松饼，4 疾走，6 嗜血（S_SkillBrave）
    bool tercera = false;  // 第三个加速器（S_Liquor 8）：所有动作 ×0.87，同松饼
    bool borracho = false;  // S_Liquor 1：画面摇晃
    bool luz_hechizo = false;  // 自身光照法术（LIGHT）：半径 14，环境光再高 5 级
    u8 habilidad[6] = {};  // S_Ability 按编号存放的值（第 3 项 = 看见隐身所需条件，1..3）
    int clase = -1;  // 角色职业字节（0 王子 .. 6 幻术师），-1 未知；由应用层写入
    u8 anillos = 0;  // S_Ability：第 1 位传送控制，第 5 位召唤控制
    u8 inmovil = 0;  // S_Paralysis：谁造成的（PARALISIS_*），0 = 能动也能打
    u8 ceguera = 0;  // S_CurseBlind：0 看得见，1 失明，2 有浮游眼时失明
    EfectoActivo efectos[MAX_EFECTOS_ACTIVOS];
    u32 n_efectos = 0;
    FinEfectoPendiente fin_pendientes[MAX_FIN_PENDIENTES] = {};
    u32 n_fin_pendientes = 0;

    // 玩家是否已经学会这个法术。
    bool sabe(u32 hechizo) const {
        return hechizo >= 1 && hechizo <= FILAS_HECHIZOS * 8u && ((hechizos[(hechizo - 1) / 8] >> ((hechizo - 1) % 8)) & 1);
    }
};

// `S_Paralysis`：各状态开始的子类型（下一个数字结束它）。7（传送后等待结束）在这里什么都不改。
enum Paralisis : u8 {
    PARALISIS = 2, PARALISIS_2 = 4, SUENO = 10, CONGELADO = 12, ATURDIDO = 22, ATADO = 24,
};
// `S_CharPack`（与 `S_Poison`）的标记：中毒（绿）、隐身、冰冻（灰）。`S_CharPack` / `S_OwnCharPack` 的标记。幽灵：旁观模式（看 Ultimate Battle 或在里面输了之
// 后）；用 `C_ExitGhost` 退出。
constexpr u8 FLAG_VENENO = 1, FLAG_INVISIBLE = 2, FLAG_CONGELADO = 8, FLAG_FANTASMA = 128;
// 门的 gfx 类型（属性 102）：其动作是开（28）与关（29）。城堡结构（类型 11）：城门（28、29 与损伤 32–36，摧毁 37）与哨塔（裂缝 32–34，摧毁 35）。攻城王冠（gfx 1482）只有动作 3。
constexpr u8 TIPO_PUERTA = 8, TIPO_ESTRUCTURA = 11, ACC_ABRIR = 28, ACC_CERRAR = 29;
constexpr GfxId GFX_CORONA = 1482;
// 让门或结构停在最后一帧的动作（开着、受损…）。
inline bool accion_fija(u8 tipo, u8 accion) {
    return (tipo == TIPO_PUERTA || tipo == TIPO_ESTRUCTURA) && (accion == ACC_ABRIR || accion == ACC_CERRAR || (accion >= 32 && accion <= 37));
}

// 世界里的法术图形：在对象上（跟着它）、在格子上，或是从 (x0, y0) 飞到 (x1, y1)、历时 `vuelo_ms` 的弹道。画该 gfx 的动作 0 一次（弹道飞行时循环）。固定大小的环：最旧的被覆盖。
struct EfectoVisual {
    GfxId gfx = 0;
    u8 dir = 0;
    ObjId objeto = 0;
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    u64 inicio = 0;
    u32 vuelo_ms = 0;
    u32 sonido = 0;  // 最后画出的帧（同 O_SONIDO）
    u8 flash = 0;  // 存活期间从它的第 N 帧起保持最亮（1 = 第 3 帧，S_UseAttackSkill 类型 2 的精灵
                     // 2 = 第 2 帧，带标记的出现）：见 `luz_flash_ef` 与 RE_ROUND4 第 4 节
};
// 原版里出现时带闪光标记的 gfx（Valakas 的陨石 762、"give fire" 214、鞭炮 / 信号弹 2029-2055、Cube* 效果 6712 / 6718 / 6724）。
constexpr bool gfx_con_flash(GfxId g) { return g == 762 || g == 214 || (g >= 2029 && g <= 2055) || g == 6712 || g == 6718 || g == 6724; }
constexpr u32 MAX_EFECTOS_VISUALES = 128;
// 弹道（法术与箭）的速度。数据里没有：看着原版视频估的（约每 40 ms 一格）。
constexpr u32 MS_VUELO_CELDA = 40;

// 当前等级内的经验百分比（L1J 的 `ExpTable.java` 表）。
float porcentaje_exp(i32 nivel, i32 exp);
// 同原版 HUD 的整数经验比例（0x4b0c80）：(exp − base) * 缩放 / (next − base)，低于 base 时为 0。
i64 exp_escalada(i32 nivel, i32 exp, i64 escala);

// 角色的普通步长（L1J 的 `spr_actions`：每格 640 ms）；精灵表里没有的对象的步长也用它。
constexpr u16 DURACION_PASO_MS = 640;
// 自己角色的步长：L1J 的反加速器（`AcceleratorChecker`，`CheckStrictness=102`）把 `C_MoveChar` 的间隔乘 0,97，并要求不低于精灵里走路动画的时长；连续 10 步低于它
// 就断开（"Overspeed detected"）。原版客户端比理论值慢约 5 %，这里也这样（640 ms 用 672）。
constexpr u16 DURACION_PASO_PROPIO_MS = DURACION_PASO_MS * 105 / 100;
static_assert(DURACION_PASO_PROPIO_MS * 97 / 100 >= DURACION_PASO_MS, "el servidor lo tomaría como acelerador");

// 按武器的攻击射程（格）：`S_CharPack` / `S_CharVisualUpdate` 的视觉状态，也就是 L1J 的武器类型。弓（20）与手甲（62）对服务器眼里"在屏上"的都开火（`L1Attack.calcHit
// ` → `Point.isInScreen`：18 格；还要求视线，客户端不查：有障碍服务器算未中）；长矛（24）够到 2 格（武器的 range）；其余近身。
constexpr u8 ARMA_ARCO = 20, ARMA_GUANTELETE = 62, ARMA_LANZA = 24;
constexpr int ALCANCE_DISTANCIA = 18;
// 按武器算出攻击距离（格）。
constexpr int alcance_ataque(u8 arma) {
    return arma == ARMA_ARCO || arma == ARMA_GUANTELETE ? ALCANCE_DISTANCIA : arma == ARMA_LANZA ? 2 : 1;
}

// 反加速器量的东西，以及按自身 haste、减速与 brave 施加的系数（`AcceleratorChecker.getRightInterval`：× 0,75 haste，÷ 0,75 减速，× 0,75 brave 药水
// ，× 0,87 waffle；带 Holy Walk 之类走路时 × 0,75；带 Bloodlust 攻击时 × 0,65）。
enum class Intervalo : u8 { CAMINAR, ATACAR, HECHIZO };
double factor_intervalo(const EstadoJugador& j, Intervalo t);
// `base` 毫秒（精灵里动画时长）的自身间隔时长：加上面的系数与 5 % 余量。走路时还够接上步（`pantalla_juego.cpp` 的 `MS_ENCADENAR_PASO`）而不低于最小值。
u32 intervalo_propio(const EstadoJugador& j, Intervalo t, u32 base, u32 ms_encadenar = 0);

struct Mundo {
    TablaObjetos objetos;
    Inventario inventario;
    const TablaSprites* sprites = nullptr;  // 用来算步长（每个精灵的走路动画）
    EstadoJugador jugador;
    MapId mapa = 0;
    bool submarino = false;  // S_MapID：地图在水下（蓝色滤镜与波浪）
    i32 hora = 0;
    u32 hora_n = 0;  // 已应用的 S_GameTime 包数（原版每收到一个就重排宝珠过渡）
    u8 nieve = 0, lluvia = 0;  // 各天气强度 0-3（S_Weather）：两者互不影响
    bool en_juego = false;
    EfectoVisual efectos[MAX_EFECTOS_VISUALES];
    u32 siguiente_efecto = 0;

    // 已加载的地图段（键：地图 << 32 | sx << 16 | sy）。索引也标记不存在的与正在线程里加载的（`cargador`，首次使用时创建）。
    std::vector<SegmentoMapa> segmentos;
    MapaHash indice_segmentos;
    std::unique_ptr<CargadorSegmentos> cargador;
    std::vector<CargadorSegmentos::Hecho> segmentos_hechos;  // 由 actualizar_segmentos 复用
    // 关着的门格（`S_Door`；键 x << 16 | y）：地图说能过也过不去。
    MapaHash puertas_cerradas{64};

    // 对象的文本（名字、称号）：会长大并压缩的 arena（`compactar_textos`）。
    std::vector<char> textos;

    void limpiar();
};

TextoRef guardar_texto(Mundo& m, std::string_view t);
// 把 TextoRef 还原成文本视图。
inline std::string_view texto(const Mundo& m, TextoRef r) { return {m.textos.data() + r.ofs, r.len}; }

// 死对象的状态：服务器在 `S_CharPack` 里发的（`ActionCodes.ACTION_Die`）与其 `S_DoActionGFX` 死亡动作之后留下的。画死亡的最后帧（尸体）直到服务器移除它。
constexpr u8 ESTADO_MUERTO = ACC_MORIR;

void aplicar_eventos(Mundo& m, std::span<const Evento> eventos, u64 ahora_ms);
void agregar_efecto(Mundo& m, const EfectoVisual& e);
// 怪物名字按等级相对玩家的颜色，同原版：低很多（几乎不给经验）白色，相近绿色，稍高黄色，高很多红色。阈值不在数据里：是近似的（`DIF_*`）。
enum class NivelRelativo : u8 { FACIL, PAREJO, DIFICIL, PELIGROSO };
constexpr int DIF_FACIL = -10, DIF_DIFICIL = 5, DIF_PELIGROSO = 10;  // 怪物等级 − 玩家等级
// 按等级差给出相对等级（简单/普通/困难/危险）。
constexpr NivelRelativo nivel_relativo(int monstruo, int jugador) {
    const int d = monstruo - jugador;
    return d <= DIF_FACIL ? NivelRelativo::FACIL
           : d >= DIF_PELIGROSO ? NivelRelativo::PELIGROSO
           : d >= DIF_DIFICIL   ? NivelRelativo::DIFICIL
                                : NivelRelativo::PAREJO;
}
static_assert(nivel_relativo(5, 30) == NivelRelativo::FACIL && nivel_relativo(28, 30) == NivelRelativo::PAREJO &&
              nivel_relativo(36, 30) == NivelRelativo::DIFICIL && nivel_relativo(45, 30) == NivelRelativo::PELIGROSO);

// 原版客户端怪物名字的等级段（S3EP1U 0x467856..0x4679e2，US 配置）：轮廓色 0xAABBGGRR，没有则 0。d = 怪物等级 − 玩家等级。
constexpr u32 color_nivel_original(int monstruo, int jugador) {
    const int d = monstruo - jugador;
    return d >= 10 ? 0xFF0000FFu : d >= 3 ? 0xFF008383u : d >= -1 ? 0xFFFF0000u : d >= -4 - (jugador >> 1) ? 0xFF00BD00u : 0u;
}
static_assert(color_nivel_original(40, 30) == 0xFF0000FFu && color_nivel_original(33, 30) == 0xFF008383u &&
              color_nivel_original(29, 30) == 0xFFFF0000u && color_nivel_original(12, 30) == 0xFF00BD00u &&
              color_nivel_original(5, 30) == 0u);

// 设置（秒数为 0 则移除）自己角色的一个生效状态。
void poner_efecto_activo(EstadoJugador& j, u8 clase, u8 tipo, i32 segundos, u64 ahora);

// `S_PacketBox` 的 buff 图标（子类型 21、35、36、56、59、74、75），从 S3EP1U.bin 取回：每个是 `EFECTO_RANURA + 格子` 类型的 `EA_ICONO` 效果，格子 =
//  原版 buff 表 0x6e1020 的行（字段 0 = 经典图标）。`extra` = 子类型的额外字节（见 `eventos.h` 的 `IE_CONTEXTO`），`gfx_propio` = 自身精灵（polymor
// ph 图标），`clase` = 角色的职业字节（0 王子 .. 6 幻术师）。
constexpr u8 EFECTO_RANURA = 100;
// 以 `EA_ICONO` 效果启动（秒 > 0）或清除（≤ 0）原版 buff 表的一个格子。
void poner_ranura(EstadoJugador& j, int ranura, i32 segundos, u64 ahora);
void icono_de_caja(EstadoJugador& j, int subtipo, int segundos, const i32 (&extra)[4], int gfx_propio, int clase, u64 ahora);
// 移除已结束的生效状态。
void vencer_efectos(EstadoJugador& j, u64 ahora);
// 请求重开（`C_Restart`）时服务器重新放置角色并重发它看到的：其余全部与死亡状态都丢弃。
void reiniciar_jugador(Mundo& m);

// 包含该格的段；第一次就加载（即时：给游戏逻辑用，比如某格能否通过）。磁盘上没有则 nullptr。
const SegmentoMapa* segmento(Mundo& m, const Recursos& rec, int x, int y);
// 同上但不等待（给渲染）：不在就向加载线程请求并返回 nullptr。
const SegmentoMapa* segmento_cargado(Mundo& m, const Recursos& rec, int x, int y);
// 每帧一次、画之前：接住线程完成的段，并释放离 (x, y) 超过 `radio` 段的。段的指针到下次调用前有效。
void actualizar_segmentos(Mundo& m, int x, int y, int radio);
bool celda_pasable(Mundo& m, const Recursos& rec, int x, int y);
// 某格的区域类型（普通 / 安全 / 战斗）；段不存在则为 NORMAL。
TipoZona tipo_zona_celda(Mundo& m, const Recursos& rec, int x, int y);
// 该格有客户端地图的传送门吗？（见 `PortalMapa`）
bool es_portal(Mundo& m, const Recursos& rec, int x, int y);

// 等距投影（l1j-client 的 `map_coord.cpp`）：格 → 世界像素。用 `double`：坐标在 32 000 左右（约 150 万像素），`float` 里减相机会丢约 0,2 px，比相机平滑的步长（1
// /缩放 像素）还大。
inline double mundo_px(double x, double y) { return (x + y) * 24.0; }
// 把世界坐标换算成像素 y（等距投影）。
inline double mundo_py(double x, double y) { return (y - x) * 12.0; }

// `.spr` 的走路帧本身就带位移：身体相对**起点**格前进 0、¼、½、¾ 格（在人物与怪物上核过）。因此：精灵画在 `origen_paso()`，动画完成其余（同原版）；`posicion_interpolada()`
//  是连续位置，给平滑相机、名字与顺序；`fraccion_frame()` 是可见走路帧已经走掉的部分。对象在 `ahora` 的插值（连续）格（同样用 `double`）。
void posicion_interpolada(const Mundo& m, Slot s, u64 ahora, double& x, double& y);
bool moviendose(const Mundo& m, Slot s, u64 ahora);
// 画精灵用的格：步内是起点，否则是当前格。
void origen_paso(const Mundo& m, Slot s, u64 ahora, i32& x, i32& y);
// 可见走路帧已走掉的一格比例（帧开头：4 个等长帧时为 0、¼、½、¾）；不动时为 0。表里没有该动作时按 4 个等长帧。
double fraccion_frame(const Mundo& m, Slot s, u64 ahora);
// 身体可见处：步的起点 + 可见帧走掉的部分（按帧跳）。
void posicion_visible(const Mundo& m, Slot s, u64 ahora, double& x, double& y);
// 给动画用：再多"走"四分之一步，因为下一个 `S_MoveCharPacket` 常晚几 ms，否则步与步之间会闪一下静止姿态。
bool caminando(const Mundo& m, Slot s, u64 ahora);
// 一步的时长：精灵（带武器）的走路动画，同服务器（`spr_actions`）；haste 时 × 3/4，减速 × 4/3。
u16 duracion_paso(const Mundo& m, GfxId gfx, u8 arma, u8 velocidad);
// 对象的步长：`duracion_paso` 加 brave、第三加速器与队列（0x4cda90）。
u16 duracion_paso_objeto(const Mundo& m, Slot s);
// 非走路动作的帧长系数（exe 0x4cda90）：各帧的时长是表里长度的 num / den。`accion` 是已加武器姿态的动作。绘制用 `ritmo_de`（用开始时定下的系数）。
struct Ritmo {
    u32 num = 1, den = 1;
};
Ritmo ritmo_accion(const Mundo& m, Slot s, u8 accion);
// 给刚开始的单次动作定系数（`O_ACCION` / `O_TACCION`）：原版在到每一帧时才重算帧长，所以系数变化不影响已播的部分；用缩放后的总时长，开始时定下可避免动画跳。在设了 `O_ACCION`、`O_TACCIO
// N` 与 `O_DANO_RAPIDO` 之后调用。
void fijar_ritmo(Mundo& m, Slot s);
// 绘制 `accion` 用的系数：是进行中的单次动作就用定下的，否则用当前的（循环）。
Ritmo ritmo_de(const Mundo& m, Slot s, u8 accion);
// SetAction(1) 消耗 Triple Arrow / Foe Slayer 的一次快速攻击（0x4c96e3）。
void gastar_rafaga(TablaObjetos& o, Slot s, i32 accion);
// 带武器姿态的动作，同绘制时（只有攻击与受伤叠加，SetAction 0x4c96c0）。
u8 accion_con_arma(const Mundo& m, Slot s, u8 base);
// 对象正在做动作或走步、或有排队时为真（exe `IsBusy` 0x4cb8a0）。
bool ocupado(const Mundo& m, Slot s, u64 ahora);
// 启动已不再忙的对象排队的东西。每帧一次，在 `aplicar_eventos` 之后。
void avanzar_colas(Mundo& m, u64 ahora);

}  // lin 命名空间结束
