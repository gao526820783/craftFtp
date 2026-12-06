// ---- Xftp-style single-row icon toolbar (L-01) ---------------------------
// One custom window draws every button itself. Using 20+ owner-draw BUTTON
// children was both heavy and impossible to group tightly, so the whole strip
// is a single control with explicit slot metrics, separator groups, hover/press
// states and per-slot tooltips. Height stays <= 28px like Xftp.
#pragma once

struct TbSlot {
    int  cmd;        // WM_COMMAND id sent to the parent
    int  iconId;     // ICON resource id, 0 for a separator
    const char* tipZh;   // tooltip text, Chinese
    const char* tipEn;   // tooltip text, English
    HICON ico = nullptr;
    RECT  rc = {0, 0, 0, 0};
    bool  drop = false;   // Xftp: 带下拉箭头（新建/连接/传输类型/列表样式）
};
static const int TB_BTN_W = 24, TB_BTN_H = 20, TB_GAP = 1, TB_SEP_W = 7;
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
    // Groups mirror Xftp: session | connect | transfer | file ops | clipboard |
    // tools | settings. Separators are -1 entries. drop=true 画下拉箭头（Xftp）。
    struct Def { int cmd, icon; const char* zh; const char* en; bool drop; };
    static const Def defs[] = {
        { IDM_NEWSESSION, 5101, "新建会话", "New session", true },
        { -1, 0, nullptr, nullptr, false },
        { IDC_CONNECT,    5102, "连接", "Connect", true },
        { IDC_DISCONNECT, 5103, "断开连接", "Disconnect", false },
        { -1, 0, nullptr, nullptr, false },
        { IDC_UPLOAD,     5104, "上传", "Upload", false },
        { IDC_DOWNLOAD,   5105, "下载", "Download", false },
        { -1, 0, nullptr, nullptr, false },
        { IDM_REFRESH,    5106, "刷新", "Refresh", false },
        { IDM_PARENT,     5119, "上级目录", "Parent directory", false },
        { IDM_MKDIR,      5107, "新建文件夹", "New folder", false },
        { IDM_RENAME,     5108, "重命名", "Rename", false },
        { IDM_DELETE,     5109, "删除", "Delete", false },
        { -1, 0, nullptr, nullptr, false },
        { IDM_COPY,       5110, "复制", "Copy", false },
        { IDM_PASTE,      5111, "粘贴", "Paste", false },
        { -1, 0, nullptr, nullptr, false },
        { IDM_EDIT,       5113, "直接编辑", "Direct edit", false },
        { IDM_CHMOD,      5112, "改变权限", "Change permissions", false },
        { IDM_SYNC,       5114, "文件夹同步", "Folder synchronize", true },
        { IDM_COMPARE,    5122, "目录比较", "Compare directories", false },
        { IDM_FILTER,     5115, "文件过滤", "File filter", true },
        { -1, 0, nullptr, nullptr, false },
        { IDM_SETTINGS,   5117, "选项", "Options", true },
    };
    g_tbSlots.clear();
    for (auto& d : defs) {
        TbSlot s{};
        s.cmd = d.cmd; s.iconId = d.icon; s.tipZh = d.zh; s.tipEn = d.en;
        s.drop = d.drop;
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
        if (g_tbSlots[i].iconId == 0) continue;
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
    // Re-add all slots with their current rects (rect-based tools need no hwnd).
    for (size_t i = 0; i < g_tbSlots.size(); ++i) {
        if (g_tbSlots[i].iconId == 0) continue;
        TOOLINFOW ti{}; ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_SUBCLASS;
        ti.hwnd = g_toolbar;
        ti.uId = (UINT_PTR)(i + 1);
        ti.rect = g_tbSlots[i].rc;
        std::wstring t = utf8ToWide(g_lang==LANG_ZH?g_tbSlots[i].tipZh:g_tbSlots[i].tipEn);
        ti.lpszText = (LPWSTR)t.c_str();
        // TTM_ADDTOOLW fails if the id exists; delete first to make it idempotent.
        SendMessageW(g_tbTip, TTM_DELTOOLW, 0, (LPARAM)&ti);
        SendMessageW(g_tbTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    }
    tbUpdateTooltipText();
}

static void tbLayout(int cw) {
    // V-07: 工具栏槽位尺寸按当前 DPI 缩放。
    int x = DPI(3);
    int bw = DPI(TB_BTN_W), bh = DPI(TB_BTN_H), gap = DPI(TB_GAP), sepw = DPI(TB_SEP_W);
    for (auto& s : g_tbSlots) {
        if (s.iconId == 0) {
            s.rc = {x, DPI(3), x + sepw, bh + DPI(3)};
            x += sepw + DPI(2);
        } else {
            s.rc = {x, DPI(3), x + bw, DPI(3) + bh};
            x += bw + gap;
        }
    }
    (void)cw;
    tbRelayoutTooltips();
}

static int tbHitTest(POINT pt) {
    for (size_t i = 0; i < g_tbSlots.size(); ++i) {
        if (g_tbSlots[i].iconId == 0) continue;
        if (PtInRect(&g_tbSlots[i].rc, pt)) return (int)i;
    }
    return -1;
}

static void tbPaint(HWND h) {
    PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);
    HBRUSH bg = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
    FillRect(dc, &rc, bg); DeleteObject(bg);
    for (size_t i = 0; i < g_tbSlots.size(); ++i) {
        TbSlot& s = g_tbSlots[i];
        if (s.iconId == 0) {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(196, 201, 209));
            HGDIOBJ op = SelectObject(dc, pen);
            MoveToEx(dc, s.rc.left + DPI(3), s.rc.top + DPI(3), nullptr);
            LineTo(dc, s.rc.left + DPI(3), s.rc.bottom - DPI(3));
            SelectObject(dc, op); DeleteObject(pen);
            continue;
        }
        bool hover = ((int)i == g_tbHoverIdx);
        bool down  = ((int)i == g_tbDownIdx);
        bool on    = tbIsToggleOn(s.cmd);
        COLORREF fill = down ? RGB(196, 216, 244)
                      : hover ? RGB(226, 237, 251)
                      : on   ? RGB(206, 224, 246)
                      : GetSysColor(COLOR_BTNFACE);
        HBRUSH b = CreateSolidBrush(fill); FillRect(dc, &s.rc, b); DeleteObject(b);
        if (down || on) DrawEdge(dc, (RECT*)&s.rc, BDR_SUNKENOUTER, BF_RECT);
        else if (hover) {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(150, 186, 232));
            HGDIOBJ op = SelectObject(dc, pen);
            Rectangle(dc, s.rc.left, s.rc.top, s.rc.right, s.rc.bottom);
            SelectObject(dc, op); DeleteObject(pen);
        }
        if (s.ico) {
            bool hasDrop = s.drop;
            int ics = DPI(16);
            // 有下拉箭头时图标略左移，给右侧 6x4 三角留位。
            int cx = s.rc.left + (hasDrop ? DPI(9) : (s.rc.right - s.rc.left) / 2);
            int cy = (s.rc.top + s.rc.bottom) / 2;
            int icx = cx - ics / 2, icy = cy - ics / 2;
            DrawIconEx(dc, icx, icy, s.ico, ics, ics, 0, nullptr, DI_NORMAL);
            if (hasDrop) {
                // Xftp 6x4px 灰色下拉三角，位于槽位右侧。
                int ax = s.rc.right - DPI(9), ay = cy - DPI(2);
                POINT tri[3] = { {ax, ay}, {ax + DPI(6), ay}, {ax + DPI(3), ay + DPI(4)} };
                HBRUSH tb = CreateSolidBrush(RGB(96, 102, 112));
                HGDIOBJ ob = SelectObject(dc, tb);
                HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
                SetPolyFillMode(dc, WINDING);
                Polygon(dc, tri, 3);
                SelectObject(dc, op);
                SelectObject(dc, ob); DeleteObject(tb);
            }
        } else {
            // Fallback: a small glyph so a missing icon never leaves a blank slot.
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(90, 96, 106));
            DrawTextW(dc, L"?", -1, (RECT*)&s.rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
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
                g_tbHoverIdx = hit;
                InvalidateRect(h, nullptr, FALSE);
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, h, 0};
                TrackMouseEvent(&tme);
            }
            return 0; }
        case WM_MOUSELEAVE:
            if (g_tbHoverIdx != -1 || g_tbDownIdx != -1) {
                g_tbHoverIdx = -1; g_tbDownIdx = -1;
                InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            POINT pt{(short)LOWORD(lp), (short)HIWORD(lp)};
            g_tbDownIdx = tbHitTest(pt);
            SetCapture(h);
            InvalidateRect(h, nullptr, FALSE);
            return 0; }
        case WM_LBUTTONUP: {
            POINT pt{(short)LOWORD(lp), (short)HIWORD(lp)};
            int hit = tbHitTest(pt);
            bool wasDown = (hit >= 0 && hit == g_tbDownIdx);
            g_tbDownIdx = -1;
            if (GetCapture() == h) ReleaseCapture();
            InvalidateRect(h, nullptr, FALSE);
            if (wasDown) {
                SendMessageW(GetParent(h), WM_COMMAND, MAKEWPARAM(g_tbSlots[hit].cmd, 0), 0);
            }
            return 0; }
        case WM_LBUTTONDBLCLK: return 0;   // no second click-through on double click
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
