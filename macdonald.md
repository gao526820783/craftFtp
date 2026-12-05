# macdonald — Xftp 功能复刻对比清单

> 目标：以 Xftp 8 为基准，逐项对比 craftFtp 的功能覆盖情况。
> 图标不复刻（色系不匹配，主色调相似度仅 74–76%，视觉相似度低）。
> 其余功能逐项对比 → 未覆盖的记入本文件 → 逐个复刻。

craftFtp 顶层菜单（BuildLangMenu, i18n.inc:179）六组已实现：
File(连接/新建会话/退出) Edit(剪切/复制/粘贴/全选) View(刷新/隐藏文件)
Command(上传/下载/新建文件夹/删除/重命名) Tools(选项/首选项/传输设置/SOCKS/SFTP/语言)
Window(会话) Help(关于)

## 未覆盖缺口清单（逐个复刻）

### [macdonald-01] 直接编辑远程文件（Direct Edit）
Xftp：远程文件直接编辑，编辑后自动传回。状态：**未实现**（craftFtp.cpp `IDM_EDIT` 无处理分支）。
复刻方案：Download 到临时文件 → `ShellExecute` 打开系统默认编辑器 → 监听关闭 → 自动回传覆盖。

### [macdonald-02] 缩略图预览（图像缩略图预览）
Xftp：图像文件显示缩略图预览。状态：**未实现**（`THUMB` 关键字 0 命中）。
复刻方案：文件列表列表项增加缩略图模式，用 `SHGetFileInfo`/WIC 取图像缩略图。

### [macdonald-03] 快速连接栏（Quick Connect）
Xftp：不保存会话直接快速连接。状态：**已实现**（工具栏含主机/用户/密码/协议框 + 连接按钮，IDC_QC_CONNECT 处理完整，含密码占位识别、协议默认端口）。
~~复刻方案：工具栏加快速连接输入框，URL 命令解析直连不落会话。~~

### [macdonald-04] 书签/收藏（Bookmark）
Xftp：会话快捷方式和链接栏打开会话。状态：**未实现**（`IDM_BOOKMARK` 仅枚举，无处理分支）。
复刻方案：站点列表加收藏标记 + 链接栏，一键连接常用站点。

### [macdonald-05] 传输队列/调度（Transfer Queue）
Xftp：传输队列、传输调度、传输状态图形显示。状态：**已实现**（传输对话框 + 底部队列面板带文本进度条；新增右键菜单：暂停/恢复队列（事件对象 g_resumeEvent 控制循环）、清除已完成/失败任务）。
~~复刻方案：传输列表加队列管理、暂停/恢复、传输状态图形显示。~~

### [macdonald-06] 文件夹同步（Folder Synchronization）
Xftp：远程与本地文件夹同步。状态：**已实现**（Tools→文件夹同步，114 号对话框）。
实现：本地递归列举（FindFirstFileW）+ 远程 `find`+`stat` 一次批处理扫描目录树 → 按相对路径比对（mtime 较新者为准，容差 1s；时间同而大小不同记冲突）→ 双向/仅上传/仅下载三方向，可选递归、可选删除孤立文件 → 差异预览 ListView（路径/动作）→ 执行时批量入队 WC_MKDIR/WC_UPLOAD/WC_DOWNLOAD/WC_DELETE 走现有传输队列（目录建立顺序保证父先于子，删除动作后置）。本地 mtime 存入 FileInfo.mtime（FILETIME 64 位）。

### [macdonald-07] 文件权限（Change Permissions / CHMOD）
Xftp：改变文件权限。状态：**未实现**（`CHMOD` 0 命中）。
复刻方案：文件列表右键加"改变权限"，SFTP `CHMOD` 命令，递归权限设置。

### [macdonald-08] 执行远程命令 / 终端（Execute Command）
Xftp：执行文件。状态：**未实现**。
复刻方案：远程命令执行（需 SSH exec channel 或 SFTP 扩展）。

### [macdonald-09] 会话级联管理（Session Tabs / Cascade）
Xftp：多个选项卡、选项卡组、会话对话框树视图。状态：**部分实现**（单会话，无选项卡组/树）。
复刻方案：会话列表加树视图 + 选项卡组管理。

### [macdonald-10] 压缩传输（zlib Compression）
Xftp：zlib 压缩。状态：**已实现**（SFTP 设置对话框开关 `g_sftpCompress`，sftp.inc 命令行追加 `-C`；持久化到 settings.ini）。
~~复刻方案：SFTP 启用 zlib 压缩协商。~~

### [macdonald-11] 密钥/公钥管理（Key Management）
Xftp：RSA/DSA/ECDSA/ED25519 密钥向导、导入导出、PKCS#11、CAPI、GSSAPI。状态：**部分实现**（Tools→密钥管理：调系统 ssh-keygen 生成 ed25519/rsa/ecdsa/dsa 密钥对，可选备注，保存到用户指定路径；SFTP 设置已支持私钥路径 `g_keyPath` 用于 -i 认证）。PKCS#11/CAPI/GSSAPI/向导式导入导出仍缺。
复刻方案（剩余）：密钥导入导出向导、PKCS#11/CAPI/GSSAPI。

### [macdonald-12] 文件过滤（File Filter）
Xftp：按扩展名/通配符过滤传输文件。状态：**未实现**（`FILTER` 仅 1 处命中，无功能）。
复刻方案：传输前按扩展名/通配符过滤文件列表。

