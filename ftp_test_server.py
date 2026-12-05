import os, sys, threading, time
from pyftpdlib.authorizers import DummyAuthorizer
from pyftpdlib.handlers import FTPHandler
from pyftpdlib.servers import FTPServer

root = r"D:\craftFtp\ftp_remote_root"
os.makedirs(root, exist_ok=True)
# 放一个测试文件用于下载
with open(os.path.join(root, "readme.txt"), "w", encoding="utf-8") as f:
    f.write("craftFtp FTP 下载测试文件 - hello from local FTP server\n" * 20)

auth = DummyAuthorizer()
auth.add_user("test", "test123", root, perm="elradfmwMT")
handler = FTPHandler
handler.authorizer = auth
handler.passive_ports = range(60000, 60010)

server = FTPServer(("127.0.0.1", 2121), handler)
print("FTP server ready on 127.0.0.1:2121  user=test pass=test123")
print("root =", root, flush=True)
server.serve_forever()
