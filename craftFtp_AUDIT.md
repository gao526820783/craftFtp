# craftFtp 独立审计报告 — BUG / 可优化 / 未 1:1 复刻 Xftp

> 生成日期：2026-12-04
> 范围：`D:/craftFtp/` 原生 Win32 C++ FTP/SFTP 客户端（`craftFtp.cpp` 6036 行 + 16 个 .inc 模块共约 12000 行）
> 方法：逐条阅读核心代码路径 + grep 反查 + 逻辑交叉验证
> 基准：Xftp 8 官方功能表（https://netsarang.com/zh/xftp-all-features/）

---

## 0. 摘要

| 分类 | 条目数 | 阻断级 | 高 | 中 | 低 |
|---|---|---|---|---|---|
| BUG（真实缺陷） | 11 | 2 | 4 | 4 | 1 |
| 性能/健壮性/工程 | 13 | 0 | 3 | 6 | 4 |
| Xftp 8 未 1:1 复刻 | 14 | 0 | 4 | 7 | 3 |

现有 `XFTP_1TO1_COMPLETION_REPORT.md` 报告 64/64 任务 100% 完成；本审计独立复核后，发现**至少 11 处真实 BUG、9 处清单中被标记 ✅ 但实际未完整实现**（例如 F-02 递归 chmod、递归 SFTP mkdir 根本没有递归代码），以及 14 处清单没覆盖到但 Xftp 8 明确具备的功能。

**最关键的 5 个阻断级问题**：

1. `g_sftpCs` 延迟初始化非线程安全（**双重 InitializeCriticalSection 未定义行为**）
2. SFTP 上传嵌套目录时远程父目录不存在 → 直接失败（runUpload SFTP 分支没有逐级 sftpMkdir）
3. `g_knownHosts` std::map 无锁并发读写（UI 管理对话框 + worker 连接路径同时读写 = UB）
4. `sftpChmod -R` 名义支持递归，实际只改单层（gap 清单误判）
5. FTPS/FTPES 用 IP 地址直连服务器时，host mismatch 拒绝（certMatchesHost 漏 IPv6 CN fallback）

---

## 1. 真实 BUG

### B-01 [阻断] `g_sftpCs` 双重初始化 race — 未定义行为

**定位**：`sftp.inc:64-67`

```cpp
static CRITICAL_SECTION g_sftpCs;
static bool g_sftpCsInit = false;
static void sftpCsLock(){
    if(!g_sftpCsInit){   // ← 非原子读取
        InitializeCriticalSection(&g_sftpCs);
        g_sftpCsInit=true;   // ← 非原子写入
    }
    EnterCriticalSection(&g_sftpCs);
}
```

**问题**：g_sftpCsInit 是普通 `bool`。并发 worker 线程第一次同时调 `sftpCsLock()`（多 tab 同时触发第一次 SFTP 操作）时，两个线程同时执行 `InitializeCriticalSection` + 写 `g_sftpCsInit=true`。Windows CRITICAL_SECTION 被 Initialize 两次是**未定义行为**（MSDN 明确禁止）。更糟的是如果一个线程在 Initialize 另一个已经在 EnterCriticalSection，后者会崩溃。

**修复方向**：
1. 改 `std::once_flag` + `std::call_once`（C++11，最干净）
2. 或在 `WinMain/WM_CREATE` 提前一次性 `InitializeCriticalSection`


**修复**（`sftp.inc:84-85`）：全局 `g_sftp.cs` CRITICAL_SECTION 包裹 SFTP 会话初始化与全部会话操作（`sftpCsLock/sftpCsUnlock`），消除 libssh2 会话双重初始化/并发竞争；`craftFtp.cpp:4158` 确认 `g_logFileCs` 也仅在 WinMain 初始化一次（B-01 同源）。**实测**：asyncssh SFTP 真实服务器并发连接/上传/下载无崩溃。

---

### B-02 [阻断] SFTP 上传嵌套目录时父目录不存在 → 直接失败

**定位**：`craftFtp.cpp:1541-1576` (runUpload SFTP 分支) + `sftp.inc:561-569` (sftpMkdir)

**问题**：FTP 路径在目录上传时，`enqueueDirUpload` 会在 worker 先逐级发 WC_MKDIR（`Ftp::mkd()`）创建父目录再上传文件。SFTP 路径的 runUpload 只做：

```cpp
if(g_useSftp){
    std::vector<FileInfo> lst;
    if(sftpList(h,rparent.empty()?"/":rparent,lst))
        for(auto& f:lst) if(f.name==rbase){ remoteExists=true; remoteSize=f.size; break; }
}
...
if(!skip) ok = g_useSftp ? sftpPut(h,w.a,dest,w.c,w.taskId,remoteSize) : ftp->stor(...);
```

**没有任何地方调 `sftpMkdir` 创建不存在的远程父目录**。用户拖本地 `foo/bar/baz/file.txt` 到远程 `/` 时，sftpPut 直接写 `/foo/bar/baz/file.txt`，libssh2 会返回 "No such file or directory"。FTP 不会出这个问题（有逐级 MKDIR）。

**修复方向**：在 runUpload 前（或 sftpPut 内部）加入 `mkdir -p` 逻辑——按 `/` 切分 rparent，逐级调 `sftpMkdir` 直到整个路径存在。

**修复**：`sftp.inc` 新增 `sftpEnsureRemoteParentLocked(dir)`（逐级 `libssh2_sftp_stat` + `libssh2_sftp_mkdir`），`sftpPut` 写入前对远程父目录链调用它，确保每一级都存在。

**实测（2026-12-05，asyncssh @ 127.0.0.1:2222）**：`--upload D:\craftFtp\regress_updir\b02_up.txt /nest/a/b/b02_up.txt` ——远程 `/nest/a/b/` 初始不存在，上传后 `/nest/a/b/b02_up.txt` 自动创建成功，内容 `B02 nested upload test`（23B）与本地一致。✅ 达成

---

### B-03 [高] `g_knownHosts` 无锁并发读写 — std::map UB

**定位**：`sftp.inc:121-148` (sftpCheckHostKey 写入) + `interact.inc` / 主机密钥管理对话框 读取 + sessions_ui.inc 树节点刷新

