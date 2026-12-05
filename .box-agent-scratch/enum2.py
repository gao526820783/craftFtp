import ctypes
from ctypes import wintypes
u32 = ctypes.windll.user32
res=[]
@ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(h,l):
    pid=wintypes.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(pid))
    t=ctypes.create_unicode_buffer(256); u32.GetWindowTextW(h,t,256)
    c=ctypes.create_string_buffer(128); u32.GetClassNameA(h,c,128)
    if pid.value==7540: res.append((h,c.value,bool(u32.IsWindowVisible(h)),t.value))
    return True
u32.EnumWindows(cb,0)
print(res)
