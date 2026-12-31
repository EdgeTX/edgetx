#!/usr/bin/env python3
"""Tests of ui/rt_update.cpp: the whole UI in real time, with the simulated RC
MCU of boot_on_pty.py. The test reads the screen and touches it.

Environment:
  UI_CONSOLE     program ui-console of the UI role, built with RT_IMAGE.
                 Without it the tests are skipped
  RT_IMAGE       that image
  RT_HOST        program rt-host from the same sources
  RT_HOST_OTHER  another build of it
  SHOTS          directory for pictures of the dialogs, needs ImageMagick
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import zlib

import boot_on_pty as bootloader
from rt_on_pty import BYTES_PER_MS, MODULES, Module, crossfire_frame, serve

HERE = os.path.dirname(os.path.abspath(__file__))
original_step = bootloader.Original.step
OTHER_IMAGE = bootloader.make_image(0x8000, b'\2' * 8)
QUESTION = bootloader.build(bootloader.INFO, b'', bootloader.APP,
                            bootloader.MCU)
UP, DOWN = 4000, 100

RADIO = '''semver: 3.1.0
manuallyEdited: 1
calib:
%s
currModelFilename: "model1.yml"
disableRtcWarning: 1
stickMode: 1
backlightMode: backlight_mode_on
''' % '\n'.join('   %s:\n      mid: 2047\n      spanNeg: 2000\n'
                '      spanPos: 2000' % name
                for name in ('LH', 'LV', 'RV', 'RH', 'P1', 'P2'))
MODULE = '''moduleData:
   1:
      type: TYPE_CROSSFIRE
      channelsStart: 0
      channelsCount: 16
      failsafeMode: NOT_SET
'''


class TwoBuilds(bootloader.Board):
    """Runs the RT that belongs to the image in the flash, and tells when the
    link sends to it"""

    def __init__(self, image, result):
        self.start_ms = float('inf')
        self.noise = result + '-noise'
        self.starts = 0
        self.deaf_from = float('inf')   # this start on, it gets no settings
        self.has_link = True            # for the first start
        super().__init__(None, image)

    def start_rt(self, now):
        self.starts += 1
        is_other = self.mcu and self.mcu.flash.startswith(OTHER_IMAGE)
        # Mcu starts the first program before it is known here
        if not self.mcu:
            is_other = self.image == OTHER_IMAGE
        self.command[0] = os.environ[
            'RT_HOST_OTHER' if is_other else 'RT_HOST']
        self.start_ms = now
        program = super().start_rt(now)
        self.modules = [TalkingModule() for _ in range(MODULES)]
        return program

    def step(self, rx, idle):
        # The questions whether the bootloader still runs can come late
        if (rx.replace(QUESTION, b'') and
                self.now() - self.start_ms > 1500):
            self.start_ms = float('inf')
            print('link sends', flush=True)
        # They are long, all others are not
        if self.starts >= self.deaf_from and len(rx) == BYTES_PER_MS:
            rx = b''
        state = self.mcu.state
        # Damaged, because the RT sends nothing before it hears something. Not
        # the frames of the flasher
        if (not self.has_link and self.starts < 2 and state == 'rt' and
                rx[:1] != b'\xA6'):
            rx = bytes(len(rx))
        out = super().step(rx, idle)
        if os.path.exists(self.noise) and self.mcu.state == 'rt':
            out = bytes(len(out))
        if state != 'original' and self.mcu.state == 'original':
            self.start_ms = self.now()
        return out


def trimmed(flash):
    return bytes(flash[:bootloader.AREA]).rstrip(b'\xFF')


def files(folder):
    result = {}
    if os.path.isdir(folder):
        for name in os.listdir(folder):
            with open(os.path.join(folder, name), 'rb') as f:
                result[name] = f.read()
    return result


def watch_copy(mcu, folder):
    """Nothing is written before the copy of a program that is not ours is
    complete. So the app can be killed at each frame before."""
    fault = mcu.fault

    def check(number, frame):
        # Those without data only keep the window open
        if (frame.payload[:1] == bytes([bootloader.WRITE]) and
                frame.payload[5:7] != b'\0\0' and
                mcu.flash.startswith(mcu.original) and
                trimmed(mcu.flash) not in files(folder).values()):
            mcu.wrong.append('a block without a copy')
        return fault(number, frame)
    mcu.fault = check


def change_second_read(mcu):
    count = 0

    def fault(number, frame):
        nonlocal count
        if frame.payload[:5] == bytes([bootloader.READ, 0, 0x10, 0, 0]):
            count += 1
            if count == 2:
                mcu.flash[0x1000] ^= 1
                mcu.original = bytes(mcu.flash[:len(mcu.original)])
        return ()
    mcu.fault = fault


def run_board(device, image, result, kind):
    if kind == 'silent':
        bootloader.Original.step = (
            lambda self, data, now: original_step(self, data, now) and b'')
    with open(image, 'rb') as f:
        board = TwoBuilds(f.read(), result)
    if kind == 'other bootloader':
        board.mcu.date -= 1
        board.mcu.ignores_stick = True
        board.mcu.window_ms = 10000
    elif kind == 'refusing':
        board.mcu.failing_checks = 2
    elif kind == 'no settings':
        board.deaf_from = 2
    elif kind == 'no model':
        board.deaf_from = 1
    elif kind == 'no link':
        board.has_link = False
    elif kind == 'changing':
        change_second_read(board.mcu)
    elif kind == 'unknown original':
        board.mcu.original = board.image
        board.mcu.wrong.clear()
        board.mcu.start_program(board.now())
    elif kind == 'damaged':
        board.mcu.torn = board.image[:bootloader.PAGE]
        board.mcu.wrong.clear()
    elif kind == 'write protected':
        board.mcu.fault = lambda number, frame: (
            ('refused',) if frame.payload[:1] == bytes([bootloader.WRITE])
            else ())
    watch_copy(board.mcu,
               os.path.join(os.path.dirname(result), 'sd/FIRMWARE'))
    serve(board, device)
    with open(result, 'wb') as f:
        f.write(board.mcu.flash[:bootloader.AREA])


class TalkingModule(Module):
    """Sends the state of its link to a receiver"""

    def step(self, supply, tx):
        answer = super().step(supply, tx)
        if self.on_ms > 1500 and self.on_ms % 100 == 0:
            return crossfire_frame(0x14, bytes([50, 50, 100, 10, 0, 4, 1, 50,
                                                100, 10]))
        return answer


class Lines:
    """What a program prints, with a wait for a line"""

    def __init__(self, pipe):
        self.lines = []
        threading.Thread(target=self.read, args=(pipe,), daemon=True).start()

    def read(self, pipe):
        for line in pipe:
            self.lines.append(line.rstrip('\n'))

    def wait(self, text, seconds, start=0):
        """The number of the line behind it"""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            for i, line in enumerate(self.lines[start:], start):
                if text in line:
                    return i + 1
            time.sleep(0.02)
        raise AssertionError('no "%s" in %s' % (text, self.lines[start:]))


def labels(node):
    if node.get('text'):
        yield node
    for child in node.get('children', ()):
        yield from labels(child)


@unittest.skipUnless('UI_CONSOLE' in os.environ, 'needs UI_CONSOLE')
class UiConsole(unittest.TestCase):
    """The UI and the RC MCU, and what a user sees and touches"""

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        with open(os.environ['RT_IMAGE'], 'rb') as f:
            self.image = f.read()
        self.device = os.path.join(self.dir, 'port')
        self.ui = None
        self.copies = os.path.join(self.dir, 'sd/FIRMWARE')
        self.write_settings()

    def write_settings(self, model='', checklist=False):
        sd = os.path.join(self.dir, 'sd')
        for name in ('MODELS', 'RADIO'):
            os.makedirs(os.path.join(sd, name), exist_ok=True)
        with open(os.path.join(sd, 'RADIO/radio.yml'), 'w') as f:
            f.write(RADIO)
        with open(os.path.join(HERE, 'model-none.yml')) as f:
            text = f.read()
        with open(os.path.join(sd, 'MODELS/model1.yml'), 'w') as f:
            f.write(text + model + 'displayChecklist: %d\n' % checklist)
        if checklist:
            with open(os.path.join(sd, 'MODELS/model1.txt'), 'w') as f:
                f.write('Look at the wings\n')

    def start_board(self, image, stick=DOWN, kind=''):
        path = os.path.join(self.dir, 'image')
        with open(path, 'wb') as f:
            f.write(image)
        self.result = os.path.join(self.dir, 'flash')
        self.board = subprocess.Popen(
            [sys.executable, os.path.abspath(sys.argv[0]), 'board',
             self.device, path, self.result, kind],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
            bufsize=1)
        self.addCleanup(self.board.stdout.close)
        self.addCleanup(self.board.kill)
        self.mcu = Lines(self.board.stdout)
        self.stick(stick)
        end = time.monotonic() + 5
        while not os.path.lexists(self.device) and time.monotonic() < end:
            time.sleep(0.01)

    def stick(self, value):
        self.board.stdin.write('a 1 %d\n' % value)

    def flash(self):
        """The program area at the end"""
        self.board.stdin.close()
        self.board.wait(10)
        self.assertFalse([x for x in self.mcu.lines if 'WRONG' in x])
        with open(self.result, 'rb') as f:
            return f.read()

    def start_ui(self, **environment):
        self.stop_ui()
        self.log = tempfile.TemporaryFile('w+')
        self.addCleanup(self.log.close)
        self.ui = subprocess.Popen(
            [os.environ['UI_CONSOLE'], os.path.join(self.dir, 'sd')],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.log,
            text=True, bufsize=1,
            env=dict(os.environ, RTIF_PORT=self.device, **environment))
        self.addCleanup(self.stop_ui)

    def stop_ui(self):
        if self.ui:
            self.ui.kill()
            self.ui.wait()
            self.ui.stdin.close()
            self.ui.stdout.close()
            self.ui = None

    def command(self, *words):
        self.ui.stdin.write(' '.join(map(str, words)) + '\n')
        for line in self.ui.stdout:
            if line.startswith('= '):
                return line[2:]
        self.fail('the UI has ended')

    def labels(self):
        return [x for x in labels(json.loads(self.command('tree')))
                if x.get('visible')]

    def shown(self):
        return '\n'.join(x['text'] for x in self.labels())

    def wait_for(self, text, seconds=15):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            shown = self.shown()
            if text in shown:
                return shown
            time.sleep(0.05)
        self.log.seek(0)
        self.fail('no "%s" on the screen, but:\n%s\n%s\n%s' % (
            text, shown, self.mcu.lines[-20:], self.log.read()[-2000:]))

    def shows_for(self, seconds, text):
        """Fails if this text comes in this time"""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.assertNotIn(text, self.shown())
            time.sleep(0.1)

    def touch(self, text):
        """The last label with this text: the top one"""
        x = None
        for _ in range(50):     # a new dialog, or it still scrolls
            time.sleep(0.3)
            before = x
            found = [x for x in self.labels() if x['text'] == text]
            x = found[-1] if found else None
            if x and x == before:
                break
        self.assertTrue(x, text)
        self.command('touch', x['x'] + x['w'] // 2, x['y'] + x['h'] // 2)
        time.sleep(0.1)

    def shot(self, name):
        if 'SHOTS' not in os.environ:
            return
        time.sleep(0.3)
        raw = os.path.join(self.dir, 'shot')
        self.command('shot', raw)
        with open(raw, 'rb') as f:
            data = f.read()
        rgb = bytearray()
        for i in range(0, len(data), 2):
            v = data[i] | data[i + 1] << 8
            rgb += bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63,
                          (v & 31) * 255 // 31))
        subprocess.run(['convert', '-size', '1280x720', '-depth', '8', 'rgb:-',
                        os.path.join(os.environ['SHOTS'], name + '.png')],
                       input=bytes(rgb), check=True)

    # ---- Steps of the user

    def start_same_build(self, kind=''):
        self.start_board(self.image, DOWN, kind)
        self.start_ui()
        self.mcu.wait('UI connected', 15)
        time.sleep(1)

    def open_version_page(self, button='Install EdgeTX firmware'):
        self.command('touch', 30, 30)
        for text in ('Radio\nSetup', 'About\nEdgeTX', button):
            self.wait_for(text)
            self.shot('0-version-page')
            self.touch(text)

    def accept_offer(self):
        self.wait_for('Update it now?', 15)
        time.sleep(2)   # so long after its start the RT reports telemetry
        self.touch('Yes')

    def confirm_warning(self):
        self.wait_for('Install now?')
        self.scroll()
        self.stick(UP)
        time.sleep(0.1)
        self.touch('Yes')

    def press_back(self, text):
        """It does not close this window"""
        self.wait_for(text)
        self.command('back')
        self.assertIn(text, self.shown())

    def scroll(self):
        """To the end of the warning, else the buttons are not there"""
        for _ in range(3):
            self.command('drag', 640, 550, 160)

    def finish(self):
        """From the start of the installation on"""
        self.press_back('Installing. Do not switch the radio off')
        self.wait_for('Move the left stick down now', 60)
        start = self.mcu.wait('MCU: rt', 1)
        # Nothing reaches the new program. RF stays off: it has no model
        time.sleep(3)
        self.assertNotIn('link sends', self.mcu.lines[start:])
        self.assertNotIn('mixer on', ''.join(self.mcu.lines[start:]))
        self.touch('No')
        self.press_back('Move the left stick down now')
        self.stick(DOWN)
        self.touch('Yes')
        self.press_back('Waiting for the program')
        self.wait_for('Installed. A receiver may get power now.', 20)
        # The new program has got the model, then RF starts
        self.mcu.wait('UI connected, mixer on', 5, start)


class Update(UiConsole):
    def test_other_build(self):
        self.start_board(OTHER_IMAGE)
        self.start_ui()
        self.wait_for('The EdgeTX firmware in the radio is of another', 15)
        self.shot('1-offer')
        self.command('power', 0, 100)
        self.touch('Yes')
        for charger, percent in ((0, 100), (1, 29), (1, -1)):
            self.command('power', charger, percent)
            self.wait_for(
                'Connect the charger. The battery needs at least 30 %.')
            self.touch('Yes')
            self.wait_for('Try again?')
        self.shot('2-power')
        self.command('power', 1, 30)
        self.touch('Yes')
        shown = self.wait_for('Install now?')
        self.shot('3-warning')
        # Its first line is on the screen, the buttons are not
        texts = {x['text'][:20]: x['y'] for x in self.labels()}
        self.assertGreater(texts['This function was te'], 100)
        self.assertNotIn('Yes', texts)
        for text in ('tested on one radio', 'one version of the bootloader',
                     'Do not switch the radio off, do not restart it',
                     'a loss of power leaves a radio that neither the app nor '
                     'a restart can repair', 'No receiver may have power',
                     'RF stops, and it can start again by itself',
                     'Move the left stick up now'):
            self.assertIn(text, shown)
        self.scroll()
        self.shot('3-warning-end')
        # The conditions are checked again
        self.command('power', 0, 100)
        self.touch('Yes')
        self.wait_for('Connect the charger')
        self.command('power', 1, 100)
        self.stick(UP)
        time.sleep(0.1)
        self.touch('Yes')
        time.sleep(5)
        self.shot('4-progress')
        self.finish()
        self.shot('6-installed')
        self.touch('\uf00d')     # X
        time.sleep(1)
        shown = self.shown()
        for text in ('Firmware of the radio', 'Link to the radio part lost',
                     'Radio part has no model'):
            self.assertNotIn(text, shown)
        self.shot('7-main-view')
        flash = self.flash()
        self.assertEqual(flash[:len(self.image)], self.image)

    def test_refused_offer(self):
        self.start_board(OTHER_IMAGE)
        for _ in range(2):
            self.start_ui()
            self.wait_for('Update it now?', 15)
            self.touch('No')
            # Longer than the time for a silent port
            self.shows_for(17, 'Update it now?')
        self.assertEqual(self.flash()[:len(OTHER_IMAGE)], OTHER_IMAGE)

    def test_install_again(self):
        self.start_same_build()
        self.open_version_page()
        self.confirm_warning()
        self.finish()
        self.assertEqual(self.flash()[:len(self.image)], self.image)

    def test_install_again_with_a_module(self):
        """It also sends telemetry, as with a receiver that has power"""
        self.write_settings(model=MODULE)
        self.start_same_build()
        self.mcu.wait('bay ON', 5)
        self.open_version_page()
        shown = self.wait_for('First change to a model that has "Internal RF"')
        self.assertIn('A receiver has power. Switch it off.', shown)
        self.shot('8-module')
        self.touch('Yes')
        self.wait_for('First change to a model that has "Internal RF"')
        self.touch('No')
        self.shows_for(2, 'Install now?')
        self.assertNotIn('MCU: window', self.mcu.lines)

    def test_install_again_while_the_rt_has_no_model(self):
        """Nobody knows which one it starts with"""
        self.start_same_build('no model')
        self.open_version_page()
        self.wait_for('First change to a model that has "Internal RF"')

    # ---- The state of the RT is not known

    def noise(self, on):
        """The RT is heard, but none of its frames"""
        name = self.result + '-noise'
        if on:
            with open(name, 'w'):
                pass
            time.sleep(3)   # the last state is too old
        else:
            os.unlink(name)

    def test_bootloader_that_ignores_the_stick(self):
        self.start_board(OTHER_IMAGE, DOWN, 'other bootloader')
        self.start_ui()
        self.accept_offer()
        self.confirm_warning()
        self.finish()

    def test_no_state_before_the_warning(self):
        self.put_copy('original', bootloader.make_original())
        self.start_same_build()
        for button in ('Install EdgeTX firmware', 'Install original firmware'):
            self.noise(True)
            if button == 'Install EdgeTX firmware':
                self.open_version_page()
            else:
                self.touch(button)
            self.wait_for('Waiting for the program')
            shown = self.wait_for('radio part is not known yet', 20)
            self.assertNotIn('Install now?', shown)
            self.shot('27-no-state')
            self.noise(False)
            self.touch('Yes')
            self.wait_for('Install now?')
            self.scroll()
            self.touch('No')
        self.assertNotIn('MCU: window', self.mcu.lines)

    def test_no_state_before_the_first_frame(self):
        self.start_same_build()
        self.open_version_page()
        self.wait_for('Install now?')
        self.noise(True)
        self.confirm_warning()
        self.wait_for('Waiting for the program')
        self.wait_for('radio part is not known yet', 20)
        self.assertNotIn('MCU: deaf', self.mcu.lines)
        self.noise(False)
        self.touch('Yes')
        self.finish()

    def test_no_state_before_another_attempt(self):
        """The first one had no answer, so the RT still runs"""
        self.start_same_build()
        self.open_version_page()
        self.wait_for('Install now?')
        self.scroll()
        self.touch('Yes')
        self.wait_for('The left stick has to be up.', 20)
        self.noise(True)
        self.stick(UP)
        starts = self.mcu.lines.count('MCU: deaf')
        self.touch('Yes')
        self.wait_for('Waiting for the program')
        self.wait_for('radio part is not known yet', 20)
        self.assertEqual(self.mcu.lines.count('MCU: deaf'), starts)
        self.assertNotIn('MCU: window', self.mcu.lines)
        self.noise(False)
        self.touch('Yes')
        self.finish()

    def test_rt_without_a_link(self):
        """Another version that sends only STATE_MIN"""
        self.start_board(OTHER_IMAGE, DOWN, 'no link')
        self.start_ui()
        self.wait_for(time.strftime('%-d %b'))   # after the splash screen
        self.open_version_page()
        self.wait_for('Waiting for the program')
        self.confirm_warning()
        self.assertNotIn('UI connected', ''.join(self.mcu.lines))
        self.finish()
        self.assertEqual(self.flash()[:len(self.image)], self.image)

    def test_parked_before_it_counts_as_silent(self):
        self.start_board(bootloader.PARKING)
        self.start_ui()
        self.wait_for(time.strftime('%-d %b'))   # after the splash screen
        self.open_version_page()
        self.wait_for('Waiting for the program')
        shown = self.wait_for('Install now?', 20)
        self.assertNotIn('not known yet', shown)
        self.confirm_warning()
        self.finish()
        self.assertEqual(self.flash()[:len(self.image)], self.image)

    def test_no_rt_and_a_checklist(self):
        """A parked MCU, also with the stick down at first"""
        self.write_settings(checklist=True)
        self.start_board(bootloader.PARKING)
        self.start_ui()
        self.wait_for('Look at the wings', 15)
        self.shows_for(16, 'does not answer')
        self.shot('9-checklist')
        self.touch_box()
        self.wait_for('The radio part does not answer.')
        self.shot('10-silent')
        self.touch('Yes')
        self.wait_for('Install now?')
        self.scroll()
        self.touch('Yes')
        shown = self.wait_for('The left stick has to be up.', 20)
        self.assertNotIn('debug probe', shown)
        self.touch('Yes')
        self.wait_for('Installing')
        shown = self.wait_for('The left stick has to be up.', 20)
        self.assertIn('can only be repaired', shown)
        self.shot('11-stick-up')
        self.stick(UP)
        self.touch('Yes')
        self.finish()
        self.assertEqual(self.flash()[:len(self.image)], self.image)

    def touch_box(self):
        self.command('touch', 1240, 40)

    def test_warning_over_the_progress(self):
        self.start_board(OTHER_IMAGE)
        self.start_ui()
        self.accept_offer()
        self.warn_over_the_progress()

    def test_warning_after_the_same_build(self):
        """RF was on before the installation"""
        self.start_same_build()
        self.open_version_page()
        self.warn_over_the_progress()

    def warn_over_the_progress(self):
        """The stick is still up. Afterwards all pages can be opened"""
        self.confirm_warning()
        self.wait_for('Move the left stick down now', 60)
        self.touch('Yes')
        self.wait_for('Throttle not idle', 20)
        # Also longer than the wait for the connection
        self.shows_for(16, 'does not answer')
        # RF waits for the user, the link does not
        start = self.mcu.wait('MCU: rt', 1)
        self.assertIn('UI connected, mixer off, module off',
                      self.mcu.lines[start:])
        self.shot('28-throttle')
        self.touch('Press any key to skip')
        self.mcu.wait('UI connected, mixer on', 5, start)
        self.wait_for('Installed. A receiver may get power now.')
        self.command('touch', 20, 700)      # outside of the message
        time.sleep(1)
        self.assertNotIn('Installed.', self.shown())
        self.command('back')
        time.sleep(1)
        self.assertNotIn('About', self.shown())
        self.open_version_page()
        self.wait_for('Install now?')

    def test_no_port(self):
        self.mcu = Lines(())
        self.start_ui()
        self.wait_for('connection to the radio part cannot be opened:\n'
                      'No such file or directory', 15)
        self.touch('\uf00d')     # X
        self.shows_for(2, 'cannot be opened')

    # ---- The original firmware

    def accept_original(self):
        self.wait_for('The radio has its original firmware.')
        self.touch('Yes')
        shown = self.wait_for('Install now?')
        self.assertIn('is stored only on this radio', shown)
        self.assertIn(self.copies, shown)
        self.confirm_warning()

    def accept_silent(self, choice=None):
        """choice: only if there is a copy"""
        self.wait_for('The radio part does not answer.', 30)
        self.touch('Yes')
        if choice:
            self.wait_for(choice)
            self.shot('23-choice')
            self.touch(choice)
        self.confirm_warning()

    def finish_with_copy(self, name):
        self.wait_for('Copying the original firmware')
        self.wait_for('Installing', 90)
        self.finish()
        shown = self.shown()
        self.assertIn('/FIRMWARE/' + name, shown)
        self.assertIn('Copy it to a PC. There is no way back without it.',
                      shown)
        return shown

    def put_copy(self, kind, data):
        os.makedirs(self.copies, exist_ok=True)
        name = '%s-%08x.bin' % (kind, zlib.crc32(data))
        with open(os.path.join(self.copies, name), 'wb') as f:
            f.write(data)
        return name

    def test_original_firmware(self):
        image = bootloader.make_original()
        self.start_board(image)
        self.start_ui()
        self.wait_for('The radio has its original firmware.')
        self.shot('12-original')
        self.touch('No')
        self.shows_for(3, 'original firmware')
        self.assertEqual(self.command('android').split(), ['0', '0'])
        self.assertEqual(self.flash()[:len(image)], image)

    def test_original_to_edgetx(self):
        image = bootloader.make_original()
        self.put_copy('original', b'older')
        unverified = self.put_copy('unverified', b'other')
        self.start_board(image)
        self.start_ui()
        self.wait_for('The radio has its original firmware.')
        self.touch('Yes')
        self.assertIn('without it there is no way back',
                      self.wait_for('Install now?'))
        self.confirm_warning()
        name = 'original-%08x.bin' % zlib.crc32(image)
        self.wait_for('Copying the original firmware')
        time.sleep(3)
        self.shot('17-copying')
        shown = self.finish_with_copy(name)
        self.assertNotIn('not recognised', shown)
        self.shot('18-installed')
        self.assertEqual(files(self.copies),
                         {name: image, unverified: b'other'})
        self.assertEqual(self.command('android').split(), ['0', '1'])
        self.assertEqual(self.flash()[:len(self.image)], self.image)

    def test_original_firmware_that_is_silent(self):
        """It was not recognised, and does not replace a copy that was"""
        image = bootloader.make_original()
        other = self.put_copy('original', b'other')
        self.start_board(image, UP, 'silent')
        self.start_ui()
        self.accept_silent()
        name = 'unverified-%08x.bin' % zlib.crc32(image)
        self.assertIn('not recognised', self.finish_with_copy(name))
        self.shot('19-unverified')
        self.assertEqual(files(self.copies), {name: image, other: b'other'})
        self.assertEqual(self.flash()[:len(self.image)], self.image)

    def fail_copy(self, image, reason, kind=''):
        self.start_board(image, DOWN, kind)
        self.start_ui()
        self.accept_original()
        self.assertIn('so nothing was written', self.wait_for(reason, 90))
        # The original firmware starts again
        self.mcu.wait('MCU: original', 15)
        return self.flash()

    def test_two_different_reads(self):
        image = bootloader.make_original()
        flash = bytearray(self.fail_copy(image, 'Two reads of it were different',
                                         'changing'))
        self.shot('20-no-copy')
        flash[0x1000] ^= 1
        self.assertEqual(flash[:len(image)], image)
        self.assertEqual(files(self.copies), {})

    def test_program_in_the_last_page(self):
        image = bootloader.make_original(bootloader.AREA - bootloader.PAGE + 1)
        self.assertEqual(self.fail_copy(image, 'It is longer')[:len(image)],
                         image)
        self.assertEqual(files(self.copies), {})

    def test_full_disk(self):
        os.mkdir(self.copies)
        os.symlink('/dev/full', os.path.join(self.copies, 'original.tmp'))
        image = bootloader.make_original()
        flash = self.fail_copy(image, 'The file could not be stored')
        self.assertEqual(flash[:len(image)], image)
        self.assertEqual(files(self.copies), {})

    def test_folder_that_cannot_be_synced(self):
        """The second attempt finds the file, but it is no safer"""
        image = bootloader.make_original()
        self.start_board(image)
        for _ in range(2):
            start = len(self.mcu.lines)
            self.stick(DOWN)
            self.start_ui(NO_DIRECTORY_SYNC='1')
            self.accept_original()
            self.wait_for('The file could not be stored', 90)
            self.mcu.wait('MCU: original', 15, start)
            self.assertEqual(list(files(self.copies).values()), [image])
        self.assertEqual(self.flash()[:len(image)], image)

    def test_original_firmware_with_unknown_start_values(self):
        """It has run, so it is not called damaged"""
        image = bytearray(bootloader.make_original())
        image[:4] = (0x20038000).to_bytes(4, 'little')
        flash = self.fail_copy(image, 'No copy of the original firmware',
                               'unknown original')
        self.assertEqual(flash[:len(image)], image)
        self.assertEqual(files(self.copies), {})

    def test_app_killed_before_the_copy_is_complete(self):
        image = bootloader.make_original()
        for seconds in (0, 4, 12):
            self.start_board(image)
            self.start_ui()
            self.accept_original()
            self.wait_for('Copying the original firmware')
            time.sleep(seconds)
            self.assertIn('Copying', self.shown())
            self.stop_ui()
            self.mcu.wait('MCU: original', 15)
            self.assertEqual(self.flash()[:len(image)], image)
            self.assertEqual(files(self.copies), {})

    def test_repeated_after_a_cut(self):
        image = bootloader.make_original()
        self.start_board(image)
        self.start_ui()
        self.accept_original()
        self.wait_for('Copying the original firmware')
        self.wait_for('Installing', 90)
        time.sleep(3)
        self.stop_ui()
        name = 'original-%08x.bin' % zlib.crc32(image)
        copy = os.path.join(self.copies, name)
        before = os.stat(copy)
        self.start_ui()
        self.accept_silent('Install EdgeTX firmware')
        self.finish()
        self.assertIn('/FIRMWARE/' + name, self.shown())
        self.assertEqual(files(self.copies), {name: image})
        after = os.stat(copy)
        self.assertEqual((before.st_ino, before.st_mtime_ns),
                         (after.st_ino, after.st_mtime_ns))

    def test_copy_that_is_there(self):
        """One that was not recognised then is replaced, a damaged one is
        written again"""
        image = bootloader.make_original()
        for kind, damage in (('original', b''), ('unverified', b''),
                             ('original', b'x')):
            with self.subTest(kind=kind, damage=damage):
                shutil.rmtree(self.copies, ignore_errors=True)
                name = self.put_copy(kind, image)
                copy = os.path.join(self.copies, name)
                with open(copy, 'ab') as f:
                    f.write(damage)
                inode = os.stat(copy).st_ino
                self.start_board(image)
                self.start_ui()
                self.accept_original()
                self.wait_for('Copying the original firmware')
                self.wait_for('Installing', 90)
                new = 'original-%08x.bin' % zlib.crc32(image)
                self.assertEqual(files(self.copies), {new: image})
                self.assertEqual(
                    os.stat(os.path.join(self.copies, new)).st_ino == inode,
                    name == new and not damage)
                self.stop_ui()
                self.flash()

    def test_damaged_program(self):
        """It runs nothing, so only power-on leads into the bootloader"""
        self.start_board(bytes(bootloader.PAGE), UP, 'damaged')
        self.start_ui()
        self.accept_silent()
        self.wait_for('Installing')
        self.board.stdin.write('reset\n')
        self.wait_for('no copy of it can be made')
        self.shot('21-damaged')
        # The bootloader waits for the answer
        time.sleep(8)
        self.touch('Yes')
        self.finish()
        self.assertNotIn('FIRMWARE', self.shown())
        self.assertEqual(self.flash()[:len(self.image)], self.image)

    # ---- The way back

    def finish_original(self):
        self.press_back('Installing. Do not switch the radio off')
        self.wait_for('Move the left stick down now', 90)
        start = self.mcu.wait('MCU: original', 1)
        self.stick(DOWN)
        self.touch('Yes')
        shown = self.wait_for('The radio has its original firmware again.')
        self.assertIn('do not open EdgeTX while you use it', shown)
        time.sleep(4)
        self.assertNotIn('link sends', self.mcu.lines[start:])
        self.assertEqual(self.command('android').split()[1], '0')

    def assert_original(self, image):
        """The whole area is as before EdgeTX"""
        flash = self.flash()
        self.assertEqual(flash[:len(image)], image)
        self.assertEqual(flash[len(image):].strip(b'\xFF'), b'')

    def test_there_and_back(self):
        """The RT firmware is larger than the original program"""
        image = bootloader.make_original()
        self.assertGreater(len(self.image), len(image))
        self.start_board(image)
        self.start_ui()
        self.accept_original()
        name = 'original-%08x.bin' % zlib.crc32(image)
        self.finish_with_copy(name)
        self.touch('\uf00d')     # X
        self.open_version_page('Install original firmware')
        self.assertIn('/FIRMWARE/' + name, self.wait_for('Install now?'))
        self.confirm_warning()
        self.finish_original()
        self.shot('24-restored')
        # The next start of the app finds it as at first
        self.start_ui()
        self.wait_for('The radio has its original firmware.')
        self.assertEqual(files(self.copies), {name: image})
        self.assert_original(image)

    def test_back_and_there(self):
        """The second installation keeps the copy, and RF stays off"""
        image = bootloader.make_original()
        name = self.put_copy('original', image)
        inode = os.stat(os.path.join(self.copies, name)).st_ino
        self.start_same_build()
        self.open_version_page('Install original firmware')
        self.confirm_warning()
        self.finish_original()
        self.start_ui()
        self.accept_original()
        self.finish_with_copy(name)
        self.assertEqual(files(self.copies), {name: image})
        self.assertEqual(os.stat(os.path.join(self.copies, name)).st_ino,
                         inode)
        self.assertEqual(self.flash()[:len(self.image)], self.image)

    def test_way_back_with_a_module(self):
        self.write_settings(model=MODULE)
        self.put_copy('original', bootloader.make_original())
        self.start_same_build()
        self.open_version_page('Install original firmware')
        self.wait_for('First change to a model that has "Internal RF"')
        self.touch('No')
        self.shows_for(2, 'Install now?')
        self.assertNotIn('MCU: window', self.mcu.lines)

    def test_copies_that_are_not_offered(self):
        """Damaged, our own firmware, and no program"""
        image = bootloader.make_original()
        with open(os.path.join(self.copies, self.put_copy('original', image)),
                  'ab') as f:
            f.write(b'x')
        self.put_copy('original', self.image)
        self.put_copy('original', bytes(0x8000))
        self.start_same_build()
        self.command('touch', 30, 30)
        for text in ('Radio\nSetup', 'About\nEdgeTX'):
            self.wait_for(text)
            self.touch(text)
        self.wait_for('Install EdgeTX firmware')
        self.shows_for(1, 'Install original firmware')

    def test_several_copies(self):
        """The user chooses, also between two that were recognised"""
        images = [bootloader.make_original(size) for size in (0x8000, 0x8800)]
        names = [self.put_copy('original', image) for image in images]
        names.append(self.put_copy('unverified',
                                   bootloader.make_original(0x9000)))
        self.start_same_build()
        self.open_version_page('Install original firmware')
        for name in names:
            self.wait_for('Install original firmware: ' + name)
        self.shot('25-copies')
        self.touch('Install original firmware: ' + names[2])
        shown = self.wait_for('Install now?')
        self.assertIn(names[2], shown)
        self.assertIn('not recognised', shown)
        self.shot('26-warning')
        self.scroll()
        self.touch('No')
        self.touch('Install original firmware')
        self.touch('Install original firmware: ' + names[1])
        self.assertIn(names[1], self.wait_for('Install now?'))
        self.confirm_warning()
        self.finish_original()
        self.assertEqual(len(files(self.copies)), 3)
        self.assert_original(images[1])

    def cut_way_back(self):
        image = bootloader.make_original()
        name = self.put_copy('original', image)
        self.start_same_build()
        self.open_version_page('Install original firmware')
        self.confirm_warning()
        self.wait_for('Installing')
        time.sleep(8)
        self.stop_ui()
        self.start_ui()
        return image, name

    def test_way_back_after_a_cut(self):
        image, name = self.cut_way_back()
        self.accept_silent('Install original firmware: ' + name)
        self.finish_original()
        self.assert_original(image)

    def test_edgetx_after_a_cut_way_back(self):
        self.cut_way_back()
        self.accept_silent('Install EdgeTX firmware')
        self.finish()
        self.assertEqual(self.flash()[:len(self.image)], self.image)

    def test_original_firmware_that_does_not_answer(self):
        self.put_copy('original', bootloader.make_original())
        self.start_same_build('silent')
        self.open_version_page('Install original firmware')
        self.confirm_warning()
        self.wait_for('Move the left stick down now', 90)
        start = len(self.mcu.lines)
        self.stick(DOWN)
        self.touch('Yes')
        self.wait_for('The program does not answer.', 25)
        self.assertNotIn('link sends', self.mcu.lines[start:])

    # ---- The original app

    def test_original_app_at_the_start(self):
        self.start_board(self.image)
        self.start_ui(ACTIVE_APP='1')
        self.wait_for('The original app of the radio is not stopped')
        self.shot('22-stop-app')
        self.touch('Yes')
        self.wait_for('The original app of the radio is not stopped')
        self.assertEqual(self.command('android').split(), ['1', '0'])
        time.sleep(3)
        self.assertNotIn('link sends', self.mcu.lines)
        self.command('app', 0)
        self.mcu.wait('UI connected', 15)
        self.assertNotIn('original app', self.shown())
        # The app starts with the radio from now on
        self.assertEqual(self.command('android').split(), ['1', '1'])

    def test_original_app_that_is_not_stopped(self):
        """The user refuses: the port stays closed until it is"""
        self.start_board(self.image)
        self.start_ui(ACTIVE_APP='1')
        self.wait_for('The original app of the radio is not stopped')
        self.touch('No')
        self.shows_for(5, 'original app')
        self.assertNotIn('link sends', self.mcu.lines)
        self.command('app', 0)
        self.mcu.wait('UI connected', 15)

    def test_installation_while_the_port_is_closed(self):
        """Nobody knows yet which program runs: first the normal start"""
        self.start_board(bootloader.make_original())
        self.start_ui(ACTIVE_APP='1')
        self.wait_for('The original app of the radio is not stopped')
        self.touch('No')
        self.open_version_page()
        self.wait_for('The original app of the radio is not stopped')
        self.command('app', 0)
        self.wait_for('The radio has its original firmware.')
        self.assertNotIn('Install now?', self.shown())

    def test_original_app_before_the_installation(self):
        """Before the warning, and again before the first frame"""
        self.start_same_build()
        self.command('app', 1)
        self.open_version_page()
        self.wait_for('The original app of the radio is not stopped')
        self.command('app', 0)
        self.wait_for('Install now?')
        self.command('app', 1)
        self.confirm_warning()
        self.wait_for('The original app of the radio is not stopped')
        self.shows_for(2, 'Installing')
        self.command('app', 0)
        self.finish()

    # ---- What can go wrong

    def test_nothing_was_written(self):
        self.start_board(OTHER_IMAGE, DOWN, 'write protected')
        self.start_ui()
        self.accept_offer()
        self.confirm_warning()
        self.wait_for('nothing was written', 60)
        self.touch('No')
        self.shows_for(2, 'Installing')
        self.assertEqual(self.flash()[:len(OTHER_IMAGE)], OTHER_IMAGE)

    def test_check_that_fails(self):
        """Twice, then the next installation is good"""
        self.start_board(OTHER_IMAGE, DOWN, 'refusing')
        self.start_ui()
        self.accept_offer()
        self.confirm_warning()
        self.wait_for('The installation is not complete', 90)
        self.shot('14-failed')
        self.touch('Yes')
        self.finish()

    def test_dead_after_a_failed_check(self):
        """The RT has answered before the installation"""
        self.start_board(OTHER_IMAGE, DOWN, 'refusing')
        self.start_ui()
        self.accept_offer()
        self.confirm_warning()
        self.wait_for('The installation is not complete', 90)
        self.board.stdin.write('cut 300000\n')
        self.touch('Yes')
        shown = self.wait_for('nothing was written this time', 30)
        self.assertNotIn('debug probe', shown)
        self.touch('Yes')
        self.wait_for('Installing')
        shown = self.wait_for('nothing was written this time', 30)
        self.assertIn('can only be repaired', shown)

    def test_settings_that_do_not_arrive(self):
        self.start_board(OTHER_IMAGE, DOWN, 'no settings')
        self.start_ui()
        self.accept_offer()
        self.finish_without_settings()

    def test_settings_that_do_not_arrive_with_a_copy(self):
        name = self.put_copy('original', bootloader.make_original())
        self.start_board(bootloader.PARKING, DOWN, 'no model')
        self.start_ui()
        self.wait_for('The radio part does not answer.', 30)
        self.touch('Yes')
        self.touch('Install EdgeTX firmware')
        self.finish_without_settings()
        self.assertIn('/FIRMWARE/' + name, self.shown())

    def test_settings_that_do_not_arrive_in_the_same_build(self):
        """The program before has confirmed them, which does not count"""
        self.start_same_build('no settings')
        self.open_version_page()
        self.finish_without_settings()

    def finish_without_settings(self):
        self.confirm_warning()
        self.wait_for('Move the left stick down now', 60)
        self.stick(DOWN)
        self.touch('Yes')
        self.wait_for('the radio part does not have all settings yet', 20)
        self.shot('16-not-set')

    def test_program_that_does_not_answer(self):
        self.start_board(OTHER_IMAGE)
        self.start_ui()
        self.accept_offer()
        self.confirm_warning()
        self.wait_for('Move the left stick down now', 60)
        self.shot('5-stick-down')
        self.stick(DOWN)
        self.board.stdin.write('cut 17000\n')
        self.touch('Yes')
        self.wait_for('Waiting for the program')
        self.wait_for('The program does not answer.', 20)
        self.shot('15-no-start')
        self.touch('No')
        # The link still comes up
        self.mcu.wait('UI connected, mixer on', 10)
        self.assertNotIn('Firmware of the radio', self.shown())


if __name__ == '__main__':
    if sys.argv[1:2] == ['board']:
        run_board(*sys.argv[2:])
    else:
        unittest.main()
