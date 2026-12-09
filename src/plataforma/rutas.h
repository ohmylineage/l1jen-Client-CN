// 客户端配置：原版游戏目录、服务器与协议版本。
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "core/tipos.h"

namespace lin {

// 登录菜单里的一个服务器：`settings.ini` 里 "servidor=名称|主机|端口|协议|账号|启动器"（账号是该服务器上最后用的；可选）。`lanzador`（可选，行的其余部分）：连接前跑的命令，给要经过本地代
// 理、代理会打开自己启动器的服务器用。客户端连到主机上那条命令打印的端口（见 `puerto_en_salida`）；"端口" 就只用来给服务器命名（徽章缓存）。退出时，或跑另一个启动器前，再带参数 "stop" 跑一次。它走系
// 统 shell：别人的 `settings.ini` 能执行任何东西。
struct Servidor {
    std::string nombre, host;
    u16 puerto = 2000;
    std::string protocolo = "jp363";
    std::string usuario;
    std::string lanzador;
};

constexpr int PAGINAS_BARRA_MAX = 9;  // 快捷栏的页数
constexpr int MS_MANTENER_MIN = 150, MS_MANTENER_MAX = 1000;

// 原版客户端选项页（option11/12/13，分发 0x40b1de..0x40c660）的标记，每个一位。默认掩码 = 原版数据的开头字节：getall 0x4ff200、dochat 0x4ff202、dotradech
// at 0x4ff203、dowhisper 0x4ff204、showMargetMsg 0x6da619、shortcutscroll 0x6da618、tooltip 0x6e50b8、accepttrade 0x6da6
// 29 都是 1。
enum OpcionOrig : unsigned {
    OPC_GETALL, OPC_BUBBLE, OPC_DOCHAT, OPC_DOTRADECHAT, OPC_DOWHISPER, OPC_MARKETMSG, OPC_RANDOMPARTY, OPC_PARTYREJECT,
    OPC_COMBATMUSIC, OPC_SHORTCUTSCROLL, OPC_TOOLTIP, OPC_ACCEPTTRADE, OPC_TELCON, OPC_INFRACON, OPC_FLOATHPMP
};
constexpr int OPCIONES_ORIG_DEFECTO = (1 << OPC_GETALL) | (1 << OPC_DOCHAT) | (1 << OPC_DOTRADECHAT) | (1 << OPC_DOWHISPER) |
                                      (1 << OPC_MARKETMSG) | (1 << OPC_SHORTCUTSCROLL) | (1 << OPC_TOOLTIP) | (1 << OPC_ACCEPTTRADE) |
                                      (1 << OPC_FLOATHPMP);

struct Config {
    int opciones_orig = OPCIONES_ORIG_DEFECTO;  // 「opciones_orig=」：OpcionOrig 位掩码
    int alpha_orig = 0;  // 「alpha_orig=」：窗口不透明度档位 0..3（0x7030e0；不透明、20/31、13/31、7/31）
    std::string carpeta_hd;  // 「hd=」：界面高清素材包目录（img_<id>.png、tbt_<id>.png）；空 = 关闭
    std::vector<std::string> carpetas_extra;  // 「juego_extra=」（可重复，按顺序）：主目录缺文件时依次去找的备用目录
    std::string carpeta_juego;  // Sprite*.pak、Tile.pak、map/、font/... 所在的目录
    std::vector<Servidor> servidores;  // 至少一个（见 leer_config）
    size_t servidor = 0;  // 选中的那个（「servidor_elegido=名字」）
    int ventana_ancho = 1280, ventana_alto = 960;  // 「ventana=AxB」：单位是点，记上次的尺寸
    std::string vista = "amplia";  // 「amplia」：视图占满整个窗口；「fija」：640x480 等比缩放，两侧留黑边
    int zoom = 0;  // 游戏内缩放（每个逻辑像素占几个真实像素）；0 = 自动
    std::string escalado = "fsr";  // 最终呈现滤镜：entero | xbr | fsr | crt | anime4k（Shift+F5）
    bool camara_a_saltos = false;  // 摄像机按走路帧跳动，与原版一致（F4）
    bool ui_simple = false;  // 游戏内用文本界面（ASCII 风格）；false = 原版面板（F2）
    bool mostrar_fps = false;  // 右上角显示 fps 与每帧毫秒（Shift+F3）
    bool pantalla_completa = false;  // 游戏：全屏（1）或无边框窗口（0，Alt+Enter）
    bool sombra_personajes = true;  // 站在树影里的角色会变暗（Shift+F4）
    // 光与水效果（`PLAN_LUZ_AGUA.md`），默认全开：夜晚与暗地牢（带角色的光）、水下蓝染、波浪，以及精灵与黑暗精灵的视野。
    bool efecto_luz = true, efecto_agua_tinte = true, efecto_agua_ola = true, efecto_infravision = true;
    // 界面语言："es"、"en"、"pt"、"de" 或 "fr"。空 = 系统的（见 `i18n/textos.h`）。
    std::string idioma;
    // 按角色的 F5–F12 法术快捷键："Nome:4,3,0,0,0,0,0,0;Otro:…"（技能 id，0 = 空）。
    std::string atajos;
    // 按角色的 Alt+1..Alt+0 快捷栏："Nome:h4,i40308:268435461,0,…;Otro:…"（h = 法术，i = 物品 gfx:id，0 = 空，选中的后面带 *）；页用 "/" 分隔。
    std::string barra;
    // 按角色的自动 buff："Nome:1|43,42,0,0,0,0"（开着，以及 6 格的法术）。
    std::string autobuffs;
    // 按角色的背包顺序："Nome:268522252,268522254,…"（物品 id；不在的排最后）。由 `Sort` 按钮或把物品移到另一格时保存。
    std::string inventario_orden;
    // 自动 buff 与自动药水整体：关掉，既不画也不做事（连它们的选项也没有）。
    bool usar_autobuffs = true, usar_autopocion = true;
    // 按角色的自动药水："Nome:1,60"（开着与 HP 阈值 %）。见 `autopocion_de`。
    std::string autopocion;
    int paginas_barra = 3;  // 显示的页数（1 到 PAGINAS_BARRA_MAX）；多出来的页仍保留
    // 按住 1–0 在一个要目标且不是攻击的法术上：过了这个时间就打向自己（按住时重复）。从 `MS_MANTENER_MIN` 到 `MS_MANTENER_MAX`。
    int ms_mantener_tecla = 300;
    // 游戏窗口：移动过的位置（"inventario:900,36;estado:…"）与背景不透明度（0–255）。
    std::string ventanas;
    int opacidad_ventanas = 170;
    int volumen_musica = 60, volumen_efectos = 80;  // 0–100
    // 简单界面登录画面的自家 logo：一个 PNG（最多 2048×2048；会缩小放进去）。绝对路径或相对 `settings.ini` 的目录；空 = 文字标题。
    std::string logo;
    // 用 Enter 的聊天：键是动作（1–0 用栏），Enter 打开聊天行（Enter 发送，Esc 取消）。false：一直在输入，栏用 Alt+数字。
    bool chat_con_enter = true;
    bool barra_personaje = false;  // 自己角色头顶的 HP/MP 条
    bool texto_hd = true;  // 缩放滤镜之后按输出分辨率绘制的文字（docs/fork/hd_text.md）
    bool fuente_original = true;  // 用游戏自带 eng.fnt 的 ASCII 文字（同原版）
    bool texto_dano = false;  // 受到的伤害 / 「Miss」浮在角色头上
    bool globos_comic = false;  // 角色说的话用带边框和尾巴的气泡显示（不只是文字）
    // 攻击补偿：攻击时立刻显示打击（自己的挥动与目标的受击），不等服务器回显，这样高延迟下战斗也即时。
    bool compensar_ataque = true;
    std::string lista_sprites;  // 「lista_sprites=」：明文 list.spz，用来追加/替换 sprite_table.txt；空 = 去游戏目录找
};

// 选项里按角色的值（"Nome:valor;Otro:valor"）。
std::string_view valor_de_personaje(std::string_view opcion, std::string_view personaje);
void poner_valor_de_personaje(std::string& opcion, std::string_view personaje, std::string_view valor);
// 从选项里去掉某角色的条目（设置用这个删）。
void quitar_valor_de_personaje(std::string& opcion, std::string_view personaje);
// 某角色的自动药水：没条目就关着、60 %。阈值 10 到 95，每 5 一档。
constexpr int UMBRAL_POCION_DEFECTO = 60, UMBRAL_POCION_MIN = 10, UMBRAL_POCION_MAX = 95;
struct OpcionPocion {
    bool encendida = false;
    int umbral = UMBRAL_POCION_DEFECTO;  // HP 百分比
};
OpcionPocion autopocion_de(const Config& c, std::string_view personaje);
void poner_autopocion(Config& c, std::string_view personaje, OpcionPocion o);
// 用 '/' 分隔的值里第 `n` 部分（从 0 起；栏的分页）；没有就空。
std::string_view parte_de_valor(std::string_view valor, int n);
// 有存数据的角色（快捷键、栏或自动 buff），不重复、按出现的顺序。
std::vector<std::string> personajes_con_datos(const Config& c);

// 用户配置文件（`settings.ini`）的路径。macOS：`~/Library/Application Support/LineageCliente/settings.ini`（经 `SDL_GetPrefPath`）。
// 跨平台：`SDL_GetPrefPath` 在 Windows 已经返回 `%APPDATA%`，Linux 是 `~/.local/share`。
std::string ruta_configuracion();

// 读写 `settings.ini`（用户的，或给定路径的）。
Config cargar_config();
Config cargar_config_de(const std::string& ruta);
bool guardar_config(const Config& c);
bool guardar_config_en(const std::string& ruta, const Config& c);
// `settings.ini` 的文本，不碰文件（给测试）。`leer_config` 迁移之前的格式（host=、puerto=、protocolo=、usuario=：一个 "Servidor"）并且一个都没有时加上本地那个
// 。
Config leer_config(std::string_view texto);
std::string escribir_config(const Config& c);
// 当前选中的服务器（可改）。
inline Servidor& servidor_elegido(Config& c) { return c.servidores[c.servidor]; }
// 当前选中的服务器（只读）。
inline const Servidor& servidor_elegido(const Config& c) { return c.servidores[c.servidor]; }

// 检查目录有没有游戏的基本文件。
bool carpeta_juego_valida(const std::string& carpeta);

}  // lin 命名空间结束
