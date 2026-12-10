// ---- G-13: WebDAV client (HTTP Basic + PROPFIND/GET/PUT/DELETE/MKCOL/MOVE) ---
// A compact WinHTTP-based WebDAV engine. Xftp 8 supports WebDAV over HTTP(S);
// here we implement the core operations a file manager needs: connect, list
// (PROPFIND Depth:1), download (GET), upload (PUT), delete (DELETE), mkdir
// (MKCOL) and rename (MOVE with Destination). The server may be plain HTTP or
// HTTPS (the protocol string "WEBDAV" / "WEBDAVS" chooses the scheme).
#pragma once
#include <winhttp.h>
#pragma comment(lib,"winhttp.lib")

// Percent-encode a path segment for a WebDAV URL (UTF-8 bytes preserved).
static std::string wdUrlEncode(const std::string& in){
    static const char* hex="0123456789ABCDEF";
    std::string out;
    for(unsigned char c : in){
        if((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~'||c=='/')
            out.push_back((char)c);
        else { out.push_back('%'); out.push_back(hex[c>>4]); out.push_back(hex[c&15]); }
    }
    return out;
}
static std::string wdB64(const std::string& in){
    static const char* t="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string r; int v=0,b=-6;
    for(size_t i=0;i<in.size();i++){ v=(v<<8)|(unsigned char)in[i]; b+=8;
        while(b>=0){ r+=t[(v>>b)&63]; b-=6; } }
    if(b>-6) r+=t[((v<<8)>>(b+8))&63];
    while(r.size()%4) r+='=';
    return r;
}

struct Webdav {
    HINTERNET hSession=nullptr, hConnect=nullptr;
    std::string host, user, pass, basePath;   // basePath: URL path prefix (e.g. /dav)
    int port=80; bool https=false; bool connected=false;
    std::string baseUrl;   // "http://host:port/basePath"

    bool connect(const std::string& h, int p, const std::string& u, const std::string& pw,
                 const std::string& bp, bool isHttps, std::string& why){
        close();
        host=h; user=u; pass=pw; port=p; https=isHttps;
        basePath=bp; if(basePath.empty()) basePath="/";
        if(basePath[0]!='/') basePath="/"+basePath;
        hSession=WinHttpOpen(L"craftFtp/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                             WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if(!hSession){ why="WinHttpOpen failed"; return false; }
        std::wstring whost=utf8ToWide(host);
        hConnect=WinHttpConnect(hSession, whost.c_str(), (INTERNET_PORT)port, 0);
        if(!hConnect){ why="WinHttpConnect failed"; close(); return false; }
        baseUrl=(https?"https://":"http://")+host+":"+std::to_string(port)+basePath;
        connected=true;
        return true;
    }
    void close(){
        if(hConnect){ WinHttpCloseHandle(hConnect); hConnect=nullptr; }
        if(hSession){ WinHttpCloseHandle(hSession); hSession=nullptr; }
        connected=false;
    }
    // Build a full request path from a remote path (joined with basePath).
    std::string pathFor(const std::string& remote){
        std::string p=remote;
        if(p.empty()||p[0]!='/') p="/"+p;
        std::string full=basePath;
        if(full.size()>1 && full.back()=='/') full.pop_back();
        std::string rel=p; if(rel.size()>1 && rel.back()=='/') rel.pop_back();
        // basePath is already a URL path; remote is joined directly.
        return wdUrlEncode(full+rel);
    }
    // Issue a request. `method` is e.g. "PROPFIND"/"GET"/"PUT". `path` is the
    // URL path (already encoded). Returns HTTP status; respData receives the
    // body (may be empty). Extra headers are passed as-is (each "Name: value").
    DWORD request(const std::string& method, const std::string& path,
                  const char* body, DWORD bodyLen,
                  const std::string& extraHeaders,
                  std::string& respData, std::string& why){
        respData.clear();
        if(!hConnect){ why="not connected"; return 0; }
        std::wstring wm=utf8ToWide(method), wp=utf8ToWide(path);
        HINTERNET req=WinHttpOpenRequest(hConnect, wm.c_str(), wp.c_str(), nullptr,
                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                        https?WINHTTP_FLAG_SECURE:0);
        if(!req){ why="WinHttpOpenRequest failed"; return 0; }
        std::string auth="Authorization: Basic "+wdB64(user+":"+pass);
        std::wstring wall; DWORD hlen=0;
        std::string all=auth;
        if(!extraHeaders.empty()){ all+="\r\n"; all+=extraHeaders; }
        if(!all.empty()){ wall=utf8ToWide(all); hlen=(DWORD)all.size(); }
        BOOL ok=WinHttpSendRequest(req, wall.empty()?WINHTTP_NO_ADDITIONAL_HEADERS:wall.c_str(),
                                   hlen, (LPVOID)body, bodyLen, bodyLen, 0);
        DWORD status=0;
        if(ok) ok=WinHttpReceiveResponse(req, nullptr);
        if(ok){
            DWORD sz=0, szl=sizeof(sz);
            if(WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                                   WINHTTP_HEADER_NAME_BY_INDEX, &sz, &szl, WINHTTP_NO_HEADER_INDEX))
                status=sz;
            // P1: read the WHOLE body. WinHttp delivers data in chunks, so a single
            // read truncated large 207 Multi-Status replies (listings silently lost
            // entries). Also cap the buffer so a hostile Content-Length cannot make
            // us allocate gigabytes.
            static const size_t kMaxResp = 64u * 1024u * 1024u;
            DWORD avail=0;
            while(WinHttpQueryDataAvailable(req,&avail) && avail>0){
                if(respData.size()>=kMaxResp) break;
                size_t want=avail;
                if(want>1024*1024) want=1024*1024;      // 1 MiB per read
                if(respData.size()+want>kMaxResp) want=kMaxResp-respData.size();
                size_t old=respData.size();
                respData.resize(old+want);
                DWORD got=0;
                if(!WinHttpReadData(req,&respData[old],(DWORD)want,&got) || got==0){
                    respData.resize(old); break;
                }
                respData.resize(old+got);
            }
        } else {
            DWORD e=GetLastError();
            char eb[64]; sprintf(eb,"HTTP send failed (err %lu)",(unsigned long)e);
            why=eb;
        }
        WinHttpCloseHandle(req);
        return status;
    }

    // PROPFIND Depth:1 — list `dir` and fill `out` with FileInfo entries.
    bool list(const std::string& dir, std::vector<FileInfo>& out, std::string& why){
        out.clear();
        if(!connected){ why="not connected"; return false; }
        const char* body=
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
            "<D:propfind xmlns:D=\"DAV:\"><D:prop>"
            "<D:displayname/><D:getcontentlength/><D:resourcetype/>"
            "</D:prop></D:propfind>";
        std::string resp;
        DWORD st=request("PROPFIND", pathFor(dir), body, (DWORD)strlen(body),
                         "Depth: 1\r\nContent-Type: application/xml", resp, why);
        if(st!=207 && st!=200){ why="PROPFIND "+std::to_string(st); return false; }
        return parseMultiStatus(resp, dir, out, why);
    }
    // Find <[prefix:]name ...> (opening, incl self-closing <name/>) or
    // </[prefix:]name> (closing). Handles any XML namespace prefix.
    static size_t tagFind(const std::string& s, const char* name, size_t from, bool closing){
        std::string nm(name);
        size_t p=from;
        while((p=s.find('<',p))!=std::string::npos){
            size_t q=p+1;
            if(q>=s.size()) break;
            if(closing){ if(s[q]!='/'){ p=q; continue; } q++; }
            else if(s[q]=='/'||s[q]=='!'||s[q]=='?'){ p=q; continue; }
            if(q>=s.size()) break;
            size_t end=s.find_first_of("> \t\r\n", q);
            if(end==std::string::npos) break;
            std::string tag=s.substr(q,end-q);
            while(!tag.empty() && tag.back()=='/') tag.pop_back();  // self-closing
            size_t colon=tag.find(':');
            std::string part=(colon!=std::string::npos)?tag.substr(colon+1):tag;
            if(part==nm) return p;
            p=q;
        }
        return std::string::npos;
    }
    // Return text between the open and close tags; advances from past the closing.
    static std::string tagInner(const std::string& s, const char* name, size_t& from){
        size_t a=tagFind(s,name,from,false);
        if(a==std::string::npos) return std::string();
        size_t b=tagFind(s,name,a+1,true);
        if(b==std::string::npos) return std::string();
        from=b+1;
        size_t cs=s.find('>',a); if(cs==std::string::npos||cs>b) return std::string();
        return s.substr(cs+1, b-cs-1);
    }
    // Minimal WebDAV multistatus XML parser. Extracts each <response> block,
    // its <href>, displayname, content-length and collection flag.
    bool parseMultiStatus(const std::string& xml, const std::string& dir,
                          std::vector<FileInfo>& out, std::string& why){
        size_t pos=0;
        while(true){
            size_t rs=tagFind(xml,"response",pos,false);
            if(rs==std::string::npos) break;
            size_t re=tagFind(xml,"response",rs+1,true);
            if(re==std::string::npos) break;
            std::string blk=xml.substr(rs, re-rs);
            pos=re+1;
            // href
            std::string href; size_t hp=0;
            { std::string v=tagInner(blk,"href",hp); if(!v.empty()) href=v; }
            if(href.empty()) continue;
            // skip the requested dir itself (href == dir, after trailing-slash trim)
            std::string hpath=href;
            while(!hpath.empty()&&hpath.back()=='/') hpath.pop_back();
            std::string dpath=dir;
            while(!dpath.empty()&&dpath.back()=='/') dpath.pop_back();
            if(!dpath.empty() && hpath==dpath) continue;
            if(dpath.empty() && (hpath.empty()||hpath=="/")) continue;
            // collection?
            bool isDir=tagFind(blk,"collection",0,false)!=std::string::npos;
            // displayname
            std::string dn; size_t dp=0;
            { std::string v=tagInner(blk,"displayname",dp); if(!v.empty()) dn=v; }
            // content length
            unsigned long long size=0; size_t sp=0;
            { std::string v=tagInner(blk,"getcontentlength",sp); if(!v.empty()) size=strtoull(v.c_str(),nullptr,10); }
            std::string name=dn.empty()?href:dn;
            // strip trailing slash on dirs, take last path segment
            while(!name.empty()&&name.back()=='/') name.pop_back();
            { size_t sl=name.find_last_of('/'); if(sl!=std::string::npos) name=name.substr(sl+1); }
            if(name.empty()||name=="."||name=="..") continue;
            // P0#5: WebDAV servers commonly emit both href and displayname; either
            // may include backslashes or Windows-reserved characters (maliciously
            // or from an SMB-backed store). Filter once so the local path we build
            // from this segment can never escape g_localDir.
            name = sanitizeFilename(name);
            if(name.empty()||name==".") continue;
            FileInfo fi; fi.name=name; fi.size=size; fi.isDir=isDir;
            fi.parentPath=dir;
            out.push_back(fi);
        }
        return true;
    }

    // GET a remote file into a local path (streamed). Returns bytes written.
    bool get(HWND hwnd, const std::string& rfile, const std::string& lfile,
             const std::string& name, int taskId, unsigned long long knownSize,
             std::string& why){
        if(!connected){ why="not connected"; return false; }
        std::wstring wp=utf8ToWide(pathFor(rfile));
        HINTERNET req=WinHttpOpenRequest(hConnect, L"GET", wp.c_str(), nullptr,
                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                        https?WINHTTP_FLAG_SECURE:0);
        if(!req){ why="WinHttpOpenRequest failed"; return false; }
        std::string auth="Authorization: Basic "+wdB64(user+":"+pass);
        std::wstring wa=utf8ToWide(auth);
        BOOL ok=WinHttpSendRequest(req, wa.c_str(), (DWORD)auth.size(), WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
        DWORD status=0;
        if(ok) ok=WinHttpReceiveResponse(req, nullptr);
        if(ok){
            DWORD sz=0, szl=sizeof(sz);
            if(WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                                   WINHTTP_HEADER_NAME_BY_INDEX, &sz, &szl, WINHTTP_NO_HEADER_INDEX))
                status=sz;
        }
        if(status!=200){ why="GET "+std::to_string(status); WinHttpCloseHandle(req); return false; }
        FILE* fp=fopen(lfile.c_str(),"wb");
        if(!fp){ why="cannot open "+lfile; WinHttpCloseHandle(req); return false; }
        unsigned long long done=0; DWORD t0=GetTickCount(), lastPost=0;
        char buf[65536];
        bool cancelled=false, readErr=false;
        LONG csnap = cancelSnapshot();   // P0: abort if the user disconnects mid-transfer
        for(;;){
            if(cancelPending(csnap)){ cancelled=true; break; }
            DWORD avail=0;
            if(!WinHttpQueryDataAvailable(req,&avail)){ readErr=true; break; }
            if(avail==0) break;                        // clean end of body
            DWORD toRead=(avail>sizeof(buf))?(DWORD)sizeof(buf):avail;
            DWORD got=0;
            if(!WinHttpReadData(req, buf, toRead, &got)){ readErr=true; break; }
            if(got==0) break;
            fwrite(buf,1,got,fp);
            done+=got;
            DWORD now=GetTickCount();
            if(now-lastPost>=100){ lastPost=now;
                double sec=(now-t0)/1000.0;
                double kb=sec>0.01?done/1024.0/sec:0.0;
                postProg(hwnd,taskId,done,knownSize,kb);
            }
        }
        fclose(fp);
        WinHttpCloseHandle(req);
        if(cancelled){ why="cancelled"; postLog(hwnd,"Download cancelled: "+name); return false; }
        // P1: a broken read used to fall through and be reported as success,
        // leaving a truncated file on disk. Treat a read error or a short body
        // (when the expected size is known) as a failure.
        if(readErr || (knownSize && done<knownSize)){
            why="incomplete download";
            postLog(hwnd,"Download incomplete: "+name+" ("+fmtSize(done)+")");
            return false;
        }
        postLog(hwnd,"Downloaded "+name+" ("+fmtSize(done)+")");
        return true;
    }
    // PUT a local file to a remote path (streamed).
    bool put(HWND hwnd, const std::string& lfile, const std::string& rfile,
             const std::string& name, int taskId, unsigned long long knownSize,
             std::string& why){
        if(!connected){ why="not connected"; return false; }
        FILE* fp=fopen(lfile.c_str(),"rb");
        if(!fp){ why="cannot open "+lfile; return false; }
        _fseeki64(fp,0,SEEK_END); __int64 fsz=_ftelli64(fp); _fseeki64(fp,0,SEEK_SET);
        std::wstring wp=utf8ToWide(pathFor(rfile));
        HINTERNET req=WinHttpOpenRequest(hConnect, L"PUT", wp.c_str(), nullptr,
                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                        https?WINHTTP_FLAG_SECURE:0);
        if(!req){ why="WinHttpOpenRequest failed"; fclose(fp); return false; }
        std::string auth="Authorization: Basic "+wdB64(user+":"+pass);
        std::wstring wa=utf8ToWide(auth);
        BOOL ok=WinHttpSendRequest(req, wa.c_str(), (DWORD)auth.size(),
                        WINHTTP_NO_REQUEST_DATA, 0, (DWORD)fsz, 0);
        bool cancelled=false;
        if(ok){
            unsigned long long sent=0; char buf[65536]; size_t n;
            DWORD t0=GetTickCount(), lastPost=0;
            LONG csnap = cancelSnapshot();   // P0: abort if the user disconnects mid-transfer
            while((n=fread(buf,1,sizeof(buf),fp))>0){
                if(cancelPending(csnap)){ cancelled=true; ok=FALSE; break; }
                DWORD chunk=(DWORD)n, off=0;
                while(off<chunk){
                    DWORD w=0;
                    if(!WinHttpWriteData(req, buf+off, chunk-off, &w)||w==0){ ok=FALSE; break; }
                    off+=w;
                }
                if(!ok) break;
                sent+=chunk;
                DWORD now=GetTickCount();
                if(now-lastPost>=100){ lastPost=now;
                    double sec=(now-t0)/1000.0;
                    double kb=sec>0.01?sent/1024.0/sec:0.0;
                    postProg(hwnd,taskId,sent,knownSize?knownSize:(unsigned long long)fsz,kb);
                }
            }
        }
        fclose(fp);
        DWORD status=0;
        if(ok){ ok=WinHttpReceiveResponse(req,nullptr);
            DWORD sz=0, szl=sizeof(sz);
            if(WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                                   WINHTTP_HEADER_NAME_BY_INDEX, &sz, &szl, WINHTTP_NO_HEADER_INDEX))
                status=sz;
        }
        WinHttpCloseHandle(req);
        if(cancelled){ why="cancelled"; postLog(hwnd,"Upload cancelled: "+name); return false; }
        if(status!=200&&status!=201&&status!=204){ why="PUT "+std::to_string(status); return false; }
        postLog(hwnd,"Uploaded "+name+" ("+fmtSize((unsigned long long)fsz)+")");
        return true;
    }
    bool remove(const std::string& rfile, std::string& why){
        std::string resp;
        DWORD st=request("DELETE", pathFor(rfile), nullptr, 0, "", resp, why);
        if(st!=200&&st!=204&&st!=404){ why="DELETE "+std::to_string(st); return false; }
        return true;
    }
    bool mkcol(const std::string& dir, std::string& why){
        std::string resp;
        DWORD st=request("MKCOL", pathFor(dir), nullptr, 0, "", resp, why);
        if(st!=200&&st!=201&&st!=405){ why="MKCOL "+std::to_string(st); return false; }
        return true;
    }
    bool move(const std::string& from, const std::string& to, std::string& why){
        std::string dest=(https?"https://":"http://")+host+":"+std::to_string(port)+pathFor(to);
        std::string hdr="Destination: "+dest;
        std::string resp;
        DWORD st=request("MOVE", pathFor(from), nullptr, 0, hdr, resp, why);
        if(st!=200&&st!=201&&st!=204){ why="MOVE "+std::to_string(st); return false; }
        return true;
    }
};

// ---- Accessor wrappers used by the worker (mirror the sftp* / Ftp API) ----
// basePath: the WebDAV URL root (from the session, usually "/").
static bool webdavTest(HWND hwnd, std::string& why){
    // A minimal PROPFIND on the root confirms connectivity + auth.
    std::vector<FileInfo> dummy;
    if(!g_webdav.list("/", dummy, why)){ why="WebDAV connect: "+why; return false; }
    return true;
}
static bool webdavList(HWND hwnd, const std::string& rdir, std::vector<FileInfo>& out){
    std::string why;
    return g_webdav.list(rdir, out, why);
}
static bool webdavGet(HWND hwnd, const std::string& rfile, const std::string& lfile,
                      const std::string& name, int taskId, unsigned long long knownSize){
    std::string why;
    bool ok=g_webdav.get(hwnd, rfile, lfile, name, taskId, knownSize, why);
    if(!ok) postLog(hwnd, "WebDAV GET failed: "+why, LOG_ERROR);
    return ok;
}
static bool webdavPut(HWND hwnd, const std::string& lfile, const std::string& rfile,
                      const std::string& name, int taskId, unsigned long long knownSize){
    std::string why;
    bool ok=g_webdav.put(hwnd, lfile, rfile, name, taskId, knownSize, why);
    if(!ok) postLog(hwnd, "WebDAV PUT failed: "+why, LOG_ERROR);
    return ok;
}
static bool webdavDelete(HWND hwnd, const std::string& rfile){
    std::string why;
    bool ok=g_webdav.remove(rfile, why);
    if(!ok) postLog(hwnd, "WebDAV DELETE failed: "+why, LOG_ERROR);
    return ok;
}
static bool webdavRename(HWND hwnd, const std::string& from, const std::string& to){
    std::string why;
    bool ok=g_webdav.move(from, to, why);
    if(!ok) postLog(hwnd, "WebDAV MOVE failed: "+why, LOG_ERROR);
    return ok;
}
static bool webdavMkdir(HWND hwnd, const std::string& rdir){
    std::string why;
    bool ok=g_webdav.mkcol(rdir, why);
    if(!ok) postLog(hwnd, "WebDAV MKCOL failed: "+why, LOG_ERROR);
    return ok;
}
