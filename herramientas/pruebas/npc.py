#!/usr/bin/env python3
"""在线测试：与 NPC 对话并打开仓库（交付项 7）。

    herramientas/pruebas/npc.py <测试用 settings.ini> [截图目录]

Charla 与 Storage^Dorin（说话岛）对话，翻看它的页面，并打开存放物品的列表（列表由客户端用
背包拼出来；"retrieve" 取决于仓库里有什么），但不实际存任何东西。
"""
from comun import Prueba, comprobar, correr


def prueba():
    with Prueba() as p:
        c = p.entrar("Charla")
        c("hablar Dorin")
        c("esperar ventana=npc")
        pagina = c("html")
        print("\n".join(pagina))
        p.captura(c, "npc_pagina")
        acciones = [l.split()[0].split("=", 1)[1] for l in pagina[1:]]
        comprobar("deposit" in acciones, "la página del almacén no tiene 'deposit'")
        c("accion deposit")
        c("esperar ventana=tienda")
        p.captura(c, "npc_almacen")
        c("tecla esc")


correr(prueba)
