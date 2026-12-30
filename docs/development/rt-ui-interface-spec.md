# EdgeTX RT/UI split interface

| Document information | |
|---|---|
| Version | 1.2.0 |
| Date | 2026-12-30 |
| Status | Published version |

## Foreword

The present document specifies the interface between the two halves of an EdgeTX radio whose firmware is split over two processors. It is written for developers who implement or review either half, and for developers who port the split firmware to a radio.

The present document and the message definitions in the EdgeTX source code (`radio/src/rtif/rtif_proto.h`) describe the same layouts and are changed together.

Some parts of the present document are not implemented yet, or no target uses them yet. Annex F lists them.

The version of the present document is not transmitted on the link. The two sides recognise equal builds by their `buildId` (clause 9.5).

## Modal verbs terminology

The following verbal forms have a fixed meaning in the present document:

- "shall" and "shall not" state a requirement. An implementation that does not meet it does not conform to the present document.
- "should" and "should not" state a recommendation. A port can deviate from it for a good reason.
- "may" and "need not" state a permission.
- "can" and "cannot" state a possibility or a capability.

Sentences in the present tense without one of these forms describe facts or the behaviour that results from the requirements. Notes, examples and informative annexes contain no requirements.

## Introduction

EdgeTX normally runs as one firmware on one microcontroller. On a split radio, a small microcontroller runs the part with real-time deadlines: inputs, mixer, RF modules and telemetry reception. A host with an operating system runs the user interface, Lua, storage and audio. Both parts are built from the same EdgeTX source tree and communicate through a serial link.

The interface has three main properties:

- The real-time part continues to control the RF modules when the user interface crashes, hangs or is absent.
- The user interface holds the master copy of the configuration and sends it to the real-time part as complete binary images. The real-time part reports its runtime state and the few configuration values that it changes itself.
- Both parts normally come from the same build. A small set of messages is identical in all builds, so that two different builds can recognise each other and update the real-time part.

## 1 Scope

The present document specifies the interface between the real-time part (RT) and the user interface part (UI) of the EdgeTX radio control transmitter firmware. It covers:

- the division of functions between RT and UI, and the build roles;
- the safety model and the operations that need a key press on the radio;
- the state, events, commands and streams that RT and UI exchange;
- the ownership and synchronisation of configuration data;
- the storage of the configuration on the RT;
- the handshake, the wire protocol and the message layouts;
- timeouts and the behaviour after failures;
- the start of the RT, its boot guard and its firmware update;
- the values that a port to a radio defines, and the conformance tests.

The present document applies to radios of every vehicle type. It uses only states that EdgeTX already has: RF on or off, telemetry streaming, throttle-warning position and battery voltage.

The following is outside the scope of the present document:

- Lua on the RT and the mixer on the UI;
- compatibility with the protocols of a manufacturer's original firmware;
- protection against a person who can press the keys of the radio;
- continued operation of the RT across a reboot of the UI side on radios whose UI side switches the supply of the RT;
- USB serial (CDC) functions of the RT.

## 2 References

### 2.1 Normative references

The following documents are necessary for the application of the present document.

- [1] IETF RFC 1982: "Serial Number Arithmetic".
- [2] NIST FIPS PUB 180-4: "Secure Hash Standard (SHS)".
- [3] S. Cheshire and M. Baker: "Consistent Overhead Byte Stuffing", IEEE/ACM Transactions on Networking, Vol. 7, No. 2, April 1999.

### 2.2 Informative references

The following documents are not necessary for the application of the present document, but they help the reader.

- [i.1] USB Implementers Forum: "Universal Serial Bus Device Class Specification for Device Firmware Upgrade", Version 1.1.
- [i.2] EdgeTX source code: <https://github.com/EdgeTX/edgetx>.

## 3 Definition of terms, symbols and abbreviations

### 3.1 Terms

For the purposes of the present document, the following terms apply:

**accepted commit:** commit that the RT has answered with `SYNC_ACK{OK}`

**active image:** RT image that the RT currently uses

**boot mode (of a module):** state in which an RF module runs its own bootloader, selected by its BOOT strap

**class A operation, class K operation:** operation of the class that clause 5.2 defines

**cold path:** start of the RT application that loads the images from flash and runs the startup checks

**commit:** transfer of one complete RT image from the UI to the RT, ended by `SYNC_COMMIT`

**confirm chord:** two or more keys that are read by the RT and that the user presses together to confirm a class K operation

**debug UI build:** UI that is built with the debug build type

NOTE: A package that is only marked as debuggable is not a debug UI build.

**extent:** contiguous byte range of an image

**fast path:** start of the RT application that restores the images and the runtime state from the no-init block and does not run the startup checks

**flex switch:** switch whose position follows from a pot input that the user assigns to it

**frozen subset:** messages and rules that are identical in every build

**housekeeping:** periodic RT task that clause 11.2 specifies

**image kind:** one of the two RT images, radio or model, as selected by the message field `target`

**in flight:** (of an owned field) sent by the UI in an `OWNED_WRITE` and not yet settled as specified in clause 7.2.7

**link reset:** end of a link session as specified in clause 9.3

**link task:** RT task that sends and receives the messages of the link

**loader:** part of the RT bootloader that writes a new RT firmware image

**mirror:** copy of RT runtime state in the memory of the UI

**mixer tick:** one execution of the mixer

**model switch:** change of the active model. On the RT, it is the commit of a model image while NO_MODEL applies, or with a `modelId` (clause 7.5.1) that differs from the active `modelId`. On the UI (clauses 7.2.7 and 7.5.3), it is a change of the `modelId` of its current model

**no-init block:** RAM area of the RT that is not initialised at a start and keeps its content across every reset except a power-on reset

**NO_MODEL, NO_RADIO:** states in which the RT has no valid model image or no valid radio image, as specified in clause 13.5

**owned field:** runtime value inside a configuration structure that the RT writes

**patch:** transfer of a configuration change that originates on the RT to the UI

**power-on:** start of the RT whose sampled reset flags include the power-on reset flag or the low-voltage reset flag

**push:** transaction in which the UI sends one image to the RT, from `SYNC_BEGIN` to `SYNC_ACK`

**reliable frame:** frame on channel 2

**RT image:** binary copy of the radio or model configuration without the fields marked `UIONLY`, with the additions of clauses 7.4 and 7.6.1

**runtime scratch:** runtime value inside a configuration structure that the RT keeps across a commit and does not report as an owned field

**same-model commit:** commit of a model image whose `modelId` equals the active `modelId`

**slot:** flash area that holds one stored image

**startup hold:** state in which a startup check keeps the RF pulses off

**target:** split radio hardware, consisting of the RT processor, the UI host and the link between them

**UI loss:** state in which the RT regards the UI as absent, as specified in clause 6.8

**unsplit radio:** radio on which one EdgeTX firmware contains the functions of both RT and UI

**UP:** link state in which both sides have identified the session of the other side as specified in clause 9.3

### 3.2 Symbols

For the purposes of the present document, the following symbols apply:

- `APP_START`, `APP_END`: first address of the RT application area in flash and first address after it
- m: index of an RF module
- P: period of the RF pulses; 0 while pulses are off
- t: image kind
- `T_UI_ALIVE`, `T_UI_LOOP`, `T_UI_LINK_ON`, `T_LUAMIX_OUT`, `T_RT_ALIVE`, `T_SYNC`, `T_CONFIRM`, `T_RANGE`, `T_CALIB`: timers specified in clause 12.1

The following notation is used for data:

- u8, u16, u32, u64: unsigned integer of 8, 16, 32 or 64 bits
- i8, i16, i32: signed integer of 8, 16 or 32 bits in two's complement
- name[n]: array of n elements
- `NAME{a, b}`: message or structure NAME with the fields a and b
- b0, b1, b2, b3: bytes of the frame header; "bit 0" is the least significant bit of a value
- 0x: prefix of a hexadecimal number
- 1 KB: 1024 bytes

### 3.3 Abbreviations

For the purposes of the present document, the following abbreviations apply:

| Abbreviation | Meaning |
|---|---|
| ACK | Acknowledgement |
| ADC | Analogue-to-Digital Converter |
| ASCII | American Standard Code for Information Interchange |
| CFN | Custom Function (data structure of a special function) |
| COBS | Consistent Overhead Byte Stuffing |
| CRC | Cyclic Redundancy Check |
| CRSF | Crossfire serial protocol |
| DFU | Device Firmware Upgrade |
| DMA | Direct Memory Access |
| ECC | Error Correcting Code |
| ELRS | ExpressLRS |
| GPS | Global Positioning System |
| GUI | Graphical User Interface |
| GVar | Global Variable |
| IMU | Inertial Measurement Unit |
| LED | Light Emitting Diode |
| MCU | Microcontroller Unit |
| NRST | Reset pin of the MCU |
| PPM | Pulse Position Modulation |
| RAM | Random Access Memory |
| RF | Radio Frequency |
| RGB | Red, Green, Blue |
| RSSI | Received Signal Strength Indicator |
| RT | Real-Time part of the split firmware |
| RTC | Real-Time Clock |
| SD | Secure Digital (memory card) |
| SDL | Simple DirectMedia Layer |
| SHA | Secure Hash Algorithm |
| SRAM | Static Random Access Memory |
| SWD | Serial Wire Debug |
| UART | Universal Asynchronous Receiver Transmitter |
| UI | User Interface part of the split firmware |
| USB | Universal Serial Bus |
| VBUS | USB supply voltage |
| YAML | YAML Ain't Markup Language |

## 4 General description and requirements

### 4.1 Architecture

**RT.** The RT is an EdgeTX firmware without a user interface on a small MCU. It executes inputs, mixer, curves, flight modes, GVars, logical switches, timers, the special functions that are not UI functions, RF modules, telemetry reception, failsafe and watchdog. It stores a binary model image and a binary radio image in flash. The RT contains no GUI, Lua, SD card, YAML, audio or USB device function, except the USB joystick of clause 17.5 and USB DFU in the bootloader, where the target provides them.

**UI.** The UI contains the complete EdgeTX user interface, Lua, YAML storage, audio and logs. It is an application on a host with an operating system, built from the native SDL build of EdgeTX. On an Android host it uses the Android backend of SDL, which provides display, touch and key input.

**Link.** RT and UI are connected by a serial transport (UART). The baud rate is defined per target within the limits of clause 11.6. A target whose processors share memory may use a shared-memory transport instead; clause 10.1 specifies the differences.

**Bundled firmware.** The RT firmware is delivered inside the UI application. RT and UI normally run the same build. Any other pair of builds shall use only the frozen subset (clause 9.6) and the update procedure (clause 14).

### 4.2 Requirements on a split radio

#### 4.2.1 RT autonomy

The RT shall keep the mixer and the RF modules running when the UI application crashes, hangs or is absent.

The UI may perform every operation that the menus and Lua of an unsplit radio can perform, with the same effect on RF (item 1 of Annex C). Reboot, loader entry, passthrough, module bridge and module boot mode shall need a key press on the radio.

The RT MCU should have a supply that the UI side cannot switch off. If the UI side can switch the supply, a reboot of the UI side also restarts the RT. The documentation of such a target shall state this limitation and the resulting interruption of RF.

#### 4.2.2 Recovery of RF after an unexpected reset

After a watchdog, fault, software or NRST reset with RF on, the RT shall send the first channel frame within 100 ms, without the UI. This time includes the exchange of device information with the module. Item 13 of Annex C lists the exceptions.

The bootloader shall restore the module pins within 1 ms after the reset, so that the internal module does not reboot (clause 13.1). Clause 13.7 specifies an exception.

NOTE: After the CRSF driver has sent the model ID, it sends pings instead of channel frames until the device information of the module is known. After the module was switched off and on, the driver sends channel frames until the first valid frame of the module, and only then the model ID.

#### 4.2.3 Equivalence

A model shall behave the same on a split radio as on an unsplit radio, except for the differences in Annex C.

#### 4.2.4 Independence from the board

The protocol implementation (`radio/src/rtif/`) shall contain no board-specific code paths or constants. It may use an opaque `boardId` that comes from the board file.

### 4.3 Build roles

#### 4.3.1 Role selection

The build option `SPLIT_ROLE` shall select the role of a build with the values and macros of Table 4.3.1-1.

**Table 4.3.1-1: Build roles**

| `SPLIT_ROLE` | Defined macros | Use |
|---|---|---|
| `NONE` (default) | none | unsplit radio, simulator |
| `RT` | `RTIF_ROLE_RT`, `RTIF_SPLIT` | RT |
| `UI` | `RTIF_ROLE_UI`, `RTIF_SPLIT` | UI |

`RTIF_ROLE_RT` and `RTIF_ROLE_UI` shall not both be defined. A build that defines neither of them is a build for an unsplit radio. Any other value of `SPLIT_ROLE` shall stop the configuration with an error. One build directory shall be used for one role only; the configuration of a directory for another role shall stop with an error.

#### 4.3.2 RT role

The build options `GUI`, `LUA`, `LUA_MIXER`, `DANGEROUS_MODULE_FUNCTIONS`, `BOOTLOADER`, `CLI` and `USB_SERIAL` shall be off for the RT, also in `DEBUG` builds. The RT shall not use the Lua memory allocator (`USE_CUSTOM_ALLOCATOR`).

The RT shall not contain:

- the GUI with its bitmaps, fonts and graphics library;
- Lua and its memory allocator;
- YAML storage, SD card and file system;
- the update of module firmware from the SD card or over the air;
- audio playback and recording, model audio files and logs;
- translations;
- the command line interface;
- the USB functions of an unsplit radio, except a USB joystick according to clause 17.5;
- an embedded copy of the bootloader.

Texts that the RT creates itself, for example the names of GPS sensors and of the main inputs, shall not be translated.

#### 4.3.3 UI role

The UI shall not execute the mixer or the functions that belong to it (`evalMixes`, `evalInputs`, `evalFlightModeMixes`, `doMixerCalculations`, `pulsesStart`, `pulsesStop`). A debug build of the UI shall detect such a call by an assertion (`RTIF_RT_ONLY`).

The UI shall provide the functions `mixerTaskStarted()` and `mixerTaskRunning()` of the mixer task as follows:

- `mixerTaskStarted()` shall return true from the point in the start-up at which an unsplit radio starts its mixer (clause 18.1).
- `mixerTaskRunning()` shall return true while `ST_FAST` is fresh (`T_RT_ALIVE`, clause 12.1).

The native build of EdgeTX, on which the UI is based, defines `SIMU`, which also selects simulator behaviour in common code. The UI shall not use this simulator behaviour where a real radio behaves differently. The condition of such code shall exclude the UI role. The UI role shall be built only for radios with a colour display. The configuration for another radio shall stop with an error.

### 4.4 Functions that are not supported

The following functions are not supported on a split radio. The corresponding Lua functions shall return `nil`, and the UI shall hide the corresponding menu entries:

- the serial, IMU and RGB LED functions of Lua;
- the Lua functions `accessFramePush` and `accessFramePop`, and the ACCESS tools that use them;
- the Lua function `sportTelemetryPush` for a module that is not a Multi module;
- the DSMP tools that use the Lua function `multiBuffer`;
- `WATCHDOG_TEST`;
- flashing of modules and of the bootloader from the SD manager;
- every function of a PXX2 module except normal operation, range check and ACCST bind;
- the spectrum analyser and the Ghost menu;
- receiver options, sensors and RF power of AFHDS3;
- Bluetooth;
- the selection of the antenna of the internal module;
- updates of external devices through the S.Port update connector;
- the USB joystick, on a target whose RT does not have one (clause 17.5).

The UI need not hide tools that are Lua scripts on the SD card. Their unsupported functions return `nil`.

NOTE 1: The data of these functions stays on the RT, and no message carries it.

The RT shall be built without `EXTERNAL_ANTENNA` and uses the internal antenna. The check `checkExternalAntenna` is therefore not supported.

The UI shall not write `md->afhds3.rfPower` from the return value of `get_current_rfpower_level()`, because that function has no module information on the UI.

The following hardware is not supported:

- radios whose hats serve as trims or keys (`USE_HATS_AS_KEYS`);
- a bind key that writes `ModuleData` (`bindButtonHandler`), which shall not run on the RT;
- a GPS receiver in the radio.

NOTE 2: Item 10 of Annex C lists the effects that are visible to the user.

### 4.5 Values defined per target

The present document leaves some values to the target. Table A.2-1 lists them. A port shall define every value in that table.

## 5 Safety model

### 5.1 Threat model

The UI can be faulty or under the control of an attacker, for example through another application or a compromised host. The RT alone shall therefore enforce the following:

- Input from the link shall not corrupt the memory of the RT (clause 10.11), and the RT shall validate every image (clause 7.7).
- The RT shall not perform a class K operation without a key press on the radio.
- Input from the link shall not starve an RT task and shall not reset the RT.
- The wear of the flash shall be bounded (clause 8.4).
- The RT shall end temporary modes automatically after UI loss (clause 5.4).

Every other operation that a hostile UI can perform is also available to a person in the menus of an unsplit radio or to a Lua script (item 1 of Annex C).

### 5.2 Operation classes

Every command and every reliable request belongs to one of two classes:

- **Class A:** The RT shall execute the operation whenever an unsplit radio allows it, after validation and with the timing of an unsplit radio, also with RF on.
- **Class K:** The operation leaves the running RT firmware, or hands a UART or a module to the UI. The RT shall execute it only after one key press on the radio (clause 5.3) and only if the preconditions of the operation are met (clause 14.9).

### 5.3 Confirmation by key press

The RT shall handle a request for a class K operation as follows:

1. The RT stores the request with its operation and payload, sends `EV_CONFIRM_REQ{op, 10 s}`, and plays the buzzer pattern of the operation (clause 17.4) every 2 s.
2. The RT accepts only the confirm chord, pressed after the request and held for at least 1 s.
3. From the request until the release of the chord, `ST_INPUTS` reports the keys of the chord as released.
4. At execution, the RT checks the preconditions again. It then sends `EV_CONFIRM_DONE{op, result}` and `CMD_RESULT{result}` with the result OK, PRECONDITION, EBUSY or CANCELLED. The RT shall not send the `CMD_RESULT` of a class K command earlier. The two messages can arrive in either order.
5. After a successful confirmation of a reboot or loader entry, the RT continues as specified in clause 13.4.

Figure E.3-6 shows an example.

Only one request shall be pending at a time. The following events shall cancel a pending request:

- the end of `T_CONFIRM` (10 s);
- `CMD_CONFIRM_CANCEL`;
- UI loss;
- a link reset, after which the RT shall not send a `CMD_RESULT` for the request;
- a second request for a class K operation, which shall itself be answered with EBUSY.

The RT shall answer a request that the target does not support with UNSUPPORTED, and a `PASSTHRU_OPEN` with a port or baud rate that is not in the list of the target with EINVAL, without a confirmation. These requests, and requests that clause 15.6 refuses with EBUSY, shall not cancel a pending request.

The confirm chord, the key combination that skips the startup checks and the key combination that starts the loader at power-on shall use keys that the RT reads. Each of the three combinations shall have at least two keys, and none shall contain all keys of another one. A combination counts as pressed only if exactly its keys are pressed. The confirm chord shall not use trim keys. These rules shall be checked at compile time.

On a target whose RT cannot read keys, these combinations have no effect, and the previous paragraph applies only to their definition in the source code. The RT of such a target cancels every class K request that needs a confirmation when `T_CONFIRM` expires. A startup hold can then be released only in the other ways of Table 17.1.2-1. The documentation of the target shall state this.

### 5.4 Automatic revert after UI loss

On UI loss the RT shall:

- set the module modes BIND and RANGECHECK to NORMAL; if the mode was BIND and the module is a DSMP module, the RT shall also set a pending restart of the module;
- abort a running calibration and restore the previous calibration;
- close the module bridge, the passthrough port and the module boot mode;
- cancel a pending confirmation.

During UI loss, and until the UI is present for the first time, the RT shall answer every class K request, `CMD_SET_MODULE_MODE` with the mode BIND or RANGECHECK, and `CMD_CALIB{SET_MIDPOINT}` with PRECONDITION.

Housekeeping shall evaluate all timeouts of clause 12.1, except `T_LUAMIX_OUT`. This timeout shall be evaluated each time the value of a Lua output is read, each time a `LUAMIX_OUT` arrives (clause 16.1), and at each evaluation of the startup hold of a Lua output (clause 17.1.1). For all other timeouts, the link task shall only record arrival times.

NOTE: A link task that hangs therefore has the same effect as UI loss. Housekeeping itself is supervised by the watchdog (clause 11.3).

### 5.5 Invariants of the RT

- The mixer shall never wait for link input or output. It shall wait for a commit only during the critical section of clause 7.1 and during the setup of a USB joystick (clause 17.5).
- No message shall reboot the RT or start the loader without a key press.
- The link functions of the RT shall use static memory only.

## 6 Information exchange

### 6.1 State from RT to UI

The RT shall send the state messages of Table 6.1-1. They are not acknowledged, and the latest message replaces earlier ones.

**Table 6.1-1: State messages from RT to UI**

| Message | Content | Rate |
|---|---|---|
| `ST_FAST` | fast state, see below | 50 Hz |
| `ST_INPUTS` | raw and calibrated value of each stick and pot (see below and clause 6.2), switch positions, raw keys and raw trims; the keys of the confirm chord are masked (clause 5.3) | 50 Hz |
| `ST_TIMERS` | value and state of 3 timers, `sessionTimer`, `s_timeCumThr`, `s_timeCum16ThrP`, `flashLoaded` of the model image (clause 7.2.5) | 10 Hz |
| `ST_TELEM` | telemetry items (clause 10.10.8) | see below |
| `ST_SLOW` | slow state, see below | 2 Hz, and within 200 ms after a change |
| `ST_SUB` | data that the UI has subscribed to with `CMD_SUBSCRIBE`: `anas`, `ex_chans`, trainer inputs | at most 25 Hz |
| `TUN_TELEM_RX` | raw telemetry frames for Lua: CRSF frames only while subscribed, packets of a Multi module always (clause 15.4); frames can be lost | as received |

For each analogue input with an index less than `adcGetMaxCalibratedInputs()`, `ST_INPUTS` shall contain:

- the raw value: `getAnalogValue()`, before calibration, inversion and filter;
- the calibrated value: `calibratedAnalogs[]`, after dead zone and throttle reversal and, while pulses run, after the trainer.

Both values shall come from the same evaluation of the inputs on the RT.

`ST_FAST` shall contain:

- flags: pulses running, telemetry streaming, reasons of the startup hold, NO_MODEL, confirmation pending;
- the flight mode;
- the 32 channel outputs of type i16;
- the states of the logical switches;
- for the model and for the global context: `activeFunctions` (one bit for each function that is a state, for example the variometer) and `activeSwitches` (one bit for each special function whose switch is on). The UI shall use only the bits of functions that run on the RT;
- `cfsState`;
- RSSI.

`ST_SLOW` shall contain:

- the battery voltage;
- per module: protocol, mode and `crsf {isELRS u8, major u8, minor u8, revision u8, name[16]}`;
- `allowNewSensors`;
- the trainer state;
- the transmit credit for telemetry (clause 10.12);
- `flashErr` (clause 8.2).

The RT shall send an `ST_TELEM` item when it changes, at most at 10 Hz per item. It shall also send the item of every slot whose `inUse` bit is set (clause 7.4) at least every 2 s, with or without a value.

NOTE: The repetition corrects the UI after a lost or repeated frame.

The field `kind` of an item shall be the view of the RT. The length of an item therefore never depends on the configuration of the UI.

### 6.2 Reception by the UI

- The UI shall apply all state and events from the RT in its main loop, which is the loop that runs GUI and Lua. This includes every loop in which a dialog waits for the user. In each iteration it shall empty the transport queue before it increments `uiLoopCounter`. It shall take the messages from the queue one at a time, because a message can open such a dialog. Exceptions: when the message arrives, the transport thread shall pass the raw keys and raw trims of `ST_INPUTS` to the key driver of the UI, and shall play the sound of an `EV_AUDIO`. It shall play an `EV_AUDIO` once, when it accepts the frame in order. This message needs no space in the queue.
- A link reset shall take effect in the order of the queue: after the messages of the old session and before those of the new one. Until then, the UI shall refuse every request of the main loop.
- The transport thread of the UI shall queue the received frames, send `UI_HEARTBEAT` (clause 6.7), and send and repeat `LUAMIX_OUT` (clause 16.1). It shall read `uiLoopCounter` at the time it sends the heartbeat.
- The transport thread shall acknowledge a reliable frame only when it has queue space for it. The part of the queue for reliable frames shall hold at least 160 frames. If there is no space for a message that is not acknowledged, the transport thread shall drop it.
- The UI shall write mirrored values into the global variables that the GUI of an unsplit radio reads, without a call of `storageDirty`. Exception: a changed `cfsState` shall mark the model YAML file as changed, as `cfsSetState` does on an unsplit radio. Clause 7.2.5 specifies when the UI shall not write it.
- While a `CMD_SET_MODULE_MODE` for module m is unanswered, the UI shall ignore the mirrored mode of module m.
- While a `CMD_DISCOVER_SENSORS` is unanswered, the UI shall ignore the mirrored `allowNewSensors`.
- The UI shall not calibrate analogue values itself and shall not call `getADC()`. It shall write the raw values with `setAnalogValue()` and the calibrated values into `calibratedAnalogs[]`. It shall set `anaIn()` by a call of `anaSetFiltered()` with the calibrated value, limited to −1024 to +1024. For multi-position pots, the rule after this list applies.
- After each `ST_INPUTS` that it applies, the UI shall call `getSwitchesPosition()`, with `startup` = true for the first one after the link has come UP and for the first one after a load of a model (clause 18.1). No other code of the UI shall call this function.
- The UI shall take the position of every switch, including the flex switches, from `ST_INPUTS`.
- When `T_RT_ALIVE` expires (clause 12.1), the UI shall report all keys and trims as released. It shall report a key or trim as pressed again only after an `ST_INPUTS` has shown it as released. It shall treat telemetry in the same way as an unsplit radio that receives none: not streaming, RSSI 0, sensor values old. All other mirrored values shall keep their last state.
- The UI shall apply mirrored state, except keys and trims, only while the RT has reported the model of the UI as active. This is the case while NO_MODEL does not apply and the last `STATE_SUMMARY` or `SYNC_ACK{OK}` for the model image in the current link session has shown that the `modelId` of the current model of the UI is active (`lastAckedModelId`, clause 7.5.2). From the sending of the `SYNC_BEGIN` of a model image with a `modelId` that differs from `lastAckedModelId` until the end of this push, no model counts as reported. If the push ends by timeout, this continues until the next `SYNC_ACK{OK}` for the model image or the next `STATE_SUMMARY`. This condition does not apply to the flags "pulses running", NO_MODEL and "confirmation pending" of `ST_FAST`, to `ST_INPUTS` and to the battery voltage and the trainer state in `ST_SLOW`, which do not depend on the model. The UI shall evaluate them always, except during a load. When this condition becomes false, the UI shall treat telemetry as at the expiry of `T_RT_ALIVE`. After `STALE` or `CRC`, the model from before the push counts as reported again. After `INVALID` for a model image, the next `ST_FAST` decides: with NO_MODEL, no model counts as reported (clause 7.5.4, step 5); otherwise the model of the pushed image does. Until then, `INVALID` changes nothing. `INVALID` for a radio image never changes which model counts as reported.
- While the RT has not reported the model of the UI as active, the UI shall send no command for the model or a module. During a load, clause 18.1 applies. Otherwise `CMD_RESTART_MODULE`, `CMD_SET_MODULE_MODE` with the mode BIND, `CMD_TIMER` and `CMD_STICKY_LS` shall wait as specified in clause 7.5.3; the UI shall refuse every other one. In the present document, the commands for the model or a module are `PASSTHRU_OPEN` and all `CMD_*`, except `CMD_CALIB`, `CMD_SUBSCRIBE`, `CMD_RESET_GLOBAL_TIMER`, `CMD_REBOOT`, `CMD_CONFIRM_CANCEL`, and the commands that end a state of a module: `CMD_SET_MODULE_MODE` with the mode NORMAL, `CMD_BRIDGE{off}` and `CMD_MODULE_BOOT{off}`.
- The UI shall save a mirrored value in the model file only if it has applied this value since it loaded this model, also after the link was lost. Clause 7.2.5 contains further conditions for persistent values and `cfsState`.
- `PLAY_SWITCH_MOVED` shall be empty in the UI role, because the RT sends this sound as `EV_PLAY`.
- The UI shall compute the variometer tone from the mirrored telemetry, under the conditions of an unsplit radio (telemetry is streaming, no FAI mode). The RT shall not send variometer events.
- The UI shall calculate the throttle graph of the statistics page from `ST_TIMERS`: each time `sessionTimer` has advanced by at least 10 s, it shall add one value: the increase of `s_timeCum16ThrP` since the previous value, multiplied by 2 and divided by the advance of `sessionTimer` in seconds. If one of the two values has become smaller, the UI shall start a new interval.

For a calibrated multi-position pot, the UI shall first restore the exact step, because the dead zone has moved the calibrated value. It shall calculate `anaIn()` in integer arithmetic as follows:

```c
step = ((v + 1024) * count + 1024) / 2048;
anaIn = step * 2049 / count;    // limited to at most 2048
```

In this calculation:

- `v` is the calibrated value of the pot from `ST_INPUTS`;
- `count` is the value from the calibration of the pot, which is the number of its positions minus 1.

`getSwitchesPosition()` and `getMovedSwitch()` shall use the same `count` from the calibration in the UI role, and not the fixed number of 6 positions of the simulator (clause 4.3.3).

NOTE: If a main loop that hangs fills the queue, the missing acknowledgements cause a link reset, and the handshake of clause 9 synchronises both sides again.

### 6.3 Requests of the UI

#### 6.3.1 Terms for the transmission of a request

A reliable frame is "queued" when the UI puts it into its transmit queue for reliable frames. It is "sent" when it gets its sequence number (clause 10.4). A UI timer that counts from the sending of a frame shall start when the frame is sent.

#### 6.3.2 Limits

- At most 4 requests shall wait for a reply at a time. Requests in this sense are `CMD_*`, `PASSTHRU_OPEN`, pushes, `OWNED_DUMP_REQ`, `FW_BEGIN` and `FW_END`.
- The UI shall hold a further request, without queuing it, until a request ends. It shall queue held requests in their order. The UI shall have places for at least 128 held requests and shall refuse a request for which there is no place. At least 16 places shall not be available to requests of Lua. The last held `CMD_TELEM_VALUE` with the same `idx` and `unit` as a later one shall take all arguments of the later one and keep its place, except for the units of cells and of date and time, and except if a `CMD_TELEM` or a `CMD_FLIGHT_RESET` is held behind it.
- At most one push shall be held or in progress. A held push shall be sent before every held command. The load of a model shall end a push whose `SYNC_BEGIN` is not sent yet, and every held command for the model or a module (clause 6.2). Other held requests shall stay.
- `CMD_CONFIRM_CANCEL` does not count as a request and shall never be held. At most one `CMD_CONFIRM_CANCEL` shall be unanswered. The cancel for a class K command that timed out shall be queued before any held request.
- At most 2 `PASSTHRU_DATA` frames shall be queued, or sent and not yet acknowledged. The writer (Lua or the serial bridge) shall wait otherwise.

#### 6.3.3 End of a request

A request ends at its final reply, at its UI timeout or at a link reset.

A link reset drops every queued reliable frame without a sequence number on both sides (clause 9.3) and ends every open request, held or not. The UI shall also drop its state of pending commands. While the link is not UP, the UI shall refuse every request. While the builds differ, it shall refuse every request that is not in the frozen subset (clause 9.7). A Lua function whose request is refused shall report a failure in the way of an unsplit radio, where it can report one.

A push that ends shall drop its frames that have no sequence number yet.

The main loop of the UI shall not stop until a request has ended, except during the shutdown (clause 18.3). If a request of the GUI ends without OK or is refused by the UI, the UI shall show a notice that does not block. An automatic push is not a request of the GUI in this sense; Table 7.5.2-1 applies to it.

#### 6.3.4 Timeouts of requests

The UI shall apply the timeouts of Table 6.3.4-1.

**Table 6.3.4-1: Timeouts of UI requests**

| Request | Timeout |
|---|---|
| `CMD_*` | 2 s |
| class K command | 2 s from sending; after the arrival of `EV_CONFIRM_REQ`: `EV_CONFIRM_REQ.timeoutS` + 2 s from that arrival. At the timeout the UI queues `CMD_CONFIRM_CANCEL` |
| push | 2 s from the sending of its `SYNC_BEGIN` (clause 7.5.2) |
| `OWNED_DUMP_REQ` | until it is sent again or its repetition ends (clause 7.2.10) |
| `FW_BEGIN` | 35 s |
| `FW_END` | 5 s (clause 14.4) |

### 6.4 Events from RT to UI

The RT shall report the events of Table 6.4-1 as reliable messages.

**Table 6.4-1: Events from RT to UI**

| Message | Content or purpose |
|---|---|
| `EV_AUDIO` | audio event |
| `EV_PLAY` | play request: file of a special function, snapshot of a value, duration, model event, tone of a trim, countdown of a timer |
| `EV_HAPTIC` | vibration |
| `EV_DISPLAY` | trims that have moved, for the display of the trim values |
| `EV_POPUP{msgId}` | message that an unsplit radio shows as a popup |
| `EV_OWNED` | changed owned values (clause 7.2.6) |
| `EV_CONFIG_PATCH` | configuration change from the RT (clause 7.3) |
| `EV_SENSOR_CREATED` | new telemetry sensor (clause 7.4) |
| `EV_MODULE{m}` | Multi bind finished on module m (clause 6.6.1) |
| `EV_MULTI_LIST{m}` | list of the protocols of the Multi module m (clause 15.4) |
| `EV_CONFIRM_REQ`, `EV_CONFIRM_DONE` | confirmation by key press (clause 5.3) |

- The repetition of play special functions shall run on the RT. The RT shall treat `IS_PLAYING()` as false. The UI shall drop a play request whose `playId` is still playing.
- When its transmit queue for reliable frames is full, the RT shall drop `EV_AUDIO`, `EV_PLAY`, `EV_HAPTIC` and `EV_MODULE` and count them. This also applies to events that occur while the link is not UP. For `EV_DISPLAY`, the RT shall collect the trims that have moved and send them in one message when there is room; while the link is not UP, it shall discard them. While a background music function is active, the RT shall repeat its `EV_PLAY` every 100 ms. An `EV_POPUP` shall not be dropped: the RT shall keep it, at most once for each `msgId`, until the UI is present (clause 6.8) and the transmit queue of the RT accepts it. The RT shall not drop `EV_MULTI_LIST`. After a link reset it shall send the complete list again.
- Patches, sensor creations and owned values are state that the link task creates again. They are therefore not lost.
- For a file that a special function plays, `EV_PLAY` shall carry the file name of the special function. The UI shall build the path on the SD card.
- `EV_AUDIO.event` shall be the number of the sound in `AUDIO_SOUNDS`. This enumeration shall not depend on the board in a split build.
- `EV_HAPTIC.event` shall be the argument of `hapticQueue::event()`: `AU_SPECIAL_SOUND_LAST` plus the parameter of the special function.
- `EV_POPUP` shall use a separate `msgId` for each message. The messages are: 0: PXX2 bind successful, 1: PXX2 registration successful, 2: module upgrade required (module information), 3: authentication failure, 4: module upgrade required (authentication), 5: antenna warning, 6: telemetry sensor table full, 7: Multi module without a failsafe setting. The UI shall show the popup of an unsplit radio, with its sound, once per event.
- Where the target connects the vibrator to the RT, the RT shall drive the vibrator itself, also for the vibration that accompanies audio functions (according to `hapticMode`), and shall not send `EV_HAPTIC`.

### 6.5 Commands from UI to RT

The UI shall use the requests of Table 6.5-1. The RT shall apply to each request the rules of its class in this table (clause 5.2).

**Table 6.5-1: Commands and requests from UI to RT**

