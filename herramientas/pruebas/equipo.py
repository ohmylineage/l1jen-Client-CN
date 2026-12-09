#!/usr/bin/env python3
"""在线测试：状态窗口的装备页签。

herramientas/pruebas/equipo.py <测试用 settings.ini> [截图目录]
"""
from comun import Prueba, correr, ventana


def prueba():
    with Prueba() as p:
        c = p.entrar("Charla", volver=False)
        c("abrir estado")
        c("esperar ventana=estado")
        x, y, w, h = ventana(c, "estado")
        c("clic %d %d" % (x + 128 + 48, y + h - 24 + 9))  # la pestaña "Equipment"
        c("esperar frames=5")
        p.captura(c, "equipo")


correr(prueba)
