#!/usr/bin/env python3
"""Tests of ui/rt_serial_port.cpp on a pty, with a clock that the test moves.

usage: test_rt_serial_port.py    with RT_HOST in the environment also a test in
                                 real time with boot_on_pty.py and this rt-host

A pty has no TIOCGICOUNT, so the counters of a serial port come from the test.
Not as root: TIOCEXCL does not stop root.
"""
import ctypes
import errno
import os
import select
import struct
import subprocess
import sys
import tempfile
import termios
import time
import tty
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '../../..')    # radio/src
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)
import boot_on_pty as mcu       # noqa: E402
import test_rt_iap as iap       # noqa: E402

STUB = '''
#include <errno.h>
#include <linux/serial.h>
#include <stdarg.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <time.h>

#include "targets/ax12/ui/rt_serial_port.h"

extern "C" {
uint32_t nowMs;
int hasCounts, noExclusive;
serial_icounter_struct counts;
int __real_ioctl(int fd, unsigned long request, ...);

int __wrap_ioctl(int fd, unsigned long request, ...)
{
  va_list args;
  va_start(args, request);
  void* arg = va_arg(args, void*);
  va_end(args);
  if (request == TIOCGICOUNT && hasCounts) {
    *(serial_icounter_struct*)arg = counts;
    return 0;
  }
  if (request == TIOCEXCL && noExclusive) {
    errno = EPERM;
    return -1;
  }
  return __real_ioctl(fd, request, arg);
}

int __real_clock_gettime(clockid_t clock, timespec* t);

int __wrap_clock_gettime(clockid_t clock, timespec* t)
{
  if (clock != CLOCK_BOOTTIME) return __real_clock_gettime(clock, t);
  t->tv_sec = nowMs / 1000;
  t->tv_nsec = nowMs % 1000 * 1000000;
  return 0;
}

RtPortStatus status() { return rtPortStatus(); }
void enter(const uint8_t* parkingPage) { rtPortFlashEnter(parkingPage); }
bool readPage0(uint8_t* page) { return rtPortFlashPage0(page); }
bool readArea(uint8_t* area) { return rtPortFlashRead(area); }
bool writeFlash(const uint8_t* image, size_t size, bool clearRest)
{
  return rtPortFlashWrite(image, size, clearRest);
}
bool end() { return rtPortFlashEnd(); }
}

uint32_t time_get_ms() { return nowMs; }
'''


class Counts(ctypes.Structure):
    """struct serial_icounter_struct"""
    _fields_ = [(name, ctypes.c_int) for name in
                ('cts', 'dsr', 'rng', 'dcd', 'rx', 'tx', 'frame', 'overrun',
                 'parity', 'brk', 'buf_overrun')] + [
                     ('reserved', ctypes.c_int * 9)]


class Status(ctypes.Structure):
    """struct RtPortStatus"""
    _fields_ = [('mode', ctypes.c_uint8), ('error', ctypes.c_int),
                ('isSilent', ctypes.c_bool), ('flash', ctypes.c_uint8),
                ('percent', ctypes.c_uint8)]


LISTENING, LINK, ORIGINAL, FLASH = range(4)
ORIGINAL_FRAME = mcu.build(0x10, bytes(13))


