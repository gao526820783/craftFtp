// ---- I-08: OLE drag-and-drop between the two file panes ----
// Register an IDropTarget on each ListView (local & remote). The target
// distinguishes an INTERNAL drag (a file dragged from one pane to the other)
// from an EXTERNAL drop (a file dragged in from Explorer / another app):
//   - internal drag carries a private clipboard format that records the source
//     pane and the selected file names;
//   - external drop carries the standard CF_HDROP (handled like WM_DROPFILES).
// The two ListViews stay usable as ordinary controls; the internal drag starts
// from ListEdgeProc (mouse press + threshold move) which calls DoDragDrop.
#pragma once
#include <ole2.h>

// T-12: hit-test a session tab bar point (defined in s09_tabs.inc, which is
// included after dragdrop.inc). Forward-declared here so CraftDropTarget can
// route a drop over the tab bar to the session tab under the cursor.
static int tabHitTest(HWND hwnd, int x, int y, bool* close);

// Private clipboard format identifying an internal pane-to-pane drag.
static UINT g_cfInternal = 0;

// Data carried by an internal drag: which pane the files come from and their names.
struct InternalDragPayload {
    bool fromLocal = false;         // true = dragged from the local pane
    int  srcTab = -1;               // T-12: source session tab (remote-pane FXP drag)
    std::vector<std::string> names; // selected file names (UTF-8)
};

// ---- IDropSource for the pane being dragged FROM ----
class CraftDropSource : public IDropSource {
    LONG m_ref = 1;   // COM convention: a freshly created object starts at refcount 1
public:
    // IUnknown
    STDMETHOD(QueryInterface)(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IDropSource) { *ppv = this; AddRef(); return S_OK; }
        return E_NOINTERFACE;
    }
    STDMETHOD_(ULONG, AddRef)() override { return InterlockedIncrement(&m_ref); }
    STDMETHOD_(ULONG, Release)() override {
        LONG r = InterlockedDecrement(&m_ref);
        if (r == 0) delete this;
        return (ULONG)r;
    }
    // IDropSource
    STDMETHOD(QueryContinueDrag)(BOOL fEscapePressed, DWORD grfKeyState) override {
        if (fEscapePressed) return DRAGDROP_S_CANCEL;
        if (!(grfKeyState & MK_LBUTTON)) return DRAGDROP_S_DROP;
        return S_OK;
    }
    STDMETHOD(GiveFeedback)(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
};

