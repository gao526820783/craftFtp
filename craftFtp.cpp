// craftFtp 8 - Xftp 8 风格 FTP/SFTP 客户端（界面 1:1 复刻）
// 纯 C++ / Win32 原生实现。无 Electron/WebView/JS/.NET/Qt。静态 CRT，占用极低。
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00   // Win10 API 级别：启用 GetDpiForWindow / WM_DPICHANGED
#endif
#ifndef _WIN32_IE
#define _WIN32_IE 0x0700   // F-03: SHCreateItemFromParsingName 需要 IE70+（缩略图 API）
#endif
#include <windows.h>
#include <commctrl.h>
#include <richedit.h>   // G-06: RichEdit 5.0 log page (CHARFORMAT2W / MSFTEDIT_CLASS)
#include <commdlg.h>
#include <shellapi.h>
#include <winsock2.h>
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <ws2tcpip.h>
#include <zlib.h>   // G-04: MODE Z (deflate) data-channel compression
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>   // F-03: IShellItemImageFactory 用于真实图像缩略图
#include <wincodec.h>   // F-03: WIC 精确缩略图（32/48px 可切换）
#include <imm.h>
#include <map>
#include <set>   // macdonald-06 同步比对用
#include <deque> // P-02: background thumbnail queue
#include <mutex> // B-03: g_knownHosts concurrent access guard
#include <algorithm>  // std::sort / std::count
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <memory>   // S-09: std::unique_ptr for per-tab connection objects
#include <ctime>
#include <utility>
#include <functional>
#pragma comment(lib,"ws2_32.lib")
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"advapi32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"windowscodecs.lib")   // F-03: WIC 缩略图

// Forward declarations: i18n.inc defines these later in the TU, but some
// early globals (g_localDir, local list) already need them. Must be `static`
// to match the definitions in i18n.inc (internal linkage).
static std::wstring utf8ToWide(const std::string& s);
static std::string wideToUtf8(const std::wstring& w);

enum {
  ID_SESSION_TITLE=2000,   // 左侧"站点管理器"标题栏（Xftp 风格）
  ID_SESSION_LIST=2001, ID_LOCAL_LIST, ID_REMOTE_LIST, ID_QUEUE_LIST,
  ID_LOG_EDIT, ID_LOCAL_PATH, ID_REMOTE_PATH,
  ID_BOTTOM_TAB,
  ID_SESSION_SEARCH,   // 会话管理器搜索框
  ID_SESSION_PROP,     // 会话属性 ListView
  ID_HINT_BAR=2010,    // Xftp 风格提示条（"要添加当前会话..."）
  IDC_SESSMAG=3006,    // 会话搜索框右侧放大镜按钮
  IDC_CONNECT=3001, IDC_DISCONNECT, IDC_UPLOAD, IDC_DOWNLOAD, IDC_NEWSESSION,
  IDC_QC_CONNECT=3101, IDC_QC_HOST, IDC_QC_USER, IDC_QC_PASS, IDC_QC_PROTO,
  IDC_QC_DEFSESS,       // S-07 快速连接栏"默认会话"下拉
  IDC_TABBAR=3050, IDC_TABBAR_R,   // 左面板 / 右面板 标签栏
  IDC_BROWSE=3201,          // 本地路径栏"浏览"按钮（选目录）
  IDC_LOCUP=3210, IDC_LOCREFRESH, IDC_REMUP, IDC_REMREFRESH, IDC_REMHIST,
  IDC_LOCDROP=3220, IDC_REMDROP,   // 路径栏下拉：本地=Explorer 快捷位置，远程=上级+同级
  IDC_LOCBACK=3230, IDC_LOCFWD,    // 本地路径栏 前进/后退（Xftp 同款）
  IDC_REMBACK, IDC_REMFWD,         // 远程路径栏 前进/后退
  IDM_UPLOAD=4001, IDM_DOWNLOAD, IDM_DELETE, IDM_RENAME, IDM_MKDIR, IDM_REFRESH,
  IDM_SETTINGS=4010, IDM_OPENLOCAL, IDM_BOOKMARK, IDM_EXIT=4020, IDM_ABOUT=4021,
  IDM_OPTIONS=4030, IDM_TRANSFER, IDM_SFTP, IDM_SOCKS, IDM_PREFERENCES,
  IDM_CUT=4050, IDM_COPY, IDM_PASTE, IDM_SELECTALL,
  IDM_CONNECTDLG=4054, IDM_DISCONNECT,
  IDM_SHOWHIDDEN=4058,
  IDM_NEWSESSION=4060, IDM_SESSIONS_TOGGLE, IDM_CASCADE, IDM_PROPERTIES,
  IDM_NAVSYNC=4065,   // I-10 同步浏览开关
  IDM_XFER_TOGGLE=4066, // L-07 显示/隐藏传输面板
  IDM_EDIT=4072, IDM_LANG_ZH=4070, IDM_LANG_EN,
  IDM_PARENT=4074,    // I-06 返回上级目录（Backspace）
  IDM_QUICKSEARCH=4180, // I-11 快速文件搜索
  IDM_CHMOD=4090,   // macdonald-07 改变文件权限
  IDM_EXEC=4092,    // macdonald-08 执行远程命令
  IDM_Q_PAUSE=4100, IDM_Q_RESUME, IDM_Q_CLEAR, IDM_Q_RETRY,  // macdonald-05 队列
  IDM_Q_MOVEUP=4104, IDM_Q_MOVEDOWN, IDM_Q_RATE, IDM_Q_SCHEDULE, IDM_Q_SCHEDCANCEL,  // I-14 传输调度
  IDM_Q_DLDIR=4111, IDM_Q_TASKSCHED,   // G-07 每任务：下载到... / 计划开始时间
  IDM_KEYWIZ=4110,  // macdonald-11 密钥管理
  IDM_FILTER=4120,  // macdonald-12 文件过滤
  IDM_MASTER=4160,  // macdonald-13 主密码
  IDM_SYNC=4170,    // macdonald-06 文件夹同步
  IDM_COMPARE=4171, // G-12 目录比较（对比高亮）
  IDM_SITE_CONNECT=4080, IDM_SITE_ADD, IDM_SITE_EDIT, IDM_SITE_DEL,   // 站点管理器右键菜单
  IDM_SITE_FAV=4085,      // macdonald-04 收藏/取消收藏
  IDM_BOOKMARK_CONN=4130, // macdonald-04 收藏夹一键连接（动态区间 4130..4149）
  IDM_BOOKMARK_MAX=20     // P2#30: 4130..4149 = 20 ids; keep both sides in sync
  ,IDM_SITE_OPENWIN=4150  // macdonald-09 在新建窗口打开会话（独立进程实例）
  ,IDM_SITE_SHORTCUT=4151 // S-07 创建桌面快捷方式
  ,IDM_THUMB_OFF=4190, IDM_THUMB_32, IDM_THUMB_48   // F-03 缩略图大小（0=关 1=32px 2=48px）
  ,IDM_AUTHMGR=4193    // S-03 认证配置管理（Authentication Profiles）
  ,IDM_HOSTKEY=4194    // S-06 主机密钥管理（Known Host Keys）
  ,IDM_SITE_FOLDERPROPS=4195  // S-02 文件夹属性（可继承的会话属性）
  ,IDM_XSHELL_IMPORT=4196     // F-08 导入 Xshell 会话
  ,IDM_SHELL_INSTALL=4197     // F-08 启用资源管理器右键上传
  ,IDM_SHELL_UNINSTALL=4198   // F-08 禁用资源管理器右键上传
  ,IDM_DIRSIZE=4199           // G-14 远程目录容量统计
  ,IDM_OPENWITH=4200          // G-10 打开方式子菜单根
  ,IDM_OPENWITH_BROWSE=4201   // G-10 浏览...（GetOpenFileName 选任意 exe）
  ,IDM_OPENWITH_APPS=4202     // G-10 常用程序动态区间 4202..4221
  ,IDM_SITE_COPY=4222         // G-09 复制会话
  ,IDM_FOLDER_RENAME=4223     // G-09 重命名文件夹
  // Xftp 8 主菜单树对齐（资源 133）。新增 ID 从 4240 起，避免与既有区间冲突。
  ,IDM_FILE_NEW=4240          // 文件→新建（远程会话）
  ,IDM_FILE_NEWLOCALTAB       // 文件→新建本地选项卡
  ,IDM_FILE_OPEN              // 文件→打开
  ,IDM_FILE_CLOSE             // 文件→关闭
  ,IDM_FILE_IMPORT            // 文件→导入会话
  ,IDM_FILE_EXPORT            // 文件→导出会话
  ,IDM_FILE_THIRDIMPORT       // 文件→第三方导入
  ,IDM_FILE_DEFAULTPROPS      // 文件→默认会话属性
  ,IDM_FILE_RECENT=4249       // 文件→最近的会话（子菜单根）
  ,IDM_EDIT_FIND=4260         // 编辑→搜索 Ctrl+F
  ,IDM_VIEW_TOOLBAR_MENU=4270 // 查看→工具栏（子菜单根）
  ,IDM_VIEW_MENUBAR           // 查看→工具栏→菜单栏
  ,IDM_VIEW_STDBAR            // 查看→工具栏→标准工具栏
  ,IDM_VIEW_QCBAR             // 查看→工具栏→显示"快速连接"栏
  ,IDM_VIEW_LINKBAR           // 查看→工具栏→链接栏
  ,IDM_VIEW_LOCKBAR           // 查看→工具栏→锁定工具栏
  ,IDM_VIEW_STATUSBAR=4276    // 查看→状态栏
  ,IDM_VIEW_THEME=4280        // 查看→主题（子菜单根）
  ,IDM_VIEW_BIGICON=4290      // 查看→大图标
  ,IDM_VIEW_ICON              // 查看→图标
  ,IDM_VIEW_LIST              // 查看→列表
  ,IDM_VIEW_DETAILS           // 查看→详细信息
  ,IDM_VIEW_ICONARRANGE=4295  // 查看→图标排列方式（子菜单根）
  ,IDM_CMD_RIGHT=4300         // 命令→向右传输
  ,IDM_CMD_LEFT               // 命令→向左传输
  ,IDM_CMD_XFERMODE=4303      // 命令→迁移类型（子菜单根）
  ,IDM_CMD_ASCII              // ASCII
  ,IDM_CMD_BINARY             // 二进制
  ,IDM_CMD_AUTO               // 自动
  ,IDM_CMD_NEW=4307           // 命令→新建（子菜单根）
  ,IDM_CMD_NEWFILE            // 新建文件
  ,IDM_CMD_FTPCMD=4310        // 命令→FTP Command
  ,IDM_TOOL_USERKEY=4320      // 工具→用户密钥管理者
  ,IDM_TOOL_XAGENT=4321       // 工具→Xagent（外部终端）
  ,IDM_TOOL_USERDATA=4322     // 工具→更改用户数据文件夹
  ,IDM_TOOL_SCHEDULE=4323     // 工具→传输预订
  ,IDM_WIN_NEWXFER=4330       // 窗口→新建文件传输
  ,IDM_WIN_NEWTERM            // 窗口→新建终端
  ,IDM_WIN_NEWTABGROUP        // 窗口→新建垂直选项卡组
  ,IDM_WIN_CLOSEALL           // 窗口→全部关闭
  ,IDM_HELP_CONTENTS=4340     // 帮助→帮助
  ,IDM_HELP_PDF               // 帮助→帮助PDF
  ,IDM_HELP_WEB               // 帮助→网页
  ,IDM_HELP_SUPPORT           // 帮助→技术支持
  ,IDM_HELP_FEEDBACK          // 帮助→反馈
  ,IDM_HELP_UPDATE            // 帮助→检查更新
  ,IDM_HELP_LICENSE           // 帮助→注册许可证
  ,IDM_ARRANGE_NAME=4350      // 查看→图标排列方式（依名/类型/大小/日期）
  ,IDM_ARRANGE_TYPE
  ,IDM_ARRANGE_SIZE
  ,IDM_ARRANGE_DATE
  // 右键菜单对齐（P0）。Xftp 资源 362/365/375/531/369/353。
  ,IDM_CTX_DOWNLOADDEF=4360   // 下载到默认文件夹
  ,IDM_CTX_OPEN=4361          // 打开
  ,IDM_CTX_NOTEPAD=4362       // 用记事本编辑
  ,IDM_CTX_COPYPATH=4363      // 复制路径
  ,IDM_CTX_ENQUEUE=4364       // 队列/添加到队列
  ,IDM_CTX_UPLOADALL=4365     // 上载全部远程会话
  ,IDM_CTX_NEWWIN=4366        // 在新窗口中打开
  ,IDM_CTX_OTHERPROG=4367     // 用其他程序打开
  ,IDM_CTX_OPENALL=4368       // 打开此文件夹中的全部会话
  ,IDM_CTX_OPENEXPLORER=4369  // 在资源管理器中打开文件夹
  ,IDM_CTX_COPYDIRPATH=4370   // 复制文件夹路径
  ,IDM_CTX_NEWSITE=4371       // 新建→会话
  ,IDM_CTX_NEWFOLDER=4372     // 新建→文件夹
  ,IDM_CTX_BOOKMARK=4373      // 书签子菜单根
  ,IDM_CTX_BOOKMARKMGR=4374   // 书签管理器
  ,IDM_CTX_ADDBOOKMARK=4375   // 添加书签
  ,IDM_CTX_EXPANDALL=4376     // 展开全部
  ,IDM_CTX_COLLAPSEALL=4377   // 全部收缩
  ,IDM_CTX_PROPANE=4378       // 显示属性窗格
  ,IDM_CTX_RECONNECT=4379     // 重新连接
  ,IDM_CTX_HIDEBAR=4380       // 隐藏会话栏
  ,IDM_CTX_TABNEWGROUP=4381   // 创建新的选项卡组
  ,IDM_CTX_TABNEXTGROUP=4382  // 移动到下一个选项卡组
  ,IDM_CTX_TABPREVGROUP=4383  // 移动到上一个选项卡组
  ,IDM_CTX_LOGTOGGLE=4384     // 切换日志窗口
  // 队列右键（资源 353）
  ,IDM_Q_NOWDOWN=4390         // 现在下载
  ,IDM_Q_PAUSEALL=4391        // 暂停全部传输
  ,IDM_Q_RESUMEALL=4392       // 继续全部传输
  ,IDM_Q_CANCEL=4393          // 取消转移
  ,IDM_Q_CANCELALL=4394       // 取消全部传输
  ,IDM_Q_DELDONE=4395         // 删除已完成的传输
  ,IDM_Q_RESTARTFAIL=4396     // 重新启动全部失败的传输
  ,IDM_Q_RETRANSFER=4397      // 再转移
  ,IDM_Q_STATUS=4398          // 传输状态
  ,IDM_Q_AFTER=4399           // 全部传输完成后执行操作（子菜单根）
  ,IDM_Q_AFTER_NONE=4400      // 不采取任何措施
  ,IDM_Q_AFTER_DISC=4401      // 断开
  ,IDM_Q_AFTER_LOGOFF=4402    // 注销
  ,IDM_Q_AFTER_SHUT=4403      // 关机
};

// V-04: diagnostics never write to a hard-coded absolute path. They go to
// %LOCALAPPDATA%\craftFtp\ and only when CRAFTFTP_DIAG=1, so a shipped build
// on a machine without D: never fails on file creation.
static std::string diagDir(){
    wchar_t wp[MAX_PATH]={0};
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",wp,MAX_PATH);
    std::wstring wd=(n>0&&n<MAX_PATH)?std::wstring(wp):std::wstring(L".");
    wd+=L"\\craftFtp";
    CreateDirectoryW(wd.c_str(),nullptr);
    // Local conversion: i18n.inc (wideToUtf8) is included later in this TU.
    int need=WideCharToMultiByte(CP_UTF8,0,wd.c_str(),(int)wd.size(),nullptr,0,nullptr,nullptr);
    std::string d(need,0);
    WideCharToMultiByte(CP_UTF8,0,wd.c_str(),(int)wd.size(),&d[0],need,nullptr,nullptr);
    return d;
}
static bool diagEnabled(){
    static int cached=-1;
    if(cached<0){ char v[8]={0}; GetEnvironmentVariableA("CRAFTFTP_DIAG",v,sizeof(v));
        cached=(v[0]=='1')?1:0; }
    return cached==1;
}
static FILE* diagOpen(const char* name,const char* mode){
    if(!diagEnabled()) return nullptr;
    std::string p=diagDir()+"\\"+name;
    return fopen(p.c_str(),mode);
}
// P1#23: set or clear an environment variable for child processes.
static void setenv_local(const char* name, const char* value){
    if(value) SetEnvironmentVariableA(name,value);
    else SetEnvironmentVariableA(name,nullptr);
}
static void dbgLine(const char* where, const std::string& m){
    // P-13: keep the debug log handle open instead of fopen/fclose per line.
    // stdio buffers the writes; we flush at most once per second.
    static FILE* f=nullptr;
    if(!f) f=diagOpen("craftFtp_debug.log","a");
    if(!f) return;
    SYSTEMTIME st; GetLocalTime(&st);
    fprintf(f, "[%02d:%02d:%02d.%03d] %s: %s\n",
            st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, where, m.c_str());
    static DWORD lastFlush=0; DWORD now=GetTickCount();
    if(now-lastFlush>=1000 || lastFlush==0){ fflush(f); lastFlush=now; }
}

static const int WM_APP_LOG=WM_APP+1, WM_APP_LISTING=WM_APP+2, WM_APP_XFER=WM_APP+3, WM_APP_DONE=WM_APP+4, WM_APP_QPROG=WM_APP+5, WM_APP_QSTATE=WM_APP+6;
static const int WM_APP_EDIT_UPLOAD=WM_APP+7, WM_APP_EDIT_DONE=WM_APP+8;  // Direct Edit (macdonald-01)
static const int WM_APP_CFLRES=WM_APP+9;   // T-08: UI answers a worker's overwrite prompt
static const int WM_APP_ADDDL=WM_APP+10;   // I-07: worker -> UI "add one download task"
static const int WM_APP_EXEC=WM_APP+11;    // F-09: exec-dialog thread -> UI result
static const int WM_APP_ASSETS=WM_APP+12;  // worker -> UI: enumerated JumpServer assets
static const int WM_APP_HOSTKEY=WM_APP+12; // S-06: worker -> UI "verify unknown host key"
static const int WM_APP_SYNC_PLAN=WM_APP+18; // F-05: sync scan thread -> UI "plan ready"
static const int WM_APP_AUTORUN=WM_APP+17; // WM_CREATE 就绪后触发命令行自动连接（绕过 WM_CREATE SEH 中断）
static const int WM_APP_DIRSIZE=WM_APP+13; // G-14: worker -> UI "remote dir size result"
static const int WM_APP_SEARCH=WM_APP+14;  // G-05: worker -> UI "recursive search results"
static const int WM_APP_THUMB=WM_APP+15;   // P-02: background thumbnail -> UI "thumb ready"
static const int WM_APP_EXEC_CHUNK=WM_APP+16;  // G-03: exec worker -> UI "real-time output chunk" (stdout/stderr)
static const int WM_APP_AUTOUPLOAD=WM_APP+19;  // M-: worker -> UI "run scripted auto upload" (queueAdd is UI-thread)
static const int WM_APP_DIRSCAN=WM_APP+20;     // directory scan finished; WPARAM=task id, LPARAM=ok
static const int WM_APP_AUTOFAIL=WM_APP+21;    // scripted connect failed; exit with code 1
static const int WM_APP_CONNFAIL=WM_APP+22;    // connect failed; LPARAM = heap std::string reason
static bool g_listRefreshPending=false;  // P-: coalesce post-transfer full re-lists

// G-06: log severity levels (colour-coded in the RichEdit log page).
enum { LOG_INFO=0, LOG_WARN=1, LOG_ERROR=2 };

// Transfer queue columns. Xftp 8 实测（1100px 窗口 1:1 原图，队列区放大）：
// 名称/状态/进度/大小/本地路径/<-->/远程路径，共 7 列，远程路径后就是空白，
// 没有速度/估计剩余/经过时间。旧文档写的 10 列是错的，照图改为 7 列。
// 第 8 列「失败原因」是本项目追加的：Xftp 只在状态列显示「出错」，看不到原因。
enum { QCOL_NAME=0, QCOL_STATUS, QCOL_PROGRESS, QCOL_SIZE,
       QCOL_LOCAL, QCOL_DIR, QCOL_REMOTE, QCOL_REASON, QCOL_COUNT };
// Xftp 8 列结构对齐：FileInfo 增加 perms(权限串) / owner(所有者) 字段。
// 本地面板不填这两项（保持空），远程面板在 SFTP/FTP 列表解析时填充。
// Xftp 远程面板 6 列：名称 / 大小 / 类型 / 修改时间 / 属性 / 所有者,权限
struct FileInfo {
    std::string name; unsigned long long size; bool isDir; std::string date;
    std::string parentPath; unsigned long long mtime=0; bool isLink=false;
    std::string perms;   // 八进制/符号权限串，如 "644" 或 "drwxr-xr-x"
    std::string owner;   // 所有者:组，如 "0/0" 或 "test/test"
};

// ---- JumpServer asset picker (方案 B) --------------------------------------
// A bastion's SFTP root exposes virtual folders (Favorite / Default) whose
// children are the real servers. We enumerate them once on the worker thread
// after connect into g_assetServers, then the address-bar drop lists them and
// the last-entered asset is remembered per host+user in sessions.ini [assets].
struct AssetEntry { std::string group; std::string name; std::string path; };
static std::vector<AssetEntry> g_assetServers;      // written by worker, swapped on UI thread
static std::string g_assetOwner;                    // "host:user" this enumeration belongs to
static std::string assetKey(const std::string& host,const std::string& user){
    // ini keys cannot reliably contain ':' / '\\' / '['; encode to safe chars.
    std::string k; k.reserve(host.size()+user.size()+1);
    for(char c:host) k+= (c==':'||c=='\\'||c=='/'||c=='='||c=='['||c==']')?'_':c;
    k+='@';
    for(char c:user) k+= (c==':'||c=='\\'||c=='/'||c=='='||c=='['||c==']')?'_':c;
    return k;
}

// ---- P0#5 远端文件名安全过滤 ----
// Filter any byte that is not safe as a local Windows filename component:
//   * path separators (\  /)          -> prevent directory traversal
//   * Windows-reserved ( :  *  ?  "  <  >  |)
//   * NUL, DEL, and control chars (< 0x20)
// All are replaced with '_'. Trailing dots and spaces are stripped (Windows
// explorer refuses to create such entries). The caller still drops "." / ".."
// and empty entries; this function returns "_" for those as a final safety net.
static std::string sanitizeFilename(const std::string& in){
    std::string out; out.reserve(in.size());
    for (unsigned char uc : in) {
        if (uc == '\\' || uc == '/' || uc == ':' || uc == '*' || uc == '?' ||
            uc == '"' || uc == '<' || uc == '>' || uc == '|' || uc < 0x20 || uc == 0x7F) {
            out.push_back('_');
        } else {
            out.push_back((char)uc);
        }
    }
    while (!out.empty() && (out.back() == '.' || out.back() == ' ')) out.pop_back();
    if (out.empty() || out == "." || out == "..") out = "_";
    return out;
}

// ---- S-09 多标签 / 标签组 ----
// Each in-window tab owns an independent connection (Ftp/Sftp), its own remote
// path/list, local path/list and connection parameters. The "active" tab's
// members are aliased by the macros below (g_ftp, g_sftp, g_host ...), so the
// rest of the code base keeps working unchanged; switching tabs only swaps which
// tab the macros resolve to. Ftp/Sftp are forward-declared here; their full
// types (and the per-tab instances) are materialised when their headers are
// included further down.
struct Ftp; struct Sftp; struct Webdav;  // fwd (full types from their headers)
static HANDLE g_qMutex=nullptr; // queue/task/tab lifetime lock (defined before tab helpers)
struct TabCtx {
    const unsigned long long id=0;       // stable identity across reorder/close
    unsigned long long connGeneration=0; // increment on every (re)connect attempt
    std::string name;                    // tab title (session name)
    int group=0;                         // tab group id (0 = none)
    // Xftp-style dual pane docking: a tab is docked to the left (0) or right (1)
    // panel and can be dragged across. A "local desktop" tab has isLocal=true and
    // always renders its local side; remote tabs render their remote side.
    int pane=1;                          // 0 = left panel, 1 = right panel
    bool isLocal=false;                  // true = local desktop tab (never connects)
    // connection parameters / state
    std::string host, user, pass; int port=21; std::string proto="FTP";
    bool useSftp=false;
    bool useWebdav=false;                // G-13: tab is a WebDAV connection
    std::string remoteDir="/", localDir;
    std::vector<FileInfo> remoteList, localList;
    // independent connection objects (owned per tab)
    std::unique_ptr<Ftp> ftp;
    std::unique_ptr<Sftp> sftp;
    std::unique_ptr<Webdav> webdav;      // G-13
    // B-11: per-session SFTP auth/jump config. These are a snapshot taken at
    // connect time (session value wins, else the global default g_cfg*). Each
    // tab keeps its own so switching tabs cannot leak another tab's key/jump
    // host into the current connection.
    std::string keyPath, certPath, pkcs11Path, jumpHost, jumpUser, jumpPass;
    int useKey=0, usePkcs11=0, jumpPort=22;
    // B-11: per-tab SOCKS proxy snapshot (global default copied in at connect).
    int socksVer=0, socksPort=1080;
    std::string socksAddr, socksUser, socksPass, socksExclude;
    bool authInit=false;   // B-11: true once a connect source set the auth snapshot
    // H-06: number of worker threads currently bound to this tab. g_workerTab is
    // thread_local, so the UI thread cannot read a worker's binding directly;
    // this atomic count is what tabClose() must check before erasing a tab.
    volatile LONG busyWorkers=0;
    explicit TabCtx(unsigned long long tid):id(tid){}
};
static unsigned long long g_nextTabId=1;
// H-06: elements are held by pointer so a TabCtx never moves. Workers keep a
// TabCtx& (and tabSwitch caches &t.useSftp) across statements, so a plain
// std::vector<TabCtx> made every push_back/insert reallocate the whole array
// and leave those references dangling. Moving the pointers never moves the
// object, so growing or shrinking the tab list is safe while a transfer runs.
static std::vector<std::unique_ptr<TabCtx>> g_tabs;
static int g_activeTab=0;
// Xftp dual-pane: which tab each panel shows. -1 = panel empty (e.g. right pane
// before any connection). The left pane defaults to the local desktop tab (0);
// the right pane is empty until a connection is opened. g_activeTab tracks the
// focused panel's tab and keeps driving the connection/transfer aliases.
static int g_leftPaneTab=0;
static int g_rightPaneTab=-1;
static int g_focusPane=0;                 // 0 = left, 1 = right (focused panel)
static volatile LONG g_tabVersion=0;    // S-09: bumped by every tabSwitch; lets the worker detect a concurrent UI tab switch
// H-06: thread-local, NOT a shared global. A plain global let concurrent pool
// threads overwrite each other's binding, so curCtx() resolved to another
// tab's server/credentials mid-transfer.
static thread_local unsigned long long g_workerTabId=0; // stable TabCtx::id for this thread
static thread_local TabCtx* g_workerCtx=nullptr;        // valid while busyWorkers is held
// Legacy index adapter: only valid while the worker holds a busy reference.
static thread_local int g_workerTab=-1;
static thread_local bool g_inWorkerThread=false;  // S-09: set by the worker entry; makes macros resolve to g_workerTab
static std::string g_defaultLocalDir=[](){ wchar_t wp[MAX_PATH]; if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_DESKTOPDIRECTORY,nullptr,0,wp))) return wideToUtf8(wp); return std::string("C:\\"); }();
// S-09: thread-aware active context. The UI thread always reads g_activeTab (its
// own display state); the worker thread reads g_workerTab (the tab it is running
// an op for). This keeps the worker's per-op binding from corrupting what the UI
// thread sees through the g_* macros.
static int tabIndexById(unsigned long long id){
    if(!id) return -1;
    for(size_t i=0;i<g_tabs.size();++i) if(g_tabs[i]->id==id) return (int)i;
    return -1;
}
static TabCtx& curCtx(){
    static TabCtx fallback(0);
    if(g_tabs.empty()) return fallback;
    int t=-1;
    if(g_inWorkerThread && g_workerCtx) return *g_workerCtx;
    else if(!g_inWorkerThread) t=g_activeTab;
    if(t<0) t=g_activeTab;
    if(t<0||t>=(int)g_tabs.size()) t=0;
    return *g_tabs[t];
}
// H-06/H-10: atomic per-tab worker count. The UI thread uses this to decide
// whether a tab can be closed. IDs, not mutable indices, identify the holder.
static bool tabBusyEnter(unsigned long long id){
    // g_qMutex is recursive; the control worker may already hold it. The UI
    // tabClose() path uses the same lock when checking busyWorkers and erasing
    // the TabCtx, so lookup+increment must be atomic as well.
    WaitForSingleObject(g_qMutex,INFINITE);
    int idx=tabIndexById(id);
    if(idx<0){ ReleaseMutex(g_qMutex); return false; }
    InterlockedIncrement(&g_tabs[idx]->busyWorkers);
    g_workerTabId=id; g_workerTab=idx; g_workerCtx=g_tabs[idx].get();
    ReleaseMutex(g_qMutex);
    return true;
}
static void tabBusyLeave(unsigned long long id){
    TabCtx* old=g_workerCtx;
    if(old && old->id==id && old->busyWorkers>0)
        InterlockedDecrement(&old->busyWorkers);
    g_workerTabId=0; g_workerTab=-1; g_workerCtx=nullptr;
}
// Secondary reference for FXP source tab; does not change the thread's primary ctx.
struct TabBusyRef {
    TabCtx* ctx=nullptr;
    bool acquire(unsigned long long id){
        release();
        if(!id) return false;
        WaitForSingleObject(g_qMutex,INFINITE);
        int idx=tabIndexById(id);
        if(idx>=0){ ctx=g_tabs[idx].get(); InterlockedIncrement(&ctx->busyWorkers); }
        ReleaseMutex(g_qMutex);
        return ctx!=nullptr;
    }
    void release(){
        if(ctx){ if(ctx->busyWorkers>0) InterlockedDecrement(&ctx->busyWorkers); ctx=nullptr; }
    }
    ~TabBusyRef(){ release(); }
};
static unsigned long long currentTabId(){
    if(g_inWorkerThread && g_workerTabId) return g_workerTabId;
    if(g_activeTab>=0 && g_activeTab<(int)g_tabs.size()) return g_tabs[g_activeTab]->id;
    return 0;
}
static Ftp* curFtp(){ if(g_inWorkerThread && g_workerCtx && g_workerCtx->ftp) return g_workerCtx->ftp.get(); return curCtx().ftp.get(); }
static Sftp* curSftp(){ if(g_inWorkerThread && g_workerCtx && g_workerCtx->sftp) return g_workerCtx->sftp.get(); return curCtx().sftp.get(); }
static Webdav* curWebdav(){ if(g_inWorkerThread && g_workerCtx && g_workerCtx->webdav) return g_workerCtx->webdav.get(); return curCtx().webdav.get(); }   // G-13
#define g_webdav (*curWebdav())
// Active-tab aliases (values are references, so `g_host = x` and `g_host.foo`
// both work without touching the ~100 existing call sites).
#define g_host      (curCtx().host)
#define g_user      (curCtx().user)
#define g_pass      (curCtx().pass)
#define g_port      (curCtx().port)
#define g_proto     (curCtx().proto)
#define g_remoteDir (curCtx().remoteDir)
#define g_localDir  (curCtx().localDir)
#define g_remoteList (curCtx().remoteList)
#define g_localList  (curCtx().localList)
// B-11: per-tab SOCKS proxy snapshot. The connection engines (socks.inc /
// ftpengine.inc / sftp.inc) read these through the active context, so a
// session-level proxy override never leaks across tabs. The global defaults
// live in g_cfgSocks* and are copied in at connect time.
#define g_socksVer     (curCtx().socksVer)
#define g_socksPort    (curCtx().socksPort)
#define g_socksAddr    (curCtx().socksAddr)
#define g_socksUser    (curCtx().socksUser)
#define g_socksPass    (curCtx().socksPass)
#define g_socksExclude (curCtx().socksExclude)
static int g_remoteEnc=0;              // 0=UTF-8 1=GBK 2=Shift-JIS (remote charset)
static int g_xferMode=0;               // 0=Binary 1=ASCII
static int g_modeZ=0;                  // G-04: 1=negotiate MODE Z (zlib) for data
static int g_overwritePolicy=0;        // 0=Ask 1=Overwrite 2=Skip 3=Rename
static int g_maxConcurrent=1;          // concurrent transfers
// ============ TEMP TEST HOOK: dir-download retry regression ============
// Remove this block together with the WM_TIMER / runDownload / i12 hooks.
// Enable with: CRAFTFTP_TEST_DIRRETRY=1 CRAFTFTP_TEST_RDIR=<remote dir>
//              CRAFTFTP_TEST_LDIR=<local dir>
// After connecting it starts a recursive download, fails the first child on
// purpose, then calls the real retryFailedTasks() once every row is terminal,
// and closes the app with exit code 0 (directory finished) or 2 (stuck/failed).
static bool  g_testDirRetry=false;
static int   g_testDirRetryRound=0;
static int   g_testDirRetryTaskId=0;
static int   g_testDirRetryTicks=0;
static volatile LONG g_testDirRetryInject=0;
static const WPARAM kTestDirRetryTimer=9;
static void testDirRetryStart(HWND h,int port);
static void testDirRetryTick(HWND h);
static void retryFailedTasks(HWND hwnd);   // defined in interact.inc
// =======================================================================
static int g_pasvMode=1;               // 1=PASV 0=PORT (active)
// --- Options / Preferences / Transfer / SOCKS / SFTP settings (Xftp-style) ---
static int g_showHidden=0, g_preserveTs=0, g_confirmDel=1, g_restoreSess=0;
static int g_logToFile=0, g_logLevel=1;           // log: 0=none 1=basic 2=verbose
static int g_resume=1, g_keepAlive=1, g_keepAliveSec=30;
// I-15: transfer-complete / transfer-failed notification beep (Xftp Windows notifications)
static int g_soundDone=0, g_soundError=1;
// F-01: optional external editor executable for Direct Edit. Empty = use the
// system default association (ShellExecute "open"). A full path (or bare exe
// name) here is launched instead so the user can pin e.g. notepad++.exe.
static std::string g_editorPath;
// L-09: 主题选择（0=浅色 1=深色）。自绘控件读取 ThemeCol() 取当前主题颜色。
static int g_theme=0;
// 拖拽改变窗口大小时，WM_SIZE 会每几像素来一次。doLayout() 里有大量
// MoveWindow(...,TRUE)，逐条重绘子控件非常卡。拖动期间节流到 ~25fps，
// 松手（WM_EXITSIZEMOVE）再做一次完整布局。
static bool g_inResizeMove=false;
// F-03: 图像缩略图预览。0=关闭 1=32px 2=48px。开启时图片文件在图标列显示
// Shell 缩略图（IShellItemImageFactory），其余文件仍用类型小图标。
static int g_thumbSize=0;
// 主题色板：浅色（默认，Xftp 观感）与深色两套。集中定义，自绘控件统一引用，
// 避免硬编码 RGB 散落各处（V-05 精神）。切换后 InvalidateRect 全窗重绘。
struct ThemePal {
    COLORREF bg;          // 窗口/面板底色
    COLORREF panelBg;     // 会话树/属性表/队列底色
    COLORREF listBg;      // 文件列表底色
    COLORREF listAlt;     // 文件列表交替行色
    COLORREF listSel;     // 文件列表选中行色
    COLORREF text;        // 主文字
    COLORREF textDim;     // 次要文字
    COLORREF tabSel;      // 底部标签选中底
    COLORREF tabSelText;  // 底部标签选中文字
    COLORREF tabBg;       // 底部标签未选中底
    COLORREF tabText;     // 底部标签未选中文字
    COLORREF accent;      // 强调蓝
    COLORREF sep;         // 分隔线
    COLORREF menuBg;      // 下拉菜单底色（本地下拉 owner-draw）
    COLORREF addrBand;    // 地址栏底色带（Xftp：地址栏独立底色，与上下区分）
    COLORREF listHover;   // 文件列表悬停行底色（Xftp 实测 #EBF4FE）
    COLORREF hintBg;      // 提示条底色（Xftp #F0F0F0）
    COLORREF statusBand;  // 状态栏连接色带（已连接 #037376）
    COLORREF statusBandOff; // 状态栏连接色带（未连接 #8B8B8B）
    COLORREF qHeader;     // 队列列头底色（Xftp #E5E8EF）
    COLORREF qHeaderLine; // 队列列头底边框（Xftp #D3DCE6）
    COLORREF qHeaderSep;  // 队列列头列间竖线（Xftp 有清晰分隔线，可据此拖拽调列宽）
};
static const ThemePal kThemeLight = {
    RGB(240,240,240), RGB(252,252,252), RGB(255,255,255), RGB(246,248,252),
    RGB(205,232,255), RGB(30,30,30), RGB(122,122,122),
    RGB(70,167,237), RGB(255,255,255), RGB(240,240,240), RGB(122,122,122),
    RGB(70,167,237), RGB(160,166,170), RGB(240,240,240), RGB(240,240,240),
    RGB(235,244,254), RGB(240,240,240), RGB(3,115,118), RGB(139,139,139),
    RGB(229,232,239), RGB(211,220,230), RGB(184,190,200) };
static const ThemePal kThemeDark = {
    RGB(38,38,38), RGB(30,30,30), RGB(28,28,28), RGB(34,34,34),
    RGB(55,85,120), RGB(220,220,220), RGB(150,150,150),
    RGB(33,118,214), RGB(255,255,255), RGB(38,38,38), RGB(200,200,200),
    RGB(33,118,214), RGB(70,70,70), RGB(38,38,38), RGB(44,44,44),
    RGB(48,56,66), RGB(38,38,38), RGB(3,115,118), RGB(90,90,90),
    RGB(52,58,66), RGB(70,78,88), RGB(96,104,114) };
static const ThemePal& ThemeCol(){ return g_theme==1?kThemeDark:kThemeLight; }
// L-09: 主题化系统控件（Edit/Static/ComboBox/TreeView/ListBox）的背景刷。
// 系统要求 WM_CTLCOLOR* 返回的刷子在控件重绘期间持续有效，因此缓存到全局，
// 主题切换时统一重建（避免每帧新建导致 GDI 泄漏）。
static HBRUSH g_themeBrushBg=nullptr, g_themeBrushEdit=nullptr, g_themeBrushList=nullptr;
static void rebuildThemeBrushes(){
    if(g_themeBrushBg){ DeleteObject(g_themeBrushBg); g_themeBrushBg=nullptr; }
    if(g_themeBrushEdit){ DeleteObject(g_themeBrushEdit); g_themeBrushEdit=nullptr; }
    if(g_themeBrushList){ DeleteObject(g_themeBrushList); g_themeBrushList=nullptr; }
    const ThemePal& th=ThemeCol();
    g_themeBrushBg=CreateSolidBrush(th.bg);
    g_themeBrushEdit=CreateSolidBrush(th.listBg);
    g_themeBrushList=CreateSolidBrush(th.panelBg);
}
// B-11: SOCKS proxy GLOBAL DEFAULTS (settings dialog + settings.ini). The
// per-tab snapshots live in TabCtx (socksVer/socksAddr/...); sessionConnect
// copies these in before a connect. SOCKS is a global transfer setting but
// keeping a per-tab snapshot means a future session-level override cannot leak
// across tabs either.
static int g_cfgSocksVer=0;                       // 0=none 1=SOCKS4 2=SOCKS5 3=HTTP CONNECT
static std::string g_cfgSocksAddr, g_cfgSocksUser, g_cfgSocksPass; static int g_cfgSocksPort=1080;
// P-13: the raw stored value of the SOCKS password (ciphertext). Kept so a lazy
// resolve works before the master vault is unlocked.
static std::string g_cfgSocksPassStored;
static std::string mpDecryptField(const std::string& stored);   // defined later
static std::string socksPassResolved(){
    if(!g_cfgSocksPass.empty()) return g_cfgSocksPass;
    return g_cfgSocksPassStored.empty()?std::string():mpDecryptField(g_cfgSocksPassStored);
}
// T-11: proxy exclusion list (comma/semicolon separated). Hosts matching are
// dialed directly, bypassing the proxy. Empty = no exclusions.
static std::string g_cfgSocksExclude;
// B-11: SFTP auth/jump GLOBAL DEFAULTS (settings dialog + settings.ini). The
// per-tab snapshots live in TabCtx (keyPath/useKey/...); sessionConnect copies
// these defaults in before applying session-specific overrides. Keeping the
// defaults separate from the per-tab values is what stops tab A's key/jump
// config from leaking into tab B.
static int g_cfgCipher=0, g_cfgSftpCompress=0, g_cfgUseKey=0; static std::string g_cfgKeyPath;
// S-04: PKCS#11 token 认证。模块路径与启用开关持久化；libssh2 无内置 PKCS#11，
// 认证时若启用则回退现有密钥/密码并记录说明（详见 sftpAuth）。
static int g_cfgUsePkcs11=0; static std::string g_cfgPkcs11Path;
// S-05: OpenSSH CA user certificate file (e.g. id_ed25519-cert.pub).
// When set, sftpAuth passes it as the public-key/certificate file and
// g_cfgKeyPath as the matching private key (libssh2 supports cert-v01 auth).
static std::string g_cfgCertPath;
// macdonald-15 跳转主机代理 (ProxyJump)：经跳板机转发 SFTP/SSH 连接。空串=不启用。
static std::string g_cfgJumpUser, g_cfgJumpHost; static int g_cfgJumpPort=22;
// S-06: known SSH host keys, keyed by "host:port|keytype" -> SHA256 base64 fp.
// BUG-34: the "|keytype" suffix keeps rsa/ecdsa/ed25519 keys of the same host
// separate, so negotiating a different algorithm is not a false MITM alarm.
// Legacy "host:port" keys (no suffix) are still accepted and migrated on match.
// Populated from sessions.ini [hostkeys]; used for first-connect verification.
// B-03: g_knownHosts is accessed from worker threads (sftpCheckHostKey find/
// insert) and the UI thread (host-key manager dialog list/delete). A std::map
// is not safe for concurrent read/write, so every access goes through
// g_knownHostsMu.
static std::map<std::string,std::string> g_knownHosts;
static std::mutex g_knownHostsMu;
static HWND g_mainHwnd=nullptr;
// ---- Direct Edit (macdonald-01) ----
struct EditSession {
    bool active=false;
    std::string remotePath;    // full remote path being edited
    std::string localTmp;      // local temp file path
    std::string fileName;      // display name
    FILETIME downloadTime{};   // mtime captured after download, before editor opens
    DWORD editPid=0;           // editor process id (for WaitForSingleObject)
};
static EditSession g_edit;
static int g_editTaskId=-1;   // queue task id for the edit download
// G-10: Open With — a remote file is downloaded to a temp path first; when the
// download task reaches XS_DONE, WM_APP_QSTATE launches the chosen program.
static struct { bool active=false; int taskId=0; std::string tmp; std::string exe; std::string name; } g_openWith;
// G-09: session-tree drag-and-drop state (moving a session into a folder).
static bool g_siteDragActive=false;
static int  g_siteDragSession=-1;      // session index being dragged
static HTREEITEM g_siteDropTarget=nullptr;   // folder currently highlighted
static HWND g_sess,g_locList,g_remList,g_queue,g_log,g_locPath,g_remPath,g_status;
static HWND g_btnBrowse;   // 本地"浏览"按钮
static bool g_browseHover=false, g_browseDown=false;  // 浏览按钮独立 hover/按下状态
static HWND g_sessTitle=nullptr;
static HWND g_sessSearch=nullptr;   // 会话搜索框
static HWND g_sessProp=nullptr;     // 会话属性 ListView（左侧底部）
static HWND g_sessPropCtl=nullptr;   // L-02 会话属性表（定义见 sessions_ui.inc）
static HWND g_sessSearchCtl=nullptr; // L-02 会话搜索框
static HWND g_toolbar=nullptr;
static HWND g_tbBtn[6]={0,0,0,0,0,0};  // New Connect Disconnect Upload Download Settings
static HICON g_tbIcon[6]={0,0,0,0,0,0}; // 工具栏按钮图标 (16x16, 与 g_tbBtn 同序)
// Owner-draw 扁平工具栏状态：hover 与按下，用于 WM_DRAWITEM 自绘无边框按钮。
// 索引 0-4 = 工具栏按钮；索引 5 = 快速连接按钮（复用同一套自绘基础设施）。
static bool g_tbHover[7]={false,false,false,false,false,false,false};
static bool g_tbDown[7]={false,false,false,false,false,false,false};
// Quick-connect bar (Xftp-style inline row under the toolbar): host/user/pass/
// protocol + Connect. Holds the same HWND lifetime as the toolbar buttons.
static HWND g_qcHost,g_qcUser,g_qcPass,g_qcProto,g_qcBtn;
static HWND g_qcDefSess=nullptr;   // S-07 默认会话下拉（快速连接栏）
// Bottom panel is a TabControl with two pages: 传输(queue list) / 日志(log edit).
// Both children are siblings of the tab; only the active page is shown.
// L-04: bottom tabs can be closed (×), re-opened (context menu) and re-ordered
// by dragging. Content IDs are stable: 0=queue, 1=log. g_botTabOrder holds the
// display order of *visible* content IDs; g_botTabOn tracks whether a content
// page is currently open (closed tabs stay in g_botTabOn=false until restored).
static HWND g_botTab; static int g_botPage=0;
static HWND g_queueTopLine=nullptr;   // 队列上沿 1px #A0A6AA 分隔线（盖在 TabControl 之上）
static LRESULT CALLBACK QueueLineProc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_PAINT){
        PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
        RECT rc; GetClientRect(h,&rc);
        HBRUSH b=CreateSolidBrush(RGB(0xA0,0xA6,0xAA));
        FillRect(dc,&rc,b); DeleteObject(b);
        EndPaint(h,&ps); return 0;
    }
    if(m==WM_ERASEBKGND) return 1;
    return DefWindowProcW(h,m,wp,lp);
}
static HWND g_qHeader=nullptr;   // 队列列头（自绘 24px #E5E8EF 带，Xftp 实测）
// 文件列表 hover 行（Xftp 1:1：悬停行底 #F0F0F0，选中行底 #CDE8FF）.
// 每个列表单独记录，-1 = 没有悬停行。
static int g_locHoverRow=-1, g_remHoverRow=-1;
static bool g_listTracking=false;   // MOUSELEAVE 是否已注册
static int  g_botTabOrder[2]={0,1};     // display position -> content ID
static bool g_botTabOn[2]={true,true};  // content ID -> open?
static int  g_tabDragFrom=-1;           // content ID being dragged, -1=none
static bool g_tabDragging=false;
static bool g_tabArmed=false;           // press on a tab, not yet past threshold
static int  g_tabPressIdx=-1;           // content ID pressed
static bool g_tabPressClose=false;      // press was on the × button
static POINT g_tabDragPt{0,0};
static const int kTabDragThresh=5;
// 全局 UI 字体：Segoe UI，让整体观感贴近 Xftp（默认 DEFAULT_GUI_FONT 是宋体，又小又糊）。
static HFONT g_hFont=nullptr; static int g_fontH=16;
static HFONT g_hTabFont=nullptr;   // 标签栏字体：Xftp 实测 12px em（正文 11px）
// 快速连接框 placeholder 专用字体：灰度抗锯齿。ClearType 字体在自绘灰字上
// 会沿字形边缘产生红/蓝子像素彩边（用户截图确认），Xftp 原图是纯灰字。
static HFONT g_hPlaceholderFont=nullptr;
// V-07: Per-Monitor DPI 状态。g_dpi 为当前监视器 DPI（96/120/144...），
// g_dpiScale 用于把 96dpi 基准的固定像素布局缩放到实际 DPI。初始 96，
// 由 WM_DPICHANGED（或创建时 GetDpiForWindow）更新。
static UINT g_dpi=96;
static float g_dpiScale=1.0f;
// 96dpi 基准像素 -> 当前 DPI 像素（四舍五入，最小 1）。
static int DPI(int px){ int v=(int)(px*g_dpiScale+0.5f); return v<1?1:v; }
// G-08: persisted column widths (in 96-dpi logical pixels). g_colW[list][i]==0
// means "use the built-in default" (g_colWDef). Saved on HDN_ENDTRACK, restored
// in loadAppSettings and applied by RefreshAllHeaders / the initial layout.
// List index: 0=local pane, 1=remote pane, 2=transfer queue, 3=session-prop table.
enum { CLW_LOC=0, CLW_REM, CLW_QUEUE, CLW_SESS, CLW_LIST_COUNT };
static const int g_colWDef[CLW_LIST_COUNT][12] = {
    {200,90,62,188,0,0,0,0,0,0,0,0},              // 本地面板 4 列
    {120,70,50,125,90,130,0,0,0,0,0,0},           // 远程面板 6 列（Xftp 对齐）
    {180,75,90,75,150,56,150,200,0,0,0,0},         // 队列 8 列（Xftp 原图 7 列 + 失败原因）
    {60,130,0,0,0,0,0,0,0,0,0,0}
};
static const int g_colWCount[CLW_LIST_COUNT] = {4,6,8,2};   // 队列 = Xftp 原图 7 列 + 失败原因
static int g_colW[CLW_LIST_COUNT][12];   // 0 => default
static HWND g_colWList[CLW_LIST_COUNT]; // pane HWNDs, set by layout_ui.inc

// ---- Xftp 同款 前进/后退 历史（本地/远程各一组栈）----
// 定义在 layout_ui.inc 之前：AddrBtnProc 画前进/后退箭头时需要 can*Back/Fwd()。
static std::vector<std::string> g_locBack, g_locFwd;
static std::vector<std::string> g_remBack, g_remFwd;
static bool canLocBack(){ return !g_locBack.empty(); }
static bool canLocFwd(){ return !g_locFwd.empty(); }
static bool canRemBack(){ return !g_remBack.empty(); }
static bool canRemFwd(){ return !g_remFwd.empty(); }
static void navLocalDirect(HWND hwnd, const std::string& target);
static void navRemoteDirect(HWND hwnd, const std::string& target);
static void goLocalBack(HWND hwnd);
static void goLocalFwd(HWND hwnd);
static void goRemBack(HWND hwnd);
static void goRemFwd(HWND hwnd);
// 下拉菜单目标宽度（= 路径框宽度），供 owner-draw WM_MEASUREITEM 使用
static int g_dropTargetW = 0;

// ---- Xftp 地址栏底色带 ----
// 地址栏有一条贯穿的浅灰带，让地址栏与上方标签行、下方白色表头区分开。
// 矩形由 layout_ui.inc 计算写入，主窗口 WM_ERASEBKGND 据此填 addrBand 底色。
static RECT g_addrBandRect = {0,0,0,0};   // 当前实际绘制的地址栏底色带
static RECT g_addrBandFullRect = {0,0,0,0}; // 左右面板都存在时的完整地址带
static int  g_locPaneRightX = 0;          // 本地面板右缘（右面板为空时地址带到此为止）
static RECT g_blankPaneRect = {0,0,0,0};  // 右面板无 tab 时的空白区（Xftp：纯白）
static RECT g_qcBandRect = {0,0,0,0};     // 快速连接栏底色带（Xftp：整条 #FFFFFF）
// G-08: persisted column display order. g_colOrder[list][slot] = column index
// shown at that display slot (slot 0 is leftmost). Default is identity
// {0,1,2,...}. Saved when the user drags a column header (HDS_DRAGDROP),
// restored in loadAppSettings and applied after columns are inserted.
static int g_colOrder[CLW_LIST_COUNT][12] = {
    {0,1,2,3,4,5,6,7,8,9,10,11},
    {0,1,2,3,4,5,6,7,8,9,10,11},
    {0,1,2,3,4,5,6,7,8,9,10,11},   // 队列 7 列有效（0..6）
    {0,1,2,3,4,5,6,7,8,9,10,11}
};
// G-08: set while RefreshAllHeaders rewrites column headers, so the
// HDN_ITEMCHANGEDW handler doesn't treat the programmatic rewrite as a user
// drag-reorder and re-save settings.
static bool g_inRefreshHeaders=false;

static HFONT UiFont(){ return g_hFont; }
static HFONT TabFont(){ return g_hTabFont?g_hTabFont:g_hFont; }
// Xftp 8 实测：正文 Microsoft YaHei 11px em；标签栏文字 12px em。
// 之前误判为 150% DPI 而回退——本机实测 GetDpiForSystem()=96，按 spec 执行。
static void CreateUiFont(){
    int h=-(int)(11*g_dpiScale+0.5f);
    if(g_hFont) DeleteObject(g_hFont);
    g_hFont=CreateFontW(h,0,0,0,FW_NORMAL,0,0,0,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Microsoft YaHei");
    if(g_hTabFont) DeleteObject(g_hTabFont);
    g_hTabFont=CreateFontW(-(int)(12*g_dpiScale+0.5f),0,0,0,FW_NORMAL,0,0,0,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Microsoft YaHei");
    if(g_hPlaceholderFont) DeleteObject(g_hPlaceholderFont);
    g_hPlaceholderFont=CreateFontW(h,0,0,0,FW_NORMAL,0,0,0,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Microsoft YaHei");
    g_fontH=h;
}
// V-07: 初始 DPI（窗口创建前调用）。PerMonitorV2 下用系统 DPI 起步，
// 之后 WM_DPICHANGED 按监视器精确更新。Windows 10+ 直接调用 GetDpiForSystem。
static void InitDpi(){
    UINT d=96;
    HMODULE hUser=GetModuleHandleW(L"user32.dll");
    if(hUser){
        typedef UINT (WINAPI *Fn)(void);
        Fn fn=(Fn)GetProcAddress(hUser,"GetDpiForSystem");
        if(fn) d=fn();
    }
    if(d==0) d=96;
    g_dpi=d; g_dpiScale=(float)d/96.0f;
}
// Persistent status-bar segment text. SB_SETPARTS (called on every WM_SIZE via
// doLayout) wipes both segments, so we cache the last painted left (path/status)
// and right (file/folder/size statistics) strings and re-apply both afterwards.
// L-08: status bar now uses SB_SETTEXT per segment; the old "write-only"
// g_statLeft/g_statRight buffers were removed as dead code (V-05).
// Layout / interaction flags must be visible to i18n.inc (menu check marks)
// and layout_ui.inc.
static bool g_langFromIni=false;  // P2#36: language came from sessions.ini
static bool g_navSync=false;      // I-10 synchronized browsing
static bool g_showSess=true;      // L-07 session pane visible
static bool g_showBottom=true;    // L-07 bottom pane visible
static std::map<HWND,int> g_addrState;  // flat-button hover/press bits
// macdonald-04 收藏夹：与 g_sessions 同索引的宽字符标签；未收藏项为空串。
// BuildLangMenu (i18n.inc) 据此渲染"收藏夹"子菜单，ID+i 映射回会话索引。
static std::vector<std::wstring> g_favLabels;
#include "i18n.inc"  // needs the HWND globals above; builds the runtime menu
#include "toolbar.inc"   // L-01 icon toolbar (tbRefresh is used by i18n.inc)
static void RefreshToolbar(HWND hwnd){ (void)hwnd; tbRefresh(); }
#include "strings.inc" // dialog + new-feature strings (D()/DW()); needs g_lang

// L-10: 文件列表类型图标。g_paneImg 由 buildLayout 创建（16x16 系统小图标），
// 按扩展名动态添加（索引缓存于 g_extIcon），populateListView 通过 LVIF_IMAGE 引用。
// 原声明在 layout_ui.inc；移至此处以便 PaneIconIndex 在 populateListView 之前定义。
static HIMAGELIST g_paneImg=nullptr;
static std::map<std::string,int> g_extIcon;   // 扩展名(含点,小写) -> ImageList 索引
static std::map<std::string,int> g_lnkIcon;   // 快捷方式完整路径 -> ImageList 索引（每个 .lnk 图标不同）
static int g_dirIconIdx=0;                    // 文件夹图标在 g_paneImg 中的索引
// F-03: 缩略图模式专用的 ImageList（尺寸 = ThumbPx()）。开启时图片文件用实际
// 缩略图，其余文件用同尺寸类型图标；关闭时列表回到 g_paneImg（16px）。
static HIMAGELIST g_thumbImg=nullptr;
static std::map<std::string,int> g_thumbExtIcon;   // 扩展名 -> g_thumbImg 类型图标索引
static std::map<std::string,int> g_thumbLnkIcon;   // 完整路径 -> g_thumbImg 快捷方式图标索引
static std::map<std::string,int> g_thumbFileIdx;   // 完整路径 -> g_thumbImg 缩略图索引
static int g_thumbDirIdx=0;                        // 文件夹在 g_thumbImg 中的索引
static int g_thumbImgSize=0;                       // g_thumbImg 当前边长（px）

static std::string fmtSize(unsigned long long b){
    char buf[48];
    if(b<1024) sprintf(buf,"%uB",(unsigned)b);
    else if(b<1048576ULL) sprintf(buf,"%.2fKB",b/1024.0);
    else if(b<1073741824ULL) sprintf(buf,"%.2fMB",b/1048576.0);
    else sprintf(buf,"%.2fGB",b/1073741824.0);
    return buf;
}
// P-10: PostMessage can fail when the target window is being destroyed or the
// message queue is full; the heap object in LPARAM would then leak. Wrap the
// send so a failed post frees the payload.
static bool postMsg(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(!PostMessage(h,msg,wp,lp)){ if(lp) delete (void*)lp; return false; }
    return true;
}
static void postLog(HWND h,const std::string& m,int level=LOG_INFO){ postMsg(h,WM_APP_LOG,(WPARAM)level,(LPARAM)new std::string(m)); }

// Convert "YYYY-MM-DD HH:MM" (local time) to a FILETIME value (64-bit 100ns
// since 1601) so FTP listings produce mtimes comparable to local/SFTP files.
// Returns 0 on failure (date stays 0; caller falls back to size comparison).
static unsigned long long dateStrToFileTime(const std::string& d){
    int y=0,mo=0,da=0,h=0,mi=0;
    // Support both "YYYY-MM-DD HH:MM" and "MM-DD-YYYY HH:MM" (DOS style).
    if(sscanf(d.c_str(),"%d-%d-%d %d:%d",&y,&mo,&da,&h,&mi)==5){
        // Heuristic: DOS style has a 4-digit year in the 3rd field (MM-DD-YYYY).
        if(da>31){ int t=y; y=da; da=t; }  // was "MM-DD-YYYY" -> swap y and da
    } else if(sscanf(d.c_str(),"%d-%d-%d",&y,&mo,&da)!=3){
        return 0;
    }
    if(y<1970||mo<1||mo>12||da<1||da>31) return 0;
    SYSTEMTIME st{}; st.wYear=y; st.wMonth=mo; st.wDay=da; st.wHour=h; st.wMinute=mi;
    FILETIME lt{},ft{};
    if(!SystemTimeToFileTime(&st,&lt)) return 0;
    LocalFileTimeToFileTime(&lt,&ft);
    return ((unsigned long long)ft.dwHighDateTime<<32)|ft.dwLowDateTime;
}
// Parse one FTP LIST line (UNIX or DOS style) into name/size/date/isDir.
// F-06: the date column was previously cleared and never filled, which is why
// the remote "Modified" column stayed blank.
static void parseListLine(const std::string& line,FileInfo& fi){
    fi.isDir=false; fi.size=0; fi.name.clear(); fi.date.clear(); fi.mtime=0;
    if(line.empty()) return;
    char t=line[0];
    if(t=='d'||t=='l') fi.isDir=(t=='d');
    if(t=='-'||t=='d'||t=='l'){
        // -rw-r--r-- 1 owner group 1234 Nov 29 20:11 name
        std::vector<std::string> tok; std::string cur;
        for(char c : line){ if(c==' '){ if(!cur.empty()){ tok.push_back(cur); cur.clear(); } } else cur.push_back(c); }
        if(!cur.empty()) tok.push_back(cur);
        if(tok.size()>=9){
            fi.size=strtoull(tok[4].c_str(),nullptr,10);
            // Month Day [Year|Time]
            static const char* mon[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
            int m=0;
            for(int i=0;i<12;i++) if(tok[5]==mon[i]) m=i+1;
            int day=atoi(tok[6].c_str());
            std::string ytime=tok[7];
            char db[40];
            if(ytime.find(':')!=std::string::npos){
                // No year: LIST omits it for files newer than six months.
                SYSTEMTIME st{}; GetLocalTime(&st);
                int y=st.wYear;
                // A December listing seen in January belongs to the previous year.
                if(m>st.wMonth+6) y-=1;
                sprintf(db,"%04d-%02d-%02d %s",y,m,day,ytime.c_str());
            } else {
                sprintf(db,"%s-%02d-%02d 00:00",ytime.c_str(),m,day);
            }
            fi.date=db;
            fi.mtime=dateStrToFileTime(fi.date);
            fi.name=tok[8];
            for(size_t k=9;k<tok.size();++k){ fi.name+=" "; fi.name+=tok[k]; }
        } else {
            // Fallback: 9th whitespace run starts the name.
            int spaces=0; size_t nameStart=0, sp5=0;
            for(size_t i=0;i<line.size();++i){
                if(line[i]!=' '&&(i==0||line[i-1]==' ')){ ++spaces; if(spaces==5) sp5=i; if(spaces==9){ nameStart=i; break; } }
            }
            if(spaces>=5) fi.size=strtoull(line.c_str()+sp5,nullptr,10);
            fi.name = nameStart? line.substr(nameStart) : line;
        }
    } else {
        // DOS style: 11-29-2026  20:11  <DIR>  name
        // P0#1: this block used to fall through unconditionally after the UNIX
        // branch, so every UNIX LIST line was reparsed as DOS and the correct
        // name/size/date were overwritten (size=0, name started at the group
        // column). UNIX and DOS are mutually exclusive layouts.
        if(line.find("<DIR>")!=std::string::npos) fi.isDir=true;
        std::vector<std::string> tok; std::string cur;
        for(char c : line){ if(c==' '){ if(!cur.empty()){ tok.push_back(cur); cur.clear(); } } else cur.push_back(c); }
        if(!cur.empty()) tok.push_back(cur);
        if(!tok.empty()){
            fi.date=tok[0];
            fi.mtime=dateStrToFileTime(fi.date);
            if(!fi.isDir && tok.size()>=3) fi.size=strtoull(tok[2].c_str(),nullptr,10);
            fi.name = (fi.isDir&&tok.size()>=3) ? tok[2] : (tok.size()>=3?tok[2]:tok.back());
            if(fi.isDir&&tok.size()>=3&&!tok[2].empty()&&tok[2][0]!='<'){ fi.name=tok[2]; }
            // Name may contain spaces: everything after the 3rd token.
            size_t sp=0, cnt=0; size_t start=0;
            for(size_t i=0;i<line.size();++i) if(line[i]==' '&&i>0&&line[i-1]!=' '){ if(++cnt==2){ start=i+1; break; } }
            for(size_t i=start;i<line.size();++i){ if(line[i]==' '&&i>start&&line[i-1]!=' '){ if(++sp>=1){ start=i+1; break; } } }
            if(start<line.size()&&start>0){ while(start<line.size()&&line[start]==' ') ++start; fi.name=line.substr(start); }
        }
    }
    // ---- P0#5: sanitize the filename before leaving the parser.
    // Every FTP LIST / MLSD / UNIX / DOS style parser above just extracted the
    // name byte-for-byte; a hostile or misbehaving server could pack '..\' or
    // Windows-reserved characters into what will later become a local segment.
    // We sanitize once here so every downstream consumer sees a safe filename.
    if (!fi.name.empty()) fi.name = sanitizeFilename(fi.name);
}
static void listLocal(const std::string& dir,std::vector<FileInfo>& out){
    out.clear();
    // Use the W APIs so non-ASCII (Chinese) file names survive. The ListView is
    // filled via UTF-8 -> UTF-16 helpers, so store names as UTF-8 here.
    std::wstring wdir=utf8ToWide(dir);
    std::wstring pat=wdir+L"\\*";
    WIN32_FIND_DATAW fd;
    HANDLE h=FindFirstFileW(pat.c_str(),&fd);
    if(h==INVALID_HANDLE_VALUE) return;
    do{
        std::string name=wideToUtf8(fd.cFileName); if(name=="."||name=="..") continue;
        FileInfo fi; fi.name=name; fi.isDir=(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
        fi.parentPath=dir;   // F-03: 本地文件需完整路径用于 WIC 缩略图提取
        // F-06: recognize Windows shortcuts (.lnk) so the type column and icon
        // distinguish them from plain files.
        if(!fi.isDir){
            std::string low=name; for(auto&c:low) c=(char)tolower((unsigned char)c);
            if(low.size()>4&&low.substr(low.size()-4)==".lnk") fi.isLink=true;
        }
        fi.size=((unsigned long long)fd.nFileSizeHigh<<32)|fd.nFileSizeLow;
        fi.mtime=((unsigned long long)fd.ftLastWriteTime.dwHighDateTime<<32)|fd.ftLastWriteTime.dwLowDateTime;  // macdonald-06
        FILETIME lt; FileTimeToLocalFileTime(&fd.ftLastWriteTime,&lt); SYSTEMTIME st; FileTimeToSystemTime(&lt,&st);
        char db[40]; sprintf(db,"%04d-%02d-%02d %02d:%02d",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute); fi.date=db;
        out.push_back(fi);
    }while(FindNextFileW(h,&fd));
    FindClose(h);
    // 顶部插入「..」上级目录项，双击即可返回上一层（Xftp/资源管理器导航习惯）。
    // 用 parentPath 存上级路径，双击处理时直接跳过去，避免逐段裁剪盘根目录。
    if(dir.size()>2){
        std::string parent=dir;
        std::string::size_type sl=parent.find_last_of("\\/");
        if(sl!=std::string::npos){
            parent=parent.substr(0,sl);
            if(parent.size()==2) parent+="\\";      // "C:" -> "C:\"
            FileInfo up; up.name=".."; up.isDir=true; up.parentPath=parent; out.insert(out.begin(),up);
        }
    }
}

enum XferDir { XD_UP=0, XD_DOWN=1 };
enum XferState { XS_QUEUED=0, XS_ACTIVE=1, XS_DONE=2, XS_ERROR=3 };
struct QStateMsg { int id; XferState st; bool synthetic=false; int generation=0; };
struct DirScanMsg { int id=0; int generation=0; bool ok=false; };
struct DownloadAddMsg {
    std::string remote,local,name;
    unsigned long long size=0, mtime=0;
    int parentId=0, generation=0, port=0;
    unsigned long long tabId=0;
};
// Post per-transfer progress to the UI. Called from the worker thread.
static void postProg(HWND hwnd,int taskId,unsigned long long done,unsigned long long total,double kbps){
    struct P{int id;unsigned long long done,total;double kbps;};
    P* p=new P{taskId,done,total,kbps};
    postMsg(hwnd,WM_APP_QPROG,0,(LPARAM)p);
}
static void postState(HWND hwnd,int taskId,XferState st,int generation=0){
    QStateMsg* s=new QStateMsg{taskId,st,false,generation};
    postMsg(hwnd,WM_APP_QSTATE,0,(LPARAM)s);
}
// ---- 传输失败原因（队列「失败原因」列）------------------------------------
// 传输后端在失败分支里调用 setXferErr()；runUpload/runDownload 在
// postState(XS_ERROR) 之前把它写进任务。thread_local：传输线程池并行跑多个
// 文件，共用一个全局变量会互相覆盖。
static thread_local std::string g_xferErr;
static void setXferErr(int key,const std::string& detail=std::string()){
    std::string s=L(key);
    if(!detail.empty()) s+=" ("+detail+")";
    g_xferErr=s;
}
// 目标文件的父目录是否可写：在目录里试建一个 DELETE_ON_CLOSE 的探针文件。
// 用来区分「目录不可写/不存在」（换目录或提权才行）和「文件被占用」。
static bool localDirWritable(const std::string& path){
    size_t sl=path.find_last_of("\\/");
    std::wstring dir=utf8ToWide(sl==std::string::npos?std::string(".\\"):path.substr(0,sl+1));
    std::wstring probe=dir+L".craftftp_probe_"+std::to_wstring(GetTickCount());
    HANDLE h=CreateFileW(probe.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
                         FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    if(h==INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}

// ---- I-14 全局限速（shared by FTP transfer loops, declared before the engine include）----
// g_rateLimitKBs == 0 means unlimited. The limiter uses a 1-second window so a
// burst never exceeds the cap on average. All transfer threads share the same
// window so the aggregate throughput (not per-connection) is capped.
static int    g_rateLimitKBs=0;             // 0 = unlimited; else KB/s cap across all transfers
// M-: the window start/reset and the byte counter used to be separately
// interlocked, so two transfer threads could both reset the window and the
// 32-bit counter wrapped past 2 GiB. One mutex makes the whole window atomic.
static std::mutex g_rateMu;
static DWORD g_rateWindowStart=0;           // GetTickCount() at window begin (ms)
static unsigned long long g_rateWindowBytes=0;
// Call after each successful read/write chunk of `bytes`. Sleeps long enough to
// keep the aggregate transfer rate at or below g_rateLimitKBs (if set).
static void rateLimitThrottle(unsigned long long bytes){
    int limit=g_rateLimitKBs;
    if(limit<=0 || bytes==0) return;
    DWORD now=GetTickCount();
    DWORD overMs=0;
    {
        std::lock_guard<std::mutex> lk(g_rateMu);
        if(g_rateWindowStart==0 || now-g_rateWindowStart>=1000){
            g_rateWindowStart=now; g_rateWindowBytes=0;
        }
        g_rateWindowBytes+=bytes;
        DWORD elapsed=now-g_rateWindowStart; if(elapsed<1) elapsed=1;
        long long allowed=(long long)limit*1024*elapsed/1000;
        if((long long)g_rateWindowBytes>allowed)
            overMs=(DWORD)(((long long)g_rateWindowBytes-allowed)*1000/((long long)limit*1024));
    }
    if(overMs>0 && overMs<=1000) Sleep(overMs);
}

#include "socks.inc"

#include "ftps.inc"
// Shared transfer conflict semantics used by all protocol engines.
enum XferExistMode { XFER_EXIST_DEFAULT=0, XFER_EXIST_OVERWRITE=1,
                     XFER_EXIST_RESUME=2, XFER_EXIST_RENAME=3, XFER_EXIST_SKIP=4 };
#include "ftpengine.inc"   // TLS-capable FTP engine

// S-09: the active tab's connection objects are aliased through these pointers.
// Switching tabs re-points them at the new tab's Ftp/Sftp instance, so the
// existing FTP/SFTP code (which uses g_ftp / g_sftp) keeps working unchanged.
static Ftp* g_ftpPtr=nullptr;
#define g_ftp (*curFtp())
// ---- S-06 主机密钥确认（first-connect host key verification）----
// Mirrors the T-08 conflict-prompt pattern: the worker discovers an unknown SSH
// host key after the handshake, posts a request to the UI thread, and blocks on
// g_hkAnsReady until the user accepts / remembers / rejects.
struct HostKeyReq {                          // one independent worker request
    std::string hostPort;                    // "host:port"
    std::string fingerprint;                 // SHA256 base64 (no "SHA256:" prefix)
    std::string typeStr;                     // e.g. "ssh-ed25519"
    HANDLE ansEvent=nullptr;
    int act=-1;                              // 1=remember 0=this time -1=reject
};
static HANDLE g_hkReqReady=nullptr;
static HANDLE g_hkMutex=nullptr;
static std::deque<std::shared_ptr<HostKeyReq>> g_hkPending;
// ---- MFA / keyboard-interactive: worker asks, UI answers (same pattern as host key) ----
struct MfaReq {
    // kind: 0 = MFA/OTP challenge (dialog 120); 1 = full SSH auth dialog (121)
    int kind=0;
    std::string name;                        // server/auth name (dialog title hint)
    std::string instruction;                 // server instruction text
    std::string title;                       // 非空时覆盖对话框标题（连接时密码框复用本结构）
    std::vector<std::string> prompts;        // e.g. ["Verification code:"]
    std::vector<std::string> answers;        // filled by the UI dialog
    // --- full SSH auth dialog (kind=1) fields ---
    std::string host, user, serverType;      // info header: remote host / login / server type
    int authMethod=0;                        // 0=password,1=publickey,2=keyboard-interactive
    std::string keyPath, keyPass;            // public-key auth inputs from the dialog
    bool remember=false;                     // "记住密码"
    HANDLE ansEvent=nullptr;
    bool ok=false;                           // false = user cancelled / timed out
    // RAII: the worker and the UI thread both SetEvent this handle but neither
    // closes it (closing races with the other thread's SetEvent). The last
    // shared_ptr owner closes it here, after both threads are done with it.
    ~MfaReq(){ if(ansEvent){ CloseHandle(ansEvent); ansEvent=nullptr; } }
};
static HANDLE g_mfaReqReady=nullptr;
static HANDLE g_mfaMutex=nullptr;
static std::deque<std::shared_ptr<MfaReq>> g_mfaPending;
static volatile LONG g_exiting=0;            // forward declaration for prompt waits
#include "sftp.inc"          // depends on postLog/FileInfo; defines g_sftp
#include "webdav.inc"        // G-13: WinHTTP WebDAV client (PROPFIND/GET/PUT/...)
#include "mastercrypto.inc"  // macdonald-13 主密码加密内核 (PBKDF2+AES-CBC)
// S-09: per-tab protocol flag, aliased through this pointer.
static bool* g_useSftpPtr=nullptr;
#define g_useSftp (curCtx().useSftp)
#define g_useWebdav (curCtx().useWebdav)   // G-13
static bool isConn(){ return g_useSftp ? g_sftp.connected : (g_useWebdav ? g_webdav.connected : g_ftp.connected); }

// ---- S-09 标签管理核心 ----
// Ensure tab i exists with a materialised connection object and defaults.
static TabCtx& ensureTab(int i){
    while((int)g_tabs.size()<=i) g_tabs.push_back(std::make_unique<TabCtx>(g_nextTabId++));
    TabCtx& t=*g_tabs[i];
    if(!t.ftp) t.ftp=std::make_unique<Ftp>();
    if(!t.sftp) t.sftp=std::make_unique<Sftp>();
    if(!t.webdav) t.webdav=std::make_unique<Webdav>();   // G-13
    if(t.localDir.empty()) t.localDir=g_defaultLocalDir;
    if(t.remoteDir.empty()) t.remoteDir="/";
    // Xftp dual-pane: the very first blank tab is the local "桌面" docked left;
    // every later tab is a remote connection docked right until dragged over.
    if(i==0){ t.isLocal=true; t.pane=0; }
    else { t.isLocal=false; if(t.pane!=0) t.pane=1; }
    // B-11: a freshly created tab starts with the global default auth/proxy
    // snapshot (FXP / test / URL connect paths that never call sessionConnect
    // still get the same proxy behaviour as before, instead of inheriting a
    // stale value from whichever tab was active).
    if(!t.authInit){
        t.keyPath=g_cfgKeyPath; t.useKey=g_cfgUseKey;
        t.certPath=g_cfgCertPath;
        t.pkcs11Path=g_cfgPkcs11Path; t.usePkcs11=g_cfgUsePkcs11;
        t.jumpHost=g_cfgJumpHost; t.jumpUser=g_cfgJumpUser; t.jumpPort=g_cfgJumpPort;
        t.socksVer=g_cfgSocksVer; t.socksPort=g_cfgSocksPort;
        t.socksAddr=g_cfgSocksAddr; t.socksUser=g_cfgSocksUser;
        t.socksPass=socksPassResolved(); t.socksExclude=g_cfgSocksExclude;
        t.authInit=true;
    }
    return t;
}
// Point the g_ftp/g_sftp/g_useSftp/g_host... aliases at tab `i` and make it the
// active tab. Call only when no worker is mid-operation on another tab.
static void tabSwitch(int i){
    if(i<0) i=0;
    if(i>=(int)g_tabs.size()) i=(int)g_tabs.size()-1;
    if(i<0) return;
    // Always bump: this records a switch *intent* so the worker can tell its own
    // switch from a concurrent UI action (even a click on the current tab, which
    // leaves the pointers unchanged but still expresses the UI's intent).
    InterlockedIncrement(&g_tabVersion);
    if(i==g_activeTab) return;    // no pointer change needed
    TabCtx& t=ensureTab(i);
    g_activeTab=i;
    g_ftpPtr=t.ftp.get();
    g_sftpPtr=t.sftp.get();
    g_useSftpPtr=&t.useSftp;
}

// ---- macdonald-13 主密码 (Master Password) ----
// 启用时，sessions.ini 各会话的 pass 字段以 "enc:<base64>" 密文存储；
// 内存中的 g_sessions[].pass 始终是明文（启动解锁后解密）。
// 主密码本身不落盘，只在 [master] 段存 verifySalt+verifyHash 用于校验。
static std::string g_masterPass;        // 运行期驻留的主密码（明文，仅内存）；空=未解锁/未启用
static bool g_masterEnabled=false;      // sessions.ini [master] enabled=1
static std::string g_masterVerifySalt;  // base64 校验盐
static std::string g_masterVerifyHash;  // base64 校验哈希(16字节 PBKDF2 前 16 字节, 存 hex)
// P-12: the master key is derived ONCE on unlock (PBKDF2 from verifySalt) and
// cached; all session records decrypt with it (v2, per-record IV). Legacy
// "enc:" records (per-record salt) fall back to the old path.
static BYTE g_masterKey[32]; static bool g_masterKeyValid=false;
// P-13: v3 uses AES-256-GCM with a key derived from a SEPARATE [master] encSalt,
// so the verify hash (PBKDF2 over verifySalt) no longer leaks any enc key bytes.
// g_masterKey above stays as the legacy key that reads existing v2 records.
static BYTE g_masterV3Key[32]; static bool g_masterV3KeyValid=false;
static std::string g_masterEncSalt;   // base64 of 16 random bytes
static const char* MP_ENC_PREFIX="enc:";
static const char* MP_ENC_V2_PREFIX="enc:v2:";
static const char* MP_ENC_V3_PREFIX="enc:v3:";
static const char* DP_ENC_PREFIX="dp:";
static bool mpIsEncrypted(const std::string& v){ return v.rfind(MP_ENC_PREFIX,0)==0 || v.rfind(DP_ENC_PREFIX,0)==0; }
// v1/v2 records need migration to v3 once unlocked.
static bool mpIsLegacyCipher(const std::string& v){
    if(v.rfind(MP_ENC_V3_PREFIX,0)==0) return false;
    if(v.rfind(MP_ENC_V2_PREFIX,0)==0) return true;
    return v.rfind(MP_ENC_PREFIX,0)==0;   // v1 (not dp:, handled by DPAPI)
}
// P0#4: when a master password is enabled but not unlocked, encryption is not
// possible. Returning the plaintext silently downgraded the stored credential,
// so the caller must decide what to write; this returns an empty string meaning
// "cannot encrypt". Callers pass the untouched ciphertext in that case.
static std::string mpEncryptField(const std::string& plain){
    if(plain.empty()) return plain;
    if(g_masterEnabled){
        if(g_masterPass.empty()) return std::string();  // locked: caller keeps ciphertext
        // P-13: authenticated v3 (AES-256-GCM) is the only format we write now.
        // If it is unlocked we NEVER silently downgrade to an unauthenticated format.
        if(g_masterV3KeyValid){
            std::string e=mpEncryptV3(plain,g_masterV3Key);
            return e.empty()?std::string():std::string(MP_ENC_V3_PREFIX)+e;
        }
        // Fallback only when the v3 key is unavailable (should not happen once unlocked).
        if(g_masterKeyValid){
            std::string e=mpEncryptV2(plain,g_masterKey);
            if(!e.empty()) return std::string(MP_ENC_V2_PREFIX)+e;
        }
        std::string e=mpEncrypt(plain,g_masterPass);
        return e.empty()?std::string():std::string(MP_ENC_PREFIX)+e;
    }
    // S-08: no master password -> protect with Windows DPAPI by default.
    std::string d=dpProtect(plain);
    return d.empty()?std::string():std::string(DP_ENC_PREFIX)+d;
}
static std::string mpDecryptField(const std::string& stored){
    if(stored.rfind(DP_ENC_PREFIX,0)==0){
        std::string blob=stored.substr(strlen(DP_ENC_PREFIX));
        return dpUnprotect(blob);   // S-08: DPAPI (no master password)
    }
    if(!mpIsEncrypted(stored)) return stored;              // 明文（未加密的旧会话）
    // P-13: v3 (AES-256-GCM) uses the dedicated key; a tag mismatch -> "".
    if(stored.rfind(MP_ENC_V3_PREFIX,0)==0){
        if(!g_masterV3KeyValid) return "";                  // not unlocked
        return mpDecryptV3(stored.substr(strlen(MP_ENC_V3_PREFIX)),g_masterV3Key);
    }
    // P-12: v2 records use the cached master key; legacy "enc:" records keep
    // the per-record-salt derivation.
    if(stored.rfind(MP_ENC_V2_PREFIX,0)==0){
        if(!g_masterKeyValid) return "";                    // not unlocked
        std::string blob=stored.substr(strlen(MP_ENC_V2_PREFIX));
        return mpDecryptV2(blob,g_masterKey);
    }
    std::string blob=stored.substr(strlen(MP_ENC_PREFIX));
    if(g_masterPass.empty()) return "";                     // 未解锁：留空
    std::string p=mpDecrypt(blob,g_masterPass);
    return p;   // 主密码错 -> 空串
}



enum WCmd { WC_CONNECT, WC_LIST_REMOTE, WC_LIST_LOCAL, WC_UPLOAD, WC_DOWNLOAD, WC_MKDIR, WC_DELETE, WC_RENAME, WC_DISCONNECT, WC_QUIT, WC_CHMOD, WC_DOWNLOAD_DIR, WC_FXP, WC_DIRSIZE, WC_SEARCH, WC_KEEPALIVE, WC_ENUM_ASSETS };  // macdonald-07 + I-07 dir download + T-12 FXP + G-14 dir size + G-05 recursive search + asset picker
struct Work { WCmd cmd; std::string a,b,c; int port; int taskId=0; std::string ren; unsigned long long tabId=0; unsigned long long srcTabId=0; bool fromSession=false; int generation=0; unsigned long long connGeneration=0; };  // stable tab identities; indices are never persisted across queue/async boundaries
static bool workConnStale(const Work& w){
    return w.taskId>0 && w.connGeneration!=0 && g_workerCtx &&
           w.connGeneration!=g_workerCtx->connGeneration;
}
// g_qMutex is declared with TabCtx so close/reorder helpers can share it.
// H-09: auto-reset wake event for the control worker. Replaces the racy
// SuspendThread/ResumeThread pairing (a resume issued before the thread actually
// suspends was silently lost).
static HANDLE g_qWake=nullptr;
static std::vector<Work> g_q;
static HANDLE g_worker=nullptr;

// ---- T-04 并发传输：传输线程池 -------------------------------------------
// The single control worker keeps handling connect/list/mkdir/etc. on the main
// g_ftp/g_sftp connection. File transfers (WC_UPLOAD / WC_DOWNLOAD) are handed
// to a pool of transfer threads, each of which opens its OWN independent FTP
// control+data connection (or its own external sftp.exe process for SFTP), so
// up to g_maxConcurrent files move simultaneously. The pool is sized to the
// configured concurrency and is lazily connected after the main login.
struct XferJob { Work w; HWND h; };
static std::vector<HANDLE>    g_xferThreads;      // transfer worker thread handles
static std::vector<Ftp>       g_xferFtp;          // one independent Ftp per transfer thread
static std::vector<bool>      g_xferConnUp;       // slot has a live control connection
static std::vector<unsigned long long> g_xferTabId; // session identity bound to each slot
static std::vector<unsigned long long> g_xferConnGeneration; // connection epoch bound to each slot
static CRITICAL_SECTION       g_xferCs;           // guards pool + connection creation
static HANDLE                 g_xferSemaphore=nullptr; // slots = g_maxConcurrent
static volatile LONG          g_xferActive=0;     // currently running transfers
static std::string            g_xferHost,g_xferUser,g_xferPass;
static int                    g_xferPort=21;
static std::vector<HANDLE>    g_xferWake;            // per-slot wake event (auto-reset)
static std::vector<XferJob>   g_xferSlotJob;         // per-slot pending job
static std::vector<bool>      g_xferSlotBusy;        // per-slot worker is busy



// ---- Transfer queue model -------------------------------------------------
// One entry per queued file transfer. The worker thread updates `done` and
// posts WM_APP_QPROG; the UI thread renders a text progress bar ([###...] 50%)
// via ListView_SetItemText. Plain text draw avoids NM_CUSTOMDRAW and embedded
// controls, either of which can crash under system IME hooks (QQPinyin).
struct XferTask {
    int        id=0;
    std::string name;      // file name
    std::string local;     // full local path
    std::string remote;    // full remote path
    XferDir    dir=XD_DOWN;
    XferState  state=XS_QUEUED;
    unsigned long long total=0;   // file size (bytes); 0 = unknown
    unsigned long long done=0;    // bytes transferred
    double         kbps=0.0;
    int            queueRow=-1;   // ListView row index in the queue pane
    // T-14: tree view for directory transfers. A directory task is a parent
    // row (indent 0); its files are child rows (indent 1+) that link back via
    // parentId so the parent's status can be aggregated. indent is the nesting
    // depth (0 = top-level); it is derived from the parent task's indent+1.
    int  parentId=0;       // 0 = top-level task; else id of the directory task
    bool isDir=false;      // true for a directory (parent) task
    int  indent=0;         // list indent level (0 = top-level row)
    unsigned long long tabId=0; // owning session; never a mutable vector index
    int  generation=0;     // increment on retry; suppress duplicate terminal accounting
    unsigned long long connGeneration=0; // session epoch for pooled FTP connections
    bool scanDone=false;   // directory scan has finished posting known children
    bool scanPosted=false; // UI received the final scan-completion message
    int pendingScans=0;    // outstanding recursive WC_DOWNLOAD_DIR walks
    bool finishPosted=false;
    int  parentSettledGeneration=-1; // generation whose terminal state already decremented its parent
    bool aggregateError=false; // any child failed; parent row reports ERROR
    unsigned long long remoteMtime=0; // listing mtime (FILETIME) for resume identity
    std::string remoteMtimeToken;     // FTP MDTM baseline for upload-resume retries
    // P-06: number of direct children still pending (not yet DONE/ERROR).
    // Maintained so a parent directory task can be aggregated in O(1) instead
    // of scanning the whole g_tasks map on every child completion.
    int  pendingChildren=0;
    // G-07: per-task overrides. targetDir: download destination directory
    // override (empty = the local path set at queue time). schedTime: "HH:MM"
    // start time for this task (empty = no per-task schedule; the global
    // schedule still applies).
    std::string targetDir;
    std::string schedTime;
    std::string reason;     // 失败原因（队列「失败原因」列；重试/成功后清空）
};
static std::map<int,XferTask> g_tasks;      // id -> task (UI + worker, guarded by g_qMutex)
static std::vector<int>       g_order;      // task ids in queue order
static int g_nextTaskId=1;
static int g_activeTaskId=0;                // task currently being transferred
// 记录任务的失败原因。worker 在 postState(XS_ERROR) 之前调用；generation 不匹配
// （任务已被重试）时丢弃，避免旧尝试的原因盖掉新尝试的。
static void setTaskReason(int taskId,const std::string& why,int generation=0){
    if(taskId<=0||why.empty()) return;
    WaitForSingleObject(g_qMutex,INFINITE);
    auto it=g_tasks.find(taskId);
    if(it!=g_tasks.end() && (!generation || it->second.generation==generation)) it->second.reason=why;
    ReleaseMutex(g_qMutex);
}
// ---- macdonald-05 传输队列暂停/恢复 ----
static int  g_queuePaused=0;                // 1 = queue is paused
static HANDLE g_resumeEvent=nullptr;        // signaled on resume; worker waits here
// ---- I-14 传输调度：定时开始 ----
static volatile LONG g_schedFired=0;        // 1 = schedule already triggered this session
static std::string g_schedTime;             // "HH:MM" scheduled start, empty = none
static int    g_schedEnabled=0;             // 1 = a schedule is armed
// ---- T-08 覆盖策略：worker 遇到目标已存在时向 UI 线程发起询问 ----
// ResolveAction matches the settings dropdown (g_overwritePolicy) plus its own
// Skip/Rename decisions.
enum ResAct { RA_OVERWRITE=0, RA_SKIP=1, RA_RENAME=2, RA_RESUME=3 };
struct CflAns {                              // UI -> worker (the answer)
    ResAct act; std::string newName; bool applyAll;
};
struct CflReq {                              // worker -> UI (one prompt)
    std::string name;                        // conflicting file name
    std::string local;                       // full local target path
    std::string remote;                      // full remote target path
    bool isUpload=false;                     // true=upload conflict, false=download
    std::string newName;                     // UI fills: rename destination (base name)
    HANDLE ansEvent=nullptr;                 // H-07: per-request manual-reset signal
    CflAns ans{RA_SKIP,std::string(),false}; // H-07: per-request answer
};
static HANDLE g_cflReqReady=nullptr;         // worker sets: a prompt is pending
static HANDLE g_cflAnsReady=nullptr;         // kept for WM_DESTROY wakeup
static HANDLE g_cflMutex=nullptr;            // guards g_cflPending
// H-07: one request object per waiting transfer. The previous single global
// g_cflReq/g_cflAns pair let two concurrent transfers overwrite one another
// and take the other transfer's Overwrite/Skip answer.
static std::deque<std::shared_ptr<CflReq>> g_cflPending;
static volatile LONG g_cflUiBusy=0;          // prevents re-entrant modal prompts
// g_exiting is declared before sftp.inc so host-key waits can observe shutdown.
// The engine consults this for "apply to all" so a single choice covers the batch.
static int  g_cflApplyAll=0;                 // 0=no 1=overwrite-all 2=skip-all 3=rename-all

// ---- macdonald-12 文件过滤 ----
static std::string g_fileFilter;            // active filter patterns, semicolon-separated
// F-04: named filter rule sets (name, patterns). Persisted under [filters].
struct FilterRule { std::string name; std::string pattern; };
static std::vector<FilterRule> g_filterRules;
static int g_filterCur=-1;                  // selected rule set index, -1=none
// F-04: split a ';'-separated filter into include and exclude patterns.
// A leading '-' marks an exclude pattern (e.g. "-*.tmp"); everything else is
// an include pattern. Empty tokens and whitespace-only tokens are dropped.
// Returns false for a name matching any exclude pattern, and true when there
// are no include patterns or the name matches at least one include pattern.
static bool matchWildcard(const std::string& name,const std::string& pat){
    // Case-insensitive wildcard match (* and ?), iterative scan.
    if(pat.empty()) return false;
    size_t s=0,p=0,starS=std::string::npos,starP=0;
    while(s<name.size()){
        if(p<pat.size()&&(pat[p]=='?'||pat[p]==name[s])){ ++s; ++p; }
        else if(p<pat.size()&&pat[p]=='*'){ starS=s; starP=++p; }
        else if(starS!=std::string::npos){ s=++starS; p=starP; }
        else return false;
    }
    while(p<pat.size()&&pat[p]=='*') ++p;
    return p==pat.size();
}
static bool matchesFilter(const std::string& name,const std::string& filter){
    if(filter.empty()) return true;
    std::string lname=name, lpat=filter;
    for(auto&c:lname) c=(char)tolower((unsigned char)c);
    for(auto&c:lpat)  c=(char)tolower((unsigned char)c);
    bool hasInclude=false, incMatch=false, excMatch=false;
    size_t start=0;
    while(start<=lpat.size()){
        size_t semi=lpat.find(';',start);
        std::string pat=(semi==std::string::npos)?lpat.substr(start):lpat.substr(start,semi-start);
        while(!pat.empty()&&pat.front()==' ') pat.erase(0,1);
        while(!pat.empty()&&pat.back()==' ')  pat.pop_back();
        if(!pat.empty()){
            if(pat[0]=='-'){                        // exclude pattern
                std::string e=pat.substr(1);
                while(!e.empty()&&e.front()==' ') e.erase(0,1);
                if(!e.empty() && matchWildcard(lname,e)) excMatch=true;
            } else {                                // include pattern
                hasInclude=true;
                if(matchWildcard(lname,pat)) incMatch=true;
            }
        }
        if(semi==std::string::npos) break;
        start=semi+1;
    }
    if(excMatch) return false;
    if(!hasInclude) return true;
    return incMatch;
}
static std::string fmtPct(const XferTask& t){
    if(t.state==XS_DONE) return "100%";
    if(t.state==XS_ERROR) return L(S_QSTATE_ERROR);
    if(t.state==XS_QUEUED) return L(S_QSTATE_QUEUED);
    if(t.total==0) return "?";
    int p=(int)(t.done*100/t.total); if(p>100)p=100;
    char b[16]; sprintf(b,"%d%%",p); return b;
}
static const char* dirText(XferDir d){ return d==XD_UP?L(S_QDIR_UP):L(S_QDIR_DOWN); }



static volatile LONG g_busy=0;
static volatile LONG g_shutdownStarted=0; // defined before enqueue()

static void enqueue(WCmd c,const std::string& a="",const std::string& b="",const std::string& c2="",int port=21,int taskId=0,bool fromSession=false,unsigned long long explicitTabId=0,int generation=0){
    if(InterlockedCompareExchange(&g_shutdownStarted,0,0) && c!=WC_QUIT && c!=WC_DISCONNECT) return;
    unsigned long long taskConnGeneration=0;
    if(taskId>0){
        WaitForSingleObject(g_qMutex,INFINITE);
        auto ti=g_tasks.find(taskId);
        if(ti!=g_tasks.end()){
            if(!explicitTabId) explicitTabId=ti->second.tabId;
            taskConnGeneration=ti->second.connGeneration;
            if(!generation) generation=ti->second.generation;
        }
        ReleaseMutex(g_qMutex);
    }
    Work w; w.cmd=c; w.a=a; w.b=b; w.c=c2; w.port=port; w.taskId=taskId; w.fromSession=fromSession;
    w.tabId=explicitTabId ? explicitTabId : (g_inWorkerThread ? g_workerTabId :
        (g_activeTab>=0 && g_activeTab<(int)g_tabs.size()?g_tabs[g_activeTab]->id:0));
    w.generation=generation;
    w.connGeneration=taskConnGeneration;
    WaitForSingleObject(g_qMutex,INFINITE); g_q.push_back(w); size_t qsize=g_q.size(); ReleaseMutex(g_qMutex);
    { FILE* f=diagOpen("craftFtp_debug.log","a");
      if(f){ fprintf(f,"[enqueue] cmd=%d tab=%llu fromSession=%d qsize=%zu worker=%p\n",
        (int)c, w.tabId, (int)fromSession, qsize, (void*)g_worker); fclose(f); } }
    if(g_qWake) SetEvent(g_qWake);
}
// T-12: FXP enqueue with an explicit source session tab (the tab whose remote
// list the file is dragged from) and a destination tab (w.tabIdx, the tab whose
// remote list it is dropped onto). The transfer runs server-to-server.
static void enqueueFxp(const std::string& srcFile, const std::string& dstFile,
                       const std::string& name, unsigned long long srcTabId,
                       unsigned long long dstTabId, int taskId){
    Work w; w.cmd=WC_FXP; w.a=srcFile; w.b=dstFile; w.c=name; w.taskId=taskId;
    w.tabId=dstTabId; w.srcTabId=srcTabId;
    WaitForSingleObject(g_qMutex,INFINITE); g_q.push_back(w); ReleaseMutex(g_qMutex);
    if(g_qWake) SetEvent(g_qWake);
}
struct Session {
    std::string name,host,user,pass,proto;
    int port=21;
    bool fav=false;
    // Xftp 1:1: folders group sessions (S-02); per-session keys/jump host (S-01).
    std::string folder, keyPath, jumpHost, jumpUser, comment;
    int jumpPort=0;   // 0 = inherit global [sftp] jumpPort; >0 overrides per session
    // P0#8: dedicated jump-host password. Empty means "reuse the target password
    // when the jump user is the same account". Stored like `pass`: the raw value
    // on disk is kept in jumpPassStored so a locked vault never loses it.
    std::string jumpPass, jumpPassStored;
    // P0#3/#4: the value as read from disk. While a master password is enabled
    // this is the ciphertext, so an unresolved session never loses its secret.
    std::string passStored;
    // S-03: authentication profile name this session references ("" = use its
    // own credentials). The profile's user/pass/key/cert override the session's.
    std::string profile;
};
// S-03: Authentication Profiles — a reusable set of auth variables that can be
// bound to many sessions; editing one profile updates every session that uses it.
struct AuthProfile {
    std::string name, user, pass, keyPath, certPath, comment;
    std::string passStored;   // raw on-disk (possibly enc:/dp:) value
};
static std::vector<AuthProfile> g_profiles;
// S-02: folder-level inheritable session attributes. A folder acts as a
// template for sessions created under it: the folder's proto/port are copied
// into a new session, and editing the folder can optionally push the values
// down to the sessions that live in it (Xftp 8 "可继承的会话属性").
struct FolderAttr {
    std::string name;         // folder path ('\'-separated), matches Session::folder
    std::string proto;        // inherited protocol ("FTP"/"SFTP"/"FTPS"/"FTPES")
    int port = 0;             // inherited port (0 = unset)
};
static std::vector<FolderAttr> g_folders;
static std::vector<Session> g_sessions;
// macdonald-09 级联窗口：子实例命令行 -connect: 启动时自动连接的站点。
static Session g_autorunSite;
static int g_autorunSiteIndex=-1;   // P1#23: cascade window identifies a session by index
// I-12: remote directory from a command-line URL (sftp://user@host/path).
// Set by parseUrlCommand in WinMain; WM_CREATE applies it on auto-connect.
static std::string g_autorunRemoteDir;
// I-12: scripted transfer. --upload <local> [remote] sets these; WM_CREATE
// auto-connects and, once connected, enqueues the upload. g_autorunExit
// (--exit) makes the app close when that transfer finishes.
static std::string g_autorunUploadLocal, g_autorunUploadRemote;
static int g_autorunExit=0;
// Connect failures used to be visible only in the hidden log page, so a failed
// double-click looked like nothing happened at all. Surface the reason in the
// UI thread (scripted runs stay headless).
static void postConnFail(HWND h,const std::string& m){
    if(g_autorunExit) return;
    postMsg(h,WM_APP_CONNFAIL,0,(LPARAM)new std::string(m));
}
static int g_exitCode=0;
static bool g_abnormalThreadExit=false; // a worker outlived shutdown; let OS reclaim process resources
// F-08: Shell "upload with craftFtp" passes a '|'-separated list of files.
// These are enqueued in order after connect; the last task id is remembered
// so --exit still closes the app when the batch finishes.
static std::vector<std::string> g_autorunUploadFiles;
static int g_autorunUploadTotal=0, g_autorunUploadDone=0;
static int g_autorunUploadTaskId=0; // 0 when no batch; -1 when tracking a batch
static std::vector<int> g_autorunTaskIds;
static bool g_autorunConnectHandled=false;
// T-12: FXP scripted test. --fxp <srcFile> <dstFile> sets these; the source
// and destination sessions both use CRAFTFTP_FXP_HOST (default 127.0.0.1:2124),
// CRAFTFTP_FXP_USER (default test), CRAFTFTP_FXP_PASS (default test). After the
// window is created the app fills g_tabs[0] (source) and g_tabs[1] (destination)
// and enqueues one WC_FXP; --exit closes the app when it finishes.
static std::string g_autorunFxpSrc, g_autorunFxpDst;
static int g_autorunFxp=0;
static std::string g_sessionsPath;
static std::string iniGet(const std::string& path,const std::string& sec,const std::string& key,const char* def){
    // M-: long ciphertext / keyPath values were silently truncated by the fixed
    // char[512], and the next save wrote back the truncated value.
    std::vector<char> buf(4096);
    for(;;){
        DWORD n=GetPrivateProfileStringA(sec.c_str(),key.c_str(),def,buf.data(),(DWORD)buf.size(),path.c_str());
        if(n<buf.size()-1) return std::string(buf.data(),n);
        buf.resize(buf.size()*2);
    }
}
static void saveSessions();   // 前置声明：供 loadSessions 首次种子会话使用

// Per host+user memory of the last JumpServer asset the user entered (方案 B).
// Stored in sessions.ini [assets] as key=<path>; path is a virtual SFTP path so
// no credentials are involved. Safe to write whenever the user navigates.
static std::string assetLoadLast(const std::string& key){
    return iniGet(g_sessionsPath,"assets",key.c_str(),"");
}
static void assetSaveLast(const std::string& key,const std::string& path){
    if(key.empty()||path.empty()) return;
    WritePrivateProfileStringA("assets",key.c_str(),path.c_str(),g_sessionsPath.c_str());
}

// H-14: changing the master password while the vault is locked. At startup the
// in-memory s.pass is empty but passStored holds ciphertext under the OLD key.
// Saving the new verifier without first decrypting those records writes the old
// ciphertext alongside a new verifier -> the credentials are lost forever.
// Decrypt explicitly with the CURRENT password (no global state touched), then
// saveSessions() re-encrypts every field under the new keys.
static bool mpMigrateForNewPassword(const std::string& cur,std::string& why){
    // Also runs when enabling protection for the first time: records may
    // currently be DPAPI/plaintext, and must be captured before keys change.
    (void)cur;
    std::vector<BYTE> vs=mpB64dec(g_masterVerifySalt);
    std::vector<BYTE> es=mpB64dec(g_masterEncSalt);
    BYTE oldKey[32]={}, oldV3Key[32]={};
    bool haveV2=!vs.empty() && mpDeriveKey(cur,vs.data(),(ULONG)vs.size(),100000,oldKey);
    bool haveV3=!es.empty() && mpDeriveKey(cur,es.data(),(ULONG)es.size(),150000,oldV3Key);
    auto dec=[&](const std::string& stored)->std::string{
        if(stored.empty()) return std::string();
        if(stored.rfind(DP_ENC_PREFIX,0)==0)
            return dpUnprotect(stored.substr(strlen(DP_ENC_PREFIX)));
        if(!mpIsEncrypted(stored)) return stored;
        if(stored.rfind(MP_ENC_V3_PREFIX,0)==0)
            return haveV3?mpDecryptV3(stored.substr(strlen(MP_ENC_V3_PREFIX)),oldV3Key):std::string();
        if(stored.rfind(MP_ENC_V2_PREFIX,0)==0)
            return haveV2?mpDecryptV2(stored.substr(strlen(MP_ENC_V2_PREFIX)),oldKey):std::string();
        return mpDecrypt(stored.substr(strlen(MP_ENC_PREFIX)),cur);
    };
    bool ok=true;
    for(auto& s:g_sessions){
        if(s.pass.empty() && !s.passStored.empty()){
            s.pass=dec(s.passStored);
            if(s.pass.empty() && mpIsEncrypted(s.passStored)) ok=false;
        }
        if(s.jumpPass.empty() && !s.jumpPassStored.empty()){
            s.jumpPass=dec(s.jumpPassStored);
            if(s.jumpPass.empty() && mpIsEncrypted(s.jumpPassStored)) ok=false;
        }
    }
    for(auto& p:g_profiles){
        if(p.pass.empty() && !p.passStored.empty()){
            p.pass=dec(p.passStored);
            if(p.pass.empty() && mpIsEncrypted(p.passStored)) ok=false;
        }
    }
    // Proxy password is stored in app settings, not sessions.ini.
    if(g_cfgSocksPass.empty() && !g_cfgSocksPassStored.empty()){
        g_cfgSocksPass=dec(g_cfgSocksPassStored);
        if(g_cfgSocksPass.empty() && mpIsEncrypted(g_cfgSocksPassStored)) ok=false;
    }
    if(!ok) why="Some saved passwords could not be decrypted with the current master password; the master password was not changed.";
    return ok;
}
static void loadSessions(){
    g_sessions.clear();    char dir[MAX_PATH]; GetModuleFileNameA(nullptr,dir,MAX_PATH); std::string p=dir; auto sl=p.find_last_of(R"(\)"); g_sessionsPath=p.substr(0,sl+1)+"sessions.ini";
    int n=GetPrivateProfileIntA("sessions","count",0,g_sessionsPath.c_str());
    // macdonald-13：读主密码启用状态与校验值。
    g_masterEnabled=(iniGet(g_sessionsPath,"master","enabled","0")=="1");
    g_masterVerifySalt=iniGet(g_sessionsPath,"master","verifySalt","");
    g_masterVerifyHash=iniGet(g_sessionsPath,"master","verifyHash","");
    g_masterEncSalt=iniGet(g_sessionsPath,"master","encSalt","");   // P-13: v3 key salt
    for(int i=0;i<n;i++){ char sec[32]; sprintf(sec,"session%d",i);
        Session s; s.name=iniGet(g_sessionsPath,sec,"name",""); s.host=iniGet(g_sessionsPath,sec,"host",""); s.user=iniGet(g_sessionsPath,sec,"user",""); s.pass=iniGet(g_sessionsPath,sec,"pass",""); s.port=atoi(iniGet(g_sessionsPath,sec,"port","21").c_str()); s.proto=iniGet(g_sessionsPath,sec,"proto","FTP");
        // P0#3: keep the RAW stored value (possibly "enc:..."). Decrypting here is
        // wrong because the master password is only obtained later, and the old
        // code replaced the field with "" so unlocking could never recover it.
        s.passStored=s.pass;
        s.pass=mpDecryptField(s.pass);   // plaintext only when already unlocked
        s.fav=(iniGet(g_sessionsPath,sec,"fav","0")=="1");   // macdonald-04 收藏标记
        s.folder=iniGet(g_sessionsPath,sec,"folder","");     // S-02 文件夹分组
        s.keyPath=iniGet(g_sessionsPath,sec,"keyPath","");
        s.jumpHost=iniGet(g_sessionsPath,sec,"jumpHost","");
        s.jumpUser=iniGet(g_sessionsPath,sec,"jumpUser","");
        s.jumpPort=GetPrivateProfileIntA(sec,"jumpPort",0,g_sessionsPath.c_str());
        // P0#8: jump-host password, encrypted like `pass`.
        s.jumpPass=iniGet(g_sessionsPath,sec,"jumpPass","");
        s.jumpPassStored=s.jumpPass;
        s.jumpPass=mpDecryptField(s.jumpPass);
        s.comment=iniGet(g_sessionsPath,sec,"comment","");
        s.profile=iniGet(g_sessionsPath,sec,"profile","");   // S-03
        g_sessions.push_back(s); }
    // S-03: load authentication profiles (authprofile0..N). Same encryption
    // rules as session passwords: plaintext only after unlock.
    { int pn=GetPrivateProfileIntA("authprofiles","count",0,g_sessionsPath.c_str());
      g_profiles.clear();
      for(int i=0;i<pn;i++){ char sec[32]; sprintf(sec,"authprofile%d",i);
        AuthProfile p; p.name=iniGet(g_sessionsPath,sec,"name","");
        p.user=iniGet(g_sessionsPath,sec,"user","");
        p.pass=iniGet(g_sessionsPath,sec,"pass",""); p.passStored=p.pass;
        p.pass=mpDecryptField(p.pass);
        p.keyPath=iniGet(g_sessionsPath,sec,"keyPath","");
        p.certPath=iniGet(g_sessionsPath,sec,"certPath","");
        p.comment=iniGet(g_sessionsPath,sec,"comment","");
        if(!p.name.empty()) g_profiles.push_back(p); }
    }
    // S-02: load folder-level inheritable attributes (folder0..N).
    { int fn=GetPrivateProfileIntA("folders","count",0,g_sessionsPath.c_str());
      g_folders.clear();
      for(int i=0;i<fn;i++){ char sec[32]; sprintf(sec,"folder%d",i);
        FolderAttr f; f.name=iniGet(g_sessionsPath,sec,"name","");
        f.proto=iniGet(g_sessionsPath,sec,"proto","");
        f.port=atoi(iniGet(g_sessionsPath,sec,"port","0").c_str());
        if(!f.name.empty()) g_folders.push_back(f); }
    }
    // S-06: load known SSH host keys ([hostkeys] "host:port"="sha256 fp").
    { std::lock_guard<std::mutex> lk(g_knownHostsMu);
      g_knownHosts.clear();    { int kn=GetPrivateProfileIntA("hostkeys","count",0,g_sessionsPath.c_str());
        for(int i=0;i<kn;i++){ char sec[32]; sprintf(sec,"hostkey%d",i);
          std::string hk=iniGet(g_sessionsPath,sec,"host","");
          std::string fp=iniGet(g_sessionsPath,sec,"fingerprint","");
          if(!hk.empty()&&!fp.empty()) g_knownHosts[hk]=fp; }
      } }
    // 首次运行：sessions.ini 还没有 count 字段，种一个"默认"空会话，
    // 让左侧面板不再是空白（Xftp 布局核心）。
    if(n==0 && g_sessions.empty()){
        Session s; s.name="默认"; s.host=""; s.user=""; s.pass=""; s.port=21; s.proto="FTP";
        g_sessions.push_back(s);
        saveSessions();
    }
}
// Write one whole section in a single call. WritePrivateProfileStringA rewrites
// the file per key, so N sessions x ~15 keys meant thousands of file writes and
// a visible stall on a large session list.
static void iniWriteSection(const char* sec,const std::vector<std::pair<std::string,std::string>>& kv){
    std::string buf;
    for(const auto& e:kv){ buf+=e.first; buf+='='; buf+=e.second; buf.push_back('\0'); }
    buf.push_back('\0');
    WritePrivateProfileSectionA(sec,buf.c_str(),g_sessionsPath.c_str());
}
// Drop sections left behind by deleted entries. Saving only rewrites the indices
// that still exist, so a deleted session kept its ciphertext on disk forever.
// Only "<prefix><digits>" sections are considered, so the "sessions"/"hostkeys"
// count sections are never touched.
static void iniPruneSections(const char* prefix,int keep){
    std::vector<char> buf(65536,'\0');
    DWORD n=GetPrivateProfileSectionNamesA(buf.data(),(DWORD)buf.size(),g_sessionsPath.c_str());
    if(n==0) return;
    size_t plen=strlen(prefix);
    for(const char* p=buf.data(); p<buf.data()+n; p+=strlen(p)+1){
        if(strncmp(p,prefix,plen)!=0) continue;
        const char* num=p+plen; char* end=nullptr;
        long idx=strtol(num,&end,10);
        if(end==num||*end!='\0') continue;                 // not "<prefix><digits>"
        if(idx>=keep) WritePrivateProfileStringA(p,nullptr,nullptr,g_sessionsPath.c_str());
    }
}
static void saveSessions(){
    char cnt[16]; sprintf(cnt,"%d",(int)g_sessions.size());
    WritePrivateProfileStringA("sessions","count",cnt,g_sessionsPath.c_str());
    // macdonald-13：主密码启用状态与校验值（不写主密码本身）。
    WritePrivateProfileStringA("master","enabled",g_masterEnabled?"1":"0",g_sessionsPath.c_str());
    WritePrivateProfileStringA("master","verifySalt",g_masterVerifySalt.c_str(),g_sessionsPath.c_str());
    WritePrivateProfileStringA("master","verifyHash",g_masterVerifyHash.c_str(),g_sessionsPath.c_str());
    // P-13: persist (or remove, when the password is disabled) the v3 key salt.
    WritePrivateProfileStringA("master","encSalt",g_masterEncSalt.c_str(),g_sessionsPath.c_str());
    for(size_t i=0;i<g_sessions.size();i++){ char sec[32]; sprintf(sec,"session%d",(int)i); auto& s=g_sessions[i];
        // P0#4: while the master password is locked, write back the stored
        // ciphertext untouched instead of leaking the in-memory plaintext. An
        // empty result must never be written back, because that would silently
        // nuke the ciphertext on disk.
        std::string enc=mpEncryptField(s.pass);
        if(enc.empty()) enc=s.passStored;
        // P0#8: jump password, encrypted the same way; when the vault is locked
        // and re-encryption is impossible, keep the stored ciphertext.
        std::string jenc;
        if(!s.jumpPass.empty()){ jenc=mpEncryptField(s.jumpPass); if(jenc.empty()) jenc=s.jumpPassStored; }
        char pb[16]; sprintf(pb,"%d",s.port);
        char jpb[16]; sprintf(jpb,"%d",s.jumpPort);
        iniWriteSection(sec,{{"name",s.name},{"host",s.host},{"user",s.user},{"pass",enc},
                             {"port",pb},{"proto",s.proto},{"fav",s.fav?"1":"0"},      // macdonald-04
                             {"folder",s.folder},{"keyPath",s.keyPath},{"jumpHost",s.jumpHost},
                             {"jumpUser",s.jumpUser},{"jumpPort",jpb},{"jumpPass",jenc},{"comment",s.comment},
                             {"profile",s.profile}}); }                                   // S-03
    iniPruneSections("session",(int)g_sessions.size());
    // S-03: persist authentication profiles (authprofile0..N).
    { char pc[16]; sprintf(pc,"%d",(int)g_profiles.size());
      WritePrivateProfileStringA("authprofiles","count",pc,g_sessionsPath.c_str());
      for(size_t i=0;i<g_profiles.size();i++){ char sec[32]; sprintf(sec,"authprofile%d",(int)i); auto& p=g_profiles[i];
        std::string enc=mpEncryptField(p.pass);
        if(enc.empty()) enc=p.passStored;
        iniWriteSection(sec,{{"name",p.name},{"user",p.user},{"pass",enc},
                             {"keyPath",p.keyPath},{"certPath",p.certPath},{"comment",p.comment}}); }
      iniPruneSections("authprofile",(int)g_profiles.size()); }
    // S-02: persist folder-level inheritable attributes (folder0..N).
    { char fc[16]; sprintf(fc,"%d",(int)g_folders.size());
      WritePrivateProfileStringA("folders","count",fc,g_sessionsPath.c_str());
      for(size_t i=0;i<g_folders.size();i++){ char sec[32]; sprintf(sec,"folder%d",(int)i); auto& f=g_folders[i];
        char pb[16]; sprintf(pb,"%d",f.port);
        iniWriteSection(sec,{{"name",f.name},{"proto",f.proto},{"port",pb}}); }
      iniPruneSections("folder",(int)g_folders.size()); }
    // S-06: persist known SSH host keys ([hostkeys] "host:port"="sha256 fp").
    { std::lock_guard<std::mutex> lk(g_knownHostsMu);
      char kn[16]; sprintf(kn,"%d",(int)g_knownHosts.size());
      WritePrivateProfileStringA("hostkeys","count",kn,g_sessionsPath.c_str());
      int idx=0;
      for(auto& kv : g_knownHosts){ char sec[32]; sprintf(sec,"hostkey%d",idx++);
        iniWriteSection(sec,{{"host",kv.first},{"fingerprint",kv.second}}); }
      iniPruneSections("hostkey",(int)g_knownHosts.size()); }
}
// macdonald-04: sync the bookmark submenu labels (g_favLabels) from g_sessions.
// Call before every BuildLangMenu() so the File>Bookmarks menu reflects current favs.
static void syncFavLabels(){
    g_favLabels.clear();
    for(auto& s : g_sessions){
        if(s.fav){
            std::string label=s.name+" ("+s.host+")";
            g_favLabels.push_back(utf8ToWide(label));
        } else g_favLabels.push_back(L"");   // keep index aligned
    }
}
// ---- App-wide settings (encoding, transfer mode, overwrite policy, etc.) ----
// F-05: 已保存的同步规则集（名称 -> 方向/递归/删除配置），存 sessions.ini [sync]。
// 声明在 loadAppSettings 之前，便于读写持久化。
struct SyncRule { std::string name; int dir; bool recurse; bool del; };
static std::vector<SyncRule> g_syncRules;
static int g_syncRuleCur=-1;
static void loadAppSettings(){
    char dir[MAX_PATH]; GetModuleFileNameA(nullptr,dir,MAX_PATH); std::string p=dir; auto sl=p.find_last_of(R"(\)"); g_sessionsPath=p.substr(0,sl+1)+"sessions.ini";
    g_remoteEnc    = GetPrivateProfileIntA("settings","remoteEnc",0,g_sessionsPath.c_str());
    g_xferMode     = GetPrivateProfileIntA("settings","transferMode",0,g_sessionsPath.c_str());
    g_modeZ        = GetPrivateProfileIntA("settings","modeZ",0,g_sessionsPath.c_str());
    g_overwritePolicy = GetPrivateProfileIntA("settings","overwritePolicy",0,g_sessionsPath.c_str());
    g_maxConcurrent= GetPrivateProfileIntA("settings","maxConcurrent",1,g_sessionsPath.c_str());
    g_verifyTls   = GetPrivateProfileIntA("settings","verifyTls",1,g_sessionsPath.c_str());
    if(g_maxConcurrent<1) g_maxConcurrent=1; if(g_maxConcurrent>10) g_maxConcurrent=10;
    g_pasvMode     = GetPrivateProfileIntA("settings","pasvMode",1,g_sessionsPath.c_str());
    g_showHidden  = GetPrivateProfileIntA("settings","showHidden",0,g_sessionsPath.c_str());
    g_preserveTs  = GetPrivateProfileIntA("settings","preserveTs",0,g_sessionsPath.c_str());
    g_confirmDel  = GetPrivateProfileIntA("settings","confirmDel",1,g_sessionsPath.c_str());
    g_restoreSess = GetPrivateProfileIntA("settings","restoreSess",0,g_sessionsPath.c_str());
    g_logToFile   = GetPrivateProfileIntA("settings","logToFile",0,g_sessionsPath.c_str());
    g_logLevel    = GetPrivateProfileIntA("settings","logLevel",1,g_sessionsPath.c_str());
    {   // P2#36: remember the chosen UI language (absent => follow the system).
        int lang=GetPrivateProfileIntA("settings","lang",-1,g_sessionsPath.c_str());
        if(lang==LANG_ZH||lang==LANG_EN){ g_lang=(Lang)lang; g_langFromIni=true; }
    }
    g_resume      = GetPrivateProfileIntA("settings","resume",1,g_sessionsPath.c_str());
    g_keepAlive   = GetPrivateProfileIntA("settings","keepAlive",1,g_sessionsPath.c_str());
    g_keepAliveSec= GetPrivateProfileIntA("settings","keepAliveSec",30,g_sessionsPath.c_str());
    // I-15: sound notifications (complete / failed). Defaults: no sound on success,
    // beep on failure (matches common transfer-client expectations).
    g_soundDone   = GetPrivateProfileIntA("settings","soundDone",0,g_sessionsPath.c_str());
    g_soundError  = GetPrivateProfileIntA("settings","soundError",1,g_sessionsPath.c_str());
    g_theme       = GetPrivateProfileIntA("settings","theme",0,g_sessionsPath.c_str());  // L-09
    if(g_theme<0||g_theme>1) g_theme=0;
    g_thumbSize   = GetPrivateProfileIntA("settings","thumbSize",0,g_sessionsPath.c_str());  // F-03
    if(g_thumbSize<0||g_thumbSize>2) g_thumbSize=0;
    { char sb[MAX_PATH];   // F-01: optional editor executable path.
      GetPrivateProfileStringA("settings","editorPath","",sb,sizeof(sb),g_sessionsPath.c_str()); g_editorPath=sb; }
    g_cfgSocksVer    = GetPrivateProfileIntA("socks","ver",0,g_sessionsPath.c_str());
    if(g_cfgSocksVer<0||g_cfgSocksVer>3) g_cfgSocksVer=0;   // P1#13: pv[g_cfgSocksVer] would run off the array
    g_cfgSocksPort   = GetPrivateProfileIntA("socks","port",1080,g_sessionsPath.c_str());
    { char sb[512];
      GetPrivateProfileStringA("socks","addr","",sb,sizeof(sb),g_sessionsPath.c_str()); g_cfgSocksAddr=sb;
      GetPrivateProfileStringA("socks","user","",sb,sizeof(sb),g_sessionsPath.c_str()); g_cfgSocksUser=sb;
      GetPrivateProfileStringA("socks","pass","",sb,sizeof(sb),g_sessionsPath.c_str());
      g_cfgSocksPassStored=sb;
      g_cfgSocksPass=mpDecryptField(sb);   // plaintext only when already unlocked
      GetPrivateProfileStringA("socks","exclude","",sb,sizeof(sb),g_sessionsPath.c_str()); g_cfgSocksExclude=sb; }
    g_cfgCipher      = GetPrivateProfileIntA("sftp","cipher",0,g_sessionsPath.c_str());
    if(g_cfgCipher<0||g_cfgCipher>3) g_cfgCipher=0;   // P0: cip_rest[g_cfgCipher-1] would run off the array
    g_cfgSftpCompress= GetPrivateProfileIntA("sftp","compress",0,g_sessionsPath.c_str());
    g_cfgUseKey   = GetPrivateProfileIntA("sftp","useKey",0,g_sessionsPath.c_str());
    { char sb[1024];
      GetPrivateProfileStringA("sftp","keyPath","",sb,sizeof(sb),g_sessionsPath.c_str()); g_cfgKeyPath=sb; }
    // S-04: PKCS#11 token 认证配置（模块路径 + 启用开关）
    g_cfgUsePkcs11 = GetPrivateProfileIntA("sftp","usePkcs11",0,g_sessionsPath.c_str());
    { char sb[1024];
      GetPrivateProfileStringA("sftp","pkcs11Path","",sb,sizeof(sb),g_sessionsPath.c_str()); g_cfgPkcs11Path=sb; }
    // S-05: CA user certificate path
    { char sb[1024];
      GetPrivateProfileStringA("sftp","certPath","",sb,sizeof(sb),g_sessionsPath.c_str()); g_cfgCertPath=sb; }
    // macdonald-15 跳板机配置
    g_cfgJumpPort = GetPrivateProfileIntA("sftp","jumpPort",22,g_sessionsPath.c_str());
    { char sb[1024];
      GetPrivateProfileStringA("sftp","jumpUser","",sb,sizeof(sb),g_sessionsPath.c_str()); g_cfgJumpUser=sb;
      GetPrivateProfileStringA("sftp","jumpHost","",sb,sizeof(sb),g_sessionsPath.c_str()); g_cfgJumpHost=sb; }
    {   // P2#37: lastPort/lastHost/lastUser/lastProto were written but never read.
        char sb[512];
        GetPrivateProfileStringA("settings","lastHost","",sb,sizeof(sb),g_sessionsPath.c_str());
        if(sb[0]) g_host=sb;
        GetPrivateProfileStringA("settings","lastUser","",sb,sizeof(sb),g_sessionsPath.c_str());
        if(sb[0]) g_user=sb;
        GetPrivateProfileStringA("settings","lastProto","",sb,sizeof(sb),g_sessionsPath.c_str());
        if(sb[0]) g_proto=sb;
        int lp=GetPrivateProfileIntA("settings","lastPort",0,g_sessionsPath.c_str());
        if(lp>0&&lp<=65535) g_port=lp;
    }
    char lastdir[1024];
    GetPrivateProfileStringA("settings","lastLocalDir","",lastdir,sizeof(lastdir),g_sessionsPath.c_str());
    if(lastdir[0]){ DWORD a=GetFileAttributesW(utf8ToWide(std::string(lastdir)).c_str());
        if((a!=INVALID_FILE_ATTRIBUTES) && (a&FILE_ATTRIBUTE_DIRECTORY)){ g_localDir=lastdir; } }
    // I-14: restore rate limit + scheduled start.
    g_rateLimitKBs=GetPrivateProfileIntA("settings","rateLimitKBs",0,g_sessionsPath.c_str());
    if(g_rateLimitKBs<0) g_rateLimitKBs=0;
    if(g_rateLimitKBs>1024*1024) g_rateLimitKBs=1024*1024;   // sanity cap
    g_schedEnabled=GetPrivateProfileIntA("settings","schedEnabled",0,g_sessionsPath.c_str());
    { char sb[64]; GetPrivateProfileStringA("settings","schedTime","",sb,sizeof(sb),g_sessionsPath.c_str()); g_schedTime=sb; }
    // F-04: restore the active filter and named rule sets.
    { char sb[1024];
      GetPrivateProfileStringA("settings","fileFilter","",sb,sizeof(sb),g_sessionsPath.c_str()); g_fileFilter=sb; }
    g_filterRules.clear();
    int fcnt=GetPrivateProfileIntA("filters","count",0,g_sessionsPath.c_str());
    for(int i=0;i<fcnt && i<64;i++){
        char key[32], nm[128], pt[1024];
        sprintf(key,"name%d",i);  GetPrivateProfileStringA("filters",key,"",nm,sizeof(nm),g_sessionsPath.c_str());
        sprintf(key,"pat%d",i);   GetPrivateProfileStringA("filters",key,"",pt,sizeof(pt),g_sessionsPath.c_str());
        if(nm[0]){ FilterRule r; r.name=nm; r.pattern=pt; g_filterRules.push_back(r); }
    }
    g_filterCur=GetPrivateProfileIntA("filters","cur",-1,g_sessionsPath.c_str());
    // F-05: restore saved folder-sync rules and the active rule selection.
    g_syncRules.clear();
    { int scnt=GetPrivateProfileIntA("sync","count",0,g_sessionsPath.c_str());
      for(int i=0;i<scnt && i<64;i++){
        char key[32], nm[128];
        sprintf(key,"name%d",i); GetPrivateProfileStringA("sync",key,"",nm,sizeof(nm),g_sessionsPath.c_str());
        if(!nm[0]) continue;
        SyncRule r; r.name=nm;
        sprintf(key,"dir%d",i);  r.dir=GetPrivateProfileIntA("sync",key,0,g_sessionsPath.c_str());
        sprintf(key,"rec%d",i);  r.recurse=GetPrivateProfileIntA("sync",key,1,g_sessionsPath.c_str())!=0;
        sprintf(key,"del%d",i);  r.del=GetPrivateProfileIntA("sync",key,0,g_sessionsPath.c_str())!=0;
        g_syncRules.push_back(r);
      } }
    g_syncRuleCur=GetPrivateProfileIntA("sync","cur",-1,g_sessionsPath.c_str());
    // G-08: restore persisted column widths ("w0,w1,..." per pane, 96-dpi px).
    for(int li=0; li<CLW_LIST_COUNT; ++li){
        const char* key = li==CLW_LOC ? "colWLoc" : li==CLW_REM ? "colWRem"
                         : li==CLW_QUEUE ? "colWQueue" : "colWSess";
        char buf[256]={0};
        GetPrivateProfileStringA("settings",key,"",buf,sizeof(buf),g_sessionsPath.c_str());
        if(!buf[0]) continue;
        // 先解析到临时数组并计数：仅当读到的宽度个数等于当前列数时才采用，
        // 否则整组回退内置默认。旧版本 INI（如队列 9 列）会让第 10 列宽度为 0，
        // 造成列被压缩/挤出可视区并出现水平滚动条（验收 §6.2 要求 10 列全部可见）。
        int cnt=g_colWCount[li], tmp[12]={0}, n=0;
        char* p=buf;
        while(n<cnt && *p){
            int v=atoi(p); if(v>0) tmp[n]=v;
            ++n;
            char* c=strchr(p,','); if(!c) break; p=c+1;
        }
        if(n==cnt){ for(int i=0;i<cnt;++i) g_colW[li][i]=tmp[i]; }
    }
    // G-08: restore persisted column display order ("slot0col,slot1col,...").
    // The session-property table is fixed (no drag reorder), so skip CLW_SESS.
    for(int li=0; li<CLW_LIST_COUNT; ++li){
        if(li==CLW_SESS) continue;
        const char* key = li==CLW_LOC ? "colOrderLoc" : li==CLW_REM ? "colOrderRem"
                         : "colOrderQueue";
        char buf[256]={0};
        GetPrivateProfileStringA("settings",key,"",buf,sizeof(buf),g_sessionsPath.c_str());
        if(!buf[0]) continue;
        int n=0; char* p=buf;
        while(n<g_colWCount[li] && *p){
            int v=atoi(p);
            if(v>=0 && v<g_colWCount[li]) g_colOrder[li][n]=v;
            ++n;
            char* c=strchr(p,','); if(!c) break; p=c+1;
        }
        // 校验：仅当读到的序列是 0..n-1 的完整排列时才采用，否则保留默认身份
        // 序列。旧版本 INI（如队列 10 列）列数不匹配会直接忽略，保留默认。
        int cnt=g_colWCount[li];
        if(n!=cnt){ continue; }               // 列数不匹配 → 保留默认
        std::vector<char> seen(cnt,0); bool perm=true;
        for(int i=0;i<cnt;++i){ int v=g_colOrder[li][i];
            if(v<0||v>=cnt||seen[v]){ perm=false; break; } seen[v]=1; }
        if(!perm){                            // 非排列 → 回退身份序列
            for(int i=0;i<cnt;++i) g_colOrder[li][i]=i;
        }
    }
}
static void saveAppSettings(){
    char b[32];
    sprintf(b,"%d",g_remoteEnc);    WritePrivateProfileStringA("settings","remoteEnc",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_xferMode);     WritePrivateProfileStringA("settings","transferMode",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_modeZ);        WritePrivateProfileStringA("settings","modeZ",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_overwritePolicy); WritePrivateProfileStringA("settings","overwritePolicy",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_maxConcurrent);WritePrivateProfileStringA("settings","maxConcurrent",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_verifyTls);    WritePrivateProfileStringA("settings","verifyTls",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_pasvMode);     WritePrivateProfileStringA("settings","pasvMode",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_showHidden);  WritePrivateProfileStringA("settings","showHidden",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_preserveTs);  WritePrivateProfileStringA("settings","preserveTs",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_confirmDel);  WritePrivateProfileStringA("settings","confirmDel",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_restoreSess); WritePrivateProfileStringA("settings","restoreSess",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_logToFile);   WritePrivateProfileStringA("settings","logToFile",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_logLevel);    WritePrivateProfileStringA("settings","logLevel",b,g_sessionsPath.c_str());
    sprintf(b,"%d",(int)g_lang);   WritePrivateProfileStringA("settings","lang",b,g_sessionsPath.c_str());  // P2#36
    sprintf(b,"%d",g_resume);      WritePrivateProfileStringA("settings","resume",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_keepAlive);   WritePrivateProfileStringA("settings","keepAlive",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_keepAliveSec);WritePrivateProfileStringA("settings","keepAliveSec",b,g_sessionsPath.c_str());
    // I-15: sound notifications
    sprintf(b,"%d",g_soundDone);   WritePrivateProfileStringA("settings","soundDone",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_soundError);  WritePrivateProfileStringA("settings","soundError",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_theme);       WritePrivateProfileStringA("settings","theme",b,g_sessionsPath.c_str());  // L-09
    sprintf(b,"%d",g_thumbSize);   WritePrivateProfileStringA("settings","thumbSize",b,g_sessionsPath.c_str());  // F-03
    WritePrivateProfileStringA("settings","editorPath",g_editorPath.c_str(),g_sessionsPath.c_str());  // F-01
    sprintf(b,"%d",g_cfgSocksVer);    WritePrivateProfileStringA("socks","ver",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_cfgSocksPort);   WritePrivateProfileStringA("socks","port",b,g_sessionsPath.c_str());
    WritePrivateProfileStringA("socks","addr",g_cfgSocksAddr.c_str(),g_sessionsPath.c_str());
    WritePrivateProfileStringA("socks","user",g_cfgSocksUser.c_str(),g_sessionsPath.c_str());
    {   // P-13: never write the SOCKS password in clear. When the vault is locked
        // we cannot distinguish "cleared" from "not yet decrypted", so keep the
        // stored ciphertext; when unlocked, honour an explicit clear.
        std::string enc;
        if(g_cfgSocksPass.empty()){
            enc = (g_masterEnabled && !g_masterV3KeyValid) ? g_cfgSocksPassStored : std::string();
        } else {
            enc=mpEncryptField(g_cfgSocksPass);
            if(enc.empty()) enc=g_cfgSocksPassStored;
        }
        WritePrivateProfileStringA("socks","pass",enc.c_str(),g_sessionsPath.c_str()); }
    WritePrivateProfileStringA("socks","exclude",g_cfgSocksExclude.c_str(),g_sessionsPath.c_str());  // T-11
    sprintf(b,"%d",g_cfgCipher);      WritePrivateProfileStringA("sftp","cipher",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_cfgSftpCompress);WritePrivateProfileStringA("sftp","compress",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_cfgUseKey);      WritePrivateProfileStringA("sftp","useKey",b,g_sessionsPath.c_str());
    WritePrivateProfileStringA("sftp","keyPath",g_cfgKeyPath.c_str(),g_sessionsPath.c_str());
    // S-04: PKCS#11 配置持久化
    sprintf(b,"%d",g_cfgUsePkcs11);   WritePrivateProfileStringA("sftp","usePkcs11",b,g_sessionsPath.c_str());
    WritePrivateProfileStringA("sftp","pkcs11Path",g_cfgPkcs11Path.c_str(),g_sessionsPath.c_str());
    // S-05: CA user certificate path
    WritePrivateProfileStringA("sftp","certPath",g_cfgCertPath.c_str(),g_sessionsPath.c_str());
    { char jb[16]; sprintf(jb,"%d",g_cfgJumpPort); WritePrivateProfileStringA("sftp","jumpPort",jb,g_sessionsPath.c_str()); }
    WritePrivateProfileStringA("sftp","jumpUser",g_cfgJumpUser.c_str(),g_sessionsPath.c_str());
    WritePrivateProfileStringA("sftp","jumpHost",g_cfgJumpHost.c_str(),g_sessionsPath.c_str());
    WritePrivateProfileStringA("settings","lastLocalDir",g_localDir.c_str(),g_sessionsPath.c_str());
    sprintf(b,"%d",g_port);         WritePrivateProfileStringA("settings","lastPort",b,g_sessionsPath.c_str());
    WritePrivateProfileStringA("settings","lastHost",g_host.c_str(),g_sessionsPath.c_str());
    WritePrivateProfileStringA("settings","lastUser",g_user.c_str(),g_sessionsPath.c_str());
    WritePrivateProfileStringA("settings","lastProto",g_proto.c_str(),g_sessionsPath.c_str());
    // I-14: rate limit + scheduled start persist across sessions.
    sprintf(b,"%d",g_rateLimitKBs); WritePrivateProfileStringA("settings","rateLimitKBs",b,g_sessionsPath.c_str());
    sprintf(b,"%d",g_schedEnabled); WritePrivateProfileStringA("settings","schedEnabled",b,g_sessionsPath.c_str());
    WritePrivateProfileStringA("settings","schedTime",g_schedTime.c_str(),g_sessionsPath.c_str());
    // F-04: persist the active filter and named rule sets.
    WritePrivateProfileStringA("settings","fileFilter",g_fileFilter.c_str(),g_sessionsPath.c_str());
    { char cnt[16]; sprintf(cnt,"%d",(int)g_filterRules.size());
      WritePrivateProfileStringA("filters","count",cnt,g_sessionsPath.c_str());
      for(int i=0;i<(int)g_filterRules.size();i++){
        char key[32];
        sprintf(key,"name%d",i); WritePrivateProfileStringA("filters",key,g_filterRules[i].name.c_str(),g_sessionsPath.c_str());
        sprintf(key,"pat%d",i);  WritePrivateProfileStringA("filters",key,g_filterRules[i].pattern.c_str(),g_sessionsPath.c_str());
      }
      char ck[16]; sprintf(ck,"%d",g_filterCur);
      WritePrivateProfileStringA("filters","cur",ck,g_sessionsPath.c_str()); }
    // F-05: persist saved folder-sync rules and the active rule selection.
    { char cnt[16]; sprintf(cnt,"%d",(int)g_syncRules.size());
      WritePrivateProfileStringA("sync","count",cnt,g_sessionsPath.c_str());
      for(int i=0;i<(int)g_syncRules.size();i++){
        char key[32], val[16];
        sprintf(key,"name%d",i); WritePrivateProfileStringA("sync",key,g_syncRules[i].name.c_str(),g_sessionsPath.c_str());
        sprintf(key,"dir%d",i);  sprintf(val,"%d",g_syncRules[i].dir);       WritePrivateProfileStringA("sync",key,val,g_sessionsPath.c_str());
        sprintf(key,"rec%d",i);  sprintf(val,"%d",g_syncRules[i].recurse?1:0); WritePrivateProfileStringA("sync",key,val,g_sessionsPath.c_str());
        sprintf(key,"del%d",i);  sprintf(val,"%d",g_syncRules[i].del?1:0);   WritePrivateProfileStringA("sync",key,val,g_sessionsPath.c_str());
      }
      char ck[16]; sprintf(ck,"%d",g_syncRuleCur);
      WritePrivateProfileStringA("sync","cur",ck,g_sessionsPath.c_str()); }
    // G-08: persist the current column widths ("w0,w1,..." per pane).
    for(int li=0; li<CLW_LIST_COUNT; ++li){
        const char* key = li==CLW_LOC ? "colWLoc" : li==CLW_REM ? "colWRem"
                         : li==CLW_QUEUE ? "colWQueue" : "colWSess";
        char buf[256]={0}; int off=0;
        for(int i=0;i<g_colWCount[li];++i){
            int v=g_colW[li][i];
            if(v<=0){ HWND lv=g_colWList[li]; if(lv) v=ListView_GetColumnWidth(lv,i); }
            int n=sprintf(buf+off,"%s%d",i?",":"",v); if(n>0) off+=n;
        }
        WritePrivateProfileStringA("settings",key,buf,g_sessionsPath.c_str());
    }
    // G-08: persist the current column display order (drag-reorderable panes only).
    for(int li=0; li<CLW_LIST_COUNT; ++li){
        if(li==CLW_SESS) continue;
        const char* key = li==CLW_LOC ? "colOrderLoc" : li==CLW_REM ? "colOrderRem"
                         : "colOrderQueue";
        HWND lv=g_colWList[li];
        char buf[256]={0};
        if(!lv){ continue; }   // pane not created yet: keep existing value
        int ord[9]={0};
        ListView_GetColumnOrderArray(lv,g_colWCount[li],ord);
        int off=0;
        for(int i=0;i<g_colWCount[li];++i){
            int n=sprintf(buf+off,"%s%d",i?",":"",ord[i]); if(n>0) off+=n;
        }
        WritePrivateProfileStringA("settings",key,buf,g_sessionsPath.c_str());
    }
}
static const char* encName(int e){ return e==1?"GBK":(e==2?"Shift-JIS":"UTF-8"); }

// ---- Settings dialog (encoding, transfer mode, overwrite policy, concurrency, PASV) ----
static void logLine(const std::string& m,int level=LOG_INFO);   // forward decl (defined later)
static std::string selectedName(HWND lv);    // fwd decl (defined later)
static std::string remoteJoin(const std::string& dir,const std::string& name);  // fwd decl
static int queueAdd(HWND hwnd,XferDir dir,const std::string& name,const std::string& local,const std::string& remote,unsigned long long total,int parentId=0,bool isDir=false,unsigned long long remoteMtime=0,unsigned long long ownerTabId=0);  // fwd decl
static void maybeFinishDirectoryTask(int pid,int generation=0); // UI thread, g_qMutex held
static void updateTaskRow(int id);             // UI thread, g_qMutex held
static void queueUpdateBar(int taskId);        // UI thread, g_qMutex held
static INT_PTR CALLBACK settingsDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:{
            // V-01: localize settings dialog text per language.
            DlgSetCaption(dlg,DK_SETTINGS_TITLE);
            SetDlgItemTextW(dlg,2007,DW(DK_CHARSET).c_str());
            SetDlgItemTextW(dlg,2008,DW(DK_XFERMODE).c_str());
            SetDlgItemTextW(dlg,2009,DW(DK_OVERWRITE).c_str());
            SetDlgItemTextW(dlg,2010,DW(DK_CONCURRENT).c_str());
            SetDlgItemTextW(dlg,2005,DW(DK_PASV).c_str());
            SetDlgItemTextW(dlg,2006,DW(DK_VERIFY_TLS).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_OK).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            HWND e=GetDlgItem(dlg,2001);
            for(int i=0;i<3;i++) SendMessageW(e,CB_ADDSTRING,0,(LPARAM)DW(DK_ENC_UTF8+i).c_str());
            SendMessageW(e,CB_SETCURSEL,g_remoteEnc,0);
            HWND md=GetDlgItem(dlg,2002);
            for(int i=0;i<2;i++) SendMessageW(md,CB_ADDSTRING,0,(LPARAM)DW(DK_MODE_BINARY+i).c_str());
            SendMessageW(md,CB_SETCURSEL,g_xferMode,0);
            HWND ov=GetDlgItem(dlg,2003);
            for(int i=0;i<4;i++) SendMessageW(ov,CB_ADDSTRING,0,(LPARAM)DW(DK_OVW_ASK+i).c_str());
            SendMessageW(ov,CB_SETCURSEL,g_overwritePolicy,0);
            HWND cc=GetDlgItem(dlg,2004);
            for(int i=1;i<=10;i++){ char b[8]; sprintf(b,"%d",i); SendMessageA(cc,CB_ADDSTRING,0,(LPARAM)b); }
            SendMessageA(cc,CB_SETCURSEL,g_maxConcurrent-1,0);
            CheckDlgButton(dlg,2005,g_pasvMode?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,2006,g_verifyTls?BST_CHECKED:BST_UNCHECKED);
            SetDlgItemTextW(dlg,2011,DW(DK_MODEZ).c_str());
            CheckDlgButton(dlg,2011,g_modeZ?BST_CHECKED:BST_UNCHECKED);
            return TRUE; }
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                g_remoteEnc    =(int)SendMessageA(GetDlgItem(dlg,2001),CB_GETCURSEL,0,0);
                g_xferMode     =(int)SendMessageA(GetDlgItem(dlg,2002),CB_GETCURSEL,0,0);
                g_overwritePolicy=(int)SendMessageA(GetDlgItem(dlg,2003),CB_GETCURSEL,0,0);
                g_maxConcurrent=(int)SendMessageA(GetDlgItem(dlg,2004),CB_GETCURSEL,0,0)+1;
                g_pasvMode     =IsDlgButtonChecked(dlg,2005)==BST_CHECKED?1:0;
                g_verifyTls    =IsDlgButtonChecked(dlg,2006)==BST_CHECKED?1:0;
                g_modeZ        =IsDlgButtonChecked(dlg,2011)==BST_CHECKED?1:0;
                saveAppSettings();
                logLine(std::string("Settings saved: enc=")+D(DK_ENC_UTF8+g_remoteEnc)+" mode="+D(DK_MODE_BINARY+g_xferMode)+" overwrite="+D(DK_OVW_ASK+g_overwritePolicy));
                EndDialog(dlg,IDOK); return TRUE;
            }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
#include "dlg_settings.inc"

// V-03: About box from the 115 dialog resource.
static INT_PTR CALLBACK aboutProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    if(m==WM_INITDIALOG){ DlgSetCaption(dlg,DK_ABOUT_TITLE); return TRUE; }
    if(m==WM_COMMAND&&(LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL)){ EndDialog(dlg,IDOK); return TRUE; }
    if(m==WM_CLOSE){ EndDialog(dlg,IDOK); return TRUE; }
    return FALSE;
}
static void aboutDlg(){
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(115),g_mainHwnd,aboutProc,0);
}
static void showSettings(HWND hwnd){
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(102),hwnd,settingsDlgProc,0);
}
static void showOptions(HWND h){ DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(100),h,optionsDlgProc,0); }
static void showPrefs(HWND h){ DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(103),h,prefsDlgProc,0); }
// 查看→主题（Xftp 8 对齐）：切换浅色/深色，弹重启确认。
static void showTheme(HWND hwnd){
    // 弹菜单列出两个内置主题，当前主题打勾。
    HMENU m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING|(g_theme==0?MF_CHECKED:0),1,L"Light (浅色)");
    AppendMenuW(m,MF_STRING|(g_theme==1?MF_CHECKED:0),2,L"Dark (深色)");
    POINT pt; GetCursorPos(&pt);
    int cmd=(int)TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,nullptr);
    DestroyMenu(m);
    if(cmd==0) return;
    int newTheme=(cmd==2)?1:0;
    if(newTheme==g_theme) return;
    // Xftp 提示：切换主题需要重新启动。
    const wchar_t* msg = g_lang==LANG_ZH
        ? L"更改主题需要重新启动 craftFtp。是否继续？"
        : L"Changing the theme requires a restart of craftFtp. Continue?";
    const wchar_t* title = g_lang==LANG_ZH ? L"主题" : L"Theme";
    int r=MessageBoxW(hwnd,msg,title,MB_YESNO|MB_ICONQUESTION);
    if(r==IDYES){ g_theme=newTheme; saveAppSettings();
        // 保存并重启
        wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr,exe,MAX_PATH);
        STARTUPINFOW si{}; PROCESS_INFORMATION pi{};
        CreateProcessW(exe,nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi);
        if(pi.hProcess) CloseHandle(pi.hProcess);
        if(pi.hThread) CloseHandle(pi.hThread);
        DestroyWindow(hwnd);
    }
}
static void showXfer(HWND h){ DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(104),h,xferDlgProc,0); }
static void showSocks(HWND h){ DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(105),h,socksDlgProc,0); }
static void showSftp(HWND h){ DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(106),h,sftpDlgProc,0); }

// P0#15: the timer must never do blocking I/O. NOOP/readReply can block up to
// 60s and the SFTP path needs the session lock, which a transfer can hold for a
// whole file — both froze the UI. The timer only decides WHEN; the worker does
// the actual heartbeat. g_keepAliveQueued prevents piling up heartbeats while
// the worker is busy.
static volatile LONG g_keepAliveQueued=0;
static void keepAliveTick(){
    static DWORD lastSent=0;
    if(!g_keepAlive) return;
    if(g_busy) return;                       // never interleave with a transfer
    DWORD now=GetTickCount();
    DWORD interval=(DWORD)((g_keepAliveSec>0?g_keepAliveSec:30)*1000);
    if(lastSent==0){ lastSent=now; return; }
    if(now-lastSent<interval) return;
    if(InterlockedCompareExchange(&g_keepAliveQueued,1,0)!=0) return;
    lastSent=now;
    enqueue(WC_KEEPALIVE);
}

// ---- T-08: worker asks the UI thread how to resolve a destination conflict ----
// The worker blocks on g_cflAnsReady; the UI thread shows the conflict dialog and
// writes back the chosen action. "Apply to all" latches g_cflApplyAll so the rest
// of the batch is resolved without prompting.
static void cflInit(){
    g_cflReqReady=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    g_cflAnsReady=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    g_cflMutex=CreateMutexW(nullptr,FALSE,nullptr);
}
// S-06: initialize the host-key confirmation events (called from WM_CREATE).
static void hkInit(){
    g_hkReqReady=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    g_hkMutex=CreateMutexW(nullptr,FALSE,nullptr);
    g_mfaReqReady=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    g_mfaMutex=CreateMutexW(nullptr,FALSE,nullptr);
}
static std::string genUniqueName(const std::string& name){
    std::string stem=name, ext;
    size_t dot=name.find_last_of('.');
    if(dot!=std::string::npos && dot>0){ stem=name.substr(0,dot); ext=name.substr(dot); }
    for(int k=1;k<1000;++k){
        char sfx[16]; sprintf(sfx,"(%d)",k);
        std::string cand=stem+sfx+ext;
        // A candidate collides only if some queued/active task already uses it.
        bool clash=false;
        WaitForSingleObject(g_qMutex,INFINITE);
        for(auto& kv:g_tasks) if(kv.second.name==cand){ clash=true; break; }
        ReleaseMutex(g_qMutex);
        if(!clash) return cand;
    }
    return name;
}
// Worker-side unique-name generation that also consults the actual destination
// (remote SIZE for uploads, GetFileAttributes for downloads) so the Rename policy
// never picks a name that already exists on the wire. Called from the worker thread.
// For SFTP the parent directory is listed ONCE and the candidate set is checked in
// memory — launching an sftp.exe per candidate would be prohibitively slow.
static std::string genUniqueNameChecked(const std::string& name,bool isUpload,const std::string& dir){
    std::string stem=name, ext;
    size_t dot=name.find_last_of('.');
    if(dot!=std::string::npos && dot>0){ stem=name.substr(0,dot); ext=name.substr(dot); }
    // Pre-fetch the remote listing once (SFTP) so the loop below is pure memory.
    std::vector<FileInfo> remoteListed;
    bool remoteListedValid=false;
    if(isUpload && g_useSftp){
        if(sftpList(g_mainHwnd,dir.empty()?"/":dir,remoteListed)) remoteListedValid=true;
    }
    for(int k=1;k<10000;++k){
        char sfx[16]; sprintf(sfx,"(%d)",k);
        std::string cand=stem+sfx+ext;
        bool clash=false;
        if(isUpload){
            if(g_useSftp){
                if(remoteListedValid)
                    for(auto& f:remoteListed) if(f.name==cand){ clash=true; break; }
                // If the listing failed, fall through and accept the name (the
                // transfer itself will surface any real collision).
            } else {
                if(g_ftp.remoteSize(dir+cand)>=0) clash=true;
            }
        } else {
            if(GetFileAttributesW(utf8ToWide(dir+cand).c_str())!=INVALID_FILE_ATTRIBUTES) clash=true;
        }
        if(!clash) return cand;
    }
    return name;
}
// ---- T-08: conflict resolution dialog (UI thread) ----
// Buttons: Overwrite / Skip / Rename / Cancel. A checkbox latches the choice for
// the rest of the batch. Returns RA_OVERWRITE/RA_SKIP/RA_RENAME; cancel -> skip.
struct CflCtx { CflReq req; ResAct act; bool applyAll; };
static INT_PTR CALLBACK cflDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM lp){
    // The template param lp is only valid at WM_INITDIALOG; later messages pass a
    // control handle. Stash the context in DWLP_USER so WM_COMMAND/WM_CLOSE stay safe.
    if(m==WM_INITDIALOG){
        SetWindowLongPtrW(dlg,DWLP_USER,(LONG_PTR)lp);
    }
    CflCtx* ctx=(CflCtx*)GetWindowLongPtrW(dlg,DWLP_USER);
    switch(m){
        case WM_INITDIALOG: {
            DlgSetCaption(dlg,DK_CFL_TITLE);
            // "The destination file already exists:" + the conflicting path.
            std::wstring msg=DW(ctx->req.isUpload?DK_UP_EXISTS:DK_CFL_EXISTS);
            msg+=L"\r\n";
            msg+=(ctx->req.isUpload?utf8ToWide(ctx->req.remote):utf8ToWide(ctx->req.local));
            SetDlgItemTextW(dlg,5100,msg.c_str());
            SetDlgItemTextW(dlg,5102,DW(DK_RENAME_TO).c_str());
            std::string uniq=genUniqueName(ctx->req.name);
            SetDlgItemTextW(dlg,5106,utf8ToWide(uniq).c_str());
            SendMessageW(GetDlgItem(dlg,5106),EM_SETLIMITTEXT,260,0);
            CheckDlgButton(dlg,5105,BST_UNCHECKED);
            SetFocus(GetDlgItem(dlg,IDOK));
            return FALSE; }
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK||LOWORD(wp)==5103||LOWORD(wp)==5104||LOWORD(wp)==5107){
                ctx->act = LOWORD(wp)==IDOK?RA_OVERWRITE:(LOWORD(wp)==5103?RA_SKIP:
                           (LOWORD(wp)==5107?RA_RESUME:RA_RENAME));
                ctx->applyAll = IsDlgButtonChecked(dlg,5105)==BST_CHECKED;
                if(ctx->act==RA_RENAME){
                    int n=(int)SendMessageW(GetDlgItem(dlg,5106),WM_GETTEXTLENGTH,0,0);
                    std::wstring w(n>0?n:0,L'\0');
                    if(n>0) GetWindowTextW(GetDlgItem(dlg,5106),&w[0],n+1);
                    ctx->req.newName=wideToUtf8(w);
                    if(ctx->req.newName.empty()) ctx->act=RA_SKIP;   // blank -> skip
                }
                EndDialog(dlg,IDOK); return TRUE;
            }
            if(LOWORD(wp)==IDCANCEL){ ctx->act=RA_SKIP; ctx->applyAll=false; EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: ctx->act=RA_SKIP; ctx->applyAll=false; EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
// Builds the conflict dialog at runtime (no .rc resource) and shows it.
// Control ids: 5100 msg, 5102 "New name" label, 5106 rename edit,
// IDOK=Overwrite, 5103=Skip, 5104=Rename, 5105=apply-to-all checkbox.
static void showConflictDialog(HWND parent,CflCtx& ctx){
    HGLOBAL hg=GlobalAlloc(GMEM_ZEROINIT,8192); LPDLGTEMPLATE t=(LPDLGTEMPLATE)hg;
    t->style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER;
    t->dwExtendedStyle=0; t->cdit=9; t->cx=390; t->cy=150;
    WORD* w=(WORD*)(t+1); *w++=0; *w++=0; *w++=0;        // menu/class/title = none
    // Emits one dialog item: 0xFFFF-prefixed class + 0-terminated title.
    #define CFL_ITEM(cls,style_,x_,y_,cx_,cy_,id_,title_) { \
        DLGITEMTEMPLATE* it=(DLGITEMTEMPLATE*)(((DWORD_PTR)w+3)&~3); \
        it->style=(style_); it->dwExtendedStyle=0; it->x=(x_); it->y=(y_); \
        it->cx=(cx_); it->cy=(cy_); it->id=(id_); \
        WORD* iw=(WORD*)(it+1); *iw++=0xFFFF; *iw++=(WORD)(cls); \
        std::wstring _s=(title_); int _cl=(int)_s.size(); \
        *iw++=(WORD)_cl; if(_cl) memcpy(iw,_s.c_str(),_cl*2); \
        iw=(WORD*)((char*)iw+_cl*2); *iw++=0; *iw++=0; w=iw; }
    std::wstring msg=DW(ctx.req.isUpload?DK_UP_EXISTS:DK_CFL_EXISTS);
    msg+=L"\r\n";
    msg+=(ctx.req.isUpload?utf8ToWide(ctx.req.remote):utf8ToWide(ctx.req.local));
    CFL_ITEM(0x0082, WS_CHILD|WS_VISIBLE|WS_GROUP, 10,8,370,36, 5100, msg)               // static text
    CFL_ITEM(0x0082, WS_CHILD|WS_VISIBLE,          10,50,150,10, 5101, DW(DK_CFL_PROMPT))// prompt
    CFL_ITEM(0x0082, WS_CHILD|WS_VISIBLE,          10,70,58,10,  5102, DW(DK_RENAME_TO)) // "New name:"
    CFL_ITEM(0x0081, WS_CHILD|WS_VISIBLE|WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL, 70,68,310,14, 5106,
             utf8ToWide(genUniqueName(ctx.req.name)))                                    // edit
    CFL_ITEM(0x0080, WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_PUSHBUTTON|BS_DEFPUSHBUTTON, 10,96,86,14, IDOK,    DW(DK_CFL_OVERWRITE))
    CFL_ITEM(0x0080, WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_PUSHBUTTON,                 100,96,86,14, 5107,   DW(DK_CFL_RESUME))
    CFL_ITEM(0x0080, WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_PUSHBUTTON,                 190,96,86,14, 5103,   DW(DK_CFL_SKIP))
    CFL_ITEM(0x0080, WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_PUSHBUTTON,                 280,96,100,14,5104,   DW(DK_CFL_RENAME))
    CFL_ITEM(0x0080, WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_AUTOCHECKBOX,               10,118,290,12, 5105,  DW(DK_CFL_APPLYALL))
    #undef CFL_ITEM
    // The template caption is empty; set the real title after creation.
    INT_PTR r=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),(LPCDLGTEMPLATE)hg,parent,cflDlgProc,(LPARAM)&ctx);
    GlobalFree(hg);
    if(r!=IDOK){ ctx.act=RA_SKIP; ctx.applyAll=false; }
    // If the user renamed, the worker expects a plain file name to substitute.
}
// Worker side: allocate a private request, signal the UI, block on THIS
// request's event. H-07: no more shared answer slot, so concurrent transfers
// cannot steal each other's Overwrite/Skip decision.
static void askConflict(HWND h,const std::string& name,const std::string& a,
                        const std::string& b,bool isUpload,CflAns& ans){
    (void)h;
    auto rq=std::make_shared<CflReq>();
    rq->name=name; rq->local=isUpload?a:b;
    rq->remote=isUpload?b:a; rq->isUpload=isUpload;
    rq->newName.clear();
    rq->ansEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);  // manual reset
    WaitForSingleObject(g_cflMutex,INFINITE);
    g_cflPending.push_back(rq);
    ReleaseMutex(g_cflMutex);
    SetEvent(g_cflReqReady);
    // Wait for the UI to answer (or process exit) — the worker is idle anyway.
    for(;;){
        if(WaitForSingleObject(rq->ansEvent,500)==WAIT_OBJECT_0) break;
        if(g_exiting){ ans.act=RA_SKIP; ans.applyAll=false; ans.newName.clear(); break; }
    }
    ans=rq->ans;                 // shared_ptr keeps the object alive if the UI
    CloseHandle(rq->ansEvent);   // is still inspecting it during shutdown
    if(ans.applyAll){
        g_cflApplyAll=(ans.act==RA_OVERWRITE)?1:(ans.act==RA_SKIP?2:(ans.act==RA_RENAME?3:(ans.act==RA_RESUME?4:0)));
    }
}
// ---- T-08: UI thread answers the worker's conflict prompt ----
static void askConflictUI(HWND h){
    WaitForSingleObject(g_cflMutex,INFINITE);
    if(g_cflPending.empty()){ ReleaseMutex(g_cflMutex); return; }
    auto rq=g_cflPending.front();
    g_cflPending.pop_front();
    ReleaseMutex(g_cflMutex);
    CflCtx ctx; ctx.act=RA_SKIP; ctx.applyAll=false; ctx.req=*rq;
    showConflictDialog(h,ctx);
    // Write the answer back to the requesting worker only.
    rq->ans.act=ctx.act; rq->ans.applyAll=ctx.applyAll;
    rq->ans.newName=(ctx.act==RA_RENAME)?ctx.req.newName:std::string();
    SetEvent(rq->ansEvent);
}

// ---- S-06: UI thread answers the worker's host-key prompt (WM_APP_HOSTKEY) ----
// Shows a Yes(remember)/No(this time)/Cancel(reject) prompt with the server's
// fingerprint and writes the answer back to the blocked worker.
static void askHostKeyUI(HWND h){
    std::shared_ptr<HostKeyReq> req;
    WaitForSingleObject(g_hkMutex,INFINITE);
    if(!g_hkPending.empty()){ req=g_hkPending.front(); g_hkPending.pop_front(); }
    ReleaseMutex(g_hkMutex);
    if(!req) return;
    std::wstring msg = DW(DK_HK_UNKNOWN) + L"\n\n"
        + DW(DK_HOST) + L" " + utf8ToWide(req->hostPort) + L"\n"
        + DW(DK_HK_ALGO) + L": " + utf8ToWide(req->typeStr) + L"\n"
        + DW(DK_HK_FP) + L": SHA256:" + utf8ToWide(req->fingerprint) + L"\n\n"
        + DW(DK_HK_HINT) + L"\n\n"
        + L"[" + DW(DK_HK_REMEMBER) + L"]  /  [" + DW(DK_HK_THIS) + L"]  /  [" + DW(DK_HK_REJECT) + L"]";
    int r = MessageBoxW(h, msg.c_str(), DW(DK_HK_TITLE).c_str(), MB_YESNOCANCEL|MB_ICONQUESTION);
    if(r == IDYES) req->act = 1;        // remember + trust
    else if(r == IDNO) req->act = 0;    // this time only
    else req->act = -1;                 // cancel / reject
    SetEvent(req->ansEvent);
}

// ---- MFA/password dialog visuals: same style system as craftShell ----------
// craftShell (src/app.cpp DrawMfaPrompt / DrawDialogBanner) uses an ImGui
// modal: #F0F0F0 content, 1px #A0A0A0 border, a green rounded person badge,
// and 87x26 right-aligned buttons with a blue-framed default. craftFtp is a
// plain Win32 dialog, so replicate that look with GDI while keeping native
// EDIT controls (input handling stays untouched and crash-safe).
static const COLORREF kDlgContentBg = RGB(240,240,240);   // craftShell 240
static const COLORREF kDlgBorder    = RGB(160,160,160);   // craftShell group border
static const COLORREF kDlgBadgeGreen= RGB(0x6F,0xB2,0x3F); // craftShell auth badge
static const COLORREF kDlgText      = RGB(32,32,32);
static const COLORREF kDlgBlue      = RGB(0,120,215);     // craftShell primary button

// Green rounded square + white person silhouette (craftShell DrawAuthBadgeIcon).
static void drawAuthBadge(HDC dc,int x,int y,int sz){
    HBRUSH gb=CreateSolidBrush(kDlgBadgeGreen);
    HBRUSH wb=CreateSolidBrush(RGB(255,255,255));
    RECT r{x,y,x+sz,y+sz};
    HPEN oldPen=(HPEN)SelectObject(dc,GetStockObject(NULL_PEN));
    HBRUSH oldBr=(HBRUSH)SelectObject(dc,gb);
    RoundRect(dc,r.left,r.top,r.right,r.bottom,(int)(sz*0.16f),(int)(sz*0.16f));
    int cx=x+sz/2;
    int hr=(int)(sz*0.13f);
    RECT head{cx-hr,y+(int)(sz*0.19f),cx+hr,y+(int)(sz*0.19f)+hr*2};
    SelectObject(dc,wb); Ellipse(dc,head.left,head.top,head.right,head.bottom);
    int bw=(int)(sz*0.40f);
    RECT body{cx-bw/2,y+(int)(sz*0.50f),cx+bw/2,y+(int)(sz*0.80f)};
    RoundRect(dc,body.left,body.top,body.right,body.bottom,(int)(sz*0.12f),(int)(sz*0.12f));
    SelectObject(dc,oldBr); SelectObject(dc,oldPen);
    DeleteObject(gb); DeleteObject(wb);
}

// Owner-draw OK/Cancel: 87x26 look, blue 2px frame on the default (OK).
static void drawAuthButton(DRAWITEMSTRUCT* ds,bool primary){
    HDC dc=ds->hDC; RECT rc=ds->rcItem;
    bool hot=(ds->itemState & ODS_HOTLIGHT)!=0 || (ds->itemState & ODS_SELECTED)!=0;
    COLORREF fill = primary ? (hot?RGB(0,105,190):RGB(240,248,255))
                            : (hot?RGB(232,232,232):RGB(240,240,240));
    HBRUSH br=CreateSolidBrush(fill); FillRect(dc,&rc,br); DeleteObject(br);
    HPEN pen=CreatePen(PS_SOLID,primary?2:1,primary?kDlgBlue:kDlgBorder);
    HPEN op=(HPEN)SelectObject(dc,pen);
    Rectangle(dc,rc.left,rc.top,rc.right,rc.bottom);
    SelectObject(dc,op); DeleteObject(pen);
    int id=primary?DK_OK:DK_CANCEL;
    std::wstring txt=DW(id);   // DK_* keys use D()/DW(), not W() (S_* keyspace)
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,kDlgText);
    DrawTextW(dc,txt.c_str(),(int)txt.size(),&rc,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
}

// ---- MFA: UI dialog answers the worker's keyboard-interactive challenge ----
// ---- JumpServer asset search panel (resource 122) -------------------------
// Address-bar asset picker for large asset sets. Populated from g_assetServers
// (already on the UI thread via WM_APP_ASSETS). Filtering is a case-insensitive
// substring match on name/group/path; result goes back as a path to navRemote.
struct AssetSearchCtx {
    std::vector<int> filtered;   // indices into g_assetServers
    std::string outPath;
};
static void assetSearchRefill(HWND dlg,AssetSearchCtx* ctx,const std::wstring& query){
    HWND lb=GetDlgItem(dlg,4602);
    if(!lb) return;
    SendMessageW(lb,LB_RESETCONTENT,0,0);
    ctx->filtered.clear();
    auto lower=[](wchar_t c){ return (c>=L'A'&&c<=L'Z')?(wchar_t)(c-L'A'+L'a'):c; };
    std::wstring q(query); for(wchar_t& c:q) c=lower(c);
    for(size_t i=0;i<g_assetServers.size();++i){
        const AssetEntry& a=g_assetServers[i];
        std::wstring hay=utf8ToWide(a.name)+L" "+utf8ToWide(a.group)+L" "+utf8ToWide(a.path);
        for(wchar_t& c:hay) c=lower(c);
        if(!q.empty() && hay.find(q)==std::wstring::npos) continue;
        std::wstring label=utf8ToWide(a.name);
        if(!a.group.empty()) label+=L"  ["+utf8ToWide(a.group)+L"]";
        if(a.path==g_remoteDir) label+=L"  [current]";
        int pos=(int)SendMessageW(lb,LB_ADDSTRING,0,(LPARAM)label.c_str());
        // LBS_SORT reorders visible rows, so bind the real g_assetServers index
        // as item data — LB_GETCURSEL alone would pick the wrong server.
        if(pos!=LB_ERR) SendMessageW(lb,LB_SETITEMDATA,pos,(LPARAM)i);
        ctx->filtered.push_back((int)i);
    }
    wchar_t buf[64]; swprintf(buf,64,L"%d servers",(int)ctx->filtered.size());
    SetDlgItemTextW(dlg,4603,buf);
}
static INT_PTR CALLBACK assetSearchProc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        AssetSearchCtx* ctx=(AssetSearchCtx*)lp;
        SetWindowLongPtrW(dlg,DWLP_USER,(LONG_PTR)ctx);
        SetDlgItemTextW(dlg,4600,L"Type to filter, then pick a server:");
        assetSearchRefill(dlg,ctx,L"");
        SetFocus(GetDlgItem(dlg,4601));
        return FALSE;
    }
    AssetSearchCtx* ctx=(AssetSearchCtx*)GetWindowLongPtrW(dlg,DWLP_USER);
    if(msg==WM_COMMAND){
        int id=LOWORD(wp), code=HIWORD(wp);
        if(id==4601 && code==EN_CHANGE){
            wchar_t buf[256]; GetDlgItemTextW(dlg,4601,buf,256);
            if(ctx) assetSearchRefill(dlg,ctx,buf);
            return TRUE;
        }
        if((id==4602 && code==LBN_DBLCLK)||id==IDOK){
            HWND lb=GetDlgItem(dlg,4602);
            int sel=(int)SendMessageW(lb,LB_GETCURSEL,0,0);
            if(sel!=LB_ERR){
                LRESULT data=SendMessageW(lb,LB_GETITEMDATA,sel,0);
                if(ctx && data>=0 && data<(LRESULT)g_assetServers.size())
                    ctx->outPath=g_assetServers[(size_t)data].path;
            }
            EndDialog(dlg,IDOK); return TRUE;
        }
        if(id==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
    }
    if(msg==WM_CTLCOLORDLG || msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLORLISTBOX || msg==WM_CTLCOLORBTN){
        HDC dc=(HDC)wp; SetBkMode(dc,TRANSPARENT);
        if(msg!=WM_CTLCOLORBTN) SetTextColor(dc,kDlgText);
        static HBRUSH bg=nullptr; if(!bg) bg=CreateSolidBrush(kDlgContentBg);
        return (LRESULT)bg;
    }
    if(msg==WM_CTLCOLOREDIT){
        HDC dc=(HDC)wp; SetBkColor(dc,RGB(255,255,255)); SetTextColor(dc,kDlgText);
        static HBRUSH eb=nullptr; if(!eb) eb=CreateSolidBrush(RGB(255,255,255));
        return (LRESULT)eb;
    }
    return FALSE;
}
static bool showAssetSearch(HWND parent,std::string& outPath){
    AssetSearchCtx ctx;
    INT_PTR r=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(122),parent,assetSearchProc,(LPARAM)&ctx);
    if(r==IDOK && !ctx.outPath.empty()){ outPath=ctx.outPath; return true; }
    return false;
}

static INT_PTR CALLBACK mfaDlgProc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    // CRASH FIX: DialogBoxParamW's lp is valid ONLY during WM_INITDIALOG.
    // For every later message lp holds an unrelated value (e.g. the control
    // HWND for WM_COMMAND). Using it as MfaReq* dereferences a bogus pointer
    // and raises c0000005 inside the COMCTL32 dialog callback (c000041d).
    // Persist the request in DWLP_USER at init and read it back afterwards.
    MfaReq* req=(MfaReq*)GetWindowLongPtrW(dlg,DWLP_USER);
    const int edits[]={4321,4322,4323,4324};
    const int labels[]={4311,4312,4313,4314};
    // craftShell-style visuals -------------------------------------------------
    if(msg==WM_MEASUREITEM){
        MEASUREITEMSTRUCT* mi=(MEASUREITEMSTRUCT*)lp;
        if(mi && mi->CtlType==ODT_BUTTON){ mi->itemWidth=87; mi->itemHeight=26; return TRUE; }
    }
    if(msg==WM_DRAWITEM){
        DRAWITEMSTRUCT* ds=(DRAWITEMSTRUCT*)lp;
        if(ds && ds->CtlType==ODT_BUTTON){
            drawAuthButton(ds, ds->CtlID==IDOK); return TRUE;
        }
    }
    if(msg==WM_CTLCOLORDLG || msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLORBTN){
        HDC dc=(HDC)wp;
        SetBkMode(dc,TRANSPARENT);
        if(msg!=WM_CTLCOLORBTN) SetTextColor(dc,kDlgText);
        static HBRUSH dlgBg=nullptr;
        if(!dlgBg) dlgBg=CreateSolidBrush(kDlgContentBg);
        return (LRESULT)dlgBg;
    }
    if(msg==WM_CTLCOLOREDIT){
        HDC dc=(HDC)wp;
        SetBkColor(dc,RGB(255,255,255));
        SetTextColor(dc,kDlgText);
        static HBRUSH editBg=nullptr;
        if(!editBg) editBg=CreateSolidBrush(RGB(255,255,255));
        return (LRESULT)editBg;
    }
    if(msg==WM_PAINT){
        PAINTSTRUCT ps; HDC dc=BeginPaint(dlg,&ps);
        RECT rc; GetClientRect(dlg,&rc);
        HBRUSH bg=CreateSolidBrush(kDlgContentBg); FillRect(dc,&rc,bg); DeleteObject(bg);
        // Green auth badge at top-left, same position/role as craftShell.
        drawAuthBadge(dc,DPI(12),DPI(13),DPI(32));
        // craftShell wraps the server instruction in a 1px-bordered read-only
        // box. Outline the info static (4301) to match instead of a naked label.
        HPEN pen=CreatePen(PS_SOLID,1,kDlgBorder);
        HPEN op=(HPEN)SelectObject(dc,pen);
        HBRUSH noBrush=(HBRUSH)SelectObject(dc,GetStockObject(NULL_BRUSH));
        HWND info=GetDlgItem(dlg,4301);
        if(info){
            RECT ir; GetWindowRect(info,&ir);
            POINT o{ir.left,ir.top}; ScreenToClient(dlg,&o);
            Rectangle(dc,o.x-DPI(4),o.y-DPI(3),ir.right-ir.left+o.x+DPI(4),ir.bottom-ir.top+o.y+DPI(3));
        }
        SelectObject(dc,noBrush); SelectObject(dc,op); DeleteObject(pen);
        EndPaint(dlg,&ps);
        return TRUE;
    }
    if(msg==WM_INITDIALOG){
        req=(MfaReq*)lp;
        SetWindowLongPtrW(dlg,DWLP_USER,(LONG_PTR)req);
        if(!req) return FALSE;
        // craftShell: MFA title bar shows the server-supplied user name. The
        // password prompt reuses this dialog and instead supplies an explicit
        // title ("Password"), so prefer title, then name, then generic.
        std::wstring caption;
        if(!req->title.empty())      caption=utf8ToWide(req->title);
        else if(!req->name.empty())  caption=utf8ToWide(req->name);
        else                         caption=DW(DK_MFA_TITLE);
        SetWindowTextW(dlg,caption.c_str());
        SetDlgItemTextW(dlg,4330,L"Show Contents");   // craftShell hardcodes English
        // craftShell: a single read-only multiline box holds instruction + every
        // prompt. Input boxes are full-width with no left-side labels.
        std::wstring info;
        if(!req->instruction.empty()) info=utf8ToWide(req->instruction);
        for(size_t i=0;i<req->prompts.size() && i<4;++i){
            if(!info.empty()) info+=L"\n";
            std::string p=req->prompts[i].empty()?("Verify "+std::to_string(i+1)):req->prompts[i];
            info+=utf8ToWide(p);
        }
        SetDlgItemTextW(dlg,4301,info.c_str());
        for(int i=0;i<4;++i){
            ShowWindow(GetDlgItem(dlg,labels[i]),SW_HIDE);
            if((size_t)i<req->prompts.size()){
                SendMessageW(GetDlgItem(dlg,edits[i]),EM_SETPASSWORDCHAR,(WPARAM)'*',0);
            }else{
                ShowWindow(GetDlgItem(dlg,edits[i]),SW_HIDE);
            }
        }
        SetTimer(dlg,1,120000,nullptr);   // never let the worker wait forever
        return TRUE;
    }
    if(msg==WM_TIMER){ if(req) req->ok=false; EndDialog(dlg,IDCANCEL); return TRUE; }
    if(msg==WM_COMMAND){
        int id=LOWORD(wp);
        if(id==4330){
            bool plain=IsDlgButtonChecked(dlg,4330)==BST_CHECKED;
            for(int i=0;i<4;++i){ HWND e=GetDlgItem(dlg,edits[i]);
                if(e){ SendMessageW(e,EM_SETPASSWORDCHAR,plain?0:(WPARAM)'*',0);
                       InvalidateRect(e,nullptr,TRUE); } }
            return TRUE;
        }
        if(id==IDOK || id==IDCANCEL){
            if(!req){ EndDialog(dlg,id); return TRUE; }
            req->ok=(id==IDOK);
            if(req->ok){
                req->answers.clear();
                for(size_t i=0;i<req->prompts.size() && i<4;++i){
                    wchar_t b[256]={0};
                    GetDlgItemTextW(dlg,edits[i],b,256);
                    req->answers.push_back(wideToUtf8(b));
                }
            }
            KillTimer(dlg,1);
            EndDialog(dlg,id); return TRUE;
        }
    }
    if(msg==WM_CLOSE){ if(req) req->ok=false; EndDialog(dlg,IDCANCEL); return TRUE; }
    return FALSE;
}

// ---- Full SSH user-authentication dialog (Xshell style, resource 121) ------
// Lets the user pick password / public-key / keyboard-interactive and supply
// credentials in one place, replacing the bare password prompt. Uses the same
// MfaReq queue + DWLP_USER safety as mfaDlgProc.
static void authEnableSection(HWND dlg,int method){
    EnableWindow(GetDlgItem(dlg,4511),method==0);
    EnableWindow(GetDlgItem(dlg,4512),method==0);
    EnableWindow(GetDlgItem(dlg,4521),method==1);
    EnableWindow(GetDlgItem(dlg,4522),method==1);
    EnableWindow(GetDlgItem(dlg,4523),method==1);
    EnableWindow(GetDlgItem(dlg,4524),method==1);
    EnableWindow(GetDlgItem(dlg,4525),method==1);
}
static void authFillKeys(HWND dlg,const std::wstring& selected){
    HWND cb=GetDlgItem(dlg,4522);
    if(!cb) return;
    SendMessageW(cb,CB_RESETCONTENT,0,0);
    wchar_t up[MAX_PATH]={0};
    DWORD n=GetEnvironmentVariableW(L"USERPROFILE",up,MAX_PATH);
    if(n && n<MAX_PATH){
        std::wstring dir=std::wstring(up)+L"\\.ssh";
        WIN32_FIND_DATAW fd; HANDLE h=FindFirstFileW((dir+L"\\id_*").c_str(),&fd);
        if(h!=INVALID_HANDLE_VALUE){
            do{
                if(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                std::wstring name=fd.cFileName;
                if(name.size()>4 && name.compare(name.size()-4,4,L".pub")==0) continue;
                SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)(dir+L"\\"+name).c_str());
            }while(FindNextFileW(h,&fd));
            FindClose(h);
        }
    }
    if(!selected.empty()) SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)selected.c_str());
    if(SendMessageW(cb,CB_GETCOUNT,0,0)>0) SendMessageW(cb,CB_SETCURSEL,0,0);
}
static INT_PTR CALLBACK authDlgProc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    MfaReq* req=(MfaReq*)GetWindowLongPtrW(dlg,DWLP_USER);
    if(msg==WM_MEASUREITEM){
        MEASUREITEMSTRUCT* mi=(MEASUREITEMSTRUCT*)lp;
        if(mi && mi->CtlType==ODT_BUTTON){ mi->itemWidth=87; mi->itemHeight=26; return TRUE; }
    }
    if(msg==WM_DRAWITEM){
        DRAWITEMSTRUCT* ds=(DRAWITEMSTRUCT*)lp;
        if(ds && ds->CtlType==ODT_BUTTON){ drawAuthButton(ds,ds->CtlID==IDOK); return TRUE; }
    }
    if(msg==WM_CTLCOLORDLG || msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLORBTN){
        HDC dc=(HDC)wp; SetBkMode(dc,TRANSPARENT);
        if(msg!=WM_CTLCOLORBTN) SetTextColor(dc,kDlgText);
        static HBRUSH bg=nullptr; if(!bg) bg=CreateSolidBrush(kDlgContentBg);
        return (LRESULT)bg;
    }
    if(msg==WM_CTLCOLOREDIT){
        HDC dc=(HDC)wp; SetBkColor(dc,RGB(255,255,255)); SetTextColor(dc,kDlgText);
        static HBRUSH eb=nullptr; if(!eb) eb=CreateSolidBrush(RGB(255,255,255));
        return (LRESULT)eb;
    }
    if(msg==WM_PAINT){
        PAINTSTRUCT ps; HDC dc=BeginPaint(dlg,&ps);
        RECT rc; GetClientRect(dlg,&rc);
        HBRUSH bg=CreateSolidBrush(kDlgContentBg); FillRect(dc,&rc,bg); DeleteObject(bg);
        int bsz=DPI(34), bx=rc.right-DPI(20)-bsz, by=DPI(38);
        drawAuthBadge(dc,bx,by,bsz);
        EndPaint(dlg,&ps); return TRUE;
    }
    if(msg==WM_INITDIALOG){
        req=(MfaReq*)lp;
        SetWindowLongPtrW(dlg,DWLP_USER,(LONG_PTR)req);
        if(!req) return FALSE;
        // All captions are set here (not in the .rc) so the resource script
        // stays ASCII-only — rc.exe mis-parses UTF-8 captions without /utf-8.
        SetWindowTextW(dlg,L"SSH用户身份验证");
        SetDlgItemTextW(dlg,4500,L"远程主机:");
        SetDlgItemTextW(dlg,4502,L"登录名:");
        SetDlgItemTextW(dlg,4504,L"服务器类型:");
        SetDlgItemTextW(dlg,4506,L"请在下面选择恰当的身份验证方法并提供登录所需的信息。");
        SetDlgItemTextW(dlg,4510,L"Password(P)");
        SetDlgItemTextW(dlg,4511,L"密码(W):");
        SetDlgItemTextW(dlg,4520,L"Public Key(U)");
        SetDlgItemTextW(dlg,4521,L"用户密钥(K):");
        SetDlgItemTextW(dlg,4523,L"浏览(B)...");
        SetDlgItemTextW(dlg,4524,L"密码(P):");
        SetDlgItemTextW(dlg,4530,L"Keyboard Interactive(I)");
        SetDlgItemTextW(dlg,4531,L"使用键盘输入用户身份验证。");
        SetDlgItemTextW(dlg,4540,L"记住密码(R)");
        SetDlgItemTextW(dlg,IDOK,L"确定");
        SetDlgItemTextW(dlg,IDCANCEL,L"取消");
        SetDlgItemTextW(dlg,4501,utf8ToWide(req->host).c_str());
        SetDlgItemTextW(dlg,4503,utf8ToWide(req->user).c_str());
        SetDlgItemTextW(dlg,4505,utf8ToWide(req->serverType).c_str());
        int m=req->authMethod; if(m<0||m>2) m=0;
        CheckDlgButton(dlg,4510+m,BST_CHECKED);
        authEnableSection(dlg,m);
        authFillKeys(dlg,utf8ToWide(req->keyPath));
        if(!req->keyPath.empty())
            SetDlgItemTextW(dlg,4512,utf8ToWide(req->keyPath).c_str());
        CheckDlgButton(dlg,4540,req->remember?BST_CHECKED:BST_UNCHECKED);
        SetTimer(dlg,1,120000,nullptr);   // never block the worker forever
        SetFocus(GetDlgItem(dlg,m==0?4512:(m==1?4522:4510)));
        return FALSE;
    }
    if(msg==WM_TIMER){ if(req) req->ok=false; EndDialog(dlg,IDCANCEL); return TRUE; }
    if(msg==WM_COMMAND){
        int id=LOWORD(wp);
        if(id==4510||id==4520||id==4530){
            int m=(id==4510)?0:((id==4520)?1:2);
            authEnableSection(dlg,m);
            SetFocus(GetDlgItem(dlg,m==0?4512:(m==1?4522:4510)));
            return TRUE;
        }
        if(id==4523){  // browse private key
            wchar_t path[MAX_PATH]={0};
            OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=dlg;
            ofn.lpstrFilter=L"Private key (*.*)\0*.*\0\0";
            ofn.lpstrFile=path; ofn.nMaxFile=MAX_PATH;
            ofn.lpstrTitle=L"选择私钥文件";
            ofn.Flags=OFN_FILEMUSTEXIST|OFN_HIDEREADONLY;
            if(GetOpenFileNameW(&ofn)){
                HWND cb=GetDlgItem(dlg,4522);
                int pos=(int)SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)path);
                SendMessageW(cb,CB_SETCURSEL,pos,0);
            }
            return TRUE;
        }
        if(id==IDOK||id==IDCANCEL){
            if(!req){ EndDialog(dlg,id); return TRUE; }
            req->ok=(id==IDOK);
            if(req->ok){
                req->authMethod=IsDlgButtonChecked(dlg,4510)==BST_CHECKED?0:
                                (IsDlgButtonChecked(dlg,4520)==BST_CHECKED?1:2);
                wchar_t b[512]={0};
                GetDlgItemTextW(dlg,4512,b,512); req->answers.push_back(wideToUtf8(b));
                req->keyPass.clear();
                GetDlgItemTextW(dlg,4525,b,512); req->keyPass=wideToUtf8(b);
                req->keyPath.clear();
                HWND cb=GetDlgItem(dlg,4522); int sel=(int)SendMessageW(cb,CB_GETCURSEL,0,0);
                if(sel!=CB_ERR){
                    int len=(int)SendMessageW(cb,CB_GETLBTEXTLEN,sel,0);
                    if(len>0 && len<512){ SendMessageW(cb,CB_GETLBTEXT,sel,(LPARAM)b); req->keyPath=wideToUtf8(b); }
                }
                req->remember=IsDlgButtonChecked(dlg,4540)==BST_CHECKED;
            }
            KillTimer(dlg,1);
            EndDialog(dlg,id); return TRUE;
        }
    }
    if(msg==WM_CLOSE){ if(req) req->ok=false; EndDialog(dlg,IDCANCEL); return TRUE; }
    return FALSE;
}
static void askMfaUI(HWND h){
    std::shared_ptr<MfaReq> req;
    WaitForSingleObject(g_mfaMutex,INFINITE);
    if(!g_mfaPending.empty()){ req=g_mfaPending.front(); g_mfaPending.pop_front(); }
    ReleaseMutex(g_mfaMutex);
    if(!req) return;
    // The local shared_ptr keeps the request alive if the worker times out
    // before this dialog is dismissed.
    if(req->kind==1)
        DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(121),h,authDlgProc,(LPARAM)req.get());
    else
        DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(120),h,mfaDlgProc,(LPARAM)req.get());
    SetEvent(req->ansEvent);
}

// ---- T-04 并发传输核心 -----------------------------------------------------
// runUpload/runDownload encapsulate the wire transfer for one file. `ftp` is the
// control connection to use for FTP (the transfer thread's own, or g_ftp when
// running inline on the control worker). SFTP uses the per-tab in-process
// libssh2 session guarded by that tab's own lock (sftp.inc), so different tabs
// transfer concurrently while one tab's channel stays serialised. `ftp` is
// unused on the SFTP path.
// Returns true when the file actually transferred (not skipped).
// G-07: per-task scheduled start. If the task carries its own HH:MM, the worker
// waits until that minute before beginning (checking the exit flag each step).
static void waitTaskSchedule(int taskId){
    if(taskId<=0) return;
    std::string stime;
    WaitForSingleObject(g_qMutex,INFINITE);
    auto it=g_tasks.find(taskId);
    if(it!=g_tasks.end()) stime=it->second.schedTime;
    ReleaseMutex(g_qMutex);
    if(stime.empty()) return;
    for(;;){
        if(InterlockedCompareExchange(&g_exiting,0,0)) return;
        SYSTEMTIME st; GetLocalTime(&st);
        char cur[8]; sprintf(cur,"%02d:%02d",st.wHour,st.wMinute);
        if(stime==cur) return;
        Sleep(500);
    }
}
static bool runUpload(HWND h,const Work& w,Ftp* ftp){
    if(w.generation>0 && w.taskId>0){
        WaitForSingleObject(g_qMutex,INFINITE);
        auto it=g_tasks.find(w.taskId); bool stale=(it==g_tasks.end() || it->second.generation!=w.generation);
        ReleaseMutex(g_qMutex);
        if(stale) return false;
    }
    postState(h,w.taskId,XS_ACTIVE,w.generation);
    std::string dest=w.b;                       // remote path actually used
    std::string expectedMtimeToken;
    if(w.taskId>0){
        WaitForSingleObject(g_qMutex,INFINITE);
        auto it=g_tasks.find(w.taskId);
        if(it!=g_tasks.end()) expectedMtimeToken=it->second.remoteMtimeToken;
        ReleaseMutex(g_qMutex);
    }
    dbgLine("runUpload","task="+std::to_string(w.taskId)+" local="+w.a+" dest="+dest+" name="+w.c);
    bool skip=false;
    std::string rdir=dest; size_t rsl=rdir.find_last_of('/');
    std::string rbase=(rsl==std::string::npos)?dest:rdir.substr(rsl+1);
    std::string rparent=(rsl==std::string::npos)?std::string("/"):rdir.substr(0,rsl+1);
    bool remoteExists=false;
    unsigned long long remoteSize=0;
    if(g_useSftp){
        LIBSSH2_SFTP_ATTRIBUTES a{};
        if(sftpStat(dest,a)){ remoteExists=true; remoteSize=a.filesize; }
    } else if(g_useWebdav){
        unsigned long long sz=0;
        int exists=g_webdav.stat(dest,sz);
        if(exists<0){ postLog(h,"WebDAV: cannot verify destination; transfer aborted",LOG_ERROR); setTaskReason(w.taskId,L(S_R_FAILED),w.generation); postState(h,w.taskId,XS_ERROR,w.generation); return false; }
        if(exists>0){ remoteExists=true; remoteSize=sz; }
    } else if(ftp){
        long long rs=ftp->remoteSize(dest);
        if(rs>=0){
            remoteExists=true; remoteSize=(unsigned long long)rs;
            expectedMtimeToken=ftp->remoteMtime(dest);
            if(w.taskId>0){
                WaitForSingleObject(g_qMutex,INFINITE);
                auto it=g_tasks.find(w.taskId);
                if(it!=g_tasks.end()) it->second.remoteMtimeToken=expectedMtimeToken;
                ReleaseMutex(g_qMutex);
            }
        }
    }
    int existMode=XFER_EXIST_DEFAULT;
    if(remoteExists && (g_overwritePolicy==3 || g_cflApplyAll==3)) existMode=XFER_EXIST_RENAME;
    else if(remoteExists && (g_overwritePolicy==2 || g_cflApplyAll==2)) existMode=XFER_EXIST_SKIP;
    else if(remoteExists && g_cflApplyAll==1) existMode=XFER_EXIST_OVERWRITE;
    else if(remoteExists && g_cflApplyAll==2) existMode=XFER_EXIST_SKIP;
    else if(remoteExists && g_cflApplyAll==3) existMode=XFER_EXIST_RENAME;
    else if(remoteExists && g_cflApplyAll==4) existMode=XFER_EXIST_RESUME;
    else if(remoteExists && g_overwritePolicy==1) existMode=XFER_EXIST_OVERWRITE;
    else if(remoteExists){
        CflAns ans; askConflict(h,w.c,w.a,dest,true,ans);
        if(ans.act==RA_SKIP){ skip=true; existMode=XFER_EXIST_SKIP; }
        else if(ans.act==RA_RESUME) existMode=XFER_EXIST_RESUME;
        else if(ans.act==RA_OVERWRITE) existMode=XFER_EXIST_OVERWRITE;
        else if(ans.act==RA_RENAME){
            std::string dir=dest; size_t sl=dir.find_last_of('/');
            dir=(sl==std::string::npos)?std::string():dir.substr(0,sl+1);
            if(!ans.newName.empty() && ans.newName.find_first_of("/\\")==std::string::npos &&
               ans.newName!="." && ans.newName!=".."){
                dest=dir+ans.newName; existMode=XFER_EXIST_OVERWRITE;
            } else existMode=XFER_EXIST_RENAME;
            remoteSize=0;
        }
    }
    if(existMode==XFER_EXIST_RENAME && !skip){
        dest = rparent + genUniqueNameChecked(rbase,true,rparent);
        remoteSize=0;
        postLog(h,"Renamed (auto): "+w.c+" -> "+dest);
    }
    if(existMode==XFER_EXIST_OVERWRITE) remoteSize=0;
    if(existMode==XFER_EXIST_SKIP) skip=true;
    bool ok=false;
    g_xferErr.clear();
    if(!skip) ok = g_useSftp ? sftpPut(h,w.a,dest,w.c,w.taskId,remoteSize,existMode)
               : (g_useWebdav ? webdavPut(h,w.a,dest,w.c,w.taskId,remoteSize,existMode)
               : ftp->stor(h,w.a,dest,w.c,w.taskId,remoteSize,existMode,expectedMtimeToken));
    if(w.taskId>0){
        WaitForSingleObject(g_qMutex,INFINITE);
        auto it=g_tasks.find(w.taskId);
        if(it!=g_tasks.end()){
            it->second.remote=dest;
            if(!skip) it->second.done=ok?it->second.total:it->second.done;
        }
        ReleaseMutex(g_qMutex);
    }
    if(!ok && !skip){
        std::string why=g_xferErr.empty()?std::string(L(S_R_FAILED)):g_xferErr;
        dbgLine("XFER-FAIL","upload task="+std::to_string(w.taskId)+" why="+why);
        setTaskReason(w.taskId,why,w.generation);
    }
    postState(h,w.taskId, skip?XS_DONE:(ok?XS_DONE:XS_ERROR),w.generation);
    return ok||skip;
}
static bool runDownload(HWND h,const Work& w,Ftp* ftp){
    if(w.generation>0 && w.taskId>0){
        WaitForSingleObject(g_qMutex,INFINITE);
        auto it=g_tasks.find(w.taskId); bool stale=(it==g_tasks.end() || it->second.generation!=w.generation);
        ReleaseMutex(g_qMutex);
        if(stale) return false;
    }
    // TEMP TEST HOOK: fail one child so the directory ends in ERROR and the
    // real retry path can be exercised.
    if(g_testDirRetry && g_testDirRetryRound==0 &&
       InterlockedCompareExchange(&g_testDirRetryInject,0,0)>0){
        InterlockedDecrement(&g_testDirRetryInject);
        postLog(h,"[TEST] injected download failure (retry scenario)",LOG_ERROR);
        postState(h,w.taskId,XS_ERROR,w.generation);
        return false;
    }
    postState(h,w.taskId,XS_ACTIVE,w.generation);
    dbgLine("WC_DOWNLOAD","enter remote="+w.a+" local="+w.b+" name="+w.c+" overwritePolicy="+std::to_string(g_overwritePolicy));
    std::string dest=w.b;                       // local path actually used
    // G-07: a per-task download-folder override wins over the queue-time path.
    if(w.taskId>0){
        std::string tdir;
        WaitForSingleObject(g_qMutex,INFINITE);
        auto it=g_tasks.find(w.taskId);
        if(it!=g_tasks.end()) tdir=it->second.targetDir;
        ReleaseMutex(g_qMutex);
        if(!tdir.empty()){
            dest=tdir;
            if(dest.back()!='\\' && dest.back()!='/') dest+='\\';
            dest+=w.c;
            dbgLine("WC_DOWNLOAD","per-task target dir -> "+dest);
        }
    }
    bool skip=false;
    int existMode=XFER_EXIST_DEFAULT;
    DWORD ea=GetFileAttributesW(utf8ToWide(dest).c_str());
    bool lex=(ea!=INVALID_FILE_ATTRIBUTES)&&!(ea&FILE_ATTRIBUTE_DIRECTORY);
    if(lex){
        if(g_overwritePolicy==3 || g_cflApplyAll==3) existMode=XFER_EXIST_RENAME;
        else if(g_overwritePolicy==2 || g_cflApplyAll==2) existMode=XFER_EXIST_SKIP;
        else if(g_cflApplyAll==1 || g_overwritePolicy==1) existMode=XFER_EXIST_OVERWRITE;
        else if(g_cflApplyAll==2) existMode=XFER_EXIST_SKIP;
        else if(g_cflApplyAll==3) existMode=XFER_EXIST_RENAME;
        else if(g_cflApplyAll==4) existMode=XFER_EXIST_RESUME;
        else {
            CflAns ans; askConflict(h,w.c,dest,w.a,false,ans);
            if(ans.act==RA_SKIP){ skip=true; existMode=XFER_EXIST_SKIP; }
            else if(ans.act==RA_RESUME) existMode=XFER_EXIST_RESUME;
            else if(ans.act==RA_OVERWRITE) existMode=XFER_EXIST_OVERWRITE;
            else if(ans.act==RA_RENAME){
                std::string dir=dest; size_t sl=dir.find_last_of("\\/");
                dir=(sl==std::string::npos)?std::string():dir.substr(0,sl+1);
                if(!ans.newName.empty() && ans.newName.find_first_of("/\\")==std::string::npos &&
                   ans.newName!="." && ans.newName!=".."){
                    dest=dir+ans.newName; existMode=XFER_EXIST_OVERWRITE;
                } else existMode=XFER_EXIST_RENAME;
            }
        }
        if(existMode==XFER_EXIST_RENAME && !skip){
            std::string dir=dest; size_t sl=dir.find_last_of("\\/");
            dir=(sl==std::string::npos)?std::string():dir.substr(0,sl+1);
            dest=dir+genUniqueNameChecked(w.c,false,dir);
            postLog(h,"Renamed (auto): "+w.c+" -> "+dest);
        }
        if(existMode==XFER_EXIST_SKIP){ postLog(h,"Skipped (exists): "+w.c); skip=true; }
    }
    unsigned long long expectedSize=0, remoteMtime=0;
    if(w.taskId>0){
        WaitForSingleObject(g_qMutex,INFINITE);
        auto it=g_tasks.find(w.taskId);
        if(it!=g_tasks.end()){ expectedSize=it->second.total; remoteMtime=it->second.remoteMtime; }
        ReleaseMutex(g_qMutex);
    }
    bool ok=false;
    g_xferErr.clear();
    if(!skip) ok = g_useSftp ? sftpGet(h,w.a,dest,w.c,w.taskId,expectedSize,existMode)
               : (g_useWebdav ? webdavGet(h,w.a,dest,w.c,w.taskId,expectedSize,existMode)
               : ftp->retr(h,w.a,dest,w.c,w.taskId,expectedSize,existMode,remoteMtime));
    if(w.taskId>0){
        WaitForSingleObject(g_qMutex,INFINITE);
        auto it=g_tasks.find(w.taskId); if(it!=g_tasks.end()) it->second.local=dest;
        ReleaseMutex(g_qMutex);
    }
    if(!ok && !skip){
        std::string why=g_xferErr.empty()?std::string(L(S_R_FAILED)):g_xferErr;
        dbgLine("XFER-FAIL","download task="+std::to_string(w.taskId)+" local="+dest+" why="+why);
        setTaskReason(w.taskId,why,w.generation);
    }
    postState(h,w.taskId, skip?XS_DONE:(ok?XS_DONE:XS_ERROR),w.generation);
    return ok||skip;
}

// ---- T-04 传输线程池实现 ----------------------------------------------------
// Lazy-establish a transfer thread's own FTP control connection from the login
// snapshot taken when the main session connected. SFTP uses the shared per-tab
// in-process libssh2 session (serialised per tab by sftp.inc), so no per-file
// connection is created there; each tab owns its own session and lock.
static Ftp* xferGetConn(int slot,HWND h,unsigned long long wantGeneration){
    Ftp& f=g_xferFtp[slot];
    EnterCriticalSection(&g_xferCs);
    unsigned long long haveGeneration=slot<(int)g_xferConnGeneration.size()?g_xferConnGeneration[slot]:0;
    bool reusable=g_xferConnUp[slot] && f.connected && g_xferTabId[slot]==g_workerTabId &&
                  (!wantGeneration || haveGeneration==wantGeneration);
    if(reusable){
        LeaveCriticalSection(&g_xferCs);
        return &f;
    }
    // The calling slot is idle by construction. Closing outside the lock is
    // still safe because no other thread uses this Ftp object.
    bool wasConnected=f.connected;
    g_xferConnUp[slot]=false;
    LeaveCriticalSection(&g_xferCs);
    if(wasConnected) f.quit();
    const TabCtx& tc=curCtx();
    if(!g_exiting && !tc.useSftp && !tc.useWebdav){
        f.connected=f.connect_(h,tc.host,tc.port,tc.user,tc.pass);
        EnterCriticalSection(&g_xferCs);
        if(f.connected){
            g_xferConnUp[slot]=true;
            g_xferTabId[slot]=g_workerTabId;
            g_xferConnGeneration[slot]=tc.connGeneration;
        } else {
            g_xferTabId[slot]=0;
            g_xferConnGeneration[slot]=0;
        }
        LeaveCriticalSection(&g_xferCs);
        if(!f.connected) dbgLine("xferGetConn","slot connect failed");
    }
    return &f;
}
// One long-lived transfer worker per slot. Blocks on its wake event until a job
// is dispatched, executes the file transfer with its own connection, then
// reports completion and loops back.
static DWORD WINAPI xferThreadMain(LPVOID p){
    int slot=(int)(INT_PTR)p;
    g_inWorkerThread=true;   // S-09: resolve macros to g_workerTab on this thread
    for(;;){
        WaitForSingleObject(g_xferWake[slot],INFINITE);
        XferJob job;
        EnterCriticalSection(&g_xferCs);
        job=g_xferSlotJob[slot];
        LeaveCriticalSection(&g_xferCs);
        if(job.w.cmd==WC_QUIT) break;
        if(job.w.cmd==WC_UPLOAD || job.w.cmd==WC_DOWNLOAD){
            if(!tabBusyEnter(job.w.tabId)){
                WaitForSingleObject(g_qMutex,INFINITE);
                auto it=g_tasks.find(job.w.taskId);
                if(it!=g_tasks.end()){ it->second.state=XS_ERROR; it->second.reason=L(S_R_NOTCONN); }
                ReleaseMutex(g_qMutex);
                postState(job.h,job.w.taskId,XS_ERROR,job.w.generation);
            } else if(workConnStale(job.w)){
                postLog(job.h,"Session reconnected; stale queued transfer was not sent",LOG_ERROR);
                setTaskReason(job.w.taskId,L(S_R_STALE),job.w.generation);
                postState(job.h,job.w.taskId,XS_ERROR,job.w.generation);
                tabBusyLeave(job.w.tabId);
            } else {
            InterlockedIncrement(&g_xferActive);
            Ftp* ftp=(g_useSftp || g_useWebdav) ? nullptr : xferGetConn(slot,job.h,job.w.connGeneration);
            if(job.w.cmd==WC_UPLOAD) runUpload(job.h,job.w,ftp);
            else                     runDownload(job.h,job.w,ftp);
            InterlockedDecrement(&g_xferActive);
            tabBusyLeave(job.w.tabId);
            }
        }
        EnterCriticalSection(&g_xferCs);
        g_xferSlotBusy[slot]=false;
        LeaveCriticalSection(&g_xferCs);
        PostMessage(job.h,WM_APP_DONE,0,0);
    }
    return 0;
}
// Hand a file transfer to the next free transfer slot. Returns true if a slot
// took the job (the transfer runs concurrently); false if the pool is full.
static bool dispatchXfer(const Work& w){
    if(g_xferThreads.empty()) return false;
    EnterCriticalSection(&g_xferCs);
    for(size_t i=0;i<g_xferThreads.size();++i){
        if(!g_xferSlotBusy[i]){
            g_xferSlotJob[i].w=w; g_xferSlotJob[i].h=g_mainHwnd;
            g_xferSlotBusy[i]=true;
            SetEvent(g_xferWake[i]);
            LeaveCriticalSection(&g_xferCs);
            dbgLine("dispatchXfer","slot="+std::to_string(i)+" cmd="+std::to_string((int)w.cmd));
            return true;
        }
    }
    LeaveCriticalSection(&g_xferCs);
    return false;   // all slots busy -> caller falls back to inline
}
// Create the pool sized to g_maxConcurrent. The login snapshot is stored by the
// control worker on WC_CONNECT so each transfer thread can open its own
// independent connection later.
static void xferPoolInit(int n){
    if(n<1) n=1;
    EnterCriticalSection(&g_xferCs);
    if(!g_xferThreads.empty()){ LeaveCriticalSection(&g_xferCs); return; }
    g_xferFtp.resize(n); g_xferConnUp.assign(n,false); g_xferTabId.assign(n,0);
    g_xferConnGeneration.assign(n,0);
    g_xferWake.resize(n); g_xferSlotJob.resize(n); g_xferSlotBusy.assign(n,false);
    for(int i=0;i<n;++i){
        g_xferWake[i]=CreateEventA(nullptr,FALSE,FALSE,nullptr);
        g_xferThreads.push_back(CreateThread(nullptr,0,xferThreadMain,(LPVOID)(INT_PTR)i,0,nullptr));
    }
    LeaveCriticalSection(&g_xferCs);
    if(g_xferSemaphore) CloseHandle(g_xferSemaphore);
    g_xferSemaphore=CreateSemaphoreA(nullptr,n,n,nullptr);
    dbgLine("xferPoolInit","slots="+std::to_string(n));
}
static void xferPoolShutdown(){
    EnterCriticalSection(&g_xferCs);
    if(g_xferThreads.empty()){ LeaveCriticalSection(&g_xferCs); return; }
    size_t n=g_xferThreads.size();
    for(size_t i=0;i<n;++i){
        g_xferSlotJob[i].w.cmd=WC_QUIT; g_xferSlotJob[i].h=g_mainHwnd;
        SetEvent(g_xferWake[i]);
    }
    LeaveCriticalSection(&g_xferCs);
    // P0: unblock any transfer still parked in a network recv so its thread can
    // observe WC_QUIT and exit promptly instead of hitting the leak-on-timeout path.
    cancelAllTransfers();
    // P0: a worker inside runUpload/runDownload blocks on a network recv for up
    // to the socket timeout, so it may not honour WC_QUIT for several seconds.
    // We must NOT close its wake event or free g_xferFtp / g_xferConnUp /
    // g_xferSlotBusy until that thread has actually exited — otherwise the thread
    // waits on a recycled handle and indexes freed vectors (use-after-free). If a
    // thread is still busy after the budget, leak the pool: the process is exiting
    // and leaking a few handles is strictly safer than corrupting the heap.
    bool allExited=true;
    for(size_t i=0;i<n;++i){
        if(!g_xferThreads[i]) continue;
        if(WaitForSingleObject(g_xferThreads[i],5000)!=WAIT_OBJECT_0){ allExited=false; break; }
    }
    if(!allExited){
        g_abnormalThreadExit=true;
        dbgLine("xferPoolShutdown","worker still running at exit: leaking pool to avoid UAF");
        return;
    }
    for(size_t i=0;i<n;++i){
        if(g_xferThreads[i]) CloseHandle(g_xferThreads[i]);
        if(i<g_xferWake.size() && g_xferWake[i]) CloseHandle(g_xferWake[i]);
    }
    g_xferThreads.clear(); g_xferWake.clear();
    for(size_t i=0;i<g_xferFtp.size();++i) if(g_xferFtp[i].connected) g_xferFtp[i].quit();
    g_xferFtp.clear(); g_xferConnUp.clear(); g_xferSlotBusy.clear(); g_xferTabId.clear();
    g_xferConnGeneration.clear();
    if(g_xferSemaphore){ CloseHandle(g_xferSemaphore); g_xferSemaphore=nullptr; }
}

// I-12: scripted transfer helper. Called after a successful WC_CONNECT.
// If --upload was given, enqueue the file for upload and remember its
// task id so WM_APP_QSTATE can close the app (--exit) when it finishes.
// F-08: -upload-files:<f1>|<f2>|... enqueues every file in order.
// M-: queueAdd() updates the queue ListView (a UI-thread object). The worker
// used to call it directly from WC_CONNECT; marshal the operation to the UI.
static void i12MaybeAutoUploadAsync(HWND h,int port){
    auto* p=new int(port);
    if(!PostMessage(h,WM_APP_AUTOUPLOAD,0,(LPARAM)p)) delete p;
}
static void i12MaybeAutoUpload(HWND h,int port){
    if(getenv("CRAFTFTP_TEST_DIRRETRY")!=nullptr){ testDirRetryStart(h,port); return; } // TEMP TEST HOOK
    if(g_autorunUploadTaskId) return;
    // Batch upload (F-08 Shell menu): enqueue all files, remember the last id.
    if(!g_autorunUploadFiles.empty()){
        g_autorunTaskIds.clear();
        // Enable batch accounting before the first enqueue: a very fast local
        // FTP server may post completion while this loop is still running.
        g_autorunUploadTaskId=-1;
        for(auto&local:g_autorunUploadFiles){
            std::string rname;
            size_t slash=local.find_last_of("/\\");
            rname=(slash==std::string::npos?local:local.substr(slash+1));
            unsigned long long size=0;
            WIN32_FILE_ATTRIBUTE_DATA fad;
            if(GetFileAttributesExW(utf8ToWide(local).c_str(),GetFileExInfoStandard,&fad))
                size=((unsigned long long)fad.nFileSizeHigh<<32)|fad.nFileSizeLow;
            else { g_exitCode=2; logLine("Upload file not found: "+local,LOG_ERROR); }
            int tid=queueAdd(h,XD_UP,rname,local,rname,size);
            g_autorunTaskIds.push_back(tid);
            enqueue(WC_UPLOAD,local,rname,rname,port,tid);
        }
        g_autorunUploadTotal=(int)g_autorunTaskIds.size();
        g_autorunUploadDone=0;
        if(g_autorunTaskIds.empty() && g_autorunExit){
            g_autorunUploadTaskId=0;
            PostMessage(h,WM_CLOSE,0,0);
        }
        return;
    }
    if(g_autorunUploadLocal.empty()){
        if(g_autorunExit && g_autorunUploadFiles.empty() && g_autorunConnectHandled){
            g_exitCode=2;
            PostMessage(h,WM_CLOSE,0,0);
        }
        return;
    }
    std::string local=g_autorunUploadLocal;
    size_t slash=local.find_last_of("/\\");
    std::string rname=g_autorunUploadRemote.empty()?
        (slash==std::string::npos?local:local.substr(slash+1)) : g_autorunUploadRemote;
    unsigned long long size=0;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if(GetFileAttributesExW(utf8ToWide(local).c_str(),GetFileExInfoStandard,&fad))
        size=((unsigned long long)fad.nFileSizeHigh<<32)|fad.nFileSizeLow;
    else { g_exitCode=2; logLine("Upload file not found: "+local,LOG_ERROR); }
    int tid=queueAdd(h,XD_UP,rname,local,rname,size);
    g_autorunUploadTaskId=tid;
    enqueue(WC_UPLOAD,local,rname,rname,port,tid);
}

// ---- TEMP TEST HOOK: dir-download retry regression (see the block above) ----
static std::string testDirRetryEnv(const char* name){
    char buf[1024]={0};
    DWORD n=GetEnvironmentVariableA(name,buf,sizeof(buf));
    return (n>0 && n<sizeof(buf)) ? std::string(buf) : std::string();
}
static void testDirRetryStart(HWND h,int port){
    if(g_testDirRetryTaskId>0) return;          // already started
    std::string rdir=testDirRetryEnv("CRAFTFTP_TEST_RDIR");
    std::string ldir=testDirRetryEnv("CRAFTFTP_TEST_LDIR");
    if(rdir.empty()||ldir.empty()){
        logLine("[TEST] CRAFTFTP_TEST_RDIR / CRAFTFTP_TEST_LDIR not set",LOG_ERROR);
        g_exitCode=2; PostMessage(h,WM_CLOSE,0,0); return;
    }
    while(rdir.size()>1 && rdir.back()=='/') rdir.pop_back();
    // Answer conflicts automatically so the retry pass cannot block on a modal.
    g_overwritePolicy=1;
    g_testDirRetry=true;
    g_testDirRetryRound=0;
    g_testDirRetryTicks=0;
    InterlockedExchange(&g_testDirRetryInject,1);
    g_testDirRetryTaskId=queueAdd(h,XD_DOWN,"retrydir",ldir,rdir,0,0,true);
    enqueue(WC_DOWNLOAD_DIR,rdir,ldir,"",port,g_testDirRetryTaskId);
    SetTimer(h,kTestDirRetryTimer,500,nullptr);
    logLine("[TEST] recursive download "+rdir+" -> "+ldir+" task="+std::to_string(g_testDirRetryTaskId));
}
static void testDirRetryTick(HWND h){
    ++g_testDirRetryTicks;
    bool active=false;
    int queuedRows=0, doneChildren=0, dirState=-1, dirPending=-1;
    WaitForSingleObject(g_qMutex,INFINITE);
    for(auto& kv:g_tasks){
        const XferTask& t=kv.second;
        if(t.state==XS_QUEUED || t.state==XS_ACTIVE) active=true;
        if(t.state==XS_QUEUED) ++queuedRows;
        if(t.parentId==g_testDirRetryTaskId && t.state==XS_DONE) ++doneChildren;
    }
    auto it=g_tasks.find(g_testDirRetryTaskId);
    if(it!=g_tasks.end()){ dirState=(int)it->second.state; dirPending=it->second.pendingChildren; }
    ReleaseMutex(g_qMutex);
    if(g_testDirRetryTicks>80){
        logLine("[TEST] FAIL: timeout dirState="+std::to_string(dirState)+
                " queuedRows="+std::to_string(queuedRows)+
                " pendingChildren="+std::to_string(dirPending)+
                " doneChildren="+std::to_string(doneChildren),LOG_ERROR);
        g_exitCode=2; KillTimer(h,kTestDirRetryTimer); PostMessage(h,WM_CLOSE,0,0); return;
    }
    if(active) return;
    if(g_testDirRetryRound==0){
        if(dirState!=(int)XS_ERROR){
            logLine("[TEST] FAIL: first attempt should end in ERROR, got state "+std::to_string(dirState),LOG_ERROR);
            g_exitCode=2; KillTimer(h,kTestDirRetryTimer); PostMessage(h,WM_CLOSE,0,0); return;
        }
        logLine("[TEST] round 0: directory failed as injected, calling retryFailedTasks()");
        g_testDirRetryRound=1; g_testDirRetryTicks=0;
        retryFailedTasks(h);
        return;
    }
    if(dirState==(int)XS_DONE && queuedRows==0 && dirPending==0){
        logLine("[TEST] PASS: retried directory DONE, transferred children="+std::to_string(doneChildren));
        g_exitCode=0;
    } else {
        logLine("[TEST] FAIL: after retry dirState="+std::to_string(dirState)+
                " queuedRows="+std::to_string(queuedRows)+
                " pendingChildren="+std::to_string(dirPending)+
                " doneChildren="+std::to_string(doneChildren),LOG_ERROR);
        g_exitCode=2;
    }
    KillTimer(h,kTestDirRetryTimer);
    PostMessage(h,WM_CLOSE,0,0);
}

// SFTP regression: scripted directory-op + remote-exec hook. Called after a
// successful connect when --sftpop is given. Runs the SAME functions the UI
// worker uses (sftpRename / sftpDelete / sftpRun) synchronously and records
// actual outcomes in %LOCALAPPDATA%\\craftFtp\\sftpop_result.txt.
// Format: --sftpop:rename=<from>|<to>;delete=<path>;exec=<cmd>
static std::string g_autorunSftpOps;
static void sftpopRun(HWND h){
    if(g_autorunSftpOps.empty()) return;
    std::string result;
    std::string ops=g_autorunSftpOps;
    size_t pos=0;
    while(pos<ops.size()){
        size_t semi=ops.find(';',pos);
        if(semi==std::string::npos) semi=ops.size();
        std::string clause=ops.substr(pos,semi-pos);
        pos=semi+1;
        size_t a=clause.find_first_not_of(" \t");
        if(a==std::string::npos) continue;
        size_t b=clause.find_last_not_of(" \t");
        clause=clause.substr(a,b-a+1);
        if(clause.compare(0,6,"rename")==0 && clause.size()>7 && clause[6]=='='){
            std::string rest=clause.substr(7);
            size_t bar=rest.find('|');
            if(bar!=std::string::npos){
                std::string from=rest.substr(0,bar), to=rest.substr(bar+1);
                bool ok=sftpRename(h,from,to);
                char line[512]; _snprintf(line,sizeof(line),"RENAME %s -> %s ok=%d\n",from.c_str(),to.c_str(),(int)ok);
                result+=line;
            }
        } else if(clause.compare(0,6,"delete")==0 && clause.size()>7 && clause[6]=='='){
            std::string p=clause.substr(7);
            bool ok=sftpDelete(h,p);
            char line[512]; _snprintf(line,sizeof(line),"DELETE %s ok=%d\n",p.c_str(),(int)ok);
            result+=line;
        } else if(clause.compare(0,4,"exec")==0 && clause.size()>5 && clause[4]=='='){
            std::string c=clause.substr(5);
            std::string out,err;
            bool ok=sftpRun(h,c,out,&err);
            char line[1024]; _snprintf(line,sizeof(line),"EXEC %s ok=%d out=[%s] err=[%s]\n",c.c_str(),(int)ok,out.c_str(),err.c_str());
            result+=line;
        } else if(clause.compare(0,5,"mkdir")==0 && clause.size()>6 && clause[5]=='='){
            std::string p=clause.substr(6);
            bool ok=sftpMkdir(h,p);
            char line[512]; _snprintf(line,sizeof(line),"MKDIR %s ok=%d\n",p.c_str(),(int)ok);
            result+=line;
        } else if(clause.compare(0,5,"chmod")==0 && clause.size()>6 && clause[5]=='='){
            std::string rest=clause.substr(6);
            size_t bar=rest.find('|');
            if(bar!=std::string::npos){
                std::string mode=rest.substr(0,bar), p=rest.substr(bar+1);
                bool ok=sftpChmod(h,p,mode);
                char line[512]; _snprintf(line,sizeof(line),"CHMOD %s %s ok=%d\n",mode.c_str(),p.c_str(),(int)ok);
                result+=line;
            }
        }
    }
    if(!result.empty()){
        // Write to %LOCALAPPDATA%\craftFtp (guaranteed to exist). GetTempPathA
        // may point to a temp dir without a craftFtp subfolder.
        char base[MAX_PATH]; if(GetTempPathA(MAX_PATH,base)){}
        std::string fp;
        if(getenv("LOCALAPPDATA")) fp=std::string(getenv("LOCALAPPDATA"))+"\\craftFtp\\sftpop_result.txt";
        else fp=std::string(base)+"craftFtp\\sftpop_result.txt";
        FILE* f=fopen(fp.c_str(),"w");
        if(f){ fputs(result.c_str(),f); fclose(f); }
    }
    PostMessage(h,WM_CLOSE,0,0);
}

// T-12: scripted FXP test. After the window is created, fill the source tab
// (g_tabs[0]) and destination tab (g_tabs[1]) connection parameters from the
// CRAFTFTP_FXP_* environment (or test defaults) and enqueue one WC_FXP.
static std::string fxBaseName(const std::string& p){
    size_t slash=p.find_last_of("/\\");
    return slash==std::string::npos?p:p.substr(slash+1);
}
static void i12MaybeAutoFxp(HWND h){
    if(!g_autorunFxp || g_autorunFxpSrc.empty() || g_autorunFxpDst.empty()) return;
    std::string host=getenv("CRAFTFTP_FXP_HOST")?getenv("CRAFTFTP_FXP_HOST"):"127.0.0.1";
    int port=getenv("CRAFTFTP_FXP_PORT")?atoi(getenv("CRAFTFTP_FXP_PORT")):2124;
    std::string user=getenv("CRAFTFTP_FXP_USER")?getenv("CRAFTFTP_FXP_USER"):"test";
    std::string pass=getenv("CRAFTFTP_FXP_PASS")?getenv("CRAFTFTP_FXP_PASS"):"test";
    ensureTab(0); ensureTab(1);
    TabCtx& s=*g_tabs[0]; TabCtx& d=*g_tabs[1];
    s.host=host; s.port=port; s.user=user; s.pass=pass; s.proto="FTP";
    d.host=host; d.port=port; d.user=user; d.pass=pass; d.proto="FTP";
    // queue a synthetic upload-direction row so the user sees the transfer
    int tid=queueAdd(h,XD_UP,fxBaseName(g_autorunFxpDst),g_autorunFxpDst,g_autorunFxpDst,0);
    g_autorunUploadTaskId=tid;
    enqueueFxp(g_autorunFxpSrc, g_autorunFxpDst, fxBaseName(g_autorunFxpDst), s.id, d.id, tid);
    logLine("T-12: enqueued FXP "+g_autorunFxpSrc+" -> "+g_autorunFxpDst);
}

static DWORD WINAPI workerThread(LPVOID){
    g_inWorkerThread=true;   // S-09: worker macros resolve to g_workerTab
    bool running=true;
    while(running){
        Work w; bool have=false;
        HWND h=g_mainHwnd;
        WaitForSingleObject(g_qMutex,INFINITE);
        if(!g_q.empty()){ w=g_q.front(); g_q.erase(g_q.begin()); have=true; }
        else InterlockedExchange(&g_busy,0);
        bool tabMissing=false;
        if(have){
            // Bind by stable ID under the same mutex used by tabClose. Once the
            // busy reference is taken, the TabCtx cannot be erased while in use.
            if(!tabBusyEnter(w.tabId)) tabMissing=true;
        }
        ReleaseMutex(g_qMutex);
        if(have && tabMissing){
            if(w.taskId>0){
                WaitForSingleObject(g_qMutex,INFINITE);
                auto it=g_tasks.find(w.taskId);
                if(it!=g_tasks.end() && it->second.state!=XS_DONE && it->second.state!=XS_ERROR){
                    it->second.state=XS_ERROR;
                    it->second.reason=L(S_R_NOTCONN);
                }
                ReleaseMutex(g_qMutex);
                postState(h,w.taskId,XS_ERROR,w.generation);
            }
            postLog(h,"Session closed before queued operation started",LOG_WARN);
            PostMessage(h,WM_APP_DONE,0,0);
            g_workerTabId=0; g_workerTab=-1; g_workerCtx=nullptr;
            continue;
        }
        // H-09: use an auto-reset event instead of SuspendThread/ResumeThread.
        // The old ResumeThread could land in the window between the empty-queue
        // check (under the mutex) and SuspendThread (outside it) and was lost,
        // leaving a queued job parked until the next enqueue.
        if(!have){ WaitForSingleObject(g_qWake,INFINITE); continue; }
        // macdonald-05: if the queue is paused, block until resumed.
        while(g_queuePaused && running){ WaitForSingleObject(g_resumeEvent,200); }
        InterlockedExchange(&g_busy,1);
        { FILE* f=diagOpen("craftFtp_debug.log","a");
          if(f){ fprintf(f,"[worker] cmd=%d tab=%llu tabs=%zu\n", (int)w.cmd, w.tabId, g_tabs.size()); fclose(f); } }
        switch(w.cmd){
            case WC_CONNECT:
                if(g_useSftp) g_sftp.connected=false;
                else if(g_ftp.connected) g_ftp.quit();
                dbgLine("WC_CONNECT",std::string("proto=")+g_proto+" host="+w.a+" port="+std::to_string(w.port));
                // B-11: reset this tab's auth/proxy snapshot to the global
                // defaults UNLESS this connect came from sessionConnect (which
                // already applied session-specific key/jump values). A quick
                // connect / bookmark / cascade / restore connect always starts
                // from the global defaults so it cannot inherit a previous
                // tab's (or a previous connect's) key/jump/SOCKS values.
                if(!w.fromSession){
                    TabCtx& t=curCtx();
                    t.keyPath=g_cfgKeyPath; t.useKey=g_cfgUseKey;
                    t.certPath=g_cfgCertPath;
                    t.pkcs11Path=g_cfgPkcs11Path; t.usePkcs11=g_cfgUsePkcs11;
                    t.jumpHost=g_cfgJumpHost; t.jumpUser=g_cfgJumpUser; t.jumpPort=g_cfgJumpPort;
                    t.socksVer=g_cfgSocksVer; t.socksPort=g_cfgSocksPort;
                    t.socksAddr=g_cfgSocksAddr; t.socksUser=g_cfgSocksUser;
                    t.socksPass=socksPassResolved(); t.socksExclude=g_cfgSocksExclude;
                }
                // A tab may reconnect using another protocol; never leave a
                // stale WebDAV/SFTP selector active for the next connection.
                curCtx().useSftp=false; curCtx().useWebdav=false;
                curCtx().connGeneration++;
                // Do not close a slot here: it may be executing a transfer.
                // xferGetConn() compares the epoch and safely reconnects only
                // after that slot has finished its previous job.
                EnterCriticalSection(&g_xferCs);
                for(size_t si=0;si<g_xferTabId.size();++si)
                    if(g_xferTabId[si]==w.tabId) g_xferConnUp[si]=false;
                LeaveCriticalSection(&g_xferCs);
                // T-01: FTP/FTPS/FTPES all go through the TLS-aware engine; only
                // SFTP takes the SSH path.
                if(g_proto=="SFTP"){
                    g_sftp.host=w.a; g_sftp.port=w.port; g_sftp.user=w.b; g_sftp.pass=w.c;
                    dbgLine("WC_CONNECT","taking SFTP path");
                    { FILE* f=diagOpen("craftFtp_debug.log","a");
                      if(f){ fprintf(f,"[WC_CONNECT] calling sftpTest host=%s port=%d user=%s passlen=%zu proto=%s\n",
                        w.a.c_str(), w.port, w.b.c_str(), w.c.size(), g_proto.c_str()); fclose(f); } }
                    std::string why;
                    bool ok = sftpTest(h,why);
                    { FILE* f=diagOpen("craftFtp_debug.log","a");
                      if(f){ fprintf(f,"[WC_CONNECT] sftpTest ret=%d why=[%s]\n", (int)ok, why.c_str()); fclose(f); } }
                    if(ok){ g_autorunConnectHandled=true; g_useSftp=true; g_sftp.connected=true;
                        // Full auth dialog "记住密码": persist the password the user
                        // typed back into the matching saved session (host+user).
                        if(g_sftp.rememberPass && !g_sftp.pass.empty()){
                            for(auto& s:g_sessions){
                                if(s.host==w.a && s.user==w.b){
                                    s.pass=g_sftp.pass; s.passStored.clear(); saveSessions();
                                    postLog(h,"SFTP: password remembered for session "+s.name);
                                    break;
                                }
                            }
                            g_sftp.rememberPass=false;
                        }
                        xferPoolInit(g_maxConcurrent);
                        postLog(h,"SFTP logged in as "+w.b);
                        // Asset picker: remember which host:user this connection is,
                        // list the root as before, and enumerate JumpServer assets in
                        // the background. WM_APP_ASSETS will jump to the last-used
                        // asset (if any) once enumeration completes on the UI thread.
                        g_assetOwner=assetKey(w.a,w.b);
                        g_assetServers.clear();
                        enqueue(WC_LIST_REMOTE);
                        enqueue(WC_ENUM_ASSETS);
                        i12MaybeAutoUploadAsync(h,w.port);
                        sftpopRun(h); }
                    else { postLog(h,"SFTP connect failed: "+why,LOG_ERROR); postConnFail(h,w.a+": "+why); g_useSftp=false; if(g_autorunExit && !g_autorunSite.host.empty()) PostMessage(h,WM_APP_AUTOFAIL,0,0); PostMessage(h,WM_APP_DONE,0,0); }
                } else if(g_proto=="WEBDAV"||g_proto=="WEBDAVS"){
                    // G-13: WebDAV over HTTP(S). basePath defaults to "/".
                    g_useSftp=false;
                    g_webdav.connected=false;
                    std::string why;
                    std::string bp=g_remoteDir; if(bp.empty()) bp="/";
                    if(g_webdav.connect(w.a, w.port?w.port:80, w.b, w.c, "/", g_proto=="WEBDAVS", why)){
                        std::vector<FileInfo> probe;
                        if(g_webdav.list("/", probe, why)){
                            g_autorunConnectHandled=true; g_useWebdav=true; g_webdav.connected=true;
                            xferPoolInit(g_maxConcurrent);
                            postLog(h,"WebDAV logged in as "+w.b);
                            enqueue(WC_LIST_REMOTE);
                            i12MaybeAutoUploadAsync(h,w.port);
                        } else {
                            postLog(h,"WebDAV PROPFIND failed: "+why,LOG_ERROR);
                            postConnFail(h,w.a+": "+why);
                            g_webdav.close(); if(g_autorunExit && !g_autorunSite.host.empty()) PostMessage(h,WM_APP_AUTOFAIL,0,0); PostMessage(h,WM_APP_DONE,0,0);
                        }
                    } else {
                        postLog(h,"WebDAV connect failed: "+why,LOG_ERROR);
                        postConnFail(h,w.a+": "+why);
                        if(g_autorunExit && !g_autorunSite.host.empty()) PostMessage(h,WM_APP_AUTOFAIL,0,0); PostMessage(h,WM_APP_DONE,0,0);
                    }
                } else {
                    g_useSftp=false;
                    if(g_ftp.connect_(h,w.a,w.port,w.b,w.c)){
                        g_autorunConnectHandled=true;
                        xferPoolInit(g_maxConcurrent);
                        enqueue(WC_LIST_REMOTE);
                        i12MaybeAutoUploadAsync(h,w.port);
                    }
                    else { postConnFail(h,w.a+": FTP connect failed (see log for the server reply)"); if(g_autorunExit && !g_autorunSite.host.empty()) PostMessage(h,WM_APP_AUTOFAIL,0,0); PostMessage(h,WM_APP_DONE,0,0); }
                }
                break;
            case WC_LIST_REMOTE: {
                dbgLine("WC_LIST_REMOTE",std::string("dir=")+g_remoteDir);
                // H-08: hand the result to the UI thread. Assigning g_remoteList
                // here raced with the UI thread sorting/traversing the same vector.
                auto postRemote=[&](std::vector<FileInfo>& lst,const char* tag){
                    dbgLine("WC_LIST_REMOTE",std::string(tag)+" got "+std::to_string(lst.size())+" items");
                    auto* p=new std::vector<FileInfo>(std::move(lst));
                    if(!PostMessage(h,WM_APP_LISTING,(WPARAM)w.tabId<<1|1,(LPARAM)p)) delete p;
                };
                if(g_useSftp){ std::vector<FileInfo> lst; if(sftpList(h,g_remoteDir,lst)) postRemote(lst,"sftp"); else dbgLine("WC_LIST_REMOTE","sftp list FAILED"); }
                else if(g_useWebdav){ std::vector<FileInfo> lst; if(webdavList(h,g_remoteDir,lst)) postRemote(lst,"webdav"); else dbgLine("WC_LIST_REMOTE","webdav list FAILED"); }
                else if(g_ftp.connected){ std::vector<FileInfo> lst; if(g_ftp.list(h,g_remoteDir,lst)) postRemote(lst,"ftp"); else dbgLine("WC_LIST_REMOTE","list FAILED"); }
                break; }
            case WC_ENUM_ASSETS: {
                // Background (worker thread): enumerate JumpServer assets. Post the
                // result to the UI thread; never touch UI globals from here.
                if(g_useSftp && g_sftp.connected){
                    auto* vec=new std::vector<AssetEntry>();
                    sftpEnumAssets(h,*vec);
                    if(!PostMessage(h,WM_APP_ASSETS,(WPARAM)w.tabId,(LPARAM)vec)) delete vec;
                }
                break; }
            case WC_LIST_LOCAL: {
                // H-08: same UI-thread handoff for the local pane.
                std::vector<FileInfo> lst; listLocal(g_localDir,lst);
                auto* p=new std::vector<FileInfo>(std::move(lst));
                if(!PostMessage(h,WM_APP_LISTING,(WPARAM)w.tabId<<1,(LPARAM)p)) delete p;
                break; }
            case WC_UPLOAD: {
                // G-07: honour a per-task scheduled start before dispatching.
                waitTaskSchedule(w.taskId);
                if(workConnStale(w)){
                    postLog(h,"Session reconnected; stale queued upload was not sent",LOG_ERROR);
                    setTaskReason(w.taskId,L(S_R_STALE),w.generation);
                    postState(h,w.taskId,XS_ERROR,w.generation);
                } else {
                // T-04: dispatch to a transfer pool thread when concurrency > 1;
                // otherwise run inline on the control worker (single connection).
                if(g_maxConcurrent>1 && dispatchXfer(w)) break;   // pool thread posts DONE itself
                runUpload(h,w,&g_ftp);
                }
                PostMessage(h,WM_APP_DONE,0,0); break; }
            case WC_DOWNLOAD: {
                // G-07: honour a per-task scheduled start before dispatching.
                waitTaskSchedule(w.taskId);
                if(workConnStale(w)){
                    postLog(h,"Session reconnected; stale queued download was not sent",LOG_ERROR);
                    setTaskReason(w.taskId,L(S_R_STALE),w.generation);
                    postState(h,w.taskId,XS_ERROR,w.generation);
                } else {
                if(g_maxConcurrent>1 && dispatchXfer(w)) break;   // pool thread posts DONE itself
                runDownload(h,w,&g_ftp);
                }
                PostMessage(h,WM_APP_DONE,0,0); break; }
            case WC_MKDIR: if(g_useSftp) sftpMkdir(h,w.a); else if(g_useWebdav) webdavMkdir(h,w.a); else g_ftp.mkd(w.a); PostMessage(h,WM_APP_DONE,0,0); break;
            case WC_DOWNLOAD_DIR: {  // I-07: recursively download a remote directory tree.
                // w.a = remote dir, w.b = local dir. Create local, list remote,
                // then notify the UI thread to enqueue file downloads; subdirs are
                // enqueued as WC_DOWNLOAD_DIR so the worker walks them in order.
                // queueAdd() touches the queue ListView and must run on the UI
                // thread, so the worker never calls it directly.
                // T-14: w.taskId carries the directory parent task id; every file
                // of this tree hangs off that parent row (indent 1).
                int parentTask=w.taskId;
                const int generation=w.generation;
                bool scanCurrent=true;
                if(parentTask>0){
                    WaitForSingleObject(g_qMutex,INFINITE);
                    auto pt=g_tasks.find(parentTask);
                    if(pt==g_tasks.end() || (generation && pt->second.generation!=generation)) scanCurrent=false;
                    ReleaseMutex(g_qMutex);
                }
                std::string rdir=w.a, ldir=w.b;
                if(scanCurrent) CreateDirectoryW(utf8ToWide(ldir).c_str(),nullptr);
                std::vector<FileInfo> lst;
                bool listed = !scanCurrent ? false :
                              (g_useSftp ? sftpList(h,rdir,lst)
                              : g_useWebdav ? webdavList(h,rdir,lst)
                              : g_ftp.list(h,rdir,lst));
                if(listed && scanCurrent){
                    int nfiles=0;
                    for(size_t k=0;k<lst.size();++k){
                        FileInfo& fi=lst[k];
                        if(fi.name.empty()||fi.name=="."||fi.name=="..") continue;
                        bool safeName=fi.name.find_first_of("/\\")==std::string::npos &&
                                      fi.name.find(':')==std::string::npos;
                        if(!safeName){
                            postLog(h,"Skipping unsafe remote entry name: "+fi.name,LOG_WARN);
                            if(parentTask>0){
                                WaitForSingleObject(g_qMutex,INFINITE);
                                auto pt=g_tasks.find(parentTask);
                                if(pt!=g_tasks.end() && (!generation || pt->second.generation==generation)){
                                    pt->second.aggregateError=true;
                                    pt->second.reason=L(S_R_UNSAFE);
                                }
                                ReleaseMutex(g_qMutex);
                            }
                            continue;
                        }
                        std::string rsub=remoteJoin(rdir,fi.name);
                        std::string lsub=ldir+R"(\)"+fi.name;
                        if(fi.isDir){
                            bool queued=false;
                            WaitForSingleObject(g_qMutex,INFINITE);
                            auto pt=g_tasks.find(parentTask);
                            if(pt!=g_tasks.end() && (!generation || pt->second.generation==generation)){
                                pt->second.pendingScans++; queued=true;
                            }
                            ReleaseMutex(g_qMutex);
                            if(queued)
                                enqueue(WC_DOWNLOAD_DIR,rsub,lsub,"",w.port,parentTask,false,w.tabId,generation);
                        } else {
                            DownloadAddMsg* dd=new DownloadAddMsg;
                            dd->remote=rsub; dd->local=lsub; dd->name=fi.name; dd->size=fi.size;
                            dd->parentId=parentTask; dd->mtime=fi.mtime; dd->generation=generation;
                            dd->port=w.port; dd->tabId=w.tabId;
                            if(!postMsg(h,WM_APP_ADDDL,0,(LPARAM)dd)){
                                WaitForSingleObject(g_qMutex,INFINITE);
                                auto pt=g_tasks.find(parentTask);
                                if(pt!=g_tasks.end() && (!generation || pt->second.generation==generation))
                                    pt->second.aggregateError=true;
                                ReleaseMutex(g_qMutex);
                            }
                            ++nfiles;
                        }
                    }
                    postLog(h,"Queued directory download: "+rdir+" ("+std::to_string(nfiles)+" files)");
                } else if(scanCurrent) {
                    postLog(h,"Directory download failed to list: "+rdir,LOG_ERROR);
                    if(parentTask>0){
                        WaitForSingleObject(g_qMutex,INFINITE);
                        auto pt=g_tasks.find(parentTask);
                        if(pt!=g_tasks.end() && (!generation || pt->second.generation==generation)){
                            pt->second.aggregateError=true;
                            pt->second.reason=L(S_R_LISTFAIL);
                        }
                        ReleaseMutex(g_qMutex);
                    }
                }
                // This directory's scan is complete only after all DD posts
                // above have been queued to the UI. The final marker is ordered
                // behind them in the same posted-message queue.
                if(parentTask>0){
                    DirScanMsg* sm=new DirScanMsg{parentTask,generation,listed&&scanCurrent};
                    if(!postMsg(h,WM_APP_DIRSCAN,0,(LPARAM)sm)){
                        WaitForSingleObject(g_qMutex,INFINITE);
                        auto pt=g_tasks.find(parentTask);
                        if(pt!=g_tasks.end() && (!generation || pt->second.generation==generation) &&
                           pt->second.pendingScans>0) pt->second.pendingScans--;
                        ReleaseMutex(g_qMutex);
                    }
                }
                PostMessage(h,WM_APP_DONE,0,0); break; }
            case WC_DELETE: if(g_useSftp) sftpDelete(h,w.a); else if(g_useWebdav) webdavDelete(h,w.a); else g_ftp.dele(w.a); PostMessage(h,WM_APP_DONE,0,0); break;
            case WC_RENAME: if(g_useSftp) sftpRename(h,w.a,w.b); else if(g_useWebdav) webdavRename(h,w.a,w.b); else g_ftp.rename_(w.a,w.b); PostMessage(h,WM_APP_DONE,0,0); break;
            case WC_CHMOD:  // macdonald-07 (+F-02)
                if(g_useSftp) sftpChmod(h,w.a,w.b);
                else {   // plain FTP: SITE CHMOD, folding "-R " away (unsupported)
                    std::string m=w.b; if(m.rfind("-R ",0)==0) m=m.substr(3);
                    g_ftp.sendCmd("SITE CHMOD "+m+" "+w.a);
                    postLog(h,"SITE CHMOD "+m+" "+w.a+" -> "+std::to_string(g_ftp.readReply()));
                }
                PostMessage(h,WM_APP_DONE,0,0); break;
            case WC_DISCONNECT:
                // P0: make in-flight transfers stop right now. shutdown() on their
                // data sockets unblocks a worker stuck in recv(), and the bump of
                // g_cancelGen makes every transfer loop bail at its next check.
                cancelAllTransfers();
                if(g_useSftp) g_sftp.connected=false; else if(g_useWebdav) g_webdav.close(); else g_ftp.quit(); g_useSftp=false; g_useWebdav=false;
                // P0: only close transfer connections for slots that are idle. A
                // busy slot's worker is inside retr()/stor() on that very Ftp
                // object; calling quit() from this thread would closesocket() and
                // reset() its recv state mid-transfer (data race / UAF). Busy slots
                // finish their transfer first and then release the connection.
                { EnterCriticalSection(&g_xferCs);
                  for(size_t xi=0;xi<g_xferFtp.size() && xi<g_xferSlotBusy.size();++xi)
                      if(!g_xferSlotBusy[xi] && g_xferFtp[xi].connected) g_xferFtp[xi].quit();
                  LeaveCriticalSection(&g_xferCs); }
                PostMessage(h,WM_APP_DONE,0,0); break;
            case WC_FXP: {
                // T-12: server-to-server transfer between two connected sessions.
                // The file bytes flow from the source session's server to the
                // destination session's server over a single FXP data channel;
                // they never pass through the local disk. Both sessions must be
                // FTP (plain), same or different servers.
                // Hold a busy reference to BOTH stable tab IDs. Copy all session
                // parameters before connecting; no mutable vector index is used.
                TabBusyRef srcRef;
                TabCtx* dc = g_workerCtx;
                if(!srcRef.acquire(w.srcTabId) || !dc || dc->id!=w.tabId){
                    postLog(h, "FXP: source/destination session was closed");
                    postState(h, w.taskId, XS_ERROR); PostMessage(h,WM_APP_DONE,0,0); break;
                }
                TabCtx* sc=srcRef.ctx;
                const std::string sh=sc->host, su=sc->user, sp=sc->pass, sproto=sc->proto;
                const int sport=sc->port;
                const std::string dh=dc->host, du=dc->user, dp=dc->pass, dproto=dc->proto;
                const int dport=dc->port;
                if(sh.empty() || dh.empty()){
                    postLog(h, "FXP: source/destination session not configured");
                    postState(h, w.taskId, XS_ERROR); PostMessage(h,WM_APP_DONE,0,0); break;
                }
                if(sproto != "FTP" || dproto != "FTP"){
                    postLog(h, "FXP: only FTP sessions are supported (not SFTP)");
                    postState(h, w.taskId, XS_ERROR); PostMessage(h,WM_APP_DONE,0,0); break;
                }
                Ftp src, dst;
                std::string why;
                postState(h, w.taskId, XS_ACTIVE);
                if(!src.connect_(h, sh, sport, su, sp)){
                    postLog(h, "FXP: source connect failed (" + sh + ")",LOG_ERROR); postState(h, w.taskId, XS_ERROR);
                    PostMessage(h,WM_APP_DONE,0,0); break;
                }
                if(!dst.connect_(h, dh, dport, du, dp)){
                    postLog(h, "FXP: destination connect failed (" + dh + ")",LOG_ERROR); src.quit();
                    postState(h, w.taskId, XS_ERROR); PostMessage(h,WM_APP_DONE,0,0); break;
                }
                bool fok = dst.fxpPut(h, src, w.a, w.b, w.c, w.taskId);
                dbgLine("WC_FXP", std::string("fxpPut src=")+w.a+" dst="+w.b+" ok="+(fok?"1":"0"));
                src.quit(); dst.quit();
                postState(h, w.taskId, fok ? XS_DONE : XS_ERROR);
                PostMessage(h,WM_APP_DONE,0,0); break;
            }
            case WC_DIRSIZE: {   // G-14: remote directory total size via `du`.
                if(!g_useSftp){ postLog(h,"Directory size is only supported over SFTP."); PostMessage(h,WM_APP_DONE,0,0); break; }
                std::string q=w.a;
                if(q.empty()||q=="/") q="/.";
                std::string cmd="du -sk "+sftpShellQuote(q)+" 2>/dev/null | head -1";
                std::string out; bool ran=sftpRun(h,cmd,out);
                struct DS{std::string path; unsigned long long size; bool ok; std::string msg;};
                DS* ds=new DS; ds->path=w.a; ds->size=0; ds->ok=false; ds->msg="";
                if(ran && !out.empty()){
                    // du -sk prints "<kb>\t<path>" on the first line.
                    size_t tab=out.find('\t');
                    if(tab!=std::string::npos){
                        unsigned long long kb=strtoull(out.c_str(),nullptr,10);
                        ds->size=kb*1024ULL; ds->ok=true;
                    } else {
                        unsigned long long kb=strtoull(out.c_str(),nullptr,10);
                        if(kb>0 || out.find_first_not_of(" \t\r\n")==std::string::npos || out=="0"){ ds->size=kb*1024ULL; ds->ok=true; }
                    }
                }
                if(!ds->ok) ds->msg="du failed or returned no size";
                postMsg(h,WM_APP_DIRSIZE,0,(LPARAM)ds);
                PostMessage(h,WM_APP_DONE,0,0); break;
            }
            case WC_SEARCH: {   // G-05: recursive remote quick search.
                if(!g_useSftp){ postLog(h,"Recursive search is only supported over SFTP."); PostMessage(h,WM_APP_DONE,0,0); break; }
                std::string root=w.a;                 // remote dir to search
                std::string needle=w.b;               // case-insensitive substring
                std::string needleL=needle; for(auto&c:needleL) c=(char)tolower((unsigned char)c);
                struct Hit{std::string path; std::string name; bool isDir;};
                std::vector<Hit> hits;
                // Bounded client-side recursion so a huge tree cannot loop forever.
                std::function<void(const std::string&,int)> rec = [&](const std::string& dir,int depth){
                    if(depth>12) return;
                    std::vector<FileInfo> lst;
                    if(!sftpList(h,dir,lst)) return;
                    for(auto&f:lst){
                        std::string n=f.name; std::string nl=n; for(auto&c:nl) c=(char)tolower((unsigned char)c);
                        if(nl.find(needleL)!=std::string::npos){
                            Hit hit; hit.name=n; hit.isDir=f.isDir;
                            hit.path=remoteJoin(dir,n);
                            hits.push_back(hit);
                        }
                        if(f.isDir && f.name!="." && f.name!=".."){
                            rec(remoteJoin(dir,n),depth+1);
                        }
                    }
                };
                rec(root,0);
                struct SR{std::string root; std::string needle; std::vector<Hit> hits;};
                SR* sr=new SR; sr->root=root; sr->needle=needle; sr->hits=hits;
                postMsg(h,WM_APP_SEARCH,0,(LPARAM)sr);
                postLog(h,"Recursive search \""+needle+"\" in "+root+" found "+std::to_string(hits.size())+" item(s)");
                PostMessage(h,WM_APP_DONE,0,0); break;
            }
            case WC_KEEPALIVE:
                InterlockedExchange(&g_keepAliveQueued,0);
                // P0#15: all potential 60s blocking I/O now happens here, off
                // the UI thread. SFTP skips the tick if a transfer holds the lock.
                if(g_useSftp) sftpKeepAlive();
                else if(g_ftp.connected){
                    g_ftp.sendCmd("NOOP");
                    g_ftp.readReply();
                }
                break;
            case WC_QUIT: running=false; break;
        }
        // S-09: the worker never touched g_activeTab (macros are thread-aware), so
        // no restore is needed. Just release the worker-tab binding.
        tabBusyLeave(w.tabId);
    }
    return 0;
}
// P0#2: the dialog used to write 1024 bytes into a NULL GWLP_USERDATA pointer
// (never assigned in WM_INITDIALOG) while callers only own 256-byte buffers.
// The buffer and its capacity now travel together in an InputCtx.
struct InputCtx { char* out; int cap; std::wstring seed; };

static INT_PTR CALLBACK inputProc(HWND dlg,UINT m,WPARAM wp,LPARAM lp){
    switch(m){
        case WM_INITDIALOG: {
            InputCtx* ctx=(InputCtx*)lp;
            SetWindowLongPtrW(dlg,GWLP_USERDATA,(LONG_PTR)ctx);
            if(!ctx->seed.empty()) SetDlgItemTextW(dlg,100,ctx->seed.c_str());
            SetFocus(GetDlgItem(dlg,100));
            return FALSE; }
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                InputCtx* ctx=(InputCtx*)GetWindowLongPtrW(dlg,GWLP_USERDATA);
                { FILE* f=diagOpen("craftFtp_debug.log","a");
                  if(f){ fprintf(f,"[inputProc] IDOK ctx=%p out=%p cap=%d\n",(void*)ctx,(void*)(ctx?ctx->out:nullptr),ctx?ctx->cap:0);
                          HWND de=GetDlgItem(dlg,100); wchar_t t[64]={0}; if(de) GetWindowTextW(de,t,64);
                          fprintf(f,"[inputProc] edit=%p text=[%s]\n",(void*)de,wideToUtf8(t).c_str()); fclose(f); } }
                if(ctx && ctx->out && ctx->cap>0){
                    std::wstring w;
                    HWND e=GetDlgItem(dlg,100);
                    int n=(int)SendMessageW(e,WM_GETTEXTLENGTH,0,0);
                    if(n>0){ w.assign((size_t)n,(wchar_t)0); GetWindowTextW(e,&w[0],n+1); }
                    std::string u8=wideToUtf8(w);
                    // Never write past the caller's buffer.
                    int copy=(int)u8.size(); if(copy>ctx->cap-1) copy=ctx->cap-1;
                    memcpy(ctx->out,u8.data(),copy); ctx->out[copy]=0;
                    { FILE* f=diagOpen("craftFtp_debug.log","a");
                      if(f){ fprintf(f,"[inputProc] copied u8=[%s] copy=%d\n",u8.c_str(),copy); fclose(f); } }
                }
                EndDialog(dlg,IDOK); return TRUE;
            }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static bool getInput(HWND parent,const char* def,char* out,int outsz){
    if(!out||outsz<=0) return false;
    // Fix: copy `def` to an independent buffer BEFORE out[0]=0. Callers such as
    // getInput(hwnd,nb,nb,256) pass the SAME pointer for def and out; the old
    // code cleared def (via out[0]=0) before building the seed, so rename/MKDIR
    // dialogs lost their pre-filled value. Always seed from defCopy.
    std::string defCopy = def ? std::string(def) : std::string();
    out[0]=0;
    if(!defCopy.empty()){ strncpy(out,defCopy.c_str(),outsz-1); out[outsz-1]=0; }
    // Seed the edit box with the current value so rename shows the old name.
    std::wstring wdef=utf8ToWide(defCopy);
    HGLOBAL hg=GlobalAlloc(GMEM_ZEROINIT,2048); LPDLGTEMPLATE t=(LPDLGTEMPLATE)hg;
    t->style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER; t->cdit=1; t->cx=200; t->cy=54;
    WORD* w=(WORD*)(t+1); *w++=0; *w++=0; *w++=0;
    DLGITEMTEMPLATE* it=(DLGITEMTEMPLATE*)(((DWORD_PTR)w+3)&~3);
    it->style=WS_CHILD|WS_VISIBLE|WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL; it->dwExtendedStyle=0; it->x=8; it->y=8; it->cx=184; it->cy=14; it->id=100;
    WORD* iw=(WORD*)(it+1); *iw++=0xFFFF; *iw++=0x0081; *iw++=0;
    InputCtx ctx{out,outsz,wdef};
    { FILE* f=diagOpen("craftFtp_debug.log","a");
      if(f){ fprintf(f,"[getInput] before DialogBoxIndirectParamW def=[%s]\n", def?def:""); fclose(f); } }
    INT_PTR r=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),(LPCDLGTEMPLATE)hg,parent,inputProc,(LPARAM)&ctx);
    { FILE* f=diagOpen("craftFtp_debug.log","a");
      if(f){ fprintf(f,"[getInput] after dialog r=%lld out=[%s]\n", (long long)r, out); fclose(f); } }
    GlobalFree(hg);
    return r==IDOK;
}

struct ConnResult { std::string host,user,pass,proto; int port; };
static ConnResult g_connTmp;
static INT_PTR CALLBACK connDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:
            // V-01: localize caption, static labels and buttons per language.
            DlgSetCaption(dlg,DK_CONNECT_TITLE);
            SetDlgItemTextW(dlg,1006,DW(DK_HOST).c_str());
            SetDlgItemTextW(dlg,1007,DW(DK_PORT).c_str());
            SetDlgItemTextW(dlg,1008,DW(DK_PROTOCOL).c_str());
            SetDlgItemTextW(dlg,1009,DW(DK_USER).c_str());
            SetDlgItemTextW(dlg,1010,DW(DK_PASS).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_CONNECT_BTN).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            SetDlgItemTextW(dlg,1001,utf8ToWide(g_connTmp.host).c_str());
            SetDlgItemTextW(dlg,1002,utf8ToWide(g_connTmp.user.empty()?"anonymous":g_connTmp.user).c_str());
            SetDlgItemTextW(dlg,1003,utf8ToWide(g_connTmp.pass).c_str());
            { wchar_t pb[16]; swprintf(pb,16,L"%d",g_connTmp.port?g_connTmp.port:21); SetDlgItemTextW(dlg,1004,pb); }
            // Fill protocol combo (index order must match kProtos below).
            { HWND cb=GetDlgItem(dlg,1005); const char* ps[]={"FTP","SFTP","FTPS","FTPES","WEBDAV","WEBDAVS"};
              for(int i=0;i<6;i++) SendMessageA(cb,CB_ADDSTRING,0,(LPARAM)ps[i]);
              int sel=0; for(int i=0;i<6;i++) if(g_connTmp.proto==ps[i]) sel=i;
              SendMessageA(cb,CB_SETCURSEL,sel,0); }
            return TRUE;
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                auto get=[&](int id){ wchar_t b[512]; GetDlgItemTextW(dlg,id,b,512); return wideToUtf8(b); };
                g_connTmp.host=get(1001); g_connTmp.user=get(1002); g_connTmp.pass=get(1003); g_connTmp.port=atoi(get(1004).c_str());
                { // read selected protocol from combo
                  HWND cb=GetDlgItem(dlg,1005); int sel=(int)SendMessageA(cb,CB_GETCURSEL,0,0);
                  const char* ps[]={"FTP","SFTP","FTPS","FTPES","WEBDAV","WEBDAVS"};
                  g_connTmp.proto=(sel>=0&&sel<6)?ps[sel]:"FTP"; }
                // sensible default port when host picked a well-known proto
                EndDialog(dlg,IDOK); return TRUE;
            }
            if(LOWORD(wp)==1005&&HIWORD(wp)==CBN_SELCHANGE){   // P2#31
                // auto-fill the well-known port for the chosen protocol
                HWND cb=GetDlgItem(dlg,1005); int sel=(int)SendMessageA(cb,CB_GETCURSEL,0,0);
                int defp[]={21,22,990,21,80,443};
                if(sel>=0&&sel<6){ wchar_t pb[16]; swprintf(pb,16,L"%d",defp[sel]); SetDlgItemTextW(dlg,1004,pb); }
                return TRUE;
            }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static bool promptConnect(HWND parent,ConnResult& r){
    g_connTmp=r;
    dbgLine("promptConnect","opening dialog");
    INT_PTR ret=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),parent,connDlgProc,0);
    dbgLine("promptConnect",std::string("dialog ret=")+std::to_string(ret));
    if(ret==IDOK){ r=g_connTmp; return true; }
    return false;
}

// ---- 站点编辑对话框（新建/编辑保存的站点）----
static Session g_sessTmp;               // 传递给对话框的临时站点
// S-03: forward declaration for the auth-profile manager (defined after siteDlgProc).
static void promptAuthMgr(HWND parent);

static INT_PTR CALLBACK siteDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:
            // V-01: localize session edit dialog per language.
            DlgSetCaption(dlg,DK_SITE_TITLE);
            SetDlgItemTextW(dlg,4012,DW(DK_NAME).c_str());
            SetDlgItemTextW(dlg,4013,DW(DK_PROTOCOL).c_str());
            SetDlgItemTextW(dlg,4014,DW(DK_PORT).c_str());
            SetDlgItemTextW(dlg,4015,DW(DK_HOST).c_str());
            SetDlgItemTextW(dlg,4016,DW(DK_USER).c_str());
            SetDlgItemTextW(dlg,4017,DW(DK_PASS).c_str());
            SetDlgItemTextW(dlg,4018,DW(DK_PRIVATEKEY).c_str());
            SetDlgItemTextW(dlg,4019,DW(DK_FOLDER).c_str());
            SetDlgItemTextW(dlg,4020,DW(DK_JUMPHOST).c_str());
            SetDlgItemTextW(dlg,4021,DW(DK_JUMPUSER).c_str());
            SetDlgItemTextW(dlg,4022,DW(DK_COMMENT).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_SAVE).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            SetDlgItemTextW(dlg,4001,utf8ToWide(g_sessTmp.name).c_str());
            SetDlgItemTextW(dlg,4002,utf8ToWide(g_sessTmp.host).c_str());
            { wchar_t pb[16]; swprintf(pb,16,L"%d",g_sessTmp.port?g_sessTmp.port:21); SetDlgItemTextW(dlg,4003,pb); }
            { HWND cb=GetDlgItem(dlg,4004); const char* ps[]={"FTP","SFTP","FTPS","FTPES","WEBDAV","WEBDAVS"};
              for(int i=0;i<6;i++) SendMessageA(cb,CB_ADDSTRING,0,(LPARAM)ps[i]);
              int sel=0; for(int i=0;i<6;i++) if(g_sessTmp.proto==ps[i]) sel=i;
              SendMessageA(cb,CB_SETCURSEL,sel,0); }
            SetDlgItemTextW(dlg,4005,utf8ToWide(g_sessTmp.user.empty()?"":g_sessTmp.user).c_str());
            SetDlgItemTextW(dlg,4006,utf8ToWide(g_sessTmp.pass).c_str());
            // P1#19: 4007-4011 exist in the resource but had no code path, so the
            // per-session key, folder, comment and jump host could never be stored.
            SetDlgItemTextW(dlg,4007,utf8ToWide(g_sessTmp.keyPath).c_str());
            SetDlgItemTextW(dlg,4009,utf8ToWide(g_sessTmp.comment).c_str());
            SetDlgItemTextW(dlg,4010,utf8ToWide(g_sessTmp.jumpHost).c_str());
            SetDlgItemTextW(dlg,4011,utf8ToWide(g_sessTmp.jumpUser).c_str());
            SetDlgItemTextW(dlg,4026,utf8ToWide(g_sessTmp.jumpPass).c_str());
            SetDlgItemTextW(dlg,4028,DW(DK_JUMPPORT).c_str());
            { wchar_t jp[16]=L""; if(g_sessTmp.jumpPort>0) swprintf(jp,16,L"%d",g_sessTmp.jumpPort);
              SetDlgItemTextW(dlg,4029,jp); }   // empty = inherit global jumpPort
            {   // 4008 is an editable combo: existing folders plus the current value
                HWND fc=GetDlgItem(dlg,4008);
                SendMessageW(fc,CB_RESETCONTENT,0,0);
                std::set<std::string> seen;
                for(auto& other : g_sessions){
                    if(other.folder.empty()||seen.count(other.folder)) continue;
                    seen.insert(other.folder);
                    std::wstring wf=utf8ToWide(other.folder);
                    SendMessageW(fc,CB_ADDSTRING,0,(LPARAM)wf.c_str());
                }
                if(!g_sessTmp.folder.empty()) SetWindowTextW(fc,utf8ToWide(g_sessTmp.folder).c_str());
            }
            // S-03: auth profile dropdown — "None" plus every profile name.
            {   HWND pc=GetDlgItem(dlg,4024);
                SendMessageW(pc,CB_RESETCONTENT,0,0);
                SendMessageW(pc,CB_ADDSTRING,0,(LPARAM)DW(DK_AUTH_NONE).c_str());
                int sel=0;
                for(size_t pi=0;pi<g_profiles.size();++pi){
                    std::wstring wn=utf8ToWide(g_profiles[pi].name);
                    SendMessageW(pc,CB_ADDSTRING,0,(LPARAM)wn.c_str());
                    if(g_sessTmp.profile==g_profiles[pi].name) sel=(int)pi+1;
                }
                SendMessageW(pc,CB_SETCURSEL,sel,0);
            }
            return TRUE;
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                auto get=[&](int id){ wchar_t b[512]; GetDlgItemTextW(dlg,id,b,512); return wideToUtf8(b); };
                g_sessTmp.name=get(4001); g_sessTmp.host=get(4002);
                g_sessTmp.port=atoi(get(4003).c_str());
                { HWND cb=GetDlgItem(dlg,4004); int sel=(int)SendMessageA(cb,CB_GETCURSEL,0,0);
                  const char* ps[]={"FTP","SFTP","FTPS","FTPES","WEBDAV","WEBDAVS"};
                  g_sessTmp.proto=(sel>=0&&sel<6)?ps[sel]:"FTP"; }
                g_sessTmp.user=get(4005); g_sessTmp.pass=get(4006);
                // P1#19: read the five fields that were previously dropped.
                {   auto getW=[&](int id)->std::string{
                        HWND h=GetDlgItem(dlg,id);
                        int n=(int)SendMessageW(h,WM_GETTEXTLENGTH,0,0);
                        if(n<=0) return std::string();
                        std::wstring w; w.assign((size_t)n,(wchar_t)0);
                        GetWindowTextW(h,&w[0],n+1);
                        return wideToUtf8(w);
                    };
                    g_sessTmp.keyPath = getW(4007);
                    g_sessTmp.folder  = getW(4008);
                    g_sessTmp.comment = getW(4009);
                    g_sessTmp.jumpHost= getW(4010);
                    g_sessTmp.jumpUser= getW(4011);
                    g_sessTmp.jumpPass= getW(4026);
                    { int jp=atoi(getW(4029).c_str());
                      g_sessTmp.jumpPort=(jp>0&&jp<=65535)?jp:0; }   // 0/invalid = global
                }
                // S-03: read the selected auth profile (index 0 = none).
                {   HWND pc=GetDlgItem(dlg,4024);
                    int sel=(int)SendMessageW(pc,CB_GETCURSEL,0,0);
                    g_sessTmp.profile.clear();
                    if(sel>0 && (size_t)sel-1<g_profiles.size())
                        g_sessTmp.profile=g_profiles[(size_t)sel-1].name;
                }
                if(g_sessTmp.name.empty()) g_sessTmp.name=g_sessTmp.host;   // 名称为空则用主机名
                EndDialog(dlg,IDOK); return TRUE;
            }
            if(LOWORD(wp)==4004&&HIWORD(wp)==CBN_SELCHANGE){   // P2#31
                HWND cb=GetDlgItem(dlg,4004); int sel=(int)SendMessageA(cb,CB_GETCURSEL,0,0);
                int defp[]={21,22,990,21,80,443};
                if(sel>=0&&sel<6){ wchar_t pb[16]; swprintf(pb,16,L"%d",defp[sel]); SetDlgItemTextW(dlg,4003,pb); }
                return TRUE;
            }
            if(LOWORD(wp)==4025){   // S-03: manage auth profiles
                promptAuthMgr(dlg);
                // Re-populate the dropdown after the manager closes.
                HWND pc=GetDlgItem(dlg,4024);
                int n=(int)SendMessageW(pc,WM_GETTEXTLENGTH,0,0);
                std::wstring cur; cur.assign((size_t)n,L'\0');
                if(n>0) SendMessageW(pc,WM_GETTEXT,(WPARAM)(n+1),(LPARAM)cur.c_str());
                SendMessageW(pc,CB_RESETCONTENT,0,0);
                SendMessageW(pc,CB_ADDSTRING,0,(LPARAM)DW(DK_AUTH_NONE).c_str());
                int sel=0;
                for(size_t pi=0;pi<g_profiles.size();++pi){
                    std::wstring wn=utf8ToWide(g_profiles[pi].name);
                    SendMessageW(pc,CB_ADDSTRING,0,(LPARAM)wn.c_str());
                    if(!cur.empty()&&wn==cur) sel=(int)pi+1;
                }
                SendMessageW(pc,CB_SETCURSEL,sel,0);
                return TRUE;
            }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
// 返回 true 表示用户确认了站点编辑
static bool promptSite(HWND parent,Session& s){
    g_sessTmp=s;
    INT_PTR ret=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(107),parent,siteDlgProc,0);
    if(ret==IDOK){ s=g_sessTmp; return true; }
    return false;
}

// ---- S-02 文件夹属性（可继承的会话属性） ----
// Dialog 119: set the inheritable protocol/port of a session folder and
// optionally push them to the existing child sessions (Xftp 8 Build 0068).
static FolderAttr g_folderTmp;
static bool g_folderTmpApply = false;   // "apply to existing child sessions" checkbox
static INT_PTR CALLBACK folderDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:
            SetWindowTextW(GetDlgItem(dlg,4210),utf8ToWide(g_folderTmp.name).c_str());
            { HWND cb=GetDlgItem(dlg,4201); const char* ps[]={"FTP","SFTP","FTPS","FTPES","WEBDAV","WEBDAVS"};
              for(int i=0;i<6;i++) SendMessageA(cb,CB_ADDSTRING,0,(LPARAM)ps[i]);
              int sel=0; for(int i=0;i<6;i++) if(g_folderTmp.proto==ps[i]) sel=i;
              SendMessageA(cb,CB_SETCURSEL,sel,0); }
            { wchar_t pb[16]; swprintf(pb,16,L"%d",g_folderTmp.port?g_folderTmp.port:21); SetDlgItemTextW(dlg,4202,pb); }
            CheckDlgButton(dlg,4203,BST_CHECKED);   // inherit by new sessions: default on
            CheckDlgButton(dlg,4204,BST_UNCHECKED); // apply to existing: default off
            return TRUE;
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                auto get=[&](int id){ wchar_t b[64]; GetDlgItemTextW(dlg,id,b,64); return wideToUtf8(b); };
                { HWND cb=GetDlgItem(dlg,4201); int sel=(int)SendMessageA(cb,CB_GETCURSEL,0,0);
                  const char* ps[]={"FTP","SFTP","FTPS","FTPES","WEBDAV","WEBDAVS"};
                  g_folderTmp.proto=(sel>=0&&sel<6)?ps[sel]:"FTP"; }
                g_folderTmp.port=atoi(get(4202).c_str());
                if(g_folderTmp.port<=0) g_folderTmp.port=21;
                g_folderTmpApply = (IsDlgButtonChecked(dlg,4204)==BST_CHECKED);
                EndDialog(dlg,IDOK); return TRUE;
            }
            if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
// Edit the folder at g_folders[fi]; returns true when the user saved. When
// g_folderTmpApply is set the caller must push proto/port to the child sessions.
static bool promptFolderProps(HWND parent, int fi){
    if(fi<0 || fi>=(int)g_folders.size()) return false;
    g_folderTmp = g_folders[fi];
    g_folderTmpApply = false;
    INT_PTR ret = DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(119),parent,folderDlgProc,0);
    if(ret==IDOK){
        g_folders[fi] = g_folderTmp;
        return true;
    }
    return false;
}

// ---- S-03 认证配置 (Authentication Profiles) ----
// Edit dialog (117): name/user/pass/key/cert/comment for one profile.
static AuthProfile g_authTmp;
static INT_PTR CALLBACK authEditProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:
            DlgSetCaption(dlg,DK_AUTH_TITLE);
            SetDlgItemTextW(dlg,3812,DW(DK_AUTH_NAME).c_str());
            SetDlgItemTextW(dlg,3813,DW(DK_USER).c_str());
            SetDlgItemTextW(dlg,3814,DW(DK_PASS).c_str());
            SetDlgItemTextW(dlg,3815,DW(DK_PRIVATEKEY).c_str());
            SetDlgItemTextW(dlg,3816,DW(DK_CACERT).c_str());
            SetDlgItemTextW(dlg,3817,DW(DK_COMMENT).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_SAVE).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            SetDlgItemTextW(dlg,3801,utf8ToWide(g_authTmp.name).c_str());
            SetDlgItemTextW(dlg,3802,utf8ToWide(g_authTmp.user).c_str());
            SetDlgItemTextW(dlg,3803,utf8ToWide(g_authTmp.pass).c_str());
            SetDlgItemTextW(dlg,3804,utf8ToWide(g_authTmp.keyPath).c_str());
            SetDlgItemTextW(dlg,3805,utf8ToWide(g_authTmp.certPath).c_str());
            SetDlgItemTextW(dlg,3806,utf8ToWide(g_authTmp.comment).c_str());
            return TRUE;
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                auto get=[&](int id){ wchar_t b[512]; GetDlgItemTextW(dlg,id,b,512); return wideToUtf8(b); };
                g_authTmp.name=get(3801); g_authTmp.user=get(3802); g_authTmp.pass=get(3803);
                g_authTmp.keyPath=get(3804); g_authTmp.certPath=get(3805); g_authTmp.comment=get(3806);
                if(g_authTmp.name.empty()){
                    MessageBoxW(dlg,DW(DK_AUTH_EMPTY).c_str(),L"craftFtp",MB_ICONWARNING);
                    return TRUE;
                }
                EndDialog(dlg,IDOK); return TRUE;
            }
            if(LOWORD(wp)==3807||LOWORD(wp)==3808){  // browse key / cert
                wchar_t path[MAX_PATH]={0};
                OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=dlg;
                ofn.lpstrFilter=L"Files (*.*)\0*.*\0\0";
                ofn.lpstrFile=path; ofn.nMaxFile=MAX_PATH;
                ofn.lpstrTitle=L"Browse";
                ofn.Flags=OFN_FILEMUSTEXIST|OFN_HIDEREADONLY;
                if(GetOpenFileNameW(&ofn))
                    SetDlgItemTextW(dlg,LOWORD(wp)==3807?3804:3805,path);
                return TRUE;
            }
            if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
// prompt one profile (new or existing). Returns true on OK.
static bool promptAuthProfile(HWND parent,AuthProfile& p){
    g_authTmp=p;
    INT_PTR ret=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(117),parent,authEditProc,0);
    if(ret==IDOK){ p=g_authTmp; return true; }
    return false;
}
// refresh the profile manager list
static void authListRefresh(HWND lv){
    ListView_DeleteAllItems(lv);
    for(size_t i=0;i<g_profiles.size();++i){
        LVITEMW li{}; li.mask=LVIF_TEXT; li.iItem=(int)i; li.iSubItem=0;
        std::wstring name=utf8ToWide(g_profiles[i].name);
        li.pszText=(LPWSTR)name.c_str();
        ListView_InsertItem(lv,&li);
        std::wstring user=utf8ToWide(g_profiles[i].user);
        std::wstring key=utf8ToWide(g_profiles[i].keyPath);
        ListView_SetItemText(lv,(int)i,1,(LPWSTR)user.c_str());
        ListView_SetItemText(lv,(int)i,2,(LPWSTR)key.c_str());
    }
}
// manager dialog (116)
static int g_authSelIdx=-1;
static INT_PTR CALLBACK authMgrProc(HWND dlg,UINT m,WPARAM wp,LPARAM lp){
    switch(m){
        case WM_INITDIALOG: {
            DlgSetCaption(dlg,DK_AUTH_TITLE);
            SetDlgItemTextW(dlg,3702,DW(DK_AUTH_NEW).c_str());
            SetDlgItemTextW(dlg,3703,DW(DK_AUTH_EDIT).c_str());
            SetDlgItemTextW(dlg,3704,DW(DK_AUTH_DEL).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CLOSE).c_str());
            HWND lv=GetDlgItem(dlg,3701);
            ListView_SetExtendedListViewStyle(lv,LVS_EX_FULLROWSELECT|LVS_EX_GRIDLINES);
            LVCOLUMNW c{};
            c.mask=LVCF_TEXT|LVCF_WIDTH;
            c.pszText=(LPWSTR)DW(DK_NAME).c_str(); c.cx=120; ListView_InsertColumn(lv,0,&c);
            c.pszText=(LPWSTR)DW(DK_USER).c_str(); c.cx=100; ListView_InsertColumn(lv,1,&c);
            c.pszText=(LPWSTR)DW(DK_PRIVATEKEY).c_str(); c.cx=120; ListView_InsertColumn(lv,2,&c);
            authListRefresh(lv);
            return TRUE; }
        case WM_COMMAND:
            if(LOWORD(wp)==3702){  // New
                AuthProfile p;
                if(promptAuthProfile(dlg,p)){
                    g_profiles.push_back(p);
                    saveSessions();
                    authListRefresh(GetDlgItem(dlg,3701));
                }
                return TRUE;
            }
            if(LOWORD(wp)==3703){  // Edit
                HWND lv=GetDlgItem(dlg,3701);
                int sel=ListView_GetNextItem(lv,-1,LVNI_SELECTED);
                if(sel<0||(size_t)sel>=g_profiles.size()) return TRUE;
                AuthProfile p=g_profiles[sel];
                if(promptAuthProfile(dlg,p)){
                    g_profiles[sel]=p;
                    saveSessions();
                    authListRefresh(lv);
                }
                return TRUE;
            }
            if(LOWORD(wp)==3704){  // Delete
                HWND lv=GetDlgItem(dlg,3701);
                int sel=ListView_GetNextItem(lv,-1,LVNI_SELECTED);
                if(sel<0||(size_t)sel>=g_profiles.size()) return TRUE;
                std::string pname=g_profiles[sel].name;
                // Warn if any session references this profile.
                bool used=false;
                for(auto& s : g_sessions) if(s.profile==pname) used=true;
                std::wstring q=DW(DK_AUTH_DEL_Q)+L" \""+utf8ToWide(pname)+L"\"?";
                if(used) q+=L"\n"+DW(DK_AUTH_DEL_USED);
                if(MessageBoxW(dlg,q.c_str(),DW(DK_CONFIRM).c_str(),MB_YESNO|MB_ICONQUESTION)==IDYES){
                    g_profiles.erase(g_profiles.begin()+sel);
                    // Unbind sessions that referenced the deleted profile.
                    for(auto& s : g_sessions) if(s.profile==pname) s.profile.clear();
                    saveSessions();
                    authListRefresh(lv);
                }
                return TRUE;
            }
            if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static void promptAuthMgr(HWND parent){
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(116),parent,authMgrProc,0);
}

// ---- S-06 主机密钥管理对话框 ----
static void hkListRefresh(HWND lv){
    ListView_DeleteAllItems(lv);
    int idx=0;
    std::lock_guard<std::mutex> lk(g_knownHostsMu);   // B-03: guard map iteration
    for(auto& kv : g_knownHosts){
        LVITEMW li{}; li.mask=LVIF_TEXT; li.iItem=idx; li.iSubItem=0;
        // BUG-34: keys are "host:port|keytype". Show host:port in column 1 and
        // the algorithm as a prefix of the fingerprint so both stay readable.
        std::string host=kv.first, alg;
        size_t bar=host.rfind('|');
        if(bar!=std::string::npos){ alg=host.substr(bar+1); host.erase(bar); }
        std::wstring whost=utf8ToWide(host);
        li.pszText=(LPWSTR)whost.c_str();
        ListView_InsertItem(lv,&li);
        std::wstring fp=utf8ToWide(alg.empty()?std::string():("["+alg+"] "))+utf8ToWide("SHA256:"+kv.second);
        ListView_SetItemText(lv,idx,1,(LPWSTR)fp.c_str());
        ++idx;
    }
}
static INT_PTR CALLBACK hkMgrProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG: {
            DlgSetCaption(dlg,DK_HK_MGR_TITLE);
            SetDlgItemTextW(dlg,3902,DW(DK_HK_DEL).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CLOSE).c_str());
            HWND lv=GetDlgItem(dlg,3901);
            ListView_SetExtendedListViewStyle(lv,LVS_EX_FULLROWSELECT|LVS_EX_GRIDLINES);
            LVCOLUMNW c{};
            c.mask=LVCF_TEXT|LVCF_WIDTH;
            c.pszText=(LPWSTR)DW(DK_HK_COL_HOST).c_str(); c.cx=150; ListView_InsertColumn(lv,0,&c);
            c.pszText=(LPWSTR)DW(DK_HK_COL_FP).c_str(); c.cx=250; ListView_InsertColumn(lv,1,&c);
            hkListRefresh(lv);
            return TRUE; }
        case WM_COMMAND:
            if(LOWORD(wp)==3902){  // delete selected
                HWND lv=GetDlgItem(dlg,3901);
                int sel=ListView_GetNextItem(lv,-1,LVNI_SELECTED);
                if(sel<0) return TRUE;
                // Map the selected row back to the map key (ordered iteration).
                std::string key;
                { std::lock_guard<std::mutex> lk(g_knownHostsMu);
                  int i=0; for(auto& kv : g_knownHosts){ if(i==sel){ key=kv.first; break; } ++i; } }
                if(key.empty()) return TRUE;
                std::wstring q=DW(DK_HK_DEL_Q)+L" \""+utf8ToWide(key)+L"\"?";
                if(MessageBoxW(dlg,q.c_str(),DW(DK_CONFIRM).c_str(),MB_YESNO|MB_ICONQUESTION)==IDYES){
                    { std::lock_guard<std::mutex> lk(g_knownHostsMu); g_knownHosts.erase(key); }
                    saveSessions();
                    hkListRefresh(lv);
                }
                return TRUE;
            }
            if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static void promptHostKeyMgr(HWND parent){
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(118),parent,hkMgrProc,0);
}

// ---- S-07 会话桌面快捷方式 ----
// Create a Desktop .lnk that launches craftFtp.exe -site:<index> (a cascade
// window that auto-connects the session). Uses IShellLinkW + IPersistFile.
static void createSiteShortcut(HWND hwnd,int idx){
    if(idx<0||(size_t)idx>=g_sessions.size()) return;
    Session& s=g_sessions[idx];
    wchar_t desk[MAX_PATH]={0};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_DESKTOPDIRECTORY,nullptr,0,desk))){
        MessageBoxW(hwnd,DW(DK_SHORTCUT_FAIL).c_str(),L"craftFtp",MB_ICONERROR);
        return;
    }
    std::wstring lnk=std::wstring(desk)+L"\\"+utf8ToWide(s.name)+L".lnk";
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    IShellLinkW* sl=nullptr;
    bool ok=false;
    if(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_IShellLinkW,(void**)&sl))){
        wchar_t self[MAX_PATH]={0};
        GetModuleFileNameW(nullptr,self,MAX_PATH);
        sl->SetPath(self);
        std::wstring args=L"-site:"+std::to_wstring(idx);
        sl->SetArguments(args.c_str());
        sl->SetDescription(utf8ToWide(s.name).c_str());
        sl->SetWorkingDirectory(desk);
        IPersistFile* pf=nullptr;
        if(SUCCEEDED(sl->QueryInterface(IID_IPersistFile,(void**)&pf))){
            ok = SUCCEEDED(pf->Save(lnk.c_str(),TRUE));
            pf->Release();
        }
        sl->Release();
    }
    if(hr==S_OK||hr==S_FALSE) CoUninitialize();
    if(ok) MessageBoxW(hwnd,(DW(DK_SHORTCUT_OK)+lnk).c_str(),L"craftFtp",MB_ICONINFORMATION);
    else   MessageBoxW(hwnd,DW(DK_SHORTCUT_FAIL).c_str(),L"craftFtp",MB_ICONERROR);
}
// ---- macdonald-07 改变文件权限 (CHMOD) ----
// Result of the CHMOD dialog. modeOct is like "644"; recurse asks for -R.
struct ChmodResult { std::string modeOct; bool recurse=false; };
static ChmodResult g_chmodTmp;
// Xftp-style permission editor: 3 triads (owner/group/other) x (read/write/exec).
// Checkbox IDs in resource 108: owner 3420-3422, group 3423-3425, other 3426-3428.
static const int kChmodBox[9]={3420,3421,3422, 3423,3424,3425, 3426,3427,3428};
// octal string -> 9 checkboxes. Uses the LAST 3 octal digits, so 0644 and 644
// both map to rw-/r--/r--. Missing/fewer digits are treated as 0.
static void chmodOctalToChecks(HWND dlg,const std::string& oct){
    int vals[8]; int k=0;
    for(char c:oct) if(c>='0'&&c<='7' && k<8) vals[k++]=c-'0';
    int d[3]={0,0,0};
    if(k>=3){ d[0]=vals[k-3]; d[1]=vals[k-2]; d[2]=vals[k-1]; }
    else for(int i=0;i<k;++i) d[i]=vals[i];   // <3 digits: left-align, rest 0
    for(int g=0;g<3;++g) for(int b=0;b<3;++b){
        int bit=4>>b; // 4,2,1
        CheckDlgButton(dlg,kChmodBox[g*3+b],(d[g]&bit)?BST_CHECKED:BST_UNCHECKED);
    }
}
// 9 checkboxes -> 3-digit octal string, written back into the edit box.
static void chmodChecksToOctal(HWND dlg){
    int d[3]={0,0,0};
    for(int g=0;g<3;++g){ int v=0;
        if(IsDlgButtonChecked(dlg,kChmodBox[g*3+0])==BST_CHECKED) v|=4;
        if(IsDlgButtonChecked(dlg,kChmodBox[g*3+1])==BST_CHECKED) v|=2;
        if(IsDlgButtonChecked(dlg,kChmodBox[g*3+2])==BST_CHECKED) v|=1;
        d[g]=v;
    }
    wchar_t b[8]; swprintf(b,8,L"%d%d%d",d[0],d[1],d[2]);
    SetDlgItemTextW(dlg,3401,b);
}
static INT_PTR CALLBACK chmodDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:
            // V-01: localize CHMOD dialog per language.
            DlgSetCaption(dlg,DK_CHMOD_TITLE);
            SetDlgItemTextW(dlg,3403,DW(DK_PERM_FILE).c_str());
            SetDlgItemTextW(dlg,3404,DW(DK_PERM_HINT).c_str());
            SetDlgItemTextW(dlg,3432,DW(DK_PERM_NOTE).c_str());
            SetDlgItemTextW(dlg,3429,DW(DK_PERM_OWNER).c_str());
            SetDlgItemTextW(dlg,3430,DW(DK_PERM_GROUP).c_str());
            SetDlgItemTextW(dlg,3431,DW(DK_PERM_OTHER).c_str());
            for(int i=0;i<9;++i)
                SetDlgItemTextW(dlg,kChmodBox[i],DW(DK_PERM_READ + (i%3)).c_str());
            SetDlgItemTextW(dlg,3402,DW(DK_RECURSE).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_OK).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            SetDlgItemTextW(dlg,3401,utf8ToWide(g_chmodTmp.modeOct).c_str());
            chmodOctalToChecks(dlg,g_chmodTmp.modeOct);   // seed checkboxes from octal
            return TRUE;
        case WM_COMMAND: {
            int id=LOWORD(wp), code=HIWORD(wp);
            // Octal edit changed by user -> update checkboxes (avoid feedback loop:
            // only on EN_CHANGE with the edit as the control, not programmatic sets).
            if(id==3401 && code==EN_CHANGE){ wchar_t b[16]; GetDlgItemTextW(dlg,3401,b,16);
                chmodOctalToChecks(dlg,wideToUtf8(b)); return TRUE; }
            // Any permission checkbox toggled -> recompute octal.
            for(int i=0;i<9;++i) if(id==kChmodBox[i]){ chmodChecksToOctal(dlg); return TRUE; }
            if(id==IDOK){
                wchar_t b[16]; GetDlgItemTextW(dlg,3401,b,16);
                g_chmodTmp.modeOct=wideToUtf8(b);
                g_chmodTmp.recurse=(IsDlgButtonChecked(dlg,3402)==BST_CHECKED);
                EndDialog(dlg,IDOK); return TRUE;
            }
            if(id==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        }
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
// Launch CHMOD for the selected remote file. Enqueues WC_CHMOD on confirm.
static void startChmod(HWND hwnd){
    if(!isConn()){ MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    std::string name=selectedName(g_remList);
    if(name.empty()){ MessageBoxW(hwnd, DW(DK_SEL_REMOTE_PERM).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    // Seed default mode based on cached permissions if available (else 644).
    g_chmodTmp.modeOct="644"; g_chmodTmp.recurse=false;
    INT_PTR r=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(108),hwnd,chmodDlgProc,0);
    if(r!=IDOK) return;
    // F-02: recursive mode must be the switch "-R", not a bare "R" token
    // (the old form produced "chmod R 644 path", which always failed).
    std::string mode=(g_chmodTmp.recurse?"-R ":"")+g_chmodTmp.modeOct;
    std::string path=remoteJoin(g_remoteDir,name);
    enqueue(WC_CHMOD,path,mode,"",g_port,0);
    logLine("CHMOD "+g_chmodTmp.modeOct+(g_chmodTmp.recurse?" (recursive)":"")+" "+name);
}
// ---- macdonald-08 执行远程命令 (Execute Command) ----
// Runs a one-shot command on the remote host through the in-process libssh2
// session (same persistent connection as SFTP; see sftpRun) and shows the
// captured output in the dialog output box. No external ssh.exe is spawned.
#include "run_capture.inc"   // still used by the key-management dialog (ssh-keygen)

// F-09: async execution context. sftpRun blocks on the shared libssh2 session,
// so run it on a worker thread and post the result back to the dialog. The
// context is heap-allocated; the worker deletes it if the dialog is gone.
struct ExecCtx { std::string cmd; std::string out; std::string err; bool ok=false; HWND dlg=nullptr; };
static DWORD WINAPI execWorker(LPVOID p){
    ExecCtx* ctx = (ExecCtx*)p;
    // Run the blocking SSH exec on a worker thread. hwnd=g_mainHwnd keeps
    // sftpRun's postLog diagnostics flowing to the main window; the session is
    // the persistent SFTP one and is serialized by the SFTP critical section.
    // G-03: pass an onChunk callback so stdout/stderr stream to the dialog in
    // real time (each chunk is a heap string freed by the dialog on receipt).
    auto chunk = [ctx](const std::string& s, bool isErr){
        // Post a copy; the dialog deletes it after appending. If the dialog is
        // gone (failed post) the callback payload is freed by postMsg.
        postMsg(ctx->dlg, WM_APP_EXEC_CHUNK, (WPARAM)isErr, (LPARAM)new std::string(s));
    };
    ctx->ok = sftpRun(g_mainHwnd, ctx->cmd, ctx->out, &ctx->err, chunk);
    if(!PostMessageW(ctx->dlg, WM_APP_EXEC, (WPARAM)ctx->ok, (LPARAM)ctx)) delete ctx;
    return 0;
}

static INT_PTR CALLBACK execDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM lp){
    switch(m){
        case WM_INITDIALOG: {
            // V-01: localize execute-command dialog per language.
            DlgSetCaption(dlg,DK_EXEC_TITLE);
            SetDlgItemTextW(dlg,3504,DW(DK_COMMAND).c_str());
            SetDlgItemTextW(dlg,3502,DW(DK_RUN).c_str());
            SetDlgItemTextW(dlg,3505,DW(DK_OUTPUT).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CLOSE).c_str());
            SetWindowLongPtrW(dlg, DWLP_USER, 0);   // G-03: reset the stderr-divider flag
            SetFocus(GetDlgItem(dlg,3501));
            return FALSE; }
        case WM_COMMAND:
            if(LOWORD(wp)==3502){ // Run
                wchar_t cmd[1024]; GetDlgItemTextW(dlg,3501,cmd,1024);
                std::string cmdU8 = wideToUtf8(cmd);
                if(cmdU8.empty()) return TRUE;
                SetDlgItemTextW(dlg,3503,DW(DK_EXEC_RUNNING).c_str());
                SetWindowLongPtrW(dlg, DWLP_USER, 0);   // G-03: fresh run, reset divider flag
                // F-09: run the remote command asynchronously through the
                // in-process libssh2 session so a long command (e.g. a build,
                // tail -f) does not freeze the dialog. The worker thread runs
                // sftpRun (blocking on the shared session), then posts the
                // result back to this dialog via WM_APP_EXEC.
                ExecCtx* ctx = new ExecCtx{cmdU8, std::string(), std::string(), false, dlg};
                EnableWindow(GetDlgItem(dlg,3502),FALSE);  // disable Run until done
                EnableWindow(GetDlgItem(dlg,3501),FALSE);  // freeze the input line
                {   // P1: close the thread handle (it would leak one per Run); the
                    // worker owns ctx and exits on its own.
                    HANDLE th=CreateThread(nullptr,0,execWorker,ctx,0,nullptr);
                    if(th) CloseHandle(th);
                    else { delete ctx; EnableWindow(GetDlgItem(dlg,3502),TRUE); EnableWindow(GetDlgItem(dlg,3501),TRUE); }
                }
                return TRUE;
            }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_APP_EXEC_CHUNK: {   // G-03: real-time output from the running command.
            std::string* s = (std::string*)lp;
            if(s){
                bool isErr = (wp != 0);
                HWND ed = GetDlgItem(dlg,3503);
                // Insert a divider the first time stderr content arrives so the
                // two streams stay visually separated (matches the final view).
                if(isErr && !GetWindowLongPtrW(dlg, DWLP_USER)){
                    SetWindowLongPtrW(dlg, DWLP_USER, 1);
                    // only add the divider if stdout produced something already
                    int len = GetWindowTextLengthW(ed);
                    if(len > 0){
                        SendMessageW(ed, EM_SETSEL, len, len);
                        SendMessageW(ed, EM_REPLACESEL, FALSE, (LPARAM)L"\n[stderr]\n");
                    }
                }
                int len = GetWindowTextLengthW(ed);
                SendMessageW(ed, EM_SETSEL, len, len);
                std::wstring w = utf8ToWide(*s);
                SendMessageW(ed, EM_REPLACESEL, FALSE, (LPARAM)w.c_str());
                // Keep the view scrolled to the newest output.
                SendMessageW(ed, EM_SETSEL, GetWindowTextLengthW(ed), GetWindowTextLengthW(ed));
                SendMessageW(ed, EM_SCROLLCARET, 0, 0);
                delete s;
            }
            return TRUE;
        }
        case WM_APP_EXEC: {   // F-09: worker finished; show the result.
            ExecCtx* ctx = (ExecCtx*)lp;
            // Guard against a stale message if the dialog HWND was reused by a
            // newly opened dialog before the worker posted its result.
            if(ctx->dlg != dlg){ delete ctx; return TRUE; }
            bool ok = ctx->ok;
            std::string out = ctx->out;
            std::string err = ctx->err;
            delete ctx;
            HWND ed = GetDlgItem(dlg,3503);
            // G-03: the output box may already hold real-time streamed content
            // (WM_APP_EXEC_CHUNK). Only inject a final summary when the command
            // failed or produced nothing at all; otherwise the streams are
            // already visible and must not be overwritten/duplicated.
            bool streamed = (GetWindowTextLengthW(ed) > 0);
            std::string tail;
            if(!ok) tail = D(DK_EXEC_CANNOT_START);
            else if(out.empty() && err.empty() && !streamed) tail = D(DK_EXEC_NO_OUTPUT);
            // Non-streamed fallback (e.g. callers that never passed a callback):
            // show the captured stdout/stderr with a divider.
            if(!streamed && (out.size() || err.size())){
                tail = out;
                if(!err.empty()){
                    if(!tail.empty()) tail += "\n\n[stderr]\n";
                    tail += err;
                }
            }
            if(!tail.empty()){
                int len = GetWindowTextLengthW(ed);
                SendMessageW(ed, EM_SETSEL, len, len);
                if(len > 0) SendMessageW(ed, EM_REPLACESEL, FALSE, (LPARAM)L"\n");
                std::wstring w = utf8ToWide(tail);
                SendMessageW(ed, EM_REPLACESEL, FALSE, (LPARAM)w.c_str());
                SendMessageW(ed, EM_SETSEL, GetWindowTextLengthW(ed), GetWindowTextLengthW(ed));
                SendMessageW(ed, EM_SCROLLCARET, 0, 0);
            }
            SetWindowLongPtrW(dlg, DWLP_USER, 0);   // reset the stderr-divider flag
            EnableWindow(GetDlgItem(dlg,3502),TRUE);   // re-enable Run
            EnableWindow(GetDlgItem(dlg,3501),TRUE);   // re-enable the input line
            return TRUE;
        }
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static void showExecCmd(HWND h){
    if(!isConn()){ MessageBoxW(h, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(109),h,execDlgProc,0);
}
// S-04: locate puttygen.exe (PuTTY / TortoiseGit) for PPK->PEM conversion.
static std::string findPuttygen(){
    static const char* candidates[]={
        "C:/Program Files/PuTTY/puttygen.exe",
        "C:/Program Files (x86)/PuTTY/puttygen.exe",
        "C:/Program Files/TortoiseGit/bin/puttygen.exe",
        "C:/Program Files (x86)/TortoiseGit/bin/puttygen.exe",
    };
    for(auto c: candidates){ if(GetFileAttributesA(c)!=INVALID_FILE_ATTRIBUTES) return c; }
    // PATH search
    char pathBuf[16384]; DWORD n=GetEnvironmentVariableA("PATH",pathBuf,sizeof(pathBuf));
    std::string path=(n>0&&n<sizeof(pathBuf))?pathBuf:"";
    std::stringstream ss(path); std::string dir;
    while(std::getline(ss,dir,';')){
        if(dir.empty()) continue;
        std::string full=dir+"\\puttygen.exe";
        if(GetFileAttributesA(full.c_str())!=INVALID_FILE_ATTRIBUTES) return full;
    }
    return "";
}
// ---- macdonald-11 密钥管理 (Key Management) ----
// Generate an SSH keypair by invoking ssh-keygen.exe (ships with Windows OpenSSH).
// The dialog lets the user pick a key type, output path and optional comment.
static INT_PTR CALLBACK keyDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG: {
            // V-01: localize key-management dialog per language.
            DlgSetCaption(dlg,DK_KEY_TITLE);
            SetDlgItemTextW(dlg,3606,DW(DK_KEYTYPE).c_str());
            SetDlgItemTextW(dlg,3607,DW(DK_SAVEPATH).c_str());
            SetDlgItemTextW(dlg,3608,DW(DK_COMMENT).c_str());
            SetDlgItemTextW(dlg,3604,DW(DK_GENERATE).c_str());
            SetDlgItemTextW(dlg,3609,DW(DK_IMPORTKEY).c_str());
            SetDlgItemTextW(dlg,3611,DW(DK_IMPORT).c_str());
            // Key types in common modern order; index order must match the array
            // used when Generate is pressed.
            HWND cb=GetDlgItem(dlg,3601);
            const char* types[]={"ed25519","rsa (3072)","ecdsa (p256)","dsa (1024)"};
            for(int i=0;i<4;i++) SendMessageA(cb,CB_ADDSTRING,0,(LPARAM)types[i]);
            SendMessageA(cb,CB_SETCURSEL,0,0);   // default ed25519
            // Suggest a default save path in the user profile.
            wchar_t wprof[MAX_PATH];
            if(SHGetFolderPathW(dlg,CSIDL_PROFILE,nullptr,0,wprof)==S_OK){
                std::string def=wideToUtf8(wprof)+"\\.ssh\\id_ed25519";
                SetDlgItemTextW(dlg,3602,utf8ToWide(def).c_str());
            }
            return TRUE; }
        case WM_COMMAND:
            if(LOWORD(wp)==3604){ // Generate
                int sel=(int)SendMessageA(GetDlgItem(dlg,3601),CB_GETCURSEL,0,0);
                if(sel<0) sel=0;
                const char* typeArgs[]={"-t ed25519","-t rsa -b 3072","-t ecdsa -b 256","-t dsa"};
                wchar_t wpath[512],wcomment[256];
                GetDlgItemTextW(dlg,3602,wpath,512);
                GetDlgItemTextW(dlg,3603,wcomment,256);
                std::string path=wideToUtf8(wpath), comment=wideToUtf8(wcomment);
                if(path.empty()){ MessageBoxW(dlg, DW(DK_ENTER_SAVEPATH).c_str(), L"craftFtp", MB_ICONWARNING); return TRUE; }
                // P1#21/#22: build argv explicitly; no "2>&1" token, and the path
                // and comment are quoted so a quote inside them cannot inject args.
                std::vector<std::wstring> argv = {L"ssh-keygen.exe"};
                {   // "-t ed25519" / "-t rsa -b 3072" ... split into switches
                    std::wstring a2 = utf8ToWide(std::string(typeArgs[sel]));
                    std::wstring cur;
                    for (wchar_t ch : a2) {
                        if (ch == L' ') { if (!cur.empty()) { argv.push_back(cur); cur.clear(); } }
                        else cur.push_back(ch);
                    }
                    if (!cur.empty()) argv.push_back(cur);
                }
                argv.push_back(L"-f");     argv.push_back(quoteArg(path));
                argv.push_back(L"-N");     argv.push_back(L"\"\"");
                argv.push_back(L"-q");
                if (!comment.empty()) { argv.push_back(L"-C"); argv.push_back(quoteArg(comment)); }
                std::wstring full = joinArgs(argv);
                RunCapture rc = runCapture(full, 30000);
                std::string exitMsg = rc.text;
                DWORD exitCode = rc.launched ? rc.exitCode : 1;
                if(exitCode==0){
                    std::wstring wmsg=DW(DK_KEY_OK_MSG)+utf8ToWide(path)+L"\n"+utf8ToWide(path)+L".pub";
                    SetDlgItemTextW(dlg,3605,DW(DK_KEY_OK_STATUS).c_str());
                    MessageBoxW(dlg,wmsg.c_str(),DW(DK_KEY_OK_TITLE).c_str(),MB_ICONINFORMATION);
                } else {
                    std::wstring wmsg=utf8ToWide(exitMsg.empty()?D(DK_KEY_FAIL_NOOUT):exitMsg);
                    SetDlgItemTextW(dlg,3605,wmsg.c_str());
                    MessageBoxW(dlg,wmsg.c_str(),L"craftFtp",MB_ICONERROR);
                }
                return TRUE;
            }
                                    if(LOWORD(wp)==3611){ // S-04: import a private key (PEM/PPK)
                wchar_t path[MAX_PATH]={0};
                OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=dlg;
                ofn.lpstrFilter=L"Private keys (*.pem;*.ppk;*key)\0*.pem;*.ppk;*key\0All files (*.*)\0*.*\0\0";
                ofn.lpstrFile=path; ofn.nMaxFile=MAX_PATH;
                ofn.lpstrTitle=L"Import private key";
                ofn.Flags=OFN_FILEMUSTEXIST|OFN_HIDEREADONLY;
                if(!GetOpenFileNameW(&ofn)) return TRUE;
                std::string sel=wideToUtf8(path);
                std::string lower=sel; for(auto& ch:lower) ch=(char)tolower((unsigned char)ch);
                std::string out=sel;
                if(lower.size()>=4 && lower.substr(lower.size()-4)==".ppk"){
                    // PPK: convert to PEM with puttygen.exe if available.
                    std::string pg=findPuttygen();
                    if(pg.empty()){
                        SetDlgItemTextW(dlg,3605,DW(DK_NO_PUTTYGEN).c_str());
                        MessageBoxW(dlg,DW(DK_NO_PUTTYGEN).c_str(),L"craftFtp",MB_ICONWARNING);
                        return TRUE;
                    }
                    std::string pemPath=out+".pem";
                    std::wstring cmd=quoteArg(pg)+L" "+quoteArg(sel)+L" -O private-openssh -o "+quoteArg(pemPath);
                    RunCapture rc=runCapture(cmd,30000);
                    if(rc.launched && rc.exitCode==0){
                        out=out+".pem";
                        SetDlgItemTextW(dlg,3605,DW(DK_IMPORT_CONVERTED).c_str());
                    } else {
                        SetDlgItemTextW(dlg,3605,DW(DK_IMPORT_FAIL).c_str());
                        MessageBoxW(dlg,DW(DK_IMPORT_FAIL).c_str(),L"craftFtp",MB_ICONERROR);
                        return TRUE;
                    }
                }
                g_cfgKeyPath=out;
                saveAppSettings();
                SetDlgItemTextW(dlg,3602,utf8ToWide(out).c_str());
                SetDlgItemTextW(dlg,3605,DW(DK_IMPORT_OK).c_str());
                return TRUE;
            }
if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static void showKeyWiz(HWND h){
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(110),h,keyDlgProc,0);
}
// ---- macdonald-12 文件过滤 (File Filter) ----
static void populateListView(HWND lv,const std::vector<FileInfo>& items);  // fwd decl (defined below)
static INT_PTR CALLBACK filterDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    // F-04: reload the rule-set combo from g_filterRules, select g_filterCur.
    auto reloadCombo=[&](){
        HWND cb=GetDlgItem(dlg,3705);
        SendMessageW(cb,CB_RESETCONTENT,0,0);
        for(int i=0;i<(int)g_filterRules.size();i++)
            SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)utf8ToWide(g_filterRules[i].name).c_str());
        if(g_filterCur>=0 && g_filterCur<(int)g_filterRules.size())
            SendMessageW(cb,CB_SETCURSEL,g_filterCur,0);
        else { SendMessageW(cb,CB_SETCURSEL,-1,0); g_filterCur=-1; }
    };
    // Read the combo's edit text (the rule-set name field).
    auto comboText=[&](std::string& out){
        wchar_t b[128]; GetDlgItemTextW(dlg,3705,b,128); out=wideToUtf8(b);
    };
    switch(m){
        case WM_INITDIALOG:
            // V-01: localize file-filter dialog per language.
            DlgSetCaption(dlg,DK_FILTER_TITLE);
            SetDlgItemTextW(dlg,3703,DW(DK_FILTER_RULESET).c_str());
            SetDlgItemTextW(dlg,3708,DW(DK_FILTER_PATTERN).c_str());
            SetDlgItemTextW(dlg,3704,DW(DK_FILTER_HINT).c_str());
            SetDlgItemTextW(dlg,3702,DW(DK_CLEAR).c_str());
            SetDlgItemTextW(dlg,3706,DW(DK_FILTER_SAVE).c_str());
            SetDlgItemTextW(dlg,3707,DW(DK_FILTER_DEL).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_APPLY).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            reloadCombo();
            SetDlgItemTextW(dlg,3701,utf8ToWide(g_fileFilter).c_str());
            return TRUE;
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){           // Apply
                wchar_t b[512]; GetDlgItemTextW(dlg,3701,b,512);
                g_fileFilter=wideToUtf8(b);
                // If a rule set is selected, sync its pattern to what was applied.
                if(g_filterCur>=0 && g_filterCur<(int)g_filterRules.size())
                    g_filterRules[g_filterCur].pattern=g_fileFilter;
                saveAppSettings();
                EndDialog(dlg,IDOK); return TRUE;
            }
            if(LOWORD(wp)==3702){           // Clear
                SetDlgItemTextW(dlg,3701,L"");
                return TRUE;
            }
            if(HIWORD(wp)==CBN_SELCHANGE && LOWORD(wp)==3705){  // picked a rule set
                int sel=(int)SendMessageW(GetDlgItem(dlg,3705),CB_GETCURSEL,0,0);
                if(sel>=0 && sel<(int)g_filterRules.size()){
                    g_filterCur=sel;
                    SetDlgItemTextW(dlg,3701,utf8ToWide(g_filterRules[sel].pattern).c_str());
                }
                return TRUE;
            }
            if(LOWORD(wp)==3706){           // Save current pattern as a rule set
                std::string nm; comboText(nm);
                std::string pt;
                { wchar_t pb[512]; GetDlgItemTextW(dlg,3701,pb,512); pt=wideToUtf8(pb); }
                if(nm.empty()) nm="Rule "+std::to_string(g_filterRules.size()+1);
                // Replace an existing rule set with the same name, else append.
                int idx=-1;
                for(int i=0;i<(int)g_filterRules.size();i++) if(g_filterRules[i].name==nm){ idx=i; break; }
                if(idx>=0){ g_filterRules[idx].pattern=pt; g_filterCur=idx; }
                else { FilterRule r; r.name=nm; r.pattern=pt; g_filterRules.push_back(r); g_filterCur=(int)g_filterRules.size()-1; }
                reloadCombo();
                saveAppSettings();
                return TRUE;
            }
            if(LOWORD(wp)==3707){           // Delete the selected rule set
                int sel=(int)SendMessageW(GetDlgItem(dlg,3705),CB_GETCURSEL,0,0);
                if(sel>=0 && sel<(int)g_filterRules.size()){
                    g_filterRules.erase(g_filterRules.begin()+sel);
                    if(g_filterCur>sel) g_filterCur--;
                    else if(g_filterCur==sel) g_filterCur=sel<(int)g_filterRules.size()?sel:-1;
                    reloadCombo();
                    saveAppSettings();
                }
                return TRUE;
            }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static void showFileFilter(HWND h){
    INT_PTR r=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(111),h,filterDlgProc,0);
    if(r==IDOK){
        // Re-render both lists with the new filter applied.
        populateListView(g_remList,g_remoteList);
        populateListView(g_locList,g_localList);
        logLine("File filter: "+(g_fileFilter.empty()?std::string("(none)"):g_fileFilter));
    }
}
// ---- macdonald-13 主密码 (Master Password) ----
// 对话框三态：未启用(Set/关闭按钮隐藏)、已启用(显示状态+当前密码，Set 变为更改)。
// 状态文本用 L() 在打开时设置；Set=3405, Disable=3406, Close=IDCANCEL。
static void masterSetStatus(HWND dlg){
    SetDlgItemTextW(dlg,3404,utf8ToWide(g_masterEnabled?L(S_MASTER_ENABLED_LBL):L(S_MASTER_HINT)).c_str());
}
// 启动解锁输入框：仅一个密码框，确认后把输入存入 g_masterPass，由调用方校验。
static INT_PTR CALLBACK masterUnlockDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:
            // V-01: localize master-unlock dialog per language.
            DlgSetCaption(dlg,DK_UNLOCK_TITLE);
            SetDlgItemTextW(dlg,3412,DW(DK_MASTER_LABEL).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_UNLOCK).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            return TRUE;
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                wchar_t b[512]; GetDlgItemTextW(dlg,3411,b,512); g_masterPass=wideToUtf8(b);
                EndDialog(dlg,IDOK); return TRUE;
            }
            if(LOWORD(wp)==IDCANCEL){ g_masterPass.clear(); EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: g_masterPass.clear(); EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static INT_PTR CALLBACK masterDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:
            // V-01: localize master-password dialog per language.
            DlgSetCaption(dlg,DK_MASTER_TITLE);
            SetDlgItemTextW(dlg,3407,DW(DK_STATUS).c_str());
            SetDlgItemTextW(dlg,3408,DW(DK_CURMASTER).c_str());
            SetDlgItemTextW(dlg,3409,DW(DK_NEWMASTER).c_str());
            SetDlgItemTextW(dlg,3410,DW(DK_CONFIRMMASTER).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            // 已启用：要求输入当前主密码；未启用：当前密码框置灰。
            { BOOL hasCur=g_masterEnabled?TRUE:FALSE;
              EnableWindow(GetDlgItem(dlg,3401),hasCur);
              EnableWindow(GetDlgItem(dlg,3406),hasCur);          // 仅启用时允许关闭
              SetDlgItemTextW(dlg,3405,utf8ToWide(g_masterEnabled?L(S_MASTER_CHANGE):L(S_MASTER_SET)).c_str()); }
            masterSetStatus(dlg);
            return TRUE;
        case WM_COMMAND:
            if(LOWORD(wp)==3405){           // Set / Change
                auto get=[&](int id){ wchar_t b[512]; GetDlgItemTextW(dlg,id,b,512); return wideToUtf8(b); };
                std::string cur=get(3401),nw=get(3402),cf=get(3403);
                if(g_masterEnabled){
                    // 校验当前主密码
                    std::string hs;
                    std::vector<BYTE> salt=mpB64dec(g_masterVerifySalt);
                    mpVerifyHash(cur,salt.empty()?nullptr:salt.data(),(ULONG)salt.size(),hs);
                    if(!mpEqConst(hs,g_masterVerifyHash)){ MessageBoxW(dlg,utf8ToWide(L(S_MASTER_MISMATCH)).c_str(),L"craftFtp",MB_ICONWARNING); return TRUE; }
                }
                if(nw.empty()){ MessageBoxW(dlg,utf8ToWide(L(S_MASTER_NEW)).c_str(),L"craftFtp",MB_ICONINFORMATION); return TRUE; }
                if(nw!=cf){ MessageBoxW(dlg,utf8ToWide(L(S_MASTER_ENTER_NEW2)).c_str(),L"craftFtp",MB_ICONWARNING); return TRUE; }
                // H-14: migrate locked credentials with the OLD password BEFORE
                // replacing the verifier. Otherwise saveSessions() writes back
                // old ciphertext and the new key can never decrypt it.
                { std::string why;
                  if(!mpMigrateForNewPassword(cur,why)){
                      MessageBoxW(dlg,utf8ToWide(why).c_str(),L"craftFtp",MB_ICONWARNING);
                      return TRUE;
                  }
                }
                // 生成校验盐+哈希，并把全部会话密码加密为新格式
                BYTE salt[16]; BCryptGenRandom(0,salt,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG);
                g_masterVerifySalt=mpB64enc(salt,16);
                std::string hs; mpVerifyHash(nw,salt,16,hs); g_masterVerifyHash=hs;
                // P-13: a separate enc salt + AES-256-GCM key for v3 records.
                BYTE esalt[16]; BCryptGenRandom(0,esalt,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG);
                g_masterEncSalt=mpB64enc(esalt,16);
                g_masterPass=nw; g_masterEnabled=true;
                if(g_cfgSocksPassStored.empty() && !g_cfgSocksPass.empty()) g_cfgSocksPassStored.clear();
                // legacy key (reads any v2 record) + v3 key (writes everything)
                if(mpDeriveKey(nw,salt,16,100000,g_masterKey)) g_masterKeyValid=true;
                if(mpDeriveKey(nw,esalt,16,150000,g_masterV3Key)) g_masterV3KeyValid=true;
                saveSessions();                       // 触发 pass 字段重写为 enc:v3 密文
                saveAppSettings();                    // proxy password uses the same vault keys
                MessageBoxW(dlg,utf8ToWide(L(S_MASTER_SET_OK)).c_str(),L"craftFtp",MB_ICONINFORMATION);
                masterSetStatus(dlg);
                EnableWindow(GetDlgItem(dlg,3401),TRUE);
                EnableWindow(GetDlgItem(dlg,3406),TRUE);
                SetDlgItemTextW(dlg,3405,utf8ToWide(L(S_MASTER_CHANGE)).c_str());
                SetDlgItemTextW(dlg,3402,L""); SetDlgItemTextW(dlg,3403,L""); SetDlgItemTextW(dlg,3401,L"");
                logLine("Master password enabled");
                return TRUE;
            }
            if(LOWORD(wp)==3406){           // Disable
                // 关闭：解密全部会话为明文，清除校验值
                g_masterEnabled=false; g_masterPass.clear();
                g_masterKeyValid=false; memset(g_masterKey,0,sizeof(g_masterKey));   // P-12
                g_masterV3KeyValid=false; memset(g_masterV3Key,0,sizeof(g_masterV3Key));   // P-13
                g_masterVerifySalt.clear(); g_masterVerifyHash.clear(); g_masterEncSalt.clear();
                saveSessions();
                saveAppSettings();
                MessageBoxW(dlg,utf8ToWide(L(S_MASTER_CLEARED)).c_str(),L"craftFtp",MB_ICONINFORMATION);
                masterSetStatus(dlg);
                SetDlgItemTextW(dlg,3405,utf8ToWide(L(S_MASTER_SET)).c_str());
                EnableWindow(GetDlgItem(dlg,3401),FALSE);
                EnableWindow(GetDlgItem(dlg,3406),FALSE);
                logLine("Master password disabled");
                return TRUE;
            }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static void showMasterPassword(HWND h){
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(112),h,masterDlgProc,0);
}
// 启动解锁：若启用了主密码，弹一次输入框校验；通过则解密，否则会话密码留空。
static void masterUnlockAtStartup(HWND h){
    if(!g_masterEnabled) return;
    if(g_masterVerifyHash.empty()||g_masterVerifySalt.empty()) return;
    // 简单输入框：复用主密码对话框太重，这里用一次性小型对话框（ID 113）。
    INT_PTR r=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(113),h,masterUnlockDlgProc,0);
    if(r==IDOK){
        std::string hs;
        std::vector<BYTE> salt=mpB64dec(g_masterVerifySalt);
        mpVerifyHash(g_masterPass,salt.empty()?nullptr:salt.data(),(ULONG)salt.size(),hs);
        if(!mpEqConst(hs,g_masterVerifyHash)){
            g_masterPass.clear();
            MessageBoxW(h,utf8ToWide(L(S_MASTER_WRONG)).c_str(),L"craftFtp",MB_ICONWARNING);
            logLine("Master unlock failed");
        } else {
            // P-12: derive+cache the legacy master key once; existing v2 records
            // decrypt with it (per-record IV) instead of a per-record PBKDF2(100k).
            { std::vector<BYTE> sk=mpB64dec(g_masterVerifySalt);
              if(!sk.empty() && mpDeriveKey(g_masterPass,sk.data(),(ULONG)sk.size(),100000,g_masterKey))
                  g_masterKeyValid=true; }
            // P-13: derive the v3 (AES-256-GCM) key from a SEPARATE encSalt; create
            // that salt on first unlock of an install that predates v3.
            { std::vector<BYTE> es=mpB64dec(g_masterEncSalt);
              if(es.size()!=16){
                  BYTE ns[16];
                  if(BCryptGenRandom(0,ns,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0){
                      g_masterEncSalt=mpB64enc(ns,16);
                      es.assign(ns,ns+16);
                  }
              }
              if(es.size()==16 && mpDeriveKey(g_masterPass,es.data(),(ULONG)es.size(),150000,g_masterV3Key))
                  g_masterV3KeyValid=true; }
            // P0#3: sessions/profiles/socks were loaded while locked; recover their
            // secrets now. P-13: also jumpPass, which the old loop forgot.
            bool legacy=false;
            for(auto& s2 : g_sessions){
                s2.pass = mpDecryptField(s2.passStored);
                if(!s2.jumpPassStored.empty()) s2.jumpPass = mpDecryptField(s2.jumpPassStored);
                if(mpIsLegacyCipher(s2.passStored)||mpIsLegacyCipher(s2.jumpPassStored)) legacy=true;
                if(s2.pass.empty() && mpIsEncrypted(s2.passStored))
                    logLine("Session '"+s2.name+"' could not be decrypted (wrong master password?)");
            }
            for(auto& p : g_profiles){
                p.pass = mpDecryptField(p.passStored);
                if(mpIsLegacyCipher(p.passStored)) legacy=true;
            }
            if(!g_cfgSocksPassStored.empty()){
                g_cfgSocksPass = mpDecryptField(g_cfgSocksPassStored);
                if(mpIsLegacyCipher(g_cfgSocksPassStored)) legacy=true;
            }
            // P-13: rewrite every v1/v2 record as authenticated v3 exactly once.
            if(legacy && g_masterV3KeyValid){
                saveSessions();
                saveAppSettings();
                logLine("Credentials migrated to enc:v3 (AES-256-GCM)");
            }
            logLine("Master unlocked");
        }
    }
}
// ---- macdonald-06 文件夹同步 (Folder Synchronization) ----
// 递归列举本地与远程目录树，按相对路径比对，逐项决定动作：
//   Upload/Download（一侧缺失或较新）、DeleteLocal/DeleteRemote（勾选删除时）、Conflict（跳过）。
// 同步方向：0=双向 1=仅上传 2=仅下载。
struct SyncItem { std::string relPath; int action; bool isDir; unsigned long long size=0; };
// 动作常量
static const int SA_UPLOAD=0, SA_DOWNLOAD=1, SA_DELLOCAL=2, SA_DELREMOTE=3, SA_CONFLICT=4, SA_NONE=5;
static int g_syncDirection=0; static bool g_syncRecurse=true, g_syncDelete=false;
static std::vector<SyncItem> g_syncPlan;
static bool g_syncAutoCompare=false;   // G-12: auto-run compare-only on dialog open
// F-05: 冲突逐项决策覆盖（relPath -> 用户选择的动作）。键存在时优先于 syncComputePlan 的默认冲突处理。
static std::map<std::string,int> g_syncConflictOverride;
static std::mutex g_syncCfgMu;   // F-05: guards g_syncConflictOverride (UI writes vs background scan reads)

// 远程树扫描：SFTP 用一次 sftpRun 跑 find+stat 批处理，FTP 用递归 list。
// 输出 "relPath,isDir,size,mtime"（mtime 为 FILETIME，与本地一致）。失败返回空表。
static std::vector<std::tuple<std::string,bool,unsigned long long,unsigned long long>>
    syncScanRemoteTree(HWND hwnd,const std::string& rootDir){
    std::vector<std::tuple<std::string,bool,unsigned long long,unsigned long long>> out;
    // F-05: 远程扫描按连接类型分发。FTP 连接若误走 sftpRun 会在 UI 线程上发起
    // 一次真实 SSH 握手（阻塞），这就是“文件夹同步卡死”的根因。
    if(!g_useSftp){
        if(!g_ftp.connected) return out;
        // 递归 list。rootDir 以 / 开头；用绝对路径 + 相对路径收集。
        std::string base=rootDir; while(base.size()>1&&base.back()=='/') base.pop_back();
        std::vector<std::pair<std::string,std::string>> dirs;  // (absDir, relPrefix)
        dirs.push_back(std::make_pair(base.empty()?"/":base,""));
        std::set<std::string> seen;
        while(!dirs.empty()){
            std::pair<std::string,std::string> d=dirs.back(); dirs.pop_back();
            if(seen.count(d.first)) continue; seen.insert(d.first);
            std::vector<FileInfo> lst;
            if(!g_ftp.list(hwnd,d.first,lst)) continue;
            for(auto&fi:lst){
                if(fi.name.empty()||fi.name=="."||fi.name=="..") continue;
                std::string rp=d.second.empty()?fi.name:d.second+"/"+fi.name;
                out.push_back(std::make_tuple(rp,fi.isDir,fi.size,fi.mtime));
                if(fi.isDir){
                    std::string ad=d.first; while(ad.size()>1&&ad.back()=='/') ad.pop_back();
                    dirs.push_back(std::make_pair(ad+"/"+fi.name,rp));
                }
            }
        }
        return out;
    }
    std::string esc=sftpShellQuote(rootDir); // never interpolate an untrusted path into sh
    std::string script="cd "+esc+"\nfind . -type d -exec stat -c 'd\\t%s\\t%Y\\t%n' {} \\;\n"
        "find . -type f -exec stat -c 'f\\t%s\\t%Y\\t%n' {} \\;\n";
    std::string o;
    if(!sftpRun(hwnd,script,o)) return out;
    std::istringstream iss(o); std::string ln;
    while(std::getline(iss,ln)){
        if(ln.empty()||ln[0]!='d'&&ln[0]!='f') continue;
        bool isDir=(ln[0]=='d');
        std::vector<std::string> parts; std::string cur;
        for(size_t i=1;i<ln.size();++i){ if(ln[i]=='\t'){ parts.push_back(cur); cur.clear(); } else cur+=ln[i]; }
        parts.push_back(cur);
        if(parts.size()<3) continue;
        std::string p=parts[2]; if(p.empty()||p[0]!='.') continue;
        if(p=="."||p=="./") continue;
        p=p.substr(2);   // strip "./"
        unsigned long long sz=0,mt=0; sscanf(parts[0].c_str(),"%llu",&sz); sscanf(parts[1].c_str(),"%llu",&mt);
        // SFTP stat 返回 Unix 秒；转为 FILETIME 与本地一致。
        unsigned long long ft=(mt+11644473600ULL)*10000000ULL;
        out.push_back(std::make_tuple(p,isDir,sz,ft));
    }
    return out;
}
// 本地树扫描：递归列举目录下所有文件/子目录，路径相对 rootDir。
static std::vector<std::tuple<std::string,bool,unsigned long long,unsigned long long>>
    syncScanLocalTree(const std::string& rootDir,bool recurse){
    std::vector<std::tuple<std::string,bool,unsigned long long,unsigned long long>> out;
    std::vector<std::string> dirs; dirs.push_back("");
    while(!dirs.empty()){
        std::string rel=dirs.back(); dirs.pop_back();
        // H-11: keep canonical '/' in rel paths (matching the remote scanner),
        // but use '\' for the actual Win32 path.
        std::string winRel=rel; for(char& c:winRel) if(c=='/') c='\\';
        std::string full=rootDir+(winRel.empty()?"":"\\"+winRel);
        std::vector<FileInfo> lst; listLocal(full,lst);
        for(auto& fi:lst){
            if(fi.name=="..") continue;   // listLocal 顶部插入的上级项
            std::string rp=rel.empty()?fi.name:rel+"/"+fi.name;
            out.push_back(std::make_tuple(rp,fi.isDir,fi.size,fi.mtime));
            if(fi.isDir&&recurse) dirs.push_back(rp);
        }
    }
    return out;
}
// H-11: canonical sync relative-path separator is '/'. Both scanners and every
// map key (plan, override, dirTaskId) must use it; otherwise depth>=2 paths
// never match across sides and "upload-only + delete orphans" marks real remote
// files for deletion.
static std::string syncNormRel(const std::string& p){
    std::string r=p; for(char& c:r) if(c=='\\') c='/';
    return r;
}
// 计算同步计划（不执行）。dirMode: 0 双向 1 仅上传 2 仅下载；del=删除孤立。
// 目录与文件统一按相对路径升序处理：父目录（路径更短的前缀）天然排在子项之前，
// 执行时先建目录后传文件。文件以修改时间(mtime)较新者为准，容差 1 秒。
static std::vector<SyncItem> syncComputePlan(
    const std::vector<std::tuple<std::string,bool,unsigned long long,unsigned long long>>& local,
    const std::vector<std::tuple<std::string,bool,unsigned long long,unsigned long long>>& remote,
    int dirMode,bool del,
    const std::map<std::string,int>* ovr=nullptr){
    std::vector<SyncItem> plan;
    std::map<std::string,std::pair<unsigned long long,unsigned long long>> lmap,rmap;
    std::map<std::string,bool> lisDir,risDir;
    for(auto&t:local){ std::string p=syncNormRel(std::get<0>(t)); lmap[p]=std::make_pair(std::get<2>(t),std::get<3>(t)); lisDir[p]=std::get<1>(t); }
    for(auto&t:remote){ std::string p=syncNormRel(std::get<0>(t)); rmap[p]=std::make_pair(std::get<2>(t),std::get<3>(t)); risDir[p]=std::get<1>(t); }
    std::set<std::string> allp;
    for(auto&kv:lmap) allp.insert(kv.first);
    for(auto&kv:rmap) allp.insert(kv.first);
    // F-05: use the caller-provided override snapshot (background thread) or the
    // live map (UI thread). Never read the live map from a worker thread.
    const std::map<std::string,int>& ovrMap = ovr ? *ovr : g_syncConflictOverride;
    for(auto&p:allp){
        auto li=lmap.find(p), ri=rmap.find(p);
        bool inL=(li!=lmap.end()), inR=(ri!=rmap.end());
        SyncItem it; it.relPath=p; it.isDir=inL?lisDir[p]:risDir[p];
        // F-05: 用户在预览中为单个冲突项选择了动作 -> 直接采用（仅对两侧都有且默认
        // 判定为冲突的项生效；用户选择覆盖后不再重新比较）。
        auto ov=ovrMap.find(p);
        if(ov!=ovrMap.end()){
            it.action=ov->second;
            it.size=inL?li->second.first:ri->second.first;
            plan.push_back(it);
            continue;
        }
        if(inL&&inR){
            // 两侧都有
            if(it.isDir) continue;
            unsigned long long lmt=li->second.second, rmt=ri->second.second, ls=li->second.first, rs=ri->second.first;
            if(lmt>rmt+1)      it.action=(dirMode==2?SA_CONFLICT:SA_UPLOAD);   // 本地较新（容 1s）
            else if(rmt>lmt+1) it.action=(dirMode==1?SA_CONFLICT:SA_DOWNLOAD); // 远程较新
            else if(ls!=rs)    it.action=(dirMode==2?SA_DOWNLOAD:(dirMode==1?SA_UPLOAD:SA_CONFLICT));
            else continue;                                                     // 时间/大小均同
        } else if(inL&&!inR){
            // 仅本地有：双向/上传 => 上传；下载方向 => 若勾选删除则删本地
            if(dirMode==2){ if(del&&!it.isDir){ it.action=SA_DELLOCAL; } else continue; }
            else it.action=SA_UPLOAD;
        } else {
            // 仅远程有：双向/下载 => 下载；上传方向 => 若勾选删除则删远程
            if(dirMode==1){ if(del&&!it.isDir){ it.action=SA_DELREMOTE; } else continue; }
            else it.action=SA_DOWNLOAD;
        }
        it.size=inL?li->second.first:ri->second.first;
        plan.push_back(it);
    }
    return plan;
}
// 同步动作 -> 展示文本
static std::string syncActionText(int a){
    switch(a){
        case SA_UPLOAD:   return L(S_SYNC_ADDUP);
        case SA_DOWNLOAD: return L(S_SYNC_ADDDOWN);
        case SA_DELLOCAL: return L(S_SYNC_DELLOCAL);
        case SA_DELREMOTE:return L(S_SYNC_DELREMOTE);
        case SA_CONFLICT: return L(S_SYNC_CONFLICT);
    }
    return "";
}
// macdonald-06 辅助：本地相对路径 -> 绝对路径（分隔符统一为 \）
static std::string syncLocalAbs(const std::string& rel){
    std::string r=rel; for(auto&c:r) if(c=='/') c='\\';
    return g_localDir+(rel.empty()?"":"\\"+r);
}
// macdonald-06 辅助：远程相对路径 -> 绝对路径（分隔符统一为 /）
static std::string syncRemoteAbs(const std::string& rel){
    std::string r=rel; for(auto&c:r) if(c=='\\') c='/';
    std::string base=g_remoteDir; while(base.size()>1&&base.back()=='/') base.pop_back();
    return base+(rel.empty()?"":"/"+r);
}
// 同步执行前，确保 plan 中涉及的各级父目录已建（去重，避免重复 mkdir）。
// 追加建目录动作到 plan，保持目录先于其下文件的顺序（按路径深度升序）。
static void syncEnsureParentDirs(std::vector<SyncItem>& plan){
    std::set<std::string> have,need;
    for(auto&x:plan) if(x.isDir&&x.action!=SA_DELLOCAL&&x.action!=SA_DELREMOTE) have.insert(syncNormRel(x.relPath));
    std::vector<std::string> add;
    for(auto&x:plan){
        if(x.isDir) continue;
        std::string p=syncNormRel(x.relPath); std::string::size_type sl;
        while((sl=p.find_last_of('/'))!=std::string::npos){
            p=p.substr(0,sl);
            // H-11: plan keys and have/need are all canonical '/' now.
            if(!have.count(p)&&!need.count(p)){ need.insert(p); add.push_back(p); }
        }
    }
    // 按路径深度升序（父先于子），插入到 plan 开头之后（目录段），动作为 UPLOAD(建目录)
    std::sort(add.begin(),add.end(),[](const std::string&a,const std::string&b){ return std::count(a.begin(),a.end(),'/')<std::count(b.begin(),b.end(),'/'); });
    std::vector<SyncItem> dirs;
    for(auto&p:add){ SyncItem it; it.relPath=p; it.isDir=true; it.action=SA_UPLOAD; dirs.push_back(it); }
    // 删除类动作排最后，避免误删刚同步的内容
    std::vector<SyncItem> dels;
    for(auto it=plan.begin();it!=plan.end();){ if(it->action==SA_DELLOCAL||it->action==SA_DELREMOTE){ dels.push_back(*it); it=plan.erase(it);} else ++it; }
    plan.insert(plan.begin(),dirs.begin(),dirs.end());
    plan.insert(plan.end(),dels.begin(),dels.end());
}
// F-05: sync scan runs on a background thread so a large directory tree does not
// block the UI thread (the old code called syncScanRemoteTree/syncScanLocalTree
// synchronously from the dialog proc). The thread copies every input, performs
// local+remote scan + plan computation, and posts WM_APP_SYNC_PLAN back.
struct SyncScanJob {
    HWND dlg; int dirMode, recurse, del; bool showMsg=false;
    std::string localDir, remoteDir;
    std::map<std::string,int> conflictOverride;  // copied at launch (safe snapshot)
    std::vector<SyncItem> plan;
};
static DWORD WINAPI syncScanThreadProc(LPVOID p){
    SyncScanJob* j=(SyncScanJob*)p;
    // Snapshot the conflict overrides so the thread never races the UI map.
    { std::lock_guard<std::mutex> lk(g_syncCfgMu); j->conflictOverride=g_syncConflictOverride; }
    auto loc=syncScanLocalTree(j->localDir, j->recurse!=0);
    auto rem=syncScanRemoteTree(j->dlg, j->remoteDir);
    std::vector<SyncItem> plan=syncComputePlan(loc,rem,j->dirMode,j->del!=0,&j->conflictOverride);
    syncEnsureParentDirs(plan);
    j->plan=std::move(plan);
    if(!PostMessageW(j->dlg,WM_APP_SYNC_PLAN,0,(LPARAM)j)) delete j;  // dlg closed: free
    return 0;
}
// macdonald-06 同步对话框。预览/执行共用同一 plan：
//   预览：后台线程同步扫描两侧树并填充 ListView（F-05: 异步，大目录不卡 UI）。
//   执行：把 plan 翻译为 WC_MKDIR/WC_UPLOAD/WC_DOWNLOAD/WC_DELETE 入现有队列。
// F-05: 同步计划 -> 文本报告（仅比较/导出用）。返回 UTF-8 文本。
static std::string syncReportText(const std::vector<SyncItem>& plan){
    std::string out=L(S_SYNC_DIFF_COL); out+="\n";
    for(size_t i=0;i<plan.size();++i){
        const SyncItem& x=plan[i];
        // P0#17: relPath comes from a filesystem/server name and has no length
        // bound — sprintf into char[512] was a stack overflow vector.
        out += "[" + std::to_string(i+1) + "] " + x.relPath + "\t" +
               syncActionText(x.action) + "\n";
    }
    return out;
}
// F-05: 把同步计划导出为文本文件（默认同步目录下 sync_report_YYYYMMDD_HHMMSS.txt）。
static void syncExportReport(HWND dlg,const std::vector<SyncItem>& plan){
    if(plan.empty()){ MessageBoxW(dlg,utf8ToWide(L(S_SYNC_NO_DIFF)).c_str(),L"craftFtp",MB_ICONINFORMATION); return; }
    // 构建默认文件名
    SYSTEMTIME st; GetLocalTime(&st);
    char fname[64];
    sprintf(fname,"sync_report_%04d%02d%02d_%02d%02d%02d.txt",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond);
    std::string defPath=g_localDir;
    if(!defPath.empty()&&defPath.back()!='\\') defPath+="\\";
    defPath+=fname;
    std::wstring wp=utf8ToWide(defPath);
    // 保存对话框
    wchar_t path[MAX_PATH];
    wcsncpy(path,wp.c_str(),MAX_PATH-1); path[MAX_PATH-1]=0;
    OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=dlg;
    ofn.lpstrFilter=L"Text Report (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile=path; ofn.nMaxFile=MAX_PATH;
    ofn.lpstrDefExt=L"txt";
    ofn.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
    if(!GetSaveFileNameW(&ofn)) return;
    std::string out=syncReportText(plan);
    // 追加统计
    int nUp=0,nDown=0,nDel=0,nCfl=0;
    for(auto&x:plan){
        if(x.action==SA_UPLOAD) nUp++;
        else if(x.action==SA_DOWNLOAD) nDown++;
        else if(x.action==SA_DELLOCAL||x.action==SA_DELREMOTE) nDel++;
        else if(x.action==SA_CONFLICT) nCfl++;
    }
    char stat[128]; sprintf(stat,"\n\nSummary: %d upload, %d download, %d delete, %d conflict\n",nUp,nDown,nDel,nCfl);
    out+=stat;
    FILE* fp=_wfopen(ofn.lpstrFile,L"wb");
    if(fp){ fwrite(out.data(),1,out.size(),fp); fclose(fp);
        logLine("Sync report exported: "+wideToUtf8(ofn.lpstrFile));
    } else {
        MessageBoxW(dlg,DW(DK_DEL_FAIL).c_str(),L"craftFtp",MB_ICONERROR);
    }
}
// F-05: 用当前对话框控件值读取/设置同步规则。
static void syncRuleApplyToUI(HWND dlg){
    HWND cb=GetDlgItem(dlg,3468);
    int sel=SendMessageA(cb,CB_GETCURSEL,0,0);
    if(sel<0||sel>=(int)g_syncRules.size()) return;
    SyncRule& r=g_syncRules[sel];
    SendMessageA(GetDlgItem(dlg,3451),CB_SETCURSEL,r.dir,0);
    CheckDlgButton(dlg,3452,r.recurse?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(dlg,3453,r.del?BST_CHECKED:BST_UNCHECKED);
}
static void syncRuleRefreshCombo(HWND dlg,int curSel){
    HWND cb=GetDlgItem(dlg,3468);
    SendMessageW(cb,CB_RESETCONTENT,0,0);
    for(size_t i=0;i<g_syncRules.size();i++){
        std::wstring w=utf8ToWide(g_syncRules[i].name);
        SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)w.c_str());
    }
    if(curSel>=0&&curSel<(int)g_syncRules.size())
        SendMessageW(cb,CB_SETCURSEL,curSel,0);
}

// F-05: fill the preview ListView from a computed plan (shared by the
// background-scan completion handler and the sync-execute path).
static void syncFillPlanList(HWND dlg,const std::vector<SyncItem>& plan){
    HWND lv=GetDlgItem(dlg,3454);
    if(!lv) return;
    ListView_DeleteAllItems(lv);
    for(size_t i=0;i<plan.size();++i){
        LVITEMW it{}; it.mask=LVIF_TEXT; it.iItem=(int)i;
        std::wstring p=utf8ToWide(plan[i].relPath);
        std::wstring a=utf8ToWide(syncActionText(plan[i].action));
        it.pszText=(LPWSTR)p.c_str(); ListView_InsertItem(lv,&it);
        ListView_SetItemText(lv,(int)i,1,(LPWSTR)a.c_str());
    }
}
// G-12: run a compare-only scan and fill the preview list (no sync executed).
// Reads the current dialog controls for direction / recurse / delete, scans both
// trees, computes the diff plan and lists it. Shared by the "compare only" button
// and the toolbar "Compare directories" command (auto-compare).
// F-05: showMsg=true -> "compare done" prompt; false -> preview (no prompt).
static void syncRunCompareOnly(HWND dlg,bool showMsg){
    if(!isConn()){ MessageBoxW(dlg,utf8ToWide(L(S_SYNC_NOTCONN)).c_str(),L"craftFtp",MB_ICONINFORMATION); return; }
    g_syncDirection=(int)SendMessageA(GetDlgItem(dlg,3451),CB_GETCURSEL,0,0);
    if(g_syncDirection<0||g_syncDirection>2) g_syncDirection=0;
    g_syncRecurse=(IsDlgButtonChecked(dlg,3452)==BST_CHECKED);
    g_syncDelete=(IsDlgButtonChecked(dlg,3453)==BST_CHECKED);
    { std::lock_guard<std::mutex> lk(g_syncCfgMu); g_syncConflictOverride.clear(); }
    // F-05: scan on a background thread so a large tree does not block the UI.
    SyncScanJob* j=new SyncScanJob;
    j->dlg=dlg; j->dirMode=g_syncDirection; j->recurse=g_syncRecurse; j->del=g_syncDelete;
    j->localDir=g_localDir; j->remoteDir=g_remoteDir; j->showMsg=showMsg;
    SetCursor(LoadCursor(nullptr,IDC_WAIT));
    EnableWindow(dlg,FALSE);
    HANDLE th=CreateThread(nullptr,0,syncScanThreadProc,j,0,nullptr);
    if(!th){
        SetCursor(LoadCursor(nullptr,IDC_ARROW)); EnableWindow(dlg,TRUE); delete j;
        MessageBoxW(dlg,L"Sync scan failed to start",L"craftFtp",MB_ICONERROR);
    } else CloseHandle(th);   // P1: do not leak the thread handle
}

static INT_PTR CALLBACK syncDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM lp){    switch(m){
        case WM_INITDIALOG:{
            // V-01: localize folder-sync dialog per language.
            DlgSetCaption(dlg,DK_SYNC_TITLE);
            SetDlgItemTextW(dlg,3463,DW(DK_LOCALDIR).c_str());
            SetDlgItemTextW(dlg,3464,DW(DK_REMOTEDIR).c_str());
            SetDlgItemTextW(dlg,3465,DW(DK_DIRECTION).c_str());
            SetDlgItemTextW(dlg,3452,DW(DK_SYNC_RECURSE).c_str());
            SetDlgItemTextW(dlg,3453,DW(DK_DELETE_ORPHAN).c_str());
            SetDlgItemTextW(dlg,3466,DW(DK_SYNC_HINT).c_str());
            SetDlgItemTextW(dlg,3455,DW(DK_SYNC_PREVIEW).c_str());
            SetDlgItemTextW(dlg,3456,DW(DK_SYNC_RUN).c_str());
            SetDlgItemTextW(dlg,3467,DW(DK_SYNC_RULESET).c_str());
            SetDlgItemTextW(dlg,3476,DW(DK_SYNC_SAVE).c_str());
            SetDlgItemTextW(dlg,3469,DW(DK_SYNC_CMPONLY).c_str());
            SetDlgItemTextW(dlg,3470,DW(DK_SYNC_EXPORT).c_str());
            SetDlgItemTextW(dlg,3471,DW(DK_SYNC_ASKCONFLICT).c_str());
            SetDlgItemTextW(dlg,3473,DW(DK_SYNC_ACT_UPLOAD).c_str());
            SetDlgItemTextW(dlg,3474,DW(DK_SYNC_ACT_DOWNLOAD).c_str());
            SetDlgItemTextW(dlg,3475,DW(DK_SYNC_ACT_SKIP).c_str());
            SetDlgItemTextW(dlg,3461,utf8ToWide(g_localDir).c_str());
            SetDlgItemTextW(dlg,3462,utf8ToWide(g_remoteDir).c_str());
            { HWND cb=GetDlgItem(dlg,3451); std::wstring ds[3]={utf8ToWide(L(S_SYNC_BOTH)),utf8ToWide(L(S_SYNC_UPLOAD)),utf8ToWide(L(S_SYNC_DOWNLOAD))};
              for(int i=0;i<3;i++) SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)ds[i].c_str());
              SendMessageW(cb,CB_SETCURSEL,g_syncDirection,0); }
            { HWND cb=GetDlgItem(dlg,3472); std::wstring ds[3]={utf8ToWide(L(S_SYNC_ADDUP)),utf8ToWide(L(S_SYNC_ADDDOWN)),utf8ToWide(L(S_SYNC_CONFLICT))};
              for(int i=0;i<3;i++) SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)ds[i].c_str());
              SendMessageW(cb,CB_SETCURSEL,0,0); }
            CheckDlgButton(dlg,3452,g_syncRecurse?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,3453,g_syncDelete?BST_CHECKED:BST_UNCHECKED);
            // F-05: 规则集下拉
            syncRuleRefreshCombo(dlg,g_syncRuleCur>=0&&g_syncRuleCur<(int)g_syncRules.size()?g_syncRuleCur:-1);
            // 预览 ListView：两列（路径 / 动作）
            { HWND lv=GetDlgItem(dlg,3454);
              LVCOLUMNW c{}; c.mask=LVCF_TEXT|LVCF_WIDTH;
              std::wstring c0=utf8ToWide(L(S_SYNC_COLPATH)); std::wstring c1=utf8ToWide(L(S_SYNC_COLACTION));
              c.pszText=(LPWSTR)c0.c_str(); c.cx=250; ListView_InsertColumn(lv,0,&c);
              c.pszText=(LPWSTR)c1.c_str(); c.cx=110; ListView_InsertColumn(lv,1,&c); }
            // G-12: the toolbar "Compare directories" command opens this dialog and
            // asks it to run a compare-only scan right after initialization.
            if(g_syncAutoCompare){ PostMessage(dlg,WM_COMMAND,MAKEWPARAM(3469,0),0); }
            return TRUE;
        }
        case WM_APP_SYNC_PLAN:{   // F-05: background scan finished -> fill the list
            SyncScanJob* j=(SyncScanJob*)lp;
            SetCursor(LoadCursor(nullptr,IDC_ARROW));
            EnableWindow(dlg,TRUE);
            if(j){
                g_syncPlan=j->plan;
                syncFillPlanList(dlg,j->plan);
                if(j->showMsg){
                    if(j->plan.empty()) MessageBoxW(dlg,utf8ToWide(L(S_SYNC_NO_DIFF)).c_str(),L"craftFtp",MB_ICONINFORMATION);
                    else MessageBoxW(dlg,utf8ToWide(L(S_SYNC_CMPONLY_MSG)).c_str(),L"craftFtp",MB_ICONINFORMATION);
                } else {
                    char b[128]; sprintf(b,"(%d)",(int)j->plan.size());
                    SetDlgItemTextW(dlg,3456,utf8ToWide(L(S_SYNC_RUN)).c_str());
                    if(j->plan.empty()) MessageBoxW(dlg,utf8ToWide(L(S_SYNC_NO_DIFF)).c_str(),L"craftFtp",MB_ICONINFORMATION);
                }
                delete j;
            }
            return TRUE;
        }
        case WM_COMMAND:{
            if(LOWORD(wp)==3455){  // 预览
                if(!isConn()){ MessageBoxW(dlg,utf8ToWide(L(S_SYNC_NOTCONN)).c_str(),L"craftFtp",MB_ICONINFORMATION); return TRUE; }
                // F-05: scan on a background thread (no "compare done" prompt for preview).
                syncRunCompareOnly(dlg,false);
                return TRUE;
            }
            // F-05: 规则集选择 -> 应用到控件
            if(LOWORD(wp)==3468 && HIWORD(wp)==CBN_SELCHANGE){
                syncRuleApplyToUI(dlg); return TRUE;
            }
            // F-05: 保存当前选项为命名规则集
            if(LOWORD(wp)==3476){
                char name[128]={0};
                if(!getInput(dlg,"",name,sizeof(name))) return TRUE;
                std::string nm=name;
                if(nm.empty()) return TRUE;
                int dir=(int)SendMessageA(GetDlgItem(dlg,3451),CB_GETCURSEL,0,0);
                if(dir<0||dir>2) dir=0;
                bool rec=(IsDlgButtonChecked(dlg,3452)==BST_CHECKED);
                bool del=(IsDlgButtonChecked(dlg,3453)==BST_CHECKED);
                // 同名覆盖
                bool replaced=false;
                for(auto&r:g_syncRules){ if(r.name==nm){ r.dir=dir; r.recurse=rec; r.del=del; replaced=true; break; } }
                if(!replaced){ SyncRule r; r.name=nm; r.dir=dir; r.recurse=rec; r.del=del; g_syncRules.push_back(r); }
                g_syncRuleCur=(int)g_syncRules.size()-1;
                syncRuleRefreshCombo(dlg,g_syncRuleCur);
                saveAppSettings();
                MessageBoxW(dlg,DW(DK_SYNC_SAVED).c_str(),L"craftFtp",MB_ICONINFORMATION);
                return TRUE;
            }
            // F-05: 仅比较（不执行）——预览后把计划导出为报告
            if(LOWORD(wp)==3469){  // 仅比较
                // 与预览相同：计算并填充，但只显示结果，不执行
                syncRunCompareOnly(dlg,true);
                return TRUE;
            }
            // F-05: 导出报告
            if(LOWORD(wp)==3470){ syncExportReport(dlg,g_syncPlan); return TRUE; }
            // F-05: 逐项冲突决策（对当前选中行）
            if(LOWORD(wp)==3473||LOWORD(wp)==3474||LOWORD(wp)==3475){
                HWND lv=GetDlgItem(dlg,3454);
                int row=ListView_GetNextItem(lv,-1,LVNI_SELECTED);
                if(row<0){ MessageBoxW(dlg,DW(DK_SELECT_FILE).c_str(),L"craftFtp",MB_ICONINFORMATION); return TRUE; }
                if(row<(int)g_syncPlan.size()){
                    const SyncItem& x=g_syncPlan[row];
                    // 只允许覆盖冲突项
                    if(x.action!=SA_CONFLICT){ MessageBoxW(dlg,utf8ToWide(L(S_SYNC_NOTCONFLICT)).c_str(),L"craftFtp",MB_ICONINFORMATION); return TRUE; }
                    int act=(LOWORD(wp)==3473)?SA_UPLOAD:((LOWORD(wp)==3474)?SA_DOWNLOAD:SA_NONE);
                    g_syncConflictOverride[x.relPath]=act;
                    // 更新 UI 行动作文本
                    std::wstring a=utf8ToWide(syncActionText(act));
                    ListView_SetItemText(lv,row,1,(LPWSTR)a.c_str());
                    g_syncPlan[row].action=act;
                }
                return TRUE;
            }
            if(LOWORD(wp)==3456){  // 执行同步
                if(!isConn()){ MessageBoxW(dlg,utf8ToWide(L(S_SYNC_NOTCONN)).c_str(),L"craftFtp",MB_ICONINFORMATION); return TRUE; }
                if(g_syncPlan.empty()){ MessageBoxW(dlg,utf8ToWide(L(S_SYNC_NO_DIFF)).c_str(),L"craftFtp",MB_ICONINFORMATION); return TRUE; }
                // 读取当前选项（用户可能改了方向/勾选后未重新预览 -> 以 plan 为准）
                int n=(int)g_syncPlan.size(),nDir=0,nUp=0,nDown=0,nDel=0;
                // T-14: first pass — create a parent (directory) task for each
                // directory so the queue shows the transfer as a tree. File
                // children link to their directory via parentId in the 2nd pass.
                std::map<std::string,int> dirTaskId;
                for(auto&x:g_syncPlan){
                    if(!x.isDir) continue;
                    std::string rabs=syncRemoteAbs(x.relPath), labs=syncLocalAbs(x.relPath);
                    // T-14: nest this directory under the longest directory prefix
                    // that was already turned into a parent task (sync paths use
                    // '\'), so subdirectories are indented under their parent.
                    int dpid=0; std::string dbest="";
                    for(auto&kv:dirTaskId){
                        std::string d=kv.first;
                        if(d.back()!='/'&&d.back()!='\\') d+="\\";
                        if(x.relPath.size()>d.size() && x.relPath.compare(0,d.size(),d)==0 && d.size()>dbest.size()){
                            dbest=d; dpid=kv.second;
                        }
                    }
                    if(x.action==SA_UPLOAD){
                        int tid=queueAdd(g_mainHwnd,XD_UP,x.relPath,labs,rabs,0,dpid,true);
                        dirTaskId[x.relPath]=tid;
                        enqueue(WC_MKDIR,rabs); nDir++;
                    } else if(x.action==SA_DOWNLOAD){
                        int tid=queueAdd(g_mainHwnd,XD_DOWN,x.relPath,labs,rabs,0,dpid,true);
                        dirTaskId[x.relPath]=tid;
                        CreateDirectoryW(utf8ToWide(labs).c_str(),nullptr); nDir++;
                    }
                }
                for(auto&x:g_syncPlan){
                    std::string rabs=syncRemoteAbs(x.relPath), labs=syncLocalAbs(x.relPath);
                    // Find the longest directory prefix owning this item.
                    // H-11: sync rel paths are canonical '/' on both sides.
                    int pid=0;
                    if(!x.isDir){
                        std::string best=""; int bestId=0;
                        for(auto&kv:dirTaskId){
                            std::string d=syncNormRel(kv.first);
                            if(!d.empty()&&d.back()!='/') d+="/";
                            if(x.relPath.size()>d.size() && x.relPath.compare(0,d.size(),d)==0 && d.size()>best.size()){
                                best=d; bestId=kv.second;
                            }
                        }
                        pid=bestId;
                    }
                    switch(x.action){
                        case SA_UPLOAD:
                            if(x.isDir){ /* parent task already queued */ }
                            else { int tid=queueAdd(g_mainHwnd,XD_UP,x.relPath,labs,rabs,x.size,pid); enqueue(WC_UPLOAD,labs,rabs,x.relPath,g_port,tid); nUp++; dbgLine("syncExec","upload "+x.relPath+" pid="+std::to_string(pid)+" tid="+std::to_string(tid)); }
                            break;
                        case SA_DOWNLOAD:
                            if(x.isDir){ /* parent task already queued */ }
                            else { int tid=queueAdd(g_mainHwnd,XD_DOWN,x.relPath,labs,rabs,x.size,pid); enqueue(WC_DOWNLOAD,rabs,labs,x.relPath,g_port,tid); nDown++; }
                            break;
                        case SA_DELLOCAL: DeleteFileW(utf8ToWide(labs).c_str()); nDel++; break;
                        case SA_DELREMOTE: enqueue(WC_DELETE,rabs); nDel++; break;
                        default: break;  // CONFLICT/NONE 跳过
                    }
                }
                WaitForSingleObject(g_qMutex,INFINITE);
                for(auto& kv:dirTaskId){
                    auto dt=g_tasks.find(kv.second);
                    if(dt!=g_tasks.end()) dt->second.scanDone=true;
                }
                for(auto& kv:dirTaskId) maybeFinishDirectoryTask(kv.second);
                ReleaseMutex(g_qMutex);
                logLine("Queued: "+std::to_string(nDir)+" dirs, "+std::to_string(nUp)+
                        " up, "+std::to_string(nDown)+" down, "+std::to_string(nDel)+" del");
                logLine(L(S_SYNC_START));
                EndDialog(dlg,IDOK); return TRUE;
            }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        }
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static void showFolderSync(HWND h,bool compareOnly=false){
    if(!isConn()){ MessageBoxW(h,utf8ToWide(L(S_SYNC_NOTCONN)).c_str(),L"craftFtp",MB_ICONINFORMATION); return; }
    g_syncAutoCompare = compareOnly;
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(114),h,syncDlgProc,0);
    g_syncAutoCompare = false;
}

// ---- F-08 Windows Explorer interoperability ----
// ---- Xshell .xsh import, aligned with craftShell's SessionStore::ImportXshFull ----
// .xsh is an INI document (usually UTF-16LE with BOM), not loose XML. A section-
// aware parser is required to read [CONNECTION] / [CONNECTION:AUTHENTICATION] /
// [CONNECTION:PROXY] the same way craftShell does.
struct XshIni {
    std::string current;
    std::vector<std::pair<std::string, std::vector<std::pair<std::string,std::string>>>> sections;
    std::vector<std::pair<std::string,std::string>>* cur() {
        for (auto& s : sections) if (s.first == current) return &s.second;
        return nullptr;
    }
    void set(const std::string& k, const std::string& v) {
        auto* s = cur();
        if (!s) { sections.push_back({current, {}}); s = &sections.back().second; }
        for (auto& kv : *s) if (kv.first == k) { kv.second = v; return; }
        s->push_back({k, v});
    }
    std::string get(const std::string& sec, const std::string& k, const std::string& def="") const {
        for (auto& s : sections) if (s.first == sec)
            for (auto& kv : s.second) if (kv.first == k) return kv.second;
        return def;
    }
};
static std::string xshTrim(const std::string& s) {
    size_t a=0,b=s.size();
    while (a<b && (s[a]==' '||s[a]=='\t'||s[a]=='\r'||s[a]=='\n')) ++a;
    while (b>a && (s[b-1]==' '||s[b-1]=='\t'||s[b-1]=='\r'||s[b-1]=='\n')) --b;
    return s.substr(a,b-a);
}
// Narrow paths from FindFirstFileA / GetCommandLineA / CRAFTFTP_XSHELL_DIR are
// in the system ANSI code page (GBK on Chinese Windows), NOT UTF-8. Converting
// them as UTF-8 broke every CJK session name in Xshell backups. Bridge them
// explicitly at the file-I/O boundary.
static std::wstring mbcsToWide(const std::string& s){
    if(s.empty()) return L"";
    int need=MultiByteToWideChar(CP_ACP,0,s.data(),(int)s.size(),nullptr,0);
    std::wstring w((size_t)(need>0?need:0),L'\0');
    if(need>0) MultiByteToWideChar(CP_ACP,0,s.data(),(int)s.size(),&w[0],need);
    return w;
}
static std::string mbcsToUtf8(const std::string& s){ return wideToUtf8(mbcsToWide(s)); }
static std::string wideToMbcs(const std::wstring& w){
    if(w.empty()) return "";
    int need=WideCharToMultiByte(CP_ACP,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);
    std::string s((size_t)(need>0?need:0),'\0');
    if(need>0) WideCharToMultiByte(CP_ACP,0,w.data(),(int)w.size(),&s[0],need,nullptr,nullptr);
    return s;
}
// BOM-aware decode: UTF-8 / UTF-16LE (with or without BOM). Uses a wide path so
// CJK session file names survive (craftShell ReadUtf16File equivalent).
static bool readXshText(const std::string& file, std::string& out) {
    FILE* fp = _wfopen(mbcsToWide(file).c_str(), L"rb");
    if (!fp) return false;
    std::string raw;
    char buf[4096]; size_t n;
    while ((n=fread(buf,1,sizeof(buf),fp))>0) raw.append(buf,n);
    fclose(fp);
    if (raw.empty()) return false;
    const unsigned char* d=(const unsigned char*)raw.data();
    if (raw.size()>=3 && d[0]==0xEF && d[1]==0xBB && d[2]==0xBF) { out=raw.substr(3); return true; }
    if (raw.size()>=2 && d[0]==0xFF && d[1]==0xFE) {
        std::wstring w; w.reserve((raw.size()-2)/2);
        for (size_t i=2;i+1<raw.size();i+=2)
            w.push_back((wchar_t)(d[i]|((unsigned)d[i+1]<<8)));
        out=wideToUtf8(w); return !out.empty();
    }
    // No BOM: NUL bytes mean UTF-16LE; otherwise UTF-8/ASCII.
    if (memchr(raw.data(),0,raw.size()) && raw.size()%2==0) {
        std::wstring w; w.reserve(raw.size()/2);
        for (size_t i=0;i+1<raw.size();i+=2)
            w.push_back((wchar_t)(d[i]|((unsigned)d[i+1]<<8)));
        out=wideToUtf8(w); return !out.empty();
    }
    out=raw; return true;
}
static void parseXshIni(const std::string& text, XshIni& ini) {
    // Manual line split: std::getline instantiates exception-handling code and
    // this build uses /GS- without /EHsc (C4530 warning).
    size_t pos=0;
    while (pos<text.size()) {
        size_t nl=text.find('\n',pos);
        std::string line=text.substr(pos,(nl==std::string::npos?text.size():nl)-pos);
        pos=(nl==std::string::npos)?text.size():nl+1;
        line=xshTrim(line);
        if (line.empty()) continue;
        if (line[0]=='[' && line.back()==']') {
            ini.current=line.substr(1,line.size()-2);
            ini.sections.push_back({ini.current,{}});
        } else {
            size_t eq=line.find('=');
            if (eq!=std::string::npos) ini.set(xshTrim(line.substr(0,eq)),xshTrim(line.substr(eq+1)));
        }
    }
}
// Xshell stores sessions as one .xsh file per session under Documents. Try the
// versioned paths (5..8) and the unversioned NetSarang path.
static std::vector<std::string> xshellSessionDirs(){
    std::vector<std::string> dirs;
    // Test hook: CRAFTFTP_XSHELL_DIR overrides the default scan paths so
    // tests can point at a fixture folder without touching the real Xshell.
    char* overrideDir=getenv("CRAFTFTP_XSHELL_DIR");
    if(overrideDir&&overrideDir[0]){ dirs.push_back(overrideDir); return dirs; }
    char doc[MAX_PATH]={0};
    SHGetFolderPathA(nullptr,CSIDL_PERSONAL,nullptr,SHGFP_TYPE_CURRENT,doc);
    if(doc[0]){
        std::string d=doc;
        for(int v=8;v>=5;--v){
            dirs.push_back(d+"\\NetSarang Computer\\"+std::to_string(v)+"\\Xshell\\Sessions");
            dirs.push_back(d+"\\NetSarang\\Xshell\\Sessions");  // some versions omit the version dir
        }
    }
    return dirs;
}
// Parse one Xshell .xsh/.xh file into a craftFtp Session. Returns false when
// the file has no usable host or uses an unsupported protocol.
static bool parseXshellSession(const std::string& file,Session& out){
    std::string text;
    if (!readXshText(file,text)) return false;
    XshIni ini; parseXshIni(text,ini);
    std::string host=ini.get("CONNECTION","Host");
    if (host.empty()) host=ini.get("CONNECTION","hostname");
    if (host.empty()) return false;
    std::string user=ini.get("CONNECTION:AUTHENTICATION","UserName");
    if (user.empty()) user=ini.get("CONNECTION:AUTHENTICATION","USERID");
    std::string proto=ini.get("CONNECTION","Protocol");
    std::string portS=ini.get("CONNECTION","Port");
    // Map Xshell protocol -> craftFtp proto (only network file protocols).
    std::string cp="SFTP";
    std::string pu=proto; for(auto&c:pu) c=(char)toupper((unsigned char)c);
    if(pu.find("FTPES")!=std::string::npos) cp="FTPES";
    else if(pu.find("FTPS")!=std::string::npos) cp="FTPS";
    else if(pu.find("FTP")!=std::string::npos) cp="FTP";
    else if(pu.find("SSH")!=std::string::npos||pu.find("SFTP")!=std::string::npos) cp="SFTP";
    else return false;   // TELNET/SERIAL unsupported
    size_t fileSlash=file.find_last_of("/\\");
    std::string basename=(fileSlash==std::string::npos)?file:file.substr(fileSlash+1);
    auto dot=basename.rfind('.'); if(dot!=std::string::npos) basename=basename.substr(0,dot);
    out.name=mbcsToUtf8(basename);   // FindFirstFileA path is ANSI, not UTF-8
    out.host=host; out.user=user;
    int defPort=(cp=="SFTP")?22:21;
    int port=portS.empty()?defPort:atoi(portS.c_str());
    out.port=(port<=0||port>65535)?defPort:port;   // craftShell: normalize 0/garbage
    out.proto=cp;
    // Named key under Xshell's "User Key" folder -> ~/.ssh/<name> if it exists.
    std::string userKey=ini.get("CONNECTION:AUTHENTICATION","UserKey");
    char home[MAX_PATH]={0};
    if (!userKey.empty() && SUCCEEDED(SHGetFolderPathA(nullptr,CSIDL_PROFILE,nullptr,0,home))) {
        std::string sshDir=std::string(home)+"\\.ssh";
        const char* exts[]={"",".ppk",".pem",".key"};
        for (auto* e:exts) {
            std::string cand=sshDir+"\\"+userKey+e;
            if (GetFileAttributesA(cand.c_str())!=INVALID_FILE_ATTRIBUTES) { out.keyPath=cand; break; }
        }
        if (out.keyPath.empty()) out.keyPath=sshDir+"\\"+userKey;
    }
    // Xshell groups sessions by the immediate parent folder of the .xsh file.
    if (fileSlash!=std::string::npos && fileSlash>0) {
        size_t sl2=file.find_last_of("/\\",fileSlash-1);
        if (sl2!=std::string::npos) {
            std::string parent=file.substr(sl2+1,fileSlash-sl2-1);
            std::string pl=parent; for (auto& c:pl) c=(char)tolower((unsigned char)c);
            if (!parent.empty() && pl!="sessions") out.folder=mbcsToUtf8(parent);
        }
    }
    // Jump host: craftShell already handles the ProxyJump transport. Keep the
    // bastion declared by the source file so an imported session doesn't lose
    // it; a bare profile name is NOT treated as a hostname.
    int jport=0;
    std::string jh=ini.get("CONNECTION:PROXY","ProxyHost");
    if (jh.empty()) jh=ini.get("CONNECTION:PROXY","Host");
    if (jh.empty()) {
        std::string ref=ini.get("CONNECTION:PROXY","Proxy");
        size_t at=ref.find('@');
        if (at!=std::string::npos && at+1<ref.size()) {
            out.jumpUser=ref.substr(0,at);
            std::string tail=ref.substr(at+1);
            size_t colon=tail.rfind(':');
            if (colon!=std::string::npos) {
                jh=tail.substr(0,colon);
                int p=atoi(tail.substr(colon+1).c_str());
                if (p>0 && p<=65535) jport=p;
            } else jh=tail;
        }
    }
    out.jumpHost=jh;
    // Xshell stores the bastion port in ProxyPort; an explicit key wins over a
    // port embedded in the user@host:port reference. 0 = inherit global.
    std::string jps=ini.get("CONNECTION:PROXY","ProxyPort");
    if (!jps.empty()) { int p=atoi(jps.c_str()); if (p>0 && p<=65535) jport=p; }
    out.jumpPort=jh.empty()?0:jport;
    std::string ju=ini.get("CONNECTION:PROXY","ProxyUser");
    if (ju.empty()) ju=ini.get("CONNECTION:PROXY","User");
    if (!ju.empty()) out.jumpUser=ju;
    // Passwords are never guessed from an .xsh; jumpPass stays empty and the
    // existing "same account -> reuse target password" rule applies.
    out.pass.clear(); out.fav=false;
    out.jumpPass.clear(); out.jumpPassStored.clear(); out.comment.clear();
    return true;
}
// sessions_ui.inc is included later in this file; declare the tree rebuild so
// imports can refresh the manager immediately instead of requiring a restart.
static void sessionTreeBuild();

// craftShell ImportXshellDir equivalent: recursive walk, directory names become
// session groups. Depth-capped and tolerant of unreadable subdirectories.
static void collectXshFiles(const std::string& dir,std::vector<std::string>& files,int depth=0){
    if(depth>8) return;
    WIN32_FIND_DATAA fd;
    HANDLE h=FindFirstFileA((dir+"\\*").c_str(),&fd);
    if(h==INVALID_HANDLE_VALUE) return;
    do{
        std::string name=fd.cFileName;
        if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
            if(name!="."&&name!="..") collectXshFiles(dir+"\\"+name,files,depth+1);
        }else{
            size_t dot=name.rfind('.');
            if(dot==std::string::npos) continue;
            std::string ext=name.substr(dot);
            for(auto&c:ext) c=(char)tolower((unsigned char)c);
            if(ext==".xsh"||ext==".xh") files.push_back(dir+"\\"+name);
        }
    }while(FindNextFileA(h,&fd));
    FindClose(h);
}
// craftShell BUG-29: host:port alone collapsed distinct sessions on the same
// server. Include user and name so different jump hosts / options survive.
static std::string sessionDedupeKey(const Session& s){
    return s.host+":"+std::to_string(s.port)+"@"+s.user+"#"+s.name;
}
static bool addImportedSession(const Session& s,bool replace){
    std::string key=sessionDedupeKey(s);
    for(auto& ex:g_sessions){
        if(sessionDedupeKey(ex)!=key) continue;
        if(replace){ ex=s; return true; }
        return false;
    }
    g_sessions.push_back(s); return true;
}
static void deleteXshTree(const std::string& dir){
    WIN32_FIND_DATAA fd;
    HANDLE h=FindFirstFileA((dir+"\\*").c_str(),&fd);
    if(h==INVALID_HANDLE_VALUE){ RemoveDirectoryA(dir.c_str()); return; }
    do{
        std::string p=dir+"\\"+fd.cFileName;
        if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
            std::string n=fd.cFileName;
            if(n!="."&&n!="..") deleteXshTree(p);
        }else DeleteFileA(p.c_str());
    }while(FindNextFileA(h,&fd));
    FindClose(h); RemoveDirectoryA(dir.c_str());
}
// Import one .xsh/.xh or an .xts backup (ZIP). .xts is unpacked with Windows'
// own bsdtar (no third-party zip dependency), then the Xshell/ tree is walked
// recursively so sub-folder names become session groups. Returns count added.
static int importSessionFilePath(const std::string& path,std::string& err){
    int imported=0;
    std::string low=path; for(auto&c:low) c=(char)tolower((unsigned char)c);
    if(low.size()>4 && low.compare(low.size()-4,4,".xts")==0){
        char tmpBase[MAX_PATH]={}; GetTempPathA(MAX_PATH,tmpBase);
        std::string tmp=std::string(tmpBase)+"craftftp_xts_"+std::to_string(GetCurrentProcessId())+"_"+std::to_string(GetTickCount64());
        CreateDirectoryA(tmp.c_str(),nullptr);
        char sysDir[MAX_PATH]={}; GetSystemDirectoryA(sysDir,MAX_PATH);
        std::string exe=std::string(sysDir)+"\\tar.exe";
        std::string args="\""+exe+"\" -xf \""+path+"\" -C \""+tmp+"\"";
        STARTUPINFOA si{}; PROCESS_INFORMATION pi{};
        si.cb=sizeof(si); si.dwFlags=STARTF_USESHOWWINDOW; si.wShowWindow=SW_HIDE;
        bool ok=CreateProcessA(exe.c_str(),&args[0],nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi);
        if(ok){
            WaitForSingleObject(pi.hProcess,INFINITE);
            DWORD code=0; GetExitCodeProcess(pi.hProcess,&code);
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
            if(code!=0) err="解压失败（tar 返回 "+std::to_string((int)code)+"）";
        }else err="无法启动 tar.exe";
        if(err.empty()){
            std::vector<std::string> files;
            collectXshFiles(tmp+"\\Xshell",files);
            for(auto&f:files){ Session s; if(parseXshellSession(f,s)&&addImportedSession(s,false)) ++imported; }
            if(files.empty()) err="备份中未找到 Xshell\\*.xsh 会话文件";
        }
        deleteXshTree(tmp);
    }else{
        Session s;
        if(parseXshellSession(path,s) && addImportedSession(s,true)) imported=1;
        else err="无法解析该会话文件（协议不支持或缺少主机）";
    }
    if(imported>0){ saveSessions(); sessionTreeBuild(); }
    logLine("F-08 file import: "+std::to_string(imported)+" imported");
    return imported;
}
// GUI entry: pick one .xsh/.xts (craftShell App::ImportSessionFile equivalent).
static void importSessionFileDlg(HWND h){
    wchar_t file[MAX_PATH]={};
    OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=h;
    ofn.lpstrFilter=L"Xshell 会话 (*.xsh;*.xh;*.xts)\0*.xsh;*.xh;*.xts\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile=file; ofn.nMaxFile=MAX_PATH;
    ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;
    if(!GetOpenFileNameW(&ofn)) return;
    std::string err;
    int imported=importSessionFilePath(wideToMbcs(file),err);   // downstream paths are ANSI
    std::string msg=imported?("已导入 "+std::to_string(imported)+" 个会话"):("导入失败"+(err.empty()?std::string(""):"："+err));
    MessageBoxW(h,utf8ToWide(msg).c_str(),L"craftFtp",MB_ICONINFORMATION);
}
static void importXshellSessions(HWND h,bool silent=false){
    std::vector<std::string> dirs=xshellSessionDirs();
    std::vector<std::string> files;
    for(auto&d:dirs) collectXshFiles(d,files);
    int imported=0, skipped=0;
    for(auto&file:files){
        Session s;
        if(!parseXshellSession(file,s)){ ++skipped; continue; }
        if(!addImportedSession(s,false)){ ++skipped; continue; }
        ++imported;
    }
    if(imported>0){ saveSessions(); sessionTreeBuild(); }
    std::string msg="已导入 "+std::to_string(imported)+" 个 Xshell 会话。（"+
                    std::to_string(skipped)+" 个跳过/重复）";
    if(imported==0&&skipped==0) msg="未找到 Xshell 会话文件。请确认 Xshell 会话位于 Documents\\NetSarang Computer\\<版本>\\Xshell\\Sessions\\。";
    logLine("F-08 import: "+std::to_string(imported)+" imported, "+std::to_string(skipped)+" skipped");
    if(!silent) MessageBoxW(h,utf8ToWide(msg).c_str(),L"craftFtp",MB_ICONINFORMATION);
}
// ---- Export sessions as Xshell .xsh files (craftShell ExportSessionsAsXsh) ----
static bool writeXshFile(const std::string& path,const std::string& ini){
    int need=MultiByteToWideChar(CP_UTF8,0,ini.data(),(int)ini.size(),nullptr,0);
    std::wstring w; w.resize(need>0?(size_t)need:0);
    if(need>0) MultiByteToWideChar(CP_UTF8,0,ini.data(),(int)ini.size(),&w[0],need);
    std::string bytes; bytes.reserve(2+w.size()*2);
    bytes.push_back((char)0xFF); bytes.push_back((char)0xFE);   // UTF-16LE BOM
    for(wchar_t c:w){ bytes.push_back((char)(c&0xFF)); bytes.push_back((char)((c>>8)&0xFF)); }
    FILE* fp=_wfopen(utf8ToWide(path).c_str(),L"wb");
    if(!fp) return false;
    size_t wr=fwrite(bytes.data(),1,bytes.size(),fp); fclose(fp);
    return wr==bytes.size();
}
static void ensureDirA(const std::string& dir){
    std::string cur; size_t pos=0;
    while(pos<dir.size()){
        size_t next=dir.find_first_of("/\\",pos);
        cur+=dir.substr(pos,next==std::string::npos?std::string::npos:next-pos);
        if(!cur.empty()) CreateDirectoryA(cur.c_str(),nullptr);
        if(next==std::string::npos) break;
        cur+="\\"; pos=next+1;
    }
}
static void exportSessionsAsXsh(HWND h){
    BROWSEINFOW bi{}; bi.hwndOwner=h;
    bi.lpszTitle=L"选择导出文件夹（每个会话一个 .xsh，分组为子文件夹）";
    bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl=SHBrowseForFolderW(&bi);
    if(!pidl) return;
    wchar_t dirW[MAX_PATH]={};
    bool got=SHGetPathFromIDListW(pidl,dirW);
    CoTaskMemFree(pidl);
    if(!got) return;
    std::string root=wideToUtf8(dirW);
    ensureDirA(root);
    int n=0,failed=0; std::string firstErr;
    for(const auto& s:g_sessions){
        std::string outDir=root;
        if(!s.folder.empty()){
            std::string f=s.folder; for(auto&c:f) if(c=='/') c='\\';
            outDir+="\\"+f; ensureDirA(outDir);
        }
        std::string name=s.name.empty()?(s.host.empty()?"session":s.host):s.name;
        for(auto& c:name) if(c==':'||c=='/'||c=='\\'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|') c='_';
        std::string up=s.proto; for(auto&c:up) c=(char)toupper((unsigned char)c);
        std::string xp=(up=="SFTP"||up=="SSH")?"SSH":up;
        std::string ini="[SessionInfo]\r\nVersion=8.1\r\nDescription=Xftp session exported by craftFtp\r\n\r\n";
        ini+="[CONNECTION]\r\nProtocol="+xp+"\r\nHost="+s.host+"\r\nPort="+std::to_string(s.port)+"\r\n\r\n";
        ini+="[CONNECTION:AUTHENTICATION]\r\nUserName="+s.user+"\r\n";
        if(!s.keyPath.empty()){
            size_t bs=s.keyPath.find_last_of("/\\");
            ini+="UserKey="+(bs==std::string::npos?s.keyPath:s.keyPath.substr(bs+1))+"\r\n";
        }
        ini+="\r\n";
        if(!s.jumpHost.empty()){
            ini+="[CONNECTION:PROXY]\r\nProxyHost="+s.jumpHost+"\r\n";
            ini+="ProxyPort="+std::to_string(s.jumpPort>0?s.jumpPort:(g_cfgJumpPort>0?g_cfgJumpPort:22))+"\r\n";
            if(!s.jumpUser.empty()) ini+="ProxyUser="+s.jumpUser+"\r\n";
            ini+="\r\n";
        }
        if(writeXshFile(outDir+"\\"+name+".xsh",ini)) ++n;
        else { ++failed; if(firstErr.empty()) firstErr=outDir+"\\"+name+".xsh"; }
    }
    std::string msg="已导出 "+std::to_string(n)+" 个 Xshell 会话到 "+root;
    if(failed) msg+="（"+std::to_string(failed)+" 个失败："+firstErr+"）";
    logLine("F-08 export: "+std::to_string(n)+" exported");
    MessageBoxW(h,utf8ToWide(msg).c_str(),L"craftFtp",MB_ICONINFORMATION);
}
static void installShellMenu(HWND h,bool silent=false){
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr,exe,MAX_PATH);
    std::wstring cmd=std::wstring(L"\"")+exe+L"\" -upload-files \"%1\"";
    std::wstring label=L"用 craftFtp 上传";
    HKEY key;
    // file context menu
    if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Classes\\*\\shell\\craftFtpUpload",0,nullptr,0,KEY_WRITE,nullptr,&key,nullptr)==ERROR_SUCCESS){
        RegSetValueExW(key,nullptr,0,REG_SZ,(const BYTE*)label.c_str(),(DWORD)((label.size()+1)*sizeof(wchar_t)));
        HKEY ck;
        if(RegCreateKeyExW(key,L"command",0,nullptr,0,KEY_WRITE,nullptr,&ck,nullptr)==ERROR_SUCCESS){
            RegSetValueExW(ck,nullptr,0,REG_SZ,(const BYTE*)cmd.c_str(),(DWORD)((cmd.size()+1)*sizeof(wchar_t)));
            RegCloseKey(ck);
        }
        RegCloseKey(key);
    }
    // directory context menu (upload a folder tree)
    if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Classes\\Directory\\shell\\craftFtpUpload",0,nullptr,0,KEY_WRITE,nullptr,&key,nullptr)==ERROR_SUCCESS){
        RegSetValueExW(key,nullptr,0,REG_SZ,(const BYTE*)label.c_str(),(DWORD)((label.size()+1)*sizeof(wchar_t)));
        HKEY ck;
        if(RegCreateKeyExW(key,L"command",0,nullptr,0,KEY_WRITE,nullptr,&ck,nullptr)==ERROR_SUCCESS){
            RegSetValueExW(ck,nullptr,0,REG_SZ,(const BYTE*)cmd.c_str(),(DWORD)((cmd.size()+1)*sizeof(wchar_t)));
            RegCloseKey(ck);
        }
        RegCloseKey(key);
    }
    if(!silent) MessageBoxW(h,L"已启用资源管理器右键菜单「用 craftFtp 上传」。\n在资源管理器中右键任意文件/文件夹即可看到。",L"craftFtp",MB_ICONINFORMATION);
    logLine("F-08: shell menu installed ("+wideToUtf8(cmd)+")");
}
static void uninstallShellMenu(HWND h,bool silent=false){
    // RegDeleteKeyW only deletes an empty key; the "command" subkey must be
    // removed before the parent shell key.
    for(const wchar_t* base:{L"Software\\Classes\\*\\shell\\craftFtpUpload",L"Software\\Classes\\Directory\\shell\\craftFtpUpload"}){
        RegDeleteKeyW(HKEY_CURRENT_USER,(std::wstring(base)+L"\\command").c_str());
        RegDeleteKeyW(HKEY_CURRENT_USER,base);
    }
    if(!silent) MessageBoxW(h,L"已禁用资源管理器右键菜单「用 craftFtp 上传」。",L"craftFtp",MB_ICONINFORMATION);
    logLine("F-08: shell menu uninstalled");
}
// 会话刷新/搜索/属性表实现见 sessions_ui.inc
// P2#38: "Log transfers to file" and the log level were stored and never used.
// P-13: the previous implementation reopened the log file for every logLine
// (fopen/fprintf/fclose per 100 ms progress tick), amplifying disk I/O on large
// transfers. Keep one FILE* open for the session and guard it with a critical
// section so the worker thread (progress) and UI thread (log pane) can both
// append safely.
static FILE* g_logFileHandle=nullptr;
static CRITICAL_SECTION g_logFileCs;
static bool g_logFileCsInit=false;
// B-01: g_logFileCs is initialised once in WinMain (see g_xferCs), so this is
// now a plain lock. The previous lazy bool-init could double-initialise the
// section when worker and UI threads raced on first use (undefined behaviour).
static void logFileCsEnsure(){ EnterCriticalSection(&g_logFileCs); }
static void logToFileMaybe(const std::string& m,int level){
    if(!g_logToFile) return;
    if(level>(g_logLevel>0?g_logLevel:1)) return;
    logFileCsEnsure();   // acquires g_logFileCs — never enter it twice here
    if(!g_logFileHandle){
        // Lazily open once, in append mode. diagDir() returns %LOCALAPPDATA%/craftFtp.
        std::string dir=diagDir();
        std::string p=dir.empty()?std::string("transfer.log"):(dir+"\\transfer.log");
        g_logFileHandle=fopen(p.c_str(),"a");
    }
    if(g_logFileHandle){
        SYSTEMTIME st; GetLocalTime(&st);
        fprintf(g_logFileHandle,"%04d-%02d-%02d %02d:%02d:%02d %s%c",
            st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond,m.c_str(),10);
        // P-13: avoid a write syscall per line during transfers (postLog fires
        // every 100ms). stdio buffers the lines; flush at most once per second
        // so a long transfer does not balloon into thousands of fflush calls.
        static DWORD lastFlush=0; DWORD now=GetTickCount();
        if(now-lastFlush>=1000 || lastFlush==0){ fflush(g_logFileHandle); lastFlush=now; }
    }
    LeaveCriticalSection(&g_logFileCs);
}
// G-06: append a timestamped line to the log page. level selects the text colour:
// INFO = theme text, WARN = amber (RGB 191,143,0), ERROR = red (RGB 200,30,30).
static void logLine(const std::string& m,int level){
    logToFileMaybe(m,level==LOG_ERROR?3:(level==LOG_WARN?2:1));
    std::time_t t=std::time(nullptr); char ts[16]; std::strftime(ts,sizeof(ts),"%H:%M:%S",std::localtime(&t));
    std::wstring line=utf8ToWide(std::string("[")+ts+"] "+m+"\r\n");
    // Select the end (insertion point) and set the run colour for this line.
    long len=GetWindowTextLengthW(g_log);
    SendMessageW(g_log,EM_SETSEL,len,len);
    CHARFORMAT2W cf{}; cf.cbSize=sizeof(cf); cf.dwMask=CFM_COLOR;
    switch(level){
        case LOG_WARN:  cf.crTextColor=RGB(191,143,0);  break;   // amber
        case LOG_ERROR: cf.crTextColor=RGB(200,30,30);  break;   // red
        default:        cf.crTextColor=GetSysColor(COLOR_WINDOWTEXT); break;
    }
    SendMessageW(g_log,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
    SendMessageW(g_log,EM_REPLACESEL,FALSE,(LPARAM)line.c_str());
    // Restore the default colour for subsequent typing.
    SendMessageW(g_log,EM_SETSEL,len+ (long)line.size(),len+(long)line.size());
    SendMessageW(g_log,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
}
// F-03: 常见图像扩展名集合（小写，含点）。这些文件在缩略图开启时显示实际预览。
static bool IsImageExt(const std::string& ext){
    static const char* img[]={".jpg",".jpeg",".png",".bmp",".gif",".tif",".tiff",
                              ".webp",".ico",".emf",".wmf",".jfif",".jpe",".heic"};
    for(const char* e:img) if(ext==e) return true;
    return false;
}
// F-03: 用 WIC 提取指定大小的文件缩略图位图（精确 px×px，32/48 可切换）。
// 失败返回 null。调用方负责 DeleteObject。需 COM 已初始化（主窗口线程 CoInitializeEx）。
static HBITMAP FileThumbBitmap(const std::wstring& path,int px){
    if(path.empty()||px<=0) return nullptr;
    IWICImagingFactory* fac=nullptr;
    if(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&fac))!=S_OK || !fac) return nullptr;
    IWICBitmapDecoder* dec=nullptr;
    if(fac->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,
        WICDecodeMetadataCacheOnLoad,&dec)!=S_OK || !dec){ fac->Release(); return nullptr; }
    IWICBitmapFrameDecode* frame=nullptr;
    if(dec->GetFrame(0,&frame)!=S_OK || !frame){ dec->Release(); fac->Release(); return nullptr; }
    UINT w=0,h=0; frame->GetSize(&w,&h);
    if(w==0||h==0){ frame->Release(); dec->Release(); fac->Release(); return nullptr; }
    IWICBitmapScaler* scaler=nullptr;
    fac->CreateBitmapScaler(&scaler);
    if(!scaler || scaler->Initialize(frame,px,px,WICBitmapInterpolationModeFant)!=S_OK){
        if(scaler) scaler->Release(); frame->Release(); dec->Release(); fac->Release(); return nullptr;
    }
    IWICFormatConverter* conv=nullptr;
    fac->CreateFormatConverter(&conv);
    if(!conv || conv->Initialize(scaler,GUID_WICPixelFormat32bppBGRA,
        WICBitmapDitherTypeNone,nullptr,0.0,WICBitmapPaletteTypeCustom)!=S_OK){
        if(conv) conv->Release(); scaler->Release(); frame->Release(); dec->Release(); fac->Release(); return nullptr;
    }
    BITMAPINFO bi{}; bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=px; bi.bmiHeader.biHeight=-px; bi.bmiHeader.biPlanes=1;
    bi.bmiHeader.biBitCount=32; bi.bmiHeader.biCompression=BI_RGB;
    void* bits=nullptr;
    HDC dc=CreateCompatibleDC(nullptr);
    HBITMAP hb=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    if(hb && bits) conv->CopyPixels(nullptr,(UINT)px*4,(UINT)px*(UINT)px*4,(BYTE*)bits);
    DeleteDC(dc);
    conv->Release(); scaler->Release(); frame->Release(); dec->Release(); fac->Release();
    return hb;   // 可能为 null（CopyPixels 失败），调用方回退类型图标
}
// F-03: 返回缩略图渲染尺寸（px）。g_thumbSize: 0=关闭 1=32 2=48。
static int ThumbPx(){ return g_thumbSize==2?48:(g_thumbSize==1?32:0); }

// L-10: 返回某文件名在 g_paneImg 中的小图标索引；文件夹走 g_dirIconIdx，
// 普通文件按扩展名缓存系统小图标（SHGetFileInfo 16x16）。首次调用需 buildLayout
// 已创建 g_paneImg（WM_CREATE 中 populateListView 之前）。
// fullPath 用于 .lnk：shell 需要真实路径才能解析快捷方式目标图标，只给文件名
// 会拿不到 hIcon 而回退成文件夹图标。
static int PaneIconIndex(const std::string& nameUtf8,bool isDir,const std::string& fullPath=std::string()){
    if(!g_paneImg) return 0;
    if(isDir) return g_dirIconIdx;
    std::string ext;
    std::string::size_type dot=nameUtf8.find_last_of('.');
    if(dot!=std::string::npos){ ext=nameUtf8.substr(dot); for(auto&c:ext) c=(char)tolower((unsigned char)c); }
    // .lnk: resolve via full path, cache per shortcut (each points to a different
    // target); SHGFI_LINKOVERLAY overlays the shortcut arrow on the target icon.
    if(ext==".lnk"){
        std::string key=fullPath.empty()?nameUtf8:fullPath;
        std::map<std::string,int>::iterator it=g_lnkIcon.find(key);
        if(it!=g_lnkIcon.end()) return it->second;
        HICON hLnk=nullptr;
        SHFILEINFOW sfi{};
        if(SHGetFileInfoW(utf8ToWide(key).c_str(),0,&sfi,sizeof(sfi),
                          SHGFI_ICON|SHGFI_SMALLICON|SHGFI_LINKOVERLAY) && sfi.hIcon){
            hLnk=sfi.hIcon;
        } else {
            // path missing/unresolvable: fall back to the generic shortcat icon
            SHSTOCKICONINFO sii{}; sii.cbSize=sizeof(sii);
            if(SUCCEEDED(SHGetStockIconInfo(SIID_LINK,SHGSI_ICON|SHGSI_SMALLICON,&sii)))
                hLnk=sii.hIcon;
        }
        if(hLnk){
            int idx=ImageList_AddIcon(g_paneImg,hLnk);
            DestroyIcon(hLnk);
            if(idx>=0){ g_lnkIcon[key]=idx; return idx; }
        }
        return g_extIcon.count(ext)?g_extIcon[ext]:g_dirIconIdx;
    }
    std::map<std::string,int>::iterator it=g_extIcon.find(ext);
    if(it!=g_extIcon.end()) return it->second;
    // 取系统小图标（16x16 真彩色）。
    SHFILEINFOW sfi{};
    std::wstring probe=ext.empty()?L" ":utf8ToWide(ext);
    SHGetFileInfoW(probe.c_str(),FILE_ATTRIBUTE_NORMAL,&sfi,sizeof(sfi),
        SHGFI_ICON|SHGFI_SMALLICON|SHGFI_USEFILEATTRIBUTES);
    if(!sfi.hIcon) return g_dirIconIdx;
    int idx=ImageList_AddIcon(g_paneImg,sfi.hIcon);
    DestroyIcon(sfi.hIcon);
    if(idx<0) return g_dirIconIdx;
    g_extIcon[ext]=idx;
    return idx;
}
// F-03: 缩略图模式图标索引。图片文件走实际缩略图（FileThumbBitmap），其余文件
// 走同尺寸类型图标，文件夹走 g_thumbDirIdx。fullPath 为本地完整路径（图片需要）。
static int ThumbModeIconIndex(const std::string& nameUtf8,bool isDir,const std::string& fullPath){
    if(!g_thumbImg) return 0;
    if(isDir) return g_thumbDirIdx;
    std::string ext;
    std::string::size_type dot=nameUtf8.find_last_of('.');
    if(dot!=std::string::npos){ ext=nameUtf8.substr(dot); for(auto&c:ext) c=(char)tolower((unsigned char)c); }
    // 图片文件：提取并缓存实际缩略图。
    if(IsImageExt(ext) && !fullPath.empty()){
        std::map<std::string,int>::iterator it=g_thumbFileIdx.find(fullPath);
        if(it!=g_thumbFileIdx.end()) return it->second;
        HBITMAP hb=FileThumbBitmap(utf8ToWide(fullPath),ThumbPx());
        if(hb){
            int idx=ImageList_Add(g_thumbImg,hb,nullptr);
            DeleteObject(hb);
            if(idx>=0){ g_thumbFileIdx[fullPath]=idx; return idx; }
        }
        // 提取失败：回退该扩展名的类型图标（下方通用路径）。
    }
    // .lnk: resolve the actual target via full path so it doesn't fall back to
    // a folder glyph; cache by path (each shortcut has its own target icon).
    if(ext==".lnk" && !fullPath.empty()){
        std::map<std::string,int>::iterator li=g_thumbLnkIcon.find(fullPath);
        if(li!=g_thumbLnkIcon.end()) return li->second;
        SHFILEINFOW lsfi{};
        if(SHGetFileInfoW(utf8ToWide(fullPath).c_str(),0,&lsfi,sizeof(lsfi),
                          SHGFI_ICON|SHGFI_LARGEICON|SHGFI_LINKOVERLAY) && lsfi.hIcon){
            int li2=ImageList_AddIcon(g_thumbImg,lsfi.hIcon);
            DestroyIcon(lsfi.hIcon);
            if(li2>=0){ g_thumbLnkIcon[fullPath]=li2; return li2; }
        }
    }
    // 非图片或提取失败：同尺寸类型图标（缓存按扩展名）。
    std::map<std::string,int>::iterator it=g_thumbExtIcon.find(ext);
    if(it!=g_thumbExtIcon.end()) return it->second;
    SHFILEINFOW sfi{};
    std::wstring probe=ext.empty()?L" ":utf8ToWide(ext);
    SHGetFileInfoW(probe.c_str(),FILE_ATTRIBUTE_NORMAL,&sfi,sizeof(sfi),
        SHGFI_ICON|SHGFI_LARGEICON|SHGFI_USEFILEATTRIBUTES);
    if(!sfi.hIcon){
        // 大图标失败回退文件夹图标位置（避免负索引）。
        return g_thumbDirIdx;
    }
    int idx=ImageList_AddIcon(g_thumbImg,sfi.hIcon);
    DestroyIcon(sfi.hIcon);
    if(idx<0) return g_thumbDirIdx;
    g_thumbExtIcon[ext]=idx;
    return idx;
}
// P-02: background thumbnail loader. WIC decode runs on a worker thread; the UI
// thread owns the ImageList and applies the finished HBITMAP via WM_APP_THUMB.
// A generation counter invalidates stale work after a directory switch / mode
// change so we never add into a destroyed ImageList.
static HWND g_thumbHwnd=nullptr;        // main window (set in WM_CREATE)
static CRITICAL_SECTION g_thumbCs;
static std::deque<std::string> g_thumbPending;   // local image paths to decode
static HANDLE g_thumbWake=nullptr;               // manual-reset event
static HANDLE g_thumbThread=nullptr;
static volatile LONG g_thumbGen=0;               // bump on dir switch / mode change
static volatile LONG g_thumbStop=0;              // set on exit
static const int g_thumbBatch=8;                 // decode cap per wake before yielding
struct ThumbMsg { std::string path; HBITMAP hb; LONG gen; };

static DWORD WINAPI ThumbWorker(LPVOID){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);   // WIC needs COM on this thread
    for(;;){
        WaitForSingleObject(g_thumbWake,INFINITE);
        if(InterlockedCompareExchange(&g_thumbStop,0,0)) break;
        for(int i=0;i<g_thumbBatch;++i){
            std::string path;
            { EnterCriticalSection(&g_thumbCs);
              if(g_thumbPending.empty()) break;
              path=g_thumbPending.front(); g_thumbPending.pop_front();
              LeaveCriticalSection(&g_thumbCs); }
            LONG gen=InterlockedCompareExchange(&g_thumbGen,0,0);
            HBITMAP hb=FileThumbBitmap(utf8ToWide(path),ThumbPx());
            if(!hb) continue;
            if(InterlockedCompareExchange(&g_thumbGen,0,0)!=gen){ DeleteObject(hb); continue; }
            ThumbMsg* tm=new ThumbMsg; tm->path=path; tm->hb=hb; tm->gen=gen;
            if(!PostMessageW(g_thumbHwnd,WM_APP_THUMB,0,(LPARAM)tm)){
                delete tm; DeleteObject(hb);
            }
        }
        { EnterCriticalSection(&g_thumbCs);
          // Only park when nothing is left. g_thumbWake is a MANUAL-reset event
          // and thumbQueue is the only other SetEvent, so resetting it after a
          // batch of 8 while items were still queued stranded the rest of the
          // directory on extension icons. The check and the reset share the lock
          // with the producer, so a concurrent enqueue cannot be lost either.
          if(g_thumbPending.empty()) ResetEvent(g_thumbWake);
          LeaveCriticalSection(&g_thumbCs); }
    }
    CoUninitialize();
    return 0;
}
// Queue an image path for background decoding (no-op unless thumb mode is on and
// the worker is alive). Bumps the generation so only current-directory work lands.
static void thumbQueue(const std::string& path){
    if(!g_thumbWake||!g_thumbThread) return;
    { EnterCriticalSection(&g_thumbCs);
      // Drop duplicates still pending (already decoded/cached ones skip earlier).
      for(auto&p:g_thumbPending) if(p==path){ LeaveCriticalSection(&g_thumbCs); return; }
      g_thumbPending.push_back(path);
      SetEvent(g_thumbWake);   // under the lock so the worker's empty-check+reset cannot drop it
      LeaveCriticalSection(&g_thumbCs); }
}
// Invalidate all in-flight work (called on dir switch / mode change / rebuild).
static void thumbInvalidate(void){
    InterlockedIncrement(&g_thumbGen);
    { EnterCriticalSection(&g_thumbCs); g_thumbPending.clear(); LeaveCriticalSection(&g_thumbCs); }
}
// Ensure the worker thread exists. Call on first thumb-mode activation.
static void thumbEnsure(void){
    if(g_thumbThread) return;
    // g_thumbCs 已在 WinMain 启动时初始化（px==0 路径的 thumbInvalidate 也需要），
    // 这里只负责创建 worker 线程，避免对同一临界区二次 InitializeCriticalSection。
    g_thumbWake=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    g_thumbThread=CreateThread(nullptr,0,ThumbWorker,nullptr,0,nullptr);
}
// Stop the worker at exit (WM_DESTROY). Frees queued strings.
static void thumbShutdown(void){
    if(!g_thumbThread) return;
    InterlockedExchange(&g_thumbStop,1);
    SetEvent(g_thumbWake);
    if(WaitForSingleObject(g_thumbThread,5000)!=WAIT_OBJECT_0){
        // P0: the decoder is still inside FileThumbBitmap (WIC decoding a large
        // image). Closing g_thumbWake now would make the worker wait on a dead
        // handle, and DeleteCriticalSection would leave it entering a destroyed
        // CS on the next wake. Leak instead — the process is exiting.
        dbgLine("thumbShutdown","decoder still running at exit: leaking worker state to avoid UAF");
        return;
    }
    CloseHandle(g_thumbThread); g_thumbThread=nullptr;
    CloseHandle(g_thumbWake);   g_thumbWake=nullptr;
    { EnterCriticalSection(&g_thumbCs); g_thumbPending.clear(); LeaveCriticalSection(&g_thumbCs); }
    DeleteCriticalSection(&g_thumbCs);
}

// 缓存上限：每张缩略图是 g_thumbImg 里的一个 GDI 位图（ThumbPx() 尺寸下约
// 16~64 KB 且占一个 GDI 对象），超过后整体重建。
static const size_t kThumbCacheMax=256;
// F-03: 重建缩略图 ImageList（当前 ThumbPx() 尺寸）并清空 path->index 缓存。
// 没有任何淘汰机制，跨目录浏览会让位图一直累积直到耗尽进程的 GDI 上限。
// 调用方必须在重建后立刻 populateListView 两个面板：每一行的 iImage 都指向
// 旧列表的索引。
static void thumbCacheReset(void){
    int px=ThumbPx();
    if(px<=0) return;
    if(g_thumbImg){ ImageList_Destroy(g_thumbImg); g_thumbImg=nullptr; }
    g_thumbImg=ImageList_Create(px,px,ILC_COLOR32|ILC_MASK,4,1);
    g_thumbExtIcon.clear(); g_thumbLnkIcon.clear(); g_thumbFileIdx.clear();
    thumbInvalidate();   // P-02: drop stale in-flight decodes for the old list
    // 预载文件夹图标（索引 0）。
    SHFILEINFOW sfi{};
    SHGetFileInfoW(L"",FILE_ATTRIBUTE_DIRECTORY,&sfi,sizeof(sfi),
        SHGFI_ICON|SHGFI_LARGEICON|SHGFI_USEFILEATTRIBUTES);
    g_thumbDirIdx=ImageList_AddIcon(g_thumbImg,sfi.hIcon);
    if(g_thumbDirIdx<0) g_thumbDirIdx=0;
    DestroyIcon(sfi.hIcon);
    g_thumbImgSize=px;
    ListView_SetImageList(g_locList,g_thumbImg,LVSIL_SMALL);
    ListView_SetImageList(g_remList,g_thumbImg,LVSIL_SMALL);
}
// F-03: 切换缩略图模式。g_thumbSize>0 时创建/复用 g_thumbImg（ThumbPx() 尺寸）
// 并让两个列表使用它；=0 时恢复 g_paneImg。缩略图缓存随尺寸变化而失效。
// 不在此刷新列表（调用方负责 refreshLocal/refreshRemote，populateListView 会重设 iImage）。
static void ApplyThumbMode(void){
    int px=ThumbPx();
    if(px>0){
        if(!g_thumbImg || g_thumbImgSize!=px) thumbCacheReset();
        thumbEnsure();   // P-02: start the decoder worker on first activation
        ListView_SetImageList(g_locList,g_thumbImg,LVSIL_SMALL);
        ListView_SetImageList(g_remList,g_thumbImg,LVSIL_SMALL);
    } else {
        if(g_thumbImg){ ImageList_Destroy(g_thumbImg); g_thumbImg=nullptr; g_thumbImgSize=0; }
        g_thumbExtIcon.clear(); g_thumbLnkIcon.clear(); g_thumbFileIdx.clear();
        thumbInvalidate();   // P-02: cancel queued decodes when thumbnails are off
        ListView_SetImageList(g_locList,g_paneImg,LVSIL_SMALL);
        ListView_SetImageList(g_remList,g_paneImg,LVSIL_SMALL);
    }
}
static void populateListView(HWND lv,const std::vector<FileInfo>& items){
    SendMessageA(lv,WM_SETREDRAW,FALSE,0);
    ListView_DeleteAllItems(lv);
    for(size_t i=0;i<items.size();++i){
        // macdonald-12: apply file filter. Folders always shown; files filtered.
        if(!items[i].isDir && !matchesFilter(items[i].name,g_fileFilter)) continue;
        // Store the model index in lParam (L-05: filtered listings no longer map 1:1
        // to row numbers; kept for selection/rename lookups).
        int idx=LvInsertUtf8(lv,items[i].name,(LPARAM)(INT_PTR)i);
        // L-10: set the type icon (folder vs extension-specific shell icon).
        // F-03: 缩略图模式下所有行用 g_thumbImg 索引（本地图片=实际缩略图，
        // 其余=同尺寸类型图标）；关闭时用 g_paneImg（16px）。
        { LVITEMW ii{}; ii.mask=LVIF_IMAGE; ii.iItem=idx;
          ii.iSubItem=0;
          int ico;
          if(g_thumbSize>0){
              std::string fp;
              if(lv==g_locList && !items[i].isDir)
                  fp=items[i].parentPath.empty()?items[i].name:items[i].parentPath+"\\"+items[i].name;
              // P-02: never decode on the UI thread. Cached images return their
              // thumb index; everything else gets the extension icon immediately
              // and the real thumbnail is decoded on the background worker.
              std::string ext; bool isImg=false;
              std::string::size_type dot=items[i].name.find_last_of('.');
              if(dot!=std::string::npos){ ext=items[i].name.substr(dot); for(auto&c:ext) c=(char)tolower((unsigned char)c); }
              isImg=IsImageExt(ext);
              if(isImg && !fp.empty()){
                  std::map<std::string,int>::iterator c=g_thumbFileIdx.find(fp);
                  if(c!=g_thumbFileIdx.end()){ ico=c->second; }
                  else {
                      ico=ThumbModeIconIndex(items[i].name,items[i].isDir,std::string()); // ext icon (no decode)
                      thumbQueue(fp);
                  }
              } else {
                  ico=ThumbModeIconIndex(items[i].name,items[i].isDir,fp);
              }
          } else {
              // .lnk needs a real filesystem path for shell icon resolution.
              std::string lnkPath;
              if(lv==g_locList && !items[i].isDir)
                  lnkPath=items[i].parentPath.empty()?items[i].name:items[i].parentPath+"\\"+items[i].name;
              ico=PaneIconIndex(items[i].name,items[i].isDir,lnkPath);
          }
          ii.iImage=ico;
          ListView_SetItem(lv,&ii); }
        std::string sz=items[i].isDir?std::string("<DIR>"):fmtSize(items[i].size);
        LvSetUtf8(lv,idx,1,sz);
        // Type column (localized): distinguish shortcut / system folder / local disk
        std::string typeStr;
        if(items[i].isLink) typeStr=L(S_COL_SHORTCUT);
        else if(items[i].isDir){
            // Local disk roots (C:\, D:\...) and system folders get distinct labels.
            bool isLocalDisk=false, isSysFolder=false;
            if(lv==g_locList){
                std::string p=items[i].parentPath.empty()?items[i].name:items[i].parentPath;
                if(items[i].name.size()==2&&items[i].name[1]==':') isLocalDisk=true;
                else {
                    std::wstring wp=utf8ToWide(g_localDir);
                    std::wstring lp=wp+L"\\"+utf8ToWide(items[i].name);
                    DWORD attrs=GetFileAttributesW(lp.c_str());
                    if(attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_SYSTEM)) isSysFolder=true;
                    // Windows dir & Program Files are the canonical system folders.
                    std::wstring lower; for(auto&c:lp) lower+=towlower(c);
                    if(lower.find(L"\\windows")!=std::wstring::npos||lower.find(L"\\program files")!=std::wstring::npos) isSysFolder=true;
                }
            }
            if(isLocalDisk) typeStr=L(S_COL_LOCALDISK);
            else if(isSysFolder) typeStr=L(S_COL_SYSFOLDER);
            else typeStr=L(S_COL_DIR);
        } else typeStr=L(S_COL_FILE);
        LvSetUtf8(lv,idx,2,typeStr.c_str());
        LvSetUtf8(lv,idx,3,items[i].date);
        // Xftp 对齐：远程面板第 4/5 列 = 属性(符号权限串) / 所有者,权限
        // 本地面板这两项无意义，保持空。
        if(lv==g_remList){
            LvSetUtf8(lv,idx,4,items[i].perms.c_str());
            LvSetUtf8(lv,idx,5,items[i].owner.c_str());
        }
    }
    SendMessageA(lv,WM_SETREDRAW,TRUE,0);
    // Asynchronous invalidate only. RDW_UPDATENOW repaints synchronously, and
    // when this runs inside a ListView notification it re-enters COMCTL32's
    // paint path (stack showed repeated nested frames) until the stack dies.
    InvalidateRect(lv,nullptr,TRUE);
}
static void refreshLocal(){ enqueue(WC_LIST_LOCAL); }
static void tabBarRefresh();             // fwd (s09_tabs.inc)
#include "sessions_ui.inc"

// ---- Owner-draw flat toolbar (Xftp style) ----
// 扁平按钮：无边框，hover 才画淡背景，按下画凹陷边框。子类过程跟踪 hover/按下状态。
// 站点管理器双行绘制：行1=站点名（深色粗），行2=协议·主机·端口（灰色）
// Legacy owner-draw for the old LISTBOX session pane. The pane is a TreeView now,
// so this is retained only for reference: no call sites.
static void DrawSessionItem(DRAWITEMSTRUCT* ds){
    HDC dc=ds->hDC;
    int idx=(int)ds->itemID;
    bool selected=(ds->itemState & ODS_SELECTED)!=0;
    bool focused=(ds->itemState & ODS_FOCUS)!=0;

    // P2#33: both branches leaked a brush per repaint. Own it and delete it.
    {   COLORREF bgc = (selected && focused) ? RGB(0,120,215) : RGB(255,255,255);
        HBRUSH bg = CreateSolidBrush(bgc);
        if(bg){ FillRect(dc,&ds->rcItem,bg); DeleteObject(bg); } }

    if(idx>=0 && idx<(int)g_sessions.size()){
        auto& s=g_sessions[idx];
        std::wstring name=utf8ToWide(s.name);
        std::wstring sub;
        {   // 第二行：协议·主机·端口（如果 host 为空则只显示协议）
            std::string host=s.host.empty()?"":s.host;
            char port[8]; sprintf(port,"%d",s.port);
            sub=utf8ToWide(s.proto+(host.empty()?"":" · "+host+" · "+port));
        }

        // 文字颜色
        COLORREF textColor=selected?RGB(255,255,255):RGB(32,32,32);
        COLORREF subColor=selected?RGB(220,220,220):RGB(128,128,128);

        SetTextColor(dc,textColor);
        SetBkMode(dc,TRANSPARENT);

        // 名称行（上半部分）：用主字体
        HFONT font=UiFont();
        HGDIOBJ oldF=SelectObject(dc,font);
        RECT rc=ds->rcItem;
        rc.top+=2; rc.bottom=rc.top+18;
        DrawTextW(dc,name.c_str(),-1,&rc,DT_LEFT|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);

        // 子信息行（下半部分）：用较小/灰色
        SetTextColor(dc,subColor);
        rc=ds->rcItem;
        rc.top+=18; rc.bottom=ds->rcItem.bottom-2;
        DrawTextW(dc,sub.c_str(),-1,&rc,DT_LEFT|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);

        SelectObject(dc,oldF);

        // 聚焦框
        if(focused && selected){
            DrawFocusRect(dc,&ds->rcItem);
        }
    }
}
// 站点管理器标题栏：浅灰底（Xftp 分组标题风格）
// 快速连接栏输入框：Xftp 8 1:1 实测**没有**任何外框——主机名/用户名/密码三个
// 输入框都是纯白底、直接坐在 240 灰的栏上，只有聚焦时才出现一圈蓝色描边。
// 之前每帧都画 1px 158 灰外框，三个框被框成「三个大方块」，和原图并排看最扎眼。
// 现在：未聚焦不画任何东西；聚焦只画 1px 蓝框。
// 边框三态：聚焦=蓝框，悬停=淡灰框，空闲=无边框（Xftp 同款）。
static void DrawFlatEditBorder(HWND h,HDC dc,bool focused){
    RECT rc; GetWindowRect(h,&rc);
    int w=rc.right-rc.left, hh=rc.bottom-rc.top;
    RECT edges[4]={
        {0,0,w,1},           // top
        {0,hh-1,w,hh},       // bottom
        {0,0,1,hh},          // left
        {w-1,0,w,hh},        // right
    };
    // 快速连接框：Xftp 实测无可见外框；用户实测聚焦时底部线像多余下划线，
    // 这里只把四边刷白清掉旧框，不再画任何聚焦线/悬停线。
    if(h==g_qcHost||h==g_qcUser||h==g_qcPass){
        HBRUSH white=CreateSolidBrush(ThemeCol().listBg);
        for(int i=0;i<4;i++) FillRect(dc,&edges[i],white);
        DeleteObject(white);
        return;
    }
    // 地址栏路径框：常态 1px #B4B4B4，聚焦蓝框（spec §2.6）。
    // 四边全画——包括右边框。下拉 ▼ 已直接画在 EDIT 客户区右端，按钮只做
    // 透明命中层，所以右边框必须由 EDIT 自己补齐，整体才像单个控件。
    COLORREF c=focused?RGB(0,120,215):RGB(0xB4,0xB4,0xB4);
    HBRUSH br=CreateSolidBrush(c);
    for(int i=0;i<4;i++) FillRect(dc,&edges[i],br);
    DeleteObject(br);
}
// 快速连接栏输入框：占位文字左内边距 = 30px 窗口坐标（控件起点 x=6），
// 也就是控件内 24px；Xftp 原图左侧 17px 处有一个小图标，文字紧随其后。
// 地址栏路径框仍保持 1px 边框 + 小内边距，不受这里影响。
static int qcTextInset(HWND h){ return (h==g_qcHost||h==g_qcUser||h==g_qcPass) ? DPI(8) : DPI(1); }
// 密码圆点用固定等宽单元格：Xftp 的掩码是等距圆点，不能按真实字符宽度画
// （'i' 窄 'w' 宽会导致间距忽大忽小）。用一个等宽宽字符（全角 ０）的度量
// 作为单元格宽度，圆点与 caret 都按它定位，保证「均匀 + 点末尾对齐」。
static int qcDotCellW(HWND h){
    HDC dc=GetDC(h);
    HFONT of=(HFONT)SelectObject(dc,UiFont());
    SIZE sz{}; GetTextExtentPoint32W(dc,L"０",1,&sz);
    SelectObject(dc,of); ReleaseDC(h,dc);
    return sz.cx>0?sz.cx:DPI(7);
}
// 控件空闲时显示的灰色占位文字（主机/用户/密码各取自身文案）。
// W() 返回临时 std::wstring：直接 c_str() 会在函数返回后悬空，
// 用函数内静态 std::wstring 持有，语言切换时同步更新。
static const wchar_t* FlatEditPlaceholder(HWND hh){
    static std::wstring host, user, pass;
    static int lastLang=-1;
    int lang=(int)g_lang;
    if(lang!=lastLang){
        lastLang=lang;
        host=W(S_QC_HOST); user=W(S_QC_USER); pass=W(S_QC_PASS);
    }
    if(hh==g_qcHost) return host.c_str();
    if(hh==g_qcUser) return user.c_str();
    if(hh==g_qcPass) return pass.c_str();
    return nullptr;
}
// 快速连接框完全自绘后，任何 EDIT 状态变化都必须整窗立即重绘。
// 否则 EDIT 在鼠标点击/按键时会只失效一小块并自行按默认基线绘制，
// 我们的 WM_PAINT 又被裁剪到该小块，旧字形留在原地 → 重影 / 看起来删不掉。
// 光标（caret）由 EDIT 按系统默认基线绘制，贴在控件顶部；而文字是我们用
// DT_VCENTER 自绘居中的，两者垂直位置不一致 → 看起来「光标没居中」。
// caret 不属于 WM_PAINT 绘制内容，必须单独 SetCaretPos 校正 y 到垂直中心；
// x 保留 EDIT 按插入点计算的值，保证打字/点击定位/退格都跟随光标。
static void QcCenterCaret(HWND h){
    if(!(h==g_qcHost||h==g_qcUser||h==g_qcPass)) return;
    if(GetFocus()!=h) return;
    POINT cp{};
    if(!GetCaretPos(&cp)) return;
    RECT wr; GetWindowRect(h,&wr);
    int ht=wr.bottom-wr.top;
    HDC dc=GetDC(h);
    TEXTMETRICW tm{};
    HFONT of=(HFONT)SelectObject(dc,UiFont());
    GetTextMetricsW(dc,&tm);
    SelectObject(dc,of);
    ReleaseDC(h,dc);
    int caretH=tm.tmHeight>0?tm.tmHeight:16;
    int wantY=(ht-caretH)/2;
    if(wantY<0) wantY=0;
    // 密码框圆点是等宽单元格，caret 的 x 也要按等宽覆盖，否则 EDIT 默认
    // 按真实字符宽度定位光标，会停在圆点中间/点不到末尾。
    int wantX=cp.x;
    if(h==g_qcPass){
        int ss=0,se=0;
        SendMessageW(h,EM_GETSEL,(WPARAM)&ss,(LPARAM)&se);
        wantX=qcTextInset(h)+ss*qcDotCellW(h);
    }
    if(cp.x!=wantX||cp.y!=wantY) SetCaretPos(wantX,wantY);
}
static void QcForceRepaint(HWND h){
    InvalidateRect(h,nullptr,TRUE);
    RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_ERASE);
    // 必须在重绘之后校正：BeginPaint/EndPaint 会自动 Show/Hide caret，
    // 重绘还可能让 EDIT 重新 SetCaretPos 到默认基线。
    QcCenterCaret(h);
}
static LRESULT CALLBACK FlatEditProc(HWND h,UINT m,WPARAM wp,LPARAM lp,
                                     UINT_PTR idSub, DWORD_PTR ref){
    (void)idSub;(void)ref;
    const bool qc=(h==g_qcHost||h==g_qcUser||h==g_qcPass);
    // 快速连接三框完全自绘：背景、占位灰字、真实输入（含密码掩码）都由
    // 这里一次性画完整，不再依赖 EDIT 默认绘制。原因：
    // 1) 单行 EDIT 默认文字偏上，无法用 EM_SETRECT 调整；以前靠
    //    WM_NCCALCSIZE 下移客户区，会留下未刷新的窄条，退格后残影看起来像
    //    “删不掉”。现在用 DT_VCENTER 直接居中，去掉该 hack。
    // 2) 内存位图必须用控件 DC 创建：CreateCompatibleDC(nullptr) 得到的
    //    是 1-bit 兼容 DC，再用它 CreateCompatibleBitmap 会得到单色位图，
    //    灰字变黑、ClearType 变锐利、出现彩边/残影（实测根因）。
    if(qc && m==WM_PAINT){
        const wchar_t* ph=FlatEditPlaceholder(h);
        wchar_t raw[512]={0}; GetWindowTextW(h,raw,512);
        bool focused=(GetPropW(h,L"CFFlatFocus")!=nullptr);
        RECT wr; GetWindowRect(h,&wr);
        int w=wr.right-wr.left, ht=wr.bottom-wr.top;
        PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
        HDC mem=CreateCompatibleDC(dc);
        if(mem){
            HBITMAP bm=CreateCompatibleBitmap(dc,w,ht);
            if(bm){
                HBITMAP oldbm=(HBITMAP)SelectObject(mem,bm);
                RECT rc{0,0,w,ht};
                HBRUSH bg=CreateSolidBrush(ThemeCol().listBg);
                FillRect(mem,&rc,bg); DeleteObject(bg);
                RECT trc=rc; trc.left+=qcTextInset(h); trc.right-=DPI(2);
                SetBkMode(mem,OPAQUE);
                SetBkColor(mem,ThemeCol().listBg);
                HFONT of=(HFONT)SelectObject(mem,UiFont());
                if(ph && raw[0]==0 && !focused){
                    // Xftp 规格：占位灰字 #7A7A7A。
                    SetTextColor(mem,RGB(0x7A,0x7A,0x7A));
                    DrawTextW(mem,ph,-1,&trc,
                        DT_SINGLELINE|DT_VCENTER|DT_LEFT|DT_NOPREFIX);
                }else if(raw[0]!=0){
                    int ss=0,se=0;
                    SendMessageW(h,EM_GETSEL,(WPARAM)&ss,(LPARAM)&se);
                    const bool pwd=(GetWindowLongPtrW(h,GWL_STYLE)&ES_PASSWORD)!=0;
                    // Xftp 密码框是等距圆点：用固定等宽单元格画，不再按真实
                    // 字符宽度（否则 i/w 宽度不同导致间距忽大忽小）。caret 的
                    // x 在 QcCenterCaret 里同样按等宽覆盖，保证点末尾能对齐。
                    // 选区按 EM_GETSEL 画高亮——完全自绘下 EDIT 自己的选区
                    // 背景不会显示，用户会觉得「无法选中内容」。
                    // 失焦时正文用占位灰 #7A7A7A（Xftp 观感：未激活更淡）。
                    int cellW=pwd?qcDotCellW(h):0;
                    int x=trc.left;
                    COLORREF selBg=GetSysColor(COLOR_HIGHLIGHT);
                    COLORREF selFg=GetSysColor(COLOR_HIGHLIGHTTEXT);
                    COLORREF idleCol=RGB(0x7A,0x7A,0x7A);
                    COLORREF textCol=focused?ThemeCol().text:idleCol;
                    for(size_t i=0,n=wcslen(raw); i<n; ++i){
                        int cw;
                        if(pwd) cw=cellW;
                        else { SIZE sz{}; GetTextExtentPoint32W(mem,&raw[i],1,&sz);
                               cw=sz.cx>0?sz.cx:1; }
                        bool inSel=((int)i>=ss && (int)i<se);
                        RECT cell{x,0,x+cw,ht};
                        if(inSel){
                            HBRUSH sb=CreateSolidBrush(selBg);
                            FillRect(mem,&cell,sb); DeleteObject(sb);
                        }
                        SetBkMode(mem,OPAQUE);
                        SetBkColor(mem,inSel?selBg:ThemeCol().listBg);
                        if(pwd){
                            COLORREF dot=inSel?selFg:textCol;
                            int rad=DPI(2);
                            int cx=x+(cw-rad*2)/2, cy=ht/2;
                            if(cx<x) cx=x;
                            HPEN pen=CreatePen(PS_SOLID,1,dot);
                            HBRUSH br=CreateSolidBrush(dot);
                            HPEN op=(HPEN)SelectObject(mem,pen);
                            HBRUSH ob=(HBRUSH)SelectObject(mem,br);
                            Ellipse(mem,cx,cy-rad,cx+rad*2,cy+rad);
                            SelectObject(mem,op); SelectObject(mem,ob);
                            DeleteObject(pen); DeleteObject(br);
                        }else{
                            SetTextColor(mem,inSel?selFg:textCol);
                            DrawTextW(mem,&raw[i],1,&cell,
                                DT_SINGLELINE|DT_VCENTER|DT_LEFT|DT_NOPREFIX);
                        }
                        x+=cw;
                    }
                }
                SelectObject(mem,of);
                BitBlt(dc,0,0,w,ht,mem,0,0,SRCCOPY);
                SelectObject(mem,oldbm); DeleteObject(bm);
            }
            DeleteDC(mem);
        }
        EndPaint(h,&ps);
        return 0;
    }
    // 地址栏路径框：让 EDIT 正常画文字，再在左端叠加 Windows 系统文件夹小图标、
    // 右端叠加内嵌 ▼——与 Xftp 地址栏一致。
    // 注意：EM_SETMARGINS 在控件创建时设置会被 EDIT 后续内部消息重置回 (1,2)，
    // 导致文字从 x=1 开始画、压住左端文件夹图标。每次 WM_PAINT 前强制重设，
    // 保证左右 margin 始终为文字让出空间。
    if((h==g_locPath||h==g_remPath) && m==WM_PAINT){
        DWORD curM=SendMessageW(h,EM_GETMARGINS,0,0);
        if(LOWORD(curM)!=DPI(24) || HIWORD(curM)!=DPI(20))
            SendMessageW(h,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,
                         MAKELPARAM(DPI(24),DPI(20)));
        LRESULT r=DefSubclassProc(h,m,wp,lp);
        HDC dc=GetDC(h);
        if(dc && g_paneImg){
            RECT rc; GetClientRect(h,&rc);
            int ics=DPI(16);
            int ix=DPI(4), iy=(rc.bottom-rc.top-ics)/2;
            ImageList_Draw(g_paneImg, g_dirIconIdx, dc, ix, iy, ILD_TRANSPARENT);
            // 右端内嵌下拉 ▼：直接画在 EDIT 上，不依赖 BS_OWNERDRAW 按钮的
            // WM_DRAWITEM（那个按钮区的 ▼ 在部分状态下面画不出来）。这样无论
            // 输入框聚焦/失焦/选中，▼ 都稳定可见。
            int aw=DPI(7), ah=DPI(4);
            int dx=rc.right-DPI(14), dy=(rc.bottom-rc.top-ah)/2-DPI(1);
            HBRUSH b=CreateSolidBrush(RGB(90,96,106));
            HGDIOBJ op=SelectObject(dc,b);
            POINT tri[3]={{dx,dy},{dx+aw,dy},{dx+aw/2,dy+ah}};
            Polygon(dc,tri,3);
            SelectObject(dc,op); DeleteObject(b);
        }
        if(dc) ReleaseDC(h,dc);
        return r;
    }
    if(m==WM_NCPAINT){
        HDC dc=GetWindowDC(h);
        if(dc){
            bool focused=(GetPropW(h,L"CFFlatFocus")!=nullptr);
            DrawFlatEditBorder(h,dc,focused);
            ReleaseDC(h,dc);
        }
        // 不调用默认，避免覆盖我们的边框；无滚动条，安全
        return 0;
    }
    if(m==WM_SETFOCUS||m==WM_KILLFOCUS){
        if(m==WM_SETFOCUS) SetPropW(h,L"CFFlatFocus",(HANDLE)1);
        else RemovePropW(h,L"CFFlatFocus");
        LRESULT r=DefSubclassProc(h,m,wp,lp);
        SendMessageW(h,WM_NCPAINT,0,0);
        QcForceRepaint(h);
        return r;
    }
    if(m==WM_LBUTTONDOWN||m==WM_LBUTTONUP||m==WM_LBUTTONDBLCLK||
       m==WM_RBUTTONDOWN||m==WM_RBUTTONUP||m==WM_MBUTTONDOWN||m==WM_MBUTTONUP){
        // EDIT 在鼠标点击时会自行按默认基线画一遍选中文字，与我们的自绘
        // 垂直位置不同 → 重影。先让它处理选择/光标，再整窗强制重绘覆盖。
        LRESULT r=DefSubclassProc(h,m,wp,lp);
        QcForceRepaint(h);
        return r;
    }
    if(m==WM_MOUSEMOVE){
        bool wasHover=(GetPropW(h,L"CFFlatHover")!=nullptr);
        if(!wasHover){
            SetPropW(h,L"CFFlatHover",(HANDLE)1);
            TRACKMOUSEEVENT tme{sizeof(tme),TME_LEAVE,h,0};
            TrackMouseEvent(&tme);
            SendMessageW(h,WM_NCPAINT,0,0);
        }
        LRESULT r=DefSubclassProc(h,m,wp,lp);
        // 按住鼠标拖选文字时同样会触发 EDIT 默认绘制。
        if(wp&(MK_LBUTTON|MK_RBUTTON|MK_MBUTTON)) QcForceRepaint(h);
        return r;
    }
    if(m==WM_MOUSELEAVE){
        RemovePropW(h,L"CFFlatHover");
        SendMessageW(h,WM_NCPAINT,0,0);
        return 0;
    }
    if(qc && m==WM_KEYDOWN && wp==VK_RETURN){
        // Xftp：快速连接框输入完 IP/账号/密码后按回车即连接。
        // 单行 EDIT 收到 VK_RETURN 不会向父窗口发命令（无默认按钮），
        // 这里显式投递 IDC_QC_CONNECT，让三个输入框回车都能触发。
        PostMessageW(GetParent(h),WM_COMMAND,MAKEWPARAM(IDC_QC_CONNECT,0),0);
        return 0;   // 吞掉回车，避免 EDIT 发出系统提示音
    }
    if(m==WM_CHAR||m==WM_KEYDOWN||m==WM_KEYUP||m==WM_SETTEXT||
       m==WM_PASTE||m==WM_CUT||m==WM_UNDO||m==WM_CLEAR){
        // 先让 EDIT 更新内部缓冲，再整窗立即重绘，避免只刷新局部造成残影。
        LRESULT r=DefSubclassProc(h,m,wp,lp);
        QcForceRepaint(h);
        return r;
    }
    return DefSubclassProc(h,m,wp,lp);
}

// G-06: log-page right-click context menu (Clear / Save As...). The RichEdit has
// no menu of its own here; we subclass it and show a small custom menu.
enum { IDM_LOGCLEAR=501, IDM_LOGSAVE=502 };
enum { IDM_LOGTOGGLE2=503, IDM_LOGCOPY=504, IDM_LOGSELALL=505 };   // Xftp 日志右键
static void logSaveAs(HWND parent);
static LRESULT CALLBACK LogEdgeProc(HWND h,UINT m,WPARAM wp,LPARAM lp,
                                    UINT_PTR idSub,DWORD_PTR ref){
    (void)idSub;(void)ref;
    if(m==WM_RBUTTONUP || m==WM_CONTEXTMENU){
        POINT pt;
        if(m==WM_CONTEXTMENU){
            pt.x=(short)LOWORD(lp); pt.y=(short)HIWORD(lp);
            if(pt.x==-1&&pt.y==-1){ GetCursorPos(&pt); }
        } else { GetCursorPos(&pt); }
        // Xftp 资源 369/532：切换日志窗口 | 复制/清除/全选
        HMENU menu=CreatePopupMenu();
        AppendMenuW(menu,MF_STRING,IDM_LOGTOGGLE2,W(S_CTX_LOGTOGGLE).c_str());
        AppendMenuA(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING,IDM_LOGCOPY,W(S_COPY).c_str());
        AppendMenuW(menu,MF_STRING,IDM_LOGCLEAR,utf8ToWide(std::string(g_lang==LANG_ZH?"清除(&R)":"Clea&r")).c_str());
        AppendMenuW(menu,MF_STRING,IDM_LOGSELALL,W(S_SELECTALL).c_str());
        AppendMenuA(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING,IDM_LOGSAVE,utf8ToWide(std::string(g_lang==LANG_ZH?"另存为...":"Save As...")).c_str());
        UINT cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,h,nullptr);
        DestroyMenu(menu);
        if(cmd==IDM_LOGCLEAR){ SetWindowTextW(h,L""); logLine("Log cleared"); }
        else if(cmd==IDM_LOGSAVE){ logSaveAs(g_mainHwnd); }
        else if(cmd==IDM_LOGCOPY){ SendMessageW(h,EM_SETSEL,0,-1); SendMessageW(h,WM_COPY,0,0); }
        else if(cmd==IDM_LOGSELALL){ SendMessageW(h,EM_SETSEL,0,-1); }
        else if(cmd==IDM_LOGTOGGLE2){ /* 切换日志窗口：交由主窗口处理 */ }
        return 0;
    }
    return DefSubclassProc(h,m,wp,lp);
}
// G-06: export the log page to a .log file chosen by the user.
static void logSaveAs(HWND parent){
    wchar_t file[MAX_PATH]={0};
    OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=parent;
    ofn.lpstrFilter=L"Log Files (*.log)\0*.log\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile=file; ofn.nMaxFile=MAX_PATH;
    ofn.lpstrDefExt=L"log"; ofn.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
    if(!GetSaveFileNameW(&ofn)) return;
    int len=GetWindowTextLengthW(g_log);
    std::wstring txt(len,0);
    if(len>0) GetWindowTextW(g_log,&txt[0],len+1);
    FILE* f=nullptr; errno_t e=_wfopen_s(&f,file,L"wb");
    if(f){ fwrite(txt.data(),sizeof(wchar_t),txt.size(),f); fclose(f);
        logLine("Log saved: "+wideToUtf8(file)); }
    else logLine("Log save failed",LOG_ERROR);
}
// 工具栏竖分隔线：浅灰 1px 竖线
// ---- L-04: bottom-tab management helpers (content IDs 0=queue,1=log) ----
static int botVisibleCount(){ int n=0; for(int i=0;i<2;i++) if(g_botTabOn[i]) n++; return n; }
// content ID -> display position (index in g_botTabOrder among visible), or -1
static int botContentToDisp(int c){
    if(c<0||c>=2||!g_botTabOn[c]) return -1;
    int d=0; for(int i=0;i<2;i++){ if(!g_botTabOn[g_botTabOrder[i]]) continue; if(g_botTabOrder[i]==c) return d; d++; }
    return -1;
}
// display position -> content ID (among visible), or -1
static int botDispToContent(int d){
    int c=0; for(int i=0;i<2;i++){ if(!g_botTabOn[g_botTabOrder[i]]) continue; if(c==d) return g_botTabOrder[i]; c++; }
    return -1;
}
// Rebuild the TCM items to mirror g_botTabOrder/g_botTabOn, restore selection
// to the current g_botPage content, and show/hide the matching child page.
static void botSyncTabs(HWND h){
    // Remove all items, then re-insert in current visible order.
    while((int)SendMessageW(h,TCM_GETITEMCOUNT,0,0)>0) SendMessageW(h,TCM_DELETEITEM,0,0);
    int d=0;
    for(int i=0;i<2;i++){
        int c=g_botTabOrder[i];
        if(!g_botTabOn[c]) continue;
        TCITEMW ti{}; ti.mask=TCIF_TEXT;
        std::wstring t=(c==0)?W(S_TAB_TRANSFER):W(S_TAB_LOG);
        ti.pszText=(LPWSTR)t.c_str();
        SendMessageW(h,TCM_INSERTITEMW,d,(LPARAM)&ti);
        d++;
    }
    int cur=botContentToDisp(g_botPage);
    if(cur<0) cur=0;
    SendMessageW(h,TCM_SETCURSEL,cur,0);
    g_botPage=botDispToContent(cur);
    ShowWindow(g_queue, g_botPage==0?SW_SHOW:SW_HIDE);
    if (g_qHeader) ShowWindow(g_qHeader, g_botPage==0?SW_SHOW:SW_HIDE);
    ShowWindow(g_log,  g_botPage==1?SW_SHOW:SW_HIDE);
    InvalidateRect(h,nullptr,TRUE);
}
// Compute each visible tab's rect (same math as WM_PAINT) for hit-testing.
static int botTabRects(HWND h, RECT* out, int maxn){
    HDC dc=GetDC(h); HFONT f=UiFont(); HGDIOBJ old=SelectObject(dc,f);
    int n=(int)SendMessageW(h,TCM_GETITEMCOUNT,0,0);
    if(n>maxn) n=maxn;
    int x=DPI(4);
    for(int i=0;i<n;i++){
        wchar_t txt[64]; TCITEMW ti{}; ti.mask=TCIF_TEXT;
        ti.pszText=txt; ti.cchTextMax=64;
        SendMessageW(h,TCM_GETITEMW,i,(LPARAM)&ti);
        SIZE sz; GetTextExtentPoint32W(dc,txt,(int)wcslen(txt),&sz);
        // Xftp 底部标签宽度 = 文字宽 + 左右各 8px 内边距（实测「传输」标签 37px）
        int tw=sz.cx+DPI(16);
        out[i]={x,0,x+tw,DPI(32)};
        x+=tw;
    }
    SelectObject(dc,old); ReleaseDC(h,dc);
    return n;
}
// Hit-test a client point: returns content ID (or -1) and whether it hit ×.
static int botHitTest(HWND h, POINT pt, bool* onClose){
    RECT r[2]; int n=botTabRects(h,r,2);
    for(int i=0;i<n;i++){
        if(pt.x>=r[i].left && pt.x<r[i].right && pt.y>=r[i].top && pt.y<r[i].bottom){
            int c=botDispToContent(i);
            // Xftp 底部标签没有关闭 ×，因此不存在「点 × 关标签」的热区。
            if(onClose) *onClose=false;
            return c;
        }
    }
    return -1;
}
// Close a tab (hide its page). Keeps at least one tab open.
static void botCloseTab(HWND h, int content){
    if(content<0||content>=2||!g_botTabOn[content]) return;
    if(botVisibleCount()<=1) return;              // never close the last tab
    g_botTabOn[content]=false;
    if(g_botPage==content){
        // Switch to the other visible content.
        for(int i=0;i<2;i++) if(g_botTabOn[i]){ g_botPage=i; break; }
    }
    botSyncTabs(h);
}
// Re-open a previously closed tab.
static void botRestoreTab(HWND h, int content){
    if(content<0||content>=2||g_botTabOn[content]) return;
    g_botTabOn[content]=true;
    g_botPage=content;
    botSyncTabs(h);
}
// Move a tab to a new display slot (drag reorder).
static void botMoveTab(HWND h, int fromContent, int toContent){
    if(fromContent==toContent) return;
    int fd=botContentToDisp(fromContent), td=botContentToDisp(toContent);
    if(fd<0||td<0) return;
    int tmp=g_botTabOrder[fd]; g_botTabOrder[fd]=g_botTabOrder[td]; g_botTabOrder[td]=tmp;
    botSyncTabs(h);
}
// ---- 队列列头自绘带：拖拽分隔线调列宽 ------------------------------------
// 队列用的是 Xftp 1:1 的自绘色带（原生表头被 LVS_NOCOLUMNHEADER 去掉），色带本身
// 是个 SS_OWNERDRAW 的 STATIC：它和父标签控件对鼠标命中都返回 HTTRANSPARENT，
// 真实鼠标消息会一路穿透到主窗口。所以色带在 QueueHdrSubProc 里自己认领命中
// （WM_NCHITTEST → HTCLIENT），命中/拖拽逻辑统一放这里，用屏幕坐标判断。
static int g_qhDragCol=-1, g_qhDragX=0, g_qhDragW=0;
static int queueScrollX(){
    SCROLLINFO si{}; si.cbSize=sizeof(si); si.fMask=SIF_POS;
    return GetScrollInfo(g_queue,SB_HORZ,&si)?(int)si.nPos:0;
}
// 鼠标 x（色带客户区坐标）落在哪一列的右缘分隔线上；不在附近返回 -1。
static int qHeaderDividerAt(int x){
    int acc=-queueScrollX();
    for(int i=0;i<g_colWCount[CLW_QUEUE];++i){
        LVCOLUMNW col{}; col.mask=LVCF_WIDTH;
        if(!ListView_GetColumn(g_queue,i,&col)) break;
        acc+=col.cx;
        if(abs(x-acc)<=DPI(6)) return i;
    }
    return -1;
}
// 色带上的鼠标处理：悬停分隔线换左右箭头、按住开始拖拽、移动调宽、抬起收尾。
// 返回 true 表示这条消息已被色带消费（调用方直接返回，不再走控件默认行为）。
// 位置取自消息坐标（换成屏幕坐标后与色带矩形比较）；WM_SETCURSOR 不带坐标，取光标位置。
static bool qHeaderMouse(HWND h, UINT m, LPARAM lp){
    if(!g_qHeader || !IsWindowVisible(g_qHeader)) return false;
    // 拖拽中光标即使移出色带也保持左右箭头（原生表头行为），否则拖进列表区会闪回箭头。
    if(m==WM_SETCURSOR && g_qhDragCol>=0){ SetCursor(LoadCursorW(nullptr,IDC_SIZEWE)); return true; }
    RECT br; GetWindowRect(g_qHeader,&br);
    POINT pt;
    if(m==WM_SETCURSOR) GetCursorPos(&pt);
    else { pt.x=(short)LOWORD(lp); pt.y=(short)HIWORD(lp); ClientToScreen(h,&pt); }
    if(m==WM_SETCURSOR || m==WM_LBUTTONDOWN){
        if(!PtInRect(&br,pt)) return false;
        int x=pt.x-br.left;
        int col=qHeaderDividerAt(x);
        if(col<0) return false;
        if(m==WM_SETCURSOR){ SetCursor(LoadCursorW(nullptr,IDC_SIZEWE)); return true; }
        LVCOLUMNW c{}; c.mask=LVCF_WIDTH;
        if(!ListView_GetColumn(g_queue,col,&c)) return false;
        g_qhDragCol=col; g_qhDragX=x; g_qhDragW=c.cx;
        SetCapture(h);
        return true;
    }
    if(g_qhDragCol<0) return false;
    int x=pt.x-br.left;
    if(m==WM_MOUSEMOVE){
        int nw=g_qhDragW+(x-g_qhDragX); if(nw<DPI(24)) nw=DPI(24);
        ListView_SetColumnWidth(g_queue,g_qhDragCol,nw);
        InvalidateRect(g_qHeader,nullptr,TRUE);
        return true;
    }
    if(m==WM_LBUTTONUP){
        LVCOLUMNW c{}; c.mask=LVCF_WIDTH;
        if(ListView_GetColumn(g_queue,g_qhDragCol,&c) && c.cx>0 && g_qhDragCol<12)
            g_colW[CLW_QUEUE][g_qhDragCol]=c.cx;
        g_qhDragCol=-1;
        if(GetCapture()==h) ReleaseCapture();
        saveAppSettings();      // 列宽持久化（原生表头已隐藏，HDN_ENDTRACK 不会来）
        InvalidateRect(g_qHeader,nullptr,TRUE);
        return true;
    }
    return false;
}
static LRESULT CALLBACK QueueHdrSubProc(HWND h,UINT m,WPARAM wp,LPARAM lp,
                                        UINT_PTR idSub, DWORD_PTR ref){
    (void)idSub;(void)ref;
    // 实测（cf_hit3）：色带（SS_OWNERDRAW STATIC）与它的父标签控件在该点都返回
    // HTTRANSPARENT(-1)，真实鼠标的命中测试会一路穿透到主窗口，色带和标签控件都
    // 收不到任何鼠标消息。必须由色带自己认领命中，列宽拖拽在真实鼠标下才有效。
    if(m==WM_NCHITTEST) return HTCLIENT;
    if(m==WM_SETCURSOR || m==WM_LBUTTONDOWN || m==WM_MOUSEMOVE || m==WM_LBUTTONUP){
        if(qHeaderMouse(h,m,lp)) return m==WM_SETCURSOR ? TRUE : 0;
    }
    if(m==WM_CAPTURECHANGED) g_qhDragCol=-1;
    return DefSubclassProc(h,m,wp,lp);
}
// 列表横向滚动/尺寸变化后，自绘色带要跟着重画，否则列头与列错位。
static LRESULT CALLBACK QueueListSubProc(HWND h,UINT m,WPARAM wp,LPARAM lp,
                                         UINT_PTR idSub, DWORD_PTR ref){
    (void)idSub;(void)ref;
    LRESULT r=DefSubclassProc(h,m,wp,lp);
    if(m==WM_HSCROLL || m==WM_SIZE || m==WM_MOUSEWHEEL)
        if(g_qHeader) InvalidateRect(g_qHeader,nullptr,TRUE);
    return r;
}
// 底部标签：Xftp 风格整体接管绘制。选中项蓝底白字，未选中浅灰底深字。
static LRESULT CALLBACK TabSubProc(HWND h,UINT m,WPARAM wp,LPARAM lp,
                                   UINT_PTR idSub, DWORD_PTR ref){
    (void)idSub;(void)ref;
    // 队列列头色带是 STATIC，真实鼠标消息可能落到标签控件上（见 qHeaderMouse 注释）：
    // 命中色带分隔线时走同一套拖拽逻辑；不在色带上则不影响标签的点击/拖拽。
    if(m==WM_SETCURSOR || m==WM_LBUTTONDOWN || m==WM_MOUSEMOVE || m==WM_LBUTTONUP){
        if(qHeaderMouse(h,m,lp)) return m==WM_SETCURSOR ? TRUE : 0;
    }
    if(m==WM_CAPTURECHANGED) g_qhDragCol=-1;
    if(m==WM_DRAWITEM && g_qHeader && ((DRAWITEMSTRUCT*)lp)->hwndItem==g_qHeader){
        // 队列列头：#E5E8EF 底、#D3DCE6 下边线、列间 1px 竖线（th.qHeaderSep）。
        DRAWITEMSTRUCT* ds=(DRAWITEMSTRUCT*)lp;
        HDC dc=ds->hDC; RECT rc=ds->rcItem;
        const ThemePal& th=ThemeCol();
        HBRUSH b=CreateSolidBrush(th.qHeader); FillRect(dc,&rc,b); DeleteObject(b);
        int x=rc.left-queueScrollX();     // 色带跟随列表的横向滚动
        for(int i=0;i<g_colWCount[CLW_QUEUE];++i){
            LVCOLUMNW col{}; col.mask=LVCF_WIDTH|LVCF_TEXT;
            wchar_t buf[64]{0}; col.pszText=buf; col.cchTextMax=64;
            if(!ListView_GetColumn(g_queue,i,&col)) break;
            int w=col.cx;
            if(i>0){
                // Xftp 列头有清晰的列间竖线并贯穿整条色带；原先用的 #E5E5E5 与底色
                // #E5E8EF 几乎同色，看不出分隔线，也就没法知道哪里可以拖。
                RECT sep{x-1,rc.top,x,rc.bottom-1};
                HBRUSH sb=CreateSolidBrush(th.qHeaderSep);
                FillRect(dc,&sep,sb); DeleteObject(sb);
            }
            RECT tr{x+DPI(6),rc.top,x+w,rc.bottom};
            SetBkMode(dc,TRANSPARENT); SetTextColor(dc,th.text);
            HFONT of=(HFONT)SelectObject(dc,TabFont());
            DrawTextW(dc,buf,-1,&tr,DT_SINGLELINE|DT_LEFT|DT_VCENTER|DT_NOPREFIX);
            SelectObject(dc,of);
            x+=w;
        }
        RECT line{rc.left,rc.bottom-1,rc.right,rc.bottom};
        HBRUSH lb=CreateSolidBrush(th.qHeaderLine); FillRect(dc,&line,lb); DeleteObject(lb);
        return TRUE;
    }
    if(m==WM_PAINT){
        // 必须走 BeginPaint/EndPaint：原实现用 GetDC + ValidateRect，DC 未附带
        // 无效区域裁剪，会把整片客户区（含子控件所在位置）刷成浅灰。配合
        // WS_CLIPCHILDREN 后 BeginPaint 的裁剪区自动排除子窗口，队列/日志才稳定可见。
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(h,&ps);
        if(dc){
            RECT rc; GetClientRect(h,&rc);
            const int stripH=DPI(32);            // Xftp 底部标签条 32px（spec §1.3）
            const ThemePal& th=ThemeCol();
            // Xftp 1:1 实测：选中标签 = 灰蓝底 RGB(144,151,156) + 白字，
            // 未选中标签 = 透明（浅灰底）+ 黑字，**没有关闭 ×**，
            // 标签条下方是 RGB(229,232,239) 的浅蓝灰面板底。
            const COLORREF botSelBg = RGB(144,151,156);
            const COLORREF botSelText = RGB(255,255,255);
            const COLORREF botPanelBg = RGB(229,232,239);
            // 1) 标签条下方：浅蓝灰面板底（Xftp 队列区背景）
            HBRUSH bg=CreateSolidBrush(g_theme==1?th.bg:botPanelBg);
            FillRect(dc,&rc,bg); DeleteObject(bg);
            // 2) 标签条本身：窗口底色 240 灰
            RECT strip{rc.left,rc.top,rc.right,stripH};
            HBRUSH sbr=CreateSolidBrush(th.bg);
            FillRect(dc,&strip,sbr); DeleteObject(sbr);
            // 3) 逐个绘制标签
            int cur=(int)SendMessageW(h,TCM_GETCURSEL,0,0);
            HFONT font=UiFont(); HGDIOBJ oldF=SelectObject(dc,font);
            RECT tr[2]; int nn=botTabRects(h,tr,2);
            for(int i=0;i<nn;i++){
                wchar_t txt[64]; TCITEMW ti{}; ti.mask=TCIF_TEXT;
                ti.pszText=txt; ti.cchTextMax=64;
                SendMessageW(h,TCM_GETITEMW,i,(LPARAM)&ti);
                RECT trc=tr[i];
                bool sel=(i==cur);
                HBRUSH b=CreateSolidBrush(sel?botSelBg:th.bg);
                FillRect(dc,&trc,b); DeleteObject(b);
                SetBkMode(dc,TRANSPARENT);
                SetTextColor(dc,sel?botSelText:th.tabText);
                // 不做右移留位、不画 ×（Xftp 底部标签没有关闭按钮）
                DrawTextW(dc,txt,-1,&trc,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_END_ELLIPSIS);
                // 未选中标签右侧 1px 分隔（Xftp 两个标签之间有一条浅灰竖线）
                if(!sel){ RECT sp{trc.right-1,DPI(3),trc.right,stripH-DPI(3)};
                    HBRUSH sb=CreateSolidBrush(th.sep); FillRect(dc,&sp,sb); DeleteObject(sb); }
                // 拖动指示：目标槽左侧画 2px 蓝竖线
                if(g_tabDragging && g_tabDragFrom>=0){
                    int targetDisp=botContentToDisp(g_tabDragFrom);
                    if(i==targetDisp){
                        HPEN ip=CreatePen(PS_SOLID,2,th.accent);
                        HGDIOBJ oip=SelectObject(dc,ip);
                        MoveToEx(dc,trc.left,1,nullptr); LineTo(dc,trc.left,stripH-1);
                        SelectObject(dc,oip); DeleteObject(ip);
                    }
                }
            }
            SelectObject(dc,oldF);
        }
        EndPaint(h,&ps);
        return 0;
    }
    if(m==WM_ERASEBKGND){
        HDC dc=(HDC)wp; RECT rc; GetClientRect(h,&rc);
        HBRUSH bg=CreateSolidBrush(ThemeCol().bg);
        FillRect(dc,&rc,bg); DeleteObject(bg);
        // Xftp 快速连接栏（spec §2.3）：整条底色 #FFFFFF，输入框同样白底、字段间无框。
        if(g_qcBandRect.bottom>g_qcBandRect.top){
            RECT qc=rc; IntersectRect(&qc,&qc,&g_qcBandRect);
            if(!IsRectEmpty(&qc)){
                HBRUSH wb=CreateSolidBrush(RGB(255,255,255));
                FillRect(dc,&qc,wb); DeleteObject(wb);
            }
        }
        // Xftp 地址栏底色带：一条贯穿的浅灰带，让地址栏与上方标签行、下方白色
        // 列表表头区分开（矩形由 layout_ui.inc 计算）。控件绘制在其上。
        if(g_addrBandRect.bottom>g_addrBandRect.top){
            IntersectRect(&rc,&rc,&g_addrBandRect);
            if(!IsRectEmpty(&rc)){
                HBRUSH ab=CreateSolidBrush(ThemeCol().addrBand);
                FillRect(dc,&rc,ab); DeleteObject(ab);
                // Xftp 地址栏上边框 1px #7A7A7A（spec §2.6，实测 y186）。
                RECT lr{g_addrBandRect.left,g_addrBandRect.top,
                        g_addrBandRect.right,g_addrBandRect.top+1};
                HBRUSH sb=CreateSolidBrush(RGB(0x7A,0x7A,0x7A));
                FillRect(dc,&lr,sb); DeleteObject(sb);
            }
        }
        return TRUE;
    }
    if(m==WM_LBUTTONDOWN){
        POINT pt{(short)LOWORD(lp),(short)HIWORD(lp)};
        bool onClose=false;
        int c=botHitTest(h,pt,&onClose);
        g_tabPressIdx=c; g_tabPressClose=onClose;
        g_tabArmed=(c>=0);
        g_tabDragging=false; g_tabDragFrom=-1;
        if(c>=0){ g_tabDragPt=pt; SetCapture(h); }
        InvalidateRect(h,nullptr,TRUE);
        return 0;
    }
    if(m==WM_MOUSEMOVE && g_tabArmed){
        POINT pt{(short)LOWORD(lp),(short)HIWORD(lp)};
        if(!g_tabDragging){
            int dx=pt.x-g_tabDragPt.x, dy=pt.y-g_tabDragPt.y;
            if(abs(dx)>kTabDragThresh || abs(dy)>kTabDragThresh){
                g_tabDragging=true; g_tabDragFrom=g_tabPressIdx;
                g_tabPressClose=false;   // drag overrides close intent
                SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));
            }
        }
        InvalidateRect(h,nullptr,TRUE);
        return 0;
    }
    if(m==WM_LBUTTONUP){
        POINT pt{(short)LOWORD(lp),(short)HIWORD(lp)};
        int c=botHitTest(h,pt,nullptr);
        if(g_tabDragging){
            // Reorder: drop on the tab under the cursor.
            if(c>=0 && g_tabDragFrom>=0 && c!=g_tabDragFrom) botMoveTab(h,g_tabDragFrom,c);
            g_tabDragging=false; g_tabDragFrom=-1;
        } else if(g_tabPressClose && g_tabPressIdx>=0){
            // Confirm the release is still on the same tab's × before closing.
            if(c==g_tabPressIdx) botCloseTab(h,g_tabPressIdx);
        } else if(g_tabPressIdx>=0){
            // Normal tab select.
            int d=botContentToDisp(g_tabPressIdx);
            if(d>=0){ SendMessageW(h,TCM_SETCURSEL,d,0);
                g_botPage=g_tabPressIdx;
                ShowWindow(g_queue,g_botPage==0?SW_SHOW:SW_HIDE);
                if (g_qHeader) ShowWindow(g_qHeader,g_botPage==0?SW_SHOW:SW_HIDE);
                ShowWindow(g_log,g_botPage==1?SW_SHOW:SW_HIDE);
                InvalidateRect(h,nullptr,TRUE);
            }
        }
        if(GetCapture()==h) ReleaseCapture();
        g_tabArmed=false; g_tabPressIdx=-1; g_tabPressClose=false;
        InvalidateRect(h,nullptr,TRUE);
        return 0;
    }
    if(m==WM_CAPTURECHANGED){
        g_tabArmed=false; g_tabDragging=false; g_tabDragFrom=-1;
        g_tabPressIdx=-1; g_tabPressClose=false;
        return 0;
    }
    if(m==WM_RBUTTONUP){
        // Context menu: restore a closed tab (queue / log).
        HMENU mm=CreatePopupMenu();
        int idx=0;
        for(int i=0;i<2;i++){
            if(!g_botTabOn[i]){
                std::wstring t=(i==0)?W(S_TAB_TRANSFER):W(S_TAB_LOG);
                AppendMenuW(mm,MF_STRING,100+i,t.c_str());
                idx++;
            }
        }
        if(idx>0){
            POINT pt{(short)LOWORD(lp),(short)HIWORD(lp)};
            ClientToScreen(h,&pt);
            int cmd=(int)TrackPopupMenu(mm,TPM_RETURNCMD|TPM_NONOTIFY,pt.x,pt.y,0,h,nullptr);
            if(cmd>=100&&cmd<102) botRestoreTab(h,cmd-100);
        } else {
            // Nothing closed: just notify the parent so it can show its menu.
            SendMessageW(GetParent(h),WM_COMMAND,MAKEWPARAM(ID_BOTTOM_TAB,0),(LPARAM)h);
        }
        DestroyMenu(mm);
        return 0;
    }
    return DefSubclassProc(h,m,wp,lp);
}

// 列表 1px 扁平自绘边框：在非客户区描一圈浅灰外框，替代厚重的 3D/静态边框。
// I-08: also starts an internal pane-to-pane drag (press + threshold move).
static void beginPaneDrag(HWND list);   // defined in dragdrop.inc
static void routePaneDrop(HWND hwnd,int srcPane,int dstPane,
                          const std::vector<std::string>& names); // defined in dragdrop.inc
static bool g_dragArmed=false;          // mouse pressed on a pane, drag not started yet
static POINT g_dragStart{0,0};          // client point where the press happened
static const int kDragThreshold=6;      // px of movement before a drag begins
static LRESULT CALLBACK ListEdgeProc(HWND h,UINT m,WPARAM wp,LPARAM lp,
                                     UINT_PTR idSub, DWORD_PTR ref){
    (void)idSub;(void)ref;
    // Xftp 悬停行：记录鼠标下的行，仅当行号变化时重绘（避免每帧刷新）。
    if(m==WM_MOUSEMOVE){
        // P-: the diagnostic unconditional InvalidateRect made every mouse move
        // repaint the entire table. Only invalidate when the hovered row changes.
        // 每次进入控件后请求一次 MOUSELEAVE，否则鼠标移出时悬停行不会复位。
        if(!g_listTracking){
            TRACKMOUSEEVENT tme{sizeof(tme),TME_LEAVE,h,0};
            if(TrackMouseEvent(&tme)) g_listTracking=true;
        }
        LVHITTESTINFO hi{}; hi.pt={ (short)LOWORD(lp), (short)HIWORD(lp) };
        ListView_SubItemHitTest(h,&hi);
        int row=(hi.iItem>=0)?hi.iItem:-1;
        int* pRow=(h==g_locList)?&g_locHoverRow:&g_remHoverRow;
        if(*pRow!=row){ *pRow=row; InvalidateRect(h,nullptr,FALSE); }
    }
    if(m==WM_MOUSELEAVE){
        g_listTracking=false;
        int* pRow=(h==g_locList)?&g_locHoverRow:&g_remHoverRow;
        if(*pRow!=-1){ *pRow=-1; InvalidateRect(h,nullptr,FALSE); }
    }
    // I-08: internal pane-to-pane drag detection (press + threshold move).
    if(m==WM_LBUTTONDOWN){
        g_dragArmed=true; g_dragStart.x=(short)LOWORD(lp); g_dragStart.y=(short)HIWORD(lp);
        dbgLine("ListEdge","LBTN down x="+std::to_string(g_dragStart.x)+" y="+std::to_string(g_dragStart.y));
    } else if(m==WM_MOUSEMOVE){
        static int _mv=0;
        if((_mv++%20)==0) dbgLine("ListEdge","MOVE armed="+std::to_string(g_dragArmed)+" x="+std::to_string((short)LOWORD(lp))+" y="+std::to_string((short)HIWORD(lp)));
        if(g_dragArmed){
            int dx=((short)LOWORD(lp))-g_dragStart.x, dy=((short)HIWORD(lp))-g_dragStart.y;
            if(abs(dx)>kDragThreshold || abs(dy)>kDragThreshold){
                g_dragArmed=false;
                ReleaseCapture();
                // Skip the virtual ".." entry and any label-edit in progress.
                dbgLine("ListEdge","move threshold dx="+std::to_string(dx)+" dy="+std::to_string(dy));
                beginPaneDrag(h);
                return 0;
            }
        }
    } else if(m==WM_LBUTTONUP){
        g_dragArmed=false;
        dbgLine("ListEdge","LBTN up");
    } else if(m==WM_CAPTURECHANGED){
        // ListView takes capture right after WM_LBUTTONDOWN, which delivers a
        // WM_CAPTURECHANGED before any meaningful move. Do not clear the armed
        // flag here: WM_LBUTTONUP is the authoritative end of a press-drag.
        dbgLine("ListEdge","capture changed");
    }
    if(m==WM_NCPAINT){
        LRESULT r=DefSubclassProc(h,m,wp,lp);
        HDC dc=GetWindowDC(h);
        if(dc){
            RECT rc; GetWindowRect(h,&rc);
            int w=rc.right-rc.left, ht=rc.bottom-rc.top;
            // 沿窗口外沿描 1px 浅灰框（用 rc 本地坐标）
            RECT edge{0,0,w,ht};
            HPEN pen=CreatePen(PS_SOLID,1,RGB(214,218,224));
            HGDIOBJ op=SelectObject(dc,pen);
            HBRUSH ob=(HBRUSH)SelectObject(dc,GetStockObject(NULL_BRUSH));
            Rectangle(dc,edge.left,edge.top,edge.right,edge.bottom);
            SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(pen);
            ReleaseDC(h,dc);
        }
        return r;
    }
    return DefSubclassProc(h,m,wp,lp);
}

static LRESULT CALLBACK SepProc(HWND h,UINT m,WPARAM wp,LPARAM lp,
                                UINT_PTR idSub, DWORD_PTR ref){
    (void)idSub;(void)ref;
    // 用 WM_PAINT 直接绘制，比 WM_ERASEBKGND 可靠（STATIC 不会稳定触发后者）。
    if(m==WM_PAINT){
        PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
        RECT rc; GetClientRect(h,&rc);
        // 顶部留一点、底部留一点，画一条明显的竖线
        RECT line{rc.left,rc.top+2,rc.right,rc.bottom-2};
        HBRUSH b=CreateSolidBrush(ThemeCol().sep);
        FillRect(dc,&line,b); DeleteObject(b);
        EndPaint(h,&ps);
        return 0;
    }
    if(m==WM_ERASEBKGND){
        HDC dc=(HDC)wp; RECT rc; GetClientRect(h,&rc);
        HBRUSH b=CreateSolidBrush(ThemeCol().sep);
        FillRect(dc,&rc,b); DeleteObject(b);
        return TRUE;
    }
    return DefSubclassProc(h,m,wp,lp);
}

static LRESULT CALLBACK SessTitleProc(HWND h,UINT m,WPARAM wp,LPARAM lp,
                                       UINT_PTR idSub, DWORD_PTR ref){
    (void)idSub;(void)ref;
    if(m==WM_ERASEBKGND){
        HDC dc=(HDC)wp; RECT rc; GetClientRect(h,&rc);
        const ThemePal& th=ThemeCol();
        // Xftp 1:1 实测：Session Manager 标题行底色 253，比窗口 240 灰略亮，
        // 与下方纯白搜索行之间是一条 1px 240 灰分隔线。
        HBRUSH hdrBg=CreateSolidBrush(g_theme==1?th.panelBg:RGB(253,253,253));
        FillRect(dc,&rc,hdrBg); DeleteObject(hdrBg);   // M-: no GDI brush leak
        HPEN pen=CreatePen(PS_SOLID,1,g_theme==1?th.sep:RGB(240,240,240));
        HGDIOBJ old=SelectObject(dc,pen);
        MoveToEx(dc,0,rc.bottom-1,nullptr); LineTo(dc,rc.right,rc.bottom-1);
        SelectObject(dc,old); DeleteObject(pen);
        // Xftp 标题行右端有两个小图标：图钉（pin）和关闭 ×（资源 04_tab_row_zoom
        // 中 y157..163 可见）。之前完全没有，右侧一片空白，是四处差异之一。
        if(g_theme!=1){
            COLORREF ic=RGB(70,70,70);
            HPEN ip=CreatePen(PS_SOLID,1,ic); HGDIOBJ oip=SelectObject(dc,ip);
            int cy=(rc.top+rc.bottom)/2;
            // × ：右侧 14px 处
            int xr=rc.right-DPI(12);
            MoveToEx(dc,xr-DPI(3),cy-DPI(3),nullptr); LineTo(dc,xr+DPI(3),cy+DPI(3));
            MoveToEx(dc,xr-DPI(3),cy+DPI(3),nullptr); LineTo(dc,xr+DPI(3),cy-DPI(3));
            // 图钉：一个竖杆 + 顶部小方头，位于 × 左侧
            int xp=xr-DPI(18);
            MoveToEx(dc,xp,cy-DPI(5),nullptr); LineTo(dc,xp,cy-DPI(1));
            MoveToEx(dc,xp-DPI(2),cy-DPI(5),nullptr); LineTo(dc,xp,cy-DPI(5));
            MoveToEx(dc,xp-DPI(2),cy-DPI(5),nullptr); LineTo(dc,xp-DPI(2),cy-DPI(2));
            MoveToEx(dc,xp-DPI(2),cy-DPI(2),nullptr); LineTo(dc,xp,cy-DPI(2));
            MoveToEx(dc,xp,cy-DPI(2),nullptr); LineTo(dc,xp,cy+DPI(4));
            SelectObject(dc,oip); DeleteObject(ip);
        }
        return TRUE;
    }
    if(m==WM_PAINT){
        // 静态控件默认把文字从左边开始画；Xftp 让 "Session Manager" 靠左但
        // 右侧留出图钉/× 的位置（约 26px），否则文字会压到这两个图标下面。
        PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
        if(dc){
            RECT rc; GetClientRect(h,&rc);
            HBRUSH bg=CreateSolidBrush(g_theme==1?ThemeCol().panelBg:RGB(253,253,253));
            FillRect(dc,&rc,bg); DeleteObject(bg);
            SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,ThemeCol().text);
            // 标题用 10px em 的 Tahoma（Xftp 实测墨迹 13px，比正文 11px 略窄），
            // 之前直接用正文 UiFont，墨迹 15px 偏大，和右下标签挤在一起。
            static HFONT titleFont=nullptr;
            int th=-DPI(10);
            if(titleFont && g_fontH!=0){ /* recreate on DPI change */ }
            if(!titleFont) titleFont=CreateFontW(th,0,0,0,FW_NORMAL,0,0,0,
                DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Tahoma");
            HGDIOBJ of=SelectObject(dc,titleFont);
            RECT tr=rc; tr.left+=DPI(4); tr.right-=DPI(28);
            DrawTextW(dc,L"Session Manager",-1,&tr,DT_SINGLELINE|DT_LEFT|DT_VCENTER|DT_NOPREFIX);
            if(of) SelectObject(dc,of);
            // 右端两个小图标：图钉 + 关闭 ×（Xftp 标题行 y157..163 实测）
            {
                COLORREF ic=(g_theme==1)?RGB(200,200,200):RGB(70,70,70);
                HPEN ip=CreatePen(PS_SOLID,1,ic); HGDIOBJ oip=SelectObject(dc,ip);
                int cy=(rc.top+rc.bottom)/2;
                int xr=rc.right-DPI(13);
                MoveToEx(dc,xr-DPI(3),cy-DPI(3),nullptr); LineTo(dc,xr+DPI(3),cy+DPI(3));
                MoveToEx(dc,xr-DPI(3),cy+DPI(3),nullptr); LineTo(dc,xr+DPI(3),cy-DPI(3));
                int xp=xr-DPI(19);
                MoveToEx(dc,xp,cy-DPI(5),nullptr); LineTo(dc,xp,cy+DPI(4));
                MoveToEx(dc,xp-DPI(2),cy-DPI(5),nullptr); LineTo(dc,xp+DPI(2),cy-DPI(5));
                MoveToEx(dc,xp-DPI(2),cy-DPI(3),nullptr); LineTo(dc,xp+DPI(2),cy-DPI(3));
                SelectObject(dc,oip); DeleteObject(ip);
            }
            // 底部 1px 分隔线（与下方纯白搜索行分界）
            HPEN pen=CreatePen(PS_SOLID,1,g_theme==1?ThemeCol().sep:RGB(240,240,240));
            HGDIOBJ old=SelectObject(dc,pen);
            MoveToEx(dc,0,rc.bottom-1,nullptr); LineTo(dc,rc.right,rc.bottom-1);
            SelectObject(dc,old); DeleteObject(pen);
        }
        EndPaint(h,&ps);
        return 0;
    }
    if(m==WM_CTLCOLORSTATIC){
        HDC dc=(HDC)wp;
        // 标题是正常字重的深色文字（30,30,30），不是灰色弱化文字。
        SetTextColor(dc,ThemeCol().text);
        // 静态控件用父窗口的 g_themeBrushBg（240 灰）铺底，会把 253 底色盖掉，
        // 必须在这里换成与标题行一致的 253 画刷（缓存，避免每帧新建 GDI 对象）。
        static HBRUSH sbLight=nullptr, sbDark=nullptr;
        if(g_theme==1){ if(!sbDark) sbDark=CreateSolidBrush(ThemeCol().panelBg); SetBkColor(dc,ThemeCol().panelBg); return (LRESULT)sbDark; }
        if(!sbLight) sbLight=CreateSolidBrush(RGB(253,253,253));
        SetBkColor(dc,RGB(253,253,253));
        return (LRESULT)sbLight;
    }
    return DefSubclassProc(h,m,wp,lp);
}

// Quick-connect primary button: same flat hover/press states as the address
// bar buttons, drawn blue like Xftp's emphasised action.
static LRESULT CALLBACK QcBtnProc(HWND h,UINT m,WPARAM wp,LPARAM lp,UINT_PTR idSub,DWORD_PTR ref){
    (void)idSub;(void)ref;
    int& st=g_addrState[h];
    switch(m){
        case WM_MOUSEMOVE:
            if(!(st&1)){ st|=1; InvalidateRect(h,nullptr,FALSE);
                TRACKMOUSEEVENT tme{sizeof(tme),TME_LEAVE,h,0}; TrackMouseEvent(&tme); }
            break;
        case WM_MOUSELEAVE: st=0; InvalidateRect(h,nullptr,FALSE); break;
        case WM_LBUTTONDOWN: st|=2; InvalidateRect(h,nullptr,FALSE); break;
        case WM_LBUTTONUP: st&=~2; InvalidateRect(h,nullptr,FALSE); break;
    }
    return DefSubclassProc(h,m,wp,lp);
}

static void DrawQcBtn(LPDRAWITEMSTRUCT ds){
    HDC dc=ds->hDC; RECT rc=ds->rcItem;
    int st=g_addrState.count(ds->hwndItem)?g_addrState[ds->hwndItem]:0;
    bool hover=(st&1)!=0, down=(st&2)!=0;
    COLORREF fill=down?RGB(20,82,153):(hover?RGB(45,110,200):RGB(33,118,214));
    HBRUSH bg=CreateSolidBrush(fill); FillRect(dc,&rc,bg); DeleteObject(bg);
    wchar_t txt[64]; GetWindowTextW(ds->hwndItem,txt,64);
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,RGB(255,255,255));
    RECT trc=rc; DrawTextW(dc,txt,-1,&trc,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
}
// S-09: tab bar support (defined in s09_tabs.inc, included after interact/dragdrop).
static HWND g_tabBar=nullptr;   // left-pane tab bar
HWND g_tabBarR=nullptr;         // right-pane tab bar (extern in s09_tabs.inc)
// Xftp 标签栏底部横线：左侧文件面板标签区为 4px #46A7ED，右侧为灰色 #A0A6AA。
// 分界点由 doLayout 写入（窗口客户区 x 坐标）。
static int g_tabRuleSplit=-1;
static int tabBarHeight();
static void tabBarCreate(HWND hwnd);
static void tabBarLayout(HWND hwnd,int y,int h,int x,int w,int which);
#include "layout_ui.inc"

// Compute "文件: N 文件夹: M" + total size for a directory listing, then paint it
// into the right status-bar segment. Mirrors Xftp's bottom-right statistics.
// L-08: write each status-bar segment independently with SB_SETTEXT so a
// transfer message in segment 0 never wipes the statistics in 1/2.
static void statusSet(int seg,const std::string& utf8){
    if(!g_status) return;
    std::wstring w=utf8ToWide(utf8);
    SendMessageW(g_status,SB_SETTEXTW,seg,(LPARAM)w.c_str());
}
static void updateStatus(HWND status,const std::string& left,
                         const std::vector<FileInfo>& items){
    statusSet(0,left);
    int nf=0,nd=0; unsigned long long tot=0;
    for(auto&it:items){ if(it.isDir) nd++; else { nf++; tot+=it.size; } }
    char b[200]; sprintf(b,"%s: %d  %s: %d",L(S_FILES),nf,L(S_FOLDERS),nd);
    statusSet(1,b);
    statusSet(2,fmtSize(tot));
    (void)status;
}

static std::string selectedName(HWND lv){
    int i=ListView_GetNextItem(lv,-1,LVNI_SELECTED);
    if(i<0) return "";
    return LvGetUtf8(lv,i,0);
}
// I-07: collect every selected row (order preserved) for batch operations.
static std::vector<std::string> selectedNames(HWND lv){
    std::vector<std::string> out;
    int i=-1;
    while((i=ListView_GetNextItem(lv,i,LVNI_SELECTED))>=0){
        std::string n=LvGetUtf8(lv,i,0);
        if(n=="..") continue;
        out.push_back(n);
    }
    return out;
}
// Join a remote directory with a file name, collapsing duplicate separators so
// "/" + "/name" yields "/name" instead of "//name".
static std::string remoteJoin(const std::string& dir,const std::string& name){
    std::string d=dir;
    while(d.size()>1 && (d.back()=='/'||d.back()=='\\')) d.pop_back();
    if(d.empty()) d="/";
    if(d.back()=='/') return d+name;
    return d+"/"+name;
}
// Register a new transfer task and add a row to the queue pane. Returns task id.
static int queueAdd(HWND hwnd,XferDir dir,const std::string& name,
                    const std::string& local,const std::string& remote,
                    unsigned long long total,int parentId,bool isDir,unsigned long long remoteMtime,
                    unsigned long long ownerTabId){
    XferTask t; t.id=g_nextTaskId++; t.name=name; t.local=local; t.remote=remote;
    t.dir=dir; t.state=XS_QUEUED; t.total=total; t.done=0; t.remoteMtime=remoteMtime;
    t.parentId=parentId; t.isDir=isDir;
    WaitForSingleObject(g_qMutex,INFINITE);
    if(parentId){ auto pt=g_tasks.find(parentId); if(pt!=g_tasks.end()){
        t.tabId=pt->second.tabId; t.indent=pt->second.indent+1;
        t.connGeneration=pt->second.connGeneration;
    }}
    // Pane-aware owner: the remote side of the transfer owns the task, never
    // implicitly "whatever tab happens to be focused".
    if(!t.tabId) t.tabId=ownerTabId ? ownerTabId : currentTabId();
    if(!t.connGeneration){
        for(auto& tp:g_tabs) if(tp->id==t.tabId){ t.connGeneration=tp->connGeneration; break; }
    }
    g_tasks[t.id]=t; g_order.push_back(t.id);
    // P-06: register this task against its parent's pending counter so parent
    // aggregation is O(1) instead of scanning the whole map. If a late child
    // reactivates a directory that had already been settled with its own
    // parent, restore each ancestor's outstanding-child count as well.
    if(parentId){
        auto pit=g_tasks.find(parentId);
        if(pit!=g_tasks.end()) pit->second.pendingChildren++;
        int cur=parentId;
        while(cur>0){
            auto qit=g_tasks.find(cur);
            if(qit==g_tasks.end()) break;
            XferTask& q=qit->second;
            bool wasTerminal=(q.state==XS_DONE || q.state==XS_ERROR);
            if(!wasTerminal) break;
            q.state=XS_ACTIVE; q.finishPosted=false;
            if(q.parentId>0 && q.parentSettledGeneration==q.generation){
                q.parentSettledGeneration=-1;
                auto gp=g_tasks.find(q.parentId);
                if(gp!=g_tasks.end()) gp->second.pendingChildren++;
                cur=q.parentId;
            } else break;
        }
    }
    ReleaseMutex(g_qMutex);
    // add row (7 columns per Xftp 8 original: name/status/progress/size/local/dir/remote)
    // T-14: child rows of a directory transfer are indented by nesting depth.
    int row=LvInsertUtf8(g_queue,name,(LPARAM)t.id,t.indent);
    LvSetUtf8(g_queue,row,QCOL_STATUS,dirText(dir));
    LvSetUtf8(g_queue,row,QCOL_PROGRESS,fmtPct(t));
    LvSetUtf8(g_queue,row,QCOL_SIZE,fmtSize(total));
    LvSetUtf8(g_queue,row,QCOL_LOCAL,local);
    LvSetUtf8(g_queue,row,QCOL_DIR,dir==XD_UP?"<--":"-->");
    LvSetUtf8(g_queue,row,QCOL_REMOTE,remote);
    t.queueRow=row;
    WaitForSingleObject(g_qMutex,INFINITE); g_tasks[t.id]=t; ReleaseMutex(g_qMutex);
    dbgLine("queueAdd", "done tid="+std::to_string(t.id)+" row="+std::to_string(row)+" indent="+std::to_string(t.indent)+" dir="+std::to_string((int)t.isDir));
    return t.id;
}
// Update the Progress sub-item with a text progress bar. Caller must already hold g_qMutex.
static void updateTaskRow(int id){
    auto it=g_tasks.find(id); if(it==g_tasks.end()) return;
    XferTask& t=it->second; int row=t.queueRow; if(row<0) return;
    const char* st=t.state==XS_DONE?L(S_QSTATE_DONE):(t.state==XS_ERROR?L(S_QSTATE_ERROR):
                   (t.state==XS_ACTIVE?L(S_QSTATE_ACTIVE):L(S_QSTATE_QUEUED)));
    char sb[160];
    if(t.isDir && t.state!=XS_DONE && t.state!=XS_ERROR)
        sprintf(sb,"%s  %d item(s) remaining",st,t.pendingChildren);
    else
        sprintf(sb,"%s  %s / %s",st,fmtSize(t.done).c_str(),t.total?fmtSize(t.total).c_str():"?");
    LvSetUtf8(g_queue,row,3,sb);
    LvSetUtf8(g_queue,row,2,fmtPct(t));
    LvSetUtf8(g_queue,row,QCOL_REASON,t.reason);
    queueUpdateBar(id);
}
// Called with g_qMutex held. A directory can finish only once its scan has
// posted every child and all direct children have reached a terminal state.
static void maybeFinishDirectoryTask(int pid,int generation){
    int guard=0;
    bool first=true;
    while(pid>0 && guard++<128){
        auto pit=g_tasks.find(pid); if(pit==g_tasks.end()) return;
        // generation identifies the attempt that triggered this aggregation;
        // ancestors intentionally have independent attempt counters.
        if(first && generation && pit->second.generation!=generation) return;
        first=false;
        if(!pit->second.isDir || !pit->second.scanDone || pit->second.pendingScans>0 ||
           pit->second.pendingChildren>0) return;
        XferState final=pit->second.aggregateError?XS_ERROR:XS_DONE;
        if(pit->second.state!=final || !pit->second.finishPosted){
            pit->second.state=final;
            if(final==XS_DONE) pit->second.done=pit->second.total?pit->second.total:pit->second.done;
            pit->second.finishPosted=true;
            updateTaskRow(pid);
            // UI-side completion effects (sound/open-with/autorun) are driven
            // by the same QSTATE path as ordinary tasks.
            QStateMsg* qm=new QStateMsg{pid,final,true,pit->second.generation};
            if(!PostMessage(g_mainHwnd,WM_APP_QSTATE,0,(LPARAM)qm)) delete qm;
        }
        int next=pit->second.parentId;
        if(next && pit->second.parentSettledGeneration!=pit->second.generation){
            pit->second.parentSettledGeneration=pit->second.generation;
            auto par=g_tasks.find(next);
            if(par!=g_tasks.end()){
                if(final==XS_ERROR) par->second.aggregateError=true;
                if(par->second.pendingChildren>0) par->second.pendingChildren--;
            }
        }
        pid=next;
    }
}
static void queueUpdateBar(int taskId){
    auto it=g_tasks.find(taskId);
    if(it==g_tasks.end()) return;
    XferTask& t=it->second;
    int row=t.queueRow; if(row<0) return;
    // 进度列只显示百分比（无进度时显示状态词），不再画 [####....] 文本条。
    LvSetUtf8(g_queue,row,QCOL_PROGRESS,fmtPct(t));
}
// I-07: recursively upload a local directory tree to the remote side.
// For every subdirectory we enqueue WC_MKDIR (remote), and for every file
// WC_UPLOAD with the relative path preserved, so the remote tree mirrors local.
static int enqueueDirUpload(HWND hwnd,const std::string& localDir,const std::string& remoteDir,int parentId=0,int port=0){
    // Pane-aware: 0 means "use the active tab's legacy port".
    const int uport=port?port:g_port;
    // T-14: directory transfer tree. parentId is the id of the enclosing
    // directory task (0 at the top of a directory upload). A subdirectory is
    // represented by its own parent task row; files hang off it via parentId.
    int queued=0;
    std::wstring wdir=utf8ToWide(localDir), pat=wdir+L"\\*";
    WIN32_FIND_DATAW fd; HANDLE h=FindFirstFileW(pat.c_str(),&fd);
    if(h==INVALID_HANDLE_VALUE){
        if(parentId>0){
            WaitForSingleObject(g_qMutex,INFINITE);
            auto pit=g_tasks.find(parentId);
            if(pit!=g_tasks.end()){
                pit->second.scanDone=true; pit->second.aggregateError=true;
                maybeFinishDirectoryTask(parentId);
            }
            ReleaseMutex(g_qMutex);
        }
        return 0;
    }
    do{
        std::string name=wideToUtf8(fd.cFileName); if(name=="."||name=="..") continue;
        bool isDir=(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
        std::string local=localDir+R"(\)"+name;
        std::string remote=remoteJoin(remoteDir,name);
        if(isDir){
            // T-14: the subdirectory is itself a parent task row (indent 1).
            int subTask=queueAdd(hwnd,XD_UP,name,local,remote,0,parentId,true);
            unsigned long long ownerTab=0;
            { WaitForSingleObject(g_qMutex,INFINITE); auto it=g_tasks.find(subTask);
              if(it!=g_tasks.end()) ownerTab=it->second.tabId; ReleaseMutex(g_qMutex); }
            enqueue(WC_MKDIR,remote,"","",uport,0,false,ownerTab); ++queued;
            queued+=enqueueDirUpload(hwnd,local,remote,subTask,uport);
        } else {
            unsigned long long total=((unsigned long long)fd.nFileSizeHigh<<32)|fd.nFileSizeLow;
            int tid=queueAdd(hwnd,XD_UP,name,local,remote,total,parentId,false);
            enqueue(WC_UPLOAD,local,remote,name,uport,tid);
            ++queued;
        }
    }while(FindNextFileW(h,&fd));
    FindClose(h);
    if(parentId>0){
        WaitForSingleObject(g_qMutex,INFINITE);
        auto pit=g_tasks.find(parentId);
        if(pit!=g_tasks.end()) pit->second.scanDone=true;
        maybeFinishDirectoryTask(parentId);
        ReleaseMutex(g_qMutex);
    }
    return queued;
}
// ---- Pane-aware transfer helpers (Xftp dual-pane docking) ----
// A physical pane (left=0 / right=1) shows a docked tab. That tab may be the
// local desktop (isLocal) or a remote connection. Transfers must be decided
// by what each pane actually displays, not by "left=local, right=remote":
//   local->remote = upload, remote->local = download,
//   remote->remote = FXP (server-to-server), local->local = disk copy.
static int  paneOf(HWND lv){ return lv==g_remList ? 1 : 0; }
// Stable tab id -> current docking pane. Used by drops so a tab that was moved
// to the other side is still attributed correctly.
static int  paneOfTabId(unsigned long long id){
    int idx=tabIndexById(id);
    return idx>=0 ? g_tabs[idx]->pane : -1;
}
// Window hit-test for Explorer drops: map a window (or child) to its pane.
static int  paneOfHwnd(HWND hwnd){
    if(!hwnd) return -1;
    if(hwnd==g_locList || IsChild(g_locList,hwnd)) return 0;
    if(hwnd==g_remList || IsChild(g_remList,hwnd)) return 1;
    if(hwnd==g_tabBar || IsChild(g_tabBar,hwnd)) return 0;
    if(g_tabBarR && (hwnd==g_tabBarR || IsChild(g_tabBarR,hwnd))) return 1;
    return -1;
}
static int  paneTabIdx(int pane){ return pane==1 ? g_rightPaneTab : g_leftPaneTab; }
static TabCtx* paneCtx(int pane){
    int t=paneTabIdx(pane);
    return (t>=0 && t<(int)g_tabs.size()) ? g_tabs[t].get() : nullptr;
}
// Does the physical pane show the LOCAL side? A pane with no tab, or a tab
// whose isLocal flag is false, is remote.
static bool paneIsLocal(int pane){ TabCtx* c=paneCtx(pane); return c && c->isLocal; }
static bool paneHasTab(int pane){ return paneCtx(pane)!=nullptr; }
// Xftp: the right pane is completely blank until a session tab is docked there.
// Hide every right-pane child (tab strip, address bar, buttons, list) so no
// empty path box or column headers leak into that area.
static void applyRightPaneVisibility(){
    bool show=paneHasTab(1);
    int cmd=show?SW_SHOW:SW_HIDE;
    for(HWND h : {g_tabBarR,g_remPath,g_remUp,g_remRefresh,g_remHist,
                  g_remBackBtn,g_remFwdBtn,g_remList}) if(h) ShowWindow(h,cmd);
    if(g_addrBandFullRect.bottom>g_addrBandFullRect.top){
        g_addrBandRect = show ? g_addrBandFullRect
            : RECT{g_addrBandFullRect.left,g_addrBandFullRect.top,
                   g_locPaneRightX,g_addrBandFullRect.bottom};
    }
}
// True only when the pane shows a remote side backed by a LIVE connection.
static bool ctxConn(const TabCtx* c){
    if(!c || c->isLocal) return false;
    return c->useSftp ? (c->sftp && c->sftp->connected)
         : c->useWebdav ? (c->webdav && c->webdav->connected)
         : (c->ftp && c->ftp->connected);
}
static bool paneConn(int pane){ return ctxConn(paneCtx(pane)); }
// The directory shown by a pane, from its docked tab (never from g_activeTab).
static std::string paneDir(int pane){
    TabCtx* c=paneCtx(pane);
    if(!c) return std::string();
    return c->isLocal ? c->localDir : c->remoteDir;
}
static void setPaneDir(int pane,const std::string& dir){
    TabCtx* c=paneCtx(pane);
    if(!c) return;
    if(c->isLocal) c->localDir=dir; else c->remoteDir=dir;
    HWND pb=pane==1?g_remPath:g_locPath;
    if(pb) SetWindowTextW(pb,utf8ToWide(dir).c_str());
}
static unsigned long long paneTabId(int pane){ TabCtx* c=paneCtx(pane); return c?c->id:0; }
static int panePort(int pane){ TabCtx* c=paneCtx(pane); return c?c->port:21; }
// Locate a FileInfo entry in the pane's displayed list.
static const FileInfo* paneFileInfo(int pane,const std::string& name){
    TabCtx* c=paneCtx(pane);
    if(!c) return nullptr;
    const std::vector<FileInfo>& v=c->isLocal?c->localList:c->remoteList;
    for(size_t i=0;i<v.size();++i) if(v[i].name==name) return &v[i];
    return nullptr;
}
// Refresh the tab actually docked to a physical pane. Posting the stable tab
// id lets WM_APP_LISTING paint into that pane even when it is not focused.
static void refreshPane(int pane){
    TabCtx* c=paneCtx(pane);
    if(!c) return;
    if(c->isLocal) enqueue(WC_LIST_LOCAL,"","","",21,0,false,c->id);
    else           enqueue(WC_LIST_REMOTE,"","","",c->port,0,false,c->id);
}

static void startUpload(HWND hwnd){
    dbgLine("startUpload", std::string("enter connected=")+(g_ftp.connected?"1":"0"));
    if(!isConn()){ MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    // I-07: collect every selected row; folders are uploaded recursively later.
    std::vector<std::string> names=selectedNames(g_locList);
    if(names.empty()){ MessageBoxW(hwnd, DW(DK_SELECT_LOCAL).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    // T-08: a fresh batch starts without a latched apply-to-all choice.
    g_cflApplyAll=0;
    int queued=0;
    for(size_t k=0;k<names.size();++k){
        const std::string& name=names[k];
        if(name==".."||name.empty()) continue;
        std::string local=g_localDir+R"(\)"+name;
        DWORD attr=GetFileAttributesW(utf8ToWide(local).c_str());
        if((attr!=INVALID_FILE_ATTRIBUTES) && (attr&FILE_ATTRIBUTE_DIRECTORY)){
            // I-07: recursive folder upload — mkdir + walk the subtree.
            // T-14: the folder itself is a parent task row (indent 0); its
            // files/subdirs hang off it, forming an expandable transfer tree.
            std::string remote=remoteJoin(g_remoteDir,name);
            int dirTaskId=queueAdd(hwnd,XD_UP,name,local,remote,0,0,true);
            unsigned long long ownerTab=0;
            { WaitForSingleObject(g_qMutex,INFINITE); auto it=g_tasks.find(dirTaskId);
              if(it!=g_tasks.end()) ownerTab=it->second.tabId; ReleaseMutex(g_qMutex); }
            enqueue(WC_MKDIR,remote,"","",g_port,0,false,ownerTab);
            queued+=enqueueDirUpload(hwnd,local,remote,dirTaskId);
            dbgLine("startUpload","enqueue dir recursive: "+name+" dirTask="+std::to_string(dirTaskId));
            continue;
        }
        unsigned long long total=0;
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        if(GetFileAttributesExW(utf8ToWide(local).c_str(),GetFileExInfoStandard,&fa))
            total=((unsigned long long)fa.nFileSizeHigh<<32)|fa.nFileSizeLow;
        std::string remote=remoteJoin(g_remoteDir,name);
        int tid=queueAdd(hwnd,XD_UP,name,local,remote,total);
        enqueue(WC_UPLOAD,local,remote,name,g_port,tid);
        dbgLine("startUpload","enqueue tid="+std::to_string(tid)+" local="+local+" remote="+remote);
        ++queued;
    }
    if(queued) logLine("Queued "+std::to_string(queued)+" upload(s).");
}
static void startDownload(HWND hwnd, const std::string& targetDir=std::string()){
    dbgLine("startDownload","enter targetDir="+targetDir);
    // 目标目录：默认跟随本地窗格；「下载到默认文件夹」传入默认文件夹（桌面）。
    const std::string base=targetDir.empty()?g_localDir:targetDir;
    if(!isConn()){ MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    std::vector<std::string> names=selectedNames(g_remList);
    if(names.empty()){
        // I-07 fix: the previous fallback used item 0, which is the virtual
        // ".." entry on a remote pane; selecting nothing (or the ".." row) then
        // yielded an empty queue. Scan for the first real file instead.
        int cnt=ListView_GetItemCount(g_remList);
        for(int i=0;i<cnt;++i){
            std::string n=LvGetUtf8(g_remList,i,0);
            if(n.empty()||n=="..") continue;
            bool isDir=false;
            for(size_t j=0;j<g_remoteList.size();++j)
                if(g_remoteList[j].name==n && g_remoteList[j].isDir){ isDir=true; break; }
            if(isDir) continue;
            dbgLine("startDownload","no selection -> fallback to first file: "+n);
            names.push_back(n);
            break;
        }
    }
    if(names.empty()){ MessageBoxW(hwnd, DW(DK_SELECT_REMOTE).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    // I-07: folders and the ".." entry are not files; downloading them must not
    // enqueue a RETR that can only fail.
    g_cflApplyAll=0;   // T-08: fresh batch
    int queued=0;
    for(size_t k=0;k<names.size();++k){
        const std::string& name=names[k];
        if(name.empty()||name=="..") continue;
        bool isDir=false;
        for(size_t j=0;j<g_remoteList.size();++j)
            if(g_remoteList[j].name==name && g_remoteList[j].isDir){ isDir=true; break; }
        if(isDir){
            // I-07: recursive folder download — worker lists remote and enqueues
            // the subtree (WC_DOWNLOAD_DIR handles the walk).
            // T-14: the folder is a parent task row (indent 0); its files hang
            // off it via the taskId carried by WC_DOWNLOAD_DIR.
            std::string remote=remoteJoin(g_remoteDir,name);
            std::string local=base+R"(\)"+name;
            int dirTaskId=queueAdd(hwnd,XD_DOWN,name,local,remote,0,0,true);
            enqueue(WC_DOWNLOAD_DIR,remote,local,"",g_port,dirTaskId);
            ++queued;
            dbgLine("startDownload","enqueue dir recursive: "+name+" dirTask="+std::to_string(dirTaskId));
            continue;
        }
        std::string local=base+R"(\)"+name;
        unsigned long long total=0, remoteMtime=0;
        for(size_t j=0;j<g_remoteList.size();++j) if(g_remoteList[j].name==name){ total=g_remoteList[j].size; remoteMtime=g_remoteList[j].mtime; break; }
        std::string remote=remoteJoin(g_remoteDir,name);
        int tid=queueAdd(hwnd,XD_DOWN,name,local,remote,total,0,false,remoteMtime);
        enqueue(WC_DOWNLOAD,remote,local,name,g_port,tid);
        ++queued;
    }
    if(queued) logLine("Queued "+std::to_string(queued)+" download(s).");
}
// 双击一侧的文件：源/目标完全按该 pane 实际停靠的 tab 解析，弹窗确认后走统一路由。
// 目录仍走「进入目录」分支，不在这里处理。
static void dblClickTransfer(HWND hwnd, HWND lv){
    int srcPane=paneOf(lv);
    if(srcPane<0) return;
    int dstPane=1-srcPane;
    TabCtx* sc=paneCtx(srcPane);
    TabCtx* dc=paneCtx(dstPane);
    if(!sc||!dc) return;
    int i=ListView_GetNextItem(lv,-1,LVNI_SELECTED);
    if(i<0) return;
    std::string n=LvGetUtf8(lv,i,0);
    if(n.empty()||n=="..") return;
    if((!sc->isLocal && !paneConn(srcPane)) || (!dc->isLocal && !paneConn(dstPane))){
        MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION);
        return;
    }
    if(!sc->isLocal){
        const FileInfo* fi=paneFileInfo(srcPane,n);
        if(!fi||fi->isDir) return;
    }else{
        std::string p=paneDir(srcPane)+R"(\)"+n;
        DWORD a=GetFileAttributesW(utf8ToWide(p).c_str());
        if(a!=INVALID_FILE_ATTRIBUTES && (a&FILE_ATTRIBUTE_DIRECTORY)) return;
    }
    char q[1024];
    snprintf(q,sizeof(q),D(DK_DBL_XFER_Q),n.c_str());
    if(MessageBoxW(hwnd,utf8ToWide(q).c_str(),utf8ToWide(D(DK_CONFIRM)).c_str(),
                   MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON1)!=IDYES) return;
    std::vector<std::string> names{n};
    routePaneDrop(hwnd,srcPane,dstPane,names);
    logLine("DblClick transfer: "+n);
}
// ---- Direct Edit (macdonald-01) ----
// Start direct-edit: download the selected remote file to a temp file.
// The edit session is armed here; WM_APP_QSTATE (edit task -> XS_DONE)
// launches editWatchThread which opens the editor and re-uploads on close.
static void startDirectEdit(HWND hwnd){
    if(!isConn()){ MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    if(g_edit.active){ MessageBoxW(hwnd, DW(DK_EDIT_ACTIVE).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    std::string name=selectedName(g_remList);
    if(name.empty()){ MessageBoxW(hwnd, DW(DK_SEL_REMOTE_EDIT).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    // Skip directories
    for(size_t k=0;k<g_remoteList.size();++k){
        if(g_remoteList[k].name==name && g_remoteList[k].isDir){
            MessageBoxW(hwnd, DW(DK_EDIT_FOLDER).c_str(), L"craftFtp", MB_ICONINFORMATION); return;
        }
    }
    // Build a unique temp file path: %TEMP%\craftFtpEdit_<pid>_<name>
    wchar_t tmpDir[MAX_PATH];
    if(!GetTempPathW(MAX_PATH,tmpDir)){ MessageBoxW(hwnd, DW(DK_NO_TEMP).c_str(), L"craftFtp", MB_ICONERROR); return; }
    char pidb[32]; sprintf(pidb,"%d",(int)GetCurrentProcessId());
    std::string localTmp=wideToUtf8(tmpDir)+"craftFtpEdit_"+pidb+"_"+name;
    // Reset stale target
    DeleteFileW(utf8ToWide(localTmp).c_str());
    std::string remote=remoteJoin(g_remoteDir,name);
    g_edit.active=true;
    g_edit.remotePath=remote;
    g_edit.localTmp=localTmp;
    g_edit.fileName=name;
    g_edit.editPid=0;
    memset(&g_edit.downloadTime,0,sizeof(g_edit.downloadTime));
    // Download size from cache
    unsigned long long total=0;
    for(size_t k=0;k<g_remoteList.size();++k) if(g_remoteList[k].name==name){ total=g_remoteList[k].size; break; }
    int tid=queueAdd(hwnd,XD_DOWN,name,localTmp,remote,total);
    g_editTaskId=tid;
    enqueue(WC_DOWNLOAD,remote,localTmp,name,g_port,tid);
    logLine("Direct edit (download): "+name);
}

// ---- G-10 Open With ----
// Launch the chosen program against the selected file. Local files open
// immediately; remote files are downloaded to a temp path and opened when the
// download task completes (WM_APP_QSTATE).
static void openWithSelected(HWND hwnd,const std::string& exePath){
    if(exePath.empty()) return;
    int sel=ListView_GetNextItem(g_locList,-1,LVNI_SELECTED);
    HWND lv=g_locList; bool isRemoteFile=false;
    if(sel<0){ sel=ListView_GetNextItem(g_remList,-1,LVNI_SELECTED); lv=g_remList; isRemoteFile=true; }
    if(sel<0) return;
    std::string n=LvGetUtf8(lv,sel,0);
    if(n.empty()||n=="..") return;
    if(!isRemoteFile){
        // Local file: ShellExecute with the selected program.
        std::string p=g_localDir+"\\"+n;
        SHELLEXECUTEINFOW sei{}; sei.cbSize=sizeof(sei); sei.fMask=SEE_MASK_NOCLOSEPROCESS;
        std::wstring wexe=utf8ToWide(exePath);   // M-: keep the buffer alive
        sei.hwnd=hwnd; sei.lpVerb=L"open"; sei.lpFile=wexe.c_str();
        std::wstring param=L"\""+utf8ToWide(p)+L"\"";
        sei.lpParameters=param.c_str(); sei.nShow=SW_SHOWNORMAL;
        if(ShellExecuteExW(&sei)){ if(sei.hProcess) CloseHandle(sei.hProcess); logLine("Open With: "+n+" -> "+exePath); }
        else logLine("Open With failed: "+exePath,LOG_ERROR);
        return;
    }
    // Remote file: download to a temp file, then open on completion.
    if(!isConn()){ MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION); return; }
    if(g_openWith.active){ MessageBoxW(hwnd,L"已有打开方式任务进行中",L"craftFtp",MB_ICONINFORMATION); return; }
    wchar_t tmpDir[MAX_PATH];
    if(!GetTempPathW(MAX_PATH,tmpDir)){ MessageBoxW(hwnd, DW(DK_NO_TEMP).c_str(), L"craftFtp", MB_ICONERROR); return; }
    char pidb[32]; sprintf(pidb,"%d",(int)GetCurrentProcessId());
    std::string tmp=wideToUtf8(tmpDir)+"craftFtpOpen_"+pidb+"_"+n;
    DeleteFileW(utf8ToWide(tmp).c_str());
    std::string remote=remoteJoin(g_remoteDir,n);
    unsigned long long total=0;
    for(size_t k=0;k<g_remoteList.size();++k) if(g_remoteList[k].name==n){ total=g_remoteList[k].size; break; }
    int tid=queueAdd(hwnd,XD_DOWN,n,tmp,remote,total);
    g_openWith.active=true; g_openWith.taskId=tid; g_openWith.tmp=tmp; g_openWith.exe=exePath; g_openWith.name=n;
    enqueue(WC_DOWNLOAD,remote,tmp,n,g_port,tid);
    logLine("Open With (download): "+n+" -> "+exePath);
}
// Called from WM_APP_QSTATE when a download task finishes: launch the program.
static void openWithOnDone(int taskId,bool ok){
    if(!g_openWith.active || g_openWith.taskId!=taskId) return;
    if(ok){
        SHELLEXECUTEINFOW sei{}; sei.cbSize=sizeof(sei); sei.fMask=SEE_MASK_NOCLOSEPROCESS;
        std::wstring wexe=utf8ToWide(g_openWith.exe);   // M-: keep the buffer alive
        sei.hwnd=nullptr; sei.lpVerb=L"open"; sei.lpFile=wexe.c_str();
        std::wstring param=L"\""+utf8ToWide(g_openWith.tmp)+L"\"";
        sei.lpParameters=param.c_str(); sei.nShow=SW_SHOWNORMAL;
        if(ShellExecuteExW(&sei)){ if(sei.hProcess) CloseHandle(sei.hProcess); logLine("Open With: "+g_openWith.name); }
        else logLine("Open With failed (download ok)",LOG_ERROR);
    } else {
        logLine("Open With: download failed for "+g_openWith.name,LOG_ERROR);
    }
    g_openWith.active=false; g_openWith.taskId=0;
}
// Background thread: wait for editor process to exit -> upload file back.
// Launched from WM_APP_QSTATE when the edit-download task reaches XS_DONE.
// F-01: poll interval / timeout for detecting a save by a single-instance editor
// (the launched process exits immediately after handing the file to an already
// running editor window, so WaitForSingleObject alone would miss a later save).
static const DWORD kEditPollMs=600;          // mtime poll interval
static const int   kEditStable=3;            // consecutive equal mtime = save settled
static const DWORD kEditWatchMaxMs=600000;   // 10 min: give up if no save is seen

static DWORD WINAPI editWatchThread(LPVOID){
    // 1) Wait for the launched editor process to exit (a single-instance editor
    //    exits almost immediately; a normal one exits when the user closes it).
    if(g_edit.editPid){
        HANDLE h=OpenProcess(SYNCHRONIZE,FALSE,(DWORD)(uintptr_t)g_edit.editPid);
        if(h){ WaitForSingleObject(h,INFINITE); CloseHandle(h); }
    }
    // 2) After the process is gone, keep watching the temp file for a save. This
    //    covers both a normal editor (already saved before closing) and a
    //    single-instance editor that handed the file to an existing window and
    //    will save later. We settle on the first stable mtime that differs from
    //    the download baseline; if nothing changes within the timeout we report
    //    "no changes".
    FILETIME baseline=g_edit.downloadTime;
    FILETIME last=baseline;
    int stable=0;                    // consecutive equal mtime samples
    bool changed=false, settled=false;
    DWORD start=GetTickCount();
    while(!settled){
        HANDLE f=CreateFileW(utf8ToWide(g_edit.localTmp).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        if(f==INVALID_HANDLE_VALUE){           // file deleted / gone -> no changes
            PostMessage(g_mainHwnd,WM_APP_EDIT_DONE,0,0);
            return 0;
        }
        FILETIME wt;
        GetFileTime(f,nullptr,nullptr,&wt);
        CloseHandle(f);
        bool isChanged=(CompareFileTime(&wt,&baseline)!=0);
        if(!isChanged){
            // Back to the baseline (e.g. undo that restored the original): not modified.
            changed=false; stable=0; last=wt;
        } else {
            if(CompareFileTime(&wt,&last)==0) stable++;
            else { stable=1; last=wt; }
            changed=true;
            if(stable>=kEditStable){ settled=true; break; }   // save settled
        }
        if(GetTickCount()-start>kEditWatchMaxMs) break;   // timeout -> no changes
        Sleep(kEditPollMs);
    }
    if(settled && changed){
        PostMessage(g_mainHwnd,WM_APP_EDIT_UPLOAD,0,0);
    } else {
        PostMessage(g_mainHwnd,WM_APP_EDIT_DONE,0,0);
    }
    return 0;
}
#include "interact.inc"
#include "dragdrop.inc"   // I-08: OLE drop targets + pane-to-pane drag source
#include "s09_tabs.inc"   // S-09: in-window tab bar (tabs/groups)

// ---- Xftp dual-pane docking ----
// Render each physical pane from the tab docked to it. A pane showing a local
// desktop tab uses that tab's local side; a pane showing a remote tab uses that
// tab's remote side. The right pane is blank until a remote tab is docked there.
// g_activeTab still tracks the focused pane's tab so the transfer aliases
// (g_localDir/g_remoteDir/g_ftp, ...) keep pointing at the right connection.
static void paneShow(HWND list, HWND path, int tabIdx){
    if(!list && !path) return;
    if(tabIdx<0 || tabIdx>=(int)g_tabs.size()){
        // empty pane: clear list and path
        if(list) ListView_DeleteAllItems(list);
        if(path) SetWindowTextW(path,L"");
        return;
    }
    TabCtx& t=*g_tabs[tabIdx];
    const std::vector<FileInfo>& items=t.isLocal?t.localList:t.remoteList;
    const std::string& dir=t.isLocal?t.localDir:t.remoteDir;
    // sort by the physical pane's current column, then paint
    int pi=paneIdx(list);
    std::vector<FileInfo> sorted=items;
    if(g_sortCol[pi]>=0) sortPane(list,sorted,g_sortCol[pi],g_sortAsc[pi]);
    populateListView(list,sorted);
    if(path) SetWindowTextW(path,utf8ToWide(dir).c_str());
}
static void dockPaneRefresh(){
    applyRightPaneVisibility();
    // 右栏停靠状态变化会改变本地面板宽度（无 tab 时本地列表占满整行），
    // 必须走一次完整布局，否则本地列表会保留上一次的宽度（半宽或全宽）。
    if(g_mainHwnd) doLayout(g_mainHwnd);
    paneShow(g_locList,g_locPath,g_leftPaneTab);
    paneShow(g_remList,g_remPath,g_rightPaneTab);
    tabBarRefresh();
    if(g_tabBarR) InvalidateRect(g_tabBarR,nullptr,FALSE);
    // Showing/hiding child windows exposes a previously covered parent area.
    InvalidateRect(g_mainHwnd,nullptr,TRUE);
}

static void aboutDlg();
// F-07: show size / modified / attributes for the selected local or remote file.
static void showFileProps(HWND hwnd){
    std::string n=selectedName(g_remList); bool remote=true;
    if(n.empty()){ n=selectedName(g_locList); remote=false; }
    if(n.empty()||n=="..") return;
    std::wstring text;
    if(remote){
        // Find the cached FileInfo for this name (size/date known from the listing).
        unsigned long long size=0; std::string date; bool isDir=false;
        for(size_t i=0;i<g_remoteList.size();++i)
            if(g_remoteList[i].name==n){ size=g_remoteList[i].size; date=g_remoteList[i].date; isDir=g_remoteList[i].isDir; break; }
        text=utf8ToWide(n)+L"\n\n";
        text+=DW(DK_PROP_NAME)+L" "+utf8ToWide(n)+L"\n";
        text+=DW(DK_PROP_TYPE)+L" "+(isDir?utf8ToWide(L(S_COL_DIR)):utf8ToWide(L(S_COL_FILE)))+L"\n";
        text+=DW(DK_PROP_SIZE)+L" "+utf8ToWide(isDir?std::string("<DIR>"):fmtSize(size))+L"\n";
        text+=DW(DK_PROP_MODIFIED)+L" "+utf8ToWide(date.empty()?L(S_ST_IDLE):date)+L"\n";
    } else {
        std::string p=g_localDir+R"(\)"+n;
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        if(!GetFileAttributesExW(utf8ToWide(p).c_str(),GetFileExInfoStandard,&fa)){
            MessageBoxW(hwnd, DW(DK_DEL_FAIL).c_str(), L"craftFtp", MB_ICONERROR); return;
        }
        unsigned long long size=((unsigned long long)fa.nFileSizeHigh<<32)|fa.nFileSizeLow;
        bool isDir=(fa.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
        FILETIME lt; FileTimeToLocalFileTime(&fa.ftLastWriteTime,&lt); SYSTEMTIME st; FileTimeToSystemTime(&lt,&st);
        char db[40]; sprintf(db,"%04d-%02d-%02d %02d:%02d",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute);
        text=utf8ToWide(n)+L"\n\n";
        text+=DW(DK_PROP_NAME)+L" "+utf8ToWide(n)+L"\n";
        text+=DW(DK_PROP_TYPE)+L" "+(isDir?utf8ToWide(L(S_COL_DIR)):utf8ToWide(L(S_COL_FILE)))+L"\n";
        text+=DW(DK_PROP_SIZE)+L" "+utf8ToWide(isDir?std::string("<DIR>"):fmtSize(size))+L"\n";
        text+=DW(DK_PROP_MODIFIED)+L" "+utf8ToWide(db)+L"\n";
    }
    MessageBoxW(hwnd,text.c_str(),utf8ToWide(L(S_PROPERTIES)).c_str(),MB_ICONINFORMATION);
}
// ---- I-14 传输调度辅助 ----
// Rate limit: prompt for KB/s (0 = unlimited), persist, and reset the limiter window.
static void setRateLimitDlg(HWND hwnd){
    char def[16]; sprintf(def,"%d",g_rateLimitKBs);
    char out[16]={0};
    if(!getInput(hwnd,def,out,16)) return;
    int v=atoi(out);
    if(v<0) v=0; if(v>1024*1024) v=1024*1024;
    g_rateLimitKBs=v;
    { std::lock_guard<std::mutex> lk(g_rateMu); g_rateWindowStart=0; g_rateWindowBytes=0; }
    saveAppSettings();
    logLine("Rate limit set: "+std::to_string(v)+" KB/s"+(v?std::string(" (0=unlimited)"):std::string(" (unlimited)")));
}
// Scheduled start: prompt for HH:MM, arm the schedule, persist.
static void setScheduleDlg(HWND hwnd){
    SYSTEMTIME st; GetLocalTime(&st);
    char def[16]; sprintf(def,"%02d:%02d",st.wHour,st.wMinute);
    char out[16]={0};
    if(!getInput(hwnd,def,out,16)) return;
    int h=0,m=0;
    if(sscanf(out,"%d:%d",&h,&m)==2 && h>=0&&h<=23 && m>=0&&m<=59){
        char t[8]; sprintf(t,"%02d:%02d",h,m);
        g_schedTime=t; g_schedEnabled=1; g_schedFired=0;
        saveAppSettings();
        logLine("Scheduled start set: "+std::string(t));
    } else {
        logLine("Invalid schedule time (use HH:MM, 24-hour).");
    }
}
// ---- G-07 每任务队列属性 ----
// "Download to...": pick a target directory and store it on the selected task.
static void taskSetDownloadDir(HWND hwnd,int taskId){
    if(taskId<=0) return;
    std::string cur;
    { WaitForSingleObject(g_qMutex,INFINITE);
      auto it=g_tasks.find(taskId);
      if(it!=g_tasks.end()) cur=it->second.targetDir;
      ReleaseMutex(g_qMutex); }
    BROWSEINFOW bi={};
    wchar_t sel[MAX_PATH];
    bi.hwndOwner=hwnd;
    bi.lpszTitle=L"选择下载目标目录";
    bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE|BIF_EDITBOX;
    LPITEMIDLIST pidlRoot=nullptr;
    if(!cur.empty()) pidlRoot=ILCreateFromPathW(utf8ToWide(cur).c_str());
    bi.pidlRoot=pidlRoot;
    LPITEMIDLIST pidl=SHBrowseForFolderW(&bi);   // uses bi.pidlRoot as the initial folder
    if(pidlRoot) ILFree(pidlRoot);
    if(!pidl) return;
    bool got=false;
    if(SHGetPathFromIDListW(pidl,sel)) got=true;
    ILFree(pidl);
    if(!got) return;
    { WaitForSingleObject(g_qMutex,INFINITE);
      auto it=g_tasks.find(taskId);
      if(it!=g_tasks.end()) it->second.targetDir=wideToUtf8(sel);
      ReleaseMutex(g_qMutex); }
    logLine("Task "+std::to_string(taskId)+" download target: "+wideToUtf8(sel));
    refreshQueuePane();
}
// "Scheduled start...": set (or clear) a per-task HH:MM start time.
static void taskSetSchedule(HWND hwnd,int taskId){
    if(taskId<=0) return;
    SYSTEMTIME st; GetLocalTime(&st);
    char def[16]; sprintf(def,"%02d:%02d",st.wHour,st.wMinute);
    char out[16]={0};
    if(!getInput(hwnd,def,out,16)) return;
    int h=0,m=0;
    if(sscanf(out,"%d:%d",&h,&m)==2 && h>=0&&h<=23 && m>=0&&m<=59){
        char t[8]; sprintf(t,"%02d:%02d",h,m);
        WaitForSingleObject(g_qMutex,INFINITE);
        auto it=g_tasks.find(taskId);
        if(it!=g_tasks.end()) it->second.schedTime=t;
        ReleaseMutex(g_qMutex);
        logLine("Task "+std::to_string(taskId)+" scheduled start: "+std::string(t));
        refreshQueuePane();
    } else {
        logLine("Invalid schedule time (use HH:MM, 24-hour).");
    }
}
// Called from the 1s WM_TIMER tick. When the clock reaches the armed time and the
// schedule has not fired yet, it starts the queue (resumes if paused).
static void schedCheckTick(){
    if(!g_schedEnabled || g_schedFired || g_schedTime.empty()) return;
    SYSTEMTIME st; GetLocalTime(&st);
    char cur[8]; sprintf(cur,"%02d:%02d",st.wHour,st.wMinute);
    if(g_schedTime==cur){
        g_schedFired=1;
        if(g_queuePaused){ g_queuePaused=0; SetEvent(g_resumeEvent); }
        logLine("Scheduled transfer start reached: "+std::string(cur));
    }
}
static void handleMenuCmd(HWND hwnd,int id){
    dbgLine("handleMenuCmd","enter id="+std::to_string(id));
    switch(id){
        // ---- 站点管理器右键菜单（新建/编辑/删除/连接）----
        case IDM_SITE_CONNECT: {
            sessionConnect(sessionSelIndex());
            break; }
        case IDM_SITE_ADD: {
            Session s; s.name=""; s.host=""; s.user=""; s.pass=""; s.port=21; s.proto="FTP";
            // S-02: when the folder node is selected, the new session is created
            // inside it and inherits the folder's protocol/port (template).
            HTREEITEM caret=(HTREEITEM)SendMessageW(g_sess,TVM_GETNEXTITEM,TVGN_CARET,0);
            int fidx=sessionFolderIndex(caret);
            if(fidx>=0 && fidx<(int)g_folders.size()){
                s.folder=g_folders[fidx].name;
                if(!g_folders[fidx].proto.empty()) s.proto=g_folders[fidx].proto;
                if(g_folders[fidx].port) s.port=g_folders[fidx].port;
            }
            if(promptSite(hwnd,s)){
                g_sessions.push_back(s);
                saveSessions();
                refreshSessionList((int)g_sessions.size()-1);
                logLine("Added site: "+s.name);
            }
            break; }
        case IDM_SITE_EDIT: {
            int i=sessionSelIndex();
            if(i>=0&&(size_t)i<g_sessions.size()){
                Session s=g_sessions[i];
                if(promptSite(hwnd,s)){
                    g_sessions[i]=s;
                    saveSessions();
                    refreshSessionList(i);
                    logLine("Updated site: "+s.name);
                }
            }
            break; }
        case IDM_SITE_DEL: {
            int i=sessionSelIndex();
            if(i>=0&&(size_t)i<g_sessions.size()){
                std::string name=g_sessions[i].name;
                std::wstring q=DW(DK_DEL_SITE_Q)+L" \""+utf8ToWide(name)+L"\"";
                // Warn when the session is the last one in its folder: Xftp keeps
                // empty folders visible, so deleting it makes the group vanish too.
                if(MessageBoxW(hwnd,q.c_str(),DW(DK_CONFIRM).c_str(),MB_YESNO|MB_ICONQUESTION)==IDYES){
                    std::string folder=g_sessions[i].folder;
                    g_sessions.erase(g_sessions.begin()+i);
                    saveSessions();
                    refreshSessionList(i-1);
                    logLine("Deleted site: "+name);
                }
                break; }
            // Folder node: deleting a group removes its folder definition and
            // every session inside it (including nested sub-folders). Without
            // this branch the menu item is visible but does nothing at all.
            HTREEITEM caret=(HTREEITEM)SendMessageW(g_sess,TVM_GETNEXTITEM,TVGN_CARET,0);
            int fi=sessionFolderIndex(caret);
            if(fi<0||fi>=(int)g_folders.size()) break;
            std::string fname=g_folders[fi].name;
            std::string prefix=fname; if(!prefix.empty()&&prefix.back()=='\\') prefix.pop_back();
            int kids=0;
            for(const auto& s:g_sessions){
                if(s.folder==fname || (!prefix.empty()&&s.folder.rfind(prefix+"\\",0)==0)) ++kids;
            }
            std::wstring q=L"删除分组 \""+utf8ToWide(fname)+L"\"";
            if(kids) q+=L"（含 "+std::to_wstring(kids)+L" 个会话）";
            q+=L"？";
            if(MessageBoxW(hwnd,q.c_str(),DW(DK_CONFIRM).c_str(),MB_YESNO|MB_ICONQUESTION)!=IDYES) break;
            g_sessions.erase(std::remove_if(g_sessions.begin(),g_sessions.end(),[&](const Session& s){
                return s.folder==fname || (!prefix.empty()&&s.folder.rfind(prefix+"\\",0)==0);
            }),g_sessions.end());
            g_folders.erase(std::remove_if(g_folders.begin(),g_folders.end(),[&](const FolderAttr& f){
                return f.name==fname || (!prefix.empty()&&f.name.rfind(prefix+"\\",0)==0);
            }),g_folders.end());
            saveSessions();
            refreshSessionList(-1);
            logLine("Deleted folder: "+fname+" ("+std::to_string(kids)+" sessions)");
            break; }
        case IDM_SITE_COPY: {   // G-09: duplicate the selected session
            int i=sessionSelIndex();
            if(i>=0&&(size_t)i<g_sessions.size()){
                Session c=g_sessions[i];
                c.name = c.name.empty() ? "Copy" : c.name+" - 副本";
                // Keep the same folder/passStored so the clone is usable as-is.
                g_sessions.push_back(c);
                saveSessions();
                refreshSessionList((int)g_sessions.size()-1);
                logLine("Copied site: "+c.name);
            }
            break; }
        case IDM_FOLDER_RENAME: {   // G-09: rename the selected folder and its children
            HTREEITEM caret=(HTREEITEM)SendMessageW(g_sess,TVM_GETNEXTITEM,TVGN_CARET,0);
            int fi=sessionFolderIndex(caret);
            if(fi<0||fi>=(int)g_folders.size()) break;
            std::string oldName=g_folders[fi].name;
            char nb[256]; strncpy(nb,oldName.c_str(),255); nb[255]=0;
            if(!getInput(hwnd,nb,nb,256)) break;
            std::string newName=nb;
            if(newName.empty()||newName==oldName) break;
            g_folders[fi].name=newName;
            std::string prefix=oldName; if(prefix.back()=='\\') prefix.pop_back();
            std::string nprefix=newName; if(nprefix.back()=='\\') nprefix.pop_back();
            for(auto& s:g_sessions){
                if(s.folder==oldName) s.folder=newName;
                else if(!s.folder.empty() && s.folder.rfind(prefix+"\\",0)==0)
                    s.folder=nprefix+s.folder.substr(prefix.size());
            }
            saveSessions();
            refreshSessionList(sessionSelIndex());
            logLine("Renamed folder: "+oldName+" -> "+newName);
            break; }
        case IDM_SITE_FAV: {  // macdonald-04 收藏/取消收藏
            int i=sessionSelIndex();
            if(i>=0&&(size_t)i<g_sessions.size()){
                g_sessions[i].fav=!g_sessions[i].fav;
                saveSessions();
                refreshSessionList(i);
                logLine((g_sessions[i].fav?"Favorited site: ":"Unfavorited site: ")+g_sessions[i].name);
            }
            break; }
        case IDM_SITE_FOLDERPROPS: {   // S-02 文件夹属性（可继承的会话属性）
            HTREEITEM caret=(HTREEITEM)SendMessageW(g_sess,TVM_GETNEXTITEM,TVGN_CARET,0);
            int fi=sessionFolderIndex(caret);
            if(fi<0||fi>=(int)g_folders.size()) break;
            std::string fname=g_folders[fi].name;
            if(promptFolderProps(hwnd,fi)){
                saveSessions();
                // Optionally push the folder's proto/port to the child sessions.
                if(g_folderTmpApply){
                    int n=0;
                    for(auto& s : g_sessions){
                        if(s.folder==fname){
                            s.proto=g_folders[fi].proto.empty()?s.proto:g_folders[fi].proto;
                            if(g_folders[fi].port) s.port=g_folders[fi].port;
                            ++n;
                        }
                    }
                    saveSessions();
                    logLine("Folder properties applied to "+std::to_string(n)+" session(s) in "+fname);
                } else {
                    logLine("Folder properties updated: "+fname);
                }
                refreshSessionList(sessionSelIndex());
            }
            break; }
        // ---- I-01/I-02: previously dead or mis-bound menu commands ----
        case IDM_CONNECTDLG: {
            ConnResult r; r.host=g_host; r.user=g_user; r.pass=g_pass; r.port=g_port; r.proto=g_proto;
            if(promptConnect(hwnd,r)){
                g_host=r.host; g_user=r.user; g_pass=r.pass; g_port=r.port; g_proto=r.proto;
                g_remoteDir="/"; SetWindowTextW(g_remPath,L"/");
                saveAppSettings();
                enqueue(WC_CONNECT,r.host,r.user,r.pass,r.port);
                logLine("Connecting to "+r.host+" as "+r.user+" ("+r.proto+")");
            }
            break; }
        case IDM_DISCONNECT: enqueue(WC_DISCONNECT); logLine("Disconnecting."); break;
        case IDM_NEWSESSION: {
            Session s; s.name=""; s.host=""; s.user=""; s.pass=""; s.port=21; s.proto="FTP";
            if(promptSite(hwnd,s)){
                g_sessions.push_back(s); saveSessions();
                // Search must not hide the freshly created session.
                g_sessFilter.clear();
                if(g_sessSearchCtl) SetWindowTextW(g_sessSearchCtl,L"");
                refreshSessionList((int)g_sessions.size()-1);
                logLine("Added site: "+s.name);
            }
            break; }
        case IDM_CUT: doCopy(hwnd,true); break;
        case IDM_COPY: doCopy(hwnd,false); break;
        case IDM_PASTE: doPaste(hwnd); break;
        case IDM_SELECTALL: doSelectAll(); break;
        case IDM_SHOWHIDDEN:
            g_showHidden=!g_showHidden; saveAppSettings();
            syncFavLabels(); BuildLangMenu(hwnd);
            refreshLocal(); if(isConn()) enqueue(WC_LIST_REMOTE);
            logLine(g_showHidden?"Hidden files shown":"Hidden files hidden");
            break;
        case IDM_NAVSYNC:
            g_navSync=!g_navSync; syncFavLabels(); BuildLangMenu(hwnd);
            logLine(g_navSync?"Synchronized browsing on":"Synchronized browsing off");
            break;
        case IDM_SESSIONS_TOGGLE:
            g_showSess=!g_showSess; doLayout(hwnd);
            syncFavLabels(); BuildLangMenu(hwnd);
            break;
        case IDM_XFER_TOGGLE:
            g_showBottom=!g_showBottom; doLayout(hwnd);
            syncFavLabels(); BuildLangMenu(hwnd);
            break;
        // F-03: 缩略图大小切换。关闭=0 32px=1 48px=2。
        case IDM_THUMB_OFF: case IDM_THUMB_32: case IDM_THUMB_48: {
            int ns=(id==IDM_THUMB_OFF)?0:(id==IDM_THUMB_32)?1:2;
            if(ns!=g_thumbSize){
                g_thumbSize=ns; saveAppSettings();
                ApplyThumbMode();
                refreshLocal(); if(isConn()) enqueue(WC_LIST_REMOTE);
            }
            syncFavLabels(); BuildLangMenu(hwnd);
            logLine(std::string("Thumbnails: ")+(ns==0?"off":ns==1?"32px":"48px"));
            break; }
        case IDM_PARENT: goParent(hwnd); break;
        case IDM_QUICKSEARCH: {
            std::string q;
            if(dialogQuickSearch(hwnd,q)){
                g_quickFind=q;
                if(q.empty()) { populateListView(g_remList,g_remoteList); break; }
                if(g_useSftp && isConn()){
                    // G-05: SFTP supports a recursive search of the current remote
                    // tree; run it on the worker and display the matched set.
                    enqueue(WC_SEARCH,g_remoteDir,q);
                    logLine("Recursive search queued: \""+q+"\" in "+g_remoteDir);
                    break;
                }
                // FTP (or no SFTP): fall back to filtering the current listing.
                int hit=-1; int n=(int)g_remoteList.size();
                for(int i=0;i<n;i++){
                    std::string lname=g_remoteList[i].name;
                    for(auto&ch:lname) ch=(char)tolower((unsigned char)ch);
                    std::string lq=q; for(auto&ch:lq) ch=(char)tolower((unsigned char)ch);
                    if(lname.find(lq)!=std::string::npos){ hit=i; break; }
                }
                if(hit>=0){
                    ListView_SetItemState(g_remList,hit,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
                    ListView_EnsureVisible(g_remList,hit,FALSE);
                    logLine("Quick search \""+q+"\": "+g_remoteList[hit].name);
                } else MessageBoxW(hwnd, DW(DK_NO_MATCH).c_str(), L"craftFtp", MB_ICONINFORMATION);
            }
            break; }
        case IDM_CASCADE: {
            // Open the selected session in a second window (cascade, S-09 groundwork).
            int i=sessionSelIndex();
            if(i<0){ MessageBoxW(hwnd, DW(DK_SEL_SITE).c_str(), L"craftFtp", MB_ICONINFORMATION); break; }
            handleMenuCmd(hwnd,IDM_SITE_OPENWIN);
            break; }
        case IDM_PROPERTIES: {
            // F-07: prefer showing the selected file's properties; fall back to
            // the session property table when no file is selected.
            std::string fn=selectedName(g_remList);
            if(fn.empty()) fn=selectedName(g_locList);
            if(!fn.empty()&&fn!=".."){ showFileProps(hwnd); break; }
            int i=sessionSelIndex();
            if(i>=0){ sessionPropsFill(i); sessionPropsFocus(); }
            break; }
        case IDM_Q_RETRY: retryFailedTasks(hwnd); break;
        case IDM_UPLOAD: startUpload(hwnd); break;
        case IDM_DOWNLOAD: startDownload(hwnd); break;
        // 「下载到默认文件夹」：不跟随本地窗格，直接下到默认文件夹（桌面）。
        case IDM_CTX_DOWNLOADDEF: startDownload(hwnd, g_defaultLocalDir); break;
        case IDM_REFRESH: if(isConn()) enqueue(WC_LIST_REMOTE); refreshLocal(); break;
        case IDM_MKDIR: {
            if(!isConn()){ MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION); break; }
            { FILE* f=diagOpen("craftFtp_debug.log","a");
              if(f){ fprintf(f,"[IDM_MKDIR] isConn=1 useSftp=%d sftpConn=%d remDir=[%s]\n",
                (int)g_useSftp, (int)g_sftp.connected, g_remoteDir.c_str()); fclose(f); } }
            char nb[256]="newfolder";
            if(getInput(hwnd,nb,nb,256)){ enqueue(WC_MKDIR,remoteJoin(g_remoteDir,nb)); logLine(std::string("MKD ")+nb); }
            break; }
        case IDM_DELETE: {
            std::string n=selectedName(g_remList); bool remote=true;
            if(n.empty()){ n=selectedName(g_locList); remote=false; }
            if(n.empty()) break;
            if(remote){
                // P2#38: "Confirm before deleting" used to be stored and ignored.
                bool doIt = !g_confirmDel;
                if(g_confirmDel){ std::wstring q=DW(DK_DEL_REMOTE_Q)+L" "+utf8ToWide(n)+L"?"; doIt=MessageBoxW(hwnd,q.c_str(),DW(DK_CONFIRM).c_str(),MB_YESNO|MB_ICONQUESTION)==IDYES; }
                if(doIt){ enqueue(WC_DELETE,remoteJoin(g_remoteDir,n)); logLine("DELE "+n); }
            }
            else {
                bool doIt = !g_confirmDel;
                if(g_confirmDel){ std::wstring q=DW(DK_DEL_LOCAL_Q)+L" "+utf8ToWide(n)+L"?"; doIt=MessageBoxW(hwnd,q.c_str(),DW(DK_CONFIRM).c_str(),MB_YESNO|MB_ICONQUESTION)==IDYES; }
                if(doIt){ std::string p=g_localDir+R"(\)"+n; if(!DeleteFileW(utf8ToWide(p).c_str())){ if(!RemoveDirectoryW(utf8ToWide(p).c_str())) MessageBoxW(hwnd, DW(DK_DEL_FAIL).c_str(), L"craftFtp", MB_ICONERROR);} refreshLocal(); } }
            break; }
        case IDM_RENAME: {
            // F-07: F2 / rename should do an in-place label edit when a list has
            // focus (Xftp behavior). Fall back to the dialog for keyboard users
            // without a focused list.
            HWND focus=GetFocus();
            if(focus==g_locList||focus==g_remList){
                int row=ListView_GetNextItem(focus,-1,LVNI_SELECTED);
                if(row>=0){
                    std::string n=LvGetUtf8(focus,row,0);
                    if(n!=".."&&!n.empty()){
                        ListView_EditLabel(focus,row);
                        break;
                    }
                }
            }
            std::string n=selectedName(g_remList); bool remote=true;
            if(n.empty()){ n=selectedName(g_locList); remote=false; }
            if(n.empty()) break;
            char nb[256]; strncpy(nb,n.c_str(),255); nb[255]=0;
            if(getInput(hwnd,nb,nb,256)){
                std::string nn=nb;
                if(remote){ enqueue(WC_RENAME,remoteJoin(g_remoteDir,n),remoteJoin(g_remoteDir,nn)); logLine("Rename "+n+" -> "+nn); }
                else { MoveFileW(utf8ToWide(g_localDir+R"(\)"+n).c_str(),utf8ToWide(g_localDir+R"(\)"+nn).c_str()); refreshLocal(); }
            }
            break; }
        case IDM_OPTIONS: showOptions(hwnd); break;
        case IDM_VIEW_THEME: showTheme(hwnd); break;
        case IDM_TRANSFER: showXfer(hwnd); break;
        case IDM_SOCKS: showSocks(hwnd); break;
        case IDM_SFTP: showSftp(hwnd); break;
        case IDM_LANG_ZH: g_lang=LANG_ZH; syncFavLabels(); BuildLangMenu(hwnd); RefreshAllHeaders(hwnd); saveAppSettings(); logLine("Language: 简体中文"); break;
        case IDM_LANG_EN: g_lang=LANG_EN; syncFavLabels(); BuildLangMenu(hwnd); RefreshAllHeaders(hwnd); saveAppSettings(); logLine("Language: English"); break;
        case IDM_SETTINGS: showSettings(hwnd); break;
        case IDM_EXIT: DestroyWindow(hwnd); break;
        case IDM_ABOUT: {
            // V-03: real About dialog; text lists only shipped features.
            aboutDlg();
            break; }
        case IDM_OPENLOCAL: {
            std::string n=selectedName(g_locList);
            if(!n.empty()){
                std::string p=g_localDir+"\\"+n;
                ShellExecuteW(hwnd,L"open",utf8ToWide(p).c_str(),nullptr,utf8ToWide(g_localDir).c_str(),SW_SHOWNORMAL);
                logLine("Open local: "+n);
            }
            break; }
        case IDM_OPENWITH_BROWSE: {   // G-10: browse for an arbitrary .exe
            wchar_t exe[MAX_PATH]={0};
            OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=hwnd;
            ofn.lpstrFilter=L"Programs (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
            ofn.lpstrFile=exe; ofn.nMaxFile=MAX_PATH; ofn.lpstrDefExt=L"exe";
            ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;
            if(GetOpenFileNameW(&ofn)) openWithSelected(hwnd,wideToUtf8(exe));
            break; }
        case IDM_EDIT:  // macdonald-01 直接编辑远程文件
            startDirectEdit(hwnd);
            break;
        case IDM_CHMOD:  // macdonald-07 改变文件权限
            startChmod(hwnd);
            break;
        case IDM_DIRSIZE: {  // G-14 远程目录容量统计
            if(!isConn()){ MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION); break; }
            std::string n=selectedName(g_remList);
            if(n.empty()||n==".."){ break; }
            // Resolve the selected item's isDir flag from the remote listing.
            bool dirSel=false;
            for(size_t i=0;i<g_remoteList.size();++i)
                if(g_remoteList[i].name==n && g_remoteList[i].isDir){ dirSel=true; break; }
            if(!dirSel){ MessageBoxW(hwnd, DW(DK_SELECT_LOCAL).c_str(), L"craftFtp", MB_ICONINFORMATION); break; }
            std::string remote=remoteJoin(g_remoteDir,n);
            enqueue(WC_DIRSIZE,remote);
            logLine("Queued directory size: "+n);
            break; }
        case IDM_EXEC:  // macdonald-08 执行远程命令
            showExecCmd(hwnd);
            break;
        // ---- macdonald-05 传输队列管理 ----
        case IDM_Q_PAUSE:  // pause the transfer queue
            g_queuePaused=1; ResetEvent(g_resumeEvent);
            logLine("Transfer queue paused.");
            break;
        case IDM_Q_RESUME:  // resume the transfer queue
            g_queuePaused=0; SetEvent(g_resumeEvent);
            logLine("Transfer queue resumed.");
            break;
        case IDM_Q_CLEAR: {  // remove completed/failed tasks from the queue pane
            WaitForSingleObject(g_qMutex,INFINITE);
            std::vector<int> keep;
            for(int id : g_order){
                auto it=g_tasks.find(id);
                if(it!=g_tasks.end() && it->second.state!=XS_DONE && it->second.state!=XS_ERROR)
                    keep.push_back(id);
                else if(it!=g_tasks.end()) g_tasks.erase(it);
            }
            g_order=keep;
            // Rebuild the queue ListView rows for the surviving tasks.
            ListView_DeleteAllItems(g_queue);
            int row=0;
            for(int id : g_order){
                auto it=g_tasks.find(id);
                if(it==g_tasks.end()) continue;
                XferTask& t=it->second;
                int r=LvInsertUtf8(g_queue,t.name,(LPARAM)t.id);
                LvSetUtf8(g_queue,r,QCOL_STATUS,dirText(t.dir));
                LvSetUtf8(g_queue,r,QCOL_PROGRESS,fmtPct(t));
                LvSetUtf8(g_queue,r,QCOL_SIZE,fmtSize(t.total));
                LvSetUtf8(g_queue,r,QCOL_LOCAL,t.local);
                LvSetUtf8(g_queue,r,QCOL_DIR,t.dir==XD_UP?"<--":"-->");
                LvSetUtf8(g_queue,r,QCOL_REMOTE,t.remote);
                LvSetUtf8(g_queue,r,QCOL_REASON,t.reason);
                t.queueRow=r;
                ++row;
            }
            ReleaseMutex(g_qMutex);
            InvalidateRect(g_queue,nullptr,TRUE);
            logLine("Cleared completed transfers.");
            break; }
        // ---- I-14 传输调度：重排 / 限速 / 定时开始 ----
        case IDM_Q_MOVEUP: {
            int id=selectedQueueTaskId();
            if(id){ if(moveQueueTask(id,-1)) logLine("Transfer moved up."); }
            break; }
        case IDM_Q_MOVEDOWN: {
            int id=selectedQueueTaskId();
            if(id){ if(moveQueueTask(id,+1)) logLine("Transfer moved down."); }
            break; }
        case IDM_Q_RATE:
            setRateLimitDlg(hwnd);
            break;
        case IDM_Q_SCHEDULE:
            setScheduleDlg(hwnd);
            break;
        case IDM_Q_SCHEDCANCEL:
            g_schedEnabled=0; g_schedTime.clear(); g_schedFired=0;
            saveAppSettings();
            logLine("Scheduled start canceled.");
            break;
        case IDM_Q_DLDIR:      // G-07: per-task download destination
            taskSetDownloadDir(hwnd,selectedQueueTaskId());
            break;
        case IDM_Q_TASKSCHED:  // G-07: per-task scheduled start time
            taskSetSchedule(hwnd,selectedQueueTaskId());
            break;
        case IDM_KEYWIZ:  // macdonald-11 密钥管理
            showKeyWiz(hwnd);
            break;
        case IDM_AUTHMGR:  // S-03 认证配置管理
            promptAuthMgr(hwnd);
            break;
        case IDM_HOSTKEY:  // S-06 主机密钥管理
            promptHostKeyMgr(hwnd);
            break;
        case IDM_FILTER:  // macdonald-12 文件过滤
            showFileFilter(hwnd);
            break;
        case IDM_MASTER:  // macdonald-13 主密码
            showMasterPassword(hwnd);
            break;
        case IDM_SYNC:    // macdonald-06 文件夹同步
            showFolderSync(hwnd);
            break;
        case IDM_COMPARE:  // G-12 目录比较（纯对比，不执行同步）
            showFolderSync(hwnd, true);
            break;
        case IDM_XSHELL_IMPORT:   // F-08 导入 Xshell 会话（批量扫描目录）
            importXshellSessions(hwnd);
            break;
        case IDM_FILE_IMPORT:     // 文件→导入会话：文件对话框（.xsh/.xh/.xts）
            importSessionFileDlg(hwnd);
            break;
        case IDM_FILE_EXPORT:     // 文件→导出会话：每个会话一个 .xsh
            exportSessionsAsXsh(hwnd);
            break;
        case IDM_FILE_THIRDIMPORT:// 文件→第三方导入：扫描 Xshell 会话目录
            importXshellSessions(hwnd);
            break;
        case IDM_SHELL_INSTALL:   // F-08 启用资源管理器右键上传
            installShellMenu(hwnd);
            break;
        case IDM_SHELL_UNINSTALL: // F-08 禁用资源管理器右键上传
            uninstallShellMenu(hwnd);
            break;
        case IDM_SITE_OPENWIN: {  // macdonald-09 级联窗口
            int i=sessionSelIndex();
            if(i<0||(size_t)i>=g_sessions.size()){ MessageBoxW(hwnd, DW(DK_SEL_SITE).c_str(), L"craftFtp", MB_ICONINFORMATION); break; }
            auto& s=g_sessions[i];
            std::string arg=std::string("-site:")+std::to_string(i);
            setenv_local("CRAFTFTP_CASCADE_PASS",s.pass.c_str());
            wchar_t selfw[MAX_PATH]; GetModuleFileNameW(nullptr,selfw,MAX_PATH);
            std::wstring argw=utf8ToWide(arg);
            ShellExecuteW(hwnd,L"open",selfw,argw.c_str(),nullptr,SW_SHOWNORMAL);
            // The value is only needed until the child inherits the environment.
            setenv_local("CRAFTFTP_CASCADE_PASS",nullptr);
            logLine("Opened new window for site: "+s.name);
            break; }
        case IDM_SITE_SHORTCUT: {  // S-07 创建桌面快捷方式
            int i=sessionSelIndex();
            if(i<0||(size_t)i>=g_sessions.size()){ MessageBoxW(hwnd, DW(DK_SEL_SITE).c_str(), L"craftFtp", MB_ICONINFORMATION); break; }
            createSiteShortcut(hwnd,i);
            break; }
        default:   // G-10: Open With submenu items (common apps)
            if(id>=IDM_OPENWITH_APPS && id<IDM_OPENWITH_APPS+8){
                static const wchar_t* apps[]={L"notepad.exe",L"write.exe",L"mspaint.exe",L"cmd.exe",L"calc.exe"};
                int idx=id-IDM_OPENWITH_APPS;
                if(idx>=0 && idx<(int)(sizeof(apps)/sizeof(apps[0]))) openWithSelected(hwnd,wideToUtf8(apps[idx]));
            }
            break;
    }
    // ---- macdonald-04 收藏夹一键连接 ----
    // File>Bookmarks 菜单项 ID = IDM_BOOKMARK_CONN + 会话索引，在此统一接住。
    if(id>=IDM_BOOKMARK_CONN && id<IDM_BOOKMARK_CONN+IDM_BOOKMARK_MAX
       && id-IDM_BOOKMARK_CONN<(int)g_sessions.size()
       && id<IDM_SITE_OPENWIN){
        size_t i=(size_t)(id-IDM_BOOKMARK_CONN);
        auto& s=g_sessions[i];
        g_host=s.host; g_user=s.user; g_pass=s.pass; g_port=s.port; g_proto=s.proto; g_remoteDir="/";
        saveAppSettings(); SetWindowTextW(g_remPath,L"/");
        enqueue(WC_CONNECT,s.host,s.user,s.pass,s.port);
        logLine("Connecting bookmark: "+s.name+" ("+s.host+")");
    }
}
// 站点管理器右键菜单（新建/编辑/删除/连接）
static void showSiteMenu(HWND hwnd){
    // Xftp 资源 2072（Session Manager 会话/文件夹右键）逐项对齐。
    // 按节点类型分发：文件夹节点 vs 会话节点，不显示无关项。
    int sel=sessionSelIndex();
    HTREEITEM caret=(HTREEITEM)SendMessageW(g_sess,TVM_GETNEXTITEM,TVGN_CARET,0);
    int fidx=sessionFolderIndex(caret);
    bool isFolder=(fidx>=0);
    bool isSession=(sel>=0 && (size_t)sel<g_sessions.size());
    dbgLine("showSiteMenu",std::string("selected index=")+std::to_string(sel)+" folder="+std::to_string(fidx));
    HMENU m=CreatePopupMenu();
    // —— 打开组 ——
    if(isSession || (!isFolder)){
        AppendMenuW(m,MF_STRING,IDM_SITE_CONNECT,W(S_CTX_OPEN).c_str());         // 打开(O)
        AppendMenuW(m,MF_STRING,IDM_SITE_OPENWIN,W(S_CTX_NEWWIN).c_str());       // 在新窗口中打开(W)
        AppendMenuW(m,MF_STRING,IDM_CTX_OTHERPROG,W(S_CTX_OTHERPROG).c_str());   // Open with Other Program
        AppendMenuW(m,MF_STRING,IDM_CTX_OPENALL,W(S_CTX_OPENALL).c_str());       // 打开此文件夹全部会话
    }else{
        AppendMenuW(m,MF_STRING,IDM_CTX_OPENEXPLORER,W(S_CTX_OPENEXPLORER).c_str()); // 在资源管理器中打开
    }
    AppendMenuW(m,MF_STRING,IDM_CTX_COPYPATH,W(S_CTX_COPYPATH).c_str());         // 复制路径
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    // —— 剪切/复制/粘贴组 ——
    AppendMenuW(m,MF_STRING,IDM_CUT,W(S_CUT).c_str());
    AppendMenuW(m,MF_STRING,IDM_SITE_COPY,W(S_SITE_COPY).c_str());               // 复制会话（G-09）
    AppendMenuW(m,MF_STRING,IDM_PASTE,W(S_PASTE).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    // —— 快捷方式/删除/重命名/复制组 ——
    AppendMenuW(m,MF_STRING,IDM_SITE_SHORTCUT,W(S_SITE_SHORTCUT).c_str());       // 创建快捷方式(S)...
    AppendMenuW(m,MF_STRING,IDM_SITE_DEL,W(S_SITE_DEL).c_str());                 // 删除(D)
    AppendMenuW(m,MF_STRING,IDM_FOLDER_RENAME,W(S_FOLDER_RENAME).c_str());       // 重命名(R)
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    // —— 展开/收缩组（仅文件夹树级别）——
    AppendMenuW(m,MF_STRING,IDM_CTX_EXPANDALL,W(S_CTX_EXPANDALL).c_str());
    AppendMenuW(m,MF_STRING,IDM_CTX_COLLAPSEALL,W(S_CTX_COLLAPSEALL).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    // —— 新建组 ——
    { HMENU nm=CreatePopupMenu();
      AppendMenuW(nm,MF_STRING,IDM_SITE_ADD,W(S_CTX_NEWSITE).c_str());           // 会话(S)...
      AppendMenuW(nm,MF_STRING,IDM_CTX_NEWFOLDER,W(S_CTX_NEWFOLDER).c_str());    // 文件夹(F)
      AppendMenuW(m,MF_POPUP,(UINT_PTR)nm,W(S_CMD_NEW).c_str()); }
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    // —— 属性组 ——
    if(isFolder) AppendMenuW(m,MF_STRING,IDM_SITE_FOLDERPROPS,W(S_SITE_FOLDERPROPS).c_str());
    AppendMenuW(m,MF_STRING,IDM_CTX_PROPANE,W(S_CTX_PROPANE).c_str());           // 显示属性窗格
    AppendMenuW(m,MF_STRING,IDM_SITE_EDIT,W(S_SITE_EDIT).c_str());               // 属性(I)
    // 置灰：无会话选中时，打开组不可用
    if(!isSession && !isFolder){
        EnableMenuItem(m,IDM_SITE_CONNECT,MF_GRAYED);
        EnableMenuItem(m,IDM_SITE_OPENWIN,MF_GRAYED);
        EnableMenuItem(m,IDM_CTX_OTHERPROG,MF_GRAYED);
        EnableMenuItem(m,IDM_CTX_OPENALL,MF_GRAYED);
        EnableMenuItem(m,IDM_SITE_SHORTCUT,MF_GRAYED);
        EnableMenuItem(m,IDM_SITE_DEL,MF_GRAYED);
        EnableMenuItem(m,IDM_FOLDER_RENAME,MF_GRAYED);
        EnableMenuItem(m,IDM_SITE_EDIT,MF_GRAYED);
        EnableMenuItem(m,IDM_SITE_COPY,MF_GRAYED);
    }
    if(!isFolder) EnableMenuItem(m,IDM_SITE_FOLDERPROPS,MF_GRAYED);
    POINT pt; GetCursorPos(&pt);
    TrackPopupMenu(m,TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,nullptr);
    DestroyMenu(m);
}
// ---- Xftp 文件列表右键（P0，资源 362 远程 / 365 本地）----
// 按「是否选中」拆成两套菜单，不再用灰色项凑数。本地/远程各自一套。
static void showFileCtxMenu(HWND hwnd,HWND lv,bool isRemote){
    int sel=ListView_GetNextItem(lv,-1,LVNI_SELECTED);
    bool hasSel=(sel>=0);
    HMENU m=CreatePopupMenu();
    if(isRemote){
        // ===== 远程：选中项（资源 362 _RemoteFileSelect）=====
        if(hasSel){
            AppendMenuW(m,MF_STRING,IDM_DOWNLOAD,W(S_DOWNLOADM).c_str());
            AppendMenuW(m,MF_STRING,IDM_CTX_DOWNLOADDEF,W(S_CTX_DOWNLOADDEF).c_str());
            AppendMenuW(m,MF_STRING,IDM_CTX_ENQUEUE,W(S_CTX_ENQUEUE).c_str());
            AppendMenuW(m,MF_STRING,IDM_CTX_OPEN,W(S_CTX_OPEN).c_str());
            AppendMenuW(m,MF_STRING,IDM_CTX_NOTEPAD,W(S_CTX_NOTEPAD).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_COPY,W(S_COPY).c_str());
            AppendMenuW(m,MF_STRING,IDM_PASTE,W(S_PASTE).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_CTX_COPYPATH,W(S_CTX_COPYPATH).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_RENAME,W(S_RENAMEM).c_str());
            AppendMenuW(m,MF_STRING,IDM_DELETE,W(S_DELETEM).c_str());
            AppendMenuW(m,MF_STRING,IDM_CHMOD,W(S_CHMOD).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_PROPERTIES,W(S_PROPERTIES).c_str());
        }
        // ===== 远程：空白区域（资源 362 _RemoteFileNotSelect）=====
        else{
            { HMENU bm=CreatePopupMenu();
              AppendMenuW(bm,MF_STRING,IDM_CTX_BOOKMARKMGR,W(S_CTX_BOOKMARKMGR).c_str());
              AppendMenuW(bm,MF_STRING,IDM_CTX_ADDBOOKMARK,W(S_CTX_ADDBOOKMARK).c_str());
              AppendMenuW(m,MF_POPUP,(UINT_PTR)bm,W(S_CTX_BOOKMARK).c_str()); }
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            { HMENU vm=CreatePopupMenu();
              AppendMenuW(vm,MF_STRING,IDM_VIEW_BIGICON,W(S_VIEW_BIGICON).c_str());
              AppendMenuW(vm,MF_STRING,IDM_VIEW_ICON,W(S_VIEW_ICON).c_str());
              AppendMenuW(vm,MF_STRING,IDM_VIEW_LIST,W(S_VIEW_LIST).c_str());
              AppendMenuW(vm,MF_STRING,IDM_VIEW_DETAILS,W(S_VIEW_DETAILS).c_str());
              AppendMenuW(vm,MF_SEPARATOR,0,nullptr);
              AppendMenuW(vm,MF_STRING,IDM_CTX_LOGTOGGLE,W(S_CTX_LOGTOGGLE).c_str());
              AppendMenuW(m,MF_POPUP,(UINT_PTR)vm,W(S_VIEW).c_str()); }
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            { HMENU ia=CreatePopupMenu();
              AppendMenuW(ia,MF_STRING,IDM_ARRANGE_NAME,W(S_ARRANGE_NAME).c_str());
              AppendMenuW(ia,MF_STRING,IDM_ARRANGE_SIZE,W(S_ARRANGE_SIZE).c_str());
              AppendMenuW(ia,MF_STRING,IDM_ARRANGE_TYPE,W(S_ARRANGE_TYPE).c_str());
              AppendMenuW(ia,MF_STRING,IDM_ARRANGE_DATE,W(S_ARRANGE_DATE).c_str());
              AppendMenuW(m,MF_POPUP,(UINT_PTR)ia,W(S_VIEW_ICONARRANGE).c_str()); }
            AppendMenuW(m,MF_STRING,IDM_SELECTALL,W(S_SELECTALL).c_str());
            AppendMenuW(m,MF_STRING,IDM_REFRESH,W(S_REFRESH).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_PASTE,W(S_PASTE).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_CTX_COPYDIRPATH,W(S_CTX_COPYDIRPATH).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            { HMENU nm=CreatePopupMenu();
              AppendMenuW(nm,MF_STRING,IDM_MKDIR,W(S_NEWFOLDER).c_str());
              AppendMenuW(nm,MF_STRING,IDM_CMD_NEWFILE,W(S_CMD_NEWFILE).c_str());
              AppendMenuW(m,MF_POPUP,(UINT_PTR)nm,W(S_CMD_NEW).c_str()); }
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_PROPERTIES,W(S_PROPERTIES).c_str());
        }
    }else{
        // ===== 本地：选中项（资源 365 _LocalFileSelect）=====
        if(hasSel){
            AppendMenuW(m,MF_STRING,IDM_UPLOAD,W(S_UPLOADM).c_str());
            AppendMenuW(m,MF_STRING,IDM_CTX_ENQUEUE,W(S_CTX_ENQUEUE).c_str());
            AppendMenuW(m,MF_STRING,IDM_CTX_UPLOADALL,W(S_CTX_UPLOADALL).c_str());
            AppendMenuW(m,MF_STRING,IDM_CTX_OPEN,W(S_CTX_OPEN).c_str());
            AppendMenuW(m,MF_STRING,IDM_CTX_NOTEPAD,W(S_CTX_NOTEPAD).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_CTX_COPYPATH,W(S_CTX_COPYPATH).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_COPY,W(S_COPY).c_str());
            AppendMenuW(m,MF_STRING,IDM_PASTE,W(S_PASTE).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_RENAME,W(S_RENAMEM).c_str());
            AppendMenuW(m,MF_STRING,IDM_DELETE,W(S_DELETEM).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_PROPERTIES,W(S_PROPERTIES).c_str());
        }
        // ===== 本地：空白区域（资源 365 _LocalFileNotSelect）=====
        else{
            { HMENU bm=CreatePopupMenu();
              AppendMenuW(bm,MF_STRING,IDM_CTX_BOOKMARKMGR,W(S_CTX_BOOKMARKMGR).c_str());
              AppendMenuW(bm,MF_STRING,IDM_CTX_ADDBOOKMARK,W(S_CTX_ADDBOOKMARK).c_str());
              AppendMenuW(m,MF_POPUP,(UINT_PTR)bm,W(S_CTX_BOOKMARK).c_str()); }
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            { HMENU vm=CreatePopupMenu();
              AppendMenuW(vm,MF_STRING,IDM_VIEW_BIGICON,W(S_VIEW_BIGICON).c_str());
              AppendMenuW(vm,MF_STRING,IDM_VIEW_ICON,W(S_VIEW_ICON).c_str());
              AppendMenuW(vm,MF_STRING,IDM_VIEW_LIST,W(S_VIEW_LIST).c_str());
              AppendMenuW(vm,MF_STRING,IDM_VIEW_DETAILS,W(S_VIEW_DETAILS).c_str());
              AppendMenuW(vm,MF_SEPARATOR,0,nullptr);
              AppendMenuW(vm,MF_STRING,IDM_CTX_LOGTOGGLE,W(S_CTX_LOGTOGGLE).c_str());
              AppendMenuW(m,MF_POPUP,(UINT_PTR)vm,W(S_VIEW).c_str()); }
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            { HMENU ia=CreatePopupMenu();
              AppendMenuW(ia,MF_STRING,IDM_ARRANGE_NAME,W(S_ARRANGE_NAME).c_str());
              AppendMenuW(ia,MF_STRING,IDM_ARRANGE_SIZE,W(S_ARRANGE_SIZE).c_str());
              AppendMenuW(ia,MF_STRING,IDM_ARRANGE_TYPE,W(S_ARRANGE_TYPE).c_str());
              AppendMenuW(ia,MF_STRING,IDM_ARRANGE_DATE,W(S_ARRANGE_DATE).c_str());
              AppendMenuW(m,MF_POPUP,(UINT_PTR)ia,W(S_VIEW_ICONARRANGE).c_str()); }
            AppendMenuW(m,MF_STRING,IDM_SELECTALL,W(S_SELECTALL).c_str());
            AppendMenuW(m,MF_STRING,IDM_REFRESH,W(S_REFRESH).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_CTX_COPYDIRPATH,W(S_CTX_COPYDIRPATH).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_PASTE,W(S_PASTE).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            { HMENU nm=CreatePopupMenu();
              AppendMenuW(nm,MF_STRING,IDM_MKDIR,W(S_NEWFOLDER).c_str());
              AppendMenuW(nm,MF_STRING,IDM_CMD_NEWFILE,W(S_CMD_NEWFILE).c_str());
              AppendMenuW(m,MF_POPUP,(UINT_PTR)nm,W(S_CMD_NEW).c_str()); }
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,IDM_PROPERTIES,W(S_PROPERTIES).c_str());
        }
    }
    POINT pt; GetCursorPos(&pt);
    TrackPopupMenu(m,TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,nullptr);
    DestroyMenu(m);
}
// ---- macdonald-05 传输队列右键菜单 ----
static void showQueueMenu(HWND hwnd){
    // Xftp 资源 353 逐项对齐。craftFtp 扩展项（限速/上移下移/任务定时/下载到目录）
    // 保留为「传输状态(S)」之后的子菜单，不侵占 Xftp 主项。
    int sel=selectedQueueTaskId();
    HMENU m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,IDM_Q_NOWDOWN,W(S_Q_NOWDOWN).c_str());
    AppendMenuW(m,MF_STRING,IDM_Q_PAUSE,g_queuePaused?W(S_Q_PAUSED).c_str():W(S_Q_PAUSE).c_str());
    AppendMenuW(m,MF_STRING,IDM_Q_PAUSEALL,W(S_Q_PAUSEALL).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_Q_RESUME,W(S_Q_RESUME).c_str());
    AppendMenuW(m,MF_STRING,IDM_Q_RESUMEALL,W(S_Q_RESUMEALL).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_Q_CANCEL,W(S_Q_CANCEL).c_str());
    AppendMenuW(m,MF_STRING,IDM_Q_CANCELALL,W(S_Q_CANCELALL).c_str());
    AppendMenuW(m,MF_STRING,IDM_Q_DELDONE,W(S_Q_DELDONE).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_Q_RETRY,W(S_Q_RETRY).c_str());   // 重新启动失败的传输
    AppendMenuW(m,MF_STRING,IDM_Q_RETRANSFER,W(S_Q_RETRANSFER).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_Q_STATUS,W(S_Q_QSTATUS).c_str());
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    { HMENU am=CreatePopupMenu();
      AppendMenuW(am,MF_STRING|MF_CHECKED,IDM_Q_AFTER_NONE,W(S_Q_AFTER_NONE).c_str());
      AppendMenuW(am,MF_STRING,IDM_Q_AFTER_DISC,W(S_Q_AFTER_DISC).c_str());
      AppendMenuW(am,MF_STRING,IDM_Q_AFTER_LOGOFF,W(S_Q_AFTER_LOGOFF).c_str());
      AppendMenuW(am,MF_STRING,IDM_Q_AFTER_SHUT,W(S_Q_AFTER_SHUT).c_str());
      AppendMenuW(m,MF_POPUP,(UINT_PTR)am,W(S_Q_AFTER).c_str()); }
    // craftFtp 扩展（保留功能，置于扩展子菜单，避免污染 Xftp 主项）
    AppendMenuA(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDM_Q_CLEAR,W(S_Q_CLEAR).c_str());
    AppendMenuW(m,MF_STRING,IDM_Q_RATE,W(S_Q_RATE).c_str());
    if(g_queuePaused) EnableMenuItem(m,IDM_Q_PAUSE,MF_GRAYED);
    else EnableMenuItem(m,IDM_Q_RESUME,MF_GRAYED);
    if(!sel) EnableMenuItem(m,IDM_Q_CANCEL,MF_GRAYED);
    POINT pt; GetCursorPos(&pt);
    TrackPopupMenu(m,TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,nullptr);
    DestroyMenu(m);
}

// 顶层菜单栏自绘（spec §2.1）：Xftp 的菜单栏底色 #F0F0F0、首项文字 x=28、
// 项间空隙 17px。系统默认菜单带是白色，改主题色刷不到非客户区，故顶层项用
// MF_OWNERDRAW，弹出菜单仍保留系统原生绘制。
static std::wstring TopMenuPlain(const std::wstring& s){
    std::wstring r=s;
    r.erase(std::remove(r.begin(),r.end(),L'&'),r.end());
    return r;
}
static bool TopMenuMeasure(HWND hwnd,MEASUREITEMSTRUCT* mi){
    if(!mi||mi->CtlType!=ODT_MENU) return false;
    std::wstring* sp=TopMenuLabelPtr((void*)mi->itemData);
    if(!sp) return false;
    std::wstring t=TopMenuPlain(*sp);
    HDC dc=GetDC(hwnd);
    int tw=0;
    if(dc){
        HFONT of=(HFONT)SelectObject(dc,UiFont());
        SIZE sz{}; GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&sz);
        tw=sz.cx; SelectObject(dc,of); ReleaseDC(hwnd,dc);
    }
    // Xftp 1:1：菜单文字起点 x=28/81/135/190/245/299。Windows 会在自绘
    // 项宽之外再加约 15px 默认留白，所以普通项只加 1px；首项额外补 20px
    // （rc.left=8 → 文字 x=28）。itemID 是内部句柄而非 0，用 label 地址识别。
    bool first=(sp==&g_topMenuLabels[0]);
    mi->itemWidth=tw+DPI(first?23:1);
    mi->itemHeight=DPI(20);
    return true;
}
static bool TopMenuDraw(HWND hwnd,DRAWITEMSTRUCT* ds){
    if(!ds||ds->CtlType!=ODT_MENU) return false;
    std::wstring* sp=TopMenuLabelPtr((void*)ds->itemData);
    if(!sp) return false;
    HDC dc=ds->hDC; RECT rc=ds->rcItem;
    bool sel=(ds->itemState&ODS_SELECTED)!=0;
    COLORREF bg=sel?RGB(0xE5,0xF1,0xFB):ThemeCol().menuBg;
    HBRUSH br=CreateSolidBrush(bg); FillRect(dc,&rc,br); DeleteObject(br);
    std::wstring t=TopMenuPlain(*sp);
    RECT tr=rc; tr.left+=(sp==&g_topMenuLabels[0])?DPI(20):0;
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,ThemeCol().text);
    HFONT of=(HFONT)SelectObject(dc,UiFont());
    DrawTextW(dc,t.c_str(),(int)t.size(),&tr,DT_SINGLELINE|DT_VCENTER|DT_LEFT|DT_NOPREFIX);
    SelectObject(dc,of);
    return true;
}

static LONG craftSehFilter(EXCEPTION_POINTERS* ep,UINT m,WPARAM wp);
static LRESULT CALLBACK WndProcInner(HWND hwnd,UINT m,WPARAM wp,LPARAM lp);
static LRESULT CALLBACK WndProc(HWND hwnd,UINT m,WPARAM wp,LPARAM lp){
    __try{
        return WndProcInner(hwnd,m,wp,lp);
    } __except(craftSehFilter(GetExceptionInformation(),m,wp)){
        return DefWindowProcW(hwnd,m,wp,lp);
    }
}
static LRESULT CALLBACK WndProcInner(HWND hwnd,UINT m,WPARAM wp,LPARAM lp){
    switch(m){
        case WM_NCCALCSIZE: {
            // 把客户区下边界扩到窗口底 8px：窗口最底部不再画任何色带，
            // 这 8px 由状态栏以 #F0F0F0 填充。若不留这段扩展，Win11 会在
            // 窗口底边露出 DWM 边框线（用户明确不要最底部横线）。
            if(wp){
                LRESULT r=DefWindowProcW(hwnd,m,wp,lp);
                NCCALCSIZE_PARAMS* p=(NCCALCSIZE_PARAMS*)lp;
                p->rgrc[0].bottom += DPI(8);
                return r;
            }
            break; }
        case WM_CREATE:
             // S-09: materialise the initial tab before any layout/control code
             // reads the active-tab aliases (g_host/g_localDir/g_ftp ...).
             ensureTab(0); tabSwitch(0);
             // 命令行自动连接：延迟到 WM_APP_AUTORUN，避免 WM_CREATE 期间
             // BuildLangMenu 等抛出 C++ 异常导致后续分支（含 auto-connect）被
             // SEH 跳过。窗口完全就绪后由 WM_APP_AUTORUN 触发。
             { FILE* f=diagOpen("craftFtp_debug.log","a");
               if(f){ fprintf(f,"[WM_CREATE] autorun idx=%d hostlen=%zu sess=%zu\n",
                    g_autorunSiteIndex, g_autorunSite.host.size(), g_sessions.size()); fclose(f); } }
             if(!g_autorunSite.host.empty() || g_autorunSiteIndex>=0)
             { FILE* f=diagOpen("craftFtp_debug.log","a");
               if(f){ fprintf(f,"[WM_CREATE] posting WM_APP_AUTORUN\n"); fclose(f); }
                 PostMessageW(hwnd,WM_APP_AUTORUN,0,0); }
             g_thumbHwnd=hwnd;      // P-02: background thumbnails post to this window
             buildLayout(hwnd);
             doLayout(hwnd); refreshLocal();
             dockPaneRefresh();       // Xftp: right pane starts blank until a session tab docks
            rebuildThemeBrushes();   // L-09: 初始化系统控件背景刷（按加载的主题）
            ApplyThumbMode();        // F-03: 按加载的缩略图设置选择 ImageList
            DragAcceptFiles(hwnd,TRUE);  // enable file drag-and-drop onto the window
            registerDropTargets(hwnd);   // I-08: IDropTarget on both file panes
            { // attach the top menu bar, built from the active language strings
              syncFavLabels();   // macdonald-04: refresh bookmark submenu before menu build
              HMENU mb=BuildLangMenu(hwnd);
            }
            RefreshAllHeaders(hwnd);   // set localized column headers
            RefreshToolbar(hwnd);      // set localized toolbar captions
            // §8 验收：首次运行且尚无分组时，种入 Xftp 式会话分组树
            // （Linux / 库 / 控制面板 / 此电脑 / 网络），并把现有会话挂到分组下，
            // 使会话栏呈现「≥3 个可展开分组」。保存后 g_folders 非空，下次启动不再重复。
            if (g_folders.empty()) seedXftpSessionTree();
            // 会话树：填充分组节点 + 会话。Xftp 启动时不选中任何具体会话，
            // 「所有会话」节点处于汇总态，属性表显示 名称/类型/子项目/...。
            sessionTreeBuild();
            sessionPropsFill(-1);
            qcDefSessRefresh();   // S-07: populate the default-session dropdown
            // 输入法：默认启用，保证路径/主机/账号/密码等输入框可正常输入（含中文）。
            // 早期为规避老版系统 IME 钩住控件绘制导致崩溃而整体禁用；现列表已不用
            // custom-draw，无需禁用，恢复默认 IME 行为。
            // 自动连接改由 WM_APP_AUTORUN 处理（窗口完全就绪后），避免 WM_CREATE
            // 期间 BuildLangMenu 等抛 C++ 异常导致后续分支被 SEH 跳过。
            SetTimer(hwnd,1,1000,nullptr);   // P2#38 keep-alive tick
            SetTimer(hwnd,2,120,nullptr);    // T-08 conflict-prompt poll
            return 0;
        case WM_TIMER:
            if(g_testDirRetry && wp==kTestDirRetryTimer){ testDirRetryTick(hwnd); return 0; } // TEMP TEST HOOK
            if(wp==4){   // P-: one listing refresh per completed-transfer burst
                KillTimer(hwnd,4); g_listRefreshPending=false;
                // Refresh the tab docked to each physical pane, not just the
                // focused tab. Stable tab ids keep listings in their own pane.
                refreshPane(0); refreshPane(1);
                return 0;
            }
            if(wp==1){ keepAliveTick(); schedCheckTick(); return 0; }   // I-14: 1s tick also checks the scheduled start
            if(wp==2){
                // T-08 / H-07: a modal dialog re-enters the message loop. Serialize
                // prompts and drain every queued request so none is left waiting.
                if(WaitForSingleObject(g_cflReqReady,0)==WAIT_OBJECT_0){
                    if(InterlockedCompareExchange(&g_cflUiBusy,1,0)==0){
                        for(;;){
                            askConflictUI(hwnd);
                            WaitForSingleObject(g_cflMutex,INFINITE);
                            bool more=!g_cflPending.empty();
                            ReleaseMutex(g_cflMutex);
                            if(!more) break;
                            WaitForSingleObject(g_cflReqReady,0);  // drain wakeup
                        }
                        InterlockedExchange(&g_cflUiBusy,0);
                    } else {
                        SetEvent(g_cflReqReady);  // active pump will take it
                    }
                }
                // S-06: the worker raised an unknown-host-key prompt.
                if(WaitForSingleObject(g_hkReqReady,0)==WAIT_OBJECT_0){
                    for(;;){
                        askHostKeyUI(hwnd);
                        WaitForSingleObject(g_hkMutex,INFINITE);
                        bool more=!g_hkPending.empty();
                        ReleaseMutex(g_hkMutex);
                        if(!more) break;
                    }
                }
                // MFA: worker is blocked inside libssh2's keyboard-interactive
                // callback; collect the answers on the UI thread.
                if(WaitForSingleObject(g_mfaReqReady,0)==WAIT_OBJECT_0){
                    for(;;){
                        askMfaUI(hwnd);
                        WaitForSingleObject(g_mfaMutex,INFINITE);
                        bool more=!g_mfaPending.empty();
                        ReleaseMutex(g_mfaMutex);
                        if(!more) break;
                    }
                }
                return 0;
            }
            if(wp==3){
                // 拖拽 resize 期间的节流布局：最多 ~25fps，不跟着每个
                // WM_SIZE 逐像素重排全部子控件（那样会明显卡顿）。
                KillTimer(hwnd,3);
                doLayout(hwnd);
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            break;
        case WM_ENTERSIZEMOVE:
            g_inResizeMove=true;
            return 0;
        case WM_EXITSIZEMOVE:
            g_inResizeMove=false;
            KillTimer(hwnd,3);
            doLayout(hwnd);                 // 松手后做一次完整布局
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        case WM_SIZE:
            if(g_inResizeMove){
                // 拖动中只安排一次延迟布局 + 让父窗口背景跟上，避免卡顿。
                SetTimer(hwnd,3,40,nullptr);
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            doLayout(hwnd); return 0;
        case WM_DPICHANGED: {
            // V-07: Per-Monitor DPI 变化——更新缩放因子、重建字体、按系统建议
            // 矩形调整窗口，再重新布局全部子控件。
            UINT ndpi=HIWORD(wp);
            if(ndpi==0) ndpi=(UINT)LOWORD(wp);
            if(ndpi==0) break;
            g_dpi=ndpi; g_dpiScale=(float)ndpi/96.0f;
            CreateUiFont();
            RECT* pr=(RECT*)lp;
            if(pr && pr->right>pr->left && pr->bottom>pr->top){
                SetWindowPos(hwnd,nullptr,pr->left,pr->top,
                    pr->right-pr->left,pr->bottom-pr->top,
                    SWP_NOZORDER|SWP_NOACTIVATE);
            }
            doLayout(hwnd);
            InvalidateRect(hwnd,nullptr,TRUE);
            return 0;
        }
        case WM_MEASUREITEM: {
            MEASUREITEMSTRUCT* mi=(MEASUREITEMSTRUCT*)lp;
            if(!mi) break;
            // 顶层菜单栏（spec §2.1）与本地路径下拉共用 ODT_MENU，按 itemData 区分。
            if(TopMenuMeasure(hwnd,mi)) return TRUE;
            if(mi->CtlType==ODT_MENU){ localDropMeasureItem(hwnd,mi); return TRUE; }
            // Owner-draw 工具栏按钮的固定尺寸。
            if(mi->CtlType==ODT_BUTTON){ mi->itemWidth=DPI(84); mi->itemHeight=DPI(26); return TRUE; }
            break; }
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT* ds=(DRAWITEMSTRUCT*)lp;
            // 底部标签：Xftp 风格 —— 选中=蓝底白字，未选中=浅灰底深字。
            if(ds && ds->CtlType==ODT_TAB){
                HDC dc=ds->hDC; RECT rc=ds->rcItem;
                bool sel=(ds->itemState & ODS_SELECTED)!=0;
                const ThemePal& th=ThemeCol();
                COLORREF bg = sel?th.tabSel:th.tabBg;
                COLORREF fg = sel?th.tabSelText:th.tabText;
                HBRUSH b=CreateSolidBrush(bg); FillRect(dc,&rc,b); DeleteObject(b);
                wchar_t txt[64]; TCITEMW ti{}; ti.mask=TCIF_TEXT; ti.pszText=txt; ti.cchTextMax=64;
                SendMessageW(g_botTab,TCM_GETITEMW,ds->itemID,(LPARAM)&ti);
                SetBkMode(dc,TRANSPARENT); SetTextColor(dc,fg);
                DrawTextW(dc,txt,-1,&rc,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
                return TRUE;
            }
            if(ds && ds->CtlType==ODT_BUTTON){
                if(ds->hwndItem==g_qcBtn){ DrawQcBtn(ds); return TRUE; }
                DrawAddrBtn(ds); return TRUE;   // address-bar up/refresh/browse/history
            }
            // 顶层菜单栏 / 本地路径下拉：两者都是 ODT_MENU，按 itemData 区分。
            if(ds && TopMenuDraw(hwnd,ds)) return TRUE;
            if(ds && ds->CtlType==ODT_MENU){ localDropDrawItem(hwnd,ds); return TRUE; }
            // Session tree is a native TreeView; no owner-draw path needed.

            // 文件列表 owner-draw：本地/远程
            // File panes paint through NM_CUSTOMDRAW (see WM_NOTIFY).
            break; }
        // L-09: 主题化系统控件背景（Edit/Static/ComboBox/TreeView/ListBox）。
        // 列表视图走 NM_CUSTOMDRAW，不在此处理。EDIT/LISTBOX 用 listBg 底色，
        // STATIC 用窗口底色（透明标签由父背景决定，这里给不透明刷保持协调）。
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC dc=(HDC)wp;
            if(dc){
                const ThemePal& th=ThemeCol();
                // 注：占位灰字已改为在 FlatEditProc 的 WM_PAINT 里自绘并垂直居中，
                // 不再放进控件正文，故此处无需再按文本判断 placeholder 颜色。
                SetTextColor(dc,th.text);
                // 地址栏路径框：Xftp 实测为纯白底，坐在 #F0F0F0 底色带上。
                // 之前误用 #E5E8EF 让路径框发蓝灰，与基准图不符（spec §2.6）。
                if(m==WM_CTLCOLOREDIT && ((HWND)lp==g_locPath||(HWND)lp==g_remPath)){
                    static HBRUSH abLight=nullptr, abDark=nullptr;
                    COLORREF ac=(g_theme==1)?th.addrBand:th.listBg;
                    SetBkColor(dc,ac);
                    HBRUSH& aref=(g_theme==1)?abDark:abLight;
                    if(!aref) aref=CreateSolidBrush(ac);
                    return (LRESULT)aref;
                }
                // Session Manager 标题行底色 253（Xftp 比 240 灰略亮）；其它静态控件仍用 bg。
                bool titleBand=(m==WM_CTLCOLORSTATIC && (HWND)lp==g_sessTitle);
                if(titleBand){
                    static HBRUSH tbLight=nullptr, tbDark=nullptr;
                    COLORREF tc=(g_theme==1)?th.panelBg:RGB(253,253,253);
                    SetBkColor(dc,tc);
                    HBRUSH& ref=(g_theme==1)?tbDark:tbLight;
                    if(!ref) ref=CreateSolidBrush(tc);
                    return (LRESULT)ref;
                }
                SetBkColor(dc,(m==WM_CTLCOLORSTATIC)?th.bg:th.listBg);
                SetBkMode(dc,OPAQUE);
                HBRUSH br=(m==WM_CTLCOLORSTATIC)?g_themeBrushBg:
                           ((m==WM_CTLCOLORBTN)?g_themeBrushBg:g_themeBrushEdit);
                return (LRESULT)(br?br:GetStockObject(NULL_BRUSH));
            }
            return (LRESULT)GetStockObject(NULL_BRUSH);
        }
        case WM_COMMAND: {
            int id=LOWORD(wp);
            // Route top menu-bar commands (IDM_*) to the shared handler.
            if(id>=IDM_UPLOAD){ handleMenuCmd(hwnd,id); return 0; }
            dbgLine("WM_COMMAND","id="+std::to_string(id)+" notify="+std::to_string(HIWORD(wp)));
            // ---- Quick-connect bar ----
            // L-02: live session filtering; tree shrinks as the user types.
            if(id==ID_SESSION_SEARCH&&HIWORD(wp)==EN_CHANGE){
                wchar_t b[256]; GetWindowTextW(g_sessSearchCtl,b,256);
                std::wstring t=b;
                if(t!=g_sessFilter){ g_sessFilter=t; refreshSessionList(sessionSelIndex()); }
                return 0;
            }
            if(id==IDC_QC_HOST||id==IDC_QC_USER||id==IDC_QC_PASS){
                HWND hc=(HWND)lp;
                // 占位文字已改为自绘（控件正文始终是用户真实输入，见 FlatEditProc），
                // 因此聚焦/失焦都不再需要按 placeholder 文本清空或回填正文。
                // 密码框仅在「已输入真实内容」时上掩码，绝不把占位灰字涂成点。
                if(id==IDC_QC_PASS&&HIWORD(wp)==EN_KILLFOCUS){
                    wchar_t b[256]={0}; GetWindowTextW(hc,b,256);
                    LONG st=GetWindowLongPtrW(hc,GWL_STYLE);
                    if(b[0]==0) SetWindowLongPtrW(hc,GWL_STYLE,st&~ES_PASSWORD); // 空则解除掩码
                    InvalidateRect(hc,nullptr,TRUE);
                }
                if(HIWORD(wp)==EN_CHANGE){
                    if(id==IDC_QC_PASS){
                        wchar_t b[256]={0}; GetWindowTextW(hc,b,256);
                        LONG st=GetWindowLongPtrW(hc,GWL_STYLE);
                        // 有真实内容才上掩码
                        if(b[0]!=0) SetWindowLongPtrW(hc,GWL_STYLE,st|ES_PASSWORD);
                    }
                    InvalidateRect(hc,nullptr,TRUE);
                }
                return 0;
            }
            if(id==IDC_QC_DEFSESS&&HIWORD(wp)==CBN_SELCHANGE){
                // S-07: picking a saved session pre-fills the link bar.
                int sel=(int)SendMessageW(g_qcDefSess,CB_GETCURSEL,0,0);
                if(sel>=0) fillQcFromSession((int)SendMessageW(g_qcDefSess,CB_GETITEMDATA,sel,0));
                return 0;
            }
            if(id==IDC_QC_CONNECT){
                // S-09: if the current tab is already connected, put this
                // quick-connect target in a NEW tab instead of reusing the busy
                // one. The QC fields are preserved for the new tab.
                if(isConn()) tabAdd("快速连接");
                auto readQc=[](HWND hc)->std::string{ wchar_t t[256]; GetWindowTextW(hc,t,256); return wideToUtf8(t); };
                // P2#41: 快速连接栏控件在布局重建后可能被替换，缓存句柄可能失效。
                // 每次连接时按控件 ID 重新取句柄，避免读到旧控件导致“主机为空”。
                HWND qcHost=GetDlgItem(hwnd,IDC_QC_HOST);
                HWND qcUser=GetDlgItem(hwnd,IDC_QC_USER);
                HWND qcPass=GetDlgItem(hwnd,IDC_QC_PASS);
                HWND qcProto=GetDlgItem(hwnd,IDC_QC_PROTO);
                std::string host=readQc(qcHost?qcHost:g_qcHost);
                std::string user=readQc(qcUser?qcUser:g_qcUser); if(user.empty()) user="anonymous";
                std::string pass=readQc(qcPass?qcPass:g_qcPass);
                dbgLine("QC","host=["+host+"] user=["+user+"] qcHostPtr="+std::to_string((long long)(uintptr_t)qcHost));
                int pi=(int)SendMessageW(qcProto?qcProto:g_qcProto,CB_GETCURSEL,0,0); if(pi<0) pi=0;
                const char* protos[]={"FTP","SFTP","FTPS","FTPES","WEBDAV","WEBDAVS"};
                std::string proto=protos[pi];
                if(host.empty()){ MessageBoxW(hwnd, DW(DK_HOST).c_str(), L"craftFtp", MB_ICONWARNING); return 0; }
                // Accept "host:port" in the quick-connect field (Xftp allows it);
                // otherwise fall back to the protocol's well-known port.
                int port = proto=="SFTP" ? 22 : (proto=="FTPS" ? 990 : (proto=="WEBDAV" ? 80 : (proto=="WEBDAVS" ? 443 : 21)));
                { std::string::size_type colon=host.rfind(':');
                  if(colon!=std::string::npos && colon+1<host.size()){
                      std::string tail=host.substr(colon+1);
                      if(tail.find_first_not_of("0123456789")==std::string::npos){
                          int pv=atoi(tail.c_str());
                          if(pv>0&&pv<65536){ port=pv; host=host.substr(0,colon); }
                      }
                  } }
                g_host=host; g_user=user; g_pass=pass; g_port=port; g_proto=proto; g_remoteDir="/";
                saveAppSettings(); SetWindowTextW(g_remPath,L"/");
                enqueue(WC_CONNECT,host,user,pass,port);
                logLine("Connecting to "+host+" as "+user+" ("+proto+")");
                return 0;
            }
            if(id==IDC_CONNECT) { handleMenuCmd(hwnd,IDM_CONNECTDLG); return 0; }
            if(id==IDC_NEWSESSION){ handleMenuCmd(hwnd,IDM_NEWSESSION); return 0; }
            if(id==IDC_DISCONNECT){ handleMenuCmd(hwnd,IDM_DISCONNECT); return 0; }
            if(id==IDC_UPLOAD){ startUpload(hwnd); return 0; }
            if(id==IDC_DOWNLOAD){ startDownload(hwnd); return 0; }
            // L-06 address-bar buttons
            if(id==IDC_LOCUP){ navLocal(hwnd,localParent(g_localDir)); return 0; }
            if(id==IDC_LOCREFRESH){ refreshLocal(); return 0; }
            // Xftp 前进/后退
            if(id==IDC_LOCBACK){ goLocalBack(hwnd); return 0; }
            if(id==IDC_LOCFWD){ goLocalFwd(hwnd); return 0; }
            if(id==IDC_REMBACK){ goRemBack(hwnd); return 0; }
            if(id==IDC_REMFWD){ goRemFwd(hwnd); return 0; }
            if(id==IDC_REMUP){ if(isConn()) navRemote(hwnd,remoteParent(g_remoteDir)); return 0; }
            if(id==IDC_REMREFRESH){ if(isConn()) enqueue(WC_LIST_REMOTE); return 0; }
            if(id==ID_SESSION_LIST&&HIWORD(wp)==LBN_DBLCLK){
                // TreeView double-click arrives as WM_NOTIFY; kept for safety.
                sessionConnect(sessionSelIndex());
                return 0;
            }
            if((id==ID_LOCAL_PATH||id==ID_REMOTE_PATH)&&HIWORD(wp)==EN_KILLFOCUS){
                char b[1024]; { wchar_t wb[1024]; GetWindowTextW(id==ID_LOCAL_PATH?g_locPath:g_remPath,wb,1024); std::string _p=wideToUtf8(wb); strncpy(b,_p.c_str(),1023); b[1023]=0; }
                if(id==ID_LOCAL_PATH){ g_localDir=b; refreshLocal(); }
                else { g_remoteDir=b; if(isConn()) enqueue(WC_LIST_REMOTE); }
                return 0;
            }
            // 路径栏下拉：本地=Explorer 快捷位置，远程=上级+同级
            if(id==IDC_LOCDROP){ showLocalDrop(hwnd); return 0; }
            if(id==IDC_REMDROP){ showRemoteDrop(hwnd); return 0; }
            break;
        }
        case WM_NOTIFY: {
            NMHDR* nm=(NMHDR*)lp;
            // 队列列头：Xftp 实测 #E5E8EF 底 + #D3DCE6 下边线，系统 ListView
            // 表头默认是白色，这里在 Header 的 custom-draw 阶段直接接管绘制。
            if(nm->code==NM_CUSTOMDRAW && g_queue && nm->hwndFrom==ListView_GetHeader(g_queue)){
                NMCUSTOMDRAW* cd=(NMCUSTOMDRAW*)nm;
                if(cd->dwDrawStage==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW|CDRF_NOTIFYPOSTPAINT;
                if(cd->dwDrawStage==CDDS_ITEMPREPAINT){
                    HDC dc=cd->hdc; RECT rc=cd->rc;
                    HBRUSH b=CreateSolidBrush(ThemeCol().qHeader);
                    FillRect(dc,&rc,b); DeleteObject(b);
                    HDITEMW hi{}; hi.mask=HDI_TEXT;
                    wchar_t buf[80]{0}; hi.pszText=buf; hi.cchTextMax=80;
                    SendMessageW(nm->hwndFrom,HDM_GETITEMW,(WPARAM)cd->dwItemSpec,(LPARAM)&hi);
                    RECT tr=rc; tr.left+=DPI(6);
                    SetBkMode(dc,TRANSPARENT);
                    SetTextColor(dc,ThemeCol().text);
                    HFONT of=(HFONT)SelectObject(dc,TabFont());
                    DrawTextW(dc,buf,-1,&tr,DT_SINGLELINE|DT_LEFT|DT_VCENTER|DT_NOPREFIX);
                    SelectObject(dc,of);
                    return CDRF_SKIPDEFAULT;
                }
                if(cd->dwDrawStage==CDDS_POSTPAINT){
                    RECT rc=cd->rc;
                    RECT line{rc.left,rc.bottom-1,rc.right,rc.bottom};
                    HBRUSH b=CreateSolidBrush(ThemeCol().qHeaderLine);
                    FillRect(cd->hdc,&line,b); DeleteObject(b);
                    return CDRF_DODEFAULT;
                }
            }
            if(nm->idFrom==ID_SESSION_LIST&&nm->hwndFrom==g_sess){
                if(nm->code==TVN_SELCHANGEDW||nm->code==TVN_SELCHANGEDA){
                    // L-02: selection drives the property table. A folder node
                    // shows its inheritable attributes (S-02) instead of "none".
                    HTREEITEM caret=(HTREEITEM)SendMessageW(g_sess,TVM_GETNEXTITEM,TVGN_CARET,0);
                    int fidx=sessionFolderIndex(caret);
                    if(fidx>=0) sessionFolderPropsFill(fidx);
                    else sessionPropsFill(sessionSelIndex());
                    return 0;
                }
                if(nm->code==NM_DBLCLK){
                    int idx=sessionSelIndex();
                    // S-09: every session opens in its OWN tab named after the
                    // session; the default「桌面」tab stays untouched (Xftp 1:1).
                    if(idx>=0) tabNewFromSession(idx);
                    return 0;
                }
                if(nm->code==TVN_BEGINDRAG){   // G-09: start a session drag
                    NMTREEVIEW* tv=(NMTREEVIEW*)nm;
                    int idx=sessionIndexOfItem(tv->itemNew.hItem);
                    if(idx>=0){
                        g_siteDragActive=true;
                        g_siteDragSession=idx;
                        g_siteDropTarget=nullptr;
                        SetCapture(hwnd);
                    }
                    return 0;
                }
            }
            // Bottom tab switching: show the transfer queue or the log page.
            // TCM_GETCURSEL returns a *display* slot; map it to the content ID.
            if(nm->idFrom==ID_BOTTOM_TAB&&nm->code==TCN_SELCHANGE){
                int disp=(int)SendMessageW(g_botTab,TCM_GETCURSEL,0,0);
                int content=botDispToContent(disp);
                if(content>=0){ g_botPage=content;
                    ShowWindow(g_queue,g_botPage==0?SW_SHOW:SW_HIDE);
                if (g_qHeader) ShowWindow(g_qHeader,g_botPage==0?SW_SHOW:SW_HIDE);
                    ShowWindow(g_log,g_botPage==1?SW_SHOW:SW_HIDE);
                }
                return 0;
            }
            // 交替行色：本地/远程列表隔行画淡灰底（现代列表观感）。
            // 注意：必须在 subitem 阶段设 clrTextBk 才有效——item 阶段返回
            // CDRF_NOTIFYSUBITEMDRAW，再到 subitem 阶段逐项着色。
            if(nm->code==NM_CUSTOMDRAW){
                // This window uses a real WndProc, so the CDRF_* code is the
                // return value of the message (DWLP_MSGRESULT would be wrong).
                if(nm->hwndFrom==g_locList||nm->hwndFrom==g_remList){
                    NMLVCUSTOMDRAW* pcd=(NMLVCUSTOMDRAW*)nm;
                    DWORD st=pcd->nmcd.dwDrawStage;
                    if(st==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                    if(st==CDDS_ITEMPREPAINT){
                        // 系统视觉主题会忽略 clrTextBk（悬停/选中被默认蓝覆盖），
                        // 因此在 item 阶段完全接管：SKIPDEFAULT + 自己画底色/图标/文字。
                        DWORD idx=(DWORD)pcd->nmcd.dwItemSpec;
                        const ThemePal& th=ThemeCol();
                        HWND lv=nm->hwndFrom;
                        int hoverRow=(lv==g_locList)?g_locHoverRow:g_remHoverRow;
                        bool sel=ListView_GetItemState(lv,(int)idx,LVIS_SELECTED)!=0;
                        COLORREF bg;
                        if(g_theme==1) bg=sel?th.listSel:((idx%2==1)?th.listAlt:th.listBg);
                        else if(sel) bg=RGB(205,232,255);
                        // Xftp 1:1 悬停行底 #EBF4FE（spec §2.7 实测）
                        else if((int)idx==hoverRow) bg=th.listHover;
                        else bg=RGB(255,255,255);
                        HDC dc=pcd->nmcd.hdc;
                        RECT rc=pcd->nmcd.rc;
                        SetBkMode(dc,TRANSPARENT);
                        SetTextColor(dc,th.text);
                        // 1) 整行底色
                        { HBRUSH b=CreateSolidBrush(bg); FillRect(dc,&rc,b); DeleteObject(b); }
                        // 2) 逐列绘制图标与文字（按当前显示顺序，支持拖动重排）
                        int li=(lv==g_locList)?CLW_LOC:CLW_REM;
                        int ncols=g_colWCount[li];
                        HFONT of=(HFONT)SendMessageW(lv,WM_GETFONT,0,0);
                        HFONT pof=(HFONT)SelectObject(dc,of);
                        for(int s2=0;s2<ncols;++s2){
                            // P1: resolve the data-column index once. Dragging a header
                            // reorders only the DISPLAY order; ListView subitem indices stay
                            // the data index, so both the rect and the text must use it (the
                            // old code passed the display position to GetSubItemRect).
                            int col=(s2>=0&&s2<12)?g_colOrder[li][s2]:s2;
                            RECT cr; cr.top=rc.top; cr.bottom=rc.bottom;
                            if(!ListView_GetSubItemRect(lv,(int)idx,col,LVIR_BOUNDS,&cr))
                                cr.left=cr.right=0;
                            // LVIR_BOUNDS on subitem 0 returns the whole row; clamp it to the
                            // name column width so the text does not bleed across columns.
                            if(col==0 && cr.right>cr.left){
                                int cw=ListView_GetColumnWidth(lv,0);
                                if(cw>0) cr.right=cr.left+cw;
                            }
                            if(cr.right<=cr.left) continue;
                            // 图标只在名称列（数据索引 0）画
                            if(col==0){
                                LVITEMW ii{}; ii.mask=LVIF_IMAGE|LVIF_PARAM;
                                ii.iItem=(int)idx; ii.iSubItem=0;
                                ListView_GetItem(lv,&ii);
                                HIMAGELIST il=ListView_GetImageList(lv,LVSIL_SMALL);
                                if(il && ii.iImage>=0){
                                    ImageList_Draw(il,ii.iImage,dc,
                                        cr.left+DPI(2),cr.top+((cr.bottom-cr.top)-DPI(16))/2,
                                        ILD_TRANSPARENT);
                                }
                            }
                            WCHAR buf[512]; buf[0]=0;
                            ListView_GetItemText(lv,(int)idx,g_colOrder[li][s2],buf,512);
                            RECT tr=cr; tr.left+=DPI(20); tr.right-=DPI(4);
                            DrawTextW(dc,buf,-1,&tr,DT_SINGLELINE|DT_VCENTER|
                                DT_END_ELLIPSIS|DT_NOPREFIX);
                        }
                        SelectObject(dc,pof);
                        return CDRF_SKIPDEFAULT;
                    }
                    if(st==(CDDS_ITEMPREPAINT|CDDS_SUBITEM)){
                        DWORD idx=(DWORD)pcd->nmcd.dwItemSpec;
                        const ThemePal& th=ThemeCol();
                        // Xftp 1:1 实测：悬停行底色 #F0F0F0（240,240,240），
                        // 选中行底色 #CDE8FF（205,232,255）；两者都带 1px 虚线焦点框。
                        // 之前只有隔行浅灰，悬停完全没反馈、选中色也偏淡。
                        int hoverRow=(nm->hwndFrom==g_locList)?g_locHoverRow:g_remHoverRow;
                        bool sel=ListView_GetItemState(nm->hwndFrom,(int)idx,LVIS_SELECTED)!=0;
                        (void)hoverRow;(void)sel;
                        if(g_theme==1) pcd->clrTextBk=(idx%2==1)?th.listAlt:th.listBg;
                        else pcd->clrTextBk=RGB(255,255,255);
                        pcd->clrText=th.text;
                    }
                    // 选中行的 1px 虚线焦点框：在整行绘制完成后画，nmcd.rc 已是
                    // 该行的设备坐标矩形，直接用它即可（Xftp 的选中行外侧虚线）。
                    if(st==CDDS_ITEMPOSTPAINT){
                        DWORD idx=(DWORD)pcd->nmcd.dwItemSpec;
                        if(ListView_GetItemState(nm->hwndFrom,(int)idx,LVIS_SELECTED)!=0){
                            RECT full=pcd->nmcd.rc;
                            full.left+=1; full.top+=1; full.right-=1; full.bottom-=1;
                            DrawFocusRect(pcd->nmcd.hdc,&full);
                        }
                        return CDRF_DODEFAULT;
                    }
                }
                // 传输队列：进度列画真实蓝条 + 灰轨道（Xftp 1:1）。
                // 实测：进度条填充 RGB(0,138,225)，轨道 RGB(229,229,229)，
                // 条高 18px 居中于行；文字（如 32%）画在条左。
                if(nm->hwndFrom==g_queue){
                    NMLVCUSTOMDRAW* pcd=(NMLVCUSTOMDRAW*)nm;
                    DWORD st=pcd->nmcd.dwDrawStage;
                    if(st==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                    if(st==CDDS_ITEMPREPAINT) return CDRF_NOTIFYSUBITEMDRAW;
                    if(st==(CDDS_ITEMPREPAINT|CDDS_SUBITEM)){
                        DWORD idx=(DWORD)pcd->nmcd.dwItemSpec;
                        const ThemePal& th=ThemeCol();
                        int disp=pcd->iSubItem;
                        int real=(disp>=0&&disp<12)?g_colOrder[CLW_QUEUE][disp]:disp;
                        pcd->clrText=th.text;
                        if(real==QCOL_PROGRESS){
                            // 只取百分比数字绘制进度条；非"NN%"文本走默认绘制
                            WCHAR buf[64]; buf[0]=0;
                            ListView_GetItemText(g_queue,(int)idx,QCOL_PROGRESS,buf,64);
                            int pct=-1; wchar_t* pe=nullptr;
                            long v=wcstol(buf,&pe,10);
                            if(pe&&pe!=buf&&*pe==L'%') pct=(int)v;
                            if(pct>=0){
                                RECT cr; cr.top=pcd->nmcd.rc.top; cr.bottom=pcd->nmcd.rc.bottom;
                                ListView_GetSubItemRect(g_queue,(int)idx,disp,LVIR_BOUNDS,&cr);
                                HDC dc=pcd->nmcd.hdc;
                                HFONT of=(HFONT)SendMessageW(g_queue,WM_GETFONT,0,0);
                                HFONT pof=(HFONT)SelectObject(dc,of);
                                SetBkMode(dc,TRANSPARENT);
                                SetTextColor(dc,th.text);
                                RECT tr=cr; tr.left+=DPI(4); tr.right=tr.left+DPI(34);
                                WCHAR tb[16]; swprintf(tb,16,L"%d%%",pct);
                                DrawTextW(dc,tb,-1,&tr,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
                                // 进度条轨道
                                int bh=DPI(9);
                                RECT bar{tr.right+DPI(6),(cr.top+cr.bottom)/2-bh/2,
                                         cr.right-DPI(6),(cr.top+cr.bottom)/2+bh/2};
                                if(bar.right>bar.left){
                                    HBRUSH track=CreateSolidBrush(RGB(229,229,229));
                                    HBRUSH fill=CreateSolidBrush(RGB(0,138,225));
                                    RECT frc=bar;
                                    FillRect(dc,&bar,track);                 // 灰轨道
                                    int fw=(int)((bar.right-bar.left)*pct/100);
                                    if(fw>0){ frc.right=bar.left+fw; FillRect(dc,&frc,fill); }
                                    DeleteObject(track); DeleteObject(fill);
                                    // 1px 外框（Xftp 进度条细灰边）
                                    HBRUSH edge=CreateSolidBrush(RGB(200,200,200));
                                    FrameRect(dc,&bar,edge);
                                    DeleteObject(edge);
                                }
                                SelectObject(dc,pof);
                                return CDRF_SKIPDEFAULT;
                            }
                        }
                        return CDRF_DODEFAULT;
                    }
                    return CDRF_DODEFAULT;
                }
                return CDRF_DODEFAULT;
            }
            // F-07: in-place rename. F2 / slow double-click starts label edit.
            // Reject ".." (virtual parent) and the empty string; commit a real
            // rename for both panes. Only column 0 is editable.
            if(nm->code==LVN_BEGINLABELEDIT&&(nm->idFrom==ID_LOCAL_LIST||nm->idFrom==ID_REMOTE_LIST)){
                NMLVDISPINFO* di=(NMLVDISPINFO*)nm;
                std::string n=LvGetUtf8(nm->hwndFrom,di->item.iItem,0);
                if(n==".."||n.empty()) return TRUE;      // block editing the parent entry
                return FALSE;
            }
            if(nm->code==LVN_ENDLABELEDIT&&(nm->idFrom==ID_LOCAL_LIST||nm->idFrom==ID_REMOTE_LIST)){
                NMLVDISPINFO* di=(NMLVDISPINFO*)nm;
                if(di->item.pszText==nullptr) return FALSE;   // cancelled
                std::wstring nw=di->item.pszText;
                if(nw.empty()) return FALSE;
                std::string oldName=LvGetUtf8(nm->hwndFrom,di->item.iItem,0);
                std::string newName=wideToUtf8(nw);
                if(oldName==newName||oldName=="..") return FALSE;
                bool remote=(nm->idFrom==ID_REMOTE_LIST);
                if(remote){
                    if(!isConn()){ MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION); return FALSE; }
                    std::string oldPath=remoteJoin(g_remoteDir,oldName);
                    std::string newPath=remoteJoin(g_remoteDir,newName);
                    enqueue(WC_RENAME,oldPath,newPath);
                    logLine("RNFR "+oldPath+" -> "+newPath);
                } else {
                    std::string oldPath=g_localDir+R"(\)"+oldName;
                    std::string newPath=g_localDir+R"(\)"+newName;
                    if(!MoveFileW(utf8ToWide(oldPath).c_str(),utf8ToWide(newPath).c_str())){
                        MessageBoxW(hwnd, DW(DK_DEL_FAIL).c_str(), L"craftFtp", MB_ICONERROR);
                    }
                    refreshLocal();
                }
                return TRUE;
            }
            if(nm->idFrom==ID_LOCAL_LIST&&nm->code==NM_DBLCLK){
                int i=ListView_GetNextItem(g_locList,-1,LVNI_SELECTED);
                if(i>=0){ std::string n=LvGetUtf8(g_locList,i,0);
                    // 「..」上级目录项：跳到 parentPath（listLocal 里已算好，含盘根保护）
                    if(n==".."&&i<(int)g_localList.size()&&!g_localList[i].parentPath.empty()){
                        g_localDir=g_localList[i].parentPath;
                        SetWindowTextW(g_locPath,utf8ToWide(g_localDir).c_str());
                        refreshLocal(); break;
                    }
                    // 中文/非 ASCII 路径必须走 W 版 API：g_localDir 与 n 都是 UTF-8，
                    // 拼成 ANSI 路径传给 GetFileAttributesA 会在 GBK 代码页下变乱码。
                    std::string p=g_localDir+"\\"+n; std::wstring wp=utf8ToWide(p);
                    DWORD a=GetFileAttributesW(wp.c_str());
                    if((a!=INVALID_FILE_ATTRIBUTES) && (a&FILE_ATTRIBUTE_DIRECTORY)){
                        g_localDir=p; SetWindowTextW(g_locPath,utf8ToWide(p).c_str()); refreshLocal();
                    } else {
                        // 双击文件=传输到对侧当前目录（弹窗确认），不再本地打开。
                        dblClickTransfer(hwnd, g_locList);
                    }
                }
                return 0;
            }
            if(nm->idFrom==ID_REMOTE_LIST&&nm->code==NM_DBLCLK){
                int i=ListView_GetNextItem(g_remList,-1,LVNI_SELECTED);
                { std::string n0=(i>=0)?LvGetUtf8(g_remList,i,0):std::string("<none>");
                  dbgLine("remDbl",std::string("idx=")+std::to_string(i)+" name="+n0); }
                if(i>=0){ std::string n=LvGetUtf8(g_remList,i,0);
                    // M-: never re-parse a bare filename as a LIST line —
                    // "data.txt" starts with 'd' and was treated as a directory.
                    bool isDir=false;
                    for(const auto& f:g_remoteList) if(f.name==n){ isDir=f.isDir; break; }
                    if(isDir){ g_remoteDir=remoteJoin(g_remoteDir,n); SetWindowTextW(g_remPath,utf8ToWide(g_remoteDir).c_str()); enqueue(WC_LIST_REMOTE); }
                    else { dblClickTransfer(hwnd, g_remList); }
                }
                return 0;
            }
            // G-08: persist column widths when the user finishes dragging a
            // column boundary. The ListView's header is its child; HDN_ENDTRACK
            // arrives with hwndFrom = header control and idFrom = ListView id.
            if(nm->code==HDN_ENDTRACK){
                int list=-1;
                if(nm->hwndFrom==ListView_GetHeader(g_locList)) list=CLW_LOC;
                else if(nm->hwndFrom==ListView_GetHeader(g_remList)) list=CLW_REM;
                else if(nm->hwndFrom==ListView_GetHeader(g_queue)) list=CLW_QUEUE;
                if(list>=0){
                    NMHEADERW* nh=(NMHEADERW*)nm;
                    int idx=nh->iItem, w=nh->pitem?nh->pitem->cxy:0;
                    if(idx>=0 && idx<g_colWCount[list]){
                        if(w>0) g_colW[list][idx]=w;
                        saveAppSettings();
                        return 0;
                    }
                }
            }
            // G-08: persist column display order after a header drag-reorder.
            // HDS_DRAGDROP makes the header deliver HDN_ITEMCHANGEDW when a
            // column slot changes; skip programmatic rewrites (RefreshAllHeaders).
            if(nm->code==HDN_ITEMCHANGEDW && !g_inRefreshHeaders){
                int list=-1;
                if(nm->hwndFrom==ListView_GetHeader(g_locList)) list=CLW_LOC;
                else if(nm->hwndFrom==ListView_GetHeader(g_remList)) list=CLW_REM;
                else if(nm->hwndFrom==ListView_GetHeader(g_queue)) list=CLW_QUEUE;
                if(list>=0){
                    // Refresh g_colOrder from the header's live order and persist.
                    HWND lv= list==CLW_LOC?g_locList : list==CLW_REM?g_remList : g_queue;
                    int ord[9]={0};
                    ListView_GetColumnOrderArray(lv,g_colWCount[list],ord);
                    for(int i=0;i<g_colWCount[list];++i) g_colOrder[list][i]=ord[i];
                    saveAppSettings();
                    return 0;
                }
            }
            // I-05: click a column header to sort that pane.
            if(nm->code==LVN_COLUMNCLICK&&(nm->idFrom==ID_LOCAL_LIST||nm->idFrom==ID_REMOTE_LIST)){
                NMLISTVIEW* nv=(NMLISTVIEW*)nm;
                applySort(hwnd,nv->hdr.idFrom==ID_REMOTE_LIST?g_remList:g_locList,nv->iSubItem);
                return 0;
            }
            if(nm->code==NM_RCLICK){
                if(nm->idFrom==ID_LOCAL_LIST) showFileCtxMenu(hwnd,g_locList,false);
                else if(nm->idFrom==ID_REMOTE_LIST) showFileCtxMenu(hwnd,g_remList,true);
                else if(nm->idFrom==ID_QUEUE_LIST){   // macdonald-05
                    // I-14: select the row that was right-clicked so the
                    // Move Up / Move Down menu items act on it.
                    NMITEMACTIVATE* nma=(NMITEMACTIVATE*)nm;
                    if(nma->iItem>=0){ ListView_SetItemState(g_queue,nma->iItem,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED); }
                    showQueueMenu(hwnd);
                }
                return 0;
            }
            // Progress bars are native PROGRESS_CLASSA controls embedded per row
            // (see queueAdd/queueUpdateBar). We intentionally avoid NM_CUSTOMDRAW
            // owner-draw because system IMEs (e.g. QQPinyin) hook ListView custom
            // Unhandled notifications must report "not handled" (0), otherwise
            // reflected messages such as LVN_GETINFOTIP get a bogus result.
            SetWindowLongPtr(hwnd,DWLP_MSGRESULT,0);
            return 0;
        }
        // 站点管理器右键菜单：右键点击会话列表时，先选中该点击处的站点，再弹菜单。
        // Session pane context menu. WM_CONTEXTMENU carries screen coords; hit-test
        // the TreeView so a right-click selects the item under the cursor first.
        case WM_CONTEXTMENU: {
            HWND target=(HWND)wp;
            if(target==g_sess){
                POINT pt; pt.x=(short)LOWORD(lp); pt.y=(short)HIWORD(lp);
                if(pt.x==-1&&pt.y==-1){ /* keyboard invocation: keep selection */ }
                else {
                    ScreenToClient(g_sess,&pt);
                    TVHITTESTINFO ht{}; ht.pt=pt;
                    HTREEITEM h=(HTREEITEM)SendMessageW(g_sess,TVM_HITTEST,0,(LPARAM)&ht);
                    if(h) SendMessageW(g_sess,TVM_SELECTITEM,TVGN_CARET,(LPARAM)h);
                }
                showSiteMenu(hwnd);
                return 0;
            }
            break;
        }
        case WM_APP_LOG: { std::string* s=(std::string*)lp; logLine(*s,(int)wp); delete s; return 0; }
        case WM_APP_AUTORUN: {   // WM_CREATE 就绪后：执行命令行自动连接（绕过 WM_CREATE SEH 中断）
            { FILE* f=diagOpen("craftFtp_debug.log","a");
              if(f){ fprintf(f,"[WM_APP_AUTORUN] idx=%d sess=%zu\n", g_autorunSiteIndex, g_sessions.size()); fclose(f); } }
            if(g_autorunSiteIndex>=0 && g_autorunSiteIndex<(int)g_sessions.size()){
                // P1#23: a cascade window restores the full session (password comes
                // from the inherited environment, not the command line).
                Session& s2=g_sessions[g_autorunSiteIndex];
                if(!g_autorunSite.pass.empty() && !mpIsEncrypted(s2.passStored))
                    s2.pass=g_autorunSite.pass;
                sessionConnect(g_autorunSiteIndex);
            } else if(!g_autorunSite.host.empty()){
                g_host=g_autorunSite.host; g_user=g_autorunSite.user;
                g_pass=g_autorunSite.pass; g_port=g_autorunSite.port; g_proto=g_autorunSite.proto;
                g_remoteDir = g_autorunRemoteDir.empty() ? "/" : g_autorunRemoteDir;
                SetWindowTextW(g_remPath,utf8ToWide(g_remoteDir).c_str());
                enqueue(WC_CONNECT,g_host,g_user,g_pass,g_port);
                logLine("Cascade connect: "+g_host+" as "+g_user);
            }
            return 0;
        }
        case WM_APP_AUTOFAIL:
            g_exitCode=1;
            if(g_autorunExit) PostMessage(hwnd,WM_CLOSE,0,0);
            return 0;
        case WM_APP_CONNFAIL: {
            std::string* s=(std::string*)lp;
            if(s){
                MessageBoxW(hwnd,utf8ToWide(*s).c_str(),L"craftFtp",MB_ICONERROR);
                delete s;
            }
            return 0;
        }
        case WM_APP_AUTOUPLOAD: {
            // M-: scripted --upload enqueues from the worker were marshalled here.
            auto* port=(int*)lp;
            if(port){ i12MaybeAutoUpload(hwnd,*port); delete port; }
            return 0;
        }
        case WM_APP_LISTING: {
            // H-08: the results are posted from the worker as a heap vector;
            // swap them into the tab cache on the UI thread only.
            unsigned long long tabId=(unsigned long long)wp>>1;
            int side=(int)(wp&1), tab=tabIndexById(tabId);
            auto* posted=(std::vector<FileInfo>*)lp;
            if(tab>=0 && posted){
                if(side==1) g_tabs[tab]->remoteList.swap(*posted);
                else        g_tabs[tab]->localList.swap(*posted);
            }
            delete posted;
            // If the user switched tabs or closed the source, never paint into
            // the newly active session's panes.
            if(tab<0 || tab!=g_activeTab) return 0;
            // Xftp dual-pane: paint the listing into the physical pane the active
            // tab is docked to. A remote tab docked left shows its remote list in
            // the LEFT ListView; the old code always used side (remote=>right).
            int dock=g_tabs[tab]->pane;
            HWND targetList=dock?g_remList:g_locList;
            std::vector<FileInfo>& data=side?g_remoteList:g_localList;
            { int pi=paneIdx(targetList); if(g_sortCol[pi]>=0) sortPane(targetList,data,g_sortCol[pi],g_sortAsc[pi]); }
            populateListView(targetList,data);
            if(side==1){
                // 缓存本次列出的目录内容，供路径栏下拉取「同级」目录。
                { std::string d=g_remoteDir; if(d.empty()) d="/";
                  while(d.size()>1 && d[d.size()-1]=='/') d.erase(d.size()-1);
                  g_remoteListCache[d]=g_remoteList; }
            }
            updateStatus(g_status,"",data);
            return 0;
        }
        case WM_APP_ASSETS: { // worker -> UI: JumpServer asset enumeration done
            auto* vec=(std::vector<AssetEntry>*)lp;
            if(vec){ g_assetServers.swap(*vec); delete vec; }
            dbgLine("SFTP-ASSETS","UI got "+std::to_string(g_assetServers.size())+" assets owner="+g_assetOwner);
            // Auto-navigate to the last asset the user entered for this host+user.
            // Only honour paths that look like a bastion asset so we never jump to
            // a stale arbitrary path from a previous session.
            if(!g_assetServers.empty() && !g_assetOwner.empty()){
                std::string last=assetLoadLast(g_assetOwner);
                if(!last.empty() && (last.rfind("/Favorite/",0)==0 || last.rfind("/Default/",0)==0)){
                    dbgLine("SFTP-ASSETS","auto-nav to remembered asset "+last);
                    navRemote(hwnd,last);
                }
            }
            return 0;
        }
        case WM_APP_QPROG: { // worker -> progress of the active task
            struct P{int id;unsigned long long done,total;double kbps;};
            P* p=(P*)lp;
            WaitForSingleObject(g_qMutex,INFINITE);
            auto it=g_tasks.find(p->id);
            if(it!=g_tasks.end()){
                it->second.done=p->done; it->second.kbps=p->kbps;
                if(p->total) it->second.total=p->total;
                if(it->second.state==XS_QUEUED) it->second.state=XS_ACTIVE;
                int row=it->second.queueRow;
                char sb[128]; sprintf(sb,"%s / %s  %.0f KB/s",fmtSize(it->second.done).c_str(),
                    it->second.total?fmtSize(it->second.total).c_str():"?", it->second.kbps);
                LvSetUtf8(g_queue,row,3,sb);
                LvSetUtf8(g_queue,row,2,fmtPct(it->second));
                queueUpdateBar(p->id);
            }
            ReleaseMutex(g_qMutex);
            InvalidateRect(g_queue,nullptr,FALSE);
            delete p; return 0; }
        case WM_APP_QSTATE: { // worker -> state change (active/done/error)
            QStateMsg* s=(QStateMsg*)lp;
            WaitForSingleObject(g_qMutex,INFINITE);
            auto it=g_tasks.find(s->id);
            bool terminal=false, duplicate=false, stale=false, deferredDir=false;
            int taskGeneration=(it!=g_tasks.end())?it->second.generation:0;
            if(it!=g_tasks.end() && s->generation && it->second.generation!=s->generation) stale=true;
            if(it!=g_tasks.end() && !stale && !s->synthetic){
                terminal=(s->st==XS_DONE||s->st==XS_ERROR);
                duplicate=terminal && it->second.finishPosted && it->second.state==s->st;
                if(it->second.isDir && terminal &&
                   !(it->second.scanDone && it->second.pendingScans==0 && it->second.pendingChildren==0)){
                    // A scan/list error can arrive before recursion finishes.
                    // Record failure, but keep this directory open for its
                    // outstanding scans/children and do not settle its parent.
                    if(s->st==XS_ERROR) it->second.aggregateError=true;
                    else if(s->st==XS_DONE && it->second.state!=XS_ERROR) it->second.state=XS_ACTIVE;
                    if(s->st==XS_ERROR) it->second.state=XS_ERROR;
                    deferredDir=terminal;
                    updateTaskRow(s->id);
                } else {
                    it->second.state=s->st;
                    if(s->st==XS_ERROR) it->second.aggregateError=true;
                    if(s->st==XS_DONE) it->second.done=it->second.total?it->second.total:it->second.done;
                    if(terminal) it->second.finishPosted=true;
                    updateTaskRow(s->id);
                    if(terminal && it->second.parentId &&
                       it->second.parentSettledGeneration!=it->second.generation){
                        int pid=it->second.parentId;
                        it->second.parentSettledGeneration=it->second.generation;
                        auto par=g_tasks.find(pid);
                        if(par!=g_tasks.end()){
                            if(it->second.aggregateError || s->st==XS_ERROR) par->second.aggregateError=true;
                            if(par->second.pendingChildren>0) par->second.pendingChildren--;
                        }
                        maybeFinishDirectoryTask(pid);
                    }
                    if(it->second.isDir && terminal){
                        // Directory completion is announced once by the
                        // aggregator's synthetic message, after scans and
                        // children are truly finished.
                        duplicate=true;
                        maybeFinishDirectoryTask(s->id,s->generation);
                    }
                }
            }
            if(it!=g_tasks.end() && !stale && s->synthetic){
                // maybeFinishDirectoryTask() marks the row before posting.
                // That is not a duplicate: this posted message is the one
                // UI notification for sound/open-with/autorun callbacks.
                duplicate=!(it->second.finishPosted && it->second.state==s->st &&
                            (s->st==XS_DONE || s->st==XS_ERROR));
            }
            if(stale || deferredDir) duplicate=true;
            ReleaseMutex(g_qMutex);
            InvalidateRect(g_queue,nullptr,FALSE);
            // I-15: notification sound on transfer completion / failure (Xftp behavior).
            // Beep only for the state we arrived at; worker posts XS_DONE/XS_ERROR exactly
            // once per task, so no duplicate beep for the same transition.
            if(!duplicate){
            if(s->st==XS_DONE && g_soundDone) MessageBeep(MB_ICONASTERISK);
            else if(s->st==XS_ERROR && g_soundError) MessageBeep(MB_ICONHAND);
            // G-10: Open With — when the temp download finishes, launch the app.
            if(s->st==XS_DONE||s->st==XS_ERROR) openWithOnDone(s->id, s->st==XS_DONE);
            // I-12: scripted transfer --exit. When the --upload task finishes
            // and --exit was given, close the app so a batch script can proceed.
            if(s->st==XS_ERROR && (s->id==g_autorunUploadTaskId ||
                std::find(g_autorunTaskIds.begin(),g_autorunTaskIds.end(),s->id)!=g_autorunTaskIds.end()))
                g_exitCode=1;
            if(g_autorunUploadTaskId>0 && s->id==g_autorunUploadTaskId &&
               (s->st==XS_DONE||s->st==XS_ERROR)){
                g_autorunUploadTaskId=0;
                if(g_autorunExit) PostMessage(hwnd,WM_CLOSE,0,0);
            } else if(g_autorunUploadTaskId==-1 &&
                      (s->st==XS_DONE||s->st==XS_ERROR) && !s->synthetic &&
                      (!s->generation || s->generation==taskGeneration)){
                auto ai=std::find(g_autorunTaskIds.begin(),g_autorunTaskIds.end(),s->id);
                if(ai!=g_autorunTaskIds.end()){
                    g_autorunTaskIds.erase(ai);
                    if(g_autorunTaskIds.empty()){
                        g_autorunUploadTaskId=0;
                        if(g_autorunExit) PostMessage(hwnd,WM_CLOSE,0,0);
                    }
                }
            }
            // ---- Direct Edit (macdonald-01): edit-download finished -> open editor ----
            // F-01: only act on a terminal state (XS_DONE/XS_ERROR). runDownload
            // posts XS_ACTIVE before XS_DONE/XS_ERROR; treating that intermediate
            // state as a failure here used to fire a spurious "download failed"
            // dialog and abort the edit before the file was even transferred
            // (the later XS_DONE was then ignored).
            if(s->id==g_editTaskId && g_edit.active){
                if(s->st==XS_DONE){
                g_editTaskId=-1; // consume
                    // capture mtime as baseline before opening editor
                    HANDLE f=CreateFileW(utf8ToWide(g_edit.localTmp).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
                    if(f!=INVALID_HANDLE_VALUE){ GetFileTime(f,nullptr,nullptr,&g_edit.downloadTime); CloseHandle(f); }
                    // F-01: open the editor. If an editor path is configured,
                    // launch it directly (CreateProcess) so the user can pin a
                    // specific editor; otherwise fall back to the system default
                    // association via ShellExecute. In both cases we capture the
                    // process id so editWatchThread can wait for it to close.
                    bool editorLaunched=false;
                    if(!g_editorPath.empty()){
                        std::wstring editor=utf8ToWide(g_editorPath);
                        std::wstring file=utf8ToWide(g_edit.localTmp);
                        std::wstring cmd=L"\""+editor+L"\" \""+file+L"\"";
                        STARTUPINFOW si{}; si.cb=sizeof(si);
                        PROCESS_INFORMATION pi{};
                        if(CreateProcessW(nullptr,(LPWSTR)cmd.c_str(),nullptr,nullptr,FALSE,
                                          CREATE_NEW_CONSOLE,nullptr,nullptr,&si,&pi)){
                            g_edit.editPid=pi.dwProcessId;
                            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
                            editorLaunched=true;
                        }
                    }
                    if(!editorLaunched){
                        SHELLEXECUTEINFOA sei{}; sei.cbSize=sizeof(sei);
                        sei.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;
                        sei.hwnd=g_mainHwnd; sei.lpVerb="open";
                        sei.lpFile=g_edit.localTmp.c_str();
                        sei.nShow=SW_SHOWNORMAL;
                        if(ShellExecuteExA(&sei) && sei.hProcess){
                            g_edit.editPid=GetProcessId(sei.hProcess);
                            CloseHandle(sei.hProcess);
                            editorLaunched=true;
                        }
                    }
                    if(editorLaunched){
                        logLine("Editing: "+g_edit.fileName);
                        {   // P1: close the handle; editWatchThread runs detached
                            HANDLE th=CreateThread(nullptr,0,editWatchThread,nullptr,0,nullptr);
                            if(th) CloseHandle(th);
                        }
                    } else {
                        MessageBoxW(g_mainHwnd, DW(DK_EDITOR_OPEN).c_str(), L"craftFtp", MB_ICONERROR);
                        g_edit.active=false;
                    }
                } else if(s->st==XS_ERROR){
                    g_editTaskId=-1; // consume the failed task
                    g_edit.active=false;
                    MessageBoxW(g_mainHwnd, DW(DK_EDIT_DL_FAIL).c_str(), L"craftFtp", MB_ICONERROR);
                }
                // XS_ACTIVE (or any other intermediate state): keep waiting for
                // the terminal state; do not touch g_edit here.
            }
            } // !duplicate side effects
            delete s;
            return 0; }
        case WM_APP_DIRSCAN: {
            DirScanMsg* sm=(DirScanMsg*)lp;
            WaitForSingleObject(g_qMutex,INFINITE);
            auto it=g_tasks.find(sm->id);
            if(it!=g_tasks.end() && (!sm->generation || it->second.generation==sm->generation)){
                it->second.scanDone=true; it->second.scanPosted=true;
                // Every recursive walk shares the top-level directory task.
                if(it->second.pendingScans>0) it->second.pendingScans--;
                if(!sm->ok) it->second.aggregateError=true;
                updateTaskRow(sm->id);
                maybeFinishDirectoryTask(sm->id,sm->generation);
            }
            ReleaseMutex(g_qMutex);
            delete sm; return 0; }
        case WM_APP_ADDDL: { // I-07: worker -> UI "add one download task" (queueAdd is a UI op)
            DownloadAddMsg* dd=(DownloadAddMsg*)lp;
            bool current=true;
            if(dd->parentId){
                WaitForSingleObject(g_qMutex,INFINITE);
                auto pt=g_tasks.find(dd->parentId);
                if(pt==g_tasks.end() || (dd->generation && pt->second.generation!=dd->generation)) current=false;
                ReleaseMutex(g_qMutex);
            }
            if(current){
                int tid=queueAdd(g_mainHwnd,XD_DOWN,dd->name,dd->local,dd->remote,dd->size,dd->parentId,false,dd->mtime);
                // queueAdd inherits the parent's stable tab/epoch. Pass the
                // explicit tab as well for top-level/robustness and never use
                // whichever tab happens to be active in the UI right now.
                // Do NOT pass dd->generation: this is a brand-new task whose own
                // attempt counter starts at 0. Handing it the parent directory's
                // retry generation makes runDownload() treat the child as stale,
                // so it returns without transferring or posting a terminal
                // state and the parent's pendingChildren never reaches zero.
                enqueue(WC_DOWNLOAD,dd->remote,dd->local,dd->name,dd->port,tid,false,dd->tabId);
            }
            delete dd; return 0; }
        case WM_APP_XFER: { std::pair<std::string,unsigned long long>* p=(std::pair<std::string,unsigned long long>*)lp;
            char b[700]; snprintf(b,sizeof(b),"%s %s (%s)",L(S_STATUS_TRANS),p->first.c_str(),fmtSize(p->second).c_str()); statusSet(0,b); delete p; return 0; }
        // ---- Direct Edit (macdonald-01) ----
        case WM_APP_EDIT_UPLOAD: {
            // Editor closed and file was modified -> confirm before uploading back.
            if(g_edit.active && isConn()){
                // F-01: second confirmation before pushing the edited file back.
                std::wstring q=DW(DK_EDIT_CONFIRM)+L" \""+utf8ToWide(g_edit.fileName)+L"\"?";
                if(MessageBoxW(g_mainHwnd,q.c_str(),DW(DK_CONFIRM).c_str(),MB_YESNO|MB_ICONQUESTION)!=IDYES){
                    DeleteFileW(utf8ToWide(g_edit.localTmp).c_str());
                    logLine("Direct edit (discarded): "+g_edit.fileName);
                    g_edit.active=false;
                    return 0;
                }
                unsigned long long total=0;
                WIN32_FILE_ATTRIBUTE_DATA fa{};
                if(GetFileAttributesExA(g_edit.localTmp.c_str(),GetFileExInfoStandard,&fa))
                    total=((unsigned long long)fa.nFileSizeHigh<<32)|fa.nFileSizeLow;
                int tid=queueAdd(g_mainHwnd,XD_UP,g_edit.fileName,g_edit.localTmp,g_edit.remotePath,total);
                enqueue(WC_UPLOAD,g_edit.localTmp,g_edit.remotePath,g_edit.fileName,g_port,tid);
                logLine("Direct edit (upload back): "+g_edit.fileName);
                g_edit.active=false;
            } else {
                g_edit.active=false;
            }
            return 0; }
        case WM_APP_EDIT_DONE: {
            // Editor closed without changes -> cleanup only
            if(g_edit.active){
                DeleteFileW(utf8ToWide(g_edit.localTmp).c_str());
                logLine("Direct edit (no changes): "+g_edit.fileName);
                g_edit.active=false;
            }
            return 0; }
        case WM_APP_DONE: {
            // P-: a pool transfer posts DONE twice and a batch posts once per
            // file. Coalesce the expensive full re-list into one per burst.
            if(!g_listRefreshPending){
                g_listRefreshPending=true;
                SetTimer(hwnd,4,300,nullptr);
            }
            statusSet(0,L(S_READY)); return 0;
        }
        case WM_APP_DIRSIZE: {   // G-14: worker finished du; show the total.
            struct DS{std::string path; unsigned long long size; bool ok; std::string msg;};
            DS* ds=(DS*)lp;
            if(ds){
                if(ds->ok){
                    char msg[256]; snprintf(msg,sizeof(msg),"%s\n\nTotal: %s (%llu bytes)",
                        ds->path.c_str(), fmtSize(ds->size).c_str(), ds->size);
                    MessageBoxW(hwnd, utf8ToWide(msg).c_str(), DW(DK_CONFIRM).c_str(), MB_ICONINFORMATION);
                    logLine("Directory size "+ds->path+" = "+fmtSize(ds->size));
                } else {
                    MessageBoxW(hwnd, utf8ToWide("du failed: "+ds->msg).c_str(), DW(DK_CONFIRM).c_str(), MB_ICONWARNING);
                }
                delete ds;
            }
            return 0;
        }
        case WM_APP_SEARCH: {   // G-05: recursive search results.
            struct Hit{std::string path; std::string name; bool isDir;};
            struct SR{std::string root; std::string needle; std::vector<Hit> hits;};
            SR* sr=(SR*)lp;
            if(sr){
                if(sr->hits.empty()){
                    MessageBoxW(hwnd, DW(DK_NO_MATCH).c_str(), L"craftFtp", MB_ICONINFORMATION);
                } else {
                    // Show the matches in the remote pane, highlighting the first.
                    std::vector<FileInfo> shown;
                    for(auto&h: sr->hits){ FileInfo fi; fi.name=h.name; fi.size=0; fi.isDir=h.isDir; fi.date=""; fi.mtime=0; fi.isLink=false; shown.push_back(fi); }
                    populateListView(g_remList,shown);
                    ListView_SetItemState(g_remList,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
                    ListView_EnsureVisible(g_remList,0,FALSE);
                    logLine("Recursive search \""+sr->needle+"\" found "+std::to_string(sr->hits.size())+" item(s)");
                }
                delete sr;
            }
            return 0;
        }
        case WM_APP_THUMB: {   // P-02: background thumbnail decoded; apply to the pane.
            ThumbMsg* tm=(ThumbMsg*)lp;
            if(tm){
                if(InterlockedCompareExchange(&g_thumbGen,0,0)==tm->gen && g_thumbImg && g_thumbImgSize==ThumbPx()){
                    // 缓存封顶：位图只增不减，跨目录浏览会耗尽进程的 GDI 上限。重建后
                    // 两个面板的行索引全部失效，必须立刻重填（重填会重新排队可见缩略图）。
                    if(g_thumbFileIdx.size()>=kThumbCacheMax){
                        thumbCacheReset();
                        populateListView(g_locList,g_localList);
                        populateListView(g_remList,g_remoteList);
                    }
                    int idx=ImageList_Add(g_thumbImg,tm->hb,nullptr);
                    if(idx>=0) g_thumbFileIdx[tm->path]=idx;
                    // P-: let the ListView locate the row instead of reading and
                    // rebuilding every name in the pane on each decoded thumbnail.
                    std::string base=tm->path;
                    size_t sl=base.find_last_of("\\/");
                    if(sl!=std::string::npos) base=base.substr(sl+1);
                    std::wstring wbase=utf8ToWide(base);
                    LVFINDINFOW fi{}; fi.flags=LVFI_STRING; fi.psz=wbase.c_str();
                    int r=ListView_FindItem(g_locList,-1,&fi);
                    if(r>=0){
                        LVITEMW ii{}; ii.mask=LVIF_IMAGE; ii.iItem=r; ii.iSubItem=0; ii.iImage=idx;
                        ListView_SetItem(g_locList,&ii);
                    }
                }
                DeleteObject(tm->hb);
                delete tm;
            }
            return 0;
        }
        case WM_DROPFILES: {
            HDROP hd=(HDROP)wp;
            POINT pt; GetCursorPos(&pt);
            HWND under=WindowFromPoint(pt);
            int dstPane=paneOfHwnd(under);
            if(dstPane<0){
                POINT p=pt; ScreenToClient(g_mainHwnd,&p);
                dstPane=paneOfHwnd(ChildWindowFromPoint(g_mainHwnd,p));
            }
            if(dstPane<0){
                DragFinish(hd);
                logLine("Drop ignored: release over a file pane or tab bar.");
                return 0;
            }
            externalHdropToPane(hwnd,dstPane,hd);
            DragFinish(hd);
            return 0; }
        case WM_MOUSEMOVE:   // G-09: session-tree drag-and-drop highlight
            if(g_siteDragActive){
                POINT pt{(short)LOWORD(lp),(short)HIWORD(lp)};
                ScreenToClient(g_sess,&pt);
                TVHITTESTINFO ht{}; ht.pt=pt;
                SendMessageW(g_sess,TVM_HITTEST,0,(LPARAM)&ht);
                HTREEITEM newTarget=nullptr;
                if(ht.hItem&&(ht.flags&TVHT_ONITEM)){
                    int fidx=sessionFolderIndex(ht.hItem);
                    if(fidx>=0) newTarget=ht.hItem;   // only folders accept a drop
                }
                if(newTarget!=g_siteDropTarget){
                    TreeView_SelectDropTarget(g_sess,newTarget);
                    g_siteDropTarget=newTarget;
                }
            }
            return 0;
        case WM_LBUTTONUP:   // G-09: commit the session move
            if(g_siteDragActive){
                HTREEITEM tgt=g_siteDropTarget;
                g_siteDragActive=false;
                g_siteDropTarget=nullptr;
                TreeView_SelectDropTarget(g_sess,nullptr);
                ReleaseCapture();
                if(tgt&&g_siteDragSession>=0&&g_siteDragSession<(int)g_sessions.size()){
                    int fidx=sessionFolderIndex(tgt);
                    if(fidx>=0){
                        const std::string& fname=g_folders[fidx].name;
                        if(g_sessions[g_siteDragSession].folder!=fname){
                            g_sessions[g_siteDragSession].folder=fname;
                            saveSessions();
                            refreshSessionList(g_siteDragSession);
                        }
                    }
                }
            }
            return 0;
        case WM_CAPTURECHANGED:   // G-09: cancel drag when capture is lost
            if(g_siteDragActive){
                g_siteDragActive=false;
                g_siteDropTarget=nullptr;
                TreeView_SelectDropTarget(g_sess,nullptr);
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(hwnd); return 0;
        case WM_DESTROY: dbgLine("WndProc","WM_DESTROY");
            InterlockedExchange(&g_exiting,1);   // unblock conflict/host-key prompts
            InterlockedExchange(&g_shutdownStarted,1);
            cancelAllTransfers();                // shutdown sockets and wake all I/O loops
            thumbShutdown();                     // P-02: stop the background thumbnail decoder
            unregisterDropTargets();             // I-08: revoke OLE drop targets before controls die
            KillTimer(hwnd,1); KillTimer(hwnd,2); KillTimer(hwnd,3);
            if(g_cflAnsReady) SetEvent(g_cflAnsReady);
            enqueue(WC_QUIT);
            if(g_worker){
                SetEvent(g_qWake);
                // Cancellation must be allowed to unwind; waiting only 2 s and
                // closing the handle can strand a thread inside TabCtx state.
                DWORD wr=WaitForSingleObject(g_worker,15000);
                if(wr==WAIT_OBJECT_0){ CloseHandle(g_worker); g_worker=nullptr; }
                else dbgLine("WM_DESTROY","control worker did not exit within 15s; leaving handle open");
            }
            // Stop pool only after the control worker cannot dispatch new jobs.
            xferPoolShutdown();
            PostQuitMessage(g_exitCode); return 0;
    }
    return DefWindowProcW(hwnd,m,wp,lp);
}

static LONG craftSehFilter(EXCEPTION_POINTERS* ep,UINT m,WPARAM wp){
    FILE* f=diagOpen("craftFtp_seh.log","a");
    if(f){
        fprintf(f,"SEH msg=0x%04X wp=%llu code=0x%08X addr=%p%c",
            m,(unsigned long long)wp,
            (unsigned)ep->ExceptionRecord->ExceptionCode,
            (void*)ep->ExceptionRecord->ExceptionAddress, 10);
        // stack backtrace for the offending WM_CREATE
        void* stk[24]; USHORT n=RtlCaptureStackBackTrace(0,24,stk,nullptr);
        for(USHORT i=0;i<n;i++){
            HMODULE hm=nullptr;
            if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCSTR)stk[i],&hm) && hm){
                char mp[MAX_PATH]; mp[0]=0; GetModuleFileNameA(hm,mp,MAX_PATH);
                char* base=mp; for(char* c=mp;*c;c++) if(*c=='\\'||*c=='/') base=c+1;
                fprintf(f,"  #%u %s %p (mod %p +0x%X)\n",(unsigned)i,base,stk[i],(void*)hm,
                        (unsigned)((char*)stk[i]-(char*)hm));
            } else fprintf(f,"  #%u ? %p\n",(unsigned)i,stk[i]);
        }
        fclose(f);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
static LONG WINAPI craftCrashHandler(EXCEPTION_POINTERS* ep){
    FILE* f = diagOpen("craftFtp_crash.log","a");
    if(f){
        fprintf(f, "CRASH code=0x%08X addr=%p\n",
                (unsigned)ep->ExceptionRecord->ExceptionCode,
                (void*)ep->ExceptionRecord->ExceptionAddress);
        void* stk[32]; USHORT n=RtlCaptureStackBackTrace(0,32,stk,nullptr);
        for(USHORT i=0;i<n;i++){
            HMODULE hm=nullptr;
            if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCSTR)stk[i],&hm) && hm){
                char mp[MAX_PATH]; mp[0]=0; GetModuleFileNameA(hm,mp,MAX_PATH);
                char* base=mp; for(char* c=mp;*c;c++) if(*c=='\\'||*c=='/') base=c+1;
                fprintf(f,"  #%u %s %p (mod %p +0x%X)\n",(unsigned)i,base,stk[i],(void*)hm,
                        (unsigned)((char*)stk[i]-(char*)hm));
            } else fprintf(f,"  #%u ? %p\n",(unsigned)i,stk[i]);
        }
        fclose(f);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
int WINAPI WinMain(HINSTANCE hInst,HINSTANCE,LPSTR,int nShow){
    SetUnhandledExceptionFilter(craftCrashHandler);
    // 不再进程级禁用输入法：需保证输入框可输入（含中文）。早期为规避老版系统 IME
    // 钩住控件绘制导致崩溃而加，现已不需要。
    WSADATA wsa; if(WSAStartup(MAKEWORD(2,2),&wsa)!=0){
        // B-07/P-09: log the failure before the MessageBox so a silent startup
        // failure is diagnosable (diagOpen is safe here — it only uses env vars).
        { FILE* f=diagOpen("craftFtp_startup.log","a");
          if(f){ fprintf(f,"WSAStartup failed, WSA error=%d\n",WSAGetLastError()); fclose(f); } }
        MessageBoxA(nullptr,"WSAStartup failed","craftFtp",MB_ICONERROR); return 1; }
    INITCOMMONCONTROLSEX icc; icc.dwSize=sizeof(icc); icc.dwICC=ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES|ICC_BAR_CLASSES;
    if(!InitCommonControlsEx(&icc)){
        // P-09: log a silent common-controls init failure before the MessageBox.
        { FILE* f=diagOpen("craftFtp_startup.log","a");
          if(f){ fprintf(f,"InitCommonControlsEx failed, GetLastError=%lu\n",GetLastError()); fclose(f); } }
        WSACleanup();
        MessageBoxA(nullptr,"InitCommonControlsEx failed","craftFtp",MB_ICONERROR); return 1;
    }
    // I-08: OLE drag-and-drop needs OleInitialize (not just CoInitializeEx) so
    // RegisterDragDrop/DoDragDrop can build the OLE drag-drop machinery. Using
    // CoInitializeEx alone made RegisterDragDrop fail with E_OUTOFMEMORY.
    // B-07: track which initialiser succeeded so the exit path pairs the right
    // uninitialiser. OleUninitialize and CoUninitialize must not be mixed, so a
    // successful OleInitialize is released with OleUninitialize, and only the
    // CoInitializeEx fallback is released with CoUninitialize.
    bool g_oleInitViaOle = (SUCCEEDED(OleInitialize(nullptr)));
    if(!g_oleInitViaOle){
        HRESULT ohr = CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        if(FAILED(ohr)){
            { FILE* f=diagOpen("craftFtp_startup.log","a");
              if(f){ fprintf(f,"OLE init failed, OleInitialize and CoInitializeEx hr=0x%08X\n",(unsigned)ohr); fclose(f); } }
        }
    }
    // macdonald-09 级联窗口：子实例用 "-connect:<host>|<user>|<pass>|<port>|<proto>"
    // 命令行启动，登录后自动连接该站点。解析后存入 g_autorunSite。
    {
        std::string arg=GetCommandLineA();
        // P1#23: preferred form is "-site:<index>"; the password arrives through
        // the CRAFTFTP_CASCADE_PASS environment variable, never on the command line.
        auto sitePos=arg.find("-site:");
        if(sitePos!=std::string::npos){
            int idx=atoi(arg.c_str()+sitePos+6);
            if(idx>=0){
                std::string data;
                char* envp=nullptr;
                if((envp=getenv("CRAFTFTP_CASCADE_PASS"))!=nullptr) data=envp;
                g_autorunSiteIndex=idx;
                g_autorunSite.pass=data;
                g_autorunSite.name="cascade";
            }
        }
        auto pos=arg.find("-connect:");
        if(pos!=std::string::npos&&g_autorunSiteIndex<0){
            std::string data=arg.substr(pos+9);
            // 5 个以 '|' 分隔的字段：host user pass port proto
            std::vector<std::string> f; size_t st=0;
            for(int k=0;k<4;++k){ size_t p=data.find('|',st); if(p==std::string::npos){st=std::string::npos;break;} f.push_back(data.substr(st,p-st)); st=p+1; }
            if(st!=std::string::npos) f.push_back(data.substr(st));
            if(f.size()==5){
                g_autorunSite.host=f[0]; g_autorunSite.user=f[1];
                // S-08: never take the password from the command line — a local
                // process (or the task manager) could read it. The secret is
                // delivered through CRAFTFTP_CASCADE_PASS, set by the parent.
                g_autorunSite.pass.clear();
                char* envp2=nullptr;
                if((envp2=getenv("CRAFTFTP_CASCADE_PASS"))!=nullptr) g_autorunSite.pass=envp2;
                g_autorunSite.port=atoi(f[3].c_str()); g_autorunSite.proto=f[4];
                g_autorunSite.name="cascade";
            }
        }
    }
    // I-12: URL command - craftFtp.exe sftp://user@host:port/path
    // Supports sftp://, ftp://, ftps://, ftpes://. The password is read
    // from CRAFTFTP_URL_PASS (never shown on the command line); a password
    // embedded in the URL is accepted only for convenience and logged as a
    // warning. Fills g_autorunSite so WM_CREATE auto-connects.
    if(g_autorunSiteIndex<0 && g_autorunSite.host.empty()){
        std::string a=GetCommandLineA();
        struct UrlScheme { const char* scheme; const char* proto; };
        static const UrlScheme schemes[]={{"sftp://","SFTP"},{"ftp://","FTP"},{"ftps://","FTPS"},{"ftpes://","FTPES"}};
        for(const auto& sc: schemes){
            auto up=a.find(sc.scheme);
            if(up==std::string::npos) continue;
            std::string u=a.substr(up+strlen(sc.scheme));
            // strip trailing whitespace / quotes
            while(!u.empty() && (u.back()=='\"'||u.back()=='\r'||u.back()=='\n'||u.back()==' ')) u.pop_back();
            // I-12: stop at the first whitespace/quote so any following
            // command-line arguments do not leak into the URL path.
            { auto ws=u.find_first_of(" \t"); if(ws!=std::string::npos) u=u.substr(0,ws); }
            // host[:port]/path ; user[:pass]@host[...]
            std::string user,pass,hostport;
            auto at=u.find('@');
            if(at!=std::string::npos){ hostport=u.substr(at+1);
                std::string upart=u.substr(0,at);
                auto colon=upart.find(':');
                if(colon!=std::string::npos){ user=upart.substr(0,colon); pass=upart.substr(colon+1); }
                else user=upart;
            } else hostport=u;
            std::string host=hostport, path;
            auto slash=hostport.find('/');
            if(slash!=std::string::npos){ host=hostport.substr(0,slash); path=hostport.substr(slash); }
            int port=0;
            // G-01: accept an IPv6 literal in brackets, e.g. [::1]:21.
            if(host.size()>=2 && host.front()=='['){
                auto close=host.find(']');
                if(close!=std::string::npos){
                    std::string lit=host.substr(1,close-1);
                    if(close+1<host.size() && host[close+1]==':')
                        port=atoi(host.c_str()+close+2);
                    host=lit;
                }
            } else {
                auto hp=host.find(':');
                if(hp!=std::string::npos){ port=atoi(host.c_str()+hp+1); host=host.substr(0,hp); }
            }
            if(host.empty()) continue;
            g_autorunSite.host=host; g_autorunSite.user=user;
            g_autorunSite.port=port?port:((std::string(sc.proto)=="FTP"||std::string(sc.proto)=="FTPES")?21:22);
            g_autorunSite.proto=sc.proto; g_autorunSite.name="url";
            // password: env var first (secure), then URL-embedded (warning)
            char* envp=nullptr;
            if((envp=getenv("CRAFTFTP_URL_PASS"))!=nullptr) g_autorunSite.pass=envp;
            else { g_autorunSite.pass=pass;
                if(!pass.empty()) logLine("I-12: password embedded in URL; prefer CRAFTFTP_URL_PASS env var."); }
            g_autorunRemoteDir = (path.empty()||path=="/") ? "/" : path;
            logLine(std::string("I-12 URL command: ")+sc.proto+" "+host+" as "+(user.empty()?"(anon)":user));
            break;
        }
    }
    // I-12: scripted transfer. --upload <local> [remote]; --exit closes
    // the app when the transfer finishes (for batch scripts).
    if(g_autorunUploadLocal.empty()){
        std::string a=GetCommandLineA();
        auto up=a.find("--upload");
        if(up!=std::string::npos){
            std::string rest=a.substr(up+8);
            // skip whitespace
            size_t i=0; while(i<rest.size() && (rest[i]==' '||rest[i]=='\t')) ++i;
            std::string local;
            if(i<rest.size() && rest[i]=='\"'){ // quoted
                size_t j=rest.find('\"',i+1);
                local=(j==std::string::npos)?rest.substr(i+1):rest.substr(i+1,j-i-1);
                if(j!=std::string::npos) i=j+1; else i=rest.size();
            } else {
                size_t j=rest.find(' ',i);
                local=(j==std::string::npos)?rest.substr(i):rest.substr(i,j-i);
                i=(j==std::string::npos)?rest.size():j+1;
            }
            std::string remote;
            while(i<rest.size() && (rest[i]==' '||rest[i]=='\t')) ++i;
            if(i<rest.size()){
                if(rest[i]=='\"'){ size_t j=rest.find('\"',i+1); remote=(j==std::string::npos)?rest.substr(i+1):rest.substr(i+1,j-i-1); }
                else { size_t j=rest.find(' ',i); remote=(j==std::string::npos)?rest.substr(i):rest.substr(i,j-i); }
                // I-12: a token starting with '-' is another option (e.g. --exit),
                // not the remote filename.
                if(!remote.empty() && remote[0]=='-') remote.clear();
            }
            if(!local.empty()){
                g_autorunUploadLocal=local;
                g_autorunUploadRemote=remote;
                logLine("I-12 --upload: "+local+(remote.empty()?"":" -> "+remote));
            }
        }
        if(a.find("--exit")!=std::string::npos) g_autorunExit=1;
    }
    // F-08: Shell context menu "upload with craftFtp". Syntax:
    //   -upload-files:"C:\a.txt"|"C:\b.txt"  (or unquoted, '|'-separated).
    // The files are enqueued in order after the auto-connect completes.
    {
        std::string a=GetCommandLineA();
        auto upf=a.find("-upload-files:");
        if(upf!=std::string::npos){
            std::string rest=a.substr(upf+14);
            // strip a trailing newline
            while(!rest.empty()&&(rest.back()=='\r'||rest.back()=='\n')) rest.pop_back();
            // Accept --exit after the file list as well as before it; otherwise
            // it becomes part of the last quoted/unquoted filename.
            { size_t xp=rest.rfind("--exit");
              if(xp!=std::string::npos && (xp==0 || rest[xp-1]==' ' || rest[xp-1]=='\t')){
                  size_t after=xp+6;
                  while(after<rest.size() && (rest[after]==' '||rest[after]=='\t'||rest[after]=='\"')) ++after;
                  if(after==rest.size()){
                      rest.erase(xp);
                      while(!rest.empty()&&(rest.back()==' '||rest.back()=='\t')) rest.pop_back();
                      g_autorunExit=1;
                  }
              }
            }
            // split on '|'
            std::vector<std::string> parts; std::string cur;
            for(char ch:rest){
                if(ch=='|'){ parts.push_back(cur); cur.clear(); }
                else cur.push_back(ch);
            }
            if(!cur.empty()) parts.push_back(cur);
            for(auto&p:parts){
                while(!p.empty()&&(p.front()==' '||p.front()=='\t')) p.erase(p.begin());
                while(!p.empty()&&(p.back()==' '||p.back()=='\t')) p.pop_back();
                // strip wrapping quotes
                if(p.size()>=2&&p.front()=='\"'&&p.back()=='\"') p=p.substr(1,p.size()-2);
                if(!p.empty()) g_autorunUploadFiles.push_back(p);
            }
            if(!g_autorunUploadFiles.empty())
                logLine("F-08 -upload-files: "+std::to_string(g_autorunUploadFiles.size())+" file(s)");
        }
    }
    // T-12: FXP scripted test. --fxp <srcFile> <dstFile>.
    {
        std::string a=GetCommandLineA();
        auto fxp=a.find("--fxp");
        if(fxp!=std::string::npos){
            std::string rest=a.substr(fxp+5);
            size_t i=0; while(i<rest.size() && (rest[i]==' '||rest[i]=='\t')) ++i;
            auto take=[&](std::string& out)->void{
                out.clear();
                if(i<rest.size() && rest[i]=='\"'){ size_t j=rest.find('\"',i+1);
                    out=(j==std::string::npos)?rest.substr(i+1):rest.substr(i+1,j-i-1);
                    i=(j==std::string::npos)?rest.size():j+1;
                } else { size_t j=rest.find(' ',i);
                    out=(j==std::string::npos)?rest.substr(i):rest.substr(i,j-i);
                    i=(j==std::string::npos)?rest.size():j+1;
                }
            };
            take(g_autorunFxpSrc); take(g_autorunFxpDst);
            if(!g_autorunFxpSrc.empty() && !g_autorunFxpDst.empty()) g_autorunFxp=1;
            if(g_autorunFxp) logLine("T-12 --fxp: "+g_autorunFxpSrc+" -> "+g_autorunFxpDst);
        }
    }
    loadSessions();
    // SFTP regression: --sftpop:<clauses> (see sftpopRun). Prefer the
    // CRAFTFTP_SFTPOP environment variable because ';' and '|' in the clause
    // list are shell metacharacters that a raw command-line argument cannot
    // carry reliably.
    {
        const char* env=getenv("CRAFTFTP_SFTPOP");
        if(env && env[0]){
            g_autorunSftpOps=env;
        } else {
            std::string a=GetCommandLineA();
            auto op=a.find("--sftpop:");
            if(op!=std::string::npos){
                g_autorunSftpOps=a.substr(op+9);
                // trim trailing newline
                while(!g_autorunSftpOps.empty()&&(g_autorunSftpOps.back()=='\r'||g_autorunSftpOps.back()=='\n'))
                    g_autorunSftpOps.pop_back();
            }
        }
        if(!g_autorunSftpOps.empty())
            logLine("SFTP regression --sftpop: "+g_autorunSftpOps);
    }
    // F-08: command-line hooks for the Windows Explorer interoperability
    // (used by tests and by silent installers; the Tools menu exposes the same
    // actions interactively).
    {
        std::string a=GetCommandLineA();
        if(a.find("-import-xshell")!=std::string::npos)
            importXshellSessions(nullptr,true);
        // -import-file:"<path>" — same code path as File > Import Session:
        // accepts .xsh/.xh and .xts backups (silent, no dialog).
        size_t ifp=a.find("-import-file:");
        if(ifp!=std::string::npos){
            std::string p=a.substr(ifp+13);
            size_t first=p.find_first_not_of(" \t");
            if(first!=std::string::npos) p=p.substr(first);
            if(!p.empty() && p[0]=='"'){
                size_t end=p.find('"',1);
                p=(end==std::string::npos)?p.substr(1):p.substr(1,end-1);
            }else{
                size_t end=p.find(' ');
                if(end!=std::string::npos) p=p.substr(0,end);
            }
            if(!p.empty()){ std::string err; importSessionFilePath(p,err); }
        }
        if(a.find("-install-shellmenu")!=std::string::npos)
            installShellMenu(nullptr,true);
        if(a.find("-uninstall-shellmenu")!=std::string::npos)
            uninstallShellMenu(nullptr,true);
    }
    // S-09: materialise the initial tab before loadAppSettings writes the
    // active-tab aliases (g_host/g_port/g_proto/g_localDir ...).
    ensureTab(0); tabSwitch(0);
    loadAppSettings();
    // P2#36: only fall back to the system language when nothing was stored.
    if(!g_langFromIni) g_lang=DetectSystemLang();
    g_qMutex=CreateMutexA(nullptr,FALSE,nullptr);
    g_qWake=CreateEventW(nullptr,FALSE,FALSE,nullptr);   // H-09: queue wakeup
    InitializeCriticalSection(&g_xferCs);   // T-04 transfer pool
    cancelInit();                           // P0: transfer-cancellation socket registry
    // PIXEL-GAP 修复：ApplyThumbMode() 在 px==0（默认非缩略图模式）时也会调用
    // thumbInvalidate()，而 g_thumbCs 过去只在 thumbEnsure()（仅 px>0 路径）里
    // 初始化，导致首次进入 else 分支时使用未初始化的临界区（未定义行为，被
    // SEH 吞掉，跳过 BuildLangMenu 等后续 WM_CREATE 初始化，菜单栏无法显示）。
    // 这里在启动时一次性初始化，消除该隐含依赖。
    InitializeCriticalSection(&g_thumbCs);
    // B-01: the log-file guard used to be lazily initialised from a plain bool,
    // so two threads (worker progress + UI log pane) could both call
    // InitializeCriticalSection on first use, which is undefined behaviour.
    // Initialise it once here (like g_xferCs) so logFileCsEnsure can be a plain
    // lock. This removes the last lazy-init race of the B-01 class.
    InitializeCriticalSection(&g_logFileCs);
    g_logFileCsInit=true;
    WNDCLASSW wc; memset(&wc,0,sizeof(wc));
    wc.lpfnWndProc=WndProc; wc.hInstance=hInst; wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1); wc.lpszClassName=L"CraftFtpMain";
    if(!RegisterClassW(&wc)){ { FILE* f=diagOpen("craftFtp_startup.log","a"); if(f){ fprintf(f,"RegisterClass failed, GetLastError=%lu\n",GetLastError()); fclose(f); } } MessageBoxA(nullptr,"RegisterClass failed","craftFtp",MB_ICONERROR); return 1; }
    // Hold the title in a named wstring: passing a temporary's c_str() to
    // CreateWindowExW leaves the pointer dangling during window creation.
    std::wstring title=W(S_TITLE);
    // V-07: 初始化 DPI，并把 96dpi 基准的初始窗口尺寸缩放到当前 DPI。
    InitDpi();
    // WS_CLIPCHILDREN：WndProc 的 WM_ERASEBKGND/背景填充会整片覆盖子控件，
    // 缺这一位时底部队列、左右文件列表在首屏会残留父窗口底色（空白），
    // 只有鼠标划过的局部区域被子控件重绘后才显出内容。
    HWND hwnd=CreateWindowExW(0,L"CraftFtpMain",title.c_str(),
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,DPI(1100),DPI(760),nullptr,nullptr,hInst,nullptr);
    if(!hwnd){ { FILE* f=diagOpen("craftFtp_startup.log","a"); if(f){ fprintf(f,"CreateWindow failed, GetLastError=%lu\n",GetLastError()); fclose(f); } } MessageBoxA(nullptr,"CreateWindow failed","craftFtp",MB_ICONERROR); return 1; }
    // 标题栏 / 任务栏 / Alt-Tab 应用图标（rc 资源 ID 3000）。
    { HICON icoBig=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(3000),
          IMAGE_ICON,32,32,LR_DEFAULTCOLOR);
      HICON icoSmall=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(3000),
          IMAGE_ICON,16,16,LR_DEFAULTCOLOR);
      if(icoBig)   SendMessageW(hwnd,WM_SETICON,ICON_BIG,(LPARAM)icoBig);
      if(icoSmall) SendMessageW(hwnd,WM_SETICON,ICON_SMALL,(LPARAM)icoSmall); }
    // Set the title explicitly after creation too: guarantees the full localized
    // caption sticks regardless of any caption-timing quirk during CreateWindowEx.
    SetWindowTextW(hwnd,title.c_str());
    // Startup diagnostics: dump the localized title to a file so we can confirm
    // exactly what W(S_TITLE) produced (helps catch any string-table corruption).
    { FILE* df=diagOpen("title_diag.log","wb");
      if(df){ const char* u8=L(S_TITLE); fwrite(u8,1,strlen(u8),df);
              fprintf(df,"\n[utf8len=%zu wlen=%zu]\n",strlen(u8),(size_t)title.size()); fclose(df);} }
    g_mainHwnd=hwnd;
    // I-03: real keyboard accelerators (Ctrl+C/V/X/A/N/U/D/F, F2/F5/F7, Del, Back).
    HACCEL accel=LoadAcceleratorsW(hInst,MAKEINTRESOURCEW(600));
    // macdonald-05: resume event starts signaled (queue not paused).
    g_resumeEvent=CreateEventA(nullptr,TRUE,TRUE,nullptr);
    cflInit();   // T-08: overwrite/conflict prompt handshake between worker and UI
    hkInit();    // S-06: host-key confirmation handshake between worker and UI
    // H-09: the worker parks itself on g_qWake when the queue is empty, so it
    // must start RUNNING. The old code created it CREATE_SUSPENDED and relied on
    // ResumeThread from enqueue; that resume was removed with the event rewrite,
    // leaving the thread permanently suspended (every connect/list silently
    // queued but never executed).
    g_worker=CreateThread(nullptr,0,workerThread,nullptr,0,nullptr);
    // WM_CREATE already queued the initial local listing (refreshLocal). The
    // worker may reach WaitForSingleObject before or after this SetEvent; either
    // way the event stays signaled until it consumes the queued task.
    if(g_qWake) SetEvent(g_qWake);
    ShowWindow(hwnd,nShow); UpdateWindow(hwnd);
    masterUnlockAtStartup(hwnd);   // macdonald-13：启用主密码时启动解锁会话密码
    i12MaybeAutoFxp(hwnd);         // T-12: scripted FXP test entry (--fxp)
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){
        // Accelerators must be translated against the window that owns the menu.
        // BUT: the accelerator table maps VK_DELETE->IDM_DELETE and
        // VK_BACK->IDM_PARENT. Translating those while focus is in a text
        // control steals the keys before the EDIT sees WM_KEYDOWN, so
        // Backspace/Delete appear to "not work" in quick-connect fields.
        // Let text controls handle all keys natively (copy/paste/select-all
        // are native EDIT commands too); accelerators stay active elsewhere.
        bool inText=false;
        if(msg.message==WM_KEYDOWN || msg.message==WM_SYSKEYDOWN ||
           msg.message==WM_KEYUP   || msg.message==WM_SYSKEYUP){
            HWND f=GetFocus();
            if(!f) f=msg.hwnd;
            if(f){
                wchar_t cls[64]={0};
                GetClassNameW(f,cls,64);
                inText=(_wcsicmp(cls,L"Edit")==0)||(_wcsicmp(cls,L"ComboBox")==0);
            }
        }
        if(accel && !inText && TranslateAcceleratorW(hwnd,accel,&msg)) continue;
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    dbgLine("WinMain","message loop exited (WM_QUIT received)");
    // If cancellation could not unwind a network worker, do not tear down
    // locks/session state it may still be using. ExitProcess lets the OS reclaim
    // all process resources without exposing a use-after-free at shutdown.
    if(g_abnormalThreadExit) ExitProcess(1);
    if(g_worker){
        if(WaitForSingleObject(g_worker,0)==WAIT_OBJECT_0){ CloseHandle(g_worker); g_worker=nullptr; }
        else ExitProcess(1);
    }
    if(g_qWake){ CloseHandle(g_qWake); g_qWake=nullptr; }   // H-09
    if(g_qMutex){ CloseHandle(g_qMutex); g_qMutex=nullptr; }
    xferPoolShutdown();                     // T-04 transfer pool
    if(g_abnormalThreadExit) ExitProcess(1);
    DeleteCriticalSection(&g_xferCs);
    // P-13: flush and close the persistent transfer log before Winsock cleanup.
    { logFileCsEnsure();   // acquires g_logFileCs — do NOT enter it twice
      if(g_logFileHandle){ fclose(g_logFileHandle); g_logFileHandle=nullptr; }
      LeaveCriticalSection(&g_logFileCs);
      if(g_logFileCsInit){ DeleteCriticalSection(&g_logFileCs); g_logFileCsInit=false; } }
    WSACleanup();
    // B-07: pair the OLE/COM uninitialiser with whichever initialiser succeeded
    // at startup (OleInitialize vs the CoInitializeEx fallback).
    if(g_oleInitViaOle) OleUninitialize(); else CoUninitialize();
    return (int)msg.wParam;
}
