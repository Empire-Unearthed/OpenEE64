# tools/harness: the live-game test harness

A port of the `empire_earth` reconstruction's `tools/boot` (the headless live-game harness: staging, the debugger
harness `exe_boot.c`, exercises, telemetry, AI games, the human driver and per-PT differential tooling) for this
repository's builds. The reconstruction's version runs the original game or a VC6 full link next to the retail DLLs,
reads memory at VC6 offsets, and binary-patches the images for the VM. Here:

- **The build under test** (`hbuild.py`): a test-profile build of the one static exe
  (`python -I build.py --test-profile windowed-software` -> `build/clang-test/exe/EE-AOC.exe`). The windowed and
  software-display policy (for the T&L renderer: the RGB software device) is compiled in, `WinMain` loads the
  presentation bridge, and the functions the harness hooks are kept out of line. The game's own mixer runs (on
  miniaudio's null device when the machine has no audio output).
- **Offsets by member name** (`layout_gen.py`, `layout.py`): the build's record layouts (clang's dumps;
  `build.py` writes `<build>/layout.json`). `layout.off(cls, vc6_offset)` translates any of the reconstruction
  harness's VC6 offsets through the frozen VC6 layout `vc6_layout.json.gz`.
- **One image**: the engine, the renderer and the runtime are inside the exe, so every hook is an exe address from
  its map. The presentation bridge (`TestPresentation.dll`) gets the build's offsets, `ShowScene`'s RVA and the
  engine members it calls (`bridge_syms.h`, written at build time). `exe_boot.c --static-exe` arms the engine's
  `ESRecordNativeError`, the static runtime's `abort`, the RNG trace and the renderer checkpoints in the exe. The
  time shim renames the exe's WINMM import; the RDP mode proxy renames the exe's DDRAW import.

```
python -I build.py --test-profile windowed-software
python -I tools/harness/game_session.py --exercise tour [--play-seconds 120] --timeout 480000
python -I tools/harness/game_session.py --exercise ai-game --ai-players 2 --map-size Small --difficulty Hard \
       --max-game-seconds 600 --time-factor 32 --no-render --seed 2 --pt-rate 40 --timeout 2400000
```

The tour and random-game exercises check the rendering of the gameplay frame and (from `--play-seconds 10`) of
the play frame: the game view must be lit and varied, the mini map must show terrain
(`session_exercise.check_rendering`, thresholds in docs/PORT_LEARNINGS.md "x87 range"; evidence `rendering.json`).
`EE_GX_STATS=<n>` in the environment makes GX log a summary of the 3D draws every n scenes (debug strings in the
session log).

Requirements: the two game installs (Art of Conquest and the original Empire Earth; only read), MSYS2
`mingw-w64-x86_64-gcc` (`C:\msys64\mingw64`; the debugger harness `exe_boot.exe`, the bridge and the time shim are
built with it), pip `pefile capstone`.

**Data and settings.** Every run stages the unified data tree of `tools/open_data.py` (built from the installs into
`build/open_data/` the first time; hard links, the folders the game writes into are copied): by default the binary
tree (`tree-binary`: the .dat/.cem/.sst/.tga as shipped, loose), with `EE_HARNESS_OPEN_DATA=1` (or
`EE_HARNESS_TEXT_DB=1 EE_HARNESS_OPEN_ASSETS=1`) the open one (`tree`: db text, glTF, PNG; `EE_HARNESS_OPEN_DATA=DIR`
names another tree). No data.ssa and no original install is staged. The game's settings are a fresh `config.ini` in
the stage per run, holding the run's pins (`Game Bit Depth = 32`, `--pt-rate`); the file the game leaves is kept as
`build/boot/<stage>.session.config.ini`. The game uses no registry: `exe_boot.c` stops a run on any registry write.

