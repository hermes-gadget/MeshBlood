# Blood ESP32-S3 toolchain feasibility

Status: **M1 investigation started** (2027-01-01). Question: can the pinned Blood compiler produce
a flashable ESP32-S3 (Heltec WiFi LoRa 32 V4) firmware image from Blood source? This document
records what has been measured and what Blood-ESP32 has to build.

## Measured baseline — Blood 0.0.25 probe, upstream `dev` pin checked

Tool: installed `blood 0.0.25 (store vintage #e480e909)`. The compiler-source facts below were read
from the v0.0.25 tree and re-checked at the pinned upstream revision
`f7d9eb3e638c7ec3cf9be08106c6a36b1f4e230d` (`dev`): no `esp32`/`xtensa` string appears in
`compiler/` or `docs/targets.md`, and `TargetArch` is still `Aarch64 | X86_64 | Wasm32`.

**The target table has no ESP32 / Xtensa entry.** `blood build` documents and enforces this:

```
$ blood build main.blood --target xtensa-esp32s3-elf
error: unrecognized target 'xtensa-esp32s3-elf'
supported: macos-arm64, macos-x64, linux-x64, linux-arm64, windows-x64, windows-arm64,
wasm32-unknown, wasm32-wasi, ios-arm64, ios-sim-arm64, maccatalyst-arm64, tvos-arm64,
tvos-sim-arm64, visionos-arm64, visionos-sim-arm64, watchos-arm64, watchos-sim-arm64,
android-arm64 (or an LLVM triple such as x86_64-unknown-linux-musl)
```

Compiler-source facts behind that error (read at the same revision):

- `compiler/codegen/target_profile.blood` holds `TARGET_PROFILES: [TargetProfile; 18]` — macOS,
  Linux, Android, Windows, wasm32 and the Apple app destinations.
- `TargetArch` has three variants: `Aarch64`, `X86_64`, `Wasm32`. There is no `Xtensa`.
- `CAbi` (`compiler/codegen/abi.blood`) has `Aapcs64`, `SysV64`, `Win64`, `Wasm32` — no Xtensa
  calling convention.
- `PtrWidth` already has `B32` (used by wasm32), so a 32-bit pointer target is not new to the
  layout code.
- `ObjFormat` already has `Elf` (Linux, Android). `Endian` has `Little`.
- The compiler emits LLVM IR and drives `clang` (via `BLOOD_CC`) for assembling and linking —
  the hook through which an Espressif LLVM/Clang could be used.

**Host sanity probe (control), run with the installed 0.0.25 binary — not with the pinned source.**
A minimal Blood program (`fn main() -> u8 { return 42 }`, five lines with its `namespace probe` line
and blank line) builds for `linux-x64` with
`blood build main.blood --target linux-x64 -o probe`; the binary runs and exits 42. This shows the
installed compiler works; the pinned upstream `dev` revision (f7d9eb3e…) has not been built on this
host — its source was only inspected (target table facts above).

## What Blood-ESP32 has to deliver

The compiler/runtime work is a separate public project:
[hermes-gadget/Blood-ESP32](https://github.com/hermes-gadget/Blood-ESP32). Stages from the
execution brief §3.3:

1. **Compiler target** — an ESP32-S3/Xtensa target profile: verified LLVM triple, data layout,
   pointer/integer widths, ABI, calling conventions, CPU and target features.
2. **LLVM integration** — pin Espressif LLVM/Clang that accept the generated IR; produce native
   objects; check linker compatibility, symbols, alignment, ABI interop, intrinsics, atomics.
3. **Embedded runtime** — adapt the Blood runtime and relevant standard-library services to
   ESP-IDF/freestanding conditions (startup, memory management, timing, errors, FFI).
4. **SDK and linking** — official ESP-IDF tooling, bootloader, partition/memory layout, a real
   flashable image from a Blood-authored program; the MeshBlood protocol stays Blood.
5. **Toolchain tests** — standalone compiler suite: scalar/aggregate layout, arithmetic, pointer/FFI
   behaviour, ownership/runtime, allocation, error paths, deterministic I/O, resource limits.
6. **Hardware evidence** — on the Heltec V4 with radio disabled: repeatable cold boot, serial
   output from Blood-authored code, deterministic computations, timers, safe reboot, build hashes.
7. **Reusable embedded support** — Blood bindings/services for the actual Heltec peripherals via
   vendor SDK APIs; other architectures tracked separately.
8. **Package and release** — pinned toolchain bundle or reproducible build recipe, SHA-verified
   artefacts, clean-checkout smoke test, host target regressions kept green.
9. **Independent review** — Astra sign-off on the exact compiler/runtime revision.

## Open questions for M1 (to answer with evidence)

- Does the pinned Blood LLVM IR match what Espressif's LLVM/Clang accepts (opaque pointers, data
  layout, atomics, intrinsics)? Which Espressif LLVM version pairs with it?
- Which Xtensa ABI variant (windowed vs call0) does the Espressif ESP32-S3 toolchain use for C,
  and can Blood's call lowering reach it?
