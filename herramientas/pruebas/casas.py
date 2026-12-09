#!/usr/bin/env python3
"""在线测试：血盟房屋（拍卖、地图、出价、管家）。会修改服务端。

    herramientas/pruebas/casas.py <测试用 settings.ini> [截图目录]

Charla（GM，Prueberos 盟主）先拿 100000 adena（.adena），对吉兰 1 号房屋出价，再用
servidor_local/pruebas/subasta_cerrar.sql 结束拍卖，Prueberos 得到那套房。接着通过管家（Emma）
给它命名、开门、查看税金。最后停服，把房屋、血盟和 Charla（含 adena）都还原，再重新启动。
"""
import time

import servidor
from comun import Fallo, Prueba, comprobar, correr, estado, mover

CASA = 262145  # Giran house 1: la primera de la lista de Giran
TABLON_GIRAN = (4, 33421, 32826)
MAYORDOMO = (4, 33373, 32658)  # a 2 celdas de Emma, frente a la puerta


def prueba():
    respaldo = servidor.respaldar(["Charla"])
    charla_id = servidor.sql("SELECT id FROM characters WHERE name = 'Charla'").strip()
    try:
        with Prueba() as p:
            c = p.entrar("Charla")
            c('decir ".adena 100000"')
            mover(c, *TABLON_GIRAN)
            c('hablar "Auction Board"')
            c("esperar ventana=subastas")
            p.captura(c, "casas_subastas")
            x0 = (int(estado(c)["vista"].split("x")[0]) - 420) // 2
            c("clic %d %d" % (x0 + 90, 50 + 44 + 7))  # la primera casa
            c("esperar html=agsel")
            c("accion map")
            c("esperar ventana=mapa-casa")
            p.captura(c, "casas_mapa")
            c("tecla esc")
            c("accion apply")
            c("esperar ventana=cantidad")
            c("cantidad 100000")
            c("esperar ms=1000")
            postor = servidor.sql("SELECT bidder_id FROM auction_houses WHERE house_id = %d" % CASA).strip()
            comprobar(postor == charla_id, "la puja no quedó registrada (postor %s)" % postor)
            # 结束拍卖：AuctionTimeController 每分钟检查一次。
            servidor.sql_archivo("subasta_cerrar.sql")
            for _ in range(90):
                if servidor.sql("SELECT house_id FROM clans WHERE name = 'Prueberos'").strip() == str(CASA):
                    break
                time.sleep(2)
            else:
                raise Fallo("拍卖没有落到 Prueberos 名下")
            # 管家。
            mover(c, *MAYORDOMO)
            c("hablar Emma")
            c("esperar html=agit")
            c("accion name")
            c("esperar ventana=pregunta")
            c('responder "Casa Prueba"')
            c("esperar ms=1000")
            nombre = servidor.sql("SELECT name FROM houses WHERE id = %d" % CASA).strip()
            comprobar(nombre == "Casa Prueba", "la casa no quedó con el nombre (%s)" % nombre)
            c("hablar Emma")
            c("esperar html=agit")
            c("accion open")
            c("esperar paquete=DOOR plazo=5000")
            c("esperar frames=20")
            p.captura(c, "casas_puerta")
            c("hablar Emma")
            c("esperar html=agit")
            c("accion pay")
            c("esperar html=agpay")
            p.captura(c, "casas_impuesto")
    finally:
        print("正在还原服务端……")
        servidor.detener()
        servidor.sql_archivo("restaurar.sql")
        servidor.sql(respaldo)
        servidor.arrancar()


correr(prueba)
