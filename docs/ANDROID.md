# Android port (arm64)

The game builds for `android-arm64` (API 26+, Vulkan through wgpu-native) with `tools/xbuild.py`, and
`tools/android_apk.py` packs it into an APK without Gradle. It plays on a phone with an on-screen, fully editable
touch-controls overlay. It started as the empire_earth_next Android port (Protryon/empire_earth_next#3), applied to
OpenEE64 and adapted to it. Windows, Linux and macOS behave as before except where "Shared code" says otherwise.

## What is in it

| Part | Where |
|---|---|
| Build target `android-arm64` (NDK clang, SDL3 and wgpu-native static, `libmain.so`) | `tools/xbuild.py` |
| APK packer (javac, d8, aapt2, zipalign, apksigner; the setup on the phone, or a bundled data root) | `tools/android_apk.py` |
| The setup on the phone: the installer run by an embedded CPython in a process of its own | `android/setup`, `android/native/eesetup.c`, `Setup.java`, `installer/make_kit.py --platform android` |
| Mods' native modules loaded from the APK's lib folder (`libmod_<name>.so`) | `src/Platform/Posix/PlatLibrary.cpp` |
| `SDL_main` entry, data root, JNI input bridge, the pointer's platform calls | `src/Platform/SDL/PlatAndroid.cpp` |
| Activity, launcher (unpacks the data on first run), touch controls, their editor and presets, the pointer view (Java) | `android/` |
| Android native window as a wgpu surface (`PLAT_NATIVE_ANDROID`) | `include/platform/PlatWindow.h`, `PlatWindow.cpp`, `GX.cpp` |
| Sound: miniaudio AAudio, OpenSL ES fallback | `ee_miniaudio.h`, `Mixer.cpp` |
| bionic gaps: `funopen` for `fopencookie`, no `backtrace` or `posix_spawn` on API 26 | `PlatFile.cpp`, `Error System.cpp`, `PlatMessage.cpp` |

## Shared code: what changes on every platform

These are the only changes not behind `__ANDROID__`. Each was needed on the phone and keeps desktop behaviour.
Please check them first.

1. **Swap-chain format** (`GX.cpp`). The game's colours are already gamma encoded, so an sRGB swap chain encodes them
   twice (washed out, grey blacks). When BGRA8Unorm was missing, the first offered format was used, and Android's
   Vulkan offers RGBA8 with the sRGB variant first. The order is now BGRA8Unorm, then RGBA8Unorm, then any non-sRGB
   format, then whatever is offered. Windows, Linux and macOS still get BGRA8Unorm, as before.
2. **Event waits** (`PlatThread.cpp`, POSIX only). All events shared one condition variable that `PlatEventSet`
   broadcast, so the world lock's frequent sets woke every waiting thread each time. On the phone that was most of
   the kernel time in a profile. Each waiting thread now sleeps on its own condition, registered with the events it
   waits on, and a set wakes only those threads.
   - The semantics don't change: `PlatEventWaitAny` still picks the lowest set event, and an auto-reset event is
     cleared by the one wait it releases.
   - A set with no waiter makes no system call. Windows has its own implementation and is unaffected.
3. **Mixer shutdown** (`Mixer.cpp`). `ma_device_stop` runs before `ma_device_uninit`, so the callback has finished
   before the device is closed. AAudio aborted without it; on desktop it does what `uninit` did anyway.
4. **Build tool** (`xbuild.py`). Adds the `android-arm64` target, and `toolchain/pytools/bin/ninja.exe` as one more
   place to find ninja. On Android a mod's native module links against `libmain.so`, the game's library there.
5. **Installer** (`installer/setup_core.py`, `installer/make_kit.py`). `android` is one more platform name, and the
   movies step leaves the movies out when the kit has no converter (only Android's has none). Desktop installs do
   what they did.

Everything else is `#ifdef __ANDROID__`, or Android-only files.

## Android-only behaviour

* **Pointer** (`PlatAndroid.cpp`, `CursorView.java`). Android shows no system pointer without a physical mouse. The
  game's system-pointer calls (`PlatCursorCreate/Set/Show`, from `RTSMouse::UpdateSystemPointer` and the lobby's
  `PlatCursor`) therefore keep the pointer's shape in `PlatAndroid.cpp`, where they would become an SDL cursor on a
  desktop. A `View` over the game draws it.
  - The view redraws at the screen's refresh rate, not the game's frame rate, so the pointer moves smoothly even when
    the game is slow; a shape change still comes with the game's frame, as with a desktop cursor.
  - The game code is the same as on desktop.
* **Pointer speed** (`RTSMouse.cpp`, `EEAndroidPointerSpeed`). The touch controls move the pointer as the original
  moved it for a mouse's raw motion: (bounds over desktop × Mouse Sensitivity + 1/16) × 4 per pixel. This is the feel
  of the empire_earth_next port.
* **Camera** (`EECameraControl.cpp`, `EEPreferences.cpp`). Settings, not fixed values (see `docs/DEVIATIONS.md`).
  config.ini `[Game]` `Wide View` is 1 by default on Android: the vertical field of view a 0.80 rad horizontal field
  gives at 1920x1080, widened to the screen's shape. Hor+ would crop a phone's height, which makes some players sick.
  Set it to 0 for Hor+, as on every other platform. `ZoomStyle` defaults to 2, the isometric zoom, which looks down
  35 degrees at every zoom.
* **3D effects** (`EEGraphicsEffects.cpp`, `EEPreferences.cpp`). Their config.ini defaults are 0 on Android:
  Anti Aliasing, Ambient Occlusion, Pixel Lighting, Fire Light, Shadow Quality. They lost the GPU device on a
  Mali-G76 as a game's first frames were drawn. config.ini lists them, and a player can turn each on.
* **Surface lifetime** (`GX.cpp`). Android destroys and recreates the `ANativeWindow` when the app goes to the
  background and on restarts, so the surface is looked up again on every present.
  - It is made again when the window changed, or when getting a frame fails.
  - Before this, a stale surface left a black screen after the player came back to the app.
* **Orientation**. Landscape only (`SDL_HINT_ORIENTATIONS`). SDL otherwise allows every orientation for a resizable
  window, which gave a portrait window when the phone was held upright at start.
* **Focus loss** (`PlatWindow.cpp`). `PlatWindowMinimizeInBackground` does nothing on Android: the editor's dialogs
  take focus, and minimising sent the player to the home screen.
* **Logging**. stdout and stderr go to logcat (tag `EE`), together with an abort's call stack and the renderer's
  `GXLog`.
* **Lockstep**. `-fsigned-char`: AArch64 Android makes a plain `char` unsigned, while x86-64 makes it signed. The
  float flags are the other targets'. A phone and a PC in one multiplayer game have not been tested yet.

## The touch controls

`android/java/net/eenext/aoc/controls` draws the overlay and sends ordinary SDL mouse and keyboard events through JNI,
so the game's own input path is unchanged. Buttons, sticks, a trackpad-style pointer, key combinations, the mouse
wheel and a keyboard (chat) button are widgets in a profile the player edits on the phone. Cursor speed,
finger-speed acceleration and an optional gyro are in the settings dialog.

* **Overlapping buttons.** One finger presses every key, mouse button and modifier under it, modifiers first, so
  overlapping Ctrl and Shift give Ctrl+Shift. Sticks and the editor, keyboard and gyro buttons stay single.
* **Presets.** The editor's Presets button lists ready-made layouts, each with an explanation for the player.
  - Built-in presets ship from `android/presets/*.json`. The player's own presets, made with "Save this layout as a
    preset", go to `files/Presets/` on the phone.
  - A preset is a normal profile, with the explanation in `meta.description`. To ship a preset, `adb pull` it into
    `android/presets/`.
  - Applying a preset can be undone, and keeps the player's own cursor and gyro settings unless they ask for the
    preset's.
* **First run.** A first run starts from `android/assets/controls-default.json`. `EEPresets.java` has the Add menu's
  hot-key entries.

## Data: the setup on the phone

OpenEE64 ships no game data, and neither does the APK built with `--setup`. Like the desktop installers, it makes the
game from the player's own Empire Earth setup program: the Empire Earth Community's, from
<https://empireearth.eu/download/>. "Empire Earth: Vanilla" (`EE_Setup.exe`) is the one to take (the installer reads that
program, as the desktop installers do); the launcher shows that page.

