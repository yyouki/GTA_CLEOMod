# CLEOMod ARM64 Port — Audit Report

**Audit date:** 2026-12-03  
**Branch audited:** `arm64-porting` at `9d75087c8b406fa92beaf3c9271a72511cd68441`  
**Upstream references:** CLEO-ANDROID `4c20d9a0a89688a8526fc2a802631ac178449d9d`; AML PSDK `6dd5c931d74050802b6f3b5b60aab6922edcb0f7`.

This is a source audit and host/QEMU test report, not an Android-device result. The audit environment did not have Android NDK r24 or a GTA SA 2.10 device/game binary.

## 1. Repository and test snapshot

| Item | Result |
|---|---|
| Audit base HEAD | `9d75087` |
| CI run #304 | Success on `d4fb335`; one job; ARM32 baseline and standalone ARM64-module artifacts uploaded |
| CI run #305 | NOT VERIFIED in the audit environment |
| Root `Android.mk` ARM64 gate | Still present; must remain until Stage 6 |
| Embedded legacy core | `libcleo.cpp` embeds a 100,160-byte ELF32/EM_ARM image |

Claude's audit environment reported PASS for existing host tests, 16 QEMU AArch64 invocations, mutex-variable-store test, new opcode-word/frame tests, file-order tests, mutation checks, and the synthetic ELF32-scanner tests. These results are reported from that audit; they were not independently rerun in this session.

| Check | Status |
|---|---|
| Host and QEMU tests described above | PASS (reported by audit author) |
| Android NDK compile/link of the changed PSDK-dependent files | NOT RUN |
| GitHub Actions for this patch series | NOT RUN at audit time |
| In-game behaviour on GTA SA 2.10 | NOT RUN / BLOCKED |

## 2. Current ARM64 module boundary

`arm64_runtime/` builds a standalone `libCLEOMod64.so`. It hooks `CRunningScript::ProcessOneCommand`, preloads `.csa` files from `$EXTERNAL_STORAGE/cleo/sa`, and starts those scripts after the first `CGame::Process`. Its current handler surface is eight opcodes: `0AC6`, `0DD1`–`0DD6`, and `0DDE`. Only scripts owned by this loader are offered to its custom dispatcher. This is not yet a full CLEO runtime.

## 3. Findings

| ID | Finding | Severity | Stage |
|---|---|---|---|
| F1 | Opcode handlers must receive the instruction pointer after the 2-byte opcode word. The prior hook did not advance it; some handlers compensated manually while others read from the opcode bytes. | High | 1; hook frame added |
| F2 | Preloaded scripts are launched once and are not relaunched after script-system initialisation / save loading. | High | 3 |
| F3 | No equivalent exists for unlinking custom scripts around the game's save routine, as upstream does. Exact 2.10 consequences remain unverified. | High risk | 3 |
| F4 | The opcode word's bit 15 is the NOT flag. The prior hook compared the raw 16-bit word and missed negated variants such as `0x8AC6`. | Medium | 1; decoder added |
| F5 | No verified game-build identity allowlist is checked before the hook is installed. The target 2.10 build identifier must be measured on a device. | High | 3 |
| F6 | Script filenames were sorted case-sensitively, unlike upstream's case-insensitive comparator. | Medium | 1; comparator added |
| F7 | The loader currently supports `.csa` only; `.csi` and `.fxt` lifecycle/loading are absent. | Medium | 4 |
| F8 | ARM32 verification was last in the same CI job and could be skipped after earlier failures. The mutex-store test was not in CI, and no embedded-ELF32 scan existed for the ARM64 artifact. | Medium | 1; resilience and checks added, not a separate job |
| F9 | Loader capacity is fixed at 2 MiB / 64 scripts, with no complete script-termination cleanup for per-script context, handles, or aliases. | Medium | 3 |
| F10 | The 261 legacy wrapper handlers depend on `cleo_ifs_t`; a native AArch64 host implementation and dependency audit are needed before broad reuse. | Design | 5 |

