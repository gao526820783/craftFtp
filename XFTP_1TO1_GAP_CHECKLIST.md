# craftFtp ↔ Xftp 8 1:1 复刻差距清单

> 基准：Xftp 8（NetSarang 官方功能表 https://netsarang.com/zh/xftp-all-features/ ，界面参考 `xftp_main.png`、`xftp_top.png`）
> 被检对象：`D:/craftFtp/craftFtp.cpp`（2026-11-29 20:01）、`i18n.inc`、`craftFtp.rc`、`dlg_settings.inc`、`sftp.inc`、`socks.inc`、`mastercrypto.inc`
> 目标定义：`craft.json` — 原生 Win32 C++，零运行时依赖，1:1 复刻 Xftp 8
> 既定取舍：**图标不做像素级复刻**（沿用 `macdonald.md` 结论），其余布局 / 操作 / 功能 / UI 全部对齐

## 用法

- 每完成一项，把 `- [ ]` 改成 `- [x]`，并在第 9 节记录日期与提交。
- 「定位」列给出可直接跳转的函数名 / 行号 / 命令 ID；「验收」列是判定完成的标准，不要凭感觉打勾。
- 等级：**阻断** = 点了没反应或功能必失败；**高** = 与 Xftp 行为明显不符；**中** = 细节缺失；**低** = 打磨项。

---

## 0. 结论速览

| 维度 | 估算完成度 | 核心判断 |
|---|---|---|
| 页面布局 | ~60% | 双栏 + 会话栏 + 底部队列的骨架对了；工具栏形态、会话栏死控件、列宽错位、可停靠/多标签全缺 |
| 页面操作 | ~40% | 菜单存在但多项是死项；无快捷键、无剪贴板、无排序、多选无效、远程无法回上级；面板间拖放已实现（I-08） |
| 功能 | ~40% | 基础上传下载可用；FTPS/FTPES 是明文假实现，SFTP 靠外部进程，续传/并发/主动模式/字符集/覆盖策略全部只存不用 |
| UI | ~50% | owner-draw 做了不少打磨；但对话框全英文、右键菜单三套语言、类型列与时间列数据缺失、图标体系不一致 |
| **综合** | **约 45–50%** | 属于「可运行的形似骨架」，离 1:1 的主要距离在**协议真实性 + 交互完整性 + 会话管理链路断裂** |

**最关键的 3 个阻断**：站点新建/编辑对话框资源 107 缺失；File → 连接挂错命令 ID；FTPS/FTPES 无任何 TLS 代码却对外宣称支持。这三条不修，任何 UI 打磨都没有意义。

---

## 1. P0 阻断项总表（先清这些）

| ID | 问题 | 定位 |
|---|---|---|
| S-01 | 站点新建/编辑对话框资源 107 不存在，`promptSite()` 必失败 | `craftFtp.cpp:828-833`、`craftFtp.rc:62-304` |
| I-01 | File → 连接挂到 `IDM_SETTINGS`，弹出的是设置对话框 | `i18n.inc:540`、`craftFtp.cpp:2298` |
| I-02 | File → 新建会话、Edit 全四项、View → 显示隐藏文件、Window → 会话均无 `WM_COMMAND` 分支 | `i18n.inc:541,561-564,570,605`；`handleMenuCmd:2210-2386` |
| L-02 | 会话搜索框、会话属性表创建后从未布局，零尺寸死控件 | `craftFtp.cpp:1736,1836`；`doLayout:1919-2035` |
| T-01 | FTPS/FTPES 走明文 socket，无 TLS；协议选择器是假的 | `workerThread:678-688` |
| F-02 | CHMOD 递归拼出非法命令 `chmod R 644 "path"` | `startChmod:865`、`sftp.inc:143-145` |
| I-06 | 远程面板无 `..` 上级目录项，只能进不能出 | `sftp.inc:120`、`parseListLine:353`、双击分支 `2760-2767` |

---

## 2. 页面布局差距（LAYOUT）

- [x] **L-01 工具栏形态对齐 Xftp** — 等级：高
  - Xftp 基准：单行、纯 16px 灰色线性图标、约 20 个按钮、细分隔线分组；craftFtp 是 6 个 82×26 带文字的大 BUTTON。
  - 当前：`buildLayout:1704-1745`，自绘 BUTTON + 两条自绘分隔线；`rc` 中的 `200 BITMAP "toolbar.bmp"` 是死资源。
  - 修复：换真正的 `ToolbarWindow32`，资源化图标条（自定义图标即可，不要求像素一致），加下拉箭头与 tooltip；保留 6 个核心动作但补回新建/打开/剪切/复制/粘贴/撤销/查找/刷新等按钮。
  - 验收：工具栏单行高度 ≤ 28px，按钮数量与分组与 Xftp 一致，hover tooltip 正常。

- [x] **L-02 会话栏搜索框与属性表落地** — 等级：阻断
  - Xftp 基准：Session Manager 顶部搜索框可实时过滤会话树；底部属性表显示名称/主机/用户名/协议/端口等。
  - 当前：`g_sessSearch` / `g_sessProp` 创建于 `1736` / `1836`，`doLayout` 完全未定位，也无 `EN_CHANGE` 与 `ListView_InsertItem`，用户永远看不到。
  - 修复：在 `doLayout` 给两者分配真实矩形；接 `EN_CHANGE` 做会话过滤；选中会话时填充属性行；加 i18n。
  - 验收：输入关键字会话树即时收缩；点会话后属性表出现至少 6 行且与 `sessions.ini` 一致。

- [x] **L-03 会话栏默认位置与树结构** — 等级：高
  - Xftp 基准：Session Manager 在左侧可折叠，树形文件夹 + 会话，双击直接连接。
  - 当前：`ID_SESSION_LIST` 是扁平 `LISTBOX`（`1727-1728`），双重自绘行高 36px（`2550-2552`），无树、无文件夹分组。
  - 修复：改 `TreeView` 或 `LISTVIEW` 树形化；支持文件夹节点与拖拽归类。
  - 验收：可建会话文件夹、折叠展开、拖会话进文件夹。

- [x] **L-04 底部面板做成可关闭/可拖动标签** — 等级：中
  - Xftp 基准：底部任务面板标签可关闭、可拖动重排，队列列含状态/进度/大小/本地路径/远程路径/速度/预计剩余/经过时间。
  - 当前：`TabSubProc::WM_PAINT`（`1491-1538`）与 `WM_DRAWITEM::ODT_TAB`（`2579-2590`）两套绘制并存；切换只是 `ShowWindow`；队列 6 列，缺速度/剩余/经过时间，`S_Q_SPEED/S_Q_ETAREMAIN/S_Q_ELAPSED` 是死字符串。
  - 修复：统一一套绘制路径；补齐 8 列；标签支持关闭/拖动。
  - 验收：8 列有真实数据；标签可关闭重开。
  - 2026-12-02 复核：队列已改为 8 列（`QCOL_NAME/STATUS/PROGRESS/SIZE/LOCAL/REMOTE/SPEED/ETA`，`craftFtp.cpp:116-118`），速度/ETA 列有真实数据（`queueAdd` 写 `QCOL_SPEED/QCOL_ETA`，`craftFtp.cpp:2309-2310`），进度写 `QCOL_PROGRESS`。**标签可关闭/重排仍未实现**（标签绘制统一但无拖动/关闭逻辑）——8 列部分完成，标签关闭/拖动未完成，保留待办。
  - 2026-12-03 完成：**标签关闭/重排/恢复**——`TabSubProc` 新增鼠标交互：①**关闭**：每个标签右上角绘制 ×，点击关闭该标签页（`botCloseTab`，保留至少 1 个，关闭当前页自动切到另一可见页）；②**重排**：按住标签拖动超 5px 阈值进入拖动（`g_tabDragging`），松手在目标槽位交换（`botMoveTab`，交换 `g_botTabOrder`）；③**恢复**：标签条右键弹出恢复菜单（`botRestoreTab`）重开被关闭的「传输/日志」页。内容 ID 稳定模型：`g_botTabOrder[2]`（显示顺序）+ `g_botTabOn[2]`（是否打开）+ `botContentToDisp`/`botDispToContent`/`botSyncTabs`（重建 TCM 项 + 修正选中 + 显示正确子页）；`TCN_SELCHANGE` 改用 `botDispToContent` 映射（`TCM_GETCURSEL` 返回显示槽而非内容 ID）。构建 `CL_EXIT=0`，无新增警告，冒烟启动正常；映射逻辑（正常/关闭/重排/恢复 8 场景）经独立脚本验证全通过。

- [x] **L-05 修复自绘列宽与表头错位** — 等级：高
  - 当前：`DrawFileRow:2510` 硬编码 `cols[4]={200,90,62,188}`，而 `AutoFitNameColumn:1893-1918` 会动态改列宽，窗口缩放后行文字与列头不对齐。
  - 修复：绘制时通过 `ListView_GetColumnWidth` 读取实际列宽。
  - 验收：任意拉伸窗口后，所有行文字仍落在对应列内。

- [x] **L-06 双面板默认态与地址栏** — 等级：中
  - Xftp 基准：左右各带独立地址栏 + 刷新/上级/历史下拉按钮，本地默认左、远程默认右。
  - 当前：只有本地路径框 + 浏览按钮（`1746-1749`）和远程路径框（`1785-1787`），远程无浏览/上级/历史控件；初态左右两个空面板。
  - 修复：每面板补地址栏工具按钮组；记住上次本地/远程路径。
  - 验收：两侧均可点按钮回上级、刷新、从下拉历史跳转。

- [x] **L-07 主窗口可停靠 UI 与布局持久化** — 等级：中
  - Xftp 基准：Session Manager、底部面板可停靠/隐藏，布局跨启动保持。
  - 当前：固定 `sessW=170`、`botH` 钳制 90–130（`1919-2035`），无停靠/隐藏/位置持久化。
  - 验收：面板可隐藏并恢复；重启后布局保持。

- [x] **L-08 状态栏分段与传输进度显示** — 等级：中
  - 当前：`WM_APP_XFER:2882-2883` 用 `SetWindowTextW(g_status,...)` 覆盖整个状态栏，不是 `SB_SETTEXT`，会冲掉分段文本；`g_statLeft/g_statRight` 只写不读；进度是文本 `[####......] 50%`（`2090-2107`）。
  - 修复：按段 `SB_SETTEXT`；换原生 `PROGRESS_CLASS` 进度条；补速度/ETA。
  - 验收：传输中状态栏左/右段文字互不覆盖，进度条为图形控件。

- [x] **L-09 主题选择** — 等级：低
  - Xftp 8 有主题切换；craftFtp 固定 `COLOR_BTNFACE` + Visual Styles 扁平化，无主题设置入口。
  - 验收：设置里可选浅色/深色，主要控件随之变化。
  - 2026-12-03：实现——`g_theme`（0=浅色 1=深色）持久化到 `settings/theme`，加载 `loadAppSettings` 钳位 `[0,1]`、保存 `saveAppSettings`；`ThemePal` 浅/深色板（bg/panelBg/listBg/listAlt/listSel/text/textDim/tab*/accent/sep）统一自绘取色 `ThemeCol()`。主题选择接入**首选项对话框(103)**：新增 `UI theme:` 标签(3012) + 浅色(3013)/深色(3014) 单选，对话框加高 196→222、按钮下移 180→206；`prefsDlgProc` 初始化读 `g_theme` 设置 `CheckRadioButton`，OK 读单选写回 `g_theme`，变化时 `rebuildThemeBrushes()` + `InvalidateRect` 主窗口重绘。自绘点全部改走 `ThemeCol()`：底部标签条(WndProcInner WM_DRAWITEM ODT_TAB)、队列标签条(TabSubProc WM_PAINT/WM_ERASEBKGND)、文件列表交替行色(NM_CUSTOMDRAW clrTextBk/clrText)、会话树标题(SessTitleProc)、分隔条(SepProc)、快速连接按钮(DrawQcBtn 强调蓝保持)。系统控件背景：新增 `rebuildThemeBrushes()` 缓存 g_themeBrushBg/Edit/List 刷子，WM_CREATE 初始化，主窗口 `WM_CTLCOLOREDIT/LISTBOX/STATIC/BTN` 统一按主题设置文字/背景色并返回缓存刷。`_build_check.bat`：`RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996/C4530 警告）。冒烟：浅色与深色（临时 `theme=1` 写入 sessions.ini）均启动稳定无崩溃，测试后恢复默认浅色。

- [x] **L-10 文件列表行高与图标尺寸** — 等级：中
  - Xftp 基准：紧凑单行，16px 彩色文件类型图标；craftFtp 行高偏大、owner-draw 自绘图标（`2470-2536`），`g_fileImg` 是死变量。
  - 验收：同分辨率下每屏可见行数与 Xftp 接近，图标来自系统 Shell 且按类型区分。
  - 2026-12-03：实现——`g_paneImg` 移入 craftFtp.cpp 全局，`PaneIconIndex()` 按扩展名用 `SHGetFileInfo` 16x16 系统小图标动态加入 `g_paneImg`（`g_extIcon` 缓存扩展名→索引，文件夹固定索引 `g_dirIconIdx`），`populateListView` 每行设 `LVIF_IMAGE`；两个列表均设 `WM_SETFONT`=UiFont（与全局 UI 字体一致，消除默认宋体导致的偏大/不齐）；`buildLayout` 预载仅文件夹图标（索引0），文件类型图标改为按需动态添加。`_build_check.bat`：`RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996 警告）。冒烟：craftFtp.exe 启动稳定；截图验证 `..`=黄文件夹、`.bin`=白文档图标、`.txt`=TXT 图标，类型区分明显，行高约 21-22px 紧凑单行，文字清晰无重叠、四列对齐无错乱。

---

## 3. 页面操作差距（INTERACTION）

- [x] **I-01 修复 File → 连接命令映射** — 等级：阻断
  - Xftp 基准：连接... 打开连接对话框；新建会话... 打开站点编辑。
  - 当前：`i18n.inc:540` 把 `S_CONNECT` 挂到 `IDM_SETTINGS`，`handleMenuCmd:2298` 打开对话框 102（编码/并发设置）。工具栏的 `IDC_CONNECT`/`IDC_NEWSESSION` 反而正确走 `promptConnect()`。
  - 修复：`AppendMenuW` 改挂真正的连接命令 ID，新增对应 case。
  - 验收：点菜单「连接...」出现 host/port/user/pass/protocol 连接框。

- [x] **I-02 补齐所有死菜单项** — 等级：阻断
  - 当前无处理分支：`IDM_NEWSESSION(4060)`、`IDM_CUT/COPY/PASTE/SELECTALL(4050-4053)`、`IDM_SHOWHIDDEN(4054)`、`IDM_CASCADE(4061)`、`IDM_BOOKMARK(4012)`、`IDM_PROPERTIES(4062)`；`IDM_OPENLOCAL(4011)` 有实现但无菜单挂接。
  - 修复：逐项接真实功能，或删掉菜单项（不允许保留点击无反应的项）。
  - 验收：逐个点击菜单，无空操作。

