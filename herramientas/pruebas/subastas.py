#!/usr/bin/env python3
"""在线测试：吉兰的拍卖告示板（列表、房屋及其地图），不出价。

    herramientas/pruebas/subastas.py <测试用 settings.ini> [截图目录]

Charla（GM）用 .move 走到告示板再回去。出价和拿到房屋的内容在 casas.py。
"""
from comun import Prueba, comprobar, correr, estado, mover

TABLON_GIRAN = (4, 33421, 32826)


def prueba():
    with Prueba() as p:
        c = p.entrar("Charla")
        mover(c, *TABLON_GIRAN)
        c('hablar "Auction Board"')
        c("esperar ventana=subastas")
        x0 = (int(estado(c)["vista"].split("x")[0]) - 420) // 2
        c("clic %d %d" % (x0 + 90, 50 + 44 + 7))  # la primera casa
        c("esperar html=agsel")
        acciones = c("html")
        print("\n".join(acciones))
        comprobar(any(l.startswith("accion=map") for l in acciones), "la página de la casa no tiene 'map'")
        c("accion map")
        c("esperar ventana=mapa-casa")
        p.captura(c, "subastas_mapa")
        c("tecla esc")


correr(prueba)
