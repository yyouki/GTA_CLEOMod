# Portable SCM control-flow VM extraction

## Source and scope

The source reference is [CLEO-ANDROID](https://github.com/cleolibrary/CLEO-ANDROID) at commit `4c20d9a0a89688a8526fc2a802631ac178449d9d`. The upstream project identifies itself as CLEO Android 2.0.1. Its root BSD 3-Clause license is retained at [third_party/cleo-android-2.0.1/LICENSE](../third_party/cleo-android-2.0.1/LICENSE); the source itself is not vendored in this milestone.

In upstream `src/core.cpp`, `process_opcodes` handles a small control-flow subset directly and delegates ordinary SCM opcodes to the game's `CRunningScript::ProcessOneCommand`. The extracted subset is:

| Opcode | Behavior |
|---|---|
| `0002` | Unconditional jump |
| `004C` | Jump when compare flag is true |
| `004D` | Jump when compare flag is false |
| `0050` | Call label and save the following instruction pointer |
| `0051` | Return to the saved instruction pointer |
| `004E`, `05DC` | End custom thread |

Branch/call operands in that source are encoded as a 2-byte opcode, 1-byte parameter type, and 4-byte label value. Type `1` is used generally; LCS/VCS also accept type `6`. The legacy pointer calculation effectively resolves both positive and negative 32-bit values to the magnitude from the script-code base. The portable implementation deliberately preserves this observed encoding rather than silently changing negative values to conventional signed-relative branches.

## Implemented module

- `runtime/cleo_vm/scm_control_flow_vm.h/.cpp` processes only the control-flow opcodes listed above.
- The VM state uses a 32-bit bytecode instruction pointer and a separate return stack. No native address is stored in an SCM word.
- Every operand read is bounds-checked and byte-order explicit; unaligned bytecode buffers are supported.
- Invalid label types, out-of-range labels, truncated instructions, return underflow and configurable call-depth overflow fail without advancing the instruction pointer.
- Unknown opcodes return `kDelegateToGame` and leave VM state unchanged, allowing a future game adapter to call the verified native opcode executor.

## Validation

Host tests cover jumps, conditional branches, calls/returns, type-6 labels, the legacy negative-label rule, thread termination, delegation, malformed/truncated instructions, invalid targets, call-stack errors and an unaligned code base. CI also compiles the module for Android AArch64 and executes the same test suite under AArch64 QEMU.

## Explicit limitations

This is the first portable interpreter component, not a complete CLEO runtime. It does not parse full SCM parameter types, execute ordinary GTA opcodes, schedule scripts, load CSA/CSI files, map game structures, hook `ProcessOneCommand`, handle menus/input, or load native plugins. It is not wired into `main.cpp` or the proposed runtime producer API. The game-specific adapter and exact AArch64 game layout are still required. The ARM64 build gate therefore remains enabled.


## Portable bytecode cursor

`runtime/cleo_vm/bytecode_cursor.*` extracts the bounded read behavior used by the upstream `read_str_8byte` and `read_str_long` helpers. It supports little-endian U8/U16/U32/I32 values, fixed 8-byte NUL-terminated strings, the VCS `0x0A` marker plus NUL-terminated short string, and marker/length-prefixed strings. GTA3/VC/SA use marker `0x0E` for long strings; LCS/VCS use `0x6B`.

Unlike the old unbounded C-string read, the fixed-width reader requires a NUL within its eight-byte field. Length-prefixed strings preserve embedded NUL bytes. All reads leave both cursor and output unchanged on malformed/truncated data.

Host and AArch64 QEMU tests cover byte order, both string formats, embedded NUL data, missing terminators, unexpected markers, truncated data, invalid cursors and unaligned input buffers.


## 0DDE native-call signature metadata

The upstream `OP_CALL_FUNCTION (0DDE)` reads a sequence of fixed 8-byte type strings until a single zero-byte parameter-list terminator. Source inspection confirms these tokens:

- `i`: collect one 32-bit integer SCM parameter.
- `f`: collect one 32-bit float SCM parameter.
- `ref`: obtain a pointer to the current script variable.
- `resi`: remember an integer result destination.
- `resf`: remember a float result destination.

`runtime/cleo_vm/native_call_signature.*` now parses this metadata without reading game memory. It preserves `ref` as a pointer-kind argument rather than narrowing it to an SCM word, and represents `resi`/`resf` as a single optional result sink. It rejects unknown tokens, duplicate result sinks, malformed/truncated 8-byte fields, missing terminators and more than the configured argument limit.

This is a grammar decoder only. Runtime values, script-variable pointers, function address resolution and native invocation remain adapter responsibilities. In particular, this parser does not prove that a given native function's prototype matches its declared 0DDE tokens.


## 0DDE typed argument preparation

`runtime/cleo_vm/native_call_marshalling.*` now converts a decoded `NativeCallSignature` into the versioned native-call ABI argument array:

- `i` copies the low 32-bit SCM payload into an I32 value without changing its bit pattern.
- `f` interprets the low 32 bits as an F32 value. The AAPCS64 classifier places it in the independent FP/SIMD register bank, not the integer bank.
- `ref` carries the full-width native pointer supplied by the game adapter. A null reference is rejected; it is never narrowed to an SCM word.
- `resi` and `resf` select the native scalar return type and require a non-null native script-variable destination supplied by the adapter.

The resulting `NativeCallPlan` keeps the native result destination separate from the result value. The marshaller does not dereference that destination, read `CRunningScript`, collect parameters, resolve function symbols or invoke native code. The game-specific adapter must provide values and valid, correctly-lived pointers, perform the native call, and copy the returned I32/F32 value to the destination only after the call succeeds.

Host and AArch64 QEMU tests run the actual signature decoder into this marshaller, check high-bit 64-bit reference pointers, result-sink selection, invalid/null inputs and GPR/FPR classification. The Android NDK job also compiles the marshaller as an ELF64/AArch64 object and verifies its exported C++ symbol.

This is a typed preparation layer, not an integrated `0DDE` opcode handler. The ARM64 runtime build gate remains enabled until the game adapter and compatible AArch64 CLEO core exist.


## 0DDE native execution and result writeback boundary

`runtime/cleo_vm/native_call_execution.*` connects a prepared `NativeCallPlan` to the runtime host API's `call_native` callback. It validates the function address, argument tags and result metadata before dispatch. When a native call fails, it never runs result writeback.

For `resi` and `resf`, a required adapter callback receives the native destination pointer and typed return value only after `call_native` reports success. The executor does not dereference the script-variable pointer; the game adapter must validate that pointer and copy the matching I32/F32 value during its valid lifetime. Calls without a result sink do not require a writeback callback.

The new AArch64 QEMU integration test runs a complete synthetic path: fixed-width signature decoding, typed value preparation, actual AAPCS64 function invocation with independent GPR/FPR registers and a 64-bit `ref` pointer, and callback-based I32/F32 result storage. It also verifies that failed native calls do not modify the result destination.

This test exercises the reusable native-call pipeline but is not a live `0DDE` opcode handler. It does not know the game's `CRunningScript` layout, collect its parameters, locate its result variable or resolve the target function address. Those game-version-specific operations remain disabled until a verified adapter exists.

## Ordered `0DDE` token stream

`NativeCallSignature::tokens` preserves the original token order, including result-destination tokens. This matters because `CollectParameters` and `GetPointerToScriptVariable` consume the live script stream in sequence; separate argument/result collections cannot reconstruct that read order. A game adapter must replay the ordered tokens when extracting values.

## 0DDE ordered script-reader adapter boundary

`runtime/cleo_vm/native_call_script_adapter.*` now replays `NativeCallSignature::tokens`
through a narrow callback interface. An eventual game adapter maps `i` and `f`
to one `CollectParameters(1)` operation, and maps `ref`, `resi`, and `resf`
to one `GetPointerToScriptVariable` operation. The callback receives every
request in the original bytecode order, including a result destination placed
between ordinary arguments.

The adapter validates that the ordered tokens agree with the separately decoded
argument/result metadata, preserves full-width pointer values, rejects null
references/destinations, and publishes no partial call plan if a read fails.
It does not define or access `CRunningScript`, perform the native call, or
validate a real game's pointer lifetime. Tests use mock readers to verify
interleaved ordering, 64-bit pointer preservation, callback failure and malformed
metadata. This is an adapter contract, not a live game integration.

## 0DDE script-to-native execution pipeline

`runtime/cleo_vm/native_call_script_execution.*` now composes the ordered
script-reader adapter with the runtime host's typed native-call callback and
the result-writeback callback. The whole path is synchronous: it reads each
token in bytecode order, builds the typed AAPCS64 call plan, invokes the host,
and only then requests result storage. A read error or native-call failure
suppresses all later stages; an invalid function address is rejected before
consuming the script stream.

The AArch64 QEMU integration test executes a real mixed I32/F32/pointer native
function through the typed call bridge while a result-sink token is interleaved
between its arguments. It verifies exact reader order, scalar FP return and
callback writeback, plus reader/native failure behavior. This is the closest
portable end-to-end boundary for opcode 0DDE, but it still receives abstract
reader/writeback callbacks. It does not implement `CRunningScript`,
`CollectParameters`, `GetPointerToScriptVariable`, function lookup or opcode
registration in a live game.


## Complete encoded 0DDE input-to-call path

The `ExecuteLegacyNativeCallOpcode` boundary now starts from the actual
fixed-width bytecode token list, decodes `i/f/ref/resi/resf`, advances the
provided 32-bit instruction pointer past the zero-byte signature terminator,
and then invokes the ordered script-reader/native-call/writeback pipeline.
Malformed signature metadata leaves the instruction pointer unchanged.
Once the signature is valid, its encoded bytes are consumed even if a later
script read or native call fails; the actual runtime adapter must then apply
its script-error policy rather than retrying the same opcode.

The QEMU test feeds encoded bytes rather than a hand-built signature and
verifies the instruction pointer has reached the first parameter before the
reader callback runs, interleaved result-destination ordering, the AArch64
native call and typed result writeback. A malformed-token test confirms that
the pointer is not advanced. This still depends on a future opcode handler
to decode the native function operand and supply callbacks backed by a
verified game/runtime implementation.


## Runtime host API adapter for 0DDE parameter reads

`runtime/cleo_vm/native_call_host_adapter.*` binds the portable token reader
to the proposed runtime host API. Integer/float tokens use `read_param`;
pointer and result-destination tokens use `get_script_variable`. Native
variable pointers are converted to `uintptr_t` without dereferencing or
narrowing, while the host/runtime producer remains responsible for the live
script layout, parameter cursor and pointer validity.

Host and QEMU tests verify callback selection, exact 32-bit parameter payloads,
full-width variable pointers and fail-closed behavior when a callback or
script handle is unavailable. This removes the need for a future game adapter
to reimplement token-kind dispatch, but it does not supply the missing runtime
producer or a real `CRunningScript` implementation. The native result
writeback remains a separate caller-supplied callback so the runtime can
validate the destination at write time.


The host adapter also exposes `ExecuteLegacyNativeCallOpcodeWithHostApi`,
which composes bytecode signature decoding, host-API parameter/variable
reads, scalar native dispatch and caller-supplied result writeback. A smoke
test exercises this entry point with a mock host API and confirms the script
instruction pointer advances before parameter collection. This remains a
contract-level integration: the mock host is not the GTA process or a CLEO
runtime producer.


## Full 0DDE operand handling and function-token policy

The host adapter now has `ExecuteLegacyNativeCallOpcodeFromHostScript`, which
first consumes the opcode's two leading parameters through `read_param`
(function operand and add-image-base flag). The function operand must resolve
as a live `kFunction` token in the typed native-handle registry. Raw 32-bit
SCM values are never cast into native function pointers. A non-zero
add-image-base flag is rejected until the runtime can provide an independently
validated native main-library base for the exact game build.

The test uses a full-width synthetic function address stored behind a typed
SCM function token, verifies that both opcode operands are consumed before the
signature metadata and ordinary arguments, and confirms that image-base mode
fails closed. The runtime producer must ensure `read_param` advances the same
instruction-pointer field supplied to the opcode handler. This test still
uses a mock host API and does not validate a real game build.


## Host-side result-slot writeback

The host adapter can now perform synchronous default writeback for `resi`
and `resf`. When the token reader obtains a result slot through
`get_script_variable`, it records that exact native pointer and its expected
scalar kind in a call-scoped context. After a successful native call, the
writer accepts only the same destination and kind, copies exactly one 32-bit
SCM word with `memcpy`, then clears the pending destination. It does not
dereference result slots on parse/read/native-call failures, and callers may
still supply a stricter custom writer.

A full mocked host-API test now runs function-token resolution, interleaved
`resi/resf` metadata, integer/float/pointer argument reads, native F32 return,
and script-variable writeback. The test verifies the cursor is advanced by
the host read callbacks and the expected script slot receives the result.
This validates the adapter contract only; pointer lifetime and cursor behavior
must still be implemented by the real runtime producer.


The leading function operand is copied immediately after its first host
parameter read. This is required because a runtime may return a pointer into a
reused temporary parameter buffer; reading the image-base flag can overwrite
the same storage. A regression test deliberately returns the same address for
successive `read_param` calls and confirms the typed function token still
resolves correctly.


The host adapter also has direct `resi` coverage: an `I32` native return is
copied back to the matching script variable, while a failed native call leaves
the slot unchanged. Both `resi` and `resf` use the same synchronous,
destination-matched writer and copy exactly one 32-bit SCM word.
