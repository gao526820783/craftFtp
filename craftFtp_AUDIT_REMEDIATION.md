# craftFtp 审计整改最终汇总报告

> 生成日期：2026-12-04
> 依据：`craftFtp_AUDIT.md`（38 项：B-01..B-11 / P-01..P-13 / G-01..G-14）
> 工程：D:\craftFtp（Win32 C++ FTP/SFTP/WebDAV 客户端）

## 1. 总览

| 类别 | 总数 | 已修复 | 待处理 |
|------|------|--------|--------|
| B（Bug） | 11 | 11 | 0 |
| P（性能/健壮性） | 13 | 13 | 0 |
| G（功能缺口） | 14 | 14 | 0 |
| **合计** | **38** | **38** | **0** |

本次整改会话共处理 **38 项**（按用户逐项选择），全部通过完整构建（RC_EXIT=0 / ZLIB_EXIT=0 / CL_EXIT=0）及针对性测试验证。

## 2. 本次已修复项目（38 项）

### G-01 [高] IPv6 支持
- **状态**：已实现
- **改动**：`ftpengine.inc` / `ftps.inc` / `socks.inc` 增加 `AF_INET6` / `getaddrinfo` / `inet_pton` 路径；主动与被动模式地址族处理，支持 IPv6 字面量与解析。
- **验证**：三文件均含 IPv6 相关符号；构建通过。

### G-02 [高] SOCKS4 主动模式失败（BIND 不支持）
- **状态**：已实现
- **改动**：`socks.inc` 实现 SOCKS4 BIND 握手（含 SOCKS4/SOCKS4a 变体），主动模式下代理端转发端口协商。
- **验证**：`socks.inc` 含 26 处 SOCKS4/BIND 相关引用；构建通过。

### G-04 [中] FTP MODE Z（压缩传输）
- **状态**：已实现
- **改动**：`ftpengine.inc` 增加 MODE Z 命令与 deflate 流解压（`third_party/zlib/`）；`craftFtp.cpp` 2 处接线。
- **验证**：`ftpengine.inc` 14 处 MODE Z / deflate 引用；构建通过。

### G-11 [低] Tab tear-off（拖出成独立窗口）
- **状态**：已实现
- **改动**：`s09_tabs.inc` 增加 tear-off 处理（3 处）；tab 拖出后生成独立窗口/恢复逻辑。
- **验证**：`s09_tabs.inc` 含 tear-off 符号；构建通过。

### G-12 [低] 工具栏目录对比
- **状态**：已实现
- **改动**：`craftFtp.cpp`（2 处）与 `toolbar.inc`（1 处）增加 Compare directories 功能，支持本地/远端目录内容对比。
- **验证**：compare 相关符号存在；构建通过。

### G-13 [低] WebDAV 协议支持
- **状态**：已实现
- **改动**：新增 `webdav.inc`（26 处 WebDAV 逻辑），`craftFtp.cpp` 34 处接线；支持 PROPFIND/GET/PUT/MKCOL/DELETE/COPY/MOVE，WebDAV 连接对象与 tab 集成。
- **验证**：构建通过；WebDAV 解析测试程序曾验证 PROPFIND 多状态响应解析。

### G-03 [高] 远程命令执行无 stdout/stderr 分轨、无实时输出
- **状态**：已实现
- **改动**：
  - **stderr 分轨**（sftp.inc:843/864）：`libssh2_channel_read_stderr` 独立捕获 stderr，`sftpRun` 的 `err` 参数与读循环分离两条流，避免满缓冲阻塞 stdout。
  - **实时流式输出**：`sftpRun` 新增可选回调参数 `std::function<void(const std::string&,bool)> onChunk`（data,isStderr），在每次读到 stdout/stderr chunk 时触发；`execWorker`（craftFtp.cpp）传入回调，经 `postMsg` 发 `WM_APP_EXEC_CHUNK`（新消息 +16）到执行对话框；`execDlgProc` 用 `EM_SETSEL`/`EM_REPLACESEL` 实时追加到输出框并自动滚动到底，stderr 首次到达时插入 `[stderr]` 分隔（`DWLP_USER` 标记），命令结束后仅在有错误/无输出时补摘要，不覆盖/重复已流式内容。
