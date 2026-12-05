#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Regression SFTP server: paramiko with exec-channel support.

Starts an SSH/SFTP server on 127.0.0.1:<port> (default 2222) with user
test/test123, home = <root> (default ftp_test_root next to this file).
Supports the SSH "exec" channel so craftFtp's remote command execution
(IDM_EXEC / sftpRun) can be regression-tested for real.

Usage: python regress_sftp_server.py --port 2222 --root <dir>
"""
import argparse, os, shlex, socket, subprocess, sys, threading, time
import paramiko
from paramiko import AUTH_SUCCESSFUL, AUTH_FAILED, OPEN_SUCCEEDED, SFTPAttributes, SFTP_OK

import logging
paramiko_logger = logging.getLogger("paramiko")
if not paramiko_logger.handlers:
    _h = logging.StreamHandler(sys.stderr)
    _h.setFormatter(logging.Formatter("%(asctime)s %(levelname)s %(name)s: %(message)s"))
    paramiko_logger.addHandler(_h)
paramiko_logger.setLevel(logging.WARNING)


class StubServer(paramiko.ServerInterface):
    def __init__(self, username, password):
        self.username = username
        self.password = password
        self.event = threading.Event()

    def check_auth_password(self, username, password):
        return AUTH_SUCCESSFUL if (username == self.username and password == self.password) else AUTH_FAILED

    def check_auth_publickey(self, username, key):
        return AUTH_SUCCESSFUL

    def get_allowed_auths(self, username):
        return "password,publickey"

    def check_channel_request(self, kind, chanid):
        return OPEN_SUCCEEDED if kind in ("session", "exec") else paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED

    def check_channel_exec_request(self, channel, command):
        # Run the command in a worker thread; stream stdout/stderr back.
        threading.Thread(target=self._run_exec, args=(channel, command), daemon=True).start()
        return True

    def _run_exec(self, channel, command):
        try:
            proc = subprocess.Popen(
                command,
                shell=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                cwd=None,
            )
            def pump(stream, is_err):
                try:
                    while True:
                        data = stream.read(4096)
                        if not data:
                            break
                        if is_err:
                            channel.send_stderr(data)
                        else:
                            channel.send(data)
                except Exception:
                    pass
                finally:
                    try:
                        stream.close()
                    except Exception:
                        pass
            t1 = threading.Thread(target=pump, args=(proc.stdout, False), daemon=True)
            t2 = threading.Thread(target=pump, args=(proc.stderr, True), daemon=True)
            t1.start(); t2.start()
            t1.join(); t2.join()
            rc = proc.wait()
            channel.send_exit_status(rc)
            channel.close()
        except Exception as e:
            try:
                channel.send_stderr(("exec error: %s\n" % e).encode("utf-8", "replace"))
                channel.send_exit_status(1)
            except Exception:
                pass
            try:
                channel.close()
            except Exception:
                pass


class StubSFTPHandle(paramiko.SFTPHandle):
    def stat(self):
        try:
            return paramiko.SFTPAttributes.from_stat(os.fstat(self.readfile.fileno()))
        except OSError:
            return SFTPAttributes()


class StubSFTPServer(paramiko.SFTPServerInterface):
    def __init__(self, server, *largs, **kwargs):
        super().__init__(server, *largs, **kwargs)
        self.root = getattr(server, "root", ".")

    def _real(self, path):
        return os.path.join(self.root, path.lstrip("/").replace("/", os.sep))

    def _attrs(self, path):
        st = os.stat(path)
        a = SFTPAttributes()
        a.st_mode = st.st_mode
        a.st_size = st.st_size
        a.st_uid = st.st_uid
        a.st_gid = st.st_gid
        # test-only: per-filename uid/gid so the owner sort is observable
        # (Windows st_uid is always 0). Not used during SSH handshake.
        _n = os.path.basename(path)
        a.st_uid = st.st_uid + (sum(_n.encode()) % 4) * 100
        a.st_gid = st.st_gid + (len(_n) % 3)
        a.st_atime = int(st.st_atime)
        a.st_mtime = int(st.st_mtime)
        return a

    def list_folder(self, path):
        try:
            real = self._real(path)
            out = []
            for name in os.listdir(real):
                if name in (".", ".."):
                    continue
                full = os.path.join(real, name)
                attr = self._attrs(full)
                attr.filename = name
                out.append(attr)
            return out
        except OSError as e:
            return paramiko.SFTPServer.convert_errno(e.errno)

    def stat(self, path):
        try:
            return self._attrs(self._real(path))
        except OSError as e:
            return paramiko.SFTPServer.convert_errno(e.errno)

    def lstat(self, path):
        return self.stat(path)

    def canonicalize(self, path):
        import posixpath
        if posixpath.isabs(path):
            out = posixpath.normpath(path)
        else:
            out = posixpath.normpath("/" + path)
        return out.replace("\\", "/")

    def open(self, path, flags, attr):
        try:
            real = self._real(path)
            fd = os.open(real, flags | getattr(os, "O_BINARY", 0), 0o666)
            f = os.fdopen(fd, "r+b")
            fh = StubSFTPHandle(flags)
            fh.filename = path
            fh.readfile = f
            fh.writefile = f
            return fh
        except OSError as e:
            return paramiko.SFTPServer.convert_errno(e.errno)

    def remove(self, path):
        try:
            os.remove(self._real(path))
            return SFTP_OK
        except OSError as e:
            return paramiko.SFTPServer.convert_errno(e.errno)

    def rename(self, oldpath, newpath):
        try:
            os.rename(self._real(oldpath), self._real(newpath))
            return SFTP_OK
        except OSError as e:
            return paramiko.SFTPServer.convert_errno(e.errno)

    def mkdir(self, path, attr):
        try:
            os.mkdir(self._real(path), 0o755)
            return SFTP_OK
        except OSError as e:
            return paramiko.SFTPServer.convert_errno(e.errno)

    def rmdir(self, path):
        try:
            os.rmdir(self._real(path))
            return SFTP_OK
        except OSError as e:
            return paramiko.SFTPServer.convert_errno(e.errno)

    def chattr(self, path, attr):
        try:
            os.chmod(self._real(path), attr.st_mode & 0o7777)
            return SFTP_OK
        except OSError as e:
            return paramiko.SFTPServer.convert_errno(e.errno)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=2222)
    ap.add_argument("--root", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "regress_sftp_root"))
    args = ap.parse_args()

    os.makedirs(args.root, exist_ok=True)
    host_key_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "regress_sftp_host_key.pem")
    if not os.path.exists(host_key_path):
        key = paramiko.RSAKey.generate(2048)
        key.write_private_key_file(host_key_path)
        print("generated host key", host_key_path, flush=True)
    host_key = paramiko.RSAKey.from_private_key_file(host_key_path)

    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind(("127.0.0.1", args.port))
    sock.listen(5)
    print("SFTP regression server ready on 127.0.0.1:%d  user=test pass=test123 root=%s" % (args.port, args.root), flush=True)

    def handle(conn, addr):
        transport = paramiko.Transport(conn)
        transport.add_server_key(host_key)
        server = StubServer("test", "test123")
        server.root = args.root
        transport.set_subsystem_handler("sftp", paramiko.SFTPServer, StubSFTPServer)
        try:
            transport.start_server(server=server)
        except Exception as e:
            print("start_server error:", e, flush=True)
            transport.close()
            return
        while transport.is_active():
            time.sleep(1)
        transport.close()

    while True:
        conn, addr = sock.accept()
        threading.Thread(target=handle, args=(conn, addr), daemon=True).start()


if __name__ == "__main__":
    main()
