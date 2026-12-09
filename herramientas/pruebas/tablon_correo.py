#!/usr/bin/env python3
"""在线测试：说话岛的告示板（写、读、删一个主题）以及邮件。

    herramientas/pruebas/tablon_correo.py <测试用 settings.ini> [截图目录]

发帖要 300 adena：结束时用 ".adena 300" 还给 Charla（她是 GM）。
"""
import time

from comun import Prueba, comprobar, correr, estado

ANCHO, ALTO, Y0 = 420, 330, 50  # la ventana del tablón (tablon_ui.cpp)


def prueba():
    with Prueba() as p:
        c = p.entrar("Charla")
        c('hablar "Message Board"')
        c("esperar ventana=tablon")
        x0 = (int(estado(c)["vista"].split("x")[0]) - ANCHO) // 2
        botones_y = Y0 + ALTO - 26 + 10
        # 写信："Write"、标题、Tab、正文、"Post"。
        titulo = "Prueba %d" % (time.time() % 10000)
        c("clic %d %d" % (x0 + ANCHO - 170 + 38, botones_y))
        c("esperar frames=3")
        c('texto "%s"' % titulo)
        c("tecla tab")
        c('texto "Tema de la prueba en vivo"')
        c("esperar frames=5")
        p.captura(c, "tablon_escribir")
        c("clic %d %d" % (x0 + ANCHO - 170 + 38, botones_y))
        c("esperar paquete=BOARD plazo=5000")
        c("esperar frames=5")
        p.captura(c, "tablon")
        # 列表第一条是新的：读一遍再删掉。
        c("clic %d %d" % (x0 + 60, Y0 + 30 + 8))
        c("esperar paquete=BOARDREAD plazo=5000")
        c("esperar frames=5")
        p.captura(c, "tablon_tema")
        c("clic %d %d" % (x0 + 10 + 38, botones_y))  # "Delete" (el autor)
        c("esperar paquete=BOARD plazo=5000")
        c('decir ".adena 300"')
        c("tecla esc")
        c("esperar frames=5")
        comprobar("tablon" not in c("ventanas")[0], "Esc no cerró el tablón")
        c('decir "/mail"')
        c("esperar ventana=correo")
        p.captura(c, "correo")
        c("tecla esc")


correr(prueba)
