#!/usr/bin/env python3
"""Calibration from start to end: the whole UI in real time against the RT.

The environment is that of test_rt_update.py, without RT_HOST_OTHER. The RT
reads raw values that this test sets, and its ST_INPUTS are read from the link.
"""
import os
import re
import shutil
import sys
import time
import unittest

import boot_on_pty as bootloader
import test_rt_update as update
from test_rt_update import DOWN

MIDDLE, TRAVEL = 'CENTER AXIS/SLIDERS', 'MOVE AXIS/POTS'
DONE = 'Calibration completed'
NEXT, EXIT = 'Next', 'RTN'
ST_INPUTS = 0x11
HEADER = 4
NAMES = ('LH', 'LV', 'RV', 'RH', 'P1', 'P2')
OLD_MID, OLD_SPAN = 1023, 900
# Raw: low end, middle, high end. S1 has a detent beside the middle of its way.
# S2 has none, its middle comes from the ends
WAYS = [(610, 2094, 3466), (524, 2074, 3630), (460, 2040, 3702),
        (330, 1960, 3512), (160, 2210, 3980), (90, 1990, 3890)]


def uncobs(data):
    out = b''
    while data:
        n = data[0]
        out += data[1:n] + b'\0'
        data = data[n:]
    return out[:-1]


class InputsBoard(update.TwoBuilds):
    """Prints the calibrated values of ST_INPUTS when they change"""
    received = b''
    inputs = None

    def step(self, rx, idle):
        out = super().step(rx, idle)
        if self.mcu.state != 'rt':
            return out
        *frames, self.received = (self.received + out).split(b'\0')
        for frame in frames:
            message = uncobs(frame)
            if message[3:4] != bytes([ST_INPUTS]):
                continue
            count = message[HEADER]
            values = [int.from_bytes(message[i + 2:i + 4], 'little', signed=True)
                      for i in range(HEADER + 1, HEADER + 1 + 4 * count, 4)]
            if values != self.inputs:
                self.inputs = values
                print('inputs', *values, flush=True)
        return out


