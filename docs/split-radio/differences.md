# Radios with a separate RT

Some radios run EdgeTX on two processors. The **RT** is the radio part of the transmitter: it reads the sticks, runs the mixer and controls RF. The **screen program** shows the menus, stores the models, runs the Lua scripts and plays the sounds. This page lists what is different from other EdgeTX radios.

Developers find the exact rules in the [interface specification](../development/rt-ui-interface-spec.md).

## Important for safety

1. **RF starts only when the screen program has connected and the warnings have ended**, after switching on and after the selection of a model. The radio alone does not start RF, because it does not store the settings.
2. Closing the screen program, a crash of it or a lost connection to it **does not switch RF off**. The sticks continue to control the model. To end RF, switch the radio off.
3. The radio does not warn at power-off that the model is still powered.
4. While the screen program is missing, **alarms are only buzzer patterns**, and they follow the sound setting of the radio.
5. A key or a touch ends each of the warnings for the throttle, switches and pots, as on other radios. **RF then starts with the throttle where it is.**
6. If the RT loses its supply for a moment while RF is on and the screen program continues to run, **RF starts again by itself, without the warnings**, as soon as the RT has the settings again.
7. If a Lua script controls the throttle and the screen program fails, the throttle keeps its last position with the fallback "Hold". Set the fallback to "Value" with the position for idle.

## Switching on and off

- RF waits for the screen program (sentence 1). So the time from switching on to RF contains the start of the device that runs it.
- When the screen program starts again while RF is on, RF stays on and there are no warnings. If RF is off at this moment, the warnings are checked.
- A restart of the device that runs the screen program can interrupt the supply of the RT. RF is then off until the program has started again and the warnings have ended.
- If the connection is lost or the RT restarts while a warning is on the screen, the warnings are checked again after the connection.
- After "Reset flight" in the menu with RF on, the warnings for the throttle, switches and pots are only a message: RF stays on. They use the sticks including the trainer. After the special function "Reset flight" there are no warnings.
- Startup messages, for example the checklist, do not hold RF back. If the model has a Lua mixer script, RF starts only after you have closed them, because the scripts load after them.
- If the model has Lua mixer scripts, RF starts when all of them have run once. A script with an error or without a file does not hold RF back. **A mixer or function script that never ends keeps RF off**: remove it from the model. The warnings for the throttle, switches and pots also come only after the first run of the scripts.
- Special functions that play a sound or vibrate and are active at switching on do this only after the screen program has connected.
- Closing the screen program does not end the session. The radio continues to count, and the session time goes on when the program starts again. When the program closes in an orderly way, it adds the session time to the total time and starts a new session. Up to 1 s can be lost. If the program has no connection at this moment, or the radio loses its supply without closing the program, the time of this session is lost.
- If the storage is full when the screen program ends, the last changes are lost without a message.

## If the screen program fails

- RF stays on, and sticks, switches, trims and the mixer continue to work.
- Alarms for the RSSI, telemetry, battery and timers are buzzer patterns. There are no voices.
- Bind, range check and calibration that were started in the menu end.
- Lua outputs use their fallback: "Hold" keeps the last value, "Value" uses the value that you have set.
- A line with the switch `!UI_LINK` becomes active 0.3 s after the program has ended, but only 5 s after it hangs.
- Trims, global variables and the other values that the radio changes itself keep these changes when the program comes back. For all other settings, the stored files count.
- If the screen program crashes or loses its supply before it has saved such a value, the value goes back to the older one of the file.

## Changing settings and models

- A change of a setting acts after about 0.5 s, also while you continue to turn a value.
- **After a change of the stick mode, there is no warning for the throttle, and RF stays on.** Another stick is then the throttle. Make this change only with RF off or without a model that can move.
- A new name for the model file counts as the selection of a model: RF stops and starts again after the startup warnings.
- The radio refuses settings with a value that can harm it. Menus do not make such a value, but an edited file or a faulty script can. If the present model or the radio settings are refused, the values before the change stay active. If you select a model that is refused, RF is off until you correct it or select another one.
- After the selection of a model, some functions are refused with a notice for about 0.5 s, for example a range check or taking the sticks as failsafe values. Bind, the restart of a module, timers and sticky switches wait instead.
- Changes that the radio itself makes in this half second, for example a trim, are lost. A new sensor is found again. If the transfer of the new model fails and you select the previous one again, changes of its settings since then are lost too; its trims and global variables stay.
- Without the throttle warning, an input whose lines are all inactive can have another start value right after the selection of a model. The radio calculates it with the new model, as other radios do with the throttle warning on. Other radios without this warning keep the value of the previous model.
- After several changes to the type or group of function switches, or to "always on" of a group, only the final setting decides about the state of the switches. On other radios each step changes them.
- The special functions "Instant trim" and "Reset flight" also act while the Lua scripts load.
- A range check from the menu ends after 60 s. A calibration ends after 120 s without a step.

## Functions that do not exist

- Flashing of modules, of the bootloader and of external devices from the SD card manager.
- PXX2 modules (ACCESS): all functions except normal operation, range check and ACCST bind.
- Spectrum analyser and Ghost menu.
- AFHDS3 modules: options and sensors of the receiver, RF power. Type and region are not locked while a receiver is connected.
- Bluetooth, the choice of the antenna of the internal module, a GPS receiver in the radio.
- The USB joystick, if the RT of the radio does not have one (see the manual of the radio).
- In Lua: serial port, IMU, RGB LEDs, `accessFramePush` and `accessFramePop`. They return `nil`. So the tools for ACCESS modules do not work. `sportTelemetryPush` returns `nil` for modules other than Multi. `multiBuffer` works for Multi modules, but not for DSMP modules.
- `WATCHDOG_TEST`.

