"""Objective verification: check that the queue list view + header are painted
on first show and after tab switches / resizes, with no large unpainted (240,240,240)
blocks inside their rects."""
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


def descendants(hwnd):
    out = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(h, l):
        out.append(h)
        return True

    u32.EnumChildWindows(hwnd, cb, 0)
    return out


def cls_of(h):
    c = ctypes.create_string_buffer(128)
    u32.GetClassNameA(h, c, 128)
    return c.value


def rect_of(h):
    rc = (ctypes.c_long * 4)()
    u32.GetWindowRect(h, rc)
    return rc[0], rc[1], rc[2], rc[3]


# find main window of this pid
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
    print("NO MAIN WINDOW")
    p.terminate()
    sys.exit(2)

u32.MoveWindow(main, 120, 80, 1200, 800, True)
time.sleep(1.2)
u32.SetForegroundWindow(main)
time.sleep(1.2)

# locate tab control, the transfer listview, and its header
tab = None
lv = None
hdr = None
for h in descendants(main):
    c = cls_of(h)
    if c == b"SysTabControl32":
        tab = h
        for k in descendants(tab):
            if cls_of(k) == b"SysListView32":
                r = rect_of(k)
                if lv is None:
                    lv = k
        break
if lv:
    for k in descendants(lv):
        if cls_of(k) == b"SysHeader32":
            hdr = k

print("tab", tab, "lv", lv, "hdr", hdr)
print("tab rect", rect_of(tab) if tab else None)
print("lv rect", rect_of(lv) if lv else None)
print("hdr rect", rect_of(hdr) if hdr else None)


def stats(img_np, hwnd, label):
    x0, y0, x1, y1 = rect_of(hwnd)
    wl, wt, _, _ = rect_of(main)
    ox, oy = x0 - wl, y0 - wt
    sub = img_np[oy:oy + (y1 - y0), ox:ox + (x1 - x0)]
    if sub.size == 0:
        print(f"  {label}: empty")
        return
    gray = int(np.all(sub == [240, 240, 240], -1).sum())
    white = int(np.all(sub >= 250, -1).sum())
    print(f"  {label}: px={sub.shape[0]*sub.shape[1]} gray240={gray} white={white} "
          f"gray%={gray/sub.shape[0]/sub.shape[1]*100:.1f}")


def capture(tag):
    u32.SetCursorPos(20, 20)
    time.sleep(0.8)
    wl, wt, wr, wb = rect_of(main)
    img = ImageGrab.grab(bbox=(wl, wt, wr, wb), all_screens=True)
    path = os.path.join(OUT, f"chk_{tag}.png")
    img.save(path)
    a = np.array(img.convert("RGB"))
    print(f"[{tag}] saved {path}")
    if lv:
        stats(a, lv, "queue listview")
    if hdr:
        stats(a, hdr, "queue header")
    return a


capture("01_fresh")

# click the 日志 tab, then back to 传输, using real mouse clicks on the strip
if tab:
    tx0, ty0, tx1, ty1 = rect_of(tab)
    y = ty0 + 12
    u32.SetCursorPos(tx0 + 90, y)   # 日志 (second tab)
    time.sleep(0.2)
    ctypes.windll.user32.mouse_event(2, 0, 0, 0, 0)
    ctypes.windll.user32.mouse_event(4, 0, 0, 0, 0)
    time.sleep(1.0)
    capture("02_logtab")
    u32.SetCursorPos(tx0 + 34, y)   # 传输 (first tab)
    time.sleep(0.2)
    ctypes.windll.user32.mouse_event(2, 0, 0, 0, 0)
    ctypes.windll.user32.mouse_event(4, 0, 0, 0, 0)
    time.sleep(1.0)
    capture("03_backtotransfer")

# resize the window smaller then larger
u32.MoveWindow(main, 120, 80, 980, 660, True)
time.sleep(1.0)
capture("04_resized_small")
u32.MoveWindow(main, 120, 80, 1280, 860, True)
time.sleep(1.0)
capture("05_resized_large")

# hover the queue area
if lv:
    x0, y0, x1, y1 = rect_of(lv)
    u32.SetCursorPos((x0 + x1) // 2, (y0 + y1) // 2)
    time.sleep(0.2)
    u32.SetCursorPos((x0 + x1) // 2 + 8, (y0 + y1) // 2)
    time.sleep(0.9)
    capture("06_hovered")

p.terminate()
try:
    p.wait(timeout=5)
except Exception:
    p.kill()
print("done")
