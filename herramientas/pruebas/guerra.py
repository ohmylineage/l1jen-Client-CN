#!/usr/bin/env python3
"""双客户端的在线测试：血盟战争。会修改服务端（结束时重启）。

    herramientas/pruebas/guerra.py <测试用 settings.ini> [截图目录]

Prueba（王子）临时拿到 GM 权限，升到 30 级，退出 Prueberos 并自建“Rivales”；向 Prueberos 宣战
（盟主 Charla 接受），随后投降（Charla 也接受）。最后停服，还原 Prueba、Charla 和各血盟
（Rivales 被删掉）并重新启动。
"""
import servidor
from comun import Prueba, correr


def responder_preguntas(c):
    """Sí a las preguntas que vengan (dejar el clan pregunta dos veces)."""
    while True:
        try:
            c("esperar ventana=pregunta plazo=2000")
        except Exception:
            return
        c("responder si")
        c("esperar frames=5")


def prueba():
    respaldo = servidor.respaldar(["Charla", "Prueba"])
    servidor.sql("UPDATE characters SET access_level = 200 WHERE name = 'Prueba'")  # para .level y .adena
    try:
        with Prueba() as p:
            prueba_ = p.entrar("Prueba", volver=False)  # se restaura con la base
            prueba_('decir ".level 30"')
            prueba_('decir ".adena 30000"')  # fundar un clan cuesta 30000
            prueba_("esperar ms=1000")
            prueba_('decir "/leaveclan"')
            responder_preguntas(prueba_)
            prueba_('decir "/clan Rivales"')
            prueba_('esperar chat=Rivales plazo=5000')
            charla = p.entrar("Charla", volver=False)
            prueba_('decir "/war Prueberos"')
            # 没有城堡介入时，对方血盟的盟主必须接受宣战。
            charla("esperar ventana=pregunta")
            p.captura(charla, "guerra_pregunta")
            charla("responder si")
            charla('esperar chat="declared war" plazo=5000')
            prueba_('esperar chat="declared war" plazo=5000')
            p.captura(prueba_, "guerra_declarada")
            p.captura(charla, "guerra_aviso")
            prueba_('decir "/surrender Prueberos"')
            charla("esperar ventana=pregunta")  # la rendición también se acepta
            charla("responder si")
            charla('esperar chat=surrendered plazo=5000')
            p.captura(charla, "guerra_rendicion")
    finally:
        print("正在还原服务端……")
        servidor.detener()
        servidor.sql(respaldo)
        servidor.arrancar()


correr(prueba)
