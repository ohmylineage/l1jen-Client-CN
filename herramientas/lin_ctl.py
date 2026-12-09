#!/usr/bin/env python3
"""客户端的实时控制通道（仅开发版本，LIN_CONTROL=ON）。

在终端里：
    lin_ctl.py <socket> estado            执行一条命令
    lin_ctl.py <socket>                   交互模式：一行一条命令（“ayuda”列出全部）

<socket> 是套接字文件路径，或走 TCP（Windows）时的 "tcp:<端口>" / "tcp:127.0.0.1:<端口>"。

作为模块用于写测试：
    from lin_ctl import Control
    c = Control.arrancar(config="/tmp/prueba.ini")   # 启动 build/debug/lineage
    c("login prueba2 prueba2")
    c("personaje Charla")
    print(c("estado"))
    c("captura /tmp/x.bmp")
    c.cerrar()

每条命令返回应答的各行（不含结尾的 "ok"），出错则抛出带原因的 ErrorControl。
协议见 src/app/control.cpp 和 docs/analisis/PLAN_CONTROL_VIVO.md。
"""
import os
import socket
import subprocess
import sys
import tempfile
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
BINARIO = os.path.join(AQUI, "..", "build", "debug", "lineage.exe" if os.name == "nt" else "lineage")


class ErrorControl(Exception):
    pass


def _conectar(ruta):
    """Socket conectado a `ruta`: un socket de archivo o "tcp:[127.0.0.1:]<puerto>"."""
    if ruta.startswith("tcp:"):
        puerto = int(ruta.rsplit(":", 1)[1])
        return socket.create_connection(("127.0.0.1", puerto), timeout=5)
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.connect(ruta)
    return s


def _puerto_libre():
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


class Control:
    lanzados = 0

    def __init__(self, ruta, proceso=None, sock=None):
        self.ruta = ruta
        self.proceso = proceso
        self.sock = sock or _conectar(ruta)
        self.resto = b""

    @classmethod
    def arrancar(cls, config, binario=BINARIO, plazo=30, entorno=None, registro=None, tcp=None):
        """Lanza el cliente con su propio settings.ini y socket, y se conecta. `registro`: archivo
        donde queda su salida (la traza de "traza on", por ejemplo). `tcp`: control por TCP en
        127.0.0.1 en lugar de un socket de archivo; por omisión solo en Windows, donde Python no
        tiene AF_UNIX."""
        cls.lanzados += 1  # varios clientes desde el mismo script: un socket cada uno
        if tcp is None:
            tcp = os.name == "nt"
        if tcp:
            ruta = "tcp:%d" % _puerto_libre()
        else:
            ruta = os.path.join(tempfile.gettempdir(), "lineage-control-py-%d-%d.sock" % (os.getpid(), cls.lanzados))
            if os.path.exists(ruta):
                os.unlink(ruta)
        env = dict(os.environ, LIN_CONFIG=config, LIN_CONTROL=ruta, **(entorno or {}))
        salida = open(registro, "w") if registro else subprocess.DEVNULL
        proceso = subprocess.Popen([binario], env=env, stdout=salida, stderr=subprocess.STDOUT)
        fin = time.time() + plazo
        while True:
            # TCP 下没有文件可查：一直重试连接，直到客户端开始监听。
            if tcp or os.path.exists(ruta):
                try:
                    return cls(ruta, proceso, _conectar(ruta))
                except OSError:
                    if not tcp:
                        raise
            if proceso.poll() is not None or time.time() > fin:
                raise ErrorControl("el cliente no abrió el control en %s" % ruta)
            time.sleep(0.1)

    def __call__(self, linea, plazo=60):
        """Manda un comando y devuelve las líneas de la respuesta."""
        self.sock.settimeout(plazo)
        self.sock.sendall(linea.encode("cp949", errors="replace") + b"\n")  # 客户端说的是 CP949
        lineas = []
        while True:
            while b"\n" not in self.resto:
                datos = self.sock.recv(4096)
                if not datos:
                    raise ErrorControl("el cliente cerró la conexión")
                self.resto += datos
            l, self.resto = self.resto.split(b"\n", 1)
            l = l.decode("cp949", errors="replace")
            if l == "ok" or l.startswith("error"):
                # 客户端一次只回应一个命令：若已经多到了东西，说明某个命令多回了一条，此后每条
                # 都会读到上一条的回复。这里丢掉多余的部分（连接随即恢复对齐）并给出提示。一个命令
                # 的两个 "ok" 是在同一次发送里出来的、一起到达；晚到的那种检测不到。
                if self.resto:
                    sobra, self.resto = self.resto, b""
                    raise ErrorControl("respuesta de más después de \"%s\": %r" % (linea, sobra[:80]))
                if l == "ok":
                    return lineas
                raise ErrorControl("%s (%s)" % (l[6:] or "error", linea))
            lineas.append(l)

    def cerrar(self):
        """Pide salir y espera al proceso (si lo lanzó esta clase)."""
        try:
            self("salir", plazo=5)
        except (ErrorControl, OSError):
            pass
        self.sock.close()
        if self.proceso:
            self.proceso.wait(timeout=15)


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    c = Control(sys.argv[1])
    lineas = [" ".join(sys.argv[2:])] if len(sys.argv) > 2 else None
    if lineas is None:
        try:
            while True:
                l = input("> ").strip()
                if not l:
                    continue
                try:
                    for r in c(l):
                        print(r)
                    print("ok")
                except ErrorControl as e:
                    print("错误：", e)
                if l == "salir":
                    return 0
        except EOFError:
            return 0
    try:
        for r in c(lineas[0]):
            print(r)
    except ErrorControl as e:
        print("错误：", e, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
