// ---- Multilingual UI strings (Chinese default, follows system language) ----
// All visible UI text is looked up by key via L() so the whole app can switch
// language at runtime. Menu is built dynamically (not from .rc) to allow this.
#pragma once
enum Lang { LANG_ZH=0, LANG_EN=1 };
static Lang g_lang=LANG_ZH;

// String keys. Keep this order in sync with both tables below.
enum {
  // menu bar
  S_FILE=0, S_EDIT, S_VIEW, S_COMMAND, S_TOOLS, S_WINDOW, S_HELP,
  // File menu
  S_CONNECT, S_DISCONNECT, S_NEWSESSION, S_SAVESESSION, S_EXIT,
  // Edit menu
  S_CUT, S_COPY, S_PASTE, S_SELECTALL,
  // View menu
  S_REFRESH, S_SORTNAME, S_SORTSIZE, S_SORTDATE, S_SHOWHIDDEN,
  // Command menu
  S_UPLOADM, S_DOWNLOADM, S_NEWFOLDER, S_DELETEM, S_RENAMEM, S_PROPERTIES,
  S_DIRECTEDIT,
  S_CHMOD, S_CHMOD_TITLE, S_CHMOD_MODE, S_CHMOD_OCTAL, S_CHMOD_RECURSE,
  S_EXEC, S_EXEC_TITLE, S_EXEC_CMD, S_EXEC_RUN, S_EXEC_OUTPUT,
  S_KEYWIZ, S_KEYWIZ_TITLE, S_KEYWIZ_TYPE, S_KEYWIZ_PATH, S_KEYWIZ_GEN, S_KEYWIZ_COMMENT,
  S_FILTER, S_FILTER_TITLE, S_FILTER_PATTERN, S_FILTER_HINT, S_FILTER_CLEAR,
  S_MASTER, S_MASTER_TITLE, S_MASTER_NEW, S_MASTER_CUR, S_MASTER_HINT,
  S_MASTER_SET, S_MASTER_CHANGE, S_MASTER_DISABLE, S_MASTER_ENABLED_LBL,
  S_MASTER_UNLOCK, S_MASTER_UNLOCK_TITLE, S_MASTER_WRONG, S_MASTER_SET_OK,
  S_MASTER_CLEARED, S_MASTER_MISMATCH, S_MASTER_ENTER_NEW2,
  S_SYNC, S_SYNC_TITLE, S_SYNC_DIRECTION, S_SYNC_BOTH, S_SYNC_UPLOAD, S_SYNC_DOWNLOAD,
  S_SYNC_RECURSE, S_SYNC_DELETE, S_SYNC_DELETE_LBL, S_SYNC_RUN, S_SYNC_PREVIEW,
  S_SYNC_TITLE_LBL, S_SYNC_SCAN, S_SYNC_NOTCONN, S_SYNC_LOCALDIR, S_SYNC_REMOTEDIR,
  S_SYNC_NO_DIFF, S_SYNC_DIFF_COL, S_SYNC_ADDUP, S_SYNC_ADDDOWN, S_SYNC_CONFLICT,
  S_SYNC_DELLOCAL, S_SYNC_DELREMOTE, S_SYNC_START, S_SYNC_DONE, S_SYNC_BUSY,
  S_SYNC_COLPATH, S_SYNC_COLACTION,
  S_SYNC_CMPONLY_MSG, S_SYNC_NOTCONFLICT,
  S_BOOKMARK, S_BOOKMARK_NONE,
  // Tools menu
  S_OPTIONS, S_PREFERENCES, S_TRANSFERSET, S_SOCKS, S_SFTPSET, S_LANGUAGE,
  // Help menu
  S_ABOUT,
  // toolbar
  S_TB_NEW, S_TB_CONNECT, S_TB_DISCONNECT, S_TB_UPLOAD, S_TB_DOWNLOAD,
  // quick connect
  S_HOSTPH, S_USERPH, S_PASSPH, S_QUICKCONNECT,
  // columns
  S_COL_NAME, S_COL_SIZE, S_COL_TYPE, S_COL_MODIFIED,
  S_COL_ATTRS, S_COL_OWNER,   // Xftp 对齐：远程面板新增「属性」「所有者/权限」列
  S_COL_DIR, S_COL_FILE, S_COL_SHORTCUT, S_COL_SYSFOLDER, S_COL_LOCALDISK,
  // session panel
  S_SESSIONS, S_ALLSESSIONS, S_LOCALPANE, S_REMOTEPANE,
  // bottom tabs / queue columns
  S_TAB_TRANSFER, S_TAB_LOG,
  S_Q_FILE, S_Q_STATUS, S_Q_PROGRESS, S_Q_SIZE, S_Q_LOCALPATH, S_Q_REMOTEPATH,
  S_Q_SPEED, S_Q_ETAREMAIN, S_Q_ELAPSED,
  S_QSTATE_QUEUED, S_QSTATE_ACTIVE, S_QSTATE_DONE, S_QSTATE_ERROR,
  S_QDIR_UP, S_QDIR_DOWN,
  // status bar
  S_READY, S_ITEMS, S_FILES, S_FOLDERS, S_STATUS_LOCAL, S_STATUS_REMOTE,
  S_ST_HOST, S_ST_USER, S_ST_PROTOCOL, S_ST_PORT, S_ST_DESC, S_ST_IDLE,
  S_ST_TYPE_ITEM, S_ST_CONNECTED, S_ST_NOTCONNECTED,
  // dialogs
  S_CONNECT_TITLE, S_HOSTLABEL, S_PORTLABEL, S_PROTOLABEL, S_USERLABEL,
  S_PASSLABEL, S_BTN_OK, S_BTN_CANCEL,
  S_OPTIONS_TITLE, S_CHARSET, S_TRANSFERMODE, S_OVERWRITE, S_CONCURRENT, S_PASV,
  S_PREFS_TITLE, S_SHOWHIDDENF, S_PRESERVETS, S_CONFIRMDEL, S_RESTORESESS,
  S_LOGTOFILE, S_LOGLEVEL,
  S_XFER_TITLE, S_XFERMODE, S_CONCURRENTX, S_RESUME, S_KEEPALIVE, S_KEEPALIVESEC,
  S_SOCKS_TITLE, S_SOCKSVER, S_SERVERADDR, S_USERNAME, S_PASSWORD,
  S_SFTP_TITLE, S_CIPHER, S_COMPRESS, S_USEKEY, S_KEYPATH,
  S_MB_YES, S_MB_NO, S_CONFIRM_DELETE, S_DELETE_CONFIRM, S_RENAME_TITLE,
  S_NEWNAME, S_MKDIR_TITLE, S_FOLDERNAME,
  S_TITLE, S_LANG_ZH_NAME, S_LANG_EN_NAME,
  S_STATUS_TRANS, S_LOG_LOCALSWITCH,
  S_TB_SETTINGS,
  S_QC_HOST, S_QC_USER, S_QC_PASS, S_QC_CONNECT,
  // Xftp 1:1 additions (layout/interaction): parent nav, panel toggles, sync nav,
  // quick search, session search/properties, address bar history
  S_PARENTUPDIR, S_HISTORY, S_BROWSE, S_SESS_SEARCH, S_NAVSYNC, S_PANEL_SESS, S_PANEL_XFER,
  S_PROP_TITLE, S_QUICKSEARCH, S_QUICKSEARCH_TITLE, S_SHOWHIDDEN_ON, S_DISCONNECTM,
  S_OPEN, S_OPENLOCAL, S_COL_ATTR, S_SORT_ASC, S_SORT_DESC, S_CONNECTMENU,
  // I-09 context-menu strings (site / file / queue popups)
  S_SITE_CONNECT, S_SITE_NEW, S_SITE_EDIT, S_SITE_DEL,
  S_SITE_FAV_ADD, S_SITE_FAV_REMOVE, S_SITE_OPENWIN,
  S_SITE_SHORTCUT,   // S-07 创建桌面快捷方式
  S_SITE_FOLDERPROPS, // S-02 文件夹属性（可继承的会话属性）
  S_SITE_COPY,       // G-09 复制会话
  S_FOLDER_RENAME,   // G-09 重命名文件夹
  S_Q_PAUSE, S_Q_PAUSED, S_Q_RESUME, S_Q_CLEAR, S_Q_RETRY,
  // I-14 transfer scheduling: reorder, rate limit, scheduled start
  S_Q_MOVEUP, S_Q_MOVEDOWN, S_Q_RATE, S_Q_SCHEDULE, S_Q_SCHEDSET, S_Q_SCHEDCANCEL,
  // G-07 per-task queue properties
  S_Q_DLDIR, S_Q_TASKSCHED,
  // F-03 thumbnail preview size
  S_THUMB, S_THUMB_OFF, S_THUMB_32, S_THUMB_48,
  // S-03 authentication profiles manager (Tools menu)
  S_AUTHMGR,
  // S-06 known host keys manager (Tools menu)
  S_HOSTKEY,
  // S-09 tab bar context menu
  S_TAB_NEW, S_TAB_CLOSE,
  // F-08 Windows Explorer interoperability
  S_XSHELL_IMPORT, S_SHELL_INSTALL, S_SHELL_UNINSTALL,
  // G-14 remote directory size calculation
  S_DIRSIZE,
  S_COUNT // sentinel
};
// UTF-8 string tables. L(k) returns the active-language UTF-8 string.
static const char* S_ZH[S_COUNT]={
  /*S_FILE*/"文件(&F)",
  /*S_EDIT*/"编辑(&E)",
  /*S_VIEW*/"查看(&V)",
  /*S_COMMAND*/"命令(&C)",
  /*S_TOOLS*/"工具(&T)",
  /*S_WINDOW*/"窗口(&W)",
  /*S_HELP*/"帮助(&H)",
  /*S_CONNECT*/"连接(&C)...",
  /*S_DISCONNECT*/"断开连接(&D)",
  /*S_NEWSESSION*/"新建会话(&N)...",
  /*S_SAVESESSION*/"保存会话(&S)",
  /*S_EXIT*/"退出(&X)",
  /*S_CUT*/"剪切(&T)",
  /*S_COPY*/"复制(&C)",
  /*S_PASTE*/"粘贴(&P)",
  /*S_SELECTALL*/"全选(&A)",
  /*S_REFRESH*/"刷新(&R)",
  /*S_SORTNAME*/"按名称排序",
  /*S_SORTSIZE*/"按大小排序",
  /*S_SORTDATE*/"按修改时间排序",
  /*S_SHOWHIDDEN*/"显示隐藏文件(&H)",
  /*S_UPLOADM*/"上传(&U)",
  /*S_DOWNLOADM*/"下载(&D)",
  /*S_NEWFOLDER*/"新建文件夹(&F)",
  /*S_DELETEM*/"删除(&L)",
  /*S_RENAMEM*/"重命名(&M)",
  /*S_PROPERTIES*/"属性(&P)",
  /*S_DIRECTEDIT*/"直接编辑(&I)",
  /*S_CHMOD*/"改变权限(&H)...",
  /*S_CHMOD_TITLE*/"改变权限 - craftFtp",
  /*S_CHMOD_MODE*/"权限 (八进制):",
  /*S_CHMOD_OCTAL*/"如 644 / 755",
  /*S_CHMOD_RECURSE*/"递归应用到文件夹内所有文件",
  /*S_EXEC*/"执行远程命令(&X)...",
  /*S_EXEC_TITLE*/"执行远程命令 - craftFtp",
  /*S_EXEC_CMD*/"命令:",
  /*S_EXEC_RUN*/"执行(&R)",
  /*S_EXEC_OUTPUT*/"输出:",
  /*S_KEYWIZ*/"密钥管理(&M)...",
  /*S_KEYWIZ_TITLE*/"密钥管理 - craftFtp",
  /*S_KEYWIZ_TYPE*/"密钥类型:",
  /*S_KEYWIZ_PATH*/"保存路径:",
  /*S_KEYWIZ_GEN*/"生成(&G)",
  /*S_KEYWIZ_COMMENT*/"备注 (可选):",
  /*S_FILTER*/"文件过滤(&F)...",
  /*S_FILTER_TITLE*/"文件过滤 - craftFtp",
  /*S_FILTER_PATTERN*/"过滤模式 (如 *.txt;*.zip):",
  /*S_FILTER_HINT*/"留空显示全部文件",
  /*S_FILTER_CLEAR*/"清除(&C)",
  /*S_MASTER*/"主密码(&M)...",
  /*S_MASTER_TITLE*/"主密码 - craftFtp",
  /*S_MASTER_NEW*/"新主密码:",
  /*S_MASTER_CUR*/"当前主密码:",
  /*S_MASTER_HINT*/"启用后，会话密码将以主密码加密存储 (AES-256)。主密码不落盘，请牢记。",
  /*S_MASTER_SET*/"设置(&S)",
  /*S_MASTER_CHANGE*/"更改(&C)",
  /*S_MASTER_DISABLE*/"关闭主密码(&D)",
  /*S_MASTER_ENABLED_LBL*/"状态: 已启用",
  /*S_MASTER_UNLOCK*/"解锁(&U)",
  /*S_MASTER_UNLOCK_TITLE*/"输入主密码 - craftFtp",
  /*S_MASTER_WRONG*/"主密码错误，无法解锁会话密码。",
  /*S_MASTER_SET_OK*/"主密码已设置，会话密码已加密存储。",
  /*S_MASTER_CLEARED*/"主密码已关闭，会话密码已恢复明文存储。",
  /*S_MASTER_MISMATCH*/"当前主密码不正确。",
  /*S_MASTER_ENTER_NEW2*/"确认新主密码:",
  /*S_SYNC*/"文件夹同步(&Y)...",
  /*S_SYNC_TITLE*/"文件夹同步 - craftFtp",
  /*S_SYNC_DIRECTION*/"同步方向:",
  /*S_SYNC_BOTH*/"双向",
  /*S_SYNC_UPLOAD*/"仅上传 (本地→远程)",
  /*S_SYNC_DOWNLOAD*/"仅下载 (远程→本地)",
  /*S_SYNC_RECURSE*/"递归子目录",
  /*S_SYNC_DELETE*/"删除孤立文件",
  /*S_SYNC_DELETE_LBL*/"(较新的一方存在的文件被复制；若勾选，另一侧多出的文件被删除)",
  /*S_SYNC_RUN*/"开始同步(&S)",
  /*S_SYNC_PREVIEW*/"预览差异(&P)",
  /*S_SYNC_TITLE_LBL*/"文件夹同步",
  /*S_SYNC_SCAN*/"正在扫描差异...",
  /*S_SYNC_NOTCONN*/"未连接，请先连接到服务器。",
  /*S_SYNC_LOCALDIR*/"本地目录:",
  /*S_SYNC_REMOTEDIR*/"远程目录:",
  /*S_SYNC_NO_DIFF*/"已同步，无差异。",
  /*S_SYNC_DIFF_COL*/"差异预览",
  /*S_SYNC_ADDUP*/"上传",
  /*S_SYNC_ADDDOWN*/"下载",
  /*S_SYNC_CONFLICT*/"冲突(跳过)",
  /*S_SYNC_DELLOCAL*/"删除本地",
  /*S_SYNC_DELREMOTE*/"删除远程",
  /*S_SYNC_START*/"开始同步",
  /*S_SYNC_DONE*/"同步完成",
  /*S_SYNC_BUSY*/"同步进行中，请稍候...",
  /*S_SYNC_COLPATH*/"文件/目录",
  /*S_SYNC_COLACTION*/"操作",
  /*S_SYNC_CMPONLY_MSG*/"比较完成（仅显示，未执行同步）。可点击「导出报告」保存差异清单。",
  /*S_SYNC_NOTCONFLICT*/"仅冲突项可逐项调整。",
  /*S_BOOKMARK*/"收藏夹(&B)",
  /*S_BOOKMARK_NONE*/"(无收藏站点)",
  /*S_OPTIONS*/"选项(&O)...",
  /*S_PREFERENCES*/"首选项(&P)...",
  /*S_TRANSFERSET*/"传输设置(&A)...",
  /*S_SOCKS*/"SOCKS 服务器(&K)...",
  /*S_SFTPSET*/"SFTP 设置(&S)...",
  /*S_LANGUAGE*/"语言(&L)",
  /*S_ABOUT*/"关于 craftFtp(&A)",
  /*S_TB_NEW*/"新建",
  /*S_TB_CONNECT*/"连接",
  /*S_TB_DISCONNECT*/"断开",
  /*S_TB_UPLOAD*/"上传",
  /*S_TB_DOWNLOAD*/"下载",
  /*S_HOSTPH*/"主机名或 IP 地址",
  /*S_USERPH*/"用户名",
  /*S_PASSPH*/"密码",
  /*S_QUICKCONNECT*/"快速连接",
  /*S_COL_NAME*/"名称",
  /*S_COL_SIZE*/"大小",
  /*S_COL_TYPE*/"类型",
  /*S_COL_MODIFIED*/"修改时间",
  /*S_COL_ATTRS*/"属性",
  /*S_COL_OWNER*/"所有者/权限",
  /*S_COL_DIR*/"文件夹",
  /*S_COL_FILE*/"文件",
  /*S_COL_SHORTCUT*/"快捷方式",
  /*S_COL_SYSFOLDER*/"系统文件夹",
  /*S_COL_LOCALDISK*/"本地磁盘",
  /*S_SESSIONS*/"会话",
  /*S_ALLSESSIONS*/"所有会话",
  /*S_LOCALPANE*/"本地",
  /*S_REMOTEPANE*/"远程",
  /*S_TAB_TRANSFER*/"传输",
  /*S_TAB_LOG*/"日志",
  /*S_Q_FILE*/"名称",
  /*S_Q_STATUS*/"状态",
  /*S_Q_PROGRESS*/"进度",
  /*S_Q_SIZE*/"大小",
  /*S_Q_LOCALPATH*/"本地路径",
  /*S_Q_REMOTEPATH*/"<-> 远程路径",
  /*S_Q_SPEED*/"速度",
  /*S_Q_ETAREMAIN*/"估计剩余...",
  /*S_Q_ELAPSED*/"经过时间",
  /*S_QSTATE_QUEUED*/"已排队",
  /*S_QSTATE_ACTIVE*/"正在传输",
  /*S_QSTATE_DONE*/"已完成",
  /*S_QSTATE_ERROR*/"出错",
  /*S_QDIR_UP*/"上传",
  /*S_QDIR_DOWN*/"下载",
  /*S_READY*/"就绪",
  /*S_ITEMS*/"项",
  /*S_FILES*/"文件",
  /*S_FOLDERS*/"文件夹",
  /*S_STATUS_LOCAL*/"本地",
  /*S_STATUS_REMOTE*/"远程",
  /*S_ST_HOST*/"主机",
  /*S_ST_USER*/"用户名",
  /*S_ST_PROTOCOL*/"协议",
  /*S_ST_PORT*/"端口",
  /*S_ST_DESC*/"说明",
  /*S_ST_IDLE*/"空闲",
  /*S_ST_TYPE_ITEM*/"项",
  /*S_ST_CONNECTED*/"已连接",
  /*S_ST_NOTCONNECTED*/"未连接",
  /*S_CONNECT_TITLE*/"连接 - craftFtp",
  /*S_HOSTLABEL*/"主机名或 IP 地址:",
  /*S_PORTLABEL*/"端口:",
  /*S_PROTOLABEL*/"协议:",
  /*S_USERLABEL*/"用户名:",
  /*S_PASSLABEL*/"密码:",
  /*S_BTN_OK*/"确定",
  /*S_BTN_CANCEL*/"取消",
  /*S_OPTIONS_TITLE*/"选项 - craftFtp",
  /*S_CHARSET*/"远程字符集:",
  /*S_TRANSFERMODE*/"传输模式:",
  /*S_OVERWRITE*/"覆盖:",
  /*S_CONCURRENT*/"并发数:",
  /*S_PASV*/"被动模式 (PASV)",
  /*S_PREFS_TITLE*/"首选项 - craftFtp",
  /*S_SHOWHIDDENF*/"显示隐藏文件",
  /*S_PRESERVETS*/"保留源文件时间戳",
  /*S_CONFIRMDEL*/"删除前确认",
  /*S_RESTORESESS*/"启动时恢复上次会话",
  /*S_LOGTOFILE*/"将传输记录到文件",
  /*S_LOGLEVEL*/"日志级别:",
  /*S_XFER_TITLE*/"传输设置 - craftFtp",
  /*S_XFERMODE*/"传输模式:",
  /*S_CONCURRENTX*/"并发传输数:",
  /*S_RESUME*/"断点续传",
  /*S_KEEPALIVE*/"发送保活包 (NOOP)",
  /*S_KEEPALIVESEC*/"保活间隔 (秒):",
  /*S_SOCKS_TITLE*/"SOCKS 服务器 - craftFtp",
  /*S_SOCKSVER*/"SOCKS 版本:",
  /*S_SERVERADDR*/"服务器地址:",
  /*S_USERNAME*/"用户名:",
  /*S_PASSWORD*/"密码:",
  /*S_SFTP_TITLE*/"SFTP 设置 - craftFtp",
  /*S_CIPHER*/"加密算法:",
  /*S_COMPRESS*/"压缩 (zlib)",
  /*S_USEKEY*/"使用私钥文件",
  /*S_KEYPATH*/"私钥路径:",
  /*S_MB_YES*/"是",
  /*S_MB_NO*/"否",
  /*S_CONFIRM_DELETE*/"确认删除",
  /*S_DELETE_CONFIRM*/"确定删除",
  /*S_RENAME_TITLE*/"重命名",
  /*S_NEWNAME*/"新名称:",
  /*S_MKDIR_TITLE*/"新建文件夹",
  /*S_FOLDERNAME*/"文件夹名称:",
  /*S_TITLE*/"craftFtp - FTP/SFTP 客户端",
  /*S_LANG_ZH_NAME*/"简体中文",
  /*S_LANG_EN_NAME*/"English",
  /*S_STATUS_TRANS*/"已传输",
  /*S_LOG_LOCALSWITCH*/"本地目录切换到: ",
  /*S_TB_SETTINGS*/"设置",
  /*S_QC_HOST*/"主机名或IP地址",
  /*S_QC_USER*/"用户名",
  /*S_QC_PASS*/"密码",
  /*S_QC_CONNECT*/"连接",
  /*S_PARENTUPDIR*/"上级目录",
  /*S_HISTORY*/"历史记录",
  /*S_BROWSE*/"浏览",
  /*S_SESS_SEARCH*/"搜索会话...",
  /*S_NAVSYNC*/"同步浏览",
  /*S_PANEL_SESS*/"显示会话管理器",
  /*S_PANEL_XFER*/"显示传输面板",
  /*S_PROP_TITLE*/"会话属性",
  /*S_QUICKSEARCH*/"快速搜索当前文件夹",
  /*S_QUICKSEARCH_TITLE*/"快速搜索",
  /*S_SHOWHIDDEN_ON*/"已显示隐藏文件",
  /*S_DISCONNECTM*/"断开连接(&D)",
  /*S_OPEN*/"打开(&O)",
  /*S_OPENLOCAL*/"在资源管理器中打开",
  /*S_COL_ATTR*/"属性",
  /*S_SORT_ASC*/"升序",
  /*S_SORT_DESC*/"降序",
  /*S_CONNECTMENU*/"连接(&C)...",
  /*S_SITE_CONNECT*/"连接",
  /*S_SITE_NEW*/"新建站点",
  /*S_SITE_EDIT*/"编辑站点",
  /*S_SITE_DEL*/"删除站点",
  /*S_SITE_FAV_ADD*/"收藏",
  /*S_SITE_FAV_REMOVE*/"取消收藏",
  /*S_SITE_OPENWIN*/"在新建窗口打开",
  /*S_SITE_SHORTCUT*/"创建桌面快捷方式",
  /*S_SITE_FOLDERPROPS*/"文件夹属性",
  /*S_SITE_COPY*/"复制",
  /*S_FOLDER_RENAME*/"重命名",
  /*S_Q_PAUSE*/"暂停",
  /*S_Q_PAUSED*/"暂停 (已暂停)",
  /*S_Q_RESUME*/"恢复",
  /*S_Q_CLEAR*/"清除已完成/失败",
  /*S_Q_RETRY*/"重试",
  /*S_Q_MOVEUP*/"上移",
  /*S_Q_MOVEDOWN*/"下移",
  /*S_Q_RATE*/"限速...",
  /*S_Q_SCHEDULE*/"定时开始...",
  /*S_Q_SCHEDSET*/"已设定 (取消)",
  /*S_Q_SCHEDCANCEL*/"取消定时",
  /*S_Q_DLDIR*/"下载到...",
  /*S_Q_TASKSCHED*/"计划开始时间...",
  /*S_THUMB*/"缩略图",
  /*S_THUMB_OFF*/"关闭",
  /*S_THUMB_32*/"32 像素",
  /*S_THUMB_48*/"48 像素",
  /*S_AUTHMGR*/"认证配置(&A)...",
  /*S_HOSTKEY*/"主机密钥(&H)...",
  /*S_TAB_NEW*/"新建标签",
  /*S_TAB_CLOSE*/"关闭标签",
  /*S_XSHELL_IMPORT*/"导入 Xshell 会话(&I)...",
  /*S_SHELL_INSTALL*/"启用资源管理器「用 craftFtp 上传」",
  /*S_SHELL_UNINSTALL*/"禁用资源管理器「用 craftFtp 上传」",
  /*S_DIRSIZE*/"计算目录大小",
};
static const char* S_EN[S_COUNT]={
  /*S_FILE*/"&File",
  /*S_EDIT*/"&Edit",
  /*S_VIEW*/"&View",
  /*S_COMMAND*/"&Command",
  /*S_TOOLS*/"&Tools",
  /*S_WINDOW*/"&Window",
  /*S_HELP*/"&Help",
  /*S_CONNECT*/"&Connect...",
  /*S_DISCONNECT*/"&Disconnect",
  /*S_NEWSESSION*/"&New Session...",
  /*S_SAVESESSION*/"&Save Session",
  /*S_EXIT*/"E&xit",
  /*S_CUT*/"Cu&t",
  /*S_COPY*/"&Copy",
  /*S_PASTE*/"&Paste",
  /*S_SELECTALL*/"Select &All",
  /*S_REFRESH*/"&Refresh",
  /*S_SORTNAME*/"Sort by Name",
  /*S_SORTSIZE*/"Sort by Size",
  /*S_SORTDATE*/"Sort by Modified",
  /*S_SHOWHIDDEN*/"Show &Hidden Files",
  /*S_UPLOADM*/"&Upload",
  /*S_DOWNLOADM*/"&Download",
  /*S_NEWFOLDER*/"New &Folder",
  /*S_DELETEM*/"De&lete",
  /*S_RENAMEM*/"Re&name",
  /*S_PROPERTIES*/"&Properties",
  /*S_DIRECTEDIT*/"Direct E&dit",
  /*S_CHMOD*/"Change &Permissions...",
  /*S_CHMOD_TITLE*/"Change Permissions - craftFtp",
  /*S_CHMOD_MODE*/"Permissions (octal):",
  /*S_CHMOD_OCTAL*/"e.g. 644 / 755",
  /*S_CHMOD_RECURSE*/"Apply recursively to folder contents",
  /*S_EXEC*/"E&xecute Command...",
  /*S_EXEC_TITLE*/"Execute Command - craftFtp",
  /*S_EXEC_CMD*/"Command:",
  /*S_EXEC_RUN*/"&Run",
  /*S_EXEC_OUTPUT*/"Output:",
  /*S_KEYWIZ*/"Key &Management...",
  /*S_KEYWIZ_TITLE*/"Key Management - craftFtp",
  /*S_KEYWIZ_TYPE*/"Key type:",
  /*S_KEYWIZ_PATH*/"Save path:",
  /*S_KEYWIZ_GEN*/"&Generate",
  /*S_KEYWIZ_COMMENT*/"Comment (optional):",
  /*S_FILTER*/"&File Filter...",
  /*S_FILTER_TITLE*/"File Filter - craftFtp",
  /*S_FILTER_PATTERN*/"Filter pattern (e.g. *.txt;*.zip):",
  /*S_FILTER_HINT*/"Leave empty to show all files",
  /*S_FILTER_CLEAR*/"&Clear",
  /*S_MASTER*/"&Master Password...",
  /*S_MASTER_TITLE*/"Master Password - craftFtp",
  /*S_MASTER_NEW*/"New master password:",
  /*S_MASTER_CUR*/"Current master password:",
  /*S_MASTER_HINT*/"When enabled, session passwords are encrypted with the master password (AES-256). It is never stored; remember it.",
  /*S_MASTER_SET*/"&Set",
  /*S_MASTER_CHANGE*/"&Change",
  /*S_MASTER_DISABLE*/"&Disable",
  /*S_MASTER_ENABLED_LBL*/"Status: Enabled",
  /*S_MASTER_UNLOCK*/"&Unlock",
  /*S_MASTER_UNLOCK_TITLE*/"Enter Master Password - craftFtp",
  /*S_MASTER_WRONG*/"Wrong master password; session passwords cannot be decrypted.",
  /*S_MASTER_SET_OK*/"Master password set; session passwords are now encrypted.",
  /*S_MASTER_CLEARED*/"Master password disabled; session passwords are stored in plain text again.",
  /*S_MASTER_MISMATCH*/"Current master password is incorrect.",
  /*S_MASTER_ENTER_NEW2*/"Confirm new master password:",
  /*S_SYNC*/"&Folder Synchronize...",
  /*S_SYNC_TITLE*/"Folder Synchronize - craftFtp",
  /*S_SYNC_DIRECTION*/"Direction:",
  /*S_SYNC_BOTH*/"Bidirectional",
  /*S_SYNC_UPLOAD*/"Upload only (local to remote)",
  /*S_SYNC_DOWNLOAD*/"Download only (remote to local)",
  /*S_SYNC_RECURSE*/"Recurse subdirectories",
  /*S_SYNC_DELETE*/"Delete orphaned files",
  /*S_SYNC_DELETE_LBL*/"(Newer files are copied; if checked, files only on the other side are deleted)",
  /*S_SYNC_RUN*/"&Synchronize",
  /*S_SYNC_PREVIEW*/"&Preview differences",
  /*S_SYNC_TITLE_LBL*/"Folder Synchronize",
  /*S_SYNC_SCAN*/"Scanning differences...",
  /*S_SYNC_NOTCONN*/"Not connected. Connect to a server first.",
  /*S_SYNC_LOCALDIR*/"Local directory:",
  /*S_SYNC_REMOTEDIR*/"Remote directory:",
  /*S_SYNC_NO_DIFF*/"Already synchronized; no differences.",
  /*S_SYNC_DIFF_COL*/"Difference Preview",
  /*S_SYNC_ADDUP*/"Upload",
  /*S_SYNC_ADDDOWN*/"Download",
  /*S_SYNC_CONFLICT*/"Conflict (skip)",
  /*S_SYNC_DELLOCAL*/"Delete local",
  /*S_SYNC_DELREMOTE*/"Delete remote",
  /*S_SYNC_START*/"Synchronize",
  /*S_SYNC_DONE*/"Synchronization complete",
  /*S_SYNC_BUSY*/"Synchronization in progress, please wait...",
  /*S_SYNC_COLPATH*/"File/Directory",
  /*S_SYNC_COLACTION*/"Action",
  /*S_SYNC_CMPONLY_MSG*/"Comparison complete (display only; sync not executed). Click 'Export report' to save the diff list.",
  /*S_SYNC_NOTCONFLICT*/"Only conflict items can be adjusted per-item.",
  /*S_BOOKMARK*/"&Bookmarks",
  /*S_BOOKMARK_NONE*/"(no favorite sites)",
  /*S_OPTIONS*/"&Options...",
  /*S_PREFERENCES*/"&Preferences...",
  /*S_TRANSFERSET*/"Tr&ansfer Settings...",
  /*S_SOCKS*/"SOC&KS Server...",
  /*S_SFTPSET*/"&SFTP Settings...",
  /*S_LANGUAGE*/"&Language",
  /*S_ABOUT*/"&About craftFtp",
  /*S_TB_NEW*/"New",
  /*S_TB_CONNECT*/"Connect",
  /*S_TB_DISCONNECT*/"Disconnect",
  /*S_TB_UPLOAD*/"Upload",
  /*S_TB_DOWNLOAD*/"Download",
  /*S_HOSTPH*/"Host name or IP",
  /*S_USERPH*/"Username",
  /*S_PASSPH*/"Password",
  /*S_QUICKCONNECT*/"Quick Connect",
  /*S_COL_NAME*/"Name",
  /*S_COL_SIZE*/"Size",
  /*S_COL_TYPE*/"Type",
  /*S_COL_MODIFIED*/"Modified",
  /*S_COL_ATTRS*/"Attributes",
  /*S_COL_OWNER*/"Owner/Permissions",
  /*S_COL_DIR*/"Folder",
  /*S_COL_FILE*/"File",
  /*S_COL_SHORTCUT*/"Shortcut",
  /*S_COL_SYSFOLDER*/"System Folder",
  /*S_COL_LOCALDISK*/"Local Disk",
  /*S_SESSIONS*/"Sessions",
  /*S_ALLSESSIONS*/"All Sessions",
  /*S_LOCALPANE*/"Local",
  /*S_REMOTEPANE*/"Remote",
  /*S_TAB_TRANSFER*/"Transfer",
  /*S_TAB_LOG*/"Log",
  /*S_Q_FILE*/"Name",
  /*S_Q_STATUS*/"Status",
  /*S_Q_PROGRESS*/"Progress",
  /*S_Q_SIZE*/"Size",
  /*S_Q_LOCALPATH*/"Local Path",
  /*S_Q_REMOTEPATH*/"<-> Remote Path",
  /*S_Q_SPEED*/"Speed",
  /*S_Q_ETAREMAIN*/"ETA Remaining...",
  /*S_Q_ELAPSED*/"Elapsed",
  /*S_QSTATE_QUEUED*/"Queued",
  /*S_QSTATE_ACTIVE*/"Active",
  /*S_QSTATE_DONE*/"Done",
  /*S_QSTATE_ERROR*/"Error",
  /*S_QDIR_UP*/"Upload",
  /*S_QDIR_DOWN*/"Download",
  /*S_READY*/"Ready",
  /*S_ITEMS*/"items",
  /*S_FILES*/"Files",
  /*S_FOLDERS*/"Folders",
  /*S_STATUS_LOCAL*/"Local",
  /*S_STATUS_REMOTE*/"Remote",
  /*S_ST_HOST*/"Host",
  /*S_ST_USER*/"Username",
  /*S_ST_PROTOCOL*/"Protocol",
  /*S_ST_PORT*/"Port",
  /*S_ST_DESC*/"Description",
  /*S_ST_IDLE*/"Idle",
  /*S_ST_TYPE_ITEM*/"item(s)",
  /*S_ST_CONNECTED*/"Connected",
  /*S_ST_NOTCONNECTED*/"Not Connected",
  /*S_CONNECT_TITLE*/"Connect - craftFtp",
  /*S_HOSTLABEL*/"Host name or IP:",
  /*S_PORTLABEL*/"Port:",
  /*S_PROTOLABEL*/"Protocol:",
  /*S_USERLABEL*/"Username:",
  /*S_PASSLABEL*/"Password:",
  /*S_BTN_OK*/"OK",
  /*S_BTN_CANCEL*/"Cancel",
  /*S_OPTIONS_TITLE*/"Options - craftFtp",
  /*S_CHARSET*/"Remote charset:",
  /*S_TRANSFERMODE*/"Transfer mode:",
  /*S_OVERWRITE*/"Overwrite:",
  /*S_CONCURRENT*/"Concurrent:",
  /*S_PASV*/"Passive mode (PASV)",
  /*S_PREFS_TITLE*/"Preferences - craftFtp",
  /*S_SHOWHIDDENF*/"Show hidden files",
  /*S_PRESERVETS*/"Preserve source timestamps",
  /*S_CONFIRMDEL*/"Confirm before deleting",
  /*S_RESTORESESS*/"Restore last session on start",
  /*S_LOGTOFILE*/"Log transfers to file",
  /*S_LOGLEVEL*/"Log level:",
  /*S_XFER_TITLE*/"Transfer Settings - craftFtp",
  /*S_XFERMODE*/"Transfer mode:",
  /*S_CONCURRENTX*/"Concurrent transfers:",
  /*S_RESUME*/"Resume broken transfers",
  /*S_KEEPALIVE*/"Send keep-alive (NOOP)",
  /*S_KEEPALIVESEC*/"Keep-alive interval (s):",
  /*S_SOCKS_TITLE*/"SOCKS Server - craftFtp",
  /*S_SOCKSVER*/"SOCKS version:",
  /*S_SERVERADDR*/"Server address:",
  /*S_USERNAME*/"Username:",
  /*S_PASSWORD*/"Password:",
  /*S_SFTP_TITLE*/"SFTP Settings - craftFtp",
  /*S_CIPHER*/"Encryption cipher:",
  /*S_COMPRESS*/"Compression (zlib)",
  /*S_USEKEY*/"Use private key file",
  /*S_KEYPATH*/"Private key path:",
  /*S_MB_YES*/"Yes",
  /*S_MB_NO*/"No",
  /*S_CONFIRM_DELETE*/"Confirm Delete",
  /*S_DELETE_CONFIRM*/"Delete",
  /*S_RENAME_TITLE*/"Rename",
  /*S_NEWNAME*/"New name:",
  /*S_MKDIR_TITLE*/"New Folder",
  /*S_FOLDERNAME*/"Folder name:",
  /*S_TITLE*/"craftFtp - FTP/SFTP Client",
  /*S_LANG_ZH_NAME*/"简体中文",
  /*S_LANG_EN_NAME*/"English",
  /*S_STATUS_TRANS*/"Transferred",
  /*S_LOG_LOCALSWITCH*/"Local dir switched to: ",
  /*S_TB_SETTINGS*/"Settings",
  /*S_QC_HOST*/"Hostname or IP",
  /*S_QC_USER*/"Username",
  /*S_QC_PASS*/"Password",
  /*S_QC_CONNECT*/"Connect",
  /*S_PARENTUPDIR*/"Parent directory",
  /*S_HISTORY*/"History",
  /*S_BROWSE*/"Browse",
  /*S_SESS_SEARCH*/"Search sessions...",
  /*S_NAVSYNC*/"Synchronized browsing",
  /*S_PANEL_SESS*/"Show session manager",
  /*S_PANEL_XFER*/"Show transfer pane",
  /*S_PROP_TITLE*/"Session properties",
  /*S_QUICKSEARCH*/"Quick search current folder",
  /*S_QUICKSEARCH_TITLE*/"Quick Search",
  /*S_SHOWHIDDEN_ON*/"Hidden files shown",
  /*S_DISCONNECTM*/"&Disconnect",
  /*S_OPEN*/"&Open",
  /*S_OPENLOCAL*/"Open in Explorer",
  /*S_COL_ATTR*/"Attributes",
  /*S_SORT_ASC*/"Ascending",
  /*S_SORT_DESC*/"Descending",
  /*S_CONNECTMENU*/"&Connect...",
  /*S_SITE_CONNECT*/"Connect",
  /*S_SITE_NEW*/"New Site",
  /*S_SITE_EDIT*/"Edit Site",
  /*S_SITE_DEL*/"Delete Site",
  /*S_SITE_FAV_ADD*/"Add to Favorites",
  /*S_SITE_FAV_REMOVE*/"Remove from Favorites",
  /*S_SITE_OPENWIN*/"Open in New Window",
  /*S_SITE_SHORTCUT*/"Create Desktop Shortcut",
  /*S_SITE_FOLDERPROPS*/"Folder Properties",
  /*S_SITE_COPY*/"Copy",
  /*S_FOLDER_RENAME*/"Rename",
  /*S_Q_PAUSE*/"Pause",
  /*S_Q_PAUSED*/"Pause (Paused)",
  /*S_Q_RESUME*/"Resume",
  /*S_Q_CLEAR*/"Clear Completed/Failed",
  /*S_Q_RETRY*/"Retry",
  /*S_Q_MOVEUP*/"Move Up",
  /*S_Q_MOVEDOWN*/"Move Down",
  /*S_Q_RATE*/"Rate Limit...",
  /*S_Q_SCHEDULE*/"Scheduled Start...",
  /*S_Q_SCHEDSET*/"Scheduled (Cancel)",
  /*S_Q_SCHEDCANCEL*/"Cancel Schedule",
  /*S_Q_DLDIR*/"Download To...",
  /*S_Q_TASKSCHED*/"Scheduled Start...",
  /*S_THUMB*/"Thumbnails",
  /*S_THUMB_OFF*/"Off",
  /*S_THUMB_32*/"32 pixels",
  /*S_THUMB_48*/"48 pixels",
  /*S_AUTHMGR*/"Authentication Profiles(&A)...",
  /*S_HOSTKEY*/"Host Keys(&H)...",
  /*S_TAB_NEW*/"New Tab",
  /*S_TAB_CLOSE*/"Close Tab",
  /*S_XSHELL_IMPORT*/"Import Xshell Sessions(&I)...",
  /*S_SHELL_INSTALL*/"Enable Explorer \"Upload with craftFtp\"",
  /*S_SHELL_UNINSTALL*/"Disable Explorer \"Upload with craftFtp\"",
  /*S_DIRSIZE*/"Calculate Directory Size",
};
static const char* L(int k){ return g_lang==LANG_ZH ? S_ZH[k] : S_EN[k]; }
// Generic UTF-8 <-> UTF-16 helpers for file names / paths (not just UI keys).
static std::wstring utf8ToWide(const std::string& s){
    int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),nullptr,0);
    std::wstring w(n,L' ');
    if(n) MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&w[0],n);
    return w; }
