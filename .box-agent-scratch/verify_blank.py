"""Capture the live CraftFtp window from the screen (not PrintWindow) so a
'blank until hovered' bug shows up. Optionally hover the bottom queue area."""
import ctypes, struct, sys, time
from ctypes import windll, byref, sizeof
from PIL import Image, ImageGrab

user32 = windll.user32
gdi32 = windll.gdi32
user32.SetProcessDPIAware()

hwnd = user32.FindWindowA(b"CraftFtpMain", None)
if not hwnd:
    print("WINDOW NOT FOUND")
    sys.exit(1)

rc = (ctypes.c_long * 4)()
user32.GetWindowRect(hwnd, rc)
l, t, r, b = rc[0], rc[1], rc[2], rc[3]
w, h = r - l, b - t
print("window rect", l, t, w, h)

# bring to front without moving
user32.SetForegroundWindow(hwnd)
time.sleep(0.6)

mode = sys.argv[1] if len(sys.argv) > 1 else "fresh"
if mode == "hover":
    # move the mouse into the bottom queue list area (bottom tab, left half)
    px = l + int(w * 0.35)
    py = t + int(h * 0.93)
    user32.SetCursorPos(px, py)
    time.sleep(0.2)
    user32.SetCursorPos(px + 4, py)
    time.sleep(0.5)
    print("hovered at", px, py)

img = ImageGrab.grab(bbox=(l, t, r, b), all_screens=True)
out = rf"D:\craftFtp\.box-agent-scratch\live_{mode}.png"
img.save(out)
print("saved", out, img.size)
print("hwnd_bottom_part(px):", w, h)
