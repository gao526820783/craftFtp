// ---- T-01: real FTPS / FTPES via Windows Schannel (no external deps) -------
// The previous code advertised FTPS/FTPES but spoke plaintext FTP. This module
// performs a genuine TLS handshake on the control socket (explicit AUTH TLS or
// implicit 990) and on every data socket (PROT P), using SSPI/Schannel which
// ships with Windows. Certificate trust and hostname are checked against the
// system store when the "verify TLS certificate" option is enabled.
#pragma once
#define SECURITY_WIN32
#include <schannel.h>
#include <security.h>
#include <sspi.h>
#pragma comment(lib, "secur32.lib")
#pragma comment(lib, "crypt32.lib")

static int g_verifyTls = 1;    // 1 = validate chain + hostname

static std::string secErr(const char* ctx, SECURITY_STATUS ss) {
    char b[160];
    sprintf(b, "%s failed (0x%08X)", ctx, (unsigned)ss);
    return b;
}

// G-01: true when `host` is an IP literal (IPv4 or IPv6, optionally bracketed).
// TLS SNI must not carry an IP literal (Schannel rejects it), so callers use
// this to pass nullptr as the target name.
static bool isIpLiteralHost(const std::string& host){
    std::string h = host;
    if (h.size() >= 2 && h.front() == '[' && h.back() == ']')
        h = h.substr(1, h.size() - 2);
    in_addr a4{}; in6_addr a6{};
    return inet_pton(AF_INET, h.c_str(), &a4) == 1 ||
           inet_pton(AF_INET6, h.c_str(), &a6) == 1;
}

// B-06/B-08: extract the Subject Common Name (OID 2.5.4.3) from the certificate
// subject so a certificate with no SAN (or only IP SANs) can still match a DNS
// hostname. Uses CertGetNameStringW(CERT_NAME_ATTR_TYPE + szOID_COMMON_NAME),
// the standard, robust way to pull the CN out of the subject RDN sequence.
static std::wstring certSubjectCN(PCCERT_CONTEXT cert){
    if(!cert) return L"";
    // First call to get the required length.
    DWORD need = CertGetNameStringW(cert, CERT_NAME_ATTR_TYPE, 0,
        (LPVOID)szOID_COMMON_NAME, nullptr, 0);
    if(need <= 1) return L"";
    std::vector<wchar_t> buf(need);
    DWORD got = CertGetNameStringW(cert, CERT_NAME_ATTR_TYPE, 0,
        (LPVOID)szOID_COMMON_NAME, buf.data(), need);
    if(got <= 1) return L"";
    return buf.data();
}

