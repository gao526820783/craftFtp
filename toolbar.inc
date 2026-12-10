// ---- Xftp-style single-row icon toolbar (L-01) ---------------------------
// 整排按 Xftp 8 实图重排：17 个按钮，普通槽 24px / 带下拉 34px / 分隔线 8px。
// 图标为 1px 黑灰细线自绘（实测近黑 RGB(21,24,30)、深灰 RGB(139,142,150)、
// 浅灰 RGB(176,176,176)）；两个彩色图标沿用自有 HICON，不照抄 Xftp。
#pragma once
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

// Xftp 原始图标精灵图（assets/xftp_icons.png，PNG870 高清版：2432×64，
// 38 个 64×64 图标，4 倍超采样后缩到 16px，比 608×16 版更清晰锐利）。
// 图标在初始化时一次性缩放到显示尺寸缓存，hover 重绘只做 1:1 贴图，
// 避免每次 WM_PAINT 都做 13 次高质量缩放导致鼠标移动闪烁。
static Gdiplus::Bitmap* g_tbSprite = nullptr;
static Gdiplus::Bitmap* g_tbCache[38] = {nullptr};  // 预渲染到显示尺寸的图标
static ULONG_PTR g_tbGdiToken = 0;
static int  g_tbSpriteCell = 64;  // 源网格边长（16=低清版 / 64=高清版）
static int  g_tbCachePx = 16;     // 缓存图标边长（= DPI(16)）
static void tbInitSprite(){
    static bool done=false;
    if(done) return; done=true;
    Gdiplus::GdiplusStartupInput si;
    if(Gdiplus::GdiplusStartup(&g_tbGdiToken,&si,nullptr)!=Gdiplus::Ok) return;
    wchar_t path[MAX_PATH]; DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(n && n<MAX_PATH){
        wchar_t* p=wcsrchr(path,L'\\');
        if(p){ size_t keep=(size_t)(p+1-path); wcscpy_s(p+1,MAX_PATH-keep,L"assets\\xftp_icons.png"); }
    }
    g_tbSprite=Gdiplus::Bitmap::FromFile(path);
    if(g_tbSprite && g_tbSprite->GetLastStatus()!=Gdiplus::Ok){ delete g_tbSprite; g_tbSprite=nullptr; }
    if(!g_tbSprite) return;
    g_tbSpriteCell = g_tbSprite->GetWidth()/38;  // 16 或 64
    g_tbCachePx = DPI(16);
    for(int i=0;i<38;++i){
        Gdiplus::Bitmap* bmp=new Gdiplus::Bitmap(g_tbCachePx,g_tbCachePx,PixelFormat32bppARGB);
        Gdiplus::Graphics g(bmp);
        g.Clear(Gdiplus::Color(0,0,0,0));
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        g.DrawImage(g_tbSprite, Gdiplus::Rect(0,0,g_tbCachePx,g_tbCachePx),
                    i*g_tbSpriteCell,0,g_tbSpriteCell,g_tbSpriteCell,Gdiplus::UnitPixel);
        g_tbCache[i]=bmp;
    }
}
static void tbDrawSprite(HDC dc,int sx,int dx,int dy,int size){
    int idx = sx/16;
    if(idx<0 || idx>=38 || !g_tbCache[idx]) return;
    Gdiplus::Graphics g(dc);
    g.DrawImage(g_tbCache[idx], Gdiplus::Rect(dx,dy,size,size),
                0,0,g_tbCachePx,g_tbCachePx,Gdiplus::UnitPixel);
}

// 自绘图标种类
enum {
    TBG_NONE = 0,
    TBG_NEWPANE,   // 方框 + 右下加号
    TBG_FOLDER,    // 打开的文件夹（带下拉）
    TBG_UNLINK,    // 断开的链条（浅灰）
    TBG_LINK,      // 相扣的链环
    TBG_PANELOCK,  // 方框 + 小锁（带下拉）
    TBG_PLAY,      // 方框 + 播放三角（带下拉）
    TBG_LEFT,      // 方框 + 左箭头
    TBG_RIGHT,     // 方框 + 右箭头
    TBG_OVERLAP,   // 重叠方框
    TBG_PANEPLUS,  // 折角方框 + 加号
    TBG_LIST,      // 三行点线（带下拉）
    TBG_GLOBE,     // 经纬网格球（带下拉）
    TBG_GEAR,      // 齿轮
    TBG_QUESTION,  // 圆圈问号
    TBG_BUBBLE,    // 三点对话气泡
};

