# ARM64 CLEO Runtime Research

Last reviewed: 2026-12-01

This note records external ARM64 CLEO-related source candidates examined while porting `GTA_CLEOMod`. They are references, not drop-in replacements for the embedded `libcleo.so` in this repository.

## Candidate: LuJimMods/LuJimCLEO64

Repository: https://github.com/LuJimMods/LuJimCLEO64

- License declared by the repository: GPL-3.0-or-later.
- Target: an AML loader plus a separate ARM64 CLEO core library.
- Its README identifies the current version as `v0.2.0-alpha` and explicitly says script execution, opcode interpretation, CLEO4/CLEO5 runtime support, and native CLEO plugins are not implemented.
- The hook, GameAPI, memory, offsets, plugin and compatibility source files are placeholders.
- The NDK configuration targets `arm64-v8a`, but a successful ARM64 build of this project would only demonstrate its loader/core scaffolding, not compatibility with legacy CLEO scripts.

**Decision:** do not use this as the runtime replacement. It may be useful as an example of a clean two-library AML packaging layout, but it does not supply the interpreter or runtime ABI this project needs.

## Candidate: RAZORRZR0/GTASA-DE-Android-ModLoader

Repository: https://github.com/RAZORRZR0/GTASA-DE-Android-ModLoader

Relevant source:
- `mods/cleo/cleo.cpp`
- `mods/cleo/Android.mk`
- `mods/cleo/Application.mk`
- `docs/arm64_map.md`

The repository declares MIT for its own project and states that its CLEO directory is a port of CLEO Android 2.0.1 under the upstream CLEO Android BSD-3 license. The Android build targets `arm64-v8a`. Its README targets package `com.rockstargames.gtasa.de`, GTA San Andreas: Definitive Edition version `1.87.0`, and explicitly says the repository has not been tested on a device.

Unlike the LuJim skeleton, this port contains a custom script loader/scheduler path and a set of custom opcode handlers. It demonstrates several ARM64-specific techniques:

- A 4 GiB address window for preserving 32-bit script-visible addresses while resolving them to 64-bit native addresses.
- A script code arena placed inside that address window.
- A game-specific AArch64 calling convention path for integer and floating-point arguments.
- Symbol lookup and hook setup against the DE `libUE4.so` exports and version-specific offsets.

These techniques are useful research material, but the implementation is coupled to the DE 1.87.0 package, its `libUE4.so` symbols, offsets, CRunningScript layout, and AML port. Its own comments say the legacy CLEO Android binary layout does not apply to DE. It also states that ARM32 `.so` plugins are unavailable in that environment. It therefore cannot be substituted into this repository as a compatible `libcleo.so`.

The address notes in `docs/arm64_map.md` include explicit `[INFERENCE]` and unresolved entries. Treat those as research notes, not guaranteed runtime contracts.

**Decision:** use it as a reference only when the intended target is specifically GTA SA: Definitive Edition 1.87.0. Do not copy its game offsets, hook addresses, or ABI assumptions into generic CLEOMod.

## Consequences for this port

1. No inspected candidate provides a drop-in AArch64 build of the exact embedded CLEO runtime used by this repository.
2. The legacy runtime source/binary remains the blocking dependency. The embedded payload is ELF32/ARM, and the current hook table, vtable, script-storage offsets and opcode dispatch belong to that runtime layout.
3. The SCM handle table and virtual-address space developed in this branch are reusable compatibility primitives, not replacements for the CLEO interpreter.
4. The AArch64 0DD2 adapter is cross-compiled and symbol-checked by CI, but it is not wired into a loadable AArch64 plugin while the old runtime guard remains active.
5. Do not remove the ARM64 build guard until a matching AArch64 CLEO core exists, its public interface is defined, all runtime/game offsets are validated for the target package, and a device test confirms script execution.

The working ARM32 branch `RUSJJ_CLEO_MOD` remains unchanged. All porting work remains isolated in `arm64-porting`.