// Wildcard-aware hostname match against the certificate SAN/CN.
static bool certMatchesHost(PCCERT_CONTEXT cert, const std::string& host) {
    if (!cert) return false;
    std::wstring whost = utf8ToWide(host);
    for (auto& c : whost) c = (wchar_t)towlower(c);
    // B-06: also recognise an IPv6 literal so an IPv6 direct-connect is matched
    // against an IP SAN (and never against a DNS CN).
    bool isIpLiteral = false;
    std::string litHost = host;   // G-01: host with IPv6 brackets stripped
    if (litHost.size() >= 2 && litHost.front() == '[' && litHost.back() == ']')
        litHost = litHost.substr(1, litHost.size() - 2);
    {   in_addr a4{}; in6_addr a6{};
        if(inet_pton(AF_INET, litHost.c_str(), &a4) == 1) isIpLiteral = true;
        else if(inet_pton(AF_INET6, litHost.c_str(), &a6) == 1) isIpLiteral = true;
    }
    bool ok = false;
    // Prefer dNSName entries from SAN.
    PCERT_EXTENSION ext = CertFindExtension(szOID_SUBJECT_ALT_NAME2,
        cert->pCertInfo->cExtension,
        cert->pCertInfo->rgExtension);
    if (ext) {
        CERT_ALT_NAME_INFO* san = nullptr;
        DWORD sz = 0;
        if (CryptDecodeObjectEx(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                szOID_SUBJECT_ALT_NAME2, ext->Value.pbData, ext->Value.cbData,
                CRYPT_DECODE_ALLOC_FLAG, nullptr, &san, &sz) && san) {
            for (DWORD i = 0; i < san->cAltEntry; ++i) {
                if (san->rgAltEntry[i].dwAltNameChoice == CERT_ALT_NAME_IP_ADDRESS) {
                    CRYPT_DATA_BLOB ipBlob = san->rgAltEntry[i].IPAddress;
                    if (ipBlob.pbData && ipBlob.cbData == 4) {
                        char lit[32]; sprintf(lit, "%d.%d.%d.%d",
                            ipBlob.pbData[0], ipBlob.pbData[1], ipBlob.pbData[2], ipBlob.pbData[3]);
                        if (litHost == lit) { ok = true; break; }
                    } else if (ipBlob.pbData && ipBlob.cbData == 16) {
                        // B-06: 16-byte IPv6 SAN entry. Format as the canonical
                        // literal (no brackets) for comparison against `host`.
                        char lit[64];
                        in6_addr a6{}; memcpy(&a6, ipBlob.pbData, 16);
                        if(inet_ntop(AF_INET6, &a6, lit, sizeof(lit)) &&
                           (litHost == lit || host == ("[" + std::string(lit) + "]"))) { ok = true; break; }
                    }
                    continue;
                }
                if (san->rgAltEntry[i].dwAltNameChoice != CERT_ALT_NAME_DNS_NAME) continue;
                std::wstring dns = san->rgAltEntry[i].pwszDNSName;
                for (auto& c : dns) c = (wchar_t)towlower(c);
                if (dns == whost) { ok = true; break; }
                if (dns.size() > 2 && dns[0] == L'*' && dns[1] == L'.') {
                    // *.example.com matches a single left-most label only.
                    std::wstring suffix = dns.substr(1);
                    if (whost.size() > suffix.size() &&
                        whost.compare(whost.size() - suffix.size(), suffix.size(), suffix) == 0) {
                        std::wstring head = whost.substr(0, whost.size() - suffix.size());
                        if (head.find(L'.') == std::wstring::npos) { ok = true; break; }
                    }
                }
            }
            LocalFree(san);
        }
    }
    // B-06/B-08: no SAN match. For a DNS hostname fall back to the Subject
    // Common Name (wildcard-aware), so legacy / self-signed certs with only a CN
    // still verify. IP literals are never matched against a DNS CN.
    if(!ok && !isIpLiteral){
        std::wstring cn = certSubjectCN(cert);
        for(auto& c : cn) c = (wchar_t)towlower(c);
        if(cn == whost) ok = true;
        else if(cn.size() > 2 && cn[0] == L'*' && cn[1] == L'.'){
            std::wstring suffix = cn.substr(1);
            if(whost.size() > suffix.size() &&
               whost.compare(whost.size() - suffix.size(), suffix.size(), suffix) == 0){
                std::wstring head = whost.substr(0, whost.size() - suffix.size());
                if(head.find(L'.') == std::wstring::npos) ok = true;
            }
        }
    }
    return ok;
}

// Verify the server certificate chain against the Windows trust store.
static bool certTrusted(PCCERT_CONTEXT cert, std::string& why) {
    CERT_CHAIN_PARA para{}; para.cbSize = sizeof(para);
    PCCERT_CHAIN_CONTEXT chain = nullptr;
    if (!CertGetCertificateChain(nullptr, cert, nullptr, cert->hCertStore, &para,
            CERT_CHAIN_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT, nullptr, &chain)) {
        why = "cannot build certificate chain";
        return false;
    }
    // H-: checking only four error bits let a chain with an invalid signature,
    // bad name constraints or an unsupported critical extension through. Revocation
    // status UNKNOWN is still tolerated (offline CRL) — that bit is not in `fatal`.
    const DWORD errs = chain->TrustStatus.dwErrorStatus;
    const DWORD fatal = CERT_TRUST_IS_UNTRUSTED_ROOT | CERT_TRUST_IS_PARTIAL_CHAIN |
        CERT_TRUST_IS_NOT_TIME_VALID | CERT_TRUST_IS_REVOKED |
        CERT_TRUST_IS_NOT_SIGNATURE_VALID | CERT_TRUST_INVALID_NAME_CONSTRAINTS |
        CERT_TRUST_IS_NOT_VALID_FOR_USAGE | CERT_TRUST_HAS_NOT_SUPPORTED_CRITICAL_EXT;
    bool ok = (errs & fatal) == 0;
    if (!ok) {
        if      (errs & CERT_TRUST_IS_NOT_SIGNATURE_VALID)        why = "invalid certificate signature";
        else if (errs & CERT_TRUST_INVALID_NAME_CONSTRAINTS)      why = "invalid name constraints";
        else if (errs & CERT_TRUST_IS_NOT_VALID_FOR_USAGE)        why = "certificate not valid for this usage";
        else if (errs & CERT_TRUST_HAS_NOT_SUPPORTED_CRITICAL_EXT) why = "unsupported critical extension";
        else if (errs & CERT_TRUST_IS_REVOKED)                    why = "certificate revoked";
        else if (errs & CERT_TRUST_IS_NOT_TIME_VALID)             why = "certificate expired or not yet valid";
        else if (errs & CERT_TRUST_IS_PARTIAL_CHAIN)              why = "incomplete chain";
        else                                                      why = "untrusted root CA";
    }
    CertFreeCertificateChain(chain);
    return ok;
}

