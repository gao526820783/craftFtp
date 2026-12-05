import ctypes, subprocess, sys, time
from ctypes import wintypes
u32 = ctypes.windll.user32
app = r"D:\craftFtp\craftFtp.exe"
wd = r"D:\craftFtp"
p = subprocess.Popen([app], cwd=wd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
time.sleep(3)
print("poll:", p.poll())
res = []
@ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(h, l):
    pid = wintypes.DWORD()
    u32.GetWindowThreadProcessId(h, ctypes.byref(pid))
    if pid.value == p.pid:
        c = ctypes.create_string_buffer(128); u32.GetClassNameA(h, c, 128)
        t = ctypes.create_unicode_buffer(256); u32.GetWindowTextW(h, t, 256)
        res.append((h, c.value, bool(u32.IsWindowVisible(h)), t.value))
    return True
u32.EnumWindows(cb, 0)
print("windows for pid", p.pid, res)
if p.poll() is not None:
    o, e = p.communicate()
    print("STDOUT", o[:400])
    print("STDERR", e[:400])
    print("exit code", p.returncode)
else:
    p.terminate()