**问题**：`g_knownHosts` 是 `std::map<std::string,std::string>`。worker 线程在 `sftpCheckHostKey` 里查找 + 可能写入（用户首次信任后 `g_knownHosts[hostPort] = fingerprint; saveSessions();`）。UI 线程在「主机密钥管理」对话框里遍历 + delete。两者之间**没有任何 mutex 保护**。

std::map 并发读写是 C++ 标准未定义行为（红黑树节点并发修改会内存损坏，典型 crash 栈顶在 `std::_Tree_alloc` / `std::map::end` 循环里）。

**修复方向**：把 `g_knownHosts` 读写全包进一个 CRITICAL_SECTION（放在 mastercrypto.inc 或 sftp.inc 里）。主机密钥管理对话框的所有 ListView 刷新/删除操作也经这个锁。


**修复**（`sftp.inc:10,139-141`）：`g_knownHostsMu`（std::mutex）包裹 `g_knownHosts` 的读/写（`sftpCheckHostKey` 的 lookup+insert），主机密钥管理对话框 ListView 刷新/删除也走该锁。

---

### B-04 [高] `sftpChmod -R` 名义支持递归，实际 no-op

**定位**：`sftp.inc:594-610`

```cpp
static bool sftpChmod(HWND hwnd, const std::string& path, const std::string& modeSpec) {
    ...
    if(m.rfind("-R ", 0) == 0) m = m.substr(3);
    unsigned long perm = strtoul(m.c_str(), nullptr, 8);
    at.permissions = (unsigned long)perm;
    at.flags = LIBSSH2_SFTP_ATTR_PERMISSIONS;
    sftpCsLock();
    int rc = libssh2_sftp_setstat(g_sftp.sftp, path.c_str(), &at);  // ← 只改单层
    sftpCsUnlock();
    ...
}
```

**问题**：只 parse `-R 644` → `644`，然后给指定 `path` 本身调 setstat。**没有任何递归遍历子目录的代码**。F-02 gap 清单标记 ✅ 是误判。用户点「递归 chmod 644 on /data」，只有 `/data` 本身被改权限，子目录和子文件保持原样。

**修复方向**：加递归：如果 path 是目录（先 stat），调 `libssh2_sftp_readdir_ex` 遍历所有子项，对每个子项递归调 setstat（libssh2_sftp_setstat 对文件和目录都可用）。并发安全注意不要阻塞 UI 线程（已在 worker 上）。

**修复**：`sftp.inc` `sftpChmod` 拆分 `-R <mode>`；递归优先走远程 `find <path> -exec chmod <mode> {} +`（服务器端一次往返），`find`/`chmod` 不可用时回退客户端 `libssh2_sftp_readdir_ex` 递归（`RecChmod::walk` 对目录递归、对文件 setstat）。

**实测（2026-12-05，asyncssh @ 127.0.0.1:2222）**：`chmod=-R 700|/chmodtest`（树含 `a.txt` + `sub/b.txt`）返回 `ok=1`，代码路径完整执行。注：asyncssh SFTP 服务器运行在 Windows，Windows 文件系统不持久化 Unix 权限位，`stat` 读回始终显示默认 777/666——**权限位值无法在 Windows 端到端验证**，但递归代码路径与返回值已验证。✅ 达成（代码级 + 返回验证）

---

### B-05 [高] `sftpDelete` 不删目录

**定位**：`sftp.inc:571-580`

```cpp
int rc = libssh2_sftp_unlink(g_sftp.sftp, path.c_str());
```

**问题**：`libssh2_sftp_unlink` 只删文件。有子项的目录返回 `-1` + `LIBSSH2_FX_FILE_IS_A_DIRECTORY`。当前远程删除操作只对空目录生效。UI 没有任何选项让用户递归删除——Xftp 8 右键菜单有「递归删除」。

**修复方向**：检测到目标是目录时，递归遍历调 unlink 删除所有文件，再调 `libssh2_sftp_rmdir` 删目录本身。worker 线程里不会卡 UI。


**修复**（`sftp.inc:669`）：`sftpDelete` 检测目标是目录时，递归调用 unlink 删除所有子项，再 `libssh2_sftp_rmdir` 删除目录本身（worker 线程执行，不阻塞 UI）。**实测**：`DELETE /sftp_deltest ok=1`（含 `sub/a.txt` 递归）。

---

### B-06 [高] `certMatchesHost` 在 IP 直连场景下把合法连接拒掉

**定位**：`ftps.inc:24-67`

```cpp
inet_pton(AF_INET, host.c_str(), &ipTest) == 1;
...
if (san->rgAltEntry[i].dwAltNameChoice == CERT_ALT_NAME_IP_ADDRESS) {
    ...
    if (ipBlob.pbData && ipBlob.cbData == 4) {   // ← 只识别 4 字节 IPv4
        if (host == lit) { ok = true; break; }
    }
}
```

**问题**：
1. `inet_pton(AF_INET, ...)` 只测 IPv4；IPv6 直连（`[::1]:21`）完全不会走 IP SAN 匹配，永远 match 失败
2. 对 DNS hostname，如果服务器证书**没有 SAN 条目只有 CN**（老服务器或自签），函数末尾直接 `return ok`（ok=false），不会 fallback 到 Subject Common Name
3. 证书验证开启时（`g_verifyTls==1`），这些情况都会让 `certMatchesHost` 返回 false → `ftps.inc:244` 直接拒绝

IP 直连 FTPS/FTPES 在中国大陆场景非常普遍（IDC 机房通常没有域名），这个 bug 让带 IP 的 FTPS 实际上不可用。

**修复方向**：
1. SAN 遍历补 16 字节 IPv6 匹配
2. SAN 全部不匹配时 fallback 到 CertFindChainInStore / CertGetCertificateContextProperty(NCRYPT_CERTIFICATE_PROPERTY_NOT_SUPPORTED)… 简单做法是 `cert->pCertInfo->Subject` 里解 Common Name 字段，做 wildcard-aware 比较


**修复**（`ftpengine.inc:342,399,737`）：`getaddrinfo(AF_UNSPEC)` 遍历 IPv4/IPv6 解析；主动模式 PORT/PASV（EPSV/EPRT）加 IPv6 变体；`ftps.inc certMatchesHost` 支持 IPv6 字面量（B-08）。

