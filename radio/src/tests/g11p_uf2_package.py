#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Check a built G11P firmware.uf2 against the stripped firmware.bin."""
from pathlib import Path
import sys


def verify(image: bytes, application: bytes):
    start = 0x90000000
    page = 256
    boot_pages = 0x10000 // page
    padded = application + b"\xff" * (-len(application) % page)
    frames = boot_pages + 1 + len(padded) // page
    if not application or len(padded) > 0x800000 or len(image) != frames * 512:
        raise ValueError("unexpected application or UF2 size")

    for i in range(frames):
        block = image[i * 512:(i + 1) * 512]
        if block[:8] != b"UF2\n\x57\x51\x5d\x9e" or block[-4:] != b"\x30\x6f\xb1\n":
            raise ValueError(f"bad UF2 magic at block {i}")
        flags, addr, size, number, total = (
            int.from_bytes(block[j:j + 4], "little") for j in range(8, 28, 4)
        )
        if number != i or total != frames or bool(flags & 1) != (i <= boot_pages):
            raise ValueError(f"bad numbering or NOFLASH flag at block {i}")
        if i < boot_pages:
            if addr != 0x08000000 + i * page or size != page:
                raise ValueError(f"bad bootloader prefix at block {i}")
        elif i == boot_pages:
            if addr != 0x2001fffc or size != 4 or block[32:36] != b"BDFU":
                raise ValueError("bad reboot block")
        else:
            offset = (i - boot_pages - 1) * page
            if addr != start + offset or size != page:
                raise ValueError(f"bad application address or size at block {i}")
            if block[32:32 + page] != padded[offset:offset + page]:
                raise ValueError(f"application mismatch at block {i}")
    print(f"PASS: {boot_pages + 1} NOFLASH, {len(padded) // page} QSPI blocks, "
          f"{len(application)} application bytes")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: python3 g11p_uf2_package.py BUILD_DIRECTORY")
    folder = Path(sys.argv[1])
    verify((folder / "firmware.uf2").read_bytes(), (folder / "firmware.bin").read_bytes())
