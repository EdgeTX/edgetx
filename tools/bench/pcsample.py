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

"""Statistical profiler: polls the Cortex-M DWT_PCSR register through a
J-Link while the radio runs (the core is never halted), then maps the
sampled PCs to functions with the firmware ELF.

    pcsample.py --device STM32H750VB --elf firmware.elf --seconds 10

Needs pylink-square and arm-none-eabi-nm. Attaching the J-Link may stop
the DWT cycle counter used by the perf probes: don't trust perf numbers
taken while (or after) sampling without a reboot.
"""

import argparse
import bisect
import collections
import json
import subprocess
import sys
import time

DWT_PCSR = 0xE000101C


def load_symbols(elf):
    """Sorted (start, end, name) of the function symbols in the ELF."""
    out = subprocess.run(
        ["arm-none-eabi-nm", "-S", "-C", "--defined-only", elf],
        check=True, capture_output=True, text=True).stdout
    syms = []
    for line in out.splitlines():
        parts = line.split(maxsplit=3)
        if len(parts) != 4 or parts[2] not in "tTwW":
            continue
        start, size = int(parts[0], 16) & ~1, int(parts[1], 16)
        if size:
            syms.append((start, start + size, parts[3]))
    syms.sort()
    return syms


def symbolize(syms):
    starts = [s[0] for s in syms]
    def lookup(pc):
        i = bisect.bisect_right(starts, pc) - 1
        if i >= 0 and pc < syms[i][1]:
            return syms[i][2]
        return f"?{pc:08x}"
    return lookup


def sample(args):
    import pylink

    jl = pylink.JLink()
    jl.open(serial_no=args.serial)
    jl.set_tif(pylink.enums.JLinkInterfaces.SWD)
    jl.connect(args.device, speed=args.speed)
    pcs = collections.Counter()
    n = 0
    end = time.time() + args.seconds
    try:
        while time.time() < end:
            pc = jl.memory_read32(DWT_PCSR, 1)[0]
            if pc != 0xFFFFFFFF:  # core halted or sleeping
                pcs[pc & ~1] += 1
            n += 1
    finally:
        jl.close()
    return pcs, n


def main():
    ap = argparse.ArgumentParser(description=(__doc__ or "").split("\n\n")[0])
    ap.add_argument("--elf", required=True)
    ap.add_argument("--device", default="STM32H750VB")
    ap.add_argument("--serial", type=int, help="J-Link serial number")
    ap.add_argument("--speed", type=int, default=12000, help="SWD kHz")
    ap.add_argument("--seconds", type=float, default=10)
    ap.add_argument("--top", type=int, default=40)
    ap.add_argument("--load", help="read raw samples from this JSON")
    ap.add_argument("-o", "--output", help="save raw samples as JSON")
    args = ap.parse_args()

    if args.load:
        with open(args.load) as f:
            raw = json.load(f)
        pcs = collections.Counter({int(k, 16): v for k, v in raw["pcs"].items()})
        n = raw["reads"]
    else:
        t0 = time.time()
        pcs, n = sample(args)
        print(f"{n} reads in {time.time() - t0:.1f} s "
              f"({n / (time.time() - t0):.0f}/s)", file=sys.stderr)
        if args.output:
            with open(args.output, "w") as f:
                json.dump({"elf": args.elf, "reads": n,
                           "pcs": {f"{k:08x}": v for k, v in pcs.items()}}, f)

    lookup = symbolize(load_symbols(args.elf))
    funcs = collections.Counter()
    for pc, c in pcs.items():
        funcs[lookup(pc)] += c
    total = sum(funcs.values())
    print(f"{total} samples")
    for name, c in funcs.most_common(args.top):
        print(f"{c / total * 100:6.2f}%  {c:7d}  {name}")


if __name__ == "__main__":
    main()