@unittest.skipUnless('UI_CONSOLE' in os.environ, 'needs UI_CONSOLE')
class Calibration(update.UiConsole):
    def write_settings(self, model='', checklist=False):
        super().write_settings(model, checklist)
        self.radio_yml = os.path.join(self.dir, 'sd/RADIO/radio.yml')
        with open(self.radio_yml) as f:
            text = f.read()
        text = re.sub('mid: .*', 'mid: %d' % OLD_MID, text)
        text = re.sub('span(Neg|Pos): .*', r'span\1: %d' % OLD_SPAN, text)
        with open(self.radio_yml, 'w') as f:
            f.write(text + 'potsConfig:\n   P1:\n      type: with_detent\n'
                    '   P2:\n      type: without_detent\n')

    # ---- What the user does

    def touch(self, text):
        """Again if nothing changes: the UI of a busy PC can miss a touch"""
        for _ in range(3):
            before = self.shown()
            super().touch(text)
            for _ in range(20):
                if self.shown() != before:
                    return
                time.sleep(0.1)
        self.fail('"%s" does nothing' % text)

    def move(self, places):
        """places: index of WAYS, or raw values"""
        for i, place in enumerate(places):
            self.board.stdin.write('a %d %d\n' % (
                i, WAYS[i][place] if place < 3 else place))

    def move_all(self, place):
        self.move([place] * len(NAMES))

    def open_calibration(self):
        self.command('touch', 30, 30)
        for text in ('Radio\nSetup', 'Hardware'):
            self.wait_for(text)
            self.touch(text)
        self.wait_for('Calibration')
        self.command('drag', 640, 600, 300)
        self.touch('Calibration')
        self.wait_for('Start')

    def to_step(self, button, title):
        self.touch(button)
        self.wait_for(title)

    def measure(self):
        """From the first page to the last"""
        self.move_all(1)
        time.sleep(0.3)
        self.to_step('Start', MIDDLE)
        time.sleep(0.5)
        self.to_step(NEXT, TRAVEL)
        for place in (0, 2, 1):
            self.move_all(place)
            time.sleep(0.5)

    # ---- What must be true

    def inputs(self):
        """The calibrated values, when they stand still"""
        time.sleep(1)
        line = [x for x in self.mcu.lines if x.startswith('inputs')][-1]
        return [int(x) for x in line.split()[1:]]

    def assertInputs(self, expected):
        inputs = self.inputs()
        for name, value, wanted in zip(NAMES, inputs, expected):
            self.assertAlmostEqual(value, wanted, delta=4, msg=(name, inputs))

    def stored(self):
        with open(self.radio_yml) as f:
            text = f.read()
        found = re.findall(r'(\w+):\s+mid: (-?\d+)\s+spanNeg: (-?\d+)'
                           r'\s+spanPos: (-?\d+)', text)
        return {name: tuple(map(int, x)) for name, *x in found}

    def assertCalibrated(self):
        """All ends and middles of the last ST_INPUTS"""
        for place, value in ((0, -1024), (1, 0), (2, 1024)):
            self.move_all(place)
            self.assertInputs([value] * len(NAMES))
        self.move_all(1)

    def assertOldCalibration(self):
        self.move_all(0)
        self.assertInputs([max(-1024, (way[0] / 2 - OLD_MID) * 1024 / OLD_SPAN)
                           for way in WAYS])
        self.assertEqual(self.stored(), self.old)

    def wait_for_file(self):
        """It is written some seconds after the calibration"""
        for _ in range(100):
            if self.stored() != self.old:
                return
            time.sleep(0.2)
        self.fail('radio.yml still has the old calibration')

    # ---- Tests

    def start(self):
        self.old = dict.fromkeys(NAMES, (OLD_MID, OLD_SPAN, OLD_SPAN))
        self.start_board(self.image, DOWN)
        self.start_ui()
        self.mcu.wait('UI connected, mixer on', 20)
        time.sleep(1)

    def test_new_calibration_stays(self):
        self.start()
        self.assertOldCalibration()
        self.open_calibration()
        self.measure()
        self.to_step(NEXT, DONE)
        self.assertCalibrated()
        self.wait_for_file()
        stored = self.stored()
        for name, (low, middle, high) in zip(NAMES, WAYS):
            if name == 'P2':
                middle = (low + high) // 2
            wanted = (middle / 2, (middle - low) / 2 * 63 / 64,
                      (high - middle) / 2 * 63 / 64)
            for value, exact in zip(stored[name], wanted):
                self.assertAlmostEqual(value, exact, delta=2, msg=stored)

        for has_new_rt, has_new_ui in ((False, True), (True, False),
                                       (True, True)):
            self.move_all(0)
            start = len(self.mcu.lines)
            if has_new_ui:
                self.stop_ui()
            if has_new_rt:
                self.board.stdin.write('reset\n')
                self.mcu.wait('MCU: rt', 10, start)
            if has_new_ui:
                self.start_ui()
            self.mcu.wait('UI connected, mixer on', 20, start)
            self.assertCalibrated()
            self.assertEqual(self.stored(), stored)

    def test_values_on_the_screen(self):
        self.start()
        self.open_calibration()
        self.measure()
        self.to_step(NEXT, DONE)
        self.touch(EXIT)
        self.command('drag', 640, 600, 300)
        self.touch('Analogs')
        time.sleep(1)
        self.shot('analogs')
        for place, value in ((0, '-100'), (1, '0'), (2, '100')):
            self.move_all(place)
            time.sleep(1)
            texts = [x['text'] for x in self.labels()]
            shown = [texts[texts.index('%02d :' % i) + 1]
                     for i in range(1, len(NAMES) + 1)]
            self.assertEqual(shown, [value] * len(NAMES), texts)

    def abort(self, end):
        self.start()
        self.open_calibration()
        self.measure()
        self.assertCalibrated()
        time.sleep(1)
        end()
        time.sleep(3)   # longer than changes need to get into the file
        self.assertOldCalibration()

    def test_left_page(self):
        def leave():
            for _ in range(2):  # X: first to the start of the page
                self.command('touch', 1240, 40)
                time.sleep(1)
                shown.append(self.shown())
            self.assertIn('Start', shown[0])
            self.assertNotIn('Start', shown[1])
        shown = []
        self.abort(leave)

    def test_lost_link(self):
        def cut():
            start = len(self.mcu.lines)
            self.board.stdin.write('cut 7000\n')
            self.mcu.wait('UI not connected', 10, start)
            self.mcu.wait('UI connected', 15, start)
            self.touch(NEXT)
            self.wait_for('Calibration not stored')
            self.wait_for('Start')
        self.abort(cut)

    def test_two_minutes(self):
        def wait():
            start = len(self.mcu.lines)
            time.sleep(100)
            self.assertEqual(self.mcu.lines[start:], [])
            # On a busy PC the RT is slower than the clock
            self.mcu.wait('inputs', 100, start)
            self.touch(NEXT)
            self.wait_for('Calibration not stored')
            self.wait_for('Start')
        self.abort(wait)

    def start_without_settings(self, image, stick):
        for name in ('RADIO', 'MODELS'):
            shutil.rmtree(os.path.join(self.dir, 'sd', name))
        self.start_board(image, stick)
        self.start_ui()
        for text in ('Missing or bad radio data', 'Storage preparation'):
            self.wait_for(text)
            self.shot('start-' + text[:7])
            self.touch('Ok')
        self.wait_for('Start')

    def test_first_start(self):
        """The throttle up and a switch in a wrong place"""
        self.start_without_settings(self.image, 2048)
        self.board.stdin.write('s 1 1\n')
        self.wait_for('RF off: not calibrated')
        # The RT refuses a calibration before that
        self.mcu.wait('UI connected', 15)
        self.measure()
        shown = self.shown()
        self.assertNotIn('WARNING', shown)
        self.assertIn('RF off: not calibrated', shown)
        self.touch(NEXT)
        self.wait_for('Throttle not idle')
        self.shot('throttle')
        self.touch('Ok')
        self.wait_for('Press any key to skip')
        self.shot('switches')
        self.assertNotIn('mixer on', ''.join(self.mcu.lines))
        self.board.stdin.write('s 1 0\n')
        self.move_all(0)
        self.mcu.wait('UI connected, mixer on', 5)
        self.wait_for(DONE)
        self.touch(EXIT)
        time.sleep(1)
        self.assertNotIn('Calibration', self.shown())
        self.assertCalibrated()
        self.move_all(0)
        # And never again
        start = len(self.mcu.lines)
        self.start_ui()
        self.mcu.wait('UI connected, mixer on', 20, start)
        time.sleep(1)
        self.assertNotIn('Calibration', self.shown())
        self.assertCalibrated()

    def test_first_calibration_not_finished(self):
        """The page comes at every start until there is a calibration"""
        self.start_without_settings(self.image, DOWN)
        self.mcu.wait('UI connected', 15)
        for _ in range(2):
            self.command('touch', 1240, 40)     # X
            time.sleep(3)   # until the settings are in the file
            self.assertNotIn('Start', self.shown())
            self.assertIn('RF off: not calibrated', self.shown())
            self.start_ui()
            self.wait_for('Start')
            self.wait_for('RF off: not calibrated')
        self.assertNotIn('mixer on', ''.join(self.mcu.lines))
        self.measure()
        self.move_all(0)
        self.to_step(NEXT, DONE)
        self.mcu.wait('UI connected, mixer on', 5)
        self.touch(EXIT)
        time.sleep(3)
        start = len(self.mcu.lines)
        self.start_ui()
        self.mcu.wait('UI connected, mixer on', 20, start)
        time.sleep(1)
        self.assertNotIn('Calibration', self.shown())

    def test_first_start_with_the_original_firmware(self):
        """The calibration page is there, then the installation comes over it"""
        self.start_without_settings(bootloader.make_original(), DOWN)
        self.wait_for('Install EdgeTX?')
        self.shot('install')
        self.touch('Yes')
        self.confirm_warning()
        self.wait_for('Move the left stick down now', 120)
        self.stick(DOWN)
        self.touch('Yes')
        self.wait_for('Installed. A receiver may get power now.', 20)
        self.shot('installed')
        self.touch('\uf00d')     # X
        self.wait_for('RF off: not calibrated')
        self.shot('after-installation')
        self.measure()
        self.assertNotIn('mixer on', ''.join(self.mcu.lines))
        self.move_all(0)
        self.touch(NEXT)
        self.wait_for(DONE)
        self.mcu.wait('UI connected, mixer on', 5)
        self.touch(EXIT)
        self.assertCalibrated()


if __name__ == '__main__':
    if sys.argv[1:2] == ['board']:
        update.TwoBuilds = InputsBoard
        update.run_board(*sys.argv[2:])
    else:
        unittest.main()
