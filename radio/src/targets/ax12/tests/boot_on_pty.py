#!/usr/bin/env python3
"""The RC MCU with its bootloader on the PC, for a UI with RT_SERIAL_PORT.

usage: boot_on_pty.py RT_HOST DEVICE [IMAGE]

RT_HOST   program rt-host, see rt_on_pty.py. It runs when an image with a valid
          header starts, so it should be from the same sources as the image.
DEVICE    name for the serial device, for RTIF_PORT of the UI
IMAGE     firmware.bin in the flash at the start, else something that sends as
          the original firmware does

Commands on stdin are those of rt_on_pty.py. The left stick is up with
"a 1 4000", as the bootloader wants it, and down at the start.
"""
import collections
import os
import struct
import sys
import time
import zlib

from rt_on_pty import Rt, serve

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '../../../../util'))
import rt_image_header as header    # noqa: E402

AREA = header.MAX_SIZE
PAGE = header.PAGE_SIZE
FLASH = 0x3C000             # from the start of the program area
INFO_RECORD = 0x3A800
INFO_SIZE = 96
PARKING = header.parking_page()

APP, MCU = 4, 2             # addresses
INFO, IAP = 0x0D, 0xC5
WRITE, READ, END = 0x01, 0x80, 0xFF
BOOTLOADER_DATE = 123456
ORIGINAL_DATE = 234567
STICK_UP = 650              # for the bootloader, our RT wants 750

Frame = collections.namedtuple('Frame', 'cmd src dst payload')


def crc8_step(crc):
    for _ in range(8):
        crc = crc >> 1 ^ (0x8C if crc & 1 else 0)
    return crc


CRC8_TABLE = [crc8_step(i) for i in range(256)]


def crc8(data):
    """CRC-8/MAXIM"""
    crc = 0
    for byte in data:
        crc = CRC8_TABLE[crc ^ byte]
    return crc


def build(cmd, payload, src=MCU, dst=APP):
    body = bytes([cmd, src, dst]) + payload
    size = len(body) + 3
    body = (bytes([0xA6, size]) if size < 256 else
            struct.pack('<BH', 0xA7, size + 1)) + body
    return body + bytes([crc8(body[1:])])


class Parser:
    def __init__(self):
        self.data = b''
        self.foreign = 0    # bytes that belong to no frame

    def feed(self, data):
        self.data += data
        frames = []
        while self.data:
            head = {0xA6: 2, 0xA7: 3}.get(self.data[0])
            if head:
                if len(self.data) < head:
                    break
                size = int.from_bytes(self.data[1:head], 'little')
                if head + 4 <= size <= 256:
                    if len(self.data) < size:
                        break
                    frame = self.data[:size]
                    if crc8(frame[1:-1]) == frame[-1]:
                        frames.append(Frame(*frame[head:head + 3],
                                            frame[head + 3:-1]))
                        self.data = self.data[size:]
                        continue
            self.data = self.data[1:]
            self.foreign += 1
        return frames


