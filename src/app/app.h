// 应用与各屏的状态。每一屏是一个函数，每帧读输入、发网络命令并绘制（立即模式 UI）。
#pragma once
#include <SDL3/SDL.h>
#include <memory>
#include <array>
#include <string>
#include <vector>
#include "audio/audio.h"
#include "mundo/autobuffs.h"
#include "mundo/autopocion.h"
#include "mundo/chat.h"
#include "mundo/mundo.h"
#include "plataforma/lanzador.h"
#include "plataforma/rutas.h"
#include "proto/comandos.h"
#include "proto/decodificar.h"
#include "proto/hilo_red.h"
#include "recursos/fuente.h"
#include "recursos/hechizos.h"
#include "recursos/html.h"
#include "recursos/sonidos.h"
#include "recursos/tabla_sprites.h"
#include "recursos/textos.h"
#include "recursos/zonas.h"
#include "render/graficos.h"
#include "ui/ui.h"

namespace lin {

struct EstadoAjustes;  // ajustes_ui.cpp

enum class Pantalla { ELEGIR_CARPETA, LOGIN, PERSONAJES, CREAR, CARGANDO, JUEGO };

struct PersonajeLista {
    std::string nombre, clan;
    i32 v[14];  // events.h 里的 PJ_* 索引
};

// 快捷栏格。物品按 id 与 gfx 保存：id 已不在（药水堆用完又买了新的）就用同 gfx 的另一个。
enum class TipoAtajo : u8 { VACIO, HECHIZO, ITEM };
struct Atajo {
    TipoAtajo tipo = TipoAtajo::VACIO;
    u32 id = 0;  // 法术 id 或物品 id
    u16 gfx = 0;  // 物品：背包里的图标 gfx
};
constexpr int CASILLEROS_BARRA = 10;
// 自动 buff（`autobuffs_ui.cpp`）：在快捷栏翻页选择器右侧。
constexpr int CELDA_AUTO = 34, ANCHO_AUTO = CASILLEROS_AUTO * (CELDA_AUTO + 2) - 2, SEPARACION_AUTO = 8;
struct AutoBuffs {
    bool encendido = false;
    CasilleroAuto c[CASILLEROS_AUTO];
    std::string de;  // 已加载自动增益的角色
    int arrastrando = -1;  // 正在拖动的格子
    int pidiendo = -1;  // 已请求、还没施放出来的那个法术格
    u64 pedido_ms = 0;
    int ultimo = -1;  // 最近施放的那个（“失败”算在它头上）
    int x = 0, y = -1000;  // 上一帧的位置（由 dibujar_barra 写入）
    u64 desde_ms = 0;  // 在此之前不施放（进游戏时让仍在生效的图标先到）
    bool apretado_interruptor = false;  // 这次按下是在 “Auto” 上松开的
    TurnoAuto turno;  // 与自动喝药共用
};

// 商店与仓库（`npc_ui.cpp`）：每件物品一行；`id` 是商店里的索引（购买）或物品 id（出售、取出、存入）。宠物：宠物的背包（`S_PetInventory`）；点击使用或装备。修理：损坏的武器（`S_FixWea
// ponList`）；点击修一件（`C_SelectList`）。
enum class TipoTienda : u8 { NINGUNA, COMPRA, VENTA, RETIRO, DEPOSITO, MAGIA, MASCOTA, REPARAR };
struct FilaTienda {
    u32 id = 0;
    u16 gfx = 0;
    u8 bendicion = 0;
    u32 precio = 0, maximo = 0, elegido = 0;
    std::string nombre;  // 还有 "$N" 未解析
    std::string atributos;  // S_ShopSellList 的状态字节（L1ItemInstance.getStatusBytes），用于提示框的属性行
};
// 游戏窗口（`ventanas.cpp`）：拖标题栏移动。
enum class IdVentana : u8 { ESTADO, INVENTARIO, HECHIZOS, NPC, SALIDA, SOCIAL, INTERCAMBIO, VOLUMEN, HPMP, TIENDA_PRIV, LISTA, MASCOTA, DESTINO, CARTEL, COCINA, CANTIDAD };
struct Rect {
    int x, y, w, h;
};
// 玩家商店（`tienda_ui.cpp`）。看得见的卖家带其标题；正在看的店（`S_PrivateShop`）；以及自己的店：要卖的东西。
struct Vendedor {
    ObjId id = 0;
    std::string titulo;
};
struct LineaTiendaVista {
    u8 orden = 0, bendicion = 0;
    u16 gfx = 0;
    u32 cantidad = 0, precio = 0;
    ObjId mi_item = 0;  // “它买的东西”里：要卖给它的自己的物品
    std::string nombre;
};
struct TiendaJugadores {
    std::vector<Vendedor> vendedores;
    ObjId vista = 0;  // 屏幕上打开的商店（0 = 没有）
    u8 tipo = 0;  // 0 它卖的，1 它买的
    std::vector<LineaTiendaVista> lineas;
    bool armando = false, abierta = false;  // 自己的店
    std::string titulo;
    std::vector<cmd::LineaTienda> venta, compra;  // 自己的店：“Selling item” / “Buying item” 两个格（原版窗口）
    std::vector<LineaTiendaVista> grilla[2];  // 在看的店：它的出售（0）与收购（1）列表
    std::string titulo2;  // 标题第二行（原版窗口）
    u8 rejilla = 0;  // 背包下一次点击会加进哪个格
    int foco = 0;  // 用键盘编辑的标题输入框
    // 滚动：正在看的店（`lineas`）与自己的（`venta`）。
    u32 desplaza_vista = 0, desplaza_venta = 0;
    ui::BarraScroll barra_vista, barra_venta;
};

// 村庄布告栏（`tablon_ui.cpp`）：主题页、正在读的与正在写的。
struct TemaTablon {
    u32 id = 0;
    std::string autor, titulo;  // 作者："名字  日期"
};
struct Tablon {
    ObjId id = 0;  // 打开的布告栏（0 = 关闭）
    std::vector<TemaTablon> temas;
    u32 leyendo = 0;  // 打开的主题
    std::string cabecera, texto;  // 正在读的那一篇
    bool escribiendo = false;
    std::string nuevo_titulo, nuevo_texto;
    int foco = 0;
};
// 邮件（`correo_ui.cpp`）：收件箱 0 普通、1 血盟、2 已保存。
struct Carta {
    u32 id = 0, fecha = 0;
    bool leida = false, enviada = false;
    std::string otro, asunto;
};
struct Correo {
    bool abierto = false;
    u8 bandeja = 0;
    std::vector<Carta> cartas;
    u32 leyendo = 0;
    std::string texto;
    bool escribiendo = false, al_clan = false;
    std::string destino, asunto, cuerpo;
    int foco = 0;
    int nuevas = 0;  // 普通信箱里的未读数：信封提示
};
// 房屋（`casas_ui.cpp`）：打开的拍卖布告栏与其房屋，以及某套的地图。
struct CasaSubasta {
    u32 id = 0;
    std::string nombre;
    u16 area = 0;
    u8 mes = 0, dia = 0;
    u32 precio = 0;
};
struct Subastas {
    ObjId tablon = 0;  // 0 = 关闭
    std::vector<CasaSubasta> casas;
    int desplazamiento = 0;  // 行数
    u32 mapa = 0;  // 正在显示地图的房屋（0 = 没有）
};
// 世界地图物品窗口（`map_ui.cpp`）：编号 0 = 关闭。
struct MapaItem {
    int numero = 0;
    ObjId objeto = 0;
    int x = 0, y = 0;  // 窗口位置（打开时游戏画面原点处的坐标）
    bool arrastrando = false;
    int ult_x = 0, ult_y = 0;
    // 用 M 打开的（不是服务器发来的地图物品）：整幅图按等比例缩放，不再裁 311×215 的窗口。
    bool por_tecla = false;
    int escala = 1;
};
// 城堡（`castillos_ui.cpp`）：城主（`S_CastleMaster`）、进行中的攻城与血盟战争。
struct SenorCastillo {
    ObjId id = 0;
    u8 castillo = 0;
};
struct Castillos {
    std::vector<SenorCastillo> senores;
    bool asedio[9] = {};  // 正在攻城的城堡 1–8（S_PacketBox 0/2 直到 1）
    std::vector<std::string> enemigos;  // 与自己开战的血盟（S_War）
};

// 队伍（`S_PacketBox` 104–106；`social_ui.cpp`）：成员及其血量（`S_HpMeter`）与队长。
struct MiembroGrupo {
    ObjId id = 0;
    std::string nombre;
    u8 hp = 0xFF;  // 百分比；0xFF 表示未知
    bool lider = false;
};

// 自己的宠物或召唤（`S_PetCtrlMenu`；`mascotas_ui.cpp`）。
struct Mascota {
    ObjId id = 0;
    std::string nombre;  // 还有 "$N" 未解析
};

// 传送书签（`S_Bookmarks`；`marcadores_ui.cpp`）与选目的地的对话框。
struct Marcador {
    u32 id = 0;
    u16 mapa = 0, x = 0, y = 0;
    std::string nombre;
};
// 没有自己结构的窗口的滚动条（见 `barra_scroll_ventana`）。
struct ScrollVentanas {
    ui::BarraScroll hechizos, inventario, tienda, tienda_elegidas, forma;
    u32 tienda_elegidas_pos = 0;  // 原版商店选中格里第一行可见的
    u32 forma_pos = 0;  // transform 建议列表第一行可见的
    std::string forma_filtro;  // 上次写的内容：一改就把列表跳到最高等级
};

struct ElegirDestino {
    bool abierto = false;
    ObjId item = 0;  // 传送卷轴，或 0 表示用这个法术
    u32 hechizo = 0;  // Teleport 或 Mass Teleport
    // 窗口：位置（x < 0：居中）、拖标题与列表滚动。
    int x = -1, y = 60;
    bool arrastrando = false;
    int dx = 0, dy = 0;
    u32 desplaza = 0;
    ui::BarraScroll barra;
    int sel = -1;  // 原版界面：点中的那一行（一直着色到传送发生）
    bool enviado = false;  // 原版界面：选择已发出；窗口保留到传送为止（0x418d6e）
};

// 重置属性（`reinicio_ui.cpp`）：`S_CharReset` / `C_CharReset`，用 Candle of Reminiscence。
struct ReinicioAtributos {
    enum Fase : u8 { CERRADO, INICIAL, SUBIR, ELIXIR } fase = CERRADO;
    int nivel = 1, maximo = 1, hp = 0, mp = 0, ac = 0, puntos = 0;
    u8 stats[6] = {};  // 力、敏、体、智、精、魅（C_CharReset 的顺序）
    u8 extra[6] = {};  // 初始阶段或仙丹累加出来的值
};

// 数量对话框（`cantidad_ui.cpp`）：服务器的 `S_InputAmount`，或从一堆里给几个。
constexpr u8 CANTIDAD_FILA_NPC = 4;
struct DialogoCantidad {
    bool abierto = false;
    bool dar = false;  // true：把 `item` 给 `objeto`；false：对 `objeto` 发 C_Amount
    bool borrar = false;  // true：删掉背包里的 `item`（垃圾桶）
    std::vector<ObjId> varios;  // 为 true 时：删掉选中的那些物品，整叠（若非空，则代替 `item`）
    u8 tienda = 0;  // 玩家商店（tienda_ui.cpp）：1 买，2 卖给他，3 凑单时算价；
                              // `CANTIDAD_FILA_NPC`：`objeto`（`npc_ui.cpp`）的商店或仓库里 `item` 那行要几个。
    u8 castillo = 0;  // castillos_ui.cpp：CF_TASA + 1 收税，CF_DEPOSITAR + 1 存入，CF_RETIRAR + 1 取出
    bool escribiendo = false;  // 已经输入过数字（下一个是追加而不是替换）
    ObjId objeto = 0, item = 0;
    i32 valor = 1, min = 1, max = 1, precio = 0;
    std::string accion, titulo;
};

// 原版文本输入框（vtable [0x702dd8]+0x64，0x4451d0）：聊天的编辑行接收下一行输入（它的问题进聊天记录）并交给回调，而不是当聊天发出去。Enter 确认，Esc 取消。
struct PromptChat {
    bool activo = false;
    std::string accion;  // 写的文字是干什么用的（social_ui.cpp: confirmar_prompt）
    i32 x = 0, y = 0;  // 拾取：格子
    ObjId id = 0;  // 拾取：物品
    u32 maximo = 0;  // 拾取 / 丢弃 / 给出：整叠数量
    ObjId objetivo = 0;  // 给出：接收的对象
};

struct PosVentana {
    int x = 0, y = 0;
    bool movida = false;  // 否则放在它惯常的位置
    bool colocada = false;  // 打开时它惯常的位置压住了别的窗口：直接放在 (x, y)，不保存
};

// 走到 NPC 跟前说话的距离（格）。
constexpr int DISTANCIA_HABLAR_NPC = 2;

// 社交（`social_ui.cpp`）：待答的 Yes/No 询问与进行中的交换。
struct Pregunta {
    u32 numero = 0;
    u16 tipo = 0;
    std::string texto;
    std::string respuesta;  // 需要输入文字的那些（PREGUNTA_NOMBRE_CASA）
};
constexpr u16 PREGUNTA_NOMBRE_CASA = 512;  // 管家：“房屋叫什么名字？”（C_Attr 带文字）
struct ItemIntercambio {
    u16 gfx = 0;
    u8 bendicion = 0;
    std::string nombre;  // 带 "$N" 和数量
};
struct Intercambio {
    bool abierto = false;
    std::string con;
    std::vector<ItemIntercambio> propio, otro;
    bool ok = false;  // 已经发过 C_TradeOK
    ui::BarraScroll barra[2];  // 自己的格与对方的格在原版界面里的滚动条
    u32 desplaza[2] = {0, 0};  // 各自的第一个可见行
};

// 鼠标光标（`cursores.cpp`）：手、怪物上的剑、选目标时的圆圈。原版界面：`ESTADO_1..ESTADO_16` 是客户端的 16 个光标状态（S3EP1U 表 0x6e0de8，`docs/fork/RE_HU
// D.md`）。
enum class Cursor : u8 {
    MANO, ESPADA, OBJETIVO, LABIOS, MONEDA,
    ESTADO_1, ESTADO_2, ESTADO_3, ESTADO_4, ESTADO_5, ESTADO_6, ESTADO_7, ESTADO_8,
    ESTADO_9, ESTADO_10, ESTADO_11, ESTADO_12, ESTADO_13, ESTADO_14, ESTADO_15, ESTADO_16,
    CANTIDAD
};
// 把光标状态号转成光标。
constexpr Cursor cursor_estado(int n) { return static_cast<Cursor>(static_cast<int>(Cursor::ESTADO_1) + n - 1); }

struct App {
    Config cfg;
    SDL_Window* ventana = nullptr;
    bool salir = false;
    ui::Barra ventana_sin_borde;  // 无边框窗口：拖动、按钮与边框（ventana_ui.cpp）

