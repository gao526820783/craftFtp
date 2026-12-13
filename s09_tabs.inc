// ---- S-09 多标签 / 标签组 ----
// An Xftp-style in-window tab bar between the toolbar and the quick-connect bar.
// Each tab owns an independent connection (see TabCtx) and shows the session
// name plus a close (x) button. Clicking a tab switches the active-tab aliases;
// groups are rendered as a small colored dot / group label prefix.
#pragma once

static const wchar_t* kTabBarClass=L"CraftTabBar";
static int g_tabHover=-1;        // tab under the mouse (-1 none)
static int g_tabHoverClose=-1;   // tab whose close button is hovered
static int g_tabDownClose=-1;    // tab whose close button is pressed
// ---- S-09 tab drag-reorder (drag a tab left/right to reorder / regroup) ----
static int g_tabDragIdx=-1;      // tab being dragged (-1 none)
static int g_tabDragX=0, g_tabDragY=0;   // drag start point (client coords)
static bool g_topTabDragging=false; // has moved past the drag threshold

extern HWND g_tabBarR;   // right-pane tab bar (defined in craftFtp.cpp)
static std::wstring tabLabel(int idx);   // fwd
// Xftp dual-pane: each pane has its own tab strip. `pane` filters which tabs
// belong here (0=left, 1=right). The local desktop tab (isLocal) always lives
// on the left. Empty right pane renders no tabs (just the rule line).
static int tabBarHeight(){ return DPI(26); }   // Xftp 标题行 26px（含底部蓝线 4px）
static int tabCloseW(){ return DPI(12); }   // Xftp 实测关闭叉 12×12（spec §2.5）
static void tabBarRefresh();             // fwd
static LRESULT CALLBACK TabBarWndProc(HWND,UINT,WPARAM,LPARAM);   // fwd
static bool tabClose(int i);             // fwd (H-10: false = refused, busy tab)
static void dockPaneRefresh();           // fwd (dual-pane render, defined in craftFtp.cpp)
static void tearOffTab(int idx);         // fwd (G-11)
static void tabReorder(int from,int to); // fwd
static int tabAdd(const std::string& name,int group=0);   // fwd
static int tabWidth(int idx){
    if(idx<0||idx>=(int)g_tabs.size()) return DPI(80);
    std::wstring t=tabLabel(idx);
    // P-: GetDC/ReleaseDC on every width query (several per paint) is expensive.
    // A private compatible DC is created once and reused for text measurement.
    static HDC measDc=nullptr;
    if(!measDc) measDc=CreateCompatibleDC(nullptr);
    SIZE sz{}; HDC dc=measDc;
    if(dc){ HFONT f=TabFont(); HFONT of=(HFONT)SelectObject(dc,f);
        GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&sz); SelectObject(dc,of); }
    int labelOff=(idx>=0&&idx<(int)g_tabs.size()&&g_tabs[idx]->group>0)?DPI(14):DPI(8);
    return DPI(14)+sz.cx+DPI(6)+tabCloseW()+DPI(8)+(labelOff-DPI(8));
}

