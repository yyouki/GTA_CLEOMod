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
2. The legacy runtime source/binary remains the blocking dependency. The embedded payload is ELF32/ARM, and the current hook table, vtable, script-storage offsets and opcode dispatch belong to that runtime layout. AML64/ARMPatch supplies an AArch64 hook backend candidate, but the old CLEO hook call sites have not been adapted to it.
3. The SCM handle table and virtual-address space developed in this branch are reusable compatibility primitives, not replacements for the CLEO interpreter.
4. The AArch64 0DD2 adapter is cross-compiled and symbol-checked by CI, but it is not wired into a loadable AArch64 plugin while the old runtime guard remains active.
5. Do not remove the ARM64 build guard until a matching AArch64 CLEO core exists, its public interface is defined, all runtime/game offsets are validated for the target package, and a device test confirms script execution.

The working ARM32 branch `RUSJJ_CLEO_MOD` remains unchanged. All porting work remains isolated in `arm64-porting`.


## Additional source-level audit (2026-12-01)

The repositories above were rechecked at source level rather than relying on their marketing descriptions.

### LuJimCLEO64 source state

Reviewed default-branch HEAD: `9b510655e8a85ac12812a014bd2fbf3610ad82d6` (commit date `2026-07-03T11:15:06Z`). The README still labels the project `v0.2.0-alpha` and says it does not execute scripts. Source inspection confirms:

- `core/src/OpcodeEngine/OpcodeRegistry.cpp` only stores opcode metadata and logs registrations; it does not dispatch or interpret script opcodes.
- `core/src/Compatibility/CompatibilityStub.cpp` and `core/src/GameAPI/GameAPIStub.cpp` contain placeholders.
- `core/src/Script/ScriptScanner.cpp` classifies files and populates a database; it does not parse or run CSA/CSI bytecode.

This confirms that its ARM64 build is loader/scanner scaffolding, not a replacement CLEO VM.

### CLEO-ANDROID original source state

Reviewed `cleolibrary/CLEO-ANDROID` default branch at the time of this audit. Its `src/armhook.cpp` implements Thumb call replacement and Thumb function trampolines. `src/core_asm.s` declares `.code 16`, uses ARM32 registers R0-R7, and calls through `blx R7`. Those pieces cannot be reused as an AArch64 hook/call backend without a dedicated port.

### GTA SA: Definitive Edition ARM64 port

The `RAZORRZR0/GTASA-DE-Android-ModLoader` source file `mods/cleo/cleo.cpp` identifies its target as package `com.rockstargames.gtasa.de`, `libUE4.so v1.87.0`, ARM64. The implementation comments document a DE-specific `CRunningScript` layout, UE4-relative function hooks, a 4 GiB address window, and that ARM32 plugins are unavailable. This is a game-specific port, not an ABI-compatible runtime for this repository's legacy `libcleo.so`/original GTA SA target.

**Conclusion:** no audited candidate currently supplies a drop-in core for this branch. The next prerequisite remains an AArch64 interpreter/runtime for the exact target game family, followed by verified game layouts and actual device acceptance tests.


## Pinned AndroidModLoader / ARMPatch AArch64 hook backend

Rechecked the exact dependency revisions used for this port:

- AndroidModLoader: `ff1cd71cff9b03660cc252413ac48bc97109c7f5`
- ARMPatch: `62f670228d712286d368c7d73cd9835e371ee979`
- AML_PrecompiledLibs: `d1a9f0565cd7a2c289556edafdfd1c21a249139d`
- AArchASMHelper: `08a02013adb1422d0dd8ca6156728c1625914465`
- xDL: `1e0b6254165a2ddcbd32f77a371700c69155acf8`

AndroidModLoader documents `AML64` for `arm64-v8a`; its AArch64 `HookInline` path calls `GlossHookInternal` with `i_set::$ARM64`. The pinned ARMPatch Android build defines `__USEGLOSS`, so the normal AArch64 branch-hook implementation uses Gloss (`GlossHookBranchB/BL`) and A64 instruction helpers. Its `A64HookFunction` call is a fallback branch used when Gloss is not selected, not the normal pinned configuration.

The pinned AML_PrecompiledLibs commit contains `arm64-v8a/libGlossHook.a`. The dependency stack therefore provides a concrete AArch64 hook backend candidate and a prebuilt ARM64 archive; it is no longer accurate to describe hook backend availability itself as missing.

The legacy CLEO-ANDROID tree still contains a separate Thumb-only call-site/trampoline implementation in `src/armhook.cpp`, ARM/Thumb emitters in `src/memutils.cpp`, and a Thumb `core_asm.s` call bridge. These must be replaced or adapted to AML64. A CI step now downloads the exact pinned ARMPatch, AArchASMHelper, AML_PrecompiledLibs and xDL revisions, compiles ARMPatch.cpp for `aarch64-linux-android21`, and checks the static GlossHook archive members for ELF64/AArch64. This is still a compile audit: it does not prove live-hook behavior, game-layout compatibility, or a loadable CLEO plugin.

Remaining blockers are the ELF32 embedded CLEO core, the complete AArch64 CLEO interpreter/runtime, verified target-game script structures/symbols/offsets, integration of AML64 hooks into the wrapper, and physical-device acceptance tests.