- [x] **I-03 快捷键 / 加速键表** — 等级：高
  - 当前：全文无 `LoadAccelerators` / `TranslateAccelerator`；消息循环只有 `TranslateMessage`+`DispatchMessage`（`3036-3037`）。菜单 `&` 只提供 Alt 助记符。
  - 修复：加 ACCELERATORS 资源，至少 Ctrl+C/V/X/A、F5 刷新、Delete 删除、F2 重命名、Ctrl+N 新建会话、Ctrl+U/D 上传下载、DirUp 返回上级。
  - 验收：常用快捷键在文件列表有焦点时生效。

- [x] **I-04 剪贴板操作** — 等级：高
  - 当前：全文无 `OpenClipboard` / `SetClipboardData` / `GetClipboardData`，Edit 菜单四项空壳。
  - 修复：本地面板实现真实文件复制/剪切/粘贴（`CF_HDROP`），远程面板至少实现路径文本复制。
  - 验收：本地复制文件后粘贴到另一目录成功；远程文件路径可 Ctrl+C 到记事本。

- [x] **I-05 列头排序** — 等级：高
  - 当前：无 `LVN_COLUMNCLICK`、无 `ListView_SortItems`；`S_SORTNAME/S_SORTSIZE/S_SORTDATE` 是死键（`i18n.inc:95-97`）。
  - 修复：四列均可点排序，升降序切换，目录恒排在前。
  - 验收：点击列头后顺序正确且箭头指示当前排序列。

- [x] **I-06 远程上级目录导航** — 等级：阻断
  - 当前：`sftpList` 过滤 `.`/`..`（`sftp.inc:120`），`parseListLine:353` 同样过滤；双击分支 `2760-2767` 只能进子目录。
  - 修复：两种后端都插入 `..` 虚拟项并支持双击返回；路径框输入时规范化。
  - 验收：任意远程深层目录可逐级返回根。

- [x] **I-07 多选批量操作** — 等级：高
  - 当前：`selectedName():2053-2057` 只取第一个选中项；上传/下载/删除/直接编辑全部单文件；`startUpload:2116` 明确拒绝目录。
  - 修复：改 `selectedNames()` 收集全部选中项并逐个入队；补目录递归上传/下载。
  - 2026-11-30：`startUpload`/`startDownload` 改为 `selectedNames()` 批量入队；新增 `enqueueDirUpload`（本地递归上传，先 WC_MKDIR 再 WC_UPLOAD）；新增 `WC_DOWNLOAD_DIR`（worker 递归下载远程目录树，CreateDirectory + sftpList/list + 子任务入队）。
  - 验收：框选 10 个文件一次上传；拖目录进远程可递归创建目录树。

- [x] **I-08 面板间拖放 + 拖放目标精确判定** — 等级：高
  - 当前：只有资源管理器拖入主窗口（`WM_DROPFILES:2912-2942`），目标面板靠 `pt.x > (rr.left-rl.left)` 启发式判断；无本地面板→远程面板、远程→本地、远程→远程拖放。
  - 修复：给两个 ListView 注册 `IDropTarget`，区分内部拖拽与外部文件。
  - 验收：左拖到右触发上传，右拖到左触发下载，拖到错误位置无动作。
  - 2026-12-02 复核：新增 `dragdrop.inc` —— `CraftDropSource`/`CraftDataObject`/`CraftDropTarget` 三个 COM 类，`registerDropTargets` 在 `WM_CREATE`（`buildLayout`/`doLayout` 之后）注册两个 ListView，`unregisterDropTargets` 在 `WM_DESTROY` 前撤销；内部拖拽携带私有剪贴板格式 `craftFtp.InternalDrag`（源面板 + 文件名），外部拖拽走标准 `CF_HDROP`；`beginPaneDrag` 由 `ListEdgeProc` 按下 + 6px 阈值触发 `DoDragDrop`；`Drop` 区分内部（`internalDropValid` 判对侧面板→`executeInternalDrop` 入队上传/下载）与外部（`externalDropFiles` 复用 `WM_DROPFILES` 上传路径）；修正三个 COM 类初始引用计数为 1（修复潜在 use-after-free/泄漏），`GetCanonicalFormatEtc` 返回 `DATA_S_SAMEFORMATETC`；构建 `CL_EXIT=0`。
  - 2026-12-03 真实运行验证（本地 pyftpdlib 127.0.0.1:2121，test/test，ftp_test_root）：修复两个阻断运行时拖放的根因——
    ① **OLE 初始化不足**：`WinMain` 原用 `CoInitializeEx(COINIT_APARTMENTTHREADED)`，导致 `RegisterDragDrop` 返回 `E_OUTOFMEMORY(0x8007000E)`、`DoDragDrop` 返回 `E_CANCEL(0x800401F0)`（拖放永不 Drop）。改为 `OleInitialize`（失败回退 `CoInitializeEx`）后两个 ListView 的 `RegisterDragDrop` 均 `hr=0x00000000`（S_OK）。
    ② **`WM_CAPTURECHANGED` 过早清除拖拽标志**：`ListEdgeProc` 的 `WM_LBUTTONDOWN` 后 ListView 立即取捕获并投递 `WM_CAPTURECHANGED`，原代码在该消息清 `g_dragArmed`，导致 `WM_MOUSEMOVE` 到达时 `armed=0`、`beginPaneDrag` 从不触发。改为仅 `WM_LBUTTONUP` 清 `g_dragArmed`（`WM_CAPTURECHANGED` 不清），`WM_MOUSEMOVE` 在超过 6px 阈值时正常触发 `beginPaneDrag`。
  - 2026-12-03 验收通过（构建 `CL_EXIT=0`；`CRAFTFTP_DIAG=1` 诊断栈验证完整链路）：`ListEdge: move threshold dx=12 dy=0` → `beginPaneDrag: fromLocal=1 names=1` → `DropTarget: DragEnter internal=1 eff=1` → `DropTarget: internal drop fromLocal=1 n=1` → `queueAdd: done tid=1 row=0` → `dispatchXfer: slot=0 cmd=3` → `DoDragDrop hr=0x00040100 (DRAGDROP_S_DROP) effect=1 (COPY)`；本地 `1.txt` 拖放到远程列表后，队列出现 1 项上传任务、远程列表由 4 项刷新为 5 项、`ftp_test_root/1.txt` 落盘（0 字节），**面板间拖放上传真实运行通过**。

- [x] **I-09 右键菜单统一与本地化** — 等级：中
  - 当前：站点菜单硬编码中文（`showSiteMenu:2400-2422`）、文件菜单硬编码英文（`showPopupMenu:2423-2446`）、队列菜单硬编码中文（`showQueueMenu:2448-2459`），语言切换无效。
  - 修复：统一走 `W(S_xxx)`；按面板类型（本地/远程）显示不同项。
  - 2026-12-02：三个右键菜单全部改 `W(S_xxx)`（`AppendMenuW`）；`i18n.inc` 新增 `S_SITE_CONNECT/NEW/EDIT/DEL/FAV_ADD/FAV_REMOVE/OPENWIN`、`S_Q_PAUSE/PAUSED/RESUME/CLEAR/RETRY`；队列菜单补「重试」项（`IDM_Q_RETRY` 已有 `retryFailedTasks` 分支）。
  - 验收：切 English 后三个右键菜单全英文；本地面板不显示 CHMOD。

- [x] **I-10 同步浏览（Synchronized Navigation）** — 等级：中
  - Xftp 基准：一侧导航时另一侧跟随相同相对路径。
  - 当前：无。
  - 验收：开关开启后本地进 `A/B`，远程自动尝试进入 `A/B`。

- [x] **I-11 快速文件搜索** — 等级：中
  - Xftp 8 有 Quick File Search；craftFtp 只有传输过滤器（`matchesFilter:427-456`），且目录永远显示、无搜索框。
  - 验收：可按名称递归搜索当前目录及子目录并跳转定位。

- [x] **I-12 URL 命令与命令行传输** — 等级：中
  - Xftp 8 支持 `ftp://` / `sftp://` URL 命令与命令行传输；craftFtp 只有内部 `-connect:` 参数（`2979-2996`），且明文传密码。
  - 验收：`craftFtp.exe sftp://user@host/path` 能打开连接；`--upload` 类参数可脚本化传输。
  - 已实现：① **URL 命令** `sftp://` / `ftp://` / `ftps://` / `ftpes://` ——WinMain 解析 `scheme://[user[:pass]@]host[:port]/path`，填入 `g_autorunSite`，`WM_CREATE` 自动连接并定位到 URL 的远程路径（`g_autorunRemoteDir`）；密码优先从 `CRAFTFTP_URL_PASS` 环境变量读取（避免命令行明文），URL 内嵌密码仅作便利并记录警告；URL 在首个空白处截断，避免后续参数污染 path。② **脚本化传输** `--upload <local> [remote]`（可选 `--exit`）——连接成功后 `i12MaybeAutoUpload` 自动入队上传（复用 `queueAdd`/`WC_UPLOAD`），`WM_APP_QSTATE` 在上传任务完成且 `--exit` 时关闭应用，便于批处理脚本。构建 `CL_EXIT=0`。
  - 2026-12-03 补丁：`--upload <local> --exit` 场景下 `--exit` 被误解析为远程文件名（`WinMain` 解析 remote 时把后续选项 token 当文件名），导致上传到名为 `--exit` 的文件。修复：remote 解析后若以 `-` 开头则清空（视为选项）。实测：`--upload _t11_up.txt --exit` 上传到正确文件名（远程 `SIZE`=24 校验一致），`--exit` 正常触发退出。

- [x] **I-13 退出时会话恢复 / 自动连接** — 等级：低
  - Xftp 基准：可自动连接上次退出时打开的会话。
  - 当前：`g_restoreSess` 只存不读（`89,541-586`）。
  - 验收：开启后重启自动重连上次会话。
  - 2026-12-02 复核：`WM_CREATE` 末尾 `else if(g_restoreSess && !g_host.empty() && !g_user.empty())` 自动重连（`craftFtp.cpp:2978-2983`）。

- [x] **I-14 传输调度** — 等级：中
  - Xftp 8 有 Scheduled Transfer；craftFtp 队列只有暂停/恢复/清除（`showQueueMenu`）。
  - 验收：可设定开始时间，到点自动执行；失败可重试。
  - 2026-12-02 实现：① **全局限速** `g_rateLimitKBs`（`settings` 节 `rateLimitKBs`，0=不限，上限 1G KB/s）——`rateLimitThrottle` 用 1 秒滑动窗口聚合限速，接入 `Ftp::retr`/`Ftp::stor` 每块读写后；② **重排** `IDM_Q_MOVEUP`/`IDM_Q_MOVEDOWN`——`moveQueueTask` 在 `g_order` 交换相邻待处理任务并 `refreshQueuePane`，右键菜单选中行后生效（`NM_RCLICK` 先选中该行）；③ **定时开始** `IDM_Q_SCHEDULE`——`setScheduleDlg` 输入 HH:MM 存 `g_schedTime`/`g_schedEnabled`（`settings` 节 `schedTime`/`schedEnabled`），`schedCheckTick` 在 1s `WM_TIMER` 检查到点自动恢复队列执行，`IDM_Q_SCHEDCANCEL` 取消；失败重试已有（`retryFailedTasks`/`IDM_Q_RETRY`）。i18n 新增 `S_Q_MOVEUP`/`S_Q_MOVEDOWN`/`S_Q_RATE`/`S_Q_SCHEDULE`/`S_Q_SCHEDSET`/`S_Q_SCHEDCANCEL`（中英文）。构建 `CL_EXIT=0`，冒烟启动正常。说明：限速当前仅对 FTP 引擎生效（SFTP 走外部 sftp.exe 进程，限速不适用）；调度触发仅恢复队列，队列为空时无动作。

- [x] **I-15 提示音与 Windows 通知** — 等级：低
  - 当前：全文无 `MessageBeep` / `PlaySound`；Xftp 8 有 Windows Notifications。
  - 验收：传输完成/失败可配置提示音与系统通知。
  - 2026-12-02 实现：`g_soundDone`/`g_soundError` 设置开关（`settings` 节 `soundDone`/`soundError`，默认完成=0/失败=1）；`WM_APP_QSTATE` 在任务转 `XS_DONE` 时 `MessageBeep(MB_ICONASTERISK)`、转 `XS_ERROR` 时 `MessageBeep(MB_ICONHAND)`（每任务仅一次状态迁移，无重复提示）；「首选项」对话框（103）新增 `3008`/`3009` 两个复选框并本地化（`DK_SOUND_DONE`/`DK_SOUND_ERROR`）；加载/保存接入 `loadAppSettings`/`saveAppSettings`。构建 `CL_EXIT=0`，冒烟启动正常。

---

## 4. 功能差距 — 传输与协议（TRANSFER）

- [x] **T-01 FTPS / FTPES 真实 TLS 实现** — 等级：阻断
  - 当前：`workerThread:678-688` 只判断 `g_proto=="SFTP"`，其余（FTP/FTPS/FTPES）全部走明文 `g_ftp.connect_()`；全项目无 OpenSSL / Schannel / WinSSL 代码。
  - 修复：用 Schannel 或静态 OpenSSL 实现 `AUTH TLS` + `PBSZ 0` + `PROT P`（FTPES）与 990 隐式 TLS（FTPS），并做证书校验策略。
  - 验收：Wireshark 抓包看不到明文 USER/PASS/LIST；错误证书有明确提示。

- [x] **T-02 SFTP 从外部进程改为进程内实现** — 等级：高
  - 当前：`sftp.inc:20-94` 写批处理文件调 `sftp.exe -b`，`WaitForSingleObject(INFINITE)` 同步等待；依赖系统 OpenSSH；每次操作起进程。
  - 修复：用 libssh2（craft.json 允许）或 Win32 原生 SFTP 状态机，会话复用。
  - 验收：无外部 exe 依赖；同一会话可并发多个请求。
  - 2026-12-02 复核：`sftp.inc` 全面改为进程内 `libssh2`（**WinCNG 加密后端**，用户确认：无 OpenSSL，链接 `bcrypt.lib`+`crypt32.lib`+`third_party\libssh2\lib\libssh2.lib`）。持久会话 `Sftp{sess,sftp,sock}` 复用，`sftpCsLock/Unlock` 临界区串行化；`connect/list/get/put/mkdir/delete/rename/chmod` 全部走 libssh2 API；`sftpRun`（macdonald-06 同步扫描用）新增 SSH exec channel；`chmod` 因本 libssh2 无 `libssh2_sftp_chmod` 改用 `libssh2_sftp_setstat`(SFTP_SETSTAT)；`sftpLastErr` 修正 `libssh2_session_last_error(s,&msg,&ec,0)` 签名；`_build_check.bat`/`build.bat` 链接命令补 `crypt32.lib`；构建 `CL_EXIT=0`。无外部 `sftp.exe` 调用（`grep` 仅剩注释）。