| Request | Purpose | Class |
|---|---|---|
| `CMD_TIMER{reset/set, idx, value}` | reset or set a timer (`timerReset`, `timerSet`, Lua `model.setTimer`) | A |
| `CMD_FLIGHT_RESET{check}` | flight reset from the GUI; does not stop the pulses (clause 6.6.6) | A |
| `CMD_RESET_GLOBAL_TIMER{type}` | statistics reset; `type` is TOTAL, ALL, SESSION, THROTTLE or THROTTLE_PCT (clause 6.6.3) | A |
| `CMD_TELEM{reset/clear idx}` | telemetry reset (`telemetryReset`), clear one sensor (Lua `sensor:clear()`) | A |
| `CMD_DISCOVER_SENSORS{on}` | switch the discovery of new sensors on or off (`allowNewSensors`) | A |
| `CMD_TELEM_VALUE{idx, id, subId, instance, value, unit, prec}` | value from Lua `setTelemetryValue` (clauses 6.6.4 and 7.4) | A |
| `CMD_STICKY_LS{idx, on}` | set a sticky logical switch (Lua `setStickySwitch`) | A |
| `CMD_STARTUP_ACK{holds}` | release a startup hold (clause 17.1.2) | A |
| `CMD_SET_MODULE_MODE{m, mode}` | bind, range check and normal operation (clause 6.6.1) | A |
| `CMD_TRIM_OP{op, ch}` | `op` is `copyTrimsToOffset`, `moveTrimsToOffsets`, `copySticksToOffset` or `copyMinMaxToOutputs` | A |
| `CMD_PREFLIGHT_CAPTURE` | store the switch positions of the preflight check | A |
| `CMD_FAILSAFE_CAPTURE{m}` | store the custom failsafe values of module m | A |
| `CMD_RESTART_MODULE{m}` | restart module m (clause 11.4) | A |
| `CMD_CALIB{step}` | calibration (clause 6.6.2) | A |
| `OWNED_WRITE` | change of owned values by GUI or Lua (clause 7.2) | A |
| `SYNC_BEGIN`, `SYNC_DATA`, `SYNC_COMMIT` | image commit and model switch (clause 7.5) | A |
| `CMD_REBOOT{normal / loader}` | reboot, RT update; for the loader also the preconditions of clause 14.9 | K |
| `CMD_BRIDGE{on}` | open the module bridge towards the module (clause 15.2) | K |
| `CMD_BRIDGE{off}` | close the module bridge towards the module (clause 15.2) | A |
| `CMD_MODULE_BOOT{on}` | module boot mode (clause 15.2) | K |
| `CMD_MODULE_BOOT{off}` | end the module boot mode (clause 15.3) | A |
| `PASSTHRU_OPEN` | open the passthrough port (clause 10.7) | K |
| `CMD_CONFIRM_CANCEL` | cancel a pending confirmation | A |
| `CMD_SUBSCRIBE{mask u8}` | select optional data (clause 6.6.5) | A |

Table 6.5-2 gives an overview of the results of a `CMD_*` or `PASSTHRU_OPEN` other than OK and EINVAL.

**Table 6.5-2: Results other than OK and EINVAL**

| Result | Request and condition |
|---|---|
| PRECONDITION | `CMD_RESTART_MODULE`, `CMD_TRIM_OP`, `CMD_FAILSAFE_CAPTURE`: pulses are off (clause 17.1.3) |
| PRECONDITION | `CMD_TELEM_VALUE`: the slot does not match (clause 7.4) |
| PRECONDITION | `CMD_CALIB`: step out of order (clause 6.6.2), or `SET_MIDPOINT` during UI loss (clause 5.4) |
| PRECONDITION | `CMD_SET_MODULE_MODE` with the mode BIND or RANGECHECK: UI loss (clause 5.4) |
| PRECONDITION | class K request: UI loss (clause 5.4), or a precondition of the operation is not met (clause 5.3) |
| EBUSY | `CMD_STICKY_LS`: the buffer of the RT for these commands is full |
| EBUSY | `CMD_SET_MODULE_MODE` with the mode BIND or RANGECHECK: the RT reads the list of protocols of this module (clause 15.4) |
| EBUSY | class K request: another one is pending (clause 5.3), or clause 15.6 refuses it |
| CANCELLED | class K request: cancelled (clause 5.3), or its opening has ended (clause 15.6) |
| UNSUPPORTED | `CMD_SET_MODULE_MODE`: mode that clause 6.6.1 does not accept |
| UNSUPPORTED | class K request: function that the target does not have (clauses 5.3 and 13.4) |

### 6.6 Execution of commands

#### 6.6.1 Module mode

- The RT shall set the module modes BIND and RANGECHECK back to NORMAL on UI loss.
- The RT shall end the range check mode after at most 60 s (`T_RANGE`).
- The RT shall accept only the modes NORMAL, BIND and RANGECHECK, and BIND for a PXX2 module only if the module binds with ACCST. It shall answer every other mode with UNSUPPORTED and leave the mode unchanged.
- The UI shall write its local copy of the mode at once. It shall send `CMD_SET_MODULE_MODE` only if the new mode differs from the local one, except in the case of clause 7.5.3. If the last mode that the UI requested for a module is NORMAL, and the RT reports BIND or RANGECHECK while no command for this module is unanswered, the UI shall send NORMAL again.
- Every write of a module mode by Lua or by the GUI of a radio with a colour screen shall use `RTIF_SET_MODULE_MODE`, because a direct write to `moduleState[].mode` does not reach the module. This does not apply to the member functions of `ModuleState` for PXX2 modules, such as `startBind()` and `readModuleSettings()`: their functions are not supported (clause 4.4).
- The protocol scan of a Multi module runs on the RT only (clause 15.4). While it runs, the RT shall answer BIND and RANGECHECK with EBUSY, and NORMAL with OK without a change of the mode.

At every change of the mode by this command, by the automatic revert (clause 5.4) or by `T_RANGE`, the RT shall also:

- set `multiBindStatus` of a Multi module to INITIATED for the mode BIND, and to NONE for every other mode;
- call `resetPulsesAFHDS2()` for an internal AFHDS2A module.

When `multiBindStatus` becomes FINISHED, the RT shall send `EV_MODULE{m}`. The UI shall then call `setMultiBindStatus(m, MULTI_BIND_FINISHED)`, and the GUI ends the bind.

#### 6.6.2 Calibration

The steps of `CMD_CALIB` are `START`, `SET_MIDPOINT`, `MOVE_STICKS` and `STORE`. Housekeeping shall execute the calibration on the RT as follows:

- `START` shall always be accepted. It aborts a running calibration; otherwise it has no effect.
- `SET_MIDPOINT` shall be accepted only while no calibration runs. It starts the calibration and keeps the previous calibration for an abort.
- `MOVE_STICKS` shall be accepted only directly after `SET_MIDPOINT`, and not a second time.
- `STORE` shall be accepted only after `MOVE_STICKS`. It ends the calibration.
- The function of a step shall run once when the step is accepted. The functions of `SET_MIDPOINT` and `MOVE_STICKS` shall also run in every housekeeping period while the calibration is in that step.
- The RT shall answer a step that is out of order with PRECONDITION and shall not execute it.
- The RT shall abort the calibration and restore the previous calibration on UI loss and 120 s (`T_CALIB`) after the last accepted step. The restore shall set `noInitStorePending` (clause 8.7).
- A commit of the radio image shall not end a running calibration. The swap (clause 7.5.5) shall keep the active `calib` and shall take all other fields from the received image, except the fields of the merge (clause 7.5.4, step 4). `calib`, `potsConfig` and `chkSum` of the received image then become the previous calibration.
- While a calibration runs, every image that the RT stores in the no-init block or in a flash slot shall contain the previous calibration (`calib`, `potsConfig`, `chkSum`) instead of the values that are being measured.

The UI shall send `CMD_CALIB{step}` only when the step differs from the last step that it sent. It shall forget the last step at a link reset. If a step other than `START` does not end with OK, the UI shall set the calibration page back to its first step, send `START`, and show that the calibration was not stored. If the link is not UP, or if a link reset ends this `START`, the UI shall send it when the link is UP again with equal builds.

While a calibration runs, the mixer shall use the calibration state of the RT.

Figure E.4-4 shows the states of the calibration.

#### 6.6.3 Statistics and timers

On `CMD_RESET_GLOBAL_TIMER` the RT shall reset `sessionTimer` and the values `s_timeCum*` according to `type`, in the same way as the Lua function `resetGlobalTimer` of an unsplit radio. The UI shall reset its own `globalTimer`, which is a `UIONLY` field, only with the types TOTAL and ALL.

#### 6.6.4 Telemetry

`CMD_TELEM_VALUE` shall never affect telemetry streaming, RSSI or the alarms for a lost link. The RT shall drop the message (clause 10.11) unless all of the following conditions are met:

- `idx` is less than `MAX_TELEMETRY_SENSORS`;
- `unit` is not greater than `UNIT_TEXT`;
- `prec` is not greater than 4;
- if `unit` is `UNIT_CELLS`, the number of cells in bits 24 to 31 of `value` is not greater than 8.

The UI shall check `prec` and the number of cells before it converts the arguments of Lua `setTelemetryValue` to the types of the message. If one of them is out of bounds, the function shall return `false`, and the UI shall neither allocate a slot nor send a message. The UI shall replace a unit above `UNIT_TEXT` by `UNIT_RAW`, as an unsplit radio does.

NOTE: The conversion of telemetry values uses a table with the powers of ten up to 10 000.

When the GUI changes `allowNewSensors`, the UI shall write its local copy and also send `CMD_DISCOVER_SENSORS` (macro `RTIF_SET_ALLOW_NEW_SENSORS`).

#### 6.6.5 Subscription

The bits of the mask of `CMD_SUBSCRIBE` select `anas`, `ex_chans`, trainer inputs and `TUN_TELEM_RX`. The bit `TUN_TELEM_RX` selects CRSF frames only; the packets of a Multi module need no subscription. Each command replaces the previous mask. With equal builds, the UI shall subscribe to `anas`, `ex_chans` and the trainer inputs after each link UP (clause 9.5), and shall keep these bits set in every later mask, because every source of the GUI and of Lua can read them. A link reset shall clear the mask.

#### 6.6.6 Flight reset

The special function "Reset flight" shall set `rtFlightResetPending`. For this variable and for `CMD_FLIGHT_RESET{check}`, housekeeping shall execute `flightReset(check)` under `mixerTaskLock`, outside the mixer tick. The special function uses `check` = 1.

In the next one to three mixer cycles after a flight reset, the mixer settles the flight mode and sends no channels, as on an unsplit radio (`mixerPrimeStep()`). The module stays switched on.

The special function "Reset flight" shall run on the RT and shall not use `CMD_FLIGHT_RESET`. The RT shall apply the repeat delay of the special function (`isRepeatDelayElapsed`).

Where the flight reset includes startup checks, the RT shall evaluate only the throttle, switch and pot warnings (clause 17.1.1).

#### 6.6.7 Idle timeout of class K modes

The RT shall close the module bridge, the module boot mode and the passthrough port on UI loss, at a link reset, and after 60 s without activity. It shall also close a passthrough port that is stuck (clause 10.7).

### 6.7 Streams from UI to RT

The UI shall send the messages of Table 6.7-1. They are not acknowledged.

**Table 6.7-1: Streams from UI to RT**

| Message | Content | Rate |
|---|---|---|
| `LUAMIX_OUT` | mask of 9 scripts; per script its state and at most 6 output values of type i16 | at once with new values (Lua cycle of 50 ms), and repeated every 50 ms (clause 16.1) |
| `UI_HEARTBEAT` | `uiState`, `luaState`, `uiLoopCounter` (number of iterations of the main loop) | 20 Hz, from the transport thread |
| `UI_ACTIVITY` | none | at most 2 per second, while touch or host key events occur |

On `UI_ACTIVITY` the RT shall call `inactivityTimerReset(ActivitySource::Keys)`.

The RT shall use the bit "reloading" of `luaState` in the same way as an unsplit radio uses the reload state of its own Lua interpreter: play special functions are held back while the permanent scripts load. This applies to play special functions and to the vibration by special functions, and to no other special function. During UI loss (clause 6.8), the RT shall ignore this bit. The RT shall also hold the same special functions back from its start until the UI is connected for the first time (`T_UI_LINK_ON`).

### 6.8 UI loss

The RT shall detect UI loss when one of the following conditions is met:

- no valid heartbeat has arrived for `T_UI_ALIVE`;
- `uiLoopCounter` has not advanced for `T_UI_LOOP`;
- the UI has sent a `HELLO` with a new `bootId`.

UI loss shall end only through `T_UI_LINK_ON` (clause 12.1). The UI is present from the end of `T_UI_LINK_ON` until the next UI loss. Figure E.3-8 shows an example.

NOTE: A main loop that is busy for less than `T_UI_LOOP` is not UI loss. The Lua outputs keep their values during this time (clause 16.1).

### 6.9 Division of the remaining functions

The RT shall:

- evaluate the function switches (`evalFunctionSwitches`), and report the result as `cfsState`; the UI shall take the state from there;
- evaluate battery alarms, trainer settings, the check for a missing Multi failsafe setting and the inactivity check;
- start a protocol scan of a Multi module only at the first start of the module after the cold path and, for the external module, after `rtModelActivate()`, and never after a start on the fast path, because a scan replaces the channel frames;
- end every fatal error with a system reset;
- never switch the radio off (clause 17.3).

The UI shall:

- evaluate the UI special functions after its start-up (clause 18.1);
- evaluate the key lock (`checkKeysLock`) on the mirrored keys;
- use the mirrored startup-hold bits in the throttle and switch warnings;
- use the mirrored `crsf` fields of `ST_SLOW` as the status of a CRSF module;
- provide the labels of the Multi protocols until the RT has sent a list (clause 15.4);
- show no RT value for the mixer stack and for the maximum mixer duration;
- not evaluate the function switches, the battery alarms, the trainer settings and the check for a missing Multi failsafe setting, and not count down the timeouts of telemetry.

## 7 Data ownership and synchronisation

### 7.1 General rules

1. The UI shall hold the master copy of the configuration: the YAML files and the structures `g_model` and `g_eeGeneral`. The RT shall hold the RT image, which consists of the same structures without the `UIONLY` fields and with the additions of clauses 7.4 and 7.6.1.
2. Configuration shall flow from UI to RT as one complete image per commit (clause 7.5).
3. Runtime state shall flow from RT to UI through the mirror (clause 6.1).
4. Owned fields (clause 7.2) are runtime values inside the configuration structures that the RT writes. The last writer wins, as on an unsplit radio, except where clauses 7.2.7 to 7.2.10 specify another result.
5. The RT shall not change the configuration when it loads an image. It shall not repair curves, sort mixer lines or correct settings. The validator rejects invalid data (clause 7.7). The UI shall repair the data before a push.
6. The swap of a commit shall hold `mixerTaskLock` and suspend the scheduler only for the check of `patchSeq`, the merge of owned fields and runtime scratch, the adaptation of the states of the function switches (clause 7.2.3), the copy, the deletion of the extents, the calculation of `curveEnd`, `updateMixCount` (clause 7.5.5) and, at a model switch, the new reported values of the owned fields (clause 7.2.6). This critical section should take at most 100 µs. The setup of a USB joystick (clause 17.5) is not part of this critical section: it follows while the RT still holds `mixerTaskLock`, but with the scheduler running. The sequences for modules and for a model switch shall run outside the lock.

### 7.2 Owned fields

#### 7.2.1 Definition

The RT and the UI shall handle exactly the fields of Table 7.2.1-1 as owned fields.

**Table 7.2.1-1: Owned fields**

| Field | Changed on the RT by | Changed by the UI through |
|---|---|---|
| `flightModeData[].trim[]` (complete `trim_t`) | trim keys, instant trim, trim special functions | `OWNED_WRITE` |
| `flightModeData[].gvars[]` (raw `gvar_t`) | `setGVarValue`, special function ADJUST_GVAR | `OWNED_WRITE`, also for Lua `setGlobalVariable` |
| `logicalSw[].lsState` (sticky) | evaluation of the logical switches | `OWNED_WRITE`; `CMD_STICKY_LS` for Lua `setStickySwitch` |
| `failsafeChannels[]` | `setCustomFailsafe`, special function SET_FAILSAFE | `CMD_FAILSAFE_CAPTURE`, `OWNED_WRITE` |

The owned unit shall be the raw 16-bit word as stored:

- `trim_t`, which contains the trim value (11 bits, signed) and the trim mode (5 bits);
- `gvar_t`, which contains a value or, above `GVAR_MAX`, a code that links to the value of another flight mode;
- one failsafe channel.

For `logicalSw[]`, the owned unit shall be only the bit `lsState`. The other parts of that word (`v1`, `v3`, `andsw`, `lsPersist`) are configuration.

`RadioData.globalTimer` is not an owned field but a `UIONLY` field. Clause 18.3 specifies how the UI adds the session time to it.

#### 7.2.2 Bounds

The RT shall check owned values only against the bounds of their storage, as listed in Table 7.2.2-1.

**Table 7.2.2-1: Storage bounds of owned values**

| Field | Valid values |
|---|---|
| GVar | `GVAR_MIN` to `GVAR_MAX + MAX_FLIGHT_MODES − 1` |
| trim (complete raw word) | 0 to 65535; every trim value is valid |
| trim mode | values of its enumeration |
| failsafe channel | −32768 to +32767; this includes the special values |
| `lsState` | 0 or 1 |

- The RT shall drop an `OWNED_WRITE` completely if one of its entries is out of bounds or names an unknown field or index. It shall count this as a message that a decoder dropped (clause 10.11).
- `OWNED_WRITE` has no reply.
- The UI shall check the same bounds before it sends, and shall never send an entry that is out of bounds. It shall show the message "Radio part rejected `<field>`" until the value is corrected. This check shall not prevent the push of a model image.
- GVar values outside their configured minimum and maximum shall be accepted. They shall be limited only when they are used, as on an unsplit radio.

#### 7.2.3 Runtime scratch

The following values are runtime scratch. The RT shall keep them from the active image at a commit:

- `customSwitches[].state`;
- `sfPushState`;
- the CFN parameter `val2` of PUSH_CUST_SWITCH, for special functions of the model and of the radio.

If a commit changes the field `type` or `group` of a function switch, or the setting "always on" of a group, the RT shall adapt the states as part of the merge, inside the critical section of the swap. The mixer then never uses the new configuration with the old states. The RT shall apply the following rules in this order:

1. A switch whose `type` has become `SWITCH_TOGGLE` is off. This applies to the field in the model and to the field in the radio settings; a commit of the radio image changes the state in the active model image.
2. The switches whose `group` has changed are handled in the order of their index. Such a switch is off if another switch of its new group is on that was already in this group or has a lower index. The switches without a group count as one group. A switch whose `type` in the model is `SWITCH_GLOBAL` counts as a switch without a group, whatever its field `group` contains; this also applies to rule 3.
3. In a group that is always on and in which no switch is on, the first switch is on. This applies only to a group that has become always on, or that is the old or the new value of a changed field `group`.

A commit that runs the sequence of clause 7.5.6, or that ends NO_RADIO, shall not apply these rules. For the model image, `rtModelActivate()` sets the states. For the radio image, the RT shall instead call `setFSStartupPosition()` for the active model image, after the copy and inside the critical section.

NOTE: The rules react to changes of the fields and not to changes of the type in effect, as the menus of an unsplit radio do. A change of the type in the model to `SWITCH_GLOBAL` therefore changes no state, neither of this switch nor of its old group. In contrast to the menus, only the result of all edits in one commit counts: the order of the edits and a setting that was changed and changed back have no effect.

After the load of an image from the no-init block or from flash, the RT shall set `sfPushState` and the `val2` of every PUSH_CUST_SWITCH to zero. At a model switch, it shall do this for the model image.

#### 7.2.4 Persistent values

The values of persistent timers and `persistentValue` of sensors are mirrored. The UI shall write them into `g_model` when it flushes the storage, as an unsplit radio does. The YAML file of the UI is their durable copy.

When it stores the images in the no-init block, the RT shall also save its persistent timers and persistent sensor values into its active image. These bits are masked, so that `rtImageCrc` does not change (clause 7.5.1). The RT shall restore the values at the activation of the model.

#### 7.2.5 flashLoaded

`flashLoaded` is one bit per image kind. It means that the active image was loaded from flash on the cold path (clause 13.2) and that no commit of this image kind has been accepted since. The RT shall keep the bit in the `rt[]` entry of the no-init block (clause 8.6), so that it survives the fast path.

- The first accepted commit of an image kind with `flashLoaded` set, if it is not a model switch, shall run the model-switch sequence (clause 7.5.6) if the pushed image differs from the active image in any byte. Otherwise it shall be a plain swap. In both cases the commit clears the bit.
- A model switch shall also clear the bit of the model image.

For the model image, this first commit shall take from the pushed image the values that an unsplit radio saves at power-off:

- The merge keeps the pushed `customSwitches[].state` of switches with `FS_START_PREVIOUS`.
- The image carries the pot positions of `POTS_WARN_AUTO`, which the startup checks of the sequence use.
- The activation restores persistent timers and `persistentValue`.

Before this commit, an `OWNED_WRITE` that changes the `lsState` of a sticky logical switch with `lsPersist` shall set the state of this switch in the same way as `CMD_STICKY_LS`. It shall not change any other logical switch.

From a `STATE_SUMMARY` with `flashLoaded` of the model image until the next `SYNC_ACK{OK}` for a model image or the next `STATE_SUMMARY` without this bit, the UI shall not apply mirrored values of persistent timers and persistent calculated sensors, and not the mirrored `cfsState`. Clause 6.2 specifies the other cases.

#### 7.2.6 Reports of the RT

The link task shall compare the active owned fields with a copy of the last reported values at 10 Hz. It shall report changes as `EV_OWNED`. An applied `OWNED_WRITE` marks its fields as not reported, so that every applied write is reported back.

At a start, the RT shall set this copy to the owned values of the active image before the first comparison, on the fast path after it has restored the owned values. At a model switch, it shall set this copy to the owned values of the received image, inside the critical section of the swap.

Except in the case of clause 7.2.5, a written `lsState` does not change the state of the switch while the mixer runs. The next evaluation overwrites it, and the RT reports its own value.

The UI shall drop every `EV_OWNED`, `OWNED_DUMP` and `EV_SENSOR_CREATED` whose `modelId` is not its current model.

#### 7.2.7 Application by the UI

`rtOwned` is the copy of the owned values of the RT that the UI keeps. The UI shall process an `EV_OWNED` as follows:

- It writes the value into `g_model` and `rtOwned`, marks the YAML file as changed, and does not start a push.
- At most one `OWNED_WRITE` per field shall be in flight. The UI keeps the sent value in `sentOwned` until the first `EV_OWNED` entry for the field arrives.
- If this entry equals `sentOwned`, it is the report of the UI's own write, and the UI updates only `rtOwned`. Any other entry is applied, because the RT wins. In both cases the field is no longer in flight.
- If no entry arrives within 1 s after the `OWNED_WRITE` was sent, the field is no longer in flight and `rtOwned` stays unchanged.
- At an `OWNED_DUMP`, a model switch or a link reset, no field is in flight any more.
- For a GVar with `popup` set, the UI also sets `gvarLastChanged` and `gvarDisplayTimer`, as `setGVarValue` does.

#### 7.2.8 Transmission by the UI

At every comparison (clause 7.5.2, step 2), the UI shall first send an `OWNED_WRITE` for each owned field of `g_model` that differs from `rtOwned` and is not in flight.

The RT shall drop an `OWNED_WRITE` whose `modelId` is not the active one. While the RT runs another model, the UI shall therefore send no `OWNED_WRITE`.

#### 7.2.9 rtNewer

`rtNewer` is one bit per owned field. It means that the RT has changed the field and that the UI has not acknowledged the change. A change by an RT function shall set the bit. The RT shall clear the bit only on the basis of its own state in RAM, as follows:

- **Report.** For each field, the RT keeps `reportSeq`, the sequence number of the reliable frame that carried the latest `EV_OWNED` or `OWNED_DUMP` entry of the field for the active model. `reportSeq` is invalid while that entry is queued without a sequence number. A change by an RT function, a link reset and a model switch also make it invalid.
- **Acknowledgement.** An acknowledgement covers the sequence number s if s lies after the send base before this b2, up to and including the accepted b2, of the current session (clause 10.4). When an acknowledgement newly covers a valid `reportSeq`, the field becomes "clear-pending", but only if the field still equals the reported value.
- **Baseline.** The baseline is the `uiLoopCounter` of the first `UI_HEARTBEAT` in a frame that was received after the frame whose b2 carried the acknowledgement. The frame that carried the acknowledgement does not count itself.
- **Clearing.** The RT clears the bit when a later heartbeat shows `uiLoopCounter − baseline ≥ 2`, with the difference taken as a signed 32-bit number. So a counter below the baseline, as after a restart of the UI, does not clear the bit. One baseline applies to all fields that are clear-pending at a time. A newer acknowledgement that covers a report sets a new baseline.
- **Cancellation.** A change by an RT function cancels the clear-pending state of the field. A link reset drops every `reportSeq`, every clear-pending state and the baseline; the bits stay set.
- **Other events.** An applied `OWNED_WRITE` clears the bit and the clear-pending state of its fields. A model switch drops all clear-pending states, and the activation of the pushed image clears all bits. A commit for the same model keeps the bits.

The RT shall keep the bits together with the owned values in the `rt[]` entry of the no-init block, outside `rtImageCrc`. The fast path restores the bits. After a load on the cold path, all bits are cleared. Each `OWNED_DUMP` entry carries the bit as bit 7 of `field`.

#### 7.2.10 Synchronisation by a dump

- With equal builds, the UI shall send `OWNED_DUMP_REQ` each time the model of the UI becomes the reported active model of the RT (clause 6.2), also after a load. With different builds, clause 14.9.3 specifies when the UI sends it.
- If the UI has processed no complete dump within 1 s after the sending, it shall send the request again. For the UI, a dump is complete when it has processed all parts of clause 10.10.20 in order, without a load of a model or a link reset between them. Any complete dump ends the repetition, also an empty one and one that the UI drops because of its `modelId`. A link reset ends it, too, and with equal builds also the load of a model. The UI shall apply every entry at once, also if the dump does not become complete, because the RT counts it as delivered.
- The RT shall ignore an `OWNED_DUMP_REQ` while a dump is in progress. A link reset ends a dump.
- While NO_MODEL applies, the RT shall answer an `OWNED_DUMP_REQ` with an empty dump (clause 10.10.20) and shall send no `EV_OWNED`. The `modelId` of the RT is then 0, also in `STATE_SUMMARY`.
- The UI shall apply an entry with `rtNewer` set to `g_model` and `rtOwned`, because the RT wins.
- For an entry without `rtNewer`, the UI shall set only `rtOwned`. Step 2 of clause 7.5.2 then writes the fields that differ, because the UI wins.
- If the UI drops an entry of an `EV_OWNED`, or an entry of an `OWNED_DUMP` with `rtNewer`, because of its `modelId`, it shall mark this value of this model, because the RT has already counted its report as delivered. It shall treat an `OWNED_DUMP` entry of this model with a mark as an entry with `rtNewer` set. When the UI applies an entry of an `EV_OWNED` or an `OWNED_DUMP`, it shall delete the mark of this value. The marks shall stay over a link reset. The UI shall delete all marks before it marks a value of a further model, when a push of the model image of another model ends with `OK` or `INVALID`, and at a `STATE_SUMMARY` that shows another `modelId`, NO_MODEL or `flashLoaded` for the model image.
- The UI shall save the applied RT values to the YAML file through its normal storage procedure.

NOTE: Items 5 and 21 of Annex C describe the effects for the user.

### 7.3 Configuration changes from the RT (patches)

#### 7.3.1 Sources

The RT shall send the configuration changes of Table 7.3.1-1 to the UI as patches.

**Table 7.3.1-1: Sources of patches**

| Source | Image kind |
|---|---|
| results of `copySticksToOffset`, `copyTrimsToOffset`, `copyMinMaxToOutputs`, `moveTrimsToOffsets` and of the preflight capture | model |
| calibration; the extent covers `calib`, `potsConfig` and `chkSum` | radio |
| correction of the configuration from the device information of a CRSF module | model |
| corrections by DSMP, AFHDS3, FlySky and Multi, for each protocol that is in the build; the AFHDS2A bind writes `flysky.rx_id` and `header.modelId` | model |
| discovery of sensors (clause 7.4) | model |

The following changes stay on the RT and shall not be sent as patches:

- the change of `instance` of a FrSky S.Port sensor by `isSameInstance`;
- the correction of an `flysky.rx_freq[0]` that is out of range to 50 by `resetPulsesAFHDS2()`.

NOTE: The PXX2 ACCESS bind and the receiver reset, which write `receiverName`, are not available on the RT (clause 4.4).

#### 7.3.2 Recording of changes

- Each source shall call `RTIF_PATCH(target, &field, size)` with the changed field. If the field is a bit field, or if several fields of a structure are written, the call shall cover the enclosing structure. Corrections by a module protocol shall cover the complete `ModuleData` entry.
- A source that can write the same value repeatedly (DSMP bind, configuration reply of AFHDS3) shall make the call only when the value has changed.
- `RTIF_PATCH` shall add the extent to a static list of at most 16 changed extents and increment `patchSeq` (u16). Extents that overlap or adjoin are merged. If the list overflows, it is replaced by one extent that covers the complete image.
- No other task shall run during `RTIF_PATCH` and an update of `createdProto`, or while the link task copies the list and `patchSeq`. No interrupt handler shall call `RTIF_PATCH`.

#### 7.3.3 Condition for a commit

`patchSeqSeen` is the last `patchSeq` that the UI has processed (clause 7.3.5). It shall reach the `patchSeq` of the RT only when every changed byte has reached the UI. The RT shall accept a commit for the same model or for the radio image only if `patchSeqSeen` equals `patchSeq` at the swap (clause 7.5.5).

#### 7.3.4 Transmission

`patchSeqSent` is the `patchSeq` of the last completed snapshot.

- When `patchSeq` differs from `patchSeqSent` and no snapshot is in progress, the link task shall take a snapshot of the list, of `patchSeq` and of the active `modelId`. It shall send each extent, with the current bytes of the active image, in `EV_CONFIG_PATCH` frames with at most 192 data bytes each.
- Every frame of the snapshot, including `EV_SENSOR_CREATED`, shall carry the `modelId` of the snapshot.
- Only the last frame shall carry the `patchSeq` of the snapshot. Earlier frames shall carry `patchSeqSent`. After the last frame, `patchSeqSent` becomes the value of the snapshot.
- A snapshot without extents shall be one frame with `len` = 0 for the model image.
- The RT shall send an extent again only in a later snapshot.
- The RT shall delete the extents of an image kind only inside the swap of a commit for that image kind. A commit that switches the model deletes the extents of the old model.
- A link reset ends a snapshot in progress. After a link reset or a new `bootId` of the UI, the RT shall send all changed extents and pending sensor creations again as one snapshot, before `STATE_SUMMARY`.

#### 7.3.5 Application by the UI

- When the UI takes a patch frame from its queue (clause 6.2), it shall set `patchSeqSeen` to the `patchSeq` of this frame, also if it drops the frame. A frame that is still in the queue shall not change `patchSeqSeen`. A frame with `len` = 0 changes only `patchSeqSeen`.
- The UI shall drop a patch for the model image whose `modelId` is not the current one.
- Otherwise the UI shall call `copyToRt` for the image kind, overwrite the bytes except owned units, call `copyFromRt`, and write the YAML file (`storageCheck(true)`) before the next comparison. The next push acknowledges the extents (clause 7.5).

NOTE: Owned values reach the UI only through `EV_OWNED` and `OWNED_DUMP`. Figure E.3-5 shows an owned value and a patch.

### 7.4 Sensors without names

- The sensor field `label` is a `UIONLY` field. In the RT image, the bit `inUse` shall replace the unused bit `spare1` of `TelemetrySensor`.
- On the RT, `isAvailable()` shall return `inUse`. `init()` shall set `inUse`, the unit and the precision, and shall store no name. `copyToRt` shall set `inUse` if the label is not empty.
- When a protocol discovers a sensor, the RT shall fill the slot, which is a patch, and record the protocol in `createdProto[99]`. The entries are deleted together with the extents.
- The link task shall send `EV_SENSOR_CREATED` before the patch frame that carries the slot, in the order of the reliable stream. This also applies when the RT sends the snapshot again before `STATE_SUMMARY`.
- On `EV_SENSOR_CREATED` the UI shall call the function `*SetDefault` of the protocol to set the label.
- For a sensor from Lua `setTelemetryValue`, the UI shall allocate and name the slot in `g_model` as on an unsplit radio, which causes a push of the new slot, and shall send `CMD_TELEM_VALUE`.
- The RT shall accept the value of a `CMD_TELEM_VALUE` only for a slot of type `TELEM_TYPE_CUSTOM` in the active image that has `inUse` set and matches `id`, `subId` and `instance` by the rules of an unsplit radio. Otherwise, for example before the push of the slot, it shall discard the value and answer with PRECONDITION. The UI shall ignore this result and shall not send the value again.

### 7.5 Image commit

#### 7.5.1 Identifiers

`rtImageCrc(img)` shall be the CRC-32 of the image in which the bits of owned fields, runtime scratch and persistent values are zero. Mask, merge and application of patches shall skip named fields at bit level, because `lsState`, `customSwitches[].state` and the timer `value` share storage units with configuration bits.

The persistent-value fields are:

- the timer `value` where `timers[i].persistent` is set;
- the sensor field `id` / `persistentValue` (`id1` in the YAML file) only where `type == TELEM_TYPE_CALCULATED` and `persistent` is set.

`rtImageCrc` is used for the decision whether a push is necessary, for `SYNC_ACK.crc`, for `STATE_SUMMARY.imageCrc`, for the comparison that clears sensors, and for the soak test (clause B.11).

`modelId` shall be the CRC-32 of the name of the YAML file of the model, with the extension, without the directory and without a final zero byte. A renamed file is therefore a model switch.

Every CRC-32 in the present document shall use the polynomial 0x04C11DB7, reflected input and output, the initial value 0xFFFFFFFF and a final inversion.

NOTE: This is the CRC-32 of the ZIP file format. The check value for the ASCII string `123456789` is 0xCBF43926. Clause E.1 contains an example.

#### 7.5.2 Procedure of the UI

The UI shall keep for each image kind t:

- `lastAckedCrc[t]`, the `rtImageCrc` of the last accepted push;
- `patched[t]`, which means that a patch frame with `len` > 0 was applied, or dropped because of its `modelId`, since the last `SYNC_BEGIN` for t, or that this push did not end with OK.

For the model image, the UI shall also keep `lastAckedModelId`.

The UI shall proceed as follows:

1. The UI shall execute steps 2 and 3 every 300 ms (the comparison), and at once after the load of a model. This shall not depend on a call of `storageDirty`, because EdgeTX changes some settings without it. While the UI loads a model, it shall execute neither step 2 nor step 3; it shall do so after the load. The UI shall also not execute them before it has processed the `STATE_SUMMARY` of the link session, while a push is in progress, and, if the RT runs the current model, before the dump of clause 7.2.10 is complete. Between two `SYNC_BEGIN` there shall be at least 250 ms.
2. If the model is the same, the UI sends the pending `OWNED_WRITE` messages (clause 7.2.8).
3. For each image kind, first radio, then model, the UI creates the image with `copyToRt(t)`. The `patchSeqSeen` of the push shall be the value at the time of this copy. The UI skips t if `rtImageCrc` of the image equals `lastAckedCrc[t]` and `patched[t]` is not set. It skips the model image only if its `modelId` also equals `lastAckedModelId`.
4. The UI sends `SYNC_BEGIN`, which clears `patched[t]`, then the image in `SYNC_DATA` messages of at most 224 data bytes, then `SYNC_COMMIT`. The UI shall queue all frames of a push directly one after another, without a frame of another push between them. Each `SYNC_BEGIN` shall use a new `txn`. The UI shall accept a `SYNC_ACK` only with the `txn` of the push in progress.
5. The UI evaluates the end of the push as specified in Table 7.5.2-1.

**Table 7.5.2-1: End of a push**

| End | Action of the UI |
|---|---|
| `OK` | sets `lastAckedCrc[t]` to the `rtImageCrc` of the pushed image, and for the model image also `lastAckedModelId`; removes the notice of a failed push. The notice shall also disappear when the image equals the last accepted one again |
| every other end (other result, timeout, link reset) | sets `patched[t]`, and in addition the action below |
| `STALE` | no new push of t until `patchSeqSeen` differs from the value that was sent, or a new connection begins; then returns to step 2, at once if it already differs. The other image kind does not wait |
| `INVALID{offset}` | shows "Radio part rejected `<field>`" until a push is accepted; the RT keeps its active image or, if the push was a model switch, has no model (clause 7.5.4, step 5); no new push while `rtImageCrc` and `modelId` of the image are the same, unless a patch is applied, the last owned value that was out of bounds (clause 7.2.2) is corrected, or a new connection begins |
| `CRC` | shows the notice of a failed push; no new push under the same condition as for `INVALID` |
| timeout: no `SYNC_ACK` within 2 s after the sending of `SYNC_BEGIN` | repeats 3 times from step 2, then shows a notice; no further push under the same condition as for `INVALID` |

If the RT does not run the model of the UI 1 s after the load of a model, after the `STATE_SUMMARY` of the link session or after the end of NO_MODEL, whichever is latest, while the link is UP, the builds are equal and NO_MODEL does not apply, the UI shall show "Radio part has the previous model".

#### 7.5.3 Push before a command

