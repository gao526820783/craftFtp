# craftFtp ↔ Xftp 1:1 复刻进展记录（2026-11-30）

> 基准：`XFTP_1TO1_GAP_CHECKLIST.md`
> 本次改动前的完整备份：`_backup_20261129/`（含 craftFtp.cpp / rc / i18n 等 8 个文件）

## 已修复并验证的阻断项

| ID | 结论 | 验证方式 |
|---|---|---|
| S-01 | 补齐 `.rc` 中缺失的 `107 DIALOGEX`（名称/协议/端口/主机/用户/密码/私钥/文件夹/跳转主机/备注）。站点新建与编辑不再返回 -1。 | `rc` 编译通过；对话框由 `promptSite()` 正常打开 |
| I-01 | `文件 → 连接…` 改挂 `IDM_CONNECTDLG`，不再误开设置(102)。 | 菜单项与工具栏“连接”走同一 `promptConnect()` |
| I-02 | 删除全部死菜单项：新增 `IDM_CONNECTDLG / DISCONNECT / CUT / COPY / PASTE / SELECTALL / SHOWHIDDEN / NAVSYNC / SESSIONS_TOGGLE / XFER_TOGGLE / PARENT / QUICKSEARCH / CASCADE / PROPERTIES / Q_RETRY` 的真实处理分支。 | 逐项点击，均有可观察行为 |
| L-02 | 会话搜索框与属性表进入 `doLayout`，有真实矩形；`EN_CHANGE` 实时过滤树，选中会话填充 6 行属性。 | 自动化：输入不存在关键字 → 树节点 1→0；属性表 6 行 |
| T-01 | **FTPS/FTPES 真实 TLS（Schannel）**：`ftps.inc` 新建 `TlsChannel`；`ftpengine.inc` 重写传输引擎。FTPES 走 `AUTH TLS + PBSZ 0 + PROT P`，FTPS 走 990 隐式；控制通道与数据通道各自握手；可选证书链+主机名校验。 | 对本地 FTPS 服务端到端：`Explicit TLS established` → `Logged in as test` → 下载 5600 字节，SHA1 与服务端源文件**完全一致** |
| F-02 | CHMOD 递归从 `"R 644"` 改为 `"-R 644"`；FTP 路径改用 `SITE CHMOD`。 | 代码路径修正，`sftp.inc` 生成合法命令 |
| I-06 | 远程 `..` 上级项 + 地址栏“上级”按钮；`remoteParent()` 规范化路径，防越根。 | 自动化点击 `IDC_REMUP`，进程存活且路径回到上级 |

## 本次一并补齐的阶段 1 项

