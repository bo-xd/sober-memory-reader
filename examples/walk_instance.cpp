// walk_instance.cpp — how to walk a Roblox instance in a memory dump/buffer,
// using the offsets documented for the Android client (see sober_offsets.hpp
// in the parent repo for the source dump these come from).
//
// The walk semantics are the non-obvious part:
//   instance + 0x18 -> ClassDescriptor -> +0x8 -> ptr -> ClassName string
//   instance + 0x70 -> NameContainer   -> +0x8 -> Name
//   instance + 0x68 -> Parent
// ClassName and Name are NOT inline strings at those offsets — they're
// reached through intermediate pointers. Getting this wrong is the #1
// mistake when writing a Sober-side walker.
//
// build: g++ -std=c++17 -O2 -o walk_instance walk_instance.cpp
// run:   ./walk_instance            (self-contained mock, no input needed)

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

// offsets for the android client build these were derived on
namespace Off {
    constexpr uintptr_t ClassDescriptor = 0x18;
    constexpr uintptr_t ClassName       = 0x8;   // relative to ClassDescriptor, ptr to string
    constexpr uintptr_t NameContainer   = 0x70;
    constexpr uintptr_t Name            = 0x8;   // relative to NameContainer
    constexpr uintptr_t Parent          = 0x68;
}

// tiny fake "process memory" so the example runs standalone
static std::string g_mem(0x10000, '\0');
static uint64_t g_base = 0x400000;

template <typename T>
static T rd(uint64_t va) {
    T v{};
    if (va >= g_base && va + sizeof(T) <= g_base + g_mem.size())
        memcpy(&v, g_mem.data() + (va - g_base), sizeof(T));
    return v;
}
static std::string read_cstr(uint64_t va) {
    std::string s;
    for (uint64_t p = va; p < g_base + g_mem.size(); ++p) {
        char c = g_mem[p - g_base];
        if (!c) break;
        s += c;
        if (s.size() > 64) break;
    }
    return s;
}

struct InstanceView { uint64_t addr; std::string cls, name; uint64_t parent; };

// the walk — this is the part to copy into a real tool
static bool describe_instance(uint64_t inst, InstanceView& out) {
    uint64_t classDesc = rd<uint64_t>(inst + Off::ClassDescriptor);
    if (!classDesc) return false;
    uint64_t clsNamePtr = rd<uint64_t>(classDesc + Off::ClassName);
    out.cls = clsNamePtr ? read_cstr(clsNamePtr) : "?";

    uint64_t nameContainer = rd<uint64_t>(inst + Off::NameContainer);
    if (!nameContainer) return false;
    uint64_t namePtr = rd<uint64_t>(nameContainer + Off::Name);
    out.name = namePtr ? read_cstr(namePtr) : "?";

    out.parent = rd<uint64_t>(inst + Off::Parent);
    out.addr = inst;
    return true;
}

int main() {
    // build a mock instance tree: Workspace <- Part("Baseplate")
    uint64_t instWorkspace = g_base + 0x1000;
    uint64_t instPart      = g_base + 0x2000;
    uint64_t descWorkspace = g_base + 0x3000, clsWs = g_base + 0x3800;
    uint64_t descPart      = g_base + 0x3100, clsPt = g_base + 0x3900;
    uint64_t ncWs = g_base + 0x4000, nameWs = g_base + 0x4800;
    uint64_t ncPt = g_base + 0x4100, namePt = g_base + 0x4900;

    auto w = [&](uint64_t va, auto v) { memcpy(g_mem.data() + (va - g_base), &v, sizeof(v)); };
    auto ws = [&](uint64_t va, const std::string& s) { memcpy(g_mem.data() + (va - g_base), s.c_str(), s.size() + 1); };

    w(instWorkspace + Off::ClassDescriptor, descWorkspace);
    w(instWorkspace + Off::NameContainer, ncWs);
    w(descWorkspace + Off::ClassName, clsWs);        ws(clsWs, "Workspace");
    w(ncWs + Off::Name, nameWs);                     ws(nameWs, "Workspace");

    w(instPart + Off::ClassDescriptor, descPart);
    w(instPart + Off::NameContainer, ncPt);
    w(instPart + Off::Parent, instWorkspace);
    w(descPart + Off::ClassName, clsPt);             ws(clsPt, "Part");
    w(ncPt + Off::Name, namePt);                     ws(namePt, "Baseplate");

    for (uint64_t inst : { instWorkspace, instPart }) {
        InstanceView v;
        if (describe_instance(inst, v))
            printf("%-12s name=%-12s parent=%#llx\n", v.cls.c_str(), v.name.c_str(),
                   (unsigned long long)v.parent);
    }
    return 0;
}
