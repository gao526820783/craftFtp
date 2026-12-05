# -*- coding: utf-8 -*-
"""asyncssh SFTP regression server: supports SFTP subsystem + exec channel.
Listens on 127.0.0.1:2222, user=test pass=test123, root=D:\\craftFtp\\regress_sftp_root.
Usage: python asyncssh_sftp_server.py [--port 2222] [--root <dir>]
"""
import asyncio, os, sys, argparse
import asyncssh

class MySFTP(asyncssh.SFTPServer):
    pass


async def handle_process(process):
    """AsyncSSH server-side exec handler. Receives an SSHServerProcess whose
    .command holds the client command; writes output to stdout and exits."""
    cmd = process.command or ""
    out = "unknown command: " + cmd + "\n"
    if cmd == "pwd":
        out = "/\n"
    elif cmd == "ls":
        out = "readme.txt\n"
    elif cmd.startswith("echo "):
        out = cmd[5:] + "\n"
    elif cmd == "hello":
        out = "hello\n"
    process.stdout.write(out)
    process.exit(0)

class MyServer(asyncssh.SSHServer):
    def begin_auth(self, username):
        return username == "test"
    def password_auth_supported(self):
        return True
    def validate_password(self, username, password):
        return username == "test" and password == "test123"
    def connection_made(self, conn):
        self._conn = conn
    def connection_lost(self, exc):
        pass

    # asyncssh 2.x official exec server pattern: pass process_factory to
    # asyncssh.listen; asyncssh builds the SSHServerProcess automatically.

async def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=2222)
    ap.add_argument("--root", default=r"D:\craftFtp\regress_sftp_root")
    args = ap.parse_args()
    os.makedirs(args.root, exist_ok=True)
    seed = os.path.join(args.root, "sftp_async_readme.txt")
    if not os.path.exists(seed):
        with open(seed, "w", encoding="utf-8") as f:
            f.write("asyncssh SFTP readme\n")
    key_path = os.path.join(args.root, "asyncssh_host_key")
    if os.path.exists(key_path):
        host_key = asyncssh.read_private_key(key_path)
    else:
        host_key = asyncssh.generate_private_key("ssh-rsa", 2048)
        with open(key_path, "wb") as f:
            f.write(host_key.encode_ssh_private())
    await asyncssh.listen(
        host="127.0.0.1",
        port=args.port,
        server_factory=lambda: MyServer(),
        sftp_factory=lambda chan: MySFTP(chan, chroot=args.root),
        server_host_keys=[host_key],
        encoding="utf-8",
        process_factory=handle_process,
    )
    print(f"asyncssh SFTP server ready on 127.0.0.1:{args.port} user=test pass=test123 root={args.root}", flush=True)
    await asyncio.Event().wait()

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