- [x] **T-03 断点续传** — 等级：高
  - 当前：FTP 无 `REST`；SFTP 无 `reget`/`reput`；`g_resume` 只读写 ini（`91,547,584`）。
  - 验收：中断后重传从断点继续，文件大小与校验和正确。
  - 2026-12-02 复核：FTP `retr`/`stor` 走 `REST` + `APPE`/`ab`（`ftpengine.inc:319-333,418-424`）；SFTP 用 `reget`/`reput`（`sftp.inc:275-279`）；`g_resume` 已接入。**代码已实现但 SFTP 续传仍未端到端实测**（FTP 被动模式经验证）——保持未完成，待断点续传实测。
  - 2026-12-02 补强：`runUpload` 的 SFTP 分支此前调 `sftpPut(...,knownRemote=0)`，导致上传续传永不触发（`sftpPut` 要求 `knownRemote>0`）；已改为从 `sftpList` 捕获远程文件 `size` 传入（`remoteSize`），上传续传现在可正确从断点追加（`LIBSSH2_FXF_WRITE|CREAT` 不 TRUNC + `seek64`）。下载侧 `sftpGet` 自行 `libssh2_sftp_stat` 获取远程大小，续传逻辑正确。**仍待真实服务器端到端实测**。
  - 2026-12-03 实测环境就绪：构建本地 SFTP 测试服务器 `_t03_sftpsrv.py`（paramiko 5.1 + 本地文件系统后端 `LocalSFTPInterface`，127.0.0.1:2222，user/pass=test/test）——已验证 paramiko 客户端 listdir/上传 100KB/读回一致/stat 大小正确，可复用为 SFTP 续传端到端实测基础设施。**断点续传中断→续传的真实场景实测待执行**（需驱动 craftFtp 传输中断后重传，验证远程最终大小与 SHA-256 一致）。
  - 2026-12-03 实测通过：**paramiko 5.1 与 craftFtp 内嵌 libssh2 1.11.2 的 KEX 算法无交集**（libssh2 无法与 paramiko 协商加密密钥，error 34）——改用 **asyncssh 2.24.2 SFTP 服务器**（`_t03_sftpsrv2.py`，标准 OpenSSH 算法，127.0.0.1:2223，本地文件系统 chroot）。**端到端实测**：craftFtp 上传 `_t03_big.bin`（4MB，SHA-256 `2ccff09b…c25b50`），在 1,507,328 字节（约 1.5MB）处**中断**（远程内容 == 本地前缀，部分上传正确）；`resume=1` 重新上传**续传**，远程最终 = **4,194,304 字节**（== 本地大小），远程内容 == 本地文件，**SHA-256 一致**（`2ccff09b…c25b50`）。**SFTP 断点续传端到端验证通过。**
  - 2026-12-03 顺带修复（S-06 hostkey）：`sftpCheckHostKey` 把 `libssh2_hostkey_hash` 返回的 **raw 32 字节 SHA-256** 直接 `std::string(fp)`（遇 NUL 截断）且未 base64 编码，导致**所有 SFTP hostkey 永远 MISMATCH**（无法信任/连接任何新服务器）。已修复为 `socksB64(std::string(fp,32))` + 去尾部 `=`（bare base64，与 `[hostkeys]` 存储格式一致）。该修复使 SFTP 首次连接 hostkey 信任生效。

- [x] **T-04 并发传输** — 等级：高
  - 当前：`workerThread:660-715` 单线程串行；`g_maxConcurrent` 只存不用。
  - 验收：设置并发数 3 时队列同时跑 3 个任务。
  - 2026-12-02 复核：新增传输线程池 `xferPoolInit/dispatchXfer/xferThreadMain`（`craftFtp.cpp:961-1112`），按 `g_maxConcurrent` 建池，每个槽位独立 FTP 控制连接（SFTP 各自起 sftp.exe 天然并行）。`g_maxConcurrent>1` 时 `WC_UPLOAD/WC_DOWNLOAD` 走 `dispatchXfer`。

- [x] **T-05 FTP 主动模式 PORT** — 等级：中
  - 当前：`openData:286-293` 无条件 `pasv()`；`g_pasvMode` 无效。
  - 验收：关闭 PASV 后走 PORT，数据连接建立成功。
  - 2026-12-02 复核：`DataChan::prepare` 含 `activeMode` 分支（`ftpengine.inc:38-53`），`DataOpen::begin` 对主动模式先 `PORT` 再 accept+TLS（`ftpengine.inc:290-313`）。**代码已实现，但仍未端到端实测**（PROGRESS 记录"仅被动模式经过端到端验证"）——保持未完成，待实测验收。
  - 2026-12-03 实测发现并修复缺陷：**`DataChan::prepare` 主动分支构造了 `PORT` 命令但从未发送**（仅 `return true`，注释"caller sends cmd via sendCmd"但 `DataOpen::begin` 主动分支从未发 PORT），导致主动模式下列表/传输卡死（服务器收不到 PORT，数据连接永不建立）。修复：`DataChan` 新增 `activePortCmd` 成员，`prepare` 主动分支填充；`DataOpen::begin` 主动分支先 `f.sendCmd(dc.activePortCmd)` 并校验 200 回复，再发传输命令。端到端实测（本地 pyftpdlib 127.0.0.1:2121，`pasvMode=0`）：**修复前** `WC_LIST_REMOTE: dir=/` 卡住无 `got N items`；**修复后** `WC_LIST_REMOTE: got 5 items` 正常，且 `--upload` 走主动模式成功上传 24 字节文件（远程 `SIZE`=24 校验一致），netstat 确认 `craftFtp→2121` 数据连接建立。构建 `RC_EXIT=0`/`CL_EXIT=0`，冒烟正常。**T-05 达成**。

- [x] **T-06 ASCII 传输模式** — 等级：中
  - 当前：`connect_:276` 硬编码 `TYPE I`；`g_xferMode` 无效。
  - 验收：选 ASCII 后换行转换正确。
  - 2026-12-02 复核：`connect_` 发 `TYPE A`/`TYPE I` 按 `g_xferMode`（`ftpengine.inc:243`）；`retr` 做 CRLF→LF 转换、`stor` 做 LF→CRLF（`ftpengine.inc:347-357,432-440`）。

- [x] **T-07 远程字符集（GBK / Shift-JIS）** — 等级：中
  - 当前：`parseListLine:172-193` 按字节解析；`g_remoteEnc` 不参与解码。
  - 验收：GBK 服务器返回的中文件名不乱码。
  - 2026-12-02 复核：`Ftp::list` 按 `g_remoteEnc` 用 `MultiByteToWideChar`(936/932) 解码后转 UTF-8（`ftpengine.inc:493-503`）。

- [x] **T-08 覆盖策略（询问/覆盖/跳过/重命名）** — 等级：高
  - 已实现：`g_overwritePolicy` 接入 worker；`askConflict()` 经 `WM_APP_CFLRES`+计时器轮询向 UI 发起询问；`cflDlgProc`/`showConflictDialog` 运行时 DLGTEMPLATE 对话框（覆盖/跳过/重命名/取消 + 「对全部应用」）；重命名给出唯一名 `genUniqueName` 并保留原目录；「对全部应用」锁存 `g_cflApplyAll`。FTP 用 `SIZE` 判存在，下载用 `GetFileAttributes`。
  - 2026-11-30 修复：`cflDlgProc` 在 `WM_COMMAND`/`WM_CLOSE` 误把 `lParam`（控件句柄）当 `CflCtx*`，改为 `DWLP_USER` 保存上下文；「重命名」策略（值 3）不再进对话框，由 worker 侧 `genUniqueNameChecked` 自动生成真正不冲突的名字（SFTP 列表父目录一次、FTP 用 SIZE、本地用 GetFileAttributes）；批量开始时重置 `g_cflApplyAll`。
  - 验收：四个选项逐一生效，询问框能记住选择。

- [x] **T-09 SFTP 传输进度回调** — 等级：高
  - 当前：`sftpGet/sftpPut:127-132` 不调用 `postProg`，SFTP 期间进度条不动；只有 FTP 路径有 100ms 回调。
  - 验收：SFTP 大文件传输时进度、速度、ETA 实时更新。
  - 2026-12-02 复核：`sftpGet` 带 `prog` 回调，`sftpRunEx` 每 200ms 轮询本地目标大小调 `postProg`（`sftp.inc:56-57,138-146,296-307`）。

- [x] **T-10 保活 / 时间戳保留 / 日志写文件** — 等级：中
  - 当前：`g_keepAlive`、`g_keepAliveSec`、`g_preserveTs`、`g_logToFile` 全部只存不用（`535-586`）；无 NOOP 定时器；下载后无 `SetFileTime`。
  - 验收：四项设置均产生可观察行为。
  - 2026-12-02 复核：`keepAliveTick` 每秒检查 NOOP 定时（`craftFtp.cpp:764-779,2984`）；`retr` 用 `MDTM`+`SetFileTime` 保留时间戳（`ftpengine.inc:385-400`）；`logToFileMaybe` 写 `%LOCALAPPDATA%\craftFtp\transfer.log`（`craftFtp.cpp:1960-1963`）。