Before `CMD_RESTART_MODULE` and before `CMD_SET_MODULE_MODE` with the mode BIND, the UI shall run steps 2 to 5 of clause 7.5.2 for both image kinds. It shall do this at once.

- The UI shall send the command when the push of each image kind has ended with `OK` or was not necessary.
- The UI shall drop all waiting commands when a push ends with `INVALID`, `CRC` or a timeout, also if a repetition follows, and at a link reset. If it has dropped at least one command, it shall show one notice. It shall not drop them at `STALE`. It shall refuse a command if, after `INVALID`, `CRC` or a timeout, Table 7.5.2-1 permits no new push of an image that the command waits for.
- While the command waits, the UI shall ignore the mirrored mode as for an unanswered command (clause 6.2).
- A waiting command shall not count towards the limit of 4 requests (clause 6.3.2). Its timeout of 2 s shall start when it is sent.
- A later `CMD_SET_MODULE_MODE` for the same module shall end a waiting BIND command, also if the UI refuses the later one; such a BIND does not count as dropped. If the UI refuses or drops a command with the mode BIND or RANGECHECK, it shall set its local copy of the mode to NORMAL and, if the link is UP, send NORMAL. If it refuses a `CMD_DISCOVER_SENSORS`, it shall keep the local value from before.
- A model switch shall drop the waiting commands without a notice.
- While the RT has not reported the model of the UI as active (clause 6.2), `CMD_TIMER` and `CMD_STICKY_LS` shall wait in the same way, but only for the model image. The UI shall send them when the RT has reported this model as active. A later command for the same timer or the same switch shall replace the waiting one.

#### 7.5.4 Procedure of the RT

The RT shall process a push as follows:

1. On `SYNC_BEGIN`, the RT checks that `len` equals the size of the image. If not, it drops the message without a reply, and an older transaction continues (clause 10.11). Otherwise it drops an older transaction and starts the new one.
2. On `SYNC_DATA`, the RT checks that `txn` matches and that `offset ≤ len && n ≤ len − offset` (clause 10.11).
3. On `SYNC_COMMIT` with a matching `txn` that is executed within 1 s after the execution of `SYNC_BEGIN` (`T_SYNC`), the RT checks the CRC and answers a mismatch with `CRC`. Any other `SYNC_COMMIT` is dropped without a reply.
4. If the commit is not a model switch, `rtifMergeRuntime(&staging, &active)` copies the owned units and the runtime scratch from the active image to the received image. This merge runs inside the critical section of step 6. The CFN parameter `val2` is copied only if both images have `func == PUSH_CUST_SWITCH` with the same parameters. For the radio image, the merge applies to `val2` of the global special functions. Clause 7.2.3 specifies how the merge of either image adapts the states of the function switches. For a model switch, there is no merge. While a calibration runs, the merge for the radio image also follows clause 6.6.2.
5. The RT validates the received image with `rtImageValidate`. If the image is not valid, steps 6 and 7 do not apply. If the commit is not a model switch, the RT then leaves the active image unchanged. If it is a model switch, the RT executes the model-switch sequence (clause 7.5.6) with the empty model image of a start with NO_MODEL (all bytes 0) instead of the received image, and sets NO_MODEL and clears `flashLoaded` of the model image together with the swap. RF is then off, also after a reset (clause 8.4), until the RT accepts a model image. In both cases, the RT finally answers `INVALID` with the first invalid offset of the received image.
6. The RT activates the image: a radio image or a same-model commit as specified in clause 7.5.5, and a model switch as specified in clause 7.5.6.
7. For a model switch, and for a commit that ends NO_MODEL or NO_RADIO, the RT sets `writePending` (clause 8.4). It then answers `SYNC_ACK{OK, rtImageCrc}`.

Figures E.3-3 and E.3-4 show examples of a push, and Figure E.4-3 shows the states of the transfer.

Only a commit of the model image can be a model switch. The RT shall ignore the `modelId` of a push of the radio image, also if it is not the active one. The first differing commit after a load on the cold path (clause 7.2.5) is a model switch only if it is a commit of the model image while NO_MODEL applies or with another `modelId`.

#### 7.5.5 Swap for the radio image or the same model

Inside the critical section (clause 7.1), the RT shall:

1. check that `patchSeqSeen` equals `patchSeq`; if not, leave the active image unchanged and answer `STALE`;
2. merge, adapt the states of the function switches (clause 7.2.3), copy the image, delete the extents of the image kind, calculate `curveEnd[]`, and call `updateMixCount()`.

If the RT has a USB joystick and the commit changes a setting of it, the RT shall set the joystick up again directly after the critical section, as specified in clause 17.5.

After the critical section, the RT shall also set `noInitStorePending` (clause 8.7) and clear `telemetryItems[i]` for each sensor slot whose masked bytes have changed.

#### 7.5.6 Model-switch sequence

For a model switch, the RT shall not check `patchSeq`. Changes of the old model that were not sent are dropped. The RT shall execute the following sequence:

1. `pulsesStop`, then write an `rt[]` entry with `pulsesOn` = 0. For a model switch in the sense of clause 7.5.4, then program `superseded` (clause 8.4); the sequence does not wait for this.
2. `stopTrainer()`.
3. If the mixer was running, or if the minimum time without supply (clause 15.3) of a module has not ended: wait 200 ms, so that the supply of the modules can discharge.
4. Swap the image, delete the extents of the old model, calculate `curveEnd[]`, call `updateMixCount()`, and set `noInitStorePending`. If the RT has a USB joystick, set it up again directly after the swap, as specified in clause 17.5.
5. `rtModelActivate()` (clause 13.3).
6. Startup checks (clause 17.1).
7. `pulsesStart`. Exception: the pulses stay off while a startup hold is set (clause 17.1) and, if they were off before step 1, also while a state of Table 13.5-1 applies. They also stay off until the condition of clause 8.4 for the word `superseded` is met. In these cases the sequence ends without waiting, and the later start of the pulses follows clause 17.1.1. If the pulses were on before step 1, a state of Table 13.5-1 does not prevent this later start, unless step 6 or a later evaluation has set a startup hold. NO_MODEL after an image that is not valid (clause 7.5.4, step 5) always prevents it.

During the sequence, the link task shall continue (clause 10.6).

During the complete sequence, housekeeping shall continue, but shall not execute `checkTrainerSettings()`, a pending flight reset, a confirmed class K operation or a start of the pulses.

The first differing commit of an image kind after a load on the cold path (clause 7.2.5) shall use this sequence with the following changes, unless it is a model switch:

- The check of `patchSeq` and the merge of clause 7.5.5 apply.
- Step 4 deletes only the extents of the image kind of the commit.
- Step 4 sets a USB joystick up again only if the commit changes a setting of it.
- For the radio image, `rtModelActivate()` is not executed; clause 7.2.3 specifies the states of the function switches.
- The RT shall make the check before step 1 and again directly before the swap. If it fails before step 1, the RT answers `STALE` and does nothing else. If it fails later, the RT leaves the active image unchanged, continues with the startup checks and the start of the pulses, and answers `STALE`.

#### 7.5.7 Effects of a commit on modules

The RT shall initialise a module again only through the detection of a protocol change that an unsplit radio has, through a changed `subType`, or through `CMD_RESTART_MODULE`. The RT shall also execute the actions of Table 7.5.7-1.

**Table 7.5.7-1: Actions after a change of the configuration**

| Change | Action |
|---|---|
| commit or applied owned write that changes `moduleData[m].failsafeMode` | `SEND_FAILSAFE_NOW(m)` |
| commit or applied owned write that changes `failsafeChannels` | `SEND_FAILSAFE_NOW` for every module |
| commit that changes `header.modelId[m]` of a Crossfire module | sets `moduleState[m].counter` to `CRSF_FRAME_MODELID` |
| commit that changes `moduleData[m].subType` | `pulsesModuleSettingsUpdate(m)` |
| commit of the radio image that changes `serialPort` | `initSerialPorts()` |
| commit of the radio image that changes `trainerTipOnly` | `stopTrainer()`; the check of the trainer settings then starts the trainer again |
| commit after which the type in effect of a function switch has become `SWITCH_NONE`, on a radio with colour LEDs at the function switches | switch the LED off |
| commit of the model image that changes a setting of the USB joystick, on a target whose RT has one | build the descriptor again; new connection to the USB host if the descriptor differs (clause 17.5) |

Clause 15.5 specifies when a commit first closes an open passthrough port or module boot mode.

### 7.6 Image layout

#### 7.6.1 UIONLY fields

The marker `UIONLY` shall identify the fields that are not part of the RT image. These are:

- in the model: names, the names of the inputs, bitmap, `view`, `label`, `scriptsData` and `receiverName`;
- labels of the model list (`ModelHeader.labels`);
- screens and top bar of the model (`screenData`, `topbarData`, `topbarWidgetWidth`);
- in the radio settings: the names of the switches, `view`, `globalTimer`, `currModelFilename`, and the settings for volume, speaker pitch, language, theme, shortcuts, favourites of the quick menu and the Bluetooth name.

A field that the RT uses shall not be marked `UIONLY`. Single flags in a bit field, such as the checklist flags, stay in the image, because their removal saves no space. On the RT, the marked fields do not exist, and `ModelData` is the image. The UI shall have the same structures in the namespace `RtImg`.

The radio image shall also contain the field `flexSwitchInputs`, which `RadioData` of an unsplit radio does not have, because the switch driver keeps this setting. It has one byte for each flex switch: the index of the pot input that the switch uses, or 255 if it uses none. `copyToRt` shall take the values from the switch driver of the UI and shall set entries without a flex switch to 255. The RT shall evaluate the flex switches with the field of its active image. The RT shall not change the field, and `copyFromRt` shall not copy it.

#### 7.6.2 Generated functions

The following shall be generated from the data structures (`radio/util/generate_rt_image.py`) and shall not be written by hand:

- `copyToRt` and `copyFromRt`, except the code for `inUse` (clause 7.4), `flexSwitchInputs` (clause 7.6.1) and the flag `throttle` of a Lua output (clause 16.1);
- the rules of the validator that follow from the data structures;
- the mask of `rtImageCrc`, as a function of the image;
- the layout table, which contains offset and size of every image field, the constants that the rules use, and the last value of every enumeration of an image field that is marked with `ENUM()` in the data structures or whose values depend on a build condition.

The layout table is an input to `buildId` (clause 9.1). Both roles shall also check it at compile time, so that a definition that differs between RT and UI and changes an offset, a size or the value of a constant in the table stops the build. A change of the order of bit fields with the same width is found by the generation of the table, not by the compiler. The same applies to a new value at the end of an enumeration that is marked with `ENUM()`, unless the table contains a constant that moves with it, such as `*_COUNT` or `*_LAST`.

#### 7.6.3 Layout profile

Every condition on the board, the MCU or the display that affects the image layout or the values of an enumeration that an image field stores shall be controlled by a `DATA_*` macro in a split build. A name that only marks a limit, such as `USB_MAX_MODE`, is not such a value. Both roles shall use the values of the profile `split_profile_v1.h`. The profile shall have the values of Table 7.6.3-1.

**Table 7.6.3-1: Values of the layout profile**

| Item | Value |
|---|---|
| channels | 32 |
| mixer lines, input lines, logical switches, special functions | 64 each |
| flight modes | 9 |
| GVars (`MAX_GVARS`) | 15 |
| Lua mixer scripts | 9 |
| telemetry sensors (`MAX_TELEMETRY_SENSORS`) | 99 |
| pots | 16 |
| trims | 8 |
| switches | 20 |
| flex switches | 4, included in the 20 switches |
| function switches | 8, in 4 groups |
| top bar zones | 8, for every screen width |
| `DATA_HAPTIC` | on |
| `DATA_STICK_DEAD_ZONE` | on |
| UART sample mode | on |
| settings of the status LED | on |
| `FUNC_TEST` | off, also in a build with `DEBUG` |

Each number in this table is the largest that EdgeTX supports. The number of top bar zones does not depend on the screen, so that one generated YAML file serves all boards. The macro `DATA_SPLIT` marks the parts that exist only in this layout.

- The number of pots, trims, switches, flex switches and function switches of a target shall not exceed the profile. This shall be checked at compile time in every build, in `datastructs.h` and in the switch and ADC drivers.
- RT and UI of a target shall be built with the same number of flex switches.
- `DATA_HAPTIC` shall be on, because it affects the values of an enumeration that an image field stores (`COUNTDOWN_HAPTIC`). The build option `HAPTIC` states whether a side drives a vibrator. It is defined per target.
- Hardware features that the profile does not include shall be off. Board code that uses such a feature does not compile with the profile; the port of the board shall put this code under the `DATA_*` macro.
- The Lua mixer sources shall be in every layout. `scriptsData` shall be in `ModelData` in every layout, but is not part of the image (clause 7.6.1).
- A mixer line with an empty source (`srcRaw` = 0) shall not end the list of mixer lines, as on an unsplit radio with a colour display.
- The build of the RT shall define neither `COLORLCD` nor `PCBHORUS`.

NOTE: The following conditions of the EdgeTX source affect the layout: `PCBHORUS` (spacemouse sources), `IMU` (tilt and G-force sources), `LUMINOSITY_SENSOR`, `HORUS_FIELD`, the size blocks of `COLORLCD`, `FUNC_DISABLE_TOUCH`, `HAPTIC`, `DEBUG`, `STM32H7`, `STM32F2`, `STM32F4`, `USB_CHARGE_CONTROL`, `STICK_DEAD_ZONE`, `FUNCTION_SWITCHES_RGB_LEDS`, `USE_HATS_AS_KEYS`, `STATUS_LED_*`, `VOICE_CONTROL_SENSOR`, `MODULE_BATTERY_SENSOR`, `DEBUG_LATENCY`, `VIDEO_SWITCH`, `FUNCTION_SWITCHES` with its number of groups, `NUM_TRIMS`, `MAX_GVARS`, the types `potconfig_t` and `potwarnen_t`, and `SWITCH_GLOBAL`. A source that the first three conditions add moves every later `MIXSRC_*` value.

### 7.7 Validator

The RT shall validate every received image before its activation (clause 7.5.4, step 5) and every image that it loads from flash or from the no-init block. The validator shall reject everything that a rule does not allow.

- A rule shall refuse a value only if the value can harm the RT (index, divisor, shift, bound of a loop, length of a buffer), or if no part of EdgeTX can store it. A value that the RT writes into the image itself shall always be accepted.
- Every image field shall have a rule. The rule may accept every value. The generator shall stop the build if a rule is missing.
- CFN parameters shall be checked according to `func`, and the union members of a sensor according to its type and formula.
- The fields `cell.source`, `dist.gps`, `dist.alt` and `consumption.source` of a calculated sensor shall be in the range 0 to `MAX_TELEMETRY_SENSORS`.
- An entry of `flexSwitchInputs` shall be smaller than the number of pots of the layout profile, or 255.
- Owned fields shall be checked only against the bounds of Table 7.2.2-1.

NOTE: The file `radio/src/rtif/rt_image_rules.txt` of the EdgeTX source code [i.2] contains the rule of every field. The generator reads the rules from it.

The validator shall also check the following relations:

- `thrTraceSrc` is in its range;
- the points of all curves together do not exceed `MAX_CURVE_POINTS` (512). A curve with n points counts as n, and a curve of the type `CURVE_TYPE_CUSTOM` as 2n − 2;
- for the module types of Table 7.7-1, the number of channels (`channelsCount` + 8) is at least 0 and not greater than the maximum in the table;
- the number of channels of the trainer output is 0 to 16.

**Table 7.7-1: Maximum number of channels of a module**

| Module type | Maximum number of channels |
|---|---|
| PPM | 16 |
| AFHDS2A | 14 |
| AFHDS3 | 18 |
| PXX2 (all types) | 24 |

The drivers of the other module types do not use the number of channels as a length. The validator shall not check it for these types.

The validator shall accept a module whose channels extend beyond channel 32. EdgeTX Companion can store such a model. The channels up to 32 shall be sent as on an unsplit radio. The values that a module sends for channels that do not exist are not specified, and can differ from those of an unsplit radio.

The validator shall accept a module type that the board does not support, or that excludes the other module. The module stays off, as on an unsplit radio. If `MUTUALLY_EXCLUSIVE_MODULES` is defined and both modules have a type other than `MODULE_TYPE_NONE`, both stay off.

A target whose internal and external module share a port shall define `MUTUALLY_EXCLUSIVE_MODULES` in the builds of both roles.

The RT shall ignore a configuration from an AFHDS3 module whose `phyMode` is outside its enumeration. It shall neither use nor store any part of it.

The validator shall not reject a radio image because its calibration is not valid (clause 13.5).

## 8 Storage on the RT

### 8.1 Flash areas

The RT shall store the images in the areas of Table 8.1-1.

**Table 8.1-1: Flash areas**

| Area | Size | Content |
|---|---|---|
| model slots A and B | 2 × model slot | header, word `superseded`, image |
| radio slots A and B | 2 × radio slot | header, image |

- The header of a slot shall be `{magic, buildId, modelId, seq u32, len, crc32}`. In a radio slot, `modelId` shall be 0.
- The word `superseded` shall be outside `crc32`. Its erased state means "not superseded". Every other value means "superseded".
- The size of each slot shall be the size of its content, rounded up to the erase unit of the RT flash. Each slot shall occupy its own erase units.
- The word `superseded`, the word `crc32` of the slot header and the word `magic` of the firmware image (clause 14.1) shall each have their own program unit. They shall be programmed once, from the erased state.
- The flash of the RT shall endure at least 10 000 erase cycles.

NOTE: The program unit is the smallest unit that the flash can program once, for example the ECC word.

EXAMPLE: With an erase unit of 2 KB, the store takes 2 × 6 KB + 2 × 2 KB = 16 KB.

### 8.2 Slot write

The RT shall write a slot as follows:

1. Erase the slot that is not the newest valid one.
2. Program the image from its copy in the no-init block.
3. Program the header, with `crc32` as the last word.

The following rules shall apply to a slot write:

- Each block that is programmed at once, at most 64 bytes, shall be read back directly afterwards.
- `crc32` shall cover the header and the bytes as they were programmed.
- The RT shall store the images in the no-init block directly before a write, and shall not change this copy until the write has ended. Changes of the configuration during the write are not part of it and do not end it.
- The start of a model switch shall end a write after the erase or program operation in progress. The header is then not programmed, unless its programming has already begun.
- If a word differs when it is read back, or if the flash reports an error, the RT shall stop, leave the header unprogrammed, and set `flashErr` until the next reset. `ST_SLOW` reports `flashErr`, and the UI shall show "Radio part: flash error. It may start with an older model".

### 8.3 Slot load

`rtStorageLoad()` shall load the newest slot that meets all of the following conditions:

- `magic` and `buildId` match;
- `len` equals `RTIMG_MODEL_SIZE` or `RTIMG_RADIO_SIZE`; this is checked before any CRC calculation or copy;
- `crc32` is valid;
- the validator accepts the image.

If `superseded` is programmed in the newest model slot, the RT shall load no model (NO_MODEL, RF off). It shall not use the older slot.

NOTE: After an RT update, `buildId` no longer matches, so that the UI pushes the images again (clause 14.9).

### 8.4 Conditions for a write

The RT shall write its flash slots only in the following cases:

- A model switch with a valid image sets `writePending` for both image kinds.
- A commit that ends NO_MODEL or NO_RADIO sets `writePending` for its image kind.

Commits for the same model, patches, owned changes and persistent values shall not cause a write. They stay in RAM and in the no-init block (clause 8.6).

At the start of a model switch, also with an image that is not valid, the RT shall program `superseded` in every model slot in which it is not programmed yet, also in a slot with another `buildId`. It shall start the pulses only after this, after an error of the flash, or 1 s after the start of the model switch. In the last two cases it shall set `flashErr`. After `superseded` has been programmed, a reset on the cold path before the end of the write loads no model (item 4 of Annex C).

A write shall be one sequence over the pending image kinds, first model, then radio:

- It shall start 2 s after the last commit that set `writePending`, but not before the write interval has expired. It starts a new write interval. The write shall not start while NO_MODEL or NO_RADIO applies, because the no-init block then contains no valid images.
- The write interval shall be 15 min if the data sheet of the flash states an endurance of at least 100 000 cycles, and 1 h otherwise.
- A start without a restored `rt[]` entry shall begin with an expired interval.
- For each image kind, the write shall clear `writePending`. It shall skip an image kind if the image equals the newest slot. For the model image, `modelId` and `superseded` are part of this comparison.
- A write that a model switch has ended shall be repeated once, 2 s after the commit of this switch and without waiting for the interval. If a model switch also ends this repetition, or after a flash error, `writePending` stays set until the interval ends.
- `writePending` and the remaining seconds of the interval shall be kept in the `rt[]` entry. The RT shall restore them at every start that is not a power-on and that has a valid `rt[]` entry (clause 13.2).

If a slot was loaded on the cold path (clause 13.2), the RT shall use its image until the UI connects. The push and the synchronisation of the owned fields then restore the values of the UI (clause 7.2).

### 8.5 Timing of a write

- The erase and program operations of the flash shall stall neither the execution of code nor interrupts. The flash driver shall not mask interrupts or suspend the scheduler for longer than 100 µs at a time during these operations. This shall be measured per target.
- Slot writes run during operation with RF on. The erase of each erase unit shall start directly after `pulsesSendChannels`.
- While pulses are off outside the model-switch sequence, for example with NO_RADIO, NO_MODEL, a startup hold or a missing calibration, the erase shall start at once (P = 0 in clause 13.4).
- If a slot write with all its pending image kinds is not complete 3 s after its start, or the programming of `superseded` 1 s after its start, this is an error of the flash. The operation then counts as ended and no longer as in progress, and the RT shall start no further operation on the flash until the next reset. A model switch after this error does not program `superseded` and does not wait for it.

### 8.6 No-init block

The linker scripts of the RT application and of the bootloader shall both reserve the area `RTIF_NOINIT` of 10 KB, place the stack below it, and check at link time that the end of the stack does not exceed the start of the area. The area shall keep its content across a system, watchdog and NRST reset. This shall be measured per target.

The area shall have the following layout:

```c
struct RtNoInitBoot {                    // interface between bootloader and application, frozen; outside any CRC
  uint32_t bootAttempts, bootAttemptsInv;
  uint32_t rfPins, rfPinsInv;            // states of the RF pins of the board, in the order in which they are applied
  uint32_t ignoreNvm, ignoreNvmInv;
  uint32_t resetCause, resetCauseInv;    // reset flags, sampled and cleared by the bootloader (see also clause 13.7)
};
struct RtNoInit {                        // size at most 10 KB, checked at compile time
  RtNoInitBoot boot;
  uint32_t magic;                        // 'RTNI'
  uint8_t  buildId[8];
  uint32_t bootId;                       // start counter
  uint32_t hdrCrc;                       // CRC-32 over magic, buildId, bootId
  struct {
    uint32_t seq, crc, modelId;          // crc covers modelId
    uint8_t model[RTIMG_MODEL_SIZE];
    uint8_t radio[RTIMG_RADIO_SIZE];
  } image;
  struct {
    uint32_t seq, imageSeq, crc;
    uint8_t pulsesOn, flashLoaded, writePending;
    uint16_t intervalLeftS;              // remaining seconds of the write interval
    RtOwned owned;
    uint8_t rtNewer[RTIMG_OWNED_BYTES];
    int32_t timerVal[3];
    uint8_t timerState[3], cfsState;
    uint32_t sessionTimer, sCumThr, sCum16ThrP;
    int16_t  luaOut[9][6];               // table of Lua outputs (clause 16.1)
    uint8_t  luaState[9];
  } rt[2];
};
```

`RtNoInitBoot` is an interface between bootloader and application, and its layout shall be as shown. Only one build reads and writes the other fields and the slots of clause 8.1. The names and the order of these fields are therefore an example, but the content and the conditions of clause 8.7 apply.

NOTE: The EdgeTX source code uses the magic values 0x494E5452 ('RTNI') for the no-init block and 0x4C535452 ('RTSL') for the slots.

A pair of a value and its `Inv` field shall be valid if, and only if, the second word is the bitwise complement of the first.

### 8.7 Rules for the no-init block

- `noInitStorePending` requests a new copy of the images. `RTIF_PATCH`, the activation of a received image (clause 7.5.4, step 6), the abort of a calibration and a cold load of both images (clause 13.2) shall set it.
- Only housekeeping shall write `image`, the `rt[]` entries, `magic` and `buildId`. Exception: a reset or start procedure may clear `magic`.
- Housekeeping shall store the images as soon as `noInitStorePending` is set, neither NO_MODEL nor NO_RADIO applies, and no slot write or programming of `superseded` is in progress. It shall not store them between steps 4 and 5 of clause 7.5.6. It shall clear `noInitStorePending` in the same critical section in which it copies the images. It shall write `image` with `seq` incremented by 1, then `magic`, `buildId` and `hdrCrc`.
- Housekeeping shall write the `rt[]` entries alternately, at 10 Hz, directly after it has stored the images and directly after the start of the pulses, with `imageSeq` equal to `image.seq`. It shall not write them while `noInitStorePending` is set. Exception: when `pulsesOn` changes to 0, it shall write an entry at once in every case.
- The fast path shall use the `rt[]` entry whose `imageSeq` equals `image.seq` and that has the higher `seq`.
- `flashLoaded` and `writePending` shall contain one bit per image kind.
- When the RT writes or reports `pulsesOn`, the value shall be 1 if, and only if, pulses run and no module boot mode or passthrough port is open.
- The application shall update `rfPins` whenever it switches a module pin. It shall record a BOOT strap only at the level at which the module runs normally.
- `CMD_REBOOT` shall clear `magic` and `rfPins` directly before its reset (clause 13.4).
- The start counter `bootId` shall change at every start of the application as specified in clause 13.2, step 5. The RT shall report it in the upper 24 bits of the `bootId` of its `HELLO` (clause 9.4).

## 9 Handshake and build match

### 9.1 Build identifier

`buildId` shall be the first 8 bytes of the SHA-256 [2] over the git identifiers of the source directories `radio` and `cmake` and the files `CMakeLists.txt` and `.gitmodules`, in the state in which they are compiled, including changes that are not committed. They contain the layout table (clause 7.6.2) and the reference file of the frozen messages (clause 9.7). RT and UI of the same source tree shall have the same `buildId`. The path of the source tree, the build machine and the build options shall not change it.

### 9.2 HELLO message

Both sides shall identify themselves with `HELLO`. Clause 10.10.2 specifies its layout. The message is part of the frozen subset.

The loader shall set `buildId` to the `buildId` of the image header (clause 14.1), or to 0 if the image is invalid.

### 9.3 Link rules

The following rules are part of the frozen subset:

1. While a side is not UP, it shall send a `HELLO` every 200 ms. The field `peerBootId` shall contain the last `bootId` that it has received from the peer, or 0 if it has received none.
2. In every state, a side shall answer each valid `HELLO` with one `HELLO`, unless it has sent a `HELLO` within the last 200 ms. In that case the answer shall be dropped and not delayed.
3. A side is UP when it has received a `HELLO` whose `peerBootId` equals its own `bootId`. Both reliable streams then start at sequence number 0. A side shall drop reliable frames that arrive before it is UP.
4. A side shall reset the state of its reliable streams, and drop its unacknowledged frames and its queued frames without a sequence number, in each of the following cases:
    - it performs a link reset itself after 8 unsuccessful transmissions of a frame (clause 10.4);
    - it receives a `HELLO` whose `bootId` differs from the last one received;
    - it is UP and receives a `HELLO` with `peerBootId` = 0.

    The side is then not UP and sends `HELLO` messages as specified in rule 1. It shall send the first one at once, unless it has sent a `HELLO` within the last 200 ms. The `HELLO` that caused the reset counts for rules 1 and 3.

5. The low byte of `bootId` counts sessions. A side whose link was UP and is reset shall add 1 to this byte, with wrap-around within the byte.

The round trip time of a link shall be less than 200 ms.

Figure E.4-1 shows the states of the link.

NOTE 1: With this round trip time, two sides that are UP do not send `HELLO` messages to each other continuously.

NOTE 2: Because of rule 5, a `HELLO` from the time before its own reset cannot bring a side UP. If a side comes UP through a `HELLO` from the time before a reset of the peer, it is reset by the next `HELLO` of the peer.

### 9.4 Boot identifier

- The upper 24 bits of `bootId` shall be new at every start of a side. The low byte is the session count of rule 5 in clause 9.3 and may start at any value.
- The complete value shall never be 0. A side shall use 1 instead of 0, and shall drop a `HELLO` with a `bootId` of 0.
- On the RT, the upper 24 bits shall be the start counter of the no-init block (clause 8.6). At a power-on the counter shall start from a random value (clause 13.2).
- The loader shall always use a random value and shall not change `RtNoInit`.
- The UI shall create a new random value at every start of its process.

A side of the RT that needs a random value (RT application after a power-on, loader) shall start its link at the first byte or frame that it receives, and shall take the random value at that time. The value has 24 bits and shall be derived from the unique identifier of the MCU, the SysTick count, the millisecond tick and, where available, the noise in the low bits of the ADC. Until then this side shall send nothing. The other work of the RT shall not wait for it.

In the rest of the present document, a "new", "same" or "current" `bootId` refers to the upper 24 bits only. A change of these bits means that the peer has restarted.

### 9.5 Equal builds

If the `buildId` of both sides is equal and neither side has the role `RT_BOOT`, both sides shall execute the following steps in this order after the link is UP:

1. The RT sends the patches that the UI has not acknowledged (clause 7.3.4), then `STATE_SUMMARY` (clause 10.10.5). If a commit is still in progress, the RT shall complete it first.
2. The UI sets `patchSeqSeen` to `patchSeq`. If the RT has another model, NO_MODEL or `flashLoaded` of the model image, the UI first saves persistent timers and persistent sensor values into `g_model` (clause 6.2), but not the pot positions of `POTS_WARN_AUTO`.
3. The UI sets `lastAckedCrc` of the radio image to `radioCrc`, or to "invalid" if NO_RADIO or `flashLoaded` of the radio image is set.
4. The UI sets `lastAckedCrc` of the model image to `imageCrc`, or to "invalid" if NO_MODEL or `flashLoaded` of the model image is set or if `modelId` is not its current model.
5. The UI sets `lastAckedModelId` to `modelId`. It keeps `patched[t]`.
6. The UI synchronises the owned values (clause 7.2.10) and executes clause 7.5.2 from step 2.

The UI may send its subscription (clause 6.6.5) at any time after the link is UP.

`STATE_SUMMARY.patchSeq` shall be the `patchSeqSent` of the RT. The RT shall keep it in RAM, and it shall be 0 after every reset of the RT.

Figure E.3-1 shows an example.

### 9.6 Different builds

If the `buildId` differs, or if one side has the role `RT_BOOT` (also with an equal `buildId`), both sides shall use only the frozen subset. There shall be no mirror and no synchronisation.

- The RT application shall continue to supervise the UI (`T_UI_ALIVE`) by means of the frozen message `UI_HEARTBEAT`.
- The UI shall execute the procedure of clause 14.9. For an RT application it shall show "Radio part firmware differs".

### 9.7 Frozen subset

The frozen subset shall be identical, byte by byte, in all builds. It shall be checked against a reference file. A frame in the reference file shall never be changed or removed. The subset consists of:

- the frame format (clause 10.1);
- the rules for reliable streams: sequence numbers, window, repetition and separate acknowledgement (clause 10.4);
- the meaning of b2: the last reliable sequence number that was received in order, or 0xFF before the first one, valid only if bit 0 of b0 is set;
- the link rules 1 to 5 of clause 9.3 and the layout of `bootId`;
- the messages that are marked as frozen in Table 10.9-1, and of the message `CMD` only the commands `REBOOT` and `CONFIRM_CANCEL`;
- the result codes (Table 10.10.18-2), the operation codes (Table 10.10.13-2), the field identifiers of owned values (Table 10.10.20-2) and the loader status codes (Table 10.10.30-2).

A side shall send and accept the frozen messages of channels 0 and 1 also while it is not UP.

## 10 Wire protocol

### 10.1 Frame format

A frame on a serial link shall have the following format:

```
0x00 | COBS( header (4 bytes) | payload (0 to 240 bytes) | crc16 (2 bytes) ) | 0x00
```

COBS shall be the encoding of [3]. The header shall have the content of Table 10.1-1.

**Table 10.1-1: Frame header**

| Byte | Content |
|---|---|
| b0 | bits 7 and 6: channel number; bits 5 to 1: 0; bit 0: `ackValid`, set while the sender is UP |
| b1 | sequence number on channel 2; 0 on the other channels |
| b2 | cumulative acknowledgement of the reliable stream, in every frame of both directions; valid only if `ackValid` is set |
| b3 | message type |

- `crc16` shall be the CRC-16/CCITT-FALSE over header and payload: polynomial 0x1021, initial value 0xFFFF, most significant bit first, no final inversion. It shall be sent with the least significant byte first. Clause E.1 contains an example.
- Payloads shall be packed, without padding bytes. All values of more than one byte shall be sent with the least significant byte first (little-endian).
- Every message shall fit into one frame. There is no fragmentation. The longest frame has 249 bytes, including both delimiters.

Clause E.2 contains example frames.

COBS, `crc16`, the resynchronisation of clause 10.2, the requirement on the baud rate (clause 11.6) and the rules for UART reception (clause 11.5) apply only to links that can corrupt or lose bytes. They are not used on a shared-memory transport. The port shall define how such a transport passes a frame, which then consists of header and payload. All other clauses apply without change.

### 10.2 Reception of frames

- The receiver shall check its output index before every write.
- The receiver shall drop a run without a 0x00 byte that is longer than 247 bytes, a run with a COBS code that points beyond the end of the frame, and a frame whose decoded length is less than 6 bytes.
- After a dropped run, the receiver shall resynchronise at the next 0x00 byte.
- A frame in which one of the bits 5 to 1 of b0 is set shall be dropped in the same way as an invalid message (clause 10.11).

### 10.3 Channels

The messages shall use the channels as specified in Table 10.3-1.

**Table 10.3-1: Channels**

| Channel | Name | Use | Transmission |
|---|---|---|---|
| 0 | LINK | `HELLO`, `STATE_MIN`, `ACK`, `PING`, `PONG` | not acknowledged |
| 1 | STATE | `ST_*`, `TUN_TELEM_RX`, `LUAMIX_OUT`, `UI_HEARTBEAT`, `UI_ACTIVITY` | not acknowledged, the latest message replaces earlier ones |
| 2 | REL | `STATE_SUMMARY`, events, commands, owned values, image commit, `TUN_TELEM_TX`, passthrough, firmware update | reliable, one ordered stream per direction (clause 10.4) |

### 10.4 Reliable streams

- Sequence numbers shall have 8 bits and shall be compared by serial number arithmetic [1]. At most 4 frames shall be unacknowledged per direction (window).
- The sender shall repeat an unacknowledged frame after 30 ms, 60 ms and 120 ms, and then every 240 ms. The 8 transmissions of a frame are therefore at 0 ms, 30 ms, 90 ms, 210 ms, 450 ms, 690 ms, 930 ms and 1170 ms.
- If a frame is still unacknowledged 240 ms after the 8th transmission, the sender shall perform a link reset (clause 9.3, rule 4).
- A receiver shall send a separate `ACK` frame when it has received at least 2 reliable frames that it has not acknowledged yet, and otherwise 10 ms after the reception of a frame.
- A receiver shall process b2 only if bit 0 of b0 is set. It shall do so for every frame with a valid CRC, also for a frame that it then drops.
- The send base is the last accepted b2; at the start of a session it is 0xFF. A receiver shall accept a b2 only if it lies after the send base, up to and including the last sent sequence number. It shall ignore any other b2 and leave the send base unchanged.
- A receiver shall execute a reliable frame only if its sequence number is the next one in order. A sequence number within the last window is a duplicate: the receiver shall acknowledge it again and shall not execute it. The receiver shall drop a frame with any other sequence number and leave b2 unchanged.
- The RT shall execute and acknowledge a frame that is in order on arrival. This also applies to a frame that gets no reply because a rule of the present document drops it. Clause 10.6 specifies the exceptions.
- The UI shall acknowledge a frame when it queues it (clause 6.2).
- The UI shall send all reliable frames in the order in which they were queued. The RT shall give the next sequence number to its reply queue first and shall send all other reliable frames in the order in which they were queued.

NOTE: The link reset happens approximately 1.41 s after the first transmission of the frame. Figure E.3-7 shows an example of a repetition.

### 10.5 Reply queue of the RT

The RT shall put the replies `CMD_RESULT`, `SYNC_ACK`, `OWNED_DUMP` and `FW_STATUS` into a separate queue of 10 entries.

- An entry shall be taken only when the reply is ready. This also applies to a reply that is delayed, such as the `CMD_RESULT` of a class K command or the `FW_STATUS{OK}` of the loader after `NEED_PRESS`.
- The entry shall be freed when the reply gets its sequence number.
- A dump shall queue its parts one entry at a time.
- A reply that becomes ready while the queue is full shall wait for an entry.
- A link reset shall empty the queue. The RT shall not send a delayed reply to a request from the time before the reset.