struct TbSlot {
    int  cmd;        // WM_COMMAND id sent to the parent
    int  iconId;     // ICON resource id; 0 for separator / self-drawn glyph
    int  glyph;      // TBG_* ; 0 means use HICON (only the 2 colored icons)
    int  spriteX;    // Xftp 精灵图源 x（16px 网格）；-1 = 不用精灵图
    const char* tipZh;
    const char* tipEn;
    HICON ico = nullptr;
    RECT  rc = {0, 0, 0, 0};
    bool  drop = false;
    bool  isSep() const { return cmd == -1; }
};

// Xftp 96dpi 实测：图标左缘 x=23/47/90/113…，按钮间距 24px。
// 槽起点 20 + 图标偏移 3 = 23；下拉槽宽 34，普通槽宽 24，分隔线 8。
static const int TB_BTN_W = 24, TB_BTN_DROP_W = 34, TB_BTN_H = 24;
static const int TB_SEP_W = 8, TB_ICON_X = 20, TB_ICON_OFF = 3;
static std::vector<TbSlot> g_tbSlots;
static int  g_tbHoverIdx = -1, g_tbDownIdx = -1;
static HWND g_tbTip = nullptr;

static bool tbIsToggleOn(int cmd) {
    switch (cmd) {
        case IDM_NAVSYNC: return g_navSync;
        case IDM_SHOWHIDDEN: return g_showHidden != 0;
        default: return false;
    }
}

static void tbBuildSlots() {
    // spriteX：Xftp 精灵图源 x（16px 网格）；-1 表示精灵图里没有对应图标，走自绘。
    struct Def { int cmd, icon, glyph, spriteX; const char* zh; const char* en; bool drop; };
    static const Def defs[] = {
        // 会话组
        { IDM_NEWSESSION,     0,    TBG_NEWPANE,   0,   "新建会话", "New session", false },
        { IDM_SESSIONS_TOGGLE,0,    TBG_FOLDER,   16,   "会话列表", "Sessions", true },
        { -1,                 0,    0,           -1,   nullptr, nullptr, false },
        // 连接 / 传输组
        { IDC_DISCONNECT,     0,    TBG_UNLINK,   48,   "断开连接", "Disconnect", false },
        { IDC_CONNECT,        0,    TBG_LINK,     64,   "连接", "Connect", false },
        { IDM_TRANSFER,       0,    TBG_PANELOCK, 80,   "传输设置", "Transfer options", true },
        { IDM_EXEC,           0,    TBG_PLAY,     -1,   "执行远程命令", "Execute command", true },  // 精灵图无播放三角
        { -1,                 0,    0,           -1,   nullptr, nullptr, false },
        { IDC_UPLOAD,         0,    TBG_LEFT,     -1,   "上传", "Upload", false },                  // 精灵图无左箭头
        { IDC_DOWNLOAD,       0,    TBG_RIGHT,   304,   "下载", "Download", false },
        { -1,                 0,    0,           -1,   nullptr, nullptr, false },
        // 文件 / 视图组
        { IDM_COPY,           0,    TBG_OVERLAP,  -1,   "复制", "Copy", false },                    // 精灵图无重叠方框
        { IDM_MKDIR,          0,    TBG_PANEPLUS, 112,  "新建文件夹", "New folder", false },
        { IDM_FILTER,         0,    TBG_LIST,     -1,   "文件过滤", "File filter", true },          // 精灵图无三行列表
        { IDM_SFTP,           0,    TBG_GLOBE,   176,   "SFTP 设置", "SFTP settings", true },
        { -1,                 0,    0,           -1,   nullptr, nullptr, false },
        // 两个彩色图标：保留 craftFtp 自有样式，不照抄 Xftp 的红 G / 绿 e
        { IDM_DELETE,         5109, 0,           -1,   "删除", "Delete", false },
        { IDM_CHMOD,          5112, 0,           -1,   "改变权限", "Change permissions", false },
        { -1,                 0,    0,           -1,   nullptr, nullptr, false },
        { IDM_SETTINGS,       0,    TBG_GEAR,    480,   "选项", "Options", false },
        { -1,                 0,    0,           -1,   nullptr, nullptr, false },
        { IDM_ABOUT,          0,    TBG_QUESTION,544,   "关于", "About", false },   // 精灵图编号34=圆圈问号
        { IDM_QUICKSEARCH,    0,    TBG_BUBBLE,  560,   "快速搜索", "Quick search", false }, // 编号35=对话气泡
    };
    g_tbSlots.clear();
    for (auto& d : defs) {
        TbSlot s{};
        s.cmd = d.cmd; s.iconId = d.icon; s.glyph = d.glyph; s.spriteX = d.spriteX;
        s.tipZh = d.zh; s.tipEn = d.en; s.drop = d.drop;
        if (d.icon) {
            s.ico = (HICON)LoadImageW(GetModuleHandleW(nullptr),
                MAKEINTRESOURCEW(d.icon), IMAGE_ICON, DPI(16), DPI(16), LR_DEFAULTCOLOR);
        }
        g_tbSlots.push_back(s);
    }
}

