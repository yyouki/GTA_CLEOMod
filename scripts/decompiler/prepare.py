#!/usr/bin/env python3
"""Validate and stage one decompiler input without executing it."""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
from pathlib import Path
from urllib.parse import unquote, urlparse

MAX_INPUT_BYTES = 512 * 1024 * 1024


def github_output(key: str, value: str) -> None:
    output = os.environ.get("GITHUB_OUTPUT")
    if output:
        with open(output, "a", encoding="utf-8") as stream:
            stream.write(f"{key}={value}\n")


def stage_input(file_path: str, file_url: str, repository: Path) -> Path:
    if bool(file_path) == bool(file_url):
        raise SystemExit("Provide exactly one of file_path or file_url.")

    input_dir = repository / "decompiler-input"
    input_dir.mkdir(parents=True, exist_ok=True)

    if file_path:
        candidate = (repository / file_path).resolve()
        if repository.resolve() not in candidate.parents:
            raise SystemExit("file_path must stay inside the checked-out repository.")
        if candidate.is_dir() or not candidate.is_file():
            raise SystemExit(f"Input file is missing or not a regular file: {file_path}")
        if candidate.relative_to(repository.resolve()).parts[0] == ".git":
            raise SystemExit("Reading files from .git is not allowed.")
        safe_name = re.sub(r"[^A-Za-z0-9._-]", "_", candidate.name)[:160] or "input.bin"
        target = input_dir / safe_name
        shutil.copy2(candidate, target)
    else:
        parsed = urlparse(file_url)
        if parsed.scheme != "https" or not parsed.hostname:
            raise SystemExit("file_url must be an HTTPS URL.")
        name = unquote(Path(parsed.path).name) or "download.bin"
        name = re.sub(r"[^A-Za-z0-9._-]", "_", name)[:160] or "download.bin"
        target = input_dir / name
        subprocess.run(
            [
                "curl", "--fail", "--location", "--retry", "3",
                "--proto", "=https", "--proto-redir", "=https",
                "--max-filesize", str(MAX_INPUT_BYTES),
                "--silent", "--show-error", file_url, "--output", str(target),
            ],
            check=True,
        )

    size = target.stat().st_size
    if size <= 0 or size > MAX_INPUT_BYTES:
        raise SystemExit(f"Input must be between 1 byte and {MAX_INPUT_BYTES} bytes.")
    return target


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--file-path", default="")
    parser.add_argument("--file-url", default="")
    parser.add_argument("--repository-dir", default="target-repo")
    args = parser.parse_args()

    workspace = Path(os.environ["GITHUB_WORKSPACE"]).resolve()
    repository = (workspace / args.repository_dir).resolve()
    if workspace not in repository.parents:
        raise SystemExit("repository-dir must be inside the GitHub workspace.")

    target = stage_input(args.file_path, args.file_url, repository)
    description = subprocess.run(
        ["file", "--brief", str(target)],
        check=True, text=True, stdout=subprocess.PIPE,
    ).stdout.strip()
    description = " ".join(description.split())
    size = target.stat().st_size
    ext = target.suffix.lower()

    android = ext in {".apk", ".aab", ".apks", ".xapk", ".dex"}
    java_archive = ext in {".jar", ".class"}
    container = ext in {".apk", ".aab", ".apks", ".xapk", ".ipa", ".zip"}
    native_ext = {".so", ".elf", ".o", ".obj", ".a", ".lib", ".dll", ".exe", ".dylib", ".macho"}
    native_magic = any(token in description for token in ("ELF", "Mach-O", "PE32"))
    native = ext in native_ext or native_magic or container
    wasm = ext == ".wasm"
    firmware = ext in {".bin", ".img", ".rom", ".fw", ".firmware"}
    dotnet = ext in {".dll", ".exe"}
    jadx = android or java_archive or ext == ".zip"
    apktool = ext in {".apk", ".xapk", ".apks"}
    ghidra = native
    java = jadx or ghidra or apktool
    binwalk = firmware or container or not (native or jadx or wasm)

    with open(os.environ["GITHUB_ENV"], "a", encoding="utf-8") as stream:
        stream.write(f"DECOMPILER_INPUT={target}\n")
        stream.write(f"DECOMPILER_FILE_DESCRIPTION={description}\n")

    for key, value in {
        "need_java": java,
        "need_jadx": jadx,
        "need_apktool": apktool,
        "need_ghidra": ghidra,
        "need_dotnet": dotnet,
        "need_wabt": wasm,
        "need_binwalk": binwalk,
    }.items():
        github_output(key, str(value).lower())

    print(f"Input: {target.name}")
    print(f"Size: {size} bytes")
    print(f"Detected by file(1): {description}")
    print(f"Detected extension: {ext or '(none)'}")


if __name__ == "__main__":
    main()