    Recursos rec;
    FuenteBitmap fuente;
    TablaSprites sprites;
    TablaZonas zonas;  // zone3-e.tbl：当前所在区域的名字
    std::vector<ItemMision> item_quest;  // itemquest.tbl：（gfx，desc-e.tbl 条目），原版界面的 “Quest” 页签
    TablaTexto desc, intro, mensajes;  // 消息 = string-e.tbl（S_ServerMessage）
    TablaHechizos hechizos;
    Gpu gpu;
    std::unique_ptr<Graficos> g;
    // 音频（`sonido.cpp`）：`music.def`/`envsound.def` 的定义（文本放这里）与当前环境音及各组下一个随机声。
    Audio audio;
    DefSonidos sonidos;
    std::vector<u8> texto_music_def, texto_envsound_def;
    const AmbienteZona* ambiente = nullptr;
    u64 proximo_ambiente[8] = {};
    u64 t_zona_sonido = 0;
    // 战斗音乐（0x4c53a0 定时刻，500 ms 的 tick 0x468113 在 15 秒后结束它）。
    u64 t_combate = 0;
    i32 pista_combate = -1;
    u64 t_emblema_subido = 0;  // 上次上传徽章（原版允许每 59876 ms 一次）
    std::string emblemas_ruta;  // 在用的缓存文件（设置目录里的 Emblem.dat）
    u64 t_emblema_sucio = 0;
    std::vector<u8> emblema_vista;  // t_vista_emblema 还在未来时的 checkbmp 预览（RGB555，384 字节）
    u64 t_vista_emblema = 0;