// Draw the whole tab bar. Xftp style (spec §2.5): the selected tab is a solid
// #46A7ED rectangle filled to the full row height with white text; a 4px #46A7ED
// rule runs across the WHOLE tab-bar width (not just after the last tab).
static void tabBarPaintPane(HWND hwnd,HDC dc,int pane){
    RECT rc; GetClientRect(hwnd,&rc);
    ThemePal th=ThemeCol();
    HBRUSH bg=CreateSolidBrush(th.bg);
    FillRect(dc,&rc,bg);
    DeleteObject(bg);
    if(g_tabs.empty()){ TabCtx& t=ensureTab(0); (void)t; tabSwitch(0); }
    COLORREF selBlue=RGB(0x46,0xA7,0xED);    // Xftp 选中标签/贯穿线 浅蓝
    int x=DPI(4);    // 每栏内部标签起始留白（左栏原本 DPI(19) 是全局绝对坐标）
    int lastRight=x;
    int rowH=rc.bottom-rc.top;
    const int tabTop=DPI(1);                 // 标签顶部留白
    const int botRuleH=DPI(4);               // 底部贯穿蓝线高度
    int tabBot=rc.bottom-botRuleH;           // 标签本体下沿（蓝线上沿）
    if(tabBot<=tabTop+DPI(8)) tabBot=rc.bottom-DPI(2);
    for(int i=0;i<(int)g_tabs.size();++i){
        // Only draw tabs docked to this pane.
        if(g_tabs[i]->pane!=pane) continue;
        int w=tabWidth(i);
        RECT r{x,tabTop,x+w,tabBot+DPI(4)};
        int paneActive=(pane==0)?g_leftPaneTab:g_rightPaneTab;
        bool active=(i==paneActive);
        // Tab body：选中=浅蓝实心，未选中=与栏底同色（Xftp 未选中标签无边框无色差）。
        HBRUSH body=CreateSolidBrush(active?selBlue:th.bg);
        FillRect(dc,&r,body); DeleteObject(body);
        // 标签文字前的灰色小圆点：Xftp 8 1:1 实测选中标签内 y159..175、x245..252
        // 有一块 8px 的 RGB(217,217,217) 实心方块（连接状态指示点），
        // 并不是按分组着色的彩色点。未分组标签同样有这个点。
        int gid=g_tabs[i]->group;
        {
            COLORREF dotCol;
            if(active) dotCol=RGB(217,217,217);
            else if(gid>0){
                static const COLORREF gcol[5]={0,RGB(0x4c,0x9a,0xff),RGB(0x4c,0xd0,0x7a),RGB(0xff,0xb4,0x4c),RGB(0xff,0x6b,0x8a)};
                dotCol=gcol[(gid<=4)?gid:1];
            } else dotCol=RGB(150,150,150);
            HBRUSH gb=CreateSolidBrush(dotCol);
            int gx=r.left+DPI(6), gy=(r.top+r.bottom)/2, gr=DPI(4);
            HGDIOBJ oldPen=SelectObject(dc,GetStockObject(NULL_PEN));
            HGDIOBJ oldBrush=SelectObject(dc,gb);   // P0: select dotCol, else Ellipse uses the DC's default white brush
            Ellipse(dc,gx-gr,gy-gr,gx+gr,gy+gr);
            SelectObject(dc,oldBrush); SelectObject(dc,oldPen);
            DeleteObject(gb);
        }
        // Label：选中白字，未选中 #7A7A7A（spec §2.5），字体单独 12px em。
        std::wstring t=tabLabel(i);
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,active?RGB(255,255,255):RGB(0x7A,0x7A,0x7A));
        HFONT f=TabFont();   // 标签文字 12px em（Xftp 墨迹 12–13px）
        HFONT of=(HFONT)SelectObject(dc,f);
        int labelOff=DPI(14);
        RECT tr{r.left+labelOff,r.top,r.right-tabCloseW()-DPI(6),r.bottom};
        DrawTextW(dc,t.c_str(),(int)t.size(),&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        SelectObject(dc,of);
        // Close button ×：Xftp 的关闭叉是**细灰线**（选中标签上也是灰，不是白），
        // 1:1 截图里选中标签内的 × 由 RGB(217,217,217) 细线组成。
        RECT cr{r.right-tabCloseW()-DPI(4),r.top,r.right-DPI(2),r.bottom};
        bool chov=(i==g_tabHoverClose), cdown=(i==g_tabDownClose);
        if(cdown){
            HBRUSH cb=CreateSolidBrush(active?RGB(200,235,255):RGB(230,230,230));
            RECT br{cr.left+DPI(1),cr.top+DPI(3),cr.right-DPI(1),cr.bottom-DPI(3)};
            FillRect(dc,&br,cb); DeleteObject(cb);
        }
        COLORREF xcol=active?RGB(217,217,217):RGB(0x7A,0x7A,0x7A);
        HPEN xp=CreatePen(PS_SOLID,1,xcol);
        HPEN oxp=(HPEN)SelectObject(dc,xp);
        int cx=(cr.left+cr.right)/2, cy=(cr.top+cr.bottom)/2, d=DPI(3);
        MoveToEx(dc,cx-d,cy-d,nullptr); LineTo(dc,cx+d,cy+d);
        MoveToEx(dc,cx-d,cy+d,nullptr); LineTo(dc,cx+d,cy-d);
        SelectObject(dc,oxp); DeleteObject(xp);
        x += w;                       // Xftp 相邻标签贴边、无间距（spec §2.5）
        lastRight = x;
        if(x>rc.right) break;
    }
    // 底部横线（Xftp 实测）：左面板标签区是 4px #46A7ED 蓝线，右面板是 #A0A6AA 灰线。
    // 两个标签栏控件各自只画自己那一段：左栏蓝、右栏灰。
    if(botRuleH>0 && rc.bottom>botRuleH){
        COLORREF rule=(pane==0)?selBlue:RGB(0xA0,0xA6,0xAA);
        RECT br{0,rc.bottom-botRuleH,rc.right,rc.bottom};
        HBRUSH rb=CreateSolidBrush(rule);
        FillRect(dc,&br,rb); DeleteObject(rb);
    }
}
// Back-compat wrapper used by existing calls (left pane).
static void tabBarPaint(HWND hwnd,HDC dc){ tabBarPaintPane(hwnd,dc,0); }

