// ---- SFTP backend: in-process libssh2 (WinCNG crypto backend) ----
// T-02: replaces the external `sftp.exe -b` process with a persistent libssh2
// session, so the client no longer depends on Windows OpenSSH being installed.
// The session is reused across operations (connect/list/get/put/mkdir/delete/
// rename/chmod), and each transfer can run on its own channel. WinCNG backend
// means no OpenSSL dependency (bcrypt/crypt32, already linked).
#pragma once
#include <libssh2.h>
#include <libssh2_sftp.h>
#include <mutex>   // B-03: std::lock_guard<std::mutex> for g_knownHosts in sftpCheckHostKey

// Forward declarations so helpers defined later in the file can be referenced
// earlier (sftpPut uses sftpEnsureRemoteParentLocked; sftpChmod uses sftpRun).
static bool sftpRun(HWND hwnd, const std::string& cmd, std::string& out, std::string* err = nullptr,
                    const std::function<void(const std::string&,bool)>& onChunk = std::function<void(const std::string&,bool)>());
static bool sftpEnsureRemoteParentLocked(const std::string& dir);

// S-06: saveSessions() is defined later in craftFtp.cpp; forward declare so the
// host-key path can persist a newly remembered key without an include cycle.
static void saveSessions();

// macdonald-15 (ProxyJump): a target SSH session's transport is carried over a
// direct-tcpip channel on the jump-host session. The abstract pointer passed to
// the target session points at this context so the SEND/RECV callbacks can reach
// the jump channel. Both sessions are in blocking mode, so channel read/write
// block like a normal socket would. Kept as a member of Sftp (persistent) so the
// abstract pointer stays valid for the whole lifetime of the target session.
struct JumpCtx {
    LIBSSH2_SESSION* jumpSess = nullptr;
    LIBSSH2_CHANNEL* jumpCh = nullptr;
};
// SEND: write target bytes into the jump channel.
static ssize_t jumpSendCb(libssh2_socket_t sock, const void* buf, size_t len, int flags, void** ab){
    (void)sock; (void)flags;
    auto* ctx = (JumpCtx*)(ab ? *ab : nullptr);
    if(!ctx || !ctx->jumpCh) return -1;
    return libssh2_channel_write(ctx->jumpCh, (const char*)buf, len);
}
// RECV: read target bytes from the jump channel.
static ssize_t jumpRecvCb(libssh2_socket_t sock, void* buf, size_t len, int flags, void** ab){
    (void)sock; (void)flags;
    auto* ctx = (JumpCtx*)(ab ? *ab : nullptr);
    if(!ctx || !ctx->jumpCh) return -1;
    return libssh2_channel_read(ctx->jumpCh, (char*)buf, len);
}

struct Sftp {
    bool connected = false;
    std::string host, user, pass; int port = 22;
    bool rememberPass=false;   // set when the full auth dialog's "记住密码" is checked
    std::string dest() const { return user + "@" + host; }
    // ---- T-02: in-process libssh2 session handles (reused across calls) ----
    LIBSSH2_SESSION* sess = nullptr;
    LIBSSH2_SFTP*    sftp = nullptr;
    SOCKET           sock = INVALID_SOCKET;
    // ---- macdonald-15 (ProxyJump): jump-host session/context kept alive for
    // the life of the target session. The target SSH session reads/writes the
    // jump-host direct-tcpip channel through the custom callbacks above. ----
    LIBSSH2_SESSION* jumpSess = nullptr;
    LIBSSH2_CHANNEL* jumpCh = nullptr;
    SOCKET           jumpSock = INVALID_SOCKET;
    JumpCtx          jumpCtx;   // abstract target of the SEND/RECV callbacks
    // ---- P-01: per-tab serialisation lock. Each tab owns an independent
    // libssh2 session, so a per-instance lock lets different tabs transfer in
    // parallel while still serialising protocol traffic on one tab's channel.
    // (The previous global CRITICAL_SECTION serialised every SFTP op across all
    // tabs, which made g_maxConcurrent useless for SFTP.) ----
    CRITICAL_SECTION cs;
    Sftp(){ InitializeCriticalSection(&cs); }
    ~Sftp(){ DeleteCriticalSection(&cs); }
    Sftp(const Sftp&) = delete;
    Sftp& operator=(const Sftp&) = delete;
};
// S-09: per-tab SFTP connection object, aliased through this pointer. Switching
// tabs re-points g_sftpPtr at the new tab's Sftp instance. The rest of sftp.inc
// keeps using g_sftp (now a macro) unchanged.
static Sftp* g_sftpPtr = nullptr;
#define g_sftp (*curSftp())

// ---- P-01: per-tab serialisation lock. Each Sftp instance owns its own
// CRITICAL_SECTION (initialised in the ctor, destroyed in the dtor), so
// operations on one tab's session never interleave protocol traffic while
// different tabs can transfer concurrently. This replaces the previous single
// global section that serialised all SFTP work across every tab.
static void sftpCsLock(){ EnterCriticalSection(&g_sftp.cs); }
static void sftpCsUnlock(){ LeaveCriticalSection(&g_sftp.cs); }

// A double quote cannot be escaped inside sftp's quoted arguments, so paths that
// contain one (or a line break) are rejected instead of silently truncating or
// injecting extra commands (P1#21).
static bool sftpNameSafe(const std::string& p) {
    return p.find('"') == std::string::npos && p.find('\n') == std::string::npos &&
           p.find('\r') == std::string::npos;
}

// Wrap a value as a quoted sftp batch argument (quotes are pre-validated away).
static std::string sftpQuote(const std::string& in){ return "\"" + in + "\""; }

// ---- P0#4 recursive chmod / run 远程命令注入防护 ----
// Wrap a path for a remote shell command using single quotes, escaping any
// embedded single quote as '\'' (end-quote, literal-quote, begin-quote).
// A path so wrapped is safe against spaces, $, `, ;, |, &, $( ), backticks etc.
// sftpNameSafe has already stripped embedded double quotes and newlines, but
// single quotes are still legal on disk so we must handle them here.
static std::string sftpShellQuote(const std::string& in){
    std::string out; out.reserve(in.size() + 4);
    out.push_back('\'');
    for (char c : in) {
        if (c == '\'') out.append("'\\''");
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}

// Fetch the last libssh2 error as a human-readable string.
// libssh2_session_last_error() 的第 3 个参数是错误消息长度，不是错误码；
// 错误码取函数返回值（等价于 libssh2_session_last_errno）。
static std::string sftpLastErr(LIBSSH2_SESSION* s){
    char* msg = nullptr;
    int msgLen = 0;
    int ec = 0;
    if(s) ec = libssh2_session_last_error(s, &msg, &msgLen, 0);
    if(msg && msg[0]) return std::string(msg) + " (" + std::to_string(ec) + ")";
    return "error " + std::to_string(ec);
}

// ---- S-06 主机密钥验证 ----
// Human-readable host key algorithm name for the confirmation dialog.
static std::string hostKeyTypeName(int type){
    switch(type){
        case LIBSSH2_HOSTKEY_TYPE_RSA:        return "ssh-rsa";
        case LIBSSH2_HOSTKEY_TYPE_DSS:        return "ssh-dss";
        case LIBSSH2_HOSTKEY_TYPE_ECDSA_256:  return "ecdsa-sha2-nistp256";
        case LIBSSH2_HOSTKEY_TYPE_ECDSA_384:  return "ecdsa-sha2-nistp384";
        case LIBSSH2_HOSTKEY_TYPE_ECDSA_521:  return "ecdsa-sha2-nistp521";
        case LIBSSH2_HOSTKEY_TYPE_ED25519:    return "ssh-ed25519";
        default:                              return "unknown";
    }
}
// BUG-34: a host may expose several key algorithms (rsa + ecdsa + ed25519).
// libssh2 negotiates one per connection, so keying the trust store by host:port
// alone produces false "key changed" alarms when the negotiated algorithm
// differs. Key each entry by host:port|keyType (same fix craftShell applied).
static std::string hkKey(const std::string& hostPort, const std::string& keyType){
    return hostPort + "|" + keyType;
}
// Verify the SSH host key against the known-hosts store. Runs on the worker
// thread after a successful handshake. Returns true when the connection may
// proceed (key matches, or the user accepted the unknown key). On an unknown
// key it asks the UI thread (WM_APP_HOSTKEY) and blocks until the user decides;
// `why` carries a reason on rejection. A MISMATCH with a stored key is always
// rejected (potential MITM) and never silently accepted.
static bool sftpCheckHostKey(LIBSSH2_SESSION* sess, const std::string& hostPort, std::string& why){
    size_t hklen = 0; int hktype = 0;
    libssh2_session_hostkey(sess, &hklen, &hktype);
    const char* fp = libssh2_hostkey_hash(sess, LIBSSH2_HOSTKEY_HASH_SHA256);
    if(!fp){ why = "cannot obtain host key fingerprint"; return false; }
    // libssh2 returns the raw 32-byte SHA256 digest; store/compare it as
    // base64 (matches the [hostkeys] persistence format). Wrapping in
    // std::string(fp) would truncate at the first NUL byte. The stored form is
    // bare (no trailing '=' padding), matching the original comment.
    std::string fingerprint = socksB64(std::string(fp, 32));   // bare base64 (no "SHA256:" prefix)
    while(!fingerprint.empty() && fingerprint.back()=='=') fingerprint.pop_back();
    std::string typeStr = hostKeyTypeName(hktype);

    // B-03: g_knownHosts is read and (on remember) written here from a worker
    // thread while the UI host-key manager may iterate/erase it. Guard the whole
    // lookup+insert under g_knownHostsMu.
    const std::string key = hkKey(hostPort, typeStr);
    bool legacyMigrated = false;
    {
        std::lock_guard<std::mutex> lk(g_knownHostsMu);
        auto it = g_knownHosts.find(key);
        if(it != g_knownHosts.end()){
            if(it->second == fingerprint) return true;       // trusted match (this algorithm)
            // Same host AND same algorithm but a different key => real change / MITM.
            why = "HOST KEY MISMATCH for " + hostPort + " (" + typeStr + ")\nStored: " + it->second
                + "\nServer: " + fingerprint + "\n\nA changed host key may indicate a "
                  "man-in-the-middle attack. Connection aborted.";
            return false;
        }
        // Legacy single-key record ("host:port", no "|type"): it was stored
        // before algorithm-aware keys. If it matches, migrate it to the typed
        // key and trust; if it does NOT match, do not reject — a server with
        // several algorithms would otherwise look like a MITM. Treat this
        // algorithm as unknown and let the normal TOFU prompt decide.
        auto legacy = g_knownHosts.find(hostPort);
        if(legacy != g_knownHosts.end() && legacy->second == fingerprint){
            g_knownHosts[key] = fingerprint;                 // migrate to typed key
            g_knownHosts.erase(legacy);
            legacyMigrated = true;
        }
        // different key under legacy entry -> carry on to TOFU prompt
    }
    if(legacyMigrated){ saveSessions(); return true; }        // persist OUTSIDE the lock
    // Unknown host key: ask the UI thread. The UI shows a Yes/No/Cancel prompt
    // (Yes=remember+accept, No=this time, Cancel=reject). Block until answered.
    if(!g_hkReqReady || !g_hkMutex){ why = "host key dialog unavailable"; return false; }
    auto req=std::make_shared<HostKeyReq>();
    req->hostPort=hostPort; req->fingerprint=fingerprint; req->typeStr=typeStr;
    req->ansEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!req->ansEvent){ why="cannot create host key confirmation event"; return false; }
    WaitForSingleObject(g_hkMutex,INFINITE);
    g_hkPending.push_back(req);
    ReleaseMutex(g_hkMutex);
    SetEvent(g_hkReqReady);
    for(;;){
        DWORD wr=WaitForSingleObject(req->ansEvent,500);
        if(wr==WAIT_OBJECT_0) break;
        if(InterlockedCompareExchange(&g_exiting,0,0)){
            req->act=-1; SetEvent(req->ansEvent); break;
        }
    }
    int act = req->act;
    // During shutdown the UI may already hold this shared request and be about
    // to signal the event. Leave the handle for OS cleanup instead of closing
    // it while another thread can still call SetEvent().
    if(!InterlockedCompareExchange(&g_exiting,0,0)) CloseHandle(req->ansEvent);
    if(act == 1){        // remember + accept (for this algorithm only)
        { std::lock_guard<std::mutex> lk(g_knownHostsMu); g_knownHosts[key] = fingerprint; }
        saveSessions();
        return true;
    }
    if(act == 0) return true;   // accept this time only
    why = "Host key for " + hostPort + " was rejected by the user.";
    return false;
}

