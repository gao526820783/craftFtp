"""Stability probe: launch, click the bottom tabs using client-area coordinates,
poll the process after each step, and dump the tab strip so we know which tab is active."""
import ctypes, subprocess, sys, time, os
from ctypes import wintypes
from PIL import ImageGrab
import numpy as np

u32 = ctypes.windll.user32
u32.SetProcessDPIAware()
g32 = ctypes.windll.gdi32

APP = r"D:\craftFtp\craftFtp.exe"
WD = r"D:\craftFtp"
OUT = r"D:\craftFtp\.box-agent-scratch"

p = subprocess.Popen([APP], cwd=WD)
time.sleep(3.0)


def cls_of(h):
    c = ctypes.create_string_buffer(128)
    u32.GetClassNameA(h, c, 128)
    return c.value


def rect_of(h):
    rc = (ctypes.c_long * 4)()
    u32.GetWindowRect(h, rc)
    return rc[0], rc[1], rc[2], rc[3]


def children(h):
    out = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(k, l):
        out.append(k)
        return True

    u32.EnumChildWindows(h, cb, 0)
    return out


main = None
for _ in range(24):
    found = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(h, l):
        pid = wintypes.DWORD()
        u32.GetWindowThreadProcessId(h, ctypes.byref(pid))
        if pid.value == p.pid and cls_of(h) == b"CraftFtpMain" and u32.IsWindowVisible(h):
            found.append(h)
        return True

    u32.EnumWindows(cb, 0)
    if found:
        main = found[0]
        break
    time.sleep(0.5)

print("main", main, "alive", p.poll() is None)
u32.MoveWindow(main, 120, 80, 1200, 800, True)
time.sleep(1.2)
u32.SetForegroundWindow(main)
time.sleep(1.0)

tab = None
for h in children(main):
    if cls_of(h) == b"SysTabControl32":
        tab = h
        break
print("tab", tab, "rect", rect_of(tab))


def click(x, y):
    u32.SetCursorPos(x, y)
    time.sleep(0.15)
    u32.mouse_event(2, 0, 0, 0, 0)
    time.sleep(0.05)
    u32.mouse_event(4, 0, 0, 0, 0)
    time.sleep(0.6)


def report(tag):
    print(f"--- {tag}: alive={p.poll() is None} mainRect={rect_of(main)}")
    if p.poll() is not None:
        return
    wl, wt, wr, wb = rect_of(main)
    if wr - wl <= 0 or wb - wt <= 0:
        print("   empty rect")
        return
    img = ImageGrab.grab(bbox=(wl, wt, wr, wb), all_screens=True)
    img.save(os.path.join(OUT, f"stab_{tag}.png"))
    print("   saved", f"stab_{tag}.png")


report("00_start")

if tab:
    tx0, ty0, tx1, ty1 = rect_of(tab)
    print("tab strip y", ty0, "height", ty1 - ty0)
    # tab strip is the top 22px; first tab begins at x+4, width ~ text+30
    click(tx0 + 60, ty0 + 11)   # try the second tab center-ish
    report("01_click1")
    click(tx0 + 30, ty0 + 11)
    report("02_click2")
    click(tx0 + 60, ty0 + 11)
    report("03_click3")

report("04_final")
print("exit code:", p.poll())
if p.poll() is None:
    p.terminate()
