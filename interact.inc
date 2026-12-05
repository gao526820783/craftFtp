// ---- Interaction features: clipboard, sorting, navigation, search ----------
// Every entry here backs a real menu item, accelerator or toolbar button, so no
// visible control is left inert (I-02 / I-03 / I-04 / I-05 / I-06 / I-11).

static int  g_sortCol[2] = {-1, -1};     // per pane: column, -1 = default order
static bool g_sortAsc[2] = {true, true};
static bool g_clipCut = false;
static std::vector<std::string> g_clipPaths;   // local absolute paths (CF_HDROP)
static std::wstring g_remHistArr[8];
static int g_remHistN = 0;

static int paneIdx(HWND lv) { return lv == g_remList ? 1 : 0; }

// ---- I-04 clipboard: real CF_HDROP for the local pane, text for remote ----
static void clipSetPaths(const std::vector<std::string>& paths) {
    if (paths.empty()) return;
    // Build a DROPFILES block: header + double-null-terminated wide path list.
    size_t bytes = sizeof(DROPFILES);
    for (auto& p : paths) bytes += (utf8ToWide(p).size() + 1) * sizeof(wchar_t);
    bytes += sizeof(wchar_t);
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    if (!hg) return;
    DROPFILES* df = (DROPFILES*)GlobalLock(hg);
    if (!df) { GlobalFree(hg); return; }
    df->pFiles = sizeof(DROPFILES);
    df->fWide = TRUE;
    wchar_t* dst = (wchar_t*)((BYTE*)df + sizeof(DROPFILES));
    for (auto& p : paths) {
        std::wstring w = utf8ToWide(p);
        memcpy(dst, w.c_str(), (w.size() + 1) * sizeof(wchar_t));
        dst += w.size() + 1;
    }
    *dst = 0;
    GlobalUnlock(hg);
    if (!OpenClipboard(g_mainHwnd)) { GlobalFree(hg); return; }
    EmptyClipboard();
    SetClipboardData(CF_HDROP, hg);   // ownership passes to the clipboard
    CloseClipboard();
}

static bool clipGetPaths(std::vector<std::string>& out) {
    out.clear();
    if (!IsClipboardFormatAvailable(CF_HDROP)) return false;
    if (!OpenClipboard(g_mainHwnd)) return false;
    HANDLE h = GetClipboardData(CF_HDROP);
    if (h) {
        HDROP drop = (HDROP)h;
        UINT n = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
        for (UINT i = 0; i < n; ++i) {
            wchar_t p[MAX_PATH * 2];
            if (DragQueryFileW(drop, i, p, MAX_PATH * 2)) out.push_back(wideToUtf8(p));
        }
    }
    CloseClipboard();
    return !out.empty();
}

// Copy the current selection out of a pane into the clipboard.
static void doCopy(HWND hwnd, bool cut) {
    if (hwnd == nullptr) hwnd = g_mainHwnd;
    int selCount = ListView_GetSelectedCount(g_locList);
    std::vector<std::string> paths;
    for (int i = 0; i < ListView_GetItemCount(g_locList); ++i) {
        if (ListView_GetItemState(g_locList, i, LVIS_SELECTED) != LVIS_SELECTED) continue;
        std::string n = LvGetUtf8(g_locList, i, 0);
        if (n == "..") continue;
        paths.push_back(g_localDir + "\\" + n);
    }
    if (!paths.empty()) {
        clipSetPaths(paths);
        g_clipCut = cut;
        g_clipPaths = paths;
        logLine(cut ? "Cut local selection to clipboard" : "Copied local selection to clipboard");
        return;
    }
    // Remote pane: Xftp copies the path as plain text.
    std::string n = selectedName(g_remList);
    if (!n.empty()) {
        std::wstring w = utf8ToWide(remoteJoin(g_remoteDir, n));
        if (OpenClipboard(hwnd)) {
            EmptyClipboard();
            HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
            if (hg) {
                void* d = GlobalLock(hg);
                memcpy(d, w.c_str(), (w.size() + 1) * sizeof(wchar_t));
                GlobalUnlock(hg);
                SetClipboardData(CF_UNICODETEXT, hg);
            }
            CloseClipboard();
            logLine("Copied remote path to clipboard: " + n);
        }
        return;
    }
    MessageBoxW(hwnd, DW(DK_SELECT_FILE).c_str(), L"craftFtp", MB_ICONINFORMATION);
}

