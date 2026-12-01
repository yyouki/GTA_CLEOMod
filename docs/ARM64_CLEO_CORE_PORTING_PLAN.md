# AArch64 CLEO Core Porting Plan

Status: **partial source-porting prototype — a limited portable control-flow VM component exists; the full AArch64 CLEO interpreter/runtime is not implemented.**

Reference source audited: [cleolibrary/CLEO-ANDROID](https://github.com/cleolibrary/CLEO-ANDROID/tree/4c20d9a0a89688a8526fc2a802631ac178449d9d) at commit `4c20d9a0a89688a8526fc2a802631ac178449d9d`. Its README identifies CLEO Android 2.0.1 (April 2021) and lists GTA SA support through version 2.00. The current CLEOMod wrapper embeds this legacy core as an ELF32/ARM payload.

This plan is based on source inspection. It is not evidence that the original game version, current package, or a 64-bit game binary is supported.

## 1. Source portability audit

| Source area | Existing implementation | AArch64 work required |
|---|---|---|
| `src/Android.mk` | Explicit `-mthumb -march=armv7 -mfloat-abi=softfp` and `LOCAL_ARM_MODE := thumb` | Separate AArch64 build target; remove all ARMv7-only flags from that target and make architecture-specific sources explicit. |
| `src/armhook.cpp`, `src/armhook.h` | Thumb call replacement and ARM/Thumb function hooks/trampolines | Adapt hook call sites to the pinned AML64/ARMPatch/Gloss path (`HookInline`, `HookB`, `HookBL`, `RedirectReg`). Validate relocation, branch reach, register context, cache maintenance and uninstall/rollback. Retain a custom backend only if a verified gap remains; old ARM/Thumb emitters must remain unreachable on AArch64. |
| `src/memutils.cpp`, `src/memutils.h` | Emits Thumb-2 and ARM opcodes; converts pointers to `uint32_t` for page addresses and branch displacement | Pointer-width-safe memory ranges, overflow checks, page-aligned `mprotect`, AArch64 instruction-cache invalidation, and a tested A64 patch encoder/relocator. Do not reuse ARM/Thumb opcode bytes. |
| `src/core_asm.s`, `src/core_asm.h` | `.code 16`, R0-R7, `blx R7`; API uses `uint32_t* regs` and a 32-bit function value | Implement complete AAPCS64 integer, pointer and FP argument/return handling. The legacy 0DD2 bridge remains integer-only. A separate typed scalar I32/U32/F32/pointer call primitive is now present, but it is not producer-integrated or device-tested and does not satisfy complete generic AAPCS64 support. |
| `src/core.cpp` script storage and dispatch | Script code is held as native pointer, but label address is narrowed through `cast<uint32_t>(script.code)`; execution hooks target old game methods | Preserve 32-bit SCM word semantics through bounded aliases; convert native addresses only through typed mapping APIs; rebuild dispatch/hook integration against a verified target-game layout. |
| `src/core.cpp` game integration | Symbol names, function signatures, load/save/process hooks and script fields selected by legacy game identifier/version | Derive a distinct AArch64 game backend per exact package, version code and main-library build ID. Reject unknown builds. Do not transplant DE/UE4 offsets or ARMv7 offsets. |
| `src/plugins.cpp`, `include/cleo.h` | Public interface includes `ReplaceThumbCall`, `HookThumbFunc`, `ReplaceArmCall` and `HookArmFunc` | Introduce the versioned runtime API in `runtime/arm64/cleo_arm64_runtime_api.h`; define an explicit policy for legacy native plugins. Never expose ARM32 hook callbacks as callable AArch64 hooks. |
| `src/main.cpp` | JNI loader helper includes inline ARM register assembly to recover original JNI entrypoint | Replace with an architecture-neutral loader/bootstrap path or a dedicated AArch64 implementation validated against AML lifecycle and Android loader behavior. |

## 2. Porting order

### Phase A — Rebuildable source baseline

- Pin and vendor/reference the exact CLEO source revision and license notices.
- Establish reproducible ARM32 build parity with the current embedded runtime before replacing it.
- Record the exact target game package and binary identity separately from the CLEO source version.
- Add build checks that reject accidental ARM64 compilation of ARMv7-only assembly and reject ARM32 payloads in AArch64 packages.

Exit criteria: reproducible source build and a documented comparison against the existing ARM32 core.

### Phase B — Native memory and hook backend

- Replace pointer-to-32-bit casts in memory protection, pointer arithmetic, callback storage and trampolines.
- Integrate the pinned AML64/ARMPatch/Gloss implementation as the initial AArch64 hook backend instead of duplicating a relocator.
- Compile the exact ARMPatch source and verify every object in the pinned `arm64-v8a/libGlossHook.a` archive is ELF64/AArch64 in CI.
- Adapt CLEO hook call sites to the selected AML64 interface; keep the legacy Thumb patchers compiled only for ARM32.
- Validate original-instruction relocation, branch reach, register preservation, instruction-cache maintenance, page-protection lifecycle and hook rollback/uninstall.
- Add host/QEMU tests for any wrapper-side address/range conversion; add device tests before enabling live hooks.

Exit criteria: a verified AML64-backed hook integration for the selected AndroidModLoader version, with old Thumb/ARM emitters unreachable in AArch64 builds.

### Phase C — Calling convention and script address compatibility

- A first portable control-flow subset has been extracted into `runtime/cleo_vm/scm_control_flow_vm.*`. It handles J/JT/JF/CALL/RET/thread termination and delegates unrecognized opcodes.
- `runtime/cleo_vm/bytecode_cursor.*` implements bounded little-endian scalar, fixed-8, VCS marked-short and marker/length-prefixed string reads. It still does not decode every SCM parameter encoding or execute ordinary GTA opcodes. Neither module is connected to the game VM adapter.
- `runtime/cleo_vm/native_call_signature.*` parses the verified `0DDE` token grammar (`i`, `f`, `ref`, `resi`, `resf`) and rejects malformed/incomplete declarations. It does not resolve game parameters or invoke functions.
- Preserve SCM bytecode words and script variable values as 32-bit.
- Keep native pointers/function addresses as `uintptr_t` internally.
- Use typed native handles for opaque resources and bounded virtual addresses only for known, owned memory ranges.
- A typed scalar I32/U32/F32/pointer classifier and AArch64 assembly call bridge now exist with host tests and cross-compile checks.
- Integrate this scalar bridge through the runtime producer's `call_native` callback and execute real target calls/returns on Android, including stack overflow and FP-register cases.
- Keep F64, HFA/HVA, vectors, aggregates, variadic and structure-return signatures rejected until a separately tested extension exists.
- Test stale handles, freed mappings, script reset, owner cleanup and invalid address spans.

Exit criteria: script-visible address compatibility and native calls pass host and AArch64-specific tests. Integer-only bridge tests are insufficient.



### Phase C update — Encoded 0DDE native-call path

A portable opcode-facing boundary now parses the actual 0DDE fixed-width
token stream, advances a 32-bit instruction pointer beyond its terminator,
replays parameter/pointer reads in token order, invokes the tested scalar
AAPCS64 bridge and delegates typed return writeback. Host and QEMU tests cover
encoded metadata, instruction-pointer sequencing, interleaved result slots,
and failure suppression. It still depends on a game-specific reader,
function resolver and result-slot implementation; it is not registered into
the live interpreter.

### Phase D — Game runtime backend

- Identify the exact target package, version code, `libGTASA.so`/main library build ID and game revision.
- Derive and document script handle size/alignment/stride, VM storage, code pointers and lifecycle behavior from that exact build.
- Resolve symbols or validated signatures; do not trust fixed legacy offsets without build identity checks.
- Keep unsupported game versions disabled.
- Implement script start/reset/termination notifications so opaque script references are invalidated safely.

Exit criteria: complete game descriptor and supported layout verified on the intended AArch64 game binary.

### Phase E — CLEO wrapper, plugins and acceptance

- Load the core through the versioned `cleo_arm64_runtime_get_api_v1` contract, then execute the fail-closed bootstrap in `runtime/arm64/runtime_api_bootstrap.cpp`.
- Register opcodes only after exact game identity, runtime capabilities and runtime self-test pass.
- Decide and document legacy plugin compatibility: reject ARM32-only plugin binaries; provide only a versioned AArch64 plugin contract.
- Test script parsing, scheduling, opcode dispatch, menu/input, file operations, memory operations, plugin loading and graceful rejection on unsupported builds on a real device.

Exit criteria: a real ELF64/AArch64 core plus wrapper, no embedded ELF32 runtime, CI architecture checks and successful in-game acceptance tests.

## 3. Existing branch components that can be reused

- `runtime/scm_native_handle_table.*` and `runtime/scm_native_handle_registry.*`: typed, generation-checked SCM handles for native resources.
- `runtime/scm_virtual_address_space.*`: bounded 32-bit script-visible aliases for explicitly mapped native ranges.
- `runtime/arm64/call_context_aarch64.*`: legacy integer-word bridge used by opcode 0DD2; remains untyped.
- `runtime/arm64/aapcs64_argument_marshalling.*` and `runtime/arm64/typed_call_aarch64.*`: separate typed scalar bridge for I32/U32/F32/pointer arguments and scalar returns. It is not a runtime integration or on-device acceptance test.
- `runtime/arm64/cleo_arm64_runtime_api.h` and `runtime/arm64/runtime_api_bootstrap.*`: proposed versioned C ABI and fail-closed startup sequence.
- `runtime/cleo_vm/scm_control_flow_vm.*`: a host-tested and QEMU-tested portable control-flow subset, not the complete CLEO interpreter.
- `runtime/cleo_vm/bytecode_cursor.*`: bounded bytecode scalar/string readers with host and QEMU tests.
- `scripts/verify_embedded_cleo_abi.py` and `scripts/verify_arm64_runtime_gate.py`: architecture and build-gate checks.

These are supporting components, not an interpreter, opcode engine, game-layout backend or complete hook runtime.

## 4. Non-goals and hard gates

- Do not enable `arm64-v8a` merely because standalone AArch64 objects compile.
- Do not convert all 32-bit SCM values to `uintptr_t`; the VM data format remains 32-bit.
- Do not treat the GTA SA: Definitive Edition `libUE4.so` 1.87.0 port as a drop-in backend for the original GTA SA library.
- Do not load an ARM32 native CLEO plugin into an AArch64 process.
- Do not claim support based only on an ELF64 wrapper that still embeds or calls an ELF32 runtime.

The ARM64 build guard in `Android.mk` must remain until all phase exit criteria are met.

## Native-call script input ordering

`NativeCallSignature::tokens` preserves the original token order, including result-destination tokens. This matters because `CollectParameters` and `GetPointerToScriptVariable` consume the live script stream in sequence; separate argument/result collections cannot reconstruct that read order. A game adapter must replay the ordered tokens when extracting values. The ordered token representation is portable metadata only; no live `CRunningScript` layout or game-specific reader is implemented yet.
