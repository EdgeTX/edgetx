# On-radio benchmarks

`bench.py` measures where the time goes on a real radio: it loads a model,
drives it through its flight modes over the USB serial CLI, and collects the
firmware's performance probes (mixer cycle and its parts, audio, UI...) as
JSON. Two firmware builds can then be compared on the same models.

`pcsample.py` is a statistical profiler over SWD, for finding out *which*
functions take the time once a probe shows *that* it is taken.

## Requirements

- A radio with a USB serial port and a firmware built with `PERF_PROBES`
  (see below).
- Python 3.9+ with [pyserial](https://pypi.org/project/pyserial/)
  (`compare` works without it).
- To flash from the runner (`--flash`): [rdfu](https://github.com/EdgeTX/rs-dfu)
  0.7.4 or later, and a bootloader with DFU support: the QSPI-based H7
  radios, or F429 radios (X10, X12S, TX16S...) whose bootloader and
  firmware are built with `-DBOOTLOADER_DFU=ON`. Without `--flash`, flash
  the radio any way you like.
- For `pcsample.py`: a J-Link, [pylink-square](https://pypi.org/project/pylink-square/)
  and `arm-none-eabi-nm`.

## Firmware

```
cmake -S . -B build-x10-perf -DPCB=X10 -DPERF_PROBES=ON
cmake --build build-x10-perf --target firmware
```

`PERF_PROBES` enables the probes, the CLI, and the CLI commands the runner
uses (`perf`, `fput`, `model`, `switch`, `stick`, `fm`). They are not in
normal builds. On F429 radios, add `-DBOOTLOADER_DFU=ON` for `--flash`
(the CLI's `reboot dfu`).

**Compare like with like.** Build every firmware of a comparison, including
the baseline, with the same toolchain and options. Code layout alone moves
the numbers on some radios (e.g. ±6% on the TX15 from a 64-byte shift), so
treat differences of a few percent with care and repeat runs.

## Radio setup

- USB mode "Serial", with the USB-VCP port set to "CLI" (radio settings,
  hardware).
- No radio startup warnings (e.g. turn "Check RTC" off): the CLI only
  starts once they are cleared. The runner removes the startup checks of
  the models it uploads.
- The runner uploads its models as `/MODELS/model900.yml` and
  `model901.yml` and loads them; it does not touch the other models.
  Loading models from the CLI is supported on colour radios only for now.

## Running

```
bench.py ports                          # radios found, with their USB port
bench.py run --fixture fixtures/esoarplus.json --scenario fm \
    --duration 15 --repeat 2 --label main -o main.json
bench.py run --flash fw.bin --fixture fixtures/esoarplus.json \
    --scenario fm --duration 15 --repeat 2 --label pr -o pr.json
bench.py compare main.json pr.json      # every probe, avg and max
```

Scenarios:

| scenario | what runs |
|---|---|
| `idle` | the inputs of the fixture's first flight mode, held |
| `fm` | a flight mode change every `--fm-interval` s (2 s), cycling through the fixture's flight modes, with the model's own fades (`--fade 0` for none) |
| `fade` | like `fm`, with every flight mode fading in and out over `--fade` (default 10 = 1 s) |

Before measuring, `fm` and `fade` step through the flight modes once and
check that each one is reached.

A series runs one firmware over several fixtures and scenarios, one result
file each in `<output>/<label>/`, and `compare` on two series directories
prints a markdown table:

```
bench.py series --flash main.bin --label main -o results/
bench.py series --flash pr.bin --label pr -o results/
bench.py compare results/main results/pr               # mixer cycle
bench.py compare results/main results/pr --probe mixer.eval
```

`series` takes the same options as `run`. `--fixtures esoarplus,f3f` and
`--scenarios idle,fm` restrict it. Fixtures without flight modes only run
`idle`.

### Flashing

`--flash` reboots the radio into its bootloader's DFU mode from the CLI,
writes the image with rdfu, and waits for the CLI to come back. The defaults
fit F4 radios (internal flash at `0x08020000`, skipping the 128 KB bootloader
in the image). For QSPI-based H7 radios, pass the raw firmware with
`--flash-addr 0x90000000 --flash-skip 0`.

### Several radios

`ports` shows each radio's physical USB port (`location`), which it keeps
in DFU mode. USB serial numbers can't tell radios apart there: all radios
of the same H7 revision share the ST ROM DFU one, which EdgeTX reuses.
Select a radio with `--location`, before the command:

```
bench.py --location 1-1 series --flash tx15.bin --flash-addr 0x90000000 \
    --flash-skip 0 --label pr -o results/tx15 &
bench.py --location 2-1 series --flash x10.bin --label pr -o results/x10 &
```

With rdfu 0.7.4 or later, radios flash in parallel; with an older one they
take turns, since it refuses to run with several DFU devices.

## Reading the results

Each probe reports count, min, average and max in µs, and a log2 histogram:
`hist_first` is the first non-empty bucket and `hist` the counts from
there, bucket b holding durations in [2^(b-1), 2^b) µs. The CLI command
`perf` prints the same live on the radio.

Main probes:

| probe | what it times |
|---|---|
| `mixer` | one mixer task cycle |
| `mixer.period` | mixer cycle start to start |
| `mixer.adc`, `mixer.switches` | reading the analog inputs and switches |
| `mixer.eval`, `mixer.eval_fade` | `evalMixes()`, outside and during flight mode fades |
| `mixer.ls`, `mixer.sf` | logical switches and special functions (every 10 ms) |
| `mixer.periodic`, `mixer.ls_tick` | 10 ms housekeeping, logical switch timers (every 100 ms) |
| `audio`, `ui`, `ui.gui`, `ui.lua`, `lcd.refresh` | the other tasks |

Things to know:

- The mixer runs every 4 ms by default, but logical switches and special
  functions are evaluated on 10 ms ticks: 40% of the mixer cycles include
  them. That is the usual gap between average and max at idle.
- During a fade, the mixes are evaluated once per fading flight mode.
- Attaching a debugger stops the cycle counter the probes use: `perf` then
  says so, and `run` records `counter_stopped`. Reboot the radio before
  measuring again.

## Fixtures

A fixture (`fixtures/*.json`) names a model and how to select its flight
modes:

```json
{
  "model": "../../../radio/src/tests/mixer_models/esoarplus.yml",
  "description": "...",
  "inputs": {"Thr": 100, "SA": "mid"},
  "flight_modes": [
    {"name": "Speed", "fm": 6, "inputs": {"SA": "up"}},
    {"name": "Cruise", "fm": 4, "inputs": {}},
    {"name": "Thermal", "fm": 0, "inputs": {"SA": "down"}},
    {"name": "Landing", "fm": 3, "inputs": {"Thr": -100}}
  ]
}
```

`inputs` are held for the whole run; each flight mode step adds its own
inputs and the flight mode number it must reach. Switch positions are `up`,
`mid`, `down`; sticks and pots take -100..100 and are named as in model
sources (`Thr`, `Ele`...) or by hardware name (`LH`, `P1`, `SL1`...).

| fixture | model |
|---|---|
| `esoarplus` | E-Soar Plus 4.0.0 (X-tail) by Mike Shellim: 47 mixes, 43 logical switches, 7 flight modes |
| `esoarplus310` | E-Soar Plus 3.1.0 (V-tail) by Mike Shellim: 58 mixes |
| `f3f` | F3F 6.2.0 (V-tail) by Mike Shellim |
| `dlg6s` | DLG 6S 2.2.0 by Mike Shellim |
| `quad` | a typical quad racing model: 4 inputs, 8 channels, no curves, logical switches or flight modes |

Mike Shellim's templates ([rc-soar.com](https://rc-soar.com/edgetx/)) are
used with his permission. They live in `radio/src/tests/mixer_models/`,
shared with the mixer tests, and are the original models from the
templates' packages with a blanked `modelRegistrationID`.

### Radios without the X10's controls

The fixtures use X10 control names. On another radio, the runner renames
them in the model's input sources and in the fixture, from the radio's
entry in `radios.json` (found from the USB product name, or chosen with
`--radio`). `--remap FROM=TO` adds or overrides a rename. Map to plain
switches only: function switches (`SW1`...) hold a per-model state that
the CLI injection does not drive.

## Profiling with pcsample.py

```
pcsample.py --device STM32H750VB --elf firmware.elf --seconds 10
```

Polls the Cortex-M `DWT_PCSR` register through a J-Link while the radio
runs (the core is never halted) and maps the sampled program counters to
functions with the firmware ELF. `-o` saves the raw samples, `--load`
reads them back.

The perf probes are not reliable during or after a J-Link session (see
above). On some radios, a J-Link session followed by a firmware update
has led to a watchdog reset into emergency mode; power-cycle the radio
after using the probe.