NOTE: At most 5 replies are due at a time: 4 requests and one `CMD_CONFIRM_CANCEL` (clause 6.3.2). This also applies to the loader. The other 5 entries are for late replies to requests that have timed out on the UI.

### 10.6 Frames that are treated as not received

If the RT treats a reliable frame as not received, it shall neither execute nor acknowledge it, but shall still process its b2. The RT shall do this in the following cases only:

- The reply queue has no room for the replies that the frame causes, or the queue for commands is full. A `CMD_CONFIRM_CANCEL` needs room for two replies, every other request for one. The RT shall keep the result of every class K request until the reply queue has room, or until a link reset.
- The frame is a `SYNC_COMMIT` or an `OWNED_WRITE`, and a command that arrived earlier still waits for housekeeping. A class K request no longer waits in this sense when housekeeping has stored it as pending or answered it.
- The frame is a `PASSTHRU_DATA`, the port is open, and its transmit buffer has no room for the data.
- A commit has been accepted by the checks of clause 7.5.4 and is not complete, or its `SYNC_ACK` is not queued yet. After a link reset, only the first of these two conditions applies, because no `SYNC_ACK` is due. This applies to all reliable frames.
- A module restart is in progress (clause 11.4). This applies to all reliable frames.

### 10.7 Passthrough port

- Only one port shall be open at a time. The RT shall answer a `PASSTHRU_OPEN` with EBUSY on arrival while a port is open and not closing. This request shall not cancel anything.
- The transmit buffer shall hold two `PASSTHRU_DATA` payloads of maximum length. At the lowest baud rate of the board, one payload shall be sent within 300 ms.
- After `PASSTHRU_CLOSE`, the port counts as not open for `PASSTHRU_DATA`. The RT shall still send the buffered bytes and shall close the port when the last byte has been sent.
- The RT shall execute a `PASSTHRU_OPEN` (clause 5.3, step 4) only when the previous port has closed.
- A port is stuck if the UART has not finished a block of at most 64 bytes 300 ms after its start. The RT shall close a stuck port and drop the remaining bytes. This also applies after `PASSTHRU_CLOSE`.
- The RT shall acknowledge and drop `PASSTHRU_DATA` while no port is open.

### 10.8 Loader

The loader shall follow the rules of clauses 9.3, 10.4, 10.5 and 10.6 in the same way as the RT application.

- The loader shall send only `FW_STATUS` as a reliable message.
- The loader shall accept only the messages `FW_*` on channel 2.
- The loader shall process the b2 of a `UI_HEARTBEAT` and otherwise ignore the message.

### 10.9 Message catalogue

The messages shall use the type numbers, channels and directions of Table 10.9-1. "F" marks the messages of the frozen subset.

**Table 10.9-1: Message types**

| Type | Message | Channel | Direction | Frozen | Payload |
|---|---|---|---|---|---|
| 0x01 | `HELLO` | 0 | both | F | clause 10.10.2 |
| 0x02 | `ACK` | 0 | both | F | clause 10.10.31 |
| 0x03 | `PING` | 0 | both | - | clause 10.10.3 |
| 0x04 | `PONG` | 0 | both | - | clause 10.10.3 |
| 0x05 | `STATE_MIN` | 0 | RT to UI | F | clause 10.10.4 |
| 0x06 | `STATE_SUMMARY` | 2 | RT to UI | - | clause 10.10.5 |
| 0x10 | `ST_FAST` | 1 | RT to UI | - | clause 10.10.32 |
| 0x11 | `ST_INPUTS` | 1 | RT to UI | - | clause 10.10.6 |
| 0x12 | `ST_TIMERS` | 1 | RT to UI | - | clause 10.10.7 |
| 0x13 | `ST_TELEM` | 1 | RT to UI | - | clause 10.10.8 |
| 0x14 | `ST_SLOW` | 1 | RT to UI | - | clause 10.10.33 |
| 0x15 | `ST_SUB` | 1 | RT to UI | - | clause 10.10.34 |
| 0x16 | `TUN_TELEM_RX` | 1 | RT to UI | - | clause 10.10.9 |
| 0x30 | `LUAMIX_OUT` | 1 | UI to RT | - | clause 10.10.10 |
| 0x31 | `UI_HEARTBEAT` | 1 | UI to RT | F | clause 10.10.11 |
| 0x32 | `UI_ACTIVITY` | 1 | UI to RT | - | clause 10.10.31 |
| 0x40 | `EV_AUDIO` | 2 | RT to UI | - | clause 10.10.35 |
| 0x41 | `EV_PLAY` | 2 | RT to UI | - | clause 10.10.36 |
| 0x42 | `EV_HAPTIC` | 2 | RT to UI | - | clause 10.10.37 |
| 0x43 | `EV_DISPLAY` | 2 | RT to UI | - | clause 10.10.38 |
| 0x44 | `EV_CONFIRM_REQ` | 2 | RT to UI | F | clause 10.10.12 |
| 0x45 | `EV_CONFIRM_DONE` | 2 | RT to UI | F | clause 10.10.13 |
| 0x46 | `EV_POPUP` | 2 | RT to UI | - | clause 10.10.39 |
| 0x47 | `EV_OWNED` | 2 | RT to UI | - | clause 10.10.14 |
| 0x48 | `EV_CONFIG_PATCH` | 2 | RT to UI | - | clause 10.10.15 |
| 0x49 | `EV_SENSOR_CREATED` | 2 | RT to UI | - | clause 10.10.16 |
| 0x4A | `EV_MODULE` | 2 | RT to UI | - | clause 10.10.40 |
| 0x4B | `EV_MULTI_LIST` | 2 | RT to UI | - | clause 10.10.41 |
| 0x60 | `CMD` | 2 | UI to RT | F | clause 10.10.17 |
| 0x61 | `CMD_RESULT` | 2 | RT to UI | F | clause 10.10.18 |
| 0x62 | `OWNED_WRITE` | 2 | UI to RT | - | clause 10.10.19 |
| 0x63 | `OWNED_DUMP_REQ` | 2 | UI to RT | F | clause 10.10.31 |
| 0x64 | `OWNED_DUMP` | 2 | RT to UI | F | clause 10.10.20 |
| 0x90 | `SYNC_BEGIN` | 2 | UI to RT | - | clause 10.10.21 |
| 0x91 | `SYNC_DATA` | 2 | UI to RT | - | clause 10.10.22 |
| 0x92 | `SYNC_COMMIT` | 2 | UI to RT | - | clause 10.10.23 |
| 0x93 | `SYNC_ACK` | 2 | RT to UI | - | clause 10.10.24 |
| 0xB0 | `TUN_TELEM_TX` | 2 | UI to RT | - | clause 10.10.25 |
| 0xB1 | `PASSTHRU_OPEN` | 2 | UI to RT | - | clause 10.10.26 |
| 0xB2 | `PASSTHRU_DATA` | 2 | both | - | clause 10.10.27 |
| 0xB3 | `PASSTHRU_CLOSE` | 2 | UI to RT | - | clause 10.10.31 |
| 0xC0 | `FW_BEGIN` | 2 | UI to RT | F | clause 10.10.28 |
| 0xC1 | `FW_DATA` | 2 | UI to RT | F | clause 10.10.29 |
| 0xC2 | `FW_END` | 2 | UI to RT | F | clause 10.10.31 |
| 0xC3 | `FW_STATUS` | 2 | RT to UI | F | clause 10.10.30 |

### 10.10 Payload layouts

#### 10.10.1 General

Each of the clauses 10.10.2 to 10.10.30 and 10.10.32 to 10.10.41 contains the table of its message. Each payload shall contain the fields of its table in the order of the table, with the values and limits that the table states. The offset is in bytes from the start of the payload. An offset after a field of variable length is given as a function of the number of elements n.

The layouts of messages that are not in the frozen subset can change between builds.

#### 10.10.2 HELLO

**Table 10.10.2-1: Payload of HELLO, 18 bytes from the UI, 23 bytes from the RT and the loader**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `role` | u8 | 1: UI, 2: RT, 3: RT_BOOT (loader) |
| 1 | `buildId` | u8[8] | build identifier (clause 9.1) |
| 9 | `debugBuild` | u8 | not 0: debug build |
| 10 | `bootId` | u32 | clause 9.4 |
| 14 | `peerBootId` | u32 | last `bootId` received from the peer, 0: none |
| 18 | `boardId` | u16 | RT and loader only: identifier of the board (clause 14.1) |
| 20 | `resetCause` | u8 | RT and loader only: cause of the last reset, with the bits of clause 13.1, step 3; 1 if the cause is not known (clause 13.2, step 2, and clause 13.7) |
| 21 | `imageValid` | u8 | RT and loader only; loader: clause 14.6; RT application: 0, without meaning |
| 22 | `entry` | u8 | RT and loader only: 0: application; loader: 1: UPDATE_CMD, 2: IMAGE_BAD, 3: GUARD, 4: COMBO |

#### 10.10.3 PING and PONG

`PONG` shall return the value of the `PING`.

**Table 10.10.3-1: Payload of PING and PONG, 4 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `t` | u32 | time value of the sender |

#### 10.10.4 STATE_MIN

The RT shall send this message at 2 Hz. It shall set the fields according to the conditions of Table 14.9.3-1. If no `STATE_MIN` has arrived for 2 s, the UI shall treat its content as unknown.

**Table 10.10.4-1: Payload of STATE_MIN, 5 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `rfActive` | u8 | RF is active |
| 1 | `telemQuiet` | u8 | no telemetry |
| 2 | `throttleOk` | u8 | condition for the throttle is met (Table 14.9.3-1) |
| 3 | `vbatOk` | u8 | battery voltage sufficient |
| 4 | `usbPower` | u8 | USB VBUS is present; 0 if the RT cannot detect it |

#### 10.10.5 STATE_SUMMARY

**Table 10.10.5-1: Payload of STATE_SUMMARY, 16 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `modelId` | u32 | active model |
| 4 | `imageCrc` | u32 | `rtImageCrc` of the model image |
| 8 | `radioCrc` | u32 | `rtImageCrc` of the radio image |
| 12 | `patchSeq` | u16 | `patchSeqSent` of the RT |
| 14 | `startupHold` | u8 | bit 0: throttle, bit 1: switches, bit 2: pots, bit 3: Lua output |
| 15 | `flags` | u8 | bit 0: NO_RADIO, bit 1: NO_MODEL, bit 2: `flashLoaded` radio, bit 3: `flashLoaded` model |

#### 10.10.6 ST_INPUTS

The number n shall be the number of calibrated inputs, `adcGetMaxCalibratedInputs()`, at most 20. The inputs shall be in the order of the ADC inputs (`hal/adc_driver.h`). `raw` is 0 to 4095. `calibrated` is nominally −1024 to +1024; a trainer in replace mode can exceed this range.

**Table 10.10.6-1: Payload of ST_INPUTS, 17 + 4n bytes, at most 97 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `n` | u8 | number of inputs, at most 20 |
| 1 | `inputs` | n × `{raw u16, calibrated i16}` | raw and calibrated value of each input |
| 1 + 4n | `switches` | u64 | 2 bits per switch, in the index order of `switchGetPosition()`, first the switches of the board, then the flex switches: 0: up, 1: middle, 2: down; a message with the value 3 is invalid |
| 9 + 4n | `keys` | u32 | bits of `readKeys()` |
| 13 + 4n | `trims` | u32 | bits of `readTrims()` |

#### 10.10.7 ST_TIMERS

**Table 10.10.7-1: Payload of ST_TIMERS, 28 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `timers` | 3 × `{value i32, state u8}` | value and state of the 3 timers |
| 15 | `sessionTimer` | u32 | session timer |
| 19 | `timeCumThr` | u32 | `s_timeCumThr` |
| 23 | `timeCum16ThrP` | u32 | `s_timeCum16ThrP` |
| 27 | `flashLoaded` | u8 | `flashLoaded` of the model image |

#### 10.10.8 ST_TELEM

The payload shall contain at least one item. Items shall follow each other up to the end of the payload. Each item shall consist of the fields of Table 10.10.8-1 and the tail that Table 10.10.8-2 specifies for its `kind`.

**Table 10.10.8-1: Payload of ST_TELEM, 15 to 240 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `idx` | u8 | sensor index, less than 99 |
| 1 | `kind` | u8 | type of the tail |
| 2 | `timeout` | i8 | timeout of the item |
| 3 | `value` | i32 | value |
| 7 | `min` | i32 | minimum |
| 11 | `max` | i32 | maximum |

**Table 10.10.8-2: Tail of a telemetry item**

| `kind` | Content | Tail |
|---|---|---|
| 0 | no tail | none |
| 1 | cells | n u8 (at most 8), n × u16 (bits 0 to 14: value, bit 15: received) |
| 2 | GPS | latitude i32, longitude i32 |
| 3 | date and time | year u16; month, day, hour, minute, second u8 (7 bytes) |
| 4 | text | len u8 (at most 16), len characters |

The RT shall send at most the first 8 cells and the first 16 characters of an item.

#### 10.10.9 TUN_TELEM_RX

**Table 10.10.9-1: Payload of TUN_TELEM_RX, 2 to 129 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `module` | u8 | index of the module |
| 1 | `data` | 1 to 128 bytes | CRSF frame, or packet of a Multi module from the type byte on (clause 15.4) |

#### 10.10.10 LUAMIX_OUT

`mask` shall be followed by one block for each bit that is set, in ascending order of the bits. The fields `state`, `n` and `out` form the block.

**Table 10.10.10-1: Payload of LUAMIX_OUT, 2 to 128 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `mask` | u16 | bits 0 to 8: script contained; bits 9 to 15: 0 |
| block + 0 | `state` | u8 | state of the script; 0: OK, 255: has not run yet, all other values: not OK |
| block + 1 | `n` | u8 | number of outputs, at most 6 |
| block + 2 | `out` | n × i16 | output values |

#### 10.10.11 UI_HEARTBEAT

`uiState` shall change from starting to running once per `bootId` and shall never change back.

**Table 10.10.11-1: Payload of UI_HEARTBEAT, 6 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `uiState` | u8 | 0: starting, 1: running |
| 1 | `luaState` | u8 | bit 0: running, bit 1: reloading |
| 2 | `uiLoopCounter` | u32 | number of iterations of the main loop |

#### 10.10.12 EV_CONFIRM_REQ

**Table 10.10.12-1: Payload of EV_CONFIRM_REQ, 2 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `op` | u8 | operation (Table 10.10.13-2) |
| 1 | `timeoutS` | u8 | time until the request is cancelled, in seconds |

#### 10.10.13 EV_CONFIRM_DONE

**Table 10.10.13-1: Payload of EV_CONFIRM_DONE, 2 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `op` | u8 | operation (Table 10.10.13-2) |
| 1 | `result` | u8 | result code (Table 10.10.18-2) |

**Table 10.10.13-2: Operation codes**

| Code | Operation |
|---|---|
| 1 | update (reboot to the loader) |
| 2 | reboot |
| 3 | passthrough |
| 4 | module bridge |
| 5 | module boot mode |

#### 10.10.14 EV_OWNED

**Table 10.10.14-1: Payload of EV_OWNED, 5 + 6n bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `modelId` | u32 | active model |
| 4 | `n` | u8 | number of entries, at most 39 |
| 5 | `entries` | n × `{field u8, idx u8, value i32}` | owned values (Table 10.10.20-2) |

#### 10.10.15 EV_CONFIG_PATCH

**Table 10.10.15-1: Payload of EV_CONFIG_PATCH, 10 + len bytes, at most 202 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `target` | u8 | image kind: 0: radio, 1: model |
| 1 | `modelId` | u32 | model of the snapshot |
| 5 | `patchSeq` | u16 | clause 7.3.4 |
| 7 | `offset` | u16 | offset in the image, in bytes |
| 9 | `len` | u8 | number of data bytes, at most 192 |
| 10 | `bytes` | len bytes | bytes of the image |

#### 10.10.16 EV_SENSOR_CREATED

**Table 10.10.16-1: Payload of EV_SENSOR_CREATED, 12 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `modelId` | u32 | model of the snapshot |
| 4 | `idx` | u8 | sensor index, less than 99 |
| 5 | `protocol` | u8 | telemetry protocol |
| 6 | `id` | u16 | sensor identifier |
| 8 | `subId` | u8 | sub-identifier |
| 9 | `instance` | u8 | instance |
| 10 | `unit` | u8 | unit |
| 11 | `prec` | u8 | precision |

#### 10.10.17 CMD

**Table 10.10.17-1: Payload of CMD, 2 bytes and the arguments**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `cmdId` | u8 | command: 0x01: `REBOOT`, 0x02: `CONFIRM_CANCEL`, 0x10 to 0x20: see Table 10.10.17-2 |
| 1 | `token` | u8 | identifier of the request, returned in `CMD_RESULT` |
| 2 | `arguments` | per command | `REBOOT`: `target` u8 (0: normal, 1: loader); `CONFIRM_CANCEL`: none; other commands: see Table 10.10.17-2 |

**Table 10.10.17-2: Commands that are not in the frozen subset**

| `cmdId` | Command | Arguments |
|---|---|---|
| 0x10 | `TIMER` | `op` u8 (0: reset, 1: set), `idx` u8 (0 to 2), `value` i32 |
| 0x11 | `FLIGHT_RESET` | `check` u8 (0, 1) |
| 0x12 | `RESET_GLOBAL_TIMER` | `type` u8 (0: TOTAL, 1: ALL, 2: SESSION, 3: THROTTLE, 4: THROTTLE_PCT) |
| 0x13 | `TELEM` | `op` u8 (0: reset all, 1: clear one), `idx` u8 (less than 99) |
| 0x14 | `DISCOVER_SENSORS` | `on` u8 (0, 1) |
| 0x15 | `TELEM_VALUE` | `idx` u8 (less than 99), `id` u16, `subId` u8, `instance` u8, `value` i32, `unit` u8, `prec` u8 |
| 0x16 | `STICKY_LS` | `idx` u8 (less than 64), `on` u8 (0, 1) |
| 0x17 | `STARTUP_ACK` | `holds` u8 (bits 1 and 2 of `startupHold`; all other bits 0) |
| 0x18 | `SET_MODULE_MODE` | `module` u8 (0, 1), `mode` u8 (0 to 10, the values of `ModuleSettingsMode`) |
| 0x19 | `TRIM_OP` | `op` u8 (0: `copyTrimsToOffset`, 1: `moveTrimsToOffsets`, 2: `copySticksToOffset`, 3: `copyMinMaxToOutputs`), `ch` u8 (less than 32; not used by 1) |
| 0x1A | `PREFLIGHT_CAPTURE` | none |
| 0x1B | `FAILSAFE_CAPTURE` | `module` u8 (0, 1) |
| 0x1C | `RESTART_MODULE` | `module` u8 (0, 1) |
| 0x1D | `CALIB` | `step` u8 (0: START, 1: SET_MIDPOINT, 2: MOVE_STICKS, 3: STORE) |
| 0x1E | `BRIDGE` | `on` u8 (0, 1) |
| 0x1F | `MODULE_BOOT` | `on` u8 (0, 1) |
| 0x20 | `SUBSCRIBE` | `mask` u8 (bits 0 to 2 as in Table 10.10.34-1, bit 3: `TUN_TELEM_RX`; all other bits 0) |

The ranges of Table 10.10.17-2 also apply to a field that the operation does not use. The sender shall set such a field to 0.

The commands 0x01 and 0x02 belong to the frozen subset. While only the frozen subset is allowed (clause 9.6), a receiver shall drop every other command.

In the rest of the present document, the names of commands have the prefix `CMD_`: `REBOOT` is `CMD_REBOOT`, and `CONFIRM_CANCEL` is `CMD_CONFIRM_CANCEL`.

#### 10.10.18 CMD_RESULT

**Table 10.10.18-1: Payload of CMD_RESULT, 2 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `token` | u8 | `token` of the request |
| 1 | `status` | u8 | result code (Table 10.10.18-2) |

**Table 10.10.18-2: Result codes**

| Code | Name |
|---|---|
| 0 | OK |
| 1 | EINVAL |
| 2 | EBUSY |
| 3 | PRECONDITION |
| 4 | CANCELLED |
| 5 | UNSUPPORTED |

#### 10.10.19 OWNED_WRITE

**Table 10.10.19-1: Payload of OWNED_WRITE, 5 + 6n bytes, at most 101 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `modelId` | u32 | model of the values |
| 4 | `n` | u8 | number of entries, at most 16 |
| 5 | `entries` | n × `{field u8, idx u8, value i32}` | owned values (Table 10.10.20-2) |

#### 10.10.20 OWNED_DUMP

A complete dump shall consist of the parts 0 to k of one `modelId` in order, of which only part k has `last` = 1. An empty dump shall be one part 0 with `n` = 0 and `last` = 1.

**Table 10.10.20-1: Payload of OWNED_DUMP, 7 + 6n bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `modelId` | u32 | active model |
| 4 | `part` | u8 | number of the part |
| 5 | `last` | u8 | 1: last part, otherwise 0 |
| 6 | `n` | u8 | number of entries, at most 38 |
| 7 | `entries` | n × `{field u8, idx u8, value i32}` | owned values; bit 7 of `field` is `rtNewer` |

Table 10.10.20-2 applies to `EV_OWNED`, `OWNED_WRITE` and `OWNED_DUMP`. For a trim, `value` shall be the raw word without a sign (0 to 65535); for a GVar and a failsafe channel, it shall be the signed 16-bit value. All field identifiers are less than 0x80. Only an `OWNED_DUMP` shall use bit 7 of `field`.

**Table 10.10.20-2: Fields of owned values**

| `field` | Meaning | `idx` |
|---|---|---|
| 1 | trim | flight mode in bits 7 to 4, trim in bits 3 to 0 |
| 2 | GVar | flight mode in bits 7 to 4, GVar in bits 3 to 0 |
| 3 | `lsState` | index of the logical switch |
| 4 | failsafe | index of the channel |

#### 10.10.21 SYNC_BEGIN

**Table 10.10.21-1: Payload of SYNC_BEGIN, 15 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `txn` | u16 | identifier of the transaction |
| 2 | `target` | u8 | image kind: 0: radio, 1: model |
| 3 | `modelId` | u32 | clause 7.5.1; without meaning for the radio image |
| 7 | `patchSeqSeen` | u16 | last `patchSeq` processed by the UI at the time of the copy (clause 7.5.2) |
| 9 | `len` | u16 | length of the image, in bytes |
| 11 | `crc32` | u32 | CRC-32 of the image |

#### 10.10.22 SYNC_DATA

**Table 10.10.22-1: Payload of SYNC_DATA, 5 to 228 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `txn` | u16 | identifier of the transaction |
| 2 | `offset` | u16 | offset in the image, in bytes |
| 4 | `bytes` | 1 to 224 bytes | bytes of the image |

#### 10.10.23 SYNC_COMMIT

**Table 10.10.23-1: Payload of SYNC_COMMIT, 2 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `txn` | u16 | identifier of the transaction |

#### 10.10.24 SYNC_ACK

**Table 10.10.24-1: Payload of SYNC_ACK, 9 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `txn` | u16 | identifier of the transaction |
| 2 | `result` | u8 | 0: OK, 1: STALE, 2: CRC, 3: INVALID |
| 3 | `crc` | u32 | `rtImageCrc` (clause 7.5.1) |
| 7 | `badOffset` | u16 | for INVALID: byte offset of the first invalid field that the validator finds; for too many curve points, of the curve that exceeds the limit |

#### 10.10.25 TUN_TELEM_TX

**Table 10.10.25-1: Payload of TUN_TELEM_TX, 2 to 65 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `module` | u8 | index of the module |
| 1 | `data` | 1 to 64 bytes | CRSF frame, or 1 to 8 additional bytes for a Multi module (clause 10.12) |

#### 10.10.26 PASSTHRU_OPEN

`CMD_RESULT` shall return the result of this request.

**Table 10.10.26-1: Payload of PASSTHRU_OPEN, 6 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `token` | u8 | identifier of the request |
| 1 | `port` | u8 | port of the board |
| 2 | `baud` | u32 | baud rate |

#### 10.10.27 PASSTHRU_DATA

**Table 10.10.27-1: Payload of PASSTHRU_DATA, 1 to 240 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `data` | 1 to 240 bytes | bytes to or from the port |

#### 10.10.28 FW_BEGIN

**Table 10.10.28-1: Payload of FW_BEGIN, 8 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `size` | u32 | size of the firmware image, in bytes |
| 4 | `crc32` | u32 | `crc32` of the image header (clause 14.1) |

#### 10.10.29 FW_DATA

**Table 10.10.29-1: Payload of FW_DATA, 5 to 228 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `offset` | u32 | offset from `APP_START`, in bytes |
| 4 | `bytes` | 1 to 224 bytes | bytes of the firmware image |

#### 10.10.30 FW_STATUS

**Table 10.10.30-1: Payload of FW_STATUS, 1 byte**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `code` | u8 | status code (Table 10.10.30-2) |

**Table 10.10.30-2: Loader status codes**

| Code | Name | Meaning |
|---|---|---|
| 0 | OK | `FW_BEGIN` accepted, or image complete and correct |
| 1 | BUSY | another writer is active (clause 14.5) |
| 2 | BOUNDS | `size`, `header.size` or `offset` is wrong, or `FW_END` came too early |
| 3 | CRC | `header.crc32` differs from the `crc32` of `FW_BEGIN` |
| 4 | VERIFY | erase or program error, or the image that was read back has a wrong `crc32` |
| 5 | BOARD | `magic`, `hdrVersion` or `boardId` of the header is wrong |
| 6 | NEED_PRESS | key press required (clause 14.3) |
| 7 | USE_LOADER | answer of the RT application |

The RT application shall answer an `FW_BEGIN` with `FW_STATUS{USE_LOADER}`. It shall drop `FW_DATA` and `FW_END` without a reply.

#### 10.10.31 Messages without a payload

`ACK`, `UI_ACTIVITY`, `OWNED_DUMP_REQ`, `PASSTHRU_CLOSE` and `FW_END` have no payload.

#### 10.10.32 ST_FAST

**Table 10.10.32-1: Payload of ST_FAST, 101 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `flags` | u8 | bit 0: pulses running, bit 1: telemetry streaming, bit 2: NO_MODEL, bit 3: confirmation pending |
| 1 | `startupHold` | u8 | bit 0: throttle, bit 1: switches, bit 2: pots, bit 3: Lua output |
| 2 | `flightMode` | u8 | flight mode, 0 to 8 |
| 3 | `rssi` | u8 | RSSI |
| 4 | `cfsState` | u8 | state of the function switches: bit n belongs to the function switch n, counted from 0 in the order of the switches of the board |
| 5 | `lsStates` | u64 | one bit for each logical switch |
| 13 | `functions` | 2 × u32 | `activeFunctions`: model, global |
| 21 | `functionSwitches` | 2 × u64 | `activeSwitches`: model, global |
| 37 | `channels` | 32 × i16 | channel outputs |

#### 10.10.33 ST_SLOW

**Table 10.10.33-1: Payload of ST_SLOW, 49 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `vbat` | u8 | battery voltage in 100 mV (`g_vbat100mV`) |
| 1 | `modules` | 2 × 22 bytes | status of each module (Table 10.10.33-2) |
| 45 | `allowNewSensors` | u8 | 0: off, not 0: on |
| 46 | `trainerState` | u8 | 0: not connected, 1: connected, 2: disconnected, 3: connected again |
| 47 | `telemCredit` | u8 | transmit credit for telemetry (clause 10.12) |
| 48 | `flashErr` | u8 | clause 8.2 |

**Table 10.10.33-2: Status of a module, 22 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `protocol` | u8 | 0 to 12, the values of `ChannelsProtocols` |
| 1 | `mode` | u8 | 0 to 10, the values of `ModuleSettingsMode` |
| 2 | `isELRS` | u8 | not 0: ExpressLRS module |
| 3 | `major` | u8 | major version of the module firmware |
| 4 | `minor` | u8 | minor version of the module firmware |
| 5 | `revision` | u8 | revision of the module firmware |
| 6 | `name` | 16 characters | name of the module; the last byte shall be 0 |

#### 10.10.34 ST_SUB

`mask` shall be followed by one block of values for each bit that is set, in ascending order of the bits: 32 values of `anas` for bit 0, 32 values of `ex_chans` for bit 1, 16 trainer inputs for bit 2.

**Table 10.10.34-1: Payload of ST_SUB, 1 to 161 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `mask` | u8 | bit 0: `anas`, bit 1: `ex_chans`, bit 2: trainer inputs; bits 3 to 7: 0 |
| 1 | `values` | 0 to 80 × i16 | the blocks of values |

#### 10.10.35 EV_AUDIO

**Table 10.10.35-1: Payload of EV_AUDIO, 1 byte**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `event` | u8 | number of the sound, less than 57 (clause 6.4) |

#### 10.10.36 EV_PLAY

`kind` shall be followed by the body that Table 10.10.36-2 specifies for it.

**Table 10.10.36-1: Payload of EV_PLAY, 3 to 11 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `kind` | u8 | kind of the play request |
| 1 | `body` | per `kind` | Table 10.10.36-2 |

**Table 10.10.36-2: Body of a play request**

| `kind` | Request | Body |
|---|---|---|
| 0 | file of a special function | `playId` u8, `background` u8, `name` 1 to 8 characters |
| 1 | snapshot of a value | `playId` u8, `source` i16, `value` i32 |
| 2 | duration | `seconds` i32 |
| 3 | model event | `category` u8 (2: flight mode, 3: switch, 4: logical switch), `index` u8, `on` u8 |
| 4 | tone of a trim | `value` i16 |
| 5 | countdown of a timer | `timer` u8 (0 to 2), `value` i32 |

#### 10.10.37 EV_HAPTIC

**Table 10.10.37-1: Payload of EV_HAPTIC, 1 byte**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `event` | u8 | clause 6.4 |

#### 10.10.38 EV_DISPLAY

**Table 10.10.38-1: Payload of EV_DISPLAY, 1 byte**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `trims` | u8 | one bit for each trim that has moved |

#### 10.10.39 EV_POPUP

**Table 10.10.39-1: Payload of EV_POPUP, 1 byte**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `msgId` | u8 | identifier of the message, 0 to 7 (clause 6.4) |

#### 10.10.40 EV_MODULE

**Table 10.10.40-1: Payload of EV_MODULE, 1 byte**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `module` | u8 | index of the module, 0 or 1 |

#### 10.10.41 EV_MULTI_LIST

**Table 10.10.41-1: Payload of EV_MULTI_LIST, 2 to 127 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `module` | u8 | index of the module, 0 or 1 |
| 1 | `data` | 1 to 126 bytes | answer of the module to one request of the scan, without type and length |

A list consists of these messages in this order:

1. one message with exactly 1 byte of `data`, the number of protocols;
2. one message for each protocol;
3. one message with exactly 1 byte of `data`, the value 0xFF.

A list without a protocol, with the number 0, means that the RT has no list. The first message shall discard everything that the UI has collected since the end of the last complete list.

### 10.11 Validation of messages

Every receiver shall check a message before it uses it. If a check fails, the receiver shall drop the complete message, count it, and change no state.

- The length shall equal the length that the layout specifies.
- The message type shall be known and shall arrive on the channel and in the direction of Table 10.9-1. Channel 3 is invalid.
- The role of a `HELLO` shall be the expected role of the peer: the RT accepts the role UI; the UI accepts the roles RT and RT_BOOT.
- Every index and every enumeration value shall be in its range. Owned values shall be within the bounds of clause 7.2.2.
- A range shall be checked as `offset ≤ len && n ≤ len − offset` against a trusted length, and never as `offset + n ≤ len`. An address shall be calculated only after this check.

The decoder shall check the length, the message type, the channel, the direction, the role and `bootId` of a `HELLO`, all counts, every index, enumeration and mask for which clause 10.10 states the valid values, and the final zero byte of the module names in `ST_SLOW`. The handler of a message shall make all other checks before it uses the data, for example the index and bounds of owned values, the unit, the precision and the number of cells of a `CMD_TELEM_VALUE` (clause 6.6.4), data offsets against the trusted length, the module index of the tunnel messages, the structure and CRC8 of a CRSF frame, and the length of additional bytes for a Multi module. Other flags need no check.

The handler of `LUAMIX_OUT` on the RT shall limit each output value to the range −1024 to +1024. A value outside this range is not an error, and the message shall not be dropped because of it.

The fields `entry` and `resetCause` of a `HELLO` shall not be checked against a range, so that a later loader with a new value can still connect. The UI shall handle an unknown value of `entry` as "manual update only" (clause 14.9).

A reliable frame that has a valid CRC but is dropped by these checks uses its sequence number and shall be acknowledged.

The loader and the RT application shall use the same decoder for the frozen subset.

NOTE: Because of the check of the role, a transport that returns the own frames as an echo does not bring the link UP.

### 10.12 Telemetry to a module

The RT shall accept a `TUN_TELEM_TX` only if:

- for a CRSF module, it contains a CRSF frame with a valid structure and a valid CRC8; for a Multi module, it contains 1 to 8 bytes;
- at least 40 ms have passed since the last `TUN_TELEM_TX` that it accepted;
- the output buffer for telemetry is free.

`telemCredit` in `ST_SLOW` shall be 1 if the output buffer is free, or if less than 40 ms have passed since the last `TUN_TELEM_TX` that the RT accepted. Otherwise, it shall be 0.

NOTE: In these 40 ms, the UI cannot send the next `TUN_TELEM_TX` yet, and the last one normally only waits for the next frame of the module. An `ST_SLOW` without a credit would hold the next one until the following `ST_SLOW`, and a script that sends in every main loop would lose messages.

The RT shall drop and count frames for other modules. For these modules, the Lua functions of the UI shall return `nil` without sending a message.

The RT shall put the bytes for a Multi module into one frame of the module, behind the bind option. With the protocol HoTT, it shall put the last byte into every frame until 300 ms (`T_MULTI_HOTT`) have passed since its arrival; this byte does not occupy the output buffer. A model switch, and a commit that changes the type or the protocol of a module, shall drop bytes that still wait.

The UI shall send bytes to a Multi module only while the status of the module is valid, shows version 1.3 or later and a buffer that is not full, and after the RT has accepted the present protocol. While a script uses the text mode of HoTT, the UI shall repeat the byte at the minimum distance.

The UI shall send a `TUN_TELEM_TX` only if the last `ST_SLOW` reports a credit and at least 50 ms have passed since its last `TUN_TELEM_TX`. Until then, the UI shall keep one frame and shall send it as soon as both conditions are met. The Lua function shall report that the buffer is not free while a frame waits, while `T_RT_ALIVE` has expired, and while the RT has not reported the model of the UI as active (clause 6.2). The UI shall drop a waiting frame at a link reset and when it unloads the model. The UI shall not count its frames against the credit.

NOTE: Lua tools ask for the next part of a parameter at once after an answer, ignore a refused frame, and then wait for their own timeout. Without the waiting frame, each part takes this timeout.

NOTE: A frame of the tunnel takes the place of one frame with channels, as on an unsplit radio. Because of the minimum distance, at most one frame with channels in a row is missing if the period of the module is 20 ms or less. The difference between 40 ms and 50 ms allows for the jitter of the link.

### 10.13 Rate limits

The RT shall drop a request that exceeds the limits of Table 10.13-1 without a reply.

**Table 10.13-1: Rate limits**

| Message | Limit |
|---|---|
| `SYNC_BEGIN` | 5 per second |
| `OWNED_DUMP_REQ` | 2 per second |
| `PING` | 2 per second |

## 11 Execution on the RT

### 11.1 Task priorities

The RT shall execute its functions in the following order of priority, from high to low:

1. mixer;
2. interrupts for pulses and telemetry;
3. timer task (telemetry, `per10ms`);
4. housekeeping;
5. link (`rtifPoll`);
6. flash write.

The values that a state message takes from the mixer shall come from one completed mixer cycle, or from one completed sampling while pulses are off. The sampling of the analogue inputs shall therefore not wait in a way that lets a task of lower priority run.

### 11.2 Housekeeping

Housekeeping shall run every 10 ms and shall execute:

- the battery check and the buzzer;
- the writer of the no-init block (clause 8.7);
- the trainer settings;
- the check for a missing failsafe setting of a Multi module (`checkFailsafeMulti`);
- the inactivity check (`inactivityCheckInputs`);
- all timeouts of the link (clause 12.1), except `T_LUAMIX_OUT` (clause 5.4);
- the commands of the UI except `CMD_SUBSCRIBE`, in the order of their arrival;
- the activation of a received image (clause 7.5.4, step 6);
- a pending flight reset (clause 6.6.6) and pending module restarts (clause 11.4);
- the new connection of a USB joystick after a change of its descriptor (clause 17.5).

