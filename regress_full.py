import ctypes, time, sys, os, re, subprocess
from ctypes import wintypes

u = ctypes.windll.user32
WM_COMMAND = 0x0111
WM_CHAR = 0x0102
EM_SETSEL = 0x00B1
BM_CLICK = 0x00F5
LVM_GETITEMCOUNT = 0x1004
LVM_GETITEMTEXT = 0x102D
LVM_SETITEMSTATE = 0x102B
LVIS_SELECTED = 0x0002
LVIS_FOCUSED = 0x0001

ID_LOCAL_LIST = 2002
ID_REMOTE_LIST = 2003
ID_LOCAL_PATH = 2006
IDM_CONNECTDLG = 4054
IDM_UPLOAD = 4001
IDM_DOWNLOAD = 4002
IDM_MKDIR = 4005
IDM_REFRESH = 4006
IDM_EXEC = 4092

class LVITEMW(ctypes.Structure):
    _fields_ = [('mask', ctypes.c_uint), ('iItem', ctypes.c_int),
                ('iSubItem', ctypes.c_int), ('state', ctypes.c_uint),
                ('stateMask', ctypes.c_uint), ('pszText', ctypes.c_wchar_p),
                ('cchTextMax', ctypes.c_int), ('iImage', ctypes.c_int),
                ('lParam', ctypes.c_ssize_t), ('iIndent', ctypes.c_int),
                ('iGroupId', ctypes.c_int), ('cColumns', ctypes.c_uint),
                ('puColumns', ctypes.c_void_p), ('piColFmt', ctypes.c_void_p),
                ('iGroup', ctypes.c_int)]

smu = ctypes.WinDLL('user32.dll', use_last_error=True).SendMessageW
smu.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_size_t, ctypes.c_void_p]
smu.restype = ctypes.c_ssize_t

def find_main():
    return u.FindWindowA(b'CraftFtpMain', None)
def get_ctl(parent, cid):
    return u.GetDlgItem(parent, cid)
def list_count(lv):
    if not lv: return 0
    return smu(lv, LVM_GETITEMCOUNT, 0, 0)
def list_get_text(lv, row, col):
    if not lv: return ''
    buf = ctypes.create_unicode_buffer(512)
    it = LVITEMW(); it.mask = 1; it.iItem = row; it.iSubItem = col
    it.pszText = ctypes.cast(buf, ctypes.c_wchar_p); it.cchTextMax = 512
    smu(lv, LVM_GETITEMTEXT, row, ctypes.byref(it))
    return buf.value
def list_select(lv, row):
    if not lv: return
    it = LVITEMW(); it.mask = 0x0008; it.state = LVIS_SELECTED | LVIS_FOCUSED
    it.stateMask = LVIS_SELECTED | LVIS_FOCUSED; it.iItem = row
    smu(lv, LVM_SETITEMSTATE, row, ctypes.byref(it))
def list_find_row(lv, name):
    cnt = list_count(lv)
    for i in range(cnt):
        if list_get_text(lv, i, 0) == name:
            return i
    return -1
def list_names(lv):
    cnt = list_count(lv)
    return [list_get_text(lv, i, 0) for i in range(cnt)]
def set_field(hwnd, text):
    if not hwnd: return
    smu(hwnd, EM_SETSEL, 0, -1); time.sleep(0.03)
    for ch in text:
        u.SendMessageW(hwnd, WM_CHAR, ord(ch), 0x00010001); time.sleep(0.015)
    time.sleep(0.1)
def get_text_len(hwnd):
    if not hwnd: return 0
    return smu(hwnd, 0x000E, 0, 0)
def get_text(hwnd):
    if not hwnd: return ''
    ln = get_text_len(hwnd)
    buf = ctypes.create_unicode_buffer(ln + 2)
    smu(hwnd, 0x000D, ln + 1, ctypes.cast(buf, ctypes.c_void_p))
    return buf.value
def find_dlg():
    for t in ('连接 - craftFtp', 'Connect - craftFtp'):
        d = u.FindWindowW(None, t)
        if d: return d
    return None
def find_dlg_by_title(substr):
    # enumerate #32770 dialogs and match caption containing substr
    result = []
    EnumProc = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
    def cb(hwnd, lparam):
        cls = ctypes.create_unicode_buffer(64); u.GetClassNameW(hwnd, cls, 64)
        if cls.value == '#32770':
            cap = ctypes.create_unicode_buffer(128); u.GetWindowTextW(hwnd, cap, 128)
            if substr.lower() in cap.value.lower():
                result.append((hwnd, cap.value))
        return True
    u.EnumWindows(EnumProc(cb), 0)
    return result

