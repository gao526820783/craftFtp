// ---- Real proxy layer (SOCKS4 / 4a / 5 / HTTP CONNECT). Used by every
// outbound connection (FTP control + data, SFTP/SSH) when g_socksVer != 0 and
// the target host is not in the proxy-exclusion list. ----
// T-11: match a target host against the comma/semicolon-separated exclusion
// list (g_socksExclude). Supports exact host, suffix ".example.com", and a
// bare "*" (exclude everything). Empty list / empty host -> not excluded.
static bool proxyExcluded(const std::string& host){
    if(host.empty() || g_socksExclude.empty()) return false;
    std::string h = host; std::transform(h.begin(),h.end(),h.begin(),::tolower);
    std::string list = g_socksExclude; std::transform(list.begin(),list.end(),list.begin(),::tolower);
    const char* delim = ",;";
    size_t pos = 0;
    while(pos < list.size()){
        size_t end = list.find_first_of(delim,pos);
        if(end == std::string::npos) end = list.size();
        std::string pat = list.substr(pos,end-pos);
        while(!pat.empty() && (pat.front()==' '||pat.front()=='\t')) pat.erase(pat.begin());
        while(!pat.empty() && (pat.back()==' '||pat.back()=='\t')) pat.pop_back();
        if(!pat.empty()){
            if(pat=="*") return true;
            if(pat[0]=='.'){ // suffix match ".example.com" -> h ends with it or h == pat[1:]
                if(h==pat.substr(1) || (h.size()>pat.size() && h.compare(h.size()-pat.size(),pat.size(),pat)==0)) return true;
            } else {
                if(h==pat) return true;
            }
        }
        pos = (end==std::string::npos)? list.size() : end+1;
    }
    return false;
}
// Base64 encode (RFC 4648) for the HTTP proxy "Proxy-Authorization: Basic" header.
static std::string socksB64(const std::string& in){
    static const char* t="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string r; int v=0,b=-6;
    for(size_t i=0;i<in.size();i++){ v=(v<<8)|(unsigned char)in[i]; b+=8;
        while(b>=0){ r+=t[(v>>b)&63]; b-=6; } }
    if(b>-6) r+=t[((v<<8)>>(b+8))&63];
    while(r.size()%4) r+='=';
    return r;
}
// HTTP/1.1 CONNECT tunnel through an HTTP proxy. Returns a connected socket
// (tunnel to dstHost:dstPort) or INVALID_SOCKET with reason in why.
static SOCKET socksDialProxy(std::string& why);   // defined below (T-11)
static SOCKET httpConnect(const std::string& dstHost,int dstPort,std::string& why){
    SOCKET s = socksDialProxy(why);
    if(s==INVALID_SOCKET) return INVALID_SOCKET;
    auto fail=[&](const std::string& m){ why=m; closesocket(s); return INVALID_SOCKET; };
    std::string authority=dstHost;
    if(authority.find(':')!=std::string::npos && authority.front()!='[') authority="["+authority+"]";
    std::string req = "CONNECT " + authority + ":" + std::to_string(dstPort) + " HTTP/1.1\r\n"
                      "Host: " + authority + ":" + std::to_string(dstPort) + "\r\n";
    if(!g_socksUser.empty() || !g_socksPass.empty())
        req += "Proxy-Authorization: Basic " + socksB64(g_socksUser + ":" + g_socksPass) + "\r\n";
    req += "\r\n";
    if(send(s,req.c_str(),(int)req.size(),0)==SOCKET_ERROR) return fail("http proxy send");
    // Read the status line (and a bounded chunk of headers) until CRLFCRLF.
    // M-: read in chunks instead of one byte at a time with an O(n) find per byte.
    // Read exactly through CRLFCRLF one byte at a time. This handshake is tiny,
    // and it guarantees we never consume the first FTP/SSH/TLS bytes that may
    // already be coalesced with the proxy response.
    std::string resp; int guard=0;
    while(resp.size()<65536){
        char c=0; int n=recv(s,&c,1,0);
        if(n<=0) return fail("http proxy closed during handshake");
        resp.push_back(c); ++guard;
        if(resp.size()>=4 && resp.compare(resp.size()-4,4,"\r\n\r\n")==0) break;
    }
    if(resp.size()<4 || resp.compare(resp.size()-4,4,"\r\n\r\n")!=0)
        return fail("http proxy header too large");
    // Parse "HTTP/1.x <code> <reason>"
    if(resp.size()<12) return fail("http proxy short response");
    int code=0;
    if(sscanf(resp.c_str(),"HTTP/%*d.%*d %d",&code)!=1) return fail("http proxy bad status line");
    if(code!=200) return fail("http proxy CONNECT refused (HTTP "+std::to_string(code)+")");
    return s;
}
// Resolve a hostname to a dotted IPv4 string. Returns "" on failure.
static std::string socksResolve(const std::string& host){
    // dotted quad -> pass straight through
    in_addr a{}; if(inet_pton(AF_INET,host.c_str(),&a)==1) return host;
    hostent* he=gethostbyname(host.c_str());
    if(!he||!he->h_addr_list[0]) return "";
    unsigned char* ip=(unsigned char*)he->h_addr_list[0];
    char b[32]; sprintf(b,"%u.%u.%u.%u",ip[0],ip[1],ip[2],ip[3]); return b;
}
// Dial the proxy itself (direct TCP to g_socksAddr:g_socksPort).
// G-01: supports an IPv6 proxy server address via getaddrinfo(AF_UNSPEC).
static SOCKET socksDialProxy(std::string& why){
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    if (getaddrinfo(g_socksAddr.c_str(), std::to_string(g_socksPort).c_str(), &hints, &res) != 0 || !res) {
        why = "cannot resolve proxy host " + g_socksAddr;
        return INVALID_SOCKET;
    }
    SOCKET s = INVALID_SOCKET;
    for (addrinfo* ai = res; ai; ai = ai->ai_next) {
        s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (s == INVALID_SOCKET) continue;
        if (connect(s, ai->ai_addr, (int)ai->ai_addrlen) == 0) { freeaddrinfo(res); return s; }
        closesocket(s); s = INVALID_SOCKET;
    }
    freeaddrinfo(res);
    why = "connect to proxy " + g_socksAddr + ":" + std::to_string(g_socksPort) + " (WSA)";
    return INVALID_SOCKET;
}
// P1: read exactly `len` bytes from a blocking socket. SOCKS replies are variable
// length, so a single recv() can return a short chunk or leave residual bytes that
// the following protocol (SSH/FTP) would misparse.
static bool socksRecvExact(SOCKET s, void* buf, size_t len){
    size_t off=0;
    while(off<len){
        int n=recv(s,(char*)buf+off,(int)(len-off),0);
        if(n<=0) return false;
        off+=(size_t)n;
    }
    return true;
}
// SOCKS5 method negotiation + optional RFC1929 auth. Shared by CONNECT and BIND.
static bool socks5Authenticate(SOCKET s,std::string& why){
    unsigned char buf[600];
    buf[0]=5; buf[1]=2; buf[2]=0x00; buf[3]=0x02;
    if(send(s,(char*)buf,4,0)==SOCKET_ERROR){ why="socks5 greeting send"; return false; }
    unsigned char rep[2];
    if(!socksRecvExact(s,rep,2)||rep[0]!=5){ why="socks5 bad greeting reply"; return false; }
    if(rep[1]==0xFF){ why="socks5 no acceptable auth"; return false; }
    if(rep[1]==0x02){
        int ul=(int)g_socksUser.size(), pl=(int)g_socksPass.size();
        if(ul>255||pl>255){ why="socks5 user/pass too long"; return false; }
        buf[0]=1; buf[1]=(unsigned char)ul;
        memcpy(&buf[2],g_socksUser.c_str(),ul);
        buf[2+ul]=(unsigned char)pl; memcpy(&buf[3+ul],g_socksPass.c_str(),pl);
        if(send(s,(char*)buf,3+ul+pl,0)==SOCKET_ERROR){ why="socks5 auth send"; return false; }
        if(!socksRecvExact(s,rep,2)){ why="socks5 auth short reply"; return false; }
        if(rep[1]!=0x00){ why="socks5 auth rejected"; return false; }
    } else if(rep[1]!=0x00){ why="socks5 unsupported auth method"; return false; }
    return true;
}