@unittest.skipIf(os.geteuid() == 0, 'TIOCEXCL does not stop root')
class SerialPort(unittest.TestCase):
    def setUp(self):
        # A library of its own per test: the file has static data
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        stub = os.path.join(d.name, 'stub.cpp')
        with open(stub, 'w') as f:
            f.write(STUB)
        library = os.path.join(d.name, 'port.so')
        subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-Wall',
                        '-Wextra', '-Werror', '-shared', '-fPIC',
                        '-DNATIVE_THREADS', '-I' + SRC, '-Wl,--wrap=ioctl',
                        '-Wl,--wrap=clock_gettime',
                        os.path.join(HERE, '../ui/rt_serial_port.cpp'),
                        os.path.join(HERE, '../ui/rt_iap.cpp'), stub,
                        '-o', library], check=True)
        self.lib = ctypes.CDLL(library)
        self.open = self.lib._Z10rtPortOpenv
        self.close = self.lib._Z11rtPortClosev
        self.write = self.lib._Z11rtPortWritePKhm
        self.write.argtypes = ctypes.c_char_p, ctypes.c_size_t
        self.tx_idle = self.lib._Z12rtPortTxIdlev
        self.lib.status.restype = Status
        for name in ('readPage0', 'readArea', 'writeFlash', 'end'):
            getattr(self.lib, name).restype = ctypes.c_bool
        self.lib.writeFlash.argtypes = (ctypes.c_char_p, ctypes.c_size_t,
                                        ctypes.c_bool)
        self.tx_idle.restype = ctypes.c_bool
        self.now = ctypes.c_uint32.in_dll(self.lib, 'nowMs')
        self.counts = Counts.in_dll(self.lib, 'counts')

        self.master, slave = os.openpty()
        self.addCleanup(os.close, self.master)
        self.addCleanup(os.close, slave)
        self.slave = slave
        tty.setraw(slave)
        self.device = os.ttyname(slave)
        os.environ['RTIF_PORT'] = self.device
        self.addCleanup(self.close)

        # The file logs to stderr
        self.log = tempfile.TemporaryFile()
        self.addCleanup(self.log.close)
        real_stderr = os.dup(2)
        self.addCleanup(os.close, real_stderr)
        self.addCleanup(os.dup2, real_stderr, 2)
        os.dup2(self.log.fileno(), 2)

    def set(self, name, value):
        ctypes.c_int.in_dll(self.lib, name).value = value

    def read(self):
        data = ctypes.create_string_buffer(64)
        read = self.lib._Z10rtPortReadPhm
        read.argtypes = ctypes.c_char_p, ctypes.c_size_t
        read.restype = ctypes.c_size_t
        size = read(data, len(data))
        return data.raw[:size]

    def start(self):
        """To the mode LINK"""
        self.open()
        self.now.value += 1000
        self.assertEqual(self.read(), b'')
        self.assertEqual(self.lib.status().mode, LINK)

    def minutes(self, count):
        """The link thread reads all the time"""
        for _ in range(count * 60):
            self.now.value += 1000
            self.read()

    def lines(self):
        self.log.seek(0)
        lines = self.log.read().decode().splitlines()
        self.log.seek(0)
        self.log.truncate()
        return lines

    def second_open(self):
        try:
            os.close(os.open(self.device, os.O_RDWR | os.O_NOCTTY))
        except OSError as e:
            return e.errno
        return 0

    def test_only_one_program(self):
        self.assertEqual(self.second_open(), 0)
        self.open()
        self.assertEqual(self.second_open(), errno.EBUSY)
        self.close()
        self.assertEqual(self.second_open(), 0)
        self.open()     # again by the same program
        self.assertEqual(self.lines(), ['rt_port: open(%s): ok' % self.device] * 2)

    def test_port_is_used_without_tiocexcl(self):
        self.set('noExclusive', 1)
        self.start()
        self.assertEqual(self.lines()[1:], ['rt_port: TIOCEXCL: ' +
                                            os.strerror(errno.EPERM)])
        os.write(self.master, b'to the UI')
        self.assertEqual(self.read(), b'to the UI')
        self.write(b'to the RT', 9)
        self.assertEqual(os.read(self.master, 64), b'to the RT')

    def test_device_without_counts(self):
        self.open()
        self.minutes(5)
        self.close()
        self.open()
        self.minutes(5)
        lines = [x for x in self.lines() if 'open(' not in x]
        self.assertEqual(len(lines), 1, lines)
        self.assertIn('TIOCGICOUNT', lines[0])

    def test_counts(self):
        self.set('hasCounts', 1)
        self.open()
        self.lines()
        self.counts.rx = 1000
        self.now.value += 59999
        self.read()
        self.assertEqual(self.lines(), [])
        self.now.value += 1
        self.read()
        self.assertEqual(self.lines(), [
            'rt_port: received 1000 bytes, errors: overrun 0, frame 0, '
            'parity 0, buffer 0'])
        self.counts.rx = -2     # the driver counts on after 2^31
        self.minutes(3)
        self.assertEqual(self.lines(), [])
        for name, word in (('overrun', 'overrun'), ('frame', 'frame'),
                           ('parity', 'parity'), ('buf_overrun', 'buffer')):
            setattr(self.counts, name, 7)
            self.minutes(3)
            lines = self.lines()
            self.assertEqual(len(lines), 1, lines)
            self.assertIn('received 4294967294 bytes', lines[0])
            self.assertRegex(lines[0], r'\b%s 7\b' % word)
            setattr(self.counts, name, 0)
            self.minutes(1)
            self.lines()


    # ---- Settings

    def test_no_flow_control(self):
        settings = termios.tcgetattr(self.slave)
        settings[0] = termios.IXON | termios.IXOFF | termios.IXANY | \
            termios.ICRNL | termios.INLCR | termios.IGNBRK
        termios.tcsetattr(self.slave, termios.TCSANOW, settings)
        self.open()
        settings = termios.tcgetattr(self.slave)
        self.assertEqual(settings[0], 0)
        self.assertEqual(settings[4:6], [termios.B921600] * 2)

    # ---- Which program sends?

    def hear(self, data):
        """All of it at once, as the link thread does it"""
        os.write(self.master, data)
        self.assertTrue(select.select([self.slave], [], [], 5)[0])
        got = b''
        while (self.mode() != ORIGINAL and
               select.select([self.slave], [], [], 0.02)[0]):
            got += self.read()
        return got

    def mode(self):
        return self.lib.status().mode

    def assert_nothing_sent(self):
        self.assertFalse(select.select([self.master], [], [], 0.02)[0])

    def test_silence_is_the_link(self):
        self.open()
        self.assertEqual(self.mode(), LISTENING)
        self.write(b'hello', 5)
        self.now.value += 999
        self.read()
        self.assertEqual(self.mode(), LISTENING)
        self.assertFalse(self.tx_idle())
        self.assert_nothing_sent()
        self.now.value += 1
        self.read()
        self.assertEqual(self.mode(), LINK)
        self.assertTrue(self.tx_idle())
        self.write(b'hello', 5)
        self.assertEqual(os.read(self.master, 64), b'hello')

    def test_other_bytes_are_the_link(self):
        self.open()
        for data in (b'\0link\0' * 9, ORIGINAL_FRAME * 2,
                     mcu.build(0x10, b'', 4, 2) * 9,
                     mcu.build(0x10, b'', 2, 0) * 9,
                     # the bootloader or our RT, that an earlier run has asked
                     mcu.build(mcu.INFO, bytes(96)) * 9,
                     mcu.build(mcu.IAP, bytes(12)) * 9):
            self.assertEqual(self.hear(data), b'')
            self.assertEqual(self.mode(), LISTENING)
        for _ in range(2):
            self.now.value += 500
            self.hear(b'x')
        self.assertEqual(self.mode(), LINK)
        # Nothing is taken for the original firmware until there is silence
        self.now.value += 500
        self.assertEqual(self.hear(ORIGINAL_FRAME * 3), ORIGINAL_FRAME * 3)
        self.assertEqual(self.mode(), LINK)

    def assert_original(self):
        self.assertEqual(self.mode(), ORIGINAL)
        self.assertEqual(self.second_open(), 0)     # for the original app
        self.assertFalse(self.tx_idle())
        self.write(b'hello', 5)
        self.minutes(1)
        self.assertEqual(self.second_open(), 0)
        self.assertFalse(self.lib.status().isSilent)
        self.assert_nothing_sent()

    def test_original_firmware(self):
        self.open()
        self.hear(b'rest\xA6\x20' + bytes(40) + ORIGINAL_FRAME * 3)
        self.assert_original()

    def test_original_firmware_starts_later(self):
        self.start()
        self.now.value += 8000
        self.hear(ORIGINAL_FRAME)
        self.now.value += 900
        self.hear(ORIGINAL_FRAME * 2)
        self.assert_original()

    def test_three_frames_in_a_long_time(self):
        self.start()
        for _ in range(9):
            self.now.value += 600
            self.hear(ORIGINAL_FRAME)
        self.assertEqual(self.mode(), LINK)

    def test_no_answer(self):
        self.start()
        self.hear(b'x')
        self.now.value += 14999
        self.assertFalse(self.lib.status().isSilent)
        self.now.value += 1
        self.assertTrue(self.lib.status().isSilent)
        self.hear(b'x')
        self.assertFalse(self.lib.status().isSilent)

    def test_port_cannot_be_opened(self):
        os.environ['RTIF_PORT'] = '/nowhere'
        self.start()
        self.assertEqual(self.lib.status().error, errno.ENOENT)
        os.environ['RTIF_PORT'] = self.device
        self.now.value += 100
        self.read()
        self.assertEqual(self.lib.status().error, 0)

    # ---- Installation

    def run_until(self, bench, condition, ms=120000):
        """The link says hello whenever it may"""
        os.set_blocking(self.master, False)
        end = self.now.value + ms
        while not condition():
            self.assertLess(self.now.value, end)
            self.read()
            if self.tx_idle():
                self.write(b'\0hello\0', 7)
            data = b''
            while select.select([self.master], [], [], 0.0002)[0]:
                data += os.read(self.master, 4096)
            self.now.value += 5
            if out := bench.mcu.step(data, self.now.value):
                try:
                    os.write(self.master, out)
                except BlockingIOError:
                    pass    # nobody reads

    def flash_state(self):
        return iap.STATES[self.lib.status().flash]

    def make_bench(self, program, image, clear_rest=False):
        bench = iap.Bench(program, image, clear_rest)
        bench.mcu = mcu.Mcu(program, lambda now: iap.SomeRt(bench, now),
                            self.now.value, original=iap.ORIGINAL)
        return bench

    def install(self, bench):
        self.lib.enter(mcu.PARKING)
        self.assertEqual(self.mode(), FLASH)
        self.run_until(bench, lambda: self.flash_state() == 'READY')
        page = ctypes.create_string_buffer(iap.PAGE)
        self.assertTrue(self.lib.readPage0(page))
        self.assertEqual(page.raw, bench.mcu.flash[:iap.PAGE])
        self.image = bench.image
        self.assertTrue(self.lib.writeFlash(self.image, len(self.image),
                                            bench.clear_rest))
        self.assertFalse(self.lib.end())
        self.assertFalse(self.lib.readPage0(page))
        self.run_until(bench, lambda: self.flash_state() != 'WRITING')
        self.assertEqual(self.flash_state(), 'WRITTEN')

    def wait(self, bench, ms):
        end = self.now.value + ms
        self.run_until(bench, lambda: self.now.value >= end)

    def test_update(self):
        for program, start in ((iap.OLD, LINK), (iap.ORIGINAL, ORIGINAL)):
            self.now.value = 1000
            bench = self.make_bench(program, iap.NEW)
            self.open()
            self.run_until(bench, lambda: self.mode() == start)
            self.wait(bench, 2000)
            self.assertEqual(self.mode(), start)
            if start == ORIGINAL:
                self.assertEqual(bench.mcu.program.parser.foreign, 0)
            self.install(bench)
            self.assertEqual(bench.mcu.state, 'rt')
            # Nothing is sent before the user has moved the stick down
            self.wait(bench, 5000)
            rt = bench.mcu.program
            self.assertLess(rt.ui_until, self.now.value - 4000)
            self.assertEqual(self.mode(), FLASH)
            self.assertEqual(bench.mcu.foreign, 0)
            self.assertTrue(self.lib.end())
            self.assertEqual(self.mode(), LISTENING)
            self.run_until(bench, lambda: self.mode() == LINK)
            self.wait(bench, 1000)
            self.assertGreater(rt.ui_until, self.now.value)
            self.assertIs(bench.mcu.program, rt)
            self.assertEqual(bench.mcu.wrong, [])
            self.close()

    def test_way_back(self):
        bench = self.make_bench(iap.OLD, iap.ORIGINAL, True)
        self.open()
        self.run_until(bench, lambda: self.mode() == LINK)
        self.install(bench)
        self.run_until(bench, lambda: self.mode() == ORIGINAL)
        self.wait(bench, 20000)
        self.assertEqual(bench.mcu.state, 'original')
        self.assertEqual(bench.mcu.program.parser.foreign, 0)
        self.assertEqual(bench.mcu.foreign, 0)
        self.assertEqual(bench.mcu.wrong, [])

    def test_cancelled(self):
        for program, end in ((iap.OLD, LINK), (iap.ORIGINAL, ORIGINAL)):
            for stick in (0, 4000):
                self.now.value = 1000
                bench = self.make_bench(program, iap.NEW)
                bench.mcu.stick = stick
                self.open()
                self.run_until(bench, lambda: self.mode() == end)
                self.lib.enter(mcu.PARKING)
                self.run_until(bench, lambda: self.flash_state() ==
                               ('READY' if stick else 'NO_ANSWER'))
                self.lib.enter(mcu.PARKING)     # another try
                self.run_until(bench, lambda: self.flash_state() ==
                               ('READY' if stick else 'NO_ANSWER'))
                if stick and end == ORIGINAL:       # a copy
                    area = ctypes.create_string_buffer(iap.AREA)
                    self.assertTrue(self.lib.readArea(area))
                    self.run_until(bench,
                                   lambda: self.flash_state() == 'READY')
                    self.assertEqual(area.raw, bench.mcu.flash[:iap.AREA])
                self.assertTrue(self.lib.end())
                self.wait(bench, 9000)
                self.assertEqual(self.mode(), end)
                self.assertEqual(bench.mcu.state,
                                 'rt' if end == LINK else 'original')
                if end == ORIGINAL:
                    self.assertEqual(bench.mcu.program.parser.foreign, 0)
                self.assertEqual(bench.mcu.pages, [])
                self.close()

    def test_original_firmware_starts_after_cancel(self):
        """The bootloader waits at the start of the app, so that the original
        firmware is not heard. The last answer still comes after the end."""
        bench = self.make_bench(iap.ORIGINAL, iap.NEW)
        bench.mcu.window_ms = 10000
        bench.mcu.restart(self.now.value)
        self.open()
        self.run_until(bench, lambda: self.mode() == LINK)
        self.lib.enter(mcu.PARKING)
        self.run_until(bench, lambda: self.flash_state() == 'READY')
        self.assertEqual(bench.mcu.state, 'window')
        area = ctypes.create_string_buffer(iap.AREA)
        self.assertTrue(self.lib.readArea(area))
        self.run_until(bench, lambda: bench.mcu.out)
        self.assertTrue(self.lib.end())
        self.wait(bench, 9000)
        self.assertEqual(bench.mcu.state, 'original')
        self.assertEqual(self.mode(), ORIGINAL)
        self.assertEqual(self.second_open(), 0)

    def test_failed_from_the_original_firmware(self):
        """Page 0 may be the parking page: the app has to say that the MCU does
        not answer"""
        bench = self.make_bench(iap.ORIGINAL, iap.NEW)
        self.open()
        self.run_until(bench, lambda: self.mode() == ORIGINAL)
        self.lib.enter(mcu.PARKING)
        self.run_until(bench, lambda: self.flash_state() == 'READY')
        bench.mcu.fault = lambda number, f: (
            ('silent',) if bench.mcu.pages and f.payload[:1] == b'\x80'
            else ())
        self.assertTrue(self.lib.writeFlash(iap.NEW, len(iap.NEW), False))
        self.run_until(bench, lambda: self.flash_state() != 'WRITING')
        self.assertEqual(self.flash_state(), 'FAILED')
        self.assertEqual(bench.mcu.flash[:iap.PAGE], mcu.PARKING)
        self.assertTrue(self.lib.end())
        self.wait(bench, 17000)
        self.assertEqual(self.mode(), LINK)
        self.assertTrue(self.lib.status().isSilent)

    def test_link_thread_starts_again(self):
        bench = self.make_bench(iap.OLD, iap.NEW)
        self.open()
        self.run_until(bench, lambda: self.mode() == LINK)
        self.lib.enter(mcu.PARKING)
        self.run_until(bench, lambda: self.flash_state() == 'READY')
        self.assertTrue(self.lib.writeFlash(iap.NEW, len(iap.NEW), False))
        self.wait(bench, 200)
        self.lib.enter(mcu.PARKING)     # not now
        self.assertEqual(self.flash_state(), 'WRITING')
        self.close()
        self.open()
        self.assertEqual(self.flash_state(), 'IDLE')
        self.run_until(bench, lambda: self.mode() == LINK)
        self.install(bench)

    def test_rt_is_reset_with_the_stick_up(self):
        """The link says hello also to the bootloader, but asks nothing, so
        that the RT starts after 0.5 s and the shortest wait"""
        bench = self.make_bench(iap.OLD, iap.NEW)
        self.open()
        self.run_until(bench, lambda: self.mode() == LINK)
        bench.mcu.restart(self.now.value)
        self.wait(bench, 1400)
        self.assertEqual(bench.mcu.state, 'window')
        self.assertGreater(bench.mcu.foreign, 0)
        self.wait(bench, 200)
        self.assertEqual(bench.mcu.state, 'rt')
        self.assertEqual(bench.mcu.frames, [])

    @unittest.skipUnless('RT_HOST' in os.environ, 'needs RT_HOST')
    def test_in_real_time(self):
        with tempfile.TemporaryDirectory() as d:
            device = os.path.join(d, 'tty')
            program = subprocess.Popen(
                [sys.executable, os.path.join(HERE, 'boot_on_pty.py'),
                 os.environ['RT_HOST'], device], stdin=subprocess.PIPE,
                stdout=subprocess.PIPE, text=True)
            self.addCleanup(program.wait)
            self.addCleanup(program.stdout.close)
            self.addCleanup(program.kill)
            self.addCleanup(program.stdin.close)
            print('a 1 4000', file=program.stdin, flush=True)
            while not os.path.islink(device):
                time.sleep(0.01)
            os.environ['RTIF_PORT'] = device
            start = time.monotonic()

            def run_until(condition, seconds=60):
                end = time.monotonic() + seconds
                got = b''
                while not condition():
                    self.assertLess(time.monotonic(), end)
                    self.now.value = int((time.monotonic() - start) * 1000)
                    got += self.read()
                    if self.tx_idle():
                        self.write(b'\0hello\0', 7)
                    time.sleep(0.001)
                return got

            self.open()
            run_until(lambda: self.mode() == ORIGINAL)
            for _ in range(2):      # the second time from the RT
                self.lib.enter(mcu.PARKING)
                run_until(lambda: self.flash_state() == 'READY')
                self.assertTrue(self.lib.writeFlash(iap.NEW, len(iap.NEW),
                                                    False))
                run_until(lambda: self.flash_state() != 'WRITING')
                self.assertEqual(self.flash_state(), 'WRITTEN')
                self.assertTrue(self.lib.end())
                run_until(lambda: self.mode() == LINK)
                soon = time.monotonic() + 3
                self.assertTrue(run_until(lambda: time.monotonic() > soon))
            program.stdin.close()
            lines = program.stdout.read().splitlines()
        self.assertEqual([x for x in lines if x.startswith('WRONG')], [])
        self.assertEqual([x for x in lines if x.startswith('MCU')],
                         ['MCU: deaf', 'MCU: window', 'MCU: rt'] * 2)

    @unittest.skipUnless('RT_HOST' in os.environ, 'needs RT_HOST')
    def test_way_of_the_original_app(self):
        """It sends requests to our RT, then its firmware"""
        with tempfile.TemporaryDirectory() as d:
            device = os.path.join(d, 'tty')
            image = os.path.join(d, 'image')
            with open(image, 'wb') as f:
                f.write(iap.NEW)
            program = subprocess.Popen(
                [sys.executable, os.path.join(HERE, 'boot_on_pty.py'),
                 os.environ['RT_HOST'], device, image], stdin=subprocess.PIPE,
                stdout=subprocess.PIPE, text=True)
            self.addCleanup(program.wait)
            self.addCleanup(program.stdout.close)
            self.addCleanup(program.kill)
            self.addCleanup(program.stdin.close)
            print('a 1 4000', file=program.stdin, flush=True)
            while not os.path.islink(device):
                time.sleep(0.01)
            port = os.open(device, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
            self.addCleanup(os.close, port)
            tty.setraw(port)
            parser = mcu.Parser()

            def ask(cmd, payload):
                """The app repeats a request that gets no answer"""
                for _ in range(20):
                    os.write(port, mcu.build(cmd, payload, mcu.APP, mcu.MCU))
                    end = time.monotonic() + 0.5
                    while time.monotonic() < end:
                        try:
                            data = os.read(port, 4096)
                        except BlockingIOError:
                            data = b''
                        for f in parser.feed(data):
                            if f[:3] == (cmd, mcu.MCU, mcu.APP):
                                return f.payload
                        time.sleep(0.001)
                self.fail('no answer to %02x' % cmd)

            record = ask(mcu.INFO, bytes(12))
            self.assertEqual(len(record), mcu.INFO_SIZE)
            self.assertEqual(record[:4], b'\x26\x02\x23\0')
            self.assertEqual(record[12:16], bytes(4))
            for kind, total in ((6, 844), (4, 503)):
                for offset in range(0, total, 200):
                    p = ask(0x10, struct.pack('<BBHHH', 2, kind, 0, offset, 0))
                    self.assertEqual(len(p), 208)
                    self.assertEqual(
                        struct.unpack_from('<BBHHH', p),
                        (2, kind, total, offset, min(200, total - offset)))
            # The first block again and again, until the bootloader has it
            block = bytes(128)
            write = struct.pack('<BIHBB3x', 1, 0, 128, 0, mcu.crc8(block))
            self.assertEqual(ask(mcu.IAP, write + block), write)
            program.stdin.close()
            lines = program.stdout.read().splitlines()
        self.assertEqual([x for x in lines if x.startswith('WRONG')], [])
        self.assertEqual([x for x in lines if x.startswith('MCU')][:2],
                         ['MCU: deaf', 'MCU: window'])


if __name__ == '__main__':
    unittest.main()