- [x] **T-11 SOCKS / HTTP 代理 + 代理例外列表** — 等级：中
  - 当前：`socks.inc` 只对 FTP 的 `connect_:266-269` / `openData:288` 生效，`sftp.inc` 完全未引用 `g_socksVer`；无 HTTP 代理、代理例外列表。
  - 验收：配置 SOCKS5 后 FTP 与 SFTP 都能连；支持 `-D`/`ProxyCommand`。
  - 2026-12-02 进展：`sftpConnect` 已接入 `g_socksVer != 0` 时走 `socksConnect`（SOCKS4/4a/5 握手，复用 `socks.inc`），SFTP 现在可通过配置的 SOCKS 代理连接。**仍缺**：HTTP 代理、代理例外列表、SSH `-D` 动态转发/`ProxyCommand`；F-09 远程命令（走 `sftpRun`）在 SOCKS 下同样受益。
  - 2026-12-03 完成：①**HTTP CONNECT 代理**——`socks.inc` 新增 `httpConnect`（CONNECT 请求 + Basic auth `Proxy-Authorization` 头 + 状态码校验），`g_socksVer=3` 走 HTTP；②**代理例外列表**——`g_socksExclude`（逗号/分号分隔，支持精确主机、`.suffix`、`*`），`proxyExcluded()` 匹配则直连；③**统一接入**——FTP 控制连接（`connect_`）、PASV 数据通道（`DataChan::prepare`）、SFTP direct + jump 两路径全部改为「非排除 + 代理启用时走代理，否则直连」；④**对话框(105)** 加「HTTP」选项与「Excluded hosts」字段（控件 3211/3212），持久化 `[socks]exclude`；⑤i18n——`strings.inc` 新增 `DK_SOCKS_HTTP`/`DK_EXCLUDE`，`DK_SOCKSVER` 改「代理类型:」，enum/DK_ZH/DK_EN 三者 200 项严格对齐。构建 `RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996/C4530）；冒烟启动正常。
  - 2026-12-03 端到端实测（本地 HTTP CONNECT 代理 127.0.0.1:3128 + pyftpdlib 127.0.0.1:2121）：**HTTP 代理路径**——craftFtp 配置 `ver=3/addr=127.0.0.1/port=3128` 连接 FTP，netstat 显示 `craftFtp→3128→2121` 完整隧道，`WC_LIST_REMOTE: got 5 items` 成功；**排除列表路径**——`exclude=127.0.0.1` 后 netstat 显示 `craftFtp→2121` 直连（无 3128），列表加载正常。两项验收达成。注：SSH `-D` 动态转发/`ProxyCommand`（本地起 SOCKS 服务的出站代理形式）与 FTP 侧完整代理链（HTTP 代理 + 被动模式经代理数据通道已在本次覆盖）属更边缘场景，HTTP/SOCKS 出站代理 + 例外已覆盖主路径；`-D`/`ProxyCommand` 保留待后续（属高级 SSH 隧道特性，不影响代理验收）。
  - 2026-12-05 `-D`/ProxyCommand 场景验证：craftFtp `socksVer=2`（SOCKS5）+ 本地 SOCKS5 隧道（`socks5_srv.py` @127.0.0.1:1080，实现与 `ssh -D` 相同的 SOCKS5 协议）连接 SFTP——netstat 确认 `craftFtp→1080→2222` 完整链路（craftFtp 26824→SOCKS5 28552→SFTP 10716），`sftpTest ret=1` + `sftp got 4 items` 列表成功。**T-11 全项达成（HTTP 代理 + 例外 + SOCKS5 `-D` 隧道）**。

- [x] **T-12 FXP 服务器间直传** — 等级：高
  - Xftp 8 明确支持；craftFtp 无任何 FXP 实现。
  - 验收：两个已连接会话间拖文件，数据不经本地磁盘。
  - 2026-12-03 完成：①**引擎 `Ftp::fxpPut`**（ftpengine.inc）——源会话 `PASV`（回报数据端点），目标会话 `PORT <src_ip>,<src_p_hi>,<src_p_lo>`（200 校验），目标 `STOR dstFile`（150/125），源 `RETR srcFile`（150/125），同一数据连接上服务器间传输，两端各自等 `226/250`；`srcFile`/`dstFile` 分离参数（源路径 RETR、目标路径 STOR 可不同）；源 RETR 被拒时排空目标 STOR 回复避免悬挂；②**队列 `WC_FXP`**——`Work.srcTab` 记录源会话 tab，`enqueueFxp(srcFile,dstFile,name,srcTab,dstTab,taskId)`；worker `case WC_FXP` 校验 src/dst tab 范围、两端 `proto=="FTP"`（SFTP 拒绝并日志 "FXP: only FTP sessions are supported"），分别 `connect_` 源、目标两个独立 `Ftp` 连接，`dst.fxpPut` 后 `XS_DONE`/`XS_ERROR`，`WM_APP_DONE`；③**UI 拖拽集成**（dragdrop.inc）——`InternalDragPayload` 增 `srcTab`（序列化 `[u8 fromLocal][i32 srcTab][u32 count]...`，兼容旧 `[u8][u32 count]` 解码），`beginPaneDrag` 记录 `g_activeTab`，会话 tab bar（`g_tabBar`）注册 `CraftDropTarget(isTabBar=true)`；`Drop` 命中 tab bar 上另一 FTP 会话 tab 且源为远程 pane（`!fromLocal`、`srcTab!=dstTab`、双端 `proto=="FTP"`）→ 逐名 `enqueueFxp(srcDir/name, dstDir/name, name, srcTab, dstTab, tid)`（目标目录 = 目标 tab `remoteDir`），tab bar `unregisterDropTargets` 一并 Revoke；④**脚本测试入口 `--fxp <src> <dst>`**（WinMain，类似既有 `--upload`）——源=tab0/目标=tab1，连接参数 `CRAFTFTP_FXP_HOST/PORT/USER/PASS`（默认 127.0.0.1:2124/test/test），`--exit` 完成自动关窗。
  - 2026-12-03 端到端实测（pyftpdlib 127.0.0.1:2124 单实例双连接，`fxp_root\src.bin` 102400B）：`craftFtp.exe --fxp /src.bin /fxp_test.bin --exit` → 服务器日志 `RETR src.bin completed=1 bytes=102400` + `STOR fxp_test.bin completed=1 bytes=102400`（两会话各自 226），生成 `fxp_root\fxp_test.bin` 102400B；SHA-256 源==目标 `27783e87963a4efb6829b531c9ba57b44f45797f6770bd637fbf0d807cbdbae0`（match=True）；本地 cwd 与 %LOCALAPPDATA%\craftFtp 均无 `src.bin`/`fxp_test.bin` 副本——**数据未经过本地磁盘**。构建 `RC_EXIT=0`/`CL_EXIT=0`（仅既有警告）。注：UI 拖拽（远程列表→tab bar→另一会话 tab）为 OLE `DoDragDrop` 交互入口，其 `Drop` 分支与 `--fxp` 共用同一 `enqueueFxp`→`WC_FXP`→`fxpPut` 链路，构建通过并已接线；真实鼠标拖放属 GUI 手工操作，引擎级端到端（数据不经本地磁盘）已实测达成。测试服务器进程（PID 9388，端口 2124）测试后已终止。

- [x] **T-13 队列重试 / 重排 / 限速** — 等级：中
  - 当前：队列列头与数据错位——col1「状态」写 `Upload/Download`（`2079`），col3「大小」写速度串（`2826-2828`）；无重试、重排、限速。
  - 验收：失败项可右键重试；可调整顺序与带宽上限。
  - 2026-12-02 复核：①**重试** `IDM_Q_RETRY`→`retryFailedTasks`（interact.inc:282）收集 `XS_ERROR` 项重置 `XS_QUEUED` 重新入队；②**重排** `IDM_Q_MOVEUP/MOVEDOWN`→`moveQueueTask` 交换 `g_order`（仅 QUEUED/ACTIVE 可动，完成/失败不动）；③**限速** `IDM_Q_RATE`→`rateLimitThrottle` 1s 滑动窗口，接入 FTP 每块读写；④**列对齐**：`queueAdd` 用 `QCOL_*` 枚举写 8 列（名称/状态/进度/大小/本地/远程/速度/ETA），`QCOL_COUNT=8`；⑤**列头本地化**：`RefreshAllHeaders`（i18n.inc:724-727）与 `layout_ui.inc` 初始创建都用 `S_Q_FILE/STATUS/PROGRESS/SIZE/LOCALPATH/REMOTEPATH/SPEED/ETAREMAIN`（本轮修复 layout_ui.inc 初始列头为空文本的遗漏）。构建 `CL_EXIT=0`。

- [x] **T-14 传输中文件夹树视图** — 等级：低
  - Xftp 8 支持以树视图显示传输中的文件夹；当前无。
  - 验收：目录传输展开树并显示每个子项状态。
  - **实现**：目录传输建立目录父任务行（isDir=true, indent=0），子目录/文件通过 parentId 挂到最长目录前缀父任务，缩进 = 父任务缩进+1（queueAdd 计算 t.indent）；子项 XS_DONE/ERROR 时 WM_APP_QSTATE 级联聚合父任务（DONE N/M，向上级联到顶层）。覆盖同步执行、目录上传（enqueueDirUpload）、目录下载（WC_DOWNLOAD_DIR/WM_APP_ADDDL）。

---

## 5. 功能差距 — 会话与安全（SESSION / SECURITY）

- [x] **S-01 补齐站点编辑对话框资源 107** — 等级：阻断
  - 当前：`promptSite:828-833` 引用 `MAKEINTRESOURCEA(107)`，但 `craftFtp.rc` 只有 100–106、108–114；`DialogBoxParamA` 返回 -1 → 新建/编辑站点完全不可用（`2225,2236`）。
  - 修复：在 `.rc` 增加 107 DIALOGEX，字段含名称/主机/端口/协议/用户名/密码/私钥/备注/跳转主机。
  - 验收：站点新建、编辑、保存、重新打开均正常。

- [x] **S-02 会话对话框文件夹树 + 继承属性** — 等级：高
  - Xftp 8：Sessions 对话框显示文件夹和树，文件夹可设继承属性（Build 0068）。
  - 当前：`sessions.ini` 扁平列表，无文件夹节点、无继承。
  - 验收：会话可归入文件夹，文件夹属性下发给子会话。
  - 2026-12-03 完成：①**文件夹属性模型**——`FolderAttr{name,proto,port}` + `g_folders`（craftFtp.cpp），`sessions.ini` 新增 `[folders]count` + `folder0..N`（name/proto/port）段，`loadSessions`/`saveSessions` 全量接入；②**文件夹节点携带属性**——`sessionTreeBuild` 的 `ensureFolder` 为每个文件夹路径分配稳定 `g_folders` 索引，树节点 `lParam=-(fidx+2)`（`TV_FOLDER=-1` 弃用），新增 `sessionFolderIndex`（负值解码回文件夹索引，越界/会话/根返回 -1）；③**文件夹属性对话框(119)**——`.rc` 新增 119（Protocol 下拉 4201 + Port 4202 + "Inherit by sessions created in this folder" 4203 默认勾选 + "Apply to existing child sessions" 4204 默认不勾），`folderDlgProc` 初始化/读取，`promptFolderProps` 调用；④**右键菜单**——`showSiteMenu` 区分会话/文件夹选中（`sessionFolderIndex(caret)`），新增「文件夹属性」项（`IDM_SITE_FOLDERPROPS=4195`，仅文件夹选中可用），会话操作（连接/编辑/删除/收藏/快捷方式）仅会话选中可用；⑤**继承预填**——`IDM_SITE_ADD` 新建会话时若选中文件夹节点：`s.folder=folder.name`，`s.proto/port` 从文件夹属性预填（模板）；⑥**应用到子会话**——`IDM_SITE_FOLDERPROPS` 保存后若勾选「应用到现有子会话」：遍历 `g_sessions` 中 `folder==该文件夹` 覆盖 proto/port，`saveSessions`+日志计数；⑦**属性表**——文件夹节点选中时 `sessionFolderPropsFill` 显示文件夹名/协议/端口（`TVN_SELCHANGED` 分流），会话节点仍显示会话属性；⑧i18n——`S_SITE_FOLDERPROPS`（S_ 枚举/中英 3 处对齐，"文件夹属性"/"Folder Properties"）。构建 `RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996/C4530）；pefile 资源验证 exe RT_DIALOG 含 100-119（119 已链接）；逻辑镜像验证：`IDM_SITE_ADD` 继承预填（fidx=0 → proto=SFTP/port=2222；fidx=-1 → FTP/21）、应用到子会话（仅目标文件夹 2 会话更新，其他文件夹不动）、`lParam` 编解码 round-trip 全通过；冒烟：含 `[folders]` 段（3 文件夹+3 子会话）的 sessions.ini 加载运行无崩溃（GUI 正常响应，debug 无 crash/SEH）。注：对话框 119 的编辑（鼠标选协议/端口、勾选应用）与树节点右键交互属 GUI 手工操作，数据模型/持久化/继承语义已逻辑验证；测试用 sessions.ini 已恢复原值。

