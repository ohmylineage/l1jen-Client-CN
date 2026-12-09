// 光与夜（`PLAN_LUZ_AGUA.md`，F1）：原版客户端的规则，不碰 GPU。纯函数；绘制（亮度图、红外滤镜）在后面阶段靠它们。
#pragma once
#include "core/tipos.h"

namespace lin {

// 世界某格的亮度，0..31，按环境等级与光遮罩（0..255）。是原版的 LUT 表（0x6e3638），用这个公式近似（最大误差 1）。
int brillo_lut(int nivel, int mascara);

// 某些地图的固定染色（原版乘在整个世界上）。地图没有就 false。
bool tinte_mapa(MapId m, u8& r, u8& g, u8& b);

// 水下波在 x 列、相位（0..99，每 50 ms 前进）的竖直位移，像素（−6 到 6）。着色器做同样的事；这个版本是测试的参照。
int desplazamiento_ola(int x, int fase);

// 醉酒（`S_Liquor` 1）时世界的水平摇，像素（−3 到 3），按行与相位（0..99）。同着色器（`fs_mundo`，`gpu.cpp`）。
int desplazamiento_borracho(int fila, int fase);

// 玩家职业的视野（`S_CharPack` 职业字段：2 精灵、4 黑暗精灵）。
enum class Vision : u8 { NINGUNA, ELFO, ELFO_OSCURO };

// 封闭地图（地牢、房屋）：原版任何时间都留暗。计划附录 A 的列表（0x6ddae8）加上所有 >= 0x4000 的地图（房屋）。
bool mapa_oscuro(MapId m);

// 环境光等级，0..15（15 = 白天无暗）。`minuto` 是一天里游戏时间分钟（0..1439），`dia_anio`（0..365，见 `dia_del_anio`）定日出与日落。`lluvia` 是雨或雪天气。固定等
// 级的地图（见 `luz.cpp`）忽略时间。
int nivel_ambiente(MapId m, int minuto, int dia_anio, bool lluvia);

// 游戏时钟在一天的哪一半、过了多少（原版状态页指示，0x4b2e30）：白天从日出到日落（`nivel_ambiente` 的阈值），夜是剩下的。`elapsed` 与 `length` 是分钟。
struct DayPhase {
    bool night;
    int elapsed, length;
};
DayPhase day_phase(int minute, int day_of_year);

// `S_GameTime` 的游戏时刻在一年里的第几天（0 = 1 月 1 日）。原版当成日期（自 1970 秒，`sub_4bad30`）：季节跟游戏时钟，不跟机器时钟。
int dia_del_anio(i64 segundos);

// 对象遮罩半径从它的光算：玩家从不低于 5（`S_OwnCharPack` 发 0），上限 14，`source.lmp` 里最后一个有数据的遮罩。
int radio_de_luz(bool es_jugador, int luz);

// 地图固定效果（`.s32` 第 8 层）按 gfx 的光半径；0 = 不亮。原版段加载器（0x460580，配 0x6de0ac 与 0x6de0c4 的表）；"dot range" 3442–3446 给 5、7、9、11与
//  13。
int luz_efecto_mapa(GfxId gfx);

// LIGHT 法术：等级加 5，上限 15。
int nivel_con_luz_hechizo(int nivel);

// 红外视野：精灵与黑暗精灵在黑暗里用自己的滤镜代替普通光。水下（潜水中）、失明、白天等级、或选项关掉时不用。`infracon` 是 "/infracon" 开关（0x6f1e4b，默认开）：开着时职业 2 与 4 用自己的滤镜
// ；关着时只有 `S_Ability` 4 = 1（`habilidad4`）给一个（职业 4 保留自己的滤镜，其他用精灵的）。`RE_ROUND4` 第 2 节。
Vision modo_vision(u8 clase, bool opcion_activa, int nivel, bool submarino, bool ceguera, bool infracon = true, u8 habilidad4 = 0);

}  // lin 命名空间结束