### [macdonald-13] 主密码（Master Password）
Xftp：附加会话安全性的用户自定义主密码。状态：**已实现**（Tools→主密码，112 号设置对话框 + 113 号启动解锁框）。
实现：CNG PBKDF2-HMAC-SHA256（10 万次迭代）派生 256-bit 密钥 → AES-256-CBC 加密；`sessions.ini` 各会话 `pass` 字段以 `enc:<base64(salt|iv|ct)>` 密文存储，每次加密随机盐/IV；主密码本身不落盘，仅在 `[master]` 段存校验盐+校验哈希用于验证；启用后保存会话自动加密、启动时弹框解锁（错误主密码→会话密码留空）。加密内核独立在 `mastercrypto.inc`，链接 bcrypt.lib。

### [macdonald-14] Windows 上下文菜单 / 资源管理器互操作
Xftp：Windows 上下文菜单支持、与资源管理器互操作。状态：**未实现**。
复刻方案：注册 shell 扩展，资源管理器右键"用 craftFtp 打开"。

### [macdonald-15] 跳转主机代理 / 代理链
Xftp：跳转主机代理、OpenSSH CA 认证、PKCS#11、CAPI、GSSAPI MIT Kerberos / MSPI。状态：**未实现**。
复刻方案：SSH 代理跳转、CA 认证、Kerberos 支持。

## 已覆盖（无需复刻）
- 基础文件操作：上传/下载/删除/重命名/新建文件夹/刷新（右键菜单 + 顶部菜单）
- 站点管理器：新建/编辑/删除/连接站点（IDM_SITE_*）
- 隐藏文件显示切换（SHOWHIDDEN）
- 覆盖策略（OVERWRITE）、字符集（CHARSET）、压缩开关（COMPRESS）
- 传输对话框（TRANSFER）、SFTP/SOCKS 设置对话框
- 中英双语运行时切换（LANG_ZH/EN）
- Visual Styles 扁平化、owner-draw 文件列表、Xftp 风格底部标签
- 快捷方式真彩色图标解析、拖放上传

## 复刻进度
- [x] macdonald-01 直接编辑远程文件：Command 菜单 + 远程右键"直接编辑"，下载到 %TEMP% 临时文件 → ShellExecuteEx 打开默认编辑器 → 后台线程监听编辑器进程退出 → 比对 mtime，有改动自动回传覆盖（WM_APP_QSTATE 拦截下载完成，WM_APP_EDIT_UPLOAD/WM_APP_EDIT_DONE 处理）
- [ ] macdonald-02 缩略图预览
- [x] macdonald-03 快速连接栏：工具栏含主机/用户/密码/协议框 + 连接按钮（IDC_QC_CONNECT 处理完整，含密码占位识别、协议默认端口）
- [x] macdonald-04 书签/收藏：Session 加 fav 字段（sessions.ini 持久化），站点右键"收藏/取消收藏"，File→收藏夹子菜单（动态列出收藏站点，IDM_BOOKMARK_CONN+i 一键连接，g_favLabels 缓存驱动）
- [x] macdonald-05 传输队列/调度：底部队列面板 + 文本进度条；新增队列右键菜单：暂停/恢复队列（事件对象 g_resumeEvent 控制 worker 循环）、清除已完成/失败任务
- [x] macdonald-06 文件夹同步：Tools→文件夹同步（114 号对话框），本地 FindFirstFileW 递归 + 远程 find/stat 批处理扫描目录树，按相对路径比对（mtime 容差 1s，同时不同大小记冲突），双向/仅上传/仅下载 + 可选递归/删除孤立，差异预览 ListView，执行走现有传输队列（父目录先建、删除后置）
- [x] macdonald-07 文件权限 CHMOD：远程右键"改变权限"，108 号对话框（八进制输入 + 递归复选框），sftpChmod 走 `chmod [mode] "path"`，新增 WC_CHMOD 队列命令；仅远程面板可用
- [x] macdonald-08 执行远程命令：Tools→执行命令（109 号对话框），ssh.exe 同步执行命令并把 stdout/stderr 回填到输出框
- [x] macdonald-09 会话级联管理：站点右键"在新建窗口打开"（IDM_SITE_OPENWIN），启动独立进程实例并经 `-connect:host|user|pass|port|proto` 命令行自动连接（WinMain 解析 → WM_CREATE 触发 WC_CONNECT），实现多窗口级联；收藏夹区间加了索引护栏防溢出。（会话选项卡组/树视图仍缺）
- [x] macdonald-10 压缩传输：SFTP 设置开关 g_sftpCompress → sftp 命令行追加 -C，持久化到 settings.ini
- [~] macdonald-11 密钥管理：Tools→密钥管理（110 号对话框）调系统 ssh-keygen 生成 ed25519/rsa/ecdsa/dsa 密钥对，可选备注，SFTP 设置已支持私钥路径 -i 认证；PKCS#11/CAPI/GSSAPI/导入导出向导仍缺
- [x] macdonald-12 文件过滤：Tools→文件过滤（111 号对话框），分号分隔的通配模式（* ?），匹配时文件夹始终显示、文件按模式过滤，实时重渲染双列表
- [x] macdonald-13 主密码：Tools→主密码（112 号设置 + 113 号启动解锁），CNG PBKDF2(10万次)+AES-256-CBC 加密，sessions.ini 存 `enc:` 密文（随机盐/IV），主密码不落盘仅存校验盐+哈希；启动解锁失败会话密码留空。内核在 mastercrypto.inc，链接 bcrypt.lib
- [ ] macdonald-14 Windows 上下文菜单互操作
- [x] macdonald-15 跳转主机代理：SFTP 设置加跳板机用户/主机/端口（控件 3305-3307，106 号对话框增高），持久化到 settings.ini 的 sftp 段；sftpRun 与 ssh 命令行追加 `-J user@jumphost:port`（OpenSSH 原生 ProxyJump）。（CA 认证/Kerberos 仍缺）
