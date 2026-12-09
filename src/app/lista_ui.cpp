// 原版队伍 / 血盟 / 好友列表窗口（只在原版界面），由服务器的 `S_ShowHTML` 页 "party"、"pledge" 与 "buddy" 打开，而不是当 HTML 显示（S3EP1U.bin 的窗口 0x49724
// 0 / 0x4b92f0 / 0x419040，形态都一样；队伍那个的全局 [0x82468c]）： - 半透明背景 978 在 (8,11)，框 979（审计里的 980 美术是它的上层），关闭 969，滚动条轨 971、箭
// 头 974 / 972 与钮 976 在 x = 框宽 − 31，y 47（0x47cd80）； - 最多 17 行（0x497184：`edi < first + 0x11`）从 (25, 49) 起，一行一个行高（13 p
// x，字体高），每行一个名字；标了的一行（成员在线）用表 0x498d90 的混合在 145 px 上染色，颜色 [0x8f2b3c]（本分支：半透明蓝）。页面数据（`S_Party`、`S_Pledge`、`S_Buddy`；
// 字段用 `SEPARATOR_DATOS` 分隔）：party = 名字、成员；pledge = 血盟、在线、全部（类型 1 只在第三个字段发在线列表）；buddy = 列表、在线列表。名字用空格分隔。未核实：滚动条与标题的确
// 切位置、exe 让哪种标记染色、行高。
#include <algorithm>
#include <sstream>
#include "app/app.h"

namespace lin {

namespace {

constexpr u32 IMG_BG = 978, IMG_FRAME = 979;
constexpr int ROW_H = 13, VISIBLE = 17, ROW_X = 25, ROW_Y = 49, SCROLL_Y = 47, TITLE_Y = 28;

// 按分隔符切分字符串。
std::vector<std::string> split(std::string_view s, char sep) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i <= s.size()) {
        const size_t j = std::min(s.find(sep, i), s.size());
        if (j > i) out.emplace_back(s.substr(i, j - i));
        i = j + 1;
    }
    return out;
}

}  // 匿名命名空间结束

// 这个路径是不是列表页。
bool es_pagina_lista(std::string_view p) { return p == "party" || p == "pledge" || p == "buddy"; }

// 打开原版风格的列表页。
void abrir_lista_orig(App& a, std::string_view pagina, std::string_view datos) {
    auto& l = a.lista;
    const std::vector<std::string> campo = split(datos, SEPARADOR_DATOS);
    auto nombres = [&](size_t i) { return i < campo.size() ? split(campo[i], ' ') : std::vector<std::string>{}; };
    l = {};
    l.abierta = true;
    l.filas.clear();
    if (pagina == "party") {
        l.tipo = 0;
        l.titulo = campo.empty() ? "" : campo[0];
        for (std::string& n : nombres(1)) l.filas.emplace_back(std::move(n), false);
    } else if (pagina == "pledge") {
        l.tipo = 1;
        l.titulo = campo.empty() ? "" : campo[0];
        const std::vector<std::string> en_linea = nombres(1), todos = nombres(2);
        const bool solo_en_linea = en_linea.empty();  // S_Pledge 类型 1：只列在线成员，在第三个字段
        for (const std::string& n : todos)
            l.filas.emplace_back(n, solo_en_linea || std::find(en_linea.begin(), en_linea.end(), n) != en_linea.end());
    } else {
        l.tipo = 2;
        const std::vector<std::string> en_linea = nombres(1);
        for (const std::string& n : nombres(0)) l.filas.emplace_back(n, std::find(en_linea.begin(), en_linea.end(), n) != en_linea.end());
    }
}

// 列表页的矩形。
Rect rect_lista_orig(const App& a) {
    const RegionAtlas f = a.g ? a.g->img(IMG_FRAME) : RegionAtlas{};
    return {(a.gpu.ancho() - f.w) / 2 - 130, 40, f.w, f.h};
}

// 绘制列表页。
void dibujar_lista_orig(App& a) {
    if (!a.lista.abierta || a.cfg.ui_simple) return;
    auto& l = a.lista;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    arrastrar_ventana(a, IdVentana::LISTA);
    const Rect r = rect_ventana(a, IdVentana::LISTA);
    if (draw_original_frame(a, r.x, r.y, IMG_BG, 8, 11, IMG_FRAME, r.w - 26, 6) || e.escape) {
        l.abierta = false;
        e.escape = false;
        return;
    }
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 16), kr = clave_orden(CAPA_UI, 12);
    if (!l.titulo.empty()) g.texto_sombra(l.titulo, static_cast<float>(r.x + ROW_X), static_cast<float>(r.y + TITLE_Y), kt, rgba(255, 230, 120));
    const u32 total = static_cast<u32>(l.filas.size());
    original_scrollbar(a, l.barra, r.x + r.w - 31, r.y + SCROLL_Y, VISIBLE * ROW_H, total, VISIBLE, l.pos, sobre_ventana(a, IdVentana::LISTA), 0, 0);
    for (u32 k = 0; k < VISIBLE && l.pos + k < total; ++k) {
        const auto& [nombre, en_linea] = l.filas[l.pos + k];
        const int y = r.y + ROW_Y + static_cast<int>(k) * ROW_H;
        if (en_linea) g.gpu().rectangulo(r.x + ROW_X, y, 145, ROW_H, kr, rgba(60, 90, 170, 110));
        g.texto_sombra(nombre, static_cast<float>(r.x + ROW_X + 2), static_cast<float>(y + (ROW_H - ALTO_GLIFO) / 2), kt, rgba(255, 255, 254));
    }
}

}  // lin 命名空间结束