1. On the first start the launcher looks for an `.exe` in the app's files folder
   (`/sdcard/Android/data/net.openee64.game/files`). If there is none, it asks for the file with the system's file
   picker and copies it there.
2. It runs `installer/setup_core.py`'s install on it, as the desktop installers do: the Classic data, the game's own
   Data and Strings, the bundled mods, and Art of Conquest as a mod made from its data in the same setup program.
   The intro movies are left out: there is no movie converter for Android.
3. The setup runs in an embedded CPython (python.org's Android build, `libpython3.14.so` in the APK) in a separate
   `:setup` process (`Setup.java`, a foreground service). That process ends when the setup does, so Python never
   runs beside the game. The launcher shows the progress, deletes the setup program when the setup went well, and
   starts the game. On a failure it says why and offers to try again.

With adb, the setup program can go along with a fresh install, and the launcher picks it up by itself:

```
adb install -r build/android/openee64.apk
adb shell mkdir -p /sdcard/Android/data/net.openee64.game/files
adb push EE_Setup.exe /sdcard/Android/data/net.openee64.game/files/
```

Art of Conquest's native module is in the APK as `lib/arm64-v8a/libmod_aoc.so`: Android loads code only from the
app's lib folder, so `PlatLibraryOpen` falls back to that name when the mod folder's copy cannot be opened. A mod's
native module therefore has to be built into the APK: a mod installed later cannot bring one on Android.

### A personal APK with the data in it

For your own devices, `--root` bundles a whole data root instead, laid out the way the installer lays out an install:

1. Empire Earth (Classic) game data, built with `tools/open_data.py build ... --ee --binary --base <EE install>`.
2. `src/Empire Earth/Data`, merged into it.
3. `src/Empire Earth/Language/Strings`, as `Strings`.
4. Optionally, `mods/NeoEE`, as `Mods/NeoEE`.
5. Optionally, NeoEE's premade civilizations in `Users/default/Civilizations`. These come from a NeoEE install;
   they are the only `Users` files packed. The launcher never overwrites a file already in `Users` on the phone.

The launcher unpacks the data into the app's external files folder (`/sdcard/Android/data/<package>/files`), which
is the data root. Such an APK holds retail-derived content: keep it for your own devices.

## Building

Needs, under `toolchain/` (git-ignored; there is no fetch script yet, so it is set up by hand):

* `android-ndk-r27c`. A Windows-host NDK: the path in `xbuild.py` is the Windows prebuilt.
* `android-sdk` with `build-tools;35.0.0` and `platforms;android-34` (cmdline-tools' `sdkmanager`), and a JDK on
  `PATH`.
* `wgpu/android-aarch64`: the wgpu-native `android-aarch64` release (the same pinned version as the other targets),
  and `wgpu/x86_64/include` for the headers.
* `python-android-dl/prefix`: python.org's CPython 3.14 Android build for aarch64 (its `prefix` folder:
  `lib/libpython3.14.so`, the standard library, `include`). Only `--setup` needs it.
* `android-debug.keystore`: any debug keystore (`keytool -genkeypair ...`, alias `androiddebugkey`, password
  `android`).

```
python -I tools/xbuild.py sdl3 --target android-arm64                    # once
python -I tools/xbuild.py game --target android-arm64 --game ee -j 10    # -> build/xbuild/android-arm64/game/libmain.so
python -I tools/android_apk.py --setup                                  # -> build/android/openee64.apk, no data
python -I tools/android_apk.py --root PATH/TO/DATA-ROOT                  # personal: a data root bundled
python -I tools/android_apk.py --no-data                                 # code only; push the data by hand
adb install -r build/android/openee64.apk
```

The game build also builds the Art of Conquest mod (its module, and its data when `EE_GAME_DIR` and
`EE_BASE_GAME_DIR` name the two installs); `--setup` needs its module. The package is `net.openee64.game`.

## Status

Verified on a Redmi Note 8 Pro (Mali-G76, 2340x1080, MIUI): it installs and plays single-player, the NeoEE online
lobby's screens work with the touch pointer, sound works, and coming back from another app works.
The setup on the phone ran from the Vanilla `EE_Setup.exe` pushed with adb: it made the data (Classic, Art of
Conquest as a mod, NeoEE) in about 4.5 minutes, its process ended, and the game started into the NeoEE lobby.
Art of Conquest turned on in a game has not been played on the phone yet.

Not tested: other GPUs and devices, tablets, a phone and a PC in one multiplayer game, the movie player. CI does not
build the Android target, because it needs the Windows-hosted NDK path. There is no Gradle project.
