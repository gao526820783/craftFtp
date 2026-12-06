// ---- Main window layout (L-01 / L-02 / L-03 / L-06 / L-07) ----------------
// Rebuilds the whole client area: single-row icon toolbar, session pane with
// search + property table, two panes each with a full address bar (path, up,
// refresh, browse/history), and an 8-column transfer queue.


static HWND g_locUp, g_locRefresh, g_remUp, g_remRefresh, g_remHist;
static HWND g_hintBar=nullptr;   // Xftp 风格提示条（"要添加当前会话..."）
static HWND g_sessMag=nullptr;   // 会话搜索框右侧放大镜按钮（18px）
// Xftp 提示条：白底 + 左侧信息图标 + 浅灰底文字，1px 下边框分隔。自绘以对齐观感。
static LRESULT CALLBACK HintBarProc(HWND h, UINT m, WPARAM wp, LPARAM lp,
                                    UINT_PTR idSub, DWORD_PTR ref) {
    (void)idSub; (void)ref;
    switch (m) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
            RECT rc; GetClientRect(h, &rc);
            HBRUSH b = CreateSolidBrush(RGB(250, 250, 250));
            FillRect(dc, &rc, b); DeleteObject(b);
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(217, 217, 217));
            HGDIOBJ op = SelectObject(dc, pen);
            MoveToEx(dc, rc.left, rc.bottom - 1, nullptr);
            LineTo(dc, rc.right, rc.bottom - 1);
            SelectObject(dc, op); DeleteObject(pen);
            // 左侧 info 图标（系统标准）
            int cx = DPI(20);
            DrawIconEx(dc, DPI(4), (rc.bottom - DPI(16)) / 2,
                LoadIconW(nullptr, IDI_INFORMATION), DPI(16), DPI(16), 0, nullptr, DI_NORMAL);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(60, 66, 76));
            wchar_t txt[512]; GetWindowTextW(h, txt, 512);
            RECT trc = rc; trc.left = cx + DPI(2);
            DrawTextW(dc, txt, -1, &trc, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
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
    HBRUSH b = CreateSolidBrush(down ? RGB(198, 218, 246) : hover ? RGB(228, 238, 252) : RGB(250, 250, 250));
    FillRect(dc, &rc, b); DeleteObject(b);
    if (hover || down) {
        HPEN pen = CreatePen(PS_SOLID, 1, down ? RGB(120, 160, 210) : RGB(186, 206, 230));
        HGDIOBJ op = SelectObject(dc, pen);
        Rectangle(dc, rc.left, rc.top, rc.right, rc.bottom);
        SelectObject(dc, op); DeleteObject(pen);
    }
    int id = GetDlgCtrlID(ds->hwndItem);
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
    } else if (id == IDC_BROWSE) {
        // Browse: "..." fits the 26px slot; the localized word "浏览" was clipped
        // to "C 浏览" at this width.
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(60, 66, 76));
        DrawTextW(dc, L"...", -1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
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
    g_sessTitle = CreateWindowExW(0, L"STATIC", W(S_ALLSESSIONS).c_str(),
        WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd,
        (HMENU)ID_SESSION_TITLE, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_sessTitle, WM_SETFONT, (WPARAM)UiFont(), TRUE);
    SetWindowSubclass(g_sessTitle, SessTitleProc, 1, 0);

    g_sessSearchCtl = CreateWindowExW(0, L"EDIT", W(S_SESS_SEARCH).c_str(),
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
    g_locPath = CreateWindowExW(0, L"EDIT", utf8ToWide(g_localDir).c_str(),
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd,
        (HMENU)ID_LOCAL_PATH, GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(g_locPath, FlatEditProc, 1, 0);
    for (HWND* p : {&g_locUp, &g_locRefresh, &g_btnBrowse}) {
        *p = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, hwnd, (HMENU)0, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(*p, WM_SETFONT, (WPARAM)UiFont(), TRUE);
        SetWindowSubclass(*p, AddrBtnProc, 1, 0);
    }
    SetWindowLongPtrW(g_locUp, GWLP_ID, IDC_LOCUP);
    SetWindowLongPtrW(g_locRefresh, GWLP_ID, IDC_LOCREFRESH);
    SetWindowLongPtrW(g_btnBrowse, GWLP_ID, IDC_BROWSE);

    g_remPath = CreateWindowExW(0, L"EDIT", L"/",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd,
        (HMENU)ID_REMOTE_PATH, GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(g_remPath, FlatEditProc, 1, 0);
    for (HWND* p : {&g_remUp, &g_remRefresh, &g_remHist}) {
        *p = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, hwnd, (HMENU)0, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(*p, WM_SETFONT, (WPARAM)UiFont(), TRUE);
        SetWindowSubclass(*p, AddrBtnProc, 1, 0);
    }
    SetWindowLongPtrW(g_remUp, GWLP_ID, IDC_REMUP);
    SetWindowLongPtrW(g_remRefresh, GWLP_ID, IDC_REMREFRESH);
    SetWindowLongPtrW(g_remHist, GWLP_ID, IDC_REMHIST);

    g_paneImg = ImageList_Create(DPI(16), DPI(16), ILC_COLOR32 | ILC_MASK, 4, 1);
    { SHFILEINFOW sfi{};
      SHGetFileInfoW(L"", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
          SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
      g_dirIconIdx = ImageList_AddIcon(g_paneImg, sfi.hIcon);   // index 0
      if(g_dirIconIdx<0) g_dirIconIdx=0;
      DestroyIcon(sfi.hIcon); }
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
    // Xftp 6.2: 列头高度 14px（默认约 20px）。header 高度由其字体决定，
    // 设置紧凑字体使表头变矮到约 14px，列头文字仍清晰。
    { HWND hdr=ListView_GetHeader(g_locList);
      if(hdr){ HFONT hf=CreateFontW(-DPI(12),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
          0,0,CLEARTYPE_QUALITY,0,L"Segoe UI"); SendMessageW(hdr,WM_SETFONT,(WPARAM)hf,TRUE); } }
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
    // Xftp 6.2: 列头高度 14px。
    { HWND hdr=ListView_GetHeader(g_remList);
      if(hdr){ HFONT hf=CreateFontW(-DPI(12),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
          0,0,CLEARTYPE_QUALITY,0,L"Segoe UI"); SendMessageW(hdr,WM_SETFONT,(WPARAM)hf,TRUE); } }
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
    { TCITEMW ti{}; ti.mask = TCIF_TEXT;
      std::wstring t0 = W(S_TAB_TRANSFER), t1 = W(S_TAB_LOG);
      ti.pszText = (LPWSTR)t0.c_str(); SendMessageW(g_botTab, TCM_INSERTITEMW, 0, (LPARAM)&ti);
      ti.pszText = (LPWSTR)t1.c_str(); SendMessageW(g_botTab, TCM_INSERTITEMW, 1, (LPARAM)&ti);
      SendMessageW(g_botTab, TCM_SETCURSEL, 0, 0); g_botPage = 0; }

    g_queue = CreateWindowExW(0, WC_LISTVIEWW, nullptr, WS_CHILD | LVS_REPORT,
        0, 0, 0, 0, g_botTab, (HMENU)ID_QUEUE_LIST, GetModuleHandleW(nullptr), nullptr);
    ListView_SetExtendedListViewStyle(g_queue, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    g_colWList[CLW_QUEUE]=g_queue;
    // §6.2：队列 10 列，顺序固定。名称/状态/进度/大小/本地路径/<-->（方向）/
    // 远程路径/速度/估计剩余.../经过时间。方向列在本地与远程路径之间。
    { const int qw[QCOL_COUNT] = {DPI(150), DPI(70), DPI(90), DPI(70), DPI(130),
                                  DPI(56), DPI(130), DPI(70), DPI(90), DPI(86)};
      const int qk[QCOL_COUNT] = {S_Q_FILE, S_Q_STATUS, S_Q_PROGRESS, S_Q_SIZE,
                                  S_Q_LOCALPATH, S_Q_DIR, S_Q_REMOTEPATH,
                                  S_Q_SPEED, S_Q_ETAREMAIN, S_Q_ELAPSED};
      for (int i = 0; i < QCOL_COUNT; ++i) {
          std::wstring h = W(qk[i]);
          c.pszText = (LPWSTR)h.c_str(); c.cx = g_colW[CLW_QUEUE][i]>0 ? g_colW[CLW_QUEUE][i] : qw[i]; ListView_InsertColumn(g_queue, i, &c);
      }
      colEnableReorder(g_queue,CLW_QUEUE); }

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

    g_status = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
        0, 0, 0, 0, hwnd, (HMENU)901, GetModuleHandleW(nullptr), nullptr);
    { int parts[3] = {0, 0, 0}; SendMessageW(g_status, SB_SETPARTS, 3, (LPARAM)parts); }

    // Quick-connect bar (host / user / pass / protocol / Connect)
    // S-07: a "default session" dropdown on the far left. Selecting a saved
    // session fills the quick-connect fields so one click connects it (link bar).
    g_qcDefSess = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 0, 0, hwnd, (HMENU)IDC_QC_DEFSESS, GetModuleHandleW(nullptr), nullptr);
    g_qcHost = CreateWindowExW(0, L"EDIT", W(S_QC_HOST).c_str(),
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, (HMENU)IDC_QC_HOST, GetModuleHandleW(nullptr), nullptr);
    g_qcUser = CreateWindowExW(0, L"EDIT", W(S_QC_USER).c_str(),
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, (HMENU)IDC_QC_USER, GetModuleHandleW(nullptr), nullptr);
    g_qcPass = CreateWindowExW(0, L"EDIT", W(S_QC_PASS).c_str(),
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
    int wFixed[5] = { DPI(74), DPI(50), DPI(126), DPI(90), DPI(130) }; // size/type/time/attrs/owner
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
    // XFTP_UI_ACCEPTANCE_SPEC §1.2：所有尺寸按「窗口高度 H / 宽度 W」百分比给出，
    // 不用绝对像素。验收基线是整个窗口截图（含标题栏+菜单栏），所以这里把窗口级
    // 百分比精确映射到客户区坐标：客户区起点相对窗口顶部偏移 offTop（标题栏+菜单栏）。
    RECT rw; GetWindowRect(hwnd, &rw);
    POINT co{0, 0}; MapWindowPoints(hwnd, nullptr, &co, 1);   // 客户区(0,0) 的屏幕坐标
    int Hwin = rw.bottom - rw.top;
    int offTop = co.y - rw.top;                                // 标题栏+菜单栏占用高度
    if (Hwin <= 0) Hwin = Hc + offTop;
    auto wy = [&](double pct) { return (int)(pct / 100.0 * Hwin) - offTop; };
    const int pad = DPI(6);
    // 顶部各区（窗口百分比，见 §1.2）：工具栏 6.5-9，快速连接 9-12，提示条 12-15，
    // 面板/标签行起点 15，底部队列起点 63.5，状态栏 96.5-100。会话栏宽 0-14.5%W。
    int tbY = wy(6.5),  tbH  = wy(9.0)  - tbY;
    int qcY = wy(9.0),  qcH = wy(12.0) - qcY;
    int hintY = wy(12.0), hintH = wy(15.0) - hintY;
    int topY = wy(15.0);              // 标签行 / Session Manager 标题行
    int qyT = wy(63.5);               // 底部队列起点
    int statH = Hc - wy(96.5);        // 状态栏高度（客户区底部一段）
    if (tbH < DPI(18)) tbH = DPI(18);
    if (qcH < DPI(20)) qcH = DPI(20);
    if (hintH < DPI(18)) hintH = DPI(18);
    if (statH < DPI(18)) statH = DPI(18);
    const int tabRowH = DPI(24);      // 标签行行高（Session Manager + 标签 + 蓝线）
    const int pathH = DPI(20);        // 地址栏行高
    if (g_status) SendMessageW(g_status, SB_SETMINHEIGHT, statH, 0);

    if (g_toolbar) { MoveWindow(g_toolbar, 0, tbY, W, tbH, TRUE); tbLayout(W); }

    // §5 快速连接栏：只有 3 个输入框（主机 / 用户名 / 密码），无下拉、无按钮。
    // g_qcDefSess / g_qcProto / g_qcBtn 代码保留但不再显示。
    { int inner = W - pad * 2; int bw = inner / 3;
      int x = pad;
      if (g_qcHost) { MoveWindow(g_qcHost, x, qcY + 1, bw - DPI(6), qcH - 2, TRUE); x += bw; }
      if (g_qcUser) { MoveWindow(g_qcUser, x, qcY + 1, bw - DPI(6), qcH - 2, TRUE); x += bw; }
      if (g_qcPass) { MoveWindow(g_qcPass, x, qcY + 1, bw - DPI(6), qcH - 2, TRUE); }
      for (HWND h : {g_qcDefSess, g_qcProto, g_qcBtn}) if (h) MoveWindow(h, 0, 0, 0, 0, FALSE); }

    if (g_hintBar) MoveWindow(g_hintBar, pad, hintY, W - pad * 2, hintH, TRUE);

    // §2 标签行：Session Manager 标题占左 14.5%W，标签栏从 14.5%W 到窗口右，同一行。
    int sessW = g_showSess ? (int)(0.145 * W) : 0;
    int listTop = topY + tabRowH + pathH;
    int listH = qyT - listTop - pad;
    if (listH < DPI(90)) listH = DPI(90);
    // §2.4/§1.2：tabBarLayout(hwnd, y, h, sx)——h=标签行高，sx=起始 x（14.5%W）。
    if (g_tabBar) tabBarLayout(hwnd, topY, tabRowH, sessW);

    if (g_showSess) {
        // §2/§3：标题行 -> 搜索框 -> 会话树 -> 属性表（8 行，贴会话栏底部）。
        MoveWindow(g_sessTitle, pad, topY, sessW - DPI(4), tabRowH, TRUE);
        int magW = DPI(18);
        int searchW = sessW - DPI(4) - magW;
        MoveWindow(g_sessSearchCtl, pad, topY + tabRowH, searchW, pathH, TRUE);
        MoveWindow(g_sessMag, pad + searchW + DPI(2), topY + tabRowH, magW, pathH, TRUE);
        // 属性表固定 8 行（§3.1）：行高 + 表头 + 边框，贴会话栏底部。
        int propH = DPI(19) * 8 + DPI(22) + DPI(6);
        int treeTop = listTop;
        int treeH = qyT - treeTop - propH - DPI(4);
        if (treeH < DPI(60)) treeH = DPI(60);
        MoveWindow(g_sess, pad, treeTop, sessW - DPI(4), treeH, TRUE);
        int propY = treeTop + treeH + DPI(2);
        int pH = qyT - propY - DPI(2); if (pH < DPI(60)) pH = DPI(60);
        MoveWindow(g_sessPropCtl, pad, propY, sessW - DPI(4), pH, TRUE);
        // Columns must fit the client area INCLUDING the vertical scrollbar,
        // otherwise the table shows a horizontal scrollbar (seen in QA).
        { RECT cr; GetClientRect(g_sessPropCtl, &cr);
          int w = cr.right - cr.left - GetSystemMetrics(SM_CXVSCROLL) - DPI(6);
          if (w < DPI(80)) w = DPI(80);
          // §3.1：8 行属性表，键列紧凑（48px），值列吸收剩余宽度，避免「127.0.0.1」被截断。
          // 键列固定 50px 可容三字字段名（子项目/用户名），仅当会话栏极窄时减半。
          int keyW = DPI(50); if (keyW > w / 2) keyW = w / 2;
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

    int x0 = pad + sessW;
    int paneW = (W - x0 - pad * 3) / 2;
    int bxW = DPI(20);
    // Local pane（地址栏在标签行下一行 = listTop - pathH）
    int addrY = listTop - pathH;
    int lx = x0;
    int pathW = paneW - bxW * 3 - DPI(4);
    if (pathW < DPI(60)) pathW = DPI(60);
    MoveWindow(g_locPath, lx, addrY, pathW, pathH, TRUE);
    int bx = lx + pathW + DPI(2);
    MoveWindow(g_locUp, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    MoveWindow(g_locRefresh, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    MoveWindow(g_btnBrowse, bx, addrY, bxW, pathH, TRUE);
    MoveWindow(g_locList, lx, listTop, paneW, listH, TRUE);
    // Remote pane
    int rx = lx + paneW + pad;
    int rw2 = W - rx - pad;
    pathW = rw2 - bxW * 3 - DPI(4); if (pathW < DPI(60)) pathW = DPI(60);
    MoveWindow(g_remPath, rx, addrY, pathW, pathH, TRUE);
    bx = rx + pathW + DPI(2);
    MoveWindow(g_remUp, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    MoveWindow(g_remRefresh, bx, addrY, bxW, pathH, TRUE); bx += bxW;
    MoveWindow(g_remHist, bx, addrY, bxW, pathH, TRUE);
    MoveWindow(g_remList, rx, listTop, rw2, listH, TRUE);

    // §6 底部队列：起点 63.5%H，到状态栏上沿（约 33%H）。
    int botH = (g_showBottom ? (Hc - statH - qyT - pad) : 0);
    if (g_showBottom) {
        if (botH < DPI(80)) botH = DPI(80);
        MoveWindow(g_botTab, pad, qyT, W - pad * 2, botH, TRUE);
        RECT tr; GetClientRect(g_botTab, &tr);
        int iy = DPI(24), ih = tr.bottom - DPI(24); if (ih < 1) ih = 1;
        MoveWindow(g_queue, 2, iy, tr.right - 4, ih, TRUE);
        MoveWindow(g_log, 2, iy, tr.right - 4, ih, TRUE);
        ShowWindow(g_queue, g_botPage == 0 ? SW_SHOW : SW_HIDE);
        ShowWindow(g_log, g_botPage == 1 ? SW_SHOW : SW_HIDE);
        ShowWindow(g_botTab, SW_SHOW);
    } else {
        ShowWindow(g_botTab, SW_HIDE); ShowWindow(g_queue, SW_HIDE); ShowWindow(g_log, SW_HIDE);
    }

    if (g_status) {
        SendMessageW(g_status, WM_SIZE, 0, MAKELPARAM(W, Hc));
        // §7 状态栏：左侧留空（不显示长路径），右侧两段统计 文件:N 文件夹:M | X.XX MB。
        // 统计段需容得下「文件: 999  文件夹: 99」，大小段容「1234.56 MB」，各留足宽。
        int p1 = W - DPI(210), p2 = W - DPI(100);
        int parts[3] = { p1, p2, -1 };
        SendMessageW(g_status, SB_SETPARTS, 3, (LPARAM)parts);
    }
    AutoFitNameColumn(g_locList, paneW);
    AutoFitNameColumn(g_remList, rw2);
    InvalidateRect(hwnd, nullptr, TRUE);
    UpdateWindow(hwnd);
}
