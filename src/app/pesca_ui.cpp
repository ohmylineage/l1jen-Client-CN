// 钓鱼，同原版客户端（S3EP1U）： - `S_Fishing`（动作 71 带浮标格的 `S_DoActionGFX`，处理 0x487140）给自己角色把浮标（gfx 6299）放在那格，放 4535.wav 并显示钓鱼光
// 标 16（0x48721b）； - `S_PacketBox` 55 把浮标变成咬钩（gfx 6385，0x4918fb）； - 在外面时点一下世界发带咬钩标志的 `C_FishClick`，没咬钩就放 4536.wav，并结
// 束（0x469220）； - 自己角色的 `S_CharVisualUpdate`（0x487000）与服务器消息 1136 / 1138（0x484bf0）也结束它。
#include "app/app.h"

namespace lin {

namespace {
constexpr int ACC_PESCA = 71;
constexpr u32 SONIDO_LANZAR = 4535, SONIDO_FALLO = 4536;
}  // 匿名命名空间结束

// 处理钓鱼相关事件。
void eventos_pesca(App& a, const Evento& e) {
    App::Pesca& p = a.pesca;
    switch (e.tipo) {
    case Ev::ACCION_OBJETO:
        if (e.v[0] == ACC_PESCA && e.id == a.mundo.jugador.id && !p.activa) {
            p = {true, false, e.v[1], e.v[2], a.entrada.ahora_ms};
            a.audio.efecto(SONIDO_LANZAR, 1.0f, a.entrada.ahora_ms);
        }
        break;
    case Ev::PESCA_PICADA:
        if (p.activa) p.picada = true;
        break;
    case Ev::CAMBIO_VISUAL:
        if (e.id == a.mundo.jugador.id) p.activa = false;
        break;
    case Ev::MENSAJE_SERVIDOR:
        if (e.v[MS_ID] == 1136 || e.v[MS_ID] == 1138) p.activa = false;
        break;
    default:
        break;
    }
}

// 钓到鱼时的一次点击。
bool clic_pesca(App& a) {
    App::Pesca& p = a.pesca;
    if (!p.activa) return false;
    if (!p.picada) a.audio.efecto(SONIDO_FALLO, 1.0f, a.entrada.ahora_ms);
    enviar(a, cmd::click_pesca(a.op, p.picada));
    p.activa = false;
    return true;
}

}  // lin 命名空间结束
