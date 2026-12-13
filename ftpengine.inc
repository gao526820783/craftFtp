// ---- FTP engine: TLS-capable control + data channels ----------------------
// Replaces the plaintext-only engine. FTPS (implicit 990) and FTPES (explicit
// AUTH TLS) now negotiate real TLS on the control channel and every data
// channel, with certificate verification, resume, ASCII mode, active mode,
// charset decoding, timestamp preservation and keep-alive.
#pragma once

// G-01: forward declaration so DataChan (defined first) can use the resolver.
static SOCKET openConnectedSocket(const std::string& host, int port, int& familyOut);

static void applySocketTimeouts(SOCKET s, int recvSec = 60, int sendSec = 60);

// ---- P0: cooperative transfer cancellation -------------------------------
// A transfer registers its data socket here for as long as it owns it. When the
// user disconnects, or the app exits, cancelAllTransfers() bumps g_cancelGen and
// shutdown()s every registered socket: that makes a worker parked in a blocking
// recv()/send() return immediately instead of waiting out the 60 s socket timeout.
//
// Safety contract: a worker MUST unregister its socket under g_cancelCs BEFORE it
// closes it. cancelAllTransfers() holds the same lock while shutdown()ing, so any
// socket still in the vector is guaranteed not to have been closed yet — we never
// call shutdown() on a recycled handle.
static CRITICAL_SECTION g_cancelCs;
static std::vector<SOCKET> g_cancelSocks;
static volatile LONG g_cancelGen = 0;

static void cancelInit(){ InitializeCriticalSection(&g_cancelCs); }
static LONG cancelSnapshot(){ return InterlockedCompareExchange(&g_cancelGen,0,0); }
static bool cancelPending(LONG snap){ return InterlockedCompareExchange(&g_cancelGen,0,0) != snap; }

static void cancelRegister(SOCKET s){
    if (s == INVALID_SOCKET) return;
    EnterCriticalSection(&g_cancelCs);
    g_cancelSocks.push_back(s);
    LeaveCriticalSection(&g_cancelCs);
}
static void cancelUnregister(SOCKET s){
    if (s == INVALID_SOCKET) return;
    EnterCriticalSection(&g_cancelCs);
    for (size_t i = 0; i < g_cancelSocks.size(); ++i)
        if (g_cancelSocks[i] == s){ g_cancelSocks[i] = g_cancelSocks.back(); g_cancelSocks.pop_back(); break; }
    LeaveCriticalSection(&g_cancelCs);
}
static void cancelAllTransfers(){
    InterlockedIncrement(&g_cancelGen);
    EnterCriticalSection(&g_cancelCs);
    for (size_t i = 0; i < g_cancelSocks.size(); ++i) shutdown(g_cancelSocks[i], SD_BOTH);
    LeaveCriticalSection(&g_cancelCs);
}

struct DataChan {
    SOCKET s = INVALID_SOCKET;
    SOCKET listener = INVALID_SOCKET;
    TlsChannel* tls = nullptr;
    bool activeMode = false;
    bool useTls = false;
    bool viaSocksBind = false;   // G-02: active-mode data goes through proxy BIND
    bool useModeZ = false;       // G-04: data channel carries a zlib stream
    std::string host;
    // G-04: zlib stream state (valid only while useModeZ).
    z_stream zs{};
    bool zInit = false;
    bool zCompress = false;   // G-04: stream is a deflate (upload) stream
    std::vector<unsigned char> zIn;   // compressed bytes read from the socket
    std::vector<unsigned char> zOut;  // compressed bytes queued for sending
    // T-05: active-mode PORT command built by prepare(); begin() sends it on
    // the control channel before issuing the transfer command.
    std::string activePortCmd;

    // Phase 1: either connect to the PASV port, or listen and send PORT.
    bool prepare(HWND hwnd, SOCKET ctrlSock, const std::string& svrHost, int svrPort) {
        host = svrHost;
        if (!activeMode) {
            if (g_socksVer > 0 && !proxyExcluded(svrHost)) {
                std::string why;
                s = socksConnect(svrHost, svrPort, why);
                if (s == INVALID_SOCKET) { postLog(hwnd, "Proxy data: " + why); return false; }
            } else {
                int family = AF_INET;
                s = openConnectedSocket(svrHost, svrPort, family);
                if (s == INVALID_SOCKET) return false;
                applySocketTimeouts(s);   // P1#9
            }
            return true;
        }
        // G-02: FTP active mode through a SOCKS proxy requires BIND. The proxy
        // binds+listens a port; we put that endpoint in the PORT/EPRT command.
        if (g_socksVer > 0 && !proxyExcluded(svrHost)) {
            std::string bindIp; int bindPort = 0;
            std::string why;
            s = socksBind(bindIp, bindPort, why);
            if (s == INVALID_SOCKET) { postLog(hwnd, "Proxy BIND: " + why); return false; }
            viaSocksBind = true;
            // G-01: decide PORT vs EPRT from the bound endpoint's family.
            bool bindV6 = (bindIp.find(':') != std::string::npos);
            char cmd[160];
            if (bindV6) {
                std::string a6 = bindIp;
                if (a6.size() >= 2 && a6.front() == '[' && a6.back() == ']')
                    a6 = a6.substr(1, a6.size() - 2);
                sprintf(cmd, "EPRT |2|%s|%d|", a6.c_str(), bindPort);
            } else {
                unsigned ip[4] = {0,0,0,0};
                if (sscanf(bindIp.c_str(), "%u.%u.%u.%u", &ip[0],&ip[1],&ip[2],&ip[3]) != 4) {
                    closesocket(s); s = INVALID_SOCKET; viaSocksBind = false;
                    postLog(hwnd, "Proxy BIND: bad address " + bindIp); return false;
                }
                sprintf(cmd, "PORT %u,%u,%u,%u,%d,%d", ip[0],ip[1],ip[2],ip[3],
                        bindPort >> 8, bindPort & 0xFF);
            }
            activePortCmd = cmd;
            return true;
        }
        // G-01: active-mode listener mirrors the control channel's address family.
        sockaddr_storage localSS{}; int localLen = (int)sizeof(localSS);
        getsockname(ctrlSock, (sockaddr*)&localSS, &localLen);
        bool ctrlV6 = (localSS.ss_family == AF_INET6);
        listener = socket(ctrlV6 ? AF_INET6 : AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listener == INVALID_SOCKET) return false;
        if (ctrlV6) {
            sockaddr_in6 a{}; a.sin6_family = AF_INET6; a.sin6_addr = in6addr_any; a.sin6_port = 0;
            if (bind(listener, (sockaddr*)&a, sizeof(a)) != 0 || listen(listener, 1) != 0) {
                closesocket(listener); listener = INVALID_SOCKET; return false;
            }
        } else {
            sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = INADDR_ANY; a.sin_port = 0;
            if (bind(listener, (sockaddr*)&a, sizeof(a)) != 0 || listen(listener, 1) != 0) {
                closesocket(listener); listener = INVALID_SOCKET; return false;
            }
        }
        sockaddr_storage b{}; int bl = sizeof(b);
        getsockname(listener, (sockaddr*)&b, &bl);
        int lp = 0;
        char cmd[128];
        if (ctrlV6) {
            // EPRT: |2|<addr>|<port>|  — address is the control peer, not INADDR_ANY.
            char a6[INET6_ADDRSTRLEN] = {0};
            inet_ntop(AF_INET6, &((sockaddr_in6*)&localSS)->sin6_addr, a6, sizeof(a6));
            lp = ntohs(((sockaddr_in6*)&b)->sin6_port);
            sprintf(cmd, "EPRT |2|%s|%d|", a6, lp);
        } else {
            lp = ntohs(((sockaddr_in*)&b)->sin_port);
            unsigned char* ip = (unsigned char*)&((sockaddr_in*)&localSS)->sin_addr.s_addr;
            sprintf(cmd, "PORT %d,%d,%d,%d,%d,%d", ip[0], ip[1], ip[2], ip[3],
                    lp >> 8, lp & 0xFF);
        }
        activePortCmd = cmd;   // T-05: begin() sends this before the transfer cmd
        return true;
    }

