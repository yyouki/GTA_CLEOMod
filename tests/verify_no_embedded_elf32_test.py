#!/usr/bin/env python3
"""Self-test for scripts/verify_no_embedded_elf32.py using synthetic ELF headers."""

import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPT = os.path.join(ROOT, "scripts", "verify_no_embedded_elf32.py")


def elf_header(elf_class, machine, size=64):
    header = bytearray(size)
    header[0:4] = b"\x7fELF"
    header[4] = elf_class
    header[5] = 1
    header[6] = 1
    struct.pack_into("<H", header, 18, machine)
    return bytes(header)


def run(data, *flags):
    with tempfile.NamedTemporaryFile(delete=False) as handle:
        handle.write(data)
        path = handle.name
    try:
        return subprocess.run(
            [sys.executable, SCRIPT, *flags, path],
            capture_output=True, text=True).returncode
    finally:
        os.unlink(path)


def expect(name, actual, wanted):
    status = "ok" if actual == wanted else "FAILED"
    print("%-6s %s (exit %s, wanted %s)" % (status, name, actual, wanted))
    return actual == wanted


def main():
    arm64 = elf_header(2, 0xB7)
    arm32 = elf_header(1, 0x28)
    results = [
        expect("clean ELF64/AArch64", run(arm64 + b"\0" * 100, "--expect-aarch64"), 0),
        expect("ELF32 appended", run(arm64 + b"\0" * 10 + arm32, "--expect-aarch64"), 1),
        expect("ELF32 inside data", run(arm64 + b"x" * 333 + arm32 + b"y" * 50), 1),
        expect("top-level ELF32/ARM", run(arm32, "--expect-aarch64"), 1),
        expect("top-level ELF64 wrong machine", run(elf_header(2, 0x3E), "--expect-aarch64"), 1),
        expect("not ELF", run(b"MZ" + b"\0" * 64), 1),
        expect("magic only, truncated", run(arm64 + b"\x7fELF\x01\x01"), 0),
        expect("embedded ELF64 is allowed", run(arm64 + b"\0" * 8 + elf_header(2, 0xB7)), 0),
    ]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