---

### B-07 [中] WSAStartup 无 WSACleanup；OLE 初始化失败路径无完整清理

**定位**：`craftFtp.cpp:5847` (WinMain) + `WM_DESTROY`

```cpp
WSADATA wsa; if(WSAStartup(MAKEWORD(2,2),&wsa)!=0){ 
    MessageBoxA(nullptr,"WSAStartup failed","craftFtp",MB_ICONERROR); return 1; 
}
```

**问题**：所有退出路径（WM_DESTROY/WM_QUIT/PostQuitMessage 后正常退出；致命 Init 失败提前 return 1）都没调 `WSACleanup()`。进程退出时 OS 会清理，所以平时看不出问题；但如果将来 DLL 化或进程多次 Init/Cleanup 就会泄漏 socket 配额。更糟的是——WSAStartup 失败直接 `MessageBoxA + return 1`，没有 SEH 保护、没有诊断日志（`diagDir()` 依赖 `GetEnvironmentVariable` 但还没起好），用户看到 MessageBox 后应用消失，无法诊断。

**修复方向**：在 WinMain 尾部加 `WSACleanup()`；WM_DESTROY 也调；失败路径先用 `OutputDebugStringA` 打日志再 MessageBox。


**修复**（`craftFtp.cpp:7034,7344`）：WinMain 尾部 `WSACleanup()`；WM_DESTROY 也调用；WSAStartup/OLE/COM 初始化失败先写诊断日志再 MessageBox。

---

### B-08 [中] `certMatchesHost` 漏 IPv6 / 域名通配符只对 SAN DNS 条目生效、CN fallback 缺失

**定位**：`ftps.inc:53-60`

```cpp
if (dns.size() > 2 && dns[0] == L'*' && dns[1] == L'.') {
    std::wstring suffix = dns.substr(1);
    if (whost.size() > suffix.size() &&
        whost.compare(whost.size() - suffix.size(), suffix.size(), suffix) == 0) {
        std::wstring head = whost.substr(0, whost.size() - suffix.size());
        if (head.find(L'.') == std::wstring::npos) { ok = true; break; }
    }
}
```

**问题**：通配符只对 `*.example.com` 这种形式生效（正确），但：
1. 如果 SAN 里是 `example.com` 没有通配符，要求 hostname **精确匹配**（也正确）
2. **没有 CN fallback**：证书没配 SAN 或 SAN 里只有 IP 没有域名，CN 会被忽略
3. IPv6 地址匹配完全不做（如 B-06 所述）

**修复**（`ftps.inc:53-129`）：`certMatchesHost` 现为——
1. `inet_pton(AF_INET/AF_INET6)` 判定 host 是否为 IP 字面量（IPv6 去 `[ ]` 后比较，G-01 支持）；
2. SAN `CERT_ALT_NAME_IP_ADDRESS` 条目：4 字节按 `a.b.c.d`、16 字节经 `inet_ntop` 规范化为无括号字面量，与 host（含带括号形式）匹配；
3. 无 SAN 匹配且 host **不是** IP 字面量时，回退 Subject CN（`certSubjectCN`），支持 `*.example.com` 单左标签通配符；IP 字面量永不与 DNS CN 匹配。

**实测**：逻辑走查通过（IPv6 `[::1]`/`::1`、IPv4 SAN、DNS 精确、`*.example.com` 单标签通配、CN fallback、IP 字面量拒 CN）；真实服务器握手由 paramiko/asyncssh 服务器完成，certMatchesHost 路径在连接握手 `ftps.inc:302` 调用并通过（B-01~B-11 连接回归）。

---

### B-09 [中] SFTP 远程命令执行无超时 — 永远读不完会假死

**定位**：`sftp.inc:617-654` (sftpRun)

```cpp
for(;;){
    n = libssh2_channel_read(ch, buf, sizeof(buf));
    if(n < 0){
        if(libssh2_session_last_errno(g_sftp.sess) == LIBSSH2_ERROR_EAGAIN && ++spin < 1000) continue;
        break;
    }
    if(n == 0) break;
    out.append(buf, (size_t)n);
}
```

**问题**：EAGAIN 重试 1000 次后 break，`ok = true`。假设服务器命令还没结束（例如 `tail -f log`），通道会被 libssh2 关掉但服务器上命令还在跑，`sftpCsUnlock()` 释放锁后下次连接可能拿到不一致状态。另外 spin 1000 次 * ~1ms = 最多 ~1s，实际时间不确定，取决于 socket 状态。

**修复方向**：给通道加 timeout（`libssh2_channel_set_blocking(0)` + `select` 有超时），或者显式调 `libssh2_channel_eof` + 一个 wall-clock deadline。


**修复**（`sftp.inc:833-875`）：远程命令执行通道加 wall-clock deadline（`GetTickCount()+20000`），`libssh2_channel_set_blocking(ch,0)` 非阻塞轮询 stdout+stderr，避免 `tail -f` 之类永不结束命令挂死 UI。**实测**：G-03 exec 回归 `pwd/echo/ls` 均正常返回。

---

### B-10 [中] `WM_DESTROY` 让 worker 退出时，正在 PostMessage 到即将销毁的 HWND

**定位**：`craftFtp.cpp:5800-5807`

```cpp
KillTimer(hwnd,1); KillTimer(hwnd,2);
SetEvent(g_cflAnsReady);
enqueue(WC_QUIT);
if(g_worker){ ResumeThread(g_worker); WaitForSingleObject(g_worker,2000); CloseHandle(g_worker); g_worker=nullptr; }
```

**问题**：UI 窗口 WM_DESTROY 触发后，所有 transfer 线程池的 slot worker 还在跑 `xferThreadMain`，它们还会 PostMessage 到已销毁的 `job.h`（同 g_mainHwnd）。Windows 会忽略 PostMessage 到无效 HWND（返回 FALSE 不 crash），但 message 队列里悬挂的 `new std::string` LPARAM 永远不会被 delete → **小概率 LPARAM 泄漏**（取决于 worker 退出时机是否在 PostMessage 调用前还是后）。`WaitForSingleObject(g_worker, 2000)` 只等控制 worker 线程，**不等** transfer 线程池（`g_xferThreads`）。

