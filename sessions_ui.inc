// ---- Session manager panel (L-02 / L-03 / S-02) ---------------------------
// A TreeView groups sessions into user-defined folders (Session::folder,
// '\\'-separated). The search box filters by name/host/protocol in real time,
// and the property table below mirrors the selected session's stored fields.
#pragma once

// g_sessSearchCtl / g_sessPropCtl are declared in craftFtp.cpp (needed by i18n.inc).
static std::wstring g_sessFilter;        // live search text

static int  sessionSelIndex();           // fwd
static void sessionTreeBuild();
static void sessionPropsFill(int idx);
static void sessionFolderPropsFill(int fidx);   // S-02
static void sessionConnect(int idx);
static void qcDefSessRefresh();          // S-07 fwd (defined in layout_ui.inc)

// TreeView node payload: >=0 session index, -1 folder, -2 root.
static const LPARAM TV_FOLDER = -1;

static std::string folderOf(const Session& s) { return s.folder; }

// Build/replace the tree honouring the active filter.
static void sessionTreeBuild() {
    if (!g_sess) return;
    SendMessageW(g_sess, WM_SETREDRAW, FALSE, 0);
    TreeView_DeleteAllItems(g_sess);
    std::string filter = wideToUtf8(g_sessFilter);
    for (auto& c : filter) c = (char)tolower((unsigned char)c);

    // Insert a folder path, returning its HTREEITEM (creating parents as needed).
    std::map<std::wstring, HTREEITEM> folderItems;
    std::function<HTREEITEM(const std::string&)> ensureFolder;
    ensureFolder = [&](const std::string& path) -> HTREEITEM {
        std::wstring wpath = utf8ToWide(path);
        auto it = folderItems.find(wpath);
        if (it != folderItems.end()) return it->second;
        // Recurse on the parent segment first.
        HTREEITEM parent = TVI_ROOT;
        std::string::size_type sl = path.find_last_of("/\\");
        if (sl != std::string::npos) parent = ensureFolder(path.substr(0, sl));
        std::string leaf = (sl == std::string::npos) ? path : path.substr(sl + 1);
        // S-02: assign a stable g_folders index to this folder so the tree node
        // can carry it (lParam = -(idx+2)); create the entry on first sight.
        int fidx = -1;
        for (size_t k = 0; k < g_folders.size(); ++k)
            if (g_folders[k].name == path) { fidx = (int)k; break; }
        if (fidx < 0) { FolderAttr fa; fa.name = path; g_folders.push_back(fa); fidx = (int)g_folders.size() - 1; }
        TVINSERTSTRUCTW tv{};
        tv.hParent = parent;
        tv.hInsertAfter = TVI_LAST;
        tv.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
        std::wstring wl = utf8ToWide(leaf);
        tv.item.pszText = (LPWSTR)wl.c_str();
        tv.item.lParam = -(fidx + 2);   // S-02: folder node payload = -(folder index + 2)
        tv.item.iImage = 0;           // folder closed
        tv.item.iSelectedImage = 0;
        HTREEITEM h = (HTREEITEM)SendMessageW(g_sess, TVM_INSERTITEMW, 0, (LPARAM)&tv);
        folderItems[wpath] = h;
        return h;
    };

    for (int i = 0; i < (int)g_sessions.size(); ++i) {
        const Session& s = g_sessions[i];
        std::string hay = s.name + " " + s.host + " " + s.user + " " + s.proto;
        for (auto& c : hay) c = (char)tolower((unsigned char)c);
        if (!filter.empty() && hay.find(filter) == std::string::npos) continue;
        HTREEITEM parent = TVI_ROOT;
        if (!s.folder.empty()) parent = ensureFolder(s.folder);
        TVINSERTSTRUCTW tv{};
        tv.hParent = parent;
        tv.hInsertAfter = TVI_LAST;
        tv.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
        std::string label = s.name;
        if (s.name.empty()) label = s.host.empty() ? "(unnamed)" : s.host;
        if (!s.host.empty() && s.name != s.host) label += "  (" + s.proto + " " + s.host + ")";
        std::wstring wl = utf8ToWide(label);
        tv.item.pszText = (LPWSTR)wl.c_str();
        tv.item.lParam = (LPARAM)i;
        tv.item.iImage = 1;           // leaf/session icon
        tv.item.iSelectedImage = 1;
        SendMessageW(g_sess, TVM_INSERTITEMW, 0, (LPARAM)&tv);
    }
    // Expand all folders so the tree reads like Xftp's flat-but-grouped list.
    for (auto& kv : folderItems)
        SendMessageW(g_sess, TVM_EXPAND, TVE_EXPAND, (LPARAM)kv.second);
    SendMessageW(g_sess, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_sess, nullptr, TRUE);
    // Restore nothing: keep the previously selected session if it survived.
}