    // Phase 2: accept in active mode, then wrap in TLS if the session needs it.
    bool finalize(HWND hwnd) {
        if (activeMode) {
            if (viaSocksBind) {
                // G-02: the FTP server has connected to the proxy's port; read the
                // proxy's second reply to confirm the peer is attached.
                std::string why;
                if (!socksBindAccept(s, why)) {
                    postLog(hwnd, "Proxy BIND accept: " + why);
                    if (s != INVALID_SOCKET) { closesocket(s); s = INVALID_SOCKET; }
                    return false;
                }
            } else {
                // M-: a bare accept() could block forever when the server never
                // connects. Bound the wait and let cancellation shut the listener
                // down from another thread.
                cancelRegister(listener);
                fd_set rd; FD_ZERO(&rd); FD_SET(listener, &rd);
                timeval tv{}; tv.tv_sec = 30; tv.tv_usec = 0;
                int nr = select(0, &rd, nullptr, nullptr, &tv);
                if (nr <= 0) {
                    cancelUnregister(listener);
                    closesocket(listener); listener = INVALID_SOCKET;
                    postLog(hwnd, "Data accept timed out / cancelled");
                    return false;
                }
                s = accept(listener, nullptr, nullptr);
                cancelUnregister(listener);
                closesocket(listener); listener = INVALID_SOCKET;
                if (s == INVALID_SOCKET) { postLog(hwnd, "Data accept failed"); return false; }
            }
        }
        // M-: every data socket (PASV, active accept, proxy) gets the same
        // bounded recv/send timeouts.
        applySocketTimeouts(s);
        if (useTls) {
            tls = new TlsChannel();
            tls->s = s; tls->host = host;
            std::string why;
            if (!tls->handshake(why)) {
                postLog(hwnd, "Data channel TLS failed: " + why);
                // Free the Schannel CredHandle/CtxtHandle acquired by handshake()
                // before disposing the object: TlsChannel has no destructor, so a
                // bare delete would leak one credential + one context per failed
                // data connection (exhausts the SSPI handle table on long sessions).
                tls->reset(); delete tls; tls = nullptr;
                if (s != INVALID_SOCKET) { closesocket(s); s = INVALID_SOCKET; }
                return false;
            }
        }
        // P0: the data socket is now final. Publish it so cancelAllTransfers()
        // can unblock us mid-transfer; close() removes it again before closing.
        cancelRegister(s);
        return true;
    }

    // >0 bytes, 0 = clean EOF, -1 = error/timeout (P1#10).
    int readBytes(char* buf, int n) {
        if (useModeZ) {
            // G-04: the data channel carries a continuous zlib stream; inflate.
            if (!zInit) { memset(&zs, 0, sizeof(zs)); inflateInit(&zs); zInit = true; zIn.resize(65536); }
            zs.next_out = (Bytef*)buf; zs.avail_out = (uInt)n;
            while (zs.avail_out > 0) {
                if (zs.avail_in == 0) {
                    int r = tls ? tls->recvPlain((char*)zIn.data(), (int)zIn.size())
                                : recv(s, (char*)zIn.data(), (int)zIn.size(), 0);
                    if (r <= 0) {
                        // EOF/error: report what we produced so far.
                        return (zs.avail_out == (uInt)n) ? (r < 0 ? -1 : 0) : (int)(n - zs.avail_out);
                    }
                    zs.next_in = zIn.data(); zs.avail_in = (uInt)r;
                }
                int fl = inflate(&zs, Z_NO_FLUSH);
                if (fl == Z_STREAM_END) break;      // stream complete -> EOF next call
                if (fl == Z_OK || fl == Z_BUF_ERROR) {
                    if (fl == Z_BUF_ERROR && zs.avail_in == 0) continue;  // need more input
                    continue;
                }
                return -1;   // corrupt stream
            }
            return (int)(n - zs.avail_out);
        }
        if (tls) return tls->recvPlain(buf, n);
        int r = recv(s, buf, n, 0);
        if (r == 0) return 0;
        if (r == SOCKET_ERROR) return -1;
        return r;
    }
    int writeBytes(const char* buf, int n) {
        if (useModeZ) {
            // G-04: deflate into the zlib stream before sending.
            if (!zInit) { memset(&zs, 0, sizeof(zs)); deflateInit(&zs, Z_DEFAULT_COMPRESSION); zInit = true; zCompress = true; zOut.resize(65536); }
            zs.next_in = (Bytef*)buf; zs.avail_in = (uInt)n;
            while (zs.avail_in > 0) {
                zs.next_out = zOut.data(); zs.avail_out = (uInt)zOut.size();
                int fl = deflate(&zs, Z_NO_FLUSH);
                if (fl != Z_OK) return -1;
                int out = (int)(zOut.size() - zs.avail_out);
                if (out > 0) {
                    if (tls) { if (!tls->sendAll((char*)zOut.data(), (size_t)out)) return -1; }
                    else if (send(s, (char*)zOut.data(), out, 0) == SOCKET_ERROR) return -1;
                }
            }
            return n;
        }
        if (tls) return tls->sendAll(buf, (size_t)n) ? n : -1;
        int off = 0;
        while (off < n) {
            int r = send(s, buf + off, n - off, 0);
            if (r <= 0) return -1;      // P2#39: send() returning 0 must not spin
            off += r;
        }
        return n;
    }
    void close() {
        // G-04: finish the zlib stream (upload side) before closing the socket.
        if (useModeZ && zInit) {
            if (zCompress) {
                int fl;
                do {
                    zs.next_out = zOut.data(); zs.avail_out = (uInt)zOut.size();
                    fl = deflate(&zs, Z_FINISH);
                    int out = (int)(zOut.size() - zs.avail_out);
                    if (out > 0) {
                        if (tls) { if (!tls->sendAll((char*)zOut.data(), (size_t)out)) break; }
                        else if (send(s, (char*)zOut.data(), out, 0) == SOCKET_ERROR) break;
                    }
                } while (fl != Z_STREAM_END);
                deflateEnd(&zs);
            } else {
                inflateEnd(&zs);
            }
            zInit = false;
        }
        // TlsChannel keeps SSPI handles in plain members and has no destructor, so
        // release them explicitly before the object goes away. Otherwise every
        // PROT P data connection (one per transfer) leaks a credential + a context.
        if (tls) { tls->reset(); delete tls; tls = nullptr; }
        // P0: unregister BEFORE closing — cancelAllTransfers() must never
        // shutdown() a handle we have already closed and the OS may have reused.
        cancelUnregister(s);
        if (s != INVALID_SOCKET) { closesocket(s); s = INVALID_SOCKET; }
        if (listener != INVALID_SOCKET) { closesocket(listener); listener = INVALID_SOCKET; }
    }
};

