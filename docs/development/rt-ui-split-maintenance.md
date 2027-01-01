# Maintaining the RT/UI Split

On a split radio, EdgeTX runs as two programs: the **RT** reads the sticks, runs the mixer and controls the modules; the **UI** has the screen, the storage, Lua and the sounds. The [interface specification](rt-ui-interface-spec.md) defines what they exchange and is the reference for every rule.

This page says how to build and test both, and what a change of shared code needs.

## Roles and source folders

| Folder below `radio/src` | Content |
|---|---|
| `rtif` | Used by both: messages, link, the image of the settings with its rules |
| `tests/rtif` | Tests of the protocol; `run.sh` for all of them |

Shared code uses the macros of `rtif/rtif_macros.h`, or `#if defined(RTIF_ROLE_RT)` and `#if defined(RTIF_ROLE_UI)`. A build without a split must not change: its flash and RAM stay the same.

`tools/split-gates.sh` keeps a list of the GUI and Lua files that use such names, `tools/split-gates/rtif-in-gui.txt`. A file gets into the list in the commit that needs it.

## Build and test

All commands start in the root of the source tree, with all submodules. `run.sh` writes below `build-rtif`; its head explains the options.

The tests:

| Command | What it tests |
|---|---|
| `radio/src/tests/rtif/run.sh test` | messages and link |
| `radio/src/tests/rtif/run.sh cov` | coverage of the protocol, at least 90 % of the branches |
| `radio/src/tests/rtif/run.sh fuzz 60` | random input for 60 s |
| `FLAVOR=split_v1 tools/commit-tests.sh` | the unit tests with the data layout of a split radio (`SPLIT_PROFILE`), and the image rules |
| `tools/split-gates.sh` | static rules; `--base <commit>` also compares with an older commit |

## When you change shared code

### A field of the model or the radio settings

1. Decide where the field belongs. `ModelCoreData` and `RadioCoreData` are the image that the RT gets: what the mixer, the modules, the telemetry or the special functions need. A field that only the screen, the storage or Lua need, such as a name, goes into the derived part `ModelData` or `RadioData`. The RT does not have that part, and for it the next steps do not apply.
2. Change the structure and its YAML as for every radio.
3. Give a field of the image a line in `radio/src/rtif/rt_image_rules.txt`: which values are safe for the RT. Refuse a value only if it can harm the RT, for example as an index or a length. The menus often allow less than Lua or an edited file.
4. Run `tools/generate-rt-image.sh`, see [RT image](code-generation.md#rt-image).
5. A field that depends on the hardware needs a fixed layout in `rtif/split_profile_v1.h`, because RT and UI can be different boards.

A new last value of an enumeration can need a new limit. If a rule of the form `v <= LAST_VALUE` names the old one, `tools/generate-rt-image.sh` stops and so does the drift check. `rtif/rtif_limits.cpp` compares the limits of the messages: change it together with `ModuleSettingsMode`, `ChannelsProtocols` and `AutomaticPromptsCategories`, for which no build reports a new last value.

### The messages

Messages that an old RT and a new UI need for an update are frozen: the lines of `tests/rtif/golden.txt` never change. All other messages can change at any time, because RT and UI of different builds exchange nothing else. A change of the behaviour goes into the specification in the same pull request.

## Checks of the CI

The gates run in every pull request with a change of the firmware, the drift check if an input of a generated file changes.

| Job | What a failure means |
|---|---|
| Split gates / Gates | A static rule is broken; the line `FAIL <rule>` names it, and the head of `tools/split-gates.sh` explains it. `rtif-in-gui`: add the file to `rtif-in-gui.txt`, or use a macro; if it no longer uses such names, remove its line. `golden`: a frozen message has changed; undo it |
| Split roles / Unit tests with the split layout | A unit test depends on the layout of one board, or the image rules do not fit |
| Split roles / Protocol tests | A message or the link has an error, or its coverage is too low |
| Codegen drift / RT image, Simulator string list | A generated file is old: run the generator and commit its output |
