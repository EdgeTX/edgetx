#!/usr/bin/env python3
"""Tests of ui/rt_iap.cpp on the simulated MCU of boot_on_pty.py. The time is
simulated, too.
"""
import ctypes
import os
import random
import struct
import subprocess
import sys
import tempfile
import types
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)
import boot_on_pty as mcu    # noqa: E402
from boot_on_pty import AREA, PAGE, PARKING    # noqa: E402

SHIM = '''
#include "rt_iap.h"

extern "C" {
RtIap* iapNew() { return new RtIap; }
void iapDelete(RtIap* p) { delete p; }
void iapEnter(RtIap* p, const uint8_t* parking) { p->enter(parking); }
bool iapRead(RtIap* p, uint8_t* area) { return p->read(area); }
bool iapWrite(RtIap* p, const uint8_t* image, size_t size, bool clearRest)
{
  return p->write(image, size, clearRest);
}
bool iapStop(RtIap* p) { return p->stop(); }
int iapState(RtIap* p) { return p->state(); }
int iapPercent(RtIap* p) { return p->percent(); }
void iapRx(RtIap* p, const uint8_t* data, size_t len, uint32_t now)
{
  p->rx(data, len, now);
}
size_t iapTx(RtIap* p, uint8_t* data, uint32_t now)
{
  return p->tx(*(uint8_t(*)[RtIap::MAX_FRAME])data, now);
}
}
'''
STATES = ('IDLE', 'ENTERING', 'READY', 'READING', 'WRITING', 'NO_ANSWER',
          'WRITTEN', 'PARKED', 'FAILED')
RESULTS = STATES[5:]

BLOCK = 128
OLD = mcu.make_image(2 * PAGE + 700, b'\1' * 8)
NEW = mcu.make_image(3 * PAGE - 300, b'\2' * 8)
ORIGINAL = mcu.make_original(4 * PAGE + 52)


def load_library():
    with tempfile.TemporaryDirectory() as d:
        shim = os.path.join(d, 'shim.cpp')
        with open(shim, 'w') as f:
            f.write(SHIM)
        path = os.path.join(d, 'iap.so')
        ui = os.path.join(HERE, '../ui')
        subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O1',
                        '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC',
                        '-I' + ui, os.path.join(ui, 'rt_iap.cpp'), shim,
                        '-o', path], check=True)
        lib = ctypes.CDLL(path)
    p, size, now = ctypes.c_void_p, ctypes.c_size_t, ctypes.c_uint32
    lib.iapNew.restype = p
    lib.iapTx.restype = size
    for name, *args in (('Delete',), ('Enter', p), ('Read', p),
                        ('Write', p, size, ctypes.c_bool), ('Stop',),
                        ('State',), ('Percent',),
                        ('Rx', ctypes.c_char_p, size, now), ('Tx', p, now)):
        getattr(lib, 'iap' + name).argtypes = [p] + args
    for name in ('Read', 'Write', 'Stop'):
        getattr(lib, 'iap' + name).restype = ctypes.c_bool
    return lib


lib = load_library()


class Client:
    """RtIap"""

    def __init__(self):
        self.p = lib.iapNew()
        self.frame = ctypes.create_string_buffer(160)

    def __del__(self):
        lib.iapDelete(self.p)

    state = property(lambda self: STATES[lib.iapState(self.p)])
    percent = property(lambda self: lib.iapPercent(self.p))

    def enter(self):
        self.parking = ctypes.create_string_buffer(PARKING, PAGE)
        lib.iapEnter(self.p, self.parking)

    def write(self, image, clear_rest):
        self.image = ctypes.create_string_buffer(image, len(image))
        return lib.iapWrite(self.p, self.image, len(image), clear_rest)

    def read(self):
        self.area = ctypes.create_string_buffer(AREA)
        return lib.iapRead(self.p, self.area)

    def stop(self):
        return lib.iapStop(self.p)

    def rx(self, data, now):
        if data:
            lib.iapRx(self.p, data, len(data), now)

    def tx(self, now):
        size = lib.iapTx(self.p, self.frame, now)
        return self.frame.raw[:size]


class Killed(Exception):
    pass


class SomeRt:
    """An RT without a function. Sends nothing until a byte has come."""
    is_reset = False

    def __init__(self, bench, now):
        self.bench = bench
        self.parser = mcu.Parser()
        self.ui_until = now

    def step(self, data, now):
        for f in self.parser.feed(data):
            if (f.cmd == mcu.IAP and f.payload[:5] == b'\1\0\0\0\0' and
                    self.bench.mcu.stick > 750 and now > self.ui_until):
                self.is_reset = True
            elif (f.cmd == mcu.INFO and self.bench.answers_info and
                  now > self.ui_until):
                self.bench.infos += 1
                return mcu.build(mcu.INFO, mcu.info_record(0, b'TestRadio'))
        if self.parser.foreign:     # as bytes of the link
            self.parser.foreign = 0
            self.ui_until = now + 300
        return b'\0rtif\0' if data else b''


