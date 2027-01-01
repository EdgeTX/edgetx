# Maintaining the RT/UI Split

On a split radio, EdgeTX runs as two programs: the **RT** reads the sticks, runs the mixer and controls the modules; the **UI** has the screen, the storage, Lua and the sounds. The [interface specification](rt-ui-interface-spec.md) defines what they exchange and is the reference for every rule.

[Radios with a separate RT](../split-radio/differences.md) describes the differences for users.

This page says how to build and test both, and what a change of shared code needs.

## Roles and source folders

The CMake option `SPLIT_ROLE` selects the role: `NONE` (an unsplit radio, the default), `RT` or `UI`. Each role needs a build directory of its own.

| Folder below `radio/src` | Content |
|---|---|
| `rtif` | Used by both: messages, link, the image of the settings with its rules, values that the RT changes itself |
| `rtif/rt` | RT: state, requests, stored images, port to the hardware |
| `rtif/ui` | UI: link task, mirror of the RT, push of the settings, requests, start of RF and notices |
| `tests/rtif` | Tests of the protocol and of the RT; `run.sh` for all tests |
| `tests/rt_host` | The RT firmware as a program on a PC, with emulated modules |
| `tests/rtif_ui` | Tests of the UI, which runs as a program without a window |
| `tests/reference` | EdgeTX without a split as a program, for the comparisons in `tests/rtif_ui` |

Shared code uses the macros of `rtif/rtif_macros.h`, or `#if defined(RTIF_ROLE_RT)` and `#if defined(RTIF_ROLE_UI)`. A build without a split must not change: its flash and RAM stay the same.

The host program of the RT is a `SIMU` build. What only the simulator does instead of a radio is under `#if defined(SIMU_HARDWARE)` (`rtif/rtif_config.h`), not under `SIMU`.

`tools/split-gates.sh` keeps a list of the GUI and Lua files that use such names, `tools/split-gates/rtif-in-gui.txt`. A file gets into the list in the commit that needs it.

## Build and test

All commands start in the root of the source tree, with all submodules. `run.sh` writes below `build-rtif`; its head explains the options.

The RT firmware for a board that defines `RTIF_BOARD_ID`, and the check that no source of the UI is in it:

```shell
cmake -S . -B build/split-rt -DCMAKE_BUILD_TYPE=Release -DPCB=X10 -DPCBREV=TX16S -DSPLIT_ROLE=RT
cmake --build build/split-rt --target arm-none-eabi-configure
cmake --build build/split-rt/arm-none-eabi --target firmware --parallel
tools/split-gates.sh --map build/split-rt/arm-none-eabi/radio/src/firmware.map
```

The tests:

| Command | What it tests |
|---|---|
| `radio/src/tests/rtif/run.sh test` | messages and link |
| `radio/src/tests/rtif/run.sh cov` | coverage of the protocol, at least 90 % of the branches |
| `radio/src/tests/rtif/run.sh rt` | the RT firmware through its link and its inputs |
| `radio/src/tests/rtif/run.sh ui` | the UI with a simple model of the RT and with the RT firmware; mixer, sounds and edits in comparison with an unsplit EdgeTX |
| `radio/src/tests/rtif/run.sh other` | an RT and a UI of different builds. It changes `rtif_proto.h` until it ends, so build nothing else in this tree at the same time |
| `radio/src/tests/rtif/run.sh fuzz 60` | random input for 60 s |
| `FLAVOR=split_v1 tools/commit-tests.sh` | the unit tests with the data layout of a split radio (`SPLIT_PROFILE`), and the image rules |
| `tools/split-gates.sh` | static rules; `--base <commit>` also compares with an older commit |

`radio/src/tests/rtif/run.sh sim` starts the simulator of the UI with the RT firmware behind it.

!!! note
    RT and UI only work together if they are built from the same state of `radio`, `cmake`, `CMakeLists.txt` and the submodules. A test with a program from an older build ends with "Radio part firmware differs".

## When you change shared code

### A field of the model or the radio settings

