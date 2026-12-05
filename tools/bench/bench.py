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

"""
EdgeTX on-radio benchmark runner.

Drives a radio running a PERF_PROBES firmware over its USB serial CLI:
uploads files, loads a model, runs a scenario (idle, flight mode changes)
and collects the "perf" probe statistics as JSON. "series" runs several
fixtures and scenarios into a directory; "compare" compares two result
files or two series.

A fixture (fixtures/*.json) names a model and the switch and stick
positions selecting its flight modes; the runner injects them through the
CLI ("switch", "stick") and checks each one reaches its flight mode.

Radio setup: USB mode "Serial" with the USB-VCP port set to "CLI", and no
radio startup warnings (e.g. "Check RTC" off): the CLI only starts once
they are cleared. Model startup checks are removed by the runner.

Several radios: "ports" lists them with their physical USB port
("location"), which they keep in DFU mode, unlike the serial number (all
radios of the same H7 revision share the ST ROM DFU one, which EdgeTX
copies). Select one with --location (or --port). With an rdfu that has
--location (0.7.4+), radios flash in parallel; with an older one, they take
turns, since it refuses to run with several DFU devices.

Examples:
  bench.py ports
  bench.py run --fixture fixtures/esoarplus.json --scenario fm \\
      --label main -o main.json
  bench.py run --fixture fixtures/esoarplus.json --scenario fade ...
  bench.py run --flash firmware.bin --fixture ... -o pr.json
  bench.py compare main.json pr.json
  bench.py --location 1-1 series --flash fw.bin --flash-addr 0x90000000 \\
      --flash-skip 0 --label pr -o results/
  bench.py compare results/main results/pr

See README.md.
"""

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import time

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # "compare" works without pyserial
    serial = list_ports = None

# EdgeTX USB serial port (ST VCP IDs)
USB_VID, USB_PID = 0x0483, 0x5740
PROMPT = b"\r\n> "
FPUT_MAX = 4096  # CLI_FPUT_MAX
# the models list only scans model<digits>.yml; two names so that the
# upload never overwrites the loaded model
BENCH_MODEL_FILES = ("model900.yml", "model901.yml")
SWITCH_POSITIONS = ("up", "mid", "down")
# idle: inputs held; fm: flight mode changes; fade: the same with every
# flight mode fading in/out (--fade, default 1 s)
SCENARIOS = ("idle", "fm", "fade")

PERF_LINE = re.compile(
    r"^(\S+)\s+(\d+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+(\d+):([\d,]+)$")
PERF_COUNTER = re.compile(r"^(\S+)\s+(\d+)$")
PERF_HEADER = re.compile(
    r"^perf: (\d+) MHz, ([\d.]+) s since reset, cpu load (\d+)%")


class CliError(Exception):
    pass


def find_port(location=None):
    """The radio's serial port: the first one found, or the one plugged into
    the physical USB port `location` (e.g. '1-2.3', see `ports`)."""
    for p in list_ports.comports():
        if p.vid == USB_VID and p.pid == USB_PID:
            if location is None or p.location == location:
                return p.device
    return None


def port_location(port):
    """Physical USB port of a serial port, which the radio keeps in DFU mode
    (USB serial numbers are no use there: all radios with the same H7
    revision share the ST ROM DFU one)."""
    for p in list_ports.comports():
        if p.device == port:
            return p.location
    return None


def port_product(port):
    """The USB product name of the serial port, e.g. 'RadioMaster TX15 Serial
    Port', or an empty string."""
    for p in list_ports.comports():
        if p.device == port:
            return p.product or p.description or ""
    return ""


def load_radios():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "radios.json")
    with open(path) as f:
        return {k: v for k, v in json.load(f).items() if not k.startswith("_")}


def radio_remap(args, port):
    """The control renames for this radio: its radios.json profile (from
    --radio, or found by USB product name), then --remap on top."""
    radios = load_radios()
    name = args.radio
    if name is None:
        product = port_product(port)
        name = next((n for n, r in radios.items()
                     if r.get("usb") and r["usb"] in product), None)
    elif name not in radios:
        sys.exit(f"--radio {name}: not in radios.json ({', '.join(radios)})")
    remap = dict(radios[name]["remap"]) if name else {}
    for spec in args.remap or []:
        src, _, dst = spec.partition("=")
        if not dst:
            sys.exit(f"--remap {spec}: expected FROM=TO")
        remap[src] = dst
    return name, remap