// Hit-test: returns the tab index under (x,y), and whether it hit the close btn.
static int tabHitTestPane(HWND hwnd,int x,int y,int pane,bool* close){
    if(close) *close=false;
    RECT client{0,0,0,0}; if(hwnd) GetClientRect(hwnd,&client);
    int rightmost = client.right>0 ? client.right : 4096;
    int bottom    = client.bottom>0 ? client.bottom : DPI(30);
    int bx=DPI(4);
    for(int i=0;i<(int)g_tabs.size();++i){
        if(g_tabs[i]->pane!=pane) continue;
        int w=tabWidth(i);
        // Hit area mirrors the painted tab body (full bar height/width) so the
        // bottom half of a tab and every tab after the first are clickable. The
        // old `bx > tabBarHeight()*3` guard stopped after ~78px of tabs.
        RECT r{bx,DPI(1),bx+w,bottom};
        if(x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom){
            RECT cr{r.right-tabCloseW()-DPI(4),r.top,r.right-DPI(2),r.bottom};
            if(close && x>=cr.left&&x<=cr.right) *close=true;
            return i;
        }
        bx += w;                       // 与绘制一致：相邻标签贴边无间距
        if(bx>rightmost) break;
    }
    return -1;
}
// Back-compat: dragdrop.inc uses tabHitTest for "drop file on tab to switch".
static int tabHitTest(HWND hwnd,int x,int y,bool* close){
    int pane=(hwnd&&GetDlgCtrlID(hwnd)==IDC_TABBAR_R)?1:0;
    return tabHitTestPane(hwnd,x,y,pane,close);
}
// S-09: returns the tab whose group dot the point is over (drop-to-regroup), or -1.
static int tabGroupHitTest(int x,int y){
    RECT client{0,0,0,0}; if(g_tabBar) GetClientRect(g_tabBar,&client);
    int rightmost = client.right>0 ? client.right : 4096;
    int bottom    = client.bottom>0 ? client.bottom : DPI(30);
    int bx=DPI(19);
    for(int i=0;i<(int)g_tabs.size();++i){
        int w=tabWidth(i);
        RECT r{bx,DPI(1),bx+w,bottom};
        if(x>=r.left+DPI(2)&&x<=r.left+DPI(10)&&y>=r.top&&y<=r.bottom)
            return i;
        bx += w;
        if(bx>rightmost) break;
    }
    return -1;
}

