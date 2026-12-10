# Android port (arm64)

The game builds for `android-arm64` (API 26+, Vulkan through wgpu-native) with `tools/xbuild.py`, and
`installer/android_apk.py` packs it into an APK without Gradle. It plays on a phone with an on-screen, fully editable
touch-controls overlay. It started as the empire_earth_next Android port (Protryon/empire_earth_next#3), applied to
OpenEE64 and adapted to it. Windows, Linux and macOS behave as before except where "Shared code" says otherwise.

## What is in it

| Part | Where |
|---|---|
| Build target `android-arm64` (NDK clang, SDL3 and wgpu-native static, `libmain.so`) | `tools/xbuild.py` |
| APK packer (javac, d8, aapt2, zipalign, apksigner; the setup on the phone, or a bundled data root) | `installer/android_apk.py` |
| The setup on the phone: the installer run by an embedded CPython in a process of its own | `installer/android/` (`android_setup.py`, `eesetup.c`), `Setup.java`, `installer/make_kit.py --platform android` |
| Mods' native modules loaded from the APK's lib folder (`libmod_<name>.so`) | `src/Platform/Posix/PlatLibrary.cpp` |
| `SDL_main` entry, data root, the pointer's platform calls and state, typed text | `src/Platform/Android/PlatAndroid.cpp` |
| Activity, launcher (unpacks the data on first run), touch controls, their editor and presets, the pointer view (Java) | `src/Platform/Android/` (`java/`, `assets/`, `presets/`, `AndroidManifest.xml`) |
| Android native window as a wgpu surface (`PLAT_NATIVE_ANDROID`) | `include/platform/PlatWindow.h`, `PlatWindow.cpp`, `GX.cpp` |
| Sound: miniaudio AAudio, OpenSL ES fallback | `ee_miniaudio.h`, `Mixer.cpp` |
| bionic gaps: `funopen` for `fopencookie`, no `posix_spawn` on API 26 | `PlatFile.cpp`, `PlatMessage.cpp` |

## Shared code: what changes on every platform

Changes every platform gets:

* **Event waits** (`PlatThread.cpp`, POSIX). Each waiting thread sleeps on a condition of its own, and a set wakes only
  the threads waiting on that event (one shared condition woke every waiter on every set: most of the kernel time on
  the phone). `tests/platform/plat_test.cpp` ("event waits") checks who a set wakes and that no wake is lost.
* **The swap chain** (`GX.cpp`). Its format is a plain one, never sRGB while a plain one is offered
  (`GXChooseSwapFormat`, checked by `tools/gx_test`). The window's native handles are taken again every frame, and
  the surface is made again when they change or it is lost (any other failed frame configures it again): Android gives the
  window new handles when the app comes back from the background.
* **The mixer** (`Mixer.cpp`). `ma_device_stop` before `ma_device_uninit`, so the callback has finished first.
* **The call stack** (`PlatStackCapture`). Linux and Android walk it with the unwinder (`_Unwind_Backtrace`), which
  bionic has on every API level and which allocates nothing while the game aborts; macOS keeps `backtrace()`, as
  its unwinder stops short of `main` in some frames.

What else is outside Android-only files:

1. **Build tool** (`xbuild.py`). Adds the `android-arm64` target, and `toolchain/pytools/bin/ninja.exe` as one more
   place to find ninja. On Android a mod's native module links against `libmain.so`, the game's library there.
2. **Installer** (`installer/setup_core.py`, `installer/make_kit.py`, `tools/eedata/blast.py`). `android` is one more
   platform name; `make_kit.py --no-movie-converter` leaves ffmpeg out and the movies step then leaves the movies out
   when the kit has no converter; `blast.build(target)` cross-compiles the unpacker. Desktop installs do what they did.
3. **The platform functions** (`PlatStackCapture`, `PlatMessage.h`, one per platform) and the SDL cursor calls moved
   from `PlatWindow.cpp` into `src/Platform/SDL/PlatCursor.cpp`, which the Android build leaves out.
4. **Settings** with Android defaults (`EEGraphicsEffects.cpp`, `EEPreferences.cpp`): see `docs/DEVIATIONS.md`.

Everything else is `#ifdef __ANDROID__`, or Android-only files.

## Android-only behaviour

* **Pointer** (`PlatAndroid.cpp`, `CursorView.java`). Android shows no system pointer without a physical mouse. The
  game's system-pointer calls (`PlatCursorCreate/Set/Show`, from `RTSMouse::UpdateSystemPointer` and the lobby's
  `PlatCursor`) therefore keep the pointer's shape in `PlatAndroid.cpp`, where they would become an SDL cursor on a
  desktop. A `View` over the game draws it.
  - The view redraws at the screen's refresh rate, not the game's frame rate, so the pointer moves smoothly even when
    the game is slow; a shape change still comes with the game's frame, as with a desktop cursor.
  - The game code is the same as on desktop.
