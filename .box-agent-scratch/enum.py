import ctypes, sys
from ctypes import wintypes
u32 = ctypes.windll.user32
u32.EnumWindows.restype = wintypes.BOOL
res=[]
@ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(h,l):
    pid=wintypes.DWORD()
    u32.GetWindowThreadProcessId(h, ctypes.byref(pid))
    t=ctypes.create_unicode_buffer(256); u32.GetWindowTextW(h,t,256)
    c=ctypes.create_string_buffer(128); u32.GetClassNameA(h,c,128)
    if u32.IsWindowVisible(h) and t.value:
        res.append((h,pid.value,c.value,t.value))
    return True
u32.EnumWindows(cb,0)
for r in res: print(r)
