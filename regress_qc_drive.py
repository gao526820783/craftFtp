#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Persistent QC driver: set host/user/pass, post connect, monitor."""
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
    userval = sys.argv[3] if len(sys.argv) > 3 else "test"
    passval = sys.argv[4] if len(sys.argv) > 4 else "test123"

    h = u.FindWindowA(b"CraftFtpMain", None)
    if not h:
        print("no main", flush=True)
        return 1
    host = fbyid(h, 3102)
    usr = fbyid(h, 3103)
    pw = fbyid(h, 3104)
    protoc = fbyid(h, 3105)
    print("hwnds host=%x user=%x pass=%x proto=%x" % (host, usr, pw, protoc), flush=True)

    # Select protocol in the combo (CB_SETCURSEL via index).
    # protos: FTP,SFTP,FTPS,FTPES,WEBDAV,WEBDAVS
    protos = ["FTP", "SFTP", "FTPS", "FTPES", "WEBDAV", "WEBDAVS"]
    try:
        idx = protos.index(proto)
    except ValueError:
        idx = 0
    u.SendMessageW(protoc, 0x014E, idx, 0)  # CB_SETCURSEL

    # Set fields
    u.SetWindowTextW(host, hostval)
    u.SetWindowTextW(usr, userval)
    u.SetWindowTextW(pw, passval)
    time.sleep(0.3)
    print("set host=[%s] user=[%s]" % (gettext(host), gettext(usr)), flush=True)
    print("host txt=[%s] proto idx=%d" % (gettext(host), u.SendMessageW(protoc, 0x0147, 0, 0)), flush=True)

    # Post connect
    u.PostMessageW(h, 0x0111, 3101, 0)
    print("connect posted", flush=True)
    for i in range(24):
        time.sleep(0.5)
        if u.FindWindowA(b"CraftFtpMain", None) == 0:
            print("t=%.1fs CRASH window gone" % (i * 0.5), flush=True)
            break
        ht = gettext(host)
        rem = fbyid(h, 2003)
        rows = u.SendMessageW(rem, 0x1004, 0, 0) if rem else -1
        print("t=%.1fs host=[%s] remote_rows=%d" % (i * 0.5, ht, rows), flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
