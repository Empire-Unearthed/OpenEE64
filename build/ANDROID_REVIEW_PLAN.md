# Android PR review: plan

Maintainer review of PR #4, and how each item is handled. "Done" is marked as it lands.

## Handled as asked
- Drop both `__android_log_*` calls in Error System.cpp (stderr already goes to logcat).
- `posix_spawn` returns 0 unconditionally on Android (PlatMessage.cpp).
- PlatLibrary.cpp keeps the first `dlerror()`; docs say a mod's native module must be built into the APK.
- Remove `port:` tags from Android code.
- Platform helpers lose the `EE` prefix, in an anonymous namespace.
- `<android/native_window.h>` moves to the includes at the top of GX.cpp; a local struct instead of a function-static.
- GX backend comment names Android.
- Drop `SDL_OPENGLES` and `-lGLESv2 -lEGL`; manifest requires Vulkan, drops GLES.
- One default controls layout, not two.
- Mixer `PIMIsValid`: drop the early return (needs a phone test).
- DEVIATION comments and docs/DEVIATIONS.md entries for camera, effects, pointer, focus loss.

## Handled as settings, not fixed values
- Field of view: config.ini setting, Max Zoom respected, Android default on (comfort), desktop stays Hor+.
- Effects: Android defaults in the settings table (`DEVIATION (Android)`), player can change them; no clamp in GXEffects.
- Pitch: dropped; `ZoomStyle=2` in Android's default config.
- Pointer speed: the original-accurate formula moves to the Java overlay as the default sensitivity.
- Focus loss: `PlatWindowMinimizeInBackground` does nothing on Android.

## Later steps
- Input through SDL's `onNativeMouse` / `onNativeKeyDown` (test free look, wheel, Ctrl+Shift).
- Folder moves (`src/Platform/Android/`, `installer/android/`), Java package rename to `net.openee64.game`.
- Cursor split (`PlatCursor.cpp`), `PlatStackCapture`, `blast.library()` target, GX `Present` generalisation.
- Cross-platform changes as their own PR: PlatThread events, swap-chain order, `ma_device_stop`; `IsSrgb()`, `theThis`.

## Pushed back
- Fetch scripts for NDK/SDK/CPython on every host: follow-up PR (wgpu fetch first).
- GX `Present` generalisation: only in the cross-platform PR, desktops untested by us.
- GL fallback and 32-bit (armv7): out of scope, arm64 + Vulkan only.