Some functions show or do less:

- There is no status text of DSMP and AFHDS3 modules.
- For Multi modules, the menu shows the protocols that EdgeTX knows itself until the RT has sent the list of the module. An open page can need to be opened again to show other sub types.
- There is no frame rate of the module, RAS value, telemetry state of an R9M or module version of AFHDS2A.
- The filtered values on the page for the analogue inputs contain the dead zone, the reversed throttle and, with RF on, the trainer.
- A new RF power of AFHDS2A acts at the next bind, range check or restart of the module.
- If the vibrator is connected to the RT, the radio does not vibrate for keys and for the Lua function `playHaptic`.
- The calibration of the battery voltage shows the filtered voltage in steps of 0.1 V.
- Lua can send at most one telemetry frame to a Crossfire module, or one piece of data to a Multi module, every 50 ms.
- If the RT has a USB joystick, there is no choice of a USB mode: the computer sees the joystick as soon as it is connected. A change of its settings acts after about 0.5 s, without a button to apply it. If the axes or buttons change, also by the selection of another model, the computer sees the joystick disconnect and connect again. While no RF module is active, the computer gets new values every 4 ms, on other radios every 1 ms.

## Restart of the RT

- A restart from the menu needs a key press on the radio.
- After an error, the RT restarts by itself and RF continues, also without the screen program. If this happens during the restart of a module, or while a module is open for its update, RF is off until the screen program has sent the settings again and, if RF was off at that moment, the warnings have ended. The internal module continues to run; an AFHDS2A module needs about 0.3 s, and an AFHDS3 module connects to the receiver again.
- After an installation of the firmware of the RT by the screen program, the warnings are checked again before RF starts. After a loss of the supply, see sentence 6. In both cases the module is off for a moment and connects to the receiver again.
- Persistent sensor values go back to the last values that the radio has stored.
- Changes that the RT made to the settings directly before its restart, for example new sensors, can be lost. Search for the sensors again.
- The time of a function switch that a special function pushes (`PUSH_CUST_SWITCH`) ends, or starts again if the special function is still active.

## Lua

- An output of a mixer script reaches the mixer 5 to 10 ms later than on other radios, and is limited to -100 % to +100 %.
- When scripts load again, an output keeps its value for up to 1 s. After that, or if Lua is off, an output with the fallback "Value" uses this value. When the script returns, the change takes 0.25 s.
- **"Value" protects against the loss of the screen program, not against an error in the script or a missing file.** After an error, the mixer line of the script is off, also with RF on. If it is the only line, the channel is in the middle, which can be half throttle.
- The text "Used for throttle" in the menu of the script cannot find every case: the radio does not see that a script controls the throttle if no other line and no input of the script uses the stick.
- The values of a new Lua sensor are dropped until the RT knows the sensor, which takes about 0.5 s. `setTelemetryValue` accepts a precision of 0 to 4 and at most 8 cells.
- A function that sends a request returns before the RT has acted. It does not report a later error, and a script can read the new value only after the RT has reported it.
- Sounds can come in another order: the sound of an event can overtake a play request that the RT sent shortly before.

## The same model on another radio or in EdgeTX Companion

Other radios and EdgeTX Companion do not know the fallback settings of Lua outputs and the switch `UI_LINK`. If they save the model:

- The fallback settings are lost. Set them again before you use the model.
- A mixer or input line with `UI_LINK` or `!UI_LINK` has no switch any more and **is always active**.
- A logical switch with one of them as its AND switch ignores this condition.

## Notices at the top of the screen

| Notice | Is RF on? | Meaning and what to do |
|---|---|---|
| Link to the radio part lost | The screen cannot know it | If only the connection or the screen has failed, RF stays on and the sticks work. The screen shows old values. Do not switch the radio off while the model is moving. |
| Radio part firmware differs | Not changed by this | The RT and the screen program are of different versions. Settings from the screen have no effect. Install the versions that belong together. |
| Radio part has no model | Off | The RT has no model that it can use. The screen program sends the selected one. If the notice stays, select a model, or see "Radio part rejected". |
| RF off | Off | The reason is on the screen as a warning, or it is not known. |
| RF off: not calibrated | Off | Calibrate the radio. |
| RF off: waiting for a script | Off | A mixer script of the model has not run yet. Close open messages. If the notice stays, a mixer or function script does not end: remove it from the model. |
| Radio part has the previous model | Normally on, **with the previous model** | The transfer of the new model has failed. The screen shows another model than the one that is active. Select the model again. |
| Radio part rejected ... (name of a setting) | Not changed by this | The values before the change stay active. Correct the setting. |
| Radio part rejected ... together with "Radio part has no model" | Off | The radio has refused the selected model. Correct it or select another one. RF starts after the usual warnings. |
| Radio part refused the request | Not changed by this | The function is not possible now. Try it again. |
| No answer from the radio part | Not changed by this | The RT may have executed the action. When the link is back, look at the notice and at the state of the module before you repeat it. |
| Calibration not stored | Not changed by this | Calibrate the radio again. |
| LUA1: set idle as fallback for the throttle (also with the number of another script) | Not changed by this | If the screen program fails, the throttle keeps its last position: see sentence 7. Set the fallback of this output to "Value" with the position for idle. |