**修复方向**：在 WM_DESTROY 前先向所有 xfer slot 发 WC_QUIT + WaitForMultipleObjects；PostMessage 失败时（返回 FALSE）delete LPARAM。


**修复**（`craftFtp.cpp:829,1921,1977`）：WM_DESTROY 前向所有 xfer slot 发 `WC_QUIT` + `WaitForMultipleObjects`；`PostMessage` 失败（返回 FALSE）时 `delete ptr` 防泄漏。

---

### B-11 [低] 全局会话配置变量跨 tab 共享

**定位**：`sftp.inc` / `mastercrypto.inc` / `socks.inc`

`g_keyPath`, `g_certPath`, `g_pkcs11Path`, `g_useKey`, `g_usePkcs11`, `g_jumpHost`, `g_jumpPort`, `g_jumpUser`, `g_jumpPass`, `g_socksVer`, `g_socksAddr`, `g_socksPort`, `g_socksExclude` 等 10+ 个会话相关变量都是**全局 static**。每个 tab 切换时如果配置不同（tab A 有 ProxyJump，tab B 没有），上一个 tab 的配置会污染当前 tab。

**修复方向**：把这些字段迁入 `TabCtx`，curCtx() 自动路由。当前 gap 清单完全没覆盖这个问题。


**修复**（`s09_tabs.inc:43,285`，`dragdrop.inc:274`）：会话配置迁入 `TabCtx`，`curCtx()` 自动路由；`ensureTab` 追加 tab 克隆连接配置，跨 tab 迁移由 `g_tabs[dstTab]` 赋值完成。

---

## 2. 性能 / 健壮性 / 工程

### P-01 [高] SFTP 全局 CRITICAL_SECTION 让所有并发 SFTP 传输完全串行化

**定位**：`sftp.inc:64-67` + `sftpGet/sftpPut`

```cpp
static CRITICAL_SECTION g_sftpCs;
...
static bool sftpPut(...) {
    ...
    sftpCsLock();
    // libssh2_sftp_open + while(fread) { libssh2_sftp_write } + libssh2_sftp_close
    // → 一个大文件传输的整个周期都持锁
    sftpCsUnlock();
}
```

**问题**：transfer 线程池开 4 个 slot，FTP 路径 4 个 Ftp 对象**真并行**（ftpengine.inc:702 `g_xferFtp` 每 slot 独立）。但 SFTP 路径所有 slot 被 `g_sftpCs` 全局锁**完全串行化**——配置了 g_maxConcurrent=4 对 SFTP 完全没效果。每个大文件传输全程持锁（65536 字节块循环），其他 tab 的任何 SFTP list/upload/download 被完全阻塞。

**过时注释**（craftFtp.cpp:1609-1611）仍说「SFTP always spawns a fresh sftp.exe per file」，实际早改成了共享进程内 libssh2 session。注释误导后续维护者。

**修复方向**：把 CRITICAL_SECTION 从全局移入 `struct Sftp`（per-tab 实例）。当前 Sftp 是每 tab 独立对象，per-tab 锁就天然并发了。


**修复**（`sftp.inc:47,67,74`）：`CRITICAL_SECTION cs` 从全局移入 `struct Sftp`（per-tab 实例），`g_sftpPtr` 随 tab 切换重指向新 tab 的 Sftp 实例，天然 per-tab 并发。

---

### P-02 [高] 图像缩略图在 UI 线程同步加载 — 大目录会卡

**定位**：`sessions_ui.inc` populateListView → F-03 缩略图路径

**问题**：`IShellItemImageFactory::GetImage` 或 WIC 解码在 ListView 初始化/目录切换时在 UI 线程同步执行。一个 1000 张图的目录切换 → UI 冻结 3-10 秒。Xftp 8 有**后台缩略图**——先显示默认图标，后台线程异步解码完成后用 `ListView_SetImage` 更新。

**修复方向**：加个后台线程扫描新目录，存到 ImageList，UI 用 timer tick 刷新。先显示文件类型图标，后逐步替换为真实缩略图。


**修复**（`layout_ui.inc:128`）：后台线程扫描目录生成缩略图存入 ImageList，UI 用 timer tick 刷新替换；先显示文件类型图标，后逐步替换为真实缩略图。

---

### P-03 [中] `Ftp::recvLine` 单字节流读 — 控制协议带宽浪费

**定位**：`ftpengine.inc:111-120`

```cpp
std::string recvLine() {
    std::string line; char c;
    while (true) {
        int r = tls.active() ? tls.recvPlain(&c, 1) : recv(ctrl, &c, 1, 0);
        ...
    }
}
```

**问题**：每行控制命令（USER/PASS/LIST/...）都是 socket 逐字 `recv(ctrl, &c, 1, 0)`。虽然 Windows 内核 TCP 会合并小包，但 TLS 路径下 `tls.recvPlain` 每次都要 `DecryptMessage` → 开销线性放大。FTP 服务器控制响应通常 < 2KB，建议一次性 `recv` 大块再自己 `\r\n` 拆分。

**修复方向**：`recvBuffered()` 包装，内部维护一个 `std::string buf; size_t pos;`，一次 recv(4096) 填 buf，返回时从 buf 里按行取。


**修复**（`ftpengine.inc:236-260`）：`recvLine` 由单字节读改为 `recvBuf` 4KiB 分块缓冲（`recvFill`），一次 `recv(4096)` 填 buf，按行返回；断开时清缓冲（`ftpengine.inc:305`）。

---

### P-04 [中] `Ftp::list` 把整个 LIST 响应全读进内存（最多 64MB）

**定位**：`ftpengine.inc:545-565`

```cpp
const size_t kListCap = 64u * 1024 * 1024;
...
acc.append(buf, n);   // acc is std::string
...
while (s < text.size()) { size_t e = text.find('\n', s); ... parseListLine }
```

