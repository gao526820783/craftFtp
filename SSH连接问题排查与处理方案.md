# CraftShell SSH 连接问题排查与处理方案汇总

> **项目**：CraftShell（自研 SSH 终端，ImGui + libssh2 + ConPTY）
> **主题**：本文件汇总前面多轮工作中遇到的全部「连接服务器连不上」问题、根因与处理方案。
> **来源**：`.workbuddy/memory/2026-11-29.md`、`2026-11-30.md`、`2026-12-01.md`（工作日志）及 `待办事项.md`（P0/P1 问题清单）。
> **生成日期**：2026-12-01

---

## 0. 背景

CraftShell 是一个仿 Xshell 的自研 SSH 客户端，核心链路为：

```
Win32 窗口 → ImGui 绘制 → SshManager → SshConnection::Run()（工作线程）
        → libssh2 握手/认证/通道/PTY → 远程 shell
```

在多轮实测中，用户反复遇到「连接服务器连不上」的问题，症状各不相同（握手失败、认证失败、连上又显示已断开、卡死、输入无响应等）。本文件把这些问题的**现象 → 根因 → 处理方案 → 验证结果**按时间顺序整理，便于后续复查与防回归。

> 说明：以下问题大多不是同一个根因，而是多个独立缺陷叠加。诊断时务必逐条核对，不要因为「都是连不上」就归为一类。

---

## 1. 问题总览（快速索引）

| # | 症状 | 根因（一句话） | 状态 |
|---|------|----------------|------|
| 1 | 重启后 SSH 全连不上，端口变 0 | 会话 JSON 数字字段解析错位 | ✅ 已修复 |
| 2 | 认证方式/keepalive 重启后丢失 | 数字字段同样归零 | ✅ 已修复 |
| 3 | 特殊字符字段重载即损坏 | JSON 转义只写不读 | ✅ 已修复 |
| 4 | 密钥认证重启后失效 | keyPath 保存但从不加载 | ✅ 已修复 |
| 5 | SSH 输出不显示、按键发不出 | 连接 ID 错位（connId 对不上） | ✅ 已修复 |
| 6 | SSH 握手失败（所有连接） | keepalive_config 在握手前调用 | ✅ 已修复 |
| 7 | 连接被拒误报「握手失败」 | select 后未检查 SO_ERROR | ✅ 已修复 |
| 8 | 密钥认证失败（OpenSSH 新格式） | libssh2 只认经典 PEM/PPK | ✅ 已修复 |
| 9 | ssh-keygen 转换失败 exit 259 | 临时文件未登记 RAII + 权限过宽 | ✅ 已修复 |
| 10 | 认证仍失败（username/password） | CreateProcess 未前置 exe 作 argv[0] | ✅ 已修复 |
| 11 | 需要 MFA 却无法输入验证码 | keyboard-interactive 丢弃服务器提示 | ✅ 已修复 |
| 12 | 连接失败后终端无可见反馈 | 连接过程/失败原因未打印 | ✅ 已修复 |
| 13 | 连上又显示「已断开」 | 状态后缀由多入口维护不一致 | ✅ 已修复 |
| 14 | Ctrl+R 后点标签窗口卡死 | UI 线程 join 工作线程死锁 | ✅ 已修复 |
| 15 | 关窗口卡死（等待 20s） | 阻塞 read 无法被打断 | ✅ 已修复 |
| 16 | 已连接窗口输入响应极慢 | 阻塞 read 250ms 超时过长 | ✅ 已修复 |
| 17 | 连不上后只留错误、无本地终端 | Xshell 会落到本机提示符 | ✅ 已修复 |
| 18 | 连接过程随机握手失败 | WSAStartup/WSACleanup 每连接配对 | ✅ 已修复 |
| 19 | 窗口尺寸调整失效 | Resize 不发 window-change | ✅ 已修复 |
| 20 | 64 位 socket 句柄被截断 | `(int)` 强转丢失高 32 位 | ✅ 已修复 |

---

## 2. 各问题的详细根因与处理方案

### 问题 1：重启后 SSH 全连不上，端口变 0

