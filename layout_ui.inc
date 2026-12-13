// ---- Main window layout (L-01 / L-02 / L-03 / L-06 / L-07) ----------------
// Rebuilds the whole client area: single-row icon toolbar, session pane with
// search + property table, two panes each with a full address bar (path, up,
// refresh, browse/history), and an 8-column transfer queue.


static HWND g_locUp, g_locRefresh, g_remUp, g_remRefresh, g_remHist;
static HWND g_locBackBtn=nullptr, g_locFwdBtn=nullptr;   // Xftp 前进/后退（本地）
static HWND g_remBackBtn=nullptr, g_remFwdBtn=nullptr;   // Xftp 前进/后退（远程）
static HWND g_locDrop=nullptr, g_remDrop=nullptr;   // 路径栏下拉按钮
static HIMAGELIST g_sessImg=nullptr;  // 会话树图标：文件夹 + 会话
static HWND g_hintBar=nullptr;   // Xftp 风格提示条（"要添加当前会话..."）

// 状态栏底色：#F0F0F0，整条到底，不画任何连接色带。
// 用户明确要求窗口最底部不出现横线：已连接/未连接都不铺 8px 色带。
// 主窗口 WM_NCCALCSIZE 仍把客户区扩到窗口底（保留这 8px 由状态栏填充），
// 否则 Win11 会在窗口最底部露出 DWM 边框线。
static LRESULT CALLBACK StatusBandProc(HWND h, UINT m, WPARAM wp, LPARAM lp,
                                       UINT_PTR idSub, DWORD_PTR ref) {
    (void)idSub; (void)ref;
    if (m == WM_ERASEBKGND) {
        HDC dc = (HDC)wp; RECT rc; GetClientRect(h, &rc);
        HBRUSH bg = CreateSolidBrush(RGB(0xF0, 0xF0, 0xF0));
        FillRect(dc, &rc, bg); DeleteObject(bg);
        return TRUE;
    }
    return DefSubclassProc(h, m, wp, lp);
}
// 连接状态变化后刷新状态栏（保留接口，当前无色带可刷新）。
static void statusBandRefresh(){ if (g_status) InvalidateRect(g_status, nullptr, TRUE); }

static HWND g_sessMag=nullptr;   // 会话搜索框右侧放大镜按钮（18px）
// Xftp 提示条实测（用户 2026-12-06 提供的原图，优先于 spec §2.4 的旧描述）：
//   背景 #F0F0F0；左侧是纯黑 1px 细线的「方框 + 号」图标（不是蓝色信息圆点）；
//   文字浅灰 #8A8A8A（ClearType 采样主色 144,144,144，不是深黑 #1E1E1E）；
//   图标 x=10、文字 x=28，无上下边框。
static LRESULT CALLBACK HintBarProc(HWND h, UINT m, WPARAM wp, LPARAM lp,
                                    UINT_PTR idSub, DWORD_PTR ref) {
    (void)idSub; (void)ref;
    switch (m) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
            RECT rc; GetClientRect(h, &rc);
            HBRUSH b = CreateSolidBrush(ThemeCol().hintBg);
            FillRect(dc, &rc, b); DeleteObject(b);

            // 黑线「方框 + 号」图标：外框约 12×12 @ x10,y(center-6)，
            // 右下角 7×7 的 +。用 1px 黑 pen 画，不用系统蓝色 info 图标。
            int ix = DPI(10), iy = (rc.top + rc.bottom - DPI(14)) / 2;
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(21, 24, 30));
            HGDIOBJ oldPen = SelectObject(dc, pen);
            // 方框 12×10：左侧双竖线（x 与 x+3），上/下横线，右侧下半开口
            int bx = ix, by = iy + DPI(1), bw = DPI(12), bh = DPI(10);
            MoveToEx(dc, bx + DPI(3), by, nullptr); LineTo(dc, bx + bw, by);   // top
            LineTo(dc, bx + bw, by + bh - DPI(3));                            // right (partial)
            MoveToEx(dc, bx, by, nullptr); LineTo(dc, bx, by + bh);           // left outer
            MoveToEx(dc, bx + DPI(3), by, nullptr); LineTo(dc, bx + DPI(3), by + bh); // left inner
            MoveToEx(dc, bx, by + bh, nullptr); LineTo(dc, bx + bw - DPI(3), by + bh); // bottom
            // + 号：右下角外侧，横竖各 6px
            int px = bx + bw - DPI(1), py = by + bh - DPI(2);
            MoveToEx(dc, px - DPI(3), py, nullptr); LineTo(dc, px + DPI(3), py);
            MoveToEx(dc, px, py - DPI(3), nullptr); LineTo(dc, px, py + DPI(3));
            SelectObject(dc, oldPen); DeleteObject(pen);

            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, g_theme==1 ? RGB(150,150,150) : RGB(144,144,144));
            // 提示条字号 12px em（Xftp 墨迹 12px，正文 11px，这里单独 +1）。
            HFONT hf = TabFont();
            HGDIOBJ oldFont = SelectObject(dc, hf);
            wchar_t txt[512]; GetWindowTextW(h, txt, 512);
            RECT trc = rc; trc.left = DPI(28);
            DrawTextW(dc, txt, -1, &trc, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
            SelectObject(dc, oldFont);
            EndPaint(h, &ps);
            return 0;
        }
    }
    return DefSubclassProc(h, m, wp, lp);
}

// Small flat icon buttons used by both address bars.
// g_addrState lives in craftFtp.cpp (declared before i18n.inc).
static LRESULT CALLBACK AddrBtnProc(HWND h, UINT m, WPARAM wp, LPARAM lp,
                                    UINT_PTR idSub, DWORD_PTR ref) {
    (void)idSub; (void)ref;
    int& s = g_addrState[h];
    switch (m) {
        case WM_MOUSEMOVE:
            if (!(s & 1)) {
                s |= 1; InvalidateRect(h, nullptr, FALSE);
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, h, 0}; TrackMouseEvent(&tme);
            }
            break;
        case WM_MOUSELEAVE:
            s = 0; InvalidateRect(h, nullptr, FALSE); break;
        case WM_LBUTTONDOWN: s |= 2; InvalidateRect(h, nullptr, FALSE); break;
        case WM_LBUTTONUP:   s &= ~2; InvalidateRect(h, nullptr, FALSE); break;
    }
    return DefSubclassProc(h, m, wp, lp);
}

