#!/usr/bin/env python3
"""在线测试：聊天、状态窗口和 F3（交付项 4）。

herramientas/pruebas/chat_estado.py <测试用 settings.ini> [截图目录]
"""
import time

from comun import Prueba, comprobar, correr, estado


def prueba():
    with Prueba() as p:
        c = p.entrar("Charla", volver=False)
        texto = "prueba de chat %d" % (time.time() % 10000)
        c('decir "%s"' % texto)
        c('esperar chat="%s"' % texto)  # el eco del servidor
        c("abrir estado")
        c("esperar ventana=estado")
        c("depuracion on")
        c("esperar frames=10")
        e = estado(c)
        comprobar(int(e["nivel"]) > 0 and "/" in e["hp"], "el estado no trae nivel y vida")
        p.captura(c, "chat_estado")


correr(prueba)