**x86_64 only.** The exe and every harness piece are x86_64 (`hbuild` refuses another image; `--x64` is accepted and
ignored). The harness names the game's symbols by their x64 decorations (`?gWorld@@3VEEWorld@@A`,
`?Enter@TSCriticalSection@@QEAAXXZ`, `GXTestReadFrame`). Offsets come from the build's `layout.json` (`hbuild`
checks it has 8-byte pointers). Exe addresses are passed as RVAs, so an ASLR image works too. `--pt-sync` stops the
game at the start of each PT for `differential/record.py`; the reconstruction's C hasher and PT watch (`--pt-hash`,
`--pt-watch`: VC6 layouts with 32-bit pointers) are refused.

**The original against a build, PT by PT** (`differential/`). The original image and a build hold the same game
state in different layouts (VC6 with 32-bit pointers and Dinkum containers; x86_64 with MSVC's STL), so their records
are made of members, not of bytes:

- `fields.py`: the recorded classes' members by name, type and offset in either layout (the build's types from clang's
  record-layout dump, the VC6 offsets from `vc6_layout.json.gz`).
- `record.py`: the per-PT recorder. The harness debugger stops the game at the start of every PT (`--pt-sync`) while
  it reads the clock, the players, their units with their waypoints, the units' statistics and the terrain's heights.
  One line per PT: a hash of the whole-number
  state and, apart from it, a hash of the floating-point state (a rounding difference shows in `float` alone until it
  changes a decision; then `whole` moves). Snapshots hold the raw objects. It reads the original (no `--map`) or a
  build (`--map`), so the two streams compare line for line.
- `cross.py A B`: the first PT each column differs at, then, from the snapshots, every differing member by object and
  name (floats with their distance in units in the last place).

```
# this fork's build (quiet: nothing shown, nothing heard; --instance K runs several at once)
python -I tools/harness/game_session.py --quiet --lockstep --exercise ai-game --ai-players 2 --map-size Small \
       --difficulty Hard --max-game-seconds 600 --time-factor 32 --no-render --seed 2 --pt-rate 40 \
       --diff-stream auto [--diff-snapshot-every 1 --diff-stop-after 140] --timeout 2400000
# the original, in a checkout of the reconstruction (its tools/boot session starts this recorder in place of its own:
# EE_DIFF_SAMPLER is a local addition to its differential/session_hook.py)
EE_HUMAN_LOCKSTEP=1 EE_DIFF_SAMPLER=<this repo>/tools/harness/differential/record.py \
python -I tools/boot/game_session.py --original --exercise ai-game ... the same pins ... \
       --diff-stream auto --diff-hasher python --human-script <a comment-only file> --timeout 2400000
python -I tools/harness/differential/cross.py <original evidence dir> <build evidence dir> [--pt N] [--all]
```

**Empire Earth's exe with mods on.** A test build of Empire Earth (`build.py --game ee --test-profile
windowed-software` -> `build/clang-ee-test`, with the native modules and mod folders the build makes for its exe in
`build/clang-ee-test/mods`) is staged with `--build-dir build/clang-ee-test --as-built` under its own file name,
`Empire Earth.exe` (a native module imports from the program by that name and is refused under another; without
`--as-built` every build is staged as `EE-AOC.exe`, as the probes of `tests/` are built for). `--mod FOLDER`
(repeatable) copies the build's mod folder (`<build>/mods/FOLDER`, or a path) into the stage's `Mods` folder, over what
the data tree has there under that name (`EE_HARNESS_OPEN_DATA=DIR` stages DIR's root folders, `Mods` among them), and
switches it on (`[Mods]FOLDER=1`); its native module must name the staged program as the one it imports from.
The recorder hashes the same members for either game: those of the original's record (`fields.reference`: retail Art
of Conquest's layout with Art of Conquest's types), read by name where Empire Earth's layout has them, so `cross.py`
compares Empire Earth's exe with the Art of Conquest mod against the retail Art of Conquest record and against a
record of the Art of Conquest build. `fields.py --build build/clang-ee-test --reference` lists, offline, the recorded
members a build lacks or holds in another form (none that the hashes take may be among them, or `record.py` stops;
the build's own members the reference has none of are listed and left out of the hashes).
The ai-game exercise's last epoch is the last line the lobby lists (`185=#-1`): Space Age with Art of Conquest's data,
Nano Age without.