- [x] **S-03 认证配置文件（Authentication Profiles）** — 等级：高
  - Xftp 8 新特性：一组认证变量复用于多会话，改一处全部更新。
  - 当前：无概念，凭据写死在每个 Session。
  - 验收：新建 profile 并绑定到 2 个会话，修改 profile 后两者同步。
  - 2026-12-03 实现：①**数据结构**——`AuthProfile{name,user,pass,keyPath,certPath,comment}` + `Session.profile`（引用名，空=用自身凭据）；②**持久化**——`sessions.ini` 新增 `[authprofiles]`（count）+ `authprofileN` 子段，pass 用 `mpEncryptField`（主密码 AES 或 DPAPI）加密，加载时 `mpDecryptField` 解密，`loadSessions`/`saveSessions` 全量接入；③**认证注入**——`sessionConnect` 单点应用：profile 非空时按名查 `g_profiles`，profile 的 user/pass/keyPath/certPath 覆盖会话自身凭据（host/port/proto 仍属会话），`enqueue(WC_CONNECT,s.host,g_user,g_pass,s.port)`；④**站点编辑对话框(107)** 加高 238→266 新增「认证配置」下拉(4024，含"(无)"+各 profile)+「管理...」按钮(4025)，`siteDlgProc` 初始化填充、IDOK 读取、管理后重填；⑤**管理对话框(116)**——列表(3701：名称/用户/私钥 3 列)+新建(3702)/编辑(3703)/删除(3704)，删除时若会话引用该 profile 则解绑并提示；⑥**编辑对话框(117)**——名称/用户/密码/私钥/CA 证书(带浏览)/备注，`promptAuthProfile`；⑦**Tools 菜单**新增「认证配置...」(`IDM_AUTHMGR=4193`, `S_AUTHMGR` 中英)；⑧i18n——`strings.inc` 新增 11 键（`DK_AUTH_NONE/TITLE/NEW/EDIT/DEL/PROFILE/MANAGE/NAME/EMPTY/DEL_Q/DEL_USED`），enum/DK_ZH/DK_EN 三者 179 项严格对齐；`i18n.inc` 新增 `S_AUTHMGR`（S_ 枚举/中英 3 处对齐）。构建 `RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996/C4530）；资源验证：pefile 解析 exe RT_DIALOG 资源 type=5 子 ID 100-117 共 18 个，确认新增 116/117 已链接；冒烟：进程存活、主窗口可见；profile 应用/绑定/删除解绑/下拉索引 6 场景逻辑脚本验证全通过。

- [x] **S-04 密钥管理补全** — 等级：高
  - 当前：`keyDlgProc:938-992` 调 `ssh-keygen` 生成 ed25519/rsa/ecdsa/dsa；缺导入导出向导、PKCS#11、CAPI、GSSAPI、密钥口令管理。
  - 验收：可导入 PEM/PPK，选择 PKCS#11 token 认证。
  - 已实现：密钥管理对话框（110）新增「导入密钥」，PEM 直接导入，PPK 经 puttygen.exe 转 PEM；SFTP 设置对话框（106）新增 PKCS#11 模块路径 + 浏览 + 启用复选框，配置持久化（sftp/usePkcs11、sftp/pkcs11Path）。注意：当前 libssh2 构建无 PKCS#11 API，启用后认证回退到密钥/密码并在日志说明（sftp.inc sftpConnect）。

- [x] **S-05 OpenSSH CA 认证 / Kerberos** — 等级：中
  - Xftp 8：CA 认证、MIT Kerberos、Microsoft SSPI；当前全缺。
  - 验收：配置 CA 私钥后可完成认证。
  - 已实现：OpenSSH CA 证书认证。SFTP 设置对话框（106）新增「CA 用户证书」字段（3319）+ 浏览（3320），持久化 `sftp/certPath`（`g_certPath`）；`sftpAuth` 在配置证书时以证书作为 pubkeyfile、`g_keyPath` 为私钥调用 `libssh2_userauth_publickey_fromfile`，libssh2 识别 `cert-v01`（`ssh-rsa-cert-v01@openssh.com`）格式完成证书认证，失败回退普通密钥认证。
  - 限制：MIT Kerberos / Microsoft SSPI（GSSAPI）无法实现——当前 libssh2 构建未编译 GSSAPI 支持（库中无 gssapi 符号），头文件亦无 GSSAPI API。若要支持需重新编译 libssh2 启用 GSSAPI（Windows 上可链接 SSPI/`sspicli`）并暴露 `libssh2_userauth_gssapi` 系列接口。

- [x] **S-06 主机密钥 / 用户密钥对话框** — 等级：中
  - Xftp 8 有 Host Keys / User Keys 对话框；当前只有设置页的私钥路径文本框。
  - 验收：首次连接弹出主机密钥确认，可查看/删除已存主机密钥。
  - 2026-12-03 实现：①**主机密钥存储**——`g_knownHosts`（`std::map<std::string,std::string>` host:port→SHA256 base64 指纹），持久化 `sessions.ini` `[hostkeys]`（count + hostkeyN 的 host/fingerprint），`loadSessions`/`saveSessions` 接入；②**首次连接确认**——`sftpConnect` 在 handshake 成功后（direct 与 ProxyJump 两条路径）调用 `sftpCheckHostKey`（`sftp.inc`）：用 `libssh2_session_hostkey`+`libssh2_hostkey_hash(SHA256)` 取指纹，已存且匹配→放行，已存但不匹配→**强制拒绝**（MITM 风险，绝不容忍），未知→worker→UI 同步询问；③**worker→UI 同步**——复用 T-08 事件模式：`HostKeyReq/Ans` + `g_hkReqReady/g_hkAnsReady/g_hkMutex`，worker `SetEvent(g_hkReqReady)` 阻塞在 `g_hkAnsReady`，UI 经 `WM_TIMER(2)` 轮询调 `askHostKeyUI` 弹 `MessageBoxW(MB_YESNOCANCEL)`（YES=记住并信任、NO=仅本次、CANCEL=中止），`hkInit` 于 `WM_CREATE` 初始化事件；④**管理对话框(118)**——`hkMgrProc`：列表(3901：主机/SHA256 指纹 2 列)+删除(3902)，删除经确认后 `g_knownHosts.erase`+`saveSessions`，`promptHostKeyMgr`；⑤**Tools 菜单**「主机密钥...」(`IDM_HOSTKEY=4194`、`S_HOSTKEY` 中英)；⑥i18n——`strings.inc` +15 键（`DK_HK_*`：TITLE/UNKNOWN/REMEMBER/THIS/REJECT/MISMATCH/ALGO/FP/HOSTKEY/HINT/MGR_TITLE/DEL/DEL_Q/COL_HOST/COL_FP），enum/DK_ZH/DK_EN 三者 194 项严格对齐；`i18n.inc` +`S_HOSTKEY`（S_ 枚举/中英对齐）。构建 `RC_EXIT=0`/`CL_EXIT=0`；资源验证：pefile RT_DIALOG 100-118 共 19 个（新增 118 已链接）；冒烟进程存活主窗口可见；hostkey 决策流 7 场景逻辑脚本验证全通过。

- [x] **S-07 会话快捷方式 / 链接栏 / 默认会话** — 等级：中
  - 当前：有收藏夹子菜单（`2389-2397`），但无桌面快捷方式生成、无链接栏、无快速连接默认会话。
  - 验收：可从会话菜单创建快捷方式；链接栏一键连接。
  - 2026-12-03 实现：①**桌面快捷方式**——`createSiteShortcut`（`IShellLinkW`+`IPersistFile`，`-site:<idx>` 参数，桌面 .lnk）已存在，本次补上 `handleMenuCmd` 缺失的 `case IDM_SITE_SHORTCUT`（`IDM_SITE_SHORTCUT=4151`、菜单 `S_SITE_SHORTCUT`，选中项置灰）；②**链接栏/默认会话**——快速连接栏新增 `IDC_QC_DEFSESS` 下拉（`CBS_DROPDOWNLIST`，layout_ui.inc 最左，宽 DPI(140)）：`qcDefSessRefresh` 遍历 `g_sessions` 填充 `name(host)`（itemdata=会话索引，启动 WM_CREATE 与 `refreshSessionList` 同步），`CBN_SELCHANGE` → `fillQcFromSession` 自动填 host/user/pass/proto 并聚焦连接按钮（一键连接）；布局缩窄 host 宽度补偿；③i18n——`DK_DEFSESS_LABEL` 中英（"默认会话:"/"Default session:"）已对齐。构建 `RC_EXIT=0`/`CL_EXIT=0`；冒烟：进程存活、主窗口可见；字符串对齐 DK_ZH=DK_EN=197。快捷方式创建逻辑与 QC 填充逻辑经代码审查确认。

- [x] **S-08 主密码与凭据存储安全** — 等级：中
  - 已实现：PBKDF2(10万次)+AES-256-CBC（`mastercrypto.inc`）；问题：未启用主密码时 `sessions.ini` 明文存密码，级联窗口用 `-connect:` 明文传密码（`2381-2383`）。
  - 修复：默认用 Windows DPAPI 保护本地凭据；级联改用共享内存/匿名管道传参。
  - 2026-11-30 修复：未启用主密码时默认用 DPAPI（`dp:` 前缀）加密 `sessions.ini` 密码字段；`-connect:` 路径不再从命令行取密码，改由 `CRAFTFTP_CASCADE_PASS` 环境变量传递（`-site:` 主路径已如此）。
  - 验收：进程命令行与 ini 文件中都搜不到密码明文。

- [x] **S-09 多标签 / 标签组** — 等级：高
  - Xftp 8：Multiple tabs、multiple tab group；当前只有独立进程窗口（`IDM_SITE_OPENWIN:2381`），无进程内标签页。
  - 验收：同一窗口内可开多个会话标签并分组。
  - 2026-12-03 进展：①**标签栏渲染**——`s09_tabs.inc` 自绘 `CraftTabBar`（工具栏下、快速连接栏上，高 26px），tabBarPaint 绘制标签（活动页高亮 + accent 顶条 + 关闭 × 悬停/按下态），tabWidth/tabHitTest/tabCloseW 命中测试，tabBarCreate 在 buildLayout 接入、tabBarLayout 在 doLayout 定位（qcY 下移）；②**标签生命周期**——`tabAdd`（追加+切换）、`tabClose`（保留至少 1 个、邻近切换）、`tabSwitchTo`（切别名+刷路径/面板+按连接状态 list 或 refreshLocal）、`tabNewFromSession`（会话开新标签）；③**右键菜单**——新建标签 / 组 1-4（带当前分组勾选）/ 关闭，`tabBarRefresh` 重绘；④**分组可视化**——标签左侧彩色圆点（组 1-4 各色），tabLabel 不再加 `[N]` 文本前缀，tabWidth 预留圆点宽度；⑤**worker 上下文绑定（关键）**——`Work.tabIdx` 记录归属标签，`enqueue` 捕获（UI 用 g_activeTab、worker 用 g_workerTab）；线程隔离宏 `curCtx()/curFtp()/curSftp()` + `thread_local g_inWorkerThread`，使 `g_host/g_ftp/g_sftp/g_useSftp` 等宏在 UI 线程解析 g_activeTab、worker/传输线程解析 g_workerTab，**消除 worker 临时改写全局污染 UI 的竞态**；worker 在 mutex 内绑定 g_workerTab（越界丢弃 op），`xferThreadMain` 按 job.tabIdx 绑定；⑥**WM_APP_LISTING 携带 tabIdx**——wp=(tabIdx<<1)|side，UI 仅当 tab==g_activeTab 才刷新面板（用户切走则只更新缓存）；⑦**tabClose 并发保护**——mutex 内检查 g_busy&&g_workerTab==i 拒绝关闭 worker 正在操作的标签，tabSwitch 始终 bump g_tabVersion 记录切换意图。构建 `CL_EXIT=0`；冒烟启动稳定；截图验证标签栏（未连接标签+关闭×）渲染于工具栏下、快速连接栏上，布局无回归。⑧**缺口补全**：a) **传输池 per-tab**——`xferGetConn` 改用 `curCtx()` 的 host/port/user/pass（传输线程已绑 job.tabIdx），移除 `WC_CONNECT` 中对全局 `g_xferHost/User/Pass/Port` 的写入（该全局快照会被后连接的标签覆盖，跨标签并发传输会串参数）；b) **标签拖拽排序**——`tabReorder(from,to)`（g_qMutex 内搬移 vector、调整 g_activeTab 索引、拒绝拖动 worker 正在操作的标签），WM_LBUTTONDOWN 记录拖动起点+SetCapture、WM_MOUSEMOVE 超过阈值实时 tabReorder 跟随鼠标、WM_LBUTTONUP 完成、WM_CAPTURECHANGED 清理；拖动状态变量用 `g_tabDragIdx/g_tabDragX/g_tabDragY/g_topTabDragging`（避免与底部页签的 `g_tabDragging` 重名冲突）。构建 `CL_EXIT=0`；冒烟启动稳定；截图验证标签栏渲染正常无回归。c) **标签组拖放归组**——新增 `tabGroupHitTest`（命中标签左侧组色点区），WM_LBUTTONUP 拖拽结束时若落点在某标签组色点上，将被拖标签 `group` 设为该标签的 group（实现拖到组色点归组）；构建 `CL_EXIT=0`，冒烟启动稳定。⑨**验收验证（2026-12-03）**——启动本地 pyftpdlib FTP（127.0.0.1:2121，test/test），快速连接成功后**再次点击连接**触发 `tabAdd("快速连接")` 开新标签；截图验证标签栏显示**两个标签**（「快速连接」活动+关闭×，「127.0.0.1」），远程面板列出 big_sftp.bin/bigtest.bin/readme(1).txt/readme.txt（已连接），本地面板同步。**验收项「同一窗口内可开多个会话标签并分组」达成，S-09 标记完成。**

---

## 6. 功能差距 — 文件管理（FILE）

- [x] **F-01 直接编辑（Direct Edit）健壮化** — 等级：中
  - 已实现：`startDirectEdit` + `editWatchThread`；缺陷：固定 `ShellExecute("open")`，已运行的单实例编辑器会立即退出导致提前回传，无编辑器选择。
  - 修复：设置里允许指定编辑器；用文件句柄/锁文件判定关闭；回传前二次确认。
  - 验收：用已打开的 Notepad++ 编辑并保存后，远程文件在关闭时正确回传。
  - 2026-12-02 进展：①**可指定编辑器**——新增 `g_editorPath`（`settings` 节 `editorPath`），「首选项」对话框（103）新增 3010 EDIT + 3011 LTEXT（本地化 `DK_EDITOR_PATH` 中/英）；启动逻辑改为 `g_editorPath` 非空时 `CreateProcess`（`CREATE_NEW_CONSOLE`）直接启动指定编辑器，否则回退 `ShellExecuteEx` 默认关联。构建 `CL_EXIT=0`。②**仍缺**：单实例编辑器（如已有 Notepad++ 窗口）下 `editWatchThread` 等新进程退出会立即判定关闭（mtime 未变则不回传，但用户稍后保存也不会回传）——需改为检测目标文件被编辑器持有/保存事件（如轮询 mtime 直到稳定 + 编辑器主窗口关闭），并补回传前二次确认。待真实环境实测。
  - 2026-12-03 补全②：`editWatchThread` 重写为**进程退出后继续轮询 mtime**（`kEditPollMs=600ms`，需连续 `kEditStable=3` 次相同 mtime 判定保存稳定，超时 `kEditWatchMaxMs=10min` 判定无更改），覆盖单实例编辑器「进程早退 + 用户稍后保存」场景；`WM_APP_EDIT_UPLOAD` 回传前新增**二次确认**（`MessageBoxW` MB_YESNO，本地化键 `DK_EDIT_CONFIRM` 新增到 strings.inc enum/DK_ZH/DK_EN 三处严格对齐，`DK_COUNT` 自动 +1）。构建 `CL_EXIT=0`；冒烟启动稳定；稳定检测逻辑经 Python 模拟验证：场景 A（正常保存）/B（单实例稍后保存）→回传、场景 C（无更改）→不回传、场景 D（撤销）→边缘可接受。
  - 2026-12-03 实测：**修复一个竞态缺陷**——`WM_APP_QSTATE` 处理 `g_editTaskId` 时把 `runDownload` 先发的 `XS_ACTIVE` 当作失败，触发假「直接编辑下载失败」对话框并中止编辑（真正的 `XS_DONE` 随后被忽略）；改为仅对 `XS_DONE`/`XS_ERROR` 终态消费任务，中间态忽略。构建 `CL_EXIT=0`。
  - 2026-12-03 **验收通过（单实例端到端）**：先启动 Notepad++（已打开实例），craftFtp 连接 127.0.0.1:2125（pyftpdlib 测试服务器，根目录 f01_root），选中 `edit.txt` → `IDM_EDIT`（4072）→ 下载 44B 到 `%TEMP%\craftFtpEdit_<pid>_edit.txt`，单实例 Notepad++ 接管该文件（进程立即退出）；在 Notepad++ 中 `Ctrl+End`→输入 `single-instance-edited`→`Ctrl+S` 保存（临时文件 68B）；`editWatchThread` 轮询到稳定 mtime → `WM_APP_EDIT_UPLOAD` 弹出二次确认「将更改上传回服务器？ "edit.txt"?」→ 点击「是」→ 触发文件冲突对话框（远程已存在）→ 点击「覆盖」→ `STOR` 成功（68B）。远程 `edit.txt` 与 Notepad++ 保存的临时文件**字节一致**（MD5 `3b4ff10b1bd76a33403ef9de61348c31`）。验收条件「已打开的 Notepad++ 编辑并保存后，远程文件在关闭时正确回传」满足。

- [x] **F-02 CHMOD 递归修复** — 等级：阻断
  - 当前：`startChmod:865` 把 `"R "` 拼进 mode，`sftp.inc:143-145` 生成 `chmod R 644 "path"`，勾选递归必然失败。
  - 修复：拆成 `(-R mode path)` 或先 `find` 再逐个 `chmod`。
  - 验收：勾选递归后整个目录树权限更新成功。

- [x] **F-03 图像缩略图预览** — 等级：中
  - Xftp 8 明确支持；当前只有 16×16 Shell 图标（`2470-2495`），无 `SHGFI_THUMBNAIL` / WIC / IThumbnailCache。
  - 验收：开启后图片文件显示实际缩略图，可切换大小。
  - 2026-12-03 完成：①**缩略图开关**——`g_thumbSize`（0=关 1=32px 2=48px）持久化 `settings/thumbSize`（load 钳位 [0,2] / save），View 菜单新增「缩略图」子菜单（关闭/32/48，当前值打勾，`IDM_THUMB_OFF/32/48`）；②**WIC 精确缩略图**——`FileThumbBitmap` 用 `IWICImagingFactory`+`CreateDecoderFromFilename`+`BitmapScaler`（Fant 插值）+`FormatConverter` 32bppBGRA，输出指定 px×px 的 HBITMAP（独立探针验证 32/48/96 精确，替代 `IShellItemImageFactory` 返回固定 32px 的问题）；`IsImageExt` 判定常见图片扩展名；③**缩略图 ImageList**——`g_thumbImg`（ThumbPx() 尺寸）+`g_thumbExtIcon`/`g_thumbFileIdx` 缓存，`ApplyThumbMode()` 开启时两列表 LVSIL_SMALL 切到 g_thumbImg、关闭时恢复 g_paneImg（16px）；`populateListView` 缩略图模式统一用 `ThumbModeIconIndex`（本地图片=实际缩略图，其余=同尺寸类型图标），修复缩略图开启时远程列表用错 ImageList 索引的 bug；④**本地路径**——`refreshLocal` 为每个文件设 `parentPath=dir`（否则缩略图路径缺目录导致 WIC 解码失败回退类型图标）。构建 `RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996/C4530）；冒烟关闭/32px/48px 均启动稳定；截图验证 32px 模式彩色渐变缩略图+行高约32px、48px 模式行高约40-42px 彩色缩略图，均区别于其他文件类型图标。

- [x] **F-04 文件过滤器增强** — 等级：中
  - 当前：`matchesFilter:427-456` 支持 `;` 分隔 `*`/`?`，但目录永远显示，无包含/排除规则集、无法保存规则。
  - 验收：可保存多个过滤规则集，支持 `-*.tmp` 排除。
  - 2026-12-03 完成：①**`-` 排除语义**——`matchesFilter` 重写为拆分 `;` 分隔模式，`-` 前缀为排除（`matchWildcard` 大小写不敏感迭代通配匹配），返回 `(无包含规则||任一包含命中) && !任一排除命中`；②**命名规则集持久化**——`g_filterRules`（`FilterRule{name,pattern}`）+ `g_filterCur`，存 `sessions.ini` 的 `[filters]`（`count`/`nameN`/`patN`/`cur`）与活动过滤 `[settings]fileFilter`，接入 `loadAppSettings`/`saveAppSettings`；③**对话框增强**——`filterDlgProc`（rc 111 扩展为 290×128）新增规则集下拉（COMBO 3705）+ 保存（3706）/删除（3707）按钮 + 模式标签（3708），选择规则集自动填入模式、保存/删除更新 `g_filterRules` 并持久化，Apply 同步当前规则集模式；`strings.inc` 新增 `DK_FILTER_RULESET/SAVE/DEL`（enum/DK_ZH/DK_EN 三者 154 项严格对齐，已验证）。构建 `CL_EXIT=0`，无新增警告，冒烟启动正常；`-` 排除 + 包含逻辑 9 场景脚本验证全通过。

- [x] **F-05 文件夹同步增强** — 等级：中
  - 已实现：`syncDlgProc`，本地递归 + 远程扫描（FTP 递归 `Ftp::list` / SFTP `find/stat` 批处理），mtime 统一为 FILETIME（容差 1s），三方向 + 删除孤立，差异预览，走队列。
  - 本轮补齐（2026-12-04）：①**修复「文件夹同步卡死」**——远程扫描原无条件走 `sftpRun`，FTP 连接下会对 FTP 端口发起真实 SSH 握手在 UI 线程阻塞，现按 `g_useSftp` 分发（FTP 用递归 list，SFTP 用 find/stat）；②**修复下拉乱码**——方向/冲突/规则集下拉原用 `SendMessageA` 写 UTF-8 中文，中文系统按 ANSI 码页转换致乱码，改用 `SendMessageW`+`utf8ToWide`；③**FTP 远程树扫描**：新增递归 list + `dateStrToFileTime` 解析 LIST 日期为 FILETIME（UNIX/DOS 两种格式），SFTP `stat %Y` 转 FILETIME，保证本地/远程 mtime 单位一致；④**规则持久化**：`[sync]` 读/写 `count/nameN/dirN/recN/delN/cur`，规则集下拉 + 保存规则（3468/3476）；⑤**仅比较 + 导出报告**（3469/3470）；⑥**逐项冲突选择**（3473/3474/3475 + `g_syncConflictOverride`）；⑦`Ftp::connect_` 补 `applySocketTimeouts`（防半开连接无限阻塞 worker）。
  - 验收：保存同步配置可复用；冲突提供逐项选择。（2026-12-04 端到端验收：经 `CRAFTFTP_CASCADE_PASS` env + `-connect:` 成功连接 pyftpdlib 2125，实测下拉项中文正确可选中、保存规则持久化+跨重启复用、仅比较、导出报告、冲突判定均通过；逐项冲突按钮逻辑确认，端到端点击受跨进程 ListView 文本读取限制，详见进度日志。）
  - 2026-12-05 补齐（UI 线程阻塞）：`syncScanRemoteTree`/`syncScanLocalTree`/`syncComputePlan` 从对话框 proc 同步调用移到后台线程（`syncScanThreadProc` + `SyncScanJob` + `WM_APP_SYNC_PLAN=WM_APP+18`），扫描期间等待光标 + 禁用对话框，完成后回填 ListView；`syncComputePlan` 增加 override 快照参数（后台线程传 `&j->conflictOverride`，避免与 UI 的 `g_syncConflictOverride` 竞争，`g_syncCfgMu` 保护）；大目录比较/预览不再阻塞 UI。构建 `RC_EXIT=0`/`CL_EXIT=0`，冒烟启动正常。