- **现象**：程序重启后，所有 SSH 会话的端口都被改成 0，导致连不上。
- **根因**：`src/sessions.cpp` 的 `extract("port")` 只取**引号包住**的值。保存时写的是裸数字 `"port":22`，`extract` 跳过 `22` 命中下一个键名 `"username"`，`atoi("username") == 0`。
- **处理**：数字字段改用专门解析器 `ReadJsonInt()`，不再复用字符串 `extract`；port 保持 22/2222，加载时归一化非法值。
- **验证**：脚本复现确认，修复后端口往返无损。
- **位置**：`src/sessions.cpp:210-211`（Load）、`:254`（Save）。

### 问题 2：认证方式/keepalive 重启后丢失

- **现象**：用户设置的 `authMethod`、`keepAliveSec` 重启后丢失，keepalive 被静默禁用。
- **根因**：与问题 1 同根因。`extract("authMethod")` 返回 `"keepAliveSec"` → `atoi` = 0；`extract("keepAliveSec")` 返回 `"useCompression"` → 0。
- **处理**：`authMethod` / `keepAliveSec` 同样走 `ReadJsonInt()`；`--sessiontest` 验证 3 / 45 往返无损。
- **位置**：`src/sessions.cpp:232-235`、`:270-273`。

### 问题 3：特殊字符字段重载即损坏

- **现象**：含反斜杠/引号的 `name/host/username/keyPath/group/password` 重载后变成带 `\` 的字面量；`autoRun`（换行分隔多条命令）保存的 `\n` 重载成两个字符 `\`+`n`，发送时多条命令粘成一条非法命令。
- **根因**：`JsonEscape` 把 `"`/`\`/换行/控制字符转义保存，但 `extract` 从不反转义。
- **处理**：新增 `JsonUnescape()`，字符串字段反向还原；`autoRun` 的 `\n` 还原为真换行。
- **位置**：`src/sessions.cpp:204-214`（`extract`）、`JsonEscape`、`:254-279`。

### 问题 4：密钥认证重启后失效

- **现象**：所有密钥认证会话重启后 `keyPath` 清空，密钥登录失效。
- **根因**：Save 写入 `keyPath`，但 Load 中无 `extract("keyPath")`。
- **处理**：Load 补读 `keyPath` 并接上反转义。
- **位置**：`src/sessions.cpp:258`（Save）、Load 补 `extract("keyPath")`。

### 问题 5：SSH 输出不显示、按键发不出、连接关不掉

- **现象**：SSH tab 建立后，远程输出不显示，按键发不出，也无法关闭连接。
- **根因**：**连接 ID 错位**。`t.connId = "ssh_" + nextTermId_++`，而 `SshManager::Connect()` 用自己独立的 static counter 从 `ssh_0` 开始分配，且调用处丢弃了 `Connect()` 的返回值。结果第一个 SSH tab 是 `ssh_1`，真实连接是 `ssh_0`。
- **处理**：`t.connId` 改为 `ssh_.Connect(cfg)` 用返回的真实 id，并由 `ConnectWithId()` 用同一 id 注册；输入/关闭/Resize/输出匹配全部对齐。同步修正所有 lambda 捕获的 `cid`。
- **位置**：`src/app.cpp:3319`、`:4006`、`src/ssh.cpp:455-461`。

### 问题 6：SSH 握手失败（P0 根因，影响所有连接）

- **现象**：连接任何 SSH 服务器都在握手阶段失败，报「SSH 握手失败: Unable to exchange encryption keys」（错误码 -8）。
- **根因**：`libssh2_keepalive_config()` 在 `libssh2_session_handshake()` **之前**调用。libssh2 1.11.x 中，keepalive 配置在 KEXINIT 之前会破坏密钥交换。
- **处理**：`keepalive_config` 移到握手之后调用（实际 keepalive 包仍由 I/O 循环中的 `libssh2_keepalive_send()` 发送）。
- **验证**：最小化复现——握手前配置 → `handshake=-8`；握手后配置 → `handshake=0 / HANDSHAKE_OK`。
- **位置**：`src/ssh.cpp:288-294`（原 `:243-245`）。
- **关键经验**：**libssh2 的 keepalive_config 必须在 handshake 之后调用**；诊断 libssh2 问题要用 `libssh2_session_last_error()` 拿真实错误码，别信上层包装的泛化错误信息。

### 问题 7：连接被拒误报「握手失败」

