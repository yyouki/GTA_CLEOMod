#!/usr/bin/env python3
"""Ensure the unported AArch64 runtime cannot be enabled by accident.

The AArch64 object probes are independent compilation checks. This guard makes
sure they are not mistaken for a usable CLEOMod ARM64 plugin while the
embedded CLEO core is still ELF32/ARM.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path
from typing import NoReturn


ROOT = Path(__file__).resolve().parents[1]


def fail(message: str) -> NoReturn:
    raise SystemExit(f"ARM64 runtime gate check failed: {message}")


def main() -> int:
    android_mk = (ROOT / "Android.mk").read_text(encoding="utf-8")
    application_mk = (ROOT / "Application.mk").read_text(encoding="utf-8")
    embedded_check = ROOT / "scripts" / "verify_embedded_cleo_abi.py"

    app_abi_match = re.search(
        r"^\s*APP_ABI\s*:=\s*(.*?)\s*$",
        application_mk,
        flags=re.MULTILINE,
    )
    if app_abi_match is None:
        fail("Application.mk has no APP_ABI assignment")

    app_abis = app_abi_match.group(1).split()
    if "armeabi-v7a" not in app_abis:
        fail("the existing ARM32 baseline ABI is no longer configured")
    if "arm64-v8a" in app_abis:
        fail("arm64-v8a is listed in APP_ABI before the CLEO core is ported")

    arm64_branch = re.search(
        r"^\s*else\s+ifeq\s*\(\s*\$\(TARGET_ARCH_ABI\)\s*,\s*arm64-v8a\s*\)"
        r"(.*?)(?=^\s*else(?:\s|$)|^\s*endif\b)",
        android_mk,
        flags=re.MULTILINE | re.DOTALL,
    )
    if arm64_branch is None:
        fail("Android.mk has no explicit arm64-v8a branch")

    branch_lines = [
        line.strip()
        for line in arm64_branch.group(1).splitlines()
        if line.strip() and not line.lstrip().startswith("#")
    ]
    if not any(line.startswith("$(error ARM64 is not ready") for line in branch_lines):
        fail("the arm64-v8a branch no longer stops the incomplete runtime build")

    required_adapter_sources = (
        "runtime/arm64/opcode0dd2_adapter.cpp",
        "runtime/arm64/call_context_aarch64.cpp",
        "runtime/arm64/call_context_aarch64.S",
    )
    for source in required_adapter_sources:
        if source not in arm64_branch.group(1):
            fail(f"the isolated AArch64 preflight source is missing: {source}")

    if not embedded_check.is_file():
        fail("embedded CLEO ELF verifier is missing")

    verifier = embedded_check.read_text(encoding="utf-8")
    if "elf_class != 1" not in verifier or "machine != 40" not in verifier:
        fail("embedded CLEO verifier no longer asserts ELF32/EM_ARM")

    print("Verified ARM64 build gate:")
    print("  - Application.mk targets ARM32 only.")
    print("  - Android.mk rejects arm64-v8a until a matching CLEO core is supplied.")
    print("  - Standalone AArch64 adapter sources remain available for compile-only CI.")
    print("  - The embedded runtime verifier still requires ELF32/EM_ARM.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