static void doPaste(HWND hwnd) {
    std::vector<std::string> src;
    if (!clipGetPaths(src)) {
        // Plain-text paste: drop a remote path into the local pane as text? Not a
        // file operation, so we only report the state instead of doing nothing.
        MessageBoxW(hwnd, DW(DK_NOTHING_TO_PASTE).c_str(), L"craftFtp", MB_ICONINFORMATION);
        return;
    }
    int copied = 0, failed = 0;
    for (auto& p : src) {
        DWORD a = GetFileAttributesW(utf8ToWide(p).c_str());
        if (a == INVALID_FILE_ATTRIBUTES) { ++failed; continue; }
        std::string name = p;
        std::string::size_type sl = name.find_last_of("\\/");
        if (sl != std::string::npos) name = name.substr(sl + 1);
        std::string dst = g_localDir + "\\" + name;
        if (_stricmp(p.c_str(), dst.c_str()) == 0) continue;   // same file
        bool ok;
        if (g_clipCut) ok = MoveFileExW(utf8ToWide(p).c_str(), utf8ToWide(dst).c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
        else           ok = CopyFileW(utf8ToWide(p).c_str(), utf8ToWide(dst).c_str(), FALSE) != 0;
        if (ok) ++copied; else ++failed;
    }
    if (copied) {
        g_clipPaths.clear();
        g_clipCut = false;
        refreshLocal();
        logLine("Pasted " + std::to_string(copied) + " file(s) into " + g_localDir);
    }
    if (failed) MessageBoxW(hwnd, DW(DK_CLIP_FAIL).c_str(), L"craftFtp", MB_ICONWARNING);
}

static void doSelectAll() {
    HWND target = (GetFocus() == g_remList) ? g_remList : g_locList;
    ListView_SetItemState(target, -1, LVIS_SELECTED, LVIS_SELECTED);
    SetFocus(target);
}

// Compare two owner strings ("uid/gid oNNN") by their numeric UID then GID,
// falling back to a plain string compare when either side doesn't parse.
// Xftp sorts owners numerically: with a plain string compare "1000/0 644"
// would sort before "999/0 644" (because '1' < '9'), which is wrong.
static int cmpOwnerNumeric(const FileInfo& a, const FileInfo& b) {
    unsigned long uidA = 0, gidA = 0, uidB = 0, gidB = 0;
    char* endA = nullptr; char* endB = nullptr;
    bool okA = false, okB = false;
    uidA = strtoul(a.owner.c_str(), &endA, 10);
    okA = (endA != a.owner.c_str());
    uidB = strtoul(b.owner.c_str(), &endB, 10);
    okB = (endB != b.owner.c_str());
    if (okA && okB) {
        if (uidA != uidB) return (uidA < uidB) ? -1 : 1;
        // same UID: compare GID numerically past the '/'
        while (*endA && *endA != '/') ++endA;
        while (*endB && *endB != '/') ++endB;
        if (*endA == '/' && *endB == '/') {
            char* gA = nullptr; char* gB = nullptr;
            gidA = strtoul(endA + 1, &gA, 10);
            gidB = strtoul(endB + 1, &gB, 10);
            if (gidA != gidB) return (gidA < gidB) ? -1 : 1;
        }
        return 0;   // numeric uid+gid equal -> let the name fallback handle it
    }
    return _stricmp(a.owner.c_str(), b.owner.c_str());
}

// ---- I-05 column sorting (directories first, then the clicked column) ----
static void sortPane(HWND lv, std::vector<FileInfo>& items, int col, bool asc) {
    std::sort(items.begin(), items.end(), [&](const FileInfo& a, const FileInfo& b) {
        if (a.isDir != b.isDir) return a.isDir;          // folders always on top
        if (a.name == "..") return true;                 // parent entry pinned first
        if (b.name == "..") return false;
        int r = 0;
        switch (col) {
            case 1: r = (a.size < b.size) ? -1 : (a.size > b.size) ? 1 : 0; break;
            case 2: r = _stricmp((a.isDir ? "d" : "f"), (b.isDir ? "d" : "f")); break;
            case 3: r = a.date.compare(b.date); break;
            // 远程面板新增列：4=属性(符号权限串) 5=所有者/权限
            case 4: r = a.perms.compare(b.perms); break;
            case 5: r = cmpOwnerNumeric(a, b); break;   // 数字 UID/GID 比较（对齐 Xftp）
            default: r = _stricmp(a.name.c_str(), b.name.c_str()); break;
        }
        if (r == 0) r = _stricmp(a.name.c_str(), b.name.c_str());
        return asc ? (r < 0) : (r > 0);
    });
}

static void applySort(HWND hwnd, HWND lv, int col) {
    int pi = paneIdx(lv);
    std::vector<FileInfo>* items = (lv == g_remList) ? &g_remoteList : &g_localList;
    if (g_sortCol[pi] == col) g_sortAsc[pi] = !g_sortAsc[pi];
    else { g_sortCol[pi] = col; g_sortAsc[pi] = true; }
    sortPane(lv, *items, g_sortCol[pi], g_sortAsc[pi]);
    populateListView(lv, *items);
    // Arrow indicator on the active header column. Loop the pane's real column
    // count (local=4, remote=6 after the Xftp column alignment) so the new
    // attrs/owner columns still get a sort arrow when clicked.
    int ncols = Header_GetItemCount(ListView_GetHeader(lv));
    if (ncols < 4) ncols = 4;
    for (int i = 0; i < ncols; ++i) {
        // 读回现有表头文案再追加箭头，避免 ListView_SetColumn(LVCF_TEXT) 之外
        // 的字段被重置，也避免整条表头被清空。
        wchar_t cur[256] = {0};
        LVCOLUMNW rd{}; rd.mask = LVCF_TEXT; rd.pszText = cur; rd.cchTextMax = 256;
        ListView_GetColumn(lv, i, &rd);
        std::wstring base(cur);
        if (base.empty())
            base = W(i == 0 ? S_COL_NAME : i == 1 ? S_COL_SIZE : i == 2 ? S_COL_TYPE : i == 3 ? S_COL_MODIFIED : i == 4 ? S_COL_ATTRS : S_COL_OWNER);
        // strip a previous arrow (up/down glyph + spaces)
        std::wstring::size_type ar = base.find(L'\x25B2');
        if (ar == std::wstring::npos) ar = base.find(L'\x25BC');
        if (ar != std::wstring::npos) base.erase(ar);
        while (!base.empty() && base.back() == L' ') base.pop_back();
        if (i == g_sortCol[pi]) base += g_sortAsc[pi] ? L"  \x25B2" : L"  \x25BC";
        LVCOLUMNW c{}; c.mask = LVCF_TEXT; c.fmt = LVCFMT_LEFT;
        c.pszText = (LPWSTR)base.c_str();
        ListView_SetColumn(lv, i, &c);
    }
    (void)hwnd;
}

// ---- I-06 remote/local "go to parent" with normalization ----
static void navLocal(HWND hwnd, const std::string& target);
static void navRemote(HWND hwnd, const std::string& target);

static std::string localParent(const std::string& dir) {
    if (dir.size() <= 2) return dir;
    std::string p = dir;
    std::string::size_type sl = p.find_last_of("\\/");
    if (sl == std::string::npos) return p;
    std::string up = p.substr(0, sl);
    if (up.size() == 2 && up[1] == ':') up += "\\";
    return up;
}
static std::string remoteParent(const std::string& dir) {
    std::string p = dir;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    if (p.size() <= 1) return "/";
    std::string::size_type sl = p.find_last_of('/');
    if (sl == std::string::npos || sl == 0) return "/";
    return p.substr(0, sl);
}

static void goParent(HWND hwnd) {
    HWND focusPane = (GetFocus()==g_remList) ? g_remList : g_locList;
    if (focusPane==g_remList && isConn()) {
        navRemote(hwnd, remoteParent(g_remoteDir));
    } else {
        navLocal(hwnd, localParent(g_localDir));
    }
}

static void navLocal(HWND hwnd, const std::string& target) {
    DWORD a = GetFileAttributesW(utf8ToWide(target).c_str());
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) {
        MessageBoxW(hwnd, DW(DK_DIR_NOT_FOUND).c_str(), L"craftFtp", MB_ICONWARNING);
        return;
    }
    g_localDir = target;
    SetWindowTextW(g_locPath, utf8ToWide(g_localDir).c_str());
    refreshLocal();
    // I-10 synchronized browsing
    if (g_navSync && isConn()) {
        std::string rel = target;
        std::string::size_type sl = rel.find_last_of("\\/");
        std::string leaf = (sl == std::string::npos) ? rel : rel.substr(sl + 1);
        if (!leaf.empty()) navRemote(hwnd, remoteJoin(g_remoteDir, leaf));
    }
}