- **现象**：服务器拒绝连接时，程序误报「SSH 握手失败」，掩盖了真正的「连接被拒」。
- **根因**：connect 的 `select()` 返回可写后未校验真实连接结果；且 `getaddrinfo` 只取第一个地址。
- **处理**：select 返回可写后用 `getsockopt(SO_ERROR)` 校验真实连接结果，失败直接报「连接失败: <code>」并清理 socket；同时遍历 addrinfo 链表逐个尝试。
- **位置**：`src/ssh.cpp:229-247`、`:265-276`。

### 问题 8：密钥认证失败（OpenSSH 新格式私钥）

- **现象**：握手成功后 `libssh2_userauth_publickey_fromfile()` 返回 -1、错误码 0、空消息；同密钥用系统 `ssh` 认证却成功。
- **根因**：用户密钥 `ga_rsa` 是 OpenSSH 7.8+ 默认格式（`BEGIN OPENSSH PRIVATE KEY`），libssh2 1.11.2 WinCNG 后端只认经典 PEM（`BEGIN RSA PRIVATE KEY`）和 PPK。
- **处理**：新增 `FindSshKeygen()` / `ConvertOpenSshKeyToPem()` / `Libssh2KeyPath()` / `PemKeyGuard`：检测 OPENSSH 格式 → 复制到 `%TEMP%` → 收紧 ACL（仅当前用户）→ `ssh-keygen -p -m PEM` 转换 → libssh2 用临时 PEM 认证 → RAII 自动删除。原始密钥文件绝不改动。
- **验证**：转换后 PEM 完整链路 handshake→auth→channel→PTY→shell 全通，读到阿里云登录横幅。
- **关键经验**：**libssh2 不支持 OpenSSH 新格式私钥**——这是高频坑，用户密钥大多是 ssh-keygen 默认生成的 OPENSSH 格式。诊断时先看私钥文件头。

### 问题 9：ssh-keygen 转换失败 exit 259

- **现象**：用户实测报 `ssh-keygen 转换私钥失败 (exit 259)`。
- **根因**：`Libssh2KeyPath()` 在转换失败时直接 return，没把临时路径登记进 `PemKeyGuard`，临时文件泄漏；下次重连同名文件触发 ssh-keygen 的 `Overwrite (y/n)?` 提示，`CREATE_NO_WINDOW` 下无 stdin → 卡住 → 259。
- **处理**：guard.path 在转换前登记、文件名加原子序号、转前 DeleteFile、喂 stdin `y\n`、捕获 stderr 显示真实原因。ACL 也修正为「写内容后再设」（`CREATE_ALWAYS`/`ofstream::trunc` 会重置 ACL）。
- **关键坑**：ssh-keygen `-p` 遇到已存在文件必问 Overwrite；无 stdin 时返回 259。临时文件必须 RAII 无条件清理。

### 问题 10：认证仍失败（username/password）

- **现象**：用户实测仍报 `认证失败: Authentication failed (username/password)`。
- **根因**：两处 `CreateProcessA` 的 `lpCommandLine` 只传参数串（`-p -f ...` / `-t ed25519 ...`），**没前置 exe 作为 argv[0]**。Windows 不自动加，CRT 把第一个 token 当 argv[0]，ssh-keygen 因无操作命令**默认生成一把全新 ed25519 密钥**——拿新密钥认证必然失败。
- **处理**：两处都用 `"\"" + exe + "\" " + args` 前置 exe。`GenerateSshKeyPair()` 同样问题一并修。
- **验证**：端到端复现程序用修复后的确切逻辑跑通 `ssh-keygen 转出 BEGIN RSA PRIVATE KEY → handshake → auth → channel → PTY → shell`，读到阿里云登录横幅；派生公钥与 `ga_rsa.pub` 一致（均为 ssh-rsa）。
- **关键经验**：Windows `CreateProcess(lpApplicationName, lpCommandLine, ...)` 即使给了 lpApplicationName，子进程命令行也是 lpCommandLine 原样，argv[0] 必须自己前置 exe，否则参数整体错位。ssh-keygen 无操作命令时默认生成新密钥（ed25519），极具迷惑性。

### 问题 11：需要 MFA 却无法输入验证码