struct Ftp {
    SOCKET ctrl = INVALID_SOCKET;
    std::string host, user, pass; int port = 21; bool connected = false;
    TlsChannel tls;
    bool useTlsProto = false;
    bool isV6 = false;   // G-01: control channel is an IPv6 socket (EPSV/EPRT)
    bool useModeZ = false;   // G-04: MODE Z negotiated (data channel is zlib)
    int typeSent = -1;      // 0=ASCII, 1=binary; -1=needs TYPE synchronization
    // P-03: buffered control-channel reader. recvLine used to read one byte at a
    // time (and on TLS each byte went through DecryptMessage), which wastes
    // bandwidth and CPU on every control command. We now recv in 4 KiB chunks
    // and split lines out of the buffer.
    std::string recvBuf; size_t recvPos = 0;

    // Read one more chunk into the buffer; returns false at EOF/error.
    bool recvFill(){
        if(recvPos >= recvBuf.size()){ recvBuf.clear(); recvPos = 0; }
        if(recvPos == 0){
            char tmp[4096];
            // P0#2: control replies are short and the server waits for the next
            // command after them. Accept the first decrypted byte instead of
            // waiting for a full 4 KiB (which blocked until the 60s timeout).
            int r = tls.active() ? tls.recvPlain(tmp, sizeof(tmp), true) : recv(ctrl, tmp, (int)sizeof(tmp), 0);
            if(r <= 0) return false;
            recvBuf.assign(tmp, (size_t)r);
            recvPos = 0;
        }
        return true;
    }
    std::string recvLine() {
        std::string line;
        for(;;){
            if(recvPos >= recvBuf.size()){
                if(!recvFill()) break;   // EOF/error mid-line: return what we have
            }
            char c = recvBuf[recvPos++];
            if(c == 10) break;
            if(c != 13) line.push_back(c);
        }
        return line;
    }
    bool sendCmd(const std::string& cmd) {
        std::string w = cmd; w.push_back((char)13); w.push_back((char)10);
        if (tls.active()) return tls.sendAll(w.data(), w.size());
        return send(ctrl, w.c_str(), (int)w.size(), 0) != SOCKET_ERROR;
    }
    int readReply() {
        std::string line = recvLine(); int code = -1; bool cont = true;
        while (cont) {
            if (code < 0 && line.size() >= 3 && isdigit((unsigned char)line[0]) &&
                isdigit((unsigned char)line[1]) && isdigit((unsigned char)line[2]))
                code = atoi(line.substr(0, 3).c_str());
            cont = (line.size() >= 4 && line[3] == '-');
            if (cont) line = recvLine();
        }
        return code;
    }
    // M-: like readReply() but returns the FINAL line of a multi-line reply.
    // PASV/EPSV need the 227/229 text, not just the code; reading one line left
    // the remaining lines in recvBuf and desynced every later reply.
    std::string readReplyLine() {
        std::string line = recvLine();
        while (line.size() >= 4 && line[3] == '-') line = recvLine();
        return line;
    }
    bool connect_(HWND hwnd, const std::string& h, int p, const std::string& u, const std::string& pw);
    bool pasv(HWND hwnd, std::string& h, int& p);
    bool syncType(){
        int want=(g_xferMode==1)?0:1;
        if(typeSent==want) return true;
        if(!sendCmd(want==0?"TYPE A":"TYPE I") || readReply()!=200) return false;
        typeSent=want; return true;
    }
    bool retr(HWND hwnd, const std::string& remote, const std::string& local,
              const std::string& name, int taskId = 0, unsigned long long knownSize = 0,
              int existMode = 0, unsigned long long expectedMtime = 0);
    bool stor(HWND hwnd, const std::string& local, const std::string& remote,
              const std::string& name, int taskId = 0, unsigned long long knownRemote = 0,
              int existMode = 0, const std::string& expectedMtimeToken = std::string());
    // T-12: FXP server-to-server transfer. `src` is the already-connected source
    // session (holds the file); `this` is the destination session. The data
    // never touches local disk: src opens PASV, this sends PORT at src's data
    // port, then both issue RETR/STOR over the same server-to-server connection.
    bool fxpPut(HWND hwnd, Ftp& src, const std::string& srcFile, const std::string& dstFile,
                const std::string& name, int taskId = 0, unsigned long long knownSize = 0);
    bool list(HWND hwnd, const std::string& path, std::vector<FileInfo>& out);
    bool cwd(const std::string& path) { sendCmd("CWD " + path); return readReply() == 250; }
    bool mkd(const std::string& path) { sendCmd("MKD " + path); return readReply() == 257; }
    bool dele(const std::string& path) { sendCmd("DELE " + path); return readReply() == 250; }
    bool rename_(const std::string& from, const std::string& to) {
        sendCmd("RNFR " + from); if (readReply() != 350) return false;
        sendCmd("RNTO " + to); return readReply() == 250;
    }
    void abort() {
        // Always release the TLS handles: a failed handshake can leave them live
        // even after the control socket has already been closed.
        tls.reset();
        if (ctrl != INVALID_SOCKET) { closesocket(ctrl); ctrl = INVALID_SOCKET; }
        connected = false;
        recvBuf.clear(); recvPos = 0;   // P-03: drop buffered bytes on disconnect
    }
    // T-08: SIZE returns the remote file's byte count (213 <n>) or -1 on any
    // error / "550 not found". Used to decide whether the upload target already
    // exists and how much the server holds (for resume).
    long long remoteSize(const std::string& path) {
        sendCmd("SIZE " + path);
        std::string line = readReplyLine();
        if (line.size() < 4 || line.compare(0, 3, "213") != 0) {
            // Drain the rest of a multiline reply so the control channel stays in
            // sync even if the server pads the response.
            if (line.size() >= 4 && line[3] == '-') { std::string cont; do { cont = recvLine(); } while (!cont.empty() && (cont.size() < 4 || cont[3] != ' ')); }
            return -1;
        }
        return strtoll(line.c_str() + 4, nullptr, 10);
    }
    // MDTM token used only to detect that a partial remote file changed between
    // attempts. Empty means the server did not provide a usable timestamp.
    std::string remoteMtime(const std::string& path) {
        sendCmd("MDTM " + path);
        std::string line = readReplyLine();
        if (line.size() >= 4 && line.compare(0, 3, "213") == 0) {
            std::string v=line.substr(4);
            while(!v.empty() && (v.front()==' '||v.front()=='\t')) v.erase(v.begin());
            size_t e=v.find_first_of(" \r\n");
            if(e!=std::string::npos) v.resize(e);
            return v;
        }
        return std::string();
    }
    bool quit() { if (ctrl != INVALID_SOCKET) { sendCmd("QUIT"); readReply(); abort(); } return true; }
};

