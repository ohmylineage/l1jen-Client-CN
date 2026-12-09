// 按住鼠标攻击（同原版）：按在怪物上就攻击不停，在底条上松开就把攻击挂住（`a.ataque_sostenido`）。
#pragma once
#include "core/tipos.h"

namespace lin {

// (x, y)（窗口坐标）在一个 宽 × 高 的窗口之外吗？
inline bool punto_fuera_de_ventana(float x, float y, int ancho, int alto) {
    return x < 0 || y < 0 || x >= static_cast<float>(ancho) || y >= static_cast<float>(alto);
}

// 松开左键时：攻击挂住吗？是，如果在可攻击的目标上（不是说话的 NPC、不是物品）按住，并在底条上松开。
inline bool sostener_ataque_al_soltar(bool objetivo_fijo, bool atacable, bool released_on_panel) {
    return objetivo_fijo && atacable && released_on_panel;
}

// 超重：原版客户端不查重量（重量字节在 0x8f07f3，只有 HUD 指示器读，0x4b2660/0x4b3d20/0x4b424b），所以照样发 `C_Attack` / 法术包。服务器在 weight240 >= 197时
// 拒绝（消息 110 / 316）且不回显，客户端只在回显时动。所以本地预测要用同一个阈值跳过。
inline constexpr int PESO_SOBRECARGA = 197;  // 在 0..240 的刻度上
// 负重是否超过过载阈值（197/240）。
inline bool sobrecargado(int peso240) { return peso240 >= PESO_SOBRECARGA; }

}  // lin 命名空间结束