struct TlsChannel {
    SOCKET s = INVALID_SOCKET;
    CredHandle cred{};
    CtxtHandle ctx{};
    bool haveCred = false, haveCtx = false, ready = false;
    DWORD headerSz = 0, trailerSz = 0, maxMsg = 0;
    SecPkgContext_StreamSizes streamSizes{};   // valid once handshake() succeeds
    std::string raw;      // encrypted bytes received but not yet decrypted
    std::string plain;    // decrypted bytes not yet consumed
    bool eof=false;       // TLS close_notify received; do not treat as socket error
    // P-: DecryptMessage rewrites its input in place. Reuse one scratch buffer
    // instead of allocating a fresh vector for every 16 KiB record.
    std::vector<char> decBuf;
    std::string host;

    void reset() {
        if (haveCtx) { DeleteSecurityContext(&ctx); haveCtx = false; }
        if (haveCred) { FreeCredentialsHandle(&cred); haveCred = false; }
        ready = false; eof=false; raw.clear(); plain.clear();
    }
    bool active() const { return ready; }

    // Blocking raw read of at least one byte.
    int readRaw(char* buf, int want) {
        int n = recv(s, buf, want, 0);
        return n;
    }

    // Credential handle + ISC request flags shared by the initial handshake and
    // any later renegotiation. Kept in one place so the two paths cannot drift.
    bool makeCred(std::string& err) {
        SCHANNEL_CRED sc{}; sc.dwVersion = SCHANNEL_CRED_VERSION;
        // TLS 1.3 is negotiated fine by Schannel but its record layer cannot be
        // driven through EncryptMessage/DecryptMessage stream mode, so pin 1.2
        // (which is what FTPS servers and RFC 4217 deployments expect anyway).
        // TLS version policy: 0 = pin TLS 1.2, 1 = pin TLS 1.3. Selectable via
        // the CRAFTFTP_TLSVER env var so we can compare behaviour against
        // servers that emit post-handshake NewSessionTicket messages (which
        // Schannel's stream mode reports as SEC_I_RENEGOTIATE on TLS 1.2).
        int verPolicy = 0;
        {
            char e[16]; if (GetEnvironmentVariableA("CRAFTFTP_TLSVER", e, sizeof(e)) == 1) verPolicy = atoi(e);
        }
        sc.grbitEnabledProtocols = (verPolicy == 1) ? SP_PROT_TLS1_3_CLIENT : SP_PROT_TLS1_2;
        // Manual validation: we inspect the certificate ourselves so the app can
        // report a precise reason instead of a generic handshake failure.
        sc.dwFlags = SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS |
                     SCH_USE_STRONG_CRYPTO;
        SECURITY_STATUS ss = AcquireCredentialsHandleW(nullptr, (LPWSTR)UNISP_NAME_W,
            SECPKG_CRED_OUTBOUND, nullptr, &sc, nullptr, nullptr, &cred, nullptr);
        if (ss != SEC_E_OK) { err = secErr("AcquireCredentialsHandle", ss); return false; }
        haveCred = true;
        return true;
    }
    ULONG iscFlags() const {
        return ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM |
               ISC_REQ_MANUAL_CRED_VALIDATION | ISC_REQ_CONFIDENTIALITY |
               ISC_REQ_INTEGRITY | ISC_REQ_SEQUENCE_DETECT |
               ISC_REQ_REPLAY_DETECT | ISC_REQ_EXTENDED_ERROR;
    }

    bool acquire(std::string& err) {
        return makeCred(err);
    }