def remap_model_yaml(text, remap):
    """Renames the physical controls the model reads (input sources)."""
    if not remap:
        return text
    def sub(m):
        return m.group(1) + remap.get(m.group(2), m.group(2))
    return re.sub(r"^(\s*(?:- )?srcRaw: )(\S+)$", sub, text, flags=re.M)


def remap_fixture(fixture, remap):
    def inputs(d):
        return {remap.get(k, k): v for k, v in d.items()}
    if "inputs" in fixture:
        fixture["inputs"] = inputs(fixture["inputs"])
    for step in fixture.get("flight_modes", []):
        step["inputs"] = inputs(step.get("inputs", {}))


def wait_for_port(timeout, location=None):
    end = time.time() + timeout
    while time.time() < end:
        port = find_port(location)
        if port:
            return port
        time.sleep(0.5)
    return None


class Radio:
    def __init__(self, port):
        self.ser = serial.Serial(port, 115200, timeout=0.2)
        self.injected = {}  # name -> "switch" or "stick"
        self.values = {}    # name -> injected value
        self.ser.reset_input_buffer()
        # flush any half-typed line and check the CLI answers
        self.cmd("", timeout=2)

    def close(self):
        self.ser.close()

    def _read_until_prompt(self, timeout):
        buf = b""
        end = time.time() + timeout
        while time.time() < end:
            # what has arrived, at least one byte: returns at the prompt
            # instead of waiting for the serial timeout
            buf += self.ser.read(max(1, self.ser.in_waiting))
            if buf.endswith(PROMPT) or buf == b"> ":
                return buf
        raise CliError(f"no prompt after {timeout} s, got: {buf[-200:]!r}")

    def cmd(self, line, timeout=5, data=None):
        """Runs a CLI command, returns its output lines (without the echo)."""
        self.ser.write(line.encode() + b"\r\n")
        if data is not None:
            self.ser.write(data)
        out = self._read_until_prompt(timeout)
        lines = out.decode(errors="replace").replace("\r", "").split("\n")
        # drop the echoed command and the prompt
        if lines and lines[0].strip() == line.strip():
            lines = lines[1:]
        return [l for l in lines if l not in ("> ", ">", "")]

    def cmd_ok(self, line, timeout=5, data=None):
        out = self.cmd(line, timeout, data)
        if not out or not out[-1].startswith("OK"):
            raise CliError(f"{line.split()[0]}: {out}")
        return out

    def has_command(self, name):
        out = self.cmd(f"help {name}")
        return bool(out) and not out[0].startswith("Invalid command")

    def upload(self, local, remote):
        with open(local, "rb") as f:
            self.upload_bytes(f.read(), remote)

    def upload_bytes(self, data, remote):
        for off in range(0, max(len(data), 1), FPUT_MAX):
            chunk = data[off:off + FPUT_MAX]
            self.cmd_ok(f"fput {remote} {off} {len(chunk)}", timeout=10,
                        data=chunk)

    def model(self, filename):
        self.cmd_ok(f"model {filename}", timeout=15)

    def current_model(self):
        out = self.cmd("model")
        return out[0].strip() if out else ""

    def load_model(self, text):
        """Uploads the model YAML text and loads it."""
        current = self.current_model()
        name = next(f for f in BENCH_MODEL_FILES if f != current)
        self.upload_bytes(text.encode(), f"/MODELS/{name}")
        self.model(name)

    def set_input(self, name, value):
        """Injects a switch position (up/mid/down) or a stick/pot value
        (-100..100); "off" releases it."""
        kind = "switch" if value in SWITCH_POSITIONS else "stick"
        if value == "off":
            kind = self.injected.pop(name, None)
            self.values.pop(name, None)
            if not kind:
                return
        out = self.cmd(f"{kind} {name} {value}")
        if out:
            raise CliError(f"{kind} {name} {value}: {out}")
        if value != "off":
            self.injected[name] = kind
            self.values[name] = value

    def set_inputs(self, inputs):
        for name, value in inputs.items():
            self.set_input(name, value)

    def release_inputs(self):
        for name in list(self.injected):
            self.set_input(name, "off")

    def fm(self):
        out = self.cmd("fm")
        return int(out[0].split()[0])

    def perf_reset(self):
        self.cmd("perf reset")

    def perf(self):
        out = self.cmd("perf", timeout=5)
        res: dict = {"probes": {}, "counters": {}}
        for line in out:
            m = PERF_HEADER.match(line)
            if m:
                res["mhz"] = int(m.group(1))
                res["seconds"] = float(m.group(2))
                res["cpu_load"] = int(m.group(3))
                continue
            if "cycle counter stopped" in line:
                res["counter_stopped"] = True
                continue
            m = PERF_LINE.match(line)
            if m:
                res["probes"][m.group(1)] = {
                    "count": int(m.group(2)),
                    "min_us": float(m.group(3)),
                    "avg_us": float(m.group(4)),
                    "max_us": float(m.group(5)),
                    "hist_first": int(m.group(6)),
                    "hist": [int(c) for c in m.group(7).split(",")],
                }
                continue
            m = PERF_COUNTER.match(line)
            if m:
                res["counters"][m.group(1)] = int(m.group(2))
        if "mhz" not in res:
            raise CliError(f"perf: unexpected output {out[:3]}")
        return res


