// ---- I-08 / pane-aware: OLE drag-and-drop between the two file panes ----
// Register an IDropTarget on each ListView (local & remote) and on BOTH tab
// bars. Direction is decided by the tab docked to the physical pane, not by
// "left=local, right=remote".
//   - internal drag carries a private clipboard format with the source tab id;
//   - external drop carries CF_HDROP;
//   - a drop on a session tab runs FXP when both panes are FTP sessions.
#pragma once
#include <ole2.h>

// Defined later in s09_tabs.inc; needed for FXP drops on either tab bar.
static int tabHitTestPane(HWND hwnd,int x,int y,int pane,bool* close);

static UINT g_cfInternal = 0;

struct InternalDragPayload {
    bool fromLocal = false;         // legacy hint; new code derives pane from srcTabId
    unsigned long long srcTabId = 0;
    std::vector<std::string> names;
};

class CraftDropSource : public IDropSource {
    LONG m_ref = 1;
public:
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
    STDMETHOD(QueryContinueDrag)(BOOL fEscapePressed, DWORD grfKeyState) override {
        if (fEscapePressed) return DRAGDROP_S_CANCEL;
        if (!(grfKeyState & MK_LBUTTON)) return DRAGDROP_S_DROP;
        return S_OK;
    }
    STDMETHOD(GiveFeedback)(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
};

class CraftDataObject : public IDataObject {
    LONG m_ref = 1;
    InternalDragPayload m_payload;
    std::vector<BYTE> m_bytes;
public:
    explicit CraftDataObject(const InternalDragPayload& p) : m_payload(p) {
        size_t total = 1 + 4 + 8 + 4;
        for (auto& n : p.names) total += 4 + n.size();
        m_bytes.reserve(total);
        m_bytes.push_back(p.fromLocal ? 1 : 0);
        const UINT32 ver=0x32505446; // "FTP2"
        m_bytes.insert(m_bytes.end(), (BYTE*)&ver, (BYTE*)&ver + 4);
        const UINT64 st = p.srcTabId;
        m_bytes.insert(m_bytes.end(), (BYTE*)&st, (BYTE*)&st + 8);
        UINT32 cnt = (UINT32)p.names.size();
        m_bytes.insert(m_bytes.end(), (BYTE*)&cnt, (BYTE*)&cnt + 4);
        for (auto& n : p.names) {
            UINT32 len = (UINT32)n.size();
            m_bytes.insert(m_bytes.end(), (BYTE*)&len, (BYTE*)&len + 4);
            m_bytes.insert(m_bytes.end(), n.begin(), n.end());
        }
    }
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
        return DATA_S_SAMEFORMATETC;
    }
    STDMETHOD(SetData)(FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }
    STDMETHOD(EnumFormatEtc)(DWORD, IEnumFORMATETC** ppEnum) override {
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
            out.srcTabId = 0;
            UINT32 cnt = 0; SIZE_T off = 5;
            UINT32 ver=0;
            if(size>=9) memcpy(&ver,p+1,4);
            if(ver==0x32505446 && size>=17){
                memcpy(&out.srcTabId,p+5,8); memcpy(&cnt,p+13,4); off=17;
            } else if (size >= 9) {
                INT32 ignored=-1; memcpy(&ignored,p+1,4);
                memcpy(&cnt, p + 5, 4); off = 9;
            } else { memcpy(&cnt, p + 1, 4); off = 5; }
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

static int dragSrcPane(const InternalDragPayload& p){
    int pane=paneOfTabId(p.srcTabId);
    if(pane>=0) return pane;
    return p.fromLocal ? 0 : 1;
}

// ---- Queue helpers: owner tab is explicit, never inferred from focus ----
static void queueUploadOne(HWND hwnd,const std::string& local,const std::string& remote,
                           const std::string& name,unsigned long long total,
                           unsigned long long ownerTab,int port){
    int tid=queueAdd(hwnd,XD_UP,name,local,remote,total,0,false,0,ownerTab);
    enqueue(WC_UPLOAD,local,remote,name,port,tid,false,ownerTab);
}
static void queueDownloadOne(HWND hwnd,const std::string& remote,const std::string& local,
                             const std::string& name,unsigned long long total,
                             unsigned long long mtime,unsigned long long ownerTab,int port){
    int tid=queueAdd(hwnd,XD_DOWN,name,local,remote,total,0,false,mtime,ownerTab);
    enqueue(WC_DOWNLOAD,remote,local,name,port,tid,false,ownerTab);
}
static void queueFxpOne(HWND hwnd,const std::string& src,const std::string& dst,
                        const std::string& name,unsigned long long total,
                        unsigned long long srcTab,unsigned long long dstTab){
    int tid=queueAdd(hwnd,XD_UP,name,dst,dst,total,0,false,0,dstTab);
    enqueueFxp(src,dst,name,srcTab,dstTab,tid);
}
static void copyLocalOne(HWND hwnd,const std::string& src,const std::string& dst,
                         const std::string& name){
    (void)hwnd;
    if(GetFileAttributesW(utf8ToWide(dst).c_str())!=INVALID_FILE_ATTRIBUTES){
        logLine("Local copy skipped (exists): "+name);
        return;
    }
    if(CopyFileW(utf8ToWide(src).c_str(),utf8ToWide(dst).c_str(),FALSE))
        logLine("Local copy: "+name);
    else
        logLine("Local copy failed: "+name);
}

// ---- Unified pane-aware routing -------------------------------------------
static void routePaneDrop(HWND hwnd,int srcPane,int dstPane,
                          const std::vector<std::string>& names){
    if(srcPane<0||srcPane>1||dstPane<0||dstPane>1||srcPane==dstPane){
        dbgLine("routePaneDrop","invalid/same pane");
        return;
    }
    TabCtx* sc=paneCtx(srcPane);
    TabCtx* dc=paneCtx(dstPane);
    if(!sc||!dc){ logLine("Drop ignored: target pane has no session."); return; }
    const bool srcLocal=sc->isLocal, dstLocal=dc->isLocal;
    int queued=0;
    for(const auto& name:names){
        if(name.empty()||name=="..") continue;
        const FileInfo* fi=srcLocal?nullptr:paneFileInfo(srcPane,name);
        bool isDir=fi&&fi->isDir;
        unsigned long long size=0,mtime=0;
        std::string srcPath;
        if(srcLocal){
            srcPath=paneDir(srcPane)+R"(\)"+name;
            WIN32_FILE_ATTRIBUTE_DATA fa{};
            if(GetFileAttributesExW(utf8ToWide(srcPath).c_str(),GetFileExInfoStandard,&fa)){
                size=((unsigned long long)fa.nFileSizeHigh<<32)|fa.nFileSizeLow;
                if(fa.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) isDir=true;
            }
        }else{
            srcPath=remoteJoin(paneDir(srcPane),name);
            if(fi){ size=fi->size; mtime=fi->mtime; }
        }
        if(isDir){
            if(!srcLocal&&!dstLocal){
                logLine("FXP directory transfer is not supported: "+name);
                continue;
            }
            if(srcLocal&&dstLocal){
                logLine("Local folder copy is not supported: "+name);
                continue;
            }
            if(srcLocal){
                std::string remote=remoteJoin(paneDir(dstPane),name);
                int parent=queueAdd(hwnd,XD_UP,name,srcPath,remote,0,0,true,0,dc->id);
                enqueue(WC_MKDIR,remote,"","",dc->port,0,false,dc->id);
                queued+=enqueueDirUpload(hwnd,srcPath,remote,parent,dc->port);
            }else{
                std::string local=paneDir(dstPane)+R"(\)"+name;
                int parent=queueAdd(hwnd,XD_DOWN,name,local,srcPath,0,0,true,0,sc->id);
                enqueue(WC_DOWNLOAD_DIR,srcPath,local,"",sc->port,parent,false,sc->id);
                ++queued;
            }
            continue;
        }
        if(srcLocal&&!dstLocal){
            if(!paneConn(dstPane)){ logLine("Not connected."); continue; }
            std::string remote=remoteJoin(paneDir(dstPane),name);
            queueUploadOne(hwnd,srcPath,remote,name,size,dc->id,dc->port);
            ++queued;
        }else if(!srcLocal&&dstLocal){
            if(!paneConn(srcPane)){ logLine("Not connected."); continue; }
            std::string local=paneDir(dstPane)+R"(\)"+name;
            queueDownloadOne(hwnd,srcPath,local,name,size,mtime,sc->id,sc->port);
            ++queued;
        }else if(!srcLocal&&!dstLocal){
            if(sc->id==dc->id){ logLine("Drop ignored: same session."); continue; }
            if(sc->proto!="FTP"||dc->proto!="FTP"){
                logLine("FXP requires two FTP sessions."); continue;
            }
            if(!paneConn(srcPane)||!paneConn(dstPane)){
                logLine("FXP requires both sessions connected."); continue;
            }
            std::string remote=remoteJoin(paneDir(dstPane),name);
            queueFxpOne(hwnd,srcPath,remote,name,size,sc->id,dc->id);
            logLine("FXP (drop): "+srcPath+" -> "+remote);
            ++queued;
        }else{
            copyLocalOne(hwnd,srcPath,paneDir(dstPane)+R"(\)"+name,name);
            ++queued;
        }
    }
    if(queued) logLine("Transfer routed: "+std::to_string(queued)+" item(s).");
}

static void externalHdropToPane(HWND hwnd,int dstPane,HDROP hd){
    if(!hd) return;
    TabCtx* dc=paneCtx(dstPane);
    if(!dc){ logLine("Drop ignored: target pane has no session."); return; }
    UINT n=DragQueryFileW(hd,0xFFFFFFFF,nullptr,0);
    for(UINT i=0;i<n;++i){
        wchar_t wpath[MAX_PATH];
        DragQueryFileW(hd,i,wpath,MAX_PATH);
        DWORD a=GetFileAttributesW(wpath);
        if((a!=INVALID_FILE_ATTRIBUTES)&&(a&FILE_ATTRIBUTE_DIRECTORY)) continue;
        std::string path=wideToUtf8(wpath);
        std::string name=path;
        size_t sl=name.find_last_of("\\/");
        if(sl!=std::string::npos) name=name.substr(sl+1);
        unsigned long long total=0;
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        if(GetFileAttributesExW(wpath,GetFileExInfoStandard,&fa))
            total=((unsigned long long)fa.nFileSizeHigh<<32)|fa.nFileSizeLow;
        if(dc->isLocal){
            copyLocalOne(hwnd,path,paneDir(dstPane)+R"(\)"+name,name);
        }else{
            if(!paneConn(dstPane)){ logLine("Not connected."); continue; }
            std::string remote=remoteJoin(paneDir(dstPane),name);
            queueUploadOne(hwnd,path,remote,name,total,dc->id,dc->port);
            logLine("Queued upload (drop): "+name);
        }
    }
}

// ---- IDropTarget on each ListView and on both tab bars ---------------------
class CraftDropTarget : public IDropTarget {
    LONG m_ref = 1;
    HWND m_hwnd = nullptr;
    HWND m_list = nullptr;
    int  m_pane = 0;
    bool m_isTabBar = false;
public:
    CraftDropTarget(HWND hwnd,HWND list,int pane,bool isTabBar=false)
        : m_hwnd(hwnd), m_list(list), m_pane(pane), m_isTabBar(isTabBar) {}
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
    STDMETHOD(DragEnter)(IDataObject* pdo, DWORD, POINTL, DWORD* pEffect) override {
        if (!pdo || !pEffect) return E_POINTER;
        *pEffect = DROPEFFECT_NONE;
        if (internalDragPresent(pdo) || externalFilesPresent(pdo)) *pEffect = DROPEFFECT_COPY;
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
        if (m_isTabBar) {
            bool close=false;
            POINT cp{ (LONG)pt.x, (LONG)pt.y };
            HWND tb=m_list;
            ScreenToClient(tb ? tb : m_hwnd, &cp);
            int dstTab=tabHitTestPane(tb ? tb : m_hwnd,(int)cp.x,(int)cp.y,m_pane,&close);
            InternalDragPayload payload;
            if(dstTab>=0 && dstTab<(int)g_tabs.size() && decodeInternalPayload(pdo,payload)){
                int srcPane=dragSrcPane(payload);
                int srcTab=tabIndexById(payload.srcTabId);
                TabCtx& dc=*g_tabs[dstTab];
                if(srcPane>=0 && !paneIsLocal(srcPane) && srcTab>=0 && srcTab!=dstTab){
                    if(dc.proto!="FTP" || g_tabs[srcTab]->proto!="FTP"){
                        logLine("FXP: destination/source session is not FTP.");
                    }else if(!ctxConn(g_tabs[srcTab].get())||!ctxConn(&dc)){
                        logLine("FXP: both sessions must be connected.");
                    }else{
                        const std::string srcDir=g_tabs[srcTab]->remoteDir.empty()?"/":g_tabs[srcTab]->remoteDir;
                        const std::string dstDir=dc.remoteDir.empty()?"/":dc.remoteDir;
                        int queued=0;
                        for(auto& name:payload.names){
                            if(name.empty()||name=="..") continue;
                            unsigned long long total=0;
                            bool isDir=false;
                            for(auto& fi:g_tabs[srcTab]->remoteList)
                                if(fi.name==name){ total=fi.size; isDir=fi.isDir; break; }
                            if(isDir){ logLine("FXP directory transfer is not supported: "+name); continue; }
                            std::string srcFile=remoteJoin(srcDir,name);
                            std::string dstFile=remoteJoin(dstDir,name);
                            queueFxpOne(m_hwnd,srcFile,dstFile,name,total,payload.srcTabId,dc.id);
                            logLine("FXP (drop): "+srcFile+" -> "+dstFile);
                            ++queued;
                        }
                        if(queued && pEffect) *pEffect=DROPEFFECT_COPY;
                        return S_OK;
                    }
                }else{
                    logLine("FXP drop ignored: source must be a different remote session.");
                }
            }
            if(externalFilesPresent(pdo)){
                externalDropFiles(pdo);
                if(pEffect) *pEffect=DROPEFFECT_COPY;
            }
            return S_OK;
        }
        InternalDragPayload payload;
        if(decodeInternalPayload(pdo,payload)){
            int srcPane=dragSrcPane(payload);
            dbgLine("DropTarget","srcPane="+std::to_string(srcPane)+
                                 " dstPane="+std::to_string(m_pane)+
                                 " n="+std::to_string(payload.names.size()));
            routePaneDrop(m_hwnd,srcPane,m_pane,payload.names);
            if(pEffect) *pEffect=DROPEFFECT_COPY;
            return S_OK;
        }
        if(externalFilesPresent(pdo)){
            externalDropFiles(pdo);
            if(pEffect) *pEffect=DROPEFFECT_COPY;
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
    void externalDropFiles(IDataObject* pdo) {
        FORMATETC fe{};
        fe.cfFormat = CF_HDROP; fe.tymed = TYMED_HGLOBAL; fe.lindex = -1; fe.ptd = nullptr;
        STGMEDIUM sm{};
        if (FAILED(pdo->GetData(&fe, &sm))) return;
        externalHdropToPane(m_hwnd,m_pane,(HDROP)sm.hGlobal);
        ReleaseStgMedium(&sm);
    }
};

static void registerDropTargets(HWND hwnd) {
    if (!g_cfInternal) g_cfInternal = RegisterClipboardFormatW(L"craftFtp.InternalDrag");
    if (g_locList) {
        CraftDropTarget* t = new CraftDropTarget(hwnd,g_locList,0);
        HRESULT hr = RegisterDragDrop(g_locList,t);
        char _hr[32]; sprintf(_hr,"0x%08X",(unsigned)hr);
        dbgLine("regDrop",std::string("locList hr=")+_hr);
        t->Release();
    }
    if (g_remList) {
        CraftDropTarget* t = new CraftDropTarget(hwnd,g_remList,1);
        HRESULT hr = RegisterDragDrop(g_remList,t);
        char _hr[32]; sprintf(_hr,"0x%08X",(unsigned)hr);
        dbgLine("regDrop",std::string("remList hr=")+_hr);
        t->Release();
    }
    if (g_tabBar) {
        CraftDropTarget* t = new CraftDropTarget(hwnd,g_tabBar,0,true);
        HRESULT hr = RegisterDragDrop(g_tabBar,t);
        char _hr[32]; sprintf(_hr,"0x%08X",(unsigned)hr);
        dbgLine("regDrop",std::string("tabBarL hr=")+_hr);
        t->Release();
    }
    if (g_tabBarR) {
        CraftDropTarget* t = new CraftDropTarget(hwnd,g_tabBarR,1,true);
        HRESULT hr = RegisterDragDrop(g_tabBarR,t);
        char _hr[32]; sprintf(_hr,"0x%08X",(unsigned)hr);
        dbgLine("regDrop",std::string("tabBarR hr=")+_hr);
        t->Release();
    }
}
static void unregisterDropTargets() {
    if (g_locList) RevokeDragDrop(g_locList);
    if (g_remList) RevokeDragDrop(g_remList);
    if (g_tabBar) RevokeDragDrop(g_tabBar);
    if (g_tabBarR) RevokeDragDrop(g_tabBarR);
}

// ---- Begin an internal drag from a pane ------------------------------------
static void beginPaneDrag(HWND list) {
    int srcPane=paneOf(list);
    if(srcPane<0) return;
    std::vector<std::string> names=selectedNames(list);
    if(names.empty()) return;
    unsigned long long tid=paneTabId(srcPane);
    if(!tid) tid=currentTabId();
    InternalDragPayload payload;
    payload.fromLocal=paneIsLocal(srcPane);
    payload.srcTabId=tid;
    payload.names=names;
    dbgLine("beginPaneDrag","pane="+std::to_string(srcPane)+
                            " tab="+std::to_string(tid)+
                            " names="+std::to_string(names.size()));
    CraftDataObject* pdo=new CraftDataObject(payload);
    CraftDropSource* src=new CraftDropSource();
    DWORD effect=DROPEFFECT_NONE;
    DoDragDrop(pdo,src,DROPEFFECT_COPY,&effect);
    src->Release();
    pdo->Release();
}