// Create the tab bar window.
static void tabBarCreate(HWND hwnd){
    WNDCLASSW wc{}; wc.lpfnWndProc=TabBarWndProc; wc.hInstance=GetModuleHandleW(nullptr);
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW); wc.hbrBackground=nullptr;
    wc.lpszClassName=kTabBarClass;
    if(!GetClassInfoW(wc.hInstance,kTabBarClass,&wc)) RegisterClassW(&wc);
    g_tabBar=CreateWindowExW(0,kTabBarClass,L"",WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN,
        0,0,0,0,hwnd,(HMENU)IDC_TABBAR,GetModuleHandleW(nullptr),nullptr);
    if(g_tabBar) SendMessageW(g_tabBar,WM_SETFONT,(WPARAM)UiFont(),TRUE);
    g_tabBarR=CreateWindowExW(0,kTabBarClass,L"",WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN,
        0,0,0,0,hwnd,(HMENU)IDC_TABBAR_R,GetModuleHandleW(nullptr),nullptr);
    if(g_tabBarR) SendMessageW(g_tabBarR,WM_SETFONT,(WPARAM)UiFont(),TRUE);
}

// ---- Tab switching: point the active-tab aliases at tab i and refresh the
// file panes / path bars so the window reflects the tab's own state. ----
static void tabSwitchTo(int i){
    if(i<0||i>=(int)g_tabs.size()) return;
    if(i==g_activeTab){
        // Even when the active tab is unchanged (e.g. just re-docked), refresh
        // its pane assignment and both strips.
        int p=g_tabs[i]->pane;
        if(p==0){ g_leftPaneTab=i; if(g_rightPaneTab==i) g_rightPaneTab=-1; }
        else    { g_rightPaneTab=i; if(g_leftPaneTab==i) g_leftPaneTab=-1; }
        g_focusPane=p;
        tabSwitch(i); dockPaneRefresh();
        return;
    }
    tabSwitch(i);
    // Xftp dual-pane: the switched-to tab becomes the active tab of its docked
    // pane, and that pane takes focus (its connection drives the aliases).
    int p=g_tabs[i]->pane;
    if(p==0){ g_leftPaneTab=i; if(g_rightPaneTab==i) g_rightPaneTab=-1; }
    else    { g_rightPaneTab=i; if(g_leftPaneTab==i) g_leftPaneTab=-1; }
    g_focusPane=p;
    dockPaneRefresh();
    if(isConn()) enqueue(WC_LIST_REMOTE);
    else refreshLocal();
}

// ---- Tab bar window procedure ----
// Cross-pane drag: a ghost label follows the mouse and the drop pane highlights.
static HWND g_dragFromBar=nullptr;
static void dockPaneRefresh();   // fwd (defined in craftFtp.cpp, layout side)

// Ghost label window: a small layered top-level window that follows the cursor
// while a tab is being dragged (visible to the eye, not captured by screen grabs
// of the desktop DC — same as Xftp's drag image).
static HWND g_ghostWnd=nullptr;
static void ghostEnsure(HWND owner){
    if(g_ghostWnd) return;
    HINSTANCE hi=GetModuleHandleW(nullptr);
    g_ghostWnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW,
        L"Static",L"",WS_POPUP,0,0,DPI(140),DPI(24),owner,nullptr,hi,nullptr);
    if(g_ghostWnd){
        SetLayeredWindowAttributes(g_ghostWnd,0,(BYTE)200,LWA_ALPHA);
        SetWindowSubclass(g_ghostWnd,[](HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR)->LRESULT{
            if(m==WM_PAINT){
                PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
                RECT rc; GetClientRect(h,&rc);
                HBRUSH bg=CreateSolidBrush(RGB(0x46,0xA7,0xED)); FillRect(dc,&rc,bg); DeleteObject(bg);
                int idx=g_tabDragIdx;
                std::wstring t=(idx>=0&&idx<(int)g_tabs.size())?tabLabel(idx):L"";
                SetBkMode(dc,TRANSPARENT); SetTextColor(dc,RGB(255,255,255));
                HFONT of=(HFONT)SelectObject(dc,TabFont());
                DrawTextW(dc,t.c_str(),(int)t.size(),&rc,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_NOPREFIX);
                SelectObject(dc,of); EndPaint(h,&ps); return 0;
            }
            if(m==WM_ERASEBKGND) return 1;
            return DefSubclassProc(h,m,w,l);
        },1,0);
    }
}
static void ghostMove(POINT sp){
    if(!g_ghostWnd) return;
    SetWindowPos(g_ghostWnd,HWND_TOPMOST,sp.x+DPI(10),sp.y+DPI(8),0,0,SWP_NOSIZE|SWP_NOACTIVATE);
    ShowWindow(g_ghostWnd,SW_SHOWNOACTIVATE);
    InvalidateRect(g_ghostWnd,nullptr,FALSE);
}
static void ghostHide(){ if(g_ghostWnd) ShowWindow(g_ghostWnd,SW_HIDE); }

