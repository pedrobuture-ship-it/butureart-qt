#!/usr/bin/env python3
"""Caneta virtual (uinput) para testar pressão/tablet sem a mesa física.

Uso: virtual_pen.py <largura_tela> <altura_tela> stroke x0 y0 x1 y1 [passos] [p0] [p1] [botao]
Várias ações podem ser encadeadas com `--` entre elas. Coordenadas em pixels da tela.
O dispositivo cobre a tela inteira (o Hyprland mapeia a mesa para a saída toda por padrão).
"""
import ctypes, fcntl, os, struct, sys, time

EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
ABS_X, ABS_Y, ABS_PRESSURE = 0, 1, 0x18
BTN_TOOL_PEN, BTN_TOUCH, BTN_STYLUS, BTN_STYLUS2 = 0x140, 0x14A, 0x14B, 0x14C
PMAX = 8191
SCALE = 10

def ioc(n): return n

UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 0x40045564, 0x40045565, 0x40045567
UI_DEV_SETUP, UI_ABS_SETUP, UI_DEV_CREATE, UI_DEV_DESTROY = 0x405C5503, 0x401C5504, 0x5501, 0x5502

class Pen:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
        for e in (EV_KEY, EV_ABS, EV_SYN):
            fcntl.ioctl(self.fd, UI_SET_EVBIT, e)
        for k in (BTN_TOOL_PEN, BTN_TOUCH, BTN_STYLUS, BTN_STYLUS2):
            fcntl.ioctl(self.fd, UI_SET_KEYBIT, k)
        for a in (ABS_X, ABS_Y, ABS_PRESSURE):
            fcntl.ioctl(self.fd, UI_SET_ABSBIT, a)
        for code, mx, res in ((ABS_X, w * SCALE, 100), (ABS_Y, h * SCALE, 100), (ABS_PRESSURE, PMAX, 0)):
            fcntl.ioctl(self.fd, UI_ABS_SETUP, struct.pack("H2xiiiiii", code, 0, 0, mx, 0, 0, res))
        name = b"ButureArt virtual pen".ljust(80, b"\0")
        fcntl.ioctl(self.fd, UI_DEV_SETUP, struct.pack("HHHH80sI", 3, 0x56A, 0x37B, 1, name, 0))
        fcntl.ioctl(self.fd, UI_DEV_CREATE)
        time.sleep(1.2)  # dá tempo ao compositor de enxergar o dispositivo

    def ev(self, t, c, v):
        os.write(self.fd, struct.pack("llHHi", 0, 0, t, c, v))

    def sync(self): self.ev(EV_SYN, 0, 0)

    def move(self, x, y, p=0):
        self.ev(EV_ABS, ABS_X, int(x * SCALE)); self.ev(EV_ABS, ABS_Y, int(y * SCALE))
        self.ev(EV_ABS, ABS_PRESSURE, int(p * PMAX)); self.sync()

    def stroke(self, x0, y0, x1, y1, steps=60, p0=0.05, p1=1.0, button=0):
        self.move(x0, y0, 0); self.ev(EV_KEY, BTN_TOOL_PEN, 1); self.sync(); time.sleep(0.05)
        if button: self.ev(EV_KEY, BTN_STYLUS if button == 1 else BTN_STYLUS2, 1)
        self.ev(EV_KEY, BTN_TOUCH, 1); self.move(x0, y0, p0)
        for i in range(1, steps + 1):
            f = i / steps
            self.move(x0 + (x1 - x0) * f, y0 + (y1 - y0) * f, p0 + (p1 - p0) * f)
            time.sleep(0.008)
        self.ev(EV_KEY, BTN_TOUCH, 0); self.move(x1, y1, 0)
        if button: self.ev(EV_KEY, BTN_STYLUS if button == 1 else BTN_STYLUS2, 0)
        self.ev(EV_KEY, BTN_TOOL_PEN, 0); self.sync()

    def flicks(self, x, y, n, length, steps=6, gap=0.03):
        """Toques rápidos (cílios/pelos): a caneta fica perto da mesa e encosta n vezes, ~steps×8 ms cada."""
        self.move(x, y, 0); self.ev(EV_KEY, BTN_TOOL_PEN, 1); self.sync(); time.sleep(0.05)
        for k in range(n):
            x0 = x + k * 22
            self.move(x0, y, 0); time.sleep(gap)
            self.ev(EV_KEY, BTN_TOUCH, 1); self.move(x0, y, 0.15)
            for i in range(1, steps + 1):
                f = i / steps
                p = 0.15 + 0.75 * (1 - abs(2 * f - 1))  # sobe e desce (traço afinando nas pontas)
                self.move(x0 + length * 0.25 * f, y - length * f, max(0.05, p))
                time.sleep(0.008)
            self.ev(EV_KEY, BTN_TOUCH, 0); self.move(x0 + length * 0.25, y - length, 0)
            time.sleep(gap)
        self.ev(EV_KEY, BTN_TOOL_PEN, 0); self.sync()

    def hover(self, x, y, secs):
        """Caneta perto da mesa (sem encostar), parada em (x, y), por `secs` segundos."""
        self.move(x, y, 0); self.ev(EV_KEY, BTN_TOOL_PEN, 1); self.sync()
        t = time.time()
        while time.time() - t < secs:
            self.move(x + 0.3 * ((int((time.time() - t) * 50)) % 2), y, 0)
            time.sleep(0.02)
        self.ev(EV_KEY, BTN_TOOL_PEN, 0); self.sync()

    def close(self):
        time.sleep(0.2)
        fcntl.ioctl(self.fd, UI_DEV_DESTROY); os.close(self.fd)

def main():
    w, h = int(sys.argv[1]), int(sys.argv[2])
    acts, cur = [], []
    for a in sys.argv[3:]:
        if a == "--": acts.append(cur); cur = []
        else: cur.append(a)
    if cur: acts.append(cur)
    pen = Pen(w, h)
    try:
        for a in acts:
            if a[0] == "stroke":
                n = [float(v) for v in a[1:]]
                x0, y0, x1, y1 = n[:4]
                steps = int(n[4]) if len(n) > 4 else 60
                p0 = n[5] if len(n) > 5 else 0.05
                p1 = n[6] if len(n) > 6 else 1.0
                btn = int(n[7]) if len(n) > 7 else 0
                pen.stroke(x0, y0, x1, y1, steps, p0, p1, btn)
            elif a[0] == "flicks":
                pen.flicks(float(a[1]), float(a[2]), int(a[3]), float(a[4]))
            elif a[0] == "hover":
                pen.hover(float(a[1]), float(a[2]), float(a[3]))
            elif a[0] == "sleep":
                time.sleep(float(a[1]))
    finally:
        pen.close()

if __name__ == "__main__":
    main()
