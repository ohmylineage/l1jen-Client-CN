"""从服务端的变形表生成 datos/formas.txt（等级<TAB>名称，按等级排序）。

用法：python3 herramientas/generar_formas.py [polymorphs.csv]。默认读本地服务端的 polymorph 表
（servidor_local/l1j-jp/db/csv/ja/polymorphs.csv，即 instalar.sh 装的那份）。名称就取服务端选形时
查找的写法原样（小写，与它自己的表一致）。在 worktree 里运行要显式传路径：servidor_local/l1j-jp
不在仓库里，也不会复制到各 worktree。
"""
import csv
import os
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORIGEN = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, "servidor_local/l1j-jp/db/csv/ja/polymorphs.csv")
DESTINO = os.path.join(RAIZ, "datos/formas.txt")

with open(ORIGEN, encoding="utf-8", errors="replace", newline="") as f:
    filas = [(int(r["min_level"]), r["name"].strip()) for r in csv.DictReader(f) if r["name"].strip()]
filas.sort()
with open(DESTINO, "w", encoding="utf-8", newline="\n") as f:
    for nivel, nombre in filas:
        f.write(f"{nivel}\t{nombre}\n")
print(f"{len(filas)} formas -> {DESTINO}")
