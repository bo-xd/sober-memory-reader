#!/usr/bin/env python3
# live_capture.py v2 — catch the running Sober client and dump its mappings.
#
# Name-agnostic: Sober's loader does not map "libroblox.so" by that name in
# /proc/maps (verified last session) — so this version finds ANY process with
# a large mapping cluster, prints full diagnostics (pid/cmdline/mappings) so
# the engine mapping is identifiable, and dumps every mapping >= 1 MB into
# data/sober_live.bin with a region table in data/sober_live.meta
# (lines: <start_va hex> <size> <offset_in_dump> <perms> <path>).
import os, sys, time, subprocess

OUT   = sys.argv[1] if len(sys.argv) > 1 else 'data/sober_live.bin'
META  = OUT + '.meta'
BIG   = 1*1024*1024          # per-mapping dump threshold
CAP   = 1200*1024*1024       # total dump cap

subprocess.Popen(['flatpak', 'run', 'org.vinegarhq.Sober'],
                 stdout=open('/tmp/opencode/sober_run3.log','w'),
                 stderr=subprocess.STDOUT)
print('[*] Sober launched')

print('[*] polling for a big-mapping process (240s)...')
deadline = time.time() + 420
cand = None
while time.time() < deadline and not cand:
    for p in os.listdir('/proc'):
        if not p.isdigit(): continue
        try:
            with open(f'/proc/{p}/maps') as f: maps = f.readlines()
            with open(f'/proc/{p}/cmdline','rb') as f:
                cmdline = f.read().replace(b'\0', b' ').decode(errors='replace')[:90]
        except Exception: continue
        big = []
        for l in maps:
            parts = l.split()
            a, b = int(parts[0].split('-')[0],16), int(parts[0].split('-')[1],16)
            if b - a >= BIG: big.append((a, b, parts[1], parts[-1] if len(parts)>5 else ''))
        total = sum(b-a for a,b,_,_ in big)
        # VERIFIED signature (10:38/11:00 runs): engine maps as a >=90MB
        # executable region from /memfd:... (deleted) — Sober repacks it
        xbigs = [(a,b,perms,path) for a,b,perms,path in big
                 if 'x' in perms and (b-a) >= 90*1024*1024 and 'memfd' in path]
        if xbigs:
            print(f'[i] near-miss diagnostic pid {p}: cmd={cmdline[:60]}')
            for a,b,perms,path in xbigs:
                print(f'    x-mapping {a:#x}..{b:#x} {path}')
            cand = (p, cmdline, big, total)
            break
    if not cand: time.sleep(1)

if not cand:
    print('[!] no candidate found in time'); sys.exit(1)
pid, cmdline, big, total = cand
print(f'[+] pid {pid}: {cmdline}')
print(f'[+] {len(big)} mappings >= 1MB, total {total/1048576:.0f} MB')
for a,b,perms,path in big[:12]:
    print(f'    {a:#013x}-{b:#013x} {perms} {path}')

# dump
img = bytearray(); meta = []
with open(f'/proc/{pid}/mem','rb',0) as mem:
    for a,b,perms,path in big:
        if len(img) + (b-a) > CAP:
            print('[i] cap reached'); break
        try:
            mem.seek(a); data = mem.read(b-a)
        except Exception as e:
            print('[i] unreadable', hex(a), e); continue
        meta.append((a, len(data), len(img), perms, path))
        img += data
        print(f'    dumped {a:#x}..{b:#x} ({len(data)//1024} KiB) {path}')
open(OUT,'wb').write(img)
with open(META,'w') as f:
    for a,sz,off,perms,path in meta:
        f.write(f'{a:x} {sz:x} {off:x} {perms} {path}\n')
print(f'[+] wrote {OUT} ({len(img)//1048576} MB) + {META}')
