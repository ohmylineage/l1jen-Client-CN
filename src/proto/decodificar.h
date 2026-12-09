// 解码器：包体（已解密）→ `Evento`。按内部 id 索引的函数指针表；不分配（文本拷进帧的内存池）。
#pragma once
#include "proto/eventos.h"

namespace lin {

// 把包的事件加到 `salida`（0 或 1；`S_InvList` 每物品一个再加一个清背包的）。包被截断返回 false。
bool decodificar(Bytes cuerpo, const TablaOpcodes& tabla, Arena& arena, std::vector<Evento>& salida);

}  // lin 命名空间结束
