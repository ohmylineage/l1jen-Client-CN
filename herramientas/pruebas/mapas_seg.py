#!/usr/bin/env python3
"""在线测试：只存在于旧格式（.seg）的地图分段。

    herramientas/pruebas/mapas_seg.py <测试用 settings.ini> [截图目录]

Charla（GM）用 .move 去混沌神殿（4 号地图，32885 32652；那里只有 80017ffe.seg）和古鲁丁洞穴北侧，
各截一张图，再回到原来所在的地方。以前这些地方是黑的。
"""
from comun import Prueba, comprobar, correr, estado, mover

LUGARES = [("chaotic_temple", 4, 32885, 32652), ("gludio_cueva", 4, 32728, 32925), ("gludio_cueva_norte", 4, 32740, 32880)]


def prueba():
    with Prueba() as p:
        c = p.entrar("Charla")
        for nombre, mapa, x, y in LUGARES:
            mover(c, mapa, x, y)
            c("esperar frames=60")  # que el hilo cargue los segmentos de alrededor
            comprobar(estado(c).get("mapa") == str(mapa), "no llegó al mapa %d" % mapa)
            p.captura(c, "mapa_" + nombre)


correr(prueba)
