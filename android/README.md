# EdgeTX app for the AX12

Builds the EdgeTX native SDL target (`radio/src/targets/simu`) as `libmain.so`
and packages it with SDL's Android Java glue into an APK. LVGL renders through
SDL, and touch and keys come from SDL. On Android the app starts in kiosk mode
(radio screen only, full screen, landscape).

The app is the UI of the radio. The RT firmware runs on a processor of its own,
connected over a serial port ([radio/src/targets/ax12](../radio/src/targets/ax12/README.md)).

## Life of the app

- **Start:** it starts with the radio (`EdgeTXBootReceiver`), but only after it was
  started once by hand, and not after "Force stop". The Android launcher stays the
  home app. After a crash tap the icon. An app that carries the RT firmware does not
  start by itself while the radio has its original firmware.
- **Dark screen, or another app in front:** the UI, its link, sound and scripts go
  on, only drawing stops. `EdgeTXService`, a foreground service with a notification
  and a wake lock, keeps the process alive and awake for that. For Doze the app
  also needs the exemption from battery optimisation.
- **Shutdown and restart of Android:** the app gets up to 8 s to save.
- **End:** the process ends with the activity, because the native code can only
  start with fresh data.

## Requirements

- Android SDK with `ndk`, `build-tools` and `platforms;android-34`
  (`sdkmanager "ndk;27.2.12479018" "build-tools;34.0.0" "platforms;android-34"`)
- SDL2 source tree (2.30.x), for `android-project/.../org/libsdl/app/*.java`
- JDK, cmake, ninja, adb

## Build and install

```bash
SDL_DIR=~/Android/src/SDL2-2.30.12 android/build.sh --install
```

With `-DRT_IMAGE=<firmware.bin>` the app carries the RT firmware. Build that first,
from the same state of the sources, and keep the file outside of `radio` and `cmake`:
they count for the build identifier. The build stops if the image is damaged, for
another board or from another state of the sources.

This app offers to install the image if the RT is of another build, or if it does
not answer for 15 s. The user can also start it: Radio Setup, About EdgeTX,
"Install EdgeTX firmware". It needs the charger, 30 % battery and the left stick up.
An installation that was interrupted is started again the same way. For a radio
with its original firmware see "From the original firmware to EdgeTX".

The APK is `edgetx-AX12.apk` in `OUT`; use a new `OUT` when changing `ABI` or `API`.

The workflow "Split roles" on GitHub also builds the app, with the RT firmware inside. It is
the artifact `edgetx-ax12-app` of a run (the download needs a GitHub account). Each run
signs with a new debug key, so Android refuses it as an update of an app from another
build: uninstall that app first. On Android 9 the files in `/sdcard/EdgeTX` stay.

All files of the app (SD card and settings) are in `/sdcard/EdgeTX`. Android asks once
for the permission "Storage". On Android 10 and later the app cannot use this folder:
there the files are in `/sdcard/Android/data/org.edgetx.radio/files`.

The Android Back button works as the EXIT key: a short press goes back, a long
press closes a Lua script. The key state is polled, so a press and release
within one frame are lost; this affects `adb shell input keyevent 4` and can
affect the Back gesture. The navigation bar button works.

## From the original firmware to EdgeTX

Only with an app that carries the RT firmware (`-DRT_IMAGE`). No PC is needed.

**Read this before:**

1. This function was tested on **one radio** and with **one version of the
   bootloader** only. You use it at your own risk.
2. Do not switch the radio off, do not restart it, and do not let the battery run
   empty until the app says "Installed". In two short moments of each installation a
   loss of power leaves a radio that neither the app nor a restart can repair. Then a
   computer at the "DSC" port may help (not tested), otherwise only a debug probe on
   the opened radio. Connect the charger.
3. At any other moment an interruption can be repaired: open the app again, left
   stick up, install again.
4. No receiver may have power. RF stops, and it can start again by itself at the end.
5. Move the left stick up before the installation and leave it there until the app
   asks you to move it down. No receiver gets power before the app says "Installed".
6. "Force stop" the original app first, and do not open it during the installation.
7. The original firmware is stored only on this radio. Copy the file to a computer
   after the installation, without it there is no way back. Uninstalling the app does
   not delete it, except on Android 10 and later.

**Installation:** open the app and follow it. As long as the original app is not
stopped, our app leaves the port closed, and offers to open the page with "Force
stop". After "Force stop" it goes on by itself, also with an installation that
was already confirmed. Before the first write it reads the original firmware
twice and stores it as `/sdcard/EdgeTX/FIRMWARE/original-<crc32>.bin`. The text at
the end has the full path. The name begins with `unverified-` if the app has not
recognised the original firmware before; then it is not certain that the file is
good for the way back. If the copy fails, nothing is written.

**Copy the file to a PC** at once, for example over USB from the folder
`EdgeTX/FIRMWARE`, or

    adb pull /sdcard/EdgeTX/FIRMWARE .

It is the plain program without a header. The number in its name is its CRC-32. On
Android 10 and later uninstalling the app deletes the file. On Android 9 it stays,
but only the app can install it without a PC: keep the app as long as you may want the
original firmware back.

**Way back:** Radio Setup, About EdgeTX, "Install original firmware". The button is
there only if the app has a complete copy. Else put the file from the PC into the same
folder, with the same name, and open the page again. The warning above and the
conditions are the same: charger, left stick up, no receiver with power, a model with
"Internal RF" and "External RF" switched off. At the end open the original app; ours no
longer uses the port and does not start with the radio. If the way back was
interrupted, open our app again: after 15 s without an answer it offers both programs.

**Way back with the original app: not proven on a radio yet.** Prefer the way above:
an interruption of this one can leave a radio that only a PC or a debug probe repairs.

1. Charger connected, no receiver with power, a model with "Internal RF" and "External
   RF" switched off, the left stick up or centred. The radio needs internet.
2. Close EdgeTX with "Force stop" in the settings of Android.
3. Open the original app: System, the page of the firmware, update. It shows the
   version of the last original firmware although EdgeTX runs. The version that it
   installs can be another one.
4. Do not open EdgeTX afterwards.

**Once after the installation, by hand:**

- Calibrate the sticks: Radio Setup, Hardware, Calibration. RF stays off as long as the
  sticks have the default calibration, also after an update from an older version.
- Set the baud rate of the internal module to 1.87M: Radio Setup, Hardware.
- Exempt the app from the battery optimisation, in the settings of Android.
- Set the alarm volume in the settings of Android: EdgeTX plays its sounds with it.

**Start with the radio:** the app switches it on for itself when it is connected
to its RT firmware, and off when it finds the original firmware or the original
app is not stopped.

After switching the radio on, RF starts only when the app has started and its
warnings have ended (`docs/split-radio/differences.md`).

## SD card content

Start the app once, so that it makes its folder. Then copy the colour LCD SD
card pack, and after it `android/sdcard/*`, to `/sdcard/EdgeTX`.
`THEMES/EdgeTX/background_1280x720.png` is the EdgeTX background for the
1280x720 screen. It is rendered from `other/default_background_480x320.svg` of
the [EdgeTX SD card repository](https://github.com/EdgeTX/edgetx-sdcard) with
the crop of the shipped image:

```bash
rsvg-convert -w 1304 default_background_480x320.svg -o bg.png
convert bg.png -gravity south -crop 1280x720+0+10 +repage background_1280x720.png
```

On the desktop, `simu --kiosk` shows the same screen-only layout.
