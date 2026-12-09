#!/usr/bin/env python3
"""在线测试：走路（交付项 3），点击位置在角色右侧。

    herramientas/pruebas/moverse.py <测试用 settings.ini> [截图目录]

Charla 在说话岛走几步，然后用 .move 回到原位。
"""
from comun import Prueba, comprobar, correr, posicion, yo


def prueba():
    with Prueba() as p:
        c = p.entrar("Charla")
        mapa, x, y = posicion(c)
        px, py = (int(v) for v in yo(c)["pantalla"].split(","))
        c("mantener %d %d 180" % (px + 120, py))  # unos 3 segundos hacia el puntero
        c("esperar frames=200")
        _, x2, y2 = posicion(c)
        print("de %d,%d a %d,%d" % (x, y, x2, y2))
        comprobar((x2, y2) != (x, y), "没有移动")
        p.captura(c, "moverse")


correr(prueba)