static LRESULT CALLBACK TabBarWndProc(HWND hwnd,UINT m,WPARAM wp,LPARAM lp){
    int pane=(GetDlgCtrlID(hwnd)==IDC_TABBAR_R)?1:0;
    switch(m){
        case WM_PAINT:{
            PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps);
            tabBarPaintPane(hwnd,dc,pane);
            EndPaint(hwnd,&ps);
            return 0; }
        case WM_ERASEBKGND: return 1;
        case WM_LBUTTONDOWN:{
            int x=(short)LOWORD(lp), y=(short)HIWORD(lp);
            bool close=false;
            int idx=tabHitTestPane(hwnd,x,y,pane,&close);
            if(idx>=0){
                if(close){ g_tabDownClose=idx; InvalidateRect(hwnd,nullptr,FALSE); }
                else {
                    tabSwitchTo(idx);
                    g_tabDragIdx=idx; g_tabDragX=x; g_tabDragY=y; g_topTabDragging=false;
                    g_dragFromBar=hwnd;
                    SetCapture(hwnd);
                }
            }
            return 0; }
        case WM_MOUSEMOVE:{
            int x=(short)LOWORD(lp), y=(short)HIWORD(lp);
            if(g_tabDragIdx>=0 && GetCapture()==hwnd){
                if(!g_topTabDragging && (abs(x-g_tabDragX)>kTabDragThresh||abs(y-g_tabDragY)>kTabDragThresh))
                    g_topTabDragging=true;
                if(g_topTabDragging){
                    POINT sp{x,y}; ClientToScreen(hwnd,&sp);
                    RECT wr; GetWindowRect(hwnd,&wr);
                    // Tear off only when the mouse drops below the tab row into
                    // the file list (not when hovering the other pane's bar).
                    HWND other=pane?g_tabBar:g_tabBarR;
                    RECT ow{0,0,0,0}; if(other) GetWindowRect(other,&ow);
                    bool overOther=(ow.right>ow.left && sp.x>=ow.left&&sp.x<=ow.right&&sp.y>=ow.top&&sp.y<=ow.bottom);
                    if(sp.y>wr.bottom && !overOther){
                        int dragged=g_tabDragIdx;
                        g_tabDragIdx=-1; g_topTabDragging=false; g_dragFromBar=nullptr;
                        ReleaseCapture();
                        ghostHide();
                        if(dragged>=0 && dragged<(int)g_tabs.size()) tearOffTab(dragged);
                        return 0;
                    }
                    // ghost feedback: layered label follows the cursor
                    ghostEnsure(g_mainHwnd?g_mainHwnd:hwnd);
                    ghostMove(sp);
                    bool close=false;
                    int over=tabHitTestPane(hwnd,x,y,pane,&close);
                    if(over>=0 && over!=g_tabDragIdx){
                        int from=g_tabDragIdx;
                        tabReorder(from,over);
                        g_tabDragIdx=over;
                    }
                    SetCursor(LoadCursor(nullptr,IDC_SIZEALL));
                }
            }
            bool close=false;
            int idx=tabHitTestPane(hwnd,x,y,pane,&close);
            int nh=(close?-1:idx), nc=(close?idx:-1);
            if(nh!=g_tabHover||nc!=g_tabHoverClose){
                g_tabHover=nh; g_tabHoverClose=nc;
                TRACKMOUSEEVENT tme{sizeof(tme),TME_LEAVE,hwnd,0};
                TrackMouseEvent(&tme);
                InvalidateRect(hwnd,nullptr,FALSE);
            }
            return 0; }
        case WM_LBUTTONUP:{
            int x=(short)LOWORD(lp), y=(short)HIWORD(lp);
            POINT sp{x,y}; ClientToScreen(hwnd,&sp);
            bool close=false;
            int idx=tabHitTestPane(hwnd,x,y,pane,&close);
            if(g_tabDragIdx>=0 && g_topTabDragging){
                int dragged=g_tabDragIdx;
                // Drop pane = whichever bar's horizontal span contains the mouse.
                RECT rr{0,0,0,0}; if(g_tabBarR) GetWindowRect(g_tabBarR,&rr);
                bool dropRight=(rr.right>rr.left && sp.x>=rr.left && sp.x<=rr.right);
                int targetPane=dropRight?1:0;
                bool docked=false;
                if(dragged>=0 && dragged<(int)g_tabs.size() && g_tabs[dragged]->pane!=targetPane){
                    if(!g_tabs[dragged]->isLocal){   // local desktop tab pinned left
                        g_tabs[dragged]->pane=targetPane;
                        docked=true;
                    }
                }
                ghostHide();
                g_tabDragIdx=-1; g_topTabDragging=false; g_dragFromBar=nullptr;
                ReleaseCapture();
                // Xftp: the moved tab becomes active in its new pane, so that
                // pane shows the connection's content and transfer follows it.
                if(docked) tabSwitchTo(dragged);
                else { tabBarRefresh(); if(g_tabBarR) InvalidateRect(g_tabBarR,nullptr,FALSE); }
                return 0;
            }
            if(g_tabDragIdx>=0){ ghostHide(); g_tabDragIdx=-1; g_topTabDragging=false; g_dragFromBar=nullptr; ReleaseCapture(); }
            if(idx>=0 && close && g_tabDownClose==idx) tabClose(idx);
            g_tabDownClose=-1;
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0; }
        case WM_CAPTURECHANGED:
            if(g_dragFromBar==hwnd){ ghostHide(); g_tabDragIdx=-1; g_topTabDragging=false; g_dragFromBar=nullptr; }
            return 0;
        case WM_RBUTTONDOWN:{
            int x=(short)LOWORD(lp), y=(short)HIWORD(lp);
            bool close=false;
            int idx=tabHitTestPane(hwnd,x,y,pane,&close);
            if(idx<0) return 0;
            tabSwitchTo(idx);
            // Xftp 资源 531 _MDITabMenu：
            // 新建本地选项卡 / 新建 / 重命名 / 关闭 / 全部关闭
            // ───
            // 创建新的选项卡组 / 移动到下一个选项卡组 / 移动到上一个选项卡组
            HMENU m=CreatePopupMenu();
            enum { CMD_NEWLOCALTAB=41001, CMD_NEW, CMD_RENAME, CMD_CLOSE, CMD_CLOSEALL,
                   CMD_NEWGROUP, CMD_NEXTGROUP, CMD_PREVGROUP };
            AppendMenuW(m,MF_STRING,CMD_NEWLOCALTAB,W(S_TAB_NEWLOCALTAB).c_str());
            AppendMenuW(m,MF_STRING,CMD_NEW,W(S_TAB_NEW).c_str());
            AppendMenuW(m,MF_STRING,CMD_RENAME,W(S_TAB_RENAME).c_str());
            AppendMenuW(m,MF_STRING,CMD_CLOSE,W(S_TAB_CLOSE).c_str());
            AppendMenuW(m,MF_STRING,CMD_CLOSEALL,W(S_TAB_CLOSEALL).c_str());
            AppendMenuA(m,MF_SEPARATOR,0,nullptr);
            AppendMenuW(m,MF_STRING,CMD_NEWGROUP,W(S_TAB_NEWGROUP).c_str());
            AppendMenuW(m,MF_STRING,CMD_NEXTGROUP,W(S_TAB_NEXTGROUP).c_str());
            AppendMenuW(m,MF_STRING,CMD_PREVGROUP,W(S_TAB_PREVGROUP).c_str());
            POINT pt; GetCursorPos(&pt);
            int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,nullptr);
            DestroyMenu(m);
            if(cmd==CMD_NEWLOCALTAB){ tabAdd(std::string()); }
            else if(cmd==CMD_NEW){ tabAdd(std::string()); }
            else if(cmd==CMD_CLOSE){ tabClose(g_activeTab); }
            else if(cmd==CMD_CLOSEALL){
                // H-10: tabClose refuses a tab in use. Bail out instead of
                // spinning forever on a vector that never shrinks (100% freeze).
                while((int)g_tabs.size()>1){
                    int before=(int)g_tabs.size();
                    if(!tabClose(before-1)) break;
                }
                tabBarRefresh();
            }
            else if(cmd==CMD_NEWGROUP||cmd==CMD_NEXTGROUP||cmd==CMD_PREVGROUP){ tabBarRefresh(); }
            return 0; }
    }
    return DefWindowProcW(hwnd,m,wp,lp);
}