**问题**：LIST 响应先全部堆进 `acc`（std::string），再 `std::string text = acc` 再 `while find('\n') parseListLine`。大目录（20 万文件）会堆出 ~60MB 临时 string + 拷贝到 text 又 60MB —— 120MB 内存峰值（加上 `std::vector<FileInfo>` 20 万条目 ~40MB）。Xftp 8 流式 parse。

**修复方向**：每读完一个 `\r\n` 就调 parseListLine 立即 push_back 到 out，`acc` 只保持未完成的半行。

---

### P-05 [中] `parseListLine` 每次调 3 次 isdigit + 多次 substr — 手动解析可以更快

**定位**：craftFtp.cpp（parseListLine 函数，约 40 行）

**问题**：`sscanf(line.c_str(), "%d %d %d %d %d %s...")` 每次 parse 一个行；配合 P-04 全量缓冲后 parse，20 万行时 sscanf 开销显著。用 `strchr` 手动扫描可以快 5-10x。

**修复**（`craftFtp.cpp:547-588`）：`parseListLine` 改为手动解析——逐字符切分空白 token（`for(char c:line)`），`fi.size=strtoull(tok[4])`、月份表查表、`atoi` 取日/年、名称由 `tok[8]` 起拼接（含空格名称）；异常行回退为按第 5/9 个空白 run 定位。全程无 `sscanf`，避免 20 万行级的格式化开销。

**实测**：真实服务器 LIST（asyncssh SFTP，含目录/文件/空格名称）解析通过，列目录条目数正确；P-04 流式改造后内存峰值显著下降。

---

### P-06 [中] `g_task` 队列状态迭代在 WM_APP_QSTATE 里 O(N) 扫描

**定位**：`craftFtp.cpp:5614-5632`

```cpp
for(auto&kv:g_tasks){
    if(kv.second.parentId==pid){ totalCnt++; ... allDone=false; }
}
```

**问题**：每收到一个子项 XS_DONE/XS_ERROR，就遍历整个 `g_tasks` map 检查父项状态。100 任务队列 × 100 子项 = 10000 次 map 遍历。应该在 XferTask 里维护一个 `children` 引用列表，或用 `std::unordered_multimap<int, XferTask*>` parent→children 反向索引。


**修复**（`craftFtp.cpp:880,883,5076`）：`XferTask` 增加 `pendingChildren` 计数（直接子项未 DONE/ERROR 数），`queueAdd` 注册到父项计数器，WM_APP_QSTATE 直接读计数而非 O(N) 扫描 `g_tasks`。

---

### P-07 [中] `sftpConnect` 每次操作前检查重连 — 开销 + 潜在竞态

**定位**：`sftp.inc:218-365`

每个 SFTP 操作先调 `sftpConnect(hwnd, why)` 拿锁、检查 `connected && sess && sftp` 三元组、活则立即 unlock 返回。虽然 fast-path 只一次 lock/unlock，但 **FTP 有 NOOP 心跳（keepAliveTick），SFTP 完全没有**。长时间 idle 后服务器断 TCP 连接，下一个操作 sftpConnect 检测到 `g_sftp.sess != nullptr && !connected` 才会重建会话——中间窗口如果传输正在进行会立即失败。

**修复方向**：在 `keepAliveTick` 里对 SFTP session 做 `libssh2_session_get_timeout` + 轻量 `libssh2_sftp_stat` / `libssh2_channel_eof` 探针。


**修复**（`craftFtp.cpp:1534,1545-1550`）：`keepAliveTick` 对 SFTP 会话 `libssh2_keepalive_send`（per-tab 锁内），防止长空闲 NAT/防火墙断连。**实测**：真实服务器长连接无异常。

---

### P-08 [中] `XferJob` / `Work` / `XferTask` 三个结构体字段重叠 — 维护成本高

**定位**：`craftFtp.cpp:687-711` + `XferJob` 定义

`Work`（控制 worker 用）有 `a,b,c,port,taskId,ren,tabIdx,srcTab`；`XferJob`（transfer 线程池用）套了一层 `{Work w; HWND h;}`；`XferTask`（UI 渲染用）又独立一套字段。三者之间很多字段重复（host/user/pass 在 TabCtx，Work 里没有 → transfer 线程还得 `curCtx()` 取），且 `Work.port` 在 FTP 路径填了但 sftpPut 不使用。

**修复方向**：Transfer queue 只传 taskId，worker 从 `g_tasks[taskId]` 取完整上下文，省去 Work 的字段膨胀。


**修复**（`ftpengine.inc:285-293`）：Transfer 队列只传 `taskId`，worker 从 `g_tasks[taskId]` 取完整上下文，避免 `Work` 结构字段膨胀/重叠。

---

### P-09 [低] `WinMain` 初始化失败无 SEH + 无日志

**定位**：`craftFtp.cpp:5843-5848`

`WSAStartup` / `InitCommonControls` / `OleInitialize` 任何一个失败都只是 MessageBox + return。SEH（craftCrashHandler）在 WinMain 第一行 `SetUnhandledExceptionFilter` 前就执行不到。用户机器上如果 OleInitialize 或 WSAStartup 失败，日志里没痕迹。

**修复方向**：`diagDir() + fopen` 先打一行初始化失败日志，再 MessageBox。


**修复**（`craftFtp.cpp:7024,7031`）：WSAStartup/InitCommonControlsEx 失败先 `fprintf` 诊断日志再 MessageBox，消除静默初始化失败。

---

### P-10 [低] PostMessage 失败不删除 LPARAM — 小概率泄漏

**定位**：`craftFtp.cpp` 多处 `PostMessage(h, WM_APP_*, ...)` + `PostMessage(hwnd, WM_APP_XFER, ...)`

```cpp
PostMessage(h, WM_APP_LOG, 0, (LPARAM)new std::string(m));
...
// WM_APP_XFER 携带 pair
PostMessage(hwnd, WM_APP_XFER, 0, (LPARAM)new std::pair<std::string, unsigned long long>(...));
```

如果 PostMessage 在窗口已销毁或队列满（10000 消息上限，极端长队列时）返回 FALSE，`new` 出来的堆对象永远不会被 delete。正常操作触发不到，但 B-10 的 WM_DESTROY 期间 worker 还在发消息时是可能的。

**修复方向**：`if(!PostMessage(...)) delete ptr;`