def bench_model_yaml(text, fade=None):
    """The model without its startup checks, so that the radio boots straight
    to the CLI while it is the current model (e.g. after flashing). With
    fade, every flight mode gets that fade in/out time (1/10 s)."""
    set_keys = {
        "disableThrottleWarning": "1",
        "displayChecklist": "0",
        "potsWarnMode": "WARN_OFF",
    }
    drop_keys = ("switchWarning", "switchWarningState")
    out, seen, dropping, in_fm = [], set(), False, False
    for line in text.splitlines():
        top = line[:1] not in (" ", "-", "") and ":" in line
        if top:
            key = line.split(":", 1)[0]
            dropping = key in drop_keys
            if dropping:
                continue
            if key in set_keys:
                line = f"{key}: {set_keys[key]}"
                seen.add(key)
        elif dropping:
            continue  # nested lines of a dropped key
        # failsafe not set on a module
        line = line.replace("failsafeMode: NOT_SET", "failsafeMode: HOLD")
        if top:
            in_fm = key == "flightModeData"
        elif fade is not None and in_fm:
            line = re.sub(r"^(\s+fade(?:In|Out): ).*", rf"\g<1>{fade}", line)
        out.append(line)
    out += [f"{k}: {v}" for k, v in set_keys.items() if k not in seen]
    return "\n".join(out) + "\n"


_rdfu_location = None


def rdfu_location_args(location):
    """rdfu arguments selecting the DFU device on `location`, if this rdfu
    can (0.7.4+)."""
    global _rdfu_location
    if _rdfu_location is None:
        out = subprocess.run(["rdfu", "list", "--help"], capture_output=True,
                             text=True)
        _rdfu_location = "--location" in out.stdout
    return ["--location", location] if _rdfu_location and location else []


def first_dfu_segment(location=None):
    """Start address of the first memory segment of the DFU device, if any."""
    out = subprocess.run(["rdfu", "list", *rdfu_location_args(location)],
                         capture_output=True, text=True)
    m = re.search(r"^\s+(0x[0-9a-fA-F]{8})\s", out.stdout, re.M)
    return int(m.group(1), 16) if m else None