The hook contract after Stage 1 is: custom callbacks receive the instruction pointer at the first operand and the NOT flag set from the opcode word. A callback returning false must leave the script ready for the original game dispatcher.

## 4. Opcode inventory

The machine-readable inventory is in [`arm64_opcode_inventory.csv`](arm64_opcode_inventory.csv). It has 300 rows. The `source_line` field denotes the opcode registration location, not necessarily the handler body; it is blank for disabled registrations.

| Status | Count | Meaning |
|---|---:|---|
| `IMPLEMENTED_ARM64` | 8 | Present in the standalone module; not device-tested |
| `IMPLEMENTED_ARM64_LIMITED` | 5 | Implemented with explicit bounds or compatibility limitations; not device-tested |
| `FAIL_CLOSED_ARM64` | 2 | Recognized and safely rejected because the required 32-bit image-address model is unavailable |
| `NOT_PORTED` | 275 | Exists in wrapper/upstream sources but is not ported to this ARM64 module |
| `UNSUPPORTED_BY_DESIGN` | 6 | Mobile widget opcodes or Android replacements documented in source |
| `NOT_REGISTERED_IN_WRAPPER` | 4 | Registration disabled; no active wrapper handler body |

The six intentionally unsupported entries are `0A8C`, `0A8D`, and `0AA5`–`0AA8`. The source comments identify `0A8C`/`0A8D` as mobile widget opcodes; the four Android replacements are documented for `0AA5`–`0AA8`. The four disabled entries `0A92`, `0A94`, `2606`, and `2607` are classified separately: absence of an active registration is not proof of an intentional design restriction.

The 261 active wrapper registrations contain no duplicate opcode numbers according to the audit script. The risk tags in the CSV are heuristic triage only; an unflagged handler is not thereby verified safe.

## 5. Recommended implementation order

1. **Stage 1:** opcode frame, NOT flag, upstream filename ordering, missing mutex test, embedded ELF32 scan, and ARM32-step resilience.
2. **Stage 2 (implemented; CI green):** bounded utility opcodes `0DD8`/`0DD9`, `0DDB`, and `0DDC`/`0DDD`; `0DD7`/`0DDA` fail closed. `0DDE` operand order was re-derived from upstream.
3. **Stage 3:** build identity gate, `CTheScripts::Init/Save/SaveAfter/Load/LoadAfter` lifecycle handling, and script-termination cleanup.
4. **Stage 4:** `.csi` and `.fxt` loading plus `0DEE`/`0DEF`.
5. **Stage 5:** native AArch64 `cleo_ifs_t` host, separation of architecture-neutral logic from the legacy embedded core, and systematic handler porting.
6. **Stage 6:** remove the `Android.mk` ARM64 guard only when all completion criteria, including device tests, are met.

The ARM64 gate in `Android.mk` and `scripts/verify_arm64_runtime_gate.py` must not be changed before Stage 6.


## 4.1. Stage 2 utility opcode result

Run [#319](https://github.com/yyouki/GTA_CLEOMod/actions/runs/47264678394)
passed the host utility tests with ASan/UBSan, QEMU AArch64 tests, the NDK
build of the standalone module, ELF64/AArch64 checks, and the ARM32 baseline.

The five limited implementations are:
- `0DD8` / `0DD9`: resolve only complete spans inside active SCM virtual
  address regions; size is limited to 0–4 bytes and image-relative mode is
  rejected. The `protect` operand is consumed but page protections are not
  changed.
- `0DDB`: uses the process command line and AML app version metadata; values
  still need confirmation on the actual GTA SA 2.10 device.
- `0DDC` / `0DDD`: use a process-wide mutex-protected variable store,
  cleared before the first script launch round.

`0DD7` and `0DDA` are recognized but fail closed by terminating the
calling owned script. Their legacy raw 32-bit game-image address model has
not been replaced with a validated AArch64 image mapping. No game-device
test has been run.
