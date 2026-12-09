// 当前线程的分配计数（`asignaciones.cpp` 里插桩的 `operator new`）。用来验“稳态零分配”（`PLAN_CLIENTE.md` 原则 5）：主循环每帧量它做几个。只在 `asignaciones.
// cpp` 链进来时算（可执行文件与测试）；否则留在 0。
#pragma once
#include "core/tipos.h"

namespace lin {

u64 asignaciones_hilo();

}  // lin 命名空间结束
