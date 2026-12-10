// ---- macdonald-13 主密码 (Master Password) 加密内核 ----
// PBKDF2-HMAC-SHA256 (100k iters) 派生 256-bit 密钥 -> AES-256-CBC (CNG)。
// 密文布局 base64( salt[16] | iv[16] | ciphertext )，每次加密随机盐/IV。
// 依赖 bcrypt.lib（已在 build.bat / _build3.bat 链接）。
#pragma once
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
#include <wincrypt.h>          // DPAPI: CryptProtectData / CryptUnprotectData
#pragma comment(lib,"crypt32.lib")

// ---- S-08: DPAPI 兜底凭据保护（主密码未启用时默认启用） ----
// 用当前 Windows 用户凭据派生密钥加密，密文 base64 编码，前缀 "dp:"。
// 与 "enc:"（主密码 AES）区分；读取时按前缀分派。这样即使未设置主密码，
// sessions.ini 里也搜不到密码明文。
static std::string dpB64enc(const BYTE* d,ULONG n){
    static const char*t="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string r; int v=0,b=-6;
    for(ULONG i=0;i<n;i++){ v=(v<<8)|d[i]; b+=8;
        while(b>=0){ r+=t[(v>>b)&63]; b-=6; } }
    if(b>-6) r+=t[((v<<8)>>(b+8))&63];
    while(r.size()%4) r+='=';
    return r;
}
static std::vector<BYTE> dpB64dec(const std::string& s){
    std::vector<BYTE> r; static const char*t="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int T[256]; for(int i=0;i<256;i++)T[i]=-1; for(int i=0;i<64;i++)T[(BYTE)t[i]]=i;
    int v=0,b=-8;
    for(size_t i=0;i<s.size();i++){ BYTE c=(BYTE)s[i]; if(c=='='||T[c]<0) continue; v=(v<<6)|T[c]; b+=6;
        if(b>=0){ r.push_back((BYTE)((v>>b)&255)); b-=8; } }
    return r;
}
static std::string dpProtect(const std::string& plain){
    if(plain.empty()) return "";
    DATA_BLOB in{(DWORD)plain.size(),(BYTE*)plain.data()}, out{};
    if(!CryptProtectData(&in,L"craftFtp credential",nullptr,nullptr,nullptr,
                         CRYPTPROTECT_UI_FORBIDDEN,&out)) return "";
    std::string enc=dpB64enc(out.pbData,out.cbData);
    LocalFree(out.pbData);
    return enc;
}
static std::string dpUnprotect(const std::string& blob){
    if(blob.empty()) return "";
    std::vector<BYTE> d=dpB64dec(blob); if(d.empty()) return "";
    DATA_BLOB in{(DWORD)d.size(),d.data()}, out{};
    if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,
                           CRYPTPROTECT_UI_FORBIDDEN,&out)) return "";
    std::string plain((char*)out.pbData,out.cbData);
    LocalFree(out.pbData);
    return plain;
}