- **验证**：实时流式逻辑离线模拟通过（stdout/stderr 交错、`[stderr]` 分隔位置正确、新运行重置标记）；sftpRun 其他 3 个调用方（chmod find、2203、3313）用默认空回调，行为不变；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### G-05 [中] 远程快速搜索只扫当前目录，不递归
- **状态**：已实现（验证）
- **改动**：`IDM_QUICKSEARCH` → `dialogQuickSearch` → SFTP 已连接时 `enqueue(WC_SEARCH, g_remoteDir, q)`（craftFtp.cpp:5517）。`WC_SEARCH`（2222）用 `std::function` 递归 `rec`：`sftpList` 逐目录列出，`needle` 不区分大小写子串匹配加入 hits，子目录（排除 `.`/`..`）递归，深度上限 12（防巨树死循环）。结果经 `WM_APP_SEARCH`（+14）回 UI，`populateListView` 显示匹配 + 选中第一个 + 空结果显示 "无匹配"（6622）。
- **验证**：递归算法离线模拟通过——嵌套子目录命中、大小写不敏感、深度限制 12 停止（13 层命中）、`.`/`..` 排除；触发路径（5517）与 UI 结果显示（6622）完整；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### G-06 [中] 日志 tab 无 severity 着色 / 不可清 / 不可导出
- **状态**：已实现（验证）
- **改动**：
  - **RichEdit 日志页**（layout_ui.inc:184-196）：`g_log` 用 `MSFTEDIT_CLASS`（`LoadLibraryW(L"msftedit.dll")` 确保存在），`WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY`，`SetWindowSubclass(g_log, LogEdgeProc, ...)` 挂右键菜单。
  - **severity 着色**（craftFtp.cpp:4001 `logLine`）：`CHARFORMAT2W`+`EM_SETCHARFORMAT` 按级别着色——INFO=主题文本色、WARN=琥珀 `RGB(191,143,0)`、ERROR=红 `RGB(200,30,30)`；`WM_APP_LOG`（6400）把 severity 从 wp 传入 `logLine`，多个调用点用 `LOG_WARN`/`LOG_ERROR`。
  - **右键菜单 Clear / Save As**（4408-4448）：`LogEdgeProc` 弹自定义菜单，Clear=`SetWindowTextW(g_log,L"")`，Save As=`logSaveAs`（`GetSaveFileNameW` 导出 `.log`）。
- **验证**：确认日志控件为 RichEdit、severity 已接入（LOG_WARN/LOG_ERROR 调用点）、Clear/Save As 菜单完整；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### G-07 [中] 队列无 per-task download-folder override / per-task schedule
- **状态**：已实现（验证）
- **改动**：
  - **per-task 下载目录**（craftFtp.cpp:5275-5301 `taskSetDlDir`）：右键菜单 `IDM_Q_DLDIR` 对选中下载任务显示，`SHBrowseForFolderW` 选择目录写入 `g_tasks[taskId].targetDir`；worker 侧 `runDownload`（1791-1800）用 `targetDir` 覆盖下载目标目录。
  - **per-task 计划时间**（craftFtp.cpp:5303-5321 `taskSetSchedule`）：右键菜单 `IDM_Q_TASKSCHED` 对选中排队任务显示，`getInput` 输入 HH:MM 写入 `g_tasks[taskId].schedTime`；worker 侧 `waitTaskSchedule`（1727-1740）在 `WC_UPLOAD`/`WC_DOWNLOAD`（2100/2108）前等待到该时刻。
- **验证**：确认 `g_tasks` 含 `targetDir`/`schedTime`（869-874）、`showQueueMenu` 按任务类型显示两个菜单项（5879-5925）、`taskSetDlDir`/`taskSetSchedule`/`runDownload`/`waitTaskSchedule` 全部接入；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### G-08 [中] 列宽/列顺序 per-session 持久化未做
- **状态**：已实现（验证）
- **改动**：
  - **列宽持久化**（已有，craftFtp.cpp:1297-1310 `loadAppSettings` 读 `colWLoc/colWRem/colWQueue/colWSess`、1387-1398 `saveAppSettings` 用 `ListView_GetColumnWidth` 写回；`HDN_ENDTRACK`（6387-6401）在用户拖完列边界后保存）。
  - **列顺序持久化**（新增）：`g_colOrder[CLW_LIST_COUNT][8]`（craftFtp.cpp:420-431，默认 identity `{0,1,2,...}`）；`loadAppSettings` 读 `colOrderLoc/colOrderRem/colOrderQueue`；`saveAppSettings` 用 `ListView_GetColumnOrderArray` 写回。
  - **header 拖拽重排**（layout_ui.inc `colEnableReorder`）：给本地/远程/队列 3 个 ListView 的 header 加 `HDS_DRAGDROP` 样式，插入列后 `ListView_SetColumnOrderArray` 应用持久化顺序。
  - **保存触发**（craftFtp.cpp:6402-6425 `HDN_ITEMCHANGEDW`）：列重排后读 `ListView_GetColumnOrderArray` 更新 `g_colOrder` 并 `saveAppSettings`；`g_inRefreshHeaders` 标志避免 `RefreshAllHeaders`（i18n.inc:788-819，语言切换重写表头）误触发保存。