While pulses are off, housekeeping shall also execute `getADC()`, `evalInputs(e_perout_mode_notrainer)`, the sampling for `ST_INPUTS`, and `rtStartupEvaluate()` (clause 17.1.1).

### 11.3 Watchdog

- The nominal watchdog period shall be 500 ms (`WDG_DURATION`). The target shall set the watchdog so that the real period is at least 250 ms and less than 800 ms over the complete tolerance of its clock.
- The bootloader shall start the watchdog at every jump to the application. The application shall start it again as its first step (clause 13.2).
- Until the first run of housekeeping, the start-up of the application (`main()` and `edgeTxInit()`) shall feed the watchdog between its steps.
- After that, the mixer shall feed the watchdog while it runs, and housekeeping shall feed it otherwise. Both shall do so only if the timer task and housekeeping have run within the last 200 ms.
- Every interval between two feeds in fault-free operation shall be shorter than the minimum real period. This includes the housekeeping period with its jitter, each step of the start-up, a delay of housekeeping of up to 150 ms while pulses are off, and the wait of 200 ms in `restartModule()`, which shall feed the watchdog before and after the wait.
- A startup hold, NO_MODEL or a calibration shall never cause a watchdog reset.

NOTE: A task that stalls resets the RT within 200 ms plus the real watchdog period, or within the real watchdog period if housekeeping stalls while the mixer does not run.

### 11.4 Module restart

- On the RT, only housekeeping shall call `restartModule()`.
- `CMD_RESTART_MODULE`, the closing procedures of clauses 15.1, 15.3, 15.5 and 15.6, and the automatic revert of a DSMP module (clause 5.4) shall set a pending restart, which is one bit per module. The RT shall answer the command when the bit is set.
- Housekeeping shall execute a pending restart only while the mixer runs.
- A pending restart shall not delay a commit.
- Until a pending restart is executed, the mixer shall not send frames to the module or switch on its supply.
- `pulsesStart` shall clear the bits before it starts the mixer, because it initialises every module, except a module whose passthrough port or module boot mode is open.
- While `restartModule()` runs, the link task shall treat received reliable frames as not received (clause 10.6). A model switch therefore cannot start during a module restart.

### 11.5 Reception on the link

- One call of `rtifPoll`, which runs every 1 ms, shall process at most 1 KB and at most 16 frames.
- A UART shall be received with a circular DMA buffer that holds the data of at least 5 ms. Overrun, framing and noise errors shall be cleared and counted. An error shall never stop the reception.

### 11.6 Capacity of the link

The baud rate of a target shall be high enough:

- to carry the maximum data rate from RT to UI (approximately 39 KB/s);
- to send 4 frames of maximum length and one `ACK` frame within 20 ms, which needs at least approximately 510 000 baud.

NOTE: The second condition prevents unnecessary repetitions of reliable frames. Annex D lists the expected data rates.

## 12 Timeouts and behaviour after failures

### 12.1 Timers

The RT and the UI shall apply the timers of Table 12.1-1. Housekeeping shall evaluate all timers of the RT, except `T_LUAMIX_OUT` (clause 5.4).

**Table 12.1-1: Timers**

| Timer | Value and condition | Action |
|---|---|---|
| `T_UI_ALIVE` | 300 ms without a valid heartbeat | UI loss: `SWSRC_UI_LINK` off, automatic revert, critical alarms on the buzzer |
| `T_UI_LOOP` | 5 s without an advance of `uiLoopCounter` while heartbeats with `uiState` = running arrive | UI loss, same actions |
| `T_UI_LINK_ON` | 1 s of heartbeats with `uiState` = running and with an advancing `uiLoopCounter`, without a gap of 300 ms or more | `SWSRC_UI_LINK` on, end of UI loss |
| `T_LUAMIX_OUT` | 300 ms without `LUAMIX_OUT`, fixed | fallback of the Lua outputs (clause 16) |
| `T_MULTI_HOTT` | 300 ms without a new byte for the protocol HoTT of a Multi module | byte left out of the frames (clause 10.12) |
| `T_RT_ALIVE` (on the UI) | 300 ms without `ST_FAST` | notice "Link to the radio part lost"; keys and trims released, telemetry as without reception (clause 6.2) |
| age of `STATE_MIN` (on the UI) | 2 s without `STATE_MIN` (clause 10.10.4) | its content counts as unknown |
| `T_SYNC` | 1 s from `SYNC_BEGIN` to `SYNC_COMMIT` | transaction dropped, no reply |
| `T_CONFIRM` | 10 s | request cancelled |
| `T_RANGE` | 60 s | module mode set to NORMAL |
| `T_CALIB` | 120 s after the last accepted step (clause 6.6.2) | calibration aborted |
| idle time of module bridge, passthrough port and module boot mode | 60 s | closed |
| stuck passthrough port (clause 10.7) | 300 ms after the start of a block that the UART has not finished, also after `PASSTHRU_CLOSE` | port closed, remaining bytes dropped |

For `T_UI_LOOP`, once `uiState` = running was received for the current `bootId`, a later value "starting" shall count as "running".

### 12.2 Behaviour of the RT after a failure

The RT shall behave after a failure as specified in Table 12.2-1.

**Table 12.2-1: Behaviour of the RT after a failure**

| Failure | Behaviour of the RT |
|---|---|
| The UI application crashes or restarts, the link fails, or the main loop of the UI hangs for `T_UI_LOOP` or longer | The RT continues to run. `SWSRC_UI_LINK` is off, the Lua outputs use their fallback, temporary modes are reverted, and critical alarms are buzzer patterns. Timers and telemetry are not reset |
| The UI side reboots and switches the supply of the RT | The RT restarts on the cold path. RF is off during this time |
| The UI is hostile | clause 5 and clause 10.11 apply |
| Noise on the link | Frames with a CRC error are dropped and repeated |
| A commit is interrupted | The transaction is dropped at `T_SYNC`. The active image is unchanged |
| The builds differ | Only the frozen subset is used (clause 9.6), and critical alarms are buzzer patterns (clause 17.4) |

## 13 Start of the RT

### 13.1 Bootloader

After a reset, the bootloader shall execute the following steps in this order:

1. It samples the reset flags and then clears them.
2. If the power-on or low-voltage reset flag is set, it clears `RtNoInitBoot` and `magic`. The complete no-init block is then invalid.
3. It stores the sampled flags in `resetCause` and `resetCauseInv` of `RtNoInitBoot`: bit 0 for a power-on or low-voltage reset, bit 1 for a watchdog reset, bit 2 for a software reset, bit 3 for a reset by the reset pin. Several bits can be set. All other bits shall be 0.
4. It initialises the power control of the board. If `rfPins` is valid and not zero, this step leaves the power and BOOT pins of the internal module unchanged.
5. If `rfPins` is valid, it drives the RF pins of the board in their defined order, at most 1 ms after the reset and before it sets up the clock. The order is defined per target.
6. It evaluates the boot guard (clause 13.6).
7. It evaluates the reboot command `REBOOT_CMD`, which is cleared when it is read, then the start condition of the board (`boardBLStartCondition`), then the image check.
8. It starts the application through `appEntry()`, or it stays in the loader.

`appEntry()` shall start the watchdog with `WDG_DURATION` and jump to the application. It shall be the only way into the application. This also applies to the returns from the loader in step 3 of clause 14.4 and in clause 14.7.

When the bootloader stays in the loader, for any reason, it shall clear `magic` of the no-init block and `rfPins`, and shall switch off the RF pins of the board. So the application takes the cold path afterwards.

The image check shall verify:

- `magic` of the image header;
- that `size` lies within the application area;
- that the initial stack pointer points into SRAM;
- that the reset vector lies in the range from `APP_START` up to, but not including, `APP_END`.

### 13.2 Application

The RT application shall execute the following steps in this order. It shall never wait for the UI.

1. It starts the watchdog with `WDG_DURATION`. This step has no effect if the watchdog already runs, and covers a start without the bootloader.
2. It takes the reset cause from `RtNoInitBoot.resetCause`. With a bootloader according to clause 13.1, the application shall not read the reset flags of the MCU, and the cause is a power-on if the pair is not valid. Without such a bootloader, clause 13.7 specifies the reset cause. Every start with a power-on or low-voltage flag is a power-on, whatever other flags are set. `UNEXPECTED_SHUTDOWN` means that the watchdog flag is set.
3. If `ignoreNvm` is a valid pair and set, it clears `magic`, starts with NO_MODEL and NO_RADIO, and restores neither the no-init block nor the flash slots. `flashLoaded` is then 0. It clears `ignoreNvm` after it has run for 5 s.
4. It checks the no-init block. The block is valid if `magic`, `buildId`, `hdrCrc` and `image.crc` are correct.
5. It sets the start counter. At a power-on, the counter gets the random value of clause 9.4. Otherwise it is `RtNoInit.bootId` + 1, whatever the field contains. The application then updates `hdrCrc`. It shall write neither `magic` nor `buildId` in this step.
6. If the start is not a power-on and the no-init block is valid, it restores `writePending` and the remaining write interval from the newest valid `rt[]` entry (clause 8.4).
7. It selects the path. The fast path applies if the start is not a power-on, the no-init block is valid, a valid `rt[]` entry with `imageSeq` = `image.seq` exists, and `pulsesOn` is set in the newest such entry (highest `seq`). An older entry is not used if `pulsesOn` of the newest one is 0. In every other case the cold path applies.
8. It executes the fast path or the cold path as specified below.
9. It initialises the hardware drivers that are not running yet. On the fast path it then starts the mixer and the pulses. On both paths it then starts the link (`rtifInit`). On the cold path, housekeeping samples the inputs and executes the startup checks (clause 17.1) in its first period; the link can start before that. Housekeeping starts the mixer and the pulses only if no startup hold is set (clause 17.1.2), no state of Table 13.5-1 applies, and the minimum time without supply (clause 15.3) has ended; otherwise the later start of the pulses follows clause 17.1.1.

NOTE 1: The random value of step 5 is available only when the first byte or frame has been received. The start does not wait for it.

The initialisation of the power control of the board in the application shall follow the rule of clause 13.1, step 4: if `rfPins` is valid and not zero, it shall leave the power and BOOT pins of the internal module unchanged. Clause 13.7 specifies an exception.

**Fast path.** The RT shall:

- restore the images and the selected `rt[]` entry, including `flashLoaded`, after the validator has accepted them;
- after the owned values are restored, execute `logicalSwitchesInit(true)`, so that sticky logical switches keep their state;
- execute `loadCurves()`, which calculates `curveEnd[]`;
- restore the persistent sensor values from the image;
- restore the table of Lua outputs from the `rt[]` entry; until the next `LUAMIX_OUT`, every output uses its fallback (clause 16.1);
- set `sfPushState` and the `val2` of every PUSH_CUST_SWITCH to zero (clause 7.2.3);
- not execute the startup checks and `rtModelActivate()`;
- start the pulses in such a way that `pulsesStart` takes over the module that is already powered.

If the validator rejects an image, the RT shall use the cold path instead.

**Cold path.** The RT shall:

- switch off the module pins and set `rfPins` to 0;
- load the flash slots with `rtStorageLoad()` (clause 8.3), and set `flashLoaded` for each image kind that was loaded;
- set NO_MODEL or NO_RADIO if there is no valid image, and NO_MODEL if the newest model slot is marked `superseded`;
- set `noInitStorePending` if both images were loaded (clause 8.7);
- execute `loadCurves()` and `rtModelActivate()`. The startup checks follow in step 9.

The fault handlers of the application and of the loader shall end in a system reset. A debug build may halt first if a debugger is connected.

NOTE 2: `loadCurves()` runs on both paths because `curveEnd[]` is zero after every reset.

### 13.3 Activation of a model

`rtModelActivate()` shall execute the following actions:

- on a radio with colour LEDs at the function switches, switch all colour LEDs off (`turnOffRGBLeds`);
- `flightReset(false)`, `customFunctionsReset` and `logicalSwitchesInit(false)`;
- restore the persistent timers (`restoreTimers`) and the persistent sensor values;
- `setFSStartupPosition()`;
- `SEND_FAILSAFE_1S()`;
- end a protocol scan of the external Multi module and forget its result, so that the start of the pulses scans again (clause 15.4), except in a run that began on the fast path;
- clear the table of Lua outputs: every value is 0, and the state of every script is 255 (clause 16.1); forget the scripts of the startup hold (clause 17.1.1).

It shall run on the cold path and in the model-switch sequence (clause 7.5.6), and never on the fast path.

### 13.4 Reboot by command

After it has sent `CMD_RESULT{OK}` for `CMD_REBOOT`, the RT shall:

1. apply no further `CMD_*`, `SYNC_COMMIT` and `OWNED_WRITE`, but acknowledge and drop them without a reply, and start no slot write;
2. wait at most 300 ms for the acknowledgements of `EV_CONFIRM_DONE` and `CMD_RESULT`;
3. complete a slot write or the programming of `superseded` that is in progress, without a repetition;
4. clear `magic` and `rfPins` and reset the MCU.

The reset shall follow the `CMD_RESULT{OK}` within 1 s, also if step 3 is not complete by then. For step 3, the erase of each erase unit waits for one period P of the pulses, and P is 0 while pulses are off. With the erase and program times of the target, the write of both slots shall take at most 340 ms at the longest period (40 ms for PPM), measured on the target. If a flash error occurs, the older slot remains.

`CMD_REBOOT{normal}` leads to the cold path. `CMD_REBOOT{loader}` shall set the reboot command `REBOOT_CMD_RTIF_UPDATE` (clause 14.2). A target without a loader shall answer `CMD_REBOOT{loader}` with UNSUPPORTED (clause 5.3). An application that the loader starts again also uses the cold path. A reboot shall not cause an additional slot write.

### 13.5 Empty or invalid flash

The states of Table 13.5-1 shall prevent only the start of RF, and not its continuation on the fast path (clause 13.2, step 9). A commit while RF is on shall never stop RF because of them. Exception: a model switch with an image that is not valid sets NO_MODEL and stops RF (clause 7.5.4, step 5). Clause 17.1.1 specifies the start of the pulses after a state has ended.

**Table 13.5-1: States that prevent the start of RF**

| State | RF at the start | Ended by |
|---|---|---|
| NO_RADIO | off | push of the radio image |
| NO_MODEL | off | push of the model image |
| not calibrated: `chkSum` differs from `evalChkSum()` (the image is valid), or a calibration is running | off | end or abort of the calibration; after an abort, the state continues if the previous calibration is not valid |

The RT shall never create a default model.

### 13.6 Boot guard

The bootloader shall increment `bootAttempts` at every start, beginning at 0 if the pair is not valid. It shall then execute the first row of Table 13.6-1 that applies. The application shall clear `bootAttempts` after it has run for 5 s without a failure. "RF" means that `rfPins` was valid and not zero at the start.

**Table 13.6-1: Boot guard**

| `bootAttempts` | RF | Action |
|---|---|---|
| ≤ 2 | any | start the application |
| 3 to 5 | yes | start the application |
| 3 to 4 | no | set `ignoreNvm`, start the application, which starts with NO_MODEL and NO_RADIO and with the link in operation |
| 6 | yes | clear `rfPins`, set `ignoreNvm`, start the application |
| ≥ 5 | no | stay in the loader, pattern P13 |
| ≥ 7 | any | stay in the loader, pattern P13 |

A power-on clears the counter (clause 13.1, step 2).

### 13.7 Start by a boot loader of the manufacturer

On some targets, a boot loader of the manufacturer starts the RT application, and there is no bootloader according to clause 13.1. On such a target:

- the application shall execute steps 1, 2 and 6 of clause 13.1 itself, before it initialises its variables, and shall use the reset cause with the bits of step 3 directly;
- if the pair `resetCause` is valid nevertheless, it shall take precedence over the reset flags, and the application shall clear it, so that it applies to one start only;
- if no reset flag is set, the start shall count as a power-on, but `bootAttempts` shall not be cleared;
- where Table 13.6-1 specifies that the bootloader stays in the loader, the application shall set `ignoreNvm` and start instead. If `bootAttempts` is 6 or more, it shall also clear `rfPins`;
- the application may switch off the supply of the internal module at every start, also on the fast path. The module then restarts. The minimum time without supply (clause 15.3) does not apply on the fast path; the target shall make sure that its module restarts correctly after the shorter interruption. The documentation of the target shall state this and the time until RF is available again (Table A.2-1, no. 28).

NOTE 1: The boot guard of such a target does not end a series of crashes that the images of the UI cause, because the UI pushes them again after every start. The series ends when the user selects another model or corrects the settings, or when the UI is absent.

The other steps of clause 13.1 and clauses 14.2 to 14.8 do not apply to such a target. Of clause 14.9, only the conditions of Table 14.9.3-1 with the rule for `telemQuiet`, and the last item of clause 14.9.4, apply. An update procedure of the target replaces the one of clause 14.9 in clause 9.6.

The documentation of the target shall state how the firmware of the RT is updated, which check of the image the boot loader of the manufacturer makes before it starts it, and how the user recovers from an interrupted update. An image according to clause 14.1 and its `boardId` shall be checked before the old image is erased. For an image that is part of the UI application, a check when the application is built is sufficient.

NOTE 2: The EdgeTX source code contains such an update procedure for a boot loader that checks an image only at the end of its transfer, and not at a later start. The UI first writes a first page whose program only resets the MCU. It then writes the other pages, reads them back, and writes the real first page last. If the update is interrupted in between, the partly written image does not start: the RT returns to the boot loader after every reset, and the user can repeat the update. An interruption of the supply while the first page itself is erased or programmed, which happens at least twice in an update, can leave the RT without a program that starts. The UI cannot repair this.

## 14 Firmware update of the RT

### 14.1 Image header

The firmware image of the RT shall contain a header at a fixed offset after the vector table: `{magic, hdrVersion, size, crc32, buildId[8], boardId}`. Table 14.1-1 shows its layout. All fields are little-endian.

**Table 14.1-1: Image header, 28 bytes with a program unit of at most 4 bytes**

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `magic` | u32 | 0x5254494D, in the flash the bytes 4D 49 54 52 |
| 4 | `hdrVersion` | u32 | version of the header, 1 |
| 8 | `size` | u32 | length of the image in bytes, a multiple of 4 |
| 12 | `crc32` | u32 | CRC-32 of the image |
| 16 | `buildId` | 8 bytes | build identifier (clause 9.1); all bytes 0: not known |
| 24 | `boardId` | u16 | identifier of the board |
| 26 | `pad` | u16 | 0 |

- `magic` shall be padded to the program unit of the flash. The offsets of the later fields are therefore defined per target, and the tool that writes the header, the loader and the UI shall all use the program unit of the target.
- `crc32` shall be the CRC-32 over the bytes 0 to `size` − 1 of the image, in which the field `crc32` is read as zero.
- An image for USB DFU [i.1] shall contain the header too.
- `boardId` shall be unique among all targets. The value 0 is invalid.

### 14.2 Entry into the loader

The loader shall start in the following cases:

- the reboot command `REBOOT_CMD_RTIF_UPDATE`, which the application writes after the key press and which is cleared when it is read (UPDATE_CMD);
- an invalid image (IMAGE_BAD);
- the decision of the boot guard (GUARD);
- the loader key combination at power-on (COMBO).

RF shall be off in the loader. USB DFU shall stay available where the target provides it.

### 14.3 Key press in the loader

After an entry by UPDATE_CMD or COMBO, no key press is needed. After every other entry, the user shall press the confirm chord after `FW_BEGIN`, within 30 s, and hold it for at least 1 s. If this does not happen, the loader shall cancel the `FW_BEGIN` without a reply; the UI ends the request by its timeout (clause 6.3.4). An accepted key press shall stay valid until the loader is left. The loader shall not erase anything before a required key press.

### 14.4 Write procedure

The loader and the UI shall execute the write procedure as follows:

1. `FW_BEGIN{size, crc32}`: `size` shall be at least the end of the image header and at most `APP_END − APP_START`; otherwise the loader answers BOUNDS. If a key press is required, the loader answers NEED_PRESS, and OK when the press is accepted. Otherwise it answers OK at once. The UI shall send `FW_DATA` only after this OK. If no OK arrives within 35 s, the UI shall stop and offer to try again.
2. `FW_DATA`: The offsets are relative to `APP_START` and shall be sequential, starting at 0, with `offset ≤ size && n ≤ size − offset`. If the offset is not the next one or the range is not valid, the loader answers BOUNDS and programs nothing of this message. The loader keeps the first page, which contains the header, in RAM.
3. When the header is complete, the loader checks `magic`, that `hdrVersion` is known, that `boardId` equals its own, that `header.size` equals `size`, and that `header.crc32` equals the `crc32` of `FW_BEGIN`. If a check fails, it answers with the code of Table 10.10.30-2 and erases nothing. After an entry by UPDATE_CMD with a valid installed image, the loader then waits at most 300 ms for the acknowledgement of this answer and starts the application through `appEntry()`, unless a page has already been erased.
4. The loader erases the header page, which makes the old image invalid. It erases each further page when the first byte for that page arrives, and then programs the data. The erase of a page, including every interruption of the UART handling of the loader, shall take at most 200 ms. If an erase or program operation fails, the loader answers VERIFY.
5. `FW_END`: The loader accepts it only if the checks of step 3 have passed and the next expected offset equals `size`; otherwise it answers BOUNDS and programs nothing. It programs the header page except the word `magic`, reads the image back, checks `crc32` with the `magic` of the header page in RAM, and programs `magic` last. If the check of `crc32` or the programming of the header page fails, the loader answers VERIFY and does not program `magic`.

A transfer runs from the `FW_STATUS{OK}` for `FW_BEGIN` until the `FW_STATUS` for `FW_END` or an `FW_STATUS` with an error. The loader shall drop `FW_DATA` and `FW_END` without a reply while no transfer runs. An `FW_STATUS` with an error shall end the transfer of the UI, including a pending `FW_END`.

A link reset shall end a transfer. Each `FW_BEGIN` shall end a transfer in progress and cancel an `FW_BEGIN` that waits for its key press, and shall then be executed as a new one, except when clause 14.5 demands BUSY. The transfer always starts at offset 0. An interrupted update is therefore started again from the beginning.

Figure E.4-5 shows the states of the loader.

NOTE: A page erase of 200 ms delays acknowledgements and causes repetitions, but no link reset (clause 10.4).

### 14.5 Exclusive writer

This clause applies where the target provides USB DFU.

- Once a DFU download has started, or the loader has answered an `FW_BEGIN` with OK, the loader shall refuse the other writer until it is left. It shall refuse a writer on the link with `FW_STATUS{BUSY}`, and a DFU download by a stall or an error report.
- An `FW_BEGIN` that waits for its key press does not exclude the other writer. A DFU download that starts during this time, or a link reset, shall cancel the `FW_BEGIN`. A later key press shall then have no effect.

### 14.6 imageValid

The field `imageValid` in the `HELLO` of the loader shall be the result of the image check of clause 13.1 together with the check of `crc32` over the complete image. The loader shall set it to 0 when it erases the header page. The entry IMAGE_BAD implies `imageValid` = 0. The check at every start shall be only the image check of clause 13.1.

### 14.7 Exit from the loader

- After a successful write, the loader shall send `FW_STATUS{OK}` for `FW_END`, wait at most 300 ms for its acknowledgement, set `bootAttempts` to 0, clear `ignoreNvm`, and perform a system reset.
- After an entry by UPDATE_CMD with a valid image, if no page has been erased yet and no `FW_BEGIN`, `FW_DATA` or `FW_END` has been accepted for 60 s, the loader shall start the application through `appEntry()`.
- After an entry by COMBO, GUARD or IMAGE_BAD, the loader shall stay active until an update has completed or the MCU is reset. It shall not start the application by itself.

### 14.8 Write protection

The pages of the bootloader and the protection settings of the MCU shall be write-protected. The mechanism is defined per target.

NOTE 1: If application code can remove the protection, recovery from a malicious image is possible only through SWD.

NOTE 2: Images are not signed, and there is no protection against older versions.

### 14.9 Automatic update from the bundled image

#### 14.9.1 Source of the image

- The UI shall open the RT image from its application package. On an Android host it shall use `AAssetManager_open` and not `SDL_RWFromFile`, because the latter prefers a file of the same name in the internal storage.
- The UI shall read the image into RAM once, compare its SHA-256 [2] with a constant that is compiled into the native library of the same build, and stop if they differ. It shall send `FW_DATA` from this copy in RAM.
- Before an update, the UI shall compare the `boardId` of the `HELLO` with the image header. If they differ, it shall show an error and never start the update.

#### 14.9.2 Selection of the procedure

The UI shall execute the first row of Table 14.9.2-1 that applies.

**Table 14.9.2-1: Selection of the update procedure**

| Role and state of the RT side | Action of the UI |
|---|---|
| RT_BOOT, `entry` = COMBO | manual update only, because the user can be using USB DFU |
| RT_BOOT, `imageValid` = 0 | `FW_BEGIN`; the loader needs a key press unless `entry` = UPDATE_CMD or a key press has already been accepted (clause 14.3). An interrupted update that is started again counts as the same attempt |
| RT_BOOT, `entry` = UPDATE_CMD | `FW_BEGIN`, no key press |
| RT_BOOT, `entry` = GUARD | shows that the RT has stopped after repeated crashes; manual update only |
| RT application, `buildId` differs from the bundled image, and the UI is a debug UI build or `debugBuild` of the RT is set | warning; offers the manual update |
| RT application, `buildId` differs from the bundled image, and the update to the bundled `buildId` was already attempted | error; manual update only |
| RT application, `buildId` differs from the bundled image, all other cases | automatic update as specified in clause 14.9.3 |

#### 14.9.3 Procedure

The automatic update shall consist of the following steps in this order:

1. The UI waits until `STATE_MIN` shows that the preconditions of Table 14.9.3-1 are met: `telemQuiet && throttleOk && (vbatOk || usbPower)`. The UI shall also wait until 1.5 s have passed since the link last came UP and since its first `UI_HEARTBEAT` with `uiState` = running, whichever is later. Before the end of UI loss (`T_UI_LINK_ON`), the RT refuses the request.
2. The UI requests an `OWNED_DUMP` and processes it as specified in clause 7.2.10: it applies the entries with `rtNewer` and writes the YAML file.
3. The UI sends `CMD_REBOOT{loader}`, which is a class K command. The RT checks the preconditions again at the key press, answers `CMD_RESULT{OK}`, and restarts into the loader.
4. The UI sends `FW_BEGIN`, `FW_DATA` and `FW_END`.
5. The RT starts and sends a `HELLO` with the `buildId` of the bundled image. It is in the states NO_MODEL and NO_RADIO, and the UI pushes both images.

Figure E.3-2 shows this procedure.

**Table 14.9.3-1: Conditions reported by STATE_MIN**

| Field | Condition |
|---|---|
| `telemQuiet` | the telemetry streaming state of an unsplit radio has been 0 for at least 2 s |
| `throttleOk` | the throttle is in the throttle-warning position, or there is nothing to check: the model has no throttle warning, the radio is not calibrated, or NO_MODEL or NO_RADIO applies |
| `vbatOk` | battery voltage ≥ `vBatWarn` + 0.2 V |
| `usbPower` | USB VBUS is present |
| `rfActive` | `pulsesOn` (clause 8.7) |

For `telemQuiet`, the RT shall record the time (`lastTelemRxMs`) exactly where an unsplit radio sets `telemetryStreaming` to a value other than zero (macro `RTIF_SET_TELEM_STREAMING`). `telemetryReset` shall not change this time.

#### 14.9.4 Attempts and manual update

- The automatic update shall install exactly the bundled build, also if it is older than the installed one.
- There shall be one automatic attempt per bundled `buildId`. The UI shall record the attempt when it receives `CMD_RESULT{OK}` or `EV_CONFIRM_DONE{OK}` for `CMD_REBOOT{loader}`, or a `HELLO` with the role RT_BOOT and `entry` = UPDATE_CMD. After PRECONDITION, EBUSY or CANCELLED, the UI shall wait for the next handshake.
- A manual update is an update that the user starts. It shall use the same bundled image and the same check of the SHA-256.
- A release build of the UI shall never install any other image. Other images can be installed through SWD, through USB DFU where the target provides it, or with a debug UI build.
- The bootloader shall be updated only through SWD, or through USB DFU where the target provides it.
- The first installation and the return to the original firmware of the manufacturer are defined per target.

## 15 Passthrough and module bridge

### 15.1 Module flashing through the passthrough port

- `PASSTHRU_OPEN` is a class K operation. The port and the baud rate shall be in the list of the board.
- Opening the port shall stop the pulses on the module of that port. While a passthrough port or the module boot mode is open, the RT shall not start the pulses on the module concerned, also when a startup hold or a state of Table 13.5-1 ends. The closing procedure then sets the pending restart of this module.
- The port shall close after 60 s without activity, when it is stuck (clause 10.7), on `PASSTHRU_CLOSE`, at a link reset and on UI loss.
- Closing the port shall set a pending restart of the module on that port (clause 11.4). The pulses on that module start again with this restart. If a startup hold or a state of Table 13.5-1 keeps the pulses off, they start as specified in clause 17.1.1 instead.

### 15.2 Module bridge

The module bridge connects the MCU of an RF module to the UI host through the RT. The connection is defined per target.

- By default, the bridge shall forward data only from the module to the UI host.
- Data towards the module shall need `CMD_BRIDGE`, and the boot mode of the module shall need `CMD_MODULE_BOOT`. Switching either of them on is a class K operation; switching it off is class A.

### 15.3 End of the module boot mode

When the module boot mode ends, by command, by UI loss, at a link reset or by the idle timeout, the RT shall switch off the supply of the module, set the BOOT strap to its normal level, and set a pending restart of the module (clause 11.4). The start of the pulses on this module switches the supply on again. The supply shall be off for at least 200 ms before that (minimum time without supply); the RT shall not start the pulses on this module earlier. While a startup hold or a state of Table 13.5-1 keeps the pulses off, the supply shall stay off, as at a start with a hold.

On the cold path (clause 13.2), the supply of every module shall also be off for at least 200 ms before the RT starts the pulses. The time counts from the moment at which the application switches off the module pins.

NOTE: The RT cannot know after a reset whether a module was in its boot mode.

### 15.4 Telemetry tunnel

Lua tools for ELRS use `TUN_TELEM_TX` and `TUN_TELEM_RX`. The RT shall process the device information of a CRSF module and forward received telemetry frames to `TUN_TELEM_RX` without Lua on the RT. Clause 10.12 specifies the conditions for `TUN_TELEM_TX`.

From a Multi module, the RT shall forward the packets of the types 1 (status), 2 (S.PORT), 4 (Spektrum), 14 (HoTT), 16 (configuration) and 18 (Lua pipe) to `TUN_TELEM_RX` after its own processing, without a subscription. `data` contains the type, the length and the data of the packet. A status in the old short format shall be forwarded as type 1. The UI shall use these packets for the status text, the menus and the scripts, and shall not create sensors or set sensor values from them. The UI shall drop a packet while its model and the RT do not agree that the module is a Multi module. If the UI does not take its messages, packets of the tunnel shall not displace state messages.

The RT shall read the list of protocols of a Multi module as an unsplit radio does (scan), at the times of clause 6.9:

- The module mode is GET_HARDWARE_INFO during the scan. The RT shall end the scan with the mode NORMAL after the last answer, 3 s after the start without an answer, or 100 ms after an answer without the next one. If the answer after the 255th is not the last one, the scan has failed and shall end as well.
- A commit that changes the type of the module shall end the scan and set the mode NORMAL before the driver of the new type starts.
- The RT shall keep the answers and send them as `EV_MULTI_LIST` after the end of the scan, and after each link UP if a scan has ended. It shall send an empty list if the scan has failed or the list does not fit into its memory. If a new scan begins, it shall stop and later begin again with the first message.
- The UI shall use its built-in list until it has received a complete list, and after an empty list.

### 15.5 Restart of a module while a port is open

Before the RT executes one of the following actions, it shall close a passthrough port or module boot mode that is open or opening on the module m concerned, in the same way as on UI loss:

- a commit that runs the model-switch sequence (clause 7.5.6); here the port closes after `pulsesStop`;
- a commit that changes the type of module m; a change of the type of the external module also concerns the internal module, because it can block it;
- a commit of the radio image that changes `serialPort`, for every module; here the port closes before `initSerialPorts()`;
- a commit of the radio image that changes `internalModule`, for the internal module;
- a commit after which the trainer uses the module bay, for the external module;
- `CMD_RESTART_MODULE` for module m;
- `CMD_SET_MODULE_MODE` for module m.

### 15.6 Opening and combinations

After the key press for a passthrough port or the module boot mode, the RT shall stop the pulses on the module and then switch off its supply for at least 500 ms. It shall then open the port, or set the BOOT strap for the module boot mode, switch the supply on, and send the result. If the module boot mode is already open, the BOOT strap shall stay set. The time from the key press to the result is the opening. `T_CONFIRM` shall not apply to it. During the opening, the RT shall answer another class K request with EBUSY without cancelling anything. UI loss, `CMD_CONFIRM_CANCEL`, `CMD_MODULE_BOOT{off}` for the module boot mode, and every action of clause 15.5 for this module shall end the opening with the result CANCELLED; a link reset shall end it without a result.

The module boot mode can be combined with the passthrough port of the internal module or with the module bridge, if the module boot mode is opened first. If one of the two ends, the RT shall end both and set one pending restart. Bytes of the port or the bridge count as activity of the module boot mode.

While a passthrough port, the module boot mode or the module bridge is open, the RT shall refuse with EBUSY every request to open one of them, except for the two combinations above. A port that is closing does not count as open for this rule (clause 10.7). The RT shall not refuse `CMD_REBOOT` because one of them is open. It shall refuse the port of the external module with EBUSY while the trainer uses the module bay. It shall check this on arrival and at the key press, and shall not change the supply if it refuses.

For clause 8.7, clause 11.4, the second item of clause 15.1, and clause 17.1.1, a port or module boot mode that is opening counts as open. When the opening begins, the RT shall clear the pending restart of the module. If the opening ends before the port or the module boot mode is open, the RT shall set it again.

## 16 Lua mixer outputs and UI link switch

### 16.1 Lua mixer outputs

- The transport thread of the UI shall send `LUAMIX_OUT` at once when the main loop has new values, and shall repeat the last one every 50 ms while `uiLoopCounter` has advanced within `T_UI_LOOP`. So an output keeps its value while a dialog or a Lua tool is open or the main loop is busy, as on an unsplit radio.
- The UI shall send `LUAMIX_OUT` only while the RT has reported the model of the UI as active (clause 6.2) and the scripts of the previous model have been removed. After the start of a load of a model, the start of a reload of Lua, or a link reset, it shall not send or repeat an older one. After a link reset, the transport thread shall accept no `LUAMIX_OUT` until the main loop has processed the link reset.
- After a load or reload of the scripts, the UI shall send the first `LUAMIX_OUT` when every mixer script has run once or has stopped with an error, but not later than 1 s after the old scripts were removed. For every output of a script that has not run until then, it shall contain the configured value with the fallback `VALUE`, and 0 with `HOLD`, and the state of the script shall be 255. While Lua is disabled, `LUAMIX_OUT` shall contain the configured value for every output with the fallback `VALUE`, and the last value for every output with `HOLD`, or 0 if the script has been removed or replaced since. The state of a script that has not run since the scripts were loaded shall be 255 in every `LUAMIX_OUT`, also while Lua is disabled, unless it has stopped with an error or has no file.
- `LUAMIX_OUT` shall contain every mixer script for which the model names a file, also if the file is missing or the script has an error, and all its outputs. It replaces the previous table. An output that it does not contain has the value 0, and a script that it does not contain has the state 255.
- The RT shall keep a table of 9 scripts with 6 outputs each, with the value of every output, the state of every script, and the age of the table. The values shall be limited to −1024 to +1024.
- When no `LUAMIX_OUT` has arrived for `T_LUAMIX_OUT`, or none since the activation of the model or the last reset of the RT, every output shall use its fallback: `HOLD`, which keeps the last value, or 0 if there was none, or `VALUE`, which uses a configured value in the range −1024 to +1024. The default shall be `HOLD`.
- When values arrive again, the output shall change gradually (slew) from its fallback value to the new value over a fixed time of 250 ms, and not in one step. The outputs shall start at the new value while pulses are off, and if the last reported state of their script was not OK.
- A reload of Lua has no message of its own. If no `LUAMIX_OUT` arrives for `T_LUAMIX_OUT` during it, the outputs use their fallback.
- `rtifLuaScriptNotOk(n)` shall be true if the last `LUAMIX_OUT` since the activation of the model reported for script n a state that is not OK (Table 10.10.10-1; 255 is not such a state), regardless of its age. The mixer lines that use this script are then off, as on an unsplit radio, also while the outputs use their fallback.
- The UI shall show a warning if a Lua output with the fallback `HOLD`, for whose script the model names a file, is in the chain of a throttle channel. The warning shall recommend the fallback `VALUE` with the idle position. The UI shall show it at the output on the page of the script, and as a notice that does not block when the condition becomes true, also after a load of a model. With the fallback `VALUE`, the page of the script shall state that the value has to be the idle position.
- If `thrTraceSrc` selects a channel, this is the throttle channel. If it selects a stick or a pot, each channel that has it as the source of any of its mixer lines is a throttle channel: directly, through an input, through another channel, or through a mixer script that has it as an input. A channel whose first mixer line has another stick as its source, directly or through an input, is not a throttle channel. An input that also has the selected stick or pot as the source of one of its lines does not count as another stick here. For a channel that is not a throttle channel for this reason, a channel or script that uses it does not depend on the stick or pot through it. The chain consists of the sources, weights and offsets of the mixer lines and input lines. It shall be determined only from the stored model and radio settings, and not from loaded scripts. Every input of a script shall count as a source with its stored value.
- `copyToRt` shall set the flag `throttle` of an output in the image if the output has the fallback `HOLD` and is in the chain of a throttle channel, also if the model names no file for its script. Otherwise it shall clear the flag. `copyFromRt` shall not copy it, and the YAML file shall not contain it. The RT shall not start RF before the scripts of these outputs run (clause 17.1.1).
- A write of a GVar by Lua shall be an owned write (clause 7.2) and shall have no timeout.

