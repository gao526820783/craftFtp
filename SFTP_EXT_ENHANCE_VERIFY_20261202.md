# SFTP 外部进程框架增强 — 验证记录（2026-12-02）

> **项目**：craftFtp（自研 FTP/SFTP 客户端，仿 Xftp 1:1）
> **主题**：SFTP 外部进程框架（`sftp.inc` 基于 Windows OpenSSH `sftp.exe`）端到端验证
> **目标**：确认外部 `sftp.exe` 进程框架能真实连接、认证并完成全部文件操作，不再「假成功」
> **测试夹具**：`sftp_test_server.py`（paramiko 实现的本地 SFTP 服务器）

---

## 1. 结论摘要

SFTP 外部进程框架（`sftp.exe` + `sftp.inc` 的批处理封装）已通过**端到端实测**，覆盖：

- **认证**：公钥认证（`-i key`）、密码认证（`SSH_ASKPASS` + `askpass.exe` + `CRAFTFTP_PASS`）均成功
- **操作**：`pwd` / `ls` / `ls -l` / `put` / `get` / `mkdir` / `rmdir` / `rm` / `rename` 全部成功
- **数据完整性**：100 KB 文件上传→下载 SHA-256 完全一致（无损传输）
- **主程序集成**：`craftFtp.exe` 编译通过（`BUILD_OK`），`sftpTest` 判定 PASS，`sftpList` 解析 `ls -l` 输出正确

**结论**：`sftp.inc` 的外部进程框架可交付使用；本次同时建立了本地 SFTP 测试服务器作为回归夹具。

---

## 2. 根因与修复（本轮的诊断发现）

在验证过程中定位到两个导致 `sftp.exe` 连接失败/中断的根因，已在测试服务器中修复：

### 2.1 多个服务器实例绑定同一端口（环境干扰）

- **现象**：`sftp.exe` 请求 subsystem 后立即 `Broken pipe`，`subsystem request failed`。
- **根因**：之前测试残留了 **5 个** `sftp_test_server.py --port 2222` 进程同时监听 2222 端口。`sftp.exe` 连接到的实例不是最新代码，导致行为不一致。
- **处理**：清理全部残留进程，用单一干净实例启动。之后 `subsystem request accepted on channel 0` 正常。
- **经验**：本地测试服务器必须单实例；多个进程绑同一端口会掩盖真实行为。

### 2.2 `canonicalize` 返回 Windows 反斜杠路径（协议不兼容）

- **现象**：`sftp.exe` 收到 `Remote version: 3` 后发送 `SSH2_FXP_REALPATH "."`，服务器返回后客户端 `Broken pipe`，`Remote working directory: /.`（异常路径）。
- **根因**：paramiko `SFTPServerInterface.canonicalize` 的默认实现用 `os.path.normpath('/' + path)`。**Windows 上 `os.path.normpath` 返回反斜杠**（`\`），而 SFTP 协议要求 POSIX 正斜杠 `/`。`sftp.exe` 无法解析 `\` 路径，断连。
- **处理**：`StubSFTPServer.canonicalize` 改用 `posixpath.normpath`，并显式 `.replace("\\", "/")`。
- **验证**：修复后 `pwd` 返回 `/`（正确），`Remote working directory: /`，后续 `ls` 正常。
- **经验**：Windows 上 paramiko SFTP 服务器必须用 `posixpath` 而非 `os.path` 做路径规范化，否则 OpenSSH 客户端断连。

---

## 3. 测试服务器用法

### 3.1 启动

```bash
python sftp_test_server.py --port 2222 --root ftp_test_root
```

- 首次运行自动生成 `sftp_host_key.pem`（RSA 2048 主机密钥）。
- 默认用户 `test` / 密码 `test123`；`check_auth_publickey` 接受任意公钥（测试专用）。
- 根目录 `ftp_test_root/` 内含测试文件：`bigtest.bin`(1000B)、`readme.txt`(17B)、`readme(1).txt`(23B)。

### 3.2 客户端连接（公钥）

```bash
sftp.exe -P 2222 -oStrictHostKeyChecking=accept-new -oConnectTimeout=20 \
  -i test_sftp_key_tmp -oIdentitiesOnly=yes -oPasswordAuthentication=no \
  test@127.0.0.1
