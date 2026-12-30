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

"""Tests of rt_image_header.py.

  radio/src/targets/ax12/tests/test_rt_image_header.py

The ELF tests link a small app with targets/ax12/layout.ld and
radio/src/rt_image_header.cpp (arm-none-eabi-gcc on PATH, pyelftools); the
parking-page disassembly needs arm-none-eabi-objdump. Without them those
tests are skipped.
"""

import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, '../../..'))    # radio/src
UTIL = os.path.join(os.path.dirname(SRC), 'util')
sys.path.insert(0, UTIL)
import rt_image_header as rih  # noqa: E402
import rtif_build_id  # noqa: E402

AX12 = os.path.join(SRC, 'targets', 'ax12')
GCC = shutil.which('arm-none-eabi-gcc')
OBJCOPY = shutil.which('arm-none-eabi-objcopy')
OBJDUMP = shutil.which('arm-none-eabi-objdump')
BOARD = 0x1234
BUILD = bytes.fromhex('0123456789abcdef')
STUB_ADDR = rih.APP_START + rih.PARKING_STUB_OFFSET
# Of the 2048-byte parking page
PARKING_SHA256 = 'c8c6c656675db2c90a736b1de5f03963976b94c53750f5c36d7e48b7073363fc'


def cmake_layout():
    """The AX12_* layout values set in targets/ax12/CMakeLists.txt."""
    with open(os.path.join(AX12, 'CMakeLists.txt')) as f:
        found = re.findall(r'^set\((AX12_\w+) (0x[0-9A-Fa-f]+)\)$', f.read(), re.M)
    return {k: int(v, 16) for k, v in found}


def ax12_board_id():
    """RT_BOARD_ID from targets/ax12/board.h, parsed as CMake does."""
    with open(os.path.join(AX12, 'board.h')) as f:
        return int(re.search(r'^#define RT_BOARD_ID ([0-9]+)$', f.read(), re.M).group(1))