// P1#9: every blocking read/write gets a timeout so a dead or half-open peer can
// never park the single worker thread forever.
static void applySocketTimeouts(SOCKET s, int recvSec, int sendSec) {
    if (s == INVALID_SOCKET) return;
    DWORD tv = (DWORD)(recvSec * 1000);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof(tv));
    tv = (DWORD)(sendSec * 1000);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char*)&tv, sizeof(tv));
    // Detect dead peers even while idle.
    BOOL on = TRUE;
    setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, (const char*)&on, sizeof(on));
}

// G-01: resolve a host into candidate sockaddr_storage entries (IPv6 and IPv4).
// Returns false when the name cannot be resolved at all.
static bool resolveAddr(const std::string& host, int port, std::vector<sockaddr_storage>& out) {
    out.clear();
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) return false;
    for (addrinfo* ai = res; ai; ai = ai->ai_next) {
        sockaddr_storage ss{};
        if (ai->ai_family == AF_INET && ai->ai_addrlen >= (int)sizeof(sockaddr_in)) {
            sockaddr_in* s = (sockaddr_in*)&ss;
            memcpy(s, ai->ai_addr, sizeof(sockaddr_in));
            s->sin_port = htons((u_short)port);
            out.push_back(ss);
        } else if (ai->ai_family == AF_INET6 && ai->ai_addrlen >= (int)sizeof(sockaddr_in6)) {
            sockaddr_in6* s = (sockaddr_in6*)&ss;
            memcpy(s, ai->ai_addr, sizeof(sockaddr_in6));
            s->sin6_port = htons((u_short)port);
            out.push_back(ss);
        }
    }
    freeaddrinfo(res);
    return !out.empty();
}

// G-01: create + connect a socket, trying every resolved address in turn.
// On success returns the socket and sets `familyOut` to the address family used.
static SOCKET openConnectedSocket(const std::string& host, int port, int& familyOut) {
    std::vector<sockaddr_storage> addrs;
    if (!resolveAddr(host, port, addrs)) return INVALID_SOCKET;
    for (size_t i = 0; i < addrs.size(); ++i) {
        int family = addrs[i].ss_family;
        SOCKET s = socket(family, SOCK_STREAM, IPPROTO_TCP);
        if (s == INVALID_SOCKET) continue;
        if (connect(s, (sockaddr*)&addrs[i], sizeof(sockaddr_storage)) == 0) {
            familyOut = family;
            return s;
        }
        closesocket(s);
    }
    return INVALID_SOCKET;
}

bool Ftp::connect_(HWND hwnd, const std::string& h, int p, const std::string& u, const std::string& pw) {
    host = h; port = p; user = u; pass = pw;
    recvBuf.clear(); recvPos = 0;   // P-03: start a fresh control buffer
    tls.reset();
    useTlsProto = (g_proto == "FTPS" || g_proto == "FTPES");
    const char* pv[4] = {"", "SOCKS4", "SOCKS5", "HTTP"};
    if (g_socksVer > 0 && !proxyExcluded(host))
        postLog(hwnd, std::string("Dialing via ") + pv[g_socksVer] + " proxy " + g_socksAddr + ":" + std::to_string(g_socksPort));
    postLog(hwnd, "Connecting to " + host + ":" + std::to_string(port));
    if (g_socksVer > 0 && !proxyExcluded(host)) {
        std::string why;
        SOCKET ps = socksConnect(host, port, why);
        if (ps == INVALID_SOCKET) { postLog(hwnd, "Proxy: " + why); return false; }
        ctrl = ps;
        // G-01: a SOCKS hop is itself an IPv4 tunnel; keep isV6 false.
        isV6 = false;
    } else {
        // G-01: resolve AF_UNSPEC and try every address (IPv6 then IPv4).
        int family = AF_INET;
        SOCKET s = openConnectedSocket(host, port, family);
        if (s == INVALID_SOCKET) {
            { char eb[128]; sprintf(eb,"connect failed (WSA %d)",WSAGetLastError()); postLog(hwnd,eb); }
            return false;
        }
        ctrl = s;
        isV6 = (family == AF_INET6);
        if (isV6) postLog(hwnd, "IPv6 control channel established");
    }
    // P1#9: give the control socket a receive/send timeout so a silent or dead
    // peer cannot park the worker thread forever inside connect_/readReply.
    applySocketTimeouts(ctrl);
    if (g_proto == "FTPS") {
        tls.s = ctrl; tls.host = host;
        std::string why;
        if (!tls.handshake(why)) { postLog(hwnd, "TLS: " + why); abort(); return false; }
        postLog(hwnd, "Implicit TLS established (FTPS 990)");
    }
    int r = readReply();
    if (r != 220) {
        postLog(hwnd, std::string("Bad greeting (") + std::to_string(r) + ")" +
            (tls.active() ? " [TLS up, reply unreadable]" : " [plain]"));
        abort(); return false;
    }
    if (g_proto == "FTPS") {
        // M-: implicit TLS needs the RFC 4217 data-channel negotiation too.
        // Without PBSZ 0 / PROT P every data connection tried to negotiate TLS
        // on a plaintext socket and failed.
        sendCmd("PBSZ 0"); r = readReply();
        if (r != 200) { postLog(hwnd, "Implicit TLS PBSZ refused (" + std::to_string(r) + ")"); abort(); return false; }
        sendCmd("PROT P"); r = readReply();
        if (r != 200) { postLog(hwnd, "Implicit TLS PROT refused (" + std::to_string(r) + ")"); abort(); return false; }
    }
    if (g_proto == "FTPES") {
        sendCmd("AUTH TLS"); r = readReply();
        if (r != 234 && r != 334) { postLog(hwnd, "Server refused AUTH TLS (" + std::to_string(r) + ")"); abort(); return false; }
        tls.s = ctrl; tls.host = host;
        std::string why;
        if (!tls.handshake(why)) { postLog(hwnd, "TLS: " + why); abort(); return false; }
        dbgLine("FTPS-ES", "handshake done, entering PBSZ");
        sendCmd("PBSZ 0"); r = readReply();
        dbgLine("FTPS-ES", std::string("PBSZ reply=") + std::to_string(r));
        sendCmd("PROT P"); r = readReply();
        dbgLine("FTPS-ES", std::string("PROT reply=") + std::to_string(r));
        postLog(hwnd, "Explicit TLS established (FTPES) hdr=" + std::to_string(tls.streamSizes.cbHeader) +
                      " max=" + std::to_string(tls.streamSizes.cbMaximumMessage));
    }
    sendCmd("USER " + user); r = readReply();
    dbgLine("FTP-LOGIN", "USER sent, reply=" + std::to_string(r) + " user_len=" + std::to_string(user.size()));
    if (r == 331) { sendCmd("PASS " + pass); r = readReply(); }
    dbgLine("FTP-LOGIN", "after PASS, reply=" + std::to_string(r) + " pass_len=" + std::to_string(pass.size()));
    if (r != 230) { postLog(hwnd, "Login failed, code " + std::to_string(r)); abort(); return false; }
    typeSent=-1;
    sendCmd(g_xferMode == 1 ? "TYPE A" : "TYPE I"); readReply();
    typeSent=(g_xferMode==1)?0:1;
    // G-04: negotiate MODE Z for binary transfers. The server replies 200 when
    // it supports deflate compression on the data channel.
    useModeZ = false;
    if (g_modeZ && g_xferMode == 0) {
        sendCmd("MODE Z");
        if (readReply() == 200) { useModeZ = true; postLog(hwnd, "MODE Z compression enabled"); }
    }
    // T-10: keep-alive thread pings NOOP while the session is idle.
    connected = true;
    postLog(hwnd, "Logged in as " + user + " (" + g_proto + ")");
    return true;
}

