#!/usr/bin/env python3
"""在线测试：整理背包，以及按住 Shift 多选。

    herramientas/pruebas/inventario_orden.py <测试用 settings.ini> [截图目录]

Charla 打开背包，点 “Sort”（已装备的在前，再按用途和名称排），按住 Shift 点最后两件物品，
再把它们拖到第一格。排序只发生在客户端。
"""
from comun import Prueba, campos, comprobar, correr, ventana


def items(c):
    return [campos(l) for l in c("inventario")]


def celda(v, i):
    x, y = v[0], v[1]
    return x + 14 + (i % 6) * 36 + 17, y + 30 + (i // 6) * 36 + 17


def prueba():
    with Prueba() as p:
        c = p.entrar("Charla", volver=False)
        c("abrir inventario")
        c("esperar ventana=inventario")
        v = ventana(c, "inventario")
        antes = items(c)
        comprobar(len(antes) >= 4, "Charla tiene menos de 4 ítems")

        c("clic %d %d" % (v[0] + 184, v[1] + 293))  # Sort
        c("esperar frames=3")
        orden = items(c)
        comprobar(sorted(i["id"] for i in orden) == sorted(i["id"] for i in antes), "Sort perdió o agregó ítems")
        clave = [("equipado" not in i, int(i["uso"]), i["nombre"]) for i in orden]
        comprobar(clave == sorted(clave), "Sort no dejó equipado, uso y nombre en orden: %s" % clave)
        p.captura(c, "inventario_orden")

        # 按住 Shift 点第一页最后两个物品，再把其中一个拖到第 0 格。
        n = min(len(orden), 42)
        a, b = n - 2, n - 1
        c("shift on")
        c("clic %d %d" % celda(v, a))
        c("esperar frames=2")
        c("clic %d %d" % celda(v, b))
        c("esperar frames=2")
        c("shift off")
        p.captura(c, "inventario_seleccion")
        c("arrastrar %d %d %d %d" % (celda(v, b) + celda(v, 0)))
        c("esperar frames=30")  # arrastrar son 22 pasos de mouse, uno por frame
        despues = [i["id"] for i in items(c)]
        esperado = [orden[a]["id"], orden[b]["id"]] + [i["id"] for k, i in enumerate(orden) if k not in (a, b)]
        comprobar(despues == esperado, "la selección no quedó al principio:\n%s\n%s" % (despues, esperado))

        # 重启客户端（用同一份 settings.ini）：打开背包时顺序恢复原样。
        c.cerrar()
        p.clientes.clear()
        c = p.entrar("Charla", volver=False)
        c("abrir inventario")
        c("esperar ventana=inventario")
        c("esperar frames=3")
        comprobar([i["id"] for i in items(c)] == despues, "重启客户端后顺序变了")


correr(prueba)
