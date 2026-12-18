// selfdump.cpp — EIDOLON Sober delivery + self-dump (Linux, native).
//
// LD_PRELOAD'd into the Sober client process (flatpak run --env=LD_PRELOAD=...).
// Constructor: locate the engine module (libroblox — the biggest file-backed
// mapping in dl_iterate_phdr), snapshot its PT_LOAD segments from *inside*
// the process (self-reads need no permissions), and write the image + a
// region map for the host-side locator.
//
// This is also the executor's future entry point: same preload path, same
// module-locating logic, then Luau integration instead of the dump.
//
// Build: g++ -std=c++17 -O2 -shared -fPIC -o bin/selfdump.so linux/selfdump.cpp -ldl
// Use:   flatpak run --env=LD_PRELOAD=<path-in-sandbox>/selfdump.so org.vinegarhq.Sober

#define _GNU_SOURCE
#include <link.h>
#include <dlfcn.h>
#include <elf.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <unistd.h>
#include <pthread.h>

struct Seg { uint64_t vaddr, filesz, memsz, off; };

static void logline(const std::string& s) {
    // best-effort log: try several writable paths
    const char* paths[] = {"/home/bo/roblox-re/eidolon/data/selfdump.log",
                           "/tmp/eidolon_selfdump.log",
                           "eidolon_selfdump.log"};
    for (auto* p : paths) {
        FILE* f = fopen(p, "a");
        if (f) { fprintf(f, "%s\n", s.c_str()); fclose(f); return; }
    }
}

static bool dump_self(const std::string& outpath, uint64_t base,
                      const std::vector<Seg>& segs) {
    FILE* f = fopen(outpath.c_str(), "wb");
    if (!f) return false;
    for (auto& s : segs) {
        // write vaddr-relative content; BSS part zeros
        std::vector<char> buf(s.filesz ? s.filesz : 1);
        if (s.filesz) memcpy(buf.data(), (const void*)(base + s.vaddr), s.filesz);
        fwrite(buf.data(), 1, s.filesz, f);
    }
    // region map
    FILE* m = fopen((outpath + ".meta").c_str(), "w");
    if (m) {
        uint64_t off = 0;
        for (auto& s : segs) {
            fprintf(m, "%llx %llx %llu %d\n",
                    (unsigned long long)(base + s.vaddr),
                    (unsigned long long)s.memsz,
                    (unsigned long long)off, 1);
            off += s.filesz;
        }
        fclose(m);
    }
    fclose(f);
    return true;
}


void try_dump_once();
void try_dump_impl() {
    // find the biggest module in the phdr list = the engine
    struct Mod { uint64_t base; std::string name; std::vector<Seg> segs; uint64_t total; };
    std::vector<Mod> mods;
    dl_iterate_phdr([](struct dl_phdr_info* info, size_t, void* data) -> int {
        auto* mods = (std::vector<Mod>*)data;
        Mod m; m.base = info->dlpi_addr; m.name = info->dlpi_name ? info->dlpi_name : "";
        m.total = 0;
        for (int i = 0; i < info->dlpi_phnum; ++i) {
            const auto* p = &info->dlpi_phdr[i];
            if (p->p_type != PT_LOAD) continue;
            Seg s{p->p_vaddr, p->p_filesz, p->p_memsz, p->p_offset};
            m.segs.push_back(s);
            m.total += p->p_memsz;
        }
        if (m.total > 0x1000000) mods->push_back(m);   // >16 MB = engine-scale
        return 0;
    }, &mods);
    if (mods.empty()) { logline("[i] no big module yet"); return; }
    Mod* engine = &mods[0];
    for (auto& m : mods) if (m.total > engine->total) engine = &m;
    logline("[+] engine module: base=" + std::to_string(engine->base) +
            " total=" + std::to_string(engine->total) + " name=" + engine->name);

    const char* outs[] = {"/home/bo/roblox-re/eidolon/data/sober_live_selfdump.bin",
                          "/tmp/sober_live_selfdump.bin",
                          "sober_live_selfdump.bin"};
    for (auto* o : outs)
        if (dump_self(o, engine->base, engine->segs)) {
            logline(std::string("[+] dumped to ") + o);
            return;
        }
    logline("[!] all dump paths failed");
}

static void* worker(void*) {
    // libroblox is dlopened by Sober at runtime — wait for it to appear
    for (int i = 0; i < 180; ++i) {
        usleep(1000*1000);
        // re-run discovery each second; dump when the engine shows up
        try_dump_impl();
        FILE* f = fopen("/home/bo/roblox-re/eidolon/data/sober_live_selfdump.bin","rb");
        if (f) { fclose(f); logline("[+] dump present, worker done"); return nullptr; }
    }
    return nullptr;
}

__attribute__((constructor)) static void on_load() {
    logline("[+] selfdump.so loaded (pid " + std::to_string(getpid()) + ")");
    static pthread_t t;
    pthread_create(&t, nullptr, worker, nullptr);
}
