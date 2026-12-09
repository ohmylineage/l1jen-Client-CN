#!/usr/bin/env python3
"""在线测试：登录（交付项 1 与 2，登录界面里的服务器选择）。

    herramientas/pruebas/login.py <测试用 settings.ini> [截图目录]

服务器菜单用 Esc 打开和关闭；密码错误会带着原因退回；正确则进入角色选择，再用 Charla 进入游戏。
"""
from comun import ErrorControl, Fallo, Prueba, comprobar, correr, estado


def prueba():
    with Prueba() as p:
        c = p.cliente()
        e = estado(c)
        comprobar(e["pantalla"] == "login", "no arrancó en el login")
        # 下拉框：简易界面里是 "Server" 那一行；原版界面里在输入框上方。
        c("clic 350 243" if e["ui"] == "simple" else "clic 540 287")
        c("esperar ventana=menu-servidores plazo=2000")
        p.captura(c, "login_menu")
        c("tecla esc")
        c("esperar frames=5")
        comprobar("menu-servidores" not in c("ventanas")[0], "Esc no cerró el menú")
        comprobar(estado(c)["pantalla"] == "login", "Esc con el menú abierto salió del login")
        try:
            c("login prueba2 claveequivocada")
            raise Fallo("una clave mala entró")
        except ErrorControl as motivo:
            print("clave mala:", motivo)
        c("login prueba2 prueba2")
        comprobar(estado(c)["pantalla"] == "personajes", "no llegó a la selección de personajes")
        p.captura(c, "login_personajes")
        c("personaje Charla")
        e = estado(c)
        comprobar(e["pantalla"] == "juego" and e["personaje"] == "Charla", "no entró con Charla")
        p.captura(c, "login_juego")


correr(prueba)