    TablaOpcodes op{};
    HiloRed red;
    Lanzador lanzador;  // 所选服务器的启动器（如果它有；Servidor::lanzador）
    EstadoRed estado_red_previo = EstadoRed::INACTIVA;
    std::vector<u8> paquete;
    std::vector<Evento> eventos;
    Arena arena{4u << 20};
    Mundo mundo;
    Chat chat;

    Pantalla pantalla = Pantalla::LOGIN;
    u64 frames_en_pantalla = 0;
    EntradaFrame entrada;
    u64 frame = 0;
    bool depuracion = false;

    // 登录。
    std::string usuario, clave, aviso, noticias;
    int foco = 0;
    bool confirmar_borrado = false;  // 选角色（简易界面）：再按一次 “Delete” 就删除
    bool esperando = false, mostrando_noticias = false;
    int scroll_texto = 0;  // 顶部可见的欢迎或新闻文本行（滚轮、PgUp/PgDn）
    bool menu_servidores = false;  // 登录界面的服务器下拉框：已展开
    bool mudo = false;  // 音频仍在跑（也计时），只是静音（测试：--mudo 或 "mudo on"）

    // 选角。
    int cantidad_pj = 0, max_pj = 0;
    std::vector<PersonajeLista> pjs;
    int pj_sel = -1, pagina = 0;
    u64 t_anim = 0;

    // 创建角色。
    std::string nombre_nuevo;
    int clase_nueva = 0, sexo_nuevo = 0;
    int extra[6] = {};  // 加到力、敏、体、智、精、魅上的点