static std::string mpB64enc(const BYTE* d,ULONG n){
    static const char*t="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string r; int v=0,b=-6;
    for(ULONG i=0;i<n;i++){ v=(v<<8)|d[i]; b+=8;
        while(b>=0){ r+=t[(v>>b)&63]; b-=6; } }
    if(b>-6) r+=t[((v<<8)>>(b+8))&63];
    while(r.size()%4) r+='=';
    return r;
}
static std::vector<BYTE> mpB64dec(const std::string& s){
    std::vector<BYTE> r; static const char*t="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int T[256]; for(int i=0;i<256;i++)T[i]=-1; for(int i=0;i<64;i++)T[(BYTE)t[i]]=i;
    int v=0,b=-8;
    for(size_t i=0;i<s.size();i++){ BYTE c=(BYTE)s[i]; if(c=='='||T[c]<0) continue; v=(v<<6)|T[c]; b+=6;
        if(b>=0){ r.push_back((BYTE)((v>>b)&255)); b-=8; } }
    return r;
}
static bool mpDeriveKey(const std::string& pass,const BYTE* salt,ULONG saltLen,ULONG iters,BYTE out[32]){
    BCRYPT_ALG_HANDLE h=0;
    NTSTATUS st=BCryptOpenAlgorithmProvider(&h,L"SHA256",0,BCRYPT_ALG_HANDLE_HMAC_FLAG);
    if(st<0) return false;
    st=BCryptDeriveKeyPBKDF2(h,(PUCHAR)pass.data(),(ULONG)pass.size(),(PUCHAR)salt,saltLen,iters,out,32,0);
    BCryptCloseAlgorithmProvider(h,0);
    return st==0;
}
static bool mpAesKey(BCRYPT_ALG_HANDLE h,BYTE key[32],BCRYPT_KEY_HANDLE* k){
    BYTE kb[32]; memcpy(kb,key,32);   // 拷贝一份，避免部分版本就地消费密钥
    NTSTATUS st=BCryptGenerateSymmetricKey(h,k,0,0,kb,32,0);
    SecureZeroMemory(kb,sizeof(kb));   // 密钥副本用后立刻擦除，别留在栈上
    return st==0;
}
static bool mpOpenAes(BCRYPT_ALG_HANDLE* h){
    if(BCryptOpenAlgorithmProvider(h,L"AES",0,0)<0) return false;
    BCryptSetProperty(*h,L"ChainingMode",(PUCHAR)L"ChainingModeCBC",sizeof(L"ChainingModeCBC"),0);
    BCryptSetProperty(*h,L"Padding",(PUCHAR)L"PKCS",sizeof(L"PKCS"),0);
    return true;
}
// 加密：空明文 -> 空串；失败 -> 空串。
static std::string mpEncrypt(const std::string& plain,const std::string& mp){
    if(plain.empty()) return "";
    BYTE salt[16],iv[16];
    if(BCryptGenRandom(0,salt,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0) return "";
    if(BCryptGenRandom(0,iv,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0) return "";
    BYTE key[32]; if(!mpDeriveKey(mp,salt,16,100000,key)) return "";
    BCRYPT_ALG_HANDLE h=0; if(!mpOpenAes(&h)) return "";
    BCRYPT_KEY_HANDLE k=0; if(!mpAesKey(h,key,&k)){ BCryptCloseAlgorithmProvider(h,0); return ""; }
    std::vector<BYTE> out(16+16+plain.size()+32); ULONG cb=0;
    BYTE ivc[16]; memcpy(ivc,iv,16);
    NTSTATUS st=BCryptEncrypt(k,(PUCHAR)plain.data(),(ULONG)plain.size(),0,ivc,16,
        out.data()+32,(ULONG)out.size()-32,&cb,BCRYPT_BLOCK_PADDING);
    BCryptDestroyKey(k); BCryptCloseAlgorithmProvider(h,0);
    SecureZeroMemory(key,32);
    if(st<0) return "";
    memcpy(out.data(),salt,16); memcpy(out.data()+16,iv,16);
    return mpB64enc(out.data(),32+cb);
}
// 解密：base64(salt|iv|ct) -> 明文；错误主密码或损坏 -> 空串。
static std::string mpDecrypt(const std::string& blob,const std::string& mp){
    if(blob.empty()) return "";
    std::vector<BYTE> d=mpB64dec(blob); if(d.size()<33) return "";
    BYTE key[32]; if(!mpDeriveKey(mp,d.data(),16,100000,key)) return "";
    BCRYPT_ALG_HANDLE h=0; if(!mpOpenAes(&h)) return "";
    BCRYPT_KEY_HANDLE k=0; if(!mpAesKey(h,key,&k)){ BCryptCloseAlgorithmProvider(h,0); return ""; }
    BYTE iv[16]; memcpy(iv,d.data()+16,16);
    std::vector<BYTE> pt(d.size()-32+1); ULONG cb=0;
    NTSTATUS st=BCryptDecrypt(k,d.data()+32,(ULONG)d.size()-32,0,iv,16,
        pt.data(),(ULONG)pt.size(),&cb,BCRYPT_BLOCK_PADDING);
    BCryptDestroyKey(k); BCryptCloseAlgorithmProvider(h,0);
    SecureZeroMemory(key,32);
    if(st<0) return "";
    pt[cb]=0;
    std::string out((char*)pt.data(),cb);
    SecureZeroMemory(pt.data(),pt.size());   // 明文用后擦除
    return out;
}
// P1: constant-time string comparison so the verify-hash check is not a timing
// oracle that helps brute-force the master password.
static bool mpEqConst(const std::string& a,const std::string& b){
    if(a.size()!=b.size()) return false;
    unsigned char d=0;
    for(size_t i=0;i<a.size();++i) d|=(unsigned char)(a[i]^b[i]);
    return d==0;
}
// 主密码校验哈希：PBKDF2(pass, salt, iters) 前 16 字节 hex。verifySalt 需 16 字节。
static bool mpVerifyHash(const std::string& mp,const BYTE* salt,ULONG saltLen,std::string& hexOut){
    BYTE key[32];
    if(!mpDeriveKey(mp,salt,saltLen,100000,key)) return false;
    static const char*hx="0123456789abcdef"; hexOut.clear();
    for(int i=0;i<16;i++){ hexOut+=hx[key[i]>>4]; hexOut+=hx[key[i]&15]; }
    SecureZeroMemory(key,32);
    return true;
}

// ---- P-12: v2 格式 (one-time derived master key, per-record IV) ----
// The master password is unlocked ONCE by deriving g_masterKey (32 bytes) from
// verifySalt; every session record is then AES-CBC encrypted under that single
// key with a random IV. This removes the per-record PBKDF2(100k) that made a
// 200-session startup take ~20s. Layout: base64( iv[16] | ciphertext ).
// The on-disk prefix "enc:v2:" (added by mpEncryptField) selects this path;
// legacy "enc:" records keep the per-record salt derivation (mpDecrypt).
static std::string mpEncryptV2(const std::string& plain,const BYTE key[32]){
    if(plain.empty()) return "";
    BYTE iv[16];
    if(BCryptGenRandom(0,iv,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0) return "";
    BCRYPT_ALG_HANDLE h=0; if(!mpOpenAes(&h)) return "";
    BCRYPT_KEY_HANDLE k=0; if(!mpAesKey(h,(BYTE*)key,&k)){ BCryptCloseAlgorithmProvider(h,0); return ""; }
    std::vector<BYTE> out(16+plain.size()+32); ULONG cb=0;
    BYTE ivc[16]; memcpy(ivc,iv,16);
    NTSTATUS st=BCryptEncrypt(k,(PUCHAR)plain.data(),(ULONG)plain.size(),0,ivc,16,
        out.data()+16,(ULONG)out.size()-16,&cb,BCRYPT_BLOCK_PADDING);
    BCryptDestroyKey(k); BCryptCloseAlgorithmProvider(h,0);
    if(st<0) return "";
    memcpy(out.data(),iv,16);
    return mpB64enc(out.data(),16+cb);
}
static std::string mpDecryptV2(const std::string& blob,const BYTE key[32]){
    if(blob.empty()) return "";
    std::vector<BYTE> d=mpB64dec(blob); if(d.size()<32) return "";   // iv(16)+ct(>=16)
    BCRYPT_ALG_HANDLE h=0; if(!mpOpenAes(&h)) return "";
    BCRYPT_KEY_HANDLE k=0; if(!mpAesKey(h,(BYTE*)key,&k)){ BCryptCloseAlgorithmProvider(h,0); return ""; }
    BYTE iv[16]; memcpy(iv,d.data(),16);
    std::vector<BYTE> pt(d.size()-16+1); ULONG cb=0;
    NTSTATUS st=BCryptDecrypt(k,d.data()+16,(ULONG)d.size()-16,0,iv,16,
        pt.data(),(ULONG)pt.size(),&cb,BCRYPT_BLOCK_PADDING);
    BCryptDestroyKey(k); BCryptCloseAlgorithmProvider(h,0);
    if(st<0) return "";
    pt[cb]=0;
    std::string out((char*)pt.data(),cb);
    SecureZeroMemory(pt.data(),pt.size());   // 明文用后擦除
    return out;
}

// ---- P-13: v3 认证加密 (AES-256-GCM) ----
// Layout: base64( iv[12] | tag[16] | ciphertext ). Ported from craftShell's CNG
// GCM implementation. A tag mismatch (wrong key or tampered data) makes
// decryption fail outright, so no unauthenticated plaintext is ever returned.
static bool mpGcmEncrypt(const BYTE key[32],const std::string& plain,std::string& out){
    out.clear();
    BCRYPT_ALG_HANDLE h=0; bool ok=false;
    do{
        if(BCryptOpenAlgorithmProvider(&h,L"AES",0,0)<0) break;
        if(BCryptSetProperty(h,L"ChainingMode",(PUCHAR)L"ChainingModeGCM",sizeof(L"ChainingModeGCM"),0)<0) break;
        BYTE iv[12];
        if(BCryptGenRandom(0,iv,12,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0) break;
        BCRYPT_KEY_HANDLE k=0;
        if(BCryptGenerateSymmetricKey(h,&k,0,0,(PUCHAR)key,32,0)<0) break;
        BYTE tag[16];
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO ai; BCRYPT_INIT_AUTH_MODE_INFO(ai);
        ai.pbNonce=iv; ai.cbNonce=12; ai.pbTag=tag; ai.cbTag=16;
        std::vector<BYTE> ct(plain.size()?plain.size():1); ULONG cb=0;
        NTSTATUS st=BCryptEncrypt(k,(PUCHAR)plain.data(),(ULONG)plain.size(),&ai,0,0,
            ct.data(),(ULONG)plain.size(),&cb,0);
        BCryptDestroyKey(k);
        if(st<0 || cb!=plain.size()) break;
        out.reserve(12+16+plain.size());
        out.append((char*)iv,12); out.append((char*)tag,16);
        if(cb) out.append((char*)ct.data(),cb);
        ok=true;
    }while(0);
    if(h) BCryptCloseAlgorithmProvider(h,0);
    return ok;
}
static bool mpGcmDecrypt(const BYTE key[32],const std::string& blob,std::string& plain){
    plain.clear();
    if(blob.size()<12+16) return false;
    BCRYPT_ALG_HANDLE h=0; bool ok=false;
    do{
        if(BCryptOpenAlgorithmProvider(&h,L"AES",0,0)<0) break;
        if(BCryptSetProperty(h,L"ChainingMode",(PUCHAR)L"ChainingModeGCM",sizeof(L"ChainingModeGCM"),0)<0) break;
        BCRYPT_KEY_HANDLE k=0;
        if(BCryptGenerateSymmetricKey(h,&k,0,0,(PUCHAR)key,32,0)<0) break;
        BYTE iv[12]; memcpy(iv,blob.data(),12);
        BYTE tag[16]; memcpy(tag,blob.data()+12,16);
        const BYTE* ct=(const BYTE*)blob.data()+28; ULONG ctLen=(ULONG)(blob.size()-28);
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO ai; BCRYPT_INIT_AUTH_MODE_INFO(ai);
        ai.pbNonce=iv; ai.cbNonce=12; ai.pbTag=tag; ai.cbTag=16;
        std::vector<BYTE> pt(ctLen?ctLen:1); ULONG cb=0;
        NTSTATUS st=BCryptDecrypt(k,(PUCHAR)ct,ctLen,&ai,0,0,pt.data(),ctLen,&cb,0);
        BCryptDestroyKey(k);
        if(st<0 || cb!=ctLen) break;
        plain.assign((char*)pt.data(),cb);
        ok=true;
    }while(0);
    if(h) BCryptCloseAlgorithmProvider(h,0);
    return ok;
}
// v3 载荷加 base64；空明文 -> 空串；失败 -> 空串。
static std::string mpEncryptV3(const std::string& plain,const BYTE key[32]){
    if(plain.empty()) return "";
    std::string blob;
    if(!mpGcmEncrypt(key,plain,blob)) return "";
    return mpB64enc((const BYTE*)blob.data(),(ULONG)blob.size());
}
// 解密 v3 载荷；错误密钥/被篡改 -> 空串。
static std::string mpDecryptV3(const std::string& b64,const BYTE key[32]){
    if(b64.empty()) return "";
    std::vector<BYTE> d=mpB64dec(b64);
    if(d.size()<28) return "";
    std::string blob((char*)d.data(),d.size());
    std::string plain;
    if(!mpGcmDecrypt(key,blob,plain)) return "";
    return plain;
}
