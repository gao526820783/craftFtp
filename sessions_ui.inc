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
static void saveSessions();              // used by seedXftpSessionTree() below

// TreeView node payload: >=0 session index, -1 folder, -2 root.
static const LPARAM TV_FOLDER = -1;

static std::string folderOf(const Session& s) { return s.folder; }

// §8 验收：首次运行且尚无分组时，种入 Xftp 式会话分组树
// （默认一个「Linux」分组），并把现有会话挂到分组下，
// 使会话栏呈现「≥1 个可展开分组」。保存后 g_folders 非空，下次启动不再重复。
static void seedXftpSessionTree() {
    struct G { const char* name; const char* proto; int port; };
    // Xftp 会话栏只按「会话分组」（Linux/SFTP/FTP…）归类，不会出现资源管理器
    // 的「库/控制面板/此电脑/网络」——那些是 Shell 命名空间节点，不属于会话树。
    // 此处只种入一个合理的默认会话分组；其余分组由用户在界面里新建。
    static const G groups[] = {
        { "Linux",     "SFTP", 22 },
    };
    for (auto& g : groups) {
        FolderAttr fa; fa.name = g.name; fa.proto = g.proto; fa.port = g.port;
        g_folders.push_back(fa);
    }
    // 把已有会话挂到分组下（有主机名的挂 Linux，其余也挂 Linux），使其成为子节点。
    for (auto& s : g_sessions) {
        if (s.folder.empty()) s.folder = "Linux";
    }
    saveSessions();
}