    // 游戏。
    bool ayuda_teclas = false;  // F1
    u64 t_intento_portal = 0;  // 朝被挡格子迈的最后一步（pantalla_juego.cpp: intento_portal）
    u32 celda_intento_portal = 0;
    // 战斗：上一帧画了什么（用来知道指针下有什么）、攻击目标与进行中攻击的时长。
    struct ObjetoEnPantalla {
        ObjId id;
        float x0, y0, x1, y1;
        u32 profundidad;
        u8 sprite;  // 0 已绘制，1 等待中（绿块），2 缺失（品红块）
    };
    std::vector<ObjetoEnPantalla> en_pantalla;
    // 每个对象格上一次画的精灵帧。新帧还在加载时（如受击的新动作），屏上保留旧的，而不是让精灵消失。
    struct LastFrame {
        ObjId id = 0;
        RegionAtlas region;
    };
    std::vector<LastFrame> last_frames = std::vector<LastFrame>(4096);
    // 本帧的光源，在脚下。与 `en_pantalla` 分开，后者排除死者。
    struct LuzEnPantalla {
        int radio;
        float x, y;
    };
    std::vector<LuzEnPantalla> luces;
    std::vector<u8> luz_mascara, luz_brillo;  // aplicar_luz：本帧的缓冲，重复使用
    bool orbe_anim = false;  // 游戏时钟宝珠的过渡正在播放（0x8f0809）
    u64 orbe_t0 = 0;  // 它的起始 tick（0x8f080c）
    u32 orbe_hora_n = 0;  // 宝珠最后看到的 mundo.hora_n
    int hint_boton = -1;  // 底部条帮助：指针下的按钮（-1 没有）
    u64 hint_t0 = 0;  // 指针进入的 tick / 上次点击（0x4bbb50）
    i32 hora_forzada = -1;  // 命令 forzar-hora（测试）：一天内的秒数，-1 = 用服务端的
    bool ambiente_agua = false;  // 现在响的环境音是水下（音效 330）
    std::vector<u32> agua_filas;  // 水面每行的颜色（1416.img），首次用到时加载
    // 本玩家格子的屋顶组淡出（原版界面；见 `actualizar_techos`）：每组的层 0..31。
    struct TechoFade {
        u32 segmento;  // 对象组 id 所属段的 base_x << 16 | base_y
        u16 gid;
        u8 tipo, nivel;
        bool activo;
    };
    static constexpr u32 MAX_TECHOS_FADE = 16;
    TechoFade techos_fade[MAX_TECHOS_FADE] = {};
    u32 n_techos_fade = 0;
    u64 techos_proximo_ms = 0;
    bool jugador_tapado = false;  // 地图物件挡住了角色（角色半透明显示）
    ObjId objetivo = 0;
    u64 fin_ataque = 0;
    u64 next_pickup = 0;  // F4 拾取冷却
    u64 t_muerte = 0;  // 什么时候看到的死亡提示（0 = 活着）
    std::string chat_entrada;
    u32 chat_desplazamiento = 0;  // 从最近一行往回数
    int chat_barra_agarre = -1;  // 原版聊天滚动条：拖动时按住滑块内的偏移，-1 = 空闲
    bool ventana_estado = false;
    u8 pestana_estado = 0;  // 0 属性，1 装备（equipo_ui.cpp）
    // 法术（Alt+S、F5–F12）。要目标的法术等点击目标（`hechizo_apuntando`），然后走到射程内（`hechizo_pendiente`）。
    bool ventana_hechizos = false;
    u32 hechizos_desplazamiento = 0;  // 行数
    int teclas_f_x = 0, teclas_f_y = -1;  // 原版面板：F5–F12 的格子（-1 = 不绘制）；原版窗口：等级 1..10（0..9）或职业技能（10）
    u32 hechizo_apuntando = 0;
    u32 hechizo_pendiente = 0;
    ObjId objetivo_hechizo = 0;
    u16 msgs_recientes[8] = {};  // 最近的 S_ServerMessage id（环形）及其时刻：避免重复打印效果结束的文本
    u64 msgs_recientes_ms[8] = {};
    u8 msgs_recientes_n = 0;
    u64 fin_demora_hechizo = 0;  // 上一个法术的 useDelay
    // 到下一个法术的等待（施法动画或其 `useDelay`，取大的）：显示在法术格上。
    u64 hechizo_lanzado_ms = 0, hechizo_listo_ms = 0;
    u32 buff_de_item = 0;  // 刚施在武器或盔甲上的增益：图标随消息 161 到达
    u32 buff_propio = 0;  // 刚加在自己身上的增益：看到角色身上的图形时取它的图标
    u16 gfx_item_usado = 0;  // 最后一个用过的物品图标及时间：力/敏药水的那个
    u64 t_item_usado = 0;
    u16 icono_fuerza = 0, icono_destreza = 0;  // 产生当前生效效果的那瓶药水的
    u64 t_repetir_medio = 0;  // 中键按住：最后一个用过的物品
    bool medio_sin_objetivo = false;  // 这一次按下已经留下一个等点击的法术
    AutoBuffs autobuffs;
    // 自动药水（`autopocion_ui.cpp`）：已载入角色的选项与上一次的延迟。
    struct AutoPocion {
        std::string de;
        OpcionPocion op;
        u64 proxima_ms = 0, bebida_ms = 0;
        bool apretado_boton = false;  // 这次按下是在状态栏按钮上松开的
        int x = 0, y = -1000;  // 上一帧的状态栏按钮（由 dibujar_barra 写入）
    } autopocion;
    // 1–0 键按住在一个非攻击类、要目标的法术上（`barra_ui.cpp`）。
    struct TeclaMantenida {
        int numero = 0;  // 1..10；0 = 没有
        u32 hechizo = 0;
        u64 desde_ms = 0;
        bool sobre_si = false;  // 时间已过：施在自己身上
    } tecla_mantenida;
    bool clic_consumido = false;  // 选目标的那次点击在松开前不会走动
    u16 atajos[8] = {};  // F5..F12：法术 id
    u8 tecla_f_sel = 0;  // 选中的 F 格 0..7（[0x703100]）：最后点到的那个，滚轮（shortcutscroll）移动它，中键触发它
    bool medio_antes = false;  // 上一帧中键按钮的状态
    u64 medio_proximo_ms = 0;  // 按住中键时选中 F 格的下一次重复
    int tecla_f_arrastrada = -1;  // 正在拖动的 F 格
    u16 atajos_pg[3][8] = {};  // 三页 F 键（a.atajos / items_f 是显示的那页，pag_f）
    Atajo items_pg[3][8];
    u8 pag_f = 0;
    Atajo items_f[8];  // F5..F12：物品（格子里是物品时；它在 atajos[] 里的条目是 0）
    std::string atajos_de;  // 已加载快捷键的角色
    // 快捷栏（Alt+1..Alt+0；`barra_ui.cpp`）：拖到格子里的法术或物品。页（可见的 `cfg.paginas_barra`；多的保留）与当前页。
    Atajo barra[PAGINAS_BARRA_MAX][CASILLEROS_BARRA];
    int pagina_barra = 0;
    std::string barra_de;  // 已加载快捷栏的角色
    int barra_x = 0, barra_y = -1000;  // 上一帧的位置（给指针用）
    u32 arrastrando_hechizo = 0;  // 来自法术窗口
    int arrastrando_atajo = -1;  // 来自快捷栏的一个格子
    int casillero_elegido = -1;  // 中键在世界里用的那个：页 * CASILLEROS_BARRA + 格子（-1 没有）
    int arrastre_x0 = 0, arrastre_y0 = 0;
    // Polymorph（`forma_ui.cpp`）：输入怪物的对话框。
    bool ventana_forma = false;
    u8 npc_poly = 0;  // 原版变身页 “monlist” 打开：1 = Shape Change，2 = 卷轴（forma_item）
    ObjId forma_item = 0;  // 用过的卷轴；0 = Shape Change（用 C_NPCAction 回应）
    std::string forma_texto;
    // 变身建议：`datos/formas.txt`（等级与名字，按等级；`herramientas/generar_formas.py`）。
    struct Forma {
        int nivel = 0;  // 0 表示来自 polymorph.tbl，它没有等级
        std::string nombre;
    };
    std::vector<Forma> formas;
    // NPC（`npc_ui.cpp`）：带 HTML 页的对话框，以及同一窗口里的商店或仓库。
    ObjId npc = 0;
    bool npc_local = false;  // 页面是客户端的（option2 等）：没有 NPC、不按距离关闭，动作都在本地
    std::string npc_pagina, npc_datos;
    u32 npc_casa = 0;  // 拍卖布告栏的 “agsel” 页：那套房子（"map" 和 "apply" 会带上它）
    PaginaHtml npc_html;
    int npc_desplazamiento = 0;  // px
    TipoTienda tienda = TipoTienda::NINGUNA;
    ObjId tienda_npc = 0;
    std::vector<FilaTienda> tienda_filas;
    u32 tienda_desplazamiento = 0;
    u8 tienda_tipo = 0;  // 原版列表窗口类型（S3EP1U 0x4d1000）：0 购买，1 出售，2/3 存放，4/5 血盟，8/9 精灵……
    int tienda_marcada = -1;  // 被点击标记的行（图 536）
    u32 tienda_digitos = 0;
    // 钓鱼（`pesca_ui.cpp`）：`S_Fishing` 抛出的自己的浮标。
    struct Pesca {
        bool activa = false, picada = false;
        i32 x = 0, y = 0;
        u64 inicio = 0;
    } pesca;
    int cursor_html = 0;  // 原版界面：上一帧 NPC 页面要的光标（1 文字，3 链接），0 没有
    int cursor_estado_orig = 3;  // 原版界面：最后设定的光标状态（0x477c90 是持久的：没有 setter 的区域保留它）；已标记行里写的数量（面板 +0x98），列表上任何点击都会重置它
    int tienda_flecha = -1;  // 数量箭头按住：行 * 2 +（1 = 增加），-1 没有
    bool hablar_objetivo = false;  // a.objetivo 是要走过去对话的 NPC
    bool objetivo_fijo = false;  // 按下按钮时选中：指针离开后仍保持
    bool ataque_sostenido = false;  // 按 A 键：不必一直按着按钮也会持续攻击目标
    bool modo_pk = false;  // "/pk"：点其他玩家即可攻击，不用 Ctrl（原版："pk" 选项 [0x6f1dac]）
    bool modo_ataque = false;  // 原版界面 Ctrl+X 攻击模式（[0x703105]）；点击时按 modo_pk 处理
    // 窗口：位置、正在拖的与选项窗口。
    PosVentana pos_ventanas[static_cast<int>(IdVentana::CANTIDAD)];
    bool ventanas_cargadas = false;
    // 从后到前（`IdVentana`）；指针下最上面打开的那个，或 -1。
    u8 orden_ventanas[static_cast<int>(IdVentana::CANTIDAD)] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
    bool ventana_abierta_antes[static_cast<int>(IdVentana::CANTIDAD)] = {};
    int ventana_arriba = -1;
    bool ventana_sobre_otra = false;
    bool escribiendo_chat = false;
    DialogoCantidad cantidad;
    ReinicioAtributos reinicio;
    std::vector<Mascota> mascotas;
    std::vector<MiembroGrupo> grupo;
    TiendaJugadores tienda_pj;
    Tablon tablon;
    Correo correo;
    Subastas subastas;
    Castillos castillos;
    MapaItem mapa_item;
    std::vector<std::string> bloqueados;  // C_Exclude：服务端不再给他发消息
    std::vector<Marcador> marcadores;
    ElegirDestino destino;
    // 下一个 Teleport 选定的目的地（施放时用；0, 0 = 随机）。
    bool destino_elegido = false;
    u16 destino_mapa = 0;
    u32 destino_marcador = 0;
    ObjId mascota_eligiendo = 0;  // S_SelectTarget：下一次点击选择这只宠物攻击谁
    ObjId marca_objetivo = 0;  // S_TrueTarget：目标被标记到 fin_marca
    u64 fin_marca = 0;
    std::string marca_texto;  // 开启 chat_con_enter 时：聊天行是打开的（Enter 打开的）；正在绘制的这一行挡住另一条打开的（不透明背景）
    int ventana_arrastrada = -1;
    int arrastre_dx = 0, arrastre_dy = 0;
    // 设置（`ajustes_ui.cpp`）：模态窗口，登录里也能开。表单状态只在开着时存在。
    bool ventana_ajustes = false;
    std::shared_ptr<EstadoAjustes> ajustes;
    ScrollVentanas scroll;
    bool ventana_salida = false;  // 重新开始 / 退出
    // 角色上漂浮的战斗文字（受到伤害 / "Miss"），若 `cfg.texto_dano`。
    struct TextoCombate { char t[12]; u64 t0; u8 r, g, b; };
    TextoCombate textos_combate[6];
    u8 n_textos_combate = 0;
    i32 hp_anterior = 0;  // 检测受到的伤害：应用本帧事件后 HP 的下降
    // 非交互渲染到 PNG（`LIN_RENDER=id,x,y,输出.bmp`）：画地图并退出。见 `app.cpp`。
    struct { bool activo = false; MapId mapa = 0; int x = 0, y = 0; std::string salida; } render;
    PromptChat chat_prompt;
    bool telcon = false;  // /telcon：50 级以上的精灵有不带圆环的书签选择器（0x409690）
    bool invitando = false;  // 邀请入队：下一次在世界里点击选择目标（0x402490，消息 0xb3）
    bool ventana_social = false;
    // 原版队伍 / 血盟 / 好友列表窗口（`lista_ui.cpp`；`S_ShowHTML` 的 "party"、"pledge"、"buddy" 页）。
    struct ListaOrig {
        bool abierta = false;
        u8 tipo = 0;  // 0 队伍，1 血盟，2 好友
        std::string titulo;
        std::vector<std::pair<std::string, bool>> filas;  // 名字、在线状态
        u32 pos = 0;
        ui::BarraScroll barra;
    } lista;
    bool ventana_mascota = true;  // 原版宠物窗口（mascotas_ui.cpp），按它的 X 关闭，直到下次召唤
    size_t mascota_activa = 0;
    u8 hpmp_estilo = 0;  // 浮动血蓝条样式 0..2（[0x8169b0]，float_hpmp_ui.cpp）
    bool ventana_volumen = false;  // 原版音量窗口（volume_ui.cpp）
    // 原版烹饪窗口（`cocina_ui.cpp`；`S_PacketBox` 52 在用烹饪书时打开它）。
    struct Cocina {
        bool abierta = false;
        u8 modo = 0;  // 烹饪书阶段 1..5（每阶段显示 8 个配方，最多 24）
        ObjId pan = 0;  // 最后用过的烹饪书（[0x8f2fb8]）；0 = 没有
        int sel = -1;  // 选中的配方（行 +8）
        u32 desplaza = 0;  // 滚动，以 4 个配方为一组
        ui::BarraScroll barra;
        std::vector<std::string> nombres;  // recipe.tbl，按列表顺序：菜品名所在字段（"$N"）
    } cocina;
    struct Cartel { bool abierto = false; u8 rumbo = 0; u32 desc = 0; } cartel;  // 告示牌页面（cartel_ui.cpp）
    int volumen_tercero = 100;  // 那个窗口的第三个滑条（这个分支没有该音频通道）
    int volumen_arrastre = -1;  // 正在拖的滑条