bool Ftp::pasv(HWND hwnd, std::string& h, int& p) {
    // G-01: EPSV first (RFC 2428). IPv6 control channels cannot use PORT/PASV,
    // and EPSV also sidesteps NAT/route-mismatch problems on IPv4.
    if (sendCmd("EPSV")) {
        std::string line = readReplyLine();
        if (line.size() >= 3 && line.compare(0, 3, "229") == 0) {
            // 229 Entering Extended Passive Mode (|||port|)
            size_t a = line.find('('), b = line.find(')');
            std::string inner = (a != std::string::npos && b != std::string::npos && b > a)
                                ? line.substr(a + 1, b - a - 1) : line;
            // RFC 2428: the first character in the parentheses is the
            // delimiter; fields are protocol|address|port. Example:
            // (|||6446|) or (|1|192.0.2.1|6446|).
            if(inner.size()>=5){
                char delim=inner[0];
                size_t f1=inner.find(delim,1), f2=(f1==std::string::npos?std::string::npos:inner.find(delim,f1+1));
                size_t f3=(f2==std::string::npos?std::string::npos:inner.find(delim,f2+1));
                if(f2!=std::string::npos && f3!=std::string::npos){
                    std::string ps=inner.substr(f2+1,f3-f2-1);
                    if(!ps.empty() && ps.find_first_not_of("0123456789")==std::string::npos){
                        long pv=atol(ps.c_str());
                        if(pv>0 && pv<=65535){
                            h=host;
                            if(h.size()>=2 && h.front()=='[' && h.back()==']') h=h.substr(1,h.size()-2);
                            p=(int)pv; return true;
                        }
                    }
                }
            }
        }
        // Some servers reject EPSV with 500/501; fall through to PASV for IPv4.
        if (isV6) { postLog(hwnd, "EPSV refused on IPv6 control channel"); return false; }
    }
    if (!sendCmd("PASV")) return false;
    // P2#40: a multi-line reply would desync the parser; read a full reply.
    std::string line = readReplyLine();
    if (line.size() < 3 || line.compare(0, 3, "227") != 0) {
        // Some servers answer 227 without parentheses; fall back to any digit run.
        if (line.find('(') == std::string::npos) return false;
    }
    auto a = line.find('('), b = line.find(')');
    if (a == std::string::npos || b == std::string::npos || b < a) return false;
    // P1#8: read UNSIGNED components and range-check each one. The old code parsed
    // signed ints and sprintf'd them into a 32-byte buffer, so a hostile server
    // could overflow the stack with values like INT_MIN.
    unsigned v[6] = {0, 0, 0, 0, 0, 0};
    int got = sscanf(line.substr(a + 1, b - a - 1).c_str(), "%u,%u,%u,%u,%u,%u",
                     &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]);
    if (got != 6) return false;
    for (int i = 0; i < 4; ++i) if (v[i] > 255) return false;
    if (v[4] > 255 || v[5] > 255) return false;
    int port = (int)((v[4] << 8) | v[5]);
    if (port <= 0 || port > 65535) return false;
    // A server behind NAT may report 0.0.0.0; use the control peer then.
    if (v[0] == 0 && v[1] == 0 && v[2] == 0 && v[3] == 0) h = host;
    else {
        char hb[24];
        sprintf(hb, "%u.%u.%u.%u", v[0], v[1], v[2], v[3]);   // bounded by the checks above
        h = hb;
    }
    p = port;
    return true;
}

// Prepare both halves of the data path and run the transfer command.
struct DataOpen {
    DataChan dc;
    bool ok = false;

    // Handle one data connection. The transfer command goes out BEFORE the
    // data-channel TLS handshake: servers commonly accept() the passive data
    // socket only once the command arrives, so handshaking first deadlocks
    // (client waits for ServerHello, server waits for the command). Reading the
    // 150 reply before the handshake deadlocks the other kind of server — the
    // ones that finish the handshake and only then answer — so the handshake
    // sits between the command and the reply.
    bool begin(Ftp& f, HWND hwnd, const std::string& cmd, bool active) {
        dc.activeMode = active;
        dc.useTls = f.useTlsProto;
        dc.useModeZ = f.useModeZ;   // G-04: mirror the negotiated MODE Z state
        if (!active) {
            std::string h; int p = 0;
            if (!f.pasv(hwnd, h, p)) { postLog(hwnd, "PASV failed"); return false; }
            if (!dc.prepare(hwnd, f.ctrl, h, p)) return false;
        } else {
            if (!dc.prepare(hwnd, f.ctrl, f.host, 0)) return false;
            // Active mode: send PORT first and expect a 200, then the server
            // connects back after the transfer command.
            if (!dc.activePortCmd.empty()) {
                if (!f.sendCmd(dc.activePortCmd)) { dc.close(); return false; }
                int pr = f.readReply();
                if (pr != 200) {
                    dc.close();
                    postLog(hwnd, "PORT refused (" + std::to_string(pr) + ")");
                    return false;
                }
            }
        }
        if (!f.sendCmd(cmd)) { dc.close(); return false; }
        if (!dc.finalize(hwnd)) { dc.close(); return false; }
        int r = f.readReply();
        if (r != 150 && r != 125) {
            dc.close();
            postLog(hwnd, "Transfer refused (" + std::to_string(r) + ")");
            return false;
        }
        ok = true;
        return true;
    }
};

