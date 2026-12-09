#!/usr/bin/env python3
"""双客户端的在线测试：组队与交易（交付项 9）。

    herramientas/pruebas/social.py <测试用 settings.ini> [截图目录]

Charla（GM）走到 Prueba 旁边（2005 号地图），邀请她组队，Prueba 接受；随后 Prueba 退队。
接着 Prueba 发起交易，Charla 接受后 Prueba 取消（双方都没拿到东西）。Charla 回到原位。
"""
from comun import Prueba, comprobar, correr, mover, posicion


def prueba():
    with Prueba() as p:
        prueba_ = p.entrar("Prueba", volver=False)  # 不是 GM：不会移动
        charla = p.entrar("Charla")
        mapa, x, y = posicion(prueba_)
        mover(charla, mapa, x + 1, y)  # al este de Prueba
        charla("girar 6")  # mirándose: Prueba al este (2), Charla al oeste (6)
        prueba_("girar 2")
        charla("esperar frames=30")
        # 组队。
        charla('decir "/invite Prueba"')
        prueba_("esperar ventana=pregunta")
        prueba_("responder si")
        charla("esperar paquete=PACKETBOX plazo=5000")
        charla("esperar frames=20")
        miembros = charla("grupo")
        print("grupo de Charla:", miembros)
        comprobar(any("Prueba" in m for m in miembros), "Prueba no aparece en el grupo de Charla")
        p.captura(charla, "social_grupo")
        prueba_('decir "/leave"')
        for _ in range(20):  # de a dos, el grupo se disuelve: la lista queda vacía
            charla("esperar ms=250")
            if not charla("grupo"):
                break
        comprobar(not charla("grupo"), "队伍没有解散")
        # 交易，随后取消。
        prueba_('decir "/trade"')
        charla("esperar ventana=pregunta")
        charla("responder si")
        charla("esperar ventana=intercambio")
        prueba_("esperar ventana=intercambio")
        p.captura(charla, "social_intercambio")
        prueba_("cancelar-intercambio")
        charla("esperar paquete=TRADESTATUS plazo=5000")
        charla("esperar frames=5")
        comprobar("intercambio" not in charla("ventanas")[0], "交易没有关闭")


correr(prueba)
