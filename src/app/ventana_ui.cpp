// 游戏窗口：窗口模式下没有系统边框，有自己的条（标题、最小化与关闭）；全屏没有条。条在最上面，同对话框。
#include "app/app.h"
#include "render/graficos.h"
#include "ui/ui.h"

namespace lin {

namespace {

// 条在窗口之上，同对话框。
constexpr u32 NIVEL_BARRA = NIVEL_SOBRE_VENTANAS;

}  // 匿名命名空间结束

// 窗口标题栏高度。
int alto_barra(const App& a) {
    // 游戏在加载或显示截图时没有条，全屏也没有（看窗口怎么说）。
    if (!a.g || a.render.activo || !a.ventana) return 0;
    return SDL_GetWindowFlags(a.ventana) & SDL_WINDOW_FULLSCREEN ? 0 : ui::BARRA_VENTANA_ALTO;
}

// 绘制窗口标题栏。
void dibujar_barra_ventana(App& a) {
    // 总是：跟着进行中的拖动，并执行按钮要的。
    const ui::AccionBarra acc = ui::barra_frame(a.ventana, a.ventana_sin_borde);
    if (acc == ui::AccionBarra::MINIMIZAR) SDL_MinimizeWindow(a.ventana);
    if (acc == ui::AccionBarra::CERRAR) a.salir = true;
    if (alto_barra(a) == 0) return;
    // 内容坐标：条落在网格上面那条带里。
    a.gpu.nivel_ventana(NIVEL_BARRA);
    ui::barra_ventana(*a.g, a.entrada, "Lineage", -a.gpu.origen_x(), -a.gpu.origen_y(), a.gpu.grid_ancho());
    a.gpu.nivel_ventana(0);
}

// 全屏/窗口模式切换。
void alternar_pantalla_completa(App& a) {
    a.cfg.pantalla_completa = !a.cfg.pantalla_completa;
    if (a.ventana) SDL_SetWindowFullscreen(a.ventana, a.cfg.pantalla_completa);
}

}  // lin 命名空间结束
