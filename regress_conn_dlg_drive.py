#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Persistent Connect-dialog driver: open dialog 101, fill fields, click OK."""
import ctypes, sys, time
from ctypes import wintypes

u = ctypes.windll.user32


def fbyid(hwnd, cid):
    r = []
    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(c, l):
        if u.GetDlgCtrlID(c) == cid:
            r.append(c)
        return True
    u.EnumChildWindows(hwnd, cb, None)
    return r[0] if r else None


def gettext(c):
    n = u.GetWindowTextLengthW(c)
    buf = ctypes.create_unicode_buffer(n + 2)
    u.GetWindowTextW(c, buf, n + 2)
    return buf.value


def main():
    proto = sys.argv[1] if len(sys.argv) > 1 else "FTP"
    hostval = sys.argv[2] if len(sys.argv) > 2 else "127.0.0.1:2121"
    portval = sys.argv[3] if len(sys.argv) > 3 else "2121"
    userval = sys.argv[4] if len(sys.argv) > 4 else "test"
    passval = sys.argv[5] if len(sys.argv) > 5 else "test123"

    h = u.FindWindowA(b"CraftFtpMain", None)
    if not h:
        print("no main", flush=True)
        return 1

    # Open connect dialog via menu command
    u.PostMessageW(h, 0x0111, 4054, 0)  # IDM_CONNECTDLG
    print("opened conn dialog", flush=True)

    dlg = None
    for _ in range(20):
        time.sleep(0.3)
        d = u.FindWindowW(None, "连接 - craftFtp")
        if not d:
            d = u.FindWindowW(None, "Connect - craftFtp")
        if d:
            dlg = d
            break
    if not dlg:
        print("conn dialog not found", flush=True)
        return 1
    print("dlg", hex(dlg), flush=True)

    e_host = u.GetDlgItem(dlg, 1001)
    e_port = u.GetDlgItem(dlg, 1004)
    e_user = u.GetDlgItem(dlg, 1002)
    e_pass = u.GetDlgItem(dlg, 1003)
    c_proto = u.GetDlgItem(dlg, 1005)
    print("controls host=%x port=%x user=%x pass=%x proto=%x" % (e_host, e_port, e_user, e_pass, c_proto), flush=True)

    protos = ["FTP", "SFTP", "FTPS", "FTPES", "WEBDAV", "WEBDAVS"]
    try:
        idx = protos.index(proto)
    except ValueError:
        idx = 0
    u.SendMessageW(c_proto, 0x014E, idx, 0)  # CB_SETCURSEL

    u.SetWindowTextW(e_host, hostval)
    u.SetWindowTextW(e_port, portval)
    u.SetWindowTextW(e_user, userval)
    u.SetWindowTextW(e_pass, passval)
    time.sleep(0.3)
    print("host=[%s] port=[%s] user=[%s] proto=%d" % (gettext(e_host), gettext(e_port), gettext(e_user), idx), flush=True)

    # Click OK (IDOK=1)
    u.PostMessageW(dlg, 0x0111, 1, 0)
    print("clicked OK", flush=True)

    # Monitor remote list
    for i in range(30):
        time.sleep(0.5)
        if u.FindWindowA(b"CraftFtpMain", None) == 0:
            print("t=%.1fs CRASH window gone" % (i * 0.5), flush=True)
            break
        rem = fbyid(h, 2003)
        rows = u.SendMessageW(rem, 0x1004, 0, 0) if rem else -1
        print("t=%.1fs remote_rows=%d" % (i * 0.5, rows), flush=True)
        if rows > 0:
            # read first items
            for r in range(min(rows, 6)):
                buf = ctypes.create_unicode_buffer(256)
                li = _lvitem(buf)
                u.SendMessageW(rem, 0x1073, r, ctypes.byref(li))
                print("  row%d=[%s]" % (r, buf.value), flush=True)
            break
    return 0


def _lvitem(buf):
    class LVITEMW(ctypes.Structure):
        _fields_ = [
            ("mask", wintypes.UINT), ("iItem", ctypes.c_int), ("iSubItem", ctypes.c_int),
            ("state", wintypes.UINT), ("stateMask", wintypes.UINT), ("pszText", wintypes.LPWSTR),
            ("cchTextMax", ctypes.c_int), ("iImage", ctypes.c_int), ("lParam", wintypes.LPARAM),
            ("iIndent", ctypes.c_int), ("iGroupId", ctypes.c_int), ("cColumns", wintypes.UINT),
            ("puColumns", ctypes.POINTER(wintypes.UINT)), ("piColFmt", ctypes.POINTER(ctypes.c_int)),
            ("iGroup", ctypes.c_int),
        ]
    li = LVITEMW()
    li.mask = 0
    li.iItem = 0
    li.iSubItem = 0
    li.pszText = ctypes.cast(buf, wintypes.LPWSTR)
    li.cchTextMax = 256
    return li


if __name__ == "__main__":
    sys.exit(main())
