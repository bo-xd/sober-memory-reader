# sober-memory-reader

read memory and find class vtables in the **Sober** roblox client (the
android client running on linux).

made for anyone poking at sober with gdb / frida / ida — this saves you the
couple of days it took to figure out where the client actually lives in
memory and how to get useful anchors out of it.

## what it does

- **finds the running client.** sounds trivial, it isn't: the engine
  (`libroblox.so`, 118MB) is mapped from a *deleted memfd*, so it never shows
  up by name in `/proc/pid/maps`. the reader matches it by shape instead —
  an executable mapping ≥90MB backed by memfd.
- **dumps it.** `/proc/pid/mem` is blocked on the client (sober's watchdog
  holds a ptrace attachment, so you get EACCES) — so there's also
  `selfdump.so`, a `LD_PRELOAD` that reads the process's own memory from
  inside. no permissions needed when you *are* the process.
- **pulls class vtables out of the engine.** the binary is stripped with no
  exports, but it kept 14,595 RTTI typeinfo names (`RBX::*`, `Luau::*`).
  `sober_locator` walks name → type_info → vtable. works on the extracted
  lib or on a memory dump.

## quick start

```bash
# find + dump the running client (launch sober first, or let it launch for you)
python3 src/sober_reader.py live.dmp

# derive class anchors from the engine library
g++ -O2 -o sober_locator src/sober_locator.cpp
./sober_locator /path/to/libroblox.so      # extracted from the sober apk
```

the in-process reader (works around the ptrace block entirely):

```bash
g++ -std=c++17 -O2 -shared -fPIC -o selfdump.so src/selfdump.cpp -ldl -lpthread
flatpak run --env=LD_PRELOAD=$PWD/selfdump.so --filesystem=$PWD org.vinegarhq.Sober
# engine image + region map land in the repo folder
```

## stuff worth knowing

- **sober's launcher strips `LD_PRELOAD`** before exec'ing the client. yes,
  on purpose — it's the obvious injection vector. the preload still works on
  the launcher itself, and patching the launcher to keep the var is easy.
- **the client has its own anticheat.** I pulled the whole kick table out of
  it (`examples/anticheat_kicks_2.750.txt`) — kicks are local and instant on
  android, unlike the delayed windows bans. highlights:

  ```
  0x12F AndroidAnticheatKick     0x130 AndroidEmulatorKick
  0x131 AndroidRootedKick        0x132 ScreentimeLockoutKick
  0x13C+ DisconnectRemoteAttestation* (boot/OS attestation family)
  ```

- the client kills itself ~2 min after launch when left sitting at the menu.
  capture tooling needs to poll aggressively from launch.
- don't be reckless with your main account. kicks are instant but telemetry
  still goes home — use an alt while testing.

## files

```
src/sober_reader.py     process discovery, mapping enumeration, memory dump
src/sober_locator.cpp   ELF64 + itanium RTTI chain walker (vtable anchors)
src/selfdump.cpp        in-process memory reader (LD_PRELOAD delivery)
examples/               derived data (kick table for 2.750.2046)
```

## status

research grade. locator and reader verified against a live 2.750.2046
client. known open item: static-image vtable resolution needs the android
packed-relocation (ANDROID_RELA) decoder — the live-image route already
works without it. PRs welcome, especially that one.

MIT — see LICENSE.