def raw_image(length):
    """Objcopy-like image: SP, reset vector, header placeholder at +0x200."""
    data = bytearray(range(256)) * (length // 256 + 1)
    data = data[:length]
    struct.pack_into('<II', data, 0, 0x20015800, rih.APP_START + 0x401)
    struct.pack_into(rih.HEADER_FMT, data, rih.HEADER_OFFSET, rih.MAGIC,
                     rih.HDR_VERSION, 0, 0, bytes(8), 0, 0)
    return bytes(data)


def stamp(data, board=BOARD):
    return rih.stamp(data, rih.APP_START + rih.HEADER_OFFSET, rih.HEADER_SIZE,
                     board, BUILD)


def header(image):
    return struct.unpack_from(rih.HEADER_FMT, image, rih.HEADER_OFFSET)


def with_crc(image):
    """image with a correct crc32 for whatever its header says."""
    image = bytearray(image)
    crc_at = rih.HEADER_OFFSET + rih.CRC_OFFSET
    image[crc_at:crc_at + 4] = bytes(4)
    struct.pack_into('<I', image, crc_at, zlib.crc32(image))
    return bytes(image)


class StampCheck(unittest.TestCase):

    def test_fields(self):
        raw = raw_image(0x1003)
        image = stamp(raw)
        self.assertEqual(len(image), 0x1004)
        header_end = rih.HEADER_OFFSET + rih.HEADER_SIZE
        self.assertEqual(image[:rih.HEADER_OFFSET], raw[:rih.HEADER_OFFSET])
        self.assertEqual(image[header_end:len(raw)], raw[header_end:])
        self.assertEqual(image[len(raw):], b'\xff')
        magic, version, size, crc, build, board, pad = header(image)
        self.assertEqual((magic, version, size, build, board, pad),
                         (0x5254494D, 1, 0x1004, BUILD, BOARD, 0))
        self.assertEqual(image[rih.HEADER_OFFSET:rih.HEADER_OFFSET + 4], b'MITR')
        zeroed = bytearray(image)
        zeroed[rih.HEADER_OFFSET + 12:rih.HEADER_OFFSET + 16] = bytes(4)
        self.assertEqual(crc, zlib.crc32(zeroed))
        rih.check(image, BOARD)

    def test_max_size(self):
        rih.check(stamp(raw_image(rih.MAX_SIZE)), BOARD)
        with self.assertRaises(rih.HeaderError):
            stamp(raw_image(rih.MAX_SIZE + 1))  # padded to MAX + 4
        image = bytearray(stamp(raw_image(rih.MAX_SIZE)) + b'\xff' * 4)
        struct.pack_into('<I', image, rih.HEADER_OFFSET + 8, len(image))
        image = with_crc(image)
        with self.assertRaisesRegex(rih.HeaderError, 'size'):
            rih.check(image, BOARD)

    def test_flipped_byte(self):
        image = stamp(raw_image(0x1000))
        for at in (0, 4, rih.HEADER_OFFSET - 1, rih.HEADER_OFFSET + 16,
                   rih.HEADER_OFFSET + 27, len(image) - 1):
            bad = bytearray(image)
            bad[at] ^= 0x01
            with self.assertRaises(rih.HeaderError, msg='offset 0x%x' % at):
                rih.check(bytes(bad), BOARD)

    def test_board_id(self):
        image = stamp(raw_image(0x1000))
        with self.assertRaisesRegex(rih.HeaderError, 'boardId'):
            rih.check(image, BOARD + 1)
        zero = stamp(raw_image(0x1000), board=0)
        with self.assertRaisesRegex(rih.HeaderError, 'boardId'):
            rih.check(zero, 0)

    def test_header_not_at_offset(self):
        with self.assertRaises(rih.HeaderError):
            rih.stamp(raw_image(0x1000), rih.APP_START + 0x400, rih.HEADER_SIZE,
                      BOARD, BUILD)
        with self.assertRaises(rih.HeaderError):
            rih.stamp(raw_image(0x1000), rih.APP_START + rih.HEADER_OFFSET, 32,
                      BOARD, BUILD)
        # a complete header 0x200 bytes further on, +0x200 holds other data
        image = bytearray(stamp(raw_image(0x1000)))
        hdr = image[rih.HEADER_OFFSET:rih.HEADER_OFFSET + rih.HEADER_SIZE]
        image[0x400:0x400 + rih.HEADER_SIZE] = hdr
        image[rih.HEADER_OFFSET:rih.HEADER_OFFSET + rih.HEADER_SIZE] = bytes(rih.HEADER_SIZE)
        with self.assertRaisesRegex(rih.HeaderError, 'magic'):
            rih.check(bytes(image), BOARD)
        # the .bin does not start at APP_START: no placeholder at +0x200
        with self.assertRaisesRegex(rih.HeaderError, 'placeholder'):
            stamp(bytes(0x400) + raw_image(0x1000))

    def test_length(self):
        image = stamp(raw_image(0x1000))
        for bad in (image[:-4], image + b'\xff' * 4, image[:rih.HEADER_OFFSET + 8]):
            with self.assertRaises(rih.HeaderError):
                rih.check(bad, BOARD)
        version = bytearray(image)
        struct.pack_into('<I', version, rih.HEADER_OFFSET + 4, 2)
        with self.assertRaisesRegex(rih.HeaderError, 'hdrVersion'):
            rih.check(with_crc(version), BOARD)

    def test_build_id(self):
        image = stamp(raw_image(0x1000))
        rih.check(image, BOARD, BUILD)
        with self.assertRaisesRegex(rih.HeaderError, 'another state'):
            rih.check(image, BOARD, bytes(8))


def write_build_id(value, path):
    """As the build does, for a tree with this buildId"""
    with mock.patch.object(rtif_build_id, 'build_id', lambda root: value), \
            mock.patch.object(sys, 'argv', ['rtif_build_id.py', '.', path]):
        rtif_build_id.main()


class BuildId(unittest.TestCase):

    def test_read(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'id.h')
            write_build_id(BUILD, path)
            self.assertEqual(rih.read_build_id(path), BUILD)
            with open(path, 'w') as f:
                f.write('constexpr uint8_t RTIF_BUILD_ID[8] = {0x01, 0x02};')
            with self.assertRaisesRegex(rih.HeaderError, 'no buildId'):
                rih.read_build_id(path)


class ParkingPage(unittest.TestCase):

    def test_layout(self):
        page = rih.parking_page()
        self.assertEqual(len(page), 2048)
        words = struct.unpack_from('<100I', page)
        self.assertEqual(words[0], 0x20018000)
        self.assertEqual(set(words[1:]), {0x08004191})
        stub_end = rih.PARKING_STUB_OFFSET + len(rih.PARKING_STUB)
        self.assertEqual(stub_end, 0x1A8)
        self.assertEqual(page[stub_end:], b'\xff' * (2048 - stub_end))
        self.assertEqual(hashlib.sha256(page).hexdigest(), PARKING_SHA256)

    @unittest.skipUnless(OBJDUMP, 'arm-none-eabi-objdump not found')
    def test_disassembly(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'parking.bin')
            with open(path, 'wb') as f:
                f.write(rih.parking_page())
            out = subprocess.run(
                [OBJDUMP, '-D', '-b', 'binary', '-m', 'arm', '-M', 'force-thumb',
                 '--adjust-vma=0x%x' % rih.APP_START,
                 '--start-address=0x%x' % STUB_ADDR,
                 '--stop-address=0x%x' % (STUB_ADDR + 0x10), path],
                check=True, capture_output=True, text=True).stdout
        code = [re.sub(r'\s+', ' ', line.split('\t', 2)[2]).strip()
                for line in out.splitlines()
                if re.match(r'\s*[0-9a-f]+:\t', line) and line.count('\t') >= 2]
        self.assertEqual(code, [
            'cpsid i',
            'ldr r0, [pc, #12] @ (0x80041a0)',
            'ldr r1, [pc, #12] @ (0x80041a4)',
            'dsb sy',
            'str r1, [r0, #0]',
            'b.n 0x800419c',   # b . (itself)
        ])
        page = rih.parking_page()
        self.assertEqual(struct.unpack_from('<2I', page, 0x1A0), (0xE000ED0C, 0x05FA0004))

    def test_cli(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'parking.bin')
            self.assertEqual(rih.main(['--parking-page', path]), 0)
            with open(path, 'rb') as f:
                self.assertEqual(f.read(), rih.parking_page())


# Test app: the vector table, the header instance and a little code, linked
# as an AX12 app with layout.ld. Exported symbols: the layout the tool assumes.
VECTORS_C = r'''
extern unsigned int _estack;
void Reset_Handler(void) { for (;;) {} }
/* kept by --gc-sections through the vector table; word-aligned and the last
   bytes of the .bin (.rodata after .text), so the .bin length is 1 mod 4 */
__attribute__((aligned(4))) const char filler[3001] = { 1 };
__attribute__((section(".isr_vector"), used))
const void* const vectors[100] = { &_estack, (const void*)Reset_Handler, filler };
'''

APP_LD = '''
INCLUDE layout.ld
ENTRY(Reset_Handler)
_estack = ORIGIN(RTIF_NOINIT);
SECTIONS
{
  .isr_vector : { KEEP(*(.isr_vector)) } > APP
  ASSERT(. <= ORIGIN(APP) + RT_IMAGE_HEADER_OFFSET, "vectors overlap the image header")
  .rt_image_header ORIGIN(APP) + %s : { KEEP(*(.rt_image_header)) } > APP
  .text : { *(.text*) *(.rodata*) } > APP
}
_layout_app_start = ORIGIN(APP);
_layout_app_end = ORIGIN(APP) + LENGTH(APP);
_layout_store_start = ORIGIN(RT_STORE);
_layout_store_end = ORIGIN(RT_STORE) + LENGTH(RT_STORE);
_layout_sram_end = ORIGIN(RTIF_NOINIT) + LENGTH(RTIF_NOINIT);
'''


def elf_symbol(elf, name):
    from elftools.elf.elffile import ELFFile
    with open(elf, 'rb') as f:
        return ELFFile(f).get_section_by_name('.symtab').get_symbol_by_name(name)[0]['st_value']


class LinkError(Exception):
    """The test app did not link; the message is the compiler/linker output."""


@unittest.skipUnless(GCC and OBJCOPY, 'arm-none-eabi-gcc/objcopy not found')
class ElfApp(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp)
        with open(os.path.join(self.tmp, 'vectors.c'), 'w') as f:
            f.write(VECTORS_C)

    def link(self, header_at='RT_IMAGE_HEADER_OFFSET', layout=None):
        """Link as rt_firmware_image() does: the CMake values as --defsym (layout.ld
        asserts them), or the given ones."""
        defsyms = ['-Wl,--defsym=%s=0x%x' % kv
                   for kv in sorted((layout or cmake_layout()).items())]
        ld = os.path.join(self.tmp, 'app.ld')
        with open(ld, 'w') as f:
            f.write(APP_LD % header_at)
        elf = os.path.join(self.tmp, 'app.elf')
        binary = os.path.join(self.tmp, 'app.bin')
        r = subprocess.run([GCC, '-mcpu=cortex-m4', '-mthumb', '-Os', '-nostdlib',
                            '-ffunction-sections', '-fdata-sections', '-I' + SRC,
                            os.path.join(self.tmp, 'vectors.c'),
                            os.path.join(SRC, 'rt_image_header.cpp'),
                            '-L' + AX12, '-T' + ld, '-Wl,--gc-sections', '-o', elf]
                           + defsyms, capture_output=True, text=True)
        if r.returncode:
            raise LinkError(r.stderr)   # the linker message in the test failure
        subprocess.run([OBJCOPY, '-O', 'binary', elf, binary], check=True)
        return elf, binary

    def build_id(self, value):
        path = os.path.join(self.tmp, 'id.h')
        write_build_id(value, path)
        return path

    def run_tool(self, *args):
        return subprocess.run([sys.executable, os.path.join(UTIL, 'rt_image_header.py')]
                              + list(args), capture_output=True, text=True)

    def test_stamp_and_check(self):
        elf, binary = self.link()
        with open(binary, 'rb') as f:
            raw = f.read()
        self.assertEqual(len(raw) % 4, 1)   # the .bin needs padding
        r = self.run_tool('--board-id', str(BOARD), '--build-id', self.build_id(BUILD),
                          elf, binary)
        self.assertEqual(r.returncode, 0, r.stderr)
        with open(binary, 'rb') as f:
            image = f.read()
        self.assertEqual(len(image), len(raw) + (-len(raw) % 4))
        magic, version, size, _, build, board, pad = header(image)
        self.assertEqual((magic, version, size, build, board, pad),
                         (rih.MAGIC, 1, len(image), BUILD, BOARD, 0))
        r = self.run_tool('--board-id', str(BOARD), '--check', binary)
        self.assertEqual(r.returncode, 0, r.stderr)
        r = self.run_tool('--board-id', str(BOARD + 1), '--check', binary)
        self.assertEqual(r.returncode, 1)
        self.assertIn('boardId', r.stderr)
        check = ('--board-id', str(BOARD), '--check', binary, '--build-id')
        self.assertEqual(self.run_tool(*check, self.build_id(BUILD)).returncode, 0)
        r = self.run_tool(*check, self.build_id(BUILD[::-1]))
        self.assertEqual(r.returncode, 1)
        self.assertIn('buildId', r.stderr)

    def test_no_build_id(self):
        elf, binary = self.link()
        r = self.run_tool('--board-id', str(BOARD), elf, binary)
        self.assertEqual(r.returncode, 0, r.stderr)
        with open(binary, 'rb') as f:
            self.assertEqual(header(f.read())[4], bytes(8))

    def test_header_elsewhere_refused(self):
        elf, binary = self.link('0x400')
        r = self.run_tool('--board-id', str(BOARD), elf, binary)
        self.assertEqual(r.returncode, 1)
        self.assertIn('rtImageHeader at 0x08004400', r.stderr)

    def test_board_id_zero_refused(self):
        elf, binary = self.link()
        r = self.run_tool('--board-id', '0', elf, binary)
        self.assertEqual(r.returncode, 2)

    def test_layout_assert(self):
        layout = cmake_layout()
        layout['AX12_FLASH_WRITE_END'] += 0x800
        with self.assertRaises(LinkError) as e:
            self.link(layout=layout)
        self.assertIn('layout.ld and CMakeLists.txt AX12_* values differ', str(e.exception))

    def test_layout_matches_tool_and_cmake(self):
        elf, _ = self.link()
        app_start = elf_symbol(elf, '_layout_app_start')
        store_start = elf_symbol(elf, '_layout_store_start')
        store_end = elf_symbol(elf, '_layout_store_end')
        self.assertEqual(app_start, rih.APP_START)
        self.assertEqual(elf_symbol(elf, '_layout_app_end'), rih.APP_START + rih.MAX_SIZE)
        self.assertEqual(elf_symbol(elf, '_layout_sram_end'), rih.PARKING_SP)
        self.assertEqual(elf_symbol(elf, 'rtImageHeader'), rih.APP_START + rih.HEADER_OFFSET)
        self.assertEqual(cmake_layout(), {
            'AX12_APP_START': app_start,
            'AX12_FLASH_WRITE_MIN': store_start,
            'AX12_FLASH_WRITE_END': store_end,
        })


if __name__ == '__main__':
    unittest.main()
