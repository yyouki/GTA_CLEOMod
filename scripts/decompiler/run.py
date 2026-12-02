#!/usr/bin/env python3
"""Run format-specific analysis. Input executables are never launched."""

from __future__ import annotations

import hashlib
import json
import os
import shutil
import stat
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path.cwd()
INPUT = Path(os.environ["DECOMPILER_INPUT"]).resolve()
OUTPUT = ROOT / "decompiler-output"
WORK = ROOT / "decompiler-work"
LOGS = OUTPUT / "logs"
LOGS.mkdir(parents=True, exist_ok=True)
WORK.mkdir(parents=True, exist_ok=True)

MAX_ARCHIVE_FILES = 20_000
MAX_EXTRACTED_BYTES = 2 * 1024 * 1024 * 1024
MAX_NATIVE_TARGETS = 20
RESULTS: list[dict[str, str]] = []
FAILURES: list[str] = []


def record(name: str, command: list[str], log_name: str, cwd: Path | None = None) -> bool:
    """Run a trusted analysis tool and capture all output in the artifact."""
    log_path = LOGS / log_name
    try:
        with log_path.open("w", encoding="utf-8", errors="replace") as log:
            completed = subprocess.run(
                command,
                cwd=cwd,
                text=True,
                stdout=log,
                stderr=subprocess.STDOUT,
                check=False,
            )
        success = completed.returncode == 0
        RESULTS.append({
            "tool": name,
            "status": "success" if success else "failed",
            "log": str(log_path.relative_to(OUTPUT)),
        })
        if not success:
            FAILURES.append(f"{name} exited with status {completed.returncode}")
        return success
    except FileNotFoundError:
        log_path.write_text(f"Required executable not found: {command[0]}\n", encoding="utf-8")
        RESULTS.append({
            "tool": name,
            "status": "unavailable",
            "log": str(log_path.relative_to(OUTPUT)),
        })
        FAILURES.append(f"{name} executable not found")
        return False


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def identify(path: Path) -> str:
    result = subprocess.run(
        ["file", "--brief", str(path)],
        check=True,
        text=True,
        stdout=subprocess.PIPE,
    )
    return result.stdout.strip()


def safe_extract_zip(archive: Path, destination: Path) -> None:
    """Extract bounded ZIP contents and reject traversal and symbolic links."""
    destination.mkdir(parents=True, exist_ok=True)
    declared_total = 0
    extracted_total = 0
    with zipfile.ZipFile(archive) as zf:
        infos = zf.infolist()
        if len(infos) > MAX_ARCHIVE_FILES:
            raise ValueError(f"Archive contains too many entries: {len(infos)}")
        for info in infos:
            if info.is_dir():
                continue
            target = (destination / info.filename).resolve()
            if destination.resolve() not in target.parents:
                raise ValueError(f"Unsafe archive path rejected: {info.filename}")
            mode = (info.external_attr >> 16) & 0xFFFF
            if stat.S_ISLNK(mode):
                continue
            declared_total += info.file_size
            if declared_total > MAX_EXTRACTED_BYTES:
                raise ValueError("Archive exceeds the 2 GiB extraction limit")
            target.parent.mkdir(parents=True, exist_ok=True)
            with zf.open(info) as source, target.open("wb") as output:
                while chunk := source.read(1024 * 1024):
                    extracted_total += len(chunk)
                    if extracted_total > MAX_EXTRACTED_BYTES:
                        raise ValueError("Archive exceeds the 2 GiB extraction limit")
                    output.write(chunk)


def run_jadx(source: Path, label: str) -> None:
    jadx = Path(os.environ.get("JADX_HOME", "/opt/jadx")) / "bin" / "jadx"
    destination = OUTPUT / "jadx" / label
    destination.mkdir(parents=True, exist_ok=True)
    record(
        "JADX",
        [str(jadx), "--deobf", "--show-bad-code", "-d", str(destination), str(source)],
        f"jadx-{label}.log",
    )


def run_apktool(source: Path, label: str) -> None:
    jar = os.environ.get("APKTOOL_JAR", "/opt/apktool/apktool.jar")
    destination = OUTPUT / "apktool" / label
    destination.mkdir(parents=True, exist_ok=True)
    record(
        "Apktool",
        ["java", "-jar", jar, "d", "-f", str(source), "-o", str(destination)],
        f"apktool-{label}.log",
    )