static void tbUpdateTooltipText() {
    if (!g_tbTip) return;
    for (size_t i = 0; i < g_tbSlots.size(); ++i) {
        if (g_tbSlots[i].isSep()) continue;
        TOOLINFOW ti{}; ti.cbSize = sizeof(ti);
        ti.uId = (UINT_PTR)(i + 1);
        std::wstring t = utf8ToWide(g_lang==LANG_ZH?g_tbSlots[i].tipZh:g_tbSlots[i].tipEn);
        ti.lpszText = (LPWSTR)t.c_str();
        SendMessageW(g_tbTip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
    }
}

static void tbRelayoutTooltips() {
    if (!g_tbTip) {
        g_tbTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
            WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
            0, 0, 0, 0, g_mainHwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!g_tbTip) return;
        SendMessageW(g_tbTip, TTM_SETMAXTIPWIDTH, 0, 320);
    }
    for (size_t i = 0; i < g_tbSlots.size(); ++i) {
        if (g_tbSlots[i].isSep()) continue;
        TOOLINFOW ti{}; ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_SUBCLASS;
        ti.hwnd = g_toolbar;
        ti.uId = (UINT_PTR)(i + 1);
        ti.rect = g_tbSlots[i].rc;
        std::wstring t = utf8ToWide(g_lang==LANG_ZH?g_tbSlots[i].tipZh:g_tbSlots[i].tipEn);
        ti.lpszText = (LPWSTR)t.c_str();
        SendMessageW(g_tbTip, TTM_DELTOOLW, 0, (LPARAM)&ti);
        SendMessageW(g_tbTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    }
    tbUpdateTooltipText();
}

static void tbLayout(int cw) {
    int x = DPI(TB_ICON_X), y = DPI(10);
    int bh = DPI(TB_BTN_H);
    for (auto& s : g_tbSlots) {
        if (s.isSep()) {
            s.rc = {x, y, x + DPI(TB_SEP_W), y + bh};
            x += DPI(TB_SEP_W);
        } else {
            int w = DPI(s.drop ? TB_BTN_DROP_W : TB_BTN_W);
            s.rc = {x, y, x + w, y + bh};
            x += w;
        }
    }
    (void)cw;
    tbRelayoutTooltips();
}

// ---------- 1px 细线图标自绘（Xftp 实图测量） ----------
static void tbLine(HDC dc, int x1, int y1, int x2, int y2, COLORREF c) {
    HPEN p = CreatePen(PS_SOLID, 1, c);
    HGDIOBJ o = SelectObject(dc, p);
    MoveToEx(dc, x1, y1, nullptr); LineTo(dc, x2, y2);
    SelectObject(dc, o); DeleteObject(p);
}
static void tbFrame(HDC dc, int l, int t, int r, int b, COLORREF c) {
    HPEN p = CreatePen(PS_SOLID, 1, c);
    HGDIOBJ o = SelectObject(dc, p);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, l, t, r, b);
    SelectObject(dc, ob); SelectObject(dc, o); DeleteObject(p);
}
static void tbOval(HDC dc, int l, int t, int r, int b, COLORREF c) {
    HPEN p = CreatePen(PS_SOLID, 1, c);
    HGDIOBJ o = SelectObject(dc, p);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, l, t, r, b);
    SelectObject(dc, ob); SelectObject(dc, o); DeleteObject(p);
}
static void tbFillPoly(HDC dc, POINT* pts, int n, COLORREF c) {
    HBRUSH br = CreateSolidBrush(c);
    HGDIOBJ ob = SelectObject(dc, br);
    HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
    Polygon(dc, pts, n);
    SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(br);
}
static void tbDot(HDC dc, int x, int y, int s, COLORREF c) {
    HBRUSH br = CreateSolidBrush(c);
    RECT r{x, y, x + s, y + s};
    FillRect(dc, &r, br); DeleteObject(br);
}