- **现象**：服务器 keyboard-interactive 认证（如 OTP/MFA）时，无法输入一次性验证码，且丢弃服务器提示文本。
- **根因**：原代码把所有 prompt 都用保存的静态密码回答，且丢弃服务器提示。
- **处理**：`SshConfig` 新增 `InteractiveCallback`；`TryKbdInt` 收集服务器 name/instruction/prompts 文本，通过回调请求 UI 输入；App 侧照搬 hostkey 跨线程弹窗模式（`mfaPrompt_` + mutex + cv + `DrawMfaPrompt()`），弹窗显示服务器提示并逐项收集答案，120 秒超时兜底。无回调时仍用配置的密码回答所有 prompt（向后兼容）。
- **位置**：`src/ssh.h:24-45`、`:70`；`src/ssh.cpp:~545`；`src/app.h:~450`；`src/app.cpp:~1500`、`:506`、`:4065`、`:4828`。

### 问题 12：连接失败后终端无可见反馈

- **现象**：连接过程/失败原因在终端里没有任何可见反馈，用户「按 Ctrl+R 不知道重连了没有」。
- **根因**：连接开始时未打印提示，失败原因只在弹窗/状态栏，终端里看不到。
- **处理**：`SshConnection::Run()` 开头用 `onData_` 发 `Connecting to host:port...`；`ConnectAndOpenShell` 失败时在 `onExit_` 之前发 `Could not connect to 'host' (port N): <error_>`。复用 manager 级 `onData_` 按 conn id 分发到对应标签终端，不改 `SshConfig`/接口。
- **注意**：`3.28.61.151:6622` 实测 TCP+ICMP 均不通（Xshell 报 Connection failed 是对的），与 `dev 新 101.37.90.21` 是不同机器。

### 问题 13：连上又显示「已断开」

- **现象**：终端里已经是 `root@dev:~$`，标签仍写 `dev 新 (已断开, 将重连)`。
- **根因 1（主因）**：`(已断开, 将重连)` 只在退出事件里加、在 `ReconnectActive()` 里删，而**自动重连定时器走的是 `OpenSessionInTab()`**，它不清理标题后缀。重试成功后没有任何代码把后缀去掉 → 标签长期与真实状态矛盾。
- **根因 2（潜在）**：id 空间不统一——真实连接用 `SshManager::ReserveId()`（`ssh_0, ssh_1…`），而启动还原的空闲标签用 `"ssh_" + nextTermId_++`，两者会撞号。撞号后 A 标签连接的 exit 事件会把 B 标签标成已断开，数据也可能喂到别的标签。
- **处理**：
  - `OpenSessionInTab()` 一进入就剥掉 `(已断开…)`/`(本地)` 并清 `reconnectPending`；`DrainPendingData()` 里检测到 `State()==Connected` 时再兜底清理一次（同时重置 retry 预算、`alive=true`）。
  - `OpenSessionInactiveTab()` 改用 `ssh_.ReserveId()`，所有 ssh id 单一来源。
  - 追加防御：exit 处理里若该 id 的连接对象仍处于 `Connected/Connecting`，视为过期/重复事件直接忽略。
- **位置**：`src/app.cpp:4290-4305`（Connected 清理）、`:4245-4255`（过期 exit 守卫）、`:4988-5007`（进入连接即清后缀）、`:5092-5097`（id 统一）。
- **经验**：状态后缀必须由「状态机」统一维护（进入 X 状态清/加），不能只在某一个入口里加、另一个入口里删。

### 问题 14：Ctrl+R 后点标签窗口卡死

- **现象**：按 Ctrl+R 再点其他标签，整个窗口卡死；截图显示状态栏「已连接」、标签绿色，但终端仍是「会话已还原，点击 重新连接」。
- **根因**：UI 线程 `ReconnectActive()` → `ssh_.Close()` → `SshConnection::Close()` 的 `thread_.join()`；旧连接 worker 若卡在 `RequestInteractive`/`RequestHostKeyDecision` 的 cv 等待（等 UI 帧画弹窗），就形成「UI 等 worker、worker 等 UI」的互锁，DB 超过 120s 才超时。
- **处理**：新增 `App::CancelPendingPrompts()`（把未决 prompt 标记为 decided/取消并 notify 两个 cv）+ `CloseConnection()`/`CloseAllConnections()` 包装，所有 6 处 UI 侧 `ssh_.Close*` 改走包装。两个 Draw*Prompt 在被取消时 `CloseCurrentPopup()`，清掉残留 modal。
- **关键经验**：任何「UI 线程 join 工作线程」的路径，都必须先释放工作线程可能等待的 UI 回调（模态弹窗/条件变量），否则必死锁。

