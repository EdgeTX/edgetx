# Switch shortcuts

The **Shortcut** function opens menu pages and standalone Lua tools on color LCD
radios. Existing SYS, MDL and TELE shortcuts are unchanged.

## Configuration

1. Open Model Settings / Special Functions and create a function.
2. Select a physical, customizable or logical switch and choose **Shortcut**.
3. Select a menu destination or an **Apps** entry and enable the function.

For independent push buttons such as SW1–SW6 on the V12, set **Group** to
**`---`** first, then select **Toggle** in the active model's customizable
switch settings. Select **SW1↓** to trigger on press. **SW1↑** triggers on
release. Model settings override radio settings unless the type is Global.

With grouped **2POS** switches, selecting SW2 can turn SW1 off and trigger
**SW1↑**. Pressing an already selected member of an always-on group does
not produce a new activation. Changing switch settings affects other uses
of the same switches, including mixes.

Radio Settings / Global Functions offers the same action, with the existing
restriction that customizable switches and logical switches are model-only
triggers. A model can still disable Global Functions.

**Set Main Screen** remains a separate existing function for selecting a widget
screen. A Shortcut destination under Screen Settings opens the screen's editor;
Model / Telemetry opens telemetry configuration.

## Activation

- A trigger must first be observed inactive after startup, a model change or
  enabling the function. It runs once when it subsequently becomes active.
- Shortcuts work on the main screen, top-level settings tabs, Quick Menu and
  Channel Monitor. A switch activation during a native dialog, field edit,
  widget selection, fullscreen widget or key lock is discarded.
- Held triggers do not repeat. Standard logical switches can provide timing or
  more complex conditions.
- Triggers are sampled by the UI task, like Set Main Screen. Very short pulses
  can be missed while the UI is busy; shortcuts do not add a mixer-side
  event queue.
- Global Functions are evaluated before model functions, then in slot order.
  Opening a destination consumes simultaneous shortcut activations.
- Flight Reset and Add Screen are excluded from this navigation selector.

## Lua tools

Tools use the existing `/SCRIPTS/TOOLS/` catalog and native standalone runner,
including supported folders containing `main.lua` or `main.luac`. Assignments
store the catalog's display label, as existing key shortcuts do. Use unique
labels; renaming a tool's label requires selecting it again. Labels are limited
to 249 UTF-8 bytes by the existing YAML custom-reader interface.

A missing tool produces a brief notification, without repeated retries while
the trigger remains active. A different tool shortcut closes the current tool
and launches the requested one. The same tool and menu shortcuts are ignored
while a tool runs. A missing file leaves the current tool open. A script that
fails to load after the switch cannot restore the previous session. Avoid
switching during writes. The firmware cannot detect a tool's internal edits
or pending transactions.

The native runner pauses Lua mixer/function scripts and widget refresh while a
tool is open. The C++ mixer continues. This behavior is inherited from manually
launching tools and must be considered for models using Lua mixer scripts.

## Storage and compatibility

The packed firmware function record remains 11 bytes. The destination occupies
its existing numeric parameter; tool names are allocated separately only for
configured tools. Name storage follows copy/paste, insertion, deletion, clearing,
model loading and radio reset. The clipboard retains its own name across model
changes.

YAML uses `func: SHORTCUT` and a quoted `def` scalar:

```yaml
func: SHORTCUT
def: "TOOLS_CHAN_MON,1"
```

For a tool the scalar is `APP,<display label>,<enabled>`. YAML escaping is applied
to the whole scalar, and the final comma separates the enabled flag, so commas
inside labels survive a round trip. Malformed shortcut parameters disable the
assignment. Generated tables and existing function IDs are preserved apart from
the debug-only final Test function moving after the new entry.

Existing models/settings retain their function assignments. Use the matching modified Companion
for editing these assignments. Older firmware and Companion versions do not
understand `SHORTCUT`; preserve a backup of settings/models before using the
feature or rolling back.

## Hardware validation checklist

- Back up the SD card's radio settings and models; confirm the firmware target is
  your radio and the startup version identifies the expected build.
- Verify calibration, model selection, switches, mixer/channel output and RF
  operation remain correct on a bench setup.
- Confirm existing SYS/MDL/TELE short and long presses.
- Assign SW1 to a tool and SW5 to Channel Monitor. Test momentary and latched
  configurations, long holds, rapid presses and grouped switches.
- Boot with a trigger active and change models with it active: no action until
  it becomes inactive and is activated again.
- Activate during a field edit, confirmation dialog, key lock and fullscreen
  widget; close that UI while still holding it: no deferred action.
- Launch ExpressLRS, Finder and Betaflight tools individually; verify input,
  module communication, long-RTN exit and restoration of the main view.
- Switch tools directly, then retry the same shortcut and a missing tool.
  Verify neither retry dismisses the active tool. Navigate between settings
  tabs, Quick Menu and Channel Monitor and check the return path.
- Remove/rename a configured tool and check the notification and lack of retries.
- Save/reboot and exercise SF/GF copy/paste, insert, delete, clear and disable.
- Round-trip through the matching Companion and verify destinations remain
  associated with the right slots.
- Check the existing Set Main Screen function against the GPSQR widget screen.
- Observe mixer/RF behavior while opening and closing tools, including models
  using Lua mixer/function scripts.
