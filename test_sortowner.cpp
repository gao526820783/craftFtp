#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>

// Mirror of FileInfo fields used by sorting (interact.inc).
struct FI { std::string name; std::string owner; bool isDir; };

// === Copy of interact.inc cmpOwnerNumeric ===
static int cmpOwnerNumeric(const FI& a, const FI& b) {
    unsigned long uidA = 0, gidA = 0, uidB = 0, gidB = 0;
    char* endA = nullptr; char* endB = nullptr;
    bool okA = false, okB = false;
    uidA = strtoul(a.owner.c_str(), &endA, 10);
    okA = (endA != a.owner.c_str());
    uidB = strtoul(b.owner.c_str(), &endB, 10);
    okB = (endB != b.owner.c_str());
    if (okA && okB) {
        if (uidA != uidB) return (uidA < uidB) ? -1 : 1;
        while (*endA && *endA != '/') ++endA;
        while (*endB && *endB != '/') ++endB;
        if (*endA == '/' && *endB == '/') {
            char* gA = nullptr; char* gB = nullptr;
            gidA = strtoul(endA + 1, &gA, 10);
            gidB = strtoul(endB + 1, &gB, 10);
            if (gidA != gidB) return (gidA < gidB) ? -1 : 1;
        }
        return 0;
    }
    return _stricmp(a.owner.c_str(), b.owner.c_str());
}

// === Copy of sortPane folder/pin/name logic (col=5 path) ===
static void sortOwner(std::vector<FI>& v, bool asc) {
    std::sort(v.begin(), v.end(), [&](const FI& a, const FI& b) {
        if (a.isDir != b.isDir) return a.isDir;
        if (a.name == "..") return true;
        if (b.name == "..") return false;
        int r = cmpOwnerNumeric(a, b);
        if (r == 0) r = _stricmp(a.name.c_str(), b.name.c_str());
        return asc ? (r < 0) : (r > 0);
    });
}

static int g_fail = 0;
static void expect(bool ok, const char* label) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) ++g_fail;
}
static FI mk(const char* n, const char* o, bool d) { FI f; f.name=n; f.owner=o; f.isDir=d; return f; }

int main() {
    // The core bug: 999 vs 1000 must sort NUMERICALLY, not as strings.
    {
        FI x = mk("f999",  "999/0 644", false);
        FI y = mk("f1000", "1000/0 644", false);
        expect(cmpOwnerNumeric(x, y) < 0, "999/0 < 1000/0 (numeric, not string)");
        expect(cmpOwnerNumeric(y, x) > 0, "1000/0 > 999/0");
    }
    // Wider digit counts.
    {
        FI a = mk("a", "1000000/0 644", false);
        FI b = mk("b", "999999/0 644", false);
        expect(cmpOwnerNumeric(a, b) > 0, "1000000/0 > 999999/0 (7 vs 6 digits)");
    }
    // Same UID, GID compared numerically.
    {
        FI a = mk("a", "1000/5 644", false);
        FI b = mk("b", "1000/10 644", false);
        expect(cmpOwnerNumeric(a, b) < 0, "1000/5 < 1000/10 (GID numeric)");
        expect(cmpOwnerNumeric(b, a) > 0, "1000/10 > 1000/5");
    }
    // Equal numeric uid+gid -> tie (name fallback decides).
    {
        FI a = mk("zzz", "1000/10 644", false);
        FI b = mk("aaa", "1000/10 644", false);
        expect(cmpOwnerNumeric(a, b) == 0, "equal uid/gid -> tie=0 (name fallback)");
    }
    // Non-numeric owner falls back to string compare (no crash).
    {
        FI a = mk("a", "root", false);
        FI b = mk("b", "admin", false);
        int r = cmpOwnerNumeric(a, b);
        expect(r > 0, "non-numeric fallback: root > admin (string)");
    }
    // Mixed: one side numeric, the other non-numeric -> string compare fallback.
    // _stricmp("1000","root"): '1'(0x31) < 'r'(0x72) so result is negative.
    {
        FI a = mk("a", "1000", false);
        FI b = mk("b", "root", false);
        int r = cmpOwnerNumeric(a, b);
        expect(r < 0, "numeric vs non-numeric -> string compare ('1000'<'root')");
        int r2 = cmpOwnerNumeric(b, a);
        expect(r2 > 0, "numeric vs non-numeric symmetric ('root'>'1000')");
    }

    // Full sort with folders pinned and numeric owner ordering.
    {
        std::vector<FI> v = {
            mk("resume",  "300/0 666", false),
            mk("nest",    "200/1 777", true),     // folder
            mk("f1000",   "1000/0 666", false),
            mk("sftp",    "200/1 666", false),
            mk("hostkey", "999/2 666", false),    // 999 must come AFTER 1000? no: BEFORE
        };
        sortOwner(v, true);
        // ascending files: 200/1 666(sftp) < 300/0 666(resume) < 999/2(hostkey) < 1000/0(f1000)
        std::vector<std::string> want = {"nest","sftp","resume","hostkey","f1000"};
        printf("\n  ascending order:");
        for (auto& f : v) printf(" %s(%s)", f.name.c_str(), f.owner.c_str());
        printf("\n");
        bool ok = v.size()==want.size();
        for (size_t i=0; ok && i<want.size(); ++i) ok = v[i].name==want[i];
        expect(ok, "full ascending: folder pinned, then 200/1<300/0<999/2<1000/0");
    }
    {
        std::vector<FI> v = {
            mk("resume",  "300/0 666", false),
            mk("nest",    "200/1 777", true),     // folder
            mk("f1000",   "1000/0 666", false),
            mk("hostkey", "999/2 666", false),
        };
        sortOwner(v, false);
        // descending files: 1000/0(f1000) > 999/2(hostkey) > 300/0(resume)
        std::vector<std::string> want = {"nest","f1000","hostkey","resume"};
        printf("  descending order:");
        for (auto& f : v) printf(" %s(%s)", f.name.c_str(), f.owner.c_str());
        printf("\n");
        bool ok = v.size()==want.size();
        for (size_t i=0; ok && i<want.size(); ++i) ok = v[i].name==want[i];
        expect(ok, "full descending: 1000/0>999/2>300/0, folder still pinned");
    }

    printf("\n%s\n", g_fail==0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_fail==0 ? 0 : 1;
}
