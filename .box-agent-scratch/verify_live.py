"""Launch craftFtp, capture the real composited screen before and after mouse hover.
If the fix works, both images must already show the queue list on first paint."""
import ctypes, subprocess, sys, time, os
from ctypes import wintypes
from PIL import ImageGrab

u32 = ctypes.windll.user32
u32.SetProcessDPIAware()

app = r"D:\craftFtp\craftFtp.exe"
wd = r"D:\craftFtp"
outdir = r"D:\craftFtp\.box-agent-scratch"

p = subprocess.Popen([app], cwd=wd)
time.sleep(3.0)


def find_main(pid):
    found = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(h, l):
        q = wintypes.DWORD()
        u32.GetWindowThreadProcessId(h, ctypes.byref(q))
        if q.value == pid:
            c = ctypes.create_string_buffer(128)
            u32.GetClassNameA(h, c, 128)
            if c.value == b"CraftFtpMain" and u32.IsWindowVisible(h):
                found.append(h)
        return True

    u32.EnumWindows(cb, 0)
    return found[0] if found else None


hwnd = None
for _ in range(20):
    hwnd = find_main(p.pid)
    if hwnd:
        break
    time.sleep(0.5)

if not hwnd:
    print("WINDOW NOT FOUND")
    p.terminate()
    sys.exit(2)

u32.MoveWindow(hwnd, 120, 80, 1200, 800, True)
time.sleep(1.0)
u32.SetForegroundWindow(hwnd)
time.sleep(1.5)

rc = (ctypes.c_long * 4)()
u32.GetWindowRect(hwnd, rc)
l, t, r, b = rc[0], rc[1], rc[2], rc[3]
print("rect", l, t, r, b)

# keep the cursor far from the app so nothing is hovered on first capture
u32.SetCursorPos(20, 20)
time.sleep(0.9)
img = ImageGrab.grab(bbox=(l, t, r, b), all_screens=True)
p1 = os.path.join(outdir, "live_fresh.png")
img.save(p1)
print("saved", p1, img.size)

# hover the bottom queue region
cx = l + int((r - l) * 0.35)
cy = t + int((b - t) * 0.92)
u32.SetCursorPos(cx, cy)
time.sleep(0.2)
u32.SetCursorPos(cx + 6, cy)
time.sleep(0.9)
img2 = ImageGrab.grab(bbox=(l, t, r, b), all_screens=True)
p2 = os.path.join(outdir, "live_hover.png")
img2.save(p2)
print("saved", p2, "hover at", cx, cy)

p.terminate()
try:
    p.wait(timeout=5)
except Exception:
    p.kill()
print("done")