* **Pointer speed** (`NativeInput.java`). The touch controls move the pointer as the original moved it for a
  mouse's raw motion at the default Mouse Sensitivity: (0.3125 + 1/16) x 4 = 1.5 pixels per pixel of finger motion,
  times the controls' own Cursor sensitivity. It belongs to the controls, as a desktop's pointer speed belongs to
  the OS, so the game's Mouse Sensitivity setting does not change it.
* **Camera** (`EEPreferences.cpp`). The field of view is Hor+, as on every platform. `ZoomStyle` defaults to 2,
  the isometric zoom, which looks down 35 degrees at every zoom (F2 changes it, as on desktop).
* **3D effects** (`EEGraphicsEffects.cpp`, `EEPreferences.cpp`). Their config.ini defaults are 0 on Android:
  Anti Aliasing, Ambient Occlusion, Pixel Lighting, Fire Light, Shadow Quality. They lost the GPU device on a
  Mali-G76 as a game's first frames were drawn. config.ini lists them, and a player can turn each on. Water
  Reflections is on, as everywhere: the frame's terrain and models drawn again into a picture of half the view's size
  each way, only while water is in view. It has not been run on a phone yet; 0 turns it off.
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

`src/Platform/Android/java/net/openee64/game/controls` draws the overlay and sends its mouse and keys through SDLActivity's own entry points
(`onNativeMouse`, `onNativeKeyDown`, `onNativeKeyUp`), so the game's own input path is unchanged. Buttons, sticks, a trackpad-style pointer, key combinations, the mouse
wheel and a keyboard (chat) button are widgets in a profile the player edits on the phone. Cursor speed,
finger-speed acceleration and an optional gyro are in the settings dialog.

* **Overlapping buttons.** One finger presses every key, mouse button and modifier under it, modifiers first, so
  overlapping Ctrl and Shift give Ctrl+Shift. Sticks and the editor, keyboard and gyro buttons stay single.
* **Presets.** The editor's Presets button lists ready-made layouts, each with an explanation for the player.
  - Built-in presets ship from `src/Platform/Android/presets/*.json`. The player's own presets, made with "Save this layout as a
    preset", go to `files/Presets/` on the phone.
  - A preset is a normal profile, with the explanation in `meta.description`. To ship a preset, `adb pull` it into
    `src/Platform/Android/presets/`.
  - Applying a preset can be undone, and keeps the player's own cursor and gyro settings unless they ask for the
    preset's.
* **First run.** A first run starts from `presets/default.json`, the Presets tab's Default. `EEPresets.java` has the Add menu's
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

Needs, under `toolchain/` (git-ignored):

* `android-ndk-r27c` (the SDK's `ndk;27.2.12479018`), for the machine that builds (`xbuild.py` takes its
  `prebuilt/windows-x86_64`, `linux-x86_64` or `darwin-x86_64` tools).
* `android-sdk` with `build-tools;35.0.0` and `platforms;android-34` (cmdline-tools' `sdkmanager`), and a JDK on
  `PATH`. A link to an SDK installed elsewhere will do, as CI's is (`.github/workflows/ci.yml`, "Android NDK and SDK").
* `wgpu/android-aarch64` (the wgpu-native `android-aarch64` release, the same pin as the other targets, headers and
  library) and `python-android-dl/prefix` (python.org's CPython 3.14 Android build for aarch64; only `--setup` needs
  it): `python -I tools/fetch_posix.py android`, sha256-pinned like the other downloads.
* `android-debug.keystore`: made by `android_apk.py` on its first build when it has no release key.

`--version 1.0.6` stamps the app's version name, and its versionCode is the history's count of commits, so a later
develop build or release always installs over an earlier one (CI's checkouts are whole for it). With
`EE_ANDROID_KEYSTORE` (and `EE_ANDROID_KEYSTORE_PASSWORD`, `EE_ANDROID_KEY_ALIAS`, `EE_ANDROID_KEY_PASSWORD`) the APK is
signed with the release key. Android installs an update only over the same key: an APK of the other key means
uninstalling first, which deletes the game set up on the phone and its saved games.

```
python -I tools/xbuild.py sdl3 --target android-arm64                    # once
python -I tools/xbuild.py game --target android-arm64 --game ee -j 10    # -> build/xbuild/android-arm64/game/libmain.so
python -I installer/android_apk.py --setup                                  # -> build/android/openee64.apk, no data
python -I installer/android_apk.py --root PATH/TO/DATA-ROOT                  # personal: a data root bundled
python -I installer/android_apk.py --no-data                                 # code only; push the data by hand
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

Not tested: other GPUs and devices, tablets, a phone and a PC in one multiplayer game, the movie player. The review's
changes after that test (the swap chain's handling made general, the stack walk shared with Linux and macOS, the
settings and the typed text) have not been run on a phone. CI builds the APK on every push (`ci.yml`: develop's
signed with the release key, a pull request's with a debug key), and a release carries one (`release.yml`); no
runner can run it. There is no Gradle
project.
