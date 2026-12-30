#!/usr/bin/env python3
"""Shows from the linked RT firmware that only its flash driver can write flash,
and that it compares the address first, that only the internal module and the
one in the bay have a port, and that nothing but moduleSend() sends to them.

usage: check_image.py BUILD_DIR   (with firmware.elf, firmware.bin, firmware.map)

  - only four functions of the flash driver use the flash controller. The two
    that erase and program compare the address with the bounds of RT_STORE
    first. This does not show where they write after that: run.sh
    does, from the same source.
  - no address of the option bytes, neither as a constant nor built by movw/movt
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
STORE = 0x08038800
STORE_END = 0x0803D800
FORBIDDEN_CODE = ('module_ports', 'module_drivers')
CONTROLLER = 'flash controller'
FLASH_CODE = ('_ZL7_unlockv', '_ZL10_wait_donev', '_ZL23at32_flash_erase_sectorm',
              '_ZL18at32_flash_programmPvm')
FORBIDDEN_ADDRESSES = (
    (CONTROLLER, 0x40022000, 0x40022400),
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


def check_bounds(name, code):
    """The function has to compare the address with the bounds before it unlocks
    the controller. The code after that is not looked at."""
    code = code.partition('<_ZL7_unlockv>')
    m = re.search(r'add\.w (r\d+), r0, #(\d+)\nsub\.w \1, \1, #(\d+)\n'
                  r'cmp\.w \1, #(\d+)\nbcs', code[0])
    ok = code[1] and m
    if ok:
        start = int(m.group(3)) - int(m.group(2)) & 0xFFFFFFFF
        ok = (start, start + int(m.group(4))) == (STORE, STORE_END)
    if ok and 'program' in name:  # the length, too
        m = re.search(r'rsb (r\d+), r0, #(\d+)\nadd\.w \1, \1, #(\d+)\n'
                      r'cmp r2, \1\nbhi', code[0])
        ok = m and int(m.group(2)) + int(m.group(3)) == STORE_END
    return [] if ok else ['%s: no comparison with %08X and %08X found' %
                          (name, STORE, STORE_END)]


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
    flash_code = []  # (start, end)
    for line in subprocess.run([tool('nm'), '-S', base + '.elf'], check=True,
                               stdout=subprocess.PIPE,
                               text=True).stdout.splitlines():
        words = line.split()
        if len(words) >= 3 and len(words[0]) == 8:
            symbols[words[-1]] = int(words[0], 16)
        if words[-1] in FLASH_CODE:
            start = int(words[0], 16)
            flash_code.append((start, start + int(words[1], 16)))
    if len(flash_code) != len(FLASH_CODE):
        errors.append('the functions of the flash driver were not found')
    if not any('flashFindDriver' in name for name in symbols):
        errors.append('the store of the RT was not found')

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
        if name and not (name == CONTROLLER and
                         any(a <= APP + at < b for a, b in flash_code)):
            errors.append('%08X: address of %s' % (APP + at, name))
    low = {}
    pairs = 0
    function = ''
    code = dict.fromkeys(FLASH_CODE, '')
    module_pin = False
    bay_pins = set()
    for line in subprocess.run([tool('objdump'), '-d', '--no-show-raw-insn',
                                base + '.elf'], check=True,
                               stdout=subprocess.PIPE,
                               text=True).stdout.splitlines():
        m = re.match(r'[0-9a-f]+ <(.*)>:', line)
        if m:
            function = m.group(1)
        if function in code:
            # only the instruction and its operands
            code[function] += ' '.join(line.split('\t')[1:3]).strip() + '\n'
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

    for name in FLASH_CODE[2:]:
        errors += check_bounds(name, code[name])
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
        print('ok: only the flash driver uses the flash controller, erase and '
              'program compare the address with %08X-%08X first (where they '
              'write: tests/run.sh), no option bytes, two modules in the '
              'list, the frames to both are checked, both supply pins of the '
              'bay are switched together' %
              (STORE, STORE_END - 1))
    return 1 if errors else 0


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1]))