// Full SOCKS handshake: ask the proxy to open dstHost:dstPort.
// Returns a connected socket, or INVALID_SOCKET with reason in why.
static SOCKET socksConnect(const std::string& dstHost,int dstPort,std::string& why){
    in_addr literal4{};
    in6_addr literal6{};
    bool isIPv4=inet_pton(AF_INET,dstHost.c_str(),&literal4)==1;
    bool isIPv6=inet_pton(AF_INET6,dstHost.c_str(),&literal6)==1;
    SOCKET s=socksDialProxy(why);
    if(s==INVALID_SOCKET) return INVALID_SOCKET;
    auto fail=[&](const std::string& m){ why=m; closesocket(s); return INVALID_SOCKET; };
    unsigned char buf[600]; int n;

    if(g_socksVer==3){ // ---- HTTP CONNECT (T-11) ----
        closesocket(s);   // httpConnect dials the proxy itself
        return httpConnect(dstHost, dstPort, why);
    }
    if(g_socksVer==1){ // ---- SOCKS4 (with 4a hostname fallback) ----
        // P1#7: the user id and the 4a host name come from user input and were
        // memcpy'd into a 600-byte stack buffer without bounds checks. Limit both
        // (SOCKS4a allows 255 bytes of host name) and verify the total offset.
        const size_t kUserIdMax = 255, kHostMax = 255;
        std::string uid = g_socksUser;
        if (uid.size() > kUserIdMax) uid.resize(kUserIdMax);
        std::string host4a = dstHost;
        if (host4a.size() > kHostMax) return fail("socks4a host name too long");
        unsigned long dstV4=inet_addr(dstHost.c_str());
        bool haveIp=(dstV4!=INADDR_NONE);
        const size_t needCommon = 9 + uid.size() + 1 + (haveIp ? 0 : host4a.size() + 1);
        if (needCommon > sizeof(buf)) return fail("socks4 request too long");
        buf[0]=4; buf[1]=1; // CONNECT
        buf[2]=(unsigned char)((dstPort>>8)&0xFF); buf[3]=(unsigned char)(dstPort&0xFF);
        // If we could not resolve locally, use 4a (ip 0.0.0.x + trailing host)
        if(haveIp){
            unsigned q=(unsigned)dstV4;
            memcpy(&buf[4],&q,4); buf[8]=0;
            int off=9;
            if(!uid.empty()){ memcpy(&buf[off],uid.data(),uid.size()); off+=(int)uid.size(); }
            buf[off++]=0;
            if(off>(int)sizeof(buf)) return fail("socks4 request overflow");
            if(send(s,(char*)buf,off,0)==SOCKET_ERROR) return fail("socks4 send");
        } else {
            unsigned q=inet_addr("0.0.0.1"); // 4a marker
            memcpy(&buf[4],&q,4); buf[8]=0;
            int off=9;
            if(!uid.empty()){ memcpy(&buf[off],uid.data(),uid.size()); off+=(int)uid.size(); }
            buf[off++]=0;
            // Bounded above: host4a.size()+1 cannot exceed the remaining space.
            memcpy(&buf[off],host4a.data(),host4a.size()); off+=(int)host4a.size(); buf[off++]=0;
            if(off>(int)sizeof(buf)) return fail("socks4a request overflow");
            if(send(s,(char*)buf,off,0)==SOCKET_ERROR) return fail("socks4a send");
        }
        memset(buf,0,8);
        if(!socksRecvExact(s,buf,8)) return fail("socks4 short reply");
        if(buf[1]!=0x5A) return fail("socks4 refused (code "+std::to_string(buf[1])+")");
        return s;
    }
    // ---- SOCKS5 ----
    if(!socks5Authenticate(s,why)) return fail(why);
    // request: CONNECT. Literal IPv4/IPv6 uses ATYP=1/4; DNS names always use
    // ATYP=3 so the proxy resolves them remotely (avoid local DNS leaks).
    if(isIPv4){
        buf[0]=5; buf[1]=1; buf[2]=0; buf[3]=1;
        memcpy(&buf[4],&literal4,4);
        buf[8]=(unsigned char)((dstPort>>8)&0xFF); buf[9]=(unsigned char)(dstPort&0xFF);
        if(send(s,(char*)buf,10,0)==SOCKET_ERROR) return fail("socks5 request send");
    } else if(isIPv6){
        buf[0]=5; buf[1]=1; buf[2]=0; buf[3]=4;
        memcpy(&buf[4],&literal6,16);
        buf[20]=(unsigned char)((dstPort>>8)&0xFF); buf[21]=(unsigned char)(dstPort&0xFF);
        if(send(s,(char*)buf,22,0)==SOCKET_ERROR) return fail("socks5 request send");
    } else {
        if(dstHost.size()>255) return fail("socks5 domain too long");
        buf[0]=5; buf[1]=1; buf[2]=0; buf[3]=3;
        buf[4]=(unsigned char)dstHost.size();
        memcpy(&buf[5],dstHost.data(),dstHost.size());
        int off=5+(int)dstHost.size();
        buf[off]=(unsigned char)((dstPort>>8)&0xFF); buf[off+1]=(unsigned char)(dstPort&0xFF);
        if(send(s,(char*)buf,off+2,0)==SOCKET_ERROR) return fail("socks5 request send");
    }
    // P1: parse the full SOCKS5 reply: VER REP RSV ATYP, then BND.ADDR
    // (4 or 16 bytes, or 1 length byte + host) and BND.PORT. The old fixed
    // 10-byte read left residual bytes in the stream for ATYP=4/3, corrupting
    // the subsequent SSH/FTP handshake.
    {
        unsigned char head[4];
        if(!socksRecvExact(s,head,sizeof(head))) return fail("socks5 short reply");
        if(head[0]!=5) return fail("socks5 bad reply version");
        if(head[1]!=0x00) return fail("socks5 connect failed (code "+std::to_string(head[1])+")");
        size_t addrLen=0;
        if(head[3]==1) addrLen=4;
        else if(head[3]==4) addrLen=16;
        else if(head[3]==3){ unsigned char l=0; if(!socksRecvExact(s,&l,1)) return fail("socks5 short reply"); addrLen=l; }
        else return fail("socks5 bad ATYP");
        unsigned char skip[300];
        if(addrLen+2>sizeof(skip) || !socksRecvExact(s,skip,addrLen+2)) return fail("socks5 short reply");
    }
    return s;
}