def main():
    h = find_main()
    if not h:
        print("MAIN NOT FOUND"); return 1
    print("main", hex(h))

    # Set local dir explicitly to D:\craftFtp
    lp = get_ctl(h, ID_LOCAL_PATH)
    set_field(lp, r'D:\craftFtp')
    time.sleep(0.5)
    loc = get_ctl(h, ID_LOCAL_LIST)
    print("local after setdir:", list_names(loc))

    # ---- CONNECT ----
    d0 = find_dlg()
    if d0:
        u.PostMessageW(d0, WM_COMMAND, 2, 0); time.sleep(0.5)
    u.PostMessageW(h, WM_COMMAND, IDM_CONNECTDLG, 0)
    time.sleep(1.2)
    d = find_dlg()
    if not d:
        print("DIALOG NOT FOUND"); return 2
    set_field(get_ctl(d, 1001), '127.0.0.1')
    set_field(get_ctl(d, 1002), 'test')
    set_field(get_ctl(d, 1004), '2121')
    set_field(get_ctl(d, 1003), 'test123')
    time.sleep(0.2)
    u.SendMessageW(get_ctl(d, 1), BM_CLICK, 0, 0)
    time.sleep(4)
    rem = get_ctl(h, ID_REMOTE_LIST)
    rc = list_count(rem)
    print("[CONNECT] remote count", rc, list_names(rem))
    if rc < 1:
        print("CONNECT FAILED"); return 3
    print("CONNECT OK")

    # ---- UPLOAD ----
    upfile = 'regress_local_up.txt'
    row = list_find_row(loc, upfile)
    print("[UPLOAD] row", row)
    if row >= 0:
        list_select(loc, row); time.sleep(0.3)
        u.PostMessageW(h, WM_COMMAND, IDM_UPLOAD, 0)
        time.sleep(4)
    u.PostMessageW(h, WM_COMMAND, IDM_REFRESH, 0)
    time.sleep(2.5)
    rn = list_names(rem)
    print("[UPLOAD] remote after:", rn)
    ok_up = upfile in rn
    print("UPLOAD", "OK" if ok_up else "FAILED")
    # verify on server disk
    srv_path = os.path.join(r'D:\craftFtp\ftp_remote_root', upfile)
    print("UPLOAD server-file exists:", os.path.exists(srv_path))

    # ---- DOWNLOAD ----
    dlfile = 'readme.txt'
    drow = list_find_row(rem, dlfile)
    print("[DOWNLOAD] row", drow)
    dl_local = os.path.join(r'D:\craftFtp', 'regress_dl_' + dlfile)
    if os.path.exists(dl_local): os.remove(dl_local)
    if drow >= 0:
        list_select(rem, drow); time.sleep(0.3)
        u.PostMessageW(h, WM_COMMAND, IDM_DOWNLOAD, 0)
        time.sleep(4)
        print("[DOWNLOAD] local exists:", os.path.exists(dl_local), dl_local)

    # ---- MKDIR ----
    mkname = 'regress_dir'
    u.PostMessageW(h, WM_COMMAND, IDM_MKDIR, 0)
    time.sleep(1.5)
    # find input dialog (#32770) with edit id=100
    found = False
    for hwnd, cap in find_dlg_by_title(''):
        if get_ctl(hwnd, 100):
            set_field(get_ctl(hwnd, 100), mkname)
            time.sleep(0.2)
            u.PostMessageW(hwnd, WM_COMMAND, 1, 0)  # IDOK
            found = True
            print("[MKDIR] set", mkname, "in", hex(hwnd), cap)
            break
    if not found:
        print("[MKDIR] input dialog not found")
    time.sleep(2)
    u.PostMessageW(h, WM_COMMAND, IDM_REFRESH, 0)
    time.sleep(2.5)
    rn2 = list_names(rem)
    print("[MKDIR] remote after:", rn2, "OK" if mkname in rn2 else "FAILED")

    # ---- REMOTE EXEC ----
    u.PostMessageW(h, WM_COMMAND, IDM_EXEC, 0)
    time.sleep(1.5)
    ed = None
    for hwnd, cap in find_dlg_by_title('执行'):
        if get_ctl(hwnd, 3501):
            ed = hwnd; break
    if ed:
        print("[EXEC] dialog", hex(ed))
        set_field(get_ctl(ed, 3501), 'echo REGRESS_EXEC_OK')
        u.SendMessageW(get_ctl(ed, 3502), BM_CLICK, 0, 0)
        time.sleep(3)
        out = get_text(get_ctl(ed, 3503))
        print("[EXEC] output:", repr(out))
        print("EXEC", "OK" if 'REGRESS_EXEC_OK' in out else "FAILED")
        u.PostMessageW(ed, WM_COMMAND, 2, 0)
    else:
        print("[EXEC] dialog not found")

    return 0

if __name__ == '__main__':
    sys.exit(main())
