# sober-memory-reader

Memory-reader and class-anchor toolkit for the **Sober** Roblox runtime
(the unofficial Linux runner of the official Android Roblox client).

This is a **research / analysis tool**. It reads process memory and derives
class anchors (vtables) from the Android client's runtime RTTI — the same
reconnaissance layer script-executor authors build first. It does not inject
code, modify the client, or automate gameplay.

> Using executors against Roblox violates the Roblox Terms of Use. Know the
> rules you're working around, and never test against an account you care
> about (mobile clients enforce local kicks — `AndroidAnticheatKick`,
> `AndroidEmulatorKick`, `AndroidRootedKick` — see `examples/`).

## What works (verified against the live client)

| Capability | How |
|---|---|
| Find the running client | The engine maps from a **deleted memfd** — never by the `libroblox.so` name. The reader's signature: an executable mapping ≥ 90 MB whose path contains `memfd`/`deleted`. |
| Enumerate its memory layout | `/proc/pid/maps` is fully readable — segments, permissions, the whole layout. |
| Derive class vtables offline | The engine (118 MB, stripped, no exports) retains **14,595 Itanium RTTI typeinfo names** (`RBX::*`, `Luau::*`). `sober_locator` walks name → type_info → vtable on a base-0 image model (NDK r28 uses RELR/packed relocations — at base 0 the file contents are already final). |
| Self-read from inside the client | `selfdump.so` (`LD_PRELOAD`) snapshots the engine's `PT_LOAD` segments from *inside* the process — self-reads need no permissions. |

## Known limitations (measured, not assumed)

- **`/proc/<pid>/mem` on the running client is `EACCES`**: Sober's watchdog
  holds a ptrace attachment (one-tracer limit) and sandboxed processes are
  not dumpable. External readers are blocked by design; the supported path
  is the in-process reader (`selfdump.so`) or reading the parent relationship.
- **Sober's launcher sanitizes the client environment**: `LD_PRELOAD` set via
  `flatpak run --env=...` reaches the sandbox but is stripped when the
  launcher execs the client (verified via `/proc/pid/maps` — the preload is
  absent). Delivery therefore needs one of: patching the launcher binary,
  a launcher-side env hook, or Sober upstream support.
- The client kills itself ~2 minutes after launch when left at the menu —
  capture tooling must poll aggressively from launch.

## Usage

```bash
# 1. find + dump the running client (launch Sober first, or let the reader launch it)
python3 src/sober_reader.py live.dmp

# 2. derive class anchors from the client's library
#    (extract libroblox.so from the Sober APK, or feed a captured image)
g++ -O2 -o sober_locator src/sober_locator.cpp
./sober_locator /path/to/libroblox.so        # static (base-0) analysis
./sober_locator /path/to/dumped_image        # relocated image

# 3. in-process reader (bypasses the ptrace limitation entirely)
g++ -std=c++17 -O2 -shared -fPIC -o selfdump.so src/selfdump.cpp -ldl -lpthread
flatpak run --env=LD_PRELOAD=$PWD/selfdump.so --filesystem=$PWD org.vinegarhq.Sober
# -> engine image + region map written next to the repo
```

## Findings included

- `examples/anticheat_kicks_2.750.txt` — the Android client's complete
  kick/disconnect-reason enum table, auto-derived by restart-disassembly of
  its registration region (registrar at `+0x1B0EB7A`; every entry is
  `mov dword [rip+X], <id>` + `lea rdi, <name>` + registrar call).
  Highlights: `AndroidAnticheatKick` (0x12F), `AndroidEmulatorKick` (0x130),
  `AndroidRootedKick` (0x131), and a full `DisconnectRemoteAttestation*`
  family (boot/OS attestation).

## Repository layout

```
src/sober_reader.py     process discovery, mapping enumeration, memory dump
src/sober_locator.cpp   ELF64 + Itanium RTTI chain walker (vtable anchors)
src/selfdump.cpp        in-process memory reader (LD_PRELOAD delivery)
examples/               derived data samples
```

## Status

Research grade. The locator and reader are verified against a live
2.750.2046 client; the in-process reader is built and delivery-tested up to
the launcher-sanitization finding above. Contributions welcome —
especially a clean solution to the client-env sanitization.

## License

MIT