static void DrawAddrBtn(LPDRAWITEMSTRUCT ds) {
    auto it = g_addrState.find(ds->hwndItem);
    int st = (it == g_addrState.end()) ? 0 : it->second;
    bool hover = (st & 1) != 0, down = (st & 2) != 0;
    HDC dc = ds->hDC; RECT rc = ds->rcItem;
    int id = GetDlgCtrlID(ds->hwndItem);
    // 下拉按钮内嵌在路径输入框右端：背景与输入框一致（白/浅灰），不是独立按钮槽。
    bool isDrop = (id == IDC_LOCDROP || id == IDC_REMDROP);
    if (!isDrop) {
        // Xftp 地址栏按钮（spec §2.6）：18×18，hover 中性灰 #D8D8D8、pressed #C8C8C8。
        HBRUSH b = CreateSolidBrush(down ? RGB(0xC8, 0xC8, 0xC8) : hover ? RGB(0xD8, 0xD8, 0xD8) : ThemeCol().addrBand);
        FillRect(dc, &rc, b); DeleteObject(b);
    }
    int icon = 0;
    switch (id) {
        case IDC_LOCUP: case IDC_REMUP: icon = 5119; break;
        case IDC_LOCREFRESH: case IDC_REMREFRESH: icon = 5106; break;
        case IDC_REMHIST: icon = 5121; break;
        case IDC_BROWSE: icon = 0; break;
        case IDC_SESSMAG: icon = 5120; break;   // 放大镜图标（tb_search）
    }
    int cx = (rc.left + rc.right) / 2, cy = (rc.top + rc.bottom) / 2;
    if (icon) {
        int ics = DPI(16);
        HICON ico = (HICON)LoadImageW(GetModuleHandleW(nullptr),
            MAKEINTRESOURCEW(icon), IMAGE_ICON, ics, ics, LR_DEFAULTCOLOR);
        if (ico) { DrawIconEx(dc, cx - ics / 2, cy - ics / 2, ico, ics, ics, 0, nullptr, DI_NORMAL); DestroyIcon(ico); }
    } else if (id == IDC_LOCBACK || id == IDC_LOCFWD ||
               id == IDC_REMBACK || id == IDC_REMFWD) {
        // Xftp 前进/后退：细线箭头 ← →（1px 杆 + 尖），不是实心三角。
        // 无历史时置灰，与 Xftp 一致。
        bool back = (id == IDC_LOCBACK || id == IDC_REMBACK);
        bool enabled = back ? (id==IDC_LOCBACK?canLocBack():canRemBack())
                            : (id==IDC_LOCFWD ?canLocFwd() :canRemFwd());
        int cx = (rc.left + rc.right) / 2, cy = (rc.top + rc.bottom) / 2;
        int aw = DPI(9), ah = DPI(7);
        int tip = back ? cx - aw/2 : cx + aw/2;   // 箭头尖端
        int tail= back ? cx + aw/2 : cx - aw/2;   // 杆尾
        COLORREF col = enabled ? RGB(80,86,96) : RGB(190,190,190);
        HPEN pen = CreatePen(PS_SOLID, DPI(1), col);
        HGDIOBJ op = SelectObject(dc, pen);
        MoveToEx(dc, tail, cy, nullptr); LineTo(dc, tip, cy);
        int hx = tip + (back ? DPI(3) : -DPI(3));
        MoveToEx(dc, hx, cy - ah/2, nullptr); LineTo(dc, tip, cy); LineTo(dc, hx, cy + ah/2);
        SelectObject(dc, op); DeleteObject(pen);
    } else if (id == IDC_LOCDROP || id == IDC_REMDROP) {
        // 透明命中层：路径框 EDIT 已把 ▼ 和右边框都画在自己客户区里，
        // 按钮只负责接收点击（置顶保证鼠标命中），这里什么都不画，
        // 否则 BS_OWNERDRAW 的背景/边框会盖住 EDIT 画的 ▼。
        (void)rc;
    }
}