static void tbDrawGlyph(HDC dc, int g, int x, int y) {
    const COLORREF BK = RGB(21, 24, 30);    // Xftp 近黑实测
    const COLORREF GR = RGB(139, 142, 150); // Xftp 深灰实测
    const COLORREF LT = RGB(176, 176, 176); // Xftp 浅灰实测
    switch (g) {
    case TBG_NEWPANE: // 方框 + 右下角加号
        tbFrame(dc, x+1, y+2, x+12, y+13, BK);
        tbLine(dc, x+10, y+12, x+15, y+12, BK);
        tbLine(dc, x+13, y+9, x+13, y+15, BK);
        break;
    case TBG_FOLDER: // 打开的文件夹
        tbLine(dc, x+1, y+5, x+5, y+5, BK);
        tbLine(dc, x+5, y+5, x+6, y+4, BK);
        tbLine(dc, x+6, y+4, x+13, y+4, BK);
        tbLine(dc, x+13, y+4, x+13, y+12, BK);
        tbLine(dc, x+13, y+12, x+1, y+12, BK);
        tbLine(dc, x+1, y+12, x+1, y+5, BK);
        tbLine(dc, x+1, y+7, x+13, y+7, BK);
        break;
    case TBG_UNLINK: { // 断开的两段链环（浅灰）
        int a[][4] = {{2,8,3,5},{3,5,6,4},{6,4,7,6},{7,6,6,9},{6,9,3,9},{3,9,2,8},
                      {9,6,10,4},{10,4,13,5},{13,5,14,8},{14,8,13,10},{13,10,10,9},{10,9,9,6}};
        for (auto& q : a) tbLine(dc, x+q[0], y+q[1], x+q[2], y+q[3], LT);
        break; }
    case TBG_LINK: // 相扣双环
        tbOval(dc, x+1, y+5, x+9, y+11, BK);
        tbOval(dc, x+7, y+5, x+15, y+11, BK);
        break;
    case TBG_PANELOCK: // 方框 + 右下挂锁
        tbFrame(dc, x+1, y+2, x+11, y+12, BK);
        tbFrame(dc, x+8, y+10, x+14, y+15, BK);
        tbLine(dc, x+10, y+10, x+10, y+8, BK);
        tbLine(dc, x+10, y+8, x+12, y+8, BK);
        tbLine(dc, x+12, y+8, x+12, y+10, BK);
        break;
    case TBG_PLAY: { // 方框 + 右向三角
        tbFrame(dc, x+2, y+2, x+13, y+13, GR);
        POINT p[3] = {{x+6,y+5},{x+6,y+10},{x+11,y+7}};
        tbFillPoly(dc, p, 3, GR);
        break; }
    case TBG_LEFT: // 方框 + 左箭头
        tbFrame(dc, x+2, y+3, x+13, y+12, GR);
        tbLine(dc, x+10, y+7, x+5, y+7, GR);
        tbLine(dc, x+5, y+7, x+8, y+4, GR);
        tbLine(dc, x+5, y+7, x+8, y+10, GR);
        break;
    case TBG_RIGHT: // 方框 + 右箭头
        tbFrame(dc, x+2, y+3, x+13, y+12, GR);
        tbLine(dc, x+5, y+7, x+10, y+7, GR);
        tbLine(dc, x+10, y+7, x+7, y+4, GR);
        tbLine(dc, x+10, y+7, x+7, y+10, GR);
        break;
    case TBG_OVERLAP: // 两个重叠方框
        tbFrame(dc, x+1, y+3, x+10, y+12, GR);
        tbFrame(dc, x+5, y+1, x+14, y+10, GR);
        break;
    case TBG_PANEPLUS: // 折角方框 + 右下加号
        tbFrame(dc, x+2, y+3, x+12, y+13, GR);
        tbLine(dc, x+2, y+6, x+5, y+3, GR);
        tbLine(dc, x+9, y+12, x+15, y+12, GR);
        tbLine(dc, x+12, y+9, x+12, y+15, GR);
        break;
    case TBG_LIST: // 三行点 + 横线
        for (int i = 0; i < 3; ++i) {
            int yy = y + 3 + i*4;
            tbFrame(dc, x+2, yy, x+4, yy+2, BK);
            tbLine(dc, x+7, yy+1, x+14, yy+1, BK);
        }
        break;
    case TBG_GLOBE: // 经纬网格球
        tbOval(dc, x+1, y+1, x+14, y+14, BK);
        tbLine(dc, x+1, y+7, x+14, y+7, BK);
        tbLine(dc, x+7, y+1, x+7, y+14, BK);
        tbOval(dc, x+4, y+1, x+10, y+14, BK);
        tbOval(dc, x+1, y+4, x+14, y+10, BK);
        break;
    case TBG_GEAR: { // 齿轮：外圈 + 8 个齿块 + 中心孔
        tbOval(dc, x+3, y+3, x+13, y+13, BK);
        static const int tx[8] = {7,11,12,11,7,3,2,3};
        static const int ty[8] = {1,3,7,11,13,11,7,3};
        for (int i = 0; i < 8; ++i) tbDot(dc, x+tx[i], y+ty[i], 3, BK);
        tbOval(dc, x+6, y+6, x+10, y+10, BK);
        break; }
    case TBG_QUESTION: // 圆圈 + 清晰问号（上半弧 + 竖笔 + 点）
        tbOval(dc, x+1, y+1, x+14, y+14, BK);
        tbLine(dc, x+5, y+5, x+7, y+3, BK);
        tbLine(dc, x+7, y+3, x+10, y+4, BK);
        tbLine(dc, x+10, y+4, x+11, y+6, BK);
        tbLine(dc, x+11, y+6, x+9, y+8, BK);
        tbLine(dc, x+9, y+8, x+8, y+10, BK);
        tbDot(dc, x+8, y+11, 2, BK);
        break;
    case TBG_BUBBLE: // 三点对话气泡
        tbOval(dc, x+1, y+2, x+14, y+12, GR);
        tbLine(dc, x+4, y+11, x+3, y+14, GR);
        tbLine(dc, x+3, y+14, x+8, y+12, GR);
        tbDot(dc, x+4, y+6, 2, GR);
        tbDot(dc, x+7, y+6, 2, GR);
        tbDot(dc, x+10, y+6, 2, GR);
        break;
    }
}