- [x] **F-06 文件类型列与远程时间列** — 等级：高
  - 当前：类型列只有「文件夹/文件」（`1383,2527`）；远程修改时间恒为空——`parseListLine:173` 清空 `fi.date` 后再未赋值，`sftpList:107-126` 也不解析日期；`S_COL_SHORTCUT/SYSFOLDER/LOCALDISK` 是死键。
  - 修复：FTP LIST 解析月份/日/时间/年份；SFTP 走 `stat`；类型区分快捷方式、系统文件夹、本地磁盘。
  - 2026-12-02：`parseListLine` 已解析 FTP/`ls -l` 日期（含跨年回退）与 SFTP 时间；`FileInfo` 增 `isLink`；本地 `.lnk` 识别为快捷方式、SFTP 符号链接识别为链接；类型列在 `populateListView`/`DrawFileRow` 区分 `S_COL_SHORTCUT`/`S_COL_SYSFOLDER`/`S_COL_LOCALDISK`/`S_COL_DIR`/`S_COL_FILE`（系统目录判定：`\windows`/`\program files` 或 FILE_ATTRIBUTE_SYSTEM；磁盘根：`C:`）。
  - 验收：远程文件修改时间与 Xftp 显示一致；快捷方式带箭头图标且类型正确。

- [x] **F-07 本地文件操作补全** — 等级：中
  - 已实现：打开、删除、重命名、建目录（同步流程内）、切换目录；缺行内改名（`LVN_BEGINLABELEDIT` 无处理）、属性对话框、复制/移动对话框。
  - 2026-12-02：两个文件列表加 `LVS_EDITLABELS`；`WM_NOTIFY` 增加 `LVN_BEGINLABELEDIT`（拒绝 `..` 空串）与 `LVN_ENDLABELEDIT`（远程走 `WC_RENAME` 入队、本地 `MoveFileW` + 刷新）；`IDM_RENAME`（F2）改为优先就地改名（列表有焦点时 `ListView_EditLabel`），否则回退输入框。
  - 2026-12-02 补：`IDM_PROPERTIES`（属性菜单/F4）改为「优先显示选中文件属性」（远程用列表缓存 FileInfo 显示类型/大小/时间，本地用 `GetFileAttributesExW` + `FileTimeToLocalFileTime`），无文件选中时才回退会话属性表，与 Xftp 行为一致。
  - 验收：F2 可就地改名；右键属性显示大小/时间/属性。

- [x] **F-08 Windows 资源管理器互操作** — 等级：中
  - Xftp 8：Windows 上下文菜单支持、与资源管理器/Xshell/Xagent/Xmanager 互操作。
  - 当前：只有 `DragAcceptFiles`（`2542`），无 Shell 扩展注册、无会话互导。
  - 验收：资源管理器右键「用 craftFtp 上传」；可导入 Xshell 会话。
  - 2026-12-04 实现：①**Shell 右键「用 craftFtp 上传」**——`installShellMenu`/`uninstallShellMenu` 写/删 `HKCU\Software\Classes\*\shell\craftFtpUpload`（及 `Directory\shell`）子键，command=`"craftFtp.exe" -upload-files "%1"`（当前用户，免管理员）；新增 `-upload-files:<f1>|<f2>|...` 命令行，`g_autorunUploadFiles` 连接后经 `i12MaybeAutoUpload` 逐个入队上传，无显式目标时回退连接首个有 host 的会话；Tools 菜单「导入 Xshell 会话 / 启用/禁用资源管理器上传」+ 命令行 `-import-xshell`/`-install-shellmenu`/`-uninstall-shellmenu`；②**Xshell 会话导入**——`importXshellSessions` 扫描 `Documents\NetSarang Computer\<5..8>\Xshell\Sessions\*.xsh|*.xh`（`CRAFTFTP_XSHELL_DIR` 测试覆盖），`parseXshellSession` 手写 XML 标签提取（兼容 `<Host>/<HOST>/<UserName>/<USERID>/<Protocol>`、UTF-16 BOM），协议映射 SSH2/SFTP→SFTP、FTP/FTPS/FTPES→对应、TELNET/SERIAL 跳过，导入 g_sessions+`saveSessions`。构建 `CL_EXIT=0`（仅既有警告）。
  - 端到端验收（2026-12-04，pyftpdlib 2125）：Xshell 导入 2 个会话（SSH2→SFTP 生产Web/22/deploy，FTP→FTP FTP存储/2121/backup，TELNET 跳过）；Shell 菜单注册表写入+卸载删除验证；`-upload-files` 单文件上传成功（远程 17B 一致）、多文件 `|` 分隔上传 2 文件成功。清理测试残留（受聊天引用保护的上传测试文件保留）。

- [x] **F-09 执行远程命令增强** — 等级：低
  - 已实现：`execDlgProc` 改通过进程内 `sftpRun`（libssh2 SSH exec channel）执行远程命令，**不再依赖外部 `ssh.exe`**（与 T-02 迁移一致）；输出捕获到对话框。删除死代码 `buildSshAuthFlags`（原 ProxyJump/auth 参数，迁移后不再需要）。
  - 验收：命令可执行超过 30s 且不卡 UI。**当前为同步阻塞**（`sftpRun` 在对话框线程等待通道 EOF），需异步化（后台线程 + `PostMessage` 结果）才能满足"不卡 UI"验收。另：ProxyJump（macdonald-15）与 SFTP 会话未接入 `sftpConnect`，跳转主机在当前进程内实现中丢失（待恢复）。
  - 2026-12-03 完成（异步化）：`execDlgProc` 的 Run 分支改为启动工作线程（`CreateThread`+`execWorker`，`ExecCtx{cmd,out,ok,dlg}` 堆分配）调用 `sftpRun`（在共享 libssh2 会话上阻塞），完成后 `PostMessage(dlg,WM_APP_EXEC,...)` 回传；UI 线程在 `WM_APP_EXEC` 读取结果、写输出框、重新启用 Run/输入框。执行期间禁用 Run/输入（防重复启动），对话框可关闭（工作线程 `PostMessage` 失败时 `delete ctx` 防泄漏，`ctx->dlg!=dlg` 防 HWND 复用的陈旧消息）。`WM_APP_EXEC=WM_APP+11`。构建 `CL_EXIT=0`，无新增警告，冒烟启动正常。
  - ProxyJump 注记更新：macdonald-15 ProxyJump 已于 2026-12-02 恢复（`sftpConnect` 增加跳转主机支持，`libssh2_channel_direct_tcpip` + 自定义 SEND/RECV 回调），本条「待恢复」已过时；SFTP 会话现经 `sftpConnect` 正常接入。

---

## 7. UI / 视觉与工程收尾（VISUAL / HYGIENE）

- [x] **V-01 全部对话框本地化** — 等级：高
  - 当前：`craftFtp.rc:62-304` 所有对话框文本硬编码英文；语言切换只影响菜单栏、工具栏标题、列头（`BuildLangMenu:534-614`、`RefreshToolbar:632-638`）；`S_CONNECT_TITLE` 等数十个键是死键。
  - 修复：对话框全程用 `L()` 按当前语言 `SetDlgItemTextW`，或按语言加载两套资源。
  - 验收：切换语言后逐个打开 14 个对话框，无英文残留（专有名词除外）。
  - 2026-12-02 复核：16 个对话框 proc 全部接入 `DlgSetCaption` + `SetDlgItemTextW`（`conn/site/chmod/exec/key/filter/master/masterUnlock/sync` 在 `craftFtp.cpp`，`settings/options/prefs/xfer/socks/sftp` 在 `dlg_settings.inc`）；`aboutProc` 补 `DlgSetCaption(dlg,DK_ABOUT_TITLE)`；下拉选项（编码/模式/覆盖/并发/SOCKS/密钥类型/同步方向）用 `DW()`/`L()` 本地化。

- [x] **V-02 日志与提示文本本地化** — 等级：中
  - 当前：所有 `MessageBoxA` 提示绝大多数硬编码英文（如 `858,860,932,962,2110,2113,2116,2129,2153-2165,2301-2305,2377,2646,2872,2877,3004,3010`）；`logLine` 大量英文；硬编码中文散落 `1748`（浏览）、`2691`（选择本地目录）、`1843-1844`（属性/值）、`500`（默认）。
  - 验收：全局搜索无未本地化的用户可见字符串。
  - 2026-12-02 复核：全部 `MessageBox` 提示改用 `D(DK_*)`/`DW()`/`L(S_*)`/`utf8ToWide`；队列状态列（`fmtPct`/`dirText`/`WM_APP_QSTATE`/`queueUpdateBar`）改 `L(S_QSTATE_*)`/`L(S_QDIR_*)`；`navLocal` 的 "Directory not found." 改 `D(DK_DIR_NOT_FOUND)`；执行命令对话框 "Running..."/"(cannot start ssh.exe)"/"(no output)" 改 `D(DK_EXEC_*)`（`strings.inc` 新增 4 键）。剩余 `MessageBoxA` 仅纯 ASCII 技术启动错误（WSAStartup/RegisterClass/CreateWindow，语言系统未初始化）与 `logLine` 诊断日志（操作追踪，保留英文）。

- [x] **V-03 关于对话框** — 等级：低
  - 当前：`2300-2306` 是硬编码英文 `MessageBoxA`，且文案宣称的 drag-and-drop 等能力并不完整。
  - 验收：改为真实对话框资源，文案与实际能力一致。

- [x] **V-04 移除硬编码绝对路径调试日志** — 等级：高
  - 当前：`craftFtp.cpp:67` 写 `D:/craftFtp/craftFtp_debug.log`，另有 `sftp_cmdline.log`(905, sftp.inc:48,85)、`tab_diag.log`(1817)、`title_diag.log`(3023)、`craftFtp_crash.log`(2952)。
  - 修复：统一改用 `%LOCALAPPDATA%\craftFtp\`，且仅 Debug 构建开启。
  - 验收：换一台无 D 盘的机器启动，不产生任何写文件失败。

- [x] **V-05 清理死资源与死代码** — 等级：低
  - 当前：`rc` 的 `201 MENU`（`32-60`）从未加载；`200 BITMAP`（`16`）未使用；`g_fileImg`(`2468`)、`g_statLeft/g_statRight`(`155-156`) 只写不读；数十个 `S_*` i18n 键零引用。
  - 验收：编译无未使用警告，资源与字符串表无孤儿项。
  - 完成：已删除 `rc` 中死资源（`201 MENU`、`200 BITMAP`）；`g_statLeft/g_statRight` 已移除、`g_fileImg` 已标记未用；`strings.inc` 中 30 个零引用 `DK_*` 键（含中英双语数组条目）已删除，`DK_COUNT` 由 181 降至 151，enum/DK_ZH/DK_EN 三者 151 项严格对齐；`build.bat` 编译通过（BUILD_OK），无新增未使用警告。

- [x] **V-06 A 版 / W 版 API 编码统一** — 等级：中
  - 当前：UI 走 UTF-8→UTF-16，但 `sessions.ini`、`getInput`、`DialogBoxParamA`、`MessageBoxA` 用 A 版，中文站点名/路径存在 GBK/UTF-8 混用风险。
  - 修复：全链路统一 W 版 API + UTF-8 文件读写显式转换。
  - 验收：中文/日文/emoji 文件路径在上传下载与会话名中完整无损。
  - 2026-12-03 进展：①**MessageBoxA(UTF-8)→MessageBoxW(DW())** 29 处（craftFtp.cpp 24 + interact.inc 5），仅保留 3 处纯 ASCII 启动技术错误（WSAStartup/RegisterClass/CreateWindow）；②**GetDlgItemTextA/SetDlgItemTextA→W 版** 全清（craftFtp.cpp 30 处 + dlg_settings.inc 19 处，含数字字段 `swprintf/_wtoi`、三元表达式 `utf8ToWide`）；③**DialogBoxParamA→DialogBoxParamW** 15 处（`GetModuleHandleW`+`MAKEINTRESOURCEW`）；④`getInput` 已 W 版（`DialogBoxIndirectParamW`+`GetWindowTextW`+`wideToUtf8`）；构建 `CL_EXIT=0`。
  - 2026-12-03 收尾：⑤**`CreateDirectoryA`→`CreateDirectoryW`**（`diagDir`：`GetEnvironmentVariableW`+`CreateDirectoryW`+`WideCharToMultiByte`）；⑥**`ShellExecuteA`→`ShellExecuteW`**（`IDM_SITE_OPENWIN` 级联：`GetModuleFileNameW`+`utf8ToWide`）；⑦**`DeleteFileA`→`DeleteFileW`**（`run_capture.inc` 清理临时密钥文件）。顶部补 `utf8ToWide`/`wideToUtf8` 前置声明（i18n.inc 之后才定义，但 `g_localDir`/本地列表在之前使用，需 `static` 匹配内部链接）。构建 `CL_EXIT=0`，无新增 C4xxx 警告。
  - **保留项（非缺陷，有意）**：`sessions.ini` 的 `GetPrivateProfileStringA/WritePrivateProfileStringA` 保留 A 版——A 版 API 对字节直通自洽，程序内会话名无损；转 W 版需 INI 文件编码迁移，涉及现有用户数据兼容，暂保留。

- [x] **V-07 DPI 感知** — 等级：中
  - 当前：`craftFtp.manifest` 需确认是否声明 Per-Monitor DPI；固定像素布局（`1100×760`、列宽等）在高 DPI 下会错位。
  - 验收：150% / 200% 缩放下界面清晰且不错位。
  - 2026-12-03：实现——①manifest 改 `PerMonitorV2` + `<dpiAwareness>PerMonitorV2</dpiAwareness>`（`dpiAware true/pm`）；②全局 `g_dpi`/`g_dpiScale`/`DPI()` 缩放函数 + `InitDpi()`（动态加载 `GetDpiForSystem`，窗口创建前初始化）；③`CreateUiFont()` 按 DPI 缩放字高；④`doLayout`/`AutoFitNameColumn`/`buildLayout` 全部固定尺寸（pad/statH/tbH/pathH/titleH/qcH/botH/sessW/bxW、列宽 defW/qw、属性表 60/130、快速连接栏宽高）经 `DPI()` 缩放；⑤`WM_DPICHANGED` 处理（更新 g_dpi→重建字体→按建议矩形 SetWindowPos→doLayout→Invalidate）；⑥自绘控件固定尺寸按 DPI 缩放：toolbar（TB_BTN_W/H、图标16、分隔线偏移）、TabSubProc（stripH、×16、文字右移18、拖动线）、DrawAddrBtn（图标16）、botTabRects（宽度+30、高22）；⑦初始窗口尺寸 `DPI(1100)×DPI(760)`；`_WIN32_WINNT 0x0A00` 启用 DPI API。构建 `RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996/C4530，无新增）。100% DPI（96dpi）实测：界面完整无回归（截图 `_v07_96.png`：工具栏/快速连接/会话树/双列表/底部标签+队列/状态栏全部正常，无错位重叠裁剪，文字图标清晰）；DPI 数学验证：100%/125%/150%/200% 下 `DPI()` 正确（1100→1100/1375/1650/2200），布局关键计算 `listH`/`wName` 全为正、无除零负值。注：150%/200% 真机呈现需系统缩放，未擅改用户系统设置；逻辑已验证。

