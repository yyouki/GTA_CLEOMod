# CLEOMod ARM64 Porting Status

**Working branch:** `arm64-porting`  
**Baseline branch:** `RUSJJ_CLEO_MOD`  
**Status:** The full legacy CLEOMod ARM64 port is not complete. A separate AML64 module builds as ELF64/AArch64, installs a `ProcessOneCommand` hook, loads `.csa` scripts, and dispatches `0AC6`, `0DD1`-`0DDD`, and `0DDE` only for scripts owned by its loader. `0DD7` and `0DDA` fail closed because their raw 32-bit game-image address model is not implemented. Opcodes from other scripts are passed to the original dispatcher. The original embedded CLEO core and root ARM32 wrapper remain 32-bit, so the full-runtime ARM64 guard is intentionally retained.

## Latest verified CI artifact

Run [#319](https://github.com/yyouki/GTA_CLEOMod/actions/runs/47264678394)
completed successfully on commit
`5c37ff05c8a4e9c350c001cb844c8c7da933093e`. It passed the host regression
suite, utility-opcode tests under ASan/UBSan, QEMU AArch64 tests, the Android
NDK build of the standalone ARM64 module, ELF64/AArch64 verification, the
pinned ARMPatch audit, and the ARM32 baseline build and architecture checks.

Artifacts:
- `cleomod-arm64-native-opcode-module` (265,965 bytes)
- `cleomod-arm32-baseline` (355,589 bytes)

The ARM64 artifact is a partial standalone opcode module, not a full CLEOMod
runtime or a device-validated release. In-game testing remains NOT RUN.

## Confirmed blockers

### 1. Embedded CLEO runtime is 32-bit

`libcleo.cpp` embeds `cleoData[100160]`. Its ELF header begins with:

- ELF magic: `7F 45 4C 46`
- `EI_CLASS = 1` (`ELFCLASS32`)
- `EI_DATA = 1` (little-endian)
- `e_machine = 40` (`EM_ARM`)

An AArch64 process cannot load this 32-bit shared object with `dlopen()`. The wrapper itself being compiled as ELF64 would not change the embedded runtime.

The CI check in `scripts/verify_embedded_cleo_abi.py` extracts the byte array and verifies this architecture explicitly.

### 2. Wrapper contains ARM32-only code

The legacy root `main.cpp` still contains the Thumb-only `Opcode0DD2_inject()` trampoline and remains ARM32-only. The separate `arm64_runtime` target now has its own AArch64 context-call bridge; this does not make the embedded 32-bit core or root wrapper safe for ARM64.

### 3. Wrapper assumes old binary offsets

The preload path derives addresses from fixed offsets in the loaded CLEO runtime, including the CLEO interface, opcode hooks, script storage and menu state. Those offsets are tied to the embedded binary layout and cannot be reused for a rebuilt AArch64 runtime without symbol/pattern validation.

### 4. Pointer-width audit is still required

The public CLEO interface intentionally uses 32-bit script addresses and 32-bit SCM values in several places. Those data widths must remain 32-bit where specified, while native pointers, function addresses, containers and callback signatures must be pointer-width safe. Converting every `uint32_t` to `uintptr_t` would also be incorrect.


### 5. The script API stores some native pointers in 32-bit values

This is a separate compatibility problem from the C++ process pointer size. The CLEO script data union in `cleo.h` uses `int32_t`/`uint32_t` values. Several opcodes currently put native addresses or opaque handles into those 32-bit fields:

- `cleo201_refactor.cpp:48` narrows the result of `GetMainLibrarySymbol()` to `uint32_t`.
- `cleo201_refactor.cpp:131,243` store allocated memory addresses in `int` script values.
- `cleo4opcodes.cpp:249,313,341,356,374` store file, script, library or symbol handles in `int` script values.
- `cleo4opcodes.cpp:449-453,674,682` convert script-variable pointers or allocated-memory addresses to `int`.
- `cleohelpers.h:26` exposes the last opcode-call handle as `int`, and several helpers read 32-bit script values as addresses.

Changing these locals to `uintptr_t` alone would not solve the problem: the value is ultimately written to or read from a 32-bit SCM slot. A compatible AArch64 design needs a versioned pointer/handle strategy, including a decision for scripts that perform arithmetic on raw addresses. This is a separate API design and compatibility phase, not a mechanical type replacement.

## Porting sequence

1. **Opcode coverage:** extend the standalone AArch64 module beyond its current partial utility set; prioritize image-relative memory, pattern search, invokable scripts and the remaining CLEO4/CLEO5 opcodes.
2. **Script formats:** add `.csi` invokable scripts and `.fxt` text loading, plus restart/save-load lifecycle handling.
3. **Memory/address API:** implement safe 64-bit image-base aliases and bounded memory operations without exposing truncated native pointers.
4. **Legacy core replacement:** either port the remaining CLEO runtime or keep the standalone module as a separately versioned runtime; do not re-enable the old embedded ELF32 core in an ARM64 process.
5. **Device acceptance tests:** validate AML loading, `.csa` startup, opcode behavior, script termination/restart, input/UI, memory operations and unsupported-version failure on an actual GTA SA 2.10 64-bit device.

## Acceptance criteria for enabling ARM64

ARM64 must not be added to `APP_ABI` until all of these are true:

- The embedded or separately loaded CLEO runtime is ELF64/AArch64.
- The AML wrapper is ELF64/AArch64.
- No AArch32/Thumb trampoline or instruction patch is reachable in an AArch64 build.
- Native pointers and function addresses are not narrowed to 32 bits.
- The runtime identifies and validates supported game builds before applying offsets or hooks.
- ARM32 and ARM64 CI builds verify their respective ELF class and machine.
- Runtime tests have been completed on an actual supported 64-bit game process.

## Current CI scope

The workflow now builds two separate outputs: the unchanged ARM32 baseline and a partial `libCLEOMod64.so` from `arm64_runtime/Android.mk`. The root `Android.mk` still rejects the full legacy ARM64 build because `libcleo.cpp` embeds an ELF32/EM_ARM core. A green partial-module CI run is not a full CLEOMod ARM64 completion claim.


Workflow activation note: after enabling GitHub Actions, a new push is required to trigger the baseline job; enabling workflows does not replay earlier pushes.

## External ARM64 reference reviewed

The public [LuJimCLEO64](https://github.com/LuJimMods/LuJimCLEO64) repository is an ARM64 AML project scaffold, but its README labels v0.2.0-alpha as a foundation that does **not** execute CLEO scripts. It also lists opcode interpretation, CLEO4/CLEO5 runtime and native CLEO plugins as not implemented. Its ARM64 loader and build layout are useful references only; they are not a drop-in AArch64 runtime for this project.

The older [CLEO-ANDROID](https://github.com/cleolibrary/CLEO-ANDROID) source tree inspected for this port still uses ARMv7/Thumb build flags and ARM/Thumb-specific hook assembly. It therefore cannot be treated as an existing AArch64 backend either.

## AArch64 CI preflight

The workflow compiles the GTA SA 2.10 PSDK adapter and AML64 hook surface, executes host and QEMU AArch64 tests, builds the standalone `libCLEOMod64.so`, audits the pinned ARMPatch/Gloss backend, checks ELF64/AArch64 objects, and separately rebuilds/verifies the ARM32 baseline. These checks establish build and ABI consistency only; they do not prove that the game binary exposes the expected symbols or that scripts execute correctly on-device.

## Verified ARM32 baseline run

GitHub Actions run [#1](https://github.com/yyouki/GTA_CLEOMod/actions/runs/46445353476) on `arm64-porting` completed successfully on 2026-11-30. All nine ARM32 baseline steps passed and the `cleomod-arm32-baseline` artifact was uploaded. This is a verified ARM32 baseline, not an ARM64 release.

## Runtime source architecture audit

The candidate CLEO-ANDROID 2.0.1 source tree was inspected beyond its Android.mk:

- `src/common.h` defines the source's generic pointer alias, but the implementation still treats several address values as 32-bit.
- `src/memutils.cpp` narrows code addresses to `uint32_t` for page alignment and relative branch calculations, and writes ARM/Thumb-specific instruction sequences.
- `src/armhook.cpp` provides only Thumb and ARM hooks, with fixed trampoline sizes and ARM-state assumptions.
- `src/core_asm.s` and `src/core_asm.h` implement a 32-bit ARM register-context call using R0-R7 and Thumb instructions.
- `src/libres.cpp` parses only ELF32 headers/symbols and reads mapped address ranges with 32-bit `%x` fields.
- `src/core.cpp` applies legacy per-game offsets and routes calls through the ARM/Thumb hook backend.

This gives a concrete porting boundary: an AArch64 runtime needs a native ELF64 resolver, AArch64-safe memory patching/trampolines and call-context handling, plus independently validated offsets for the actual 64-bit game build. Merely changing the pointer alias or NDK ABI setting would leave the loader, symbol resolver and hook engine incorrect.

## 32-bit SCM token registry foundation

A first reusable ABI component now exists in `runtime/scm_native_handle_table.h/.cpp`. It stores a native value as `uintptr_t` and returns a positive 31-bit SCM token. Token fields identify the resource kind, slot generation and slot index. A stale token cannot resolve after an erase/reuse, and a slot is retired rather than allowing its generation to wrap.

The initial unit test uses native values wider than 32 bits and checks resolution, type separation, erase, stale-token rejection, slot reuse, and invalid inputs.

**Integration status: the first resource family is wired in, with limitations.** The registry is now used by the file opcodes in both `cleo4opcodes.cpp` and `cleo5opcodes.cpp`. On AArch64, `OPEN_FILE` stores a typed 32-bit token for the native `FILE*`; close, seek, read, write, string, scan, file-position and block-file opcodes resolve the token before using the native file. ARM32 keeps the historical pointer-in-SCM representation.

Before `CLEO_StartScripts` closes the open files, it invalidates all file tokens. A stale SCM value therefore cannot resolve to a closed `FILE*`. The host-side file-handle test exercises store, resolve, take, stale-token rejection and token generation using native pointers wider than 32 bits. The AArch64 toolchain probe also compiles the shared file-handle helpers and registry source as ELF64/AArch64 objects.

This does **not** make all file-related pointer usage safe on AArch64: `READ_BLOCK_FROM_FILE` and `WRITE_BLOCK_TO_FILE` still accept a raw buffer address in a 32-bit SCM value, and that address model needs its own compatibility plan. Scripts that inspect or do arithmetic on a raw `FILE*` value will also need a migration path. The full CLEOMod ARM64 build remains blocked by the embedded ELF32 runtime, Thumb trampoline, game-specific offsets and other raw pointer-valued opcodes.

## GTA SA 2.10 AArch64 script API candidate

The pinned AndroidModLoader PSDK revision
`6dd5c931d74050802b6f3b5b60aab6922edcb0f7` explicitly lists GTA SA v2.10
(64-bit) as a supported target. Its `RunningScript.h` provides an
AArch64-specific `CRunningScript` layout (`CHECKSIZE(..., 0x100, 0x130)`),
32-bit `tScriptParam` SCM words, and native-pointer script bytecode cursors.
It declares `CollectParameters`, `GetPointerToScriptVariable`, and
`ProcessOneCommand` through the target's C++ symbols.

The PSDK's `Events.h` and symbol declarations are now used by the separate AML64 module. `runtime/arm64/gtasa210_psdk_script_access.*` reads bounded script regions and delegates parameter/variable access to the PSDK. `ProcessOneCommand` is hooked through AML64, and the opcode dispatcher is wired to the script loader and native-call host adapter. The module is built, but the expected symbols and hook behavior still require device validation.

CI downloads the PSDK at the exact pinned revision and cross-compiles both
the ABI probe and script-access adapter for Android AArch64. The probe asserts
the 64-bit pointer width, 32-bit SCM parameter width and 0x130-byte
`CRunningScript` layout, and instantiates the PSDK before-event interface.

This is stronger than a generic ABI probe, but it still does not prove the installed game's binary matches the PSDK's expected build or that the hook resolves the expected symbol at runtime. The module fails closed if required library/symbol lookups fail; live behavior still needs device validation.

## Minimal CLEO .csa script loader

The standalone module now preloads raw GTA SA `.csa` files from
`$EXTERNAL_STORAGE/cleo/sa/` into a process-lifetime 2 MiB arena, registers
each script's exact bytecode range, and starts it through the pinned PSDK
`CTheScripts::StartNewScript` API after the first `CGame::Process` event.
The loader sorts filenames for deterministic order and caps the script count
at 64. It does not yet load `.csi` invokable scripts or `.fxt` text files.

The loader now makes the implemented CLEO opcode handlers reachable from
its own loaded scripts. At this stage it supports `0AC6`, `0DD1`-`0DD6`, and
`0DDE`; other CLEO-specific opcodes remain unsupported. The dispatcher leaves
unmanaged scripts to the original game/CLEO handler. Script loading and
execution still require device validation.

## External CLEO script-buffer registration

The PSDK bytecode-view adapter can now include up to 64 externally owned
script regions in addition to the GTA main and streamed-script buffers.
The exported C ABI functions
`cleomod_arm64_register_external_script_region` and
`cleomod_arm64_unregister_external_script_regions` let a future ARM64 CLEO
loader register and release its bytecode buffers. Regions are bounded to
16 MiB each, owner-scoped, overlap-checked, and copied under a mutex before
cursor validation.

The standalone .csa loader now registers its external script buffers through
this registry. The C ABI remains available for any additional future loader.
The caller must keep each registered buffer alive until all scripts using it
have stopped; unregistering is not a synchronization barrier for in-flight
script execution.

## Standalone ARM64 module target

A separate `arm64_runtime` NDK target packages the PSDK script adapter,
AML64 `ProcessOneCommand` hook, typed native-handle registry, and AAPCS64
native-call bridge as `libCLEOMod64.so`. It is intentionally separate from
the existing root `Android.mk`: the ARM32 build remains unchanged and the
full legacy ARM64 build guard remains in place.

This module currently covers CLEO opcode `0AC6`, opcodes `0DD1`, `0DD2`-`0DD6`, and
`0DDE`; it is not
a complete replacement for the embedded CLEO interpreter or the rest of
CLEOMod's opcode set. CI builds the standalone ARM64 shared object and checks
its ELF architecture and exported AML entrypoint. Device installation and
in-game validation are still required.

## Legacy CLEO opcode adapter (0AC6, 0DD1-0DD6 and 0DDE)

The hook callback recognizes these legacy CLEO opcodes:
- `0AC6` (`GET_LABEL_POINTER`): reads the signed label offset first, then
  the destination variable, and maps the offset to a bounded 32-bit SCM
  virtual address. Offsets outside the owning `.csa` bytecode are rejected.
- `0DD1`: resolves a static fixed-short, fixed-long, or Pascal symbol name
  from `libGTASA.so`, stores the full native function address in the typed
  handle registry, and writes only the 32-bit SCM handle to the destination.
- `0DD2`: calls a typed function handle using the per-script 50-word
  integer context and the AArch64 context-call bridge. The result is written
  back to context word zero, matching the legacy context adapter.
- `0DD3` / `0DD4`: set and read one of the per-script integer context words.
  Register indices outside 0-49 terminate the script safely.
- `0DD5`: reports Android platform value 1.
- `0DD6`: reports CLEO's `VER_GTASA_2_00_OR_HIGHER` value 17 for the pinned
  GTA SA 2.10 target.
- `0DDE`: uses the PSDK parameter readers, the bounded script cursor adapter,
  typed function-handle resolution, and the existing AAPCS64 call bridge.

The 0DD1 adapter accepts number-variable destinations and static fixed-short,
fixed-long, or Pascal strings; unsupported operand forms yield a zero function
token. String-variable pointer semantics remain gated until they are verified
against the exact GTA SA 2.10 PSDK implementation.
Malformed operands terminate the current script rather than leaving its cursor
misaligned. 0DDE consumes the encoded argument stream for stale function
handles without calling native code. Partial parameter reads and malformed
token streams terminate the script because safe resynchronization is not
possible.

The adapter is compiled into the standalone AML64 module and called through
its `ON_MOD_LOAD` entrypoint after the process hook and script-loader setup.
It has not yet been exercised against a live GTA SA process.

## GTA SA 2.10 ProcessOneCommand interception adapter

A new compile-checked adapter resolves the pinned PSDK symbol
`_ZN14CRunningScript17ProcessOneCommandEv` from `libGTASA.so` and installs
it through AML64's process-lifetime `AML::Hook` API. The replacement validates
the current script cursor against known main, streamed, and registered external
bytecode regions; reads the current 16-bit SCM opcode; and offers the
implemented legacy CLEO opcode set to the callback. The dispatcher callback
consumes these opcodes only for scripts owned by the external `.csa` loader.
For unmanaged scripts, invalid cursors, unknown opcodes, or declined commands,
the original GTA dispatcher is called.

The callback performs bounded parameter parsing, native-address validation,
and result writeback for the supported opcode subset. The standalone module
installs the hook from its `ON_MOD_LOAD` entrypoint after callback state is
initialized. The live game callback has not yet been tested. Because
`AML::Hook` has no removal handle, installation is process-lifetime.

## AML64 function-hook and GTA SA 2.10 method symbol surface

The AML64 backend now exposes the pinned AML function-hook API
(`AML::Hook`), library-handle lookup, and symbol lookup in addition to the
Gloss `HookInline` adapter. A compile probe checks the PSDK declaration of
`CRunningScript::ProcessOneCommand` as an `int8_t` no-argument member
function and references the expected mangled symbol in `libGTASA.so`.

The `AML::Hook` API does not return a removable hook handle; it is therefore
used as a process-lifetime hook operation. The standalone module now installs
the hook from its `ON_MOD_LOAD` entrypoint. Exact target-build identification,
original function lifetime, callback behavior, and runtime rollback still
require device validation.

## Bounded GTA SA 2.10 script bytecode views and cursor synchronization

The PSDK adapter now resolves a `CRunningScript` bytecode view only from
known GTA SA memory regions: the main `ScriptSpace` range bounded by
`MainScriptSize`, or one of the loaded streamed-script buffers bounded by
its recorded `m_nsize`. Unknown script bases, out-of-range cursors,
ambiguous overlapping regions, and offsets too large for the 32-bit SCM
cursor are rejected. Opcode reads use explicit little-endian 16-bit decoding.

The 0DDE host adapter supports an optional two-way cursor bridge. Before
reading parameters it commits the decoded signature offset to the native
script cursor; after every parameter or variable read it retrieves the native
cursor and updates the portable offset. This addresses a real integration
hazard: PSDK `CollectParameters` and `GetPointerToScriptVariable` advance
`CRunningScript::m_pCurrentIP`, while the portable parser tracks a separate
offset. Cursor synchronization failure stops execution before the native call.

Host and QEMU tests cover bounded bytecode views and cursor synchronization.
CI cross-compiles the PSDK adapter for Android AArch64. The standalone module
now links the hook and dispatcher into an ELF64/AArch64 AML plugin, but this is
not a complete CLEO opcode dispatcher or a device acceptance test.

## Additional AArch64 hook backend research

The current AndroidModLoader interface is more capable than the legacy CLEO source:

- `IAML::Hook` exposes an inline function hook with an original-function pointer.
- `IAML::Redirect` and `IAML::PlaceJMP` operate on `uintptr_t) addresses.
- AML interface version 1.2.2 adds AArch64 register context (`GlossRegisters` with 64-bit X registers), `RedirectReg`, `HookInline`, `ToggleHook` and `DeHook`.

The pinned [AndroidModLoader](https://github.com/RusJJ/AndroidModLoader/tree/ff1cd71cff9b03660cc252413ac48bc97109c7f5) source exposes an `AML64` interface for `arm64-v8a`. Its AArch64 path uses GlossHook for register-context inline hooks and supports `HookInline`, `RedirectReg`, `ToggleHook` and `DeHook`.

The companion [ARMPatch](https://github.com/RusJJ/ARMPatch/tree/62f670228d712286d368c7d73cd9835e371ee979) repository is pinned with `__USEGLOSS` in its Android build. Under that configuration, its AArch64 branch selects `i_set::$ARM64` for branch hooks and uses Gloss instruction helpers for A64 branches. The alternate `A64HookFunction` call is only the non-Gloss fallback; it is not the normal pinned build path. The pinned [AML_PrecompiledLibs](https://github.com/RusJJ/AML_PrecompiledLibs/tree/d1a9f0565cd7a2c289556edafdfd1c21a249139d) tree contains `arm64-v8a/libGlossHook.a`, and the pinned [AArchASMHelper](https://github.com/RusJJ/AArchASMHelper/tree/08a02013adb1422d0dd8ca6156728c1625914465) provides AArch64 instruction encoders.

Therefore, a separate custom hook engine is not the first prerequisite: the existing AML/ARMPatch stack is a credible AArch64 backend candidate. The remaining work is to compile and audit those exact pinned sources and archive, then adapt CLEO's old hook call sites to the AML64 API. Before using it on live game code, validate branch reach, original-instruction relocation, register context, page-protection changes, instruction-cache maintenance, and hook uninstall/rollback on the target device.

This backend availability does not port the old CLEO interpreter: the current CLEO-ANDROID source still has Thumb-only internal hook/memory emitters and an ARM32 assembly call bridge. The separate ARM64 module now routes its `ProcessOneCommand` interception through AML64, but the legacy embedded runtime remains unported and the build guard remains intentional.

## Directory scan handle migration

The directory scan opcodes `0AE6`–`0AE8` also stored a native `CLEO_DirScan*` directly in a 32-bit SCM value. They now use the `kDirectoryScan` handle kind on AArch64:

- `FIND_FIRST_FILE` stores the scan object as a typed token.
- `FIND_NEXT_FILE` resolves the token before using its `DIR*`.
- `FIND_CLOSE` consumes the token and releases both the directory stream and scan object.
- Script reset drains any remaining directory-scan handles and releases their native resources.

ARM32 continues using the original pointer representation. The registry's `TakeKind` operation is tested to remove all live handles of one type without disturbing other types.

Raw address operands remain unresolved. For example, block-file opcodes still receive their data-buffer address from a 32-bit SCM value; a token for the file stream does not make that separate buffer pointer 64-bit-safe.

## AArch64 call-context primitive

A separate AArch64 call bridge now exists under `runtime/arm64/`:

- `call_context_aarch64.S` places eight integer arguments in `x0`–`x7`, copies the remaining 42 argument slots to a 16-byte-aligned stack area, invokes the function with `blr`, and returns the native `uintptr_t` result.
- `call_context_aarch64.cpp` widens the legacy 50-word SCM context and provides a helper that first resolves a `kFunction` token.
- CI cross-compiles the C++ wrapper and assembly source for `aarch64-linux-android21`, verifies both objects are ELF64/AArch64, and checks that the trampoline symbol is present.

**This primitive is not connected to the existing 0DD2 hook yet.** It supports integer-word arguments only. It does not translate 32-bit SCM values into native pointer arguments, does not populate floating-point argument registers, and cannot automatically preserve pointer-valued return values. The existing embedded runtime's hook offset and opcode dispatch path must be rebuilt and validated for AArch64 before this bridge can be called safely.

## Dynamic-library and function-address token migration

The following pointer-valued opcode results now use the typed SCM handle registry:

- `LOAD_DYNAMIC_LIBRARY` stores a `kDynamicLibrary` token and closes the just-opened library if token allocation fails.
- `FREE_DYNAMIC_LIBRARY` consumes the token before calling `dlclose()`.
- `GET_DYNAMIC_LIBRARY_PROCEDURE` resolves the library token and stores the returned symbol address as a `kFunction` token.
- `GET_FUNC_ADDR_BY_NAME` stores the main-game-library symbol as a `kFunction` token.

The ARM32 helper path retains the previous pointer-as-32-bit-SCM representation. The host tests now exercise file, dynamic-library and function token separation, full-width pointer round-trips, stale-token rejection and generic token-kind resolution.

**Integration is not complete:** the existing 0DD2 Thumb trampoline has not been replaced, and no AArch64 opcode dispatch path currently consumes these tokens in-game. Function tokens obtained from a dynamic library now record that library as their owner; `FREE_DYNAMIC_LIBRARY` invalidates the library's function tokens before `dlclose()`. Function tokens resolved from the main game library have no dynamic-library owner. Pointer-valued opcodes not listed here remain subject to the raw 32-bit SCM pointer limitation.

## Script-structure token migration

The script-reference opcodes now use the `kScript` handle kind rather than narrowing native `GTAScript*` or script-handle pointers into SCM integers:

- `GET_THIS_SCRIPT_STRUCT`
- `GET_SCRIPT_STRUCT_NAMED`
- `GET_SCRIPT_STRUCT_JUST_CREATED`
- `GET_SCRIPT_STRUCT_FROM_FILENAME`
- `FIND_CUSTOM_SCRIPT_WITH_NAME`
- `IS_SCRIPT_RUNNING`
- `GET_SCRIPT_FILENAME`
- `TERMINATE_SCRIPT`

`RemoveScript` invalidates every token referring to the exact native script pointer before its script slot may be reused. Script reset invalidates all remaining `kScript` tokens. The registry tests exercise multiple tokens for one native script and verify they all become stale together.

This covers the opaque-handle use of these opcodes only. It does not provide a 32-bit virtual address for scripts that inspect `GTAScript` fields, perform pointer arithmetic, or pass raw structure addresses to memory operations. The internal CLEO script-storage layout and offsets also remain tied to the legacy runtime and must be rebuilt for the AArch64 CLEO core.

## Native handle ownership

The native handle table now stores an optional owner pointer alongside each token. `GET_DYNAMIC_LIBRARY_PROCEDURE` associates each `kFunction` token with its `kDynamicLibrary` native pointer. `FREE_DYNAMIC_LIBRARY` consumes the library token, invalidates all `kFunction` tokens with that owner, and only then calls `dlclose()`.

The unit test creates function handles owned by two different library objects plus an unowned main-library function. Removing one owner invalidates only its child function token; the other library's function and the unowned function remain resolvable. This is token-lifecycle validation only; it does not yet run an actual Android shared-library unload test.

## SCM virtual address space and pointer arithmetic

A separate `ScmVirtualAddressSpace` now maps a native 64-bit memory range to a signed 32-bit SCM virtual address. Virtual addresses come from `0x80000000` through the upper 32-bit address boundary; positive 31-bit values remain reserved for typed native-handle tokens. Addresses are monotonically allocated and are not reused after unmapping, so stale SCM pointers do not alias a later allocation.

The implementation supports offset resolution, remaining-length queries, full-range validation and exact-base unmapping. CI tests verify pointer-plus-offset translation, boundary rejection, unmap/stale-pointer behavior, non-reuse, sign-extended SCM pointer decoding, and the shared registry helpers. NDK CI also compiles the virtual-address implementation as an ELF64/AArch64 object.

The virtual address layer is now used by:
- `ALLOCATE_MEMORY` / `FREE_MEMORY` and CLEO5 `FORGET_MEMORY`.
- Script-variable string persistence in `cleo201_refactor.cpp`.
- `READ_MEMORY_WITH_OFFSET` / `WRITE_MEMORY_WITH_OFFSET`.
- `READ_BLOCK_FROM_FILE` / `WRITE_BLOCK_TO_FILE`.
- `COPY_MEMORY` and `IS_MEMORY_EQUAL`.
- `GET_VAR_POINTER` maps only the returned 4-byte script-variable slot and ties that mapping to the owning script; removing a script invalidates its slot aliases.

These memory opcodes validate that the complete requested range is inside a mapped SCM region before accessing it. `COPY_MEMORY` uses AML's write primitive after both addresses are translated, preserving its destination page-protection handling. The `GET_VAR_POINTER` mapping deliberately covers only the single 4-byte slot returned by CLEO; pointer arithmetic beyond that slot is rejected because the surrounding script-variable extent has not been established for each runtime version. The virtual address space does **not** infer or map arbitrary addresses from the game binary. `GET_LABEL_POINTER`, script-structure memory access, and any opcode that expects arbitrary game-image addresses still need a version-aware mapping policy. The existing game offsets and runtime structures remain incompatible with AArch64 until a new 64-bit CLEO core is built and validated.

## Script-owned variable pointer aliases

`GET_VAR_POINTER` now maps the returned `cleo->GetPointerToScriptVar(handle)` slot as a four-byte virtual region owned by that script. Its SCM value supports bounded access to that exact slot. `RemoveScript` unmaps aliases owned by the terminated script, and `CLEO_StartScripts` clears all virtual aliases before the old allocation set and script storage are reset. The virtual address allocator remains monotonic after clear, so stale values are not reissued.

## CLEO script-buffer labels and string-pointer helpers

During `CLEO_StartScripts`, the known 16 MiB `g_ScriptBytesBuffer` region is registered in the SCM virtual address space after old mappings are cleared. Both `GET_LABEL_POINTER` and `GET_LABEL_ADDR` now reverse-translate their native result into an SCM alias only when it falls inside an active mapped region. This supports labels into the CLEO-owned script buffer. Game-main-script label addresses are not mapped yet and currently produce zero on AArch64 rather than exposing a truncated native pointer.

The numeric-pointer paths in `CLEO_ReadStringEx`, `CLEO_WriteStringEx`, and `CLEO_GetStringPtr` now resolve SCM virtual addresses before accessing string memory. ARM32 retains its original direct-address behavior through the compatibility helper. This prevents an AArch64 script string pointer from being sign-extended or dereferenced as a native address.

## Conditional AArch64 0DD2 bridge

`main.cpp` now defines an AArch64 C++ implementation of `Opcode0DD2_inject` that consumes a 32-bit `kFunction` token, resolves it, and calls the integer-only AArch64 context bridge. The ARM32 build keeps its original Thumb assembly trampoline.

The AArch64 implementation is **not active in the plugin build**: `Android.mk` still rejects `arm64-v8a`, and the current redirect site uses a hardcoded offset into the old embedded ELF32 runtime. The bridge is limited to integer-word argument signatures and 32-bit-compatible integer return values. Floating-point argument registers, pointer return conversion, game-image label mapping, and an AArch64 CLEO core/dispatch path remain incomplete.

## External ARM64 runtime candidates

A source review of two external projects is recorded in [ARM64_RUNTIME_RESEARCH.md](ARM64_RUNTIME_RESEARCH.md):

- `LuJimMods/LuJimCLEO64` builds an ARM64 AML loader/core scaffold, but its README explicitly says that script execution, opcode interpretation, CLEO4/CLEO5 runtime, and native plugins are not implemented.
- `RAZORRZR0/GTASA-DE-Android-ModLoader` contains a more complete ARM64 CLEO Android 2.0.1 port, but it targets GTA SA: Definitive Edition package version 1.87.0 and its `libUE4.so` symbols, script structures, and offsets. It is not a drop-in replacement for this repository's legacy embedded CLEO core.

The AArch64 adapter source files are now staged in the `arm64-v8a` branch of `Android.mk`, but the explicit build error remains. CI cross-compiles `opcode0dd2_adapter.cpp` as an independent AArch64 object and verifies the exported `Opcode0DD2_inject` symbol. This validates the adapter object only; it does not validate the full CLEOMod runtime or its redirect target.

## AML AArch64 hook API preflight

The AndroidModLoader header examined for the port declares `AML64` on `__aarch64__`, exposes 64-bit `GlossRegisters` X/Q storage, and provides `RedirectReg`, `HookInline`, `ToggleHook`, and `DeHook` in its AArch64 interface. These declarations are available in the AML 1.2.2+ interface family; the module dependency remains AML 1.3.0.

A compile-only probe at `tests/aml_arm64_hook_api_probe.cpp` now checks the AArch64 register widths and compiles calls to `HookInline`, `ToggleHook`, and `RedirectReg`. CI verifies the resulting object is ELF64/AArch64 and checks both probe symbols.

For reproducibility, CI pins the AML header/template to commit `ff1cd71cff9b03660cc252413ac48bc97109c7f5` and SAUtils to `ace8752de2d0fa502b027bd0a9c6ca2d3bcd04e8`. This establishes that a compatible hook interface is available at build time. It does not prove that the deployed AML runtime has matching behavior or that the current CLEO runtime hook offsets are correct for a 64-bit game.

## Cross-script references and CLEO_CALL arguments

The SCM export/import opcodes now avoid writing raw native pointers into 32-bit script variables:

- `EXPORT_SCM_LABEL` translates a native label into an existing SCM virtual alias and stores that 32-bit value.
- `EXPORT_SCM_VAR` maps the referenced 4-byte script-variable slot and assigns the mapping to the exporting script.
- `EXPORT_SCM_VALUE` retains the parameter as an ordinary unsigned 32-bit SCM value.
- `IMPORT_SCM_ADDR` writes the saved 32-bit SCM value back into the script variable.

The CLEO4 `CLEO_CALL` implementation now maps pointer-bearing arguments before copying them into the callee's 32-bit local-variable slots. References to caller-local variables are redirected to the `ScmFunction::savedTls` snapshot; direct global/mission variable references are mapped as bounded 4-byte ranges. Temporary string parameters are copied into `ScmFunction::stringParams` and mapped as read/write byte ranges. Each mapping is owned by the active `ScmFunction` and is released by its destructor when the call returns or `ScmFunction::CleanAll` runs. An unmappable pointer argument aborts the call after restoring the caller state. The argument copy is also bounded by the number of local slots available, avoiding the previous copy of `nParams` words when `nParams` exceeded that local capacity.

The host virtual-address unit test now exercises the shared map-or-encode helper and verifies that call-scoped aliases stop resolving after owner cleanup. These changes are source-level ABI preparation; they still depend on a new AArch64 CLEO core exposing the expected script VM interface.

## Native game-pool pointer width and fail-closed opcodes

The internal function-pointer declarations for the game pool APIs now reflect their native ABI:

- `GetPedFromRef`, `GetVehicleFromRef`, and `GetObjectFromRef` return `uintptr_t`.
- `GetPedRef`, `GetVehicleRef`, and `GetObjectRef` accept `uintptr_t` native object addresses and continue to return 32-bit pool references.
- Internal locals receiving `GetPedFromRef` / `GetVehicleFromRef` results use `uintptr_t`, including the CLEO201 vehicle lookup helper.

This does not make arbitrary game object addresses script-safe. The following legacy opcode paths now fail closed on AArch64 rather than returning or dereferencing a truncated pointer or an unverified 32-bit game layout:

- `GET_PED_POINTER`, `GET_VEHICLE_POINTER`, `GET_OBJECT_POINTER` write zero.
- `STORE_CLOSEST_ENTITIES` returns the existing not-found values without reading the ARM32 pool table.
- `GET_CHAR_PLAYER_IS_TARGETING` returns zero and a false compare flag rather than reading old player/target pointer offsets.
- `HAS_VEHICLE_RADIO` and `HAS_VEHICLE_STRUCT_RADIO` return a false compare flag until the vehicle object layout and pointer range are mapped.
- `GET_CAR_NUMBER_OF_GEARS`, `GET_CAR_CURRENT_GEAR`, `IS_CAR_SIREN_ON`, `IS_CAR_ENGINE_ON`, and `CLEO_SET_CAR_ENGINE_ON` return a neutral result or do nothing instead of using legacy field offsets.
- `GET_RANDOM_CHAR_IN_SPHERE_NO_SAVE_RECURSIVE`, `GET_RANDOM_CAR_IN_SPHERE_NO_SAVE_RECURSIVE`, and `GET_RANDOM_OBJECT_IN_SPHERE_NO_SAVE_RECURSIVE` return the not-found value without reading the old pointer/flag pool table.
- `GET_PED_REF`, `GET_VEHICLE_REF`, and `GET_OBJECT_REF` write zero because their inputs are raw script-visible object pointers with no validated AArch64 mapping.

ARM32 keeps its original code path. The game-pool pointer function signatures are now pointer-width-correct for future AArch64 integration, but direct pointer-valued script opcodes and memory offsets for CPed/CVehicle/CObject remain blocked until their exact structure sizes, pool-table strides, and field offsets are validated for the target game build.

## Replacement runtime ABI contract

The required interface for the missing 64-bit CLEO core is now specified in [ARM64_RUNTIME_ABI_CONTRACT.md](ARM64_RUNTIME_ABI_CONTRACT.md). It covers ELF/package identity, a versioned exported API instead of the legacy fixed vtable offset, the unchanged 32-bit SCM word contract, VM/lifecycle accessors, full AAPCS64 call semantics, AML AArch64 hooks, per-game structure metadata, and device acceptance tests.

A CI guard, `scripts/verify_arm64_runtime_gate.py`, also checks that `Application.mk` remains ARM32-only and that `Android.mk` still rejects `arm64-v8a` while the embedded ELF32 core is present. This prevents the independent AArch64 object probes from being mistaken for a ready-to-load ARM64 plugin.

## Proposed core ABI header

The proposed versioned C interface is declared in `runtime/arm64/cleo_arm64_runtime_api.h`. Its compile-only probe, `tests/arm64_runtime_api_probe.cpp`, is now part of the AArch64 CI preflight. The header deliberately keeps SCM VM data words at 32 bits while representing native pointers and typed native-call values at `uintptr_t` width. It is not implemented or exported by any runtime yet.

The proposed header now includes runtime capability bits and script lifecycle subscription semantics. CI compiles both a C11 and C++17 AArch64 consumer probe, checking the fixed 32-bit SCM data word, 64-bit native pointer field, descriptor layout, and exported API symbol declaration. Neither probe links a runtime producer.

## Runtime API startup validation

The proposed ABI now has a validator in `runtime/arm64/runtime_api_validation.cpp`. It validates the host/core ABI versions and structure sizes, required callbacks and capability flags, game/package identifiers, main-library build ID, script layout metadata, 32-bit SCM word width, and 64-bit native pointer width. Mock tests exercise valid and rejected descriptors. CI runs those tests on the host and cross-compiles the validator into an ELF64/AArch64 object. This is validation infrastructure only; the real CLEO core has not yet been implemented.


## Runtime API bootstrap handshake

The proposed host-side bootstrap now performs a fail-closed startup sequence in `runtime/arm64/runtime_api_bootstrap.cpp`:

1. Validate the runtime API header, host callbacks, and independently detected expected game descriptor.
2. Query the core's actual game descriptor and compare every identity/layout field, including package name/version/code, game identifier, main-library name/build-ID hash, script-handle size/alignment/stride, SCM word width, native pointer width, and layout identifier.
3. Initialize the runtime only after the descriptor matches exactly.
4. Require the complete deterministic self-test mask, including AAPCS64 integer and floating-point call checks.
5. Subscribe to script lifecycle events, then register opcodes.
6. Call `shutdown()` and keep the output instance null if any post-initialization step fails.

Mock tests cover identity mismatch, descriptor-query failure, partial initialization rollback, missing floating-point self-test coverage, lifecycle-subscription failure, opcode-registration failure, and the successful sequence. CI runs the host test and cross-compiles/verifies the bootstrap as ELF64/AArch64.

This is not wired into `main.cpp`: no compatible AArch64 CLEO core currently exports the producer API, and the wrapper still deliberately rejects an ARM64 build.


## Core source porting plan

A source-level audit of the original CLEO Android 2.0.1 tree now has a dedicated implementation plan in `docs/ARM64_CLEO_CORE_PORTING_PLAN.md`. It identifies the exact ARMv7/Thumb assumptions in the build, hook emitter, memory patcher, context-call assembly, script address handling, game-specific hooks and legacy plugin interface. It lays out the required port phases and explicit exit criteria.

The key source findings include `src/Android.mk` forcing ARMv7 Thumb flags, `src/core_asm.s` using 16-bit Thumb mode and R0-R7, `src/memutils.cpp` emitting ARM/Thumb instructions and narrowing addresses to 32 bits, and `src/core.cpp` narrowing script-code addresses when exporting SCM label pointers. This confirms that the remaining work is a real core port, not just adding `arm64-v8a` to the Android build list.


## AAPCS64 typed scalar-call bridge

Added `runtime/arm64/aapcs64_argument_marshalling.*` and `runtime/arm64/typed_call_aarch64.*`. The host-testable classifier allocates integer/pointer arguments to x0-x7 and F32 arguments independently to v0-v7. Overflow scalar arguments are kept in source order in 8-byte stack slots; the assembly bridge rounds outgoing stack allocation to 16-byte alignment and saves its callee-saved working registers.

The supported subset is limited to I32, U32, F32 and native pointers, with corresponding scalar returns. F64, vectors, HFA/HVA, aggregates, variadic functions and structure returns are not supported. The existing 0DD2 context bridge remains integer-only because its legacy 32-bit context has no reliable type metadata.

CI runs host classifier tests, cross-compiles the Android NDK AArch64 objects, and executes an AArch64 Linux integration binary under QEMU. The emulated calls exercise independent x0-x7/v0-v7 allocation, mixed integer/F32 stack overflow order, 16-byte SP alignment with odd and even spill counts, integer/F32/pointer returns, and 64-bit pointer round-trips through both register and stack paths.

QEMU execution validates the AArch64 calling sequence, not Android integration. It does not exercise Bionic loading, AML hook behavior, the GTA process, CLEO opcode dispatch or gameplay on a physical Android device. This remains a standalone scalar ABI primitive: no runtime producer calls it yet. Do not advertise the runtime's AAPCS64 capability as complete on this basis alone.


## Portable SCM control-flow VM extraction

The first interpreter component has been separated from the game-specific hook layer in `runtime/cleo_vm/scm_control_flow_vm.*`. It implements the control-flow subset observed in CLEO Android 2.0.1 `src/core.cpp::process_opcodes`: J, JT, JF, CALL, RET, ENDTHREAD and ENDCUSTOMTHREAD. It retains the legacy label-offset encoding, including the source's treatment of a negative encoded value as its magnitude from the script-code base.

The VM uses 32-bit bytecode offsets, performs bounded little-endian reads, supports the LCS/VCS label parameter type behind an explicit configuration flag, maintains a separate bounded return stack, and delegates unknown opcodes without mutating the state. Host tests and AArch64 QEMU tests cover branches, calls/returns, malformed operands, label bounds, end-thread handling and delegation; NDK CI also cross-compiles the module as ELF64/AArch64.

A portable bytecode cursor has also been added in `runtime/cleo_vm/bytecode_cursor.*`. It reads the legacy fixed-8, VCS marked-short, and marker/length-prefixed string forms with bounded reads. It does not decode all general SCM parameter types.

This remains an early extraction. It does not execute ordinary GTA opcodes, load scripts, schedule threads, install game hooks, or connect to a verified AArch64 game layout. It is not wired into `main.cpp` or the runtime bootstrap. The ARM64 build gate remains mandatory.


## CLEO 0DDE native-call signature grammar

Added `runtime/cleo_vm/native_call_signature.*` for the five explicit token forms in CLEO Android 2.0.1's `OP_CALL_FUNCTION (0DDE)`: `i`, `f`, `ref`, `resi`, and `resf`. It preserves integer, float and native-pointer argument kinds independently, and records the optional integer/float result sink. Unknown tokens, duplicate result sinks, truncated fixed-width tokens, missing list terminators and argument-count overflow fail without committing partial output.

This module parses signature metadata only. It does not read parameter values from a `CRunningScript`, resolve `ref`/result destinations, call a function, or integrate with the AAPCS64 bridge. Those actions require a verified AArch64 game adapter and runtime producer.


## 0DDE typed native-call preparation

The `runtime/cleo_vm/native_call_marshalling.*` component now bridges decoded `0DDE` metadata into the proposed AArch64 native-call ABI. It copies `i` payloads as I32 bit patterns, decodes `f` payloads as F32 values, preserves `ref` as a native-width pointer and maps `resi`/`resf` to an expected scalar return kind plus a separate borrowed script-variable destination pointer.

The marshaller rejects argument-count mismatches, argument counts beyond the typed AAPCS64 bridge limit, null `ref` pointers, missing result destinations, unexpected result destinations and unknown signature kinds. Its output is built transactionally; failures leave the caller's plan empty. Tests run a decoded fixed-width `0DDE` signature through the marshaller and verify that integer/pointer values enter the GPR bank while F32 enters the independent FPR bank. CI runs this test natively and under AArch64 QEMU, and cross-compiles the new source with the Android NDK.

**Not integrated:** the marshaller does not collect values from `CRunningScript`, call `GetPointerToScriptVariable`, resolve the target function, invoke it or dereference/write the result destination. Those remain game-adapter responsibilities. The result destination is borrowed and must not outlive the adapter's script-variable pointer lifetime. No live game or device test has been performed.


## 0DDE native execution boundary

The new `runtime/cleo_vm/native_call_execution.*` module joins the parsed signature and prepared ABI values to the runtime host API's `call_native` callback. It validates the function address, argument tags, pointer values and result metadata. If the native call returns a failure status, it deliberately skips result writeback.

For `resi`/`resf`, the module requires an adapter-provided typed writeback callback; it never dereferences the script-variable destination itself. That keeps game memory access in the version-specific adapter, where pointer lifetime and script layout can be checked. A no-result signature does not require a writeback callback.

The QEMU integration test covers both I32 and F32 return paths end-to-end using test functions compiled for AArch64, mixed integer/FP/pointer parameters, a full-width native pointer and failure-without-writeback behavior. CI also compiles the new executor into an ELF64/AArch64 object and checks its symbol.

**Still not a CLEO runtime integration:** the executor is not registered as opcode `0DDE`; it still needs a verified game adapter to collect `i`/`f` values, resolve `ref` and result-slot pointers, find native function addresses, and own pointer lifetimes. No game/device acceptance test exists, and the ARM64 build gate remains enabled.

## Native-call token ordering

The `0DDE` parser now retains both the typed argument list and the original ordered token sequence, including `resi`/`resf`. This prevents a future adapter from incorrectly reordering script-stream consumption. It does not yet read values from a live game script.


## Ordered 0DDE bytecode-to-native execution boundary

The portable native-call pipeline now includes
`runtime/cleo_vm/native_call_script_execution.*`. Its opcode-facing entry
point parses the encoded 8-byte `i`, `f`, `ref`, `resi`, and `resf`
tokens directly from the bounded bytecode buffer, advances the supplied
32-bit instruction pointer beyond the zero-byte signature terminator, and
then replays the tokens through the adapter callback in their original order.
The typed AAPCS64 call bridge runs only after all reads and metadata checks
succeed. Typed result writeback is requested only after the native call succeeds.

CI's host and AArch64 QEMU tests now include an encoded-token end-to-end case:
the reader verifies that the instruction pointer is already positioned after
the token list, result-sink reads may be interleaved among arguments, a mixed
I32/F32/pointer native call executes, and an F32 result is written through the
adapter. A malformed token list leaves the instruction pointer unchanged.

This is still a portable opcode boundary, not a live opcode registration:
the function operand is decoded by its caller; the callback is not yet bound
to a verified `CRunningScript`; function symbol lookup and real-game result
slot lifetime remain unimplemented; and no compatible AArch64 CLEO producer
runtime is available. The build gate remains enabled.


### Custom script stack pointer aliases

The AML_GET_STACK_POINTER and AML_STACK_ALLOC opcodes no longer truncate
native stack pointers into 32-bit integers on AArch64. Each add-on ID maps its
own 512-byte backing stack row into the SCM virtual-address space; the
downward-growing cursor is encoded as a 32-bit SCM alias. The legal
one-past-end initial cursor is represented as the end of that alias without
mapping an extra byte into the next script's row. Allocation failures roll
back the stack cursor and leave the output unset.

The add-on ID allocator now reserves the final row because the existing stack
layout uses row id as storage and row id + 1 as its initial cursor. Cached
aliases are unmapped before an ID is reused, on script removal, and when the
script set is reset. This remains a source-level integration change; it does
not supply the missing AArch64 CLEO runtime or game adapter.


## Portable SCM parameter operand decoder

Added `runtime/cleo_vm/scm_parameter_decoder.*` as a bounded grammar layer for the GTA SA SCM parameter tags already enumerated in `cleohelpers.h`. It decodes the fixed-width scalar forms, global/local variable indices, fixed 8-byte and 16-byte strings, signed-byte-length Pascal strings, and six-byte array descriptors.

The array descriptor is preserved as metadata rather than dereferenced: base offset, index-variable location, declared array size, element type, and whether the index variable is global. Its element-type tag is checked against the SCM parameter kind; number arrays accept either integer or float element descriptors, while short- and long-string arrays require their matching element types. Variable and array operands are not resolved into native addresses; that still requires a game-specific VM adapter with verified ScriptSpace and local-variable layouts.

Every decode runs against a cursor copy and commits the cursor/output only after the complete operand validates. Unknown tags, truncated payloads, invalid array tags, unexpected terminators, and Pascal lengths that would be negative under the legacy signed-byte interpretation leave both unchanged. Host tests, AArch64 QEMU tests, and an Android NDK ELF64/AArch64 object compile are included in CI.

The parser is based on the parameter tag ordering in this repository's `eScriptParameterType` and the GTA SA `CRunningScript::CollectParameters` / `ArrayAccess` layouts. It is a grammar component only: it does not collect runtime values, execute standard game opcodes, implement thread scheduling, or make the old game adapter ABI-safe. The ARM64 plugin gate remains required.


## SCM parameter-value adapter boundary

Added `runtime/cleo_vm/scm_parameter_reader.*` on top of the operand decoder. It resolves scalar variables, string variables, numeric arrays, and short/long string arrays through explicit adapter callbacks. The callback contract separates global/local storage, carries array base/index/element metadata, and returns 32-bit values as raw bits so opcode code can choose integer or float interpretation without pointer casts.

Array resolution reads the index variable through the same adapter, treats it as a signed 32-bit value, and rejects negative or out-of-declared-range indices before invoking an array-element callback. Static operands need no adapter. String reads return bounded byte vectors (8 or 16 bytes for variable/array strings); Pascal and static string literal bytes keep their encoded lengths.

The reader never accesses `ScriptSpace`, a native script handle, or game object memory itself. A future per-game adapter must implement callbacks using verified game-specific layouts and bounded memory reads. Host tests and QEMU tests cover global/local variables, float number arrays, long-string arrays, range rejection before data access, missing callbacks, and transactional failure. Android NDK CI cross-compiles the resolver as an ELF64/AArch64 object.

This is not yet connected to CLEO opcode dispatch or any real game adapter. Standard game opcode execution and the AArch64 build gate remain unresolved.


## SCM parameter destination writer

Added `runtime/cleo_vm/scm_parameter_writer.*` to complement the operand reader. It writes raw scalar words to global/local number variables, copies fixed-width short/long strings to string variables, and supports number and string array destinations through adapter callbacks.

The writer rejects static literal operands as destinations, mismatched scalar/string value kinds, incorrect string widths, incompatible array element descriptors, and negative/out-of-range array indices. Array index variables are read before the single destination write callback is invoked. No game memory is directly dereferenced by this module; adapter callbacks must perform bounded, all-or-nothing writes using the verified target game's storage layout.

Host and QEMU tests cover global/local number slots, 8/16-byte strings, float number arrays, short-string arrays, negative indices, type/width mismatches, and missing or failing callbacks. Android NDK CI cross-compiles the writer to ELF64/AArch64.

This provides portable read/write operand mechanics but does not implement the underlying game adapter, standard opcode interpreter, or live CLEO runtime integration. The ARM64 build gate remains in place.


## Transactional SCM parameter sequence collector

Added `runtime/cleo_vm/scm_parameter_sequence.*` as the opcode-facing layer above the operand decoder and value reader. An opcode supplies the expected input/output role for each argument in bytecode order. Input operands are decoded and resolved through the read adapter; output operands are decoded and retained as destinations without reading their current value.

The collector uses a private cursor and temporary result vector. It commits neither if any operand is truncated, an input cannot be resolved, or an output is not a writable variable/array. This preserves bytecode position and caller output on failure, while retaining the exact output operand metadata for the later destination writer.

Host and AArch64 QEMU tests cover mixed input/output order, variable resolution, truncated trailing operands, invalid literal output destinations, and missing adapters. Android NDK CI cross-compiles the collector to ELF64/AArch64. This still depends on a game-specific adapter for real global/local storage and does not register or execute a live CLEO opcode.


## Transactional SCM multi-output writeback

Added the SCM multi-output transaction module. It prevalidates output counts,
destination kinds, scalar versus byte-string values, fixed string widths, and
array element descriptors before opening an adapter transaction. Outputs are
then staged in original bytecode order and committed once. A failed stage or
commit triggers rollback. The adapter contract requires staging to remain
invisible and a failed commit to publish no writes.

Host and AArch64 QEMU tests cover ordered success, second-output staging
failure, commit failure, preflight rejection without starting a transaction,
array descriptor mismatch, and zero-output calls. Android NDK CI compiles the
module as an ELF64/AArch64 object. This transaction adapter is still a
contract, not a live GTA memory implementation; integration remains blocked
on a verified game-specific ScriptSpace/local-variable adapter and compatible
CLEO runtime.

## Audit follow-up (2026-12-03)

See [`ARM64_AUDIT.md`](ARM64_AUDIT.md) for the audit, findings and staged plan, and
[`arm64_opcode_inventory.csv`](arm64_opcode_inventory.csv) for the opcode inventory.

Opcode handler contract (`ProcessOneCommandHook` callbacks): the hook decodes the opcode
word, steps the instruction pointer over it, and sets `m_bNotFlag` before calling the
callback. Handlers therefore start reading at the first operand and must not add the
opcode-word size themselves. A handler that returns `false` leaves the script untouched
and the original game dispatcher runs.

The `Android.mk` ARM64 guard and its exit criteria are unchanged.


## Stage 2 utility opcode implementation

The standalone module now dispatches the following additional opcodes for
scripts owned by its `.csa` loader:

- `0DD8` (`READ_MEM`) and `0DD9` (`WRITE_MEM`) resolve the complete
  requested span through `ScmVirtualAddressSpace`. Access is limited to
  0–4 bytes and to an active mapped region. Image-relative mode is rejected.
  Invalid requests do not access the target region; rejected reads set the
  destination word to zero.
- `0DDB` (`GET_GAME_VER_EX`) hashes the process name and AML app version
  name using CLEO's string hash and writes the low 32 bits of the app version
  code. The package/process name and version metadata still require device
  confirmation.
- `0DDC` / `0DDD` (`SET_MUTEX_VAR` / `GET_MUTEX_VAR`) use a
  process-wide mutex-protected store. The store is cleared at the beginning
  of the first script-launch round, not on every retry.
- `0DD7` (`GET_IMAGE_BASE`) and `0DDA` (`SEARCH_MEM`) remain
  unsupported and terminate the calling owned script. They are not silently
  emulated with truncated native pointers.

The operand order is based on the pinned CLEO-ANDROID source. Host tests pass
under AddressSanitizer and UndefinedBehaviorSanitizer, and the same executor
tests pass under QEMU AArch64. Run #319 also built the standalone module with
Android NDK r24 and verified the ARM32 baseline. No live GTA SA 2.10 device
test has been performed. The `protect` operand of `0DD9` is currently read
but does not change page protections; this behavior remains a compatibility
limitation.