// Build/replace the tree honouring the active filter.
static void sessionTreeBuild() {
    if (!g_sess) return;
    SendMessageW(g_sess, WM_SETREDRAW, FALSE, 0);
    TreeView_DeleteAllItems(g_sess);
    std::string filter = wideToUtf8(g_sessFilter);
    for (auto& c : filter) c = (char)tolower((unsigned char)c);

    // Xftp 会话栏的根节点是「所有会话」，分组和会话都挂在它下面。之前的版本
    // 把分组直接插到 TVI_ROOT，第一眼就少了一层，属性表也无法显示汇总态。
    TVINSERTSTRUCTW root{};
    root.hParent = TVI_ROOT;
    root.hInsertAfter = TVI_LAST;
    root.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    std::wstring rootLabel = W(S_ALLSESSIONS);
    root.item.pszText = (LPWSTR)rootLabel.c_str();
    root.item.lParam = (LPARAM)-1000000;   // 特殊值：既不是会话索引也不是分组索引
    root.item.iImage = 0;
    root.item.iSelectedImage = 0;
    HTREEITEM hAll = (HTREEITEM)SendMessageW(g_sess, TVM_INSERTITEMW, 0, (LPARAM)&root);

    // Insert a folder path, returning its HTREEITEM (creating parents as needed).
    std::map<std::wstring, HTREEITEM> folderItems;
    std::function<HTREEITEM(const std::string&)> ensureFolder;
    ensureFolder = [&](const std::string& path) -> HTREEITEM {
        std::wstring wpath = utf8ToWide(path);
        auto it = folderItems.find(wpath);
        if (it != folderItems.end()) return it->second;
        // Recurse on the parent segment first. Groups sit under 「所有会话」.
        HTREEITEM parent = hAll;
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

    // §8 验收：所有 g_folders 都要出现在树上（即使当前无子会话），
    // 这样注入的 Xftp 式分组在首次启动就能显示为可展开节点。
    for (auto& fa : g_folders)
        ensureFolder(fa.name);

    for (int i = 0; i < (int)g_sessions.size(); ++i) {
        const Session& s = g_sessions[i];
        std::string hay = s.name + " " + s.host + " " + s.user + " " + s.proto;
        for (auto& c : hay) c = (char)tolower((unsigned char)c);
        if (!filter.empty() && hay.find(filter) == std::string::npos) continue;
        HTREEITEM parent = hAll;
        if (!s.folder.empty()) parent = ensureFolder(s.folder);
        TVINSERTSTRUCTW tv{};
        tv.hParent = parent;
        tv.hInsertAfter = TVI_LAST;
        tv.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
        std::string label = s.name;
        if (s.name.empty()) label = s.host.empty() ? "(unnamed)" : s.host;
        // Xftp 树节点只显示会话名（主机/协议在底部属性表体现），避免窄会话栏下
        // 「(SFTP 127.0.0.1)」后缀被截断成乱码。
        std::wstring wl = utf8ToWide(label);
        tv.item.pszText = (LPWSTR)wl.c_str();
        tv.item.lParam = (LPARAM)i;
        tv.item.iImage = 1;           // leaf/session icon
        tv.item.iSelectedImage = 1;
        SendMessageW(g_sess, TVM_INSERTITEMW, 0, (LPARAM)&tv);
    }
    // Expand all folders so the tree reads like Xftp's flat-but-grouped list.
    SendMessageW(g_sess, TVM_EXPAND, TVE_EXPAND, (LPARAM)hAll);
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
    // §3.1：未连接时属性表显示「所有会话」汇总，固定 8 行（名称/链接/子项目/
    // 主机/用户名/协议/端口/说明），与 Xftp 会话栏底部属性窗格一致。
    if (idx < 0 || idx >= (int)g_sessions.size()) {
        struct Row { int key; std::string val; };
        Row rows[] = {
            // 对齐 Xftp 实际截图（不是旧文档里的「链接 2 项 / FTP」）：
            // 名称=所有会话、类型=文件夹、协议=SFTP、端口=22。
            { DK_PROP_NAME, wideToUtf8(W(S_ALLSESSIONS)) },
            { DK_PROP_TYPE, wideToUtf8(W(S_COL_DIR)) },
            { DK_PROP_SUB,  "0" },
            { DK_PROP_HOST, "" },
            { DK_PROP_USER, "" },
            { DK_PROP_PROTO,"SFTP" },
            { DK_PROP_PORT, "22" },
            { DK_PROP_DESC, "" },
        };
        for (auto& row : rows) {
            int i = LvInsertUtf8(g_sessPropCtl, D(row.key));
            LvSetUtf8(g_sessPropCtl, i, 1, row.val);
        }
        return;
    }
    const Session& s = g_sessions[idx];
    char port[16]; sprintf(port, "%d", s.port);
    struct Row { int key; std::string val; };
    Row rows[] = {
        { DK_PROP_NAME,   s.name },
        { DK_PROP_LINK,   "1" },
        { DK_PROP_SUB,    "0" },
        { DK_PROP_HOST,   s.host },
        { DK_PROP_USER,   s.user },
        { DK_PROP_PROTO,  s.proto },
        { DK_PROP_PORT,   port },
        { DK_PROP_DESC,   s.comment },
    };
    for (auto& row : rows) {
        int i = LvInsertUtf8(g_sessPropCtl, D(row.key));
        LvSetUtf8(g_sessPropCtl, i, 1, row.val);
    }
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
    struct Row { int key; std::string val; };
    Row rows[] = {
        { DK_PROP_NAME,   f.name },
        { DK_PROP_LINK,   "0" },
        { DK_PROP_SUB,    "0" },
        { DK_PROP_HOST,   "" },
        { DK_PROP_USER,   "" },
        { DK_PROP_PROTO,  f.proto.empty() ? "FTP" : f.proto },
        { DK_PROP_PORT,   port },
        { DK_PROP_DESC,   "" },
    };
    for (auto& row : rows) {
        int i = LvInsertUtf8(g_sessPropCtl, D(row.key));
        LvSetUtf8(g_sessPropCtl, i, 1, row.val);
    }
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
      if (!s.jumpHost.empty()) { t.jumpHost = s.jumpHost; t.jumpUser = s.jumpUser; t.jumpPass = s.jumpPass; }
      if (s.jumpPort > 0) t.jumpPort = s.jumpPort;   // per-session bastion port wins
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
    // The tab shows the session it hosts (Xftp 1:1); the default tab is「桌面」
    // only while it has never opened a session.
    if (curCtx().name != s.name) { curCtx().name = s.name; tabBarRefresh(); }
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
