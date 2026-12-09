// 自动 buff（`PLAN_JUGABILIDAD.md` 第 4 点）：重放哪个 buff、什么时候。不碰 app 状态，给测试用；界面与施放在 `app/autobuffs_ui.cpp`。
#pragma once
#include <algorithm>
#include "mundo/inventario.h"
#include "mundo/mundo.h"
#include "recursos/hechizos.h"

namespace lin {

constexpr int CASILLEROS_AUTO = 6;
constexpr u64 MARGEN_AUTO_MS = 2000;  // 效果剩余时间少于这个就补
constexpr u64 ESPERA_FALLO_MS = 10000;  // 「蓝不够」或「法术失败」之后的等待
constexpr u64 ESPERA_RESPUESTA_MS = 3000;  // 放出去后，等看到效果的最长时间

// 也自己维持的药水。在格里有自己的 id（`POCION_AUTO` + 它在 `POCIONES_AUTO` 里的位置，存进 `settings.ini`：新的加在最后），在法术范围之外。识别同治疗药（`autopocion.
// h`）：按名字开头的 $N，没有就按图标。数据取自 L1J 的 `etcitem` 与 `C_ItemUSe`（普通那个的时长；受祝福的久一点）。效果：蓝药（法力）发 `S_SkillIconGFX` 34，智慧药发 `S_S
// killIconWisdomPotion`（0x39）；haste 药发 `S_SkillHaste` 1（同法术）；brave 药（骑士）发 `S_SkillBrave` 1，waffle（精灵）发 `S_SkillBrav
// e` 3。
constexpr u32 POCION_AUTO = 1000;
constexpr u8 ICONO_POCION_AZUL = 34, ICONO_SABIDURIA = 0x39;  // EA_ICONO 的类型值
struct PocionAuto {
    u32 n;  // 名字里的 $N
    u16 gfx;  // 背包图标
    u8 clase, tipo;  // 对应哪个 EfectoActivo
    u32 duracion_s;
    std::string_view nombre;
};
constexpr PocionAuto POCIONES_AUTO[] = {
    {232, 75, EA_ICONO, ICONO_POCION_AZUL, 600, "Blue Potion"},
    {944, 1529, EA_ICONO, ICONO_SABIDURIA, 300, "Wisdom Potion"},
    {234, 77, EA_HASTE, 1, 300, "Haste Potion"},
    {1652, 621, EA_HASTE, 1, 1800, "Greater Haste Potion"},  // 「$1652 $234」
    {943, 79, EA_BRAVE, 1, 300, "Brave Potion"},
    {110, 130, EA_BRAVE, 3, 600, "Elven Wafer"},
};
// 那个格 id 的药水，法术（或空）则为 `nullptr`。
const PocionAuto* pocion_auto(u32 id);
// 背包那个位置物品的格 id；不是这些药水就是 0。
u32 pocion_auto_de_item(const Inventario& inv, Slot s);
// 背包里第一个是那种药水的物品；没了为 0。
ObjId buscar_pocion_auto(const Inventario& inv, u32 id);

// 自动动作的共用轮次（自动 buff 与自动药水）：一次一个，间隔 `ESPACIO_AUTO_MS`，即使几个同时到期。治疗先走（`pantalla_juego`）。
constexpr u64 ESPACIO_AUTO_MS = 200;
struct TurnoAuto {
    u64 siguiente_ms = 0;
    // 这个格子现在能不能再放（过了重试冷却）。
    bool libre(u64 ahora) const { return ahora >= siguiente_ms; }
    // 记下这次使用的时刻，用来算重试和余量。
    void usado(u64 cuando) { siguiente_ms = std::max(siguiente_ms, cuando + ESPACIO_AUTO_MS); }
};

struct CasilleroAuto {
    u32 hechizo = 0;  // 0 = 空；从 POCION_AUTO 开始表示一瓶药
    i32 mp = 0;
    u64 duracion_ms = 0;
    u64 lanzado_ms = 0;  // 上次发 C_UseSkill 的时刻（0 = 从未）
    u64 reintentar_ms = 0;  // 失败之后，不到这个时刻不重试
    bool efecto_visto = false;  // 曾经看见过它的效果：没在列表里就说明已经结束（哪怕早于预期）
};

// 给一个活动效果的法术，来自物品则为 0。
u32 hechizo_de_efecto(const EfectoActivo& ef);
// 法术（或那个 id 的药水）给的效果还剩多少 ms；没活动为 0。
u64 resta_efecto_de_hechizo(const EstadoJugador& j, u32 hechizo, u64 ahora);
// 能自己维持的 buff：不是攻击、有时长、不要求选物品。
bool acepta_autobuff(const Hechizo& h);
// 现在该放的第一个格（从左到右），或 −1。放：效果没活动或剩不到 `MARGEN_AUTO_MS`；如果它的效果从没见过（有不带图标不带图形的 buff），也不在它时长内刚放过。还要 MP 够、可能的一次失败已过、上一个施放有
// 回答，角色没死没被定住。
int elegir_autobuff(const EstadoJugador& j, const CasilleroAuto* c, int n, u64 ahora);

}  // lin 命名空间结束
