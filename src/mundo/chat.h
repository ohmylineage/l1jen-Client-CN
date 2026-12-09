// 聊天：消息记录、头顶气泡与玩家输入。 - 记录是定长行的环：加一条消息不分配内存。 - 服务器消息（`S_ServerMessage`）以 id + 参数到；文本取自 `string-e.tbl`（%0、%1 换成参数）与 `
// desc-e.tbl` 的 "$N"。 - 文本里的颜色码 "\fX" 去掉；第一个决定该行的颜色。 - 原版输入前缀：! 喊、& 全服、$ 交易、@ 血盟、# 队伍、% 同盟、* 聊天群，以及 "名字 文本" 为私聊。
#pragma once
#include <span>
#include <string>
#include <string_view>
#include "proto/eventos.h"
#include "recursos/textos.h"

namespace lin {

constexpr size_t LARGO_LINEA_CHAT = 190;
constexpr u32 CAPACIDAD_CHAT = 256;
constexpr u32 CANTIDAD_GLOBOS = 16;
constexpr u64 MS_GLOBO = 5000;  // 文本在说话者头顶停留的时间
constexpr u8 CHAT_MENSAJE = 200;  // 服务端消息用的行类型（不出现在网络上）

struct LineaChat {
    u32 color;
    u8 tipo;  // TipoChat 或 CHAT_MENSAJE
    u8 largo;
    i8 dir = -1;  // 原版界面的喊话：在文本前画方向图标 0..7（S3EP1U 的 "\d<n>" 代码，图 605 + n），-1 表示不画
    char texto[LARGO_LINEA_CHAT];
};

struct GloboChat {
    ObjId id;
    u64 inicio;
    u32 linea;  // 日志里的绝对行号
    // 原版界面的重叠规则（S3EP1U 0x41a8e3）：新气泡出现时，与它矩形重叠的所有旧气泡在余生变灰（RGB555 0x4a52）。`rect` = 屏上最后画的那矩形。
    i32 x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool con_rect = false, revisado = false, gris = false;
};

struct Chat {
    LineaChat lineas[CAPACIDAD_CHAT];
    bool original_ui = false;  // 原版界面：沿用 2009 客户端的配色与气泡规则（docs/fork/RE_HUD.md）
    bool globo_comercio = false;  // showMargetMsg 选项：交易频道的聊天也显示在说话者头上
    u32 total = 0;  // 累计加入的行数（环形缓冲只保留最近 CAPACIDAD_CHAT 行）
    GloboChat globos[CANTIDAD_GLOBOS] = {};

    // 聊天记录里的行数（最多 CAPACIDAD_CHAT）。
    u32 cantidad() const { return total < CAPACIDAD_CHAT ? total : CAPACIDAD_CHAT; }
    // i = 0 是最新的；i < `cantidad()`。
    const LineaChat& reciente(u32 i) const { return lineas[(total - 1 - i) % CAPACIDAD_CHAT]; }
    // 取某一行的文本视图。
    std::string_view texto(const LineaChat& l) const { return {l.texto, l.largo}; }
    void agregar(std::string_view t, u32 color, u8 tipo, i8 dir = -1);
    // 对象当前的气泡（最近 `MS_GLOBO` 内没说话就空）。
    std::string_view globo(ObjId id, u64 ahora, u64 duracion = MS_GLOBO) const;
    GloboChat* globo_activo(ObjId id, u64 ahora, u64 duracion = MS_GLOBO);
    // 清空聊天记录。
    void limpiar() { total = 0; for (GloboChat& g : globos) g = {}; }
};

// `px`、`py`：自己的格（不知道为 -1），给喊话的方向图标用（原版界面）。
void aplicar_chat(Chat& c, const TablaTexto& mensajes, const TablaTexto& desc, std::span<const Evento> eventos, u64 ahora,
                  int px = -1, int py = -1);
// S3EP1U 0x483500..0x483697 喊话的方向数字：说话者相对听者的位移 (dx, dy) 的第 0..7 扇区，两者都为零时为 -1。
int direccion_grito(int dx, int dy);

// 每种聊天类型的颜色（0xAABBGGRR）。
u32 color_chat(u8 tipo);
// 原版客户端里一行聊天的颜色（S3EP1U 0x484800 / `S_Say` 0x483500）。`normal_path`：走 `S_Say` 包（类型 0 与 2）而不是带类型的全局包；`texto` 是显示出来的那行。
u32 color_chat_original(u8 tipo, bool normal_path, std::string_view texto);

// 把文本里的 "$N" 换成 `desc-e.tbl` 第 N 条。返回写入的字节数。
size_t expandir_desc(const TablaTexto& desc, std::string_view t, char* destino, size_t capacidad);
// \fX 码的颜色（'0' 到 'd'，原版调色板）；不是码就用 `normal`。
inline bool es_codigo_color(char c) { return c >= 0x30 && c < 0x65; }
u32 color_codigo(char c, u32 normal);

// 按阵营的玩家名字颜色（原版 0x4cc140）：0 到 499 白，500 起偏蓝，低于 0 偏红。状态窗口的阵营数字也用这个颜色。
u32 color_alineamiento(i32 legal);

// 每三位一个点的数字（10.000），写进 buf。
const char* con_miles(u64 v, char* buf, size_t n);

// 遍历带码的文本，对每个可见段调 f(段, 颜色)，同原版（`sub_432590`）：\fX 换色；\bX、\iN、\k、\j、\c 与 \\ 不显示。`doble_byte`：不是 UTF-8 时，一个双字节字符的第二字节可
// 能是斜杠。
template <class F>
void recorrer_codigos(std::string_view t, u32 normal, bool doble_byte, F&& f) {
    u32 color = normal;
    size_t ini = 0;
    auto cortar = [&](size_t fin) {
        if (fin > ini) f(t.substr(ini, fin - ini), color);
    };
    for (size_t i = 0; i < t.size();) {
        if (doble_byte && static_cast<unsigned char>(t[i]) >= 0x80) {
            i += 2;
            continue;
        }
        const char c = t[i] == '\\' && i + 1 < t.size() ? t[i + 1] : 0;
        const char x = i + 2 < t.size() ? t[i + 2] : 0;
        size_t largo = 0;
        if ((c == 'f' || c == 'b') && es_codigo_color(x)) largo = 3;
        else if (c == 'i' && x >= '0' && x <= '5') largo = 3;
        else if (c == 'k' || c == 'j' || c == 'c' || c == '\\') largo = 2;
        if (!largo) {
            ++i;
            continue;
        }
        cortar(i);
        if (c == 'f') color = color_codigo(x, normal);
        i += largo;
        ini = i;
    }
    cortar(t.size());
}

// 拼 `S_ServerMessage` 的文本。`color` 取自第一个 \fX 码（有的话）。
size_t formatear_mensaje(const TablaTexto& mensajes, const TablaTexto& desc, const Evento& e, char* destino,
                         size_t capacidad, u32& color, bool original = false);

// 玩家写的，已按前缀分开。
struct EntradaChat {
    u8 tipo = CHAT_NORMAL;
    bool susurro = false;
    std::string_view destino;  // 只有私聊才有
    std::string_view texto;
};
// 没东西可发（空行、前缀后没文本、私聊没对象）时为 false。
bool interpretar_entrada(std::string_view linea, EntradaChat& salida);

}  // lin 命名空间结束
