#!/usr/bin/env python3
"""在线测试：背包与装备（交付项 6）。

    herramientas/pruebas/inventario.py <测试用 settings.ini> [截图目录]

Charla 卸下弓再装回去（如果一开始就没带弓，就先装上）。
"""
from comun import Prueba, comprobar, correr


def arco(c):
    for l in c("inventario"):
        if "Ivory Tower Bow" in l:
            return l
    return ""


def cambiar_arco(c):
    # 服务端会忽略紧接着上一次的换装：先等一下。
    c("esperar ms=1500")
    c('usar "Ivory Tower Bow"')
    c("esperar paquete=CHARVISUALUPDATE plazo=5000")
    c("esperar frames=5")


def prueba():
    with Prueba() as p:
        c = p.entrar("Charla", volver=False)
        if "equipado" not in arco(c):  # una corrida anterior lo dejó sin el arco
            cambiar_arco(c)
        comprobar("equipado" in arco(c), "Charla no puede equiparse el arco")
        c("abrir inventario")
        c("esperar ventana=inventario")
        p.captura(c, "inventario")
        cambiar_arco(c)
        comprobar("equipado" not in arco(c), "没能卸下弓")
        cambiar_arco(c)
        comprobar("equipado" in arco(c), "没能把弓装回去")


correr(prueba)