static std::string wideToUtf8(const std::wstring& w){
    int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),nullptr,0,nullptr,nullptr);
    std::string s(n,' ');
    if(n) WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),&s[0],n,nullptr,nullptr);
    return s; }
// Convert UTF-8 to UTF-16 (wide) for all text-bearing Win32 APIs, so Chinese
// renders correctly under either code page.
static std::wstring W(int k){
    const char* s=L(k);
    int n=MultiByteToWideChar(CP_UTF8,0,s,-1,nullptr,0);
    std::wstring w(n>0?n-1:0,L'\0');
    if(n>1) MultiByteToWideChar(CP_UTF8,0,s,-1,&w[0],n);
    return w; }
// Build the menu at runtime from the active language's strings. Rebuild with
// BuildLangMenu() after changing g_lang.
static HMENU BuildLangMenu(HWND hwnd);
static void RefreshAllHeaders(HWND hwnd);  // re-set column headers on lang change
// Detect system UI language (default follows Windows display language).
static Lang DetectSystemLang(){
    LANGID lid=GetUserDefaultUILanguage();
    WORD pri=PRIMARYLANGID(lid);
    return (pri==LANG_CHINESE||pri==0x04)? LANG_ZH : LANG_EN;
}
// ---- BuildLangMenu: construct the full menu bar from L() strings ----
static HMENU BuildLangMenu(HWND hwnd){
    if(GetMenu(hwnd)) DestroyMenu(GetMenu(hwnd));
    HMENU mb=CreateMenu();

    // File — I-01: "Connect..." must open the connection dialog, not Settings.
    HMENU m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_CONNECTDLG,W(S_CONNECTMENU).c_str());
    AppendMenuW(m,MF_STRING,IDM_NEWSESSION,W(S_NEWSESSION).c_str());
    AppendMenuW(m,MF_STRING,IDM_DISCONNECT,W(S_DISCONNECTM).c_str());
    // macdonald-04 收藏夹子菜单：动态列出已收藏站点，一键连接
    // (g_favLabels 与 g_sessions 同索引；未收藏项为空串。ID+i 直接映射会话索引)
    {
        HMENU bm=CreatePopupMenu();
        int favCount=0;
        for(size_t i=0;i<g_favLabels.size();++i){
            if(g_favLabels[i].empty()) continue;   // 未收藏项
            // P2#30: the command-id range 4130..4149 holds at most 20 entries. The
            // old loop kept going and the 21st bookmark collided with IDM_MASTER
            // (4160) and friends, silently firing an unrelated command.
            if(favCount>=IDM_BOOKMARK_MAX) break;
            AppendMenuW(bm,MF_STRING,IDM_BOOKMARK_CONN+(int)i,g_favLabels[i].c_str());
            ++favCount;
        }
        if(favCount==IDM_BOOKMARK_MAX) AppendMenuW(bm,MF_STRING|MF_GRAYED,0,L"(only the first 20 are listed)");
        if(favCount==0) AppendMenuW(bm,MF_STRING,0,W(S_BOOKMARK_NONE).c_str());
        AppendMenuA(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,MF_POPUP,(UINT_PTR)bm,W(S_BOOKMARK).c_str());
    }
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_EXIT,W(S_EXIT).c_str());
    AppendMenuW(mb,MF_POPUP,(UINT_PTR)m,W(S_FILE).c_str());
    // Edit
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_CUT,W(S_CUT).c_str());
    AppendMenuW(m,MF_STRING,IDM_COPY,W(S_COPY).c_str());
    AppendMenuW(m,MF_STRING,IDM_PASTE,W(S_PASTE).c_str());
    AppendMenuW(m,MF_STRING,IDM_SELECTALL,W(S_SELECTALL).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_OPENLOCAL,W(S_OPENLOCAL).c_str());
    AppendMenuW(mb,MF_POPUP,(UINT_PTR)m,W(S_EDIT).c_str());
    // View — every item has a handler (I-02): refresh, hidden filter, panel
    // toggles and synchronized browsing show a check mark when active.
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_REFRESH,W(S_REFRESH).c_str());
    AppendMenuW(m,MF_STRING,IDM_PARENT,W(S_PARENTUPDIR).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING|(g_showHidden?MF_CHECKED:0),IDM_SHOWHIDDEN,W(S_SHOWHIDDEN).c_str());
    AppendMenuW(m,MF_STRING|(g_navSync?MF_CHECKED:0),IDM_NAVSYNC,W(S_NAVSYNC).c_str());
    AppendMenuW(m,MF_STRING|(g_showSess?MF_CHECKED:0),IDM_SESSIONS_TOGGLE,W(S_PANEL_SESS).c_str());
    AppendMenuW(m,MF_STRING|(g_showBottom?MF_CHECKED:0),IDM_XFER_TOGGLE,W(S_PANEL_XFER).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    // F-03: 缩略图预览大小（关闭/32px/48px）。当前值打勾。
    { HMENU tm=CreatePopupMenu();
      AppendMenuW(tm,MF_STRING|(g_thumbSize==0?MF_CHECKED:0),IDM_THUMB_OFF,W(S_THUMB_OFF).c_str());
      AppendMenuW(tm,MF_STRING|(g_thumbSize==1?MF_CHECKED:0),IDM_THUMB_32,W(S_THUMB_32).c_str());
      AppendMenuW(tm,MF_STRING|(g_thumbSize==2?MF_CHECKED:0),IDM_THUMB_48,W(S_THUMB_48).c_str());
      AppendMenuW(m,MF_POPUP,(UINT_PTR)tm,W(S_THUMB).c_str()); }
    AppendMenuW(m,MF_STRING,IDM_QUICKSEARCH,W(S_QUICKSEARCH).c_str());
    AppendMenuW(mb,MF_POPUP,(UINT_PTR)m,W(S_VIEW).c_str());
    // Command
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_UPLOAD,W(S_UPLOADM).c_str());
    AppendMenuW(m,MF_STRING,IDM_DOWNLOAD,W(S_DOWNLOADM).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_EDIT,W(S_DIRECTEDIT).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_MKDIR,W(S_NEWFOLDER).c_str());
    AppendMenuW(m,MF_STRING,IDM_DELETE,W(S_DELETEM).c_str());
    AppendMenuW(m,MF_STRING,IDM_RENAME,W(S_RENAMEM).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_PROPERTIES,W(S_PROPERTIES).c_str());
    AppendMenuW(mb,MF_POPUP,(UINT_PTR)m,W(S_COMMAND).c_str());
    // Tools
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_OPTIONS,W(S_OPTIONS).c_str());
    AppendMenuW(m,MF_STRING,IDM_PREFERENCES,W(S_PREFERENCES).c_str());
    AppendMenuW(m,MF_STRING,IDM_TRANSFER,W(S_TRANSFERSET).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_SOCKS,W(S_SOCKS).c_str());
    AppendMenuW(m,MF_STRING,IDM_SFTP,W(S_SFTPSET).c_str());
    AppendMenuW(m,MF_STRING,IDM_EXEC,W(S_EXEC).c_str());
    AppendMenuW(m,MF_STRING,IDM_KEYWIZ,W(S_KEYWIZ).c_str());
    AppendMenuW(m,MF_STRING,IDM_AUTHMGR,W(S_AUTHMGR).c_str());   // S-03
    AppendMenuW(m,MF_STRING,IDM_HOSTKEY,W(S_HOSTKEY).c_str());   // S-06
    AppendMenuW(m,MF_STRING,IDM_FILTER,W(S_FILTER).c_str());
    AppendMenuW(m,MF_STRING,IDM_MASTER,W(S_MASTER).c_str());   // macdonald-13
    AppendMenuW(m,MF_STRING,IDM_SYNC,W(S_SYNC).c_str());       // macdonald-06
    AppendMenuW(m,MF_STRING,IDM_XSHELL_IMPORT,W(S_XSHELL_IMPORT).c_str());   // F-08
    AppendMenuW(m,MF_STRING,IDM_SHELL_INSTALL,W(S_SHELL_INSTALL).c_str());   // F-08
    AppendMenuW(m,MF_STRING,IDM_SHELL_UNINSTALL,W(S_SHELL_UNINSTALL).c_str()); // F-08
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    // Language submenu (switch at runtime)
    HMENU lm=CreatePopupMenu();
    AppendMenuW(lm,MF_STRING,IDM_LANG_ZH,W(S_LANG_ZH_NAME).c_str());
    AppendMenuW(lm,MF_STRING,IDM_LANG_EN,W(S_LANG_EN_NAME).c_str());
    AppendMenuW(m,MF_POPUP,(UINT_PTR)lm,W(S_LANGUAGE).c_str());
    AppendMenuW(mb,MF_POPUP,(UINT_PTR)m,W(S_TOOLS).c_str());
    // Window — session list + cascade for multi-window sessions.
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_SESSIONS_TOGGLE,W(S_PANEL_SESS).c_str());
    AppendMenuW(m,MF_STRING,IDM_CASCADE,W(S_SESSIONS).c_str());
    AppendMenuW(mb,MF_POPUP,(UINT_PTR)m,W(S_WINDOW).c_str());
    // Help
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_ABOUT,W(S_ABOUT).c_str());
    AppendMenuW(mb,MF_POPUP,(UINT_PTR)m,W(S_HELP).c_str());

    SetMenu(hwnd,mb);
    return mb;
}
// Re-apply every column header in the active language. Called at startup and
// after a language switch.
static void RefreshAllHeaders(HWND hwnd){
    g_inRefreshHeaders=true;
    LVCOLUMNW c{}; c.mask=LVCF_TEXT;
    struct H{ HWND lv; int idx; int key; int cx; };
    // G-08: use persisted widths when present; otherwise the built-in default.
    auto cw=[&](int list,int i,int def)->int{
        return g_colW[list][i]>0 ? g_colW[list][i] : DPI(def);
    };
    H cols[]={
        {g_locList,0,S_COL_NAME,200},{g_locList,1,S_COL_SIZE,90},{g_locList,2,S_COL_TYPE,62},{g_locList,3,S_COL_MODIFIED,188},
        // 远程面板 6 列（Xftp 8 对齐）：名称/大小/类型/修改时间/属性/所有者,权限
        {g_remList,0,S_COL_NAME,200},{g_remList,1,S_COL_SIZE,90},{g_remList,2,S_COL_TYPE,62},
        {g_remList,3,S_COL_MODIFIED,188},{g_remList,4,S_COL_ATTRS,90},{g_remList,5,S_COL_OWNER,120},
        // L-04 队列 8 列：名称/状态/进度/大小/本地/远程/速度/预计剩余
        {g_queue,0,S_Q_FILE,220},{g_queue,1,S_Q_STATUS,86},{g_queue,2,S_Q_PROGRESS,120},
        {g_queue,3,S_Q_SIZE,86},{g_queue,4,S_Q_LOCALPATH,180},{g_queue,5,S_Q_REMOTEPATH,190},
        {g_queue,6,S_Q_SPEED,86},{g_queue,7,S_Q_ETAREMAIN,86},
        // 会话属性表：属性名 / 值
        {g_sessPropCtl,0,S_PROP_TITLE,60},{g_sessPropCtl,1,S_PROP_TITLE,130},
    };
    for(auto&h:cols){ if(!h.lv) continue;
        std::wstring t=W(h.key);
        c.pszText=(LPWSTR)t.c_str();
        // Map (hwnd, idx) -> (list, col) for the persisted-width lookup.
        int list=-1, col=h.idx;
        if(h.lv==g_locList) list=CLW_LOC;
        else if(h.lv==g_remList) list=CLW_REM;
        else if(h.lv==g_queue) list=CLW_QUEUE;
        else if(h.lv==g_sessPropCtl) list=CLW_SESS;
        if(list>=0 && col<g_colWCount[list]) c.cx=cw(list,col,h.cx);
        else c.cx=DPI(h.cx);
        ListView_SetColumn(h.lv,h.idx,&c); }
    g_inRefreshHeaders=false;
}
// Re-apply toolbar button captions in the active language.
static void RefreshToolbar(HWND hwnd);   // L-01: defined after toolbar.inc
// ---- ListView text boundary helpers (UTF-8 in/out, UTF-16 at the control) ----
static void LvSetUtf8(HWND lv,int row,int col,const std::string& utf8){
    std::wstring w=utf8ToWide(utf8);
    ListView_SetItemText(lv,row,col,(LPWSTR)w.c_str()); }
