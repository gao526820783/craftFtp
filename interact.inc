// ---- Interaction features: clipboard, sorting, navigation, search ----------
// Every entry here backs a real menu item, accelerator or toolbar button, so no
// visible control is left inert (I-02 / I-03 / I-04 / I-05 / I-06 / I-11).

static int  g_sortCol[2] = {-1, -1};     // per pane: column, -1 = default order
static bool g_sortAsc[2] = {true, true};
static bool g_clipCut = false;
static DWORD g_clipSequence = 0;              // clipboard sequence at last internal copy/cut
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
    if(!SetClipboardData(CF_HDROP, hg)) GlobalFree(hg); // ownership only on success
    else g_clipSequence=GetClipboardSequenceNumber();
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
            UINT len=DragQueryFileW(drop,i,nullptr,0);
            if(!len) continue;
            std::wstring p(len+1,L'\0');
            if(DragQueryFileW(drop,i,&p[0],len+1)){
                p.resize(len); out.push_back(wideToUtf8(p));
            }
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
                if(d){
                    memcpy(d, w.c_str(), (w.size() + 1) * sizeof(wchar_t));
                    GlobalUnlock(hg);
                    if(!SetClipboardData(CF_UNICODETEXT, hg)) GlobalFree(hg);
                } else GlobalFree(hg);
            }
            CloseClipboard();
            logLine("Copied remote path to clipboard: " + n);
        }
        return;
    }
    MessageBoxW(hwnd, DW(DK_SELECT_FILE).c_str(), L"craftFtp", MB_ICONINFORMATION);
}

