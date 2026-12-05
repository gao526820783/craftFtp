"""Verify no blank/unpainted regions in the queue list + header and the two file
lists after: first show, tab switch to log & back, and two window resizes.
Reports the fraction of parent-face gray (240,240,240) pixels inside each child rect,
plus the count of painted header text pixels."""
import ctypes, subprocess, sys, time, os
from ctypes import wintypes
from PIL import ImageGrab
import numpy as np

u32 = ctypes.windll.user32
u32.SetProcessDPIAware()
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

if not main:
    print("NO MAIN")
    sys.exit(2)

u32.MoveWindow(main, 100, 60, 1200, 800, True)
time.sleep(1.2)
u32.SetForegroundWindow(main)
time.sleep(1.0)

tab = None
lists = []
for h in children(main):
    c = cls_of(h)
    if c == b"SysTabControl32":
        tab = h
    if c == b"SysListView32":
        lists.append(h)

queue = None
for h in lists:
    if tab and u32.GetParent(h) == tab:
        queue = h

print("tab", tab, "lists", lists, "queue", queue)


def grab():
    wl, wt, wr, wb = rect_of(main)
    if wr - wl < 10 or wb - wt < 10:
        return None, (wl, wt, wr, wb)
    img = ImageGrab.grab(bbox=(wl, wt, wr, wb), all_screens=True)
    return np.array(img.convert("RGB")), (wl, wt, wr, wb)


def check(tag):
    u32.SetCursorPos(10, 10)
    time.sleep(0.8)
    a, base = grab()
    if a is None:
        print(f"[{tag}] bad rect {base}")
        return
    print(f"[{tag}] window={base[2]-base[0]}x{base[3]-base[1]}  shape={a.shape[1]}x{a.shape[0]}")
    for name, h in (("queue", queue), ("loc", lists[0] if lists else None),
                    ("rem", lists[1] if len(lists) > 1 else None)):
        if not h:
            continue
        x0, y0, x1, y1 = rect_of(h)
        ox, oy = x0 - base[0], y0 - base[1]
        sub = a[max(0, oy):oy + (y1 - y0), max(0, ox):ox + (x1 - x0)]
        if sub.size == 0:
            print(f"   {name}: empty slice")
            continue
        tot = sub.shape[0] * sub.shape[1]
        gray = int(np.all(sub == [240, 240, 240], -1).sum())
        white = int(np.all(sub >= 250, -1).sum())
        dark = int(np.all(sub <= [120, 120, 120], -1).sum())
        print(f"   {name}: {sub.shape[1]}x{sub.shape[0]} gray240={gray/tot*100:.1f}% "
              f"white={white/tot*100:.1f}% dark={dark}px")
    ImageGrab.grab(bbox=base, all_screens=True).save(os.path.join(OUT, f"fin_{tag}.png"))


def click(x, y):
    u32.SetCursorPos(x, y)
    time.sleep(0.2)
    u32.mouse_event(2, 0, 0, 0, 0)
    time.sleep(0.05)
    u32.mouse_event(4, 0, 0, 0, 0)
    time.sleep(0.8)


check("a_first")

if tab:
    tx0, ty0, tx1, ty1 = rect_of(tab)
    click(tx0 + 95, ty0 + 11)     # 日志 tab
    check("b_log")
    click(tx0 + 30, ty0 + 11)     # 传输 tab
    check("c_back")

u32.MoveWindow(main, 100, 60, 940, 640, True)
time.sleep(1.2)
check("d_small")

u32.MoveWindow(main, 100, 60, 1320, 900, True)
time.sleep(1.2)
check("e_large")

if queue:
    x0, y0, x1, y1 = rect_of(queue)
    click((x0 + x1) // 2, y0 + 14)   # click the queue header (sorting)
    check("f_afterheaderclick")

print("alive:", p.poll() is None)
p.terminate()
try:
    p.wait(timeout=5)
except Exception:
    p.kill()
print("done")
