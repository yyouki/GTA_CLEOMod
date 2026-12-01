# AArch64 CLEO Runtime ABI Contract

Status: **specification only — no compatible AArch64 CLEO core is present yet.**

This contract defines what a replacement runtime must provide before the ARM64 build guard in `Android.mk` may be removed. It targets the legacy CLEO Android runtime used by this repository, not GTA San Andreas: Definitive Edition or another game package.

## 1. Binary and package identity

A candidate runtime is acceptable only when all of the following are true:

- The core library is Android ELF64, little-endian, and `EM_AARCH64`.
- It is built for Android API level 21 or newer and uses AAPCS64.
- The CLEOMod wrapper and core agree on an explicit runtime ABI version and structure sizes.
- The runtime declares the exact supported game package name, package version/code, main-library identity/build ID, and CLEO/game revision.
- Initialization rejects unknown or mismatched game builds. It must not guess offsets or silently fall back to the legacy ARM32 layout.

The current `libcleo.cpp` payload is ELF32/ARM. It must be replaced by a matching AArch64 core artifact; changing only the wrapper ABI or adding an AArch64 trampoline is insufficient.

## 2. Bootstrap and public interface

The current interface in `cleo.h` is version 1 and is not an AArch64 runtime contract. In particular, its Android hook members are named for Thumb/ARM32, and `main.cpp` obtains the interface through a fixed address inside the old core (`nCLEOAddr + 0x219AA8`). The old hook redirect also uses an offset inside that core.

The replacement must expose a versioned, discoverable C ABI rather than requiring the wrapper to know an internal vtable offset. The recommended entry point is:

```cpp
extern "C" const cleo_arm64_runtime_api_v1*
cleo_arm64_runtime_get_api_v1();
```

The returned descriptor must contain at least:

- `abi_version` and `struct_size`, so newer and older callers can be checked safely.
- Capability flags for opcode registration, script lifecycle, label/code translation, native calls, and memory access.
- A game-build descriptor with package/version identity and a stable runtime/build identifier.
- Initialization and shutdown functions with explicit error results.
- Native symbol lookup and pointer-width-safe addresses using `uintptr_t`.
- Opcode registration and dispatch access.
- Script/VM accessors for parameter reading, variable slots, code pointers, labels, and lifecycle events.
- Hook integration requirements or a validated AArch64 hook interface identifier.

Do not pass C++ standard-library types, compiler-specific class layouts, or an unversioned C++ vtable across this boundary. Every exported structure must have fixed-width fields, a documented alignment, and a checked `struct_size`.

## 3. Keep the SCM virtual machine 32-bit

The legacy SCM bytecode and its data-word contract remain 32-bit unless a separate script-format migration is designed and proven. The current `cleo_ifs_t::data_t` union is:

```cpp
typedef struct {
    union {
        int32_t i;
        uint32_t u;
        float f;
    };
} data_t;
```

The replacement core must preserve this 32-bit VM word contract for existing scripts:

- Parameter values and stored SCM words remain 32-bit.
- Script offsets/IP values remain in the format defined by the runtime and are not blindly widened to native pointers.
- Native addresses, callbacks, game objects, file handles, library handles, and function addresses use `uintptr_t` or opaque typed handles internally.
- Conversion between SCM values and native addresses goes through the typed handle registry or the bounded SCM virtual-address space already implemented in this branch.
- Stale handles and unmapped addresses must fail closed; a native pointer must never be truncated to an `int32_t`.

The virtual-address range in this branch is reserved for explicitly mapped ranges. It does not automatically make arbitrary game-image addresses, game structures, or unknown labels safe. Every mapped range needs a known native extent and an owner/lifecycle policy.

## 4. Script VM and lifecycle contract

The core must expose stable accessors and callbacks for:

- Reading the next parameter and determining the parameter type.
- Resolving the current script-variable slot and the valid span of that slot/array.
- Translating script code offsets to native code addresses and back.
- Resolving script labels without assuming the old ARM32 code-buffer address.
- Creating, starting, pausing, resuming, terminating, and resetting scripts.
- Invalidating references when a script exits or its storage is reused.
- Preserving the existing opcode handler contract or providing a versioned adapter with equivalent semantics.

The current wrapper depends on `ReadParam`, `GetPointerToScriptVar`, `GetRealCodePointer`, `GetIpUsingRealCodePointer`, `GetRealLabelPointer`, and script lifecycle operations. Their pointer widths, valid lifetimes, thread-safety rules, and ownership semantics must be specified, not inferred from the old implementation.

## 5. AArch64 native calling convention

The AArch64 native-call bridge must implement AAPCS64 completely:

