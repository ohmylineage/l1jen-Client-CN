#!/usr/bin/env python3
"""依次跑完全部在线测试，并汇总哪些通过。

    herramientas/pruebas/todas.py <测试用 settings.ini> [截图目录] [--servidor]

不加 --servidor 时只跑不留痕迹的那些（角色回原位，不买也不花钱）。加 --servidor 时连会修改并
重启本地服务端的那些（房屋、城堡、战争）也跑：它们会自行还原，但要好几分钟，并且会踢掉其他
已连上的客户端。
"""
import os
import subprocess
import sys
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
SIN_CAMBIOS = ["login", "moverse", "chat_estado", "combate_hechizos", "inventario", "inventario_orden", "mapas_seg", "equipo", "npc",
               "tablon_correo", "subastas", "social"]
CON_SERVIDOR = ["casas", "castillos", "guerra"]


def main():
    args = [a for a in sys.argv[1:] if a != "--servidor"]
    if not args:
        print(__doc__)
        return 2
    pruebas = SIN_CAMBIOS + (CON_SERVIDOR if "--servidor" in sys.argv else [])
    resultados = []
    for nombre in pruebas:
        t0 = time.time()
        r = subprocess.run([sys.executable, os.path.join(AQUI, nombre + ".py")] + args, capture_output=True, text=True)
        ultima = (r.stdout.strip().splitlines() or ["(sin salida)"])[-1]
        resultados.append((nombre, r.returncode == 0, time.time() - t0, ultima))
        print("%-18s %s  %5.0f s  %s" % (nombre, "通过 " if r.returncode == 0 else "失败", time.time() - t0, ultima), flush=True)
        if r.returncode != 0 and r.stderr.strip():
            print(r.stderr.strip()[-2000:])
    fallas = [n for n, ok, _, _ in resultados if not ok]
    print("\n%d/%d 通过%s" % (len(resultados) - len(fallas), len(resultados), ("；失败：" + "、".join(fallas)) if fallas else ""))
    return 1 if fallas else 0


if __name__ == "__main__":
    sys.exit(main())