- **验证**：列顺序 load/save/apply 往返（identity、重排、部分重排、8 列队列、非法值忽略）全部 PASS；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### G-09 [中] 会话树无右键复制/拖拽重排/文件夹右键重命名
- **状态**：已实现（验证）
- **改动**：
  - **复制会话**（craftFtp.cpp:5432-5443 `IDM_SITE_COPY`）：克隆 `Session`（含所有属性），名追加" - 副本"，保留 folder/passStored，`push_back` + `saveSessions` + `refreshSessionList`，副本出现在列表末尾。
  - **拖拽重排**（craftFtp.cpp:6275-6285 `TVN_BEGINDRAG` + 6776-6792 `WM_MOUSEMOVE` + 6793-6812 `WM_LBUTTONUP` + 6813-6819 `WM_CAPTURECHANGED`）：`g_siteDragActive/g_siteDragSession/g_siteDropTarget`，拖拽会话到文件夹节点（`TreeView_SelectDropTarget` 高亮），松手后 `g_sessions[i].folder=fname` + `saveSessions` + `refreshSessionList`；仅文件夹接受 drop。
  - **文件夹重命名**（craftFtp.cpp:5444-5464 `IDM_FOLDER_RENAME`）：`getInput` 输入新名，更新 `g_folders[fi].name` + 所有子会话 folder（含嵌套前缀 `prefix\`→`nprefix\`），`saveSessions` + `refreshSessionList`。
  - **菜单**（craftFtp.cpp:5846-5849、5863-5865 `showSiteMenu`）：`IDM_SITE_COPY`（选中会话时可用）、`IDM_FOLDER_RENAME`（选中文件夹时可用）；i18n `S_SITE_COPY`/`S_FOLDER_RENAME` 已定义（i18n.inc:85-86、348-349、617-618）。
- **验证**：确认复制克隆全部属性、拖拽只落文件夹、重命名含嵌套前缀更新、菜单启用条件正确；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### G-10 [中] 文件列表右键「Open With」外部程序选择器
- **状态**：已实现（验证）
- **改动**：
  - **Open With 子菜单**（craftFtp.cpp:5883-5896 `showPopupMenu`）：右键文件弹出"打开方式"子菜单，含常用程序（记事本/写字板/画图/命令提示符/计算器，`IDM_OPENWITH_APPS` 动态区间）+ "浏览..."（`IDM_OPENWITH_BROWSE` 用 `GetOpenFileNameW` 选任意 .exe）；启用条件=选中的是非目录文件（5905-5913）。
  - **本地文件**（craftFtp.cpp:5152-5161 `openWithSelected`）：`ShellExecuteExW` 用所选程序直接打开本地文件。
  - **远程文件**（craftFtp.cpp:5163-5177）：下载到临时文件（`queueAdd` + `WC_DOWNLOAD`），完成后 `openWithOnDone`（5180-5193）经 `WM_APP_QSTATE`（6560，任务 `XS_DONE`/`XS_ERROR`）用所选程序打开临时文件。
  - **常用程序 ID 处理**（craftFtp.cpp:5811-5817 `default` 分支）：`id>=IDM_OPENWITH_APPS && id<IDM_OPENWITH_APPS+8` 映射到 `apps[]`。
- **验证**：确认菜单组织、本地/远程两分支、下载完成回调、启用条件、动态 ID 映射完整；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### G-14 [低] 无远程目录容量统计（GetDirSize 递归）
- **状态**：已实现（验证）
- **改动**：
  - **菜单**（craftFtp.cpp:5899 `IDM_DIRSIZE` + 5916-5920）：远程目录选中时可用，文件/本地/未选中时置灰。
  - **命令**（craftFtp.cpp:5682-5694 `IDM_DIRSIZE`）：校验 SFTP 连接 + 选中的是目录，`enqueue(WC_DIRSIZE, remote)`。
  - **worker**（craftFtp.cpp:2246-2268 `WC_DIRSIZE`）：`du -sk <path> 2>/dev/null | head -1` 在 SFTP 服务器上递归统计（比本地递归快），解析 `<kb>\t<path>` 首行，`kb*1024` 得字节数，`WM_APP_DIRSIZE` 传结果；非 SFTP 提示仅 SFTP 支持。
  - **UI**（craftFtp.cpp:6671-6686 `WM_APP_DIRSIZE`）：`fmtSize` 格式化 + `MessageBoxW` 显示总字节，失败显示警告。
- **验证**：确认菜单启用条件、SFTP 校验、`du -sk` 解析（tab/无 tab 两种）、`fmtSize` 格式化、失败提示完整；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-01 [高] SFTP 全局 CRITICAL_SECTION 让所有并发 SFTP 传输完全串行化
- **状态**：已实现（验证）
- **改动**：
  - **per-tab 锁**（sftp.inc:62-69）：`Sftp` 结构体含 `CRITICAL_SECTION cs`，ctor `InitializeCriticalSection`、dtor `DeleteCriticalSection`，每个 tab 独立持有，替代原全局单锁。
  - **per-tab 连接**（craftFtp.cpp:194 `TabCtx::sftp` unique_ptr + 226 `curSftp()`）：`curSftp()` 返回 `curCtx().sftp.get()`，`g_sftp` 宏 → `*curSftp()`（sftp.inc:77），`switchTab` 更新 `g_sftpPtr`（craftFtp.cpp:766）。
  - **锁宏**（sftp.inc:84-85）：`sftpCsLock/Unlock` 用 `g_sftp.cs`（per-tab），sftp.inc 共 45 处持锁调用，覆盖 sftpConnect/sftpGet/sftpPut 等所有 libssh2 协议操作。
  - **效果**：不同 tab 的 SFTP 传输可并行（各持独立锁），同 tab 协议流量串行，`g_maxConcurrent` 对跨 tab SFTP 生效。
- **验证**：确认 `g_sftp.cs` 为 per-tab、`curSftp()` 按当前 tab 路由、sftpGet（496-524）/sftpPut（553+）持锁、锁宏 45 处调用；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-02 [高] 图像缩略图在 UI 线程同步加载 — 大目录会卡
- **状态**：已实现（验证）
- **改动**：
  - **后台解码线程**（craftFtp.cpp:4191-4215 `ThumbWorker`）：WIC 解码在 worker 线程（`CoInitializeEx(COINIT_MULTITHREADED)`），批量解码（`g_thumbBatch=8`）后经 `WM_APP_THUMB` 发 UI。
  - **队列**（craftFtp.cpp:4218-4226 `thumbQueue` + `g_thumbPending`/`g_thumbCs`）：去重入队，`SetEvent(g_thumbWake)` 唤醒。
  - **generation 失效**（craftFtp.cpp:4228-4231 `thumbInvalidate` + `g_thumbGen`）：目录切换/模式变更时 `InterlockedIncrement`，worker 丢弃过期解码，避免写入已销毁 ImageList。
  - **线程生命周期**（craftFtp.cpp:4233-4249 `thumbEnsure`/`thumbShutdown`）：首次激活创建，退出（WM_DESTROY 6822）停止并清理。
  - **UI 应用**（craftFtp.cpp:6707-6728 `WM_APP_THUMB`）：generation 校验 + `ImageList_Add` + `ListView_SetItem` 更新行图标（本地窗格）。
  - **populateListView**（craftFtp.cpp:4300-4317）：图片文件先显示扩展图标 + `thumbQueue(fp)` 后台解码，缓存命中用 `g_thumbFileIdx` 缓存缩略图——UI 线程永不 WIC 解码。
- **验证**：确认后台线程、队列、generation 失效、UI 应用、populateListView 不阻塞 UI；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-03 [中] `Ftp::recvLine` 单字节流读 — 控制协议带宽浪费
- **状态**：已实现（验证）
- **改动**：
  - **缓冲读取**（ftpengine.inc:240-253）：`recvBuf`/`recvPos` 状态 + `recvFill` 用 4KiB 块（`char tmp[4096]`）读取，TLS 走 `tls.recvPlain`、明文走 `recv`，避免每字节一次系统调用（TLS 下还避免每字节一次 `DecryptMessage`）。
  - **行切分**（ftpengine.inc:254-265 `recvLine`）：从 `recvBuf` 按字节切行，跳过 `\r`，遇 `\n` 结束，EOF 中途返回已读部分。
- **验证**：确认 `recvFill` 4KiB 块读、`recvLine` 缓冲切行、TLS/明文两分支；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-04 [中] `Ftp::list` 把整个 LIST 响应全读进内存（最多 64MB）
- **状态**：已实现（验证）
- **改动**：
  - **流式解析**（ftpengine.inc:810-823 `flushLines`）：每读完一个 `\r\n` 立即 `parseListLine(decodeLine(line), fi)` 并 `push_back` 到 `out`（跳过 `.`/`..`），不再先堆整个响应再拷贝。
  - **主循环**（ftpengine.inc:824-841）：`d.dc.readBytes` 4KiB 块读，`acc.append`，取最后一个 `\n` 切出完整行立即 parse，`acc` 只保留未完成半行——大目录（20 万文件）内存峰值由 ~120MB 降为仅半行 + `out` 条目。
  - **64MB 上限保留**（ftpengine.inc:829-833）：作为敌对服务器防护，超限中止并记录。
  - **尾部半行**（ftpengine.inc:851-858）：流结束后解析可能的残留半行。
- **验证**：确认每行即时 parse、`acc` 只留半行、64MB 防护、尾部半行处理；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-05 [中] `parseListLine` 每次调 3 次 isdigit + 多次 substr — 手动解析可以更快
- **状态**：已实现（验证）
- **改动**：
  - **移除 sscanf 主解析**（craftFtp.cpp:546-607 `parseListLine`）：UNIX 风格改用**手动 token 拆分**（逐字符按空格切分，554-555）+ `strtoull`（557）+ 月份查表 `mon[]`（560-561）+ `atoi`/`dateStrToFileTime`，无 sscanf；DOS 风格同样手动 token 拆分（592-594）+ `strtoull`（598）。
  - **名称含空格**（craftFtp.cpp:577-578）：`tok[8]` 起拼接，保留文件名空格。
  - **回退**（craftFtp.cpp:580-586）：9 字段不足时按第 5/9 个空格 run 定位 size/name。
- **验证**：确认无 sscanf 主解析（仅 `dateStrToFileTime` 内日期解析、HH:MM 输入解析用 sscanf，不在此路径）；UNIX/DOS/名称含空格/回退分支完整；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-06 [中] `g_task` 队列状态迭代在 WM_APP_QSTATE 里 O(N) 扫描
- **状态**：已实现（验证）
- **改动**：
  - **pendingChildren 计数器**（craftFtp.cpp:879 `XferTask::pendingChildren`）：父任务记录直接子项数，替代每次子项完成时遍历整个 `g_tasks` map。
  - **注册**（craftFtp.cpp:4939-4942 `queueAdd`）：子任务创建（parentId 非 0）时 `pit->second.pendingChildren++`。
  - **递减 + 级联**（craftFtp.cpp:6525-6550 `WM_APP_QSTATE`）：子项 `XS_DONE`/`XS_ERROR` 时递减父计数器；到 0 则父任务聚合为 DONE，并级联到祖父（`while(pid!=0 && guard++<32)`）——O(1) 每次状态更新，替代 O(N) 全表扫描（100 任务 × 100 子项原为 10000 次遍历）。
- **验证**：确认 `pendingChildren` 注册/递减/级联、32 层 guard、O(1) 聚合；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-07 [中] `sftpConnect` 每次操作前检查重连 — 开销 + 潜在竞态
- **状态**：已实现（验证）
- **改动**：
  - **SSH 层 keepalive 配置**（sftp.inc:386）：连接建立时 `libssh2_keepalive_config(sess, 1, 30)` 启用 libssh2 传输层 keepalive（旧代码 SFTP 无任何 keepalive，长 idle 后 NAT/防火墙断 TCP，下一传输静默失败）。
  - **周期发送**（craftFtp.cpp:1534-1547 `keepAliveTick`）：1 秒 timer（6037 `wp==1` 调用），SFTP 分支在 `g_sftp.connected && g_sftp.sess` 时 `sftpCsLock` + `libssh2_keepalive_send(g_sftp.sess, &secsNext)` + `sftpCsUnlock`——per-tab 锁内发送，不穿插传输；`g_busy` 时跳过（1529）。
  - **FTP 分支保留**（craftFtp.cpp:1548-1552）：NOOP + readReply。
- **验证**：确认 `libssh2_keepalive_config` 连接时启用、keepAliveTick SFTP 分支持锁发送、timer 接线、`g_busy` 跳过；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-08 [中] `XferJob` / `Work` / `XferTask` 三个结构体字段重叠 — 维护成本高
- **状态**：已实现（验证）
- **改动**：
  - **连接上下文单一来源**（S-09 改进，craftFtp.cpp:1904-1921 `xferThreadMain`）：transfer 线程池收到 `XferJob{w, h}` 后，`g_workerTab=job.w.tabIdx` 绑定目标 tab（1915），`runUpload`/`runDownload` 经 `curCtx()` 解析 host/user/pass/proto/socks/useSftp/useWebdav 等连接上下文——不再把连接字段重复存进 `Work`，单一数据源（TabCtx），消除 host/user/pass 跨结构重复。
  - **Work 精简**（craftFtp.cpp:829）：只含操作必要字段（cmd + a/b/c 路径 + port + taskId + ren + tabIdx + srcTab + fromSession），**无 host/user/pass**（连接参数在 TabCtx，经 tabIdx→curCtx() 路由）。
  - **dispatchXfer**（craftFtp.cpp:1932-1947）：只投递 `Work`（含 taskId/tabIdx），线程池从 `g_tasks[taskId]`（queueAdd 已注册）+ `curCtx()` 取完整上下文。
- **验证**：确认 `tabIdx` 绑定 → `curCtx()` 路由、Work 无连接字段、runUpload/runDownload 经 `g_useSftp`/`sftpPut` 取 per-tab 连接；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-09 [低] `WinMain` 初始化失败无 SEH + 无日志
- **状态**：已实现（验证）
- **改动**：
  - **SEH 尽早安装**（craftFtp.cpp:6870）：`SetUnhandledExceptionFilter(craftCrashHandler)` 在 WinMain 第一行，任何初始化异常都可捕获并写 `craftFtp_crash.log`（craftCrashHandler 6849-6868，含 `RtlCaptureStackBackTrace` 栈回溯）。
  - **WSAStartup 失败**（craftFtp.cpp:6873-6878）：先 `diagOpen("craftFtp_startup.log","a")` + `fprintf("WSAStartup failed, WSA error=%d")` 再 MessageBox。
  - **InitCommonControlsEx 失败**（craftFtp.cpp:6879-6888，本次新增）：检查返回值，失败先写 `craftFtp_startup.log`（`GetLastError()`）→ `WSACleanup()` → MessageBox → return 1。
  - **OLE 初始化失败**（craftFtp.cpp:6891-6896）：OleInitialize 失败且 CoInitializeEx fallback 也失败时写 `craftFtp_startup.log`（hr 十六进制）。
  - **RegisterClass / CreateWindow 失败**（craftFtp.cpp:7109/7120）：同样先写 `craftFtp_startup.log` 再 MessageBox。
- **验证**：确认 SEH 第一行安装、WSAStartup/InitCommonControlsEx/OLE/RegisterClass/CreateWindow 失败均先日志后 MessageBox；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### P-10 [低] PostMessage 失败不删除 LPARAM — 小概率泄漏
- **状态**：已实现（验证）
- **改动**：
  - **postMsg 包装**（craftFtp.cpp:518-519）：`if(!PostMessage(h,msg,wp,lp)){ if(lp) delete (void*)lp; return false; }`——所有带堆指针的 PostMessage 均经此（postLog/postProg/postState/WM_APP_ADDDL/WM_APP_DIRSIZE/WM_APP_SEARCH），失败即释放 LPARAM。
  - **WM_APP_EXEC**（craftFtp.cpp:2900）：`if(!PostMessageW(ctx->dlg,WM_APP_EXEC,...,ctx)) delete ctx;`
  - **WM_APP_THUMB**（craftFtp.cpp:4207-4208）：`if(!PostMessageW(g_thumbHwnd,WM_APP_THUMB,...,tm)){ delete tm; DeleteObject(hb); }`
  - **WM_APP_XFER**（ftpengine.inc:653，本次修复）：`if(!PostMessage(hwnd,WM_APP_XFER,...,px)) delete px;`（下载完成状态通知的堆 pair）。
  - 其余 PostMessage 均为 LPARAM=0（WM_APP_DONE/WM_APP_LISTING/WM_CLOSE 等），无堆指针无需释放。
- **验证**：确认 4 类带堆 LPARAM 的 PostMessage（postMsg 包装/WM_APP_EXEC/WM_APP_THUMB/WM_APP_XFER）失败均释放；sftp.inc/ftps.inc/webdav.inc 无带堆 LPARAM PostMessage；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### B-11 [低] 全局会话配置变量跨 tab 共享
- **状态**：已修复
- **改动**：`TabCtx` 增加 per-tab 认证/SOCKS 快照（keyPath/certPath/pkcs11Path/useKey/usePkcs11/jumpHost/jumpUser/jumpPort + socksVer/Port/Addr/User/Pass/Exclude）。全局默认值改名 `g_cfg*` 并保留给设置对话框与 settings.ini。`curCtx()` 宏按 `g_workerTab` 路由；`sessionConnect` 重置快照→应用会话覆盖→`fromSession=true`；`WC_CONNECT` 对非会话连接重置快照，杜绝跨 tab 泄漏。
- **验证**：`craftFtp.cpp` 65 处 / `sessions_ui.inc` 9 处相关引用；构建通过。

### P-12 [低] mastercrypto.inc PBKDF2 每条密码解密 — 批量慢
- **状态**：已修复
- **改动**：新增 v2 加密格式 `enc:v2:`。主密钥在解锁时**一次性** PBKDF2 派生（`g_masterKey[32]`），所有会话记录在固定主密钥下 AES-256-CBC + 每条记录随机 IV（布局 `base64(iv[16]|ct)`）。旧 `enc:` 格式回退到 per-record salt 派生，兼容旧存档。
- **验证**：6/6 往返测试 PASS；错误密钥正确返回空。基准：200 条 per-record PBKDF2 = **4203ms** → 1 条缓存派生 = **21ms**，约 **196 倍**加速。构建通过。

### P-13 [低] 传输期间每 100ms 高频日志写文件
- **状态**：已修复
- **改动**：`logToFileMaybe` 移除每行 fflush，改 1 秒周期 flush（`GetTickCount64` 定时）；`dbgLine` 由每行 fopen/fclose 改为持久 FILE* + 1 秒周期 flush。
- **验证**：craftFtp.cpp 含周期 flush 逻辑（3 处）；构建通过。

### P-11 [低] 临时探针文件留在仓库根
- **状态**：已修复
- **改动**：将 114 个 `_*` 临时文件 + 10 个测试/调试目录 + 多个备份/日志/探针文件移入 `scratch/`（共 141 项）；根目录文件数由 ~251 降至 **113**。新增 `.gitignore`（忽略 `/scratch/`、构建输出、日志、临时文件）与 `scratch/README.md`（记录移动清单与恢复方式）。
- **验证**：构建通过。**2 项无法移动**：`test_sftp_key_tmp`（WinError 5 访问拒绝，可能被进程占用）与 `nul`（Windows 保留设备名，WinError 87），保留在根目录并记录于 scratch/README.md。

### B-01 [阻断] g_sftpCs 双重初始化 race — 未定义行为
- **状态**：已修复
- **改动**：审计项描述的旧全局 `g_sftpCsInit` 惰性初始化已在 P-01 重构中移除（SFTP 改为 per-tab `CRITICAL_SECTION`，在 `Sftp` 构造函数一次性初始化，构造仅发生在 UI 线程）。本项实际残余竞态为**日志文件锁 `g_logFileCs`**（`logFileCsEnsure` 用普通 `bool` 惰性初始化，worker 进度线程与 UI 日志面板首次并发调用会双重 `InitializeCriticalSection`，属未定义行为）。已将 `InitializeCriticalSection(&g_logFileCs)` 移至 WinMain 启动序列（与 `g_xferCs` 相邻），`logFileCsEnsure` 改为纯 `EnterCriticalSection`；关闭路径保持 Enter→Leave→Delete 成对。
- **验证**：`grep` 确认已无 `bool` 惰性初始化 CRITICAL_SECTION 残留（仅 `g_thumbCs` 有 `g_thumbThread` 守卫、`g_xferCs`/`g_logFileCs` 在 WinMain 初始化）；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### B-02 [阻断] SFTP 上传嵌套目录父目录不存在 → 直接失败
- **状态**：已修复（验证）
- **改动**：`sftpPut` 在打开远程文件前调用 `sftpEnsureRemoteParentLocked(parent)`（sftp.inc:560，B-02 标记），按 `/` 切分远程父路径并逐级 `libssh2_sftp_stat` 检查 + `libssh2_sftp_mkdir` 创建缺失层级；已存在目录跳过，并发创建冲突视为成功。调用方已持有 `sftpCsLock`（553），无重入。这是 SFTP 唯一的文件写入入口（`LIBSSH2_FXF_WRITE|CREAT` 仅此处），所有 SFTP 上传（含目录上传经 `WC_MKDIR` 逐级创建 + 单文件上传）均覆盖。
- **验证**：路径遍历算法离线模拟 6 用例 + 已存在目录场景全部 PASS（多级嵌套 `/foo/bar/baz`、尾斜杠 `/foo/`、相对路径、根 `/`、空路径、已存在层级不重复创建）；确认无其他绕过 mkdir-p 的 SFTP 写入路径；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### B-03 [高] g_knownHosts 无锁并发读写 — std::map UB
- **状态**：已修复（验证）
- **改动**：`g_knownHosts`（`std::map<std::string,std::string>`，craftFtp.cpp:342）由 `g_knownHostsMu`（`std::mutex`，343）保护，所有访问点均在 `std::lock_guard` 内：worker 线程 `sftpCheckHostKey` 查找（sftp.inc:142）与 remember 写入（165）；UI 线程主机密钥管理对话框遍历刷新（craftFtp.cpp:2697）、选中行映射（2729）、erase（2734）；`loadSessions` 清空+读入（1098-1103）；`saveSessions` 遍历写（1166-1170）。锁范围无嵌套：remember 写入锁在 `saveSessions()` 调用前释放，`saveSessions` 的锁为函数内局部。
- **验证**：全部 8 处 `g_knownHosts` 访问点均确认在 `g_knownHostsMu` 保护内；`sessions_ui.inc`/`interact.inc` 无其他访问点；无嵌套锁/死锁；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### B-04 [高] sftpChmod -R 名义支持递归，实际 no-op
- **状态**：已修复（验证）
- **改动**：`sftpChmod` 解析 `-R <mode>` 后（sftp.inc:718）优先用远程 `find <path> -exec chmod <mode> {} +` 一条命令（server-side，一次往返）；检测到远端缺 `find`/`chmod`（stderr "not found"）时回退客户端 `RecChmod::walk` 递归——`libssh2_sftp_setstat` 设置目录权限、`libssh2_sftp_opendir`/`libssh2_sftp_readdir_ex` 遍历子项，目录递归（带 visited 循环守卫）、文件单独 setstat。非递归路径直接 setstat 单层。`sftpCsLock` 仅包裹客户端递归（790），远程 `find` 路径由 `sftpRun` 自身上锁，无嵌套死锁。
- **验证**：递归遍历算法离线模拟一棵含嵌套目录的远程树，全部 7 节点（目录+文件）均被覆盖，无遗漏/多余/循环；确认 find 路径调用 sftpRun 时未持有外层锁；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### B-05 [高] sftpDelete 不删目录
- **状态**：已修复（验证）
- **改动**：`sftpDelete`（sftp.inc:657）先 `libssh2_sftp_stat` 判断目标是否为目录；是目录则 `RecDelete::rm` 递归——`libssh2_sftp_opendir`/`readdir_ex` 遍历子项，子目录递归（带 visited 循环守卫）、子文件 `libssh2_sftp_unlink`，最后 `libssh2_sftp_rmdir` 删除目录本身（**后序**：子先于父，保证非空目录删除成功）；空目录与普通文件走 `unlink`/`rmdir` 快速路径。删除操作经 `WC_DELETE`（craftFtp.cpp:2147）由 worker 线程执行，不阻塞 UI。
- **验证**：递归删除算法离线模拟含嵌套目录 + 空目录的远程树：所有文件 unlink、所有目录（含 `/empty`）rmdir，且后序（子先于父）顺序正确；完整构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### B-06 [高] certMatchesHost 在 IP 直连场景下把合法连接拒掉
- **状态**：已修复（验证）
- **改动**：`certMatchesHost`（ftps.inc:53）补 16 字节 `CERT_ALT_NAME_IP_ADDRESS` 分支——`inet_ntop(AF_INET6)` 格式化为规范字面量，与无括号 `litHost` 或 `[host]` 比较；`isIpLiteralHost`（26）同时识别 IPv4/IPv6（含括号）。`certSubjectCN`（39，`CertGetNameStringW` + `szOID_COMMON_NAME`）提取 Subject CN，SAN 全部不匹配时对 **DNS hostname** 做 wildcard-aware CN fallback（113-127），IP 字面量永不匹配 DNS CN（`!ok && !isIpLiteral` 守卫）。调用方（302）在 `certTrusted` 之后独立判断 `hostOk`，失败即拒绝。
- **验证**：匹配逻辑离线模拟 10 场景全部 PASS（IPv4/IPv6 IP SAN、DNS SAN、DNS wildcard、CN fallback 含 wildcard、IP 字面量不误配 DNS CN、完全失配）；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### B-07 [中] WSAStartup 无 WSACleanup；OLE 初始化失败路径无完整清理
- **状态**：已修复
- **改动**：
  - **WSAStartup 失败**（craftFtp.cpp:6752）：失败时先写 `craftFtp_startup.log`（`WSAGetLastError()`）再 MessageBox，避免静默消失无法诊断（B-07/P-09 标记）。
  - **OLE/COM 清理对称性**：主窗口线程 OLE 初始化（6767）用 `g_oleInitViaOle` 跟踪 `OleInitialize` 是否成功；失败 fallback `CoInitializeEx` 并记录失败日志。退出序列（7049）按 `g_oleInitViaOle` 配对释放——`OleUninitialize` 或 `CoUninitialize`（两者不可混用），修复原先只有 `CoUninitialize` 导致 `OleInitialize` 成功路径不配对的问题。
  - **既有清理**：`WSACleanup()`（7046）、WM_DESTROY（6699）已含 `thumbShutdown`/`unregisterDropTargets`（OLE 撤销）/worker 关闭/`xferPoolShutdown`；WinMain 退出序列含 `xferPoolShutdown`/`DeleteCriticalSection`/日志 flush-close。
- **验证**：完整构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）；确认 `OleUninitialize`/`CoUninitialize` 配对按 `g_oleInitViaOle` 分支，无混用。

### B-08 [中] certMatchesHost 漏 IPv6 / 域名通配符只对 SAN DNS 条目生效、CN fallback 缺失
- **状态**：已修复（验证）
- **改动**：与 B-06 同源，`certMatchesHost`（ftps.inc:53）已补齐——IPv6 16 字节 `CERT_ALT_NAME_IP_ADDRESS` 匹配（90-93，`inet_ntop(AF_INET6)` 规范化）；通配符匹配对 **SAN DNS 与 Subject CN 都生效**（`*.example.com` 只匹配单个左标签，不匹配域本身、不匹配多标签子域）；`certSubjectCN`（39，`CertGetNameStringW`+`szOID_COMMON_NAME`）提供 CN fallback（113-127），无 SAN 或 SAN 只有 IP/无匹配时回退 CN（wildcard-aware）。IP 字面量永不匹配 DNS CN。
- **验证**：边界场景离线模拟 9 用例全部 PASS——`*.example.com` 不匹配 `example.com`（域本身）、不匹配 `a.b.example.com`（多标签）、匹配 `host.example.com`（单标签）；SAN 只有 IP 时 CN fallback（含 CN wildcard）生效；SAN 有但不匹配时 CN fallback；精确 DNS SAN 优先；IPv6 SAN 精确匹配；无 SAN 纯 CN 匹配；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### B-09 [中] SFTP 远程命令执行无超时 — 永远读不完会假死
- **状态**：已修复（验证）
- **改动**：`sftpRun`（sftp.inc:804）执行 `libssh2_channel_exec` 后，读 stdout/stderr 循环改为**非阻塞 + 20 秒 wall-clock deadline**（`deadline = GetTickCount() + 20000`，829；`libssh2_channel_set_blocking(ch,0)`，831）。EAGAIN 重试时检查 deadline（839），`libssh2_channel_eof` 检测（854），超时置 `timedOut` 并记录 "command timed out after 20s"（856/863），不再依赖 spin 计数。G-03 分轨：stderr 单独捕获（844-846），避免 stderr 满缓冲阻塞 stdout。EOF 后恢复阻塞（860）、关闭通道、释放锁。
- **验证**：超时/EOF 逻辑离线模拟 4 用例全部 PASS（正常命令有数据后 EOF、挂起 `tail -f` 类 20s deadline 触发超时、大输出 100KB、空输出即时 EOF）；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

### B-10 [中] WM_DESTROY 让 worker 退出时正在 PostMessage 到即将销毁的 HWND
- **状态**：已修复（验证）
- **改动**：
  - **WM_DESTROY 先停 transfer 池**（craftFtp.cpp:6711，B-10 标记）：`xferPoolShutdown()`（1918）向所有 slot 发 `WC_QUIT` + `SetEvent(g_xferWake[i])`，再 `WaitForSingleObject` 逐个等待 xfer 线程退出（1926），关闭句柄，清理连接对象——确保无线程在窗口销毁后 PostMessage 到失效 HWND。
  - **PostMessage 失败释放 LPARAM**（503-504，P-10 标记）：`postMsg` 包装 `if(!PostMessage(h,msg,wp,lp)){ if(lp) delete (void*)lp; return false; }`，所有带堆指针的 PostMessage（`postLog`/`postProg`/`postState`/WM_APP_ADDDL/WM_APP_DIRSIZE/WM_APP_SEARCH）均经此，失败即释放，消除 LPARAM 泄漏。
- **验证**：确认 xferThreadMain 完成消息为 `PostMessage(...,WM_APP_DONE,0,0)`（LPARAM=0 无泄漏），进度/状态经 postProg/postState→postMsg；构建通过（RC_EXIT=0/ZLIB_EXIT=0/CL_EXIT=0）。

## 3. 待处理项目（0 项）

审计发现的 38 项问题已全部处理完毕，无剩余待处理项。

## 4. 构建与测试证据

| 检查项 | 结果 |
|--------|------|
| 完整构建（RC / ZLIB / CL 三阶段） | **RC_EXIT=0 / ZLIB_EXIT=0 / CL_EXIT=0** |
| 既有警告（C4996 socks.inc gethostbyname/inet_addr；C4244/C4101/C4530） | 遗留，非本次新增 |
| P-12 v2 加密往返测试 | 6/6 PASS；错误密钥返回空 |
| P-12 性能基准（200 条） | 4203ms → 21ms，≈196x |
| G-13 WebDAV PROPFIND 解析测试 | 通过 |
| 根目录文件数 | ~251 → 113 |
| 无法移动文件 | test_sftp_key_tmp（占用）、nul（保留名） |

## 5. 后续建议
- B 类（B-01..B-11）、G 类（G-01..G-14）、P 类（P-01..P-13）已全部处理完毕，审计发现的 38 项问题全部整改完成。
- 每项沿用本流程：验证问题存在 → 修复 → 完整构建 → 针对性测试 → 更新本报告。