// ---- IDataObject carrying the internal drag payload (source pane + names) ----
// Serializes InternalDragPayload into an HGLOBAL keyed by the private format.
// A drag that originates from a pane carries ONLY the private format (no
// CF_HDROP), so the target can tell internal from external drops reliably.
class CraftDataObject : public IDataObject {
    LONG m_ref = 1;   // COM convention: a freshly created object starts at refcount 1
    InternalDragPayload m_payload;
    std::vector<BYTE> m_bytes;   // serialized form of m_payload
public:
    explicit CraftDataObject(const InternalDragPayload& p) : m_payload(p) {
        // Serialize: [u8 fromLocal][i32 srcTab][u32 count][u32 len each][utf8 bytes...]
        size_t total = 1 + 4 + 4;
        for (auto& n : p.names) total += 4 + n.size();
        m_bytes.reserve(total);
        m_bytes.push_back(p.fromLocal ? 1 : 0);
        INT32 st = p.srcTab;
        m_bytes.insert(m_bytes.end(), (BYTE*)&st, (BYTE*)&st + 4);
        UINT32 cnt = (UINT32)p.names.size();
        m_bytes.insert(m_bytes.end(), (BYTE*)&cnt, (BYTE*)&cnt + 4);
        for (auto& n : p.names) {
            UINT32 len = (UINT32)n.size();
            m_bytes.insert(m_bytes.end(), (BYTE*)&len, (BYTE*)&len + 4);
            m_bytes.insert(m_bytes.end(), n.begin(), n.end());
        }
    }
    // IUnknown
    STDMETHOD(QueryInterface)(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IDataObject) { *ppv = this; AddRef(); return S_OK; }
        return E_NOINTERFACE;
    }
    STDMETHOD_(ULONG, AddRef)() override { return InterlockedIncrement(&m_ref); }
    STDMETHOD_(ULONG, Release)() override {
        LONG r = InterlockedDecrement(&m_ref);
        if (r == 0) delete this;
        return (ULONG)r;
    }
    // IDataObject
    STDMETHOD(GetData)(FORMATETC* pfe, STGMEDIUM* pmed) override {
        if (!pfe || !pmed) return E_POINTER;
        if (pfe->cfFormat == g_cfInternal && (pfe->tymed & TYMED_HGLOBAL)) {
            HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, m_bytes.size() ? m_bytes.size() : 1);
            if (!hg) return E_OUTOFMEMORY;
            void* dst = GlobalLock(hg);
            if (m_bytes.size()) memcpy(dst, m_bytes.data(), m_bytes.size());
            GlobalUnlock(hg);
            pmed->tymed = TYMED_HGLOBAL;
            pmed->hGlobal = hg;
            pmed->pUnkForRelease = nullptr;
            return S_OK;
        }
        return DV_E_FORMATETC;
    }
    STDMETHOD(GetDataHere)(FORMATETC*, STGMEDIUM*) override { return E_NOTIMPL; }
    STDMETHOD(QueryGetData)(FORMATETC* pfe) override {
        if (!pfe) return E_POINTER;
        if (pfe->cfFormat == g_cfInternal) return S_OK;
        return DV_E_FORMATETC;
    }
    STDMETHOD(GetCanonicalFormatEtc)(FORMATETC* pfe, FORMATETC* pOut) override {
        if (pOut) { *pOut = *pfe; pOut->ptd = nullptr; }
        return DATA_S_SAMEFORMATETC;   // canonical form == requested form
    }
    STDMETHOD(SetData)(FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }
    STDMETHOD(EnumFormatEtc)(DWORD dir, IEnumFORMATETC** ppEnum) override {
        if (ppEnum) *ppEnum = nullptr;
        return E_NOTIMPL;
    }
    STDMETHOD(DAdvise)(FORMATETC*, DWORD, IAdviseSink*, DWORD* pdw) override {
        if (pdw) *pdw = 0;
        return E_NOTIMPL;
    }
    STDMETHOD(DUnadvise)(DWORD) override { return E_NOTIMPL; }
    STDMETHOD(EnumDAdvise)(IEnumSTATDATA** ppEnum) override {
        if (ppEnum) *ppEnum = nullptr;
        return E_NOTIMPL;
    }
};

// ---- Internal-payload decode helpers ----
static bool decodeInternalPayload(IDataObject* pdo, InternalDragPayload& out) {
    if (!pdo || !g_cfInternal) return false;
    FORMATETC fe{};
    fe.cfFormat = g_cfInternal; fe.tymed = TYMED_HGLOBAL; fe.lindex = -1; fe.ptd = nullptr;
    STGMEDIUM sm{};
    if (FAILED(pdo->GetData(&fe, &sm))) return false;
    bool ok = false;
    if (sm.hGlobal) {
        const BYTE* p = (const BYTE*)GlobalLock(sm.hGlobal);
        SIZE_T size = GlobalSize(sm.hGlobal);
        if (p && size >= 5) {
            out.fromLocal = p[0] != 0;
            out.srcTab = -1;
            UINT32 cnt = 0; SIZE_T off = 5;
            // T-12: newer payloads carry [i32 srcTab] after fromLocal, then the
            // count. Accept the old [u8 fromLocal][u32 count] layout too (srcTab
            // stays -1) so an in-flight drag from an older build still decodes.
            if (size >= 9) { memcpy(&out.srcTab, p + 1, 4); memcpy(&cnt, p + 5, 4); off = 9; }
            else { memcpy(&cnt, p + 1, 4); off = 5; }
            out.names.clear();
            ok = true;
            for (UINT32 i = 0; i < cnt; ++i) {
                if (off + 4 > size) { ok = false; break; }
                UINT32 len = 0; memcpy(&len, p + off, 4); off += 4;
                if (off + len > size) { ok = false; break; }
                out.names.push_back(std::string((const char*)(p + off), len));
                off += len;
            }
        }
        GlobalUnlock(sm.hGlobal);
    }
    ReleaseStgMedium(&sm);
    return ok;
}

// Return true if a drop over this pane is meaningful for an internal drag that
// originates from the given pane (opposite pane -> transfer; same pane -> no-op).
static bool internalDropValid(bool fromLocal, HWND targetLv) {
    if (targetLv == g_locList) return !fromLocal;  // remote -> local (download)
    if (targetLv == g_remList) return fromLocal;   // local -> remote (upload)
    return false;
}

