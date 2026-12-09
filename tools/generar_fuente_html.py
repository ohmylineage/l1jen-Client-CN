#!/usr/bin/env python3
"""生成 src/recursos/fuente_html_datos.inc：Liberation Sans Regular（SIL OFL 1.1，licencias/LiberationSans-OFL.txt）
在 11 ppem 下带 hinting 的 1 位字形位图。它替代 2009 版客户端画 NPC 的 HTML 页面时所用的 GDI 字体 "Arial"
（见 recursos/fuente_ttf.cpp）：lfHeight 13 等于 11 ppem（上升 10 + 下降 3 = 13，正是 FreeType 对这款字体
报告的值），质量 0，且 Windows XP 在该尺寸下画 Arial 是带 hinting、不做抗锯齿的。FreeType 的单色 hinting
（经 Pillow）能复现这个观感。

需要 Pillow（仅生成时）。用法：python3 tools/generar_fuente_html.py
"""
import os

from PIL import Image, ImageDraw, ImageFont

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# （源字体、输出、标识符前缀、标签）。粗体是 <b> 的字形（LOGFONT 里字重 700，0x4359f0）。
ESTILOS = [
    ("LiberationSans-Regular.ttf", "fuente_html_datos.inc", "FUENTE_HTML_", "Regular"),
    ("LiberationSans-Bold.ttf", "fuente_html_negrita_datos.inc", "FUENTE_HTML_B_", "Bold"),
]
RANGOS = [(0x20, 0x7E), (0xA0, 0xFF), (0x2013, 0x2014), (0x2018, 0x201E), (0x2026, 0x2026), (0x20AC, 0x20AC)]
PPEM, ASCENSO, ALTO = 11, 10, 13
PLUMA = 2  # columna de la pluma en las filas de 16 bits: deja que los glifos sobresalgan hasta 2 px a la izquierda del origen


def generar(origen_ttf, salida, pre, etiqueta):
    ORIGEN = os.path.join(RAIZ, "datos", "fuentes", origen_ttf)
    SALIDA = os.path.join(RAIZ, "src", "recursos", salida)
    fuente = ImageFont.truetype(ORIGEN, PPEM, layout_engine=ImageFont.Layout.BASIC)
    assert fuente.getmetrics() == (ASCENSO, ALTO - ASCENSO), fuente.getmetrics()
    cps, anchos, filas = [], [], []
    for lo, hi in RANGOS:
        for cp in range(lo, hi + 1):
            if not fuente.getmask(chr(cp), mode="1").getbbox() and cp not in (0x20, 0xA0):
                continue  # no está en la fuente
            im = Image.new("L", (16, ALTO), 0)
            d = ImageDraw.Draw(im)
            d.fontmode = "1"
            d.text((PLUMA, ASCENSO), chr(cp), font=fuente, fill=255, anchor="ls")
            rows = []
            for y in range(ALTO):
                v = 0
                for x in range(16):
                    if im.getpixel((x, y)):
                        v |= 0x8000 >> x
                rows.append(v)
            cps.append(cp)
            anchos.append(int(fuente.getlength(chr(cp), mode="1")))
            filas.append(rows)
    out = [
        f"// 由 tools/generar_fuente_html.py 生成，源文件 datos/fuentes/{origen_ttf}（SIL OFL 1.1）。",
        "// 1 位字形，11 ppem 带 hinting。请勿手工编辑。",
        f"constexpr int {pre}PLUMA = {PLUMA};  // 笔在 16 位行内的列（bit 15 = 第 0 列）",
        f"constexpr int {pre}ASCENSO = {ASCENSO};",
        f"constexpr int {pre}N = {len(cps)};",
        f"constexpr unsigned short {pre}CP[{pre}N] = {{" + ", ".join(f"0x{c:x}" for c in cps) + "};",
        f"constexpr unsigned char {pre}ANCHO[{pre}N] = {{" + ", ".join(str(a) for a in anchos) + "};",
        f"constexpr unsigned short {pre}FILAS[{pre}N][{ALTO}] = {{",
    ]
    for r in filas:
        out.append("    {" + ", ".join(f"0x{v:04x}" for v in r) + "},")
    out.append("};")
    with open(SALIDA, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    print(f"{SALIDA}：{len(cps)} 个字形")


def main():
    for estilo in ESTILOS:
        generar(*estilo)


if __name__ == "__main__":
    main()