def flash(radio, image, addr, skip, timeout=90):
    """Zero-touch flash: CLI 'reboot dfu', rdfu write, wait for the CLI.
    The radio is followed by its physical USB port. An rdfu that cannot
    select a device by port refuses to run with several DFU devices: radios
    benchmarked in parallel then flash one at a time."""
    location = port_location(radio.ser.port)
    if rdfu_location_args(location):
        return _flash(radio, image, addr, skip, timeout, location)
    import fcntl
    with open(os.path.join(tempfile.gettempdir(), "bench-flash.lock"), "w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        return _flash(radio, image, addr, skip, timeout, location)


def _flash(radio, image, addr, skip, timeout, location):
    with open(image, "rb") as f:
        data = f.read()[skip:]
    with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as f:
        f.write(data)
        app = f.name

    radio.ser.write(b"reboot dfu\r\n")
    radio.close()

    # the EdgeTX bootloader exposes the firmware area only: a device starting
    # elsewhere (e.g. the ST ROM bootloader at 0x08000000) is not it
    end = time.time() + 20
    while time.time() < end:
        start = first_dfu_segment(location)
        if start == addr:
            break
        time.sleep(0.5)
    else:
        raise CliError(f"no EdgeTX DFU device (first segment: {start})")

    print(f"flashing {image} ({len(data)} bytes @ 0x{addr:08x})",
          file=sys.stderr)
    try:
        subprocess.run(["rdfu", "write", *rdfu_location_args(location),
                        "-s", f"0x{addr:08x}", app],
                       check=True, stdout=subprocess.DEVNULL)
    finally:
        os.unlink(app)

    port = wait_for_port(timeout, location)
    if not port:
        raise CliError("radio did not come back (startup warnings?)")
    time.sleep(1)
    return Radio(port)


def apply_step(radio, fixture, step):
    """Moves the inputs to the step's flight mode: the step's own inputs
    first, then the fixture's base inputs, and only those that change.
    Setting them in another order can pass through other flight modes for
    a few tens of ms, each of which starts its own fade."""
    target = dict(step.get("inputs", {}))
    for name, value in fixture.get("inputs", {}).items():
        target.setdefault(name, value)
    for name, value in target.items():
        if radio.values.get(name) != value:
            radio.set_input(name, value)


def check_flight_modes(radio, fixture):
    """Goes through the flight mode steps once, checking each one."""
    for step in fixture["flight_modes"]:
        apply_step(radio, fixture, step)
        end = time.time() + 2
        while (fm := radio.fm()) != step["fm"] and time.time() < end:
            time.sleep(0.1)
        if fm != step["fm"]:
            raise CliError(f"{step.get('name', step['inputs'])}: flight mode "
                           f"{fm}, expected {step['fm']}")


def run_scenario(radio, fixture, args):
    steps = fixture.get("flight_modes") or [{}]

    if args.scenario == "idle":
        apply_step(radio, fixture, steps[0])
        time.sleep(args.settle)
        radio.perf_reset()
        time.sleep(args.duration)
        return radio.perf()

    if args.scenario in ("fm", "fade"):
        if len(steps) < 2:
            sys.exit("scenario fm: the fixture has no flight mode steps")
        check_flight_modes(radio, fixture)
        apply_step(radio, fixture, steps[0])
        time.sleep(args.settle)
        radio.perf_reset()
        end = time.time() + args.duration
        i = 0
        while time.time() < end:
            i += 1
            apply_step(radio, fixture, steps[i % len(steps)])
            time.sleep(args.fm_interval)
        res = radio.perf()
        res["fm_changes"] = i
        return res

    raise ValueError(args.scenario)


def scenario_fade(args):
    """Flight mode fade time (1/10 s) set in the model, if any."""
    if args.fade is not None:
        return args.fade
    return 10 if args.scenario == "fade" else None


def load_fixture(args):
    """The fixture, or one made of --model alone."""
    if args.fixture:
        # accept the model YAML or a bare name for the fixture JSON
        stem, ext = os.path.splitext(args.fixture)
        if ext != ".json":
            args.fixture = stem + ".json"
        with open(args.fixture) as f:
            fixture = json.load(f)
        base = os.path.dirname(os.path.abspath(args.fixture))
        fixture["model"] = os.path.join(base, fixture["model"])
        fixture["name"] = os.path.splitext(os.path.basename(args.fixture))[0]
        return fixture
    if args.model:
        return {"name": os.path.basename(args.model), "model": args.model}
    return {"name": None}


def fixture_dir():
    return os.path.join(os.path.dirname(os.path.abspath(__file__)), "fixtures")


def open_radio(args):
    """Connects to the radio, flashes it if asked, and checks its CLI."""
    port = args.port or find_port(args.location)
    if not port:
        sys.exit("no EdgeTX USB serial port (USB mode 'Serial', port 'CLI'?)")
    radio_name, remap = radio_remap(args, port)
    if remap:
        print(f"radio {radio_name or '?'}: remap "
              + ", ".join(f"{k}->{v}" for k, v in remap.items()), file=sys.stderr)
    radio = Radio(port)
    try:
        if args.flash:
            radio = flash(radio, args.flash, args.flash_addr, args.flash_skip)
        for cmd in ("perf", "fput", "model", "switch", "stick", "fm"):
            if not radio.has_command(cmd):
                sys.exit(f"CLI has no '{cmd}' command: PERF_PROBES firmware?")
        for spec in args.upload or []:
            local, remote = spec.split(":", 1)
            radio.upload(local, remote)
    except BaseException:
        radio.close()
        raise
    return radio, radio_name, remap


def measure(radio, fixture, args, radio_name, remap):
    """Loads the fixture's model and runs the scenario: the result dict."""
    fixture = json.loads(json.dumps(fixture))  # remapped copy
    remap_fixture(fixture, remap)
    if fixture.get("model"):
        with open(fixture["model"]) as f:
            text = remap_model_yaml(f.read(), remap)
            radio.load_model(bench_model_yaml(text, scenario_fade(args)))
    runs = []
    try:
        for n in range(args.repeat):
            res = run_scenario(radio, fixture, args)
            runs.append(res)
            mix = res["probes"].get("mixer", {})
            print(f"{fixture['name']} {args.scenario}: run {n + 1}/{args.repeat}: "
                  f"mixer avg {mix.get('avg_us', 0):.1f} us, "
                  f"max {mix.get('max_us', 0):.1f} us, "
                  f"cpu load {res['cpu_load']}%", file=sys.stderr)
    finally:
        radio.release_inputs()
    return {
        "label": args.label,
        "fixture": fixture["name"],
        "scenario": args.scenario,
        "radio": radio_name,
        "remap": remap,
        "params": {k: getattr(args, k) for k in (
            "duration", "settle", "fm_interval")} | {"fade": scenario_fade(args)},
        "runs": runs,
    }


def write_result(result, path):
    text = json.dumps(result, indent=1)
    if path:
        with open(path, "w") as f:
            f.write(text + "\n")
    else:
        print(text)


def cmd_run(args):
    fixture = load_fixture(args)
    radio, radio_name, remap = open_radio(args)
    try:
        result = measure(radio, fixture, args, radio_name, remap)
    finally:
        radio.close()
    write_result(result, args.output)


def cmd_series(args):
    """Every fixture x scenario on one firmware, into <output>/<label>/."""
    if not args.label:
        sys.exit("series: --label is required (the results directory name)")
    names = args.fixtures.split(",") if args.fixtures else sorted(
        f[:-5] for f in os.listdir(fixture_dir()) if f.endswith(".json"))
    out = os.path.join(args.output, args.label)
    os.makedirs(out, exist_ok=True)
    radio, radio_name, remap = open_radio(args)
    try:
        for name in names:
            args.fixture = name if os.sep in name else os.path.join(
                fixture_dir(), name)
            fixture = load_fixture(args)
            for scenario in args.scenarios.split(","):
                args.scenario = scenario
                if scenario != "idle" and len(fixture.get("flight_modes", [])) < 2:
                    continue  # no flight modes to change
                result = measure(radio, fixture, args, radio_name, remap)
                write_result(result, os.path.join(
                    out, f"{fixture['name']}-{scenario}.json"))
    finally:
        radio.close()


def merged(result):
    """Probe stats over all runs: count summed, min/max over runs, avg
    weighted by count."""
    out = {}
    for run in result["runs"]:
        for name, s in run["probes"].items():
            m = out.setdefault(name, {"count": 0, "sum": 0.0,
                                      "min_us": s["min_us"], "max_us": 0.0})
            m["count"] += s["count"]
            m["sum"] += s["avg_us"] * s["count"]
            m["min_us"] = min(m["min_us"], s["min_us"])
            m["max_us"] = max(m["max_us"], s["max_us"])
    for m in out.values():
        m["avg_us"] = m["sum"] / m["count"] if m["count"] else 0.0
    return out


def merged_counters(result):
    """Event counters summed over all runs."""
    out = {}
    for run in result["runs"]:
        for name, n in run.get("counters", {}).items():
            out[name] = out.get(name, 0) + n
    return out


def cmd_ports(args):
    for p in list_ports.comports():
        if p.vid == USB_VID and p.pid == USB_PID:
            print(f"{p.device}  location={p.location}  serial={p.serial_number}"
                  f"  {p.product or ''}")
    out = subprocess.run(["rdfu", "list"], capture_output=True, text=True)
    for line in out.stdout.splitlines():
        if line.startswith("Bus "):
            print(f"DFU: {line}")


def cmd_compare(args):
    if os.path.isdir(args.a) and os.path.isdir(args.b):
        return compare_series(args)
    a_res = json.load(open(args.a))
    b_res = json.load(open(args.b))
    a, b = merged(a_res), merged(b_res)
    la = a_res.get("label") or args.a
    lb = b_res.get("label") or args.b

    def pct(x, y):
        return f"{(y - x) / x * 100:+6.1f}%" if x else "      "

    print(f"{'probe':18} {'avg ' + la:>14} {'avg ' + lb:>14} {'':7}"
          f" {'max ' + la:>14} {'max ' + lb:>14}")
    for name in a:
        if name not in b:
            continue
        x, y = a[name], b[name]
        print(f"{name:18} {x['avg_us']:14.1f} {y['avg_us']:14.1f} "
              f"{pct(x['avg_us'], y['avg_us'])} {x['max_us']:14.1f} "
              f"{y['max_us']:14.1f} {pct(x['max_us'], y['max_us'])}")
    ca, cb = merged_counters(a_res), merged_counters(b_res)
    common = [n for n in ca if n in cb]
    if common:
        print(f"\n{'counter':18} {la:>14} {lb:>14}")
        for name in common:
            print(f"{name:18} {ca[name]:14d} {cb[name]:14d}")


def compare_series(args):
    """Markdown table of one probe over two series directories."""
    files = sorted(f for f in os.listdir(args.a)
                   if f.endswith(".json") and os.path.exists(
                       os.path.join(args.b, f)))
    la, lb = os.path.basename(os.path.normpath(args.a)), \
        os.path.basename(os.path.normpath(args.b))
    print(f"`{args.probe}` avg / max per cycle, µs\n")
    print(f"| case | {la} | {lb} |")
    print("|---|---:|---:|")
    for f in files:
        a = merged(json.load(open(os.path.join(args.a, f)))).get(args.probe)
        b = merged(json.load(open(os.path.join(args.b, f)))).get(args.probe)
        if not a or not b:
            continue
        pct = (b["avg_us"] - a["avg_us"]) / a["avg_us"] * 100
        print(f"| {f[:-5]} | {a['avg_us']:.0f} / {a['max_us']:.0f} "
              f"| {b['avg_us']:.0f} / {b['max_us']:.0f} ({pct:+.0f}%) |")


def main():
    ap = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="serial port (default: find the radio)")
    ap.add_argument("--location", help="physical USB port of the radio, e.g. "
                    "'1-2.3' (see 'ports'), kept in DFU mode")
    sub = ap.add_subparsers(dest="command", required=True)

    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--flash", help="flash this firmware first (zero-touch DFU)")
    common.add_argument("--flash-addr", type=lambda s: int(s, 0), default=0x08020000,
                        help="DFU write address (default: 0x08020000, F4 radios; "
                             "H7 radios: 0x90000000 with --flash-skip 0)")
    common.add_argument("--flash-skip", type=lambda s: int(s, 0), default=0x20000,
                        help="bytes to skip in the image, i.e. the embedded "
                             "bootloader (default: 128 KB)")
    common.add_argument("--upload", action="append", metavar="LOCAL:REMOTE",
                        help="upload a file to the SD card (repeatable)")
    common.add_argument("--radio", help="radios.json profile (default: found by "
                        "the USB product name)")
    common.add_argument("--remap", action="append", metavar="FROM=TO",
                        help="rename a control the fixture uses, e.g. SH=SW1")
    common.add_argument("--fade", type=int,
                        help="set every flight mode's fade in/out (1/10 s); "
                             "scenario 'fade' defaults to 10")
    common.add_argument("--duration", type=float, default=20,
                        help="measurement duration in seconds")
    common.add_argument("--settle", type=float, default=3,
                        help="seconds to wait before resetting the probes")
    common.add_argument("--fm-interval", type=float, default=2,
                        help="seconds between flight mode changes")
    common.add_argument("--repeat", type=int, default=1)
    common.add_argument("--label", help="name of this firmware in comparisons")

    r = sub.add_parser("run", parents=[common], help="run a benchmark")
    r.add_argument("--fixture", help="fixture JSON (model and flight modes)")
    r.add_argument("--model", help="model YAML to upload and load (no fixture)")
    r.add_argument("--scenario", choices=SCENARIOS, default="idle")
    r.add_argument("-o", "--output", help="JSON result file (default: stdout)")
    r.set_defaults(func=cmd_run)

    se = sub.add_parser("series", parents=[common],
                        help="run fixtures x scenarios into <output>/<label>/")
    se.add_argument("--fixtures", help="comma-separated fixture names "
                    "(default: all in fixtures/)")
    se.add_argument("--scenarios", default=",".join(SCENARIOS),
                    help="comma-separated scenarios (default: all)")
    se.add_argument("-o", "--output", required=True, help="results directory")
    se.set_defaults(func=cmd_series, fixture=None, model=None)

    sub.add_parser("ports", help="list radios: serial port, physical USB "
                   "port (location), serial number").set_defaults(func=cmd_ports)

    c = sub.add_parser("compare", help="compare two result files, or two "
                       "series directories (markdown table)")
    c.add_argument("a")
    c.add_argument("b")
    c.add_argument("--probe", default="mixer",
                   help="probe for series tables (default: mixer)")
    c.set_defaults(func=cmd_compare)

    args = ap.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