class Bench:
    """The app and the MCU"""
    answers_info = False        # the RT, as a new one does
    infos = 0                   # answers

    def __init__(self, program, image=NEW, clear_rest=False):
        self.now = 1000
        # The 32 bits of the client overflow soon
        self.offset = 2**32 - 20000
        self.image = image
        self.clear_rest = clear_rest
        self.mcu = mcu.Mcu(program, lambda now: SomeRt(self, now), self.now,
                           original=ORIGINAL)
        pages = image.ljust(PAGE, b'\xFF')
        self.mcu.page0s = [PARKING, pages[:PAGE]]
        self.sent = []          # payloads with a command before them
        self.states = []
        self.after = lambda number: None

    def clock(self):
        return int(self.now + self.offset) & 0xFFFFFFFF

    def exchange(self, client):
        """One look at the port. Returns the frame that was sent"""
        client.rx(self.mcu.step(b'', self.now), self.clock())
        frame = client.tx(self.clock())
        if frame:
            self.sent.append(frame[2:3] + frame[5:-1])
            out = self.mcu.step(frame, self.now)
            self.now += 5
            self.mcu.out.insert(0, (self.now, out))
            self.after(len(self.sent) - 1)
        else:
            self.now += 5 if self.mcu.out else 10
        if not self.states or client.state != self.states[-1]:
            self.states.append(client.state)
        return frame

    def install(self):
        """With a new client. Returns the result"""
        client = Client()
        client.enter()
        while client.state == 'ENTERING':
            self.exchange(client)
        if client.state == 'READY':
            assert client.write(self.image, self.clear_rest)
        while client.state not in RESULTS:
            assert client.state != 'READY', 'write() has not ended'
            self.exchange(client)
        self.client = client
        return client.state

    def wait(self, ms):
        """Nobody is at the port"""
        end = self.now + ms
        while self.now < end:
            self.mcu.step(b'', self.now)
            self.now += 10

    def stop_app(self, ms):
        """The bytes for it stay in the driver"""
        out = b''
        for _ in range(ms // 10):
            out += self.mcu.step(b'', self.now)
            self.now += 10
        self.mcu.out.insert(0, (self.now, out))

    def cut_supply(self):
        """Android needs 20 s to start"""
        self.mcu.cut_at = None
        self.mcu.out.clear()
        self.mcu.restart(self.now)
        self.wait(20000)


def is_data(payload):
    """WRITE with data"""
    return payload[0] == mcu.IAP and payload[1] == mcu.WRITE and \
        payload[6:8] != b'\0\0'


def offset_of(payload):
    return struct.unpack_from('<I', payload, 2)[0]


class IapTest(unittest.TestCase):
    def assert_new(self, bench):
        """The new program runs, complete"""
        bench.wait(7000)
        self.assertEqual(bench.mcu.wrong, [])
        self.assertEqual(bench.mcu.state, bench.kind)
        self.assertEqual(bytes(bench.mcu.flash[:len(bench.image)]),
                         bench.image)
        end = AREA if bench.clear_rest else \
            -(-len(bench.image) // PAGE) * PAGE
        self.assertEqual(bench.mcu.flash[len(bench.image):end].strip(b'\xFF'),
                         b'')

    def bench(self, program=OLD, image=NEW, clear_rest=False):
        bench = Bench(program, image, clear_rest)
        bench.kind = 'original' if image == ORIGINAL else 'rt'
        return bench

    def assert_installs(self, bench):
        self.assertEqual(bench.install(), 'WRITTEN')
        self.assert_new(bench)

    def frames_of_a_run(self):
        bench = self.bench()
        self.assertEqual(bench.install(), 'WRITTEN')
        return bench.sent

    # ---- Without faults

    def test_every_start(self):
        damaged = bytearray(OLD)
        damaged[PAGE + 5] ^= 1
        for name, program in (('RT', OLD), ('same RT', NEW),
                              ('original', ORIGINAL),
                              ('parked', PARKING + OLD[PAGE:])):
            for image, clear_rest in ((NEW, False), (ORIGINAL, True)):
                for is_torn in (False, True):
                    with self.subTest(name, to=len(image), torn=is_torn):
                        bench = self.bench(program, image, clear_rest)
                        if clear_rest:      # of a longer program before
                            size = len(program)
                            bench.mcu.flash[size:AREA] = bytes(AREA - size)
                        if is_torn:
                            at = mcu.INFO_RECORD
                            bench.mcu.flash[at:at + 50] = b'\xFF' * 50
                        self.assert_installs(bench)
                        self.assertEqual(bench.states, [
                            'ENTERING', 'READY', 'WRITING', 'WRITTEN'])
                        self.assertEqual(bench.client.percent, 100)
                        self.assertEqual(bench.mcu.pages.count(0), 2)

    @staticmethod
    def lose_page0(bench):
        """The first parking page gets lost, unseen"""
        is_done = False

        def fault(number, f):
            nonlocal is_done
            if is_done or f.payload[:7] != struct.pack('<BIH', 1, PAGE - BLOCK,
                                                       BLOCK):
                return ()
            is_done = True
            return (lambda now: bench.mcu.drop_buffer(),)
        return fault

    def test_bootloader_waits(self):
        """Silence drops the blocks of an earlier run, but only above an old
        program: it would end the only window above a damaged page 0"""
        half = PARKING[:PAGE // 2] + b'\xFF' * (PAGE // 2)
        for page0, is_old in ((OLD, True), (ORIGINAL, True), (PARKING, False),
                              (b'\xFF' * PAGE, False), (half, False)):
            for is_lost, is_silent in ((False, False), (True, False),
                                       (True, True)):
                bench = self.bench(page0 + OLD[len(page0):])
                bench.mcu.torn = page0[:PAGE]
                bench.mcu.window_ms = 10000     # as after power-on
                bench.mcu.restart(bench.now)
                bench.wait(600)
                self.assertEqual(bench.mcu.state, 'window')
                bench.mcu.starts.clear()
                bench.mcu.wrong.clear()

                if is_lost:
                    bench.mcu.fault = self.lose_page0(bench)
                if is_silent:       # no answer to the first 0x0D
                    lose = bench.mcu.fault
                    bench.mcu.fault = lambda number, f: (
                        ('silent',) if number == 1 else lose(number, f))
                with self.subTest(page0[:8], old=is_old, lost=is_lost,
                                  silent=is_silent):
                    # How often the old program starts in between
                    expected = is_old * (1 + is_lost)
                    start = bench.now
                    self.assertEqual(bench.install(), 'WRITTEN')
                    if not is_old:
                        self.assertLess(bench.now - start, 6000)
                    self.assertEqual(len(bench.mcu.starts), expected + 1)
                    self.assert_new(bench)

    def test_window_of_10_s(self):
        bench = self.bench(PARKING)
        bench.mcu.window_ms = 10000
        self.assert_installs(bench)

    def test_order(self):
        bench = self.bench()
        self.assert_installs(bench)
        pages = NEW.ljust(3 * PAGE, b'\xFF')
        expected = [(at, PARKING[at:at + BLOCK])
                    for at in range(0, PAGE, BLOCK)]
        expected += [(at, pages[at:at + BLOCK])
                     for at in range(PAGE, 3 * PAGE, BLOCK)]
        expected += [(0, PARKING[:BLOCK])]
        expected += [(at, pages[at:at + BLOCK]) for at in range(0, PAGE, BLOCK)]
        self.assertEqual([(offset_of(p), p[13:]) for p in bench.sent
                          if is_data(p)], expected)
        self.assertEqual(bench.mcu.pages, [0, PAGE, 2 * PAGE, 0])

    def test_image_of_any_size(self):
        for size in (1000, PAGE, PAGE + 1, 2 * PAGE, 2 * PAGE + 3, 0x10000,
                     0x10004, AREA):
            with self.subTest(size=size):
                self.assert_installs(self.bench(image=mcu.make_image(size)))

    # ---- Interruptions

    def test_killed_after_any_frame(self):
        for program in (OLD, NEW, ORIGINAL):
            number = 0
            while True:
                bench = self.bench(program)

                def after(n):
                    if n == number:
                        raise Killed
                bench.after = after
                try:
                    bench.install()
                    break
                except Killed:
                    pass
                with self.subTest(len(program), number=number):
                    bench.after = lambda n: None
                    bench.wait(20000)
                    self.assertNotEqual(bench.mcu.state, 'dead')
                    self.assertEqual(bench.mcu.wrong, [])
                    self.assert_installs(bench)
                number += 1
            self.assertGreater(number, 120)

    def test_killed_twice(self):
        """Blocks of the first run can still be in the buffer of the
        bootloader. They do harm if it has lost the parking page before."""
        chance = random.Random(1)
        count = len(self.frames_of_a_run())
        for program, is_lost in ((OLD, False), (OLD, True), (ORIGINAL, True)):
            for number in range(count):
                for ms in (100, 1000, 3000, 7000):
                    # The second one is also killed at a frame of its own. But
                    # a page below the old page 0 is found at any of its frames
                    second = number + 1 + chance.randrange(count)
                    bench = self.bench(program)
                    if is_lost:
                        bench.mcu.fault = self.lose_page0(bench)

                    def after(n):
                        if n in (number, second):
                            raise Killed
                    bench.after = after
                    with self.subTest(len(program), lost=is_lost, ms=ms,
                                      number=number, second=second):
                        for _ in range(2):
                            try:
                                bench.install()
                            except Killed:
                                pass
                            bench.wait(ms)
                        self.assertEqual(bench.mcu.wrong, [])
                        bench.after = lambda n: None
                        self.assert_installs(bench)

    def restart(self, bench, how):
        if how == 'window':
            bench.mcu.until = bench.now
            bench.mcu.tick(bench.now)
        elif how == 'reset':
            bench.mcu.restart(bench.now)
        else:       # from another program at the port
            bench.mcu.step(mcu.build(how, b'', mcu.APP, mcu.MCU), bench.now)

    def assert_result(self, bench, result):
        """It is true, and the next run installs"""
        if result == 'WRITTEN':
            self.assert_new(bench)
        elif result == 'PARKED':
            self.assertEqual(bench.mcu.flash[:PAGE], PARKING)
        elif result == 'NO_ANSWER':
            self.assertEqual(bench.mcu.pages, [])
        bench.wait(20000)
        self.assertEqual(bench.mcu.wrong, [])
        bench.mcu.fault = lambda number, frame: ()
        bench.after = lambda number: None
        self.assert_installs(bench)

    def test_restart_between_any_frames(self):
        for program in (OLD, NEW, ORIGINAL):
            for how in ('window', 'reset', 0x0A, 0x1A):
                for number in range(len(self.frames_of_a_run())):
                    bench = self.bench(program)

                    def after(n):
                        if n == number:
                            self.restart(bench, how)
                    bench.after = after
                    with self.subTest(len(program), how=how, number=number):
                        self.assert_result(bench, bench.install())

    def test_restart_in_the_second_pass(self):
        count = len(self.frames_of_a_run())
        for how in ('window', 'reset', 0x1A):
            for number in range(count - 12, 2 * count):
                bench = self.bench(NEW)
                bench.mcu.failing_checks = 1

                def after(n):
                    if n == number:
                        self.restart(bench, how)
                bench.after = after
                with self.subTest(how=how, number=number):
                    result = bench.install()
                    self.assert_result(bench, result)

    def test_stopped_after_any_frame(self):
        """Android stops the app for some time"""
        for program in (OLD, NEW, ORIGINAL):
            for ms in (300, 450, 1000, 6000, 20000):
                for number in range(len(self.frames_of_a_run())):
                    bench = self.bench(program)

                    def after(n):
                        if n == number:
                            bench.stop_app(ms)
                    bench.after = after
                    with self.subTest(len(program), ms=ms, number=number):
                        self.assert_result(bench, bench.install())

    def test_supply_cut_while_a_page_is_written(self):
        dead = set()
        for program in (OLD, ORIGINAL):
            for step in range(100):
                bench = self.bench(program)
                bench.mcu.cut_at = step
                try:
                    bench.install()
                    break
                except mcu.PowerCut:
                    pass
                with self.subTest(len(program), step=step):
                    bench.cut_supply()
                    self.assertEqual(bench.mcu.wrong, [])
                    if bench.mcu.state == 'dead':
                        dead.add(step)
                        self.assertEqual(bench.install(), 'NO_ANSWER')
                        self.assertEqual(bench.mcu.state, 'dead')
                    else:
                        self.assert_installs(bench)
            # 4 pages with 5 steps. Page 0 is broken in 3 of them
            self.assertEqual(step, 20)
        self.assertEqual(dead, {1, 2, 3, 16, 17, 18})

    def test_supply_cut_after_any_frame(self):
        for number in range(len(self.frames_of_a_run())):
            bench = self.bench()

            def after(n):
                if n == number:
                    raise Killed
            bench.after = after
            with self.subTest(number=number):
                with self.assertRaises(Killed):
                    bench.install()
                bench.cut_supply()
                self.assertEqual(bench.mcu.wrong, [])
                self.assertNotEqual(bench.mcu.state, 'dead')
                self.assert_installs(bench)

    # ---- Page 0 in one run of the bootloader

    def test_restart_behind_a_late_answer(self):
        """The bootloader is deaf for a shorter time than the real one: then
        block 1 is answered at once"""
        for page0 in (1, 2):    # the parking page, the real one
            bench = self.bench()
            count = 0

            def fault(number, f):
                nonlocal count
                payload = bytes([f.cmd]) + f.payload
                if not is_data(payload) or offset_of(payload):
                    return ()
                count += 1
                # In between is the block that makes it write the last page
                if count != (1 if page0 == 1 else 3):
                    return ()
                return 450, bench.mcu.restart
            bench.mcu.fault = fault
            bench.mcu.deaf_ms = 440
            self.assert_installs(bench)
            blocks = [offset_of(p) for p in bench.sent if is_data(p)]
            at = 0 if page0 == 1 else 3 * PAGE // BLOCK + 1
            self.assertEqual(blocks[at:at + 4], [0, BLOCK, 0, BLOCK])

    # ---- Answers

    def test_random_faults(self):
        results = set()
        for seed in range(400):
            chance = random.Random(seed)
            bench = self.bench(chance.choice((OLD, NEW, ORIGINAL)))
            rate = chance.choice((0.01, 0.05, 0.3))
            kinds = ('lost', 'refused', 'silent', 'garbled', 'double', 100,
                     450, 700)
            bench.mcu.fault = lambda number, f: (
                (chance.choice(kinds),) if chance.random() < rate else ())
            bench.mcu.failing_checks = chance.choice((0, 0, 1))
            with self.subTest(seed=seed):
                result = bench.install()
                results.add(result)
                self.assert_result(bench, result)
        self.assertIn('WRITTEN', results)

    def test_block_fails_always(self):
        for kind in ('lost', 'refused', 'silent', 'garbled'):
            for offset, result in ((3 * BLOCK, 'NO_ANSWER'), (PAGE, 'FAILED'),
                                   (PAGE + BLOCK, 'PARKED'),
                                   (2 * PAGE, 'PARKED')):
                bench = self.bench()
                bench.mcu.fault = lambda number, f: (
                    (kind,) if f.payload[:5] == struct.pack('<BI', 1, offset)
                    else ())
                with self.subTest(kind, offset=offset):
                    self.assertEqual(bench.install(), result)
                    self.assert_result(bench, result)

    def test_second_parking_fails_always(self):
        """Not NO_ANSWER: something has been written"""
        for program in (OLD, NEW):
            bench = self.bench(program)
            bench.mcu.failing_checks = 1
            bench.mcu.fault = lambda number, f: (
                ('refused',) if bench.mcu.refused and
                f.payload[:5] == struct.pack('<BI', 1, 3 * BLOCK) else ())
            self.assertEqual(bench.install(), 'FAILED')
            self.assert_result(bench, 'FAILED')

    def test_real_page_0_fails_always(self):
        bench = self.bench()

        def fault(number, f):
            is_real = f.payload[12:] == NEW[BLOCK:2 * BLOCK]
            return ('refused',) if is_real else ()
        bench.mcu.fault = fault
        self.assertEqual(bench.install(), 'PARKED')
        self.assertNotIn(mcu.END, [p[1] for p in bench.sent if len(p) > 1])
        self.assert_result(bench, 'PARKED')

    def damage(self, bench, times, damaged_page=PAGE):
        """The flash, whenever this page has been written"""
        write_page = bench.mcu.write_page

        def damaged():
            nonlocal times
            page = bench.mcu.page
            write_page()
            if page == damaged_page and times:
                times -= 1
                bench.mcu.flash[page + 300] ^= 1
                if not page:
                    bench.mcu.torn = bytes(bench.mcu.flash[:PAGE])
        bench.mcu.write_page = damaged

    def test_page_is_written_again(self):
        for times in (1, 3):
            bench = self.bench()
            self.damage(bench, times)
            self.assert_installs(bench)
            self.assertEqual(bench.mcu.pages.count(PAGE), 1 + times)
            self.assertEqual(bench.mcu.pages.count(0), 2 + times)
            self.assertEqual(bench.mcu.pages.count(2 * PAGE), 1)

    def test_more_pages_are_written_again(self):
        bench = self.bench()
        self.damage(bench, 3)
        self.damage(bench, 3, 2 * PAGE)
        self.assert_installs(bench)

    def test_parking_page_is_damaged(self):
        """No silence then, it would start what is left of the old program"""
        bench = self.bench()
        self.damage(bench, 1, 0)
        self.assert_installs(bench)

    def test_page_is_broken(self):
        for page in (PAGE, 2 * PAGE):
            bench = self.bench()
            self.damage(bench, 100, page)
            self.assertEqual(bench.install(), 'PARKED')
            self.assertEqual(bench.mcu.pages.count(page), 4)
            self.assertEqual(bench.mcu.flash[:PAGE], PARKING)
            self.assertEqual(bench.mcu.wrong, [])

    def test_read_back_differs(self):
        """Only the answer is wrong"""
        for times, result in ((1, 'WRITTEN'), (100, 'PARKED')):
            bench = self.bench()
            read = bench.mcu.read

            def damaged(p):
                nonlocal times
                answer = read(p)
                if times and p[1:5] == struct.pack('<I', PAGE + BLOCK):
                    times -= 1
                    data = bytes([answer[12] ^ 1]) + answer[13:]
                    return answer[:8] + bytes([mcu.crc8(data)]) + bytes(3) + \
                        data
                return answer
            bench.mcu.read = damaged
            self.assertEqual(bench.install(), result)
            bench.mcu.read = read
            self.assert_result(bench, result)

    # ---- The end

    def test_check_fails(self):
        for times, result, ends in ((1, 'WRITTEN', 2), (2, 'PARKED', 2)):
            for program in (OLD, NEW):
                bench = self.bench(program)
                bench.mcu.failing_checks = times
                self.assertEqual(bench.install(), result)
                self.assertEqual([p[1] for p in bench.sent
                                  if len(p) > 1].count(mcu.END), ends)
                self.assert_result(bench, result)

    def test_failed_check_is_heard_late(self):
        for faults in (3, 9):
            for ms in (0, 1000, 3000):
                bench = self.bench()
                bench.mcu.failing_checks = 1
                lost = 0

                def fault(number, f):
                    nonlocal lost
                    if f.cmd != mcu.INFO or not bench.mcu.refused or \
                            lost == faults:
                        return ()
                    if not lost:
                        bench.wait(ms)      # the app is stopped
                    lost += 1
                    return ('silent',)
                bench.mcu.fault = fault
                self.assert_installs(bench)
                self.assertEqual(bench.mcu.refused_starts, 0)

    def test_killed_after_a_failed_check(self):
        """The bootloader would start the refused image after 5 s"""
        end = next(i for i, p in enumerate(self.frames_of_a_run())
                   if p[1:2] == b'\xFF')
        for program in (OLD, NEW, ORIGINAL):
            for is_lost in (False, True):
                for number in range(end, end + 60):
                    for ms in (1000, 3000):
                        bench = self.bench(program)
                        bench.mcu.failing_checks = 1

                        def after(n):
                            if n == number:
                                raise Killed
                        bench.after = after
                        with self.subTest(len(program), lost=is_lost, ms=ms,
                                          number=number):
                            with self.assertRaises(Killed):
                                bench.install()
                            bench.after = lambda n: None
                            bench.wait(ms)
                            if is_lost:
                                bench.mcu.fault = self.lose_page0(bench)
                            self.assertEqual(bench.install(), 'WRITTEN')
                            self.assertEqual(bench.mcu.refused_starts, 0)
                            self.assert_new(bench)

    def test_parking_page_is_lost_after_a_failed_check(self):
        """Page 0 is as before, but silence would start the refused image"""
        for program in (OLD, NEW, ORIGINAL):
            bench = self.bench(program)
            bench.mcu.failing_checks = 1
            lose = self.lose_page0(bench)
            bench.mcu.fault = lambda number, f: (
                lose(number, f) if bench.mcu.refused else ())
            with self.subTest(len(program)):
                self.assert_installs(bench)
                self.assertEqual(bench.mcu.refused_starts, 0)

    def test_end_only_once(self):
        """A second one would reset the original firmware"""
        for fault in ('silent', 'garbled', 700):
            bench = self.bench(OLD, ORIGINAL)
            bench.mcu.fault = lambda number, f: (
                (fault,) if f.payload[:1] == b'\xFF' else ())
            self.assert_installs(bench)
            self.assertEqual(bench.mcu.starts, ['rt', 'original'])

    def test_end_lost(self):
        bench = self.bench()
        is_lost = False

        def fault(number, f):
            nonlocal is_lost
            if f.payload[:1] != b'\xFF' or is_lost:
                return ()
            is_lost = True
            return ('lost',)
        bench.mcu.fault = fault
        self.assert_installs(bench)
        self.assertTrue(is_lost)

    def test_rt_answers_with_date_0(self):
        """It is not taken for the bootloader, also right after END"""
        for name in ('', 'end_lost', 'answer_lost', 'check_fails'):
            for program in (OLD, NEW, ORIGINAL):
                bench = self.bench(program)
                bench.answers_info = True
                bench.mcu.failing_checks = int(name == 'check_fails')
                left = 1

                def fault(number, f):
                    nonlocal left
                    if f.payload[:1] != b'\xFF' or not left:
                        return ()
                    left -= 1
                    return {'end_lost': ('lost',),
                            'answer_lost': ('silent',)}.get(name, ())
                bench.mcu.fault = fault
                with self.subTest(name, size=len(program)):
                    self.assert_installs(bench)
                    self.assertGreater(bench.infos, 0)
                    self.assertEqual(bench.mcu.starts.count(None), 0)

    # ---- The start

    def test_bootloader_that_ignores_the_stick(self):
        """Another version: installation and way back. Our RT is the only
        program that wants the stick up"""
        for window_ms in (1000, 10000):
            for program, image, stick in ((ORIGINAL, NEW, 500),
                                          (PARKING + OLD[PAGE:], NEW, 500),
                                          (NEW, ORIGINAL, 4000)):
                for failing_checks in (0, 1):
                    bench = self.bench(program, image, image == ORIGINAL)
                    bench.mcu.date = 345678
                    bench.mcu.ignores_stick = True
                    bench.mcu.window_ms = window_ms
                    bench.mcu.failing_checks = failing_checks
                    bench.mcu.stick = stick
                    with self.subTest(len(program), window_ms=window_ms,
                                      failing_checks=failing_checks):
                        self.assert_installs(bench)
                        # A restart with the stick down
                        bench.mcu.stick = 500
                        bench.mcu.restart(bench.now)
                        bench.wait(600)
                        self.assertEqual(bench.mcu.state, 'window')
                        bench.wait(window_ms)
                        self.assertEqual(bench.mcu.state, bench.kind)

    def test_date_of_the_program(self):
        """The app is stopped until the original firmware answers. Its date is
        not that of the bootloader, which later refuses the image"""
        for number in range(4):
            bench = self.bench(ORIGINAL)
            bench.mcu.failing_checks = 2

            def after(n):
                if n == number:
                    bench.stop_app(7000)
            bench.after = after
            with self.subTest(number=number):
                self.assertEqual(bench.install(), 'PARKED')

    def test_no_answer_to_the_question_for_the_date(self):
        bench = self.bench()
        bench.mcu.fault = lambda number, f: (
            ('silent',) if f.cmd == mcu.INFO else ())
        self.assertEqual(bench.install(), 'NO_ANSWER')
        self.assertFalse(any(is_data(p) for p in bench.sent))

    def test_stick_down_then_up(self):
        for program in (OLD, ORIGINAL, PARKING + OLD[PAGE:]):
            bench = self.bench(program)
            bench.mcu.stick = 500
            self.assertEqual(bench.install(), 'NO_ANSWER')
            self.assertEqual(len(bench.sent), 20)
            self.assertEqual(bench.mcu.pages, [])
            bench.mcu.stick = 4000
            self.assert_installs(bench)

    # ---- Reading

    def ready(self, bench):
        client = Client()
        self.assertFalse(client.read())
        self.assertFalse(client.write(NEW, False))
        client.enter()
        while client.state == 'ENTERING':
            bench.exchange(client)
        self.assertEqual(client.state, 'READY')
        return client

    def test_waits_for_the_user(self):
        """And reads the program for a copy"""
        bench = self.bench(ORIGINAL)
        client = self.ready(bench)
        for _ in range(2):
            end = bench.now + 60000
            while bench.now < end:
                bench.exchange(client)
                self.assertEqual(bench.mcu.state, 'window')
            self.assertEqual(client.state, 'READY')
            self.assertTrue(client.read())
            self.assertFalse(client.write(NEW, False))
            while client.state == 'READING':
                bench.exchange(client)
            self.assertEqual(client.area.raw, bytes(bench.mcu.flash[:AREA]))
        self.assertTrue(client.stop())
        self.assertEqual(client.state, 'IDLE')
        self.assertFalse(bench.exchange(client))
        bench.wait(10000)
        self.assertEqual(bench.mcu.state, 'original')
        self.assertEqual(bench.mcu.pages, [])

    def test_reading_fails(self):
        bench = self.bench(ORIGINAL)
        client = self.ready(bench)
        client.read()
        bench.mcu.stick = 0
        bench.mcu.restart(bench.now)
        bench.mcu.deaf_ms = 10**6
        while client.state == 'READING':
            bench.exchange(client)
        self.assertEqual(client.state, 'NO_ANSWER')

    def test_cannot_stop_while_writing(self):
        bench = self.bench()
        client = self.ready(bench)
        self.assertTrue(client.write(NEW, False))
        for _ in range(100):
            bench.exchange(client)
            self.assertFalse(client.stop())
        self.assertEqual(client.state, 'WRITING')

    def test_nothing_outside_of_the_area(self):
        bench = self.bench()
        client = self.ready(bench)
        for size in (0, AREA + 1, 2 * AREA, 2**32 + 5):
            self.assertFalse(lib.iapWrite(client.p, NEW, size, True))
        self.assertEqual(client.state, 'READY')
        # the largest one, and back, are in test_image_of_any_size and
        # test_every_start; Mcu notes each request outside

    # ---- Frames

    def test_noise(self):
        """The rest of what the old program has sent"""
        bench = self.bench()
        step = bench.mcu.step
        noise = [b'\xA6', b'\xA7\x00\x01', b'\xA6\xFFabc', b'\xA6\x05\xA6\x06',
                 bytes(range(256))]
        count = 0

        def noisy(data, now):
            nonlocal count
            out = step(data, now)
            if out:
                count += 1
                if count % 20 == 1:     # each one can hide the next answer
                    out = noise[count // 20 % 5] + out
            return out
        bench.mcu.step = noisy
        self.assert_installs(bench)

    def test_echo(self):
        """Our own frames are not the answers"""
        bench = self.bench()
        step = bench.mcu.step
        bench.mcu.step = lambda data, now: data + step(data, now)
        self.assert_installs(bench)
        bench.mcu.step = lambda data, now: data
        self.assertEqual(bench.install(), 'NO_ANSWER')


def read_log(lines):
    """[(seconds, direction, Frame)] of a log. "xx": numbers of the unit, they
    become zeros"""
    for line in lines:
        at, direction, cmd, src, dst, *payload = line.split()
        text = payload[0] if payload else ''
        if text.startswith('('):    # "(13 bytes)": of no interest
            payload = bytes(int(text[1:]))
        else:
            payload = bytes.fromhex(text.replace('xx', '00'))
        yield float(at), direction, mcu.Frame(
            *(int(x, 16) for x in (cmd, src, dst)), payload)


EXCHANGE = '''
   0.0001 > c5 04 02 010000000000000000000000
   0.0012 < 10 02 04 (13 bytes)
   0.5016 > c5 04 02 010000000000000000000000
   0.6097 < c5 02 04 010000000000000000000000
   0.6098 > 0d 04 02
   0.6182 < 0d 02 04 26022300xxxxxxxxxxxxxxxx40e2010054657374526164696f2d424f4f54%s
   0.6184 > c5 04 02 800000000008000000000000
   0.6258 < c5 02 04 80000000000800000f0000000001020304050607
''' % (66 * '00')


class ExchangeTest(unittest.TestCase):
    def replay(self, lines, program):
        """What the app has sent, to the simulated MCU. The answers have to be
        the same. Returns the MCU 6 s later"""
        entries = list(read_log(lines))
        # A reset takes until shortly before the first frame that has got an
        # answer
        answer = next(at for at, way, f in entries
                      if way == '<' and f.cmd == mcu.IAP)
        asked = [at for at, way, f in entries if way == '>' and at < answer]
        around = types.SimpleNamespace(answers_info=False)
        device = mcu.Mcu(program, lambda now: SomeRt(around, now),
                         original=program)
        around.mcu = device
        device.deaf_ms = (asked[-1] - asked[0]) * 1000 - 1

        now = 0
        expected, simulated = [], []
        parser = mcu.Parser()

        def run(end):
            nonlocal now
            while now < end:
                now += 1
                simulated.extend(
                    f for f in parser.feed(device.step(b'', now))
                    if f.cmd in (mcu.INFO, mcu.IAP))
        for at, way, f in entries:
            run(at * 1000)
            if way == '>':
                device.step(mcu.build(f.cmd, f.payload, f.src, f.dst), now)
            elif f.cmd in (mcu.INFO, mcu.IAP):
                expected.append(f)
        run(now + 6000)

        # The answer to the last frame of a run that was stopped is missing
        self.assertIn(len(simulated) - len(expected), (0, 1))
        for a, b in zip(expected, simulated):
            if a.cmd == mcu.INFO:   # the rest is about the last installation
                a, b = ((x[:3], len(x.payload), x.payload[:4],
                         x.payload[12:0x30]) for x in (a, b))
            self.assertTrue(a == b)     # do not print the program
        self.assertEqual(device.wrong, [])
        return device

    def test_exchange(self):
        device = self.replay(EXCHANGE.strip().splitlines(),
                             bytes(range(256)) * 16)
        self.assertEqual(device.pages, [])


if __name__ == '__main__':
    unittest.main()