```

### 3.3 客户端连接（密码，走 askpass）

```bash
SSH_ASKPASS=<exe_dir>\askpass.exe SSH_ASKPASS_REQUIRE=force DISPLAY=craftftp:0 CRAFTFTP_PASS=test123 \
sftp.exe -P 2222 -oStrictHostKeyChecking=accept-new -oConnectTimeout=20 \
  -oPasswordAuthentication=yes -oPubkeyAuthentication=no -oPreferredAuthentications=password \
  test@127.0.0.1
```

> 注意：密码认证**不能**加 `-oBatchMode=yes`（OpenSSH 会禁用 askpass）；主程序 `sftp.inc` 在 `usePass` 分支正是这样实现的。

---

## 4. 验证矩阵（全部通过）

| 项目 | 命令 | 结果 |
|------|------|------|
| 连接 | sftp.exe 公钥认证 | ✅ `Authenticated using "publickey"` |
| 连接 | sftp.exe 密码认证（askpass） | ✅ `Authenticated using "password"` |
| pwd | `pwd` | ✅ `Remote working directory: /` |
| ls | `ls` | ✅ 列出 3 个文件 |
| ls -l | `ls -l` | ✅ 解析出 name/size/date |
| put | `put bigtest_sftp.bin /big_sftp.bin` | ✅ exit 0 |
| get | `get /big_sftp.bin bigtest_dl.bin` | ✅ exit 0 |
| 完整性 | SHA-256 对比 | ✅ `5919c487…` 完全一致 |
| mkdir | `mkdir /testdir` | ✅ 出现 testdir |
| rmdir | `rmdir /testdir` | ✅ 消失 |
| rm | `rm /uploaded.txt` | ✅ 消失 |
| rename | `rename old new` | ✅ 成功 |
| sftpTest 判定 | `pwd` 输出含 `sftp>` + `Remote working directory` | ✅ PASS |
| sftpList 解析 | `ls -l` 输出 → FileInfo | ✅ bigtest.bin=1000, readme(1).txt=23, readme.txt=17 |
| 主程序编译 | `build.bat` | ✅ `BUILD_OK`（craftFtp.exe + askpass.exe） |

---

## 5. 关键经验（防回归）

1. **本地 SFTP 测试服务器必须单实例**：多个进程绑同一端口会掩盖真实行为，导致误判。
2. **Windows 上 paramiko SFTP 服务器路径必须用 `posixpath`**：`os.path.normpath` 返回反斜杠，OpenSSH sftp.exe 无法解析，断连。
3. **sftp.exe 密码认证不能加 `-oBatchMode=yes`**：会禁用 `SSH_ASKPASS`，导致 `Permission denied`。主程序 `sftp.inc` 已正确区分 `usePass` / `BatchMode` 分支。
4. **`sftpTest` 判定条件**：`sftp>` 存在但无 `Remote working directory` 视为「批处理未执行」；两者都在视为成功。

---

## 6. 交付物清单

| 文件 | 用途 |
|------|------|
| `sftp_test_server.py` | 本地 SFTP 测试服务器（paramiko），含 canonicalize 修复 |
| `sftp_host_key.pem` | 服务器 RSA 主机密钥（首次运行生成） |
| `test_sftp_key_tmp` | 测试用户 `test` 的 RSA 私钥 |
| `ftp_test_root/` | 测试根目录（bigtest.bin / readme.txt / readme(1).txt） |
| `sftp.inc` | SFTP 外部进程框架（主程序后端，本轮验证） |
| `craftFtp.exe` | 编译产物（BUILD_OK） |
| `askpass.exe` | SSH_ASKPASS 密码辅助程序（编译产物） |

> 本次验证未改动 `sftp.inc` / `craftFtp.cpp` 主程序代码（框架已完整）；主要产出为**本地测试服务器**与**端到端验证证据**。
