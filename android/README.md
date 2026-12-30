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
  home app. After a crash tap the icon.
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

The app does not install the RT firmware. The RT must have one from the same state of
the sources: RT and UI of different builds do not work together.

The APK is `edgetx-AX12.apk` in `OUT`; use a new `OUT` when changing `ABI` or `API`.

All files of the app (SD card and settings) are in `/sdcard/EdgeTX`. Android asks once
for the permission "Storage". On Android 10 and later the app cannot use this folder:
there the files are in `/sdcard/Android/data/org.edgetx.radio/files`.

The Android Back button works as the EXIT key: a short press goes back, a long
press closes a Lua script. The key state is polled, so a press and release
within one frame are lost; this affects `adb shell input keyevent 4` and can
affect the Back gesture. The navigation bar button works.

**Once after the installation, by hand:**

- Calibrate the sticks: Radio Setup, Hardware, Calibration. RF stays off as long as the
  sticks have the default calibration, also after an update from an older version.
- Set the baud rate of the internal module to 1.87M: Radio Setup, Hardware.
- Exempt the app from the battery optimisation, in the settings of Android.
- Set the alarm volume in the settings of Android: EdgeTX plays its sounds with it.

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