def make_image(size, build_id=b'\1' * 8):
    """An RT image with a valid header, but no program"""
    data = bytearray((i * 7 + i // 251 + build_id[0]) & 0xFF
                     for i in range(size))
    struct.pack_into('<II', data, 0, 0x20018000, header.APP_START + 0x301)
    struct.pack_into('<II', data, header.HEADER_OFFSET, header.MAGIC,
                     header.HDR_VERSION)
    return header.stamp(bytes(data), header.APP_START + header.HEADER_OFFSET,
                        header.HEADER_SIZE, 1, build_id)


def make_original(size=0x8000):
    data = bytearray((i * 5 + i // 253) & 0xFF for i in range(size))
    struct.pack_into('<II', data, 0, 0x20018000, header.APP_START + 0x101)
    return bytes(data)


def info_record(date, name, length=0, crcs=()):
    """The numbers of the unit are zeros"""
    record = struct.pack('<III', 0x230226, 0, 0) + struct.pack('<I', date)
    record += name.ljust(32, b'\0') + bytes(8) + struct.pack('<I', length)
    return (record + b''.join(struct.pack('<I', c) for c in crcs)).ljust(
        INFO_SIZE, b'\0')


class PowerCut(Exception):
    pass


class Original:
    """Sends as the original firmware does, and is reset by any 0xC5"""
    PERIOD_MS = 6.25
    PAYLOADS = (bytes(13), bytes(range(93)), bytes(13), bytes(2))

    def __init__(self, now):
        self.parser = Parser()
        self.next = now + 300   # its start
        self.count = 0
        self.is_reset = False

    def step(self, data, now):
        out = b''
        while self.next <= now:
            out += build(0x10, self.PAYLOADS[self.count % 4])
            self.count += 1
            self.next += self.PERIOD_MS
        for f in self.parser.feed(data):
            if f.dst != MCU:
                continue
            if f.cmd == INFO:
                out += build(INFO, info_record(ORIGINAL_DATE, b'TestRadio'))
            elif f.cmd == IAP:
                self.is_reset = True
        return out


class Mcu:
    """Flash, bootloader and what it starts. step() takes the bytes of the app
    and gives those for the app; the time is in ms.

    wrong lists what must never happen, whatever else goes wrong:
      - a program starts that is not complete
      - a page behind page 0 changes below the page 0 of a program
      - page 0 gets blocks of two different pages (of all but those in page0s)
      - a request for something outside of the program area
    A page 0 that is torn or erased is not in the list, but the MCU is dead then:
    it runs nothing until power-on, and later too, except in the window.
    """

    def __init__(self, program, start_rt, now=0, original=None):
        self.start_rt = start_rt    # function(now): program with step()
        self.original = original if original is not None else make_original()
        self.flash = bytearray(b'\xFF' * FLASH)
        self.flash[:len(program)] = program
        self.flash[INFO_RECORD:INFO_RECORD + INFO_SIZE] = info_record(
            BOOTLOADER_DATE, b'TestRadio')
        self.stick = 4000
        self.deaf_ms = 500          # at least, up to 1.5 s
        self.window_ms = 1000       # 10 s if a pin is high
        self.answer_ms = 5
        self.date = BOOTLOADER_DATE
        self.ignores_stick = False  # the first version of the bootloader does
        self.page0s = None          # all that an app may write
        self.failing_checks = 0     # so many ENDs fail
        self.cut_at = None          # number of the step in write_page()
        # function(number, frame): list of 'lost', 'refused', 'silent',
        # 'garbled', 'double', a delay in ms, or a function(now) that is called
        # after the frame
        self.fault = lambda number, frame: ()

        self.steps = 0              # in write_page()
        self.frames = []            # that the bootloader has got
        self.foreign = 0            # other bytes that it has got
        self.pages = []             # written into the flash
        self.wrong = []
        self.starts = []            # programs
        self.refused = None         # program that has failed the check of END
        self.refused_starts = 0     # the bootloader starts it all the same
        self.out = []               # (time, bytes) for the app
        self.torn = None            # page 0 after a loss of the supply
        self.restart(now)
        self.until = now            # no 0.5 s before the first program
        self.start_program(now)

    # ---- What runs

    def restart(self, now):
        """Any reset"""
        self.program = None
        self.state = 'deaf'
        self.until = now + self.deaf_ms
        self.drop_buffer()
        self.parser = Parser()
        self.name = b'TestRadio-BOOT'

    def drop_buffer(self):
        self.page = None            # offset
        self.buffer = None

    def kind(self):
        """Of the program in the flash, None: not complete"""
        if self.flash[:PAGE] == PARKING:
            return 'parking'
        size = struct.unpack_from('<I', self.flash, header.HEADER_OFFSET + 8)[0]
        try:
            header.check(bytes(self.flash[:min(size, AREA)]), 1)
            return 'rt'
        except header.HeaderError:
            pass
        if self.flash.startswith(self.original):
            return 'original'
        return None

    def start_program(self, now):
        self.drop_buffer()
        kind = self.kind()
        if kind == 'parking':
            self.restart(now)
            return
        self.starts.append(kind)
        self.refused_starts += self.flash[:AREA] == self.refused
        if kind:
            self.state = kind
            self.program = (self.start_rt if kind == 'rt' else Original)(now)
        else:
            self.state = 'dead'
            if self.flash[:PAGE] != self.torn:
                self.wrong.append('a program starts that is not complete')

    def tick(self, now):
        while self.state in ('deaf', 'window') and now >= self.until:
            if self.state == 'deaf' and (self.ignores_stick or
                                         self.stick >= STICK_UP):
                self.state = 'window'
                self.until += self.window_ms
            else:
                self.start_program(self.until)

    def step(self, data, now):
        self.tick(now)
        if self.program:
            self.out.append((now, self.program.step(data, now)))
            if self.program.is_reset:
                self.restart(now)
        elif self.state == 'window':
            for frame in self.parser.feed(data):
                if self.state != 'window':
                    break           # the rest is lost
                self.request(frame, now)
            self.foreign += self.parser.foreign
            self.parser.foreign = 0
        due = b''.join(d for at, d in self.out if at <= now)
        self.out = [(at, d) for at, d in self.out if at > now]
        return due

    # ---- Bootloader

    def request(self, f, now):
        if f.dst not in (MCU, 0):
            return
        if f.cmd in (0x0A, 0x1A):
            self.start_program(now)
            return
        if f.cmd not in (INFO, IAP):
            return
        number = len(self.frames)
        self.frames.append(f)
        faults = self.fault(number, f)
        if 'lost' in faults:
            return
        self.until = now + 5000
        if f.cmd == INFO:
            record = self.flash[INFO_RECORD:INFO_RECORD + INFO_SIZE]
            record[0x0C:0x10] = struct.pack('<I', self.date)
            if self.name:
                record[0x10:0x30] = self.name.ljust(32, b'\0')
            answer = bytes(record)
        elif f.payload[0] == READ:
            answer = self.read(f.payload)
        elif f.payload[0] == WRITE:
            answer = self.write(f.payload, 'refused' in faults)
        else:
            answer = f.payload[:42]
            self.write_page()
            self.name = None
        answer = build(f.cmd, answer)
        if 'garbled' in faults:
            answer = answer[:-1] + bytes([answer[-1] ^ 1])
        at = now + next((x for x in faults if isinstance(x, int)),
                        self.answer_ms)
        if 'silent' not in faults:
            self.out += [(at, answer)] * (2 if 'double' in faults else 1)
        if f.cmd == IAP and f.payload[0] == END:
            self.check(f.payload, now)
        for x in faults:
            if callable(x):
                x(now)

    def is_inside(self, offset, length):
        if offset + length <= AREA:
            return True
        self.wrong.append('request for 0x%x, %d bytes' % (offset, length))
        return False

    def read(self, p):
        offset, length = struct.unpack_from('<IH', p, 1)
        self.is_inside(offset, length)
        data = bytes(self.flash[offset:offset + length])
        return p[:8] + bytes([crc8(data)]) + bytes(3) + data

    def write(self, p, is_refused):
        offset, length = struct.unpack_from('<IH', p, 1)
        data = p[12:]
        if is_refused or len(data) != length or crc8(data) != p[8]:
            return p[:5] + bytes(7)
        if length and self.is_inside(offset, length):
            page = offset // PAGE * PAGE
            if page != self.page:
                self.write_page()
                self.page = page
                self.buffer = bytearray(self.flash[page:page + PAGE])
            at = offset - page
            self.buffer[at:at + length] = data
        return p[:12]

    def write_page(self):
        """The buffer into the flash"""
        if self.page is None:
            return
        page, data = self.page, bytes(self.buffer)
        self.drop_buffer()
        if not page and self.page0s and data not in self.page0s:
            self.wrong.append('page 0 is mixed')
        old = bytes(self.flash[page:page + PAGE])
        if (page and data != old and
                self.flash[:PAGE] not in (PARKING, self.torn)):
            self.wrong.append('page 0x%x while page 0 is not parked' % page)
        for content in (old, b'\xFF' * 256 + old[256:], b'\xFF' * PAGE,
                        data[:256] + b'\xFF' * (PAGE - 256), data):
            self.flash[page:page + PAGE] = content
            if self.steps == self.cut_at:
                if not page and content not in (old, data):
                    self.torn = content
                raise PowerCut
            self.steps += 1
        self.pages.append(page)

    def check(self, p, now):
        length = struct.unpack_from('<I', p, 2)[0]
        crcs = struct.unpack_from('<8I', p, 10)
        self.refused = bytes(self.flash[:AREA])
        if self.failing_checks:
            self.failing_checks -= 1
            return
        for i, crc in enumerate(crcs):
            part = self.flash[i * 0x10000:min((i + 1) * 0x10000, length)]
            if zlib.crc32(part) != crc:
                return
        self.refused = None
        self.flash[INFO_RECORD:INFO_RECORD + INFO_SIZE] = info_record(
            self.date, b'TestRadio', length, crcs)
        self.start_program(now)


class Board(Rt):
    """For serve(): Mcu with rt-host as the RT"""

    def __init__(self, rt_host, image):
        self.mcu = None
        self.image = image
        super().__init__(rt_host)

    def start(self):
        """Also for the command reset"""
        if self.mcu:
            self.mcu.restart(self.now())
        else:
            self.mcu = Mcu(self.image, self.start_rt, self.now())

    @staticmethod
    def now():
        return time.monotonic() * 1000

    def step(self, rx, idle):
        self.idle = idle
        self.mcu.stick = self.analogs[1]
        state = self.mcu.state
        out = self.mcu.step(rx, self.now())
        if self.mcu.state != state:
            print('MCU: ' + self.mcu.state, flush=True)
            self.has_ui = False
        for text in self.mcu.wrong:
            print('WRONG: ' + text, flush=True)
        self.mcu.wrong.clear()
        return out

    def start_rt(self, now):
        super().start()
        return RtHost(self)

    def run_rt(self, data):
        return super().step(data, self.idle)

    def ended(self, reason):
        self.mcu.program.is_reset = True


class RtHost:
    """The program that Mcu runs"""
    is_reset = False

    def __init__(self, board):
        self.board = board

    def step(self, data, now):
        return self.board.run_rt(data)


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    image = make_original()
    if len(sys.argv) == 4:
        with open(sys.argv[3], 'rb') as f:
            image = f.read()
    serve(Board(sys.argv[1], image), sys.argv[2])


if __name__ == '__main__':
    main()