    std::vector<Pregunta> preguntas;
    Intercambio intercambio;
    std::vector<u32> emblemas_pedidos;  // 已经请求过徽章的血盟（C_Clan）
    // 光标：本帧要的（每帧从手开始）与已设的。
    SDL_Cursor* cursores[static_cast<int>(Cursor::CANTIDAD)] = {};
    Cursor cursor = Cursor::MANO;
    Cursor cursor_aplicado = Cursor::CANTIDAD;
    // 背包（Alt+I）。
    bool ventana_inventario = false;
    u32 inventario_desplazamiento = 0;  // 行数
    u8 inventory_tab = 0;  // 原版界面：0 全部，1 装备，2 任务，3 杂项
    ObjId arrastrando = 0;  // 正在拖动的物品（要丢到地上）
    bool es_gm = false;  // 所选角色在角色列表里被标记为管理员
    u8 gm_apuntando = 0;  // GM Ctrl+Y（1）/ Ctrl+Z（2）：下一次在世界里点击选择目标
    ObjId gm_objetivo = 0;  // Ctrl+Z 选的目标会被转发
    u8 gm_repeticiones = 0;
    u64 gm_proximo_ms = 0;
    u64 flash_luz_frame = 0;  // 闪光效果触发帧的最后一帧编号
    u8 ceguera_avisada = 0;  // 上次打印文本时的 S_CurseBlind 状态
    bool infracon = true;  // "/infracon"（0x6f1e4b）：精灵 / 黑暗精灵用自己的夜视滤镜
    u32 capturas = 0;  // 原版界面 Ctrl+P 截图计数（[0x6f1e54]，每次从 0 开始）
    u8 chat_tam = 0;  // 原版界面 Ctrl+T：聊天窗口大小 0..3（每步 +3 行）
    bool paleta_chat = false;  // 原版界面 Ctrl+O：聊天颜色调色板
    ObjId item_apuntando = 0;  // 等待点击目标的魔杖或指向型物品（inventario_ui.cpp）
    std::vector<ObjId> inventario_seleccion;  // Shift+点击选中的：一起拖动
    ObjId usar_sobre = 0;  // 等待点击目标的卷轴（鉴定、附魔）
    bool usar_sobre_armado = false;  // 设置 usar_sobre 之后又发生了一次按下（双击时的松开不会选中）
    ObjId ultimo_clic_item = 0;  // 用于双击判定
    ObjId inv_press = 0;  // 原版背包：按下了物品，还没开始拖
    int inv_press_x = 0, inv_press_y = 0;
    u64 t_ultimo_clic_item = 0;
    float fps = 0;
    // 每秒测量（F3 overlay 与 `--perf` 时日志里一行）。
    float ms_cpu = 0;  // 本帧 CPU 时间（输入、网络、画面、拼装与列表排序）的平均
    float ms_cpu_max = 0;  // 最慢的那一帧
    float ms_decod = 0;  // 正在解码新图形（在主线程）
    u32 decodificados = 0;
    u64 asign_frame_max = 0, asign_total = 0;  // 主线程的分配（不含驱动）
    double acum_cpu = 0, max_cpu = 0;
    u64 acum_asign = 0, max_asign = 0;
    u64 t_fps = 0, frames_fps = 0;
    bool perf = false;
};

bool iniciar_app(App& a);
void bucle_app(App& a);
void cerrar_app(App& a);
void cambiar_pantalla(App& a, Pantalla p);
void enviar(App& a, Escritor e);

void frame_login(App& a);
void frame_personajes(App& a);
void frame_crear(App& a);
void frame_juego(App& a);
void pick_up_nearby(App& a);  // 原版界面里的 F4
// 非交互模式（`LIN_RENDER`）：画以某格为中心的地图，几帧后存 PNG 并退出。无网络、无登录。复用 `frame_juego` 的地图绘制。
void dibujar_captura(App& a);

const char* nombre_clase(int clase);

// 窗口（`ventanas.cpp`）。
Rect rect_ventana(const App& a, IdVentana v);
// 对话与提示的窗口层：在所有窗口之上（`Gpu::nivel_ventana`）。
constexpr u32 NIVEL_SOBRE_VENTANAS = 31;

// `ui::barra_scroll`，在用着它时即使指针离开窗口也不走路。
void barra_scroll_ventana(App& a, ui::BarraScroll& st, int x, int y, int alto, u32 total, u32 visibles, u32& pos,
                          u64 clave, bool sobre_lista);
bool sobre_ventana(const App& a, IdVentana v);  // 打开、指针在上面，且没有别的窗口压着
bool sobre_alguna_ventana(const App& a);
// 画每个窗口时最先做：拖标题栏移动。
void arrastrar_ventana(App& a, IdVentana v);
bool alguna_ventana_abierta(const App& a);  // 有任一 IdVentana 窗口打开（浮动血蓝条除外）
void close_listed_windows(App& a);  // Esc：四个列表窗口和一个挂起的交易（原版界面）
void guardar_posiciones_ventanas(App& a);  // 自定义拖动之后
// 每帧一次、处理输入之前：要打开的到前面（并找空位），被点击的那个也是。
void actualizar_ventanas(App& a);
bool tapa_a_otra(const App& a, IdVentana v);  // 与另一个已打开且在后面的窗口重叠
u8 opacidad_ventanas(const App& a);
// 用原版客户端边框的窗口（`original_window.cpp`）：尺寸、带关闭按钮的边框（点到返回 true）、画在内容上的装饰与带图片的滚动条。
constexpr int ORIGINAL_WINDOW_W = 190, ORIGINAL_WINDOW_H = 288;  // 背包与状态
constexpr int SHOP_WINDOW_W = 258, SHOP_WINDOW_H = 335;  // 边框图 1100（商店、仓库与其他列表）
constexpr int NPC_WINDOW_W = 258, NPC_WINDOW_H = 335;  // 边框图 1356（NPC 对话）
void original_npc_size(const App& a, int& w, int& h);  // 原版界面里 NPC 窗口的尺寸
constexpr int SPELLBOOK_WINDOW_W = 207, SPELLBOOK_WINDOW_H = 289;  // 边框图 934 的尺寸
bool uses_original_frame(const App& a, IdVentana v);
void draw_original_status(App& a, int x, int y);  // 状态窗口：装备与属性页签
// `close_x` < 0：背包大小窗口的关闭按钮。点到关闭按钮返回 true。原版列表与背包的 hover 框（0x49a440 把下面的像素压暗一半，0x498720 画斜面）。按协议状态的对象名字颜色（0 受祝福、1 普
// 通、2 诅咒、3 未鉴定；表 0x8f0f34）。
u32 original_item_color(u8 state);
void draw_original_hover_box(App& a, int x, int y, int w, int h);
bool draw_original_frame(App& a, int x, int y, u32 background, int bg_x, int bg_y, u32 frame, int close_x = -1, int close_y = -1);
void draw_original_overlay(App& a, int x, int y, u32 image);  // 装饰图按原样放在窗口位置上
// 用两张图（正常、指针在上）做的按钮；点到返回 true。
bool draw_original_button(App& a, int x, int y, u32 image, u32 hover_image);
void dibujar_volumen(App& a);  // volume_ui.cpp
void dibujar_cartel(App& a);  // cartel_ui.cpp：告示牌页面（exe 0x4a6c90）
Rect rect_cartel(const App& a);
void abrir_cartel(App& a, Slot s);  // 读告示牌的名字 `$` 与朝向；名字不是 desc id 时什么都不做
Rect rect_volumen(const App& a);
void dibujar_hpmp_flotante(App& a);  // float_hpmp_ui.cpp
Rect rect_hpmp_flotante(const App& a);
void abrir_lista_orig(App& a, std::string_view pagina, std::string_view datos);  // lista_ui.cpp；没有结果时：只用于那三页
bool es_pagina_lista(std::string_view pagina);
void dibujar_lista_orig(App& a);
void dibujar_destino_orig(App& a);  // marcadores_ui.cpp：传送书签列表（原版界面）
Rect rect_destino_orig(const App& a);
bool destino_orig_abierto(const App& a);
Rect rect_lista_orig(const App& a);
void eventos_cocina(App& a, const Evento& e);  // cocina_ui.cpp
void dibujar_cocina(App& a);
Rect rect_cocina(const App& a);
bool cocina_abierta(const App& a);
void dibujar_mascota_orig(App& a);  // mascotas_ui.cpp
Rect rect_mascota_orig(const App& a);
bool mascota_orig_abierta(const App& a);
bool hpmp_flotante_abierta(const App& a);
void draw_original_ornament(App& a, int x, int y, u32 ornament);
void original_scrollbar(App& a, ui::BarraScroll& st, int x, int y, int height, u32 total, u32 visible, u32& pos,
                        bool over_list, u32 track_image = 0, int track_dy = 0);
// 打开窗口的按钮：原版面板的（右面板角上）或文本的（简单界面；返回左侧结束处）。
void dibujar_botones_panel(App& a, int x, int y);
int dibujar_botones_texto(App& a, int x_der, int y_top);
int ancho_botones_texto();  // 简易界面按钮块的宽度（2 列）
// 设置（`ajustes_ui.cpp`）：有 `a.ventana_ajustes` 时，模态窗口在任何屏之上。`app.cpp` 给它本帧的输入，后面的屏拿到空的。
void dibujar_ajustes(App& a);
void dibujar_ayuda_teclas(App& a);  // F1
// 天气（`clima.cpp`）：世界上的雨或雪（到 `h` 行，面板开始处）。
void dibujar_clima(App& a, int w, int h, u64 ahora);
// 世界变暗（夜晚、地牢、物体光与地图染色）：乘在 `CAPA_EFECTOS` 之下的东西。水里无效（那里是蓝色染色，F4）。
void aplicar_luz(App& a, u64 ahora);
void preparar_luz(App& a);  // 启动时，在帧外：水色与缓冲

// 游戏窗口：窗口模式无边框带自绘标题栏（`ventana_ui.cpp`）；全屏没有。
void dibujar_barra_ventana(App& a);
void alternar_pantalla_completa(App& a);
int alto_barra(const App& a);  // 被条挡住的逻辑像素（全屏时为 0）
// 声音（`sonido.cpp`）。
void cargar_sonidos(App& a);
void aplicar_volumenes(App& a);
void actualizar_sonido(App& a, u64 ahora);  // 每帧一次：音乐、环境音与混流
// 游戏时间的秒：服务器的，或用 `forzar-hora` 强制的（见 `luz_ui.cpp`）。
i64 hora_de_juego(const App& a);  // exe 读到的游戏时钟（0x4bad30）
// Ctrl+P：截图请求（原版界面：<设置目录>/Capture/LinC%04d.bmp + 聊天行；简单界面：`captura.bmp`）。
void tomar_captura(App& a);
// 画一个动画帧时：若与上一帧不同且有声音就响（音量按与人物的距离）。`ultimo`：`O_SONIDO` 或 `EfectoVisual::sonido`。`sonar_primero`：第一帧也响（法术效果；刚出现的角色不响
// ，因为它可能在动作中间）。
void sonido_de_frame(App& a, u32& ultimo, const FrameAccion& f, double x, double y, u64 ahora, bool sonar_primero, u8 dir = 0);
// 光标（`cursores.cpp`）。
void crear_cursores(App& a);
void aplicar_cursor(App& a);  // 帧尾，如果变了
void destruir_cursores(App& a);
// 退出："Restart"（`C_Restart`：回到该区域返回点，活着或死了都行）与 "Quit"。
void dibujar_salida(App& a);
void reiniciar(App& a);  // 来自 pantalla_juego.cpp
// 服务器送到本安装没有的地图（`map/<id>/`）时，聊天里提示。
void avisar_mapa(App& a, MapId mapa);

// 背包（`inventario_ui.cpp`）。
bool sobre_inventario(const App& a);
void dibujar_inventario(App& a);
void usar_item(App& a, ObjId item);
void soltar_item(App& a, ObjId item, bool preguntar = true);  // 原版界面在聊天行里问一叠要几个
// 到垃圾桶：问几个（单件就确认）并删除（`cantidad_ui.cpp`）。
void borrar_item(App& a, ObjId item);
// 一次多个（Shift 选择）：只确认一次，每件整堆。
void borrar_items(App& a, std::span<const ObjId> items);

// 法术（`hechizos_ui.cpp`）。
bool sobre_hechizos(const App& a);
// 施法：无目标能放就放；有目标且 `objetivo` = 0 时等点击目标。
void pedir_hechizo(App& a, u32 id, ObjId objetivo);
// 游戏帧开始时：F5–F12、Alt+S、选目标与自动测试。
void procesar_hechizos(App& a, u64 ahora);
// 待定法术（来自 `mover_jugador`）：朝目标一步的方向；-2 若已施放或在等上一个的延迟（别动）；-1 若没有。
int paso_hechizo_pendiente(App& a, Slot yo, u64 ahora);
u32 hechizo_bajo_puntero(const App& a);
// 法术格上：到能放下一个法术还差的等待（所有法术共享：服务器在结束前不接受别的）。
void dibujar_espera_hechizo(App& a, int x, int y, int w, int h);
// 原版面板：F5–F12 格与其中的法术（`x`、`y`：1019 面板的角）。
void dibujar_teclas_f(App& a, int x, int y);
int tecla_f_bajo_puntero(const App& a);
// 把法术/物品（或空）放到 F5..F12 的第 k 格并按角色保存。
void poner_tecla_f(App& a, int k, Atajo atajo);
void dibujar_hechizos(App& a);
// 左上角的生效状态（haste、护盾…）与选目标的提示。
void dibujar_efectos_activos(App& a, u64 ahora);
size_t nombre_efecto_activo(const App& a, const EfectoActivo& ef, char* buf, size_t cap);

// 快捷栏（`barra_ui.cpp`），底部居中在面板上。
std::string_view nombre_personaje(const App& a);
// 界面动作，实时控制也用的（`control.cpp`）。
void iniciar_login(App& a);  // pantalla_login.cpp：用账号与密码连接
void atender_lanzador(App& a);  // pantalla_login.cpp：启动器给出端口后连接
void entrar_juego(App& a);  // pantalla_personajes.cpp：用 a.pj_sel
void enviar_chat(App& a, std::string_view linea);  // pantalla_juego.cpp：如同在聊天里输入（含 "/" 命令）
ObjId buscar_item(const App& a, std::string_view texto);  // inventario_ui.cpp：第一个名字包含它的
u32 buscar_hechizo(const App& a, std::string_view texto);  // hechizos_ui.cpp：自己会的、按名字找
void alternar_comunidad(App& a);  // Ctrl+C / 手上那个按钮：option2p（王子）或 option2，来回切换；简易界面：社交窗口
void accion_comunidad(App& a, std::string_view accion);
void cambiar_pagina_f(App& a, int delta);  // hechizos_ui.cpp
void rueda_teclas_f(App& a);  // 滚轮（shortcutscroll）与中键作用在选中的 F 格上
void combate_musica(App& a, Slot objetivo, u64 ahora);  // sonido.cpp：战斗开始（攻击、施法、被攻击）
void emblemas_abrir(App& a);  // social_ui.cpp：选这个服务器的徽章缓存
void emblemas_guardar(App& a, u64 ahora, bool ya);  // social_ui.cpp：变了才写（ya = 立刻）
void confirmar_prompt(App& a, std::string_view texto);  // social_ui.cpp：问题行上的 Enter（Esc：cancelar_prompt）
void cancelar_prompt(App& a);
void pedir_soltar(App& a, ObjId item, u32 cantidad);  // 原版界面：在聊天行里问要放多少（文本 119）
void pedir_dar(App& a, ObjId objetivo, ObjId item, u32 cantidad);  // 给出时同理（文本 140）
void pedir_recoger(App& a, i32 x, i32 y, ObjId id, u32 cantidad);  // 拾取；除非 `getall`，会问一叠要几个
void elegir_invitado(App& a);  // `invitando` 时在世界里的点击
std::string datos_opciones(const App& a);  // social_ui.cpp：选项页里的 `<var src="#N">` 值
bool accion_opciones(App& a, std::string_view accion);  // social_ui.cpp：option11/12/13 的动作（true = 已处理）
void alternar_opciones(App& a);  // 选项按钮 / Ctrl+V：option1 页（简易界面：本分支的窗口）
void alternar_ayuda(App& a);  // 帮助按钮 / Ctrl+H：帮助页（简易界面：按键列表）
void abrir_pagina_local(App& a, std::string_view id);  // npc_ui.cpp：NPC 窗口里的客户端 HTML 页（Ctrl+C：option2）
void activar(App& a, std::string_view vinculo, bool es_enlace);  // npc_ui.cpp：NPC 页面上的一个链接
void responder_pregunta(App& a, bool si);  // social_ui.cpp：第一道挂起的问题
void aceptar_cantidad(App& a, i32 valor);  // cantidad_ui.cpp：该数字对应的打开对话框
extern bool g_traza, g_traza_html;  // app.cpp：注册包与 HTML 页面
void crear_personaje_rapido(App& a, std::string_view nombre, int clase);  // pantalla_crear.cpp：按顺序加点
#if LIN_CONTROL
// 测试用的实时控制（`control.cpp`；只在开发版）。
void control_iniciar(App& a);
void control_frame(App& a);  // 在读输入之前
void control_entrada(App& a);  // 之后：注入的鼠标
void control_paquete(Srv s);  // 每收到一个包
void control_cerrar();
#endif
// 指针下的格子，没有则 -1。
int casillero_bajo_puntero(const App& a);
bool sobre_barra(const App& a);  // 还有页签选择器
// 从 `arrastre_x0/y0` 开始的拖动已移动够多、不算点击。
bool arrastre_movido(const App& a);
// 栏的当前页（带回绕：从最后一页到第一页）。
void cambiar_pagina_barra(App& a, int pagina);
void poner_atajo(App& a, int casillero, Atajo atajo);
// 游戏帧开始时：Alt+数字与载入角色的栏。
void procesar_barra(App& a);
// `y`：栏的顶行。
void dibujar_barra(App& a, int y);

// 自动 buff（`autobuffs_ui.cpp`）。
int autobuff_bajo_puntero(const App& a);  // -1 表示没有
bool sobre_autobuffs(const App& a);  // 格子与开关
void poner_autobuff(App& a, int casillero, u32 hechizo);  // 不是自己的增益时在聊天里提示
void poner_autobuff_item(App& a, int casillero, ObjId item);  // 物品：只限 POCIONES_AUTO 里的药水
void procesar_autobuffs(App& a);  // 在 procesar_barra 之后：该放的放
void eventos_autobuffs(App& a, const Evento& e);
void dibujar_autobuffs(App& a);  // 在 dibujar_barra 之后

// 自动药水（`autopocion_ui.cpp`）。
void procesar_autopocion(App& a);
void eventos_autopocion(App& a, const Evento& e);
void guardar_autopocion(App& a);  // settings.ini 里的 a.autopocion.op（选项里用）
// 开启时在 (x, y) 写 "Pot<60%"（没有治疗药水时红色）；返回宽度（关闭时 0）。
int dibujar_indicador_pocion(App& a, float x, float y, u64 clave);
// 自动 buff 右侧的按钮：点击轮换 Off -> 30 -> 60 -> 80 -> 90 -> Off。
bool sobre_boton_pocion(const App& a);
void dibujar_boton_pocion(App& a);  // 在 dibujar_autobuffs 之后

// Polymorph（`forma_ui.cpp`）。
bool cargar_formas(App& a);
// 打开对话框：用了卷轴，或 0 表示 Shape Change。
void abrir_forma(App& a, ObjId pergamino);
void abrir_polimorfia(App& a, ObjId pergamino);  // 原版页面（npc_ui.cpp）
void eventos_forma(App& a, const Evento& e);
// 在聊天之前：对话框拿键盘。
void dibujar_forma(App& a);
bool sobre_forma(const App& a);

// NPC 与交易（`npc_ui.cpp`）。对话框在左上。对象的 gfx 类型（`TipoGfx`）；精灵表里没有的 gfx 算怪物。
u8 tipo_objeto(const App& a, Slot s);
u8 clase_objeto(const App& a, Slot s);  // 原版客户端的对象类别（0x4cdd30）
// 原版 NPC 列表：数字 / Backspace 写进标记行的数量（0x4be860）；在滚动条与聊天之前调用。
void teclas_lista_tienda(App& a);
bool es_npc(const App& a, Slot s);
// 把战斗文本（伤害/"Miss"）排到角色上；放不下就丢掉最旧的。
void empujar_texto_combate(App& a, const char* t, u8 r, u8 g, u8 b);
void eventos_npc(App& a, const Evento& e);
bool sobre_npc(const App& a);
// 游戏帧开始时：自动测试与离开太远时关闭。
void procesar_npc(App& a, u64 ahora);
void dibujar_npc(App& a);

// 社交（`social_ui.cpp`）。
void eventos_social(App& a, const Evento& e);

// 数量对话框与给物品（`cantidad_ui.cpp`）。
void eventos_cantidad(App& a, const Evento& e);
// 重置属性（`reinicio_ui.cpp`）。
void eventos_reinicio(App& a, const Evento& e);
void dibujar_reinicio(App& a);
// 各职业的基础属性（`pantalla_crear.cpp`）：力、敏、体、智、魅、精；以及其自由点。
const u8* stats_base_clase(int clase);
int bonus_clase(int clase);
// 把背包物品给 NPC 或宠物；从一堆里给就问几个。
void dar_item(App& a, ObjId objetivo, ObjId item);
// 一次多个：每件整堆，不问。
void dar_items(App& a, ObjId objetivo, std::span<const ObjId> items);
void dibujar_cantidad(App& a);
bool sobre_cantidad(const App& a);

// 宠物与召唤（`mascotas_ui.cpp`）。
void eventos_mascotas(App& a, const Evento& e);
void procesar_gm_apuntado(App& a, u64 ahora);  // GM Ctrl+Y / Ctrl+Z：选一个目标并发 opcode 83
void procesar_item_apuntado(App& a);  // 指向型物品（transform 魔杖）的目标被点击
void procesar_mascotas(App& a);  // 在移动之前：选宠物的目标
void dibujar_mascotas(App& a);
bool sobre_mascotas(const App& a);

// 传送书签（`marcadores_ui.cpp`）。
void eventos_marcadores(App& a, const Evento& e);
// 武器或盔甲上 buff 的确认（`hechizos_ui.cpp`）。
void eventos_hechizos(App& a, const Evento& e);
// "/bookmark 名字" 与 "/delbookmark 名字"；是其中之一就返回 true。
bool comando_marcador(App& a, std::string_view orden, std::string_view nombre);
void abrir_prompt_borrar_marcador(App& a, ObjId marcador);  // 在某行书签上按 Delete：问是/否（文本 0x34e）
void abrir_prompt_marcador(App& a);  // social_ui.cpp：/bookmark 没写名字（文本 0x246）
void marcar_lugar_aqui(App& a, std::string_view nombre);  // 检查名字 / 地图长度，然后 C_AddBookmark
int clase_personaje(const App& a);  // 所选角色的职业字节（0 王子，2 精灵）
bool es_hechizo_teleport(u32 id);
// 为卷轴或传送法术打开目的地对话框（有书签时）；没有就 false（照旧用）。
bool elegir_destino(App& a, ObjId item, u32 hechizo);
void dibujar_destino(App& a);
bool sobre_destino(const App& a);
// 以 "/" 开头的客户端命令（/invite、/trade、/pledge…）；不是就 false。
bool comando_social(App& a, std::string_view linea);
void ofrecer_en_intercambio(App& a, ObjId item);  // 整叠
void dibujar_pregunta(App& a);  // 在聊天之前：Enter 与 Escape 应答
void dibujar_intercambio(App& a);
void dibujar_social(App& a);
void dibujar_grupo(App& a);
// 状态窗口的 "Equipment" 标签页（`equipo_ui.cpp`），在角落窗口 (x, y)。
void dibujar_equipo(App& a, int x, int y);
// 玩家商店（`tienda_ui.cpp`）。
void eventos_tienda(App& a, const Evento& e);
void eventos_pesca(App& a, const Evento& e);
bool clic_pesca(App& a);  // 浮标在外面时在世界里点击：C_FishClick；返回 true 表示这一击被吃掉
void dibujar_pesca(App& a, u64 ahora, double ox, double oy);
void dibujar_tienda(App& a);  // 只在简易界面
void dibujar_tienda_original(App& a);  // 原版窗口，在窗口栈里
Rect rect_tienda_original(const App& a);
bool tienda_original_abierta(const App& a);
bool sobre_tienda(const App& a);
const Vendedor* vendedor(const App& a, ObjId id);
void abrir_tienda_de(App& a, ObjId vendedor);  // 走到商人旁边时
bool comando_tienda(App& a, std::string_view orden, std::string_view arg);
bool clic_item_tienda(App& a, ObjId item);  // 背包：凑单时加进自己的格里
void aceptar_cantidad_tienda(App& a);
// 带文本框的窗口拿键盘：快捷键（1–0、A、聊天的 Enter）不起作用。
// 聊天行是否打开着（有窗口在接收文字）。
inline bool escribiendo_en_ventana(const App& a) {
    return a.ventana_forma || a.tablon.escribiendo || (a.tienda_pj.armando && !a.cfg.ui_simple) || a.correo.escribiendo ||
           (!a.preguntas.empty() && (a.preguntas.front().tipo == PREGUNTA_NOMBRE_CASA));
}
// 村庄布告栏（`tablon_ui.cpp`）与邮件（`correo_ui.cpp`）。
bool es_tablon(GfxId gfx);
void eventos_tablon(App& a, const Evento& e);
void dibujar_tablon(App& a);
bool sobre_tablon(const App& a);
void eventos_correo(App& a, const Evento& e);
void dibujar_correo(App& a);
bool sobre_correo(const App& a);
bool comando_correo(App& a, std::string_view orden);
// 房屋（`casas_ui.cpp`）与城堡（`castillos_ui.cpp`）。
void eventos_casas(App& a, const Evento& e);
void dibujar_casas(App& a);
bool sobre_casas(const App& a);
// 世界地图物品（`map_ui.cpp`）。
void eventos_mapa(App& a, const Evento& e);
// 用 M 打开/关掉当前地图（`por_tecla`）：整幅图按等比例缩放显示（倍率见 `app/mapa_vista.h`）。
void alternar_mapa(App& a);
int indice_mapa_actual(const App& a);
void dibujar_mapa_item(App& a);
bool sobre_mapa(const App& a);
void eventos_castillos(App& a, const Evento& e);
void dibujar_castillos(App& a);
bool comando_castillos(App& a, std::string_view orden, std::string_view resto);
u8 castillo_de(const App& a, ObjId id);
void dibujar_corona(Graficos& g, float x, float y, u64 k);  // 城堡主人，在名字旁边；他是主人时是哪座城堡（0 = 没有）
u32 adena_inventario(const App& a);  // npc_ui.cpp
void abrir_cantidad_castillo(App& a, int tipo, ObjId personaje, i32 min, i32 max, i32 inicial);
const char* nombre_castillo(int castillo);
Rect rect_social(const App& a);
Rect rect_intercambio(const App& a);

// 来自 `pantalla_juego.cpp`：指针下的活对象（没有则 0；自己角色只当 `incluir_propio`）与朝 (dx, dy) 一步的方向（0–7），是 (0, 0) 时 -1。
ObjId objeto_bajo_puntero(const App& a, bool incluir_propio = false, bool incluir_muertos = false);
int direccion_de(int dx, int dy);

// 影响游戏之前各屏的网络事件。
void eventos_login(App& a, const Evento& e);
void eventos_personajes(App& a, const Evento& e);

}  // lin 命名空间结束