The fallback mode and value of each output shall be stored in `ModelDataSplitExt`, which is a member of `ModelData` and part of the image. It exists only in the layout of split radios (`DATA_SPLIT`, clause 7.6.3). The YAML file shall contain the values in the optional node `splitExt:`. The node shall not be written if all outputs have the default.

### 16.2 UI link switch

On the RT, the switch source `SWSRC_UI_LINK` shall be on while the UI is present, and off from the beginning of UI loss until its end (clause 6.8). It exists only in the layout of split radios (`DATA_SPLIT`, clause 7.6.3) and follows `SWSRC_TRAINER_CONNECTED` in the list of switch sources. Its name in YAML files is `UI_LINK`. In the UI role and on an unsplit radio with this layout, it shall always be on.

## 17 Startup checks, keys, trainer, power, patterns and USB joystick

### 17.1 Startup checks

#### 17.1.1 Evaluation

`rtStartupEvaluate()` shall evaluate the throttle, switch and pot warnings by the rules of an unsplit radio and store the result in the `startupHold` bits. While pulses are off and one of the bits is set, the pulses shall stay off, and housekeeping shall sample the inputs and repeat the evaluation (clause 11.2). The throttle shall not be evaluated on a radio that is not calibrated. With NO_MODEL or NO_RADIO, nothing shall be evaluated.

While pulses are off, the RT shall remember every script that has an output with the flag `throttle` in the model image (clause 16.1). It shall forget them only when the pulses start and in `rtModelActivate()`. While pulses are off and at least one script is remembered, the RT shall set the bit "Lua output" of `startupHold` if at least one of these conditions is true: the state of a remembered script is not 0; no `LUAMIX_OUT` has arrived for `T_LUAMIX_OUT` or since the activation of the model. A commit that does not activate the model shall therefore not end this hold. So RF does not start while the script has not run yet, has no file or has stopped with an error, or while the UI is absent. The bit shall not depend on the setting of the throttle warning.

If the pulses are off because of a startup hold, a state of Table 13.5-1, the minimum time without supply (clause 15.3) or the wait for the word `superseded` (clause 8.4), housekeeping shall start them as soon as none of these applies (exception for a state of Table 13.5-1: clause 7.5.6, step 7). Directly before this start, housekeeping shall sample the inputs and execute `rtStartupEvaluate()` with the active images and the active calibration. If this sets a hold, the pulses stay off. The start leaves out a module whose passthrough port or module boot mode is open (clause 15.1). Directly before it starts the pulses after the checks, the RT shall start the silence period of an unsplit radio (`START_SILENCE_PERIOD`).

A hold that was released by `CMD_STARTUP_ACK` or by the key combination shall not be set again until the startup checks of the cold path or of the model-switch sequence run again.

While pulses run, `rtStartupEvaluate()` shall set the `startupHold` bits for the throttle, the switches and the pots for 1 s as a report and then clear them. In this state they are not a startup hold, and the UI shall show the warnings once.

Figure E.4-2 shows the states of the pulses.

The other startup checks of an unsplit radio shall be divided as follows:

- The UI shall execute the checks of its configuration and SD card as information for the user: `checkFailsafe`, `checkAlarm`, `checkSDfreeStorage`, `checkMultiLowPower`, the checklist, and the check for stuck keys on the mirrored keys.
- The check of the RTC battery (`checkRTCBattery`) is omitted, because the UI host keeps the time.

#### 17.1.2 Release of a hold

The RT shall release a hold when, and only when, one of the conditions of Table 17.1.2-1 is met.

**Table 17.1.2-1: Startup holds**

| Hold | Released by |
|---|---|
| throttle, Lua output | the end of the condition, or the key combination that skips the startup checks; never by a command |
| switches, pots | the end of the condition, `CMD_STARTUP_ACK`, or the key combination that skips the startup checks |
| information of the UI | not a hold: the UI shows it, and RF is not blocked |

The key combination shall release only the holds that are set when the RT detects it, and shall count only if it is pressed after the hold has begun. It shall act once per press; all its keys shall be released before it can act again.

`holds` of `CMD_STARTUP_ACK` uses the bits 1 and 2 of `startupHold` (clause 10.10.32). All other bits shall be 0. `CMD_STARTUP_ACK` shall release only holds that are set when the RT executes it. It has no effect while pulses run. When the user closes the warning for switches and pots of the UI while a hold for them is set, the UI shall send `CMD_STARTUP_ACK` with the set bits. This applies to each key and to a touch, as on an unsplit radio. When the user closes the warning for the throttle, the UI shall send nothing, and shall not show that RF starts. For the hold of a Lua output, the UI shall open no dialog, because an open dialog can delay the start of the scripts. With this reason, it shall also show that the script does not run, and that the key combination starts RF with a throttle that can be in the middle. While this hold and another one are set, the dialog for the throttle, the switches or the pots shall also show this reason, because the key combination releases all of them. The same applies to the message that the radio is not calibrated.

While `T_RT_ALIVE` has not expired and `ST_FAST` reports that the pulses are off, the UI shall show that RF is off. It shall show the reason if it is known: the RT has no model ("Radio part has no model"), or, only while the RT has reported the model of the UI as active (clause 6.2), a startup hold or a missing calibration. Without a known reason, it shall show this after the pulses have been off for 1 s. It shall not show this while the pulses run.

`CMD_FLIGHT_RESET` shall not stop the pulses. A flight reset leaves out the channels of up to three mixer cycles (clause 6.6.6).

#### 17.1.3 Commands while pulses are off

While pulses are off, the RT shall answer `CMD_RESTART_MODULE`, `CMD_TRIM_OP` and `CMD_FAILSAFE_CAPTURE` with PRECONDITION.

NOTE: There is no module to restart in this state, `CMD_TRIM_OP` would start the mixer, and the channel outputs that `CMD_FAILSAFE_CAPTURE` stores are not calculated.

### 17.2 Keys and trainer

The RT shall scan the keys and trims, and the UI shall use their mirrored state. The UI shall never send key presses to the RT. The trainer function shall run on the RT.

### 17.3 Power

- The RT shall have no function for the power key and no shutdown procedure. Switching the radio off is a function of the UI side. The RT MCU shall never hold the power latch.
- An interruption of the supply is a power-on and leads to the cold path (clause 13.2).
- The RT shall not write its flash because of a shutdown.
- The YAML files of the UI shall hold the durable copy of persistent timers, persistent sensor values and owned values. The flash of the RT gets them only at the next write after a model switch (clause 8.4). `globalTimer` shall be stored only by the UI. The UI shall replace a YAML file of a model or of the radio settings only by a complete one, so that an interruption at any moment leaves the complete old or the complete new content.

NOTE: After an interruption of the supply, the push of the UI restores the values (item 4 of Annex C).

Clause 18.3 specifies the shutdown of the UI.

### 17.4 Buzzer and LED patterns

The RT shall signal the events of Table 17.4-1.

**Table 17.4-1: Buzzer and LED patterns**

| Pattern | Event |
|---|---|
| P1 | startup hold: throttle or Lua output |
| P2 | startup hold: switches |
| P3 | startup hold: pots |
| P5 | NO_RADIO |
| P6 | NO_MODEL |
| P7 | not calibrated |
| P8 | confirmation requested: update |
| P9 | confirmation requested: reboot |
| P10 | confirmation requested: passthrough |
| P11 | confirmation requested: module bridge or module boot mode |
| P12 | loader is active |
| P13 | boot guard has stopped the start |
| P14 | critical alarm that the RT cannot report to the UI, because the UI is not present (clause 6.8), the link is not UP or the builds differ: RSSI low, telemetry lost, battery low, timer elapsed |
| P16 | module bridge, passthrough port or module boot mode is open |

The RT shall repeat P8 to P11 (clause 5.3) and P16 every 2 s, and shall play P14 at each alarm. It shall play P1 to P3 once when the reason of the hold begins. P1 to P3, P5 to P7 and P14 shall follow the sound setting of the radio. P4 and P15 are not used. The loader shall provide P12 and P13. The signalling hardware and the tone sequences are defined per target.

A target whose RT has neither a buzzer nor an LED does not signal the patterns. The documentation of the target shall state this.

### 17.5 USB joystick of the RT

The RT may have a USB device function as a joystick. This clause applies only to a target whose RT has one.

The settings of the joystick are the fields `usbJoystickExtMode`, `usbJoystickIfMode`, `usbJoystickCircularCut` and `usbJoystickCh` of the model image. The validator shall accept every value of these fields. The buffers of the RT shall hold the longest descriptor and the longest report that result from these values, so that no value can harm the RT (clause 7.7). The RT shall build the descriptor and the reports of the joystick from these settings and from the channel outputs, in the same way as an unsplit radio. The link has no message for the joystick, and there is no selection of a USB mode.

- **Start.** The RT shall start the joystick after it has loaded or restored the images (clause 13.2, step 8), on the fast path and on the cold path. The joystick is available until the RT stops. The start of RF shall not wait for it.
- **Reports.** After every run of the mixer, the RT shall offer one report to the USB host, before it releases `mixerTaskLock`. It shall never wait for the USB host. If the host has not collected the previous report yet, the RT shall drop the new one. While the mixer does not run, there are no new reports.
- **Setup.** The RT shall set the joystick up again after a commit that changes one of its settings, and at every model switch, also at one with an image that is not valid (clause 7.5.4, step 5). It shall do this after the critical section of the swap and before it releases `mixerTaskLock`, so that no report uses the new settings with the old descriptor.
- **New connection.** If the setup results in another descriptor, the RT shall disconnect the joystick from the USB host and connect it again after at least 100 ms, so that the host reads the new descriptor. If the descriptor stays the same, the joystick shall stay connected.

EXAMPLE: A change of the inversion of an axis does not change the descriptor. The next report already has the inverted value.

## 18 Requirements on the UI host

### 18.1 Start-up of the UI

The UI shall not evaluate its special functions (`evalUISpecialFunctions()`) before its start-up is complete. `mixerTaskStarted()` shall become true at the point of `edgeTxInit` at which an unsplit radio starts the pulses, and shall stay true afterwards. The UI shall not start pulses or a mixer at this point. The UI shall start the link and its heartbeat before the first dialog of its start-up, because the keys come from the RT. `uiState` shall be starting until `mixerTaskStarted()` becomes true, and running afterwards. While the builds differ (clause 9.6), no dialog of the start-up shall wait for the user. If one is open when a `HELLO` shows that the builds differ, the UI shall close it. When the link is next UP with equal builds, the UI shall show the dialogs that it closed or left out for this reason.

During a load of the radio settings or of a model, the UI shall keep `EV_POPUP`, `EV_CONFIG_PATCH`, `EV_SENSOR_CREATED`, `EV_OWNED`, `OWNED_DUMP` and `STATE_SUMMARY` in their order and process them after the load. A link reset shall keep its place in this order (clause 6.2). The UI shall drop an `EV_PLAY`, `EV_HAPTIC`, `EV_DISPLAY` or `EV_MODULE` that arrives during the load, and also while the RT runs another model than the UI. It shall always execute `EV_AUDIO`. The UI shall send no push, no `OWNED_DUMP_REQ`, no `OWNED_WRITE` and no `LUAMIX_OUT` (clause 16.1), shall refuse every command for the model or a module (clause 6.2), and shall not apply mirrored state except keys and trims. This applies from the start of the UI until the radio settings and the current model are loaded, and during every later load of a model. A load ends when the configuration is complete and repaired, before the first dialog of the startup checks.

The UI shall repair its configuration when it loads a model, before the push. When it loads a model, the UI shall not stop or start the pulses or the trainer and shall not send `CMD_FLIGHT_RESET`. It shall reset its own copies of the timers, the telemetry and the logical switches as an unsplit radio does at a model load, and shall then restore the persistent timers and sensor values from the model file.

The drivers of the UI for inputs, keys and switches shall get their values from the mirror (clause 6.2).

### 18.2 File access

The functions of the UI that resolve paths on the virtual SD card shall normalise every path and shall not allow `..` to leave the root of the SD card.

### 18.3 Shutdown of the UI

When the UI program ends in an orderly way, in particular when the host announces its shutdown (Android: `Intent.ACTION_SHUTDOWN`, for power-off and reboot), the UI shall:

1. save the configuration as an unsplit radio does at power-off (`edgeTxClose`), including persistent values and the pot positions of `POTS_WARN_AUTO`, but without stopping the pulses and without adding `sessionTimer` to `globalTimer`;
2. send `CMD_RESET_GLOBAL_TIMER{SESSION}`;
3. only after `CMD_RESULT{OK}` for this command, add the mirrored `sessionTimer`, with its value at the time of sending, to `globalTimer` and save the YAML file of the radio settings;
4. save the changes that it has applied since step 1;
5. end the link.

For step 2, the UI shall use a value of `sessionTimer` that has arrived after step 1. The UI shall leave out steps 2 and 3 if the link is not UP, if the builds differ, or if the RT has not reported the model of the UI as active (clause 6.2). It shall wait for the result for at most 2 s. If the request ends without OK, the UI shall not change `globalTimer`. The RT continues to run until it loses its supply, and treats the end of the link as UI loss (clause 6.8). The end of the UI does not switch RF off.

This procedure needs the RT to have its supply until the `CMD_RESULT` has arrived. The time is defined per target.

NOTE 1: Without this time, the session is not added to `globalTimer` (item 18 of Annex C).

NOTE 2: If the host loses its supply, restarts without the announcement or stops the UI program at once, for example after a system error, the UI cannot save its data. If the RT keeps its supply, the session continues there.

### 18.4 Protection of the host

- Only the UI process shall be able to open the link device. The mechanism is defined per target. The documentation of the target shall state any lower level of protection.
- The UI process shall never run as root or with other elevated privileges.
- Automatic updates of the application by an application store should be disabled on delivered radios.

### 18.5 Android hosts

The following rules shall apply to a UI on an Android host:

- The main loop of the UI shall run in a foreground service with a partial wake lock and an exemption from battery optimisation, independently of the activity. Rendering pauses while the screen is off; the main loop shall not pause.
- `SDL_HINT_ANDROID_BLOCK_ON_PAUSE` shall be off. If the activity is destroyed without the service, the UI restarts.
- The storage location of the virtual SD card and of the settings of the UI is defined per target. If other applications or a connected computer can change the files there, the target shall state this in Table A.2-1.
- If the storage location cannot be accessed, or is missing although it has been in use, the UI shall inform the user and shall not use files from another location without the user's consent.
- The method by which the user exchanges files is defined per target. If it is `adb` and the files are in the internal storage of the application, a debuggable package or root access is needed.
- A package that is only debuggable shall follow the update rules of a release build (clause 14.9.4). Only a debug UI build shall use the rules for debug builds in clause 14.9.2.

NOTE: With a debuggable package, every user of `adb` can change the files of the UI.

## Annex A (normative): Values defined per target

### A.1 General

A port to a target shall define every value of Table A.2-1 and meet the conditions in that table. The last column is empty for the port to fill in.

### A.2 Table of values

**Table A.2-1: Values defined per target**

| No. | Item | Condition | Clause | Value |
|---|---|---|---|---|
| 1 | transport of the link and, for a UART, its baud rate | capacity, round trip time < 200 ms | 11.6, 9.3 | |
| 2 | shared-memory transport only: method to pass a frame | frame consists of header and payload | 10.1 | |
| 3 | `boardId` | unique among all targets, not 0 | 14.1 | |
| 4 | statement whether the UI side can switch the supply of the RT, and the resulting interruption of RF | should not be possible | 4.2.1 | |
| 5 | confirm chord, key combination that skips the startup checks, key combination that starts the loader | keys read by the RT; at least two keys each; none contains all keys of another one; confirm chord without trim keys; or statement that the RT cannot read keys | 5.3 | |
| 6 | RF pins of the board, their order, and the normal level of each BOOT strap | restored ≤ 1 ms after a reset; not on a target according to clause 13.7 | 13.1, 8.7 | |
| 7 | position of the no-init block, proof that it keeps its content | 10 KB; system, watchdog and NRST reset | 8.6 | |
| 8 | erase unit of the flash, resulting slot sizes | each slot has its own erase units | 8.1 | |
| 9 | program unit of the flash, resulting offsets in the image header | own unit for `superseded`, `crc32` and `magic` | 8.1, 14.1 | |
| 10 | endurance of the flash, resulting write interval | ≥ 10 000 cycles; 15 min from 100 000 cycles, otherwise 1 h | 8.1, 8.4 | |
| 11 | proof that erase and program operations stall neither the execution of code nor interrupts | measured; interrupts masked or scheduler suspended for at most 100 µs at a time | 8.5 | |
| 12 | erase and program times of the flash | both slots ≤ 340 ms with P = 40 ms; page erase in the loader ≤ 200 ms | 13.4, 14.4 | |
| 13 | watchdog reload value | real period ≥ 250 ms and < 800 ms over the clock tolerance | 11.3 | |
| 14 | `APP_START`, `APP_END`, offset of the image header | fixed offset after the vector table | 14.1 | |
| 15 | mechanism of the write protection of the bootloader | also protects the protection settings | 14.8 | |
| 16 | availability of USB DFU | - | 14.2 | |
| 17 | detection of USB VBUS by the RT | `usbPower` = 0 if not available | 10.10.4 | |
| 18 | connection of the vibrator (RT or UI) | - | 6.4 | |
| 19 | passthrough ports and list of baud rates | one maximum payload ≤ 300 ms at the lowest baud rate | 10.7 | |
| 20 | connection of the module bridge and its data rate | separate pair of UARTs | 15.2, Annex D | |
| 21 | supported module types; internal and external module with a common port | `MUTUALLY_EXCLUSIVE_MODULES` in both roles | 7.7 | |
| 22 | numbers of pots, trims, switches, flex switches and function switches | not more than the layout profile; the same number of flex switches in both roles | 7.6.3 | |
| 23 | hardware, tone sequences and LED sequences of the patterns | P12 and P13 also in the loader; or statement that the RT has neither a buzzer nor an LED | 17.4 | |
| 24 | power path of the radio; time for which the RT keeps its supply after the UI host announces its shutdown | until `CMD_RESULT` has arrived | 18.3 | |
| 25 | mechanism that restricts the access to the link device, or the lower level of protection | only the UI process | 18.4 | |
| 26 | Android host: storage location of the virtual SD card, method of the user to exchange files | statement whether other applications or a connected computer can change the files | 18.5 | |
| 27 | first installation, and return to the original firmware of the manufacturer | - | 14.9.4 | |
| 28 | times until RF is available again on the fast path and on the cold path | first channel frame ≤ 100 ms on the fast path; exceptions: item 13 of Annex C | 4.2.2 | |
| 29 | share of the RT processor time for link and module bridge | measured; design value ≤ 4 % | Annex D | |
| 30 | start of the RT application: bootloader according to clause 13.1, or boot loader of the manufacturer | in the second case, clause 13.7 applies | 13.1, 13.7 | |
| 31 | statement whether the RT has a USB joystick | the same in both roles | 17.5, 4.4 | |

### A.3 Names in the source code

Table A.3-1 lists, for information, the names that connect a target with the protocol implementation in the EdgeTX source code [i.2]. The files `rtif_rt.h` and `rtif_rt_store.h` in `radio/src/rtif/rt/` and the file `radio/src/rtif/ui/rtif_ui_port.h` describe the functions, and `radio/src/hal/usb_driver.h` describes those of the USB joystick.

**Table A.3-1: Names in the source code**

| Name | Side | Content | No. in Table A.2-1 |
|---|---|---|---|
| `RTIF_BOARD_ID` | RT and UI | `boardId` | 3 |
| `RTIF_LINK_BAUDRATE` | RT and UI | baud rate of the link | 1 |
| `RTIF_CONFIRM_KEYS`, `RTIF_SKIP_KEYS` | RT | key combinations as masks of `readKeys()` | 5 |
| `rtifLinkPort` | RT | serial port of the link | 1 |
| `boardLinkSeed()` | RT | value that differs between radios and between starts (clause 9.4) | - |
| `boardPattern()` | RT | plays a pattern of clause 17.4 once and returns at once | 23 |
| `rtSetRfPins()` | RT | function of the protocol implementation; the target calls it with the states of the RF pins whenever it switches one of them (clause 8.7) | 6 |
| `rtResetCause()` | RT, only for clause 13.7 | reset cause of this start; otherwise the protocol implementation takes it from `RtNoInitBoot` | 30 |
| `RTIF_STORE_ADDR`, `RTIF_STORE_ERASE_UNIT`, `RTIF_STORE_PROG_UNIT`, `RTIF_STORE_INTERVAL_S` | RT | address, erase unit and program unit of the flash slots, write interval | 8 to 10 |
| section `.rtif_noinit` | RT | no-init block | 7 |
| `RTIF_PASSTHRU_BAUDS` | RT, optional | baud rates of the passthrough ports | 19 |
| `RTIF_MODULE_BRIDGE`, `boardModuleBridge()`, `boardModuleBridgeBytes()` | RT, optional | module bridge | 20 |
| `RT_USB_JOYSTICK` | RT and UI, optional | the RT has a USB joystick | 31 |
| `usbJoystickStart()`, `usbJoystickSetup()`, `usbJoystickPoll()`, `usbJoystickUpdate()` | RT, only with `RT_USB_JOYSTICK` | driver of the USB joystick: start, setup, new connection, report | 31 |
| `rtPortOpen()`, `rtPortClose()`, `rtPortRead()`, `rtPortWrite()`, `rtPortTxIdle()` | UI | link device of the host | 1 |

## Annex B (normative): Conformance tests

### B.1 General

An implementation that conforms to the present document shall meet the pass criteria of this annex. The tests do not replace the other requirements of the present document.

The tables of clauses B.2 to B.11 specify the tests. The column "Env." states where the test is executed: H: on a host computer with simulated hardware; T: on the target.

Letters in the column "Case" identify variants of a test. The same letter in the column "Pass criterion" identifies the criterion for that variant. A criterion without a letter applies to all variants.

The limit for the detection of UI loss, counted from the moment at which the UI is stopped or blocked, is `T_UI_ALIVE` plus one heartbeat interval plus one housekeeping period, which is 360 ms.

On a target according to clause 13.7, the tests that need the bootloader of clause 13.1 or its loader change as follows:

- R13 a), F12 b), K8 as far as it concerns the update, U11 a), U12 and U14 to U20 do not apply.
- R3 a) is executed without the restored pins, and K16 without the decoder of the loader.
- In R11 and R12, a start with NO_MODEL and NO_RADIO and with RF off replaces the loader.
- In U13, only the detection of the difference and the refusal of normal commands apply. In U24 d), only the change of `uiState` applies.
- R17 applies in addition.

### B.2 Equivalence with an unsplit radio

The reference is an EdgeTX simulator of an unsplit radio with the layout profile of clause 7.6.3 (build option `SPLIT_PROFILE`, only with `SPLIT_ROLE` = `NONE`). The set of models shall contain the models of the EdgeTX unit tests, 20 generated models with a high load, a model with GVar values outside their minimum and maximum and with codes that link to another flight mode, a model with an empty mixer source between two mixer lines, a model with sources in the minimum, maximum and offset of outputs and with a global variable in a calculated sensor, and models with GPS, cell and text sensors.

**Table B.2-1: Equivalence**

| Test | Case | Pass criterion |
|---|---|---|
| E1 | Models without Lua and without sources that depend on telemetry, compared at every mixer tick | `channelOutputs`, logical switches and timers are identical bit by bit |
| E2 | Models with Lua | outputs are equal after at most 2 Lua cycles |
| E3 | Audio events | same content; same order within the audio events and within the play requests (item 28 of Annex C) |
| E4 | Edits with RF on | no missed channel frame, except for module initialisations that an unsplit radio performs for the same edit |
| E5 | Model switch | interruption of RF at most 100 ms longer than on an unsplit radio; timers, logical switches and telemetry as after a model load on an unsplit radio |

### B.3 UI loss, watchdog and Lua

**Table B.3-1: Tests of UI loss, watchdog and Lua**

| Test | Case | Pass criterion | Env. |
|---|---|---|---|
| L1 | UI process killed 1000 times at random; UI application restarted | no missed mixer deadline; outputs without Lua are identical bit by bit; `SWSRC_UI_LINK` off ≤ 360 ms; timers and telemetry of the RT are not reset | H, T |
| L2 | UI main loop blocked for 2 s while the transport thread runs and a Lua mixer script is active | `SWSRC_UI_LINK` stays on; no automatic revert; no link reset; Lua outputs keep their values | H |
| L3 | UI main loop blocked for 10 s while the transport thread runs, bind mode active, Lua mixer script active, telemetry lost; the loop then resumes for 200 ms and hangs again | UI loss ≤ `T_UI_LOOP` + 60 ms: bind mode ended, `SWSRC_UI_LINK` off, P14 for the rest of the 10 s; Lua outputs use their fallback ≤ `T_UI_LOOP` + `T_LUAMIX_OUT` + 60 ms; `SWSRC_UI_LINK` on ≤ `T_UI_LINK_ON` + 60 ms after the loop resumes; the 200 ms do not end UI loss; the Lua outputs return in them and use their fallback again ≤ `T_UI_LOOP` + `T_LUAMIX_OUT` + 60 ms after the second hang begins | H |
| L4 | Bind mode, telemetry lost:<br>a) UI restarts without a gap in the heartbeats (new `bootId`), main loop blocked while `uiState` = starting<br>b) with the same `bootId`, `uiState` changes from running to starting and the main loop blocks | a) UI loss at the `HELLO`, until `T_UI_LINK_ON` after `uiState` = running<br>b) UI loss ≤ `T_UI_LOOP` + 60 ms | H |
| L5 | On the target: model switch, Lua tool open, SD manager in use; screen off for 10 min, application in the background, forced power-saving mode of the host | `SWSRC_UI_LINK` stays on; longest gap of `uiLoopCounter` < 300 ms; announcements of timers and telemetry are played | T |
| L6 | Link task blocked for 2 s with bind mode and a confirmation active | both reverted ≤ 360 ms; no watchdog reset | H |
| L7 | Timer task or housekeeping blocked:<br>a) 1 s while the mixer runs<br>b) 150 ms while pulses are off | a) watchdog reset within 200 ms + the real watchdog period, then fast path<br>b) no reset | H, T |
| L8 | 10 % frame loss for 1 h | at most 1 wrong switch-off of `SWSRC_UI_LINK` and at most 1 wrong Lua fallback | H |
| L9 | a) every second `HELLO` lost<br>b) random loss of 50 % of the `HELLO` messages in each direction<br>c) one side forced into a link reset | a) link UP ≤ 2 s<br>b) link always UP in the end<br>c) both sides UP ≤ 1 s with restarted sequence numbers; no reliable frame that was queued after both sides are UP is lost, unless a further reset occurs | H |
| L10 | Random loss, restarts of either side, either task blocked for up to 2.5 s, so that old `HELLO` messages are read after a reset | no reliable frame is acknowledged without being executed; none is executed twice | H |
| L11 | a) Lua source on the RT<br>b) output with the fallback `VALUE` stops<br>c) output returns<br>d) Lua reload on the UI that takes 600 ms<br>e) Lua source in the throttle chain<br>f) switch to a model whose script is missing<br>g) switch from a model with a script to another one with a script in the same slot, checklist open<br>h) script with an error, then the UI is lost<br>i) reload of Lua in which a script never ends<br>j) Lua output with `HOLD` in the throttle chain, power-on and model switch, each with: UI absent, checklist open, script file missing, script with an error, script that never ends, Lua disabled before the script has run, empty script slot; during the hold `VALUE` selected, script deleted, mixer line removed; then the script runs<br>k) reset of the RT on the fast path with the model of j) and RF on, UI present and UI absent | a) value of `LUAMIX_OUT`<br>b) `VALUE` after `T_LUAMIX_OUT`<br>c) gradual transition, completed in 250 ms<br>d) fallback as for a timeout<br>e) warning in the editor<br>f) 0<br>g) no value of the previous model<br>h) the mixer lines of the script stay off<br>i) `VALUE`, or 0 with `HOLD`, at most 1.5 s after the start of the reload<br>j) RF off with the reason on the UI, P1 once; the key combination starts RF, a command and a change of the model do not; when the script runs, RF starts, and the first channel frame contains its value<br>k) RF continues; until the next `LUAMIX_OUT`, the output keeps the last value; with `VALUE`, it has the configured value | H |
| L12 | a) UI killed<br>b) RT started without a UI<br>c) different builds, UI present<br>d) direction from the RT to the UI interrupted, heartbeats still arrive, RT has reset the link<br>each followed by RSSI low, telemetry lost, battery low, timer elapsed | a) to d) P14 with the alarm timing of an unsplit radio | H, T |
| L13 | Special function "Reset flight" with the UI absent and the trainer active | timers and telemetry are reset as on an unsplit radio, in housekeeping; mixer outputs are not affected | H |
| L14 | a) range check mode while the UI runs and sends no command<br>b) calibration started<br>c) calibration running, only a pot moved, then a slot write and an interruption of the supply; the same with a trim change and a watchdog reset<br>d) type of a pot changed during `MOVE_STICKS`, then `STORE`; the same, then an abort<br>e) `STORE` after the abort at 120 s | a) NORMAL at 60 s<br>b) calibration aborted 120 s after the last accepted step and on UI loss; previous calibration active; no patch of the radio image<br>c) previous calibration active<br>d) after `STORE` the new calibration, after the abort the previous one; in both cases the new type of the pot on RT and UI<br>e) PRECONDITION; page back at its first step with a notice; previous calibration active | H |
| L15 | Continuous messages at the full rate of the link, for each message type | jitter of the mixer and period of the timer task within ± 1 %, except commands that interrupt RF or stop the mixer on an unsplit radio as well (`CMD_RESTART_MODULE`, `CMD_TRIM_OP`); no watchdog reset. With `CMD_FLIGHT_RESET` (clause 6.6.6), `CMD_FAILSAFE_CAPTURE` and `TUN_TELEM_TX` (clause 10.12), frames with channels may be missing, as on an unsplit radio | H, T |

### B.4 Reset, start paths and boot guard

**Table B.4-1: Tests of reset, start paths and boot guard**

| Test | Case | Pass criterion | Env. |
|---|---|---|---|
| R1 | Watchdog, fault, software and NRST reset with RF on, also with a Multi module | RF pins restored ≤ 1 ms and internal module does not reboot (no start message on its UART), both except on a target according to clause 13.7; first channel frame ≤ 100 ms (except item 13 of Annex C); trims and timers continue (loss of timer value ≤ 1 s); image equals the last commit; states of function switches kept; persistent sensor values not 0 | H, T |
| R2 | RT drives a CRSF module (targets with such a module); Lua tool of the module | channel frames after the device information; request and answer of the tool work | T |
| R3 | a) cold path after the bootloader has restored the pins: wrong image CRC, changed `buildId`, reset during a startup hold<br>b) interruption of the supply ≤ 1 s with RF on | module without supply until the checks pass | H, T |
| R4 | a) watchdog reset during module boot mode or passthrough<br>b) UI killed during module boot mode<br>c) link task blocked while the bridge is open<br>d) cold path, commit with the model-switch sequence before the 200 ms have ended | a) cold path; supply of the module off ≥ 200 ms; module runs in its normal mode after the checks<br>b) supply of the module switched off and on, module runs in its normal mode, pulses on again<br>c) bridge closed ≤ 360 ms<br>d) supply of the module off ≥ 200 ms before the pulses start | H, T |
| R5 | Model that uses a curve other than the first on a channel: a) watchdog reset with RF on, b) cold load, c) UI absent | channel outputs equal to those before the reset | H |
| R6 | a) model switch from a trainer on the port of the external module to an RF module in the module bay<br>b) both models with an external module<br>c) models with curves of different lengths | a), b) module runs after the switch; supply of the module bay off ≥ 200 ms<br>c) outputs equal to those after a cold load of the new model | H, T |
| R7 | Reset 10 ms and 1 s after `copyTrimsToOffset` | offsets and trims are consistent | H |
| R8 | Reset during the duration of a PUSH_CUST_SWITCH | switch released, or started again while the special function is active; never held for the time of the previous run | H |
| R9 | a) reset other than a power-on with a damaged no-init block (random content; valid `hdrCrc` with a damaged image; damaged `rt[]`)<br>b) reset between the storage of the image and of the `rt[]` entry<br>c) reset during a model switch | cold path, no crash; the newest valid slot is loaded (previous model, or no model if `superseded`); checks run before RF; every start has a new `bootId` | H |
| R10 | Throttle not in its warning position for 10 min after a power-on | no reset; `bootAttempts` is 0; RF starts when the throttle is released | H, T |
| R11 | a) fault in `rtModelActivate()`, hang during the clock setup<br>b) interruption of the supply, then an image that crashes at its start | watchdog or fault reset is counted by the boot guard; every start sees only its own reset cause; the boot guard reaches the loader | T |
| R12 | a) crash caused by the image in flash (RF off)<br>b) repeated crashes with RF on | a) NO_MODEL and NO_RADIO with the link in operation at attempt 3; loader at attempt 5 only if the crashes continue<br>b) RF at attempts 3 to 5, NO_MODEL and NO_RADIO at attempt 6, loader at attempt 7; ends at an interruption of the supply | T |
| R13 | a) loader entered with a valid no-init block and valid `rfPins`, then a reset without power-on<br>b) start with `ignoreNvm`, then a reset | a) `magic` and `rfPins` cleared, RF pins off in the loader; cold path after the reset<br>b) cold path | T |
| R14 | UI absent: a) startup hold, b) NO_RADIO, NO_MODEL, not calibrated | a) P1 to P3<br>b) P5 to P7 | H |
| R15 | a) `CMD_STARTUP_ACK` for the throttle<br>b) `CMD_STARTUP_ACK` for the switches<br>c) only an alert for information<br>d) not calibrated, throttle not in its warning position, calibration completed<br>e) throttle hold, calibration started, throttle moved through its warning position | a) hold kept<br>b) hold released, pulses start<br>c) no hold, RF after the minimum time without supply<br>d) throttle hold, RF off until the throttle is in its warning position<br>e) RF off until the calibration has ended, then a new evaluation | H |
| R16 | Reboot of a UI side that switches the supply of the RT | cold path; the UI pushes the images; interruption of RF as documented for the target | T |
| R17 | Targets according to clause 13.7, start with a valid no-init block:<br>a) watchdog flag, `bootAttempts` = 2, `rfPins` = 0<br>b) watchdog flag, `bootAttempts` = 5, `rfPins` not 0<br>c) no reset flag, `bootAttempts` = 1 | a), b) NO_MODEL and NO_RADIO, RF off, link in operation; b) `rfPins` = 0<br>c) cold path, `bootAttempts` = 2 after the start | H, T |

### B.5 Flash of the RT

**Table B.5-1: Tests of the flash of the RT**