1. Decide where the field belongs. `ModelCoreData` and `RadioCoreData` are the image that the RT gets: what the mixer, the modules, the telemetry or the special functions need. A field that only the screen, the storage or Lua need, such as a name, goes into the derived part `ModelData` or `RadioData`. The RT does not have that part, and for it the next steps do not apply.
2. Change the structure and its YAML as for every radio.
3. Give a field of the image a line in `radio/src/rtif/rt_image_rules.txt`: which values are safe for the RT. Refuse a value only if it can harm the RT, for example as an index or a length. The menus often allow less than Lua or an edited file.
4. Run `tools/generate-rt-image.sh`, see [RT image](code-generation.md#rt-image).
5. If the RT changes the field itself, tell the UI: with `RTIF_PATCH` for a setting. Trims, global variables and states that change all the time are "owned" values and have a path of their own (`rtif_owned.h`).
6. A field that depends on the hardware needs a fixed layout in `rtif/split_profile_v1.h`, because RT and UI can be different boards.

A new last value of an enumeration can need a new limit. If a rule of the form `v <= LAST_VALUE` names the old one, `tools/generate-rt-image.sh` stops and so does the drift check. `rtif/rtif_limits.cpp` compares the limits of the messages: change it together with `ModuleSettingsMode`, `ChannelsProtocols` and `AutomaticPromptsCategories`, for which no build reports a new last value.

### A function of the mixer or of a module

- The mixer, the inputs, the telemetry and the module drivers run only on the RT. `rtif/ui/mixer_stub.cpp` takes the place of the mixer task in the UI.
- If a menu or Lua shows a new value, the RT must report it: with a message in `rtif/rtif_proto.h`, sent in `rtif/rt/rtif_rt_state.cpp` and applied in `rtif/ui/rtif_ui.cpp`. A new message also needs a seed and a number in `tests/rtif/test_files.cpp`.
- If the UI starts an action, it sends a request (`rtif_ui_requests.cpp`), which the RT executes in `rtif_rt_cmd.cpp`. Never change a variable of the RT in the UI: this has no effect.
- A sound in the mixer or telemetry goes through `audioEvent()` or the play functions, which the RT forwards.
- A source file that the RT does not need goes into `RT_REMOVED_SRC` in `radio/src/CMakeLists.txt`; the check of the map takes the list from there.

### A menu

- A menu that only changes `g_model` or `g_eeGeneral` and calls `SET_DIRTY()` or `storageDirty()` needs nothing: the UI finds the change and pushes it.
- A menu that calls hardware or a module driver needs a request, or must be hidden in the UI role. Clause 4.4 of the specification lists what a split radio does not support.
- In Lua and in the menus of radios with a color screen, the module mode is set with `RTIF_SET_MODULE_MODE` only.

### A text of the UI role

Add `TR_...` to all files in `radio/src/translations/i18n` and `STR(...)` to the block `RTIF_ROLE_UI` in `string_list.h`, then run

```shell
cd radio/src/translations && m4 simstr.m4 string_list.h > sim_string_list.h
```

A notice at the top of the screen may be 300 px wide in each language. Add it to `tests/rtif_ui/test_ui_texts.cpp`, which measures it, and to the table in `docs/split-radio/differences.md`, with the state of RF.

### The messages

Messages that an old RT and a new UI need for an update are frozen: the lines of `tests/rtif/golden.txt` never change. All other messages can change at any time, because RT and UI of different builds exchange nothing else. A change of the behaviour goes into the specification in the same pull request.

## Checks of the CI

The gates run in every pull request with a change of the firmware, the drift check if an input of a generated file changes.

The jobs of *Split roles* run if any source of the radio changes, except the menus of the B&W radios. They take long: before a larger change of the mixer, the telemetry, the module drivers or the menus, run `run.sh rt` and `run.sh ui` yourself.

| Job | What a failure means |
|---|---|
| Split gates / Gates | A static rule is broken; the line `FAIL <rule>` names it, and the head of `tools/split-gates.sh` explains it. `rtif-in-gui`: add the file to `rtif-in-gui.txt`, or use a macro; if it no longer uses such names, remove its line. `golden`: a frozen message has changed; undo it |
| Split roles / RT link | The RT does not compile without warnings, or needs a removed source, or the map contains one. Or the build identifiers of RT and UI differ |
| Split roles / Unit tests with the split layout | A unit test depends on the layout of one board, or the image rules do not fit |
| Split roles / Protocol tests | A message or the link has an error, or its coverage is too low |
| Split roles / RT host tests, UI tests | The behaviour of the RT or the UI has changed. In a comparison (`UiCompare`, `Reference`), the split radio and the unsplit one do different things: usually the change is missing on one side |
| Split roles / Tests with another build | RT and UI of different builds do more than show the notice |
| Codegen drift / RT image, Simulator string list | A generated file is old: run the generator and commit its output |

## Port to a radio

Clause 4.5 of the [specification](rt-ui-interface-spec.md) says which values a port has to define; Table A.2-1 in its Annex A lists them. In the source:

- RT: the board defines what the head of `rtif/rt/rtif_rt.h` lists, for example `RTIF_BOARD_ID`, which is unique, and implements the port to the UI.
- UI: the target implements `rtif/ui/rtif_ui_port.h`.
- The host of the UI calls `simuStop()` when it shuts down, and leaves the program enough time: up to 2.2 s plus the time for saving. The RT keeps its supply during this time.

## How the UI saves files

The UI can be stopped at any moment, and the next start sends the stored settings to the RT. So **a name never leads to a file that is missing or not complete**. In the UI role:

- `writeFileYaml()`, `sdCopyFile()` and `writeModelLabels()` write to a second file and check each write and the closing. Then they rename it. After an error they delete it, keep the old file and return the error.
- `f_rename()` calls `fsync()` first and does not rename if this fails. Otherwise, after a loss of the supply, the new name could exist before its content.
- No file is deleted before the renaming. The storage can have two folders, and if `radio.yml` is missing in the first, an older one in the second would be loaded without a message.
- A new model is written before the radio settings name it.

New code that saves a model or the radio settings has to use these functions.

At the end of the program, `edgeTxClose()` saves first, then takes over the session time of the RT, saves again and only then stops the link. The session time is added only if the RT has confirmed that it has given it away. So it is never counted twice; it can be lost.

Known limits:

- After an error, EdgeTX tries to save again later, without a message on the screen. If the storage is full when the program ends, the last changes are lost. If it is full when a model is created, the radio settings can name a model that does not exist.
- `labels.yml` is written in place. Half a file can cost labels and the order of the models, but it has no data for the RT.