    // Drive the handshake to completion over the existing socket.
    // Schannel contract: the first call has no input buffer; afterwards every
    // call must receive a SECBUFFER_TOKEN. Unconsumed bytes come back as
    // SECBUFFER_EXTRA and must be fed to the next call, while
    // SEC_E_INCOMPLETE_MESSAGE means "read more bytes, then retry".
    bool handshake(std::string& err) {
        if (!haveCred && !acquire(err)) return false;
        ULONG reqFlags = iscFlags();
        // SNI is only legal for DNS names; IP literals must pass nullptr.
        bool isIp = isIpLiteralHost(host);
        std::wstring whost = utf8ToWide(host);
        LPWSTR targetName = isIp ? nullptr : (LPWSTR)whost.c_str();
        SECURITY_STATUS ss = SEC_I_CONTINUE_NEEDED;
        bool needInput = false;      // true once a token has been sent
        bool needMore = false;       // last call said: read more bytes
        for (int round = 0; round < 64; ++round) {
            if (needInput) {
                if (needMore || raw.empty()) {
                    char b[16384];
                    int n = readRaw(b, sizeof(b));
                    if (n <= 0) {
                        char eb[96]; sprintf(eb, "handshake recv=%d wsa=%d round=%d", n, WSAGetLastError(), round);
                        err = eb; return false;
                    }
                    raw.append(b, n);
                }
            }
            SecBuffer outBuf[1] = {{0, SECBUFFER_TOKEN, nullptr}};
            SecBufferDesc outDesc{ SECBUFFER_VERSION, 1, outBuf };
            SecBuffer inBuf[2] = {{0, SECBUFFER_TOKEN, nullptr}, {0, SECBUFFER_EMPTY, nullptr}};
            SecBufferDesc inDesc{ SECBUFFER_VERSION, 2, inBuf };
            if (needInput) {
                inBuf[0].pvBuffer = (void*)raw.data();
                inBuf[0].cbBuffer = (ULONG)raw.size();
            }
            DWORD flags = 0;
            // First call: phNewContext only. Later calls: phContext only.
            // Passing the same handle to both is an invalid Schannel usage and
            // makes the second call fail with SEC_E_INVALID_TOKEN.
            ss = InitializeSecurityContextW(&cred, haveCtx ? &ctx : nullptr, targetName,
                reqFlags, 0, 0, needInput ? &inDesc : nullptr, 0,
                haveCtx ? nullptr : &ctx, &outDesc, &flags, nullptr);
            // Only mark the handle valid after Schannel actually created or
            // advanced the context. A failed first call must retry with
            // phNewContext (&ctx), not with an uninitialised phContext.
            if (ss == SEC_E_OK || ss == SEC_I_CONTINUE_NEEDED) haveCtx = true;
            needInput = true;

            if (outBuf[0].cbBuffer && outBuf[0].pvBuffer) {
                const char* q = (const char*)outBuf[0].pvBuffer;
                int left = (int)outBuf[0].cbBuffer;
                while (left > 0) {
                    int sent = send(s, q, left, 0);
                    if (sent <= 0) { FreeContextBuffer(outBuf[0].pvBuffer); err = "send failed during TLS handshake"; return false; }
                    q += sent; left -= sent;
                }
                FreeContextBuffer(outBuf[0].pvBuffer);
            }
            // Consume exactly the bytes Schannel processed; keep the remainder.
            // No SECBUFFER_EXTRA means Schannel consumed the whole input, so the
            // buffer must be emptied — on SEC_E_OK as well. Keeping the server's
            // already-processed ChangeCipherSpec + Finished in `raw` made pump()
            // re-feed them: DecryptMessage answered SEC_E_INVALID_TOKEN, and
            // routing them back to ISC started a bogus renegotiation that the
            // peer refused (SEC_I_NO_RENEGOTIATION) and then dropped the session.
            if (inBuf[1].BufferType == SECBUFFER_EXTRA && inBuf[1].cbBuffer) {
                size_t keep = inBuf[1].cbBuffer;
                if (keep > raw.size()) keep = raw.size();
                raw.erase(0, raw.size() - keep);
            } else if (ss != SEC_E_INCOMPLETE_MESSAGE) {
                raw.clear();
            }
            needMore = (ss == SEC_E_INCOMPLETE_MESSAGE);
            if (ss == SEC_E_INCOMPLETE_MESSAGE) continue;
            // SEC_E_OK: the context is established. Anything left in `raw` is
            // post-handshake data that belongs to DecryptMessage, not to ISC.
            if (ss == SEC_E_OK) break;
            if (ss == SEC_I_CONTINUE_NEEDED) continue;
            err = secErr("TLS handshake", ss);
            return false;
        }
        if (ss != SEC_E_OK) { err = "TLS handshake did not converge"; return false; }
        QueryContextAttributesW(&ctx, SECPKG_ATTR_STREAM_SIZES, &streamSizes);
        ready = true;
        {   // Log the negotiated protocol version: it decides whether the server
            // can even issue a legal renegotiation (TLS1.2) or sends KeyUpdate
            // (TLS1.3) which Schannel reports as SEC_E_RENEGOTIATE_NOT_ALLOWED.
            SecPkgContext_ConnectionInfo ci{};
            if (QueryContextAttributesW(&ctx, SECPKG_ATTR_CONNECTION_INFO, &ci) == SEC_E_OK) {
                char eb[96]; sprintf(eb,"TLS up proto=0x%lX cipher=0x%lX", ci.dwProtocol, ci.aiCipher);
                dbgLine("TLS-handshake",eb);
            }
        }
        if (g_verifyTls) {
            PCCERT_CONTEXT cert = nullptr;
            if (QueryContextAttributesW(&ctx, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &cert) != SEC_E_OK || !cert) {
                err = "cannot read the server certificate";
                ready = false; return false;
            }
            std::string why;
            bool trusted = certTrusted(cert, why);
            bool hostOk = certMatchesHost(cert, host);
            CertFreeCertificateContext(cert);
            if (!trusted) { err = "certificate not trusted: " + why; ready = false; return false; }
            if (!hostOk) { err = "certificate does not match host " + host; ready = false; return false; }
        }
        return true;
    }

