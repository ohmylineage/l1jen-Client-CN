// 立即模式界面：每帧调控件函数，它们往渲染器的列表里画并返回交互。每个画面的状态是一个扁平 struct（焦点、文本）；没有控件树。
#pragma once
#include <SDL3/SDL.h>
#include <span>
#include <string>
#include "render/graficos.h"

namespace lin {

// 本帧输入，已在逻辑坐标里（见 `Gpu::ajustar_vista`）。
struct EntradaFrame {
    int mx = -1, my = -1;
    bool clic = false;  // 本帧左键松开
    bool pulsado = false;  // 本帧左键按下
    bool presionado = false;  // 左键保持按下
    bool ctrl = false;  // 按住 Ctrl（或 Cmd）
    bool shift = false;  // 按住 Shift
    bool clic_derecho = false;
    bool doble_izquierdo = false;  // 本帧左键双击（WM_LBUTTONDBLCLK）
    bool doble_derecho = false;  // 本帧右键双击（WM_RBUTTONDBLCLK）
    bool derecho_presionado = false;
    bool clic_medio = false;  // 本帧中键（滚轮按下）松开
    bool medio_presionado = false;  // 中键保持按下
    bool enter = false, tab = false, escape = false, retroceso = false;
    bool suprimir = false;  // 本帧按了 Delete
    bool arriba = false, abajo = false, izquierda = false, derecha = false;  // 方向键保持按下
    bool pagina_arriba = false, pagina_abajo = false;  // 本帧 PageUp / PageDown
    bool alt_c = false;  // 本帧 Alt+C（状态窗口）
    bool alt_i = false;  // 本帧 Alt+I（背包）
    bool alt_s = false;  // 本帧 Alt+S（法术）
    bool tecla_m = false;  // 本帧没按修饰键的 M（开/关地图）
    char atajo_ctrl = 0;  // 本帧 Ctrl+字母（原版快捷键 I S A Q H C V），否则为 0
    int tecla_f = 0;  // 本帧按了 F5..F12（5..12；0 = 没有）：法术快捷键
    int alt_numero = 0;  // 本帧 Alt+1..9、Alt+0（1..10；0 = 没有）：快捷栏
    bool tecla_a = false;  // 本帧没按修饰键的 A（按住攻击，前提是没在聊天里打字）
    int numero = 0;  // 本帧没按修饰键的 1..9、0（1..10）：快捷栏，前提是没在聊天里打字
    u16 numeros_mantenidos = 0;  // 第 n-1 位：数字 n（1..10，0 算 10）此刻按着，带不带修饰键都算
    int rueda = 0;  // 本帧滚轮（向上为正）
    int zoom = 0;  // 本帧 Ctrl/Cmd 加 +（+1）或 -（-1）；2 = Ctrl/Cmd 0（自动）
    char texto[64] = {};  // 本帧输入的文本（UTF-8；只接受 ASCII）
    int ntexto = 0;
    u64 ahora_ms = 0;
    bool solto_fuera = false;  // 本帧左键在窗口外松开
    bool salio_con_boton = false;  // 指针带着左键离开窗口（直到松开）
};

namespace ui {

bool sobre(const EntradaFrame& e, int x, int y, int w, int h);
// (x, y) 处的界面图（`N.img`）。
void imagen(Graficos& g, u32 n, int x, int y, Capa capa = CAPA_UI);
// 带图 N（普通）与 N+1（高亮）的按钮。点击时返回 true。
bool boton(Graficos& g, const EntradaFrame& e, u32 n, int x, int y);
// 带上/下三角的文本按钮（滚动条）。
bool boton_flecha(Graficos& g, const EntradaFrame& e, bool arriba, int x, int y, int w, int h);
// 单行文本框。有焦点时按 Enter 返回 true。
bool caja_texto(Graficos& g, const EntradaFrame& e, std::string& valor, int x, int y, int ancho, bool foco,
                bool es_clave, size_t maximo);
// 简单文本按钮（给原版没有对应图的控件）。
bool boton_texto(Graficos& g, const EntradaFrame& e, std::string_view t, int x, int y, int w, int h);

// 垂直滚动条：上下箭头、可拖的钮，点轨进一页；有 `sobre_lista` 时也收滚轮。`pos` 从 0 到 总数 − 可见。要在画行**之前**调用：从条上开始的点击到松开前都归它（从 `e` 里去掉 `pulsado`与
//  `clic`），这样在行上松开钮不会激活那行。
struct BarraScroll {
    bool presionada = false;  // 按钮是按在标题栏上并保持按下
    bool arrastrando = false;  // ……是按在滑块上
    bool movido = false;  // 指针已经移动过：按住不动不改位置
    int agarre = 0;  // 开始时指针到滑块上沿的距离
    int my0 = 0;  // 开始时指针的 y
};
void barra_scroll(Graficos& g, EntradaFrame& e, BarraScroll& st, int x, int y, int ancho, int alto, u32 total,
                  u32 visibles, u32& pos, u64 clave, bool sobre_lista);

// 简单界面（登录、选角与建角）：带边框的深框，以及带底的文本框（同 `caja_texto`；Enter 为 true）。游戏简单界面的颜色。
constexpr u32 COLOR_FONDO_SIMPLE = 0xFF080A0Cu, COLOR_TITULO = 0xFF8CBED6u, COLOR_TEXTO = 0xFFFEFFFFu;
void recuadro(Graficos& g, int x, int y, int w, int h, u8 opacidad = 235);
bool campo(Graficos& g, const EntradaFrame& e, std::string& valor, int x, int y, int ancho, bool foco, bool es_clave,
           size_t maximo);
// 下拉框（外观同 `campo`）：选中的与 "v"；打开时列表在下面、在所有之上。一点打开或关闭；点一项选中它并返回 true。打开期间点击与 Escape 归它：从 `e` 里去掉 `clic` 与 `escape`（给后面
// 画的控件）。
bool desplegable(Graficos& g, EntradaFrame& e, std::span<const std::string> opciones, size_t& elegido, bool& abierto, int x,
                 int y, int ancho);
// 在 [x, x + w) 里水平居中的文本。
void texto_centrado(Graficos& g, std::string_view t, int x, int y, int w, u32 color = COLOR_TEXTO);

// 游戏窗口（状态、背包）：原版边框 4131.img，或简单界面带标题与 "[x]" 的文本框。`opacidad`：背景的（后面看得见游戏）；边框与文本稍不透明些。点了关闭返回 true。
constexpr int VENTANA_ANCHO = 247, VENTANA_ALTO = 304, VENTANA_Y = 36;
constexpr int ALTO_TITULO = 22;  // 标题栏高度：从这里拖窗口
bool ventana(Graficos& g, const EntradaFrame& e, bool simple, int x, int y, std::string_view titulo, u8 opacidad = 235);

// 无边框窗口（游戏与设置的）自家条：标题与两个按钮，关闭与最小化。macOS 上在左边，同系统的。跨平台：Linux 与 Windows 上在右边；那两个平台没测过。
constexpr int BARRA_VENTANA_ALTO = 26;  // 逻辑像素
struct BotonesBarra {
    int cerrar, minimizar, lado;  // 各自的 x 坐标，单位是逻辑像素
};
BotonesBarra botones_barra(int ancho);
// 无边框窗口：条（标题、最小化、关闭）与（`redimensionable` 时）边框。它的鼠标事件由 `barra_evento` 处理，不用 `SDL_SetWindowHitTest`：macOS 上用了那个测试，松开时鼠
// 标会在条上丢。拖动跟鼠标的全局位置。
constexpr int BORDE_IZQ = 1, BORDE_DER = 2, BORDE_ARR = 4, BORDE_ABA = 8;
enum class AccionBarra { NINGUNA, MINIMIZAR, CERRAR };
struct Barra {
    bool redimensionable = false;
    bool pulsada = false;  // 按下起在标题栏或边框上：后续都归它处理
    bool arrastrando = false;  // 移动（bordes == 0）还是按 `bordes` 缩放
    int bordes = 0;  // BORDE_IZQ | BORDE_DER | BORDE_ARR | BORDE_ABA
    int boton = 0;  // 按下处的标题栏按钮：1 最小化，2 关闭，0 没有
    AccionBarra accion = AccionBarra::NINGUNA;  // 在按钮上松开时给出，由 `barra_frame` 取走
    float raton_x = 0, raton_y = 0;  // 开始时的鼠标全局坐标
    int vx = 0, vy = 0, vw = 0, vh = 0;  // 开始时的窗口位置与尺寸
};
// 一个鼠标事件：属于条或某个边框时为 true（窗口其余部分看不到）。`activa`：条可见（窗口在窗口模式）。
bool barra_evento(Gpu& gpu, SDL_Window* ventana, Barra& b, const SDL_Event& ev, bool activa);
// 每帧：跟着拖动（按钮已不在就放开）并返回请求的动作。
AccionBarra barra_frame(SDL_Window* ventana, Barra& b);
// 让窗口管理器像普通窗口那样移动/缩放无边框窗口（标题条与边框）；macOS 上只设最小尺寸。
void activar_hit_test(SDL_Window* ventana, Gpu& gpu, Barra& b);

// 窗口图标（macOS 还有 Dock）：可执行文件旁或当前目录的 `datos/iconos/<文件>`（`tools/generar_iconos.py`）。没有文件就用系统的。
void poner_icono(SDL_Window* ventana, const char* archivo);
// 在最上面画条，用调用方的坐标（`x0`、`y0`：它的角）。
void barra_ventana(Graficos& g, const EntradaFrame& e, std::string_view titulo, int x0, int y0, int ancho);

}  // ui 命名空间结束
}  // lin 命名空间结束