def run_ghidra(source: Path, label: str) -> None:
    ghidra = Path(os.environ.get("GHIDRA_HOME", "/opt/ghidra"))
    analyze = ghidra / "support" / "analyzeHeadless"
    project_dir = ROOT / "ghidra-projects"
    project_dir.mkdir(parents=True, exist_ok=True)
    destination = OUTPUT / "ghidra" / label / "decompiled.c"
    destination.parent.mkdir(parents=True, exist_ok=True)
    tooling_dir = Path(os.environ.get("DECOMPILER_TOOLING_DIR", ROOT / "tooling"))
    script_dir = tooling_dir / "scripts" / "decompiler" / "ghidra"
    project_name = "analysis-" + "".join(c if c.isalnum() or c in "-_" else "_" for c in label)
    record(
        "Ghidra",
        [
            str(analyze), str(project_dir), project_name, "-deleteProject",
            "-import", str(source), "-scriptPath", str(script_dir),
            "-postScript", "ExportDecompilation.java", str(destination),
        ],
        f"ghidra-{label}.log",
    )


def run_ilspy(source: Path, label: str) -> None:
    ilspy = os.environ.get("ILSPYCMD", "ilspycmd")
    destination = OUTPUT / "ilspy" / label
    destination.mkdir(parents=True, exist_ok=True)
    record("ILSpy", [ilspy, "-p", "-o", str(destination), str(source)], f"ilspy-{label}.log")


def run_native_candidates(paths: list[Path]) -> None:
    count = 0
    for path in paths:
        if count >= MAX_NATIVE_TARGETS:
            RESULTS.append({
                "tool": "Ghidra",
                "status": "limited",
                "log": f"Only the first {MAX_NATIVE_TARGETS} native files were analyzed.",
            })
            break
        description = identify(path)
        if any(token in description for token in ("ELF", "Mach-O", "PE32")) or path.suffix.lower() in {
            ".so", ".dylib", ".dll", ".exe", ".o", ".obj",
        }:
            label = f"native-{count:02d}-{path.stem[:40]}"
            run_ghidra(path, label)
            count += 1


def extract_container(path: Path, label: str) -> Path | None:
    if not zipfile.is_zipfile(path):
        return None
    destination = WORK / "unpacked" / label
    try:
        safe_extract_zip(path, destination)
        return destination
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        FAILURES.append(f"Archive extraction skipped for {path.name}: {error}")
        return None


