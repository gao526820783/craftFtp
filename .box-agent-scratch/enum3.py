import ctypes
from ctypes import wintypes
u32 = ctypes.windll.user32
res=[]
@ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(h,l):
    pid=wintypes.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(pid))
    c=ctypes.create_string_buffer(128); u32.GetClassNameA(h,c,128)
    t=ctypes.create_unicode_buffer(256); u32.GetWindowTextW(h,t,256)
    if c.value.startswith(b"CraftFtp") or b"CraftFtp" in t.value or (pid.value and pid.value==7540):
        res.append((pid.value,h,c.value,bool(u32.IsWindowVisible(h)),t.value))
    return True
u32.EnumWindows(cb,0)
for r in res: print(r)
print("count",len(res))