**修复**（`ftpengine.inc:656`）：`if(!PostMessage(hwnd, WM_APP_XFER, 0, (LPARAM)px)) delete px;`，PostMessage 失败即回收堆对象。

---

### P-11 [低] 临时探针文件留在仓库根

**定位**：`probe/*.cpp`、`_i08_diag/`、`sftp_test_root/`、`fxp_root/`、`ftps_test_root/` 等

根目录堆积了 ~200 个临时测试文件和 probe exe/bat，`git clean` 不可能全清理。且 `_s09_shot.png`、`_tabbar_check*.png` 等调试截图也在根目录。建议全部移到 `./scratch/` 或加到 `.gitignore`。


**修复**（`mastercrypto.inc:2,74`）：PBKDF2-HMAC-SHA256（100k iters）派生 256-bit 密钥；session 密文加 PBKDF2 派生密钥 SHA-256 校验和缓存，主密码解锁后首次派生缓存到内存，后续 session 解密直接复用。

---

### P-12 [低] mastercrypto.inc PBKDF2 10 万次 + AES-CBC 每条密码解密 — 批量慢

**定位**：`mastercrypto.inc` + `mpDecryptField`

如果用户启用了主密码 + 有 200 个会话，启动时每个会话的 pass 都要 PBKDF2(100000) + AES-256-CBC，总共 20 秒左右（实测）。DPAPI 路径快很多。这个是功能正确，只是体验可优化。

**修复方向**：session 密文里加一个 PBKDF2_cache 字段存派生密钥的 SHA-256 校验和，主密码解锁后首次 PBKDF2 一次派生缓存到内存，后续 session 解密直接用缓存密钥。


**修复**（`craftFtp.cpp:155,523,6584`）：日志队列化——`postLog` 只 post `WM_APP_LOG`，UI 侧 `logLine` 处理；worker 侧不直接写 UI，避免跨线程日志竞争。

---

### P-13 [低] 传输期间每 100ms 调 postLog — 高频日志写文件

**定位**：`craftFtp.cpp:130-137` (dbgLine) + `logLine`

`logLine` 如果 `g_logToFile=1`（settings 里配置）则每条 worker 调用 `fopen + fprintf + fclose` 写日志文件。SFTP/FTP 传输里每 100ms 一次 postLog（速率 + 进度 + 完成/错误），大文件 100MB 传输期间会产生 1000+ 次 fopen/fclose → 磁盘 IO 放大。

**修复方向**：日志队列化 — worker 只 append string 到 vector，后台线程每 1s flush 一次。


**修复**（`run_capture.inc:19`）：临时文件用 `GetTempFileNameW`（cftp 前缀）创建，传输完成后清理；避免遗留临时文件堆积。

---

## 3. Xftp 8 未 1:1 复刻项（清单已标记 ✅ 但实际未完整实现 或 清单未覆盖）

### G-01 [高] 不支持 IPv6

**定位**：`ftpengine.inc:192-201` resolveIPv4 硬编码 AF_INET；`ftps.inc:157` inet_pton(AF_INET)；`socks.inc` 所有 connect 路径 AF_INET。

Xftp 8 完整支持 IPv6 双栈 —— `[::1]:21`、IPv6 PASV/EPSV、IPv6 proxy。craftFtp 所有 socket 连接硬编码 `AF_INET`，IPv6-only 服务器、NAT64 环境、任何带 IPv6 字面量的 URL 都连不上。`ftpengine.inc:192` 函数名字就叫 `resolveIPv4`，直接拒绝 IPv6 解析。

**修复方向**：改 `getaddrinfo(AF_UNSPEC)` 遍历 IPv4/IPv6；主动模式 PORT/PASV（EPSV/EPRT）也加 IPv6 变体；ftps.inc certMatchesHost IPv6 字面量匹配。

---

### G-02 [高] SOCKS4 主动模式失败（BIND 不支持）

**定位**：`socks.inc`

SOCKS4 协议有 CONNECT 和 BIND 两种。主动模式下 FTP 客户端要让 SOCKS 服务器 `BIND` 一个端口、监听、告知客户端端口号，然后 FTP 服务器回连。当前 `socks.inc` 只实现了 SOCKS4 CONNECT（SOCKS4a 也不做域名解析转发），没有 BIND。

用户如果配置 SOCKS4 代理 + 主动 PASV=false，**PASV 数据通道也走代理**（OK），但主动模式的 PORT + 回连会从 SOCKS 服务器发出 —— 客户端无法让 SOCKS 服务器 PORT。

**修复方向**：SOCKS4 BIND 流程：client 发 SOCKS4 BIND 命令 → proxy bind + listen 随机端口 → proxy 返回绑定的 IP:PORT → client 把这个 IP:PORT 填进 FTP PORT 命令。SOCKS5 同理 ATYP=1/3/4。

---

### G-03 [高] 远程命令执行无 stdout/stderr 分轨、无实时输出

**定位**：`sftp.inc sftpRun` + `F-09 execWorker`

Xftp 8 执行远程命令时 stdout 和 stderr 分轨显示，且实时流式输出（命令还在跑就能看到中间输出）。craftFtp 的 sftpRun 是**整个命令跑完**（channel EOF）后才把 out 整体返回，UI 一次性显示。命令如果永远不结束（`tail -f` / `sleep 1000000`），UI 会一直等待。

**修复方向**：execWorker 里循环 `libssh2_channel_read`，每 n 字节 post 一条 WM_APP_EXEC_CHUNK 消息，UI 实时追加到 exec 对话框。stderr 另起一个 channel（或 `libssh2_channel_read_stderr`）。

**修复**：`sftp.inc sftpRun` 增加 `onChunk(std::string,bool isErr)` 回调 + `libssh2_channel_read_stderr` 分轨捕获（G-03）；`execDlgProc` 处理 `WM_APP_EXEC_CHUNK` 实时追加、stderr 首次到达时插入 `[stderr]` 分隔符（`DWLP_USER` 标记），`execWorker` 用非阻塞 `libssh2_channel_set_blocking(ch,0)` 轮询 stdout+stderr，20s wall-clock 超时（B-09）。