static void doPaste(HWND hwnd) {
    // Cut semantics apply only to the exact clipboard contents we last put
    // there. Any external copy changes the clipboard sequence and degrades to
    // ordinary copy instead of moving unrelated Explorer files.
    if(g_clipSequence==0 || g_clipSequence!=GetClipboardSequenceNumber()){
        g_clipCut=false; g_clipPaths.clear(); g_clipSequence=0;
    }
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
        // M-: comp(a,a) used to return true when both were "..", violating
        // strict weak ordering and making std::sort undefined behaviour.
        if (a.name == ".." && b.name != "..") return true;   // parent pinned first
        if (b.name == ".." && a.name != "..") return false;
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

// ---- Xftp 同款 前进/后退 历史 ----
// 历史栈 g_locBack/g_locFwd/g_remBack/g_remFwd 与 can*() 定义在 craftFtp.cpp
// （需在 layout_ui.inc 之前，供 AddrBtnProc 判断按钮禁用态）。
// navLocalDirect/navRemoteDirect/goLocalBack/goLocalFwd/goRemBack/goRemFwd 在下方实现。
static void navLocal(HWND hwnd, const std::string& target);
static void navRemote(HWND hwnd, const std::string& target);
static void navLocalDirect(HWND hwnd, const std::string& target);
static void navRemoteDirect(HWND hwnd, const std::string& target);
static void goLocalBack(HWND hwnd);
static void goLocalFwd(HWND hwnd);
static void goRemBack(HWND hwnd);
static void goRemFwd(HWND hwnd);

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

static void navLocalDirect(HWND hwnd, const std::string& target){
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
static void navLocal(HWND hwnd, const std::string& target){
    // Xftp 同款：跳转前把当前目录压入后退栈，并清空前进栈
    if (target != g_localDir) {
        if (!g_localDir.empty()) g_locBack.push_back(g_localDir);
        g_locFwd.clear();
    }
    navLocalDirect(hwnd, target);
}

static void navRemoteDirect(HWND hwnd, const std::string& target){
    std::string dir = target;
    for (auto& c : dir) if (c == '\\') c = '/';
    if (dir.empty()) dir = "/";
    if (!isConn()) {
        MessageBoxW(hwnd, DW(DK_NO_CONN).c_str(), L"craftFtp", MB_ICONINFORMATION);
        return;
    }
    g_remoteDir = dir;
    SetWindowTextW(g_remPath, utf8ToWide(g_remoteDir).c_str());
    // Asset picker (方案 B): remember the last JumpServer asset entered for this
    // host+user so the next connect can jump straight back to it.
    if(!g_assetOwner.empty() && (dir.rfind("/Favorite/",0)==0 || dir.rfind("/Default/",0)==0))
        assetSaveLast(g_assetOwner,dir);
    // Keep the last 8 remote directories for the address-bar history menu.
    std::wstring wdir = utf8ToWide(dir);
    if (g_remHistN == 0 || g_remHistArr[0] != wdir) {
        for (int i = 7; i > 0; --i) g_remHistArr[i] = g_remHistArr[i - 1];
        g_remHistArr[0] = wdir;
        if (g_remHistN < 8) ++g_remHistN;
    }
    enqueue(WC_LIST_REMOTE);
}
static void navRemote(HWND hwnd, const std::string& target){
    // Xftp 同款：跳转前把当前目录压入后退栈，并清空前进栈
    std::string dir = target;
    for (auto& c : dir) if (c == '\\') c = '/';
    if (dir.empty()) dir = "/";
    if (isConn() && dir != g_remoteDir) {
        if (!g_remoteDir.empty()) g_remBack.push_back(g_remoteDir);
        g_remFwd.clear();
    }
    navRemoteDirect(hwnd, dir);
}
// 后退/前进：直接跳目标，不改历史入栈逻辑
static void goLocalBack(HWND hwnd){
    if (g_locBack.empty()) return;
    std::string cur=g_localDir;
    std::string tgt=g_locBack.back(); g_locBack.pop_back();
    if(!cur.empty()) g_locFwd.push_back(cur);
    navLocalDirect(hwnd, tgt);
}
static void goLocalFwd(HWND hwnd){
    if (g_locFwd.empty()) return;
    std::string cur=g_localDir;
    std::string tgt=g_locFwd.back(); g_locFwd.pop_back();
    if(!cur.empty()) g_locBack.push_back(cur);
    navLocalDirect(hwnd, tgt);
}
static void goRemBack(HWND hwnd){
    if (g_remBack.empty()||!isConn()) return;
    std::string cur=g_remoteDir;
    std::string tgt=g_remBack.back(); g_remBack.pop_back();
    if(!cur.empty()) g_remFwd.push_back(cur);
    navRemoteDirect(hwnd, tgt);
}
static void goRemFwd(HWND hwnd){
    if (g_remFwd.empty()||!isConn()) return;
    std::string cur=g_remoteDir;
    std::string tgt=g_remFwd.back(); g_remFwd.pop_back();
    if(!cur.empty()) g_remBack.push_back(cur);
    navRemoteDirect(hwnd, tgt);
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
        LvSetUtf8(g_queue,r,QCOL_DIR,t.dir==XD_UP?"<--":"-->");
        LvSetUtf8(g_queue,r,QCOL_REMOTE,t.remote);
        LvSetUtf8(g_queue,r,QCOL_REASON,t.reason);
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
    struct RetryItem { int id,port,generation; bool isDir; XferDir dir;
                       std::string local,remote,name; unsigned long long tabId; };
    std::vector<RetryItem> retry;
    std::vector<int> removed;
    int skippedBusy=0, skippedClosed=0;
    WaitForSingleObject(g_qMutex,INFINITE);
    const std::vector<int> orderSnapshot=g_order;
    for(int id : orderSnapshot){
        auto it=g_tasks.find(id);
        if(it==g_tasks.end() || it->second.state!=XS_ERROR || it->second.parentId) continue;
        XferTask& t=it->second;
        if(t.isDir && (!t.scanDone || t.pendingScans>0 || t.pendingChildren>0)){
            ++skippedBusy; continue;
        }
        int ti=tabIndexById(t.tabId);
        if(ti<0){ ++skippedClosed; continue; }
        // A directory retry rebuilds its subtree. Remove all old descendants
        // and their rows first; otherwise pendingChildren is incremented on
        // top of the previous attempt's children and the directory can never
        // settle. The top-level row keeps its id and new attempt generation.
        if(t.isDir){
            std::vector<int> frontier{id};
            while(!frontier.empty()){
                int pid=frontier.back(); frontier.pop_back();
                for(auto& kv:g_tasks){
                    if(kv.second.parentId==pid){
                        removed.push_back(kv.first);
                        frontier.push_back(kv.first);
                    }
                }
            }
            for(int rid:removed){ g_tasks.erase(rid); }
            g_order.erase(std::remove_if(g_order.begin(),g_order.end(),[&](int rid){
                return std::find(removed.begin(),removed.end(),rid)!=removed.end();
            }),g_order.end());
            t.pendingChildren=0;
        }
        t.state=XS_QUEUED; t.done=0; t.kbps=0; t.finishPosted=false;
        t.reason.clear();
        t.parentSettledGeneration=-1;
        t.aggregateError=false; t.generation++;
        t.scanDone=false; t.scanPosted=false;
        t.pendingScans=(t.isDir&&t.dir==XD_DOWN)?1:0;
        t.connGeneration=g_tabs[ti]->connGeneration;
        int port=g_tabs[ti]->port;
        retry.push_back({id,port,t.generation,t.isDir,t.dir,t.local,t.remote,t.name,t.tabId});
    }
    ReleaseMutex(g_qMutex);

    for(auto& r:retry){
        if(r.isDir){
            if(r.dir==XD_DOWN) enqueue(WC_DOWNLOAD_DIR,r.remote,r.local,"",r.port,r.id,false,r.tabId,r.generation);
            else {
                enqueue(WC_MKDIR,r.remote,"","",r.port,0,false,r.tabId);
                enqueueDirUpload(hwnd,r.local,r.remote,r.id);
            }
        } else if(r.dir==XD_UP)
            enqueue(WC_UPLOAD,r.local,r.remote,r.name,r.port,r.id,false,r.tabId,r.generation);
        else
            enqueue(WC_DOWNLOAD,r.remote,r.local,r.name,r.port,r.id,false,r.tabId,r.generation);
    }
    if(retry.empty()){
        if(skippedBusy) logLine("Wait for directory scans and child transfers to finish before retrying.",LOG_WARN);
        else if(skippedClosed) logLine("Cannot retry a transfer whose session tab was closed.",LOG_ERROR);
        else logLine("No failed transfers to retry.");
    } else {
        refreshQueuePane();
        logLine("Retrying "+std::to_string(retry.size())+" failed transfer(s).");
    }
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

// ---- 路径栏下拉（Xftp 1:1）----
// 本地：下拉显示 Windows 资源管理器快捷位置（桌面/下载/文档/图片/视频/音乐/用户/此电脑）。
// 远程：下拉显示上级目录（..）+ 当前目录的子目录（来自已缓存列表，无需网络）。
// 菜单命令基址 9100（避免与远程历史 9000 冲突）。
static const int kLocDropBase=9100, kLocDropN=8;
static const int kRemDropBase=9200, kRemDropMax=512;
static const int kAssetSearchCmd=9750;   // 远程下拉「Search servers...」入口（在 kRemDrop 段之外）
static std::string g_remDropTargets[kRemDropMax];   // 远程下拉项 -> 绝对路径
// 已列目录缓存：路径 -> 该目录下的条目。用于远程下拉取「同级」目录（父目录内容），
// 避免下拉时同步走网络。由 WM_APP_LISTING 在每次列表返回时填充。
static std::map<std::string,std::vector<FileInfo>> g_remoteListCache;

struct LocDropItem { KNOWNFOLDERID fid; const wchar_t* name; };
static const LocDropItem g_locDropItems[kLocDropN] = {
    { FOLDERID_Desktop,        L"桌面" },
    { FOLDERID_Downloads,      L"下载" },
    { FOLDERID_Documents,      L"文档" },
    { FOLDERID_Pictures,       L"图片" },
    { FOLDERID_Videos,         L"视频" },
    { FOLDERID_Music,          L"音乐" },
    { FOLDERID_Profile,    L"用户文件夹" },
    { FOLDERID_ComputerFolder, L"此电脑" },
};

// ---- 本地下拉：Xftp 样式，每项带真实文件夹图标（owner-draw）----
// AppendMenuW(MF_OWNERDRAW) 时，WM_MEASUREITEM/WM_DRAWITEM 由 WndProc 回调。
// ds->hwndItem 是 HMENU，ds->itemData 是 MF_STRING 传入的显示名 wchar_t*。
struct LocDropDrawData {
    std::wstring targets[kLocDropN]; // 每项完整路径（供打开/图标用）
};
static LocDropDrawData g_locDropDraw;
static void localDropMeasureItem(HWND hwnd, MEASUREITEMSTRUCT* mi);
static void localDropDrawItem(HWND hwnd, DRAWITEMSTRUCT* ds);
static void localDropLoadIcons();   // 预取图标，定义在后

static void showLocalDrop(HWND hwnd){
    HMENU m=CreatePopupMenu();
    int added=0;
    for(int i=0;i<kLocDropN;++i){
        PWSTR p=nullptr;
        // Xftp：直接用本地化名称（桌面/下载/文档/…），与资源管理器侧栏一致。
        // （SHGetFileInfoW(SHGFI_DISPLAYNAME) 会返回父目录名如 "gao52"，故不用）
        const wchar_t* disp=g_locDropItems[i].name;
        std::wstring path;
        if(g_locDropItems[i].fid==FOLDERID_ComputerFolder){
            // 此电脑：无单一文件路径，owner-draw 用计算机图标
            AppendMenuW(m,MF_OWNERDRAW|MF_STRING,kLocDropBase+i,disp);
            g_locDropDraw.targets[i]=L"";
            ++added; continue;
        }
        if(SUCCEEDED(SHGetKnownFolderPath(g_locDropItems[i].fid,0,nullptr,&p))){
            path=p;
            CoTaskMemFree(p);
            AppendMenuW(m,MF_OWNERDRAW|MF_STRING,kLocDropBase+i,disp);
            g_locDropDraw.targets[i]=path;
            ++added;
        }
    }
    if(!added) AppendMenuA(m,MF_STRING|MF_GRAYED,0,"(empty)");
    localDropLoadIcons();   // 在 UI 线程预取图标，供 owner-draw 使用
    // Xftp：下拉宽度 = 路径框宽度（owner-draw 用 g_dropTargetW 对齐）
    { RECT pr; GetWindowRect(g_locPath,&pr); g_dropTargetW = pr.right-pr.left; }
    // Xftp：下拉出现在本地路径框正下方（对齐路径框左边）
    RECT rc; GetWindowRect(g_locPath,&rc);
    POINT pt{rc.left,rc.bottom};
    int cmd=(int)TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,
        pt.x,pt.y,0,hwnd,nullptr);
    DestroyMenu(m);
    if(cmd>=kLocDropBase && cmd<kLocDropBase+kLocDropN){
        const LocDropItem& it=g_locDropItems[cmd-kLocDropBase];
        if(it.fid==FOLDERID_ComputerFolder){
            // 此电脑：打开 SHBrowseForFolder 选盘符
            BROWSEINFOW bi={}; wchar_t sel[MAX_PATH];
            bi.hwndOwner=hwnd; bi.lpszTitle=L"选择驱动器";
            bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
            LPITEMIDLIST pidl=SHBrowseForFolderW(&bi);
            if(pidl){ if(SHGetPathFromIDListW(pidl,sel)){ navLocal(hwnd,wideToUtf8(sel)); } ILFree(pidl); }
            return;
        }
        const std::wstring& tgt=g_locDropDraw.targets[cmd-kLocDropBase];
        if(!tgt.empty()) navLocal(hwnd,wideToUtf8(tgt));
    }
}

// ---- owner-draw 实现：本地下拉图标（真实文件夹图标，Xftp 样式）----
// 用 SHGetFileInfoW(SHGFI_ICON|SHGFI_SMALLICON) 取每项的图标，缓存到静态表。
static HICON g_locDropIcons[kLocDropN]={};
static void localDropLoadIcons(){
    for(int i=0;i<kLocDropN;++i){
        if(g_locDropIcons[i]) continue;
        if(g_locDropItems[i].fid==FOLDERID_ComputerFolder){
            // 此电脑用「计算机」图标
            SHFILEINFOW sfi{};
            if(SHGetFileInfoW(L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}",0,&sfi,sizeof(sfi),
                SHGFI_ICON|SHGFI_SMALLICON)) g_locDropIcons[i]=sfi.hIcon;
            continue;
        }
        const std::wstring& p=g_locDropDraw.targets[i];
        if(p.empty()) continue;
        SHFILEINFOW sfi{};
        if(SHGetFileInfoW(p.c_str(),0,&sfi,sizeof(sfi),SHGFI_ICON|SHGFI_SMALLICON))
            g_locDropIcons[i]=sfi.hIcon;
    }
}
static void localDropMeasureItem(HWND hwnd, MEASUREITEMSTRUCT* mi){
    // Xftp：下拉菜单宽度 = 路径框宽度（在 showLocalDrop 里设置 g_dropTargetW）
    mi->itemWidth = g_dropTargetW>0 ? g_dropTargetW : DPI(180);
    mi->itemHeight= DPI(20);
}
static HICON localDropIcon(int id){
    int i=id-kLocDropBase;
    if(i<0||i>=kLocDropN) return nullptr;
    if(!g_locDropIcons[i]) localDropLoadIcons();
    return g_locDropIcons[i];
}
static void localDropDrawItem(HWND hwnd, DRAWITEMSTRUCT* ds){
    HDC dc=ds->hDC; RECT rc=ds->rcItem;
    bool sel=(ds->itemState & ODS_SELECTED)!=0;
    const ThemePal& th=ThemeCol();
    // Xftp：悬停/选中 = 浅蓝高亮，文字深色
    COLORREF bg = sel? RGB(229,241,255): th.menuBg;
    COLORREF fg = sel? RGB(0,0,0): th.text;
    HBRUSH b=CreateSolidBrush(bg); FillRect(dc,&rc,b); DeleteObject(b);
    // 图标：16x16，左侧留 4px
    HICON ic=localDropIcon((int)ds->itemID);
    if(ic) DrawIconEx(dc, rc.left+DPI(4), rc.top+(rc.bottom-rc.top-DPI(16))/2,
                      ic, DPI(16),DPI(16),0,nullptr,DI_NORMAL);
    // 文本：图标右侧（owner-draw 的显示名在 itemData）
    RECT tr=rc; tr.left += DPI(4)+DPI(16)+DPI(6);
    const wchar_t* txt=(const wchar_t*)ds->itemData;
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,fg);
    DrawTextW(dc,txt?txt:L"",-1,&tr,DT_SINGLELINE|DT_VCENTER|DT_LEFT);
}