    // Renegotiation on an already-established context. This is NOT the same as
    // handshake(): the security context already exists, so every
    // InitializeSecurityContext call must pass &ctx as phContext and must NOT
    // clear `raw`. Feeding an existing context to handshake()'s "first call"
    // path (phNewContext) or wiping buffered bytes would discard the
    // renegotiate token Schannel just handed us and fail with SEC_E_INVALID_TOKEN.
    // Renegotiation on an already-established context. NOT the same as
    // handshake(): the security context already exists, so every
    // InitializeSecurityContext call must pass &ctx as phContext and must NOT
    // touch the initial-context path.
    //
    // Per the Schannel docs (DecryptMessage + "Renegotiating an Schannel
    // Connection"): the application must call ISC passing the encrypted token
    // that triggered SEC_I_RENEGOTIATE — the TLS record content, i.e. the bytes
    // after the 5-byte record header — as SECBUFFER_TOKEN, then continue as if
    // creating a new connection. That is why we strip the record header off
    // `pend` before the first ISC call; feeding the header (record type/length)
    // makes Schannel mis-parse and fail (SEC_E_RENEGOTIATE_NOT_ALLOWED).
    //
    // `pend` carries the buffered encrypted bytes; `leftover` receives whatever
    // Schannel did not consume (SECBUFFER_EXTRA) so the caller can keep
    // decrypting after the redo completes.
    bool renegotiate(const std::string& pend, std::string& leftover, std::string& err) {
        if (!haveCred) { err = "renegotiate without credentials"; return false; }
        if (!haveCtx) { err = "renegotiate without context"; return false; }
        ULONG reqFlags = iscFlags();
        std::string raw = pend;
        // Strip the triggering record's 5-byte TLS header: ISC wants the record
        // CONTENT (handshake message), not the record-layer wrapper.
        if (raw.size() >= 5) {
            size_t recLen = 5 + ((size_t)(unsigned char)raw[3] << 8) + (unsigned char)raw[4];
            if (recLen <= raw.size()) raw.erase(0, 5);
        }
        bool first = true;
        for (int round = 0; round < 64; ++round) {
            // From the second round onward we must have fresh bytes from the
            // socket: Schannel needs the server's renegotiation handshake
            // messages, and calling ISC again with an empty token yields
            // SEC_E_INCOMPLETE_MESSAGE forever.
            if (!first && raw.empty()) {
                char b[16384];
                int n = readRaw(b, sizeof(b));
                if (n <= 0) { err = "renegotiate: peer closed mid-handshake"; return false; }
                raw.append(b, n);
            }
            SecBuffer outBuf[1] = {{0, SECBUFFER_TOKEN, nullptr}};
            SecBufferDesc outDesc{ SECBUFFER_VERSION, 1, outBuf };
            SecBuffer inBuf[2] = {{0, SECBUFFER_TOKEN, nullptr}, {0, SECBUFFER_EMPTY, nullptr}};
            SecBufferDesc inDesc{ SECBUFFER_VERSION, 2, inBuf };
            bool haveInput = !raw.empty();
            if (haveInput) {
                inBuf[0].pvBuffer = (void*)raw.data();
                inBuf[0].cbBuffer = (ULONG)raw.size();
            }
            DWORD flags = 0;
            // Schannel contract ("Renegotiating an Schannel Connection"): on
            // redo the client MUST (a) pass the existing context in phContext,
            // (b) pass the SAME server name in pszTargetName as used when the
            // context was established, and (c) may pass new credentials. Passing
            // nullptr for the target name makes Schannel reject the redo with
            // SEC_E_RENEGOTIATE_NOT_ALLOWED (0x00090360).
            bool isIp = isIpLiteralHost(host);
            std::wstring whost = utf8ToWide(host);
            LPWSTR targetName = isIp ? nullptr : (LPWSTR)whost.c_str();
            SECURITY_STATUS ss = InitializeSecurityContextW(&cred, &ctx, targetName,
                reqFlags, 0, 0, haveInput ? &inDesc : nullptr, 0,
                nullptr, &outDesc, &flags, nullptr);
            first = false;
            if (outBuf[0].cbBuffer && outBuf[0].pvBuffer) {
                const char* q = (const char*)outBuf[0].pvBuffer;
                int left = (int)outBuf[0].cbBuffer;
                while (left > 0) {
                    int sent = send(s, q, left, 0);
                    if (sent <= 0) { FreeContextBuffer(outBuf[0].pvBuffer); err = "send failed during TLS renegotiation"; return false; }
                    q += sent; left -= sent;
                }
                FreeContextBuffer(outBuf[0].pvBuffer);
            }
            // Consume exactly the bytes Schannel processed; keep the remainder.
            leftover.clear();
            if (inBuf[1].BufferType == SECBUFFER_EXTRA && inBuf[1].cbBuffer) {
                size_t keep = inBuf[1].cbBuffer;
                leftover.assign(raw.data() + (raw.size() - keep), keep);
                raw.erase(0, raw.size() - keep);
            } else {
                raw.clear();   // everything consumed; read more next round
            }
            if (ss == SEC_E_OK) { leftover = raw; return true; }
            if (ss == SEC_I_CONTINUE_NEEDED) continue;
            if (ss == SEC_E_INCOMPLETE_MESSAGE) continue;   // top of loop reads more
            err = secErr("TLS renegotiation", ss);
            return false;
        }
        err = "TLS renegotiation did not converge";
        return false;
    }

