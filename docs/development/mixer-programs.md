# Mixer Programs

!!! warning "Draft"
    This is a design proposal. A prototype is in `radio/src/mixer_program/`, and the assembler is in
    `tools/mixprog/`. The mixer uses it for the heli swash mixing and for the
    [programs of a model](#prototype-file-with-the-programs-of-a-model). It works in the simulator, and
    has not been tested on a radio.
    The public format can still change until the first release that loads programs. All limits are
    starting points, not measured values.

Mixer programs are small programs that run inside the mixer. They add functions to the
mixer without changing its code. A program has a fixed size, uses a fixed amount of
memory, always ends, and is checked before it runs.

The idea is close to the PIO programs of the RP2040 (small programs, assembled from
text, connected to the outside by a mapping) and to eBPF in the Linux kernel (programs
are checked when they are loaded, not while they run).

## Why

- **Common functions are hard to set up.** A wing with two ailerons, two flaps and butterfly needs many
  mixes, inputs and curves that must fit together. Gear doors that move in a sequence need logical switches and
  delays as well. With a program, the user chooses "wing with butterfly" or "gear with doors" on a page, connects
  the inputs, and sets a few values.
- **Such a page is also easier to build.** It has one object in the model, instead of many mixes and logical
  switches that it has to find again and keep consistent. See
  [Features with their own page](#features-with-their-own-page).
- **New functions need no new mixer code.** Every feature in the core costs space and complexity for
  everybody, even if only a few models use it. A program only needs memory and time in the models that have it.
  This also allows to move rarely used features out of the core, such as the heli swash mixing.
- **On a split radio** ([#8377](https://github.com/EdgeTX/edgetx/pull/8377)), the realtime
  part (RT) should be small and change rarely. With programs, the UI can add features
  without a new RT firmware.
- **Users can add their own functions**, and they run in the mixer. Lua mixer scripts run in the UI task, so
  their outputs are as old as the last UI loop, and a busy UI delays them. We do not want to run Lua in the mixer,
  because its run time and memory use are not predictable.

Goals:

- the same result and the same code on radios with one and with two processors;
- a run time that is known before the program runs;
- no error that can occur while a program runs;
- programs continue after a watchdog reset without the UI.

Not goals:

- a replacement for Lua in widgets, tools, telemetry or function scripts;
- programs with side effects: a program cannot set GVars, timers, trims or telemetry
  values, play sounds, or access files and serial ports;
- running existing Lua mixer scripts without changes.

## Where programs come from

| | Built-in programs | User programs |
|---|---|---|
| Purpose | features of the UI, e.g. predefined mixes, a sequencer, heli swash mixing | own functions, or imported ones |
| Source | constant tables in the UI firmware, or put together by the UI | file on the SD card |
| Visible as | the feature, e.g. a page for butterfly | a program with inputs and parameters |

Both are the same bytecode, with the same checks and limits. **There is no assembler on the radio.**
User programs are assembled on a computer, as PIO programs are.

The UI can build bytecode itself. Changing a value never needs a change of the code, because parameters
and constants are separate from the instructions. For a feature with a free number of steps, the UI
repeats some instructions for each step and changes the numbers of their constants and outputs.

The loader and the interpreter are portable code. The simulator, Companion, the unit tests and the
command line tool use the same source files as the radio.

## Terms

- **Program:** the code. It exists once, even if it is used several times.
- **Instance:** one use of a program, with its own mapping, parameters and state.
- **Mapping:** the sources or switches that are connected to the inputs of an instance. As
  with the pins of a PIO program, the program does not know them.
- **Hook:** the place in the mixer where a program runs.

## Hooks

| Hook | Runs | Result |
|---|---|---|
| `source` | in every pass of the mixer | up to 8 values, available as mixer sources |
| `switch` | every 10 ms, with the logical switches | the condition of one logical switch |

The order in one pass of the mixer stays as it is today:

1. inputs
2. logical switches, including `switch` programs (every 10 ms)
3. `source` programs (today: heli swash mixing)
4. mixes

Instances of the same hook run in the order of their number. An instance can use the
outputs of an instance with a lower number from the same pass. Every other output has its
value from the previous pass.

The hook is part of the program header, so more hooks can be added later.

### Logical switches

There is one new logical switch function, "program", which selects an instance. The
program only replaces the comparison. The AND switch, the delay and the duration work as
for every other function. The condition is true if the output is not 0.

The name and the settings of a new switch type exist only in the UI. The mixer only knows
the function "program".

## Execution

### Registers and state

All values are 32-bit floating point numbers. A program can write to:

- up to 16 **registers**, `r0` to `r15`, which are only valid during one run;
- up to 8 **state** values, which keep their value from one run to the next;
- its **outputs**.

Before a run, the mixer copies the state of the instance to a working copy. The program only
changes this copy. After the run, the mixer either **commits** the copy to the instance or
**discards** it.

### Flight modes

During a fade between flight modes, the mixer calculates the mixes once for each flight mode
that is involved. `source` programs run in each of these passes, because their inputs can
depend on the flight mode.

Only the pass of the active flight mode commits the state. Otherwise, a slew limiter would
run too fast during a fade. A program does not know about flight modes and cannot get this
wrong.

All flight modes share one state per instance. After a change of the flight mode, a program
continues from its last state. The limit of this: a filter whose input differs a lot between
two flight modes follows the new flight mode at once, instead of fading between two filters.
Separate states per flight mode would solve this, but need up to 9 times the memory. The core
can change this later without a change of the programs.

### Time

The period of the mixer is between 0.85 and 50 ms. It depends on the protocol, and modules with
[synchronisation](mixer-synchronisation.md) change it all the time. A program must therefore not count its
runs. It gets two values:

- `dt`: the time in seconds since the last committed run of the instance, limited to 0.1 s;
- `first`: 1 until the first run has been committed, then 0.

The time is measured in microseconds, and not derived from the configured period. It is taken once for each cycle
of the mixer, together with the inputs. All programs and all passes of a fade work with this time. So a
movement takes the same time with every module, and has no steps of its own.

A unit test runs the gear sequence with periods from 0.85 to 50 ms, with the small changes of a synchronised
module, and with single long cycles. The existing slow and delay of a mix count in steps of 10 ms.

### Units

A program must not depend on how the mixer stores its values, because the mixer may change to floating
point numbers. The mapping converts them:

| Value | Unit |
|---|---|
| sticks, inputs, channels, trims, curves | 1 is 100% |
| switches and logical switches | 0 or 1 |
| telemetry | unit of the sensor, 12.3 V is 12.3 |
| time | seconds |

Today, the inputs and outputs are converted from and to integers, where 1024 is 100%.

### No errors at run time

| Case | Result |
|---|---|
| division by 0 (`div`) | 0 |
| square root of a negative number | 0 |
| result that is not a finite number | 0 |
| input without a source, or a source that is not available | 0 |
| output outside of the range of a mixer source | limited to the range |

A program can therefore not be stopped while it runs, and the mixer does not need a rule for
stopped programs. For Lua, it has one: a mix is switched off if its script has been stopped.

## Instructions

`d` is a register, a state value or an output. `a` and `b` can also be inputs, parameters, constants,
`dt` or `first`.

| Instruction | Result |
|---|---|
| `mov d, a` | `a` |
| `neg d, a` | `-a` |
| `abs d, a` | absolute value of `a` |
| `sqrt d, a` | square root of `a` |
| `sin d, a` | sine of `a` in degrees |
| `add d, a, b` | `a + b` |
| `sub d, a, b` | `a - b` |
| `mul d, a, b` | `a * b` |
| `div d, a, b` | `a / b` |
| `min d, a, b` | smaller value |
| `max d, a, b` | larger value |
| `clamp d, a, b` | `a`, limited to the range from `-abs(b)` to `abs(b)` |
| `gt d, a, b` | 1 if `a > b`, else 0 |
| `ge d, a, b` | 1 if `a >= b`, else 0 |
| `eq d, a, b` | 1 if `a == b`, else 0 |
| `and d, a, b` | 1 if both are not 0, else 0 |
| `or d, a, b` | 1 if one of them is not 0, else 0 |
| `not d, a` | 1 if `a` is 0, else 0 |
| `cmov d, a, b` | `b` if `a` is not 0, else `d` keeps its value |
| `mla d, a, b` | `d + a * b` |
| `lerp d, a, b` | value between `a` (if `d` is 0) and `b` (if `d` is 1). `d` is not limited |
| `ramp d, a, b` | `(d - a) / b`, limited to the range from 0 to 1. If `b` is 0: 1 if `d > a`, else 0 |
| `slew d, a, b` | `d`, moved towards `a` by at most `abs(b)` |
| `curve d, a, c` | value `a` on the curve `c`, which is mapped in the model like an input |

If `d` and `a` are the same, an instruction with three operands can be written with two:
`add r0, r1` is `add r0, r0, r1`. This does not work for `cmov`, `mla`, `lerp`, `ramp` and `slew`, which also read
the old value of `d`.

`mla`, `lerp`, `ramp` and `slew` replace common groups of two to four instructions. In the interpreter, most of the time
of an instruction is expected to go into decoding it and moving its operands, so fewer instructions are faster. They also have
properties that the separate instructions do not have:

- `lerp` gives exactly `a` and `b` at the ends;
- `slew` arrives exactly at `a`;
- `ramp` with a duration of 0 is a step. With `div`, the result would be 0 for ever.

A new instruction should be general, take the same time for all inputs, and replace at least two instructions of a common
pattern. Functions like the differential of the ailerons do not belong into the interpreter.

**There are no jumps.** A choice between two values is made with `cmov`. This way every
instruction runs exactly once, the run time does not depend on the inputs, and the checks stay
simple. Jumps, if we ever need them, should only go forward, so that a program still always
ends.

## Public format

Files of users contain the bytecode, and it is sent between the processors of a split radio. It is
therefore a **public format** that has to keep working. The numbers are defined in
`mixer_program_format.h`, and a unit test compares them byte by byte.

### Rules

- A number is never changed or used again, and an instruction never changes its result.
- New instructions, operands, hooks or higher limits get new numbers and a new version.
- A radio loads all versions up to its own. It refuses newer ones, and everything that it does not know.
- The assembler writes the lowest version that has everything the program needs.
- The limits belong to the version and are the same on all radios.
- 0 is never a valid version, hook or operation, so that empty memory is not a program.
- The radio translates the public format when it loads a program. What the interpreter uses is not
  public and can change with every firmware.

### Image

An image has no gaps, and all numbers are little endian.

| Offset | Size | Content |
|---|---|---|
| 0 | 1 | version, 1 |
| 1 | 1 | hook: 1 `source`, 2 `switch` |
| 2 | 2 | number of instructions |
| 4 | 1 | number of constants |
| 5 | 1 | number of state values |
| 6 | 1 | number of outputs |
| 7 | 1 | number of inputs |
| 8 | 1 | number of parameters |
| 9 | 1 | number of curves |
| 10 | 2 | reserved, 0 |
| 12 | 4 each | constants, IEEE 754 single precision |
| | 4 each | instructions |

### Instruction

An instruction has 4 bytes: operation, `d`, `a`, `b`. An operand that is not used is 0.

| Operation | |
|---|---|
| 0x01 to 0x3F | with `d` and `a`: `mov` 01, `neg` 02, `abs` 03, `not` 04, `sqrt` 05, `sin` 06 |
| 0x40 to 0x7F | with `d`, `a` and `b`: `add` 40, `sub` 41, `mul` 42, `div` 43, `min` 44, `max` 45, `clamp` 46, `gt` 47, `ge` 48, `eq` 49, `and` 4A, `or` 4B, `cmov` 4C, `mla` 4D, `lerp` 4E, `ramp` 4F, `slew` 50. From `cmov` on, they also read `d` |
| 0x80 to 0x9F | with `d` and `a`, where `b` is a number and not an operand: `curve` 80 |
| 0xA0 to 0xFF | free, for example for jumps |

The upper 3 bits of an operand are its kind, the lower 5 bits its number:

| Operand | | Used in version 1 |
|---|---|---|
| 0x00 to 0x1F | register | 16 |
| 0x20 to 0x3F | state | 8 |
| 0x40 to 0x5F | output | 8 |
| 0x60 to 0x7F | input, read only | 8 |
| 0x80 to 0x9F | parameter, read only | 16 |
| 0xA0 to 0xBF | value of the mixer, read only | `dt` A0, `first` A1 |
| 0xC0 to 0xDF | constant, read only | 32 |
| 0xE0 to 0xFF | free | |

### Precision

Each instruction rounds its result to a 32-bit number. `mla` and `lerp` may also round the product in between, or not,
depending on the processor. Very small results may become 0. The error of
`sin` is below 0.001 for up to 100 turns. The result can therefore differ in the last digits between
a radio and a computer.

### File

A file on the SD card needs more than the image, because the UI shows the program to the user: names,
units, ranges and default values. This is only a proposal for its content:

```yaml
name: slew
description: Limits how fast a value can change
inputs:
  - name: src
params:
  - name: rate
    unit: percent per second
    min: 1
    max: 1000
    default: 100
outputs:
  - name: value
image: 0101040000010101010000004c20a160...
source: |
  .program slew
  ...
```

Only the image decides what the program does. The radio ignores what it does not know in the rest of the
file, so this part can grow without a new version. The source text is for people and tools.

## Language

Most programs do not need the assembler. `mixprog` also compiles a small language, outside of the radio. It is made for
people who have written Lua scripts:

```lua
-- The doors open, the gear moves, the doors close (issue #7455)
program gear_doors

input down: switch
param t_door = 1 (0.1 to 10)    -- seconds
param t_gear = 2 (0.1 to 20)
output doors, gear

local length = 2 * t_door + t_gear
local target = down and length or 0

state pos = target              -- in seconds. No movement at the start
pos = slew(pos, target, dt)

-- the doors are closed at both ends, and the gear moves between them
doors = lerp(-1, 1, ramp(min(length - pos, pos), 0, t_door))
gear = lerp(-1, 1, ramp(pos, t_door, t_gear))
```

It looks like Lua, and **what the compiler accepts means the same as in Lua**. Everything else is an error. A unit test
compares thousands of random programs with the Lua interpreter of the radio. The result is the same bytecode, and the
compiler needs no more instructions than the assembler for all [examples](#examples).

| Declaration | |
|---|---|
| `program name` | must be first |
| `hook switch` | for a logical switch. Without it, the program is a source |
| `input a, b: switch` | `a` is a number, and `b` is a condition |
| `param p = 1 (0.1 to 10)` | value and range are optional. They are for the UI and for `mixprog`, the image does not contain them |
| `curve c` | used as a function: `c(x)` |
| `state s = expression` | keeps its value until the next run. The expression is only used in the first run |
| `output o`, `output o = expression` | every output must be set in all cases |
| `local x = expression` | as in Lua |

Available are `if`, `elseif` and `else`, the operators of Lua except for `^`, `%`, `//`, `..` and `#`, the functions
`abs`, `sqrt`, `min` and `max` (also with `math.`), and:

| Function | |
|---|---|
| `clamp(x, lowest, highest)` | limits `x` |
| `lerp(a, b, t)` | `a` if `t` is 0, `b` if `t` is 1 |
| `ramp(x, start, duration)` | from 0 at `start` to 1 at `start + duration` |
| `slew(x, target, step)` | moves `x` towards `target`, at most by `step` |
| `sindeg(x)` | sine of `x` in degrees |

`dt` and `first` are the same as in the assembler. Names of inputs, parameters, states and outputs have up to 15 small
letters, digits or `_`.

Some points are different from what a Lua user expects:

- **No loops, functions, tables or texts.** The program must always end, so they will not come.
- **Both branches of an `if` are calculated**, and the result is selected afterwards. A branch does not save time.
- **Numbers and conditions are separate.** In Lua, 0 is true. `if x then` is therefore an error and not a trap, and has
  to be `if x ~= 0 then`.
- **A division by 0 is 0**, as for [all programs](#no-errors-at-run-time).

`mixprog text` shows the result as text for the assembler.

## Text format

The text is only used by the assembler. A program consists of the following directives and of instructions. `;` starts a comment.

| Directive | Meaning |
|---|---|
| `.program name` | name of the program, must be first |
| `.hook source` or `.hook switch` | where the program runs |
| `.in name, ...` | inputs, mapped in the model |
| `.param name, ...` | parameters, set in the model |
| `.curve name, ...` | curves, mapped in the model |
| `.state name, ...` | values that are kept until the next run |
| `.const name value` | constant |
| `.out name, ...` | outputs |

Numbers can also be written directly in an instruction. The assembler makes constants from them.

## Command line tool

`mixprog` checks and runs programs on a computer, with the loader and the interpreter of the radio:

```
cmake -S tools/mixprog -B builds/mixprog && cmake --build builds/mixprog

mixprog check slew.mixl                # or text for the assembler, or a finished image in hex
mixprog text slew.mixl                 # prints the text for the assembler
mixprog asm slew.mix                   # prints the image in hex
mixprog run slew.mix test.csv rate=1   # runs it once for each line
```

The CSV file has a column for each input, and can have the columns `dt` and `commit`. If it also has a
column with the name of an output, the tool compares the values and fails if they differ. A program can
so be delivered with its tests:

```
src,dt,value
0.1,0.01,0.1
1,0.01,0.11
1,0.01,0.12
```

The simulator runs the programs as part of the mixer, as the radio does.

## Examples

They are also in `tools/mixprog/examples/`, for the assembler (`.mix`) and in the [language](#language) (`.mixl`). The firmware has the four types of the swash mixing in
`heli_swash.cpp`.

### Slew limiter

Limits how fast a value can change. `rate` is the largest change per second.

```
.program slew
.hook   source
.in     src
.param  rate
.state  last
.out    value

    cmov  last, first, src      ; start at the present value
    mul   r0, rate, dt          ; largest change in this run
    slew  last, src, r0
    mov   value, last
```

### Logical switch with hysteresis

Switches on at `on`, and off again at `off`, where `off` is lower than `on`.

```
.program hysteresis
.hook   switch
.in     src
.param  on, off
.state  active
.out    result

    ge    r0, src, on
    gt    r1, src, off
    and   r1, active            ; stays on above "off"
    or    active, r0, r1
    mov   result, active
```

### Heli swash mixing, 120°

Each swash type is a program of its own. The UI selects it, so it needs no choice at run time.

```
.program swash120
.hook   source
.in     ele, ele_trim, ail, ail_trim, col
.param  ring, w_ele, w_ail, w_col
.out    cyc1, cyc2, cyc3
.const  sin60 0.8660254

    mul   r0, ele, ele          ; swash ring, before the trims
    mla   r0, ail, ail
    sqrt  r0, r0
    div   r0, ring, r0
    min   r0, 1

    mul   r1, ele, r0
    add   r1, ele_trim
    mul   r1, w_ele

    mul   r2, ail, r0
    add   r2, ail_trim
    mul   r2, w_ail

    mul   r3, col, w_col

    mul   r2, sin60             ; from here on: 120°
    sub   cyc1, r3, r1          ; col - ele
    mla   r3, r1, 0.5           ; col + ele / 2
    add   cyc2, r3, r2
    sub   cyc3, r3, r2
```

These are 17 instructions. If the swash ring is off, the UI sets `ring` to a value that is
never reached.

The model file does not change: `swashR` and the heli page stay. In the prototype, the mixer itself makes
the instance from them, and does it again when the page changes a setting. The outputs stay available as the sources CYC1 to CYC3.

**Accuracy:** the aim is the correct geometry, not the same rounding as the present code. The
unit test compares the mixer with the exact result, for all four types and 20,000 random settings each, with trims.
The programs only have the error of the last step, which rounds to an integer (0.5 of 1024). The code before had
errors up to 4.4 of 1024, because it cuts off after each integer step and uses 0.8652 for the sine of 60°. If the mixer
changes to floating point numbers, the last rounding disappears as well.

**Factors:** the factors of the present types are the usual ones. The type 140 moves all three
servos by the same amount for the elevator and the aileron, as ArduPilot does for its type H3-140.
Rotorflight calls these factors 135, and uses 0.866 for the aileron of its type 140. The aileron
weight can compensate for that.

**Swash ring:** it is applied before the weights and the trims. The trims, which Rotorflight also adds
after its ring, can therefore move the swash plate beyond the ring. Rotorflight also has a limit for the sum of
collective and cyclic pitch, which we do not have. With a program, this would be a few more
instructions.

### Sequencer

This is the example of [#7455](https://github.com/EdgeTX/edgetx/issues/7455): the doors open, the
gear moves, and the doors close again. The state is only the position in the sequence. If the switch
is turned back in the middle, everything goes back from where it is.

```
.program gear_doors
.hook   source
.in     down                ; switch
.param  t_door, t_gear      ; seconds
.state  pos                 ; position in the sequence, in seconds
.out    doors, gear

    mul   r0, t_door, 2
    add   r0, t_gear        ; length of the sequence
    mul   r1, down, r0      ; end that the switch selects
    cmov  pos, first, r1    ; no movement at the start
    slew  pos, r1, dt

    sub   doors, r0, pos    ; closed at both ends
    min   doors, pos
    ramp  doors, 0, t_door
    lerp  doors, -1, 1      ; 0 to 1 -> -100% to 100%

    mov   gear, pos         ; moves between the doors
    ramp  gear, t_door, t_gear
    lerp  gear, -1, 1
```

These are 12 instructions. Different times for the two directions need two more parameters. A
sequencer with a free number of steps is discussed in
[Features with their own page](#features-with-their-own-page).

### Predefined mix

A wing with two ailerons and two flaps, with differential, camber and butterfly. Positive values
move a surface up.

```
.program wing4
.hook   source
.in     ail, flap, brake
.param  diff, flap_ail, ail_flap, brake_ail, brake_flap
.out    ail_l, ail_r, flap_l, flap_r

    min   r0, ail, 0        ; left aileron, less movement down
    mul   r0, diff
    sub   r0, ail, r0
    neg   r2, ail           ; right aileron
    min   r1, r2, 0
    mul   r1, diff
    sub   r1, r2, r1
    mul   r2, flap, flap_ail
    mla   r2, brake, brake_ail
    add   ail_l, r0, r2
    add   ail_r, r1, r2

    mul   r2, brake, brake_flap
    add   r2, flap
    mul   r3, ail, ail_flap
    add   flap_l, r2, r3
    sub   flap_r, r2, r3
```

These are 16 instructions.

## Features with their own page

Radios with menus have pages like "butterfly" or "sequencer". If such a page creates mixes, logical
switches and inputs, the UI has to find them again later, keep them consistent, and handle the case
that the user has changed one of them. With a program, the page has one object: the instance with
its mapping and parameters.

Points that this needs in addition:

- **Channels:** a program only provides sources. In a first step, the user (or the page) adds one mix
  for each output, as for CYC1 to CYC3. This keeps the order of the mixes, weights and curves visible.
  A hook that writes to channels directly is possible later.
- **Parameters per flight mode:** a butterfly page needs other values for landing than for speed.
  Parameters should therefore accept GVars, as weights do today. The mixer reads the value before each
  pass, so the program does not change.
- **Free number of steps:** the UI repeats the instructions of one step for every step of the page. The
  page stores the steps in the model, and the program is only the result. With 3 instructions and 3
  constants per step and output, 10 steps fit into one program (tested). The constants are the limit.
- **Visibility:** the mixer page must show where a value comes from, and Companion needs the same pages.

### Pages as Lua scripts

Not every page must be part of the firmware. A Lua script in the UI can be the page of a program: it asks for the
inputs, sets the parameters, and can draw the wing or the sequence. The program does the work in the mixer.

| | Runs in | Needed |
|---|---|---|
| Program | mixer | always, it is part of the model |
| Lua page | UI | only while the user changes settings |

This separates the two sides well. An error in the script cannot stop the mixer, and the model flies without the
script. While a Lua tool is open, Lua mixer scripts do not run, but programs do. The user can therefore change a
parameter and see the servo move at once.

It needs:

- **Functions to read and write an instance**, like the existing ones for mixes and curves, e.g.
  `model.getProgram(index)` and `model.setProgram(index, {...})` with image, inputs and parameters. The radio checks
  the image as always, and returns the error to the script. If only parameters change, the state is kept.
- **No assembler.** The script contains the image. For a free number of steps, it can put the image together from
  parts with `string.pack`, as a page in the firmware would do.
- **A place for the data of the page**, e.g. the list of steps. Scripts can already store their own values in the
  model with `model.setUserData()`.
- **A link from the instance to its script**, so that the page of the program can open it. If the script is missing,
  the UI shows the inputs and parameters as a simple list, with the names and ranges from the model.

Companion cannot run such a script as a page, so it would only have the simple list.

## Limits and checks

| Limit | Version 1 |
|---|---|
| instructions per program | 64 |
| registers | 16 |
| state | 8 values |
| inputs | 8 |
| parameters | 16 |
| curves | 4 |
| constants | 32 |
| outputs | 8, or 1 for `switch` |

These are not part of the format and depend on the measurements: the number of instances (proposal: 16),
the memory for all programs, and the instructions of all instances in one pass.

Because there are no jumps, the time for one pass of the mixer is proportional to the number of
instructions of all instances. This limit must allow for a fade between flight modes, where
`source` programs run several times.

Built-in programs have a reserved share of all limits, so that a user program cannot prevent a
feature from working.

**Every program is checked each time it is loaded**, also the built-in ones. The interpreter only gets
programs that the loader has accepted. The following is checked:

- the version and the hook are known, and the size matches the header;
- all operations are known, and all operands are declared;
- nothing is written that is read only;
- no register or output is read before it has been written;
- every output is written;
- all constants and parameters are finite numbers;
- program, instances and the sum of all instances are within the limits.

The radio never relies on an earlier check, because a file can be damaged or written by hand. The command
line tool uses the same checks, but only to help the author of a program find mistakes early. On a split
radio, the RT makes them, because it must not rely on the data that it receives.

### Tests

- Unit tests: `radio/src/tests/mixer_program.cpp`.
- Coverage-guided fuzzing with libFuzzer: `tools/mixprog/fuzz.cpp`, one target for images and one for
  the text. It repeats the rules of the format independently of the loader, because the address
  sanitizer does not see a wrong access inside of the array with all values.

## Data in the model

For the user, a program should work like a Lua mixer script: put the file on the SD card, choose it on a page
of the model, set its inputs and values, and use its outputs as sources. The sources show the name of the
instance and of the output, not a number.

The difference is that **choosing a program copies it into the model**. The file is only needed for the import.

| | Lua mixer script | Mixer program |
|---|---|---|
| File | `/SCRIPTS/MIXES/<name>.lua` | `/SCRIPTS/MIXES/`, with its own extension |
| In the model | name of the file, and the inputs | image, names and ranges, and the inputs |
| Loaded from | the file, each time | the model |
| File missing | the script does not run | no effect |
| File changed | used with the next load of the model | only used after a new import by the user |

This way, a model is complete in one file. It can be copied, shared and opened in Companion, and it does not fly
differently because a file on the SD card has changed.

**Size:** the examples in this document have images of 32 to 100 bytes, which are 44 to 136 characters as base64
in the model file. The largest image in version 1 has 396 bytes, or 528 characters. Names, ranges and default
values need roughly 20 bytes for each input or parameter.

**Memory:** fixed arrays for 4 programs of the largest size would need 1.6 KB in `ModelData`, which has about
7 KB today, in every model. With the variable lists of
[#7199](https://github.com/EdgeTX/edgetx/pull/7199), a model only needs memory for the programs that it has. An
image is always a multiple of 4 bytes, so it fits into a list of 32-bit words.

- **New import:** if the user imports a newer version of a program, inputs and parameters with the same name keep
  their settings. New ones get their default value.
- **Program not accepted**, for example because it needs a newer version of the format: the UI shows it as a
  failed startup check. The program stays in the model and is written back unchanged.
- **Change while the mixer runs:** a new program is checked completely and then swapped between two
  runs of the mixer. The state of an instance is kept if only its parameters or its mapping
  change, and starts again if its program changes.
- **Watchdog reset:** the images, instances and state belong to the data that is kept in RAM. The images are
  loaded and checked again before the first pass of the mixer, because the RAM could be damaged. State
  that is not a finite number starts again.
  This needs [#7199](https://github.com/EdgeTX/edgetx/pull/7199), which keeps the live data in RAM instead of
  a compressed copy. STM32F4 radios without SDRAM load the model from the SD card there, and the programs with
  it. Their state is lost, so a sequence that was moving goes to the end that its switch selects.

### Prototype: file with the programs of a model

The prototype has no page and no new model data. The programs of `MODELS/model1.yml` are in
`MODELS/model1.prg`, a text file with one value per line. It can be removed when the real design exists.

```
# Landing gear with doors
program: gear_doors
image: 01010c0004010201020000000000004000...
switch: SA2
param: 1
param: 2
```

- `image` is the output of `mixprog asm` in one line.
- `source`, `trim` and `switch` are the inputs, in the order of `.in`. They are written as in the model
  file, for example `I0`, `ch(3)` or `!SA2`. `trim` is the trim of a source.
- `param` and `curve` are in the order of `.param` and `.curve`. Curves count from 1.
- A model can have 4 programs, all for the hook `source`.
- Their outputs are the sources `prg(0,0)` to `prg(3,7)` in the model file, shown as `PRG1.1` to `PRG4.8`.

What is missing:

- If the file has an error, no program runs, and all of their outputs are 0. There is only a debug message with
  the line.
- **After a watchdog reset, the programs are not loaded, and their outputs are 0.** The gear of the example
  would move to its center. This must be solved before anybody flies with it. The backup RAM (4 KB for the
  compressed model and radio settings) has no safe room for programs, so this waits for
  [#7199](https://github.com/EdgeTX/edgetx/pull/7199), which removes it.
- The state starts again with each load of the model.
- Copying, renaming, deleting or saving a model as a template ignores the file.
- Companion does not know these sources, and a model loses them when Companion saves it.
- The new sources move the numbers of all sources behind them (TX voltage, timers, telemetry). The inputs of Lua
  mixer scripts are saved as numbers. A script with one of these inputs therefore gets a different source,
  until the input is selected again. Every new source in the firmware has this problem.

`radio/src/tests/mixer_models/plane_gear.yml` is a plane with four servos and this landing gear.

## Split radios

The RT only contains the loader and the interpreter. The names and the pages are on the UI. Programs, in the
public format, and instances are part of the model image.

- **Version:** the RT reports the highest version of the format that it supports. New programs must not need the same build on both sides,
  otherwise the main advantage is lost.
- **Lua:** if mixer programs replace Lua mixer scripts on split radios, the transfer of Lua outputs
  to the RT is not needed, and neither are the fallback values for the time without the UI.

## Lua mixer scripts

On radios with one processor, Lua mixer scripts can stay as they are. Mixer programs get their own
range of sources, so both can be used in the same model.

A script that only calculates its outputs from its inputs should be easy to rewrite as a program. A
script that sets GVars, timers or telemetry values, or uses strings, tables or files, cannot be
replaced.

### Comparison

Lua mixer scripts are the reference for the run time, because programs should replace them. The comparison needs:

- the Lua scripts in `tools/mixprog/examples/lua/`. They do the same as four of the examples, and a unit
  test compares the results;
- the model `radio/src/tests/mixer_models/lua_compare.yml`, which runs both at the same time. The channels 1 to 10 are from
  the programs, and the channels 17 to 26 from the scripts;
- a firmware with `-DPERF_PROBES=ON`. The command `perf` prints the time of all programs in a pass as
  `mixer.programs`, and of all scripts in a cycle of the UI as `ui.lua`.

Two things must be compared:

- **Time per run:** the minimum of `ui.lua` is the best value, because the mixer, the audio and interrupts
  can stop the UI in the middle. The garbage collection is included, as it is part of the cost.
- **Load:** the time multiplied by how often it runs. A script runs with the UI, a program in each pass of the
  mixer. The time in the mixer also adds to the latency of all channels.

Lua scripts can only have 6 inputs, so two of the scripts have constants instead of some parameters. This is a
small advantage for Lua.

## Alternatives

- **Lua in the mixer:** dynamic types, garbage collection and errors at run time. The run time cannot
  be limited without stopping a script in the middle.
- **eBPF or WebAssembly:** both have tools and compilers. eBPF uses 64-bit registers and pointers, which
  makes the interpreter slower on a 32-bit MCU and the checks much larger. WebAssembly needs a larger
  interpreter and has loops and memory that must be limited while the program runs.
- **A stack machine:** the assembler is simpler and the instructions are shorter, but a program needs
  more of them, and each one costs time in the interpreter.
- **More features in the core:** the fastest code, but every feature needs a new firmware, on a split
  radio for the RT as well.
- **Lua as the language for the compiler:** users would expect loops, functions and tables, and most scripts
  would be refused.

## Plan

1. **Prototype (done):** loader, interpreter, assembler, command line tool, unit tests and fuzzing. The heli
   swash mixing and the programs of a model run in the mixer. All of this together, including the file
   and the new sources, needs 4.3 KB of flash and 3.5 KB of RAM on an X9D+ 2019.
2. **Measure** the time per instruction on an STM32F4 and an STM32H7, and [compare it with Lua](#comparison).
3. **Decide on the limits** with these values, or stop here if the cost is too high.
4. **Program data in the model:** image, names, inputs and parameters, and the import from a file. This needs
   [#7199](https://github.com/EdgeTX/edgetx/pull/7199), and replaces the `.prg` file of the prototype. Companion must
   at least keep this data.
5. **Lua functions** to read and write a program, and a simple list of its inputs and parameters in the UI.
6. **Predefined mixes and the sequencer** as the first [pages in Lua](#pages-as-lua-scripts).
7. **Logical switches:** the function "program" and hysteresis as the first new type.
8. **Pages in the firmware and in Companion**, only for features where they are worth it.

The [language](#language) is done as well. If the measured values are good, a **local web page** follows: one file without a server, with an
editor, a control for each input, and the outputs as curves. It uses the same C++ code as the radio, compiled to
WebAssembly, which is why the assembler and the compiler have no exceptions. The web simulator can then get the same editor, to
try a program together with the mixes and flight modes of a model.

The heli swash mixing is already part of the prototype. It needs no change in the UI or in the model file.

## Open questions

- Which functions do existing Lua mixer scripts provide, and which of them can be written as a program?
  One example is the sequencer script linked in #7455. Its servo ramps fit; its sounds, haptic and
  commands to external modules do not, and would have to stay in the UI.
- **Are 8 inputs enough?** Templates for gliders are a good test. In the E-Soar Plus 3.1.0 by Mike Shellim, 28 of 58 mixes
  only calculate values for other mixes, on 15 virtual channels, which a program could replace. But its mixes
  (without calibration) use 9 different sources and 7 GVars, and depend on the flight mode. Parameters that accept GVars, and
  a value of the mixer for the flight mode, would solve most of this.
- What exactly is in the file? The ranges of the parameters can come from the [language](#language), labels are missing. The ranges matter:
  in the gear sequence, one of the two times can be 0, but with 0 for both, the gear would never move.
- Which other built-in features would need another hook, for example after the mixes?
- Does a program need to know that an input is not valid, for example a lost telemetry sensor? It gets 0
  today. An instruction for this can be added in a later version.
- Are floating point numbers fast enough in the mixer on all supported MCUs?
- Must every program run in every pass? A sequence could run every 10 or 20 ms, which saves time with short
  periods of the mixer. A swash mixing could not.