```
python -I tools/harness/game_session.py --build-dir build/clang-ee-test --as-built --mod "Art of Conquest" \
       --quiet --lockstep --exercise ai-game ... the same pins ... --diff-stream auto --timeout 2400000
```

`--lockstep` (`lockstep.py`): the reconstruction's CT gate, kept by the debugger from outside the game: the server's
send thread enters `SendCommunicationsTick` only when physics has executed every PT already sent. `--quiet`
(`quiet.py`): the game runs on a desktop of its own (no window shown, no focus or pointer taken) with the sound and
music volumes pinned to 0.

**Self test** (no game; ~1 min): `python -I tools/harness/selftest/selftest.py` runs 40 guard cases (every guarded API:
files, registry, windows, processes, display, sockets, the test interventions) under `exe_boot.exe` and checks each
case's decisions and STOP, then the time shim, the bridge, the telemetry probe and the session plumbing on small x64
exes. It writes only below `build/boot/selftest*`, `build/boot/windowed_o_32` and
`HKCU\Software\EE-harness-selftest*`.

**Linux and macOS** (`posix_game.py`): neither the debugger harness nor the bridge exists there; the game carries the
bridge's UI fixture itself (`src/Empire Earth/Empire Earth/EETestFixture.cpp`, on only when `EE_TEST_UI` names a
directory) with the same ui-state.txt / test.command formats plus game telemetry. `posix_game.py --exercise
menu|random-game|ai-game` reuses ai_game.py's lobby options and dismiss table, plays in real time (no time shim; the
lobby's Very Fast speed), writes the game's settings to its own config.ini (`EE_CONFIG`) and, on macOS, captures the
game window (`macos_window.swift` + `screencapture -l`). See its docstring.

**The same game on two systems** (`posix_game.py --seed N --pt-rate N --sync`, `differential/sync_compare.py`): where
no debugger can read the game, the game writes the record itself. With `EE_TEST_SYNC` set it writes one line per
physics tick holding its own out-of-synch checksum of everything that checksum covers (units with positions, goals
and area effects, air traffic, the map, the calamities), the random seed and the unit count; `EE_TEST_SEED` pins the
start seed from inside (both in EETestFixture.cpp, on every system). Two builds that play the same game write the
same lines; `sync_compare.py A B` names the first tick and column that differ. A Windows run under the debugger
harness with `EE_TEST_SYNC` set gives the reference, checked against the original in the same run by `record.py`.

## Status

| Part | State |
|---|---|
| staging, registry, `exe_boot.c`, presentation bridge, silent mixer, RDP proxy, telemetry (`game_state_probe.py`), `--exercise tour/settings/random-game`, `--play-seconds` | ported |
| `--exercise ai-game`, `--time-factor`/`--no-render` (time shim), `--seed`, `--no-human-defeat` | ported |
| all of the above, x86_64 only | self-tested; tour + 120 s play and the seeded 2-AI game pass |
| `--pt-sync`, `differential/fields.py`, `record.py`, `cross.py` (the original against a build by member name), `--lockstep`, `--quiet` | here; the original and a build compare PT by PT: eight set-ups (248,101 PTs) identical in every recorded member (docs/BUILD.md, "Floating point") |
| `--as-built`, `--mod`, the recorder by the reference's members in an Empire Earth build | here; read and checked offline (`fields.py --reference`), never run with a game |
| `human/` (`human_input.c`: ~90 offsets, Dinkum deque internals read raw) and so `--human-script` | not yet |
| `differential/` `layout.py`, `ptsync.h`, `ai_layout.py`, `sampler.py`, `compare.py`, `dump.py` (the reconstruction's VC6-layout recorder, C hasher and AI column) | not ported; `record.py` records neither the AI objects nor the members of standard containers other than the waypoints |
| `mp_game.py`, `save_load.py`, `scenario_game.py`, `synth_scenario.py`, `game_batch.py`, `play.py` | not yet (they still name i686 symbols and VC6 addresses) |
| `ubsan_minimal.c` | the recovering handlers of `build.py --sanitize-null` builds |

`fulllink_locator.py` and `windowed_overlay.py` remain only for their helpers (`LinkMap`, `test_output`).
