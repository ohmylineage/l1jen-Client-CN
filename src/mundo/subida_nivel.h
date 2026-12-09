#pragma once
#include "core/tipos.h"

namespace lin {

// 服务器报的等级升了时原版客户端播一个本地效果（L1J 不发那个包）。精灵 2127 是 "level up" 的光源（声音 517 随它的帧来）。
constexpr i32 GFX_SUBIDA_NIVEL = 2127;

// `ahora` 是值得显示的升级时为 true。`previo` == 0 表示还不知道等级（登录、第一个状态包、干净的世界），那从不计数。
constexpr bool subida_de_nivel(i32 previo, i32 ahora) { return previo > 0 && ahora > previo; }

}  // lin 命名空间结束