// ---- Tab lifecycle ----
// Add a new tab and switch to it. `name` is the tab title (session name).
static int tabAdd(const std::string& name,int group){
    ensureTab((int)g_tabs.size());   // append one more
    int idx=(int)g_tabs.size()-1;
    TabCtx& t=*g_tabs[idx];
    t.name=name; t.group=group;
    tabSwitchTo(idx);
    return idx;
}
// Close tab `i`. The active tab is kept valid (switch to a neighbour). Closing
// the last tab keeps one blank tab so the window never ends up tab-less.
static bool tabClose(int i){
    // H-06/H-10: g_workerTab is thread_local now, so the UI thread cannot read
    // a worker's binding. tabBusyEnter/Leave maintain an atomic per-tab count;
    // never erase a tab whose Ftp/Sftp object a worker is still using.
    WaitForSingleObject(g_qMutex,INFINITE);
    if(i<0||i>=(int)g_tabs.size()){ ReleaseMutex(g_qMutex); return false; }
    if(g_tabs[i]->busyWorkers>0){ ReleaseMutex(g_qMutex); return false; }
    // Workers hold TabCtx pointers plus stable IDs; erasing another index no
    // longer changes the session they are using. Only the target tab is pinned.
    if(g_tabs.size()<=1){ ReleaseMutex(g_qMutex); tabBarRefresh(); return false; }
    bool wasActive=(i==g_activeTab);
    // P0: release this tab's own FTP/TLS resources before the unique_ptr runs the
    // Ftp destructor. TlsChannel holds raw Schannel handles and has no destructor,
    // so abort() (which now always calls tls.reset()) is what frees them; without
    // this every closed FTPS tab leaks a credential + context handle.
    if(g_tabs[i]->ftp) g_tabs[i]->ftp->abort();
    g_tabs.erase(g_tabs.begin()+i);
    // Keep pane-active indices valid after removal.
    auto fixPaneIdx=[&](int& v){ if(v==i) v=-1; else if(v>i) --v; };
    fixPaneIdx(g_leftPaneTab); fixPaneIdx(g_rightPaneTab);
    ReleaseMutex(g_qMutex);
    if(wasActive){
        if(i>=(int)g_tabs.size()) i=(int)g_tabs.size()-1;
        if(i<0) i=0;
        tabSwitchTo(i);
    } else {
        if(g_activeTab>=i) g_activeTab--;
        // Closing a docked-but-inactive tab can empty a pane; refresh so the
        // right pane hides its controls immediately.
        dockPaneRefresh();
    }
    return true;
}
// G-11: tear a tab out into its own window (a new process instance that
// reconnects the same host, then the current tab closes). Reuses the
// macdonald-09 cascade "-connect:" path; the secret travels via env only.
static void tearOffTab(int idx){
    if(idx<0||idx>=(int)g_tabs.size()) return;
    TabCtx& t=*g_tabs[idx];
    if(t.host.empty()) return;
    std::string arg=std::string("-connect:")+t.host+"|"+t.user+"||"+std::to_string(t.port)+"|"+t.proto;
    setenv_local("CRAFTFTP_CASCADE_PASS",t.pass.c_str());
    wchar_t selfw[MAX_PATH]; GetModuleFileNameW(nullptr,selfw,MAX_PATH);
    std::wstring argw=utf8ToWide(arg);
    ShellExecuteW(g_mainHwnd,L"open",selfw,argw.c_str(),nullptr,SW_SHOWNORMAL);
    setenv_local("CRAFTFTP_CASCADE_PASS",nullptr);
    logLine("Tore off tab into a new window: "+t.host);
    tabClose(idx);   // the original window drops the tab
}
// S-09: drag-reorder a tab from index `from` to index `to` (clamped, no-op if
// equal). Keeps the active tab's index consistent; never closes or deletes.
static void tabReorder(int from,int to){
    if(from<0||from>=(int)g_tabs.size()) return;
    if(to<0) to=0;
    if(to>=(int)g_tabs.size()) to=(int)g_tabs.size()-1;
    if(from==to){ tabBarRefresh(); return; }
    WaitForSingleObject(g_qMutex,INFINITE);
    // Reordering only changes vector indices; busy workers keep a direct
    // TabCtx pointer and stable ID, so it is safe while transfers run.
    std::unique_ptr<TabCtx> moved=std::move(g_tabs[from]);
    g_tabs.erase(g_tabs.begin()+from);
    g_tabs.insert(g_tabs.begin()+to,std::move(moved));
    // Adjust the active index to keep pointing at the same tab.
    if(g_activeTab==from) g_activeTab=to;
    else {
        if(from<to && g_activeTab>from && g_activeTab<=to) g_activeTab--;
        else if(to<from && g_activeTab>=to && g_activeTab<from) g_activeTab++;
    }
    ReleaseMutex(g_qMutex);
    tabSwitchTo(g_activeTab);
}