bool Ftp::retr(HWND hwnd, const std::string& remote, const std::string& local,
               const std::string& name, int taskId, unsigned long long knownSize,
               int existMode, unsigned long long expectedMtime) {
    if(!syncType()){ postLog(hwnd,"Failed to synchronize FTP transfer type"); return false; }
    unsigned long long again = 0;
    if(existMode==XFER_EXIST_RESUME || (existMode==XFER_EXIST_DEFAULT && g_resume && !useModeZ)) {
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        if (GetFileAttributesExW(utf8ToWide(local).c_str(), GetFileExInfoStandard, &fa)) {
            unsigned long long sz = ((unsigned long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
            if (sz > 0 && (knownSize == 0 || sz < knownSize)) again = sz;
        }
    }
    unsigned long long tsize = knownSize;
    long long rs=remoteSize(remote);
    if(rs>=0){
        tsize=(unsigned long long)rs;
        if(again>0 && (unsigned long long)rs<=again) again=0;
    } else if(again>0){
        postLog(hwnd,"Cannot verify remote size; restarting download from scratch");
        again=0;
    }
    if(again>0){
        std::string mt=remoteMtime(remote);
        if(mt.empty()){
            postLog(hwnd,"Cannot verify remote modification time; restarting download from scratch");
            again=0;
        } else if(!expectedMtime){
            // Size alone is not a stable identity. Without a LIST/MDTM baseline
            // for the interrupted remote file, appending could join two
            // different versions. Restart rather than risk corruption.
            postLog(hwnd,"No remote modification-time baseline; restarting download from scratch");
            again=0;
        } else {
            // MDTM is UTC. LIST timestamps without a timezone are parsed as
            // local time by dateStrToFileTime(); compare after converting the
            // UTC MDTM value back to local time at one-minute granularity.
            SYSTEMTIME st{}; FILETIME remoteFt{},localFt{};
            if(mt.size()>=14 && sscanf(mt.c_str(),"%4hu%2hu%2hu%2hu%2hu%2hu",
                &st.wYear,&st.wMonth,&st.wDay,&st.wHour,&st.wMinute,&st.wSecond)==6 &&
                SystemTimeToFileTime(&st,&remoteFt) &&
                FileTimeToLocalFileTime(&remoteFt,&localFt)){
                unsigned long long mv=((unsigned long long)localFt.dwHighDateTime<<32)|localFt.dwLowDateTime;
                const unsigned long long minute=600000000ULL;
                if(mv/minute != expectedMtime/minute){
                    postLog(hwnd,"Remote file changed; refusing to append to a stale partial file");
                    return false;
                }
            } else {
                postLog(hwnd,"Cannot validate remote MDTM; restarting download from scratch");
                again=0;
            }
        }
    }

    DataOpen d;
    std::string cmd = "RETR " + remote;
    if (again) {
        sendCmd("REST " + std::to_string(again));
        int rc = readReply();
        if (rc != 350) {
            postLog(hwnd, "REST refused (" + std::to_string(rc) + ") — resuming disabled, re-downloading from scratch");
            again = 0;
        }
    }
    if (!d.begin(*this, hwnd, cmd, !g_pasvMode)) { setXferErr(S_R_REMOTEOPEN, remote); return false; }
    // M-: ANSI fopen cannot open Chinese/non-ASCII paths; use the W API.
    FILE* fp = _wfopen(utf8ToWide(local).c_str(), again ? L"ab" : L"wb");
    if (!fp) { d.dc.close(); postLog(hwnd, "Cannot write " + local); setXferErr(localDirWritable(local)?S_R_LOCALCREATE:S_R_LOCALNOWRITE); return false; }
    char buf[65536];
    unsigned long long done = again, fileBytes = 0;
    DWORD t0 = GetTickCount(), lastPost = 0;
    bool ascii = (g_xferMode == 1);
    // M-: carry a trailing CR across 64 KiB chunk boundaries. The old code
    // treated each chunk independently and split a CRLF at the boundary into
    // two LF bytes.
    bool asciiCR = false;
    int n;
    bool recvFailed = false;
    bool cancelled = false;
    LONG csnap = cancelSnapshot();   // P0: abort if the user disconnects mid-transfer
    for (;;) {
        if (cancelPending(csnap)) { cancelled = true; break; }
        n = d.dc.readBytes(buf, sizeof(buf));
        if (n == 0) break;                       // end of file
        if (n < 0) { recvFailed = true; break; } // timeout / reset
        if (ascii) {
            std::string conv; conv.reserve(n + 1);
            for (int i = 0; i < n; ++i) {
                char c = buf[i];
                if (asciiCR) { asciiCR = false; if (c == '\n') continue; }  // paired LF
                if (c == '\r') { conv.push_back('\n'); asciiCR = true; }
                else conv.push_back(c);
            }
            if (fwrite(conv.data(), 1, conv.size(), fp) != conv.size()) {
            fclose(fp); d.dc.close(); readReply();
            postLog(hwnd, "Write failed for " + local);
            setXferErr(S_R_LOCALWRITE);
            return false;
        }
        } else {
            // P1#11: a short write means the disk is full or the file is locked.
            if (fwrite(buf, 1, n, fp) != (size_t)n) {
                fclose(fp); d.dc.close(); readReply();
                postLog(hwnd, "Write failed for " + local + " (disk full or access denied?)");
                setXferErr(S_R_LOCALWRITE);
                return false;
            }
        }
        done += n; fileBytes += n;
        rateLimitThrottle((unsigned long long)n);   // I-14: aggregate KB/s cap
        DWORD now = GetTickCount();
        if (now - lastPost >= 100) {
            lastPost = now;
            double sec = (now - t0) / 1000.0;
            double kb = sec > 0.01 ? fileBytes / 1024.0 / sec : 0.0;
            postProg(hwnd, taskId, done, tsize, kb);
        }
    }
    // P1#10: recvFailed is set only when a read actually errored.
    int writeErr=ferror(fp);
    if(fclose(fp)!=0) writeErr=1;
    d.dc.close();
    if (cancelled) {
        // P0: drop the control channel. A queued completion reply (426/451) must
        // not be left in the buffer, or the next transfer reusing this pooled
        // connection would read it as the answer to its own command.
        abort();
        postLog(hwnd, "Download of " + name + " cancelled");
        setXferErr(S_R_CANCELLED);
        return false;
    }
    // P1#12: the final reply is 226 on success; 426/451/550/552 all mean failure.
    int fin = readReply();
    if (recvFailed || writeErr || (fin != 226 && fin != 250)) {
        char eb[96];
        sprintf(eb, " [recv=%d write=%d final=%d]", recvFailed, writeErr, fin);
        postLog(hwnd, "Download of " + name + " did not complete" + eb);
        setXferErr(recvFailed?S_R_REMOTEREAD:(writeErr?S_R_LOCALWRITE:S_R_FAILED), eb);
        return false;
    }
    if(!ascii && tsize && done!=tsize){
        postLog(hwnd,"Download of "+name+" size mismatch: expected "+std::to_string(tsize)+", got "+std::to_string(done));
        setXferErr(S_R_SIZEMISMATCH, std::to_string(done)+"/"+std::to_string(tsize));
        return false;
    }
    if (g_preserveTs) {
        // T-10: MDTM gives UTC; apply it to the local file.
        sendCmd("MDTM " + remote);
        std::string line = readReplyLine();
        if (line.size() >= 18 && line.compare(0, 3, "213") == 0) {
            SYSTEMTIME utc{};
            sscanf(line.c_str() + 4, "%4hu%2hu%2hu%2hu%2hu%2hu",
                   &utc.wYear, &utc.wMonth, &utc.wDay, &utc.wHour, &utc.wMinute, &utc.wSecond);
            FILETIME ft{};
            if (SystemTimeToFileTime(&utc, &ft)) {
                HANDLE hf = CreateFileW(utf8ToWide(local).c_str(), FILE_WRITE_ATTRIBUTES,
                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
                if (hf != INVALID_HANDLE_VALUE) { SetFileTime(hf, nullptr, nullptr, &ft); CloseHandle(hf); }
            }
        }
    }
    double secs = (GetTickCount() - t0) / 1000.0;
    char sp[64]; if (secs > 0.01) sprintf(sp, " at %.1f KB/s", fileBytes / 1024.0 / secs); else sp[0] = 0;
    postLog(hwnd, "Downloaded " + name + " (" + fmtSize(fileBytes) + ")" + sp);
    {   // P-10: free the heap pair if the post fails (window being destroyed).
        std::pair<std::string, unsigned long long>* px =
            new std::pair<std::string, unsigned long long>(name, fileBytes);
        if (!PostMessage(hwnd, WM_APP_XFER, 0, (LPARAM)px)) delete px;
    }
    return true;
}

bool Ftp::stor(HWND hwnd, const std::string& local, const std::string& remote,
               const std::string& name, int taskId, unsigned long long knownRemote,
               int existMode, const std::string& expectedMtimeToken) {
    // M-: ANSI fopen cannot open Chinese/non-ASCII paths; use the W API.
    FILE* fp = _wfopen(utf8ToWide(local).c_str(), L"rb");
    if (!fp) { postLog(hwnd, "Cannot read " + local); setXferErr(S_R_NOSRC); return false; }
    if(!syncType()){ postLog(hwnd,"Failed to synchronize FTP transfer type"); setXferErr(S_R_FAILED); fclose(fp); return false; }
    // P2#27: ftell is 32-bit here, so a >2 GB file returned -1 and the progress
    // denominator became 18446744073709551615. Use the 64-bit CRT variants.
    _fseeki64(fp, 0, SEEK_END);
    __int64 fsz64 = _ftelli64(fp);
    if (fsz64 < 0) fsz64 = 0;
    unsigned long long fsz = (unsigned long long)fsz64;
    unsigned long long again = 0;
    if((existMode==XFER_EXIST_RESUME || (existMode==XFER_EXIST_DEFAULT && g_resume)) &&
       knownRemote > 0 && knownRemote < fsz && !useModeZ){  // G-04: no resume on MODE Z
        std::string mt=remoteMtime(remote);
        if(!mt.empty() && !expectedMtimeToken.empty() && mt==expectedMtimeToken)
            again=knownRemote;
        else
            postLog(hwnd,"Cannot verify unchanged remote upload target; restarting from scratch");
    }
    _fseeki64(fp, (__int64)again, SEEK_SET);

    DataOpen d;
    std::string cmd;
    if (again) {
        sendCmd("REST " + std::to_string(again));
        int rc = readReply();
        if (rc != 350) {
            postLog(hwnd, "REST refused (" + std::to_string(rc) + ") — resuming disabled, re-uploading from scratch");
            again = 0;
            _fseeki64(fp, 0, SEEK_SET);
            cmd = std::string("STOR ") + remote;
        } else {
            cmd = std::string("APPE ") + remote;
        }
    } else {
        cmd = std::string("STOR ") + remote;
    }
    if (!d.begin(*this, hwnd, cmd, !g_pasvMode)) { fclose(fp); setXferErr(S_R_REMOTEOPEN, remote); return false; }
    char buf[65536];
    unsigned long long done = again, uploadBytes = 0;
    DWORD t0 = GetTickCount(), lastPost = 0;
    bool ascii = (g_xferMode == 1);
    bool asciiCR = false;   // M-: carry CR across chunk boundary on upload too
    size_t n;
    bool cancelled = false;
    LONG csnap = cancelSnapshot();   // P0: abort if the user disconnects mid-transfer
    while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) {
        if (cancelPending(csnap)) { cancelled = true; break; }
        std::string payload; const char* p = buf; int len = (int)n;
        if (ascii) {
            payload.reserve(n * 2);
            for (size_t i = 0; i < n; ++i) {
                char c = buf[i];
                if (c == '\n' && !asciiCR) payload.push_back('\r');
                payload.push_back(c);
                asciiCR = (c == '\r');
            }
            p = payload.data(); len = (int)payload.size();
        }
        if (d.dc.writeBytes(p, len) < 0) {
            fclose(fp); d.dc.close();
            if (cancelPending(csnap)) abort();   // cancelled: don't reuse a desynced control channel
            setXferErr(S_R_REMOTEWRITE, remote);
            return false;
        }
        done += n; uploadBytes += n;
        rateLimitThrottle((unsigned long long)n);   // I-14: aggregate KB/s cap
        DWORD now = GetTickCount();
        if (now - lastPost >= 100) {
            lastPost = now;
            double sec = (now - t0) / 1000.0;
            double kb = sec > 0.01 ? uploadBytes / 1024.0 / sec : 0.0;
            postProg(hwnd, taskId, done, fsz, kb);
        }
    }
    // P1: a local read error makes fread return 0 and the loop exit cleanly, so
    // without this check a truncated upload would be reported as success if the
    // server still answers 226.
    if (ferror(fp)) {
        fclose(fp); d.dc.close(); abort();
        postLog(hwnd, "Upload of " + name + " aborted: local file read error");
        setXferErr(S_R_NOSRC);
        return false;
    }
    fclose(fp); d.dc.close();
    if (cancelled) {
        // P0: see retr() — abort so no stale completion reply survives on the
        // pooled control connection.
        abort();
        postLog(hwnd, "Upload of " + name + " cancelled");
        setXferErr(S_R_CANCELLED);
        return false;
    }
    int fin = readReply();
    if (fin != 226 && fin != 250) {
        postLog(hwnd, "Upload of " + name + " was rejected by the server (" + std::to_string(fin) + ")");
        setXferErr(S_R_FAILED, std::to_string(fin));
        return false;
    }
    if(!ascii){
        long long finalSize=remoteSize(remote);
        unsigned long long expected=again+uploadBytes;
        if(finalSize>=0 && (unsigned long long)finalSize!=expected){
            postLog(hwnd,"Upload of "+name+" size mismatch: expected "+std::to_string(expected)+", server has "+std::to_string(finalSize));
            setXferErr(S_R_SIZEMISMATCH, std::to_string(expected)+"/"+std::to_string(finalSize));
            return false;
        }
    }
    double secs = (GetTickCount() - t0) / 1000.0;
    char sp[64]; if (secs > 0.01) sprintf(sp, " at %.1f KB/s", uploadBytes / 1024.0 / secs); else sp[0] = 0;
    postLog(hwnd, "Uploaded " + name + " (" + fmtSize(uploadBytes) + ")" + sp);
    PostMessage(hwnd, WM_APP_XFER, 0, (LPARAM)new std::pair<std::string, unsigned long long>(name, uploadBytes));
    return true;
}

// T-12: FXP server-to-server transfer. The source session opens PASV, the
// destination session sends PORT at the source data port, then both issue
// RETR/STOR over the same data connection. The file bytes flow directly from
// the source server to the destination server; they never pass through the
// client. This is the FTP "server-to-server transfer" (FXP) feature.
bool Ftp::fxpPut(HWND hwnd, Ftp& src, const std::string& srcFile, const std::string& dstFile,
                 const std::string& name, int taskId, unsigned long long knownSize) {
    (void)knownSize;
    // 1) Source opens PASV and reports the data endpoint (host, port).
    std::string dh; int dp = 0;
    if (!src.pasv(hwnd, dh, dp)) { dbgLine("fxpPut","source PASV failed"); postLog(hwnd, "FXP: source PASV failed"); return false; }
    dbgLine("fxpPut", std::string("PASV ")+dh+":"+std::to_string(dp));
    // 2) Destination sends PORT at that endpoint so its server connects to the
    //    source data port (server-to-server).
    // G-01: if the source data endpoint is IPv6 (EPSV), send EPRT; else PORT.
    char portcmd[160];
    bool srcV6 = false;
    {   addrinfo ah{}, *ar = nullptr;
        ah.ai_family = AF_UNSPEC; ah.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(dh.c_str(), nullptr, &ah, &ar) == 0 && ar) {
            if (ar->ai_family == AF_INET6) srcV6 = true;
            freeaddrinfo(ar);
        }
    }
    if (srcV6) {
        sprintf(portcmd, "EPRT |2|%s|%d|", dh.c_str(), dp);
    } else {
        unsigned ip[4] = {0, 0, 0, 0};
        if (sscanf(dh.c_str(), "%u.%u.%u.%u", &ip[0], &ip[1], &ip[2], &ip[3]) != 4) {
            postLog(hwnd, "FXP: bad source data address " + dh); return false;
        }
        sprintf(portcmd, "PORT %u,%u,%u,%u,%d,%d", ip[0], ip[1], ip[2], ip[3], dp >> 8, dp & 0xFF);
    }
    if (!sendCmd(portcmd)) { postLog(hwnd, "FXP: PORT failed"); return false; }
    int pr = readReply();
    if (pr != 200) { postLog(hwnd, "FXP: destination PORT refused (" + std::to_string(pr) + ")"); return false; }
    // 3) Destination STOR (opens the data connection toward the source) first.
    if (!sendCmd("STOR " + dstFile)) { postLog(hwnd, "FXP: STOR failed"); return false; }
    int sr = readReply();
    if (sr != 150 && sr != 125) {
        postLog(hwnd, "FXP: destination STOR refused (" + std::to_string(sr) + ")");
        // The source RETR was never sent, so no source reply to drain.
        return false;
    }
    // 4) Source RETR (the source server sends the file over the same connection).
    if (!src.sendCmd("RETR " + srcFile)) { postLog(hwnd, "FXP: RETR failed"); return false; }
    int rr = src.readReply();
    if (rr != 150 && rr != 125) {
        postLog(hwnd, "FXP: source RETR refused (" + std::to_string(rr) + ")");
        // Drain the destination STOR completion so the destination is not left
        // waiting on an unfinished transfer.
        int dFin0 = readReply();
        postLog(hwnd, "FXP: destination STOR completed (" + std::to_string(dFin0) + ") after source refused");
        return false;
    }
    // 5) Data flows server-to-server; wait for both final replies.
    int dFin = readReply();       // destination STOR completion (226)
    int sFin = src.readReply();   // source RETR completion (226)
    bool ok = (dFin == 226 || dFin == 250) && (sFin == 226 || sFin == 250);
    if (!ok) {
        char eb[96];
        sprintf(eb, "[dst=%d src=%d]", dFin, sFin);
        postLog(hwnd, "FXP transfer of " + name + " did not complete" + eb);
        return false;
    }
    postLog(hwnd, "FXP transferred " + name + " (server to server)");
    PostMessage(hwnd, WM_APP_XFER, 0, (LPARAM)new std::pair<std::string, unsigned long long>(name, 0));
    return true;
}

bool Ftp::list(HWND hwnd, const std::string& path, std::vector<FileInfo>& out) {
    DataOpen d;
    std::string cmd = "LIST";
    if (!path.empty() && path != "/") cmd += " " + path;
    if (!d.begin(*this, hwnd, cmd, !g_pasvMode)) return false;
    out.clear();
    // P-04: parse each completed \r\n line as it arrives instead of buffering the
    // whole reply (and then copying it again). A 200k-file listing previously
    // held ~120 MB of temporary strings; this keeps only the in-flight half-line.
    // The 64 MB cap stays as a hostile-server guard.
    const size_t kListCap = 64u * 1024 * 1024;
    std::string acc; char buf[4096]; int n;
    bool recvFailed = false;
    auto decodeLine = [&](std::string line)->std::string{
        if (g_remoteEnc == 1 || g_remoteEnc == 2) {
            int cp = (g_remoteEnc == 1) ? 936 : 932;
            int wn = MultiByteToWideChar(cp, 0, line.c_str(), (int)line.size(), nullptr, 0);
            if (wn > 0) {
                std::wstring w(wn, L'\0');
                MultiByteToWideChar(cp, 0, line.c_str(), (int)line.size(), &w[0], wn);
                return wideToUtf8(w);
            }
        }
        return line;
    };
    auto flushLines = [&](const std::string& blob){
        size_t s = 0;
        while (s < blob.size()) {
            size_t e = blob.find('\n', s); if (e == std::string::npos) e = blob.size();
            std::string line = blob.substr(s, e - s);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) {
                FileInfo fi; parseListLine(decodeLine(line), fi);
                if (!fi.name.empty() && fi.name != "." && fi.name != "..") out.push_back(fi);
            }
            if (e == blob.size()) { s = blob.size(); break; }
            s = e + 1;
        }
    };
    for (;;) {
        n = d.dc.readBytes(buf, sizeof(buf));
        if (n == 0) break;                 // clean end of listing
        if (n < 0) { recvFailed = true; char eb[80]; sprintf(eb,"data recv error wsa=%d",WSAGetLastError()); postLog(hwnd,eb); break; }
        acc.append(buf, n);
        if (acc.size() > kListCap) {
            recvFailed = true;
            postLog(hwnd, "LIST aborted: reply exceeds 64 MB");
            break;
        }
        // Parse every complete line now; keep only a trailing partial line.
        size_t lastNl = acc.find_last_of('\n');
        if (lastNl != std::string::npos) {
            std::string complete = acc.substr(0, lastNl + 1);
            acc.erase(0, lastNl + 1);
            flushLines(complete);
        }
    }
    d.dc.close();
    // P1#12: 226/250 confirm the listing completed.
    int fin = readReply();
    if (recvFailed || (fin != 226 && fin != 250)) {
        char eb[96]; sprintf(eb, " (recvFail=%d final=%d acc=%zu) probe", (int)recvFailed, fin, acc.size());
        postLog(hwnd, "LIST did not complete" + std::string(eb));
        return false;
    }
    // T-07: decode a possible trailing partial line (charset re-encode).
    if (!acc.empty()) {
        std::string line = acc;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) {
            FileInfo fi; parseListLine(decodeLine(line), fi);
            if (!fi.name.empty() && fi.name != "." && fi.name != "..") out.push_back(fi);
        }
    }
    if (!g_showHidden) {
        std::vector<FileInfo> vis;
        for (auto& f : out) if (f.name.empty() || f.name[0] != '.') vis.push_back(f);
        out.swap(vis);
    }
    return true;
}
