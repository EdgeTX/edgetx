#!/usr/bin/env python3
#
# Copyright (C) EdgeTX
#
# License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
#
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 2 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.

"""Split RT image header (radio/src/rt_image_header.h): post-link tool.

  rt_image_header.py --board-id N [--build-id HEADER] ELF BIN
      Fill in the header of BIN (the objcopy output of ELF), in place: find
      the header through the rtImageHeader symbol, check that it lies at
      APP_START + HEADER_OFFSET, pad BIN to 4 bytes with 0xFF, set size,
      buildId, boardId, then crc32 = zlib CRC-32 over [0, size) with the
      crc32 field read as 0. buildId: that of HEADER, the file of
      rtif_build_id.py that is compiled into the same image, else zeros.
  rt_image_header.py --board-id N [--build-id HEADER] --check BIN
      Validate the header of BIN, and that it has the buildId of HEADER.
  rt_image_header.py --parking-page OUT
      Write the parking page: a page-0 image whose every vector resets the
      MCU, written first when an update is sent out of order (real page 0
      last), so a torn update resets back into the bootloader.

The layout values are those of targets/ax12/layout.ld.
"""

import argparse
import re
import struct
import sys
import zlib

APP_START = 0x08004000
HEADER_OFFSET = 0x200        # from APP_START; the vector table ends before it
MAX_SIZE = 0x34800           # app area 0x08004000-0x080387FF
HEADER_SYMBOL = 'rtImageHeader'

# struct RtImageHeader: magic, hdrVersion, size, crc32, buildId[8], boardId, pad
HEADER_FMT = '<IIII8sHH'
HEADER_SIZE = struct.calcsize(HEADER_FMT)    # 28
CRC_OFFSET = 12
# rt_image_header.h RT_IMAGE_MAGIC: stored little-endian, bytes 'MITR' at +0
MAGIC = 0x5254494D
HDR_VERSION = 1
BUILD_ID_SIZE = 8

# Parking page: initial SP, then vectors 1..99 all point to the reset stub
PAGE_SIZE = 0x800
PARKING_SP = 0x20018000      # top of SRAM
# AT32F403A: 16 system + 84 IRQ vectors = 0x190 B. More than the app's table
# (vectors_at32f403a.c: 95 entries, 0x17C B); harmless, the page is its own.
PARKING_VECTORS = 100
PARKING_STUB_OFFSET = 0x190  # right after the 100 vectors
# cpsid i; ldr r0, =0xE000ED0C (AIRCR); ldr r1, =0x05FA0004 (VECTKEY |
# SYSRESETREQ); dsb sy; str r1, [r0]; b . ; align; literal pool
PARKING_STUB = bytes.fromhex(
    '72b6 0348 0349 bff3 4f8f 0160 fee7 0000 0ced00e0 0400fa05')


class HeaderError(Exception):
    """The image or its header is not valid."""


def header_address(elf_path):
    """Address and size of the rtImageHeader symbol in ELF."""
    from elftools.elf.elffile import ELFFile

    with open(elf_path, 'rb') as f:
        symtab = ELFFile(f).get_section_by_name('.symtab')
        if symtab is None:
            raise HeaderError('%s: no symbol table' % elf_path)
        symbols = symtab.get_symbol_by_name(HEADER_SYMBOL)
        if not symbols:
            raise HeaderError('%s: no symbol %s' % (elf_path, HEADER_SYMBOL))
        return symbols[0]['st_value'], symbols[0]['st_size']


def stamp(data, header_addr, header_len, board_id, build_id):
    """Return the image with its header filled in (data: the objcopy .bin)."""
    if header_addr != APP_START + HEADER_OFFSET or header_len != HEADER_SIZE:
        raise HeaderError('%s at 0x%08x (%d B), expected 0x%08x (%d B)'
                          % (HEADER_SYMBOL, header_addr, header_len,
                             APP_START + HEADER_OFFSET, HEADER_SIZE))
    image = bytearray(data + b'\xff' * (-len(data) % 4))
    if len(image) < HEADER_OFFSET + HEADER_SIZE:
        raise HeaderError('image too short for a header at +0x%x' % HEADER_OFFSET)
    magic, version = struct.unpack_from('<II', image, HEADER_OFFSET)
    if magic != MAGIC or version != HDR_VERSION:
        raise HeaderError('no header placeholder at +0x%x (the .bin does not '
                          'start at 0x%08x?)' % (HEADER_OFFSET, APP_START))
    if len(image) > MAX_SIZE:
        raise HeaderError('image is %d B, limit %d B (0x%x)'
                          % (len(image), MAX_SIZE, MAX_SIZE))
    struct.pack_into(HEADER_FMT, image, HEADER_OFFSET, MAGIC, HDR_VERSION,
                     len(image), 0, build_id, board_id, 0)
    struct.pack_into('<I', image, HEADER_OFFSET + CRC_OFFSET, zlib.crc32(image))
    return bytes(image)


