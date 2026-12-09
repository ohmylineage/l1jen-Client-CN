// 原版客户端的位图字体（`font/` 目录）。`eng.fnt`：95 个 ASCII 字形（0x20–0x7E）6×12，每行 1 字节（第 7 位 = 最左像素）。`kor.fnt`：2401 个 12×12 字形，每行2
//  字节（第 15 位 = 最左像素）：先是 51 个兼容 jamo（KS X 1001 0xA4A1–0xA4D3），然后 2350 个音节（0xB0A1–0xC8FE）。顺序是从文件大小推的（57624 = 2401 × 2
// 4）；见 `cp949.h`。
#pragma once
#include <string>
#include <vector>
#include "recursos/imagen.h"

namespace lin {

constexpr int ANCHO_GLIFO_ASCII = 6;
constexpr int ANCHO_GLIFO_KOR = 12;
// 界面文本（TTF）的行高。整个布局都用。
constexpr int ALTO_GLIFO = 14;
// 游戏位图字体（`eng.fnt` 与 `kor.fnt`）的高：它们的字形总是 12 行。
constexpr int ALTO_GLIFO_BITMAP = 12;

struct FuenteBitmap {
    std::vector<u8> ascii;  // eng.fnt
    std::vector<u8> coreana;  // kor.fnt（可选）

    bool cargar(const std::string& carpeta_juego);
    // 透明上的白字形；颜色在画时上。`glifo`：0–94 ASCII，1000+ 韩文索引。
    bool rasterizar(u32 glifo, ImagenRGBA& salida) const;
    // 同一字形作为 HD 字段（`recursos/fuente_hd.h`），给过滤之后的文本通道；没墨返回 false。
    bool rasterizar_hd(u32 glifo, ImagenRGBA& salida) const;
};

// 有效 UTF-8 文本：用 TTF 字体画（`recursos/fuente_ttf.h`），比例。其他（服务器的 CP949）：位图字体。表示不了的字节跳过。
struct GlifoTexto {
    u32 glifo;
    u8 ancho;
};
// 从 t[i] 开始的 UTF-8 字符：返回它的字节数（不是有效 UTF-8 为 0）与它在 `cp` 的点。
size_t largo_utf8(const char* t, size_t n, size_t i, u32& cp);
bool es_utf8(const char* t, size_t n);
void glifos_de_texto(const char* texto, size_t n, std::vector<GlifoTexto>& salida);
int ancho_texto(const char* texto, size_t n);
// 文本开头能进 `ancho_max` 像素的字节数，不切 CP949 字符，优先切在空格（给聊天折行）。至少 1 个字符。
size_t bytes_que_caben(const char* texto, size_t n, int ancho_max);
// 用原字体时，UTF-8 文本里可打印的 ASCII 用 `eng.fnt`（6×12）画，同原版客户端；其他（重音、符号）仍走 TTF。启动时定。
void usar_fuente_original(bool si);
// 原版界面 HTML 页面的文本：比例字体（`recursos/fuente_ttf.h`）。有效 UTF-8，或不是就当 Latin-1 字节。`glifos_de_texto_html` 产生 `GLIFO_HTML_BAS
// E + cp` 的字形。
void glifos_de_texto_html(const char* texto, size_t n, std::vector<GlifoTexto>& salida, bool negrita = false);
int ancho_texto_html(const char* texto, size_t n, bool negrita = false);

}  // lin 命名空间结束