### 问题 15：关窗口卡死（等待 20 秒）

- **现象**：关闭正在连接的窗口卡死约 20 秒。
- **根因**：`SshConnection::Close()` 只设 `wantClose_` 就 join，worker 阻塞在 `libssh2_channel_read`（socket 超时 20s）导致 join 等满 20s。
- **处理**：`closingSock_` 原子发布 socket，`Close()` 从 UI 线程 `shutdown(s, SD_BOTH)` 立即打断阻塞 recv/send，再 join。
- **位置**：`src/ssh.cpp`。

### 问题 16：已连接窗口输入响应极慢

- **现象**：已连接窗口键盘输入响应极慢（约 250ms 延迟，用户反馈「不够丝滑」）。
- **根因**：同一阻塞 read 问题。进入 I/O 循环后 `libssh2_session_set_timeout(sess, 250)`，250ms 内到达的按键要等这一轮 read 超时才被 `writeQ_` 发送。
- **处理**：进入 shell 后把 session timeout 设为 **10ms**，read 最多阻塞 10ms，worker 每 10ms 必查一次写队列；同时 read 改为小循环批量 drain 一次收完，并去掉额外 `Sleep(10)`。握手/认证阶段仍用 `cfg.timeoutMs=20s`，不受影响。
- **验证**：编译通过，替换 exe 后输入响应明显提升。
- **关键经验**：libssh2 阻塞 read 在交互循环里必须配短超时或 shutdown 才能响应输入和及时关闭。

### 问题 17：连不上后只留错误、无本地终端

- **现象**：SSH 连不上时，Xshell 会直接在当前标签给出本机提示符（相当于开个 cmd 窗口），而 CraftShell 只留一句错误/「点击重连」。
- **根因**：缺少 Xshell 式的「连接失败回落本地终端」行为。
- **处理**：
  - `App::FallbackToLocalShell(int ti)`：在**同一个标签**里把死掉的 SSH 连接替换成 `cmd.exe` 的 ConPTY 本地 shell。保留原终端输出（错误信息仍在屏上），追加一行「连接失败，已切换到本地终端；Ctrl+R 重新连接该会话」；`t.kind` 置 0、`connId` 换成 `local_N`、标题加「 (本地)」；`sessionId` 保留，所以 Ctrl+R 仍能重连原会话。
  - 触发点：`DrainPendingData()` 的 exit 处理里，SSH 标签既不能自动重连（`wantReconnect==false`）且非退出程序时调用。自动重连预算耗尽后同样会落到这里，所以「重试 3 次仍失败 → 本地终端」。
  - 新增 `manualClosed_` 集合：`CloseConnection()` 记录主动关闭的 connId（Ctrl+D / 工具栏断开 / 关标签 / Ctrl+R）。主动关闭不触发回退，且 `wantReconnect` 也跳过——顺手修掉 Ctrl+D 后仍会自动重连的问题。
  - `ReconnectActive()`：从本地回退态回到 SSH 前先 `Close()` 并移除对应的 `localPtys_` 条目（否则 powershell/cmd 进程泄漏）；标题同时剥离「 (已断开…)」和「 (本地)」。
- **验证**：编译通过，exe 已替换（00:18）。
- **经验**：任何「退出即回退/重连」的逻辑都要配一个「这是用户主动关闭」的标记，否则 Ctrl+D、关标签会误触发。

### 问题 18：连接过程随机握手失败（Winsock 生命周期）

- **现象**：需要 MFA 的连接报「SSH 握手失败: Unable to exchange encryption keys」且不弹 MFA 窗口。
- **根因**：`ConnectAndOpenShell()` 每个连接都 `WSAStartup` 并在所有错误/成功路径 `WSACleanup()`。Winsock 是**进程级**资源！日志证实每次 Ctrl+R 触发两次重连（WM_COMMAND accelerator + WM_KEYDOWN 兜底，去抖只在后者）。连接 A 失败退出 `WSACleanup()` → 连接 B 正在握手 → Winsock 失效 → 假 KEX_FAILURE(-8)。独立 C 复现（同 libssh2，阻塞/非阻塞两种）握手都成功，证明库与 OpenSSH 9.9 兼容，问题在自家的 Winsock 生命周期。
- **处理**：`EnsureLibssh2Init()` 用 `std::call_once` 做一次 `WSAStartup`+`libssh2_init`；删除全部 8 处 `WSACleanup` 和每连接的 `WSAStartup`；进程退出时系统回收。
- **关键经验**：WSAStartup/WSACleanup 必须进程级配对，绝不能每连接/每线程配对——并发连接互相 WSACleanup 会造成随机握手失败。

