#!/usr/bin/env python3
"""Shows from the linked RT firmware that it cannot write the flash, that only
the internal module and the one in the bay have a port, and that nothing but
moduleSend() sends to them.

usage: check_image.py BUILD_DIR   (with firmware.elf, firmware.bin, firmware.map)

  - no address of the flash controller or of the option bytes, neither as a
    constant nor built by movw/movt
  - the list has two modules, the internal one with one port and the bay with
    two. All protocol drivers are linked, because a model can choose any of
    them, but the ports open only for CRSF, in the bay also for Multi
    (rt_module.cpp), and without a port a module gets neither supply nor data
  - the ports send only with moduleSend(), which blocks all CRSF frames but
    five, and the one for Multi with bayMultiSend() (rt_module.cpp)
  - the supply pins of the module bay are switched only by boardInit(), always
    off, and by baySetPower(), both together
"""
import os
import re
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, '../../..'))
APP = 0x08004000
FORBIDDEN_CODE = ('module_ports', 'module_drivers')
FORBIDDEN_ADDRESSES = (
    ('flash controller', 0x40022000, 0x40022400),
    ('option bytes', 0x1FFFF800, 0x1FFFF900),
)
BAY_PINS = ('EXTMODULE_PWR_GPIO', 'EXTMODULE_EN_GPIO')
# As GPIO_PIN() makes them
PINS = {0x40010C08: 'PB8, supply of the bay',
        0x4001100F: 'PC15, supply of the bay'}
# The functions that use them; pollKeys() only reads them for RtDiag
PIN_CODE = ('boardInit', 'baySetPower', 'pollKeys')
MODULE_PIN = 0x40010C09  # PB9
# What sends at the ports of the internal module and of the bay, in this order
SENDERS = (('moduleSend',), ('bayMultiSend', 'moduleSend'))


def tool(name):
    path = shutil.which('arm-none-eabi-' + name,
                        path=os.environ['PATH'] +
                        ':/opt/gcc-arm-none-eabi/bin')
    if not path:
        sys.exit('arm-none-eabi-%s not found' % name)
    return path


def forbidden(value):
    for name, start, end in FORBIDDEN_ADDRESSES:
        if start <= value < end:
            return name
    return None


def linked_objects(text):
    """name -> bytes in flash or RAM. Removed sections have the address 0."""
    text = text[text.index('Linker script and memory map'):]
    sizes = {}
    for m in re.finditer(r'\s0x([0-9a-f]{8,16})\s+0x([0-9a-f]+)\s+(\S+)$', text,
                         re.M):
        address, size = int(m.group(1), 16), int(m.group(2), 16)
        if address >= APP and size:
            name = m.group(3)
            sizes[name] = sizes.get(name, 0) + size
    return sizes


def check_bay_source():
    """Which functions switch the supply of the bay, from the source"""
    errors = []
    board = os.path.join(SRC, 'targets/ax12')
    with open(os.path.join(board, 'rt_board.cpp')) as f:
        source = f.read()
    m = re.search(r'static void baySetPower\(uint8_t on\)\n\{\n  if \(on\) \{\n'
                  r'(.*?)  \} else \{\n(.*?)  \}\n', source, re.S)
    for i, call in enumerate(('gpio_set', 'gpio_clear')):
        lines = m.group(i + 1).split() if m else []
        if sorted(lines) != sorted('%s(%s);' % (call, p) for p in BAY_PINS):
            errors.append('baySetPower() does not %s exactly PB8 and PC15' %
                          ('switch on', 'switch off')[i])
    # The programs in the subdirectories are not part of the firmware
    for name in sorted(os.listdir(board)):
        if not name.endswith(('.cpp', '.h')):
            continue
        with open(os.path.join(board, name)) as f:
            text = f.read()
        if m and name == 'rt_board.cpp':
            text = text.replace(m.group(0), '\n' * m.group(0).count('\n'))
        for n, line in enumerate(text.splitlines(), 1):
            pin = next((p for p in BAY_PINS if p in line), None)
            if pin and not re.match(
                    r'#define %s |\s*(//|gpio_clear\(%s\)|gpio_init\(%s,|'
                    r'.*\bgpio_read\(%s\) \?)' % (pin, pin, pin, pin), line):
                errors.append('%s:%d uses %s' % (name, n, pin))
    return errors