// Execute an internal pane-to-pane transfer: enqueue upload (local->remote)
// or download (remote->local) for every dragged file name.
static void executeInternalDrop(HWND hwnd, bool fromLocal, HWND targetLv,
                                const std::vector<std::string>& names) {
    if (targetLv == g_locList && fromLocal) return;  // same-pane no-op guard
    if (targetLv == g_remList && !fromLocal) return;
    if (targetLv == g_locList) {
        // remote -> local: download each remote file into the local pane dir.
        if (!isConn()) { logLine("Not connected."); return; }
        int queued = 0;
        for (auto& name : names) {
            if (name.empty() || name == "..") continue;
            std::string remote = remoteJoin(g_remoteDir, name);
            std::string local = g_localDir + R"(\)" + name;
            unsigned long long total = 0;
            for (auto& fi : g_remoteList)
                if (fi.name == name && !fi.isDir) { total = fi.size; break; }
            int tid = queueAdd(hwnd, XD_DOWN, name, local, remote, total);
            enqueue(WC_DOWNLOAD, remote, local, name, g_port, tid);
            ++queued;
        }
        if (queued) logLine("Drop download: " + std::to_string(queued) + " file(s).");
    } else {
        // local -> remote: upload each local file.
        if (!isConn()) { logLine("Not connected."); return; }
        int queued = 0;
        for (auto& name : names) {
            if (name.empty() || name == "..") continue;
            std::string local = g_localDir + R"(\)" + name;
            std::string remote = remoteJoin(g_remoteDir, name);
            unsigned long long total = 0;
            WIN32_FILE_ATTRIBUTE_DATA fa{};
            if (GetFileAttributesExW(utf8ToWide(local).c_str(), GetFileExInfoStandard, &fa))
                total = ((unsigned long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
            int tid = queueAdd(hwnd, XD_UP, name, local, remote, total);
            enqueue(WC_UPLOAD, local, remote, name, g_port, tid);
            ++queued;
        }
        if (queued) logLine("Drop upload: " + std::to_string(queued) + " file(s).");
    }
}

// ---- IDropTarget registered on each ListView ----
class CraftDropTarget : public IDropTarget {
    LONG m_ref = 1;   // COM convention: a freshly created object starts at refcount 1
    HWND m_hwnd = nullptr;      // owner main window (for enqueue/log)
    HWND m_list = nullptr;      // the ListView this target is registered on
    bool m_isTabBar = false;    // T-12: target is the session tab bar (FXP drop)
public:
    CraftDropTarget(HWND hwnd, HWND list) : m_hwnd(hwnd), m_list(list) {}
    CraftDropTarget(HWND hwnd, HWND list, bool isTabBar) : m_hwnd(hwnd), m_list(list), m_isTabBar(isTabBar) {}
    // IUnknown
    STDMETHOD(QueryInterface)(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IDropTarget) { *ppv = this; AddRef(); return S_OK; }
        return E_NOINTERFACE;
    }
    STDMETHOD_(ULONG, AddRef)() override { return InterlockedIncrement(&m_ref); }
    STDMETHOD_(ULONG, Release)() override {
        LONG r = InterlockedDecrement(&m_ref);
        if (r == 0) delete this;
        return (ULONG)r;
    }
    // IDropTarget
    STDMETHOD(DragEnter)(IDataObject* pdo, DWORD, POINTL, DWORD* pEffect) override {
        if (!pdo || !pEffect) return E_POINTER;
        *pEffect = DROPEFFECT_NONE;
        bool internal=internalDragPresent(pdo), external=externalFilesPresent(pdo);
        // T-12: the tab bar accepts an internal remote-pane drag (FXP drop).
        if (internal || external) *pEffect = DROPEFFECT_COPY;
        dbgLine("DropTarget", std::string("DragEnter tabbar=")+std::to_string(m_isTabBar)+" internal="+std::to_string(internal)+" external="+std::to_string(external)+" eff="+std::to_string(*pEffect));
        return S_OK;
    }
    STDMETHOD(DragOver)(DWORD, POINTL, DWORD* pEffect) override {
        if (pEffect) *pEffect = DROPEFFECT_COPY;
        return S_OK;
    }
    STDMETHOD(DragLeave)() override { return S_OK; }
    STDMETHOD(Drop)(IDataObject* pdo, DWORD, POINTL pt, DWORD* pEffect) override {
        if (pEffect) *pEffect = DROPEFFECT_NONE;
        if (!pdo) return E_POINTER;
        // T-12: drop over the session tab bar = transfer the dragged remote
        // files to the destination tab's session (FXP). The source must be a
        // remote pane of a *different* connected FTP session.
        if (m_isTabBar) {
            bool close=false;
            POINT cp{ (LONG)pt.x, (LONG)pt.y };
            HWND tb = m_list;   // the tab bar window
            ScreenToClient(tb ? tb : m_hwnd, &cp);
            int dstTab = tabHitTest(tb ? tb : m_hwnd, (int)cp.x, (int)cp.y, &close);
            InternalDragPayload payload;
            if (dstTab >= 0 && dstTab < (int)g_tabs.size() &&
                decodeInternalPayload(pdo, payload) && !payload.fromLocal &&
                payload.srcTab >= 0 && payload.srcTab != dstTab) {
                int srcTab = payload.srcTab;
                TabCtx& dc = g_tabs[dstTab];
                if (dc.proto != "FTP") { logLine("FXP: destination session is not FTP."); return S_OK; }
                if (srcTab < 0 || srcTab >= (int)g_tabs.size() ||
                    g_tabs[srcTab].proto != "FTP") { logLine("FXP: source session is not FTP."); return S_OK; }
                std::string dstDir = dc.remoteDir.empty() ? "/" : dc.remoteDir;
                for (auto& name : payload.names) {
                    if (name.empty() || name == "..") continue;
                    std::string srcFile = remoteJoin(g_tabs[srcTab].remoteDir.empty()? "/":g_tabs[srcTab].remoteDir, name);
                    std::string dstFile = remoteJoin(dstDir, name);
                    unsigned long long total=0;
                    for (auto& fi : g_tabs[srcTab].remoteList)
                        if (fi.name==name && !fi.isDir) { total=fi.size; break; }
                    int tid = queueAdd(m_hwnd, XD_UP, name, dstFile, dstFile, total);
                    enqueueFxp(srcFile, dstFile, name, srcTab, dstTab, tid);
                    logLine("FXP (drop): "+srcFile+" -> "+dstFile);
                }
                if (pEffect) *pEffect = DROPEFFECT_COPY;
                return S_OK;
            }
            if (pEffect) *pEffect = DROPEFFECT_NONE;
            return S_OK;
        }
        // 1) Internal pane-to-pane drag?
        InternalDragPayload payload;
        if (decodeInternalPayload(pdo, payload) && internalDropValid(payload.fromLocal, m_list)) {
            dbgLine("DropTarget","internal drop fromLocal="+std::to_string(payload.fromLocal)+" n="+std::to_string(payload.names.size()));
            executeInternalDrop(m_hwnd, payload.fromLocal, m_list, payload.names);
            if (pEffect) *pEffect = DROPEFFECT_COPY;
            return S_OK;
        }
        // 2) External files (Explorer drop): reuse the WM_DROPFILES upload path.
        if (externalFilesPresent(pdo)) {
            dbgLine("DropTarget","external drop");
            externalDropFiles(pdo);
            if (pEffect) *pEffect = DROPEFFECT_COPY;
            return S_OK;
        }
        return S_OK;
    }
private:
    static bool internalDragPresent(IDataObject* pdo) {
        if (!g_cfInternal) return false;
        FORMATETC fe{};
        fe.cfFormat = g_cfInternal; fe.tymed = TYMED_HGLOBAL; fe.lindex = -1; fe.ptd = nullptr;
        return SUCCEEDED(pdo->QueryGetData(&fe));
    }
    static bool externalFilesPresent(IDataObject* pdo) {
        FORMATETC fe{};
        fe.cfFormat = CF_HDROP; fe.tymed = TYMED_HGLOBAL; fe.lindex = -1; fe.ptd = nullptr;
        return SUCCEEDED(pdo->QueryGetData(&fe));
    }
    // Handle an external CF_HDROP drop the same way WM_DROPFILES does: files
    // dropped over the remote pane are uploaded; over the local pane ignored.
    void externalDropFiles(IDataObject* pdo) {
        FORMATETC fe{};
        fe.cfFormat = CF_HDROP; fe.tymed = TYMED_HGLOBAL; fe.lindex = -1; fe.ptd = nullptr;
        STGMEDIUM sm{};
        if (FAILED(pdo->GetData(&fe, &sm))) return;
        HDROP hd = (HDROP)sm.hGlobal;
        if (hd) {
            UINT n = DragQueryFileW(hd, 0xFFFFFFFF, nullptr, 0);
            for (UINT i = 0; i < n; ++i) {
                wchar_t wpath[MAX_PATH];
                DragQueryFileW(hd, i, wpath, MAX_PATH);
                std::string path = wideToUtf8(wpath);
                DWORD a = GetFileAttributesW(wpath);
                if ((a != INVALID_FILE_ATTRIBUTES) && (a & FILE_ATTRIBUTE_DIRECTORY)) continue;
                if (m_list == g_locList) {
                    logLine("Drop onto the local pane ignored: files are already local.");
                    continue;
                }
                if (!isConn()) { logLine("Not connected."); continue; }
                std::string name = path;
                auto sl = name.find_last_of('\\');
                if (sl != std::string::npos) name = name.substr(sl + 1);
                unsigned long long total = 0;
                WIN32_FILE_ATTRIBUTE_DATA fa{};
                if (GetFileAttributesExW(wpath, GetFileExInfoStandard, &fa))
                    total = ((unsigned long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
                std::string remote = remoteJoin(g_remoteDir, name);
                int tid = queueAdd(m_hwnd, XD_UP, name, path, remote, total);
                enqueue(WC_UPLOAD, path, remote, name, g_port, tid);
                logLine("Queued upload (drop): " + name);
            }
        }
        ReleaseStgMedium(&sm);
    }
};

// ---- Registration / unregistration helpers ----
static void registerDropTargets(HWND hwnd) {
    if (!g_cfInternal) g_cfInternal = RegisterClipboardFormatW(L"craftFtp.InternalDrag");
    dbgLine("regDrop","cfInternal="+std::to_string(g_cfInternal));
    if (g_locList) {
        CraftDropTarget* t = new CraftDropTarget(hwnd, g_locList);
        HRESULT hr = RegisterDragDrop(g_locList, t);   // OLE AddRef's; release our temporary ref
        char _hr[32]; sprintf(_hr,"0x%08X",(unsigned)hr);
        dbgLine("regDrop", std::string("locList RegisterDragDrop hr=")+_hr);
        t->Release();
    }
    if (g_remList) {
        CraftDropTarget* t = new CraftDropTarget(hwnd, g_remList);
        HRESULT hr = RegisterDragDrop(g_remList, t);
        char _hr[32]; sprintf(_hr,"0x%08X",(unsigned)hr);
        dbgLine("regDrop", std::string("remList RegisterDragDrop hr=")+_hr);
        t->Release();
    }
    // T-12: the session tab bar accepts an internal remote-pane drag as an FXP
    // drop target (drop a remote file onto another session tab).
    if (g_tabBar) {
        CraftDropTarget* t = new CraftDropTarget(hwnd, g_tabBar, true);
        HRESULT hr = RegisterDragDrop(g_tabBar, t);
        char _hr[32]; sprintf(_hr,"0x%08X",(unsigned)hr);
        dbgLine("regDrop", std::string("tabBar RegisterDragDrop hr=")+_hr);
        t->Release();
    }
}
static void unregisterDropTargets() {
    if (g_locList) RevokeDragDrop(g_locList);
    if (g_remList) RevokeDragDrop(g_remList);
    if (g_tabBar) RevokeDragDrop(g_tabBar);   // T-12
}

// ---- Begin an internal drag from a pane (called from ListEdgeProc) ----
// Collects the selected names of the source pane and starts an OLE drag loop.
static void beginPaneDrag(HWND list) {
    bool fromLocal = (list == g_locList);
    std::vector<std::string> names = selectedNames(list);
    dbgLine("beginPaneDrag","fromLocal="+std::to_string(fromLocal)+" names="+std::to_string(names.size()));
    if (names.empty()) return;
    InternalDragPayload payload;
    payload.fromLocal = fromLocal;
    payload.srcTab = g_activeTab;   // T-12: the tab whose remote pane started the drag
    payload.names = names;
    CraftDataObject* pdo = new CraftDataObject(payload);
    CraftDropSource* src = new CraftDropSource();
    DWORD effect = DROPEFFECT_NONE;
    HRESULT hr = DoDragDrop(pdo, src, DROPEFFECT_COPY, &effect);
    char _hr[32]; sprintf(_hr,"0x%08X",(unsigned)hr);
    dbgLine("beginPaneDrag", std::string("DoDragDrop hr=")+_hr+" effect="+std::to_string(effect));
    src->Release();
    pdo->Release();
}