### 问题 19：SSH 窗口尺寸调整完全失效

- **现象**：拖动窗口改变大小时，远程 shell 的尺寸不更新。
- **根因**：`Resize()` 只更新原子变量，从不调 `libssh2_channel_request_pty_size()` 发 window-change；初始化时却在 `request_pty` **之前**调用 `request_pty_size`，服务端在无 PTY 时直接忽略。
- **处理**：初始化顺序改为 `request_pty` → `request_pty_size`；`Resize()` 持 `chanMtx_` 调用 `libssh2_channel_request_pty_size()`。
- **位置**：`src/ssh.cpp:178-181`（`Resize()`）、`:370-371`。

### 问题 20：64 位 socket 句柄被截断为 int

- **现象**：连接行为随机异常（取决于 socket 高位是否置位），偶发连接失败。
- **根因**：`socket()` 返回 `SOCKET`(UINT_PTR)，x64 下 64 位。`(int)` 强转截断后传给 `libssh2_session_handshake`/`closesocket`，高位置位时变成无效句柄。
- **处理**：`sock_` 改为 `SOCKET`，初值 `INVALID_SOCKET`；`ssh.h` 补 `#include <winsock2.h>`；socket 创建失败分支补 `WSACleanup()` 与准确错误码。
- **位置**：`src/ssh.h:107`、`src/ssh.cpp:216-221`。

---

## 3. 关键经验总结（防回归）

以下经验在排查过程中反复被验证，后续改动务必遵守：

1. **libssh2 的 keepalive_config 必须在 handshake 之后调用**，否则破坏 KEXINIT，导致所有连接握手失败。
2. **libssh2 不支持 OpenSSH 新格式私钥**（`BEGIN OPENSSH PRIVATE KEY`），必须先用 `ssh-keygen -p -m PEM` 转成经典 PEM。诊断时先看私钥文件头。
3. **Windows `CreateProcess` 的 `lpCommandLine` 必须自己前置 exe 作 argv[0]**，否则参数整体错位；ssh-keygen 无操作命令时默认生成 ed25519 新密钥，极具迷惑性。
4. **WSAStartup/WSACleanup 必须进程级配对**，绝不能每连接/每线程配对——并发连接互相 WSACleanup 会造成随机握手失败。
5. **libssh2 阻塞 read 在交互循环里必须配短超时或 shutdown**，才能响应输入和及时关闭。
6. **任何「UI 线程 join 工作线程」的路径，必须先释放工作线程可能等待的 UI 回调**（模态弹窗/条件变量），否则必死锁。
7. **状态后缀（已断开/本地）必须由状态机统一维护**，不能只在某个入口加、另一个入口删。
8. **临时文件必须 RAII 无条件清理**；ssh-keygen `-p` 遇到已存在文件必问 Overwrite，无 stdin 时返回 259。
9. **诊断 libssh2 问题要用 `libssh2_session_last_error()` 拿真实错误码**，别信上层包装的泛化错误信息。
10. **连接 ID 必须单一来源**（统一 `ReserveId()`），避免真实连接与还原标签撞号导致数据/事件串标签。

---

## 4. 附：相关提交与文件位置

- **核心源码**：`src/ssh.cpp`、`src/ssh.h`（libssh2 连接/认证/通道）
- **会话持久化**：`src/sessions.cpp`、`src/sessions.h`（JSON 读写，端口/数字字段/转义）
- **UI 与标签管理**：`src/app.cpp`、`src/app.h`（连接 ID、状态后缀、FallbackToLocalShell、CancelPendingPrompts）
- **设置**：`src/settings.cpp`、`src/settings.h`（autoReconnect / autoReconnectTries）
- **主循环/输入**：`src/main.cpp`（Ctrl+R 兜底、空闲省电）
- **构建产物**：`D:\craftShell\build\newexe\CraftShell.exe`（最新版）

> 本文件由 CraftShell 项目工作日志汇总整理，供后续复查与防回归使用。