def main(build):
    errors = []
    base = os.path.join(build, 'firmware')
    with open(base + '.bin', 'rb') as f:
        image = f.read()
    # Make starts the linker in radio/src, Ninja in the build directory
    linker_map = base + '.map'
    if not os.path.exists(linker_map):
        linker_map = os.path.join(build, 'radio/src/firmware.map')
    with open(linker_map, errors='replace') as f:
        objects = linked_objects(f.read())
    if len(objects) < 50:
        errors.append('the map file was not understood')
    for name, size in objects.items():
        if any(x in name for x in FORBIDDEN_CODE):
            errors.append('%s is in the image (%d bytes)' % (name, size))

    symbols = {}
    for line in subprocess.run([tool('nm'), '-S', base + '.elf'], check=True,
                               stdout=subprocess.PIPE,
                               text=True).stdout.splitlines():
        words = line.split()
        if len(words) >= 3 and len(words[0]) == 8:
            symbols[words[-1]] = int(words[0], 16)

    def word(address):
        return struct.unpack_from('<I', image, address - APP)[0]

    if image[symbols['_n_modules'] - APP] != len(SENDERS):
        errors.append('the list of modules has not exactly two modules')
    for i, senders in enumerate(SENDERS):
        # etx_module_t, etx_module_port_t, etx_serial_driver_t
        module = word(symbols['_modules'] + 4 * i)
        if image[module + 12 - APP] != len(senders):
            errors.append('module %d has not exactly %d port(s)' %
                          (i, len(senders)))
        for j, name in enumerate(senders):
            send = [v for k, v in symbols.items() if name in k]
            driver = word(word(module) + 16 * j + 4)
            if word(driver + 8) or [word(driver + 12) & ~1] != send:
                errors.append('port %d of module %d does not send with %s()' %
                              (j, i, name))

    for at in range(0, len(image) - 3, 2):
        name = forbidden(struct.unpack_from('<I', image, at)[0])
        if name:
            errors.append('%08X: address of %s' % (APP + at, name))
    low = {}
    pairs = 0
    function = ''
    module_pin = False
    bay_pins = set()
    for line in subprocess.run([tool('objdump'), '-d', '--no-show-raw-insn',
                                base + '.elf'], check=True,
                               stdout=subprocess.PIPE,
                               text=True).stdout.splitlines():
        m = re.match(r'[0-9a-f]+ <(.*)>:', line)
        if m:
            function = m.group(1)
        m = re.search(r'\.word\s+0x([0-9a-f]{8})', line)
        if m:
            value = int(m.group(1), 16)
            if value in PINS:
                if not any(name in function for name in PIN_CODE):
                    errors.append('%s uses %s' % (function, PINS[value]))
                if 'baySetPower' in function:
                    bay_pins.add(value)
            module_pin |= value == MODULE_PIN and 'moduleSetPower' in function
        m = re.search(r'\b(movw|movt)\s+(\w+), #(\d+)', line)
        if not m:
            continue
        op, reg, value = m.group(1), m.group(2), int(m.group(3))
        if op == 'movw':
            low[reg] = value
            continue
        pairs += 1
        # Without the matching movw, any low half counts
        for _, start, end in FORBIDDEN_ADDRESSES:
            if value == start >> 16 and (reg not in low or
                                         start <= value << 16 | low[reg] < end):
                errors.append('movt: ' + line.strip())

    if not module_pin:
        errors.append('moduleSetPower() does not use PB9')

    if bay_pins != set(PINS):
        errors.append('baySetPower() does not use PB8 and PC15')
    errors += check_bay_source()

    print('%d linked objects, %d bytes of code and constants, '
          '%d movt instructions looked at' % (len(objects), len(image), pairs))
    for error in errors:
        print('ERROR: ' + error)
    if not errors:
        print('ok: nothing uses the flash controller or the option bytes, two '
              'modules in the list, the frames to both are checked, both supply '
              'pins of the bay are switched together')
    return 1 if errors else 0


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1]))