static void buildLayout(HWND hwnd) {
    CreateUiFont();
    tbCreate(hwnd);   // L-01 single-row icon toolbar
    tabBarCreate(hwnd);   // S-09: in-window tab bar

    // Xftp hint bar (提示条): "要添加当前会话，点击左侧的箭头按钮。"
    g_hintBar = CreateWindowExW(0, L"STATIC", W(S_HINTBAR).c_str(),
        WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_LEFTNOWORDWRAP, 0, 0, 0, 0, hwnd,
        (HMENU)ID_HINT_BAR, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_hintBar, WM_SETFONT, (WPARAM)UiFont(), TRUE);
    SetWindowSubclass(g_hintBar, HintBarProc, 1, 0);

    // L-02/L-03 session pane: title, live search box, tree, property table.
    // Xftp 8 原图（1:1）：会话栏左上角标题恒为英文 "Session Manager"，
    // 即使中文界面也如此；"所有会话" 是树里的根节点，不是这里。
    // SS_OWNERDRAW 无必要：用 SS_CENTERIMAGE + 自绘背景，并给控件一块固定
    // 底色画刷，避免静态控件用父窗口 240 灰把 253 底色盖掉。
    g_sessTitle = CreateWindowExW(0, L"STATIC", L"Session Manager",
        WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | WS_CLIPSIBLINGS, 0, 0, 0, 0, hwnd,
        (HMENU)ID_SESSION_TITLE, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_sessTitle, WM_SETFONT, (WPARAM)UiFont(), TRUE);
    SetWindowSubclass(g_sessTitle, SessTitleProc, 1, 0);

    // Xftp 1:1 实测：会话搜索行是**纯白无边框**的一行，左上为空（没有
    // 「搜索会话...」占位文字），只有行尾一个放大镜。中文界面下那行灰色
    // 占位符在 Xftp 里根本不存在，是最扎眼的「不一样」。这里改为空文本。
    g_sessSearchCtl = CreateWindowExW(0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd,
        (HMENU)ID_SESSION_SEARCH, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_sessSearchCtl, WM_SETFONT, (WPARAM)UiFont(), TRUE);
    SetWindowSubclass(g_sessSearchCtl, FlatEditProc, 1, 0);

    // Xftp 搜索框右侧放大镜按钮（18px，自绘放大镜图标）
    g_sessMag = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        0, 0, 0, 0, hwnd, (HMENU)0, GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(g_sessMag, AddrBtnProc, 1, 0);
    SetWindowLongPtrW(g_sessMag, GWLP_ID, IDC_SESSMAG);

    g_sess = CreateWindowExW(WS_EX_STATICEDGE, WC_TREEVIEWW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASBUTTONS | TVS_HASLINES |
        TVS_LINESATROOT | TVS_SHOWSELALWAYS, 0, 0, 0, 0, hwnd,
        (HMENU)ID_SESSION_LIST, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_sess, WM_SETFONT, (WPARAM)UiFont(), TRUE);
    // Xftp 会话树每个节点都有图标；之前没有 ImageList，iImage 全被忽略，
    // 只剩光秃秃的文字和虚线，这是「空/山寨」观感的来源之一。
    if (!g_sessImg) {
        g_sessImg = ImageList_Create(DPI(16), DPI(16), ILC_COLOR32 | ILC_MASK, 3, 1);
        SHFILEINFOW sfi{};
        SHGetFileInfoW(L"", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
            SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
        ImageList_AddIcon(g_sessImg, sfi.hIcon); DestroyIcon(sfi.hIcon);   // 0: folder
        // craftShell-style session icon: a hand-drawn monitor (screen + stand),
        // replacing the old SHGetFileInfo("x.txt") "notepad + pencil" glyph,
        // which looked nothing like a connection. Drawn with GDI onto a
        // magenta-backed bitmap; magenta becomes the transparent mask colour.
        {
            const int sz = DPI(16);
            HDC scr = GetDC(nullptr);
            HBITMAP hb = CreateCompatibleBitmap(scr, sz, sz);
            HDC mdc = CreateCompatibleDC(scr);
            HGDIOBJ oldBmp = SelectObject(mdc, hb);
            HBRUSH mag = CreateSolidBrush(RGB(255, 0, 255));
            RECT rc{ 0, 0, sz, sz }; FillRect(mdc, &rc, mag);
            SetBkMode(mdc, TRANSPARENT);
            HPEN pen = CreatePen(PS_SOLID, DPI(1), RGB(56, 142, 62));   // craftShell green
            HGDIOBJ oldPen = SelectObject(mdc, pen);
            Rectangle(mdc, DPI(2), DPI(3), DPI(13), DPI(10));                          // screen
            MoveToEx(mdc, DPI(7), DPI(10), nullptr); LineTo(mdc, DPI(7), DPI(13));      // stand
            MoveToEx(mdc, DPI(4), DPI(13), nullptr); LineTo(mdc, DPI(11), DPI(13));     // base
            SelectObject(mdc, oldPen); DeleteObject(pen);
            DeleteObject(mag);
            SelectObject(mdc, oldBmp); DeleteDC(mdc); ReleaseDC(nullptr, scr);
            ImageList_AddMasked(g_sessImg, hb, RGB(255, 0, 255));       // 1: session monitor
            DeleteObject(hb);
        }
    }
    TreeView_SetImageList(g_sess, g_sessImg, TVSIL_NORMAL);

    g_sessPropCtl = CreateWindowExW(WS_EX_STATICEDGE, WC_LISTVIEWW, nullptr,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER,
        0, 0, 0, 0, hwnd, (HMENU)ID_SESSION_PROP, GetModuleHandleW(nullptr), nullptr);
    ListView_SetExtendedListViewStyle(g_sessPropCtl, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    SendMessageW(g_sessPropCtl, WM_SETFONT, (WPARAM)UiFont(), TRUE);
    g_colWList[CLW_SESS]=g_sessPropCtl;
    { LVCOLUMNW pc{}; pc.mask = LVCF_TEXT | LVCF_WIDTH;
      pc.pszText = (LPWSTR)L""; pc.cx = g_colW[CLW_SESS][0]>0 ? g_colW[CLW_SESS][0] : DPI(60);  ListView_InsertColumn(g_sessPropCtl, 0, &pc);
      pc.pszText = (LPWSTR)L""; pc.cx = g_colW[CLW_SESS][1]>0 ? g_colW[CLW_SESS][1] : DPI(130); ListView_InsertColumn(g_sessPropCtl, 1, &pc); }

    // L-06 address bars: path edit + [up][refresh] (+ browse / history).
    // Xftp：地址栏有一条贯穿的浅灰底色带（主窗口绘制，见 WndProcInner 的
    // WM_ERASEBKGND 填充 g_addrBandRect），与上方标签行、下方白色表头区分。
    g_locPath = CreateWindowExW(0, L"EDIT", utf8ToWide(g_localDir).c_str(),
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd,
        (HMENU)ID_LOCAL_PATH, GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(g_locPath, FlatEditProc, 1, 0);
    // 左内边距留给文件夹图标、右内边距留给内嵌的 ▼（Xftp 地址栏 1:1）。
    SendMessageW(g_locPath, EM_SETMARGINS, EC_LEFTMARGIN|EC_RIGHTMARGIN, MAKELPARAM(DPI(24), DPI(20)));
    for (HWND* p : {&g_locUp, &g_locRefresh, &g_btnBrowse}) {
        *p = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, hwnd, (HMENU)0, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(*p, WM_SETFONT, (WPARAM)UiFont(), TRUE);
        SetWindowSubclass(*p, AddrBtnProc, 1, 0);
    }
    SetWindowLongPtrW(g_locUp, GWLP_ID, IDC_LOCUP);
    SetWindowLongPtrW(g_locRefresh, GWLP_ID, IDC_LOCREFRESH);
    SetWindowLongPtrW(g_btnBrowse, GWLP_ID, IDC_LOCDROP);
    // Xftp 前进/后退（本地）
    for (HWND* p : {&g_locBackBtn, &g_locFwdBtn}) {
        *p = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, hwnd, (HMENU)0, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(*p, WM_SETFONT, (WPARAM)UiFont(), TRUE);
        SetWindowSubclass(*p, AddrBtnProc, 1, 0);
    }
    SetWindowLongPtrW(g_locBackBtn, GWLP_ID, IDC_LOCBACK);
    SetWindowLongPtrW(g_locFwdBtn, GWLP_ID, IDC_LOCFWD);

    g_remPath = CreateWindowExW(0, L"EDIT", L"/",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd,
        (HMENU)ID_REMOTE_PATH, GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(g_remPath, FlatEditProc, 1, 0);
    SendMessageW(g_remPath, EM_SETMARGINS, EC_LEFTMARGIN|EC_RIGHTMARGIN, MAKELPARAM(DPI(24), DPI(20)));
    for (HWND* p : {&g_remUp, &g_remRefresh, &g_remHist}) {
        *p = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, hwnd, (HMENU)0, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(*p, WM_SETFONT, (WPARAM)UiFont(), TRUE);
        SetWindowSubclass(*p, AddrBtnProc, 1, 0);
    }
    SetWindowLongPtrW(g_remUp, GWLP_ID, IDC_REMUP);
    SetWindowLongPtrW(g_remRefresh, GWLP_ID, IDC_REMREFRESH);
    SetWindowLongPtrW(g_remHist, GWLP_ID, IDC_REMDROP);
    // Xftp 前进/后退（远程）
    for (HWND* p : {&g_remBackBtn, &g_remFwdBtn}) {
        *p = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, hwnd, (HMENU)0, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(*p, WM_SETFONT, (WPARAM)UiFont(), TRUE);
        SetWindowSubclass(*p, AddrBtnProc, 1, 0);
    }
    SetWindowLongPtrW(g_remBackBtn, GWLP_ID, IDC_REMBACK);
    SetWindowLongPtrW(g_remFwdBtn, GWLP_ID, IDC_REMFWD);

    // 回退 spec §2.7 的 16×DPI(20) 高 image list：高 DPI 下会拉高行高并与列头错位。
    // 恢复 16×DPI(16)，REPORT 视图行高回到改动前的默认值。
    g_paneImg = ImageList_Create(DPI(16), DPI(16), ILC_COLOR32 | ILC_MASK, 4, 1);
    { HICON hFolder=nullptr;
      // Use the real Windows folder icon via SHGetStockIconInfo(SIID_FOLDER).
      // SHGetFileInfo(L"", FILE_ATTRIBUTE_DIRECTORY, ...USEFILEATTRIBUTES) used
      // here before returned the "network location" glyph (Windows logo + green
      // LED) on this machine instead of a plain folder — see user screenshot.
      SHSTOCKICONINFO sii{}; sii.cbSize=sizeof(sii);
      if(SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON|SHGSI_SMALLICON, &sii)))
          hFolder=sii.hIcon;
      if(!hFolder){
          SHFILEINFOW sfi{};
          SHGetFileInfoW(L"", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
              SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
          hFolder=sfi.hIcon;
      }
      g_dirIconIdx = hFolder ? ImageList_AddIcon(g_paneImg, hFolder) : -1;
      if(g_dirIconIdx<0) g_dirIconIdx=0;
      if(hFolder) DestroyIcon(hFolder); }
    // L-10: 文件类型图标由 PaneIconIndex 按扩展名动态加入 g_paneImg，不在此预载。
    // G-08: allow the user to drag column headers to reorder columns and apply the
    // persisted display order. Header is the ListView's child; enable HDS_DRAGDROP
    // so HDN_* drag notifications are delivered, then restore the saved order.
    auto colEnableReorder=[&](HWND lv,int list){
        if(!lv) return;
        HWND hdr=ListView_GetHeader(lv);
        if(hdr){
            LONG_PTR st=GetWindowLongPtrW(hdr,GWL_STYLE);
            SetWindowLongPtrW(hdr,GWL_STYLE,st|HDS_DRAGDROP);
        }
        int ord[8];
        for(int i=0;i<g_colWCount[list];++i) ord[i]=g_colOrder[list][i];
        ListView_SetColumnOrderArray(lv,g_colWCount[list],ord);
    };

    g_locList = CreateWindowExW(0, WC_LISTVIEWW, nullptr,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_EDITLABELS,
        0, 0, 0, 0, hwnd, (HMENU)ID_LOCAL_LIST, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_locList, WM_SETFONT, (WPARAM)UiFont(), TRUE);   // L-10: 与全局 UI 字体一致
    ListView_SetExtendedListViewStyle(g_locList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    ListView_SetImageList(g_locList, g_paneImg, LVSIL_SMALL);
    SetWindowSubclass(g_locList, ListEdgeProc, 1, 0);
    // 行高 20px（Xftp 实测，spec §2.7）：REPORT 视图行高随 small image list 高度走，
    // g_paneImg 已建为 DPI(16) 高（见下），此处无需额外调用。
    // Xftp 表头字体：Microsoft YaHei 12px em（与标签栏同一字体）。
    { HWND hdr=ListView_GetHeader(g_locList);
      if(hdr) SendMessageW(hdr,WM_SETFONT,(WPARAM)TabFont(),TRUE); }
    g_colWList[CLW_LOC]=g_locList;
    LVCOLUMNW c{}; c.mask = LVCF_TEXT | LVCF_WIDTH;
    const int defW[4] = {DPI(200), DPI(90), DPI(62), DPI(188)};
    // 创建列时直接写入本地化列名（与队列面板一致），不依赖后续 RefreshAllHeaders。
    { const int lk[4]={S_COL_NAME,S_COL_SIZE,S_COL_TYPE,S_COL_MODIFIED};
      for (int i = 0; i < 4; ++i) {
          std::wstring hn = W(lk[i]);
          c.pszText = (LPWSTR)hn.c_str(); c.cx = g_colW[CLW_LOC][i]>0 ? g_colW[CLW_LOC][i] : defW[i]; ListView_InsertColumn(g_locList, i, &c); } }
    colEnableReorder(g_locList,CLW_LOC);

    g_remList = CreateWindowExW(0, WC_LISTVIEWW, nullptr,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_EDITLABELS,
        0, 0, 0, 0, hwnd, (HMENU)ID_REMOTE_LIST, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_remList, WM_SETFONT, (WPARAM)UiFont(), TRUE);   // L-10: 与全局 UI 字体一致
    ListView_SetExtendedListViewStyle(g_remList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    ListView_SetImageList(g_remList, g_paneImg, LVSIL_SMALL);
    SetWindowSubclass(g_remList, ListEdgeProc, 1, 0);
    // 远程表头同本地：Microsoft YaHei 12px em。
    { HWND hdr=ListView_GetHeader(g_remList);
      if(hdr) SendMessageW(hdr,WM_SETFONT,(WPARAM)TabFont(),TRUE); }
    g_colWList[CLW_REM]=g_remList;
    // 远程面板 6 列（Xftp 8 对齐）：名称/大小/类型/修改时间/属性/所有者,权限
    // 创建列时直接写入本地化列名（与队列面板一致），不依赖后续 RefreshAllHeaders。
    { const int defWRem[6] = {DPI(200), DPI(90), DPI(62), DPI(188), DPI(90), DPI(120)};
      const int rk[6] = {S_COL_NAME, S_COL_SIZE, S_COL_TYPE, S_COL_MODIFIED, S_COL_ATTRS, S_COL_OWNER};
      for (int i = 0; i < 6; ++i) {
          std::wstring hn = W(rk[i]);
          c.pszText = (LPWSTR)hn.c_str(); c.cx = g_colW[CLW_REM][i]>0 ? g_colW[CLW_REM][i] : defWRem[i]; ListView_InsertColumn(g_remList, i, &c); } }
    colEnableReorder(g_remList,CLW_REM);

    // WS_CLIPCHILDREN：TabSubProc 会整片刷灰自绘，若不裁剪子窗口，这次刷灰会盖住
    // 作为子窗口的队列/日志控件，导致首屏一片空白、必须鼠标划过局部重绘才出现内容。
    g_botTab = CreateWindowExW(0, WC_TABCONTROLW, L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | TCS_OWNERDRAWFIXED, 0, 0, 0, 0, hwnd,
        (HMENU)ID_BOTTOM_TAB, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_botTab, WM_SETFONT, (WPARAM)UiFont(), TRUE);
    SetWindowSubclass(g_botTab, TabSubProc, 1, 0);
    { // 1px 分隔线：原生 TabControl 会盖掉父窗口绘制，必须用独立子窗口压在上面。
      WNDCLASSW lc{}; lc.lpfnWndProc=QueueLineProc; lc.hInstance=GetModuleHandleW(nullptr);
      lc.hCursor=LoadCursor(nullptr,IDC_ARROW); lc.hbrBackground=nullptr;
      lc.lpszClassName=L"CraftQueueLine";
      if(!GetClassInfoW(lc.hInstance,lc.lpszClassName,&lc)) RegisterClassW(&lc);
      g_queueTopLine=CreateWindowExW(0,lc.lpszClassName,L"",WS_CHILD|WS_VISIBLE,
          0,0,0,0,hwnd,nullptr,lc.hInstance,nullptr); }
    { TCITEMW ti{}; ti.mask = TCIF_TEXT;
      std::wstring t0 = W(S_TAB_TRANSFER), t1 = W(S_TAB_LOG);
      ti.pszText = (LPWSTR)t0.c_str(); SendMessageW(g_botTab, TCM_INSERTITEMW, 0, (LPARAM)&ti);
      ti.pszText = (LPWSTR)t1.c_str(); SendMessageW(g_botTab, TCM_INSERTITEMW, 1, (LPARAM)&ti);
      SendMessageW(g_botTab, TCM_SETCURSEL, 0, 0); g_botPage = 0; }

    // LVS_NOCOLUMNHEADER：Xftp 队列列头是自绘色带，原生白表头必须彻底不创建。
    g_queue = CreateWindowExW(0, WC_LISTVIEWW, nullptr, WS_CHILD | LVS_REPORT | LVS_NOCOLUMNHEADER,
        0, 0, 0, 0, g_botTab, (HMENU)ID_QUEUE_LIST, GetModuleHandleW(nullptr), nullptr);
    ListView_SetExtendedListViewStyle(g_queue, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    g_colWList[CLW_QUEUE]=g_queue;
    // 队列 7 列按 Xftp 8 原图：名称/状态/进度/大小/本地路径/<-->（方向）/远程路径。
    // 之前按旧文档加了 速度/估计剩余/经过时间 三列，原图根本没有，已删。
    // 第 8 列「失败原因」为本项目追加（Xftp 只显示「出错」，看不到原因）。
    { const int qw[QCOL_COUNT] = {DPI(180), DPI(75), DPI(90), DPI(75), DPI(150),
                                  DPI(56), DPI(150), DPI(200)};
      const int qk[QCOL_COUNT] = {S_Q_FILE, S_Q_STATUS, S_Q_PROGRESS, S_Q_SIZE,
                                  S_Q_LOCALPATH, S_Q_DIR, S_Q_REMOTEPATH, S_Q_REASON};
      for (int i = 0; i < QCOL_COUNT; ++i) {
          std::wstring h = W(qk[i]);
          c.pszText = (LPWSTR)h.c_str(); c.cx = g_colW[CLW_QUEUE][i]>0 ? g_colW[CLW_QUEUE][i] : qw[i]; ListView_InsertColumn(g_queue, i, &c);
      }
      colEnableReorder(g_queue,CLW_QUEUE);
      // Xftp 队列列头：24px、#E5E8EF 底、#D3DCE6 底边框、12px 文字。
      // 系统 ListView 表头是白色且高度受主题控制，这里隐藏它，改用自绘带。
      HWND qhdr=ListView_GetHeader(g_queue);
      if(qhdr) ShowWindow(qhdr,SW_HIDE);
      g_qHeader = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_OWNERDRAW,
          0, 0, 0, 0, g_botTab, (HMENU)(ID_QUEUE_LIST+1), GetModuleHandleW(nullptr), nullptr);
      // 自绘色带本身不响应鼠标：装上分隔线拖拽调列宽的子类，并让色带跟随列表滚动。
      SetWindowSubclass(g_qHeader, QueueHdrSubProc, 2, 0);
      SetWindowSubclass(g_queue, QueueListSubProc, 3, 0);
    }

    // G-06: log page is a RichEdit (RICHEDIT50W / MSFTEDIT_CLASS) so lines can be
    // colour-coded by severity (INFO=black, WARN=amber, ERROR=red) and the page
    // supports Clear / Save As... from a right-click context menu.
    LoadLibraryW(L"msftedit.dll");   // ensure the RichEdit 5.0 control class exists
    g_log = CreateWindowExW(WS_EX_STATICEDGE, MSFTEDIT_CLASS, nullptr,
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
        0, 0, 0, 0, g_botTab, (HMENU)ID_LOG_EDIT, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_log, WM_SETFONT, (WPARAM)UiFont(), TRUE);
    // Allow right-click context menu + auto-scroll to end on append.
    SendMessageW(g_log, EM_SETEVENTMASK, 0, ENM_LINK);
    SendMessageW(g_log, EM_SETUNDOLIMIT, 0, 0);   // no undo (read-only log)
    SetWindowSubclass(g_log, LogEdgeProc, 1, 0);  // G-06: Clear / Save As... menu
    for (HWND x : {g_queue, g_locPath, g_remPath, g_sessPropCtl})
        SendMessageW(x, WM_SETFONT, (WPARAM)UiFont(), TRUE);

    // Xftp 状态栏无右下角尺寸手柄（spec §2.10），去掉 SBARS_SIZEGRIP。
    g_status = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE,
        0, 0, 0, 0, hwnd, (HMENU)901, GetModuleHandleW(nullptr), nullptr);
    // 状态栏底部连接色带（spec §2.10）：子类化，绘制完默认内容后在最底部铺一条
    // 8px 实心色带——已连接 #037376、未连接 #8B8B8B。
    if (g_status) SetWindowSubclass(g_status, StatusBandProc, 1, 0);
    { int parts[3] = {0, 0, 0}; SendMessageW(g_status, SB_SETPARTS, 3, (LPARAM)parts); }

    // Quick-connect bar (host / user / pass / protocol / Connect)
    // S-07: a "default session" dropdown on the far left. Selecting a saved
    // session fills the quick-connect fields so one click connects it (link bar).
    g_qcDefSess = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 0, 0, hwnd, (HMENU)IDC_QC_DEFSESS, GetModuleHandleW(nullptr), nullptr);
    g_qcHost = CreateWindowExW(0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, (HMENU)IDC_QC_HOST, GetModuleHandleW(nullptr), nullptr);
    g_qcUser = CreateWindowExW(0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, (HMENU)IDC_QC_USER, GetModuleHandleW(nullptr), nullptr);
    g_qcPass = CreateWindowExW(0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, (HMENU)IDC_QC_PASS, GetModuleHandleW(nullptr), nullptr);
    g_qcProto = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST, 0, 0, 0, 0, hwnd, (HMENU)IDC_QC_PROTO, GetModuleHandleW(nullptr), nullptr);
    { const wchar_t* ps[] = {L"FTP", L"SFTP", L"FTPS", L"FTPES", L"WEBDAV", L"WEBDAVS"};
      for (int i = 0; i < 6; ++i) SendMessageW(g_qcProto, CB_ADDSTRING, 0, (LPARAM)ps[i]);
      SendMessageW(g_qcProto, CB_SETCURSEL, 0, 0); }
    g_qcBtn = CreateWindowExW(0, L"BUTTON", W(S_QC_CONNECT).c_str(),
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)IDC_QC_CONNECT, GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(g_qcBtn, QcBtnProc, 1, 0);
    for (HWND e : {g_qcHost, g_qcUser, g_qcPass}) SetWindowSubclass(e, FlatEditProc, 1, 0);
    for (HWND e : {g_qcHost, g_qcUser, g_qcPass, g_qcProto, g_qcBtn, g_qcDefSess})
        SendMessageW(e, WM_SETFONT, (WPARAM)UiFont(), TRUE);
    // Xftp 1:1：快速连接框白底从 x=22 起，文字 x=30 → 内边距 8px。
    // 同时解除 IME 关联：这三个框只输入主机名/账号/密码（ASCII），若中文
    // 输入法激活，Backspace/Delete 会先被 IME 组合吞掉，表现为「删除键没用」。
    for (HWND e : {g_qcHost, g_qcUser, g_qcPass}){
        SendMessageW(e, EM_SETMARGINS, EC_LEFTMARGIN, MAKELPARAM(DPI(8), 0));
        ImmAssociateContext(e, nullptr);
    }
}

// S-07: fill the quick-connect bar from a saved session (link-bar one click).
static void fillQcFromSession(int idx){
    if(!g_qcHost||!g_qcUser||!g_qcPass||!g_qcProto) return;
    if(idx<0||(size_t)idx>=g_sessions.size()) return;
    const Session& s=g_sessions[idx];
    SetWindowTextW(g_qcHost,utf8ToWide(s.host).c_str());
    SetWindowTextW(g_qcUser,utf8ToWide(s.user).c_str());
    SetWindowTextW(g_qcPass,utf8ToWide(s.pass).c_str());
    // Keep the password masked after auto-fill (the QC box masks only on focus).
    SetWindowLongPtrW(g_qcPass,GWL_STYLE,GetWindowLongPtrW(g_qcPass,GWL_STYLE)|ES_PASSWORD);
    const wchar_t* ps[]={L"FTP",L"SFTP",L"FTPS",L"FTPES"};
    int pi=0; for(int i=0;i<4;++i) if(ps[i]==utf8ToWide(s.proto)){ pi=i; break; }
    SendMessageW(g_qcProto,CB_SETCURSEL,pi,0);
    if(g_qcBtn) SetFocus(g_qcBtn);   // ready to hit Connect
}

// S-07: rebuild the default-session dropdown (host/name list) from g_sessions.
// Preserves the current selection by session index where possible.
static void qcDefSessRefresh(){
    if(!g_qcDefSess) return;
    int keep=(int)SendMessageW(g_qcDefSess,CB_GETCURSEL,0,0);
    SendMessageW(g_qcDefSess,CB_RESETCONTENT,0,0);
    for(size_t i=0;i<g_sessions.size();++i){
        const Session& s=g_sessions[i];
        std::wstring label=utf8ToWide(s.name);
        if(!s.host.empty()) label += L" ("+utf8ToWide(s.host)+L")";
        if(label.empty()) label=L"(未命名会话)";
        SendMessageW(g_qcDefSess,CB_ADDSTRING,0,(LPARAM)label.c_str());
        // Combo item data carries the session index.
        SendMessageW(g_qcDefSess,CB_SETITEMDATA,(WPARAM)i,(LPARAM)i);
    }
    if(keep>=0 && keep<(int)g_sessions.size()) SendMessageW(g_qcDefSess,CB_SETCURSEL,keep,0);
}

static void AutoFitNameColumn(HWND lv, int paneW) {
    // Name column absorbs the leftover width so a full listing never needs a
    // horizontal scrollbar; the other columns keep their content-driven widths.
    // Xftp 对齐：远程面板 6 列（名称/大小/类型/修改时间/属性/所有者），本地 4 列。
    // 这里按面板实际列数分配，否则远程的属性/所有者两列会被挤出面板外。
    if (!lv || paneW <= 0) return;
    int usable = paneW - DPI(6) - GetSystemMetrics(SM_CXVSCROLL);
    if (usable < DPI(120)) usable = DPI(120);
    bool remote = (lv == g_remList);
    // 各固定列的内容驱动宽度（96dpi 基准）
    // 类型列 62px 才能完整显示「快捷方式」/「文件夹」，之前 50px 被截成「文件...」。
    int wFixed[5] = { DPI(70), DPI(62), DPI(114), DPI(90), DPI(120) }; // size/type/time/attrs/owner
    int ncols     = remote ? 6 : 4;          // 固定列数（含名称共 ncols+? 用下式表达）
    int nFixed    = remote ? 5 : 3;          // 除名称外的固定列数
    int fixed = 0;
    for (int i = 0; i < nFixed; ++i) fixed += wFixed[i];
    int wName = usable - fixed;
    if (wName < DPI(80)) {
        // 面板太窄：名称列保底 80，其余按比例压缩。
        wName = DPI(80);
        fixed = usable - wName;
        if (fixed < DPI(150)) fixed = DPI(150);
        int totBase = 0; for (int i = 0; i < nFixed; ++i) totBase += wFixed[i];
        int acc = 0;
        for (int i = 0; i < nFixed; ++i) {
            wFixed[i] = fixed * wFixed[i] / totBase;
            acc += wFixed[i];
        }
        wFixed[nFixed - 1] += fixed - acc;   // 余数补给最后一列，避免合计差 1px
    }
    (void)ncols;
    // 用 ListView_SetColumnWidth 只改宽度，不影响表头文案
    // （ListView_SetColumn 用 LVCF_WIDTH mask 会把 pszText 清空）
    ListView_SetColumnWidth(lv, 0, wName);
    for (int i = 0; i < nFixed; ++i) {
        ListView_SetColumnWidth(lv, i + 1, wFixed[i]);
    }
}

static void doLayout(HWND hwnd) {
    RECT rc; GetClientRect(hwnd, &rc);
    int W = rc.right, Hc = rc.bottom;
    // 顶部各带是 Xftp 8 的**固定像素高度**，不随窗口高度缩放。
    // 旧实现按窗口高度百分比 wy(6.5)/wy(9)... 定位：在 979px 高窗口恰好对上，
    // 但窗口变成 802px 时 wy(6.5) 算出负值，工具栏/快速连接/提示条/标签行
    // 全部互相叠压（用户并排截图里可见文字重叠）。改为从客户区顶部累加。
    // 严格按 XFTP_UI_STYLE_SPEC_20261206.md §1.3 的 1400×900 @96dpi 纵向地图：
    // 客户区自菜单栏下沿起算（窗口坐标 y=51），各带依次
    // 工具栏39 / 快速连接27 / 提示条29 / 过渡1 / 标签行26+蓝线4 /
    // 过渡8 / 地址栏26 / 列头18 / 列表 / 队列 / 状态栏23 / 连接色带8。
    // 本机 GetDpiForSystem()=96，g_dpiScale=1，DPI() 即 1:1。
    const int pad = DPI(6);
    int tbY = 0,               tbH   = DPI(39);
    int qcY = tbY + tbH,       qcH   = DPI(27);
    int hintY = qcY + qcH,     hintH = DPI(29);
    int topY = hintY + hintH + DPI(1);   // 标签行 / Session Manager
    // 标签行实测总高 38px：标签本体 34 + 底部 4px 横线（spec §1.3）。
    const int tabRowH = DPI(34);
    const int tabRuleH = DPI(4);
    const int sessSearchH = DPI(24);
    const int pathH   = DPI(20);   // 路径框 20px，外层地址带 26px
    // 标签行 + 横线 + 地址带(26) = 文件列头起点（目标窗口 y=211）
    int listTop = topY + tabRowH + tabRuleH + DPI(26);
    // 状态栏视觉高度 23px + 底部 8px 连接色带；客户区已由 WM_NCCALCSIZE
    // 扩展到窗口底，因此这里用 31px 才能保持状态栏上沿仍在 Xftp 的 y869。
    int statH = DPI(31);
    // 底部队列：标签条32 + 列头24 + 列表。
    // 客户区扩展到窗口底后 Hc 多 8px，系数相应回退，保持队列上沿 y592。
    int queueH = (int)(0.305 * Hc);
    if (queueH < DPI(120)) queueH = DPI(120);
    int qyT = Hc - statH - queueH - pad;
    if (qyT < listTop + DPI(90)) qyT = listTop + DPI(90);
    if (g_status) SendMessageW(g_status, SB_SETMINHEIGHT, statH, 0);

    if (g_toolbar) { MoveWindow(g_toolbar, 0, tbY, W, tbH, TRUE); tbLayout(W); }

    // §5 快速连接栏：3 个输入框（主机 / 用户名 / 密码）+ 密码框后的「连接」按钮。
    // 主机名框占大头（约 70%），用户名/密码各约 15%，字段间 2px 间隙、
    // 均无外框（纯白底）。右侧留出按钮宽度，密码框相应收窄。
    // g_qcDefSess / g_qcProto 代码保留但不再显示。
    // Xftp 1:1：三框白底 x=22..978 / 981..1185 / 1188..1388。
    // 左边留 22px（锁图标占 x14..21）；按钮在密码框右侧。
    // 注意 qcPad 是客户区坐标；客户区左缘在窗口 x=8，所以 14 → 窗口 x=22。
    { int qcPad = DPI(14), qcRight = DPI(12);
      int btnW = DPI(64), btnGap = DPI(4);       // 连接按钮宽度 + 与密码框间隙
      int inner = W - qcPad - qcRight - btnW - btnGap;
      int gap = DPI(2);
      // 用户名/密码按 Xftp 比例（各约 15%），但给最小值，窄窗口下不会压到只剩几个字符。
      int uw = inner * 15 / 100; if (uw < DPI(80)) uw = DPI(80);
      int pw = uw;
      if (uw + pw + gap * 2 >= inner) { uw = pw = (inner - gap * 2) / 2; }
      int hw = inner - uw - pw - gap * 2; if (hw < DPI(80)) hw = DPI(80);
      int x = qcPad;
      // Xftp 快速连接框：无外框、占满整条 27px 高度（spec §2.3）。
      if (g_qcHost) { MoveWindow(g_qcHost, x, qcY, hw, qcH, TRUE); x += hw + gap; }
      if (g_qcUser) { MoveWindow(g_qcUser, x, qcY, uw, qcH, TRUE); x += uw + gap; }
      if (g_qcPass) { MoveWindow(g_qcPass, x, qcY, pw, qcH, TRUE); x += pw + btnGap; }
      if (g_qcBtn) { MoveWindow(g_qcBtn, x, qcY, btnW, qcH, TRUE); ShowWindow(g_qcBtn, SW_SHOW); }
      for (HWND h : {g_qcDefSess, g_qcProto}) if (h) MoveWindow(h, 0, 0, 0, 0, FALSE); }

    if (g_hintBar) MoveWindow(g_hintBar, pad, hintY, W - pad * 2, hintH, TRUE);

    // §2 标签行：Session Manager 标题占左侧会话栏，标签栏从会话栏右边到窗口右，同一行。
    // Xftp 实测会话栏宽 225px（spec §1.4）；窄窗口才按比例收敛，避免面板被挤没。
    int sessW = g_showSess ? DPI(225) : 0;
    if (g_showSess) {
        int capW = (int)(0.42 * W);
        if (sessW > capW) sessW = capW;
    }
    // Xftp: 会话栏（树 + 底部属性表）贯穿到状态栏上沿；底部队列只在右侧
    // 文件面板区域，不横跨会话栏。之前队列覆盖全宽，会话栏被拦腰截断，
    // 这是第一眼「不像」的最大结构原因。
    int sessBottom = Hc - statH;
    int listH = qyT - listTop - pad;
    if (listH < DPI(90)) listH = DPI(90);
    // §2.4/§1.2：左右面板各一条标签栏（Xftp 同款）。分栏坐标与下方文件面板一致：
    //   左面板 x0 = pad + sessW，宽 paneW；右面板从 x0+paneW+pad 到窗口右边。
    int x0 = pad + sessW;
    int paneW = (W - x0 - pad * 3) / 2;
    if (paneW < DPI(120)) paneW = DPI(120);
    int rxBar = x0 + paneW + pad;
    int rwBar = W - rxBar - pad;
    tabBarLayout(hwnd, topY, tabRowH + tabRuleH, x0, paneW, 0);
    tabBarLayout(hwnd, topY, tabRowH + tabRuleH, rxBar, rwBar, 1);

    if (g_showSess) {
        // §2/§3：标题行 -> 搜索行 -> 会话树 -> 属性表（8 行，贴会话栏底部）。
        MoveWindow(g_sessTitle, pad, topY, sessW - DPI(4), tabRowH, TRUE);
        int magW = DPI(18);
        int searchW = sessW - DPI(4) - magW;
        // 搜索行高 24px（Xftp 实测），之前复用地址栏的 20px 显得扁。
        MoveWindow(g_sessSearchCtl, pad, topY + tabRowH, searchW, sessSearchH, TRUE);
        MoveWindow(g_sessMag, pad + searchW + DPI(2), topY + tabRowH, magW, sessSearchH, TRUE);
        // 属性表固定 8 行（§3.1）：行高 + 表头 + 边框，贴会话栏底部。
        int propH = DPI(19) * 8 + DPI(22) + DPI(6);
        int treeTop = listTop;
        int treeH = sessBottom - treeTop - propH - DPI(4);
        if (treeH < DPI(60)) treeH = DPI(60);
        MoveWindow(g_sess, pad, treeTop, sessW - DPI(4), treeH, TRUE);
        int propY = treeTop + treeH + DPI(2);
        int pH = sessBottom - propY - DPI(2); if (pH < DPI(60)) pH = DPI(60);
        MoveWindow(g_sessPropCtl, pad, propY, sessW - DPI(4), pH, TRUE);
        // Columns must fit the client area INCLUDING the vertical scrollbar,
        // otherwise the table shows a horizontal scrollbar (seen in QA).
        { RECT cr; GetClientRect(g_sessPropCtl, &cr);
          int w = cr.right - cr.left - GetSystemMetrics(SM_CXVSCROLL) - DPI(6);
          if (w < DPI(80)) w = DPI(80);
          // §3.1：8 行属性表，键列紧凑（48px），值列吸收剩余宽度，避免「127.0.0.1」被截断。
          // 键列固定 50px 可容三字字段名（子项目/用户名），仅当会话栏极窄时减半。
          int keyW = DPI(44); if (keyW > w / 2) keyW = w / 2;
          LVCOLUMNW pc{}; pc.mask = LVCF_WIDTH;
          pc.cx = keyW; ListView_SetColumn(g_sessPropCtl, 0, &pc);
          pc.cx = w - keyW; ListView_SetColumn(g_sessPropCtl, 1, &pc); }
        ShowWindow(g_sessTitle, SW_SHOW); ShowWindow(g_sessSearchCtl, SW_SHOW);
        ShowWindow(g_sess, SW_SHOW); ShowWindow(g_sessPropCtl, SW_SHOW);
        ShowWindow(g_sessMag, SW_SHOW);
    } else {
        ShowWindow(g_sessTitle, SW_HIDE); ShowWindow(g_sessSearchCtl, SW_HIDE);
        ShowWindow(g_sess, SW_HIDE); ShowWindow(g_sessPropCtl, SW_HIDE);
        ShowWindow(g_sessMag, SW_HIDE);
    }

    // x0 / paneW 已在上方标签栏布局处计算（左右面板共用同一分栏坐标）。
    // Xftp：右侧没有会话时，本地面板占满整个文件区宽度；右侧留白只是本地
    // ListView 的空白客户区，不是一块独立面板。只有右侧真的停靠了 tab 才对半分。
    bool rightDocked = (g_rightPaneTab >= 0 && g_rightPaneTab < (int)g_tabs.size());
    int  locW = rightDocked ? paneW : (W - x0 - pad);
    int bxW = DPI(18);   // Xftp 地址栏工具按钮 18×18（spec §2.6）
    // 标签栏蓝线/灰线分界：本地面板右边缘。右侧无 tab 时分界线移到窗口右缘，
    // 避免出现一条把「本地列表」和它自己的空白客户区隔开的竖线。
    g_tabRuleSplit = rightDocked ? (x0 + paneW + pad / 2) : (W - pad / 2);
    // Local pane：地址带 26px，路径框 20px 居中（上下各 3px）。
    const int addrPadY = DPI(3);
    const int bandH = pathH + addrPadY * 2;
    int bandY = listTop - bandH;
    int lx = x0;
    int addrY = bandY + addrPadY;
    const int dropW = DPI(16);   // 下拉内嵌区宽度（贴输入框右端）
    int bx = lx + DPI(2);   // 左侧 2px padding
    // Xftp 地址栏顺序：后退 → 前进 → 路径框(左端文件夹图标 + 右端内嵌▼) → 向上一层 → 刷新
    MoveWindow(g_locBackBtn, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    MoveWindow(g_locFwdBtn, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    // path 窗口吞掉原下拉槽位，下拉按钮浮在其右端，视觉上连成一体。
    int pathW = locW - bxW * 5 - DPI(6) - DPI(4) + bxW;   // 原 pathW + 下拉槽宽
    if (pathW < DPI(76)) pathW = DPI(76);
    MoveWindow(g_locPath, bx, addrY, pathW, pathH, TRUE);
    MoveWindow(g_btnBrowse, bx + pathW - dropW, addrY, dropW, pathH, TRUE);
    // 下拉按钮浮在 EDIT 右端：必须置于 EDIT 之上，否则 Z 序被 EDIT 盖住，
    // 鼠标命中落到输入框，点不中下拉（▼ 看得见但点不开）。
    SetWindowPos(g_btnBrowse, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    bx += pathW + DPI(2);
    MoveWindow(g_locUp, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    MoveWindow(g_locRefresh, bx, addrY, bxW, pathH, TRUE);
    MoveWindow(g_locList, lx, listTop, locW, listH, TRUE);
    // Remote pane
    int rx = lx + paneW + pad;
    int rw2 = W - rx - pad;
    bx = rx + DPI(2);
    MoveWindow(g_remBackBtn, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    MoveWindow(g_remFwdBtn, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    pathW = rw2 - bxW * 5 - DPI(6) - DPI(4) + bxW; if (pathW < DPI(76)) pathW = DPI(76);
    MoveWindow(g_remPath, bx, addrY, pathW, pathH, TRUE);
    MoveWindow(g_remHist, bx + pathW - dropW, addrY, dropW, pathH, TRUE);
    SetWindowPos(g_remHist, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    bx += pathW + DPI(2);
    MoveWindow(g_remUp, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    MoveWindow(g_remRefresh, bx, addrY, bxW, pathH, TRUE);
    MoveWindow(g_remList, rx, listTop, rw2, listH, TRUE);

    // 记录地址栏底色带矩形，供主窗口 WM_ERASEBKGND 填色。
    // Xftp：右面板没有会话时本地面板占满整行，地址带也铺到本地列表右缘。
    g_addrBandFullRect = { lx, bandY, rx + rw2, bandY + bandH };
    g_locPaneRightX = lx + locW;
    // 右侧无 tab 时本地列表铺满，不再有一块独立留白区需要刷色。
    g_blankPaneRect = {0,0,0,0};
    g_addrBandRect = rightDocked
        ? g_addrBandFullRect
        : RECT{ lx, bandY, g_locPaneRightX, bandY + bandH };
    // 快速连接栏底色带（spec §2.3）：整条 #FFFFFF，横贯全宽。
    g_qcBandRect = { 0, qcY, W, qcY + qcH };
    // 布局前主窗口的 WM_ERASEBKGND 可能已按旧的空矩形绘制过背景，这里让父窗口
    // 重绘一次背景，地址栏底色带才能显示出来。
    InvalidateRect(hwnd, &g_addrBandRect, TRUE);
    InvalidateRect(hwnd, &g_qcBandRect, TRUE);

    // §6 底部队列：只占右侧面板区域，高度由上方 queueH 推导。
    // 原生 TabControl 的 client origin 比 MoveWindow 的 y 低 6px；
    // 控件上移 6px，自绘分隔线才能落在 Xftp 的 y592，而列头不动。
    int botY = qyT - DPI(13);
    int botH = (g_showBottom ? (Hc - statH - botY - pad) : 0);
    if (g_showBottom) {
        if (botH < DPI(80)) botH = DPI(80);
        // 队列只占右侧面板区域，左侧会话栏继续延伸到状态栏。
        int qx = pad + sessW;
        int qw = W - qx - pad;
        MoveWindow(g_botTab, qx, botY, qw, botH, TRUE);
        // Xftp 参考图：文件列表与「传输/日志」标签条之间没有贯穿横线。
        // 之前这里放一条 1px #A0A6AA 独立线，缩放后 botY 与 TabControl 内部
        // 原点偏移不一致，线会压到标签文字上（用户截图确认）。标签自带上边框，
        // 不需要这条线，直接隐藏。
        if(g_queueTopLine) ShowWindow(g_queueTopLine, SW_HIDE);
        RECT tr; GetClientRect(g_botTab, &tr);
        // Xftp 底部标签条 32px + 自绘列头 24px（spec §1.3 y593..648）。
        // 原生 TabControl 客户区相对 MoveWindow 上沿有约 6px 内边距，
        // 因此列头偏移用 26px 才能让色带落在 Xftp 的 y625。
        // Xftp 实测列头：#E5E8EF y625..647（23px）+ #D3DCE6 下边线 y648。
        int iy = DPI(34), qh = DPI(23), ih = tr.bottom - iy - qh; if (ih < 1) ih = 1;
        if (g_qHeader) {
            ShowWindow(g_qHeader, g_botPage==0 ? SW_SHOW : SW_HIDE);
            MoveWindow(g_qHeader, 2, iy, tr.right - 4, qh, TRUE);
        }
        MoveWindow(g_queue, 2, iy + qh, tr.right - 4, ih, TRUE);
        MoveWindow(g_log, 2, iy, tr.right - 4, tr.bottom-iy, TRUE);
        ShowWindow(g_queue, g_botPage == 0 ? SW_SHOW : SW_HIDE);
        ShowWindow(g_log, g_botPage == 1 ? SW_SHOW : SW_HIDE);
        ShowWindow(g_botTab, SW_SHOW);
    } else {
        ShowWindow(g_botTab, SW_HIDE); ShowWindow(g_queue, SW_HIDE); ShowWindow(g_log, SW_HIDE);
        if (g_queueTopLine) ShowWindow(g_queueTopLine, SW_HIDE);
        if (g_qHeader) ShowWindow(g_qHeader, SW_HIDE);
    }

    if (g_status) {
        SendMessageW(g_status, WM_SIZE, 0, MAKELPARAM(W, Hc));
        // §7 状态栏：左侧留空（不显示长路径），右侧两段统计 文件:N 文件夹:M | X.XX MB。
        // 统计段需容得下「文件: 999  文件夹: 99」，大小段容「1234.56 MB」，各留足宽。
        int p1 = W - DPI(210), p2 = W - DPI(100);
        int parts[3] = { p1, p2, -1 };
        SendMessageW(g_status, SB_SETPARTS, 3, (LPARAM)parts);
    }
    AutoFitNameColumn(g_locList, locW);
    AutoFitNameColumn(g_remList, rw2);
    // 队列上沿分隔线已按 Xftp 参考去掉（标签自带上边框），不再置顶刷新。
    InvalidateRect(hwnd, nullptr, TRUE);
    UpdateWindow(hwnd);
}
