// find_engine_mapping.cpp — the discovery trick from this repo, minimal form.
//
// Sober's loader maps the roblox engine (libroblox.so, ~118MB) from a memfd
// it deletes after mapping — so the engine NEVER appears by the name
// "libroblox.so" in /proc/pid/maps. The reliable signature is structural:
// an executable mapping >= 90MB whose path contains "memfd" or "(deleted)".
//
// build: g++ -std=c++17 -O2 -o find_engine_mapping find_engine_mapping.cpp
// run:   ./find_engine_mapping          (launch Sober first)

#include <cstdio>
#include <cstdlib>
#include <initializer_list>

int main() {
    FILE* cmd = popen(
        "for p in /proc/[0-9]*; do "
        "  if grep -qE 'x.*memfd|x.*deleted' $p/maps 2>/dev/null && "
        "     awk '/x/ { split($1,a,\"-\"); sz=strtonum(\"0x\" a[2])-strtonum(\"0x\" a[1]); "
        "            if (sz >= 90*1024*1024) found=1 } END { exit !found }' $p/maps 2>/dev/null; "
        "  then echo ${p##*/}; fi; done",
        "r");
    if (!cmd) return 1;

    char pid[32];
    bool any = false;
    while (fscanf(cmd, "%31s", pid) == 1) {
        any = true;
        printf("candidate pid %s\n", pid);
        // show the big mappings so you can confirm the engine cluster
        char sys[256];
        snprintf(sys, sizeof sys,
                 "awk '$5+0 > 20000 || /deleted/ {printf \"  %%s %%s\\n\", $1, $6}' "
                 "/proc/%s/maps | head -6", pid);
        if (system(sys)) {}
    }
    pclose(cmd);
    if (!any) printf("[!] no engine mapping found — is Sober running?\n");
    return any ? 0 : 1;
}
