// sober_locator.cpp — EIDOLON Sober/Android locator (Linux-native, ELF64).
//
// Target: libroblox.so (118 MB, x86_64, stripped, NDK r28) from Sober's
// Android client. 14,595 Itanium RTTI typeinfo names survive.
//
// Method: simulate the image at base 0 (file vaddrs are already final for a
// base-0 PIE — RELR/RELATIVE base-adds are identity, so no relocation pass is
// needed), then walk the Itanium RTTI chain:
//   typeinfo name string ("N3RBX13ScriptContextE", .rodata)
//     -> type_info object ([vptr][name_ptr], .data.rel.ro)
//     -> vtable slot (vtable[-2] == type_info ptr; vtable = slot+8)
//
// Output: data/sober_vm_map.json — class vtable vaddrs. In a live Sober
// process: real address = libroblox.so load base + vaddr.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>
#include <algorithm>

static std::vector<uint8_t> img;   // file-backed image, vaddr == offset
struct Seg { uint64_t vaddr, filesz, memsz, off; };
static std::vector<Seg> segs;

static uint64_t rd64(uint64_t va){ uint64_t v=0; memcpy(&v,&img[va],8); return v; }
static bool in_file(uint64_t va, size_t n=8) {
    for (auto& s : segs)
        if (va >= s.vaddr && va + n <= s.vaddr + s.filesz) return true;
    return false;
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const char* path = argc>1 ? argv[1]
        : "/tmp/opencode/sober_client/lib/x86_64/libroblox.so";
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), {});
    if (raw.size() < 64 || memcmp(raw.data(), "\x7f""ELF", 4)) { printf("[!] not ELF\n"); return 1; }

    uint16_t phnum = *(uint16_t*)&raw[0x38];
    uint64_t phoff = *(uint64_t*)&raw[0x20];
    for (int i = 0; i < phnum; ++i) {
        size_t p = phoff + i*56;
        if (p+56 > raw.size()) break;
        if (*(uint32_t*)&raw[p] == 1) { // PT_LOAD
            Seg s;
            s.vaddr  = *(uint64_t*)&raw[p+16];
            s.filesz = *(uint64_t*)&raw[p+32];
            s.memsz  = *(uint64_t*)&raw[p+40];
            s.off    = *(uint64_t*)&raw[p+8];
            if (s.off + s.filesz <= raw.size()) segs.push_back(s);
        }
    }
    uint64_t maxva = 0;
    for (auto& s : segs) maxva = std::max(maxva, s.vaddr + s.filesz);
    img.assign(maxva, 0);
    // for these libs file offset == vaddr within each segment's mapping
    for (auto& s : segs)
        memcpy(&img[s.vaddr], raw.data()+s.off, s.filesz);
    printf("[*] image: %zu bytes (base 0), %zu segs\n", img.size(), segs.size());

    // name strings live in the read-only first segment; typeinfo/vtables in
    // the later file-backed segments (.data.rel.ro)
    if (segs.empty()) return 1;
    uint64_t name_lo = segs[0].vaddr, name_hi = segs[0].vaddr + segs[0].filesz;
    uint64_t ptr_lo = 0, ptr_hi = 0;
    if (segs.size() > 1) { ptr_lo = segs[1].vaddr; ptr_hi = segs[1].vaddr + segs[1].filesz; }
    if (segs.size() > 2) { ptr_hi = std::max(ptr_hi, segs[2].vaddr + segs[2].filesz); }

    struct Target { const char* key; const char* label; };
    Target targets[] = {
        {"13ScriptContext",      "ScriptContext"},
        {"9DataModel",           "DataModel"},
        {"18LuaSourceContainer", "LuaSourceContainer"},
        {"12ModuleScript",       "ModuleScript"},
        {"6Script",              "Script"},
        {"6Player",              "Player"},
        {"9Workspace",           "Workspace"},
    };

    std::vector<std::string> json;
    printf("\n== class anchors (Itanium RTTI) ==\n");
    for (auto& t : targets) {
        std::string key = t.key;
        if (key.size() && key.back() == 'E') key.pop_back();   // normalize
        std::string needle = std::string("N3RBX") + key + "E";
        // 1. name strings
        std::vector<uint64_t> name_vas;
        for (uint64_t o = name_lo; o + needle.size() + 1 < name_hi; ++o) {
            if (memcmp(&img[o], needle.data(), needle.size())) continue;
            if (img[o+needle.size()] == 0 && (o == 0 || img[o-1] == 0))
                name_vas.push_back(o);
        }
        if (name_vas.empty()) { printf("  %-22s no typeinfo name\n", t.label); continue; }
        // 2. type_info objects + 3. vtables
        int found = 0;
        for (uint64_t name_va : name_vas) {
            for (uint64_t o = ptr_lo; o + 16 <= ptr_hi; o += 8) {
                if (rd64(o+8) != name_va) continue;          // type_info.name
                if (!in_file(o, 8)) continue;
                uint64_t ti = o;                              // type_info object
                for (uint64_t q = ptr_lo; q + 16 <= ptr_hi; q += 8) {
                    if (rd64(q) != ti) continue;              // vtable[-2]
                    int64_t ott; memcpy(&ott, &img[q-8], 8);  // offset-to-top
                    if (ott < -0x100000 || ott > 0x100000) continue;
                    uint64_t vft = q + 8;
                    uint32_t n = 0;
                    for (uint64_t p = vft; in_file(p, 8); p += 8) {
                        uint64_t f = rd64(p);
                        bool code = false;
                        for (auto& s2 : segs)
                            if (f >= s2.vaddr && f < s2.vaddr + s2.filesz) code = true;
                        if (!code) break;
                        ++n;
                    }
                    printf("  %-22s vtable %#llx (%u virtuals)  [name %#llx]\n",
                           t.label, (unsigned long long)vft, n,
                           (unsigned long long)name_va);
                    json.push_back(std::string("{\"class\":\"")+t.label+
                                   "\",\"vtable\":"+std::to_string(vft)+
                                   ",\"virtuals\":"+std::to_string(n)+"}");
                    if (++found >= 2) break;
                }
                if (found >= 2) break;
            }
            if (found >= 2) break;
        }
        if (!found) printf("  %-22s name found (%zu sites), no vtable resolved\n",
                           t.label, name_vas.size());
    }

    std::ofstream js(argc>2 ? argv[2] : "data/sober_vm_map.json");
    js << "{\"sober_vm_map\": [";
    for (size_t i=0;i<json.size();++i) js << json[i] << (i+1<json.size()?",":"");
    js << "]}\n";
    printf("\n[*] wrote data/sober_vm_map.json\n");
    return 0;
}
