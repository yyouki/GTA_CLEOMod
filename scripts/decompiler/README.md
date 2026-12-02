# Universal Decompiler workflow

This workflow is separate from the AML build and ARM64 audit workflows.
It identifies one selected input, invokes format-specific analysis tools, and uploads the
results as a GitHub Actions artifact. Submitted executables are parsed, never launched.

## Run it

1. Open **Actions → Universal Decompiler → Run workflow**.
2. Set `source_ref` to the branch, tag, or commit containing the file (default: `arm64-porting`).
3. Provide exactly one input: `file_path` relative to that ref, or a direct `file_url` using HTTPS.
4. Start the workflow. Download the `decompiler-results-*` artifact after it completes.

Input files are limited to 512 MiB. ZIP extraction is limited to 2 GiB and 20,000 entries.

## Format routing

| Input | Tools / output |
| --- | --- |
| APK | JADX Java reconstruction, Apktool resources and Smali, native library analysis with Ghidra |
| AAB, APKS, XAPK | Bounded archive inspection; nested DEX, APK, and native libraries are routed to tools |
| DEX, JAR, CLASS | JADX |
| ELF, SO, object files, native EXE/DLL, Mach-O | Ghidra headless decompilation, file metadata, and strings |
| Managed .NET EXE/DLL | ILSpy project decompilation, with Ghidra as a native fallback |
| WebAssembly | WABT `wasm2wat` and `wasm-decompile` |
| Firmware and unknown binary | Binwalk signature report, metadata, and strings |
| IPA / ZIP | Bounded archive inspection and nested payload routing |

The artifact contains tool logs, input SHA-256, a JSON report, and a Markdown summary.
Temporary archive contents and Ghidra project data are not uploaded.

## Limitations

A universal decompiler cannot recover original source code for every format. Native Ghidra
output is reconstructed pseudocode, not original C/C++; comments, local names, types, and
formatting may be lost. Firmware mode performs signature analysis rather than claiming a
complete filesystem extraction. Proprietary, encrypted, packed, or unsupported formats
may require format-specific loaders or scripts.
