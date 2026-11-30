#!/usr/bin/env python3
"""Verify the architecture of the CLEO ELF embedded in libcleo.cpp.

This intentionally asserts the current ARM32-only state. It prevents an ARM64
wrapper build from accidentally reusing the embedded 32-bit runtime.
"""

from __future__ import annotations

import re
import struct
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "libcleo.cpp"
DECLARATION = re.compile(
    r"unsigned\\s+char\\s+cleoData\\s*\\[\\s*(\\d+)\\s*\\]\\s*=\\s*\\{(.*?)\\};",
    re.DOTALL,
)
HEX_BYTE = re.compile(r"0x([0-9a-fA-F]{1,2})")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    match = DECLARATION.search(source)
    if not match:
        raise SystemExit(f"Could not find embedded cleoData declaration in {SOURCE}")

    declared_size = int(match.group(1))
    payload = bytes(int(value, 16) for value in HEX_BYTE.findall(match.group(2)))

    if len(payload) != declared_size:
        raise SystemExit(
            f"Embedded payload size mismatch: declaration={declared_size}, parsed={len(payload)}"
        )
    if len(payload) < 20 or payload[:4] != b"\\x7fELF":
        raise SystemExit("Embedded CLEO payload is not a valid ELF header")

    elf_class = payload[4]
    elf_data = payload[5]
    if elf_class != 1:
        raise SystemExit(f"Expected current ARM32 ELFCLASS32, found EI_CLASS={elf_class}")
    if elf_data != 1:
        raise SystemExit(f"Expected little-endian ELF, found EI_DATA={elf_data}")

    machine = struct.unpack_from("<H", payload, 18)[0]
    if machine != 40:
        raise SystemExit(f"Expected EM_ARM (40), found e_machine={machine}")

    print(
        "Verified embedded CLEO runtime: "
        f"{len(payload)} bytes, ELF32, little-endian, EM_ARM"
    )
    print("ARM64 build remains blocked until this payload is replaced by an AArch64 runtime.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
