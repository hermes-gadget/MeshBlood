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