// Convert a TreeView hit into a session index (-1 when a folder/root is hit).
static int sessionIndexOfItem(HTREEITEM h) {
    if (!h) return -1;
    TVITEMW ti{}; ti.mask = TVIF_PARAM; ti.hItem = h;
    if (!SendMessageW(g_sess, TVM_GETITEMW, 0, (LPARAM)&ti)) return -1;
    if (ti.lParam < 0) return -1;
    int idx = (int)ti.lParam;
    return (idx >= 0 && idx < (int)g_sessions.size()) ? idx : -1;
}

// S-02: for a folder tree node, return its g_folders index (-1 when the node is
// a session/root). Folder nodes carry lParam = -(folder index + 2).
static int sessionFolderIndex(HTREEITEM h) {
    if (!h) return -1;
    TVITEMW ti{}; ti.mask = TVIF_PARAM; ti.hItem = h;
    if (!SendMessageW(g_sess, TVM_GETITEMW, 0, (LPARAM)&ti)) return -1;
    long long v = (long long)ti.lParam;
    if (v >= 0) return -1;
    int fidx = (int)(-(v + 2));
    return (fidx >= 0 && fidx < (int)g_folders.size()) ? fidx : -1;
}

static int sessionSelIndex() {
    return sessionIndexOfItem((HTREEITEM)SendMessageW(g_sess, TVM_GETNEXTITEM, TVGN_CARET, 0));
}

static void sessionSelectIndex(int idx) {
    // Walk the tree to find the leaf carrying this session index.
    HTREEITEM h = (HTREEITEM)SendMessageW(g_sess, TVM_GETNEXTITEM, TVGN_ROOT, 0);
    std::vector<HTREEITEM> stack;
    if (h) stack.push_back(h);
    while (!stack.empty()) {
        HTREEITEM cur = stack.back(); stack.pop_back();
        if (sessionIndexOfItem(cur) == idx) {
            SendMessageW(g_sess, TVM_SELECTITEM, TVGN_CARET, (LPARAM)cur);
            return;
        }
        HTREEITEM ch = (HTREEITEM)SendMessageW(g_sess, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)cur);
        while (ch) {
            stack.push_back(ch);
            ch = (HTREEITEM)SendMessageW(g_sess, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM)ch);
        }
    }
}

static void sessionPropsFill(int idx) {
    if (!g_sessPropCtl) return;
    ListView_DeleteAllItems(g_sessPropCtl);
    if (idx < 0 || idx >= (int)g_sessions.size()) {
        LvInsertUtf8(g_sessPropCtl, D(DK_PROP_NONE));
        return;
    }
    const Session& s = g_sessions[idx];
    struct Row { int key; std::string val; };
    char port[16]; sprintf(port, "%d", s.port);
    Row rows[] = {
        { DK_PROP_NAME,   s.name },
        { DK_PROP_HOST,   s.host },
        { DK_PROP_USER,   s.user },
        { DK_PROP_PROTO,  s.proto },
        { DK_PROP_PORT,   port },
        { DK_PROP_FOLDER, s.folder },
    };
    int r = 0;
    for (auto& row : rows) {
        int i = LvInsertUtf8(g_sessPropCtl, D(row.key));
        LvSetUtf8(g_sessPropCtl, i, 1, row.val);
        ++r;
    }
    (void)r;
}