    bool sendAll(const void* data, size_t len) {
        if (!ready) return false;
        const char* p = (const char*)data;
        size_t left = len;
        while (left > 0) {
            size_t chunk = left;
            if (chunk > streamSizes.cbMaximumMessage) chunk = streamSizes.cbMaximumMessage;
            std::string msg(streamSizes.cbHeader + chunk + streamSizes.cbTrailer, '\0');
            SecBuffer bufs[3];
            bufs[0].BufferType = SECBUFFER_STREAM_HEADER; bufs[0].pvBuffer = (void*)msg.data(); bufs[0].cbBuffer = streamSizes.cbHeader;
            bufs[1].BufferType = SECBUFFER_DATA; bufs[1].pvBuffer = (void*)(msg.data() + streamSizes.cbHeader); bufs[1].cbBuffer = (ULONG)chunk;
            bufs[2].BufferType = SECBUFFER_STREAM_TRAILER; bufs[2].pvBuffer = (void*)(msg.data() + streamSizes.cbHeader + chunk); bufs[2].cbBuffer = streamSizes.cbTrailer;
            memcpy(bufs[1].pvBuffer, p, chunk);
            SecBufferDesc desc{ SECBUFFER_VERSION, 3, bufs };
            SECURITY_STATUS ss = EncryptMessage(&ctx, 0, &desc, 0);
            if (ss != SEC_E_OK) return false;
            size_t total = bufs[0].cbBuffer + bufs[1].cbBuffer + bufs[2].cbBuffer;
            const char* q = msg.data(); size_t qleft = total;
            while (qleft) {
                int n = send(s, q, (int)qleft, 0);
                if (n <= 0) return false;
                q += n; qleft -= n;
            }
            p += chunk; left -= chunk;
        }
        return true;
    }