// Establish a blocking TCP connection to the SSH server. Returns a connected
// socket or INVALID_SOCKET.
static SOCKET sftpTcpConnect(const std::string& host, int port, std::string& why){
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    if(getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0){
        why = "cannot resolve host " + host;
        return INVALID_SOCKET;
    }
    SOCKET s = INVALID_SOCKET;
    for(addrinfo* ai = res; ai; ai = ai->ai_next){
        s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if(s == INVALID_SOCKET) continue;
        // 20 s connect timeout via non-blocking + select
        u_long nb = 1;
        ioctlsocket(s, FIONBIO, &nb);
        int c = connect(s, ai->ai_addr, (int)ai->ai_addrlen);
        if(c != 0){
            fd_set w; FD_ZERO(&w); FD_SET(s, &w);
            timeval tv{20,0};
            if(select(0, nullptr, &w, nullptr, &tv) <= 0){ closesocket(s); s = INVALID_SOCKET; continue; }
            int soerr = 0; int slen = sizeof(soerr);
            getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&soerr, &slen);
            if(soerr){ closesocket(s); s = INVALID_SOCKET; continue; }
        }
        nb = 0; ioctlsocket(s, FIONBIO, &nb);
        break;
    }
    freeaddrinfo(res);
    if(s == INVALID_SOCKET) why = "cannot connect to " + host + ":" + std::to_string(port);
    return s;
}

// ---- MFA / keyboard-interactive (ported from craftShell TryKbdInt) ---------
// libssh2 calls the response callback synchronously on the worker thread. The
// request context is thread_local, NOT libssh2's abstract pointer: the target
// session tunnelled over a jump channel already uses abstract for SEND/RECV.
// challenged: server really sent a keyboard-interactive challenge (only then
//             should the MFA dialog pop up).
// answered:   the user actually typed MFA answers (distinguishes "wrong code"
//             from "cancelled/empty"), mirroring craftShell's kbdintAnswered_.
struct SftpAuthUiCtx { HWND hwnd=nullptr; bool cancelled=false; bool challenged=false; bool answered=false; };
static thread_local SftpAuthUiCtx* g_authUiCtx=nullptr;
struct SftpAuthUiGuard {
    SftpAuthUiCtx* old=nullptr;
    explicit SftpAuthUiGuard(SftpAuthUiCtx* n):old(g_authUiCtx){ g_authUiCtx=n; }
    ~SftpAuthUiGuard(){ g_authUiCtx=old; }
};
// Block the worker until the UI dialog collects answers. 120s hard cap (same as
// craftShell); the dialog also auto-cancels on its own 120s timer.
static bool sftpAuthPromptUI(const std::shared_ptr<MfaReq>& req){
    SftpAuthUiCtx* ui=g_authUiCtx;
    if(!ui || !ui->hwnd || !g_mfaReqReady || !g_mfaMutex) return false;
    req->ansEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!req->ansEvent) return false;
    WaitForSingleObject(g_mfaMutex,INFINITE);
    g_mfaPending.push_back(req);
    ReleaseMutex(g_mfaMutex);
    SetEvent(g_mfaReqReady);
    ULONGLONG deadline=GetTickCount64()+120000;
    bool got=false;
    for(;;){
        if(WaitForSingleObject(req->ansEvent,200)==WAIT_OBJECT_0){ got=req->ok; break; }
        if(GetTickCount64()>deadline || InterlockedCompareExchange(&g_exiting,0,0)){
            // Never close the handle here: the UI dialog may still call
            // SetEvent on it. MfaReq's destructor closes it once both the
            // worker's and the UI's shared_ptr owners are gone.
            req->ok=false; SetEvent(req->ansEvent); break;
        }
    }
    if(!got) ui->cancelled=true;
    return got;
}
static bool sftpAskMfa(const std::string& name,const std::string& instr,
                       const std::vector<std::string>& prompts,
                       std::vector<std::string>& answers){
    auto req=std::make_shared<MfaReq>();
    req->name=name; req->instruction=instr; req->prompts=prompts;
    if(!sftpAuthPromptUI(req)) return false;
    answers=req->answers;
    return true;
}
// Full SSH user-authentication dialog (Xshell style). Shown when the session
// has no saved credentials. The user picks password / public-key /
// keyboard-interactive; the choice drives sftpAuthAs below. The bastion's
// password→keyboard-interactive(OTP) two-step still works: picking password
// first lets the server issue its OTP challenge, handled by sftpKbdCb.
struct SftpAuthChoice {
    int method=0;                 // 0=password, 1=publickey, 2=keyboard-interactive
    std::string password, keyPath, keyPass;
    bool remember=false;
    bool cancelled=true;
};
static SftpAuthChoice sftpAskAuth(LIBSSH2_SESSION* sess,const std::string& user,
                                  const std::string& hostPort,bool useKey,
                                  const std::string& keyPathIn){
    SftpAuthChoice out;
    auto req=std::make_shared<MfaReq>();
    req->kind=1;                  // full auth dialog (resource 121)
    req->host=hostPort; req->user=user;
    // Server type from the SSH banner (e.g. "SSH-2.0-OpenSSH"). For a JumpServer
    // the vendor often embeds its name; show the raw banner, truncated.
    if(sess){
        const char* bn=libssh2_session_banner_get(sess);
        if(bn){
            std::string b(bn);
            size_t cut=b.find(' ');
            std::string proto=b.substr(0,cut);                 // "SSH-2.0-..."
            std::string vendor=cut==std::string::npos?"":b.substr(cut+1);
            if(vendor.size()>60) vendor=vendor.substr(0,60);
            req->serverType=proto+(vendor.empty()?"":(", "+vendor));
        }
    }
    if(req->serverType.empty()) req->serverType="SSH2";
    // Preselect: public key if the session is key-based, else password.
    req->authMethod=(useKey && !keyPathIn.empty())?1:0;
    req->keyPath=keyPathIn;
    if(!sftpAuthPromptUI(req)) return out;
    if(!req->ok) return out;
    out.method=req->authMethod;
    out.password=req->answers.empty()?std::string():req->answers[0];
    out.keyPath=req->keyPath; out.keyPass=req->keyPass;
    out.remember=req->remember;
    out.cancelled=false;
    return out;
}
static LIBSSH2_USERAUTH_KBDINT_RESPONSE_FUNC(sftpKbdCb){
    (void)abstract;
    if(g_authUiCtx) g_authUiCtx->challenged=true;   // server really sent a challenge
    std::vector<std::string> ps;
    if(num_prompts>0 && prompts) for(int i=0;i<num_prompts;++i)
        ps.push_back(prompts[i].text
            ? std::string((const char*)prompts[i].text,(size_t)prompts[i].length)
            : std::string());
    // DIAG: record exactly what the server asked. A bastion's kbint prompt may
    // request a "Verification code" OR the login "Password" (and sometimes
    // several prompts at once). Without the prompt text we cannot tell a wrong
    // OTP from the right code typed into the wrong field. Prompt text only —
    // never the user's answer.
    {
        std::string nm=name?std::string(name,(size_t)name_len):std::string();
        std::string ins=instruction?std::string(instruction,(size_t)instruction_len):std::string();
        std::string d="KBDINT name='"+nm+"' prompts="+std::to_string(num_prompts)+" instr='"+ins+"'";
        for(size_t i=0;i<ps.size();++i) d+=" p"+std::to_string(i)+"='"+ps[i]+"'";
        dbgLine("SFTP-AUTH",d);
    }
    std::vector<std::string> ans;
    bool got=sftpAskMfa(name?std::string(name,(size_t)name_len):std::string(),
                        instruction?std::string(instruction,(size_t)instruction_len):std::string(),ps,ans);
    // Mirrors craftShell kbdintAnswered_: distinguish "code rejected" from
    // "user cancelled / left it empty" so the error message is accurate.
    if(g_authUiCtx) g_authUiCtx->answered=got;
    if(!got && g_authUiCtx) g_authUiCtx->cancelled=true;
    // Empty answer on cancel: never forge the login password as an OTP code.
    for(int i=0;i<num_prompts;++i){
        const std::string a=(i<(int)ans.size())?ans[i]:std::string();
        responses[i].text=a.empty()?nullptr:(char*)malloc(a.size()+1);
        if(responses[i].text){ memcpy(responses[i].text,a.data(),a.size()); responses[i].text[a.size()]='\0'; }
        responses[i].length=(unsigned int)a.size();
    }
    // Log answer LENGTHS only — never content (OTP/password must not hit disk).
    {
        std::string d=std::string("KBDINT answered=")+(got?"1":"0")+" lens=";
        for(int i=0;i<num_prompts;++i)
            d+=std::to_string(responses[i].length)+(i+1<num_prompts?",":"");
        dbgLine("SFTP-AUTH",d);
    }
}

// ---- OpenSSH private key support -------------------------------------------
// The in-tree libssh2 build uses the WinCNG backend, whose private-key loader
// only recognises the PEM_RSA / PEM_DSA headers. The "BEGIN OPENSSH PRIVATE KEY"
// files ssh-keygen writes by default therefore never load: libssh2 derives a
// public key the server rejects and signing fails with "Callback returned
// error", so every key-based session fails to log in. Convert unencrypted
// OpenSSH RSA keys to PKCS#1 PEM in memory and feed them through the
// frommemory API, which WinCNG can import.
typedef std::vector<unsigned char> SftpBig;   // big-endian

