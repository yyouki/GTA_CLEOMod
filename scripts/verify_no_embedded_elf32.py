#!/usr/bin/env python3
"""Verify that a binary is a clean ELF64/AArch64 image with no embedded ELF32 image.

The legacy CLEO core is an ELF32/EM_ARM image stored as a byte array inside the
ARM32 plugin. An ARM64 plugin must never carry or load it. This check scans the
whole file for ELF32 identification headers at any offset, so an image hidden in
a data section is caught as well as one appended to the file.

Usage: verify_no_embedded_elf32.py [--expect-aarch64] FILE [FILE ...]
Exit status: 0 = all files clean, 1 = a file failed, 2 = usage or read error.
"""

import argparse
import struct
import sys

ELF_MAGIC = b"\x7fELF"
ELFCLASS32 = 1
ELFCLASS64 = 2
ELFDATA2LSB = 1
EM_ARM = 0x28
EM_AARCH64 = 0xB7


def find_embedded_elf32(data):
    """Return offsets (other than 0) where a little-endian ELF32 header starts."""
    hits = []
    start = 1
    while True:
        index = data.find(ELF_MAGIC, start)
        if index < 0:
            return hits
        start = index + 1
        header = data[index:index + 20]
        if len(header) < 20:
            continue
        if header[4] != ELFCLASS32 or header[5] != ELFDATA2LSB:
            continue
        machine = struct.unpack_from("<H", header, 18)[0]
        hits.append((index, machine))


def check_file(path, expect_aarch64):
    with open(path, "rb") as handle:
        data = handle.read()

    problems = []
    if data[:4] != ELF_MAGIC or len(data) < 20:
        problems.append("not an ELF file")
        return problems

    if expect_aarch64:
        if data[4] != ELFCLASS64:
            problems.append("top-level image is not ELFCLASS64")
        machine = struct.unpack_from("<H", data, 18)[0]
        if machine != EM_AARCH64:
            problems.append("top-level machine is 0x%X, expected EM_AARCH64" % machine)

    for offset, machine in find_embedded_elf32(data):
        kind = "EM_ARM" if machine == EM_ARM else "machine 0x%X" % machine
        problems.append("embedded ELF32 image (%s) at offset 0x%X" % (kind, offset))
    return problems


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--expect-aarch64", action="store_true")
    parser.add_argument("files", nargs="+")
    args = parser.parse_args(argv)

    failed = False
    for path in args.files:
        try:
            problems = check_file(path, args.expect_aarch64)
        except OSError as error:
            print("error: %s: %s" % (path, error), file=sys.stderr)
            return 2
        if problems:
            failed = True
            for problem in problems:
                print("FAIL %s: %s" % (path, problem))
        else:
            print("OK   %s" % path)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
