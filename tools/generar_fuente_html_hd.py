#!/usr/bin/env python3
"""生成 src/recursos/fuente_html_hd_datos.inc：Liberation Sans Regular（SIL OFL 1.1，licencias/LiberationSans-OFL.txt），
裁剪到与像素字体相同的码位（tools/generar_fuente_html.py），不做 hinting。高清文字通道（texto_hd=1）把它的
真实轮廓光栅化到屏幕尺度；排版仍用像素字体的带 hinting 整数步进，因此换行位置和以前完全一致。

需要 fonttools（仅生成时）。用法：python3 tools/generar_fuente_html_hd.py
"""
import os
import subprocess
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# （源字体、输出、标识符前缀）。粗体是 <b> 的字形。
ESTILOS = [
    ("LiberationSans-Regular.ttf", "fuente_html_hd_datos.inc", "FUENTE_HTML_HD"),
    ("LiberationSans-Bold.ttf", "fuente_html_negrita_hd_datos.inc", "FUENTE_HTML_B_HD"),
]
RANGOS = "U+0020-007E,U+00A0-00FF,U+2013-2014,U+2018-201E,U+2026,U+20AC"


def generar(origen_ttf, salida, pre):
    ORIGEN = os.path.join(RAIZ, "datos", "fuentes", origen_ttf)
    SALIDA = os.path.join(RAIZ, "src", "recursos", salida)
    with tempfile.TemporaryDirectory() as tmp:
        recortada = os.path.join(tmp, "recortada.ttf")
        subprocess.run([sys.executable, "-m", "fontTools.subset", ORIGEN, "--unicodes=" + RANGOS,
                        "--layout-features=", "--no-hinting", "--desubroutinize", "--output-file=" + recortada],
                       check=True)
        with open(recortada, "rb") as f:
            datos = f.read()
    lineas = [
        f"// 由 tools/generar_fuente_html_hd.py 生成，源文件 datos/fuentes/{origen_ttf} (SIL OFL 1.1).",
        "// No editar a mano.",
        f"constexpr unsigned int {pre}_TAM = {len(datos)};",
        f"constexpr unsigned char {pre}_DATOS[] = {{",
    ]
    for i in range(0, len(datos), 16):
        lineas.append("    " + ", ".join(f"0x{b:02x}" for b in datos[i:i + 16]) + ",")
    lineas.append("};")
    with open(SALIDA, "w", encoding="utf-8") as f:
        f.write("\n".join(lineas) + "\n")
    print(f"{SALIDA}：{len(datos)} 字节")


def main():
    for estilo in ESTILOS:
        generar(*estilo)


if __name__ == "__main__":
    main()