// G-02: SOCKS4/5 BIND for FTP active-mode data connections. The proxy binds and
// listens a port, then reports the endpoint in the first reply; the caller puts
// that endpoint into the FTP PORT/EPRT command. The returned socket remains
// connected to the proxy; socksBindAccept() must be called after the FTP server
// connects (it reads the proxy's second reply).
//
// SOCKS5: request VER=5 CMD=2(BIND) RSV=0 ATYP=1 0.0.0.0:0; replies carry the
// bound endpoint (ATYP-aware). SOCKS4: CD=2, port/ip 0, reply VN=0 CD DSTPORT DSTIP.
static SOCKET socksBind(std::string& bindIp, int& bindPort, std::string& why){
    SOCKET s = socksDialProxy(why);
    if(s==INVALID_SOCKET) return INVALID_SOCKET;
    auto fail=[&](const std::string& m){ why=m; closesocket(s); return INVALID_SOCKET; };
    unsigned char buf[600]; int n;
    if(g_socksVer==1){ // ---- SOCKS4 BIND ----
        buf[0]=4; buf[1]=2;               // BIND
        buf[2]=0; buf[3]=0;               // port 0 (proxy picks)
        buf[4]=0; buf[5]=0; buf[6]=0; buf[7]=0;  // 0.0.0.0
        buf[8]=0;                          // empty user id
        if(send(s,(char*)buf,9,0)==SOCKET_ERROR) return fail("socks4 bind send");
        memset(buf,0,8);
        if(!socksRecvExact(s,buf,8)) return fail("socks4 bind short reply");
        if(buf[1]!=0x5A) return fail("socks4 bind refused (code "+std::to_string(buf[1])+")");
        bindPort=(buf[2]<<8)|buf[3];
        char b[32]; sprintf(b,"%u.%u.%u.%u",buf[4],buf[5],buf[6],buf[7]);
        bindIp=b;
        return s;
    }
    if(g_socksVer==3){ return fail("http proxy cannot BIND"); }
    // ---- SOCKS5 BIND ----
    if(!socks5Authenticate(s,why)) return fail(why);
    buf[0]=5; buf[1]=2; buf[2]=0; buf[3]=1; // VER, CMD=2, RSV, ATYP=1
    buf[4]=0; buf[5]=0; buf[6]=0; buf[7]=0; // 0.0.0.0
    buf[8]=0; buf[9]=0;                     // port 0
    if(send(s,(char*)buf,10,0)==SOCKET_ERROR) return fail("socks5 bind send");
    // Reply: VER REP RSV ATYP BND.ADDR BND.PORT
    unsigned char hdr[4]; n=0;
    while(n<4){ int r=recv(s,(char*)hdr+n,4-n,0); if(r<=0) return fail("socks5 bind short reply"); n+=r; }
    if(hdr[0]!=5) return fail("socks5 bind bad ver");
    if(hdr[1]!=0x00) return fail("socks5 bind refused (code "+std::to_string(hdr[1])+")");
    int atyp=hdr[3]; size_t addrLen;
    if(atyp==1) addrLen=4;
    else if(atyp==4) addrLen=16;
    else if(atyp==3){ if(recv(s,(char*)buf,1,0)!=1) return fail("socks5 bind short addr"); addrLen=buf[0]; }
    else return fail("socks5 bind bad atyp");
    if(addrLen>500) return fail("socks5 bind addr too long");
    size_t need=addrLen+2; size_t got=0;
    while(got<need){ int r=recv(s,(char*)buf+got,(int)(need-got),0); if(r<=0) return fail("socks5 bind short addr"); got+=r; }
    if(atyp==1){
        char b[32]; sprintf(b,"%u.%u.%u.%u",buf[0],buf[1],buf[2],buf[3]);
        bindIp=b;
    } else if(atyp==4){
        char b[64]; in6_addr a6{}; memcpy(&a6,buf,16);
        inet_ntop(AF_INET6,&a6,b,sizeof(b)); bindIp=b;
    } else {
        bindIp.assign((char*)buf,addrLen);
    }
    bindPort=(buf[addrLen]<<8)|buf[addrLen+1];
    return s;
}

