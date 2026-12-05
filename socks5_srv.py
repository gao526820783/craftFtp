# -*- coding: utf-8 -*-
"""Minimal SOCKS5 server to verify craftFtp's "-D / ProxyCommand" tunnel scenario.
A real `ssh -D 1080` exposes a SOCKS5 server that tunnels traffic to arbitrary
destinations; this server implements the same wire protocol so we can prove
craftFtp's SOCKS5 client connects through it. Listens on 127.0.0.1:1080.
Usage: python socks5_srv.py [--port 1080]
"""
import socket, threading, sys, argparse

def pipe(a, b):
    try:
        while True:
            d = a.recv(65536)
            if not d: break
            b.sendall(d)
    except Exception:
        pass
    finally:
        try: a.close()
        except Exception: pass
        try: b.close()
        except Exception: pass

def handle(conn):
    try:
        conn.settimeout(10)
        # greeting: VER NMETHODS METHODS...
        hdr = conn.recv(2)
        if len(hdr) < 2 or hdr[0] != 5: return
        n = hdr[1]
        methods = conn.recv(n) if n else b""
        # no auth
        conn.sendall(b"\x05\x00")
        # request: VER CMD RSV ATYP DST.ADDR DST.PORT
        hdr2 = conn.recv(4)
        if len(hdr2) < 4 or hdr2[0] != 5 or hdr2[1] != 1: return
        atyp = hdr2[3]
        if atyp == 1:
            host = socket.inet_ntoa(conn.recv(4))
        elif atyp == 3:
            ln = conn.recv(1)[0]
            host = conn.recv(ln).decode()
        elif atyp == 4:
            host = socket.inet_ntop(socket.AF_INET6, conn.recv(16))
        else:
            return
        port = int.from_bytes(conn.recv(2), "big")
        # connect upstream
        up = socket.create_connection((host, port), timeout=10)
        conn.sendall(b"\x05\x00\x00\x01\x00\x00\x00\x00\x00\x00")
        conn.settimeout(None)
        threading.Thread(target=pipe, args=(conn, up), daemon=True).start()
        pipe(up, conn)
    except Exception:
        pass
    finally:
        try: conn.close()
        except Exception: pass

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=1080)
    args = ap.parse_args()
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("127.0.0.1", args.port))
    s.listen(64)
    print("SOCKS5 listening on 127.0.0.1:%d" % args.port, flush=True)
    while True:
        c, _ = s.accept()
        threading.Thread(target=handle, args=(c,), daemon=True).start()

if __name__ == "__main__":
    main()