static int tbHitTest(POINT pt) {
    for (size_t i = 0; i < g_tbSlots.size(); ++i) {
        if (g_tbSlots[i].isSep()) continue;
        if (PtInRect(&g_tbSlots[i].rc, pt)) return (int)i;
    }
    return -1;
}
// 只使某个按钮槽位失效（下拉三角与 hover 底色都落在槽位矩形内）。
static void tbInvalidateSlot(HWND h, int idx) {
    if (idx >= 0 && idx < (int)g_tbSlots.size() && !g_tbSlots[idx].isSep())
        InvalidateRect(h, &g_tbSlots[idx].rc, FALSE);
}

static void tbPaint(HWND h) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);
    // 双缓冲：先在内存 DC 上画整条，再一次 BitBlt 到屏幕，消除 hover 闪烁。
    HDC dc = CreateCompatibleDC(hdc);
    HBITMAP memBm = CreateCompatibleBitmap(hdc, rc.right-rc.left, rc.bottom-rc.top);
    HGDIOBJ oldBm = SelectObject(dc, memBm);
    HBRUSH bg = CreateSolidBrush(ThemeCol().bg);
    FillRect(dc, &rc, bg); DeleteObject(bg);
    for (size_t i = 0; i < g_tbSlots.size(); ++i) {
        TbSlot& s = g_tbSlots[i];
        if (s.isSep()) {
            // Xftp：1px 竖线 #B8B8B8，上下各留 3px。
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(0xB8, 0xB8, 0xB8));
            HGDIOBJ op = SelectObject(dc, pen);
            int lx = (s.rc.left + s.rc.right) / 2;
            MoveToEx(dc, lx, s.rc.top + DPI(3), nullptr);
            LineTo(dc, lx, s.rc.bottom - DPI(3));
            SelectObject(dc, op); DeleteObject(pen);
            continue;
        }
        bool hover = ((int)i == g_tbHoverIdx);
        bool down  = ((int)i == g_tbDownIdx);
        bool on    = tbIsToggleOn(s.cmd);
        COLORREF fill = (down || hover) ? RGB(0xD8, 0xD8, 0xD8)
                      : on             ? RGB(0xC8, 0xC8, 0xC8)
                                       : ThemeCol().bg;
        HBRUSH b = CreateSolidBrush(fill); FillRect(dc, &s.rc, b); DeleteObject(b);
        if (down) {
            HBRUSH ib = CreateSolidBrush(RGB(0xA0,0xA6,0xAA));
            FrameRect(dc, &s.rc, ib); DeleteObject(ib);
        }
        if (on) DrawEdge(dc, &s.rc, BDR_SUNKENOUTER, BF_RECT);

        int ics = DPI(16);
        int ix = s.rc.left + DPI(TB_ICON_OFF);
        int iy = (s.rc.top + s.rc.bottom - ics) / 2;
        if (s.spriteX >= 0 && g_tbSprite) {
            tbDrawSprite(dc, s.spriteX, ix, iy, ics);
        } else if (s.glyph) {
            tbDrawGlyph(dc, s.glyph, ix, iy);
        } else if (s.ico) {
            DrawIconEx(dc, ix, iy, s.ico, ics, ics, 0, nullptr, DI_NORMAL);
        }
        if (s.drop) {
            // Xftp：6x4px 深灰下拉三角，位于槽位右侧。
            int ax = s.rc.right - DPI(11), ay = (s.rc.top + s.rc.bottom) / 2 - DPI(2);
            POINT tri[3] = { {ax, ay}, {ax + DPI(6), ay}, {ax + DPI(3), ay + DPI(4)} };
            tbFillPoly(dc, tri, 3, RGB(64, 64, 64));
        }
    }
    // 把内存 DC 一次性贴到屏幕，释放双缓冲资源。
    BitBlt(hdc, 0, 0, rc.right-rc.left, rc.bottom-rc.top, dc, 0, 0, SRCCOPY);
    SelectObject(dc, oldBm); DeleteObject(memBm); DeleteDC(dc);
    EndPaint(h, &ps);
}