// G-02: after the FTP server connects to the proxy's bound port, read the
// proxy's second reply to confirm the peer is attached. SOCKS4: 8 bytes, CD=0x5A.
// SOCKS5: VER REP RSV ATYP ... (REP=0). The data connection is then `s`.
static bool socksBindAccept(SOCKET s, std::string& why){
    if(s==INVALID_SOCKET){ why="bind socket closed"; return false; }
    unsigned char buf[600]; int n;
    if(g_socksVer==1){
        memset(buf,0,8);
        if(!socksRecvExact(s,buf,8)){ why="socks4 bind accept short reply"; return false; }
        if(buf[1]!=0x5A){ why="socks4 bind accept failed (code "+std::to_string(buf[1])+")"; return false; }
        return true;
    }
    if(g_socksVer==3){ why="http proxy cannot BIND"; return false; }
    // SOCKS5 second reply
    unsigned char hdr[4]; n=0;
    while(n<4){ int r=recv(s,(char*)hdr+n,4-n,0); if(r<=0){ why="socks5 bind accept short reply"; return false; } n+=r; }
    if(hdr[0]!=5){ why="socks5 bind accept bad ver"; return false; }
    if(hdr[1]!=0x00){ why="socks5 bind accept failed (code "+std::to_string(hdr[1])+")"; return false; }
    int atyp=hdr[3]; size_t addrLen;
    if(atyp==1) addrLen=4;
    else if(atyp==4) addrLen=16;
    else if(atyp==3){ if(recv(s,(char*)buf,1,0)!=1){ why="socks5 bind accept short addr"; return false; } addrLen=buf[0]; }
    else { why="socks5 bind accept bad atyp"; return false; }
    if(addrLen>500){ why="socks5 bind accept addr too long"; return false; }
    size_t need=addrLen+2, got=0;
    while(got<need){ int r=recv(s,(char*)buf+got,(int)(need-got),0); if(r<=0){ why="socks5 bind accept short addr"; return false; } got+=r; }
    return true;
}
// T-11 unified outbound dial: if the target is excluded (or no proxy is set),
// dial directly; otherwise go through the configured proxy (SOCKS4/5 or HTTP).
// This centralizes the "proxy vs direct" decision for FTP control/data and
// SFTP/SSH so the exclusion list applies everywhere.
// `directDial` is a callback that performs the real direct connect and returns
// the socket (or INVALID_SOCKET, with `why` set). Returns a connected socket.
static SOCKET dialOutbound(const std::string& host,int port,
    const std::function<SOCKET(std::string&)>& directDial, std::string& why){
    if(g_socksVer==0 || proxyExcluded(host)){
        if(g_socksVer==0) return directDial(why);
        return directDial(why);   // excluded: bypass the proxy
    }
    return socksConnect(host, port, why);
}
