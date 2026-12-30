#!/usr/bin/env python3
"""The RT on the PC instead of on the RC MCU, for a UI with RT_SERIAL_PORT.

usage: rt_on_pty.py RT_HOST DEVICE

RT_HOST   program rt-host, built with -DPCB=AX12 -DSPLIT_ROLE=RT -DNATIVE_BUILD=1
DEVICE    name for the serial device, for RTIF_PORT of the UI

As on the radio it has no flash and no settings: the UI sends them. It prints
when the mixer starts or stops, what holds it, and the supply of the internal
module and of the bay, there with the baud rate. A Crossfire module in both answers
just enough to get channels. Commands on stdin:
  a INDEX VALUE    analog input, 0-4095 (LH LV RV RH P1 P2)
  s INDEX POS      switch, 0 up, 1 middle, 2 down (SA-SF SW1-SW6)
  t MASK           trims pressed, hexadecimal
  channels         prints the last ones that a module has got, in percent
  cut MS           nothing gets through in both directions
  reset            the RT starts again
"""
import fcntl
import os
import select
import socket
import struct
import subprocess
import sys
import tempfile
import termios
import time
import tty

# StepIn and StepOut in tests/rt_host/step_proto.h
STEP_IN = struct.Struct('<HHHHBx20H32B2xIIB3x')
STEP_OUT = struct.Struct('<4xHBBB531xHxxI3B5xHxxI3B5x4xI292x4B4x')
MODULES = 2         # internal, bay
MODULE_BOOT_MS = 1000
HOLDS = ('throttle', 'switches', 'pots')
BYTES_PER_MS = 92   # 921600 baud


def crossfire_frame(kind, data):
    """From the module to the radio"""
    crc = 0
    for byte in bytes([kind]) + data:
        crc ^= byte
        for _ in range(8):
            crc = (crc << 1 ^ (0xD5 if crc & 0x80 else 0)) & 0xFF
    return bytes([0xEA, len(data) + 2, kind]) + data + bytes([crc])


class Module:
    """The smallest Crossfire module: it starts, gets its first channels and
    says so with a timing frame, and answers the ping"""

    def __init__(self):
        self.on_ms = 0
        self.has_reported = False
        self.channels = None    # in percent

    def step(self, supply, tx):
        """One millisecond. Returns the bytes for the RT"""
        self.on_ms = self.on_ms + 1 if supply else 0
        if self.on_ms < MODULE_BOOT_MS:
            self.has_reported = False
            return b''
        if len(tx) == 27 and tx[2] == 0x16:
            bits = int.from_bytes(tx[3:25], 'little')
            self.channels = [((bits >> 11 * i & 0x7FF) - 992) * 100 / 819.2
                             for i in range(16)]
            if not self.has_reported:
                self.has_reported = True
                return crossfire_frame(0x3A, struct.pack('>BBBIi', 0xEA, 0xEE,
                                                         0x10, 40000, 0))
        elif len(tx) == 6 and tx[2] == 0x28:
            return crossfire_frame(0x29, b'\xEA\xEETX\0ELRS\0\0\0\0\0\4\0\1'
                                   b'\0\0')
        return b''


class Rt:
    def __init__(self, program):
        self.dir = tempfile.TemporaryDirectory()
        # "-": no flash driver, 1: every start is one after power-on
        self.command = [program, os.path.join(self.dir.name, 'noinit'), '-',
                        '1']
        self.shown = None
        self.has_ui = False
        self.analogs = [2048] * 20
        self.analogs[1] = 546
        self.switches = [0] * 32
        self.trims = 0
        self.child = None
        self.start()

    def start(self):
        if self.child:
            self.child.kill()
            self.child.wait()
            self.socket.close()
        self.modules = [Module() for _ in range(MODULES)]
        self.module_rx = [b''] * MODULES
        self.socket, other = socket.socketpair()
        self.child = subprocess.Popen(self.command, stdin=other)
        other.close()

    def step(self, rx, idle):
        """One millisecond. Returns the bytes for the UI"""
        self.socket.sendall(STEP_IN.pack(len(rx), *map(len, self.module_rx), 0,
                                         idle, *self.analogs, *self.switches,
                                         0, self.trims, 41) +
                            rx + b''.join(self.module_rx))
        head = self.socket.recv(STEP_OUT.size, socket.MSG_WAITALL)
        if len(head) != STEP_OUT.size:
            raise SystemExit('rt-host has ended')
        (size, ui, pulses, holds, module_size, _, _, supply, boot, bay_size,
         bay_baud, _, bay_supply, bay_boot, _flash_ops,
         *others) = STEP_OUT.unpack(head)
        if boot or bay_boot or any(others):
            self.ended('boot mode or reset: %s' % [boot, bay_boot, *others])
        self.has_ui = bool(ui)
        shown = 'UI %s, mixer %s, module %s%s%s' % (
            'connected' if ui else 'not connected', 'on' if pulses else 'off',
            'ON' if supply else 'off',
            ', bay ON %d' % bay_baud if bay_supply else '',
            ''.join(', hold: ' + name for bit, name in enumerate(HOLDS)
                    if holds >> bit & 1))
        if shown != self.shown:
            print(shown, flush=True)
            self.shown = shown
        data = self.receive(size)
        self.module_rx = [m.step(on, self.receive(n)) for m, on, n in zip(
            self.modules, (supply, bay_supply), (module_size, bay_size))]
        return data

    def ended(self, reason):
        raise SystemExit(reason)

    def channels(self):
        return next((m.channels for m in self.modules if m.on_ms), None)

    def receive(self, size):
        return self.socket.recv(size, socket.MSG_WAITALL) if size else b''


def serve(rt, device):
    """Runs it in real time, with the commands on stdin"""
    master, slave = os.openpty()
    tty.setraw(slave)
    os.set_blocking(master, False)
    if os.path.islink(device):
        os.unlink(device)
    os.symlink(os.ttyname(slave), device)
    tx = b''
    cut_until = 0
    commands = ''
    due = time.monotonic()
    while True:
        due += 0.001
        try:
            rx = os.read(master, BYTES_PER_MS)
        except BlockingIOError:
            rx = b''
        if time.monotonic() < cut_until:
            rx = b''
        tx += rt.step(rx, not tx)
        if not rt.has_ui:
            # A killed UI leaves its TIOCEXCL here, because this program keeps
            # the device open
            fcntl.ioctl(slave, termios.TIOCNXCL)
        if tx:
            if time.monotonic() >= cut_until:
                try:
                    os.write(master, tx[:BYTES_PER_MS])
                except BlockingIOError:
                    pass   # nobody reads
            tx = tx[BYTES_PER_MS:]
        if select.select([sys.stdin], [], [], 0)[0]:
            data = os.read(0, 4096).decode()
            if not data:
                return
            commands += data
            *lines, commands = commands.split('\n')
            for line in lines:
                name, *args = line.split() or ['']
                if name == 'a':
                    rt.analogs[int(args[0])] = int(args[1])
                elif name == 's':
                    rt.switches[int(args[0])] = int(args[1])
                elif name == 't':
                    rt.trims = int(args[0], 16)
                elif name == 'channels':
                    print('channels', *('%.1f' % c for c in
                                        rt.channels() or ()), flush=True)
                elif name == 'cut':
                    cut_until = time.monotonic() + int(args[0]) / 1000
                elif name == 'reset':
                    rt.start()
                    tx = b''
                else:
                    print('unknown: ' + line, file=sys.stderr)
        time.sleep(max(0, due - time.monotonic()))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    serve(Rt(sys.argv[1]), sys.argv[2])


if __name__ == '__main__':
    main()