- Integer and pointer arguments use `x0`–`x7`; additional arguments use the stack according to AAPCS64.
- Floating-point and vector arguments use the appropriate `v0`–`v7` registers and their defined stack rules. They cannot be treated as ordinary integer words.
- Stack alignment is 16 bytes at public call boundaries.
- Callee-saved registers and return values follow AAPCS64.
- Pointer arguments and pointer return values are translated between SCM aliases/handles and native `uintptr_t` values with explicit parameter metadata.

The current `runtime/arm64/call_context_aarch64.S` primitive handles integer-word arguments only. It is a preflight component, not a complete implementation of CLEO's generic native-call opcode. It must not be enabled for float, vector, structure-by-value, variadic, or pointer-return signatures until those signatures are represented and tested.

## 6. Hook and patch contract

AArch64 hooks must use an AArch64-capable backend whose runtime version matches the AML headers and deployed AML library. The backend must provide:

- Correct AArch64 instruction relocation for the overwritten prologue.
- A documented original-function trampoline.
- Register context covering the AArch64 general-purpose and FP/SIMD state required by the hook.
- Correct instruction-cache maintenance and page-protection handling.
- Enable/disable/unhook lifecycle and safe teardown.
- Tests for branch range, prologue relocation, register preservation, and concurrent calls.

The pinned AML interface probe in this branch confirms that the header declares `HookInline`, `RedirectReg`, `ToggleHook`, and AArch64 `GlossRegisters`. It does not prove the hook backend's runtime behavior or validate any CLEO core address. The old `0x4EB8` redirect site must not be reused unless it is re-derived and validated from the exact AArch64 core binary.

## 7. Game-specific structure and offset contract

Game object layouts are not generic ABI facts. For each supported package/build, the core must publish and validate:

- `GTAScript` size, alignment, fields, code/variable storage, and pool stride.
- CPed/CVehicle/CObject sizes, pool entries, pointer-table widths, and relevant field offsets.
- Script storage item size and every field read by CLEOMod.
- Main-library exports and any required hook addresses/signatures.
- Script code arena, label range, and the valid extents of variable arrays and strings.

Offsets must be sourced from matching symbols/debug information or verified against the exact binary. Each value should record its evidence and supported game revision. Unknown builds must fail initialization or disable only the affected feature without dereferencing an unverified address.

## 8. Required acceptance tests before enabling the ARM64 build

The ARM64 guard can be removed only after all of these checks pass:

1. **Binary checks:** the runtime and final plugin are ELF64/AArch64; the embedded ELF32 core is no longer loaded.
2. **Bootstrap checks:** the exported API entry point exists, its ABI/version/size are validated, and package/build mismatch is rejected.
3. **VM checks:** existing script parameter, integer, float, array, string, label, branch, and return semantics are tested against known ARM32 reference behavior.
4. **Pointer checks:** file/library/function/script handles, allocation aliases, pointer arithmetic, bounds, stale references, and cleanup are covered by tests.
5. **Call checks:** integer, float, pointer, stack-overflow, return-value, and invalid-token call cases are exercised through the real opcode path.
6. **Hook checks:** the actual target hook is installed, invoked, disabled, and removed on the target game build.
7. **Game checks:** pool lookups, object fields, mission/script lifecycle, and game-memory operations are tested on every declared supported package/version.
8. **Device check:** CLEO loads in the target game, registers opcodes, executes a smoke-test script, and shuts down cleanly. CI object compilation alone does not satisfy this requirement.

Until that acceptance suite is complete, keep the explicit ARM64 error in `Android.mk`. The existing ARM32 baseline and the AArch64 ABI preflight objects may continue to build independently.

## 9. Current status

The SCM native-handle table, virtual-address space, typed file/library/script handles, pointer-width helper changes, integer-only call bridge, and isolated AArch64 hook/API probes are groundwork toward this contract. No inspected external candidate supplies a drop-in AArch64 build of the exact embedded CLEO runtime used here. The runtime interpreter, public AArch64 core API, target game layouts, and on-device script execution remain unimplemented.

## Proposed C header

A compile-only declaration of this boundary is now available at `runtime/arm64/cleo_arm64_runtime_api.h`. It defines:

- A versioned runtime descriptor and the exact exported entry-point name `cleo_arm64_runtime_get_api_v1`.
- A game/package descriptor with package identity, main-library build identifier, SCM word size, native pointer size, and script layout identifiers.
- A fixed 32-bit SCM `data_v1` union and separate pointer-width native argument/result types.
- Host callbacks for opcode registration, VM parameter/variable access, SCM-address translation, typed native-handle resolution, and typed AArch64 native calls.
- Runtime lifecycle functions for descriptor lookup, initialization, opcode registration, self-test, and shutdown.