// S-02: show a folder node's inheritable attributes in the property table.
static void sessionFolderPropsFill(int fidx) {
    if (!g_sessPropCtl) return;
    ListView_DeleteAllItems(g_sessPropCtl);
    if (fidx < 0 || fidx >= (int)g_folders.size()) {
        LvInsertUtf8(g_sessPropCtl, D(DK_PROP_NONE));
        return;
    }
    const FolderAttr& f = g_folders[fidx];
    char port[16]; sprintf(port, "%d", f.port ? f.port : 21);
    LvInsertUtf8(g_sessPropCtl, D(DK_PROP_FOLDER));
    LvSetUtf8(g_sessPropCtl, 0, 1, f.name);
    LvInsertUtf8(g_sessPropCtl, D(DK_PROP_PROTO));
    LvSetUtf8(g_sessPropCtl, 1, 1, f.proto.empty() ? "FTP" : f.proto);
    LvInsertUtf8(g_sessPropCtl, D(DK_PROP_PORT));
    LvSetUtf8(g_sessPropCtl, 2, 1, port);
}

static void sessionConnect(int idx) {
    if (idx < 0 || idx >= (int)g_sessions.size()) return;
    const Session& s = g_sessions[idx];
    g_host = s.host; g_user = s.user; g_pass = s.pass;
    g_port = s.port; g_proto = s.proto; g_remoteDir = "/";
    // B-11: reset this tab's SFTP auth/jump snapshot to the global defaults
    // FIRST, then apply session-specific overrides. Without the reset a tab
    // whose session has no key/jump would keep the previous tab's values.
    { TabCtx& t = curCtx();
      t.keyPath = g_cfgKeyPath;   t.useKey = g_cfgUseKey;
      t.certPath = g_cfgCertPath;
      t.pkcs11Path = g_cfgPkcs11Path; t.usePkcs11 = g_cfgUsePkcs11;
      t.jumpHost = g_cfgJumpHost; t.jumpUser = g_cfgJumpUser; t.jumpPort = g_cfgJumpPort;
      // B-11: SOCKS proxy snapshot (global default; no per-session override today).
      t.socksVer = g_cfgSocksVer; t.socksPort = g_cfgSocksPort;
      t.socksAddr = g_cfgSocksAddr; t.socksUser = g_cfgSocksUser;
      t.socksPass = g_cfgSocksPass; t.socksExclude = g_cfgSocksExclude;
      if (!s.keyPath.empty()) { t.keyPath = s.keyPath; t.useKey = 1; }
      if (!s.jumpHost.empty()) { t.jumpHost = s.jumpHost; t.jumpUser = s.jumpUser; }
    }
    // S-03: if the session references an authentication profile, the profile's
    // auth variables override the session's own credentials (host/port/proto
    // stay session-specific). This is the single point where profiles apply.
    if (!s.profile.empty()) {
        for (auto& p : g_profiles) {
            if (p.name == s.profile) {
                if (!p.user.empty())    g_user = p.user;
                if (!p.pass.empty())    g_pass = p.pass;
                if (!p.keyPath.empty()) { curCtx().keyPath = p.keyPath; curCtx().useKey = 1; }
                if (!p.certPath.empty()) curCtx().certPath = p.certPath;
                logLine("Auth profile applied: " + p.name);
                break;
            }
        }
    }
    saveAppSettings();
    SetWindowTextW(g_remPath, L"/");
    // B-11: mark this connect as session-driven so WC_CONNECT keeps the auth
    // snapshot sessionConnect just applied (session key/jump overrides).
    enqueue(WC_CONNECT, s.host, g_user, g_pass, s.port, 0, /*fromSession=*/true);
    logLine("Connecting session: " + s.name);
}

// Rebuild the tree from the model (used after add/edit/delete/search).
static void refreshSessionList(int keepSel) {
    sessionTreeBuild();
    if (keepSel >= 0) sessionSelectIndex(keepSel);
    sessionPropsFill(sessionSelIndex());
    qcDefSessRefresh();   // S-07: keep the default-session dropdown in sync
}