static LRESULT CALLBACK ToolbarProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_PAINT: tbPaint(h); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEMOVE: {
            POINT pt{(short)LOWORD(lp), (short)HIWORD(lp)};
            int hit = tbHitTest(pt);
            if (hit != g_tbHoverIdx) {
                int prev = g_tbHoverIdx;
                g_tbHoverIdx = hit;
                tbInvalidateSlot(h, prev);   // 只刷旧的 hover 槽
                tbInvalidateSlot(h, hit);    // 和新的 hover 槽
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, h, 0};
                TrackMouseEvent(&tme);
            }
            return 0; }
        case WM_MOUSELEAVE:
            if (g_tbHoverIdx != -1 || g_tbDownIdx != -1) {
                tbInvalidateSlot(h, g_tbHoverIdx);
                tbInvalidateSlot(h, g_tbDownIdx);
                g_tbHoverIdx = -1; g_tbDownIdx = -1;
            }
            return 0;
        case WM_LBUTTONDOWN: {
            POINT pt{(short)LOWORD(lp), (short)HIWORD(lp)};
            int prev = g_tbDownIdx;
            g_tbDownIdx = tbHitTest(pt);
            SetCapture(h);
            tbInvalidateSlot(h, prev);
            tbInvalidateSlot(h, g_tbDownIdx);
            return 0; }
        case WM_LBUTTONUP: {
            POINT pt{(short)LOWORD(lp), (short)HIWORD(lp)};
            int hit = tbHitTest(pt);
            bool wasDown = (hit >= 0 && hit == g_tbDownIdx);
            int prev = g_tbDownIdx;
            g_tbDownIdx = -1;
            if (GetCapture() == h) ReleaseCapture();
            tbInvalidateSlot(h, prev);
            if (wasDown) {
                SendMessageW(GetParent(h), WM_COMMAND, MAKEWPARAM(g_tbSlots[hit].cmd, 0), 0);
            }
            return 0; }
        case WM_LBUTTONDBLCLK: return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) { SetCursor(LoadCursor(nullptr, IDC_ARROW)); return TRUE; }
            break;
    }
    return DefWindowProcW(h, m, wp, lp);
}

static void tbCreate(HWND parent) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{}; wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = ToolbarProc; wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = L"CraftToolbar";
        RegisterClassW(&wc);
        registered = true;
    }
    tbInitSprite();
    tbBuildSlots();
    g_toolbar = CreateWindowExW(0, L"CraftToolbar", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 10, 30,
        parent, (HMENU)900, GetModuleHandleW(nullptr), nullptr);
    tbLayout(10);
}

// Repaint + retooltip after a language switch.
static void tbRefresh() {
    if (!g_toolbar) return;
    tbUpdateTooltipText();
    InvalidateRect(g_toolbar, nullptr, TRUE);
}

// Keyboard navigation: move the hover/selection highlight for accessibility.
static void tbFocusFirst(HWND h) {
    if (g_tbSlots.empty()) return;
    g_tbHoverIdx = 0;
    InvalidateRect(h, nullptr, FALSE);
    UpdateWindow(h);
}