def main() -> int:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    metadata = {
        "input_name": INPUT.name,
        "input_size_bytes": INPUT.stat().st_size,
        "sha256": sha256(INPUT),
        "file_description": os.environ.get("DECOMPILER_FILE_DESCRIPTION", "unknown"),
        "warning": "Target files were parsed only; no submitted executable was launched.",
    }
    (OUTPUT / "input-metadata.json").write_text(json.dumps(metadata, indent=2), encoding="utf-8")
    record("file", ["file", str(INPUT)], "file-identification.log")
    record("strings", ["strings", "-a", "-n", "4", "-t", "x", str(INPUT)], "strings.log")

    ext = INPUT.suffix.lower()
    jadx_exts = {".apk", ".aab", ".apks", ".xapk", ".dex", ".jar", ".class"}
    native_exts = {".so", ".elf", ".o", ".obj", ".a", ".lib", ".dll", ".exe", ".dylib", ".macho"}
    container_exts = {".apk", ".aab", ".apks", ".xapk", ".ipa", ".zip"}
    firmware_exts = {".bin", ".img", ".rom", ".fw", ".firmware"}

    if ext in jadx_exts:
        run_jadx(INPUT, "primary")
    if ext == ".apk":
        run_apktool(INPUT, "primary")
    if ext in {".dll", ".exe"}:
        run_ilspy(INPUT, "primary")

    if ext == ".wasm":
        destination = OUTPUT / "wasm"
        destination.mkdir(parents=True, exist_ok=True)
        record("WABT wasm2wat", ["wasm2wat", str(INPUT), "-o", str(destination / "module.wat")], "wasm2wat.log")
        record("WABT wasm-decompile", ["wasm-decompile", str(INPUT), "-o", str(destination / "module.dcmp")], "wasm-decompile.log")

    if ext in firmware_exts:
        record("Binwalk", ["binwalk", "--signature", str(INPUT)], "binwalk.log")

    native_paths: list[Path] = []
    if ext in native_exts:
        if ext in {".a", ".lib"}:
            extracted = WORK / "archive-objects"
            extracted.mkdir(parents=True, exist_ok=True)
            record("ar list", ["ar", "t", str(INPUT)], "archive-members.log")
            record("ar extract", ["ar", "x", str(INPUT)], "archive-extract.log", cwd=extracted)
            native_paths.extend(sorted(p for p in extracted.rglob("*") if p.is_file()))
        else:
            native_paths.append(INPUT)

    if ext in container_exts:
        unpacked = extract_container(INPUT, "primary")
        if unpacked:
            for index, dex in enumerate(sorted(unpacked.rglob("*.dex"))[:40]):
                if ext != ".apk":
                    run_jadx(dex, f"nested-dex-{index:02d}")
            for index, jar in enumerate(sorted(unpacked.rglob("*.jar"))[:20]):
                run_jadx(jar, f"nested-jar-{index:02d}")
            for index, class_file in enumerate(sorted(unpacked.rglob("*.class"))[:20]):
                run_jadx(class_file, f"nested-class-{index:02d}")
            for index, apk in enumerate(sorted(unpacked.rglob("*.apk"))[:10]):
                run_jadx(apk, f"nested-apk-{index:02d}")
                if ext in {".xapk", ".apks"}:
                    run_apktool(apk, f"nested-apk-{index:02d}")

            extracted_files = sorted(p for p in unpacked.rglob("*") if p.is_file())[:500]
            native_paths.extend(extracted_files)

    description = metadata["file_description"]
    if any(token in description for token in ("ELF", "Mach-O", "PE32")) and INPUT not in native_paths:
        native_paths.insert(0, INPUT)
    if native_paths:
        run_native_candidates(native_paths)

    if shutil.which("binwalk") and ext not in firmware_exts:
        record("Binwalk", ["binwalk", "--signature", str(INPUT)], "binwalk.log")

    if not RESULTS:
        FAILURES.append("No analysis tools were run for this file type.")

    decompiler_names = {"Ghidra", "JADX", "Apktool", "ILSpy", "WABT wasm2wat", "WABT wasm-decompile"}
    decompiler_results = [item for item in RESULTS if item["tool"] in decompiler_names]
    report = {
        **metadata,
        "results": RESULTS,
        "failures": FAILURES,
        "notes": [
            "Decompilation is best-effort and may not reconstruct original source code.",
            "Native output is pseudocode, not a drop-in replacement for source code.",
            "Only the first 20 native files are passed to Ghidra.",
        ],
    }
    (OUTPUT / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    lines = [
        "# Universal Decompiler Report",
        "",
        f"- Input: {INPUT.name}",
        f"- SHA-256: {metadata['sha256']}",
        f"- File type: {metadata['file_description']}",
        "- Execution policy: submitted executables were not launched.",
        "",
        "## Tool results",
    ]
    lines.extend(f"- {item['tool']}: {item['status']} ({item['log']})" for item in RESULTS)
    if FAILURES:
        lines.extend(["", "## Warnings / failures"])
        lines.extend(f"- {failure}" for failure in FAILURES)
    lines.extend([
        "",
        "## Limitations",
        "- Decompilation is best-effort; original names, comments, types, and formatting may be lost.",
        "- Ghidra output is reconstructed pseudocode, not original C/C++ source.",
        "- Large containers are bounded to avoid uncontrolled extraction or analysis.",
    ])
    (OUTPUT / "README.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print((OUTPUT / "README.md").read_text(encoding="utf-8"))

    attempted = [
        item for item in decompiler_results
        if item["status"] in {"success", "failed", "unavailable"}
    ]
    return 1 if attempted and all(
        item["status"] in {"failed", "unavailable"} for item in attempted
    ) else 0


if __name__ == "__main__":
    sys.exit(main())
