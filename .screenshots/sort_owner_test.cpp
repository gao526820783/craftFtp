#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
// 与 interact.inc sortPane 中 case 5 / populateListView 完全一致的算法复现
struct FileInfo { std::string name; std::string owner; bool isDir; };
// owner 字段构造: 与 sftp.inc L452 一致 sprintf("%lu/%lu %s", uid, gid, oct)
static FileInfo mk(const char* n, unsigned long uid, unsigned long gid, const char* oct, bool dir){
    FileInfo f; f.name=n; f.isDir=dir;
    char ow[32]; sprintf(ow,"%lu/%lu %s",uid,gid,oct); f.owner=ow; return f;
}
// 复现 sortPane: 文件夹恒置顶, col5 用 _stricmp(owner) 字符串比较, 相等时 fallback name
static void sortOwner(std::vector<FileInfo>& v, bool asc){
    std::sort(v.begin(),v.end(),[&](const FileInfo&a,const FileInfo&b){
        if(a.isDir!=b.isDir) return a.isDir;          // 文件夹置顶
        int r=_stricmp(a.owner.c_str(),b.owner.c_str());
        if(r==0) r=_stricmp(a.name.c_str(),b.name.c_str());
        return asc?(r<0):(r>0);
    });
}
int main(){
    // 真实测试数据 (regress_sftp_server uid/gid 映射后的值)
    std::vector<FileInfo> base={
        mk("resume_test.bin",300,0,"666",false),
        mk("nest",200,1,"777",true),           // 文件夹
        mk("sftp_up_test.txt",200,1,"666",false),
        mk("asyncssh_host_key",100,2,"666",false),
    };
    printf("=== 输入 (默认顺序) ===\n");
    for(auto&f:base) printf("  %-22s owner=%-12s %s\n",f.name.c_str(),f.owner.c_str(),f.isDir?"[DIR]":"");

    printf("\n=== 升序 (asc=true) ===\n");
    auto up=base; sortOwner(up,true);
    for(auto&f:up) printf("  %-22s owner=%-12s %s\n",f.name.c_str(),f.owner.c_str(),f.isDir?"[DIR]":"");

    printf("\n=== 降序 (asc=false) ===\n");
    auto dn=base; sortOwner(dn,false);
    for(auto&f:dn) printf("  %-22s owner=%-12s %s\n",f.name.c_str(),f.owner.c_str(),f.isDir?"[DIR]":"");

    printf("\n=== 断言 ===\n");
    // 文件夹恒置顶
    bool dirTopUp = up[0].isDir, dirTopDn = dn[0].isDir;
    printf("  文件夹置顶: 升序=%s 降序=%s\n", dirTopUp?"OK":"FAIL", dirTopDn?"OK":"FAIL");
    // 升序文件部分 owner 字符串序: 100/2 666 < 200/1 666 < 300/0 666
    bool ascOk = up[1].owner=="100/2 666" && up[2].owner=="200/1 666" && up[3].owner=="300/0 666";
    printf("  升序 owner 递增: %s (%s -> %s -> %s)\n", ascOk?"OK":"FAIL",
        up[1].owner.c_str(),up[2].owner.c_str(),up[3].owner.c_str());
    // 降序相反
    bool dnOk = dn[1].owner=="300/0 666" && dn[2].owner=="200/1 666" && dn[3].owner=="100/2 666";
    printf("  降序 owner 递减: %s (%s -> %s -> %s)\n", dnOk?"OK":"FAIL",
        dn[1].owner.c_str(),dn[2].owner.c_str(),dn[3].owner.c_str());
    bool ok = dirTopUp&&dirTopDn&&ascOk&&dnOk;
    printf("\n结果: %s\n", ok?"ALL PASS":"FAIL");
    return ok?0:1;
}