static void showRemoteDrop(HWND hwnd){
    HMENU m=CreatePopupMenu();
    std::string cur=g_remoteDir; if(cur.empty()) cur="/";
    int n=0;   // number of targets filled in g_remDropTargets[]

    // 0) JumpServer server assets (方案 B). Enumerated on the worker thread after
    //    connect; ready in g_assetServers via WM_APP_ASSETS. Large sets are the
    //    normal case, so: a search entry first, then one SUBMENU per group instead
    //    of a flat list that would overflow the screen. No network I/O here —
    //    everything below reads the cache filled by WM_APP_ASSETS.
    if(!g_assetServers.empty()){
        // Search entry: opens the filterable picker (resource 122).
        AppendMenuW(m,MF_STRING,kAssetSearchCmd,L"Search servers...");
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        // Group assets by a.group, preserving first-seen order.
        std::vector<std::string> groups;
        std::map<std::string,std::vector<size_t>> byGroup;
        for(size_t i=0;i<g_assetServers.size();++i){
            const std::string& g=g_assetServers[i].group;
            if(byGroup.find(g)==byGroup.end()) groups.push_back(g);
            byGroup[g].push_back(i);
        }
        for(const std::string& gname:groups){
            HMENU sub=CreatePopupMenu();
            const std::vector<size_t>& idxs=byGroup[gname];
            for(size_t j=0;j<idxs.size() && n<kRemDropMax;++j){
                const AssetEntry& a=g_assetServers[idxs[j]];
                std::wstring label=utf8ToWide(a.name);
                if(a.path==cur) label+=L"   [current]";
                AppendMenuW(sub,MF_STRING,kRemDropBase+1+n,label.c_str());
                g_remDropTargets[n]=a.path;
                ++n;
            }
            std::wstring glabel=utf8ToWide(gname)+L"  ("+std::to_wstring(idxs.size())+L")";
            AppendMenuW(m,MF_POPUP,(UINT_PTR)sub,glabel.c_str());
        }
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    }

    // 1) 上级目录 ".."
    std::string up=remoteParent(cur); if(up.empty()) up="/";
    AppendMenuW(m,MF_STRING,kRemDropBase,(utf8ToWide(up)+L"  (..)").c_str());

    // 2) 同级目录：从父目录列表缓存取（父目录里的其它子目录）。
    //    缓存由 WM_APP_LISTING 按路径填充；导航经过的目录都在其中，
    //    因此父目录的同级项无需再走网络。取不到时回退为当前目录子目录。
    // P0: never do network I/O on the UI thread here. sftpList/ftp.list/webdavList
    // take the same per-tab lock that a concurrent transfer holds for its whole
    // duration, so a synchronous list would freeze the window until the transfer
    // ends. Use the parent-directory cache filled by WM_APP_LISTING; when it is
    // absent, fall back to the current remote list's subdirectories (best effort).
    {
        std::vector<FileInfo> sib;
        std::string nd=up; while(nd.size()>1 && nd[nd.size()-1]=='/') nd.erase(nd.size()-1);
        std::map<std::string,std::vector<FileInfo>>::iterator it=g_remoteListCache.find(nd);
        if(it!=g_remoteListCache.end()){
            sib=it->second;
        } else {
            for(size_t i=0;i<g_remoteList.size();++i)
                if(g_remoteList[i].isDir) sib.push_back(g_remoteList[i]);
        }
        for(size_t i=0;i<sib.size() && n<kRemDropMax;++i){
            const FileInfo& fi=sib[i];
            if(!fi.isDir) continue;
            if(fi.name=="."||fi.name=="..") continue;
            if(fi.name==cur) continue;          // 当前目录本身不算「同级」
            std::string full=up=="/" ? "/"+fi.name : up+"/"+fi.name;
            AppendMenuW(m,MF_STRING,kRemDropBase+1+n,utf8ToWide(fi.name).c_str());
            g_remDropTargets[n]=full;
            ++n;
        }
    }
    RECT rc; GetWindowRect(g_remHist,&rc);
    POINT pt{rc.left,rc.bottom};
    int cmd=(int)TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,
        pt.x,pt.y,0,hwnd,nullptr);
    DestroyMenu(m);
    if(cmd==kRemDropBase){ navRemote(hwnd,up); return; }
    if(cmd==kAssetSearchCmd){
        std::string picked;
        if(showAssetSearch(hwnd,picked) && !picked.empty()) navRemote(hwnd,picked);
        return;
    }
    if(cmd>=kRemDropBase+1 && cmd<kRemDropBase+1+kRemDropMax){
        int idx=cmd-(kRemDropBase+1);
        if(idx>=0 && idx<n) navRemote(hwnd,g_remDropTargets[idx]);
    }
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