static std::string sftpB64Decode(const std::string& in){
    static const char* T="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    signed char rev[256]; memset(rev,-1,sizeof(rev));
    for(int i=0;i<64;i++) rev[(unsigned char)T[i]]=(signed char)i;
    std::string out; unsigned val=0; int bits=0;
    for(char c : in){
        if(c=='=') break;
        signed char d=rev[(unsigned char)c];
        if(d<0) continue;                       // whitespace / line breaks
        val=(val<<6)|(unsigned)d; bits+=6;
        if(bits>=8){ bits-=8; out.push_back((char)((val>>bits)&0xFF)); }
    }
    return out;
}
static std::string sftpB64Encode(const unsigned char* d,size_t n){
    static const char* T="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out; unsigned val=0; int bits=0;
    for(size_t i=0;i<n;i++){
        val=(val<<8)|d[i]; bits+=8;
        while(bits>=6){ bits-=6; out.push_back(T[(val>>bits)&0x3F]); }
    }
    if(bits>0) out.push_back(T[(val<<(6-bits))&0x3F]);
    while(out.size()%4) out.push_back('=');
    return out;
}
static void sftpBigStrip(SftpBig& b){
    size_t i=0; while(i+1<b.size()&&b[i]==0) i++;
    if(i) b.erase(b.begin(),b.begin()+i);
}
static int sftpBigCmp(const SftpBig& a,const SftpBig& b){
    SftpBig x=a,y=b; sftpBigStrip(x); sftpBigStrip(y);
    if(x.size()!=y.size()) return x.size()<y.size()?-1:1;
    return memcmp(x.data(),y.data(),x.size());
}
static void sftpBigSub(SftpBig& a,const SftpBig& b){   // requires a >= b
    int i=(int)a.size()-1,j=(int)b.size()-1,borrow=0;
    while(i>=0){
        int v=a[i]-borrow-(j>=0?b[j]:0);
        if(v<0){ v+=256; borrow=1; } else borrow=0;
        a[i]=(unsigned char)v; i--; j--;
    }
}
static void sftpBigShl1(SftpBig& a){
    unsigned carry=0;
    for(size_t i=a.size();i-->0;){ unsigned v=((unsigned)a[i]<<1)|carry; a[i]=(unsigned char)(v&0xFF); carry=v>>8; }
    if(carry) a.insert(a.begin(),(unsigned char)carry);
}
static SftpBig sftpBigMod(const SftpBig& d,const SftpBig& m){   // d mod m
    SftpBig r;
    for(size_t i=0;i<d.size();i++)
        for(int b=7;b>=0;b--){
            sftpBigShl1(r);
            if((d[i]>>b)&1){ if(r.empty()) r.assign(1,1); else r.back()|=1; }
            if(sftpBigCmp(r,m)>=0) sftpBigSub(r,m);
        }
    sftpBigStrip(r);
    if(r.empty()) r.assign(1,0);
    return r;
}
static void sftpDerLen(std::string& out,size_t n){
    if(n<128){ out.push_back((char)n); return; }
    std::string lb;
    while(n){ lb.insert(lb.begin(),(char)(n&0xFF)); n>>=8; }
    out.push_back((char)(0x80|lb.size()));
    out.append(lb);
}
static void sftpDerInt(std::string& out,const SftpBig& v){
    SftpBig b=v; sftpBigStrip(b);
    if(b.empty()) b.assign(1,0);
    std::string body;
    if(b[0]&0x80) body.push_back((char)0);      // keep it positive
    body.append((const char*)b.data(),b.size());
    out.push_back((char)0x02);
    sftpDerLen(out,body.size());
    out.append(body);
}
// Returns false for anything that is not an unencrypted OpenSSH RSA key
// (encrypted keys, ECDSA/Ed25519, PEM files, truncated blobs).
static bool sftpOpenSshRsaToPem(const std::string& keyText,std::string& pem,std::string& pubLine){
    static const char* BEGIN="-----BEGIN OPENSSH PRIVATE KEY-----";
    static const char* END="-----END OPENSSH PRIVATE KEY-----";
    size_t b=keyText.find(BEGIN);
    if(b==std::string::npos) return false;
    b+=strlen(BEGIN);
    size_t e=keyText.find(END,b);
    if(e==std::string::npos) return false;
    std::string blob=sftpB64Decode(keyText.substr(b,e-b));
    if(blob.size()<15||memcmp(blob.data(),"openssh-key-v1",14)!=0||blob[14]!=0) return false;
    size_t p=15; bool bad=false;
    auto u32=[&]()->uint32_t{
        if(p+4>blob.size()){ bad=true; return 0; }
        uint32_t v=((unsigned char)blob[p]<<24)|((unsigned char)blob[p+1]<<16)|
                   ((unsigned char)blob[p+2]<<8)|(unsigned char)blob[p+3];
        p+=4; return v;
    };
    auto str=[&]()->std::string{
        uint32_t n=u32();
        if(bad||p+n>blob.size()){ bad=true; return std::string(); }
        std::string r=blob.substr(p,n); p+=n; return r;
    };
    std::string cipher=str(), kdf=str(); str();   // kdfoptions
    if(bad||cipher!="none"||kdf!="none") return false;
    if(u32()!=1) return false;                   // exactly one key
    std::string pubBlob=str();
    std::string priv=str();
    if(bad||pubBlob.empty()||priv.empty()) return false;
    size_t q=0;
    auto pu32=[&]()->uint32_t{
        if(q+4>priv.size()){ bad=true; return 0; }
        uint32_t v=((unsigned char)priv[q]<<24)|((unsigned char)priv[q+1]<<16)|
                   ((unsigned char)priv[q+2]<<8)|(unsigned char)priv[q+3];
        q+=4; return v;
    };
    auto pstr=[&]()->std::string{
        uint32_t n=pu32();
        if(bad||q+n>priv.size()){ bad=true; return std::string(); }
        std::string r=priv.substr(q,n); q+=n; return r;
    };
    pu32(); pu32();                              // check ints
    std::string keyType=pstr();
    if(bad||keyType!="ssh-rsa") return false;
    auto mp=[&]()->SftpBig{ std::string s=pstr(); return SftpBig(s.begin(),s.end()); };
    SftpBig n=mp(),ee=mp(),d=mp(),iqmp=mp(),pp=mp(),qq=mp();
    std::string comment=pstr();
    if(bad||n.empty()||ee.empty()||d.empty()||pp.empty()||qq.empty()) return false;
    // PKCS#1 needs the CRT exponents libssh2 does not store in the blob.
    SftpBig pm1=pp,qm1=qq;
    pm1.back()-=1; qm1.back()-=1;
    SftpBig dmp1=sftpBigMod(d,pm1), dmq1=sftpBigMod(d,qm1);
    std::string body;
    sftpDerInt(body,SftpBig(1,0));
    sftpDerInt(body,n); sftpDerInt(body,ee); sftpDerInt(body,d);
    sftpDerInt(body,pp); sftpDerInt(body,qq);
    sftpDerInt(body,dmp1); sftpDerInt(body,dmq1); sftpDerInt(body,iqmp);
    std::string der; der.push_back((char)0x30);
    sftpDerLen(der,body.size());
    der.append(body);
    std::string b64=sftpB64Encode((const unsigned char*)der.data(),der.size());
    pem="-----BEGIN RSA PRIVATE KEY-----\n";
    for(size_t i=0;i<b64.size();i+=64) pem+=b64.substr(i,64)+"\n";
    pem+="-----END RSA PRIVATE KEY-----\n";
    // One-line OpenSSH public key built from the blob embedded in the file.
    pubLine=keyType+" "+sftpB64Encode((const unsigned char*)pubBlob.data(),pubBlob.size());
    if(!comment.empty()) pubLine+=" "+comment;
    pubLine+="\n";
    return true;
}
static bool sftpLoadOpenSshRsaKey(const std::string& keyPath,std::string& pem,std::string& pubLine){
    HANDLE f=CreateFileW(utf8ToWide(keyPath).c_str(),GENERIC_READ,FILE_SHARE_READ,
                         nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    std::string text; char buf[4096]; DWORD got=0;
    while(ReadFile(f,buf,sizeof(buf),&got,nullptr)&&got>0) text.append(buf,got);
    CloseHandle(f);
    return sftpOpenSshRsaToPem(text,pem,pubLine);
}

// Authenticate `sess` as an explicit account. Parameterised so the jump host and
// the target can use different credentials (P0: the old code always authenticated
// with the TARGET user/password, leaking the target password to the jump host).
// S-04: PKCS#11 token auth is configured per tab but the in-tree libssh2 build
// exposes no PKCS#11 API, so we fall back to key/password auth.
static bool sftpAuthAs(LIBSSH2_SESSION* sess, const std::string& user, std::string& pass,
                       bool useKey, const std::string& keyPath, const std::string& certPath,
                       const std::string& hostPort, std::string& why, HWND hwnd){
    SftpAuthUiCtx uiCtx; uiCtx.hwnd=hwnd;
    SftpAuthUiGuard uiGuard(&uiCtx);
    dbgLine("SFTP-AUTH","user="+user+" useKey="+std::to_string((int)useKey)+
            " keyPath=["+keyPath+"] cert=["+certPath+"] passlen="+std::to_string(pass.size()));
    // 1) 公钥：仅当会话选用公钥。craftShell 的教训是不要盲试公钥——堡垒机的
    //    失败次数上限很低，多余的 publickey 失败会直接触发断连。
    if(useKey && !keyPath.empty()){
        // S-05: OpenSSH CA certificate auth. A configured user certificate
        // (cert-v01, e.g. id_ed25519-cert.pub) is passed as the public-key file
        // with keyPath as the private key; libssh2 signs with the certificate.
        if(!certPath.empty()){
            int rc=libssh2_userauth_publickey_fromfile(sess, user.c_str(),
                    certPath.c_str(), keyPath.c_str(), nullptr);
            dbgLine("SFTP-AUTH","cert pubkey rc="+std::to_string(rc)+" err="+sftpLastErr(sess));
            if(rc == 0) return true;
            // Fall through: some servers expect plain key auth even with a cert.
        }
        std::string pem, pubLine;
        if(sftpLoadOpenSshRsaKey(keyPath, pem, pubLine)){
            int rc=libssh2_userauth_publickey_frommemory(sess, user.c_str(), user.size(),
                    pubLine.data(), pubLine.size(), pem.data(), pem.size(), nullptr);
            dbgLine("SFTP-AUTH","openssh pubkey rc="+std::to_string(rc)+" err="+sftpLastErr(sess));
            if(rc == 0) return true;
        } else {
            // PEM private key: libssh2 cannot derive the public key from a PKCS#1
            // blob, so prefer the companion .pub file when it exists.
            std::string pubPath=keyPath+".pub";
            std::wstring pubW=utf8ToWide(pubPath);
            const char* pubUse=(GetFileAttributesW(pubW.c_str())!=INVALID_FILE_ATTRIBUTES)
                               ? pubPath.c_str() : keyPath.c_str();
            int rc=libssh2_userauth_publickey_fromfile(sess, user.c_str(),
                    pubUse, keyPath.c_str(), nullptr);
            dbgLine("SFTP-AUTH","pubkey rc="+std::to_string(rc)+" err="+sftpLastErr(sess));
            if(rc == 0) return true;
        }
    }
    // 2) 密码：没有保存密码时弹窗索取（同 Xshell/Xftp 的连接时密码框）。
    //    堡垒机是 password → keyboard-interactive(OTP) 两步认证，必须先把
    //    password 走完，服务器才会发验证码挑战。旧代码在没有密码时直接发
    //    keyboard-interactive，被服务器以 USERAUTH_FAILURE 拒绝。
    bool passwordRejected=false;
    // craftShell parity: the session's configured public key can fail (e.g. the
    // bastion does not accept ga_rsa). We MUST then ask the user again — otherwise
    // pass stays empty, the password step below is skipped, and a blind
    // keyboard-interactive attempt surfaces a raw "-18" with no chance to retype
    // anything (exactly what a double-click on a key-based, password-less session
    // used to do). Preselect Password so we never silently retry the same key.
    bool keyFailed = useKey && !keyPath.empty() && !libssh2_userauth_authenticated(sess);
    if(keyFailed) dbgLine("SFTP-AUTH","configured key rejected, falling back to auth dialog");
    if(!libssh2_userauth_authenticated(sess) && pass.empty()){
        SftpAuthChoice ch=sftpAskAuth(sess,user,hostPort,
                                       keyFailed?false:useKey, keyFailed?std::string():keyPath);
        if(ch.cancelled){ uiCtx.cancelled=true; why="authentication cancelled by user"; return false; }
        if(ch.method==1 && !ch.keyPath.empty()){
            std::string chosenKey=ch.keyPath;   // keyPath param is const&
            std::string pem, pubLine;
            const char* kp=ch.keyPass.empty()?nullptr:ch.keyPass.c_str();
            if(sftpLoadOpenSshRsaKey(chosenKey,pem,pubLine)){
                int rc=libssh2_userauth_publickey_frommemory(sess,user.c_str(),user.size(),
                        pubLine.data(),pubLine.size(),pem.data(),pem.size(),kp);
                dbgLine("SFTP-AUTH","dialog pubkey rc="+std::to_string(rc)+" err="+sftpLastErr(sess));
                if(rc==0) return true;
                passwordRejected=true;
            } else {
                std::string pubPath=chosenKey+".pub";
                std::wstring pubW=utf8ToWide(pubPath);
                const char* pubUse=(GetFileAttributesW(pubW.c_str())!=INVALID_FILE_ATTRIBUTES)
                                   ?pubPath.c_str():chosenKey.c_str();
                int rc=libssh2_userauth_publickey_fromfile(sess,user.c_str(),pubUse,
                        chosenKey.c_str(),kp);
                dbgLine("SFTP-AUTH","dialog pubkey file rc="+std::to_string(rc)+" err="+sftpLastErr(sess));
                if(rc==0) return true;
                passwordRejected=true;
            }
        } else if(ch.method==0){
            pass=ch.password;                    // written back through ref (see sftpAuth)
            g_sftp.rememberPass=ch.remember;     // caller persists on success
        } else {
            pass.clear();                        // kbint: let sftpKbdCb ask
        }
    }
    if(!libssh2_userauth_authenticated(sess) && !pass.empty()){
        int rc=libssh2_userauth_password(sess, user.c_str(), pass.c_str());
        dbgLine("SFTP-AUTH","password rc="+std::to_string(rc)+" err="+sftpLastErr(sess));
        if(rc == 0) return true;
        passwordRejected=true;
    }
    // 3) keyboard-interactive: the OTP/MFA second stage. Aligned with
    //    craftShell: even if password was rejected, still attempt kbint — a
    //    bastion (JumpServer) reports password as failed but immediately sends
    //    the OTP challenge next. The challenge flag, not passwordRejected,
    //    decides whether an MFA dialog is shown (sftpKbdCb sets challenged only
    //    when the server really asked). Never pre-query userauth_list: it
    //    breaks the read state machine on some servers (craftShell 11/18).
    if(!libssh2_userauth_authenticated(sess) && !uiCtx.cancelled)
        libssh2_userauth_keyboard_interactive_ex(sess,user.c_str(),
            (unsigned int)user.size(),sftpKbdCb);
    if(libssh2_userauth_authenticated(sess)) return true;
    // Error classification mirrors craftShell: do NOT surface sftpLastErr when
    // a challenge or a password rejection already explains the failure — the
    // blind kbint attempt overwrites last_error with a misleading message.
    if(uiCtx.challenged)
        why = uiCtx.answered
            ? "MFA verification code rejected by server (check the code is correct and not expired)"
            : "MFA verification code not entered or cancelled (server requested keyboard-interactive verification)";
    else if(passwordRejected)
        why="password authentication failed: server rejected the password (wrong password, or account locked / too many failed attempts by the bastion host); no further verification challenge was sent";
    else if(uiCtx.cancelled) why="authentication cancelled by user";
    else why="authentication failed (" + sftpLastErr(sess) + ")";
    return false;
}

// Authenticate the target session with the per-tab auth snapshot (B-11).
static bool sftpAuth(LIBSSH2_SESSION* sess, std::string& why, HWND hwnd){
    const TabCtx& tc=curCtx();
    return sftpAuthAs(sess, g_sftp.user, g_sftp.pass, tc.useKey, tc.keyPath, tc.certPath,
                      g_sftp.host + ":" + std::to_string(g_sftp.port), why, hwnd);
}

// Connect (or reconnect) the persistent SFTP session. Returns true if a live
// session is ready; `why` carries a human-readable reason on failure.
static bool sftpConnect(HWND hwnd, std::string& why){
    sftpCsLock();
    if(g_sftp.connected && g_sftp.sess && g_sftp.sftp){
        sftpCsUnlock();
        return true;
    }
    if(g_sftp.sess) libssh2_session_disconnect_ex(g_sftp.sess, SSH_DISCONNECT_BY_APPLICATION, "bye", "");
    if(g_sftp.sftp) libssh2_sftp_shutdown(g_sftp.sftp);
    if(g_sftp.sess) libssh2_session_free(g_sftp.sess);
    if(g_sftp.sock != INVALID_SOCKET) closesocket(g_sftp.sock);
    // macdonald-15: free any previous jump-host session before reconnecting.
    if(g_sftp.jumpCh){ libssh2_channel_close(g_sftp.jumpCh); libssh2_channel_free(g_sftp.jumpCh); g_sftp.jumpCh = nullptr; }
    if(g_sftp.jumpSess){ libssh2_session_disconnect_ex(g_sftp.jumpSess, SSH_DISCONNECT_BY_APPLICATION, "bye", ""); libssh2_session_free(g_sftp.jumpSess); g_sftp.jumpSess = nullptr; }
    if(g_sftp.jumpSock != INVALID_SOCKET){ closesocket(g_sftp.jumpSock); g_sftp.jumpSock = INVALID_SOCKET; }
    g_sftp.sftp = nullptr; g_sftp.sess = nullptr; g_sftp.sock = INVALID_SOCKET;
    g_sftp.connected = false;

    // macdonald-15 (ProxyJump): when a jump host is configured, open a session
    // to the jump host and tunnel the target SSH connection through a
    // direct-tcpip channel. Otherwise (or when no jump host is set) dial the
    // target directly, optionally through a SOCKS proxy (T-11).
    g_sftp.jumpCtx.jumpSess = nullptr;
    g_sftp.jumpCtx.jumpCh = nullptr;
    const std::string& jumpHost = curCtx().jumpHost;   // B-11 per-tab snapshot
    bool useJump = !jumpHost.empty();
    SOCKET s = INVALID_SOCKET;
    LIBSSH2_SESSION* sess = nullptr;
    if(useJump){
        // 1) Connect + authenticate the jump host.
        if(g_socksVer != 0 && !proxyExcluded(jumpHost))
            s = socksConnect(jumpHost, curCtx().jumpPort, why);
        else
            s = sftpTcpConnect(jumpHost, curCtx().jumpPort, why);
        if(s == INVALID_SOCKET){ sftpCsUnlock(); return false; }
        LIBSSH2_SESSION* jSess = libssh2_session_init();
        if(!jSess){ closesocket(s); why = "jump libssh2 session init failed"; sftpCsUnlock(); return false; }
        libssh2_session_set_blocking(jSess, 1);
        libssh2_session_set_timeout(jSess, 20000);
        if(libssh2_session_handshake(jSess, s) != 0){
            why = "jump SSH handshake failed: " + sftpLastErr(jSess);
            libssh2_session_free(jSess); closesocket(s); sftpCsUnlock(); return false;
        }
        // P0: the jump host is a separate trust boundary. Verify its host key just
        // like the target instead of blindly trusting it (MITM on the first hop).
        {
            std::string jhp = jumpHost + ":" + std::to_string(curCtx().jumpPort);
            if(!sftpCheckHostKey(jSess, jhp, why)){
                libssh2_session_disconnect_ex(jSess, SSH_DISCONNECT_BY_APPLICATION, "jump host key rejected", "");
                libssh2_session_free(jSess); closesocket(s); sftpCsUnlock(); return false;
            }
        }
        // P0: authenticate AS the jump account. Reusing the target credentials here
        // sent the target password to the jump host. Only reuse them when the jump
        // user is the same account (or unset, preserving old configurations).
        {
            const TabCtx& jc = curCtx();
            std::string jUser = jc.jumpUser.empty() ? g_sftp.user : jc.jumpUser;
            bool sameAcct = (jUser == g_sftp.user);
            // Prefer the dedicated jump password. Only when it is unset and the
            // jump account is the same as the target do we reuse the target
            // password/keys (a different account must never receive them).
            std::string jPass = !jc.jumpPass.empty() ? jc.jumpPass
                                : (sameAcct ? g_sftp.pass : std::string());
            if(!sftpAuthAs(jSess, jUser, jPass,
                           sameAcct && jc.useKey,
                           sameAcct ? jc.keyPath  : std::string(),
                           sameAcct ? jc.certPath : std::string(),
                           jumpHost + ":" + std::to_string(jc.jumpPort), why, hwnd)){
                libssh2_session_disconnect_ex(jSess, SSH_DISCONNECT_BY_APPLICATION, "jump auth failed", "");
                libssh2_session_free(jSess); closesocket(s); sftpCsUnlock(); return false;
            }
        }
        // 2) Open a direct-tcpip channel to the real target.
        LIBSSH2_CHANNEL* jCh = libssh2_channel_direct_tcpip(jSess, g_sftp.host.c_str(), g_sftp.port);
        if(!jCh){
            why = "jump direct-tcpip failed: " + sftpLastErr(jSess);
            libssh2_session_disconnect_ex(jSess, SSH_DISCONNECT_BY_APPLICATION, "jump tunnel failed", "");
            libssh2_session_free(jSess); closesocket(s); sftpCsUnlock(); return false;
        }
        // 3) The target session carries its transport over the jump channel.
        g_sftp.jumpCtx.jumpSess = jSess; g_sftp.jumpCtx.jumpCh = jCh;
        sess = libssh2_session_init_ex(nullptr, nullptr, nullptr, &g_sftp.jumpCtx);
        if(!sess){
            why = "target libssh2 session init failed";
            libssh2_channel_close(jCh); libssh2_channel_free(jCh);
            libssh2_session_disconnect_ex(jSess, SSH_DISCONNECT_BY_APPLICATION, "bye", "");
            libssh2_session_free(jSess); closesocket(s);
            g_sftp.jumpCtx.jumpSess = nullptr; g_sftp.jumpCtx.jumpCh = nullptr;
            sftpCsUnlock(); return false;
        }
        libssh2_session_set_blocking(sess, 1);
        libssh2_session_set_timeout(sess, 20000);
        libssh2_session_callback_set(sess, LIBSSH2_CALLBACK_SEND, (libssh2_cb_generic*)jumpSendCb);
        libssh2_session_callback_set(sess, LIBSSH2_CALLBACK_RECV, (libssh2_cb_generic*)jumpRecvCb);
        if(libssh2_session_handshake(sess, LIBSSH2_INVALID_SOCKET) != 0){
            why = "target SSH handshake failed: " + sftpLastErr(sess);
            libssh2_session_free(sess);
            libssh2_channel_close(jCh); libssh2_channel_free(jCh);
            libssh2_session_disconnect_ex(jSess, SSH_DISCONNECT_BY_APPLICATION, "bye", "");
            libssh2_session_free(jSess); closesocket(s);
            g_sftp.jumpCtx.jumpSess = nullptr; g_sftp.jumpCtx.jumpCh = nullptr;
            sftpCsUnlock(); return false;
        }
        // S-06: verify the TARGET host key (over the jump channel) before auth.
        { std::string hp = g_sftp.host + ":" + std::to_string(g_sftp.port);
          if(!sftpCheckHostKey(sess, hp, why)){
              libssh2_session_disconnect_ex(sess, SSH_DISCONNECT_BY_APPLICATION, "host key rejected", "");
              libssh2_session_free(sess);
              libssh2_channel_close(jCh); libssh2_channel_free(jCh);
              libssh2_session_disconnect_ex(jSess, SSH_DISCONNECT_BY_APPLICATION, "bye", "");
              libssh2_session_free(jSess); closesocket(s);
              g_sftp.jumpCtx.jumpSess = nullptr; g_sftp.jumpCtx.jumpCh = nullptr;
              sftpCsUnlock(); return false;
          } }
    } else {
        // No jump host: direct (or via proxy) TCP connect.
        if(g_socksVer != 0 && !proxyExcluded(g_sftp.host))
            s = socksConnect(g_sftp.host, g_sftp.port, why);
        else
            s = sftpTcpConnect(g_sftp.host, g_sftp.port, why);
        if(s == INVALID_SOCKET){ sftpCsUnlock(); return false; }
        dbgLine("SFTP-CONN","TCP connected, starting handshake");
        sess = libssh2_session_init();
        if(!sess){ closesocket(s); why = "libssh2 session init failed"; sftpCsUnlock(); return false; }
        libssh2_session_set_blocking(sess, 1);
        libssh2_session_set_timeout(sess, 20000);
        if(libssh2_session_handshake(sess, s) != 0){
            why = "SSH handshake failed: " + sftpLastErr(sess);
            dbgLine("SFTP-CONN","handshake FAILED: "+why);
            libssh2_session_free(sess); closesocket(s); sftpCsUnlock(); return false;
        }
        dbgLine("SFTP-CONN","handshake done, checking host key");
        // S-06: verify the target host key before authenticating.
        { std::string hp = g_sftp.host + ":" + std::to_string(g_sftp.port);
          if(!sftpCheckHostKey(sess, hp, why)){
              dbgLine("SFTP-CONN","host key check returned false: "+why);
              libssh2_session_disconnect_ex(sess, SSH_DISCONNECT_BY_APPLICATION, "host key rejected", "");
              libssh2_session_free(sess); closesocket(s); sftpCsUnlock(); return false;
          } }
        dbgLine("SFTP-CONN","host key ok, authenticating");
    }
    if(!sftpAuth(sess, why, hwnd)){
        dbgLine("SFTP-CONN","auth failed: "+why);
        libssh2_session_disconnect_ex(sess, SSH_DISCONNECT_BY_APPLICATION, "auth failed", "");
        libssh2_session_free(sess);
        if(useJump){
            libssh2_channel_close(g_sftp.jumpCtx.jumpCh); libssh2_channel_free(g_sftp.jumpCtx.jumpCh);
            libssh2_session_disconnect_ex(g_sftp.jumpCtx.jumpSess, SSH_DISCONNECT_BY_APPLICATION, "bye", "");
            libssh2_session_free(g_sftp.jumpCtx.jumpSess); closesocket(s); 
        } else { closesocket(s); }
        g_sftp.jumpCtx.jumpSess = nullptr; g_sftp.jumpCtx.jumpCh = nullptr;
        sftpCsUnlock(); return false;
    }
    dbgLine("SFTP-CONN","auth ok, initializing SFTP subsystem");
    LIBSSH2_SFTP* sftp = libssh2_sftp_init(sess);
    if(!sftp){
        why = "SFTP subsystem init failed: " + sftpLastErr(sess);
        libssh2_session_disconnect_ex(sess, SSH_DISCONNECT_BY_APPLICATION, "sftp init failed", "");
        libssh2_session_free(sess);
        if(useJump){
            libssh2_channel_close(g_sftp.jumpCtx.jumpCh); libssh2_channel_free(g_sftp.jumpCtx.jumpCh);
            libssh2_session_disconnect_ex(g_sftp.jumpCtx.jumpSess, SSH_DISCONNECT_BY_APPLICATION, "bye", "");
            libssh2_session_free(g_sftp.jumpCtx.jumpSess); closesocket(s);
        } else { closesocket(s); }
        g_sftp.jumpCtx.jumpSess = nullptr; g_sftp.jumpCtx.jumpCh = nullptr;
        sftpCsUnlock(); return false;
    }
    g_sftp.sock = s; g_sftp.sess = sess; g_sftp.sftp = sftp;
    g_sftp.jumpSess = g_sftp.jumpCtx.jumpSess; g_sftp.jumpCh = g_sftp.jumpCtx.jumpCh;
    // P0#5: `s` is the single TCP socket that backs the session. With ProxyJump
    // it is the socket to the jump host, but the target session is carried over
    // a direct-tcpip channel on that same socket, so there is only ONE handle to
    // own. Storing it in jumpSock as well made sftpDisconnect() close it twice
    // and could close an unrelated socket that reused the handle value.
    g_sftp.jumpSock = INVALID_SOCKET;
    g_sftp.connected = true;
    dbgLine("SFTP-CONN","connected OK, host="+g_sftp.host+":"+std::to_string(g_sftp.port));
    // P-07: enable libssh2 keep-alive so a long-idle session is kept alive at the
    // SSH transport layer (the old code had no SFTP keep-alive at all).
    libssh2_keepalive_config(sess, 1, 30);
    sftpCsUnlock();
    postLog(hwnd, useJump ? ("SFTP connected via jump " + jumpHost + " -> " + g_sftp.host + " (libssh2, in-process)")
                         : ("SFTP connected (libssh2, in-process): " + g_sftp.host));
    // S-04: PKCS#11 is configurable but the in-tree libssh2 build has no PKCS#11
    // API; note the fallback so the user is not misled into thinking token auth
    // was used.
    if(curCtx().usePkcs11 && !curCtx().pkcs11Path.empty())
        postLog(hwnd, "PKCS#11 token auth requested ("+curCtx().pkcs11Path+") but this libssh2 build has no PKCS#11 support; authenticated with key/password.");
    return true;
}

// Close and free the persistent session.
static void sftpDisconnect(){
    sftpCsLock();
    if(g_sftp.sftp){ libssh2_sftp_shutdown(g_sftp.sftp); g_sftp.sftp = nullptr; }
    if(g_sftp.sess){ libssh2_session_disconnect_ex(g_sftp.sess, SSH_DISCONNECT_BY_APPLICATION, "bye", ""); libssh2_session_free(g_sftp.sess); g_sftp.sess = nullptr; }
    // macdonald-15: tear down the jump-host session after the target session.
    if(g_sftp.jumpCh){ libssh2_channel_close(g_sftp.jumpCh); libssh2_channel_free(g_sftp.jumpCh); g_sftp.jumpCh = nullptr; }
    if(g_sftp.jumpSess){ libssh2_session_disconnect_ex(g_sftp.jumpSess, SSH_DISCONNECT_BY_APPLICATION, "bye", ""); libssh2_session_free(g_sftp.jumpSess); g_sftp.jumpSess = nullptr; }
    g_sftp.jumpCtx.jumpSess = nullptr; g_sftp.jumpCtx.jumpCh = nullptr;
    if(g_sftp.sock != INVALID_SOCKET){ closesocket(g_sftp.sock); g_sftp.sock = INVALID_SOCKET; }
    if(g_sftp.jumpSock != INVALID_SOCKET){ closesocket(g_sftp.jumpSock); g_sftp.jumpSock = INVALID_SOCKET; }
    g_sftp.connected = false;
    sftpCsUnlock();
}

// P0#15: SSH transport keep-alive. Called on the worker thread only — the old
// UI-timer path held sftpCsLock() on the UI thread and froze the window while a
// transfer owned the session. TryEnter skips the tick instead of waiting.
static void sftpKeepAlive(){
    if(!g_sftp.connected || !g_sftp.sess) return;
    if(!TryEnterCriticalSection(&g_sftp.cs)) return;   // transfer in progress
    int secsNext=0;
    libssh2_keepalive_send(g_sftp.sess,&secsNext);
    LeaveCriticalSection(&g_sftp.cs);
}

// Connectivity/auth probe with a human-readable reason (kept name for callers).
static bool sftpTest(HWND hwnd, std::string& why){
    return sftpConnect(hwnd, why);
}

// ---- JumpServer asset enumeration (方案 B) ---------------------------------
// Called on the WORKER thread after a successful connect. A bastion's SFTP root
// has virtual folders "Favorite" (assets one level down) and "Default" (groups
// one level down, assets two levels down). Enumerate a bounded set so a large
// asset tree cannot stall the connection. Results go back via WM_APP_ASSETS;
// never touch UI globals here.
static bool sftpList(HWND hwnd, const std::string& rdir, std::vector<FileInfo>& out); // fwd
static void sftpEnumAssets(HWND hwnd, std::vector<AssetEntry>& out){
    out.clear();
    if(!g_sftp.connected) return;
    const int kMaxAssets=200;
    auto addDirs=[&](const std::string& dir,const std::string& group){
        std::vector<FileInfo> lst;
        if(!sftpList(hwnd,dir,lst)) return;
        for(const FileInfo& fi:lst){
            if(!fi.isDir || fi.name=="." || fi.name=="..") continue;
            if((int)out.size()>=kMaxAssets) return;
            std::string p=(dir=="/"?"/":dir+"/")+fi.name;
            out.push_back({group,fi.name,p});
        }
    };
    // Favorite: assets directly under /Favorite.
    addDirs("/Favorite","Favorite");
    // Default: /Default/<group>/<asset> — enumerate each group (bounded).
    std::vector<FileInfo> groups;
    if(sftpList(hwnd,"/Default",groups)){
        int nGroup=0;
        for(const FileInfo& g:groups){
            if(!g.isDir || g.name=="." || g.name=="..") continue;
            if(nGroup++>=12 || (int)out.size()>=kMaxAssets) break;
            addDirs("/Default/"+g.name,g.name);
        }
    }
    dbgLine("SFTP-ASSETS","enumerated "+std::to_string(out.size())+" assets");
}

// Convert a libssh2 LIBSSH2_SFTP_ATTRIBUTES entry into the shared FileInfo.
static void sftpAttrToFileInfo(const std::string& name, LIBSSH2_SFTP_ATTRIBUTES& a, FileInfo& fi){
    // P0#5: remote names can still carry characters that are illegal on Windows
    // (backslash, colon, *, ?, etc.). Sanitize once so the local file path
    // constructed later cannot be tricked into escaping g_localDir.
    fi.name = sanitizeFilename(name);
    fi.size = a.filesize;
    fi.isDir = (a.permissions & LIBSSH2_SFTP_S_IFMT) == LIBSSH2_SFTP_S_IFDIR;
    fi.isLink = (a.permissions & LIBSSH2_SFTP_S_IFMT) == LIBSSH2_SFTP_S_IFLNK;
    // mtime: libssh2 gives seconds since epoch -> FILETIME 64-bit (100ns since 1601)
    if(a.mtime){
        unsigned long long secs = a.mtime;
        unsigned long long ft = (secs + 11644473600ULL) * 10000000ULL;
        fi.mtime = ft;
        FILETIME f{}; f.dwLowDateTime = (DWORD)(ft & 0xFFFFFFFF); f.dwHighDateTime = (DWORD)(ft >> 32);
        SYSTEMTIME st{}; FileTimeToSystemTime(&f, &st);
        char db[40]; sprintf(db, "%04d-%02d-%02d %02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
        fi.date = db;
    }
    // Xftp 对齐：属性列 = 符号权限串(drwxr-xr-x)，所有者/权限列 = "uid/gid 0NNN"
    if(a.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS){
        unsigned long p = a.permissions & 07777;
        char oct[8]; sprintf(oct, "%03lo", p);
        // 拼 10 字符符号串：类型 + rwxrwxrwx
        char sym[11]; sym[0] = fi.isDir ? 'd' : fi.isLink ? 'l' : '-';
        static const char* rwx = "rwxrwxrwx";
        for(int i=0;i<9;++i) sym[1+i] = (p >> (8-i)) & 1 ? rwx[i] : '-';
        sym[10]=0;
        fi.perms = sym;
        char ow[32]; sprintf(ow, "%lu/%lu %s", (unsigned long)a.uid, (unsigned long)a.gid, oct);
        fi.owner = ow;
    }
}

// List a remote directory using the SFTP readdir API (no `ls -l` parsing).
static bool sftpList(HWND hwnd, const std::string& rdir, std::vector<FileInfo>& out){
    out.clear();
    if(!sftpNameSafe(rdir)){ postLog(hwnd, "SFTP: unsafe directory name"); return false; }
    std::string why;
    if(!sftpConnect(hwnd, why)){ postLog(hwnd, "SFTP list: not connected (" + why + ")"); return false; }
    sftpCsLock();
    bool ok = false;
    { FILE* f=diagOpen("craftFtp_debug.log","a");
      if(f){ fprintf(f,"[sftpList] opendir rdir=[%s] sftp=%p sess=%p connected=%d\n",
        rdir.c_str(), (void*)g_sftp.sftp, (void*)g_sftp.sess, (int)g_sftp.connected); fclose(f); } }
    LIBSSH2_SFTP_HANDLE* dir = libssh2_sftp_opendir(g_sftp.sftp, rdir.c_str());
    if(dir){
        char namebuf[512];
        LIBSSH2_SFTP_ATTRIBUTES a;
        for(;;){
            int rc = libssh2_sftp_readdir_ex(dir, namebuf, sizeof(namebuf), nullptr, 0, &a);
            if(rc <= 0) break;
            std::string n(namebuf, rc);
            if(n.empty() || n == "." || n == "..") continue;
            FileInfo fi; sftpAttrToFileInfo(n, a, fi);
            // readdir_ex reports a symlink's OWN attributes (S_IFLNK), so a
            // symlink pointing at a directory (e.g. /sbin -> /usr/sbin) shows
            // isDir=false and gets a blank file glyph. Follow the link with a
            // stat() here (worker thread, under the same per-tab lock) and mark
            // it as a directory when the target is one. isLink stays true so the
            // Type column can still say "shortcut".
            if(fi.isLink && !fi.isDir){
                std::string full = rdir=="/" ? "/"+n : rdir+"/"+n;
                LIBSSH2_SFTP_ATTRIBUTES ta{};
                if(libssh2_sftp_stat(g_sftp.sftp, full.c_str(), &ta)==0 &&
                   (ta.permissions & LIBSSH2_SFTP_S_IFMT)==LIBSSH2_SFTP_S_IFDIR){
                    fi.isDir=true;
                }
            }
            out.push_back(fi);
        }
        libssh2_sftp_closedir(dir);
        ok = true;
    } else {
        postLog(hwnd, "SFTP list: cannot open " + rdir + " (" + sftpLastErr(g_sftp.sess) + ")");
    }
    sftpCsUnlock();
    if(!g_showHidden){
        std::vector<FileInfo> vis;
        for(auto& f : out) if(f.name.empty() || f.name[0] != '.') vis.push_back(f);
        out.swap(vis);
    }
    postLog(hwnd, "SFTP listed " + rdir + " (" + std::to_string(out.size()) + " items)");
    return ok;
}

// Stat through the same per-tab libssh2 lock as all other session calls.
static bool sftpStat(const std::string& path, LIBSSH2_SFTP_ATTRIBUTES& a){
    if(!g_sftp.sftp) return false;
    sftpCsLock();
    int rc=libssh2_sftp_stat(g_sftp.sftp,path.c_str(),&a);
    sftpCsUnlock();
    return rc==0;
}

// T-03/T-09: download with optional resume and progress. `taskId` is the queue
// row id (0 = no progress reporting). `knownSize` is the remote file size when
// known (0 = unknown); used to build the progress denominator.
static bool sftpGet(HWND hwnd, const std::string& rfile, const std::string& lfile,
                    const std::string& name, int taskId = 0, unsigned long long knownSize = 0,
                    int existMode = 0) {
    if(!sftpNameSafe(rfile) || !sftpNameSafe(lfile)){ postLog(hwnd, "SFTP: unsafe path"); setXferErr(S_R_UNSAFE, rfile); return false; }
    std::string why;
    if(!sftpConnect(hwnd, why)){ postLog(hwnd, "SFTP download: not connected (" + why + ")"); setXferErr(S_R_NOTCONN, why); return false; }
    // Determine remote size (for progress + resume) via stat.
    unsigned long long tsize = knownSize;
    bool resume = existMode==XFER_EXIST_RESUME ||
                  (existMode==XFER_EXIST_DEFAULT && g_resume != 0);
    if(existMode==XFER_EXIST_OVERWRITE) resume=false;
    unsigned long long offset = 0;
    if(resume){
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        if(GetFileAttributesExW(utf8ToWide(lfile).c_str(), GetFileExInfoStandard, &fa)){
            unsigned long long sz = ((unsigned long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
            offset = sz;
        }
    }
    if(!tsize){
        LIBSSH2_SFTP_ATTRIBUTES a{};
        // H-12: libssh2_sftp_stat touches the same session as the transfer
        // threads, so it must hold sftpCsLock just like every other call.
        if(sftpStat(rfile,a)) tsize = a.filesize;
    }
    if(offset && tsize && offset>=tsize) offset=0;
    if(offset && !tsize){
        postLog(hwnd,"SFTP: remote size unavailable; restarting download from scratch");
        offset=0;
    }

    sftpCsLock();
    unsigned long flags = LIBSSH2_FXF_READ;
    LIBSSH2_SFTP_HANDLE* fh = libssh2_sftp_open(g_sftp.sftp, rfile.c_str(), flags, 0);
    if(!fh){ postLog(hwnd, "SFTP download: cannot open " + rfile + " (" + sftpLastErr(g_sftp.sess) + ")"); setXferErr(S_R_REMOTEOPEN, sftpLastErr(g_sftp.sess)); sftpCsUnlock(); return false; }
    if(offset) libssh2_sftp_seek64(fh, offset);
    FILE* fp = _wfopen(utf8ToWide(lfile).c_str(), offset ? L"ab" : L"wb");
    if(!fp){ libssh2_sftp_close_handle(fh); postLog(hwnd, "SFTP download: cannot write " + lfile); setXferErr(localDirWritable(lfile)?S_R_LOCALCREATE:S_R_LOCALNOWRITE); sftpCsUnlock(); return false; }
    char buf[65536];
    unsigned long long done = offset, fileBytes = 0;
    DWORD t0 = GetTickCount(), lastPost = 0;
    bool ok = true;
    bool cancelled = false;
    LONG csnap = cancelSnapshot();   // P0: abort if the user disconnects mid-transfer
    for(;;){
        if(cancelPending(csnap)){ cancelled = true; break; }
        ssize_t n = libssh2_sftp_read(fh, buf, sizeof(buf));
        if(n == 0) break;
        if(n < 0){ ok = false; postLog(hwnd, "SFTP download: read error " + sftpLastErr(g_sftp.sess)); setXferErr(S_R_REMOTEREAD, sftpLastErr(g_sftp.sess)); break; }
        if(fwrite(buf, 1, (size_t)n, fp) != (size_t)n){ ok = false; postLog(hwnd, "SFTP download: write failed (disk full?)"); setXferErr(S_R_LOCALWRITE); break; }
        done += (unsigned long long)n; fileBytes += (unsigned long long)n;
        rateLimitThrottle((unsigned long long)n);   // I-14 aggregate KB/s cap
        DWORD now = GetTickCount();
        if(now - lastPost >= 100){
            lastPost = now;
            double sec = (now - t0) / 1000.0;
            double kb = sec > 0.01 ? fileBytes / 1024.0 / sec : 0.0;
            postProg(hwnd, taskId, done, tsize, kb);
        }
    }
    int writeErr=ferror(fp);
    if(fclose(fp)!=0) writeErr=1;
    int closeRc=libssh2_sftp_close_handle(fh);
    if(closeRc<0){ ok=false; setXferErr(S_R_REMOTEREAD, sftpLastErr(g_sftp.sess)); }
    if(writeErr){ ok=false; setXferErr(S_R_LOCALWRITE); }
    sftpCsUnlock();
    if(cancelled){ postLog(hwnd, "SFTP download cancelled: " + name); setXferErr(S_R_CANCELLED); ok = false; }
    if(ok && tsize && done!=tsize){
        postLog(hwnd,"SFTP download size mismatch: expected "+std::to_string(tsize)+", got "+std::to_string(done));
        setXferErr(S_R_SIZEMISMATCH, std::to_string(done)+"/"+std::to_string(tsize));
        ok=false;
    }
    if(!ok && !cancelled) postLog(hwnd,"SFTP download incomplete: "+name);
    if(ok){
        char sp[64]; double secs=(GetTickCount()-t0)/1000.0;
        if(secs>0.01) sprintf(sp," at %.1f KB/s",fileBytes/1024.0/secs); else sp[0]=0;
        postLog(hwnd, "SFTP downloaded " + name + " (" + fmtSize(fileBytes) + ")" + sp);
    }
    return ok;
}

// T-03: upload with optional resume (APPE-like via seek on remote handle).
static bool sftpPut(HWND hwnd, const std::string& lfile, const std::string& rfile,
                    const std::string& name, int taskId = 0, unsigned long long knownRemote = 0,
                    int existMode = 0) {
    if(!sftpNameSafe(rfile) || !sftpNameSafe(lfile)){ postLog(hwnd, "SFTP: unsafe path"); setXferErr(S_R_UNSAFE, rfile); return false; }
    std::string why;
    if(!sftpConnect(hwnd, why)){ postLog(hwnd, "SFTP upload: not connected (" + why + ")"); setXferErr(S_R_NOTCONN, why); return false; }
    FILE* fp = _wfopen(utf8ToWide(lfile).c_str(), L"rb");
    if(!fp){ postLog(hwnd, "SFTP upload: cannot read " + lfile); setXferErr(S_R_NOSRC); return false; }
    _fseeki64(fp, 0, SEEK_END);
    __int64 fsz64 = _ftelli64(fp);
    if(fsz64 < 0) fsz64 = 0;
    unsigned long long fsz = (unsigned long long)fsz64;
    unsigned long long offset = 0;
    bool resume = existMode==XFER_EXIST_RESUME ||
                  (existMode==XFER_EXIST_DEFAULT && g_resume != 0);
    if(existMode==XFER_EXIST_OVERWRITE) resume=false;
    if(resume && knownRemote > 0 && knownRemote < fsz){
        offset = knownRemote;
        _fseeki64(fp, (__int64)offset, SEEK_SET);
    } else {
        _fseeki64(fp, 0, SEEK_SET);
    }
    sftpCsLock();
    // B-02: ensure every parent directory of the remote path exists before
    // opening for write. Without this, uploading local foo/bar/baz/file.txt to
    // a remote root that lacks foo/bar/baz fails with "No such file or
    // directory" (the FTP path creates parents via WC_MKDIR, the SFTP path did
    // not). The caller holds the lock, so the helper runs lock-free.
    { std::string rp = rfile; size_t sl = rp.find_last_of('/');
      std::string parent = (sl == std::string::npos) ? "/" : rp.substr(0, sl);
      if(!sftpEnsureRemoteParentLocked(parent)){
          fclose(fp);
          postLog(hwnd, "SFTP upload: cannot create remote parent " + parent + " (" + sftpLastErr(g_sftp.sess) + ")");
          setXferErr(S_R_REMOTEOPEN, parent);
          sftpCsUnlock(); return false;
      } }
    unsigned long flags = LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT | (offset ? 0 : LIBSSH2_FXF_TRUNC);
    LIBSSH2_SFTP_HANDLE* fh = libssh2_sftp_open(g_sftp.sftp, rfile.c_str(), flags, 0644);
    if(!fh){ fclose(fp); postLog(hwnd, "SFTP upload: cannot open " + rfile + " (" + sftpLastErr(g_sftp.sess) + ")"); setXferErr(S_R_REMOTEOPEN, sftpLastErr(g_sftp.sess)); sftpCsUnlock(); return false; }
    if(offset) libssh2_sftp_seek64(fh, offset);
    char buf[65536];
    unsigned long long done = offset, uploadBytes = 0;
    DWORD t0 = GetTickCount(), lastPost = 0;
    bool ok = true;
    bool cancelled = false;
    LONG csnap = cancelSnapshot();   // P0: abort if the user disconnects mid-transfer
    size_t n;
    while((n = fread(buf, 1, sizeof(buf), fp)) > 0){
        if(cancelPending(csnap)){ cancelled = true; break; }
        size_t off = 0;
        while(off < n){
            ssize_t w = libssh2_sftp_write(fh, buf + off, n - off);
            if(w < 0){ ok = false; postLog(hwnd, "SFTP upload: write error " + sftpLastErr(g_sftp.sess)); setXferErr(S_R_REMOTEWRITE, sftpLastErr(g_sftp.sess)); break; }
            off += (size_t)w;
        }
        if(!ok) break;
        done += n; uploadBytes += n;
        rateLimitThrottle((unsigned long long)n);
        DWORD now = GetTickCount();
        if(now - lastPost >= 100){
            lastPost = now;
            double sec = (now - t0) / 1000.0;
            double kb = sec > 0.01 ? uploadBytes / 1024.0 / sec : 0.0;
            postProg(hwnd, taskId, done, fsz, kb);
        }
    }
    if(ferror(fp)){ ok=false; postLog(hwnd,"SFTP upload: local file read error"); setXferErr(S_R_NOSRC); }
    fclose(fp);
    int closeRc=libssh2_sftp_close_handle(fh);
    if(closeRc<0){ ok=false; setXferErr(S_R_REMOTEWRITE, sftpLastErr(g_sftp.sess)); }
    sftpCsUnlock();
    if(cancelled){ postLog(hwnd, "SFTP upload cancelled: " + name); setXferErr(S_R_CANCELLED); ok = false; }
    if(ok && fsz){
        LIBSSH2_SFTP_ATTRIBUTES a{};
        if(sftpStat(rfile,a) && a.filesize != offset+uploadBytes){
            postLog(hwnd,"SFTP upload size mismatch: expected "+std::to_string(offset+uploadBytes)+
                    ", server has "+std::to_string((unsigned long long)a.filesize));
            setXferErr(S_R_SIZEMISMATCH, std::to_string(offset+uploadBytes)+"/"+std::to_string((unsigned long long)a.filesize));
            ok=false;
        }
    }
    if(ok){
        char sp[64]; double secs=(GetTickCount()-t0)/1000.0;
        if(secs>0.01) sprintf(sp," at %.1f KB/s",uploadBytes/1024.0/secs); else sp[0]=0;
        postLog(hwnd, "SFTP uploaded " + name + " (" + fmtSize(uploadBytes) + ")" + sp);
    }
    return ok;
}

// B-02: mkdir -p for a remote path. The caller MUST already hold sftpCsLock
// (so it can operate on g_sftp.sftp directly without re-entering the lock).
// Splits `dir` on '/' and creates each missing level with libssh2_sftp_mkdir.
// Existing directories (stat succeeds) are left alone; a creation that fails
// because the path already exists is treated as success. Returns true when
// every level exists (or was created).
static bool sftpEnsureRemoteParentLocked(const std::string& dir){
    if(dir.empty() || dir == "/") return true;
    // Normalise: drop a trailing slash, keep the leading '/' (absolute).
    std::string d = dir;
    while(d.size() > 1 && d.back() == '/') d.pop_back();
    // Walk every '/'-separated component, accumulating an absolute prefix.
    std::string prefix;
    size_t i = 0;
    if(d[0] == '/'){ prefix = "/"; i = 1; }
    while(i < d.size()){
        size_t j = d.find('/', i);
        std::string comp = (j == std::string::npos) ? d.substr(i) : d.substr(i, j - i);
        if(prefix.empty() || prefix.back() != '/') prefix += '/';
        prefix += comp;
        // Does this level already exist?
        LIBSSH2_SFTP_ATTRIBUTES a{};
        int st = libssh2_sftp_stat(g_sftp.sftp, prefix.c_str(), &a);
        if(st != 0){
            // Not present -> try to create it. If creation fails with an error
            // that indicates it appeared concurrently, treat as success.
            int rc = libssh2_sftp_mkdir(g_sftp.sftp, prefix.c_str(), 0755);
            if(rc != 0){
                LIBSSH2_SFTP_ATTRIBUTES a2{};
                if(libssh2_sftp_stat(g_sftp.sftp, prefix.c_str(), &a2) != 0)
                    return false;   // really cannot create this level
            }
        }
        if(j == std::string::npos) break;
        i = j + 1;
    }
    return true;
}

static bool sftpMkdir(HWND hwnd, const std::string& path) {
    if(!sftpNameSafe(path)){ postLog(hwnd, "SFTP: unsafe path"); return false; }
    std::string why;
    if(!sftpConnect(hwnd, why)){ postLog(hwnd, "SFTP mkdir: not connected (" + why + ")"); return false; }
    sftpCsLock();
    int rc = libssh2_sftp_mkdir(g_sftp.sftp, path.c_str(), 0755);
    sftpCsUnlock();
    postLog(hwnd, rc == 0 ? ("SFTP mkdir ok: " + path) : ("SFTP mkdir failed: " + sftpLastErr(g_sftp.sess)));
    return rc == 0;
}
// B-05: libssh2_sftp_unlink only removes a file; a non-empty directory returns
// LIBSSH2_FX_FILE_IS_A_DIRECTORY. Xftp 8 offers recursive delete, so when the
// target is a directory we walk it (client-side readdir) unlinking every child
// file and recursively removing subdirectories, then rmdir the directory
// itself. Empty directories (and plain files) take the fast path.
static bool sftpDelete(HWND hwnd, const std::string& path) {
    if(!sftpNameSafe(path)){ postLog(hwnd, "SFTP: unsafe path"); return false; }
    std::string why;
    if(!sftpConnect(hwnd, why)){ postLog(hwnd, "SFTP delete: not connected (" + why + ")"); return false; }
    sftpCsLock();
    bool ok = false;
    // Is the target a directory?
    LIBSSH2_SFTP_ATTRIBUTES a{};
    bool isDir = (libssh2_sftp_stat(g_sftp.sftp, path.c_str(), &a) == 0) &&
                 ((a.permissions & LIBSSH2_SFTP_S_IFMT) == LIBSSH2_SFTP_S_IFDIR);
    if(isDir){
        struct RecDelete {
            static bool rm(LIBSSH2_SFTP* sf, const std::string& dir, int depth){
                // H-13: bound recursion and never follow a symlink into an
                // arbitrary subtree — unlink the link itself instead.
                if(depth > 64) return false;
                LIBSSH2_SFTP_ATTRIBUTES la{};
                if(libssh2_sftp_lstat(sf, dir.c_str(), &la) == 0 &&
                   (la.permissions & LIBSSH2_SFTP_S_IFMT) == LIBSSH2_SFTP_S_IFLNK)
                    return libssh2_sftp_unlink(sf, dir.c_str()) == 0;
                LIBSSH2_SFTP_HANDLE* dh = libssh2_sftp_opendir(sf, dir.c_str());
                if(!dh) return false;
                bool ok = true;
                char namebuf[4096];
                for(;;){
                    LIBSSH2_SFTP_ATTRIBUTES a{};
                    int rc = libssh2_sftp_readdir_ex(dh, namebuf, sizeof(namebuf), nullptr, 0, &a);
                    if(rc == 0) break;               // end of directory
                    if(rc < 0){ ok = false; break; } // H-13: never silently stop
                    std::string n(namebuf, (size_t)rc);
                    if(n.empty() || n == "." || n == "..") continue;
                    bool childDir = (a.permissions & LIBSSH2_SFTP_S_IFMT) == LIBSSH2_SFTP_S_IFDIR;
                    std::string child = dir;
                    if(child.empty() || child.back() != '/') child += '/';
                    child += n;
                    if(childDir){ if(!rm(sf, child, depth+1)) ok = false; }
                    else if(libssh2_sftp_unlink(sf, child.c_str()) != 0) ok = false;
                }
                libssh2_sftp_closedir(dh);
                if(libssh2_sftp_rmdir(sf, dir.c_str()) != 0) ok = false;
                return ok;
            }
        };
        ok = RecDelete::rm(g_sftp.sftp, path, 0);
    } else {
        ok = (libssh2_sftp_unlink(g_sftp.sftp, path.c_str()) == 0);
    }
    sftpCsUnlock();
    postLog(hwnd, ok ? ("SFTP delete ok: " + path) : ("SFTP delete failed: " + sftpLastErr(g_sftp.sess)));
    return ok;
}
static bool sftpRename(HWND hwnd, const std::string& from, const std::string& to) {
    if(!sftpNameSafe(from) || !sftpNameSafe(to)){ postLog(hwnd, "SFTP: unsafe path"); return false; }
    std::string why;
    if(!sftpConnect(hwnd, why)){ postLog(hwnd, "SFTP rename: not connected (" + why + ")"); return false; }
    sftpCsLock();
    int rc = libssh2_sftp_rename(g_sftp.sftp, from.c_str(), to.c_str());
    sftpCsUnlock();
    postLog(hwnd, rc == 0 ? ("SFTP rename ok: " + from + " -> " + to) : ("SFTP rename failed: " + sftpLastErr(g_sftp.sess)));
    return rc == 0;
}
// macdonald-07: recursive mode arrives as "-R <mode>" and is a valid sftp option.
// This libssh2 build has no libssh2_sftp_chmod, so chmod is implemented through
// libssh2_sftp_setstat (SFTP SETSTAT with the permissions field set).
// B-04: the previous code stripped "-R " but then called setstat only on the
// single `path`, silently leaving every subdirectory/file at its old mode. A
// real recursive chmod now walks the tree via an SSH `find`/`chmod` one-liner
// (fast on the server) and falls back to a libssh2 readdir recursion when the
// remote lacks find/chmod.
static bool sftpChmod(HWND hwnd, const std::string& path, const std::string& modeSpec) {
    if(!sftpNameSafe(path)){ postLog(hwnd, "SFTP: unsafe path"); return false; }
    std::string why;
    if(!sftpConnect(hwnd, why)){ postLog(hwnd, "SFTP chmod: not connected (" + why + ")"); return false; }
    // Parse the octal mode (e.g. "644" or "-R 644" -> strip -R).
    bool recursive = false;
    std::string m = modeSpec;
    if(m.rfind("-R ", 0) == 0){ recursive = true; m = m.substr(3); }
    unsigned long perm = strtoul(m.c_str(), nullptr, 8);
    if(perm == 0 && m != "0"){ postLog(hwnd, "SFTP chmod: bad mode " + m); return false; }
    if(!recursive){
        LIBSSH2_SFTP_ATTRIBUTES at{};
        at.permissions = (unsigned long)perm;
        at.flags = LIBSSH2_SFTP_ATTR_PERMISSIONS;
        sftpCsLock();
        int rc = libssh2_sftp_setstat(g_sftp.sftp, path.c_str(), &at);
        sftpCsUnlock();
        postLog(hwnd, rc == 0 ? ("SFTP chmod ok: " + path + " " + m) : ("SFTP chmod failed: " + sftpLastErr(g_sftp.sess)));
        return rc == 0;
    }
    // ---- B-04: recursive chmod -R <mode> <path> ----
    // Strategy: prefer a remote `find` so the traversal is done server-side
    // (one round trip). `find`/`chmod` may be absent on minimal SFTP servers, so
    // fall back to a client-side readdir recursion.
    // P0#4: the path is shell-quoted (single-quote + embedded-quote escape) so
    // spaces, $, `, ;, |, &, $( ), backticks, etc. in legitimate filenames
    // cannot break out of the command. The mode argument is emitted as the
    // already-validated unsigned integer (`perm`) rather than the raw user string,
    // so stray `;id` suffixes in the modeSpec cannot reach the shell.
    {
        std::string q = path;
        if (q.empty()) q = ".";
        char mb[32]; _snprintf(mb, sizeof(mb), "%lo", (unsigned long)perm);
        std::string cmd = std::string("find ") + sftpShellQuote(q) +
            " -exec chmod " + mb + " {} + 2>/dev/null; echo DONE";
        std::string out, err;
        bool ran = sftpRun(hwnd, cmd, out, &err);
        // sftpRun returns true once the channel exec started. A DONE marker in
        // stdout means the shell ran the compound command to completion, but a
        // missing `find`/`chmod` still lets `echo DONE` succeed — so check stderr
        // for "not found" and fall back to client-side recursion in that case.
        bool foundTool = (out.find("DONE") != std::string::npos) &&
                         (err.find("not found") == std::string::npos);
        if (ran && foundTool) {
            postLog(hwnd, "SFTP chmod -R ok: " + path + " " + m);
            return true;
        }
        // Fall back to client-side recursion below.
    }
    // Client-side recursive chmod via libssh2 readdir.
    struct RecChmod {
        static bool walk(LIBSSH2_SFTP* sf, const std::string& dir, unsigned long mode){
            LIBSSH2_SFTP_ATTRIBUTES at{};
            at.permissions = mode; at.flags = LIBSSH2_SFTP_ATTR_PERMISSIONS;
            if(libssh2_sftp_setstat(sf, dir.c_str(), &at) != 0) return false;
            LIBSSH2_SFTP_HANDLE* dh = libssh2_sftp_opendir(sf, dir.c_str());
            if(!dh) return true;   // not a directory (or unreadable): done
            char namebuf[512];
            LIBSSH2_SFTP_ATTRIBUTES a{};
            for(;;){
                int rc = libssh2_sftp_readdir_ex(dh, namebuf, sizeof(namebuf), nullptr, 0, &a);
                if(rc <= 0) break;
                std::string n(namebuf, (size_t)rc);
                if(n.empty() || n == "." || n == "..") continue;
                bool isDir = (a.permissions & LIBSSH2_SFTP_S_IFMT) == LIBSSH2_SFTP_S_IFDIR;
                std::string child = dir;
                if(child.empty() || child.back() != '/') child += '/';
                child += n;
                if(isDir) walk(sf, child, mode);
                else {
                    LIBSSH2_SFTP_ATTRIBUTES ca{};
                    ca.permissions = mode; ca.flags = LIBSSH2_SFTP_ATTR_PERMISSIONS;
                    libssh2_sftp_setstat(sf, child.c_str(), &ca);
                }
            }
            libssh2_sftp_closedir(dh);
            return true;
        }
    };
    sftpCsLock();
    bool ok = RecChmod::walk(g_sftp.sftp, path, (unsigned long)perm);
    sftpCsUnlock();
    postLog(hwnd, ok ? ("SFTP chmod -R ok: " + path + " " + m) : ("SFTP chmod -R failed: " + sftpLastErr(g_sftp.sess)));
    return ok;
}

// macdonald-06: run a remote shell command through an SSH exec channel and
// capture its stdout. Used by the folder-sync scanner to run `find`/`stat`
// in one round-trip. Returns true when the command executed (channel opened);
// `out` receives whatever the remote side printed; `err` (optional) receives
// the stderr stream so callers can split stdout/stderr (G-03). The session must
// already be connected (sftpConnect is called first, exactly like the other
// helpers).
static bool sftpRun(HWND hwnd, const std::string& cmd, std::string& out, std::string* err,
                    const std::function<void(const std::string&,bool)>& onChunk){
    out.clear();
    if(cmd.empty()) return false;
    // Reject embedded NUL (would truncate the command at the transport layer).
    if(cmd.find('\0') != std::string::npos){ postLog(hwnd, "SFTP run: command contains NUL"); return false; }
    std::string why;
    if(!sftpConnect(hwnd, why)){ postLog(hwnd, "SFTP run: not connected (" + why + ")"); return false; }
    sftpCsLock();
    bool ok = false;
    LIBSSH2_CHANNEL* ch = libssh2_channel_open_session(g_sftp.sess);
    if(!ch){
        postLog(hwnd, "SFTP run: channel open failed (" + sftpLastErr(g_sftp.sess) + ")");
        sftpCsUnlock(); return false;
    }
    if(libssh2_channel_exec(ch, cmd.c_str()) == 0){
        // Read stdout (and optionally stderr) until EOF. B-09: enforce a
        // wall-clock deadline so a command that never ends (e.g. `tail -f`,
        // `sleep 1000000`) cannot hang the SFTP lock / worker indefinitely.
        // G-03: stderr is captured separately (when `err` is given) so the
        // caller can split the two streams; the channel is read non-blocking
        // with a bounded wait so a full stderr buffer does not stall stdout.
        char buf[8192];
        char ebuf[8192];
        ssize_t n;
        int spin = 0;
        DWORD deadline = GetTickCount() + 20000;
        bool timedOut = false;
        const size_t kRunOutCap = 32u * 1024u * 1024u;   // hard cap on captured stdout
        libssh2_channel_set_blocking(ch, 0);   // poll stdout+stderr without deadlock
        for(;;){
            // P1: enforce the deadline on EVERY iteration. The old code only
            // checked it in the EAGAIN branch, so a command that keeps producing
            // output (`yes`, `cat /dev/urandom`) never timed out, growing `out`
            // until OOM while holding the worker/tab lock.
            if(GetTickCount() >= deadline){ timedOut = true; break; }
            n = libssh2_channel_read(ch, buf, sizeof(buf));
            if(n > 0){
                spin = 0;
                if(out.size() >= kRunOutCap){ timedOut = true; break; }
                out.append(buf, (size_t)n);
                if(onChunk) onChunk(std::string(buf, (size_t)n), false);   // G-03: real-time stdout
            } else if(n < 0){
                if(libssh2_session_last_errno(g_sftp.sess) == LIBSSH2_ERROR_EAGAIN && ++spin < 200000){
                    if(GetTickCount() >= deadline){ timedOut = true; break; }
                    // Drain stderr too before waiting again.
                    if(err){
                        for(;;){
                            ssize_t en = libssh2_channel_read_stderr(ch, ebuf, sizeof(ebuf));
                            if(en > 0){ err->append(ebuf, (size_t)en); spin=0;
                                        if(onChunk) onChunk(std::string(ebuf, (size_t)en), true); }  // G-03: real-time stderr
                            else if(en < 0 && libssh2_session_last_errno(g_sftp.sess)==LIBSSH2_ERROR_EAGAIN) break;
                            else if(en == 0) break;
                            else break;
                        }
                    }
                    Sleep(2); continue;
                }
                break;
            } else { // n == 0
                if(libssh2_channel_eof(ch)) break;
                if(GetTickCount() >= deadline){ timedOut = true; break; }
                if(++spin < 200000){ Sleep(2); continue; }
                timedOut = true; break;
            }
        }
        libssh2_channel_set_blocking(ch, 1);
        // Drain any remaining stderr after EOF (e.g. "command not found").
        if(err){
            for(;;){
                ssize_t en = libssh2_channel_read_stderr(ch, ebuf, sizeof(ebuf));
                if(en > 0){ err->append(ebuf, (size_t)en);
                            if(onChunk) onChunk(std::string(ebuf, (size_t)en), true); }  // G-03: real-time stderr
                else break;
            }
        }
        ok = !timedOut;
        if(timedOut) postLog(hwnd, "SFTP run: command timed out after 20s (still running server-side)");
    } else {
        postLog(hwnd, "SFTP run: exec failed (" + sftpLastErr(g_sftp.sess) + ")");
    }
    libssh2_channel_close(ch);
    libssh2_channel_free(ch);
    sftpCsUnlock();
    return ok;
}