static void navRemote(HWND hwnd, const std::string& target) {
    std::string dir = target;
    for (auto& c : dir) if (c == '\\') c = '/';
    if (dir.empty()) dir = "/";
    if (!isConn()) {
        MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION);
        return;
    }
    g_remoteDir = dir;
    SetWindowTextW(g_remPath, utf8ToWide(g_remoteDir).c_str());
    // Keep the last 8 remote directories for the address-bar history menu.
    std::wstring wdir = utf8ToWide(dir);
    if (g_remHistN == 0 || g_remHistArr[0] != wdir) {
        for (int i = 7; i > 0; --i) g_remHistArr[i] = g_remHistArr[i - 1];
        g_remHistArr[0] = wdir;
        if (g_remHistN < 8) ++g_remHistN;
    }
    enqueue(WC_LIST_REMOTE);
}

// ---- I-11 quick search: filter the current remote listing by name ----
static std::string g_quickFind;

static bool dialogQuickSearch(HWND hwnd, std::string& out) {
    char tmp[256];
    strncpy(tmp, g_quickFind.c_str(), 255); tmp[255] = 0;
    if (!getInput(hwnd, tmp, tmp, 256)) return false;
    out = tmp;
    return true;
}

// Rebuild every queue row from the task model (after retry/clear/re-sort).
static void refreshQueuePane(){
    if(!g_queue) return;
    ListView_DeleteAllItems(g_queue);
    WaitForSingleObject(g_qMutex,INFINITE);
    for(int id : g_order){
        auto it=g_tasks.find(id);
        if(it==g_tasks.end()) continue;
        XferTask& t=it->second;
        int r=LvInsertUtf8(g_queue,t.name,(LPARAM)t.id);
        LvSetUtf8(g_queue,r,QCOL_STATUS,dirText(t.dir));
        LvSetUtf8(g_queue,r,QCOL_PROGRESS,fmtPct(t));
        LvSetUtf8(g_queue,r,QCOL_SIZE,t.total?fmtSize(t.total):"?");
        LvSetUtf8(g_queue,r,QCOL_LOCAL,t.local);
        LvSetUtf8(g_queue,r,QCOL_REMOTE,t.remote);
        char sp[64]; sprintf(sp,"%.0f KB/s",t.kbps);
        LvSetUtf8(g_queue,r,QCOL_SPEED,t.kbps>0?sp:"-");
        LvSetUtf8(g_queue,r,QCOL_ETA,"-");
        t.queueRow=r;
    }
    ReleaseMutex(g_qMutex);
}