- Does the Blood runtime depend on host OS services that must be replaced by ESP-IDF equivalents?
- Which parts of the standard library can be used in a freestanding build, and what must the
  embedded profile publish as unavailable?
- How is the image linked (bootloader + partition table + app) and which entry point does the
  runtime need?

## Evidence log

| Date | Check | Result |
| --- | --- | --- |
| 2027-01-01 | `blood --version` | `blood 0.0.25 (store vintage #e480e909)` |
| 2027-01-01 | `blood build main.blood --target xtensa-esp32s3-elf` | `error: unrecognized target 'xtensa-esp32s3-elf'` + supported list |
| 2027-01-01 | `blood build main.blood --target linux-x64 -o probe` | built, binary exits 42 (control) |
| 2027-01-01 | read `compiler/codegen/target_profile.blood` | 18 profiles; `TargetArch` = Aarch64 / X86_64 / Wasm32 |

## Update — 2027-01-01: the target exists in Blood-ESP32

Blood-ESP32 pin `1c8f0842b858e2b8fbf0542ab03b2a0f414a173e` (compiler state `5466e3cf6`) adds the
ESP32-S3 target. Measured:

| Check | Result |
| --- | --- |
| `blood build --target esp32s3 --emit ir` | 19 shards, `target triple = "xtensa-esp-unknown-elf"`, datalayout `e-m:e-p:32:32-v1:8:8-i64:64-i128:128-n32`, `-mcpu=esp32s3`, no `-fPIC` |
| `BLOOD_CC=esp-clang-21.1.3 blood build --target esp32s3 --emit staticlib` | `libblood.a` with the `blood_main` export and the freestanding runtime, Xtensa ELF objects |
| ESP-IDF v6.1.1 app (C `app_main` shim) linking the archive | `idf.py build` → 224,128-byte app image, flashed over USB |
| Non-trivial exports (`blood_sum(n)`, `blood_fact(n)`, `blood_tick_scale(t)`), ESP-IDF link | `idf.py build` -> 228,368-byte app image, flashed over USB |
| Run on Heltec WiFi LoRa 32 V4 after a **chip reset** (rst:0x15) | `blood_sum(100) = 5050`, `blood_fact(10) = 3628800` (runtime arguments, loops on the MCU), three periodic timer ticks (`blood_tick_scale = 8/15/22`), then a software-triggered second boot |
| Cold power-on boot | `examples/esp32s3-coldboot-record` writes reset reason, both Blood results, a completion marker and a CRC32 to NVS *after* the calls return; after two hand power cycles the next attach printed two POWERON records (`seq=2/3 reset=1 sum(100)=5050 fact(10)=3628800 complete=0x600d0001 crc=ok`) |
| Heap allocation (`std.buf`, `--opt 0`, compiler-matched std store) | works: `buf_push_len = 1`, `buf_one_len = 1`, `blood_heap_sum(50) = 1225` on the board; at `--opt 1+` esp-clang 21.1.3 crashes in PEI on `blood$std.rt.slab_free` |
| Multi-word ABI | fixed in Phase F: LLVM's Xtensa frame pointer sat in `a7` (the 6th argument register), corrupting a 24-byte record's high words; `frame-pointer=none` restores `a2..a7` |
| Error paths | `@overflow(trap)` and `std.buf.get` bounds traps both reach LLVM's trap → ESP-IDF `IllegalInstruction` panic with a backtrace (reset-boot evidence; no message writer yet) |
| Heap (`std.buf`) compile | compiles for `esp32s3` only with `--opt 0`; at `--opt 1+` esp-clang 21.1.3 crashes in PEI (`Cannot scavenge register` in `blood$std.rt.slab_free`) |

Update — 2027-01-02: with Blood-ESP32 `1c8f0842b` (tag-3 heap alignment fix: `std.rt`
buffer/string blocks request 16-byte alignment through `posix_memalign` because ESP-IDF `malloc`
is only 4-byte aligned) the M5 Heltec V4 companion firmware builds at `--opt s` with esp-clang
21.1.3 and runs the companion role over USB Serial/JTAG on the board (MeshBlood `12c5ace`,
`firmware/heltec_v4_companion/README.md`, [docs/evidence/m5-usb-device-info.log](evidence/m5-usb-device-info.log)).

Update — 2027-01-02 (pin `9a22c500a`): Blood-ESP32 PR #18 (merged as `9a22c500a`, now the pinned
revision) fixes the Xtensa movemask lowering — the Espressif LLVM Xtensa backend miscompiled the
wide bool-vector lane bitcast, so `str.find` with a one-byte needle and `std.bytes.find_byte`
returned no match on 16+-byte haystacks (issue #17). The M5 evidence binaries are built with a
compiler from that revision; a compiler rebuilt from the pin with a clean std store reproduces the
repeater staticlib byte-for-byte (`docs/evidence/m5-final-pass.log`). `docs/evidence/m5-xtensa-find-fix.log`
records the before/after device probe.

The boot record, logs and checksums are in Blood-ESP32 `docs/esp32s3-boot.md`. This page is about
toolchain capability only; the Blood core translation started in M2 and is recorded in
[docs/core-translation.md](core-translation.md).