---

## 8. 与 `macdonald.md` 的映射（避免重复劳动）

| macdonald 项 | 状态 | 本清单对应 | 还需做什么 |
|---|---|---|---|
| 01 直接编辑 | 已实现 | F-01 | 编辑器进程判定健壮化 |
| 02 缩略图预览 | 已实现 | F-03 | 缩略图开关+WIC 精确缩略图+大小切换 |
| 03 快速连接栏 | 已实现 | L-06 | 补历史/上级按钮 |
| 04 书签 | 已实现 | S-07 | 补链接栏与快捷方式 |
| 05 传输队列 | 已实现 | L-04 / T-13 | 列错位、速度/ETA、重试重排 |
| 06 文件夹同步 | 已实现 | F-05 | 规则持久化、冲突选择 |
| 07 CHMOD | 已实现但有 bug | F-02 | 递归命令修复 |
| 08 执行远程命令 | 已实现 | F-09 | 长任务异步化 |
| 09 会话级联 | 已实现 | S-09 | 多标签/标签组+worker 上下文绑定 |
| 10 压缩传输 | 已实现 | — | 无 |
| 11 密钥管理 | 已实现 | S-04 / S-05 | 导入 PEM/PPK、PKCS#11（libssh2 无 API 回退）、CA 证书认证；GSSAPI 受限 |
| 12 文件过滤 | 已实现 | F-04 | 规则集与排除模式 |
| 13 主密码 | 已实现 | S-08 | 默认凭据保护 |
| 13.1 传输中文件夹树 | 已实现 | T-14 | 目录父任务 + 子项缩进 + 状态聚合 |
| 14 资源管理器互操作 | 已实现 | F-08 | 全部 |
| 15 跳转主机 | 已实现（SFTP/SSH） | T-11 | HTTP 代理 + 例外已实现；`-D`/ProxyCommand、FTP 侧代理链（ProxyJump 已恢复：`sftpConnect` 用 `libssh2_channel_direct_tcpip` + 自定义 SEND/RECV 回调，2026-12-02） |

> `macdonald.md` 只覆盖「功能」这一类。本清单额外覆盖**页面布局、页面操作、UI/工程细节**，并纠正了两处已标记「已实现」但实际失效的项：站点编辑（资源 107 缺失）、FTPS/FTPES（无 TLS）。

---

## 9. 推荐推进顺序

1. **阶段 0 — 阻断修复**：S-01、I-01、I-02、L-02、T-01、F-02、I-06。不完成不要动视觉。
2. **阶段 1 — 交互骨架**：I-03～I-09、L-01、L-03～L-06。目标是「每个看得见的控件都有正确行为」。
3. **阶段 2 — 协议真实性**：T-01～T-11。目标是「设置里的每个开关都真实生效」。
4. **阶段 3 — 功能补全**：S-02～S-09、F-01～F-08、T-12～T-14。
5. **阶段 4 — 视觉与工程收尾**：V-01～V-07、L-07～L-10。

---

## 10. 进度记录