static void sessionPropsFocus(){
    if(!g_sessPropCtl) return;
    SetFocus(g_sessPropCtl);
}

// I-14/T-13: re-queue failed transfers from the queue pane.
static void retryFailedTasks(HWND hwnd){
    std::vector<int> retry;
    WaitForSingleObject(g_qMutex,INFINITE);
    for(int id : g_order){
        auto it=g_tasks.find(id);
        if(it!=g_tasks.end() && it->second.state==XS_ERROR) retry.push_back(id);
    }
    for(int id : retry){
        auto it=g_tasks.find(id);
        if(it==g_tasks.end()) continue;
        XferTask& t=it->second;
        t.state=XS_QUEUED; t.done=0; t.kbps=0;
        if(t.dir==XD_UP) enqueue(WC_UPLOAD,t.local,t.remote,t.name,g_port,id);
        else             enqueue(WC_DOWNLOAD,t.remote,t.local,t.name,g_port,id);
    }
    ReleaseMutex(g_qMutex);
    if(retry.empty()) logLine("No failed transfers to retry.");
    else { refreshQueuePane(); logLine("Retrying "+std::to_string(retry.size())+" failed transfer(s)."); }
}

// I-14: move a queued task one slot up or down in the transfer queue.
// `delta` = -1 for up, +1 for down. Only pending (queued/active) tasks move;
// completed/errored tasks stay in place. Returns true if the order changed.
static bool moveQueueTask(int id,int delta){
    WaitForSingleObject(g_qMutex,INFINITE);
    bool moved=false;
    // find the index of id among g_order
    for(size_t i=0;i<g_order.size();++i){
        if(g_order[i]!=(int)id) continue;
        auto it=g_tasks.find(id);
        int st = (it==g_tasks.end())?XS_DONE:it->second.state;
        if(st!=XS_QUEUED && st!=XS_ACTIVE) break;   // don't reorder finished tasks
        size_t j=(size_t)((int)i+delta);
        if(j<g_order.size()){
            std::swap(g_order[i],g_order[j]);
            moved=true;
        }
        break;
    }
    ReleaseMutex(g_qMutex);
    if(moved) refreshQueuePane();
    return moved;
}

// I-14: the task id of the selected queue row (or 0 if none / no selection).
static int selectedQueueTaskId(){
    if(!g_queue) return 0;
    int i=ListView_GetNextItem(g_queue,-1,LVNI_SELECTED);
    if(i<0) return 0;
    LVITEM lvi{}; lvi.mask=LVIF_PARAM; lvi.iItem=i;
    if(!ListView_GetItem(g_queue,&lvi)) return 0;
    return (int)lvi.lParam;
}

// Address-bar history menu for the remote pane (L-06).
static void showRemoteHistory(HWND hwnd){
    HMENU m=CreateMenu();
    int added=0;
    for(int i=0;i<g_remHistN;i++){
        AppendMenuW(m,MF_STRING,9000+i,g_remHistArr[i].c_str());
        ++added;
    }
    if(!added) AppendMenuA(m,MF_STRING|MF_GRAYED,0,"(empty)");
    POINT pt; GetCursorPos(&pt);
    int cmd=(int)TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,nullptr);
    DestroyMenu(m);
    if(cmd>=9000 && cmd<9000+g_remHistN)
        navRemote(hwnd,wideToUtf8(g_remHistArr[cmd-9000]));
}
