import ctypes, time, sys, os, re
from ctypes import wintypes

u = ctypes.windll.user32

WM_COMMAND = 0x0111
WM_CHAR = 0x0102
WM_CLOSE = 0x0010
EM_SETSEL = 0x00B1
BM_CLICK = 0x00F5
LVM_GETITEMCOUNT = 0x1004
LVM_GETITEMTEXT = 0x102D
LVM_SETITEMSTATE = 0x102B
LVIS_SELECTED = 0x0002
LVIS_FOCUSED = 0x0001

ID_LOCAL_LIST = 2002
ID_REMOTE_LIST = 2003
IDM_CONNECTDLG = 4054
IDM_UPLOAD = 4001
IDM_DOWNLOAD = 4002
IDM_MKDIR = 4005
IDM_DELETE = 4003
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
    it = LVITEMW()
    it.mask = 1
    it.iItem = row
    it.iSubItem = col
    it.pszText = ctypes.cast(buf, ctypes.c_wchar_p)
    it.cchTextMax = 512
    smu(lv, LVM_GETITEMTEXT, row, ctypes.byref(it))
    return buf.value

def list_select(lv, row):
    if not lv: return
    it = LVITEMW()
    it.mask = 0x0008
    it.state = LVIS_SELECTED | LVIS_FOCUSED
    it.stateMask = LVIS_SELECTED | LVIS_FOCUSED
    it.iItem = row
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
    smu(hwnd, EM_SETSEL, 0, -1)
    time.sleep(0.03)
    for ch in text:
        u.SendMessageW(hwnd, WM_CHAR, ord(ch), 0x00010001)
        time.sleep(0.015)
    time.sleep(0.1)

def get_text_len(hwnd):
    return smu(hwnd, 0x000E, 0, 0)

def find_dlg():
    for t in ('连接 - craftFtp', 'Connect - craftFtp'):
        d = u.FindWindowW(None, t)
        if d: return d
    return None

def click_ok(d):
    ok = get_ctl(d, 1)
    u.SendMessageW(ok, BM_CLICK, 0, 0)

def main():
    h = find_main()
    if not h:
        print("MAIN NOT FOUND"); return 1
    print("main", hex(h))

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
    click_ok(d)
    time.sleep(4)
    rem = get_ctl(h, ID_REMOTE_LIST)
    rc = list_count(rem)
    print("[CONNECT] remote count", rc, list_names(rem))
    if rc < 1:
        print("CONNECT FAILED"); return 3
    print("CONNECT OK")

    # ---- UPLOAD ----
    loc = get_ctl(h, ID_LOCAL_LIST)
    upfile = 'regress_local_up.txt'
    row = list_find_row(loc, upfile)
    print("[UPLOAD] row", row)
    if row < 0:
        print("upload file not found, local:", list_names(loc)); return 4
    list_select(loc, row)
    time.sleep(0.3)
    u.PostMessageW(h, WM_COMMAND, IDM_UPLOAD, 0)
    time.sleep(4)
    u.PostMessageW(h, WM_COMMAND, IDM_REFRESH, 0)
    time.sleep(2.5)
    rn = list_names(rem)
    print("[UPLOAD] remote after:", rn)
    print("UPLOAD", "OK" if upfile in rn else "FAILED")

    # ---- DOWNLOAD ----
    dlfile = 'readme.txt'
    drow = list_find_row(rem, dlfile)
    print("[DOWNLOAD] row", drow)
    if drow >= 0:
        list_select(rem, drow)
        time.sleep(0.3)
        u.PostMessageW(h, WM_COMMAND, IDM_DOWNLOAD, 0)
        time.sleep(4)
        localp = os.path.join(r'D:\craftFtp', dlfile)
        print("[DOWNLOAD] local exists", os.path.exists(localp), localp)
    else:
        print("[DOWNLOAD] remote file not found", rn)

    # ---- MKDIR ----
    u.PostMessageW(h, WM_COMMAND, IDM_MKDIR, 0)
    time.sleep(1.5)
    # the mkdir dialog appears; find its input and set it
    # (getInput uses a small dialog; we detect via EnumWindows)
    # Instead, use the remote list refresh to check
    u.PostMessageW(h, WM_COMMAND, IDM_REFRESH, 0)
    time.sleep(2.5)
    rn2 = list_names(rem)
    print("[MKDIR] remote after:", rn2)

    # ---- REMOTE EXEC ----
    u.PostMessageW(h, WM_COMMAND, IDM_EXEC, 0)
    time.sleep(1.5)
    # find exec dialog (dialog 109) - locate by title
    ed = None
    for t in ('执行命令 - craftFtp', 'Execute - craftFtp', 'Remote Command - craftFtp'):
        w = u.FindWindowW(None, t)
        if w:
            ed = w; break
    if ed:
        print("[EXEC] dialog", hex(ed))
        set_field(get_ctl(ed, 3501), 'echo REGRESS_EXEC_OK')
        runbtn = get_ctl(ed, 3502)
        u.SendMessageW(runbtn, BM_CLICK, 0, 0)
        time.sleep(2.5)
        # read output box 3503
        outlen = get_text_len(get_ctl(ed, 3503))
        print("[EXEC] output len", outlen)
        buf = ctypes.create_unicode_buffer(outlen + 2)
        smu(get_ctl(ed, 3503), 0x000D, outlen + 1, ctypes.cast(buf, ctypes.c_void_p))
        print("[EXEC] output:", repr(buf.value))
        u.PostMessageW(ed, WM_COMMAND, 2, 0)  # close
    else:
        print("[EXEC] dialog not found")

    return 0

if __name__ == '__main__':
    sys.exit(main())
