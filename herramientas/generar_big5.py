#!/usr/bin/env python3
"""用 Python 的 cp950 编解码表生成 src/recursos/big5_tabla.inc（CP950 -> UTF-16 表）。
索引：(首字节 - 0x81) * 191 + (尾字节 - 0x40)；0 表示未定义。
"""
import sys
out = sys.argv[1] if len(sys.argv) > 1 else "src/recursos/big5_tabla.inc"
rows = []
for b1 in range(0x81, 0xFF):
    row = []
    for b2 in range(0x40, 0xFF):
        try:
            s = bytes([b1, b2]).decode("cp950")
            cp = ord(s) if len(s) == 1 and ord(s) < 0x10000 else 0
        except UnicodeDecodeError:
            cp = 0
        row.append(cp)
    rows.append(row)
with open(out, "w") as f:
    f.write("// 由 herramientas/generar_big5.py 生成（CP950 -> UTF-16）。请勿编辑。\n")
    for row in rows:
        f.write(",".join(f"0x{c:04X}" if c else "0" for c in row) + ",\n")
