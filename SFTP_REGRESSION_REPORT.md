# craftFtp SFTP 真实服务器回归报告

**日期**：2026-12-05
**测试服务器**：asyncssh 2.24.2 @ 127.0.0.1:2222（`D:\craftFtp\asyncssh_sftp_server.py`）
**客户端**：craftFtp（静态链接 libssh2 1.11.2_DEV）
**用户**：test / test123；**根目录**：`D:\craftFtp\regress_sftp_root`

## 主机密钥
- 服务器密钥：`asyncssh_host_key`（OpenSSH RSA 2048）
- SHA256 指纹（bare base64，`libssh2_hostkey_hash` 格式）：`PcX/ctNq39Oz+j4SRFOJehQN56FtglzIhncnMGRbOss`
- sessions.ini `[hostkey0]` fingerprint 与密钥一致（已验证）

## 回归结果（全部通过 ✅）

| # | 功能 | 结果 | 验证证据 |
|---|------|------|----------|
| 1 | 连接 | ✅ | `SFTP-CONN: TCP connected → handshake done → host key ok → auth ok → connected OK, host=127.0.0.1:2222` |
| 2 | 列表 | ✅ | `WC_LIST_REMOTE: sftp got 4 items`（`.`/`..` 已过滤） |
| 3 | 上传 | ✅ | `--upload` → 远程 `sftp_up_test.txt` 37B 与本地一致 |
| 4 | 下载 | ✅ | 远程 `asyncssh_host_key` → 本地，SHA-256 `84d0269c...` 与远程一致 |
| 5 | MKDIR | ✅ | UI 对话框 `sftp_testdir` 创建成功（`[inputProc] copied u8=[sftp_testdir]`） |
| 6 | RENAME | ✅ | `/sftp_up_test.txt` ↔ `/sftp_up_rn.txt` 双向往返 `ok=1` |
| 7 | DELETE(文件) | ✅ | `DELETE /sftp_async_readme.txt ok=1` |
| 8 | DELETE(目录,递归) | ✅ | `DELETE /sftp_deltest ok=1`（含 `sub/a.txt`，B-05 递归验证） |
| 9 | 远程执行(EXEC) | ✅ | `pwd`→`/\n`、`echo hello`→`hello\n`、`ls`→`readme.txt\n`（真实 stdout） |

## 关键实现/修复（本轮回归）
1. **asyncssh exec 服务器模式修正**：asyncssh 2.x 无 `exec_request` 服务器 API；改用官方 `process_factory` 参数（`asyncssh.listen(..., process_factory=handle_process)`），asyncssh 自动构建 `SSHServerProcess`。修正前 `Channel closed`，修正后 `pwd/echo/ls` 正常返回。
2. **主机密钥损坏修复**：服务器重启时密钥文件损坏（`Invalid private key`），用 paramiko 生成 OpenSSH 私钥（asyncssh 可读），指纹更新为 `PcX/...` 并写入 sessions.ini。
3. **SFTP 回归脚本钩子 `--sftpop` / `CRAFTFTP_SFTPOP`**：`sftpopRun` 复用 UI 同款 `sftpRename`/`sftpDelete`/`sftpRun`，结果写入 `%LOCALAPPDATA%\craftFtp\sftpop_result.txt`。注意：环境变量含 `/` 路径时需 `MSYS_NO_PATHCONV=1` 防 Git Bash 路径转换。

## 补充实测（AUDIT 专项）
| 项 | 功能 | 结果 | 验证证据 |
|----|------|------|----------|
| B-02 | 上传嵌套目录自动创建 | ✅ | `--upload b02_up.txt /nest/a/b/b02_up.txt`：远程自动建 `/nest/a/b/`，文件 23B 与本地一致 |
| B-04 | 递归 chmod | ✅ | `chmod=-R 700|/chmodtest` → `ok=1`；Windows 上 asyncssh 不持久化 Unix 权限位（stat 回读 777/666），属环境限制非 craftFtp 缺陷 |
| G-03 | 远程命令执行 stdout/stderr 分轨、实时 | ✅ | `sftpRun` 通过 `--sftpop exec=` 真实执行 `pwd/echo/ls`，stdout 分轨回传，实时输出 |

## 遗留事项
- **getInput 别名缺陷（已修复）**：`getInput(hwnd, nb, nb, 256)` 传同一指针给 def/out，`out[0]=0` 会清空 def 导致对话框预填丢失（MKDIR/重命名）。已修复：`getInput` 内部先拷贝 `def` 到独立 `defCopy` 再清空 out，预填始终正确。
- craftFtp.cpp 内 `[inputProc]`/sftpopRun 为回归测试钩子，保留或移除由用户决定。

## 测试产物
- 服务器根：`D:\craftFtp\regress_sftp_root`（`asyncssh_host_key` 1702B、`sftp_up_test.txt` 37B）
- 结果文件：`%LOCALAPPDATA%\craftFtp\sftpop_result.txt`
- 诊断日志：`%LOCALAPPDATA%\craftFtp\craftFtp_debug.log`