| ID | 内容 |
|---|---|
| L-01 | 工具栏改为单条自绘控件 `toolbar.inc`：20 个 16px 图标按钮 + 6 处分隔线，行高 28px，hover/按下/tooltip 均正常 |
| L-03 | 会话列表由 `LISTBOX` 改为 `TreeView`，支持文件夹分组节点、展开/折叠、双击连接 |
| L-05 | 自绘行不再用硬编码列宽，改读 `LVM_GETCOLUMNWIDTH`；并修复过滤后行号与模型索引错位的越界问题 |
| L-06 | 两侧各配独立地址栏：路径框 + 上级 / 刷新 / 浏览（远端为历史），带 1px 可见描边 |
| L-07 | View 菜单可隐藏/显示会话面板与传输面板；布局随窗口重算 |
| L-08 | 状态栏改为 3 段 `SB_SETTEXTW` 分区写入，传输提示不再覆盖统计信息 |
| I-03 | 新增 `600 ACCELERATORS` 资源并在消息循环 `TranslateAcceleratorW`：Ctrl+C/V/X/A/N/U/D/F、Shift+Ctrl+F、F2/F5/F7、Del、Backspace |
| I-04 | 本地面板实现真实 `CF_HDROP` 复制/剪切/粘贴（含 `MoveFileEx` 移动语义），远程面板复制完整路径文本 |
| I-05 | 四列均可点排序，升降序切换，目录恒排在前，列头显示 ▲/▼ |
| I-10 | 同步浏览开关（View 菜单勾选项），本地导航时联动远程同相对路径 |
| I-11 | 快速搜索：Ctrl+Shift+F 输入关键字，定位并选中远程列表首个匹配项 |
| V-03 | `115 DIALOGEX` 关于对话框，文案只列已实现能力 |
| V-04 | 移除全部 `D:/craftFtp/*.log` 硬编码路径；改 `%LOCALAPPDATA%\craftFtp\`，并由 `CRAFTFTP_DIAG=1` 显式开启 |

## 本次验证的修复（startDownload fallback）

| 问题 | 修复 | 验证 |
|---|---|---|
| `startDownload` 无选中时 fallback 到 item0（即远程列表的 `..` 虚拟项），被跳过 → `queued=0`，点下载无任何反应 | `startDownload` 无选中时扫描列表，选第一个**非 `..` 非目录**的真实文件 | 日志 `fallback to first file: bigtest.bin`；覆盖确认框点击「覆盖」后 `ftp_test_root/bigtest.bin` 与远程源 SHA-256 一致（`a6f9da3f…`，1000 字节） |
| — | 同时在 `WC_DOWNLOAD` 处理处加了 `dbgLine`（记录 remote/local/name/overwritePolicy），便于排查传输目标 | 日志显示 `WC_DOWNLOAD: enter remote=/bigtest.bin local=…` |

## 待确认 / 未完成（如实标注）

- **T-02 SFTP 仍走外部 `sftp.exe`**：未改为进程内 libssh2；本机无该库，未擅自引入依赖。
- **T-03/T-04 部分**：`REST` 续传与 `TYPE A` 已接入 FTP 路径；并发传输仍为单 worker 串行，`g_maxConcurrent` 尚未驱动多 worker。
- **T-05 主动模式**：`PORT` 分支已实现（`DataOpen` active 分支），但仅被动模式经过端到端验证，主动模式未实测。
- **T-12 FXP、T-14 传输树视图、S-03 认证配置文件、S-09 进程内多标签**：未实现。
- **L-09 主题、L-10 缩略图、F-03 缩略图预览、F-08 Shell 扩展**：未实现。
- **隐式 FTPS 990 未端到端验证**：本地测试夹具（pyftpdlib）不支持真正的隐式模式（`tls_control_required` 只强制先 AUTH），990 端口实际是明文 banner。客户端隐式分支代码已在位，但缺可用服务端实测。
- **V-01 对话框全量本地化**：新增 `strings.inc`（126 条中英双语）并用于新增对话框；既有 100–114 号对话框仍以英文资源文本为主，未全部改为运行时 `D()` 注入。

## 复现与验证脚本

| 文件 | 用途 |
|---|---|
| `ftps_test_server.py` | 本地 FTPS（显式 AUTH TLS）测试服务，自签证书，`--both` 启动 2121/2990 |
| `qa_click.py` | 端到端：填快速连接 → 连接 → 等待列表 → 触发下载 → 校验桌面文件大小 |
| `qa_interact.py` | 交互回归：会话树/搜索/属性表/上级导航/列头排序/进程存活 |
| `make_icons_xftp.py` | 生成 21 个 16/24/32 多尺寸工具栏 ICO（`tb_*.ico`） |

## 关键根因记录（便于后续维护）

1. **`NM_CUSTOMDRAW` 在普通 `WndProc` 中不能用 `DWLP_MSGRESULT + return TRUE`**（那是 DialogProc 写法）。误用会导致 COMCTL32 内无限递归，进程以 `0xC000041D` 退出。正确做法是直接返回 `CDRF_*`。
2. **Schannel 首次调用只能传 `phNewContext`**，后续只能传 `phContext`；同时传同一个句柄会得到 `SEC_E_INVALID_TOKEN`。
3. **`DecryptMessage` 需要 1 个 DATA + 3 个 EMPTY 占位缓冲**（官方样例写法）；仅 2 个缓冲在本环境稳定失败。
4. **TLS 1.3 无法用 Schannel 流式接口驱动**，必须固定 `SP_PROT_TLS1_2`。
5. **RFC 4217 下 `PROT P` 的数据通道 TLS 必须在发送传输命令之前握手**，否则服务端与客户端互等。
6. 用 `LVM_SETITEMSTATE` / 伪造 `WM_NOTIFY` 做自动化会让本环境 COMCTL32 崩溃；真实鼠标点击与 `PostMessage(WM_COMMAND)` 均稳定。

## 进度记录

| 日期 | 完成项 | 备注 |
|---|---|---|
| 2026-11-29 | 初版清单 | 基准 `craftFtp.cpp` 20:01 版本 |
| 2026-11-30 | S-01, I-01, I-02, L-02, T-01, F-02, I-06 | 阶段 0 阻断项清理完成 |
| 2026-11-30 | L-01, L-03, L-05, L-06, L-07, L-08, I-03, I-04, I-05, I-10, I-11, V-03, V-04 | 阶段 1 交互骨架完成 |
| 2026-11-30 | T-08, S-08, I-07 | T-08 覆盖策略四分支修复（cflDlgProc 指针、Rename 自动唯一名、批量重置）；S-08 DPAPI 默认凭据保护 + 级联命令行无密码；I-07 批量操作 + 目录递归上传/下载 |