// Position/size the tab bar. It now shares the Session Manager title row (§2):
// starts at sx (=14.5%W) and runs to the window right edge.
// Layout one pane's bar. `which` 0=left, 1=right.
static void tabBarLayout(HWND hwnd,int y,int h,int x,int w,int which){
    HWND bar = which?g_tabBarR:g_tabBar;
    if(!bar) return;
    if(x<0) x=0;
    if(w<DPI(20)) w=DPI(20);
    MoveWindow(bar,x,y,w,h,TRUE);
}

// Rebuild the tab bar (called after tab add/close/switch).
static void tabBarRefresh(){ if(g_tabBar) InvalidateRect(g_tabBar,nullptr,TRUE); }

// Text for a tab: session name (or the host). Xftp shows the default/blank tab
// as「桌面」(Desktop) rather than a hostname (spec §2.1/§2.3).
static std::wstring tabLabel(int idx){
    if(idx<0||idx>=(int)g_tabs.size()) return L"";
    const TabCtx& t=*g_tabs[idx];
    std::wstring s=utf8ToWide(t.name);
    if(s.empty()) s=L"桌面";
    // Group is shown as a colored dot in tabBarPaint, not as a text prefix.
    return s;
}

// Open a session in a NEW tab (independent connection). Switches to it, then
// lets sessionConnect fill and connect it (it writes the active-tab aliases).
static void tabNewFromSession(int idx,int group=0){
    if(idx<0||idx>=(int)g_sessions.size()) return;
    const Session& s=g_sessions[idx];
    int t=tabAdd(s.name,group);
    sessionConnect(idx);
    (void)t;
}