| Test | Case | Pass criterion | Env. |
|---|---|---|---|
| F1 | RT with NO_RADIO and NO_MODEL, also after an RT update: push of both images, interruption of the supply after the write | one write of both slots 2 s after the push of the model image; both load after the interruption | H |
| F2 | a) same-model commit, then interruption of the supply<br>b) same-model commit, then watchdog reset<br>c) model switch, then watchdog reset before its write | a) no slot write; the cold load uses the slot of the last model switch until the UI pushes<br>b) fast path with the committed image<br>c) fast path with the new model, which is then written to its slot | H, T |
| F3 | a) switch from model A to B, interruption of the supply before the write<br>b) switches from A to B to A inside the write interval, interruption of the supply | a) NO_MODEL (slot of A is `superseded`), RF off until the push<br>b) NO_MODEL until the write is complete, afterwards A | H |
| F4 | a) model switch every 10 s with owned writes of a GVar every 300 ms, for 24 h<br>b) only configuration and owned changes, for 24 h<br>c) 100 resets with fast path, each followed by a model switch | a) at most 2 slot erases per interval and image kind; owned writes never abort a write; an image kind whose write was ended twice by a switch is written at the end of the next interval<br>b) no slot write<br>c) the interval continues across the resets | H |
| F5 | a) commit for the same model during a slot write<br>b) configuration changed from A to B to A during one write<br>c) commit or patch for the other image kind during a write<br>d) patch by sensor discovery during the write after a model switch<br>e) model switch during a slot write, then interruption of the supply after the start of the pulses | a), b) write completes; slot has the images from the start of the write<br>c) write completes<br>d) write completes without a repetition; the patch is in the no-init block directly afterwards<br>e) NO_MODEL or the new model, never an older one | H |
| F6 | a) bit in the image area that cannot be programmed; erase error<br>b) damaged slot header (`len`, `magic`, `crc32`)<br>c) erase that does not end, during a slot write and during a model switch; then a watchdog reset<br>d) 250 ms and 500 ms per erase unit, switch from model A to B, after the write a switch to C, then interruption of the supply before the next write | a) header not programmed, older slot loads, `flashErr` set, notice on the UI<br>b) slot ignored, other slot or NO_MODEL<br>c) `flashErr` set; after the model switch, RF starts with the new model; fast path with the new model; no further operation on the flash before the reset<br>d) `flashErr` not set; NO_MODEL, never A or B | H |
| F7 | Cold load of a slot that is older than the YAML files of the UI, then connection of the UI:<br>a) throttle reversed, radio calibrated again<br>b) images equal | a) pulses stop, startup checks with the configuration of the UI, RF after they pass, no slot write<br>b) plain swap, no interruption of RF | H |
| F8 | `flashLoaded`:<br>a) commit after a reset with fast path, with the bit cleared<br>b) cold load, then watchdog reset before the connection<br>c) first push, not a model switch, ends with STALE, INVALID or a timeout<br>d) model switch | a) timers unchanged<br>b) bit restored and reported in `STATE_SUMMARY` and `ST_TIMERS`<br>c) bit stays set, RF on again, the next push restores the values<br>d) bit of the model image cleared, bit of the radio image unchanged | H |
| F9 | Persistent timer and `POTS_WARN_AUTO`:<br>a) announced shutdown, power-on, connection<br>b) pots moved since the write<br>c) entry with `rtNewer` applied, or patch sent again, before the push | a) timer continues from the YAML file after one push; no hold because of the pots<br>b) P3 until the push<br>c) timer continues from the YAML file | H |
| F10 | Function switch with `FS_START_PREVIOUS` changed, then an interruption of the supply | state of the slot until the connection, then the state of the YAML file | H |
| F11 | `CMD_REBOOT{normal}` with a PPM period of 40 ms during a write after a model switch, with commits every 100 ms, `CMD_TRIM_OP` and GVar writes; also with a flash error; also with withheld acknowledgements | after `CMD_RESULT{OK}` no command is applied and no write starts; the running write completes; reset ≤ 1 s after `CMD_RESULT{OK}`; open commands of the UI end with `nil` | H |
| F12 | UI killed, trims changed with the trim keys, connection, trims changed in the GUI, then:<br>a) `CMD_REBOOT{normal}`<br>b) `CMD_REBOOT{loader}` with the UI absent for 60 s | no slot write; the RT uses the slot of the last model switch until the connection (b: after the return to the application); the trims then change to the values of the YAML file | H, T |

### B.6 Owned fields

**Table B.6-1: Tests of the owned fields**

| Test | Case | Pass criterion | Env. |
|---|---|---|---|
| O1 | a) push of model B while A is active<br>b) switch to a copy of the model with different trims<br>c) model file renamed | a), b) owned values of the pushed model<br>c) push sent, `modelId` follows, exchange of owned values continues | H |
| O2 | a) trim mode and GVar link code edited with RF on<br>b) only an owned value edited (trim in the GUI, Lua `setGlobalVariable`) | a) edits are kept<br>b) value reaches the RT with the next comparison | H |
| O3 | Successive owned writes before the report of the first one: Lua writes 1, then 2; GUI steps across 3 comparisons; report delayed by 2 repetitions; trim changed by +1 and back to 0 | one write per field in flight; RT, UI and YAML file have the last value; no additional push | H |
| O4 | a) GVar that an ADJUST_GVAR function holds, set by GUI or Lua<br>b) trim of the GUI set back with the trim keys within 100 ms | the report carries the value of the RT; UI and YAML file follow; no later `OWNED_WRITE` | H |
| O5 | a) trim set to 0 in the GUI (report received), changed by +1 and back to 0 with the trim keys, UI killed and started again<br>b) UI killed, ADJUST_GVAR moves a GVar away from its YAML value and back, UI started again | a) trim is 0 on RT, UI and in the YAML file<br>b) this GVar follows the RT (`rtNewer`)<br>other values follow the YAML file; no later `OWNED_WRITE` | H |
| O6 | UI killed, owned values changed, interruption of the supply, connection | the RT uses the values of the slot; then the owned fields change to the YAML file | H |
| O7 | Interruption of the supply and cold load, then:<br>a) patch of sensor discovery in the no-init block, watchdog reset before the connection<br>b) owned values edited, including failsafe<br>c) change by ADJUST_GVAR before the connection<br>d) link reset during the `OWNED_WRITE` messages at the connection | a) `rtNewer` cleared and `flashLoaded` restored<br>b) failsafe and trims change to the YAML file<br>c) this GVar follows the RT<br>d) fields that were not sent still change after the reset<br>persistent timers follow the next push | H |
| O8 | Clearing of `rtNewer`: acknowledgement withheld or reordered across reports X, Y, X; change not reported; report queued without a sequence number; acknowledgement for the old model after a switch; UI restarted before the dump; b2 that moves back; link reset | the dump has `rtNewer` set in every variant; trim follows the RT; `rtNewer` is cleared after an acknowledged report and a heartbeat at least 2 above the baseline | H |
| O9 | Baseline: heartbeat before and after the frame that carries the acknowledgement; acknowledgement in b2 of a heartbeat frame; UI main loop blocked for 10 s before it empties the queue, then restart | the baseline is the first heartbeat after the frame that carries the acknowledgement; `rtNewer` stays set; values follow the RT and are saved | H |
| O10 | a) `OWNED_WRITE` with an entry out of bounds (`lsState` = 2, failsafe = 32768, unknown index) and a valid trim<br>b) UI stopped while the RT continues to run; one trim in the YAML file of the active model gets the mode 20; UI started, then this trim corrected in the GUI | a) complete write dropped and acknowledged, no reply, drop counted, link UP; field no longer in flight after 1 s<br>b) no `OWNED_WRITE` with this value and no push, "Radio part rejected `<field>`" shown until the correction, corrected trim reaches the RT | H |
| O11 | a) `v1` or `andsw` of a logical switch edited while its sticky state changes<br>b) `start` of a function switch edited while its `state` changes<br>c) trim changed between validation and swap<br>d) configuration edited during a PUSH_CUST_SWITCH | a), b) edit kept; owned value or runtime scratch follows the RT<br>c) trim kept<br>d) switch does not change | H |
| O12 | a) GVar outside its minimum and maximum (YAML file or Lua)<br>b) ADJUST_GVAR with a moving pot for 10 min | a) accepted as on an unsplit radio<br>b) no push | H |
| O13 | a) trim moved and sensor discovered on model A during a switch to B<br>b) connection to an RT with NO_MODEL, with equal and with different builds<br>c) switch from model A to B; a function switch with `FS_START_PREVIOUS` is on in A and off in B; persistent timers with different values<br>d) persistent timer runs, link lost, model switched<br>e) push of model B ends with `CRC`, trim moved, model A selected again; the same with a link reset before the dump<br>f) model B rejected with `INVALID`, model A selected again | a) B unchanged<br>b) equal builds: no dump request; different builds: one empty dump, then the update continues; in both cases no value applied, YAML file unchanged<br>c) state and timers of the YAML file of B on RT and UI, YAML file unchanged<br>d) the file of the first model contains the last mirrored value<br>e) RT, UI and the file of A have the moved trim<br>f) RT and UI have the values of the file of A | H |

### B.7 Commit, patches and sensors

**Table B.7-1: Tests of commit, patches and sensors**

| Test | Case | Pass criterion | Env. |
|---|---|---|---|
| C1 | a) RT withholds `SYNC_ACK`, then an edit in the GUI<br>b) late acknowledgement after the `SYNC_BEGIN` of the repetition<br>c) `SYNC_BEGIN` or `OWNED_DUMP_REQ` above the rate limits<br>d) dump request repeated, or link reset, during a dump<br>e) dumps that the UI drops; model loaded between the request and the dump, or during the dump | a) 3 repetitions 2 s apart, notice, removed by the OK for the edit<br>b) late acknowledgement ignored<br>c) repetitions are answered<br>d) running dump completes; after a new connection a complete dump arrives<br>e) repetition ends after the first complete dump; a complete dump of the current model arrives after its push or after the return to it | H |
| C2 | a) `SYNC_BEGIN` and data without `SYNC_COMMIT`<br>b) push with a rejected field<br>c) `SYNC_BEGIN` with a wrong `crc32`<br>d) `SYNC_BEGIN` with a wrong `len` during a transaction<br>e) RF on, switch to a model with a rejected field, also with an owned value outside Table 7.2.2-1; then a reset of the RT, an interruption of the supply and a restart of the UI; then the previous model selected with the throttle raised | a) dropped after 1 s, image and slots unchanged<br>b) RT unchanged, one push, notice until a corrected push is accepted or the change is taken back<br>c) CRC, RT unchanged, notice, no repetition<br>d) dropped and acknowledged, older transaction completes<br>e) RF off, NO_MODEL, one push for each connection, "Radio part rejected `<field>`" and "Radio part has no model"; RF stays off after each of the three events; the previous model is accepted, and RF starts when the throttle is released | H |
| C3 | a) patch during a commit, also between validation and swap<br>b) change recorded but not sent<br>c) list collapsed to one extent, with a commit after the first frame<br>d) last frame during a push, applied or dropped because of the old model<br>e) first patch after a start of the RT, push answered with `STALE`, reset of the RT before the patch arrives | a) to d) STALE, snapshot completes, no patch is lost, the repetition gets OK; a model switch completes<br>e) after the connection the push gets OK without a further patch | H |
| C4 | a) link reset during a snapshot<br>b) model switch during a snapshot with an `EV_SENSOR_CREATED` that was not sent<br>c) patch of the model not sent, then a switch | a) one complete snapshot, then `STATE_SUMMARY`; no frame of the old session<br>b) frames of the old model dropped, no label changed<br>c) one frame with `len` = 0, no write of a YAML file, no push<br>no endless repetition of STALE | H |
| C5 | a) 18 sensors discovered at once with edits of a GVar and a mixer line pending<br>b) more than 16 separate patches with different trims and `lsState` and a mixer edit that is not pushed | a) one extent, edits kept<br>b) trim and `lsState` unchanged, mixer edit reverted (item 19 of Annex C) | H |
| C6 | a) patch that writes the bytes of the pushed image again directly after a swap, with its frame before `SYNC_ACK{OK}`<br>b) model patch with an unchanged radio image<br>c) edit of the radio settings and calibration patch | a) second push, extent deleted<br>b) no push of the radio image<br>c) radio image pushed, extent deleted | H |
| C7 | a) calibration patch, then a model push acknowledged, UI killed<br>b) acknowledgements withheld for 10 s during calibration and sensor discovery, UI killed before it saves | a) calibration kept<br>b) after the recovery no endless repetition of STALE; calibration and sensors reach the YAML files | H |
| C8 | a) sensor discovered while the UI is absent, two connections, label changed<br>b) reset of the RT before the connection<br>c) `CMD_REBOOT{normal}` of the RT after a patch<br>d) patch of the old model after a switch | a) extents deleted after the first connection, no second `EV_SENSOR_CREATED`, label kept<br>b) sensors lost, discovery off<br>c), d) no endless repetition of STALE, pushes get OK | H |
| C9 | a) push before the UI has named a new slot<br>b) identifier of a custom sensor edited<br>c) storage flush that changes only `persistentValue`<br>d) unit edited while telemetry streams | a) sensor kept<br>b) item cleared<br>c) item not cleared<br>d) no value misinterpreted | H |
| C10 | a) Lua script that calls `setTelemetryValue` every 50 ms for each of 10 new sensors<br>b) `CMD_TELEM_VALUE` for a calculated sensor, with a different identifier, or for the slot of the RSSI sensor with its identifiers<br>c) `CMD_TELEM_VALUE` with `prec` = 5 and 255, `unit` = `UNIT_TEXT` + 1, 9 cells, or `idx` = 99<br>d) Lua `setTelemetryValue` with the precision 5, 256 and −1, and with 9 cells | a) PRECONDITION until the slot arrives, then values shown; push of the slots ends with OK ≤ 1 s after the call that creates the last slot<br>b) PRECONDITION and value of the slot unchanged in the first two cases, OK in the third; streaming, RSSI and alarms unchanged in all cases<br>c) dropped and acknowledged, no reply, drop counted, sensor unchanged, no memory error<br>d) `false`, no slot, no message | H |
| C11 | a) sensor discovery on, table full<br>b) bind dialog while `ST_SLOW` still reports NORMAL | a) UI shows discovery off after the RT has switched it off<br>b) dialog does not close early | H |
| C12 | Failsafe edited; model switched | failsafe sent to the module at once | H |
| C13 | Two module types that exclude each other:<br>a) with `MUTUALLY_EXCLUSIVE_MODULES`<br>b) without it<br>c) UI of a target with this macro enables the external module | a) accepted, both modules off<br>b) accepted<br>c) blocked in the GUI as on an unsplit radio, no notice of a rejection | H, T |
| C14 | a) another model selected, no edit<br>b) time for a comparison while the UI loads a model<br>c) model with a checklist selected<br>d) another model selected and the first one selected again before `SYNC_ACK`<br>e) first model selected again between `SYNC_BEGIN` and `SYNC_COMMIT`, then a timer set at once with Lua `model.setTimer` | a) one push of the model<br>b) push only after the load; the RT never gets a partly loaded model<br>c) the push gets OK while the checklist is still open<br>d) the first model is active on the RT, both files unchanged<br>e) the RT executes the command once, after it has activated the first model; the timer of the first model has this value; the file of the second model is unchanged | H |
| C15 | Configuration from an AFHDS3 module with `phyMode` = 5 | configuration of the driver and model unchanged, no patch, no memory error | H |
| C16 | a) model with a PPM, AFHDS2A, AFHDS3 or PXX2 module, start channel 25 and the maximum number of channels<br>b) then a patch from the RT | a) accepted<br>b) number of channels in the YAML file unchanged | H |
| C17 | Flex switch:<br>a) input assigned in the menu, pot moved to its three positions<br>b) assignment changed, then removed, without another edit<br>c) watchdog reset<br>d) UI started again | a) RT and UI have the position of an unsplit radio<br>b) one push of the radio image for each change; new input used, then position up<br>c) correct position in the first mixer tick<br>d) no push of the radio image | H |
| C18 | Function switch that is on (in k): off), one commit for each step:<br>a) type changed to `SWITCH_TOGGLE`<br>b) moved to a group with a switch that is on<br>c) moved out of its group while a switch without a group is on<br>d) type in the radio settings changed to `SWITCH_TOGGLE` while the model has its own type<br>e) type in the model changed to `SWITCH_GLOBAL`, type in the radio settings `SWITCH_TOGGLE`<br>f) last switch that is on moved out of a group that is always on; group without an active switch set to always on<br>g) two switches that are on moved to the same empty group<br>h) change of group 1 while group 2 is always on without an active switch<br>i) first differing commit of the model image after a cold start<br>j) switch that is on, in a group that is always on: type in the model changed to `SWITCH_GLOBAL`, then another switch moved out of this group<br>k) cold start with a radio image in the flash that is older than the settings of the UI: startup position of a switch changed from off to on, type in the model `SWITCH_GLOBAL`, model image equal; the same with NO_RADIO | a) to f) states as on an unsplit radio with the same steps; in a) the first mixer tick after the swap already has the new state<br>g) the switch with the lower index stays on, the other is off<br>h) group 2 unchanged<br>i) pushed states kept for `FS_START_PREVIOUS`<br>j) as on an unsplit radio with the same steps: no change after the first commit; after the second, the first remaining switch of the group is on<br>k) switch on before the pulses start | H |
| C19 | Targets whose RT has a USB joystick:<br>a) models with random settings of the joystick, in comparison with an unsplit radio<br>b) commits with values of the four fields that the menu does not offer, and with the settings that result in the longest descriptor<br>c) commit that changes no setting of the joystick; commit of the radio image<br>d) commit that changes the format of the reports; model switch to a model with another format<br>e) inversion of an axis changed<br>f) switch to a model image that is not valid<br>g) watchdog reset | a) descriptor and reports equal<br>b) accepted; the image on the RT equals the image of the UI; no memory error<br>c) no new setup<br>d) one setup, new connection; every report has the format of the descriptor that applies<br>e) one setup, no new connection; the next report has the inverted value<br>f) descriptor of a model with all settings 0<br>g) the first report already has the settings of the stored model | H |

### B.8 Link, requests and passthrough

**Table B.8-1: Tests of link, requests and passthrough**

| Test | Case | Pass criterion | Env. |
|---|---|---|---|
| K1 | a) frames that the RT sends on its own fill the window while requests arrive<br>b) reply queue full | a) requests executed and acknowledged on arrival, replies sent first, no link reset<br>b) request not acknowledged, executed when an entry is free | H |
| K2 | Class K request pending while a snapshot is sent; meanwhile:<br>a) a push or `OWNED_DUMP_REQ`<br>b) `CMD_CONFIRM_CANCEL` | a) each request answered, no link reset, result of the class K request after the key press<br>b) result CANCELLED | H |
| K3 | a) 4 requests open and a fifth<br>b) four `CMD_*` dropped<br>c) edits while a push is held<br>d) window blocked, then the timeout of a class K command<br>e) link reset with frames without a sequence number | a) fifth held until one ends; a link reset ends all five, and the UI does not send the fifth in the new session<br>b) each ends after 2 s<br>c) one push at a time, the last one has the last edit<br>d) cancel queued at once and accepted<br>e) no dropped frame executed in the new session | H |
| K4 | a) class K request pending, link reset, then the key press<br>b) UI timeout before `EV_CONFIRM_REQ`<br>c) part of a dump queued at a reset | a) no operation, no `CMD_RESULT`<br>b) cancel queued before the held requests<br>c) no old dump before the new `STATE_SUMMARY` | H |
| K5 | 99 sensor creations pending, link reset, UI main loop blocked for 2 s while they are sent | no link reset; all applied after the loop resumes | H |
| K6 | a) class K command without the confirm chord, with the chord held < 1 s, with the chord pressed before the request<br>b) second class K request while one is pending | a) refused or cancelled; pulses never stop; keys of the chord read as released<br>b) first request CANCELLED, second EBUSY | H |
| K7 | `TUN_TELEM_TX`: a) without a credit, b) frames every 10 ms for 1 s, and frames every 50 ms for 1 s, c) wrong CRC8, d) module neither CRSF nor Multi, e) one that waits up to 30 ms for the frame of the module, at each phase of `ST_SLOW` | a) dropped<br>b) every 10 ms: at most 26 frames reach the module, and with a module period of up to 20 ms, at most one frame with channels in a row is missing; every 50 ms: none is dropped<br>c) dropped<br>d) dropped and counted (Lua: `nil`)<br>e) `telemCredit` stays 1 | H |
| K8 | `CMD_TELEM{reset}` or `CMD_FLIGHT_RESET` during the confirmation of an update with a receiver connected | commands executed; update refused at the key press (PRECONDITION) | H |
| K9 | Passthrough from the UI at the lowest baud rate:<br>a) closed directly after the last data<br>b) `CMD_*`, cancel of a class K request, and push during a long transfer<br>c) port stops before or after the close, or with a full buffer and two frames waiting<br>d) data after a close or an idle close<br>e) port opened directly after a close<br>f) second `PASSTHRU_OPEN` while a port is open | a) no byte lost, no link reset, close acknowledged on arrival and executed after the last byte; no pulses on this UART while the port is open, pulses on again after the close<br>b) other requests answered in time<br>c) stuck port closes 300 ms to 310 ms after the start of the last block, waiting frames acknowledged and dropped<br>d) data acknowledged and dropped<br>e) OK only after the close is complete<br>f) EBUSY | T |
| K10 | Passthrough to the UI with a full window while the UI sends `CMD_*` | each command answered; data complete | T |
| K11 | Push with a model switch, push that changes the protocol, or `CMD_RESTART_MODULE` while a passthrough port or module boot mode is open | closed before the module is initialised or `pulsesStart` | H, T |
| K12 | During a throttle hold:<br>a) `CMD_RESTART_MODULE`, `CMD_TRIM_OP`, `CMD_FAILSAFE_CAPTURE`<br>b) module boot mode closed by UI loss<br>c) passthrough port open, then the throttle hold ends | a) PRECONDITION, RF stays off, stored failsafe unchanged<br>b) RF and supply of the module stay off<br>c) no pulses on this module until the port closes, then pulses on | H |
| K13 | a) model switch directly after `CMD_RESTART_MODULE`<br>b) model switch with an open passthrough port | a) the switch completes and does not wait for a pending restart; the module runs with the new model<br>b) startup checks run before RF | H |
| K14 | Module bridge, passthrough port or module boot mode without activity for 60 s | closed; for the module boot mode also strap at its normal level and supply of the module switched off and on | T |
| K15 | `SYNC_DATA`, `FW_DATA` and `EV_CONFIG_PATCH` with an offset of len − n + 1, 0xFFFF and 0xFFFFFF00 | dropped, or BOUNDS; no write, no memory error | H |
| K16 | Random and invalid messages to the decoders of RT, UI and loader: wrong channel or direction, channel 3, duplicate, sequence number outside the window, gap, continuous messages with withheld acknowledgements, and the inputs of clause B.9 | no crash; duplicates and frames out of order not executed, b2 unchanged; no blocking (reset after 8 transmissions); link not UP because of an echo | H |
| K17 | Random images, including negative `srcRaw`, `CurveRef` and CFN parameters | rejected, or 1000 mixer ticks without an error | H |
| K18 | a) layout check compiled with the definitions of both roles<br>b) one layout definition changed so that an offset, a size or the value of a constant in the layout table changes, except a new value at the end of an enumeration (clause 7.6.2) | a) no error<br>b) build error | H |
| K19 | Multi module:<br>a) packets of every type<br>b) additional bytes: 1 to 8, 0 and 9, a lost acknowledgement, a module that reports a full buffer, a commit that changes the type or the protocol<br>c) byte for HoTT, then no more bytes, UI loss, link reset<br>d) scan after the cold path, a model load, a restart of the module, the fast path and during a hold<br>e) module that does not answer, stops in the middle or sends too much; model switch and change of the type before the first answer<br>f) link reset and new scan while the list is sent; BIND during the scan | a) the types of clause 15.4 arrive, the others do not; sensors still work<br>b) 1 to 8 bytes in one frame, not repeated; 0 and 9 bytes dropped; not sent while the buffer is full, dropped after 2 s; dropped by the commit<br>c) in every frame, gone after 300 ms<br>d) scan only after the first two<br>e) empty list, channels return; after the model switch a second scan; frames of the new type at once<br>f) complete list from the beginning; EBUSY | H |

### B.9 Inputs for the decoder tests

The decoder tests shall include at least the following inputs:

- offsets for which `offset + n` wraps around;
- a run of 4 KB without a 0x00 byte;
- a COBS code that points beyond the end of the frame;
- frames with a decoded length of 0 to 5 bytes;
- an echo of the own `HELLO`.

The tests shall reach a branch coverage of at least 90 % for the decoder and for the validator.

### B.10 UI host and update

**Table B.10-1: Tests of UI host and update**

| Test | Case | Pass criterion | Env. |
|---|---|---|---|
| U1 | a) only touch input, inactivity alarm set<br>b) play special function that repeats faster than its duration<br>c) statistics reset<br>d) special function for vibration | a) no inactivity alarm, `SWSRC_RADIO_ACTIVITY` as on an unsplit radio<br>b) played as often as on an unsplit radio<br>c) timers of the RT reset<br>d) vibration | H, T |
| U2 | `CMD_SET_MODULE_MODE` for a PXX2 module: receiver settings, registration, ACCESS bind | UNSUPPORTED, mode unchanged, channel frames continue | H |
| U3 | a) baud rate of the module changed with a restart<br>b) bind with changed telemetry or channel options<br>c) Crossfire receiver number, PPM, SBUS or DSM2 subtype, `serialPort` or `trainerTipOnly` changed | a), b) push acknowledged before the command, new values used<br>c) model identifier sent, module initialised, ports set up, trainer started again, each once | H |
| U4 | Multi bind that the module finishes, also with a status without the bind flag before the event | one `EV_MODULE`; the UI leaves the bind mode once | H |
| U5 | a) bind, then stop or model switch while its push is in progress<br>b) UI loss during a range check on an internal AFHDS2A module<br>c) failsafe capture and range check directly after the selection of a model | a) no bind on the RT<br>b) full RF power again<br>c) refused with a notice, no effect on the previous and on the new model | H |
| U6 | a) loss of the `ST_TELEM` frame with the last change of an item (end of the radio link, telemetry reset)<br>b) reset of the RT | the UI shows the state of the RT:<br>a) ≤ 2 s later<br>b) ≤ 2 s after the link is UP and a model is active | H |
| U7 | `EV_POPUP`: telemetry sensor table full; Multi module that supports failsafe without a failsafe setting | popup and sound of an unsplit radio, once per event | H |
| U8 | a) Lua `io.open("/../../x")`, `"/SCRIPTS/../../x"`, `dir` above the root<br>b) second application with storage permission | a) access stays inside the root of the SD card<br>b) no access to the SD card root of the UI, or access as the target states in Table A.2-1 | H, T |
| U9 | a) second application opens the link device<br>b) privileges of the UI process | a) refused, or the lower level of protection that the target documents<br>b) not root, no elevated privileges | T |
| U10 | a) `globalTimer` after a session, a restart of the UI and an announced shutdown<br>b) `CMD_RESET_GLOBAL_TIMER{SESSION}` lost at a link reset<br>c) its result lost | a) never added twice or subtracted, loss ≤ 1 s<br>b) not added, session continues<br>c) not added, session lost | H |
| U11 | Update: a) telemetry streams, battery low, throttle not in its warning position<br>b) CRSF module on (targets with such a module) without a receiver | a) PRECONDITION<br>b) `telemQuiet` is set after 2 s | H, T |
| U12 | a) update that leaves a `buildId` other than the bundled one<br>b) CANCELLED at the confirmation<br>c) debug build of the RT or UI | a) no second automatic attempt, manual update offered<br>b) offered at the next handshake<br>c) warning only | T |
| U13 | Update between two builds with a different message outside the frozen subset, in both directions | difference detected, normal commands refused, `CMD_REBOOT{loader}` after a key press, owned values kept | H, T |
| U14 | a) UI killed during the transfer<br>b) UI host restarted during the transfer, key press 10 s after `FW_BEGIN`<br>c) no key press<br>d) entry IMAGE_BAD, key press, then a link reset or a second `FW_BEGIN` during the transfer | a) update started again from offset 0 without a key press (UPDATE_CMD)<br>b) NEED_PRESS, then OK; no `FW_DATA` before; one key press after a power-on<br>c) nothing erased; a new attempt after 35 s gets NEED_PRESS<br>d) OK without a second key press, update completes | T |
| U15 | a) bundled image changed<br>b) file of the same name in the internal storage<br>c) bundled image for another board | a) stops before `FW_BEGIN`<br>b) image of the package used<br>c) refused | T |
| U16 | a) interruption of the supply during the erase, during programming and during the programming of the header page<br>b) verify error<br>c) image that crashes at its start<br>d) loader entered by the boot guard, then a correct image | a) loader with `imageValid` = 0, update started again from offset 0 after a key press<br>b) stop<br>c) boot guard starts the loader<br>d) application runs | T |
| U17 | a) image for another board (entry UPDATE_CMD)<br>b) entry UPDATE_CMD: key press, then no `FW_BEGIN`; `FW_BEGIN`, then no further message; or BOUNDS with heartbeats; 60 s each<br>c) entry COMBO or GUARD: no message for 10 min; image for another board | a) BOARD, application still runs<br>b) application runs after 60 s, watchdog active<br>c) loader stays active; BOARD, loader stays active | T |
| U18 | a) `FW_END` before the header is complete or before `size` is reached<br>b) `FW_STATUS` with an error while `FW_END` is in flight, then BOUNDS, `FW_DATA`, OK<br>c) `FW_DATA` with a repeated or omitted offset; program error; wrong content read back; `FW_DATA` before `FW_BEGIN` | a) BOUNDS, `FW_END` programs nothing; `imageValid` = 0 if the header page was erased, otherwise unchanged; update can be started again<br>b) `FW_END` ends at the error, `FW_DATA` dropped until OK, new transfer completes<br>c) BOUNDS; VERIFY; VERIFY; dropped without a reply. `magic` is never programmed | H, T |
| U19 | Targets with USB DFU:<br>a) DFU, then `FW_BEGIN`<br>b) `FW_BEGIN` accepted, then DFU<br>c) NEED_PRESS, then DFU, then the key press<br>d) NEED_PRESS, link reset, key press | a) BUSY, DFU not disturbed<br>b) DFU refused, update through the link completes<br>c) DFU succeeds, key press has no effect<br>d) nothing erased, next `FW_BEGIN` gets NEED_PRESS | T |
| U20 | Loader started by the key combination with a valid and with an invalid image, UI connected | no automatic `FW_BEGIN`; DFU succeeds (targets with USB DFU) | T |
| U21 | a) simulator of an unsplit radio loads `splitExt:` and `UI_LINK`<br>b) an unsplit radio has saved a model that contained them | a) node skipped, switch is NONE<br>b) default values; warning of clause 16.1 if a Lua output is in the chain of a throttle channel | H |
| U22 | RT and UI built from the same source tree | same `buildId` | H, T |
| U23 | Multi-position pots with 3 and with 6 positions, with the stick dead zone at each setting from 0 to 7: all positions of each pot; switch moved | `anaIn()`, `potsPos[]` and the "switch moved" selection of the UI show the position of the RT (clause 6.2); the sound of a moved switch is played once | H |
| U24 | a) key pressed for 60 ms while one iteration of the main loop takes 100 ms<br>b) key held while the link is lost<br>c) a dialog waits for the user for 10 s<br>d) different builds, neither a debug build, no earlier attempt, conditions of Table 14.9.3-1 met, model with a checklist, no touch input | a) one key press<br>b) key released ≤ 350 ms after the last `ST_FAST`, no repetition, and no second press when the link returns<br>c) the mirror continues, no UI loss<br>d) `uiState` changes to running, and the UI sends `CMD_REBOOT{loader}`; after the update the checklist is shown | H, T |

### B.11 General acceptance

**Table B.11-1: General acceptance**

| Subject | Pass criterion |
|---|---|
| RT autonomy | The tests of UI loss and of a hostile UI pass. The documentation of the target states the limitation of clause 4.2.1 where it applies |
| Recovery of RF | On each target: 100 watchdog resets, 100 fault resets, 100 software resets, and 10 NRST resets with a pulse ≤ 1 ms. First channel frame ≤ 100 ms and connection to the receiver kept (both except item 13 of Annex C). The internal module does not reboot |
| Equivalence | The tests of clause B.2 pass |
| Independence from the board | clause 4.2.4 is met |
| Soak test | 24 h with a kill of the UI every 5 min and an active Lua mixer script: no missed mixer deadline, no reset of the RT. The longest gap of `LUAMIX_OUT` is less than `T_LUAMIX_OUT` outside the time from a kill until `SWSRC_UI_LINK` is on. 1 s after the last change, `rtImageCrc` of the RT equals `rtImageCrc` of `copyToRt(g_model)`. Only the sensors whose `instance` the RT has changed and an `flysky.rx_freq[0]` that the RT has corrected (clause 7.3.1) are excluded from this comparison |

## Annex C (normative): Differences from an unsplit radio

This annex lists the permitted differences between a split radio and an unsplit radio (clauses 4.2.2 and 4.2.3).

1. A hostile UI has the authority of the menus and of Lua: it can change the configuration, switch the model, change module mode and type, restart a module, send tunnel commands, and control Lua outputs, GVars, sticky logical switches, Lua sensors and timers. Some of these operations can interrupt RF, as on an unsplit radio. Without a key press on the radio, it cannot reboot or update the RT or open the passthrough port or module bridge.
2. Edits in the UI become effective after approximately 500 ms, also while the user continues to change a value.
3. Lua mixer outputs have an additional delay of 5 ms to 10 ms, keep their value or use a fallback instead of zero for up to 1 s during a reload, use the configured value of the fallback `VALUE` while Lua is disabled and, after this second, as long as the script has not run once, are 0 with the fallback `HOLD` from a start of the RT with the cold path or the activation of a model until the first message, also while RF is on and a dialog of the UI is open (for the throttle, see item 31), are limited to −1024 to +1024, and return gradually over 250 ms.
4. After an interruption of the supply, or another reset with the cold path (`CMD_REBOOT`, a return from the loader, a fault or watchdog reset during a startup hold, module boot mode or passthrough, a damaged no-init block), the RT uses the configuration, owned values, failsafe and calibration that were written after the last model switch. Later changes are missing until the UI connects.
    - A user who never switches the model sees this at every power-on, until the UI host has started.
    - A radio that was not calibrated at the time of the write keeps RF off (pattern P7, clause 17.4), and pots that were moved since the write keep RF off (pattern P3), until the push.
    - The first push of each image that differs runs the model-switch sequence, with one interruption of RF and startup checks with the configuration of the UI. The owned fields then change to the YAML values of the UI while RF is on.
    - Persistent timers, `persistentValue` and the states of `FS_START_PREVIOUS` switches come from the UI. The time that timers counted between the cold start and the push is lost.
    - At the first push of an image that differs, function switches with the startup position on or off return to this position. A switch position that the user has changed since the cold start is lost.
    - If the write after a model switch is not complete, a reset with the cold path loads no model (`superseded`, RF off) until the UI connects. If the flash reported an error or did not answer before or during the model switch, the RT can load an older model instead, until the UI connects.
5. After an absence of the UI, owned fields that the RT has changed and that the UI has not acknowledged (`rtNewer`) keep the value of the RT. All other owned fields change to the YAML values.
6. While the UI is not present, the link is not UP or the builds differ, alarms are buzzer patterns only.
7. A power-on uses the cold path, as on an unsplit radio. The fast path covers fault, software and NRST resets, and not only watchdog resets.
8. The startup hold of the throttle can be skipped only with a key combination of the radio, and not with any key. The hold of switches and pots can be skipped with any key or a touch only while the UI shows the warning; the key combination also releases it. RF starts when no warning is left at the same moment; an unsplit radio checks the warnings one after the other. The warnings after a flight reset with pulses on use the inputs after the trainer.
9. The fallback settings of Lua outputs and uses of the switch `UI_LINK` are lost or become unknown when an unsplit radio or EdgeTX Companion saves the model. On the unsplit radio, a mixer or input line that is gated by `UI_LINK` or `!UI_LINK` has no switch and is always active. The AND switch of a logical switch is then ignored.
10. The functions of clause 4.4 are not available. In addition:
    - The DSMP tools are not available. Lua can send one piece of data to a Multi module every 50 ms.
    - The UI has no status text of DSMP and AFHDS3 modules. For Multi, it shows the built-in list of protocols until the RT has sent the list of the module. An open page is not built again.
    - The UI has no module frame rate, RAS value, R9M telemetry state, AFHDS2A module version or GPS data of the radio.
    - The filtered values on the diagnostics page for analogue inputs contain dead zone, throttle reversal and, while pulses run, trainer.
    - The UI does not lock type and region of AFHDS3 while a receiver is connected.
    - A changed RF power of AFHDS2A becomes effective at the next bind, range check or module restart.
    - Where the vibrator is connected to the RT, vibration for events of the UI (keys, Lua `playHaptic`) is missing.
    - The calibration of the battery voltage shows the filtered voltage in steps of 0.1 V.
    - Lua can send at most one telemetry frame to a Crossfire module every 50 ms. An unsplit radio has no such limit.
    - Where the RT has a USB joystick, the joystick is available without the selection of a USB mode, and a change of its settings becomes effective with the next commit (item 2), without a command of the user. If the descriptor changes, also by the selection of another model, the USB host sees a new connection. While no RF module is active, the RT runs the mixer and offers a report every 4 ms; an unsplit radio in the USB mode "joystick" does so every 1 ms.