    // Decrypt one record if possible. Returns 1 = progress, 0 = need more raw,
    // -1 = error/close.
    // Decrypt one buffered record. DecryptMessage rewrites the buffer with the
    // plaintext in place, so the input must be a private, writable copy.
    int pump() {
        if (!ready || eof) return eof?0:-1;
        for (int attempts = 0; attempts < 64; ++attempts) {
            // Read whatever is available up front. Schannel's stream-mode
            // DecryptMessage can consume a whole CCS+Finished transition (and
            // any AppData that arrived in the same read) in ONE call and reports
            // leftover via SECBUFFER_EXTRA, so we must hand it everything we have
            // rather than slicing off a single record. Slicing one record breaks
            // the CCS+Finished pair: feeding ChangeCipherSpec alone makes
            // DecryptMessage return SEC_E_INCOMPLETE_MESSAGE forever, which is
            // why the PBSZ reply after the handshake was never received.
            if (raw.empty()) {
                char b[16384];
                int n = readRaw(b, sizeof(b));
                if (n == 0) return 0;         // peer closed cleanly
                if (n < 0) return -1;          // timeout / reset
                raw.append(b, n);
            }
            // Hand the whole buffer to Schannel in ONE call. Schannel's stream
            // mode needs the post-handshake CCS+Finished transition delivered
            // atomically; slicing off a single record (e.g. just the 6-byte CCS)
            // makes DecryptMessage return SEC_E_INCOMPLETE_MESSAGE forever and
            // deadlocks the first read after the handshake. Feeding everything
            // and recycling unconsumed bytes via SECBUFFER_EXTRA is correct.
            decBuf.assign(raw.begin(), raw.end());
            const std::string wireInput = raw;   // DecryptMessage modifies decBuf in place
            SecBuffer sb[4];
            sb[0].BufferType = SECBUFFER_DATA;
            sb[0].pvBuffer = decBuf.data();
            sb[0].cbBuffer = (ULONG)decBuf.size();
            for (int i = 1; i < 4; ++i) {
                sb[i].BufferType = SECBUFFER_EMPTY;
                sb[i].pvBuffer = nullptr;
                sb[i].cbBuffer = 0;
            }
            SecBufferDesc desc{SECBUFFER_VERSION, 4, sb};
            SECURITY_STATUS ss = DecryptMessage(&ctx, &desc, 0, nullptr);
            if (ss != SEC_E_OK && ss != SEC_E_INCOMPLETE_MESSAGE) {
                char eb[96]; sprintf(eb,"decrypt ss=0x%08X len=%zu",(unsigned)ss,decBuf.size());
                dbgLine("TLS-pump",eb);
            }
            // P0#3: handle SEC_E_INCOMPLETE_MESSAGE BEFORE touching sb[0].cbBuffer.
            // In that state Schannel writes the number of MISSING bytes into
            // cbBuffer (which may exceed buf.size()) and produces no EXTRA
            // buffer. The old order underflowed plainBytes, appended heap
            // garbage as plaintext and erased the half-received ciphertext.
            if (ss == SEC_E_INCOMPLETE_MESSAGE) {
                char b[16384];
                int n = readRaw(b, sizeof(b));
                if (n <= 0) { dbgLine("TLS-Decrypt","incomplete and peer closed"); return -1; }
                raw.append(b, n);
                continue;
            }
            // Whatever Schannel did not consume stays in `raw` (via EXTRA).
            size_t keep = 0;
            for (int i = 0; i < 4; ++i)
                if (sb[i].BufferType == SECBUFFER_EXTRA && sb[i].cbBuffer) keep = sb[i].cbBuffer;
            // On success Schannel splits the record across the output buffers:
            // SECBUFFER_STREAM_HEADER / SECBUFFER_DATA / SECBUFFER_STREAM_TRAILER.
            // The plaintext is the SECBUFFER_DATA buffer; sb[0] only holds the
            // record header (plus the explicit nonce), so reading sb[0] returned
            // header bytes as "plaintext" and desynced every reply.
            // SEC_I_RENEGOTIATE can also carry decrypted application data in
            // SECBUFFER_DATA (the docs explicitly say it may decrypt the message
            // before reporting the renegotiation), so preserve it too.
            bool havePlain = (ss == SEC_E_OK || ss == SEC_I_CONTEXT_EXPIRED ||
                              ss == SEC_I_RENEGOTIATE);
            if (havePlain) {
                for (int i = 0; i < 4; ++i)
                    if (sb[i].BufferType == SECBUFFER_DATA && sb[i].pvBuffer && sb[i].cbBuffer)
                        plain.append((const char*)sb[i].pvBuffer, sb[i].cbBuffer);
                if (keep <= raw.size()) raw.erase(0, raw.size() - keep);
                else raw.clear();
            }
            // Not a successful decrypt: leave `raw` untouched, the status-specific
            // branches below decide whether to renegotiate or fail.
            if (ss == SEC_I_CONTEXT_EXPIRED) {
                // SECBUFFER_DATA may contain the final application-data record
                // preceding close_notify. Return progress first so recvPlain()
                // consumes those bytes; the next pump() observes eof and
                // returns a clean end-of-stream.
                eof=true;
                return plain.empty()?0:1;
            }
            // SEC_E_OK (and SEC_I_RENEGOTIATE after the token is handled) — hand back
            // whatever plaintext we accumulated so far. recvPlain() will drive pump()
            // again as long as it still needs more bytes.
            if (ss == SEC_E_OK) return 1;   // progress made, plaintext may be short
            if (ss == SEC_I_RENEGOTIATE) {
                // Schannel returns this for a real renegotiation request and for
                // post-handshake TLS messages such as a session ticket. After it
                // is returned, EncryptMessage/DecryptMessage reject the context
                // until ISC has been driven to completion.
                //
                // First ISC call: pass "the same buffer as modified by
                // DecryptMessage" with type SECBUFFER_TOKEN (Microsoft
                // DecryptMessage remarks). Do not assume SECBUFFER_EXTRA exists;
                // on this Windows build a server HelloRequest produced
                // HEADER 13 / DATA 0 / TRAILER 20 and no EXTRA at all.
                dbgLine("TLS-pump", std::string("renegotiate: token=") +
                    std::to_string(sb[0].cbBuffer));
                std::string hsInput = wireInput;
                bool renegDone = false, renegFailed = false;
                for (int rr = 0; rr < 64 && !renegDone; ++rr) {
                    SecBuffer oob[1] = {{0, SECBUFFER_TOKEN, nullptr}};
                    SecBufferDesc ood{ SECBUFFER_VERSION, 1, oob };
                    SecBuffer iib[2] = {
                        {(ULONG)hsInput.size(), SECBUFFER_TOKEN,
                         hsInput.empty() ? nullptr : &hsInput[0]},
                        {0, SECBUFFER_EMPTY, nullptr}
                    };
                    SecBufferDesc iid{ SECBUFFER_VERSION, 2, iib };
                    DWORD f2 = 0;
                    bool isIp = isIpLiteralHost(host);
                    std::wstring wh = utf8ToWide(host);
                    SECURITY_STATUS s2 = InitializeSecurityContextW(&cred, &ctx,
                        isIp ? nullptr : (LPWSTR)wh.c_str(), iscFlags(), 0, 0, &iid, 0,
                        nullptr, &ood, &f2, nullptr);
                    if (oob[0].cbBuffer && oob[0].pvBuffer) {
                        const char* q = (const char*)oob[0].pvBuffer; int l = (int)oob[0].cbBuffer;
                        while (l > 0) { int sn = send(s, q, l, 0); if (sn <= 0) { FreeContextBuffer(oob[0].pvBuffer); return -1; } q += sn; l -= sn; }
                        FreeContextBuffer(oob[0].pvBuffer);
                    }
                    // ISC reports unconsumed ciphertext through input buffer 1.
                    // Keep it for the next round; on INCOMPLETE_MESSAGE the whole
                    // input is still needed and must NOT be discarded.
                    std::string nextRaw;
                    if (iib[1].BufferType == SECBUFFER_EXTRA && iib[1].cbBuffer) {
                        size_t extra = iib[1].cbBuffer;
                        if (extra <= hsInput.size())
                            nextRaw = hsInput.substr(hsInput.size() - extra);
                        else if (iib[1].pvBuffer)
                            nextRaw.assign((const char*)iib[1].pvBuffer, extra);
                    }
                    if (s2 == SEC_E_OK || s2 == SEC_I_NO_RENEGOTIATION) {
                        hsInput.swap(nextRaw);
                        renegDone = true;
                        dbgLine("TLS-pump", s2 == SEC_E_OK
                            ? "renegotiate: OK"
                            : "renegotiate: refused by peer, resuming");
                    } else if (s2 == SEC_I_CONTINUE_NEEDED ||
                               s2 == SEC_E_INCOMPLETE_MESSAGE) {
                        if (s2 == SEC_E_INCOMPLETE_MESSAGE) nextRaw = hsInput;
                        hsInput.swap(nextRaw);
                        if (s2 == SEC_I_CONTINUE_NEEDED && !hsInput.empty()) continue;
                        char b[16384];
                        int n = readRaw(b, sizeof(b));
                        if (n <= 0) {
                            dbgLine("TLS-pump","renegotiate: closed");
                            return -1;
                        }
                        hsInput.append(b, n);
                    } else {
                        dbgLine("TLS-pump", std::string("renegotiate failed ss=0x") +
                            std::to_string((unsigned)s2));
                        renegFailed = true;
                        break;
                    }
                }
                if (renegFailed) return -1;
                if (!renegDone) {
                    dbgLine("TLS-pump","renegotiate: did not converge");
                    return -1;
                }
                // Only bytes reported as leftover by the final ISC call survive.
                // DecryptMessage's own RENG EXTRA has different semantics and
                // must not be appended again as an ordinary ciphertext suffix.
                raw = hsInput;
                // If DecryptMessage had already decrypted application data
                // before reporting RENG, return it before waiting for another
                // record. Otherwise continue pumping the post-handshake bytes.
                if (!plain.empty()) return 1;
                continue;
            }
        }
        return -1;
    }

    // Return >0 bytes, 0 for a clean end-of-stream, -1 for an error/timeout.
    // The caller must be able to tell EOF from a broken transfer (P1#10).
    // P0#2: `returnPartial` is for the FTP control channel. Servers send a
    // short reply ("200 OK") and then BLOCK waiting for the next command.
    // Waiting for `want` (4096) bytes made pump() issue another read that hit
    // the 60s timeout, and the already-decrypted reply was thrown away.
    // Data-channel callers keep the default (wait for the requested amount,
    // still returning short reads at EOF/error).
    int recvPlain(char* out, int want, bool returnPartial = false) {
        while ((int)plain.size() < want) {
            if (returnPartial && !plain.empty()) break;
            int r = pump();
            if (r < 0) {
                // Do not lose bytes decrypted before the timeout/reset.
                if (plain.empty()) return -1;
                break;
            }
            if (r == 0) break;
        }
        int n = (int)plain.size();
        if (n > want) n = want;
        if (n <= 0) return 0;
        memcpy(out, plain.data(), (size_t)n);
        plain.erase(0, n);
        return n;
    }
};
