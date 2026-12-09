#!/usr/bin/env python3
"""在线测试：肯特攻城与侍从官。会修改并重启服务端。

    herramientas/pruebas/castillos.py <测试用 settings.ini> [截图目录]

用 servidor_local/pruebas/asedio_kent.sql 重启服务端（攻城立即开始，塔和城门血量很低）。
Charla（GM，Prueberos 盟主）打掉塔、取得王冠，成为肯特之主后使用侍从官：把税率设成 20%、
存入 1000、查看下次攻城日期。最后停服，全部还原（restaurar.sql 加上 Charla，包含箭和 adena），
再重新启动。
"""
import time

import servidor
from comun import Fallo, Prueba, comprobar, correr, estado, mover, objetos

TORRE, CORONA = "#1672", "#1482"
JUNTO_A_LA_TORRE = (4, 33137, 32771)
JUNTO_A_LA_CORONA = (4, 33139, 32769)  # a una celda: la corona se toma de cerca
CHAMBELAN = (15, 32738, 32785)


def hay(c, gfx, vivo=True):
    return any(o.get("gfx") == gfx[1:] and (not vivo or "muerto" not in o) for o in objetos(c))


def prueba():
    respaldo = servidor.respaldar(["Charla"])
    servidor.reiniciar_con("asedio_kent.sql")
    try:
        with Prueba() as p:
            c = p.entrar("Charla", volver=False)  # se restaura con la base
            comprobar("1" in estado(c)["asedios"].split(","), "no hay asedio en Kent")
            mover(c, *JUNTO_A_LA_TORRE)
            p.captura(c, "asedio_torre")
            c("atacar " + TORRE)
            for _ in range(120):  # la torre (300 de vida) cae y aparece la corona
                if hay(c, CORONA):
                    break
                c("esperar ms=1000")
            else:
                raise Fallo("la torre no cayó en 2 minutos")
            c("parar")
            p.captura(c, "asedio_corona")
            mover(c, *JUNTO_A_LA_CORONA)
            c("atacar " + CORONA)
            for _ in range(20):
                if estado(c).get("senor") == "1":
                    break
                c("esperar ms=500")
            else:
                raise Fallo("Charla no quedó como señora de Kent")
            c("parar")
            p.captura(c, "asedio_tomado")
            # 侍从官。
            mover(c, *CHAMBELAN)
            c("hablar Ishmael")
            c("esperar html=ishmael1")
            c("accion tax")
            c("esperar ventana=cantidad")
            p.captura(c, "castillo_impuesto")
            c("cantidad 20")
            c("esperar ms=1000")
            comprobar(servidor.sql("SELECT tax_rate FROM castles WHERE id = 1").strip() == "20", "el impuesto no quedó en 20")
            antes = int(servidor.sql("SELECT public_money FROM castles WHERE id = 1"))
            c("hablar Ishmael")
            c("esperar html=ishmael1")
            c("accion cdeposit")
            c("esperar ventana=cantidad")
            c("cantidad 1000")
            c("esperar ms=1000")
            despues = int(servidor.sql("SELECT public_money FROM castles WHERE id = 1"))
            comprobar(despues == antes + 1000, "el depósito no llegó a los fondos (%d -> %d)" % (antes, despues))
            c("hablar Ishmael")
            c("esperar html=ishmael1")
            c("accion asktime")
            c('esperar chat="Next siege"')
            p.captura(c, "castillo_fecha")
    finally:
        print("正在还原服务端……")
        servidor.detener()
        servidor.sql_archivo("restaurar.sql")
        servidor.sql(respaldo)
        servidor.arrancar()


correr(prueba)