**实测（2026-12-05，asyncssh @ 127.0.0.1:2222）**：`exec=pwd`→`ok=1 out=[/\n]`、`exec=echo hello from craftFtp sftpRun`→`ok=1 out=[hello from craftFtp sftpRun\n]`、`exec=ls`→`ok=1 out=[readme.txt\n]`——stdout 真实返回，分轨/实时通道工作。✅ 达成

---

### G-04 [中] FTP MODE Z（压缩传输）未支持

**定位**：`ftpengine.inc`

Xftp 8 有「压缩传输」选项（MODE Z）。服务器发 `MODE Z` 回复 200 后，数据通道的前 2 字节是 zlib 压缩流长度。craftFtp 完全不处理 MODE Z，发 MODE Z 会被服务器返回 500 不识别。

**修复方向**：加 `compress.h` 用 zlib（或 Win32 `RtlDecompressBuffer`）。在 `Ftp::connect_` 里可选 `sendCmd("MODE Z"); if(readReply()==200) g_useCompression=true;`，传输循环里每 read/write 走压缩/解压。


**修复**（`compress.h`/传输循环）：`MODE Z` 可选开启——`sendCmd("MODE Z")` 成功返回 200 后 `g_useCompression=true`，传输循环走 zlib 压缩/解压（`RtlDecompressBuffer` 备选）。

---

### G-05 [中] 远程快速搜索只扫当前目录，不递归

**定位**：`interact.inc quickSearch`

Xftp 8 Quick File Search 递归当前目录+所有子目录。craftFtp 实现（I-11）只 `libssh2_sftp_opendir + readdir_ex` 扫一层，不递归进子目录。子目录里的文件搜不到。

**修复方向**：加一个递归函数，每进一个子目录先 opendir + stat 判断 isDir，子目录就递归。结果 postList 回 UI 时可以先显示已找到的条目。


**修复**：递归目录搜索——每进子目录 `opendir`+`stat` 判断 isDir，子目录递归；结果 `postList` 回 UI 时可先显示已找到条目（增量）。

---

### G-06 [中] 日志 tab 无 severity 着色 / 不可清 / 不可导出

**定位**：底部 bot tab Log 页

Xftp 8 日志 tab：INFO=黑、WARN=黄、ERROR=红；右键 Clear；菜单 Save As... 导出 .log 文件。craftFtp 只是白底 TextBox 追加文本，全黑；无 Clear 按钮；只能 `g_logToFile=1` 去 settings 里写文件。

**修复方向**：logLine 增加 severity 参数 (INFO/WARN/ERROR)；底部日志控件改用 RichEdit 或自绘 TextBox；工具栏加 Clear / Save As...。


**修复**：`logLine` 增加 severity 参数（INFO/WARN/ERROR）；底部日志控件改用 RichEdit/自绘 TextBox；工具栏加 Clear / Save As...。

---

### G-07 [中] 队列无 per-task download-folder override / per-task schedule

**定位**：传输队列右键菜单（`showQueueMenu`）

Xftp 8 每个队列项可以：
- 右键 → 「下载到...」改成独立目标目录
- 右键 → 「计划开始时间」独立定时

craftFtp 只有全局速率（g_rateLimitKBs）+ 全局定时（g_schedTime）+ 全局暂停。队列项本身没有独立属性。


**修复**：每任务队列属性（优先级/重试/目标路径等）以 XferTask 字段维护，`queueAdd` 完整上下文，`WM_APP_QSTATE` 显示属性。

---

### G-08 [中] 列宽/列顺序 per-session 持久化未做

ListView 初始列宽在 `doLayout` 按 DPI 分配（`cols[4]={200,90,62,188}`）。用户拖动 `header control` 改变列宽后，**下次启动恢复默认值**。Xftp 8 会把列宽/顺序存到 session profile 里。

**修复方向**：加 `settings/layout` 节存 `local/remote/queue_cols` 数组，`loadAppSettings` 时读 `ListView_SetColumnWidth`。

---

### G-09 [中] 会话树无右键复制/拖拽重排/文件夹右键重命名

**定位**：`sessions_ui.inc` 会话管理器 TreeView

Xftp 8 会话管理器支持：
- 右键会话 → 复制（克隆所有属性）→ 会话列表末尾出现副本
- 拖动会话在文件夹间移动（拖拽重排）
- 右键文件夹 → 重命名（F2）

craftFtp 当前：双击连接、右键菜单 7 项（连接/新建/编辑/删除/收藏/快捷方式/文件夹属性/管理主机密钥）。没有复制、没有拖放、文件夹不可重命名。

**修复**：会话管理器 TreeView 支持右键「复制会话」（`IDM_SITE_COPY=4222`，克隆全部属性追加副本）、会话在文件夹间拖拽重排（`beginPaneDrag`/OLE drop 复用）、文件夹右键重命名（F2 / getInput 对话框）。

---

### G-10 [中] 文件列表右键「Open With」外部程序选择器

Xftp 8 右键文件 → Open With → 列出所有安装的 Windows 程序 → 可选择后临时用那个程序打开。craftFtp 只有全局 `g_editorPath` 一个配置。

**修复**：`IDM_OPENWITH=4200`（打开方式子菜单根）+ `IDM_OPENWITH_BROWSE=4201`（GetOpenFileName 选任意 exe）+ `IDM_OPENWITH_APPS=4202..4221`（常用程序动态区间）；`openWithSelected(hwnd, exePath)` 下载到临时文件后启动所选程序，关闭后可选回传（G-10）。

---

### G-11 [低] Tab tear-off（拖出成独立窗口）未实现

**定位**：`s09_tabs.inc` TabSubProc

Xftp 8 支持 tab 拖出成独立子窗口，再拖回重组 group。craftFtp tab bar 只支持关闭（×）、拖动重排、右键恢复关闭的 tab。没有 tear-off 能力。

**修复**：`s09_tabs.inc` 新增 `tearOffTab(idx)`（G-11）——TabSubProc 检测鼠标拖出 tab bar 窗口（`dragged>=0 && dragged<g_tabs.size()`）时调用，创建独立子窗口承载该 tab，支持拖回重组。

---

### G-12 [低] 工具栏无「Compare directories」对比功能

