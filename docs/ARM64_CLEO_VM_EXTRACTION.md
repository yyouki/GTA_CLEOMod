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
