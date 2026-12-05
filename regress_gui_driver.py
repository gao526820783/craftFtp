#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""craftFtp GUI regression driver.

Drives the real craftFtp.exe window via Win32 messages (ctypes) against the
local FTP (pyftpdlib) and SFTP (paramiko) test servers. Covers: connect, list,
upload, download, mkdir, rename, delete, remote exec.
"""
import ctypes, sys, time, os
from ctypes import wintypes

u = ctypes.windll.user32
WM_SETTEXT = 0x000C
WM_COMMAND = 0x0111
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101
VK_RETURN = 0x0D

LVM_FIRST = 0x1000
LVM_GETITEMCOUNT = LVM_FIRST + 4
LVM_GETITEMTEXTW = LVM_FIRST + 115
LVM_SETITEMSTATE = LVM_FIRST + 43
LVM_GETNEXTITEM = LVM_FIRST + 12
LVM_SETITEM = LVM_FIRST + 6
LVIF_TEXT = 0x0001
LVIS_SELECTED = 0x0002
LVNI_SELECTED = 0x0002
LVNI_ALL = 0x0000

IDC_QC_CONNECT = 3101
IDC_QC_HOST = 3102
IDC_QC_USER = 3103
IDC_QC_PASS = 3104
IDC_QC_PROTO = 3105
ID_REMOTE_LIST = 2003
ID_LOCAL_LIST = 2002
ID_REMOTE_PATH = 2007
ID_LOG_EDIT = 2005

IDM_UPLOAD = 4001
IDM_DOWNLOAD = 4002
IDM_DELETE = 4003
IDM_RENAME = 4004
IDM_MKDIR = 4005
IDM_REFRESH = 4006
IDM_EXEC = 4092


class LVITEMW(ctypes.Structure):
    _fields_ = [
        ("mask", wintypes.UINT), ("iItem", ctypes.c_int), ("iSubItem", ctypes.c_int),
        ("state", wintypes.UINT), ("stateMask", wintypes.UINT), ("pszText", wintypes.LPWSTR),
        ("cchTextMax", ctypes.c_int), ("iImage", ctypes.c_int), ("lParam", wintypes.LPARAM),
        ("iIndent", ctypes.c_int), ("iGroupId", ctypes.c_int), ("cColumns", wintypes.UINT),
        ("puColumns", ctypes.POINTER(wintypes.UINT)), ("piColFmt", ctypes.POINTER(ctypes.c_int)),
        ("iGroup", ctypes.c_int),
    ]


def find_main():
    return u.FindWindowA(b"CraftFtpMain", None)


def fbyid(hwnd, cid):
    r = []
    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(c, l):
        if u.GetDlgCtrlID(c) == cid:
            r.append(c)
        return True
    u.EnumChildWindows(hwnd, cb, None)
    return r[0] if r else None


def settext(child, s):
    u.SendMessageW(child, WM_SETTEXT, 0, ctypes.c_wchar_p(s))


def gettext(child):
    n = u.GetWindowTextLengthW(child)
    buf = ctypes.create_unicode_buffer(n + 2)
    u.GetWindowTextW(child, buf, n + 2)
    return buf.value


def combo_set(combo, text):
    # Select by exact text; fall back to adding it.
    n = u.SendMessageW(combo, 0x0147, 0, 0)  # CB_GETCOUNT
    for i in range(n):
        buf = ctypes.create_unicode_buffer(64)
        u.SendMessageW(combo, 0x0148, i, ctypes.cast(buf, wintypes.LPARAM))  # CB_GETLBTEXT
        if buf.value == text:
            u.SendMessageW(combo, 0x014E, i, 0)  # CB_SETCURSEL
            return True
    return False


def lv_count(lv):
    return u.SendMessageW(lv, LVM_GETITEMCOUNT, 0, 0)


def lv_text(lv, row, col=0):
    buf = ctypes.create_unicode_buffer(1024)
    li = LVITEMW()
    li.mask = 0
    li.iItem = row
    li.iSubItem = col
    li.pszText = ctypes.cast(buf, wintypes.LPWSTR)
    li.cchTextMax = 1024
    u.SendMessageW(lv, LVM_GETITEMTEXTW, row, ctypes.byref(li))
    return buf.value


def lv_select(lv, row):
    li = LVITEMW()
    li.state = LVIS_SELECTED
    li.stateMask = LVIS_SELECTED
    u.SendMessageW(lv, LVM_SETITEMSTATE, row, ctypes.byref(li))


def lv_find(lv, name):
    n = lv_count(lv)
    for i in range(n):
        if lv_text(lv, i, 0) == name:
            return i
    return -1


def post_cmd(hwnd, cmd_id):
    u.PostMessageW(hwnd, WM_COMMAND, cmd_id, 0)


def connect_qc(hwnd, host, user, pw, proto):
    hostc = fbyid(hwnd, IDC_QC_HOST)
    userc = fbyid(hwnd, IDC_QC_USER)
    pwdc = fbyid(hwnd, IDC_QC_PASS)
    protoc = fbyid(hwnd, IDC_QC_PROTO)
    settext(hostc, host)
    settext(userc, user)
    settext(pwdc, pw)
    combo_set(protoc, proto)
    time.sleep(0.2)
    u.PostMessageW(hwnd, WM_COMMAND, IDC_QC_CONNECT, 0)
    print("  QC connect posted: %s / %s" % (host, proto), flush=True)


def wait_connected(hwnd, timeout=20):
    """Wait until the remote list gets populated (>1 row incl '..')."""
    rem = fbyid(hwnd, ID_REMOTE_LIST)
    t0 = time.time()
    while time.time() - t0 < timeout:
        if u.FindWindowA(b"CraftFtpMain", None) == 0:
            print("  !! WINDOW GONE (crash)", flush=True)
            return False
        n = lv_count(rem)
        if n > 0:
            print("  remote list rows=%d at %.1fs" % (n, time.time() - t0), flush=True)
            return True
        time.sleep(0.4)
    print("  !! connect timeout (remote list empty)", flush=True)
    return False


def lv_items(lv):
    out = []
    for i in range(lv_count(lv)):
        out.append(lv_text(lv, i, 0))
    return out


def log_text(hwnd):
    ed = fbyid(hwnd, ID_LOG_EDIT)
    if not ed:
        return ""
    return gettext(ed)


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else "ftp"
    hwnd = find_main()
    if not hwnd:
        print("ERROR: main window not found", flush=True)
        return 1
    print("main hwnd", hex(hwnd), flush=True)

    if mode == "ftp":
        connect_qc(hwnd, "127.0.0.1:2121", "test", "test123", "FTP")
        ok = wait_connected(hwnd)
        print("FTP connect:", "OK" if ok else "FAIL", flush=True)
        if ok:
            rem = fbyid(hwnd, ID_REMOTE_LIST)
            items = lv_items(rem)
            print("FTP remote items:", items[:10], flush=True)
    elif mode == "sftp":
        connect_qc(hwnd, "127.0.0.1:2222", "test", "test123", "SFTP")
        ok = wait_connected(hwnd)
        print("SFTP connect:", "OK" if ok else "FAIL", flush=True)
        if ok:
            rem = fbyid(hwnd, ID_REMOTE_LIST)
            items = lv_items(rem)
            print("SFTP remote items:", items[:10], flush=True)
    elif mode == "list":
        rem = fbyid(hwnd, ID_REMOTE_LIST)
        items = lv_items(rem)
        print("remote items:", items, flush=True)
    elif mode == "upload":
        # select upload_me.txt in LOCAL list then IDM_UPLOAD
        loc = fbyid(hwnd, ID_LOCAL_LIST)
        row = lv_find(loc, "upload_me.txt")
        if row < 0:
            print("upload_me.txt not in local list", flush=True)
            return 1
        lv_select(loc, row)
        time.sleep(0.2)
        post_cmd(hwnd, IDM_UPLOAD)
        print("upload posted", flush=True)
        time.sleep(3)
        rem = fbyid(hwnd, ID_REMOTE_LIST)
        items = lv_items(rem)
        print("remote items after upload:", items, flush=True)
    elif mode == "download":
        rem = fbyid(hwnd, ID_REMOTE_LIST)
        row = lv_find(rem, "readme.txt")
        if row < 0:
            print("readme.txt not in remote list", flush=True)
            return 1
        lv_select(rem, row)
        time.sleep(0.2)
        post_cmd(hwnd, IDM_DOWNLOAD)
        print("download posted", flush=True)
        time.sleep(3)
    elif mode == "mkdir":
        post_cmd(hwnd, IDM_MKDIR)
        print("mkdir posted", flush=True)
    elif mode == "refresh":
        post_cmd(hwnd, IDM_REFRESH)
        print("refresh posted", flush=True)
        time.sleep(2)
    elif mode == "delete":
        # delete the first non-.. file in remote list (no confirm: g_confirmDel=0)
        rem = fbyid(hwnd, ID_REMOTE_LIST)
        items = lv_items(rem)
        target = None
        for it in items:
            if it and it != "..":
                target = it
                break
        if not target:
            print("no file to delete", flush=True)
            return 1
        row = lv_find(rem, target)
        lv_select(rem, row)
        time.sleep(0.2)
        post_cmd(hwnd, IDM_DELETE)
        print("delete posted:", target, flush=True)
        time.sleep(2)
        rem2 = fbyid(hwnd, ID_REMOTE_LIST)
        print("remote after delete:", lv_items(rem2), flush=True)
    elif mode == "exec":
        # Open exec dialog (dialog 109), set command, click Run, read output.
        post_cmd(hwnd, IDM_EXEC)
        time.sleep(0.8)
        # find the exec dialog: it is owned by main, caption 'Execute Command'
        dlg = u.FindWindowW(None, "Execute Command - craftFtp")
        if not dlg:
            # search for a window with class '#32770' owned by main
            dlg = _find_child_dialog(hwnd)
        if not dlg:
            print("exec dialog not found", flush=True)
            return 1
        print("exec dlg", hex(dlg), flush=True)
        cmd_edit = u.GetDlgItem(dlg, 3501)
        run_btn = u.GetDlgItem(dlg, 3502)
        out_edit = u.GetDlgItem(dlg, 3503)
        settext(cmd_edit, "echo CRAFTFTP_EXEC_OK && dir")
        time.sleep(0.2)
        u.SendMessageW(run_btn, 0x00F5, 0, 0)  # BM_CLICK
        print("run posted", flush=True)
        time.sleep(4)
        out = gettext(out_edit)
        print("exec output:", out[:500], flush=True)
    else:
        print("unknown mode", mode, flush=True)
    return 0


def _find_child_dialog(hwnd):
    # find a dialog owned by main window
    import ctypes as c
    res = []
    @c.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(d, l):
        cls = c.create_unicode_buffer(64)
        u.GetClassNameW(d, cls, 64)
        if cls.value == "#32770":
            res.append(d)
        return True
    u.EnumWindows(cb, None)
    for d in res:
        own = u.GetWindowLongPtrW(d, -8)  # GWLP_HWNDPARENT
        if own == hwnd or u.GetParent(d) == hwnd:
            return d
    return None


if __name__ == "__main__":
    sys.exit(main())