def check(data, board_id, build_id=None):
    """Raise HeaderError unless data is a complete image for board_id, and with
    build_id for this build."""
    if len(data) < HEADER_OFFSET + HEADER_SIZE:
        raise HeaderError('image too short for a header at +0x%x' % HEADER_OFFSET)
    magic, version, size, crc, build, board, _ = struct.unpack_from(
        HEADER_FMT, data, HEADER_OFFSET)
    if magic != MAGIC:
        raise HeaderError('no header magic at +0x%x' % HEADER_OFFSET)
    if version != HDR_VERSION:
        raise HeaderError('hdrVersion %d, expected %d' % (version, HDR_VERSION))
    if size != len(data) or size % 4 or size > MAX_SIZE:
        raise HeaderError('size %d, file %d B (multiple of 4, at most %d B)'
                          % (size, len(data), MAX_SIZE))
    zeroed = bytearray(data)
    zeroed[HEADER_OFFSET + CRC_OFFSET:HEADER_OFFSET + CRC_OFFSET + 4] = bytes(4)
    if zlib.crc32(zeroed) != crc:
        raise HeaderError('crc32 mismatch')
    if board == 0 or board != board_id:
        raise HeaderError('boardId %d, expected %d' % (board, board_id))
    if build_id is not None and build != build_id:
        raise HeaderError('buildId %s, expected %s: built from another state of '
                          'the sources' % (build.hex(), build_id.hex()))


def parking_page():
    page = bytearray(b'\xff' * PAGE_SIZE)
    vector = (APP_START + PARKING_STUB_OFFSET) | 1   # Thumb
    struct.pack_into('<%dI' % PARKING_VECTORS, page, 0,
                     PARKING_SP, *([vector] * (PARKING_VECTORS - 1)))
    page[PARKING_STUB_OFFSET:PARKING_STUB_OFFSET + len(PARKING_STUB)] = PARKING_STUB
    return bytes(page)


def board_id_arg(text):
    value = int(text, 0)
    if not 0 < value <= 0xFFFF:
        raise argparse.ArgumentTypeError('boardId must be 1..65535 (0 is invalid)')
    return value


def read_build_id(path):
    """The value in a header written by rtif_build_id.py"""
    with open(path) as f:
        values = re.findall(r'\b0x([0-9a-f]{2})\b', f.read())
    if len(values) != BUILD_ID_SIZE:
        raise HeaderError('%s: no buildId' % path)
    return bytes.fromhex(''.join(values))


def parse_args(argv):
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    mode = p.add_mutually_exclusive_group()
    mode.add_argument('--check', metavar='BIN', help='validate the header of BIN')
    mode.add_argument('--parking-page', metavar='OUT', help='write the parking page')
    p.add_argument('--board-id', type=board_id_arg, help='boardId (RT_BOARD_ID)')
    p.add_argument('--build-id', metavar='HEADER',
                   help='buildId from this file of rtif_build_id.py')
    p.add_argument('elf', nargs='?', help='linked image')
    p.add_argument('bin', nargs='?', help='objcopy -O binary of ELF, stamped in place')
    args = p.parse_args(argv)
    if args.parking_page:
        if args.elf or args.bin:
            p.error('--parking-page takes no ELF/BIN')
    elif args.board_id is None:
        p.error('--board-id is required')
    elif args.check:
        if args.elf or args.bin:
            p.error('--check takes no ELF/BIN')
    elif not (args.elf and args.bin):
        p.error('ELF and BIN are required')
    return args


def main(argv=None):
    args = parse_args(argv)
    try:
        if args.parking_page:
            with open(args.parking_page, 'wb') as f:
                f.write(parking_page())
            return 0
        build_id = read_build_id(args.build_id) if args.build_id else None
        if args.check:
            with open(args.check, 'rb') as f:
                check(f.read(), args.board_id, build_id)
        else:
            addr, length = header_address(args.elf)
            with open(args.bin, 'rb') as f:
                image = stamp(f.read(), addr, length, args.board_id,
                              build_id or bytes(BUILD_ID_SIZE))
            check(image, args.board_id)
            with open(args.bin, 'wb') as f:
                f.write(image)
    except (HeaderError, OSError) as e:
        print('rt_image_header.py: error: %s' % e, file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