static std::string LvGetUtf8(HWND lv,int row,int col){
    wchar_t b[2048]; b[0]=0;
    ListView_GetItemText(lv,row,col,b,2048);
    return wideToUtf8(b); }
// Insert a top-level ListView item whose text is UTF-8. Returns new row index.
// 追加到末尾：iItem 若恒为 0，每次都插到第 0 行，导致列表逆序、先插入的「..」被挤到最后。
// 这里取「当前项数」作为插入位置，实现追加并保持调用方传入的顺序。
static int LvInsertUtf8(HWND lv,const std::string& utf8,LPARAM lp=0,int indent=0){
    LVITEMW it{}; it.mask=LVIF_TEXT;
    it.iItem=ListView_GetItemCount(lv);   // append to end
    std::wstring w=utf8ToWide(utf8);
    it.pszText=(LPWSTR)w.c_str();
    if(lp){ it.mask|=LVIF_PARAM; it.lParam=lp; }
    if(indent>0){ it.mask|=LVIF_INDENT; it.iIndent=indent; }
    return ListView_InsertItem(lv,&it); }
// Set a top-level path EDIT control from a UTF-8 string.
static void SetPathTextW(HWND e,const std::string& utf8){
    std::wstring w=utf8ToWide(utf8); SetWindowTextW(e,w.c_str()); }
// ---- end i18n.inc ----
