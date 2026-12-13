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
  S_Q_FILE, S_Q_STATUS, S_Q_PROGRESS, S_Q_SIZE, S_Q_LOCALPATH, S_Q_DIR, S_Q_REMOTEPATH,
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
  // Xftp hint bar
  S_HINTBAR,
  // Xftp 8 主菜单树对齐（资源 133）
  S_FILE_NEW, S_FILE_NEWLOCALTAB, S_FILE_OPEN, S_FILE_CLOSE,
  S_FILE_IMPORT, S_FILE_EXPORT, S_FILE_THIRDIMPORT,
  S_FILE_DEFAULTPROPS, S_FILE_RECENT, S_FILE_RECENT_NONE,
  S_EDIT_FIND,
  S_VIEW_TOOLBAR, S_VIEW_MENUBAR, S_VIEW_STDBAR, S_VIEW_QCBAR,
  S_VIEW_LINKBAR, S_VIEW_LOCKBAR, S_VIEW_STATUSBAR,
  S_VIEW_THEME, S_VIEW_THEME_CURRENT,
  S_VIEW_BIGICON, S_VIEW_ICON, S_VIEW_LIST, S_VIEW_DETAILS,
  S_VIEW_ICONARRANGE, S_ARRANGE_NAME, S_ARRANGE_TYPE, S_ARRANGE_SIZE, S_ARRANGE_DATE,
  S_CMD_RIGHT, S_CMD_LEFT, S_CMD_XFERMODE,
  S_CMD_ASCII, S_CMD_BINARY, S_CMD_AUTO,
  S_CMD_NEW, S_CMD_NEWFILE, S_CMD_FTPCMD,
  S_TOOL_HOSTKEY, S_TOOL_USERKEY, S_TOOL_KEYWIZ, S_TOOL_XAGENT,
  S_TOOL_AUTHPROFILE, S_TOOL_MASTERPASS, S_TOOL_SCHEDULE, S_TOOL_SYNC,
  S_TOOL_USERDATA, S_TOOL_LANGUAGE, S_TOOL_OPTIONS,
  S_WIN_NEWXFER, S_WIN_NEWTERM, S_WIN_NEWTABGROUP, S_WIN_CLOSEALL,
  S_HELP_CONTENTS, S_HELP_PDF, S_HELP_WEB, S_HELP_SUPPORT,
  S_HELP_FEEDBACK, S_HELP_UPDATE, S_HELP_LICENSE,
  // 右键菜单对齐（资源 362/365/375/531/369/353）
  S_CTX_DOWNLOADDEF, S_CTX_OPEN, S_CTX_NOTEPAD, S_CTX_COPYPATH,
  S_CTX_ENQUEUE, S_CTX_UPLOADALL, S_CTX_NEWWIN, S_CTX_OTHERPROG,
  S_CTX_OPENALL, S_CTX_OPENEXPLORER, S_CTX_COPYDIRPATH,
  S_CTX_NEWSITE, S_CTX_NEWFOLDER, S_CTX_BOOKMARK, S_CTX_BOOKMARKMGR,
  S_CTX_ADDBOOKMARK, S_CTX_EXPANDALL, S_CTX_COLLAPSEALL, S_CTX_PROPANE,
  S_CTX_RECONNECT, S_CTX_HIDEBAR, S_CTX_TABNEWGROUP, S_CTX_TABNEXTGROUP,
  S_CTX_TABPREVGROUP, S_CTX_LOGTOGGLE,
  S_Q_NOWDOWN, S_Q_PAUSEALL, S_Q_RESUMEALL, S_Q_CANCEL, S_Q_CANCELALL,
  S_Q_DELDONE, S_Q_RESTARTFAIL, S_Q_RETRANSFER, S_Q_QSTATUS, S_Q_AFTER,
  S_Q_AFTER_NONE, S_Q_AFTER_DISC, S_Q_AFTER_LOGOFF, S_Q_AFTER_SHUT,
  S_CTX_TRANSFER, S_CTX_QUEUE,
  // 标签右键（资源 531）
  S_TAB_NEWLOCALTAB, S_TAB_RENAME, S_TAB_CLOSEALL,
  S_TAB_NEWGROUP, S_TAB_NEXTGROUP, S_TAB_PREVGROUP,
  // 队列「失败原因」列 + 失败原因文案
  S_Q_REASON,
  S_R_LOCALNOWRITE, S_R_LOCALCREATE, S_R_NOSRC, S_R_LOCALWRITE,
  S_R_REMOTEOPEN, S_R_REMOTEREAD, S_R_REMOTEWRITE,
  S_R_NOTCONN, S_R_CANCELLED, S_R_SIZEMISMATCH, S_R_UNSAFE,
  S_R_STALE, S_R_LISTFAIL, S_R_FAILED,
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
  /*S_MASTER_HINT*/"启用后，会话密码将以主密码加密存储 (AES-256-GCM)。主密码不落盘，请牢记。",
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
  /*S_Q_DIR*/"  <-->",
  /*S_Q_REMOTEPATH*/"远程路径",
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
  /*S_HINTBAR*/"要添加当前会话，点击左侧的箭头按钮。",
  // Xftp 8 主菜单树（中文）
  /*S_FILE_NEW*/"新建（远程会话）(&N)",
  /*S_FILE_NEWLOCALTAB*/"新建本地选项卡(&L)",
  /*S_FILE_OPEN*/"打开(&O)",
  /*S_FILE_CLOSE*/"关闭(&C)",
  /*S_FILE_IMPORT*/"导入会话(&I)...",
  /*S_FILE_EXPORT*/"导出会话(&E)...",
  /*S_FILE_THIRDIMPORT*/"第三方导入(&T)...",
  /*S_FILE_DEFAULTPROPS*/"默认会话属性(&D)",
  /*S_FILE_RECENT*/"最近的会话(&R)",
  /*S_FILE_RECENT_NONE*/"(无)",
  /*S_EDIT_FIND*/"搜索(&S)\tCtrl+F",
  /*S_VIEW_TOOLBAR*/"工具栏(&T)",
  /*S_VIEW_MENUBAR*/"菜单栏(&M)",
  /*S_VIEW_STDBAR*/"标准工具栏(&S)",
  /*S_VIEW_QCBAR*/"显示“快速连接”栏(&Q)",
  /*S_VIEW_LINKBAR*/"链接栏(&L)",
  /*S_VIEW_LOCKBAR*/"锁定工具栏(&K)",
  /*S_VIEW_STATUSBAR*/"状态栏(&B)",
  /*S_VIEW_THEME*/"主题(&H)",
  /*S_VIEW_THEME_CURRENT*/"<< 当前主题 >>",
  /*S_VIEW_BIGICON*/"大图标(&G)",
  /*S_VIEW_ICON*/"图标(&I)",
  /*S_VIEW_LIST*/"列表(&L)",
  /*S_VIEW_DETAILS*/"详细信息(&D)",
  /*S_VIEW_ICONARRANGE*/"图标排列方式(&A)",
  /*S_ARRANGE_NAME*/"依名排列(&N)",
  /*S_ARRANGE_TYPE*/"依类型排列(&T)",
  /*S_ARRANGE_SIZE*/"依大小排列(&S)",
  /*S_ARRANGE_DATE*/"依日期排列(&D)",
  /*S_CMD_RIGHT*/"向右传输(&R)",
  /*S_CMD_LEFT*/"向左传输(&L)",
  /*S_CMD_XFERMODE*/"迁移类型(&T):",
  /*S_CMD_ASCII*/"ASCII(&A)",
  /*S_CMD_BINARY*/"二进制(&B)",
  /*S_CMD_AUTO*/"自动(&U)",
  /*S_CMD_NEW*/"新建(&N):",
  /*S_CMD_NEWFILE*/"新建文件(&F)",
  /*S_CMD_FTPCMD*/"FTP Command(&F)",
  /*S_TOOL_HOSTKEY*/"主机密钥管理者(&H)",
  /*S_TOOL_USERKEY*/"用户密钥管理者(&U)",
  /*S_TOOL_KEYWIZ*/"新建用户密钥向导(&W)",
  /*S_TOOL_XAGENT*/"外部终端(&X)",
  /*S_TOOL_AUTHPROFILE*/"身份验证配置文件(&F)...",
  /*S_TOOL_MASTERPASS*/"设置主密码(&M)",
  /*S_TOOL_SCHEDULE*/"传输预订(&T)",
  /*S_TOOL_SYNC*/"同步文件夹(&Y)",
  /*S_TOOL_USERDATA*/"更改用户数据文件夹(&D)",
  /*S_TOOL_LANGUAGE*/"设置界面语言(&L)",
  /*S_TOOL_OPTIONS*/"选项(&O)...",
  /*S_WIN_NEWXFER*/"新建文件传输(&F)",
  /*S_WIN_NEWTERM*/"新建终端(&T)",
  /*S_WIN_NEWTABGROUP*/"新建垂直选项卡组(&V)",
  /*S_WIN_CLOSEALL*/"全部关闭(&A)",
  /*S_HELP_CONTENTS*/"craftFtp 帮助(&H)",
  /*S_HELP_PDF*/"帮助 PDF(&P)",
  /*S_HELP_WEB*/"网页(&W)",
  /*S_HELP_SUPPORT*/"技术支持(&S)",
  /*S_HELP_FEEDBACK*/"反馈(&F)",
  /*S_HELP_UPDATE*/"检查更新(&U)",
  /*S_HELP_LICENSE*/"注册许可证(&L)",
  // 右键菜单（中文）
  /*S_CTX_DOWNLOADDEF*/"下载到默认文件夹(&F)",
  /*S_CTX_OPEN*/"打开(&O)",
  /*S_CTX_NOTEPAD*/"用记事本编辑(&E)",
  /*S_CTX_COPYPATH*/"复制路径(&Y)",
  /*S_CTX_ENQUEUE*/"队列(&Q)",
  /*S_CTX_UPLOADALL*/"上载全部远程会话(&A)",
  /*S_CTX_NEWWIN*/"在新窗口中打开(&W)",
  /*S_CTX_OTHERPROG*/"用其他程序打开(&P)",
  /*S_CTX_OPENALL*/"打开此文件夹中的全部会话(&L)",
  /*S_CTX_OPENEXPLORER*/"在资源管理器中打开文件夹(&E)",
  /*S_CTX_COPYDIRPATH*/"复制文件夹路径(&C)",
  /*S_CTX_NEWSITE*/"会话(&S)...",
  /*S_CTX_NEWFOLDER*/"文件夹(&F)",
  /*S_CTX_BOOKMARK*/"书签(&B)",
  /*S_CTX_BOOKMARKMGR*/"书签管理器(&M)",
  /*S_CTX_ADDBOOKMARK*/"添加书签(&A)",
  /*S_CTX_EXPANDALL*/"展开全部(&X)",
  /*S_CTX_COLLAPSEALL*/"全部收缩(&P)",
  /*S_CTX_PROPANE*/"显示属性窗格(&H)",
  /*S_CTX_RECONNECT*/"重新连接(&R)",
  /*S_CTX_HIDEBAR*/"隐藏会话栏(&H)",
  /*S_CTX_TABNEWGROUP*/"创建新的选项卡组(&N)",
  /*S_CTX_TABNEXTGROUP*/"移动到下一个选项卡组(&M)",
  /*S_CTX_TABPREVGROUP*/"移动到上一个选项卡组(&P)",
  /*S_CTX_LOGTOGGLE*/"切换日志窗口(&L)",
  /*S_Q_NOWDOWN*/"现在下载(&N)",
  /*S_Q_PAUSEALL*/"暂停全部传输(&U)",
  /*S_Q_RESUMEALL*/"继续全部传输(&M)",
  /*S_Q_CANCEL*/"取消转移(&C)",
  /*S_Q_CANCELALL*/"取消全部传输(&A)",
  /*S_Q_DELDONE*/"删除已完成的传输(&D)",
  /*S_Q_RESTARTFAIL*/"重新启动全部失败的传输(&F)",
  /*S_Q_RETRANSFER*/"再转移(&T)",
  /*S_Q_QSTATUS*/"传输状态(&S)",
  /*S_Q_AFTER*/"全部传输完成后执行操作(&C):",
  /*S_Q_AFTER_NONE*/"不采取任何措施(&N)",
  /*S_Q_AFTER_DISC*/"断开(&D)",
  /*S_Q_AFTER_LOGOFF*/"注销(&L)",
  /*S_Q_AFTER_SHUT*/"关机(&S)",
  /*S_CTX_TRANSFER*/"传输(&T)",
  /*S_CTX_QUEUE*/"队列(&Q)",
  /*S_TAB_NEWLOCALTAB*/"新建本地选项卡(&L)",
  /*S_TAB_RENAME*/"重命名(&R)",
  /*S_TAB_CLOSEALL*/"全部关闭(&A)",
  /*S_TAB_NEWGROUP*/"创建新的选项卡组(&N)",
  /*S_TAB_NEXTGROUP*/"移动到下一个选项卡组(&M)",
  /*S_TAB_PREVGROUP*/"移动到上一个选项卡组(&P)",
  /*S_Q_REASON*/"失败原因",
  /*S_R_LOCALNOWRITE*/"本地目录不可写或不存在",
  /*S_R_LOCALCREATE*/"无法创建本地文件",
  /*S_R_NOSRC*/"无法读取本地文件",
  /*S_R_LOCALWRITE*/"写入本地文件失败",
  /*S_R_REMOTEOPEN*/"无法打开远程文件",
  /*S_R_REMOTEREAD*/"读取远程数据失败",
  /*S_R_REMOTEWRITE*/"写入远程数据失败",
  /*S_R_NOTCONN*/"连接已断开",
  /*S_R_CANCELLED*/"已取消",
  /*S_R_SIZEMISMATCH*/"文件大小不一致",
  /*S_R_UNSAFE*/"路径包含非法字符",
  /*S_R_STALE*/"会话已重连，任务已作废",
  /*S_R_LISTFAIL*/"远程目录列表失败",
  /*S_R_FAILED*/"传输失败",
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
  /*S_MASTER_HINT*/"When enabled, session passwords are encrypted with the master password (AES-256-GCM). It is never stored; remember it.",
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
  /*S_Q_DIR*/"  <-->",
  /*S_Q_REMOTEPATH*/"Remote Path",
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
  /*S_HINTBAR*/"To add the current session, click the arrow button on the left.",
  // Xftp 8 main menu tree (English)
  /*S_FILE_NEW*/"&New (Remote Session)",
  /*S_FILE_NEWLOCALTAB*/"New &Local Tab",
  /*S_FILE_OPEN*/"&Open",
  /*S_FILE_CLOSE*/"&Close",
  /*S_FILE_IMPORT*/"&Import Session...",
  /*S_FILE_EXPORT*/"&Export Session...",
  /*S_FILE_THIRDIMPORT*/"Import from &Third Party...",
  /*S_FILE_DEFAULTPROPS*/"&Default Session Properties",
  /*S_FILE_RECENT*/"&Recent Sessions",
  /*S_FILE_RECENT_NONE*/"(None)",
  /*S_EDIT_FIND*/"&Search\tCtrl+F",
  /*S_VIEW_TOOLBAR*/"&Toolbars",
  /*S_VIEW_MENUBAR*/"&Menu Bar",
  /*S_VIEW_STDBAR*/"&Standard Toolbar",
  /*S_VIEW_QCBAR*/"Show \"&Quick Connect\" Bar",
  /*S_VIEW_LINKBAR*/"&Link Bar",
  /*S_VIEW_LOCKBAR*/"Loc&k Toolbars",
  /*S_VIEW_STATUSBAR*/"Status &Bar",
  /*S_VIEW_THEME*/"&Theme",
  /*S_VIEW_THEME_CURRENT*/"<< Current Theme >>",
  /*S_VIEW_BIGICON*/"&Large Icons",
  /*S_VIEW_ICON*/"&Icons",
  /*S_VIEW_LIST*/"&List",
  /*S_VIEW_DETAILS*/"&Details",
  /*S_VIEW_ICONARRANGE*/"&Arrange Icons By",
  /*S_ARRANGE_NAME*/"By &Name",
  /*S_ARRANGE_TYPE*/"By &Type",
  /*S_ARRANGE_SIZE*/"By &Size",
  /*S_ARRANGE_DATE*/"By &Date",
  /*S_CMD_RIGHT*/"Transfer &Right",
  /*S_CMD_LEFT*/"Transfer &Left",
  /*S_CMD_XFERMODE*/"Transfer &Type:",
  /*S_CMD_ASCII*/"&ASCII",
  /*S_CMD_BINARY*/"&Binary",
  /*S_CMD_AUTO*/"&Auto",
  /*S_CMD_NEW*/"&New:",
  /*S_CMD_NEWFILE*/"New &File",
  /*S_CMD_FTPCMD*/"&FTP Command",
  /*S_TOOL_HOSTKEY*/"&Host Key Manager",
  /*S_TOOL_USERKEY*/"&User Key Manager",
  /*S_TOOL_KEYWIZ*/"New User Key &Wizard",
  /*S_TOOL_XAGENT*/"External Terminal (&Xagent)",
  /*S_TOOL_AUTHPROFILE*/"Authentication Profile (&F)...",
  /*S_TOOL_MASTERPASS*/"Set &Master Password",
  /*S_TOOL_SCHEDULE*/"&Scheduled Transfer",
  /*S_TOOL_SYNC*/"Synchronize &Folder",
  /*S_TOOL_USERDATA*/"Change &User Data Folder",
  /*S_TOOL_LANGUAGE*/"Set &Interface Language",
  /*S_TOOL_OPTIONS*/"&Options...",
  /*S_WIN_NEWXFER*/"New &File Transfer",
  /*S_WIN_NEWTERM*/"New &Terminal",
  /*S_WIN_NEWTABGROUP*/"New &Vertical Tab Group",
  /*S_WIN_CLOSEALL*/"Close &All",
  /*S_HELP_CONTENTS*/"craftFtp &Help",
  /*S_HELP_PDF*/"Help &PDF",
  /*S_HELP_WEB*/"&Web",
  /*S_HELP_SUPPORT*/"Technical &Support",
  /*S_HELP_FEEDBACK*/"&Feedback",
  /*S_HELP_UPDATE*/"Check for &Updates",
  /*S_HELP_LICENSE*/"&Register License",
  // Right-click menus (English)
  /*S_CTX_DOWNLOADDEF*/"Download to &Default Folder",
  /*S_CTX_OPEN*/"&Open",
  /*S_CTX_NOTEPAD*/"Edit with &Notepad",
  /*S_CTX_COPYPATH*/"Cop&y Path",
  /*S_CTX_ENQUEUE*/"&Queue",
  /*S_CTX_UPLOADALL*/"Upload to All &Remote Sessions",
  /*S_CTX_NEWWIN*/"Open in New &Window",
  /*S_CTX_OTHERPROG*/"Open with Other &Program",
  /*S_CTX_OPENALL*/"Open &All Sessions in This Folder",
  /*S_CTX_OPENEXPLORER*/"Open Folder in E&xplorer",
  /*S_CTX_COPYDIRPATH*/"&Copy Folder Path",
  /*S_CTX_NEWSITE*/"&Session...",
  /*S_CTX_NEWFOLDER*/"&Folder",
  /*S_CTX_BOOKMARK*/"&Bookmarks",
  /*S_CTX_BOOKMARKMGR*/"Bookmark &Manager",
  /*S_CTX_ADDBOOKMARK*/"&Add Bookmark",
  /*S_CTX_EXPANDALL*/"E&xpand All",
  /*S_CTX_COLLAPSEALL*/"Colla&pse All",
  /*S_CTX_PROPANE*/"Show Properties &Pane",
  /*S_CTX_RECONNECT*/"&Reconnect",
  /*S_CTX_HIDEBAR*/"&Hide Session Bar",
  /*S_CTX_TABNEWGROUP*/"&New Tab Group",
  /*S_CTX_TABNEXTGROUP*/"&Move to Next Tab Group",
  /*S_CTX_TABPREVGROUP*/"Move to &Previous Tab Group",
  /*S_CTX_LOGTOGGLE*/"&Toggle Log Window",
  /*S_Q_NOWDOWN*/"Download &Now",
  /*S_Q_PAUSEALL*/"Pause All Transfers(&U)",
  /*S_Q_RESUMEALL*/"Resume All Transfers(&M)",
  /*S_Q_CANCEL*/"&Cancel Transfer",
  /*S_Q_CANCELALL*/"Cancel &All Transfers",
  /*S_Q_DELDONE*/"&Delete Completed Transfers",
  /*S_Q_RESTARTFAIL*/"Restart &All Failed Transfers",
  /*S_Q_RETRANSFER*/"Re-transfer(&T)",
  /*S_Q_QSTATUS*/"Transfer &Status",
  /*S_Q_AFTER*/"After All Transfers(&C):",
  /*S_Q_AFTER_NONE*/"&No Action",
  /*S_Q_AFTER_DISC*/"&Disconnect",
  /*S_Q_AFTER_LOGOFF*/"&Log Off",
  /*S_Q_AFTER_SHUT*/"&Shut Down",
  /*S_CTX_TRANSFER*/"&Transfer",
  /*S_CTX_QUEUE*/"&Queue",
  /*S_TAB_NEWLOCALTAB*/"New &Local Tab",
  /*S_TAB_RENAME*/"&Rename",
  /*S_TAB_CLOSEALL*/"Close &All",
  /*S_TAB_NEWGROUP*/"&New Tab Group",
  /*S_TAB_NEXTGROUP*/"&Move to Next Tab Group",
  /*S_TAB_PREVGROUP*/"Move to &Previous Tab Group",
  /*S_Q_REASON*/"Reason",
  /*S_R_LOCALNOWRITE*/"Local directory not writable or missing",
  /*S_R_LOCALCREATE*/"Cannot create local file",
  /*S_R_NOSRC*/"Cannot read local file",
  /*S_R_LOCALWRITE*/"Local write failed",
  /*S_R_REMOTEOPEN*/"Cannot open remote file",
  /*S_R_REMOTEREAD*/"Remote read failed",
  /*S_R_REMOTEWRITE*/"Remote write failed",
  /*S_R_NOTCONN*/"Not connected",
  /*S_R_CANCELLED*/"Cancelled",
  /*S_R_SIZEMISMATCH*/"Size mismatch",
  /*S_R_UNSAFE*/"Unsafe path",
  /*S_R_STALE*/"Session reconnected; task dropped",
  /*S_R_LISTFAIL*/"Remote listing failed",
  /*S_R_FAILED*/"Transfer failed",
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
// Xftp 8 资源 133 逐项对齐（P0）。craftFtp 扩展项保留处理器但归入对应子菜单，
// 不再作为独立顶层项。文案/顺序/分隔线以 Xftp 为准。
// spec §2.1：顶层菜单自绘，底色 #F0F0F0，首项文字 x=28，项间空隙 17px。
static std::wstring g_topMenuLabels[7];
static std::wstring* TopMenuLabelPtr(void* p){
    for(int i=0;i<7;++i) if(p==(void*)g_topMenuLabels[i].c_str()) return &g_topMenuLabels[i];
    return nullptr;
}
static void AppendTopMenu(HMENU bar,int idx,HMENU popup,const std::wstring& label){
    g_topMenuLabels[idx]=label;
    AppendMenuW(bar,MF_POPUP|MF_OWNERDRAW,(UINT_PTR)popup,
                (LPCWSTR)g_topMenuLabels[idx].c_str());
}
static HMENU BuildLangMenu(HWND hwnd){
    if(GetMenu(hwnd)) DestroyMenu(GetMenu(hwnd));
    HMENU mb=CreateMenu();
    HMENU m;

    // ===== 文件(F) — Xftp: 新建/新建本地选项卡/打开/关闭 | 导入/导出/第三方 |
    //       属性/默认会话属性 | 最近的会话 | 退出
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_FILE_NEW,W(S_FILE_NEW).c_str());
    AppendMenuW(m,MF_STRING,IDM_FILE_NEWLOCALTAB,W(S_FILE_NEWLOCALTAB).c_str());
    AppendMenuW(m,MF_STRING,IDM_CONNECTDLG,W(S_CONNECTMENU).c_str());
    AppendMenuW(m,MF_STRING,IDM_FILE_OPEN,W(S_FILE_OPEN).c_str());
    AppendMenuW(m,MF_STRING,IDM_FILE_CLOSE,W(S_FILE_CLOSE).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_FILE_IMPORT,W(S_FILE_IMPORT).c_str());   // 复用 Xshell 导入
    AppendMenuW(m,MF_STRING,IDM_FILE_EXPORT,W(S_FILE_EXPORT).c_str());
    AppendMenuW(m,MF_STRING,IDM_FILE_THIRDIMPORT,W(S_FILE_THIRDIMPORT).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_PROPERTIES,W(S_PROPERTIES).c_str());
    AppendMenuW(m,MF_STRING,IDM_FILE_DEFAULTPROPS,W(S_FILE_DEFAULTPROPS).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    // 最近的会话：动态列出最近连接的站点（复用收藏夹基础设施做占位）
    { HMENU rm=CreatePopupMenu();
      AppendMenuW(rm,MF_STRING|MF_GRAYED,0,W(S_FILE_RECENT_NONE).c_str());
      AppendMenuW(m,MF_POPUP,(UINT_PTR)rm,W(S_FILE_RECENT).c_str()); }
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_EXIT,W(S_EXIT).c_str());
    AppendTopMenu(mb,0,m,W(S_FILE));

    // ===== 编辑(E) — Xftp: 复制/粘贴 | 全选 | 搜索 Ctrl+F（无剪切、无打开本地）
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_COPY,W(S_COPY).c_str());
    AppendMenuW(m,MF_STRING,IDM_PASTE,W(S_PASTE).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_SELECTALL,W(S_SELECTALL).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_EDIT_FIND,W(S_EDIT_FIND).c_str());
    AppendTopMenu(mb,1,m,W(S_EDIT));

    // ===== 查看(V) — 工具栏子菜单 | 状态栏 | 切换队列/文件夹树/会话管理器/日志 |
    //       主题 | 大图标/图标/列表/详细信息 | 图标排列方式 | 刷新
    m=CreatePopupMenu();
    { HMENU tb=CreatePopupMenu();
      AppendMenuW(tb,MF_STRING|MF_CHECKED,IDM_VIEW_MENUBAR,W(S_VIEW_MENUBAR).c_str());
      AppendMenuW(tb,MF_STRING|MF_CHECKED,IDM_VIEW_STDBAR,W(S_VIEW_STDBAR).c_str());
      AppendMenuW(tb,MF_STRING|MF_CHECKED,IDM_VIEW_QCBAR,W(S_VIEW_QCBAR).c_str());
      AppendMenuW(tb,MF_STRING,IDM_VIEW_LINKBAR,W(S_VIEW_LINKBAR).c_str());
      AppendMenuA(tb,MF_SEPARATOR,0,nullptr);
      AppendMenuW(tb,MF_STRING,IDM_VIEW_LOCKBAR,W(S_VIEW_LOCKBAR).c_str());
      AppendMenuW(m,MF_POPUP,(UINT_PTR)tb,W(S_VIEW_TOOLBAR).c_str()); }
    AppendMenuW(m,MF_STRING|MF_CHECKED,IDM_VIEW_STATUSBAR,W(S_VIEW_STATUSBAR).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING|(g_showBottom?MF_CHECKED:0),IDM_XFER_TOGGLE,W(S_PANEL_XFER).c_str());
    AppendMenuW(m,MF_STRING,IDM_NAVSYNC,W(S_NAVSYNC).c_str());   // 文件夹树（暂挂同步浏览）
    AppendMenuW(m,MF_STRING|(g_showSess?MF_CHECKED:0),IDM_SESSIONS_TOGGLE,W(S_PANEL_SESS).c_str());
    AppendMenuW(m,MF_STRING,IDM_XFER_TOGGLE,W(S_PANEL_XFER).c_str());   // 切换日志窗口占位
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    { HMENU th=CreatePopupMenu();
      AppendMenuW(th,MF_STRING,IDM_VIEW_THEME,W(S_VIEW_THEME_CURRENT).c_str());
      AppendMenuW(m,MF_POPUP,(UINT_PTR)th,W(S_VIEW_THEME).c_str()); }
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING|(g_thumbSize==2?MF_CHECKED:0),IDM_VIEW_BIGICON,W(S_VIEW_BIGICON).c_str());
    AppendMenuW(m,MF_STRING|(g_thumbSize==1?MF_CHECKED:0),IDM_VIEW_ICON,W(S_VIEW_ICON).c_str());
    AppendMenuW(m,MF_STRING,IDM_VIEW_LIST,W(S_VIEW_LIST).c_str());
    AppendMenuW(m,MF_STRING|(g_thumbSize==0?MF_CHECKED:0),IDM_VIEW_DETAILS,W(S_VIEW_DETAILS).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    { HMENU ia=CreatePopupMenu();
      AppendMenuW(ia,MF_STRING,IDM_ARRANGE_NAME,W(S_ARRANGE_NAME).c_str());
      AppendMenuW(ia,MF_STRING,IDM_ARRANGE_TYPE,W(S_ARRANGE_TYPE).c_str());
      AppendMenuW(ia,MF_STRING,IDM_ARRANGE_SIZE,W(S_ARRANGE_SIZE).c_str());
      AppendMenuW(ia,MF_STRING,IDM_ARRANGE_DATE,W(S_ARRANGE_DATE).c_str());
      AppendMenuW(m,MF_POPUP,(UINT_PTR)ia,W(S_VIEW_ICONARRANGE).c_str()); }
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_REFRESH,W(S_REFRESH).c_str());
    AppendTopMenu(mb,2,m,W(S_VIEW));

    // ===== 命令(C) — 向右/向左传输 | 迁移类型 | 新建(文件夹/文件) | 重命名/删除/更改权限 |
    //       FTP Command | 同步文件夹浏览
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_UPLOAD,W(S_CMD_RIGHT).c_str());
    AppendMenuW(m,MF_STRING,IDM_DOWNLOAD,W(S_CMD_LEFT).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    { HMENU xm=CreatePopupMenu();
      AppendMenuW(xm,MF_STRING,IDM_CMD_ASCII,W(S_CMD_ASCII).c_str());
      AppendMenuW(xm,MF_STRING,IDM_CMD_BINARY,W(S_CMD_BINARY).c_str());
      AppendMenuW(xm,MF_STRING|MF_CHECKED,IDM_CMD_AUTO,W(S_CMD_AUTO).c_str());
      AppendMenuW(m,MF_POPUP,(UINT_PTR)xm,W(S_CMD_XFERMODE).c_str()); }
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    { HMENU nm=CreatePopupMenu();
      AppendMenuW(nm,MF_STRING,IDM_MKDIR,W(S_NEWFOLDER).c_str());
      AppendMenuW(nm,MF_STRING,IDM_CMD_NEWFILE,W(S_CMD_NEWFILE).c_str());
      AppendMenuW(m,MF_POPUP,(UINT_PTR)nm,W(S_CMD_NEW).c_str()); }
    AppendMenuW(m,MF_STRING,IDM_RENAME,W(S_RENAMEM).c_str());
    AppendMenuW(m,MF_STRING,IDM_DELETE,W(S_DELETEM).c_str());
    AppendMenuW(m,MF_STRING,IDM_CHMOD,W(S_CHMOD).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_CMD_FTPCMD,W(S_CMD_FTPCMD).c_str());
    AppendMenuW(m,MF_STRING|(g_navSync?MF_CHECKED:0),IDM_NAVSYNC,W(S_NAVSYNC).c_str());
    AppendTopMenu(mb,3,m,W(S_COMMAND));

    // ===== 工具(T) — 密钥管理者/用户密钥/密钥向导/外部终端/认证配置 | 设置主密码 |
    //       传输预订 | 同步文件夹 | 用户数据文件夹/界面语言 | 选项
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_HOSTKEY,W(S_TOOL_HOSTKEY).c_str());
    AppendMenuW(m,MF_STRING,IDM_TOOL_USERKEY,W(S_TOOL_USERKEY).c_str());
    AppendMenuW(m,MF_STRING,IDM_KEYWIZ,W(S_TOOL_KEYWIZ).c_str());
    AppendMenuW(m,MF_STRING,IDM_TOOL_XAGENT,W(S_TOOL_XAGENT).c_str());
    AppendMenuW(m,MF_STRING,IDM_AUTHMGR,W(S_TOOL_AUTHPROFILE).c_str());
    AppendMenuW(m,MF_STRING,IDM_XSHELL_IMPORT,W(S_XSHELL_IMPORT).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_MASTER,W(S_TOOL_MASTERPASS).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_TOOL_SCHEDULE,W(S_TOOL_SCHEDULE).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_SYNC,W(S_TOOL_SYNC).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_TOOL_USERDATA,W(S_TOOL_USERDATA).c_str());
    { HMENU lm=CreatePopupMenu();
      AppendMenuW(lm,MF_STRING,IDM_LANG_ZH,W(S_LANG_ZH_NAME).c_str());
      AppendMenuW(lm,MF_STRING,IDM_LANG_EN,W(S_LANG_EN_NAME).c_str());
      AppendMenuW(m,MF_POPUP,(UINT_PTR)lm,W(S_TOOL_LANGUAGE).c_str()); }
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_OPTIONS,W(S_TOOL_OPTIONS).c_str());
    AppendTopMenu(mb,4,m,W(S_TOOLS));

    // ===== 窗口(W) — 新建文件传输/新建终端/新建垂直选项卡组 | 全部关闭
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_WIN_NEWXFER,W(S_WIN_NEWXFER).c_str());
    AppendMenuW(m,MF_STRING,IDM_WIN_NEWTERM,W(S_WIN_NEWTERM).c_str());
    AppendMenuW(m,MF_STRING,IDM_WIN_NEWTABGROUP,W(S_WIN_NEWTABGROUP).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_WIN_CLOSEALL,W(S_WIN_CLOSEALL).c_str());
    AppendTopMenu(mb,5,m,W(S_WINDOW));

    // ===== 帮助(H) — 帮助/帮助PDF/网页/技术支持/反馈 | 检查更新 | 注册许可证 | 关于
    m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_HELP_CONTENTS,W(S_HELP_CONTENTS).c_str());
    AppendMenuW(m,MF_STRING,IDM_HELP_PDF,W(S_HELP_PDF).c_str());
    AppendMenuW(m,MF_STRING,IDM_HELP_WEB,W(S_HELP_WEB).c_str());
    AppendMenuW(m,MF_STRING,IDM_HELP_SUPPORT,W(S_HELP_SUPPORT).c_str());
    AppendMenuW(m,MF_STRING,IDM_HELP_FEEDBACK,W(S_HELP_FEEDBACK).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_HELP_UPDATE,W(S_HELP_UPDATE).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_HELP_LICENSE,W(S_HELP_LICENSE).c_str());
    AppendMenuW(m,MF_STRING,IDM_ABOUT,W(S_ABOUT).c_str());
    AppendTopMenu(mb,6,m,W(S_HELP));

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
        // 队列：Xftp 原图 7 列（名称/状态/进度/大小/本地/方向/远程）+ 失败原因
        {g_queue,0,S_Q_FILE,160},{g_queue,1,S_Q_STATUS,70},{g_queue,2,S_Q_PROGRESS,90},
        {g_queue,3,S_Q_SIZE,70},{g_queue,4,S_Q_LOCALPATH,140},{g_queue,5,S_Q_DIR,40},
        {g_queue,6,S_Q_REMOTEPATH,140},{g_queue,7,S_Q_REASON,200},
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
    if(g_qHeader) InvalidateRect(g_qHeader,nullptr,TRUE);  // 自绘队列列头跟随语言切换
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
