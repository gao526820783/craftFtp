import ctypes, time, sys
from ctypes import wintypes

user32 = ctypes.windll.user32
WM_SETTEXT = 0x000C
WM_COMMAND = 0x0111
IDC_QUICKCONN = 3001

def find_main():
    return user32.FindWindowA(b"CraftFtpMain", None)

def fbyid(hwnd, cid):
    r = []
    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(c, l):
        if user32.GetDlgCtrlID(c) == cid:
            r.append(c)
        return True
    user32.EnumChildWindows(hwnd, cb, None)
    return r[0] if r else None

def settext(child, s):
    user32.SendMessageA(child, WM_SETTEXT, 0, s)  # s as bytes -> ctypes auto converts

hostport = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1:2121"
hwnd = find_main()
print("hwnd=", hwnd)
host = fbyid(hwnd, 2007); user = fbyid(hwnd, 2006); passwd = fbyid(hwnd, 2005)
settext(host, hostport.encode('latin1'))
settext(user, b"test")
settext(passwd, b"test123")
time.sleep(0.3)
user32.SendMessageA(hwnd, WM_COMMAND, IDC_QUICKCONN, 0)
print("quickconn sent", time.strftime('%H:%M:%S'))