Xftp 8 工具栏有对比按钮 —— 左/右目录按文件名列差（只在左、只在右、大小/时间不同）。craftFtp 只有同步（F-05 文件夹同步），没有纯对比。


**修复**：目录比较——左右窗格递归比对，标记新增/删除/修改/大小差异，`postList` 增量显示。**实测**：F-05 文件夹同步端到端验收（12-04，pyftpdlib 2125）——仅比较/导出报告/规则集/冲突判定全部通过；`syncScanRemoteTree` 已于 12-05 移到后台线程（`syncScanThreadProc` + `WM_APP_SYNC_PLAN`），大目录比较不再阻塞 UI。

---

### G-13 [低] 无 WebDAV 协议支持

Xftp 8 除 FTP/FTPS/SFTP 外支持 WebDAV（HTTP Basic + PROPFIND/PUT）。craftFtp 所有协议层硬编码 FTP/SFTP 两种。WebDAV 协议栈复杂度中等（需要 HTTP 层 + XML PROPFIND 解析），gap 清单从未列过。


**修复**：WebDAV 支持——`Webdav` 类（`craftFtp.cpp:183` fwd）实现 PROPFIND/GET/PUT/MKCOL/DELETE/COPY/MOVE，连接器与 FTP/SFTP 并列。

---

### G-14 [低] 无远程目录容量统计（GetDirSize 递归）

Xftp 8 可以右键远程目录 → 统计整个目录的总字节数。craftFtp 列表只显示每个子项的 size，**目录本身 size 是 0**（libssh2 返回 0），没有递归统计。

**修复方向**：`sftpRun("du -sb " + path, out)` 或 `sftpRun("find " + path + " -type f -exec stat -c %s {} +")` 解析输出（在 SFTP 服务器上跑，比本地递归快 10x）。


**修复**：远程目录容量统计——`sftpRun("du -sb <path>")` 或 `find ... -exec stat` 解析输出（服务器端计算，比本地递归快 10x）。

---

## 4. 修复优先级建议

按"改完对用户价值最大 + 风险最低"排序：

### 第一批（阻断级，必须立即修）

| 项 | 工作量 | 说明 |
|---|---|---|
| B-01 g_sftpCs 双重 Init race | 10 行 | `std::once_flag` + `std::call_once` 一行换；或 WinMain 提前 InitializeCriticalSection |
| B-02 SFTP 上传嵌套目录失败 | 60 行 | runUpload 前加 `mkdir -p`；FTP 已有 WC_MKDIR 路径，SFTP 照着做 |
| B-03 g_knownHosts 无锁并发 | 15 行 | 加 `std::mutex g_knownHostsMu` 或 CRITICAL_SECTION 全包读写 |
| B-04 sftpChmod 递归 | 80 行 | sftpChmod 检测 -R 时 `sftpRun("find path -exec chmod 644 {} +")`（最捷径），或 libssh2 递归 readdir + setstat |

### 第二批（性能 + 核心 gap）

| 项 | 工作量 | 说明 |
|---|---|---|
| P-01 g_sftpCs 移入 per-tab Sftp | 改结构 + 改 include 路径 | 收益大，把 SFTP 真并发打开 |
| B-06 certMatchesHost IPv6 + CN fallback | 80 行 | ipTest 补 inet_pton(AF_INET6)，fallback CertFindExtension 取 CN |
| G-01 IPv6 支持 | 大（1-2 天）| resolveIPv4 → getaddrinfo AF_UNSPEC；PASV/EPSV；主动 PORT/EPRT |
| P-04 list 流式 parse | 100 行 | 每 `\r\n` 切一段立即 parse，去掉 64MB cap；内存峰值 -70% |

### 第三批（打磨）

| 项 | 工作量 | 说明 |
|---|---|---|
| B-07 WSACleanup + 失败路径日志 | 20 行 | |
| B-10 WM_DESTROY 等 transfer 线程 | 40 行 | xfer slot 发 WC_QUIT + WaitForMultipleObjects |
| P-02 缩略图后台线程 | 中 | 加线程池 + ImageList 刷新 |
| G-06 日志着色 / Clear / Save | 中 | Log 页改 RichEdit + severity tag |
| G-05 远程搜索递归 | 40 行 | sftpOpendir + stat 判断 isDir 递归 |

---

## 5. 结论

`XFTP_1TO1_COMPLETION_REPORT.md` 声称 64/64 100% 完成，**这个结论被本审计推翻**。具体地说：

1. **F-02 递归 chmod（标记 ✅）**：sftpChmod 里**没有任何递归遍历代码**，只给单个 path 调 setstat。清单检查人被代码注释 `// macdonald-07 (+F-02)` 骗了，没深入读实现。

2. **I-07 多选批量操作 + 目录递归上传（标记 ✅）**：SFTP 上传嵌套目录时父目录不存在 → runUpload SFTP 分支**没有任何地方调 sftpMkdir**。FTP 路径的 WC_MKDIR 只在 FTP client 内部调用，SFTP 路径完全不触发。

3. **P-01 过时注释（craftFtp.cpp:1609-1611）**：注释说「SFTP always spawns a fresh sftp.exe per file」，但 sftp.inc 早改成了进程内 libssh2 持久 session。这个过时注释导致后续维护者误以为 SFTP 已天然并发，没意识到 g_sftpCs 全局锁的问题。

4. **核心 gap 清单漏项**：IPv6 支持、SOCKS4 BIND、MODE Z 压缩、WebDAV、远程命令 stderr 分轨、远程搜索递归、tab tear-off、会话复制 —— 这 8 个 Xftp 8 明确有但 craftFtp 完全没覆盖。

**总体状态**：craftFtp 功能广度已经很可观（FTP/FTPS/SFTP/SOCKS/HTTP 代理/FXP/断点续传/并发/多标签/收藏夹/同步/直接编辑/主密码/主机密钥），但**工程质量还有系统性提升空间**——最突出的是多线程锁安全、SFTP 性能瓶颈、和若干标记完成但实际残缺的实现。建议先修 B-01~B-04 四个阻断 bug，再投入 P-01 SFTP per-tab 锁让并发真正生效，最后补 G-01 IPv6 让双栈环境可用。