`tests/arm64_runtime_api_probe.cpp` is compiled for `aarch64-linux-android21`. It checks the data-word and pointer widths, key structure offsets, callback types, and the presence of a relocation to the required export symbol. CI verifies the probe object is ELF64/AArch64 and checks its symbols.

The header is a proposed contract, not a runtime implementation. No shared library currently exports this entry point; the Android ARM64 build guard remains active.

The proposed API header now also defines explicit capability bits and a script-lifecycle event subscription. The lifecycle callback carries a native `uintptr_t` script handle and an event code; consumers must respect the event lifetime and must convert to SCM handles/aliases before retaining a reference in script memory.

Both `tests/arm64_runtime_api_probe.cpp` and `tests/arm64_runtime_api_c_probe.c` are compiled for `aarch64-linux-android21`. Together they check the C++ callback declarations and that the public header remains consumable from C11 as well as C++17. These are producer/consumer header checks only; the export symbol is expected to remain unresolved in the probe object until a real runtime implements it.

## Startup validator

The validator interface in `runtime/arm64/runtime_api_validation.h` and implementation in `runtime/arm64/runtime_api_validation.cpp` provide a reusable pre-initialization gate. It checks:

- Host API version, full structure size, and every required host callback.
- Core API version, full structure size, every required runtime callback, and all required capability bits.
- A known game identifier, non-empty package/version/main-library/layout identifiers, a non-zero main-library build ID, and valid script handle/pool alignment metadata.
- An SCM VM word size of exactly four bytes and native pointer size of exactly eight bytes.

It returns a stable status code for the first failed check. The mock test covers a valid descriptor and representative invalid ABI, size, callback, capability, VM-width, pointer-width, script-layout, and build-ID cases. A real bootstrap must first call the core's `get_game_descriptor` callback, compare the returned package/build/layout against the supported target, then run this validator before calling `initialize` or installing hooks.


## 10. Host-side bootstrap and exact game identity

The wrapper must independently detect the currently loaded game before asking the runtime to initialize. The host's expected descriptor and the descriptor returned by `get_game_descriptor()` must match in all identity and layout fields: game identifier, package name/version/version code, main-library filename and build-ID hash, script handle size/alignment/stride, SCM word size, native pointer size, and layout identifier.

The host bootstrap sequence is:

1. Validate the runtime API header and all required host callbacks.
2. Validate the independently detected expected game descriptor.
3. Query and validate the runtime's actual game descriptor; reject any mismatch before calling `initialize()`.
4. Initialize the runtime and require a non-null runtime instance.
5. Run the deterministic ABI self-test. The required mask covers ABI shape, 32-bit SCM words, 64-bit native pointers, typed handles, SCM virtual addresses, AAPCS64 integer calls, and AAPCS64 floating-point calls.
6. Subscribe to script lifecycle events and register opcodes.
7. If any step after successful initialization fails, call `shutdown()` and leave the host's runtime-instance output null.

The implementation and mock tests are in `runtime/arm64/runtime_api_bootstrap.{h,cpp}` and `tests/arm64_runtime_api_bootstrap_test.cpp`. This bootstrap is not yet called by `main.cpp`; it cannot be enabled until a compatible AArch64 core implements and exports the producer API and device acceptance tests pass.


## 5A. Current scalar AAPCS64 bridge boundary

The branch now contains a typed scalar call primitive in `runtime/arm64/aapcs64_argument_marshalling.*` and `runtime/arm64/typed_call_aarch64.*`. It assigns I32/U32/pointer arguments independently to x0-x7 and F32 arguments independently to v0-v7. Scalar arguments that overflow their relevant register bank are emitted into 8-byte stack slots in source order; the outgoing stack is rounded to a 16-byte boundary.

The host-testable classifier covers independent register allocation, mixed-bank stack order, 8-byte F32/integer overflow slots, pointer-width preservation and malformed input rejection. CI separately compiles the wrapper and AArch64 assembly and verifies their ELF64/AArch64 symbols.

This is deliberately a **scalar subset**, not complete AAPCS64 support. F64, HFA/HVA, short vectors, aggregates, variadic functions, C++ member-function ABI and indirect structure returns are not implemented. The legacy 0DD2 context bridge remains integer-word-only because it has no typed metadata. The typed bridge is not connected to a runtime producer or tested by executing target calls on an Android device; do not set runtime capability bits based only on these preflight objects.

AAPCS64 2026Q3 defines independent NGRN and NSRN allocation, places F32 arguments in the low bits of SIMD/FP registers, gives stacked F32 and sub-64-bit scalar values 8-byte slots, and requires suitable stack alignment at call boundaries. See [Arm's official AAPCS64 specification](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst#parameter-passing-rules).