11. Startup alerts for information do not block RF.
12. A reboot from the UI needs a key press on the radio.
13. During a reset with the fast path, the internal module continues to run. On the cold path it is switched off and connects to the receiver again.
    - On a target according to clause 13.7, the internal module can restart also on the fast path. RF is then available later than the limit in clause 4.2.2.
    - On the cold path, RF starts up to 200 ms later than on an unsplit radio, because of the minimum time without supply (clause 15.3).
    - A long reset pulse, during which the pins have no defined level, can restart the internal module.
    - A reboot of the UI side that interrupts the supply of the RT switches RF off.
    - Persistent sensor values return to those of the last stored image.
    - An AFHDS2A or AFHDS3 module executes its start sequence after every reset, as on an unsplit radio. Its channels return later than the limit in clause 4.2.2: approximately 0.3 s for AFHDS2A (estimated); an AFHDS3 module connects to the receiver again.
14. Renaming the model file is a model switch. RF starts again after the startup checks.
15. Values of a new Lua sensor are dropped until its slot has reached the RT, which takes approximately 500 ms. Lua `setTelemetryValue` accepts only a precision of 0 to 4 and at most 8 cells; with other values it has no effect.
16. Changes that the RT makes to the configuration or to owned values between the switch of the model on the UI and the commit on the RT (approximately 0.5 s) are lost. Sensor discovery repeats its change later. If the new model does not reach the RT and the user selects the previous one again, the changes of the configuration since the first selection are lost, and the changes of owned values are kept.
17. The duration of an active PUSH_CUST_SWITCH ends at every reset of the RT, or starts again if its special function is still active, as after a reboot of an unsplit radio.
18. The transfer of the session time at a shutdown can lose up to 1 s of `globalTimer`. If the UI cannot complete this transfer, for example without the announcement of the host or while the link is not UP, the session is lost when the RT loses its supply. If the RT has executed the request of clause 18.3 but its answer does not arrive, the session is lost at once. The end of the UI program does not switch RF off; RF ends when the RT loses its supply. The warning "model still powered" at power-off does not exist.
19. If the RT makes more than 16 separate configuration changes to one image between two commits, it sends the complete image again, and an edit in the UI that was not pushed yet is reverted. Owned values are kept. In the same way, the patch of a complete structure or array (module corrections, `limitData`) reverts an edit of its other fields that was not pushed yet.
20. Configuration changes of the RT that the UI has not received before a reset of the RT are reverted by the next push. Sensor discovery is then repeated by the user.
21. A change of an owned value by the RT that the UI has acknowledged but not saved yet is lost if the UI crashes or loses its supply. The value then returns to the older YAML value at the next connection.
22. The RT refuses a model or radio image with a value that can harm it or that no part of EdgeTX can store (clause 7.7). If the image is a change of the active model or of the radio settings, the RT keeps its active image. If it is the model image of another model that the user has selected, the RT has no model, and RF is off until it accepts a model. The UI shows "Radio part rejected `<field>`" and, in the second case, "Radio part has no model". An unsplit radio loads such a file. Only an edited file or a faulty script can contain such a value.
23. The RT ignores a configuration from an AFHDS3 module with an unknown `phyMode` (clause 7.7). An unsplit radio uses it.
24. The values that a module sends for channels beyond channel 32, which do not exist, can differ from those of an unsplit radio (clause 7.7).
25. After changes of the type or group of a function switch, or of the setting "always on" of a group, only the result of all edits in one commit determines the states of the function switches (clause 7.2.3). On an unsplit radio, each edit changes the states at once.
26. The special functions "Instant trim" and "Reset flight" are not held back while the Lua scripts load.
27. A range check that was started in the menu ends after 60 s. A calibration ends after 120 s without a step. Bind, range check and calibration that were started in the menu end when the UI is lost.
28. A sound of an audio event can be played before a play request that the RT sent shortly before it.
29. A Lua function that sends a request returns before the RT has executed it. It does not report a later failure, and the new value can be read only after the RT has reported it.
30. From the selection of a model until the RT has accepted it (approximately 0.5 s), the UI refuses commands that use the present sticks, switches or module, for example the capture of the failsafe values or a range check, and shows a notice. Bind, the restart of a module, timers and sticky switches wait for the RT, but not longer than for the first push without an answer.
31. If a Lua output with the fallback `HOLD` is in the chain of a throttle channel, RF does not start before the RT has received the state OK for its script. It stays off while the UI is absent, a dialog delays the start of the scripts, the script has no file, an error or no end, its slot is empty, or Lua is disabled after the load. The key combination that skips the startup checks starts RF. An unsplit radio starts RF without the script. The condition does not exist for an output that already has the fallback `VALUE` when the model is activated. A change of the model during the hold does not start RF. If the first push after a start on the cold path runs the model-switch sequence (item 4), the condition applies again, also if the key combination has started RF before. The chain is found by the rules of clause 16.1. If only a script drives the throttle channel and reads the stick without an input of its own, RF does not wait, unless the channel is selected as the throttle source of the model.
32. Play special functions and vibration by special functions that are active when the radio starts are executed after the UI has connected.

## Annex D (informative): Estimates and budgets

The values of this annex are estimates for the design of a target. They are not requirements. Table D-1 lists the estimates.

**Table D-1: Estimates and budgets**

| Item | Value |
|---|---|
| data rate from RT to UI, typical | approximately 15 KB/s |
| data rate from RT to UI, maximum | approximately 39 KB/s |
| `LUAMIX_OUT` | at most 5.5 KB/s |
| `UI_HEARTBEAT` | 0.3 KB/s |
| push of a model image | approximately 6.1 KB per commit, approximately 120 ms to 200 ms with acknowledgements |
| additional delay of a Lua output to the mixer | 5 ms to 10 ms |
| processor time of the RT for link and module bridge, also with random data at the full rate of the link | at most 4 % |
| size of the model image | 5764 bytes |
| size of the radio image | 921 bytes |
| reliable frames after a reset of the RT | approximately 143 |

**Wear of the flash.** For each image kind, the RT performs at most 2 writes per write interval, and 1 write per start without a restored `rt[]` entry (power-on, `CMD_REBOOT`, update, `ignoreNvm`, damaged no-init block). The writes are distributed over two slots. Table D-2 shows the result. Half of the number of such starts is added to the erases.

**Table D-2: Estimated wear of the flash**

| Write interval | Erases per erase unit and day | Endurance | Life time |
|---|---|---|---|
| 15 min | at most 96 | 100 000 cycles | at least 2.8 years |
| 1 h | at most 24 | 10 000 cycles | at least 1.1 years |

## Annex E (informative): Examples

This annex contains examples only and adds no requirement. If an example differs from a clause of the present document, the clause applies.

### E.1 CRC examples

**CRC-16.** The CRC-16 of the frames (clause 10.1) has the check value 0x29B1 for the ASCII string `123456789`. Table E.1-1 shows the calculation for the header and payload of the frame of Table E.2.2-1.

**Table E.1-1: Example of the CRC-16 of a frame**

| Item | Value |
|---|---|
| input: header and payload, 10 bytes | `41 00 43 31 01 03 78 56 34 12` |
| result | 0x58A7 |
| bytes in the frame, least significant byte first | `A7 58` |

**CRC-32.** The CRC-32 of clause 7.5.1 has the check value 0xCBF43926 for the ASCII string `123456789`. Table E.1-2 shows the calculation of the `modelId` of a model whose YAML file has the name `model1.yml`.

**Table E.1-2: Example of a modelId**

| Item | Value |
|---|---|
| input: file name in ASCII, without a final zero byte, 10 bytes | `6D 6F 64 65 6C 31 2E 79 6D 6C` |
| result | 0xA58B899C |
| bytes in a payload, least significant byte first | `9C 89 8B A5` |

### E.2 Example messages

#### E.2.1 General

The frames of clauses E.2.2 and E.2.3 are frames of the reference file of the frozen messages (`radio/src/tests/rtif/golden.txt`, clause 9.7). All bytes are hexadecimal, in the order in which they are sent.

The field values are test values, and the frames are independent of each other: they are not one exchange of messages. The `HELLO` frames come from a side that is not UP, therefore `ackValid` is 0 and b2 is 0xFF. All other frames come from a side that is UP and has received the reliable frames up to sequence number 0x43. Reliable frames have the sequence number 0x21.

#### E.2.2 Steps from the message to the wire

Table E.2.2-1 shows how a `UI_HEARTBEAT` with `uiState` = 1 (running), `luaState` = 3 (running and reloading) and `uiLoopCounter` = 0x12345678 becomes a frame.

**Table E.2.2-1: Steps of the encoding of a UI_HEARTBEAT**

| Step | Bytes | Explanation |
|---|---|---|
| header | `41 00 43 31` | b0: channel 1, `ackValid` = 1; b1: 0, because channel 1 has no sequence number; b2: acknowledgement 0x43; b3: type 0x31 |
| payload | `01 03 78 56 34 12` | `uiState`, `luaState`, `uiLoopCounter` with the least significant byte first |
| `crc16` | `A7 58` | 0x58A7 over header and payload |
| before COBS | `41 00 43 31 01 03 78 56 34 12 A7 58` | 12 bytes, with one zero byte at offset 1 |
| after COBS | `02 41 0B 43 31 01 03 78 56 34 12 A7 58` | 13 bytes without a zero byte. Code 02: one byte follows, then a zero byte. Code 0B: 10 bytes follow, then the end of the frame |
| on the wire | `00 02 41 0B 43 31 01 03 78 56 34 12 A7 58 00` | 15 bytes, with a delimiter 0x00 at each end |

#### E.2.3 Frames

Each of the following tables shows one frame before COBS, divided into its fields, and its bytes on the wire.

**Table E.2.3-1: HELLO of the UI**

| Bytes | Field | Value |
|---|---|---|
| `00 00 FF 01` | header | channel 0, `ackValid` = 0, b2 not valid, type 0x01 |
| `01` | `role` | 1: UI |
| `01 02 03 04 05 06 07 08` | `buildId` | 8 bytes in the order of the SHA-256 |
| `01` | `debugBuild` | 1: debug build |
| `44 33 22 11` | `bootId` | 0x11223344: upper 24 bits 0x112233, session 0x44 |
| `88 77 66 55` | `peerBootId` | 0x55667788 |
| `39 A5` | `crc16` | 0xA539 |
| `00 01 01 17 FF 01 01 01 02 03 04 05 06 07 08 01 44 33 22 11 88 77 66 55 39 A5 00` | on the wire | 27 bytes |

**Table E.2.3-2: HELLO of the RT application**

| Bytes | Field | Value |
|---|---|---|
| `00 00 FF 01` | header | channel 0, `ackValid` = 0, b2 not valid, type 0x01 |
| `02` | `role` | 2: RT |
| `01 02 03 04 05 06 07 08` | `buildId` | 8 bytes in the order of the SHA-256 |
| `01` | `debugBuild` | 1: debug build |
| `44 33 22 11` | `bootId` | 0x11223344: upper 24 bits 0x112233, session 0x44 |
| `88 77 66 55` | `peerBootId` | 0x55667788 |
| `AA 99` | `boardId` | 0x99AA |
| `03` | `resetCause` | 3 |
| `01` | `imageValid` | 1 (test value; an RT application sends 0) |
| `00` | `entry` | 0: application |
| `F3 4A` | `crc16` | 0x4AF3 |
| `00 01 01 19 FF 01 02 01 02 03 04 05 06 07 08 01 44 33 22 11 88 77 66 55 AA 99 03 01 03 F3 4A 00` | on the wire | 32 bytes |

**Table E.2.3-3: ACK**

| Bytes | Field | Value |
|---|---|---|
| `01 00 43 02` | header | channel 0, `ackValid` = 1, acknowledgement 0x43, type 0x02 |
| `A9 8A` | `crc16` | 0x8AA9 |
| `00 02 01 05 43 02 A9 8A 00` | on the wire | 9 bytes |

**Table E.2.3-4: CMD_REBOOT{loader}**

| Bytes | Field | Value |
|---|---|---|
| `81 21 43 60` | header | channel 2, `ackValid` = 1, sequence number 0x21, acknowledgement 0x43, type 0x60 |
| `01` | `cmdId` | 0x01: `REBOOT` |
| `5A` | `token` | 0x5A |
| `01` | `target` | 1: loader |
| `F3 F2` | `crc16` | 0xF2F3 |
| `00 0A 81 21 43 60 01 5A 01 F3 F2 00` | on the wire | 12 bytes |

**Table E.2.3-5: EV_CONFIRM_REQ**

| Bytes | Field | Value |
|---|---|---|
| `81 21 43 44` | header | channel 2, `ackValid` = 1, sequence number 0x21, acknowledgement 0x43, type 0x44 |
| `01` | `op` | 1: update |
| `0A` | `timeoutS` | 10 s |
| `23 9B` | `crc16` | 0x9B23 |
| `00 09 81 21 43 44 01 0A 23 9B 00` | on the wire | 11 bytes |

**Table E.2.3-6: EV_CONFIRM_DONE**

| Bytes | Field | Value |
|---|---|---|
| `81 21 43 45` | header | channel 2, `ackValid` = 1, sequence number 0x21, acknowledgement 0x43, type 0x45 |
| `05` | `op` | 5: module boot mode |
| `04` | `result` | 4: CANCELLED |
| `19 81` | `crc16` | 0x8119 |
| `00 09 81 21 43 45 05 04 19 81 00` | on the wire | 11 bytes |

**Table E.2.3-7: CMD_RESULT**

| Bytes | Field | Value |
|---|---|---|
| `81 21 43 61` | header | channel 2, `ackValid` = 1, sequence number 0x21, acknowledgement 0x43, type 0x61 |
| `5A` | `token` | 0x5A |
| `05` | `status` | 5: UNSUPPORTED |
| `BF D5` | `crc16` | 0xD5BF |
| `00 09 81 21 43 61 5A 05 BF D5 00` | on the wire | 11 bytes |

**Table E.2.3-8: OWNED_DUMP with two owned values**

| Bytes | Field | Value |
|---|---|---|
| `81 21 43 64` | header | channel 2, `ackValid` = 1, sequence number 0x21, acknowledgement 0x43, type 0x64 |
| `04 03 02 01` | `modelId` | 0x01020304 |
| `01` | `part` | 1 |
| `00` | `last` | 0: more parts follow |
| `02` | `n` | 2 entries |
| `01` | `field` | 1: trim, `rtNewer` = 0 |
| `25` | `idx` | flight mode 2, trim 5 |
| `9C 07 00 00` | `value` | 0x079C: raw word with trim value −100 and trim mode 0 |
| `82` | `field` | 2: GVar, `rtNewer` = 1 (bit 7) |
| `81` | `idx` | flight mode 8, GVar 1 |
| `9C FF FF FF` | `value` | −100 |
| `12 90` | `crc16` | 0x9012 |
| `00 0A 81 21 43 64 04 03 02 01 01 06 02 01 25 9C 07 01 09 82 81 9C FF FF FF 12 90 00` | on the wire | 28 bytes |

**Table E.2.3-9: FW_BEGIN**

| Bytes | Field | Value |
|---|---|---|
| `81 21 43 C0` | header | channel 2, `ackValid` = 1, sequence number 0x21, acknowledgement 0x43, type 0xC0 |
| `00 00 02 00` | `size` | 0x00020000: 131 072 bytes |
| `EF BE AD DE` | `crc32` | 0xDEADBEEF |
| `8B 03` | `crc16` | 0x038B |
| `00 05 81 21 43 C0 01 02 02 07 EF BE AD DE 8B 03 00` | on the wire | 17 bytes |

**Table E.2.3-10: FW_DATA with 4 data bytes**

| Bytes | Field | Value |
|---|---|---|
| `81 21 43 C1` | header | channel 2, `ackValid` = 1, sequence number 0x21, acknowledgement 0x43, type 0xC1 |
| `03 02 01 00` | `offset` | 0x00010203 |
| `00 01 00 FF` | `bytes` | data |
| `75 53` | `crc16` | 0x5375 |
| `00 08 81 21 43 C1 03 02 01 01 02 01 04 FF 75 53 00` | on the wire | 17 bytes |

**Table E.2.3-11: FW_STATUS**

| Bytes | Field | Value |
|---|---|---|
| `81 21 43 C3` | header | channel 2, `ackValid` = 1, sequence number 0x21, acknowledgement 0x43, type 0xC3 |
| `07` | `code` | 7: USE_LOADER |
| `6A AF` | `crc16` | 0xAF6A |
| `00 08 81 21 43 C3 07 6A AF 00` | on the wire | 10 bytes |

### E.3 Message sequence charts

The charts show typical sequences. They leave out separate `ACK` frames, state messages and heartbeats, except where a chart is about them. An arrow with a cross is a frame that is lost.

Figure E.3-1 shows how both sides come UP and synchronise when their builds are equal (clauses 9.3 and 9.5). If the RT runs another model, the UI requests the dump only after the `SYNC_ACK{OK}` of the model image (clause 7.2.10).

```mermaid
sequenceDiagram
    participant UI
    participant RT

    Note over UI,RT: neither side is UP, each sends HELLO every 200 ms
    UI->>RT: HELLO {peerBootId = 0}
    RT->>UI: HELLO {peerBootId = bootId of the UI}
    Note over UI: UP
    RT->>UI: HELLO again, 200 ms later
    UI->>RT: HELLO {peerBootId = bootId of the RT}
    Note over RT: UP
    Note over UI,RT: buildId is equal
    UI->>RT: CMD_SUBSCRIBE
    RT->>UI: CMD_RESULT {OK}
    opt patches not acknowledged by the UI
        RT->>UI: EV_CONFIG_PATCH
    end
    RT->>UI: STATE_SUMMARY
    opt the RT runs the model of the UI
        UI->>RT: OWNED_DUMP_REQ
        RT->>UI: OWNED_DUMP, parts 0 to k
        opt owned values differ
            UI->>RT: OWNED_WRITE
        end
    end
    opt an image differs
        UI->>RT: push, see Figures E.3-3 and E.3-4
        RT->>UI: SYNC_ACK
    end
```

**Figure E.3-1: Connection with equal builds**

Figure E.3-2 shows an automatic update of the RT to the image that is bundled with the UI (clauses 9.6, 13.4, 14.4 and 14.9.3).

```mermaid
sequenceDiagram
    participant UI
    participant RT as RT application
    participant LD as Loader
    Note over UI,RT: link is UP, buildId differs: only the frozen subset is used
    loop 2 Hz
        RT->>UI: STATE_MIN
    end
    Note over UI: preconditions of the update are met
    UI->>RT: OWNED_DUMP_REQ
    RT->>UI: OWNED_DUMP
    UI->>RT: CMD_REBOOT {loader}
    RT->>UI: EV_CONFIRM_REQ {update, 10 s}
    Note over RT: confirm chord held for 1 s, preconditions checked again
    RT->>UI: CMD_RESULT {OK}
    RT->>UI: EV_CONFIRM_DONE {update, OK}
    Note over UI: attempt recorded
    Note over RT: at most 300 ms for the acknowledgements, then reset
    Note over UI,LD: link comes UP as in Figure E.3-1, role RT_BOOT, entry UPDATE_CMD
    UI->>LD: FW_BEGIN {size, crc32}
    LD->>UI: FW_STATUS {OK}
    loop until size is reached
        UI->>LD: FW_DATA
    end
    UI->>LD: FW_END
    Note over LD: image read back and checked, magic programmed last
    LD->>UI: FW_STATUS {OK}
    Note over LD: at most 300 ms for the acknowledgement, then reset
    Note over UI,RT: new session with equal builds, NO_RADIO and NO_MODEL
    UI->>RT: push of the radio image, then of the model image
```

**Figure E.3-2: Different builds and automatic update**

Figure E.3-3 shows the push after the user has selected another model, up to the start of the pulses (clauses 7.5.2, 7.5.4, 7.5.6 and 17.1.1). `T_SYNC` limits the time from `SYNC_BEGIN` to `SYNC_COMMIT`. The figure does not show the programming of the word `superseded` and the wait for it (clause 8.4).

```mermaid
sequenceDiagram
    participant UI
    participant RT

    Note over UI: another model loaded
    Note over UI: radio image unchanged, no push for it
    UI->>RT: SYNC_BEGIN {txn, model, modelId, patchSeqSeen, len, crc32}
    loop until len is reached
        UI->>RT: SYNC_DATA {txn, offset, bytes}
    end
    UI->>RT: SYNC_COMMIT {txn}
    Note over RT: CRC and validator accept the image,<br/>from now until SYNC_ACK is queued,<br/>reliable frames are treated as not received
    Note over RT: pulsesStop, stopTrainer
    Note over RT: wait 200 ms
    Note over RT: swap, rtModelActivate, startup checks
    alt no startup hold
        Note over RT: pulses start
        RT->>UI: SYNC_ACK {txn, OK, rtImageCrc}
    else startup hold
        RT->>UI: SYNC_ACK {txn, OK, rtImageCrc}
        RT->>UI: ST_FAST with the reasons of the hold
        Note over RT: hold ends, inputs evaluated again, pulses start
    end
```

**Figure E.3-3: Push of a model image with a model switch**

Figure E.3-4 shows a push of the model image that crosses a configuration change of the RT, here the discovery of a sensor (clauses 7.3.3, 7.3.4, 7.4, 7.5.2 and 7.5.5). The patch can also arrive before the `SYNC_ACK`.

```mermaid
sequenceDiagram
    participant UI
    participant RT

    UI->>RT: SYNC_BEGIN {txn = 7, patchSeqSeen = 5}
    UI->>RT: SYNC_DATA
    Note over RT: sensor discovered, patchSeq = 6
    UI->>RT: SYNC_COMMIT {txn = 7}
    Note over RT: patchSeqSeen is not patchSeq, active image unchanged
    RT->>UI: SYNC_ACK {txn = 7, STALE}
    RT->>UI: EV_SENSOR_CREATED
    RT->>UI: EV_CONFIG_PATCH {patchSeq = 6}
    Note over UI: patch applied, YAML file written, patchSeqSeen = 6
    UI->>RT: SYNC_BEGIN {txn = 8, patchSeqSeen = 6}
    UI->>RT: SYNC_DATA
    UI->>RT: SYNC_COMMIT {txn = 8}
    Note over RT: swap, extents deleted
    RT->>UI: SYNC_ACK {txn = 8, OK, rtImageCrc}
```

**Figure E.3-4: Push that is answered with STALE**

Figure E.3-5 shows the two ways in which a change on the RT reaches the UI: a trim as an owned value (clauses 7.2.6, 7.2.7 and 7.2.9), and a completed calibration as a patch (clause 7.3).

```mermaid
sequenceDiagram
    participant UI
    participant RT

    Note over RT: trim key pressed, rtNewer set
    RT->>UI: EV_OWNED {modelId, trim}
    Note over UI: value applied, no push
    UI->>RT: ACK
    UI->>RT: UI_HEARTBEAT {uiLoopCounter = n}, baseline
    UI->>RT: UI_HEARTBEAT {uiLoopCounter at least n + 2}
    Note over RT: rtNewer cleared
    Note over RT: calibration stored, extent recorded, patchSeq + 1
    RT->>UI: EV_CONFIG_PATCH {radio, patchSeq}
    Note over UI: patch applied, YAML file written
    UI->>RT: push of the radio image
    Note over RT: swap, extent deleted
    RT->>UI: SYNC_ACK {OK, rtImageCrc}
```

**Figure E.3-5: Owned value and patch from the RT**

Figure E.3-6 shows a class K command, here the module boot mode (clauses 5.3, 6.3.4 and 15.6).

```mermaid
sequenceDiagram
    participant UI
    participant RT

    UI->>RT: CMD_MODULE_BOOT {on}
    Note over UI: timeout 2 s until EV_CONFIRM_REQ arrives
    RT->>UI: EV_CONFIRM_REQ {module boot mode, 10 s}
    Note over UI: timeout now 10 s + 2 s
    Note over RT: buzzer pattern P11 every 2 s, T_CONFIRM runs
    alt confirm chord held for 1 s, preconditions met
        Note over RT: supply of the module off for 500 ms,<br/>then BOOT strap set and supply on (clause 15.6)
        RT->>UI: CMD_RESULT {OK}
        RT->>UI: EV_CONFIRM_DONE {module boot mode, OK}
    else confirm chord held for 1 s, preconditions not met
        RT->>UI: CMD_RESULT {PRECONDITION}
        RT->>UI: EV_CONFIRM_DONE {module boot mode, PRECONDITION}
    else T_CONFIRM ends
        RT->>UI: CMD_RESULT {CANCELLED}
        RT->>UI: EV_CONFIRM_DONE {module boot mode, CANCELLED}
    end
```

**Figure E.3-6: Command with confirmation by key press**

Figure E.3-7 shows the repetition of reliable frames (clause 10.4). The last frame that the RT has received in order before the chart is number 4.

```mermaid
sequenceDiagram
    participant UI
    participant RT

    UI-xRT: frame 5
    UI->>RT: frame 6
    Note over RT: not the next in order, dropped, b2 stays 4
    UI->>RT: frame 5, repeated after 30 ms
    Note over RT: executed
    UI->>RT: frame 6, repeated after 30 ms
    Note over RT: executed, 2 frames to acknowledge
    RT-xUI: ACK {b2 = 6}
    Note over UI,RT: the state messages that also carry b2 = 6 are lost too
    UI->>RT: frames 5 and 6, repeated after 60 ms
    Note over RT: duplicates, not executed
    RT->>UI: ACK {b2 = 6}
    Note over UI: both frames are acknowledged
```

**Figure E.3-7: Lost reliable frame and lost acknowledgement**

Figure E.3-8 shows a crash and restart of the UI process while RF is on (clauses 5.4, 6.8, 9.3, 12.1 and 16.1).

```mermaid
sequenceDiagram
    participant UI
    participant RT

    UI->>RT: UI_HEARTBEAT
    Note over UI: process crashes
    Note over RT: T_UI_ALIVE (300 ms) ends, UI loss
    Note over RT: SWSRC_UI_LINK off
    Note over RT: T_LUAMIX_OUT (300 ms) ends, Lua outputs use their fallback
    Note over RT: bind and range check ended, calibration aborted,<br/>ports closed, confirmation cancelled
    Note over RT: RF continues
    Note over UI: process starts, new bootId
    UI->>RT: HELLO {new bootId, peerBootId = 0}
    Note over RT: link reset if the side was still UP
    Note over UI,RT: both sides come UP and synchronise, see Figure E.3-1
    loop 20 Hz
        UI->>RT: UI_HEARTBEAT {starting}, then {running}
    end
    Note over RT: T_UI_LINK_ON (1 s) of running heartbeats<br/>with an advancing uiLoopCounter
    Note over RT: SWSRC_UI_LINK on, end of UI loss
```

**Figure E.3-8: UI loss, automatic revert and return of the UI**

### E.4 State diagrams

The diagrams show the states that follow from the clauses, with the event or timer at each transition. A state name in quotation marks in the text before a diagram is not used in the clauses. The diagrams show only the events for which the clauses specify a change of the state. A reset of the RT is possible in every state and is not shown.

Figure E.4-1 shows the link as one side sees it (clauses 9.3, 9.4 and 10.4). "Silent" is the state in which a side of the RT that needs a random `bootId` sends nothing. In the state "Not UP" the side sends a `HELLO` every 200 ms. When it leaves the state UP, it adds 1 to the low byte of its `bootId`.

```mermaid
%%{init: {"state": {"nodeSpacing": 110, "rankSpacing": 70}}}%%
stateDiagram-v2
    state "Silent" as Q
    state "Not UP" as N
    state "UP" as U
    [*] --> Q: RT after a power-on,<br/>loader
    [*] --> N: UI, RT after<br/>another reset
    Q --> N: first byte or<br/>frame received
    N --> U: HELLO with<br/>peerBootId = own bootId
    U --> N: HELLO with another<br/>bootId or peerBootId = 0
    U --> N: no acknowledgement<br/>after 8 transmissions
```

**Figure E.4-1: States of the link on one side**

Figure E.4-2 shows when the pulses are on (clauses 7.5.6, 13.2, 13.5, 15.3 and 17.1.1). "State" in the diagram means a state of Table 13.5-1. "Waiting" is the time until the supply of the modules has been off for 200 ms, on the cold path and after the end of a module boot mode (clause 15.3). Before each start from "Pulses off" or "Waiting", the RT samples and evaluates the inputs again; if this sets a hold, the pulses stay off. The diagram covers all modules together; an open passthrough port or module boot mode keeps the pulses off for its own module only (clause 15.1). The diagram does not show the wait for the word `superseded` (clause 8.4).

```mermaid
%%{init: {"state": {"nodeSpacing": 190, "rankSpacing": 130}}}%%
stateDiagram-v2
    state "Startup checks" as C
    state "Pulses on" as O
    state "Model-switch sequence" as M
    state "Pulses off" as F
    state "Waiting" as W
    [*] --> O: fast path
    [*] --> C: cold path
    C --> O: no hold, no state,<br/>supply off for 200 ms
    C --> F: hold<br/>or state
    C --> W: no hold, no state,<br/>supply off < 200 ms
    O --> M: commit that runs<br/>the sequence
    M --> O: no hold, and no state<br/>or pulses on before
    F --> M: commit that runs<br/>the sequence
    M --> F: hold, or state<br/>and pulses off before,<br/>or image not valid
    F --> O: hold and state<br/>have ended
    F --> W: hold and state<br/>have ended, supply<br/>off < 200 ms
    W --> O: 200 ms<br/>have passed
    W --> F: hold<br/>or state
    W --> M: commit that runs<br/>the sequence
```

**Figure E.4-2: States of the pulses on the RT**

Figure E.4-3 shows the transaction of a push on the RT (clause 7.5.4). "Idle", "Receiving", "Checking" and "Activating" are the times before `SYNC_BEGIN`, up to `SYNC_COMMIT`, during steps 3 to 5, and during steps 6 and 7 or the model-switch sequence of step 5. In the state "Receiving", each `SYNC_DATA` and a new `SYNC_BEGIN`, which drops the older transaction, lead to the same state. A `SYNC_BEGIN` with a wrong `len` is dropped and changes nothing. At the end of `T_SYNC` the RT drops the transaction without a reply.

```mermaid
%%{init: {"state": {"nodeSpacing": 190, "rankSpacing": 90}}}%%
stateDiagram-v2
    state "Idle" as I
    state "Receiving" as R
    state "Checking" as K
    state "Activating" as A
    [*] --> I
    I --> R: SYNC_BEGIN
    R --> I: T_SYNC ends
    R --> K: SYNC_COMMIT with<br/>the same txn
    K --> I: SYNC_ACK {CRC}<br/>or {INVALID}
    K --> A: image valid,<br/>or model switch
    A --> I: SYNC_ACK {OK},<br/>{STALE} or {INVALID}
```

**Figure E.4-3: States of an image transfer on the RT**

Figure E.4-4 shows the calibration on the RT (clause 6.6.2). The states have the names of the steps that start them; "No calibration" means that no calibration runs. "Abort" means the step `START`, UI loss or the end of `T_CALIB`; the RT then restores the previous calibration. The step `START` in the state "No calibration" has no effect. The RT answers every other step that the diagram does not show in a state with PRECONDITION. `T_CALIB` starts again with each accepted step. A commit of the radio image does not change the state.

```mermaid
%%{init: {"state": {"nodeSpacing": 110, "rankSpacing": 60}}}%%
stateDiagram-v2
    state "No calibration" as N
    state "SET_MIDPOINT" as S
    state "MOVE_STICKS" as M
    [*] --> N
    N --> S: SET_MIDPOINT
    S --> N: abort
    S --> M: MOVE_STICKS
    M --> N: STORE
    M --> N: abort
```

**Figure E.4-4: States of the calibration**

Figure E.4-5 shows the update through the link (clauses 14.3 to 14.5 and 14.7). "Ready" is the state in which the loader waits for an `FW_BEGIN`, "Key press" the wait for the confirm chord, and "Transfer" the time from the `FW_STATUS{OK}` for `FW_BEGIN` to the end of the transfer. An `FW_BEGIN` that the loader refuses with BOUNDS or BUSY leaves it in the state "Ready" or, with BOUNDS, returns it to this state. A new `FW_BEGIN` that the loader accepts does not change the state "Key press", where the reply is NEED_PRESS again, or the state "Transfer", where the reply is OK and the transfer starts again at offset 0. "Key press" is necessary only after an entry by IMAGE_BAD or GUARD, and only until one key press has been accepted. The loader starts the application only after an entry by UPDATE_CMD, with a valid image and while no page has been erased; "60 s timeout" means that in addition no `FW_*` message was accepted for 60 s. After every other entry, only an update or a reset ends the loader. An active DFU download is not shown.

```mermaid
%%{init: {"state": {"nodeSpacing": 130, "rankSpacing": 80}}}%%
stateDiagram-v2
    state "Ready" as R
    state "Key press" as K
    state "Transfer" as T
    state "Application" as A
    state "System reset" as Z
    [*] --> R: entry into the loader
    R --> K: FW_BEGIN,<br/>NEED_PRESS
    R --> T: FW_BEGIN,<br/>OK
    R --> A: 60 s timeout<br/>(UPDATE_CMD)
    K --> T: chord held<br/>for 1 s, OK
    K --> R: no key press in 30 s,<br/>link reset or DFU download
    T --> A: header check failed<br/>or 60 s timeout<br/>(UPDATE_CMD)
    T --> R: link reset or<br/>every other error
    T --> Z: FW_END,<br/>image correct, OK
```

**Figure E.4-5: States of the loader during a firmware update**

## Annex F (informative): Status of the implementation

Table F-1 lists the parts of the present document that the EdgeTX source code does not implement completely. All other parts are implemented on both sides.

**Table F-1: Parts that are not implemented completely**

| Clause | Part | RT | UI |
|---|---|---|---|
| 13.1, 13.6 | bootloader, boot guard with a loader | not implemented; clause 13.7 applies | - |
| 14.2 to 14.8 | loader, transfer with `FW_*`, USB DFU, write protection | not implemented; the application answers `FW_BEGIN` with USE_LOADER | not implemented |
| 14.9 | automatic update from the bundled image | `STATE_MIN` implemented | not implemented; a target can have its own procedure |
| 5.3 | confirmation by key press | implemented; no target reads the keys on the RT yet | not implemented |
| 13.4 | `CMD_REBOOT{normal}` | implemented; no target can confirm it yet | not implemented |
| 13.4 | `CMD_REBOOT{loader}` | answered with UNSUPPORTED, because no target has a loader yet | not implemented |
| 10.7, 15.1 | passthrough port | implemented; no target uses it yet | not implemented |
| 15.2 | module bridge (`CMD_BRIDGE`) | implemented; no target uses it yet | not implemented |
| 15.2, 15.3 | module boot mode | implemented; no target uses it yet | not implemented |
| 6.3.4 | timeout of class K requests | - | not implemented |
| 17.4 | buzzer and LED patterns | implemented except P12 and P13; no target signals them yet | - |
| 10.10.2 | `debugBuild` | implemented | always 0, also in a debug build |
| 10.10.4 | `usbPower` | always 0 | - |
| 18.5 | exemption from battery optimisation | - | not requested by the application; the user sets it in the settings of the host |

## History

| Version | Date | Remark |
|---|---|---|
| 1.0.0 | 2026-12-29 | first published version |
| 1.1.0 | 2026-12-30 | changes against version 1.0.0:<br>- The RT can have a USB joystick (new clause 17.5; clauses 1, 4.1, 4.3.2, 4.4, 5.5, 7.1, 7.5.5 to 7.5.7 and 11.2, Annexes A and C, test C19).<br>- `usbJoystickCh` is part of the model image, whose size changes from 5712 to 5764 bytes (clause 7.6.1, Annex D). Estimate for the push of a model image corrected (Annex D).<br>- The macros of the layout profile have the prefix `DATA_` (clause 7.6.3). An unsplit radio defines no role macro (clause 4.3.1).<br>- `RTIF_SET_MODULE_MODE` is required for Lua and the GUI of radios with a colour screen (clause 6.6.1).<br>- New texts of the notices of the UI |
| 1.2.0 | 2026-12-30 | changes against version 1.1.0:<br>- The RT forwards packets of a Multi module and reads its list of protocols (clauses 6.1, 6.4, 6.5, 6.6.1, 6.6.5, 6.9, 13.3 and 15.4, new message `EV_MULTI_LIST` in clause 10.10.41, test K19).<br>- `TUN_TELEM_TX` carries additional bytes for a Multi module (clauses 10.10.25, 10.11, 10.12 and 12.1).<br>- `telemCredit` is also 1 for 40 ms after an accepted `TUN_TELEM_TX` (clause 10.12, test K7).<br>- The Lua function `multiBuffer` is supported, except for DSMP, and `sportTelemetryPush` for Multi modules (clause 4.4, Annex C) |
