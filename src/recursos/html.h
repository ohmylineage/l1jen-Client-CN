// NPC 的 HTML 页面（`Text.pak`，"<id>-e.html"）：原版客户端在它对话框里排版的一个 HTML 子集。6499 个英文页面里出现的： - `<font fg=rrggbb>`、`<p align=l
// eft|center>`、`<center>`、`<br>`、`&nbsp;`（与其他实体）； - `<a action="…">`（用 `C_NPCAction` 发到服务器）与 `<a link="…">`（客户端的另一页
// ，不过服务器；页面里也有 href）； - `<img src="#N" action|link=".." tooltip="..">`（`N.img`；买/卖等按钮）； - `<var src="#N">`：随页面发的第 N
//  个数据；`<username>`：角色。 ​`<b>` 只在原版界面（`original`）里换字面。其余（`<body>`、`<html>`、`<pre>`、`<meta>`…）忽略。这个模块只排版（行、位置、颜色与链接）
// ；画与应答点击是应用的。
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "core/tipos.h"

namespace lin {

struct ElementoHtml {
    enum class Tipo : u8 { TEXTO, IMAGEN };
    Tipo tipo = Tipo::TEXTO;
    bool es_enlace = false;
    bool negrita = false;  // 位于 <b> 内（原版界面用粗体，各自有跨距）；此处是链接：本地页面（link）或动作（action）
    i16 x = 0, y = 0, w = 0, h = 0;
    u32 color = 0;  // 文字：RGBA 颜色
    u32 imagen = 0;  // 图片：N.img
    u32 texto_ofs = 0, texto_len = 0;  // 指向 PaginaHtml::textos
    u32 vinculo_ofs = 0, vinculo_len = 0;  // 动作或页面；不是链接时为空
    u32 ayuda_ofs = 0, ayuda_len = 0;  // 悬停提示
};

struct PaginaHtml {
    std::vector<ElementoHtml> elementos;
    std::string textos;
    int alto = 0;

    // 元素的文字。
    std::string_view texto(const ElementoHtml& e) const { return {textos.data() + e.texto_ofs, e.texto_len}; }
    // 元素指向的链接。
    std::string_view vinculo(const ElementoHtml& e) const { return {textos.data() + e.vinculo_ofs, e.vinculo_len}; }
    // 元素的悬停提示。
    std::string_view ayuda(const ElementoHtml& e) const { return {textos.data() + e.ayuda_ofs, e.ayuda_len}; }
    // 清空整个页面。
    void limpiar() {
        elementos.clear();
        textos.clear();
        alto = 0;
    }
};

// `N.img` 的尺寸（不存在返回 false：不占位置）。
using MedirImagen = bool (*)(void* contexto, u32 imagen, int& w, int& h);

constexpr u32 COLOR_TEXTO_HTML = 0xFFBEDCE6u;  // rgba(230, 220, 190)
constexpr u32 COLOR_VINCULO_HTML = 0xFF78E6FFu;  // rgba(255, 230, 120)
constexpr int ALTO_LINEA_HTML = 15;

// 原版界面：2009 客户端（S3EP1U）把颜色存成 `COLORREF` 并原样传给 `SetTextColor`（0x43d2b3），所以默认文本是 0xEEEDEE（0x435cc6），链接是 0xB0FFFF（0x43
// 7830，<a> 压在任何 <font> 之上），`fg="v"` 按十六进制读、不换字节序：红 = 低位字节。指针下的链接画成 (10, 240, 50)（0x43d2ac：0x32F00A）。没有下划线：没有标签打开下划线
// 标志（样式 +0x16，0x43d555 用）。
constexpr u32 COLOR_TEXTO_HTML_ORIGINAL = 0xFFEEEDEEu;  // rgba(238, 237, 238)
constexpr u32 COLOR_VINCULO_HTML_ORIGINAL = 0xFFB0FFFFu;  // rgba(255, 255, 176)
constexpr u32 COLOR_SOBRE_HTML_ORIGINAL = 0xFF32F00Au;  // rgba(10, 240, 50)

// 把页面排到 `ancho` 像素。`original`：用原版客户端的字面与行高（`recursos/fuente_ttf.h`）和它的颜色；否则简单界面的字体。`datos`：`S_NPCTalkReturn` 的，按 `s
// eparador` 分隔；`usuario`：角色名字。
void maquetar_html(std::string_view html, std::string_view datos, char separador, std::string_view usuario, int ancho,
                   MedirImagen medir, void* contexto, PaginaHtml& salida, bool original = false);

}  // lin 命名空间结束