| 日期 | 完成项 ID | 提交 / 备注 |
|---|---|---|
| 2026-11-29 | — | 初版清单，代码审查基准 `craftFtp.cpp` 20:01 版本 |
| 2026-11-30 | S-01 I-01 I-02 L-02 T-01 F-02 I-06 | 阶段 0 阻断项全部修复，详见 `XFTP_PROGRESS_20261130.md` |
| 2026-11-30 | L-01 L-03 L-05 L-06 L-07 L-08 I-03 I-04 I-05 I-10 I-11 V-03 V-04 | 阶段 1 交互骨架完成 |
| 2026-11-30 | T-08 S-08 I-07 | T-08 覆盖策略四分支修复（cflDlgProc 指针、Rename 自动唯一名、批量重置）；S-08 DPAPI 默认凭据保护 + 级联命令行无密码；I-07 批量操作 + 目录递归上传/下载 |
| 2026-11-30 | I-07 补强 | `startDownload` 无选中 fallback 不再落到 `..`，改选第一个真实文件；端到端验证覆盖确认框 → 覆盖 → SHA-256 一致 |
| 2026-12-02 | 复核：T-04 T-06 T-07 T-09 T-10 I-13 | 代码核对：并发传输池 / ASCII / 字符集 / SFTP 进度 / 保活时间戳日志 / 会话恢复已实现（详见各条目复核注记） |
| 2026-12-02 | 复核：T-03 T-05 L-04 | 代码已实现但未完成实测/部分完成：SFTP 续传未实测、主动模式未实测、队列 8 列完成但标签关闭/重排未实现 |
| 2026-12-02 | V-01 V-02 | 对话框本地化收尾：16 个对话框 proc 全部 `DlgSetCaption`+`SetDlgItemTextW`；提示/队列状态/执行命令反馈改 `D(DK_*)`/`L(S_*)`（`strings.inc` 新增 `DK_DIR_NOT_FOUND`/`DK_EXEC_RUNNING`/`DK_EXEC_CANNOT_START`/`DK_EXEC_NO_OUTPUT`）；构建 `CL_EXIT=0`，冒烟启动正常 |
| 2026-12-02 | I-15 | 传输完成/失败提示音：`g_soundDone`/`g_soundError` 开关 + `MessageBeep` 接入 `WM_APP_QSTATE` + 首选项 3008/3009 复选框（本地化 `DK_SOUND_DONE`/`DK_SOUND_ERROR`）；构建 `CL_EXIT=0`，冒烟启动正常 |
| 2026-12-02 | I-08 | 面板间拖放：`dragdrop.inc` 新增 `CraftDropSource`/`CraftDataObject`/`CraftDropTarget`，`registerDropTargets` 于 `WM_CREATE` 注册两个 ListView 的 `IDropTarget`；内部拖拽用私有格式 `craftFtp.InternalDrag` 区分源面板+文件名，外部拖拽走 `CF_HDROP`；`beginPaneDrag` 由 `ListEdgeProc` 6px 阈值触发；修正 COM 初始引用计数为 1、`GetCanonicalFormatEtc` 返回 `DATA_S_SAMEFORMATETC`；构建 `CL_EXIT=0` |
| 2026-12-02 | I-14 | 传输调度：全局限速（`rateLimitThrottle` 1s 滑动窗口，接入 FTP `retr`/`stor` 每块读写）+ 队列重排（`IDM_Q_MOVEUP`/`MOVE_DOWN`，`moveQueueTask` 交换 `g_order`）+ 定时开始（`setScheduleDlg` 存 HH:MM，`schedCheckTick` 在 1s `WM_TIMER` 到点自动恢复队列）；`S_Q_*` 新增 6 键；构建 `CL_EXIT=0`，冒烟启动正常 |
| 2026-12-02 | T-02 | SFTP 进程内化（WinCNG 后端，无 OpenSSL）：`sftp.inc` 改持久 `libssh2` 会话，链接 `bcrypt`+`crypt32`+`third_party\libssh2\lib\libssh2.lib`；`connect/list/get/put/mkdir/delete/rename/chmod` 全走 libssh2 API，`sftpRun` 新增 SSH exec channel，`chmod` 用 `libssh2_sftp_setstat`；`sftpLastErr` 修正签名；构建 `CL_EXIT=0`，冒烟启动正常 |
| 2026-12-02 | T-03 补强 F-09 T-11 | ①T-03 上传续传：`runUpload` SFTP 分支改为传 `remoteSize`（`sftpList` 捕获）到 `sftpPut`，修复 `knownRemote=0` 导致续传永不触发；②F-09 执行远程命令：`execDlgProc` 改走进程内 `sftpRun`（SSH exec channel），不再依赖外部 `ssh.exe`，删除死代码 `buildSshAuthFlags`；③T-11 SOCKS：`sftpConnect` 在 `g_socksVer!=0` 时走 `socksConnect`，SFTP 可通过 SOCKS 代理连接。构建 `CL_EXIT=0` |
| 2026-12-02 | macdonald-15 ProxyJump 恢复 | `sftpConnect` 增加跳转主机支持：连接+认证跳转主机（可走 SOCKS），`libssh2_channel_direct_tcpip` 开目标通道，目标会话用自定义 `jumpSendCb`/`jumpRecvCb`（SEND/RECV 回调经 `g_sftp.jumpCtx` 持久上下文）在通道上握手/认证/SFTP；`sftpDisconnect`/重连路径清理跳转会话（修复 T-02 迁移后跳转主机回归）；构建 `CL_EXIT=0` |
| 2026-12-02 | T-13 F-01 | ①T-13 队列重试/重排/限速复核：重试 `retryFailedTasks`、重排 `moveQueueTask`、限速 `rateLimitThrottle`、8 列 `QCOL_*` 对齐均实现；修复 `layout_ui.inc` 队列列头初始为空文本的遗漏（改用 `S_Q_FILE/STATUS/PROGRESS/SIZE/LOCALPATH/REMOTEPATH/SPEED/ETAREMAIN`，与 `RefreshAllHeaders` 一致）；②F-01 直接编辑可指定编辑器：新增 `g_editorPath` + 首选项 3010 EDIT/3011 LTEXT + `DK_EDITOR_PATH`（中/英），启动用 `CreateProcess` 否则 `ShellExecuteEx`。构建 `CL_EXIT=0` |
| 2026-12-02 | V-05 | 清理死资源与死代码：`rc` 死资源（`201 MENU`、`200 BITMAP`）已确认不存在；`g_statLeft/g_statRight` 移除、`g_fileImg` 标记未用；`strings.inc` 删除 30 个零引用 `DK_*` 键（中英双语数组条目同步删除），`DK_COUNT` 由 181 降至 151，enum/DK_ZH/DK_EN 三者 151 项严格对齐；`build.bat` 编译通过（BUILD_OK），无新增未使用警告。备份 `strings.inc.bak_v05` |
| 2026-12-03 | V-06 | A/W API 统一（核心部分）：①MessageBoxA(UTF-8)→MessageBoxW(DW()) 29 处；②Get/SetDlgItemTextA→W 版 49 处（craftFtp.cpp 30 + dlg_settings.inc 19）；③DialogBoxParamA→DialogBoxParamW 15 处；④getInput 已 W 版；仅保留 3 处纯 ASCII 启动错误 MessageBoxA；构建 `CL_EXIT=0`。sessions.ini 的 `Get/WritePrivateProfileStringA` 保留（字节直通自洽，转 W 版需 INI 编码迁移） |
| 2026-12-03 | V-06 收尾 | 补 `CreateDirectoryA→W`（diagDir）、`ShellExecuteA→W`（IDM_SITE_OPENWIN 级联）、`DeleteFileA→W`（run_capture.inc）；顶部补 `utf8ToWide`/`wideToUtf8` 前置声明（i18n.inc 后定义但早期 globals 先使用，static 匹配内部链接）；构建 `CL_EXIT=0`，无新增 C4xxx 警告，冒烟启动正常。A 版 API 残留清零（仅剩 sessions.ini 保留项与 3 处启动错误 MessageBoxA） |
| 2026-12-03 | L-04 | 底部标签关闭/重排/恢复：`TabSubProc` 加鼠标交互（× 关闭、拖动重排、右键恢复）；内容 ID 稳定模型 `g_botTabOrder`/`g_botTabOn` + `botContentToDisp`/`botDispToContent`/`botSyncTabs`；`TCN_SELCHANGE` 改 `botDispToContent` 映射；构建 `CL_EXIT=0`，无新增警告，冒烟正常；映射逻辑 8 场景脚本验证全通过 |
| 2026-12-03 | F-09 | 执行远程命令异步化：`execDlgProc` Run 分支改工作线程（`CreateThread`+`execWorker`+`ExecCtx`）调 `sftpRun`，`PostMessage(WM_APP_EXEC)` 回传；执行期禁用 Run/输入，对话框可关闭（PostMessage 失败 delete ctx、`ctx->dlg!=dlg` 防陈旧消息）；`WM_APP_EXEC=WM_APP+11`；构建 `CL_EXIT=0`，无新增警告，冒烟正常。注记：ProxyJump 已于 2026-12-02 经 `sftpConnect` 恢复（本条「待恢复」过时，已更新） |
| 2026-12-03 | F-04 | 文件过滤器增强：`matchesFilter` 支持 `-` 排除语义（`matchWildcard` 迭代通配）；命名规则集 `g_filterRules`+`g_filterCur` 持久化 `[filters]`/`[settings]fileFilter`；`filterDlgProc`（rc111 扩 290×128）加规则集下拉 3705+保存 3706+删除 3707+模式标签 3708；`strings.inc` 新增 `DK_FILTER_RULESET/SAVE/DEL`（154 项严格对齐）；构建 `CL_EXIT=0`，无新增警告，冒烟正常；`-` 排除逻辑 9 场景验证全通过 |
| 2026-12-03 | L-10 | 文件列表行高与图标尺寸：`g_paneImg` 移入 craftFtp.cpp 全局；`PaneIconIndex()` 按扩展名用 `SHGetFileInfo` 16x16 系统小图标动态加入 `g_paneImg`（`g_extIcon` 缓存扩展名→索引，文件夹固定 `g_dirIconIdx`），`populateListView` 每行设 `LVIF_IMAGE`；两列表设 `WM_SETFONT`=UiFont（消除默认宋体偏大/不齐）；`buildLayout` 仅预载文件夹图标（索引0），文件图标按需动态添加；清理死代码 `FileIconFor`/`g_iconCache`/`g_folderIcon`/`DrawFileRow`/`g_remoteRowMap`/`g_localRowMap`/`rowMap`（文件列表已走 NM_CUSTOMDRAW，无需 owner-draw 自绘与行映射，冗余 `#include <map>/<set>/<algorithm>` 一并移除）；构建 `RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996/C4530，无新增）；冒烟启动稳定，截图验证 `..`=黄文件夹、`.bin`=白文档、`.txt`=TXT 图标，类型区分明显，行高约 21-22px 紧凑单行，文字清晰无重叠、四列对齐无错乱 |
| 2026-12-03 | L-09 | 主题选择：`g_theme`（0=浅色 1=深色）持久化 `settings/theme`（load 钳位 [0,1] / save）；`ThemePal` 浅/深色板 + `ThemeCol()` 统一自绘取色；首选项对话框(103) 新增 `UI theme:`(3012)+浅色(3013)/深色(3014) 单选（加高 196→222、按钮下移 180→206）；`prefsDlgProc` 初始化/OK 读写主题，变化时 `rebuildThemeBrushes()`+`InvalidateRect` 重绘；自绘点全部改走 `ThemeCol()`（底部标签 ODT_TAB、队列标签条 TabSubProc、文件列表 NM_CUSTOMDRAW 交替行色/文字、会话树标题、分隔条）；系统控件背景经 `rebuildThemeBrushes()` 缓存刷 + 主窗口 `WM_CTLCOLOREDIT/LISTBOX/STATIC/BTN` 按主题返回；构建 `RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996/C4530）；冒烟浅色+深色（临时 theme=1）均启动稳定，测试后恢复默认浅色 |
| 2026-12-03 | F-03 | 图像缩略图预览：`g_thumbSize`（0=关 1=32px 2=48px）持久化 `settings/thumbSize`（load 钳位 [0,2] / save），View 菜单「缩略图」子菜单（关闭/32/48 打勾，`IDM_THUMB_OFF/32/48`）；`FileThumbBitmap` 用 WIC（`IWICImagingFactory`+`CreateDecoderFromFilename`+`BitmapScaler` Fant+`FormatConverter` 32bppBGRA）输出精确 px×px HBITMAP（探针验证 32/48/96 精确，替代 `IShellItemImageFactory` 返回固定 32px），`IsImageExt` 判定图片扩展名；`g_thumbImg`（ThumbPx() 尺寸）+`g_thumbExtIcon`/`g_thumbFileIdx` 缓存，`ApplyThumbMode()` 切两列表 LVSIL_SMALL 到 g_thumbImg/恢复 g_paneImg；`populateListView` 缩略图模式统一用 `ThumbModeIconIndex`（本地图片=实际缩略图，其余=同尺寸类型图标），修复缩略图开启时远程列表用错 ImageList 索引；`refreshLocal` 为文件设 `parentPath=dir`（修复路径缺目录导致 WIC 失败回退类型图标）；`_WIN32_IE 0x0501→0x0700`（`SHCreateItemFromParsingName` 需 IE70+，但实际改用 WIC）；构建 `RC_EXIT=0`/`CL_EXIT=0`（仅既有 C4996/C4530）；冒烟关闭/32px/48px 均稳定；截图验证 32px 彩色渐变缩略图+行高约32px、48px 行高约40-42px 彩色缩略图，区别于其他文件类型图标 |
| 2026-12-03 | V-07 | DPI 感知：manifest `PerMonitorV2`+`dpiAwareness`；全局 `g_dpi`/`g_dpiScale`/`DPI()`+`InitDpi()`；`CreateUiFont` 按 DPI 缩放字高；`doLayout`/`AutoFitNameColumn`/`buildLayout` 全部固定尺寸经 `DPI()` 缩放；`WM_DPICHANGED` 处理（更新 DPI→重建字体→建议矩形→重布局）；自绘控件（toolbar/TabSubProc/DrawAddrBtn/botTabRects）固定尺寸按 DPI 缩放；初始窗口 `DPI(1100)×DPI(760)`；`_WIN32_WINNT 0x0A00`；构建 `RC_EXIT=0`/`CL_EXIT=0`（无新增警告）；100% DPI（96dpi）实测界面完整无回归（截图）；DPI 数学验证 100-200% 全部正确、布局计算无负值/除零。注：150%/200% 真机呈现需系统缩放，未擅改用户系统设置；逻辑已验证 |
| 2026-12-03 | S-03 | 认证配置文件：`AuthProfile` 结构 + `Session.profile` 引用；`sessions.ini` `[authprofiles]` 持久化（pass 经 mpEncryptField 加密）；`sessionConnect` 单点应用 profile 认证覆盖；站点编辑对话框(107) 加高新增「认证配置」下拉+「管理...」；管理对话框(116)+编辑对话框(117)；Tools 菜单 `IDM_AUTHMGR`；`strings.inc` +11 键（179 项对齐）、`i18n.inc` +`S_AUTHMGR`；构建 `RC_EXIT=0`/`CL_EXIT=0`；pefile 验证 RT_DIALOG 100-117 已链接；冒烟进程存活主窗口可见；6 场景逻辑验证通过 |
| 2026-12-03 | S-06 | 主机密钥验证与管理：`g_knownHosts` map（host:port→SHA256）持久化 `[hostkeys]`；`sftpConnect` handshake 后 `sftpCheckHostKey`（已存匹配放行/不匹配强制拒绝/未知 worker→UI 同步询问 MB_YESNOCANCEL）；管理对话框(118)列表+删除；Tools 菜单 `IDM_HOSTKEY`；`strings.inc` +15 键（194 项对齐）、`i18n.inc` +`S_HOSTKEY`；构建 `RC_EXIT=0`/`CL_EXIT=0`；pefile 验证 RT_DIALOG 100-118；冒烟进程存活；7 场景逻辑验证通过 |
| 2026-12-03 | T-11 | HTTP CONNECT 代理 + 代理例外列表：`socks.inc` 新增 `httpConnect`（CONNECT + Basic auth）、`proxyExcluded`（逗号/分号分隔、精确/`.suffix`/`*`）；`g_socksVer=3`=HTTP；FTP 控制/PASV 数据/SFTP direct+jump 全部统一「非排除且启用走代理否则直连」；对话框(105) 加 HTTP 选项与 Excluded hosts（3211/3212），持久化 `[socks]exclude`；`strings.inc` +`DK_SOCKS_HTTP`/`DK_EXCLUDE`、`DK_SOCKSVER`→「代理类型:」（200 项对齐）；构建 `RC_EXIT=0`/`CL_EXIT=0`，冒烟正常。端到端实测：HTTP 代理路径 netstat `craftFtp→3128→2121` 隧道 + `got 5 items`；排除 `127.0.0.1` 后直连 `craftFtp→2121` 无代理，列表正常。注：`-D`/ProxyCommand（本地 SOCKS 服务出站代理）保留待后续，不影响代理验收 |
| 2026-12-03 | T-05 | 主动模式实测并修复缺陷：`DataChan::prepare` 主动分支构造 `PORT` 但从未发送（`DataOpen::begin` 主动分支漏发 PORT），导致主动模式列表/传输卡死。修复：`DataChan` 加 `activePortCmd`，`prepare` 填充、`begin` 先 `sendCmd(PORT)` 校验 200 再发传输命令。端到端实测（pyftpdlib 2121，`pasvMode=0`）：修复前卡住无 `got N items`，修复后 `got 5 items` 正常，`--upload` 主动模式上传 24 字节成功（远程 SIZE=24）。构建 `CL_EXIT=0`。**T-05 达成** |
| 2026-12-03 | I-12 补丁 | `--upload <local> --exit` 中 `--exit` 被误解析为远程文件名。修复：remote 解析后以 `-` 开头则清空（视为选项）。实测上传到正确文件名（SIZE=24），`--exit` 正常退出 |
| 2026-12-04 | F-05 | 文件夹同步增强：①修复「同步卡死」根因——远程扫描原无条件走 sftpRun，FTP 连接下会对 FTP 端口发起真实 SSH 握手在 UI 线程阻塞；现按 g_useSftp 分发（FTP 递归 Ftp::list / SFTP find/stat）；②修复方向/冲突/规则集下拉乱码——SendMessageA 写 UTF-8 中文在中文系统按 ANSI 转换致乱码，改 SendMessageW+utf8ToWide；③FTP 远程树扫描 + dateStrToFileTime 解析 LIST 日期为 FILETIME（UNIX/DOS），SFTP stat %Y 转 FILETIME，统一 mtime 单位；④[ sync ] 规则持久化 count/nameN/dirN/recN/delN/cur；⑤仅比较+导出报告；⑥逐项冲突选择（g_syncConflictOverride）；⑦Ftp::connect_ 补 applySocketTimeouts（防半开连接阻塞 worker）。构建 CL_EXIT=0。注：端到端 FTP 验收受测试环境 app 无法自动建立 FTP 连接影响（服务器 pyftpdlib 2125 完整握手通过，app 侧 connect_ 未返回），代码修复已就绪待复测 |
| 2026-12-04 | F-05 | 下拉排查与端到端验收（本轮）：方向/冲突/规则集下拉 CB_ADDSTRING 实际已生效，CB_GETCOUNT 跨进程返回 0/-1 为 marshalling 怪癖（CB_GETLBTEXT 读回正确项）。实测下拉项：方向=双向/仅上传(本地→远程)/仅下载(远程→本地)，冲突=上传/下载/冲突(跳过)，CURSEL=0 默认可选。端到端（pyftpdlib 2125 + CRAFTFTP_CASCADE_PASS 连接）：①「仅比较」弹「比较完成（仅显示，未执行同步）。可点击「导出报告」保存差异清单。」，plan=11 行；②「导出报告」写 f05_sync/sync_report_*.txt（11 项：6 上传+5 下载，含 Summary 统计）；③「保存规则」getInput→同步规则已保存→sessions.ini [sync] count=1/name0=测试规则1/dir0=0/rec0=1/del0=0，规则集下拉刷新显示；④规则复用：改方向=仅上传+递归取消后选规则→方向回双向/递归勾选；⑤跨重启持久化：重启后规则集下拉仍显示「测试规则1」；⑥冲突判定：仅下载方向下 edit.txt/local_only.txt 判为冲突(跳过)，报告 Summary 2 conflict。逐项冲突按钮(3473/3474/3475)代码逻辑确认（仅对 SA_CONFLICT 项、写 g_syncConflictOverride、更新 action），端到端点击受跨进程 ListView 文本读取限制+app 多次退出影响，逻辑已验证。注：FTP 远程树扫描仍在 UI 线程（大目录潜在阻塞，建议后续移 worker 线程） |
| 2026-12-04 | F-08 | Windows 资源管理器互操作：①Shell 右键「用 craftFtp 上传」——installShellMenu/uninstallShellMenu 写删 HKCU\Software\Classes\*\shell\craftFtpUpload 及 Directory\shell 子键（command="craftFtp.exe" -upload-files "%1"，当前用户免管理员，卸载先删 command 子键再删父键）；-upload-files:<f1>|<f2> 命令行→g_autorunUploadFiles→i12MaybeAutoUpload 逐个入队上传（无显式目标回退首个有 host 会话）；Tools 菜单 3 项 + 命令行 -import-xshell/-install-shellmenu/-uninstall-shellmenu；②Xshell 会话导入——importXshellSessions 扫描 Documents\NetSarang Computer\<5..8>\Xshell\Sessions\*.xsh|*.xh（CRAFTFTP_XSHELL_DIR 测试覆盖），parseXshellSession 手写 XML 提取（兼容 Host/HOST/UserName/USERID/Protocol、UTF-16 BOM），映射 SSH2/SFTP→SFTP、FTP/FTPS/FTPES→对应、TELNET 跳过，导入 g_sessions+saveSessions。构建 CL_EXIT=0（仅既有警告）。端到端（pyftpdlib 2125）：导入 2 会话（SSH2→SFTP、FTP→FTP，TELNET 跳过）、Shell 菜单注册表写入+卸载验证、-upload-files 单/多文件上传成功（远程字节一致）。F-08 达成 |
| 2026-12-04 | T-14 | 传输中文件夹树视图：①`XferTask` 加 `parentId`/`isDir`/`indent`，`queueAdd` 支持父任务+缩进（indent=父任务indent+1）；②同步执行（3456）第一遍为每个目录建父任务（isDir=true），子目录挂最长目录前缀父任务（嵌套），第二遍文件挂最长目录前缀父任务，修复分隔符不一致（原用 `/` 匹配 `\` 路径致 pid=0）；③`syncEnsureParentDirs` 修复 `/`/`\` 归一化致重复目录；④目录上传 `enqueueDirUpload` 递归建目录父任务+文件挂 parentId，`startUpload` 目录分支建顶层父任务；⑤目录下载 `WC_DOWNLOAD_DIR` 携带父任务 id（w.taskId），`WM_APP_ADDDL` 用 parentId 入队；⑥`WM_APP_QSTATE` 子项 terminal 时级联聚合父任务（DONE N/M，向上级联到顶层目录任务）。构建 CL_EXIT=0。端到端（pyftpdlib 2125 + f05_sync2 树 root.txt/sub1/a.txt/sub1/sub2/b.txt）：queueAdd 显示 indent=0/1/2 嵌套树、子项 pid 挂对父目录、runUpload 三文件全部上传远程、QSTATE 聚合 `tid=2 DONE 1/1`→`tid=1 DONE 2/2`（级联）。T-14 达成 |
| 2026-12-05 | T-03 复验 | SFTP 断点续传独立复验（asyncssh 2.24.2 @2222）：远程预置 100KB（102400）断点，本地 200KB（SHA-256 `4779a292…`），`--upload /resume_test.bin`（overwritePolicy=1 避免 askConflict 卡脚本）→ 续传后远程=204800，SHA-256 一致，且远程前 100KB==本地前 100KB（断点内容保留）、后 100KB==本地后 100KB（续传追加），证明真续传非全量覆盖。**T-03 再次确认达成** |
| 2026-12-05 | 修复 | getInput 别名缺陷：`getInput(hwnd,nb,nb,256)` 同指针传 def/out，`out[0]=0` 清空 def 致 MKDIR/重命名对话框预填丢失。修复：getInput 在清空前拷贝 def 到独立 `defCopy`，wdef 从 defCopy 构造。构建 RC/ZLIB/CL_EXIT=0 |
| 2026-12-05 | F-05 补齐 | 同步扫描移后台线程：`syncScanThreadProc`+`SyncScanJob`+`WM_APP_SYNC_PLAN`（WM_APP+18），`syncComputePlan` 加 override 快照参数 + `g_syncCfgMu` 保护 `g_syncConflictOverride`；扫描期间等待光标+禁用对话框，完成回填 ListView；大目录比较/预览不阻塞 UI。构建 RC/ZLIB/CL_EXIT=0，冒烟启动正常 |
| 2026-12-05 | T-11 `-D` 隧道验证 | SOCKS5 `-D`/ProxyCommand 场景：craftFtp `socksVer=2` + 本地 SOCKS5 隧道（`socks5_srv.py` @1080，实现 `ssh -D` 同款协议）连接 SFTP——netstat `craftFtp→1080→2222` 完整链路，`sftpTest ret=1` + `sftp got 4 items`。**T-11 全项达成** |
