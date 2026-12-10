#!/bin/bash
# MAIN SESSION ONLY (it starts the game in harness sessions); never given to a helper.
# The TEST ONLY mod probes of tests/ in ROOT's Empire Earth test build (build/clang-ee-test), one harness session
# each (the override probe two, the property probe three, the state probe two), then every PASS / FAIL line they
# wrote.
#   modprobe.sh ROOT INSTANCE      ROOT: a checkout of OpenEE64 (this one or a worktree); INSTANCE 1..32
# ROOT's Empire Earth test build must be built (wtgate.sh ROOT build ee): the native modules are linked against its
# exe.
#
# How the probes reach the staged game (read from the code, nothing new in the harness):
# - The game's mods folder is <data root>\Mods\ (EEModManager::Startup; the data root is the exe's folder, the stage
#   build/boot/windowed_f_INSTANCE). exe_boot.stage deletes and remakes the stage at every session and copies into it
#   every root folder of the data tree EE_HARNESS_OPEN_DATA names except Data (exe_boot.stage_tree), so the probes go
#   into a data tree of their own, modprobe_tree_INSTANCE here: the main checkout's tree-ee-binary with its Data hard
#   linked (as build/open_data/tree-ee-binary-mods is made) and a Mods folder holding the five probes.
# - A mod is switched on by its FOLDER's name in config.ini [Mods] ("<folder> = 1", EEModManager::ApplyLoadOrder), which
#   the harness writes fresh from --config-pin "[Mods]<folder>=1" (exe_boot.config_text). Each session switches on its
#   own probe only (override_over: both override probes) and pins the others to 0: the native probe started without
#   EE_TEST_NATIVE_PROBE writes a FAIL and its EEModMain gives 1 (the mod is then left out with a message box), and one
#   probe per session keeps each line attributable (the native, the property and the state probe all write "TEST ONLY
#   probe PASS|FAIL").
# - The native modules: tools/build.py --native-mod puts <out>/mods/<folder>/ (mod.ini and <Native>.dll) with
#   out = build/clang-ee-test; --native-program EE-AOC.exe because the harness stages every test build's program as
#   EE-AOC.exe (hbuild.TARGET_FILES) and the loader refuses a module stamped for another program name ("Empire
#   Earth.exe" is the --game ee default).
# - Every probe line goes to Mods\mods.log only (gModManager.Log; a native module's mLog and a script's ee.log prefix the
#   folder). Nothing of the mods goes to the debug-string stream: the session's raw log is searched too, for
#   completeness, and is expected to hold none.
#
# What each session covers:
#   native       EE_TEST_NATIVE_PROBE=1 EE_TEST_MOD_EVENT=players_created, native_probe on. Its EEModMain at startup:
#                (a) memory, heap/file imports, a FILE*; (b) a subclass of a game class; (c) dynamic_cast both ways;
#                (d) gResource read by a static initialiser; (e) gResource written; (f) mOn; (g) properties refused from
#                EEModMain. players_created is announced twice: by EE_TEST_MOD_EVENT once the scripts ran, and by the
#                short ai-game's start (EEWorld::CreatePlayers): (f)/(g) of the handler twice. (i) the game's flow:
#                the handlers of game_started (the ai-game's start, a new game: EEDataPreLoading::LoadGame) and of
#                tick_end (EEPhysics::Tick), one line each the first time, game_started before the first tick's end.
#   override     EE_TEST_OVERRIDE_PROBE=1, override_probe on: the module's four overrides (free function, constructor,
#                member function, virtual method) each called once by EETestFixtureOverrideProbe after the modules
#                started; the module's (a) lines and the fixture's four lines. A short ai-game follows (nothing more
#                of the probe runs in it).
#   override_over EE_TEST_OVERRIDE_PROBE=2, override_probe and override_probe_over on, in that order: the second
#                probe's overrides of the same four functions are laid over the first's (ee/EEModOverride.h, "several
#                mods, one function"). Each call of the fixture runs the second probe's override, whose F$next must be
#                the first probe's ((b) lines), whose F$base is the game's text ((a) lines); the fixture's four lines
#                want both changes; mods.log names the mod each override was laid over.
#   props_save   EE_TEST_MOD_EVENT=players_created, props_probe on: the script's first-run lines, the handlers of
#                players_created once after the scripts ran (call 1, outside any game) and once at the ai-game's start
#                (call 2), then the game is saved through the in-game Save screen (--save-at-pt, --stop-after-save) to
#                modprobe_props.ees. The probe's kept values (tests/props_probe/main.lua: kept_count of the game,
#                kept_rate and kept_flag of player 1, a whole number, a number, a true / false, none at 0): "new game:
#                defaults" PASS at each call, call 1's values put back at call 2 (no player_tick between: it ran
#                outside a game, and no world clear runs before a process's first game), call 2's values set, and the
#                first player_tick reads them: "SET ones of players_created call K, the last of this process". The
#                save then holds call K's values (the probe leaves them set). The game's flow: game_started once (the
#                ai-game's, after call 2), game_saving at the save (WriteSaveGame), no game_loaded.
#   props_load   props_probe on, WITHOUT EE_TEST_MOD_EVENT, the game loaded from modprobe_props.ees (--load-save):
#                players_created is not announced for a loaded game (EEModAnnouncePlayersCreated returns while
#                gLoadingSavedGame, Mods/EEModEvents.cpp; EEWorld::CreatePlayers announces it only from there), so
#                this process runs no players_created at all and sets nothing: no "new game" line and no checks' last
#                line may be in its log, and its first player_tick (announced after the load: gLoadingSavedGame is
#                false again once EEDataPreLoading::LoadGame has started the world) must read "SET ones of
#                players_created call K, which this process did not run: from the saved game", the K of props_save.
#                That is the save and the load of all three values, each type, and of a player's value by its number.
#                (Run with EE_TEST_MOD_EVENT, the switch's own call would write "new game" lines outside any game.)
#                Also "mods.log has no 'is dropped' line" (EEModKeepSavedProperties). The game's flow: game_loaded
#                once, before the first tick and with the save's values there already, and no game_started.
#   props_new    props_probe on, no EE_TEST_MOD_EVENT: a plain new game in a fresh process. Its one players_created is
#                the game's: "new game: defaults" PASS at call 1 (nothing put back), the checks' last line once, and
#                the first tick reads call 1's values, "the last of this process".
#   state_save   state_probe on (a simulation mod whose module keeps a saved state of its own, ee/EEModSavedState.h): its
#                registration from EEModMain, then the game saved as in props_save to modprobe_state.ees: the module's
#                writer called once, no reader (a new game is begun from no file).
#   state_load   state_probe on, the game loaded from modprobe_state.ees: the module's reader given the 16 bytes the
#                writer gave, no writer's call.
#   research     research_probe on (a script's, tests/research_probe): at game_started p.computer, p.epoch, p:resource,
#                p:spend, p:research of a technology and of an age, and what they refuse (ee/EEModPlayers.h); its handler
#                of age_gate lifts the age for player 1 alone, and the 50th tick of player 1 says that it was asked of
#                both players (ee/EEModEvents.h).
# NOT covered by a session (no harness code for it): a second game started in the same process after the first (the
# ai-game exercise plays one game and stops the session; every session is a fresh process, whose store starts empty).
# So "a new game starts at the defaults" is shown here only for a process's first game; that the values are let go
# between two games of one process is covered by reading alone: EEModClearPropertyValues
# (Mods/EEModProperties.cpp) is called from EEWorld::Clear (Empire Earth/EEWorld.cpp), unless a save is loading, and
# EEWorld::Clear runs when a game is left (EEUserInterface::LeaveMap, EEClearGame), a played game or a loaded one alike
# (gLoadingSavedGame is false again then). Nor is a unit's value covered: a script is given a unit's id only by a
# unit event's handler and can ask nothing of a unit (its owner, its kind, whether it is still there), so no rule
# finds one at players_created that is surely still there at the save.
#
# Logs: modprobe_build_<probe>.log, modprobe_<session>.log (the session's output), modprobe_<session>.mods.log (the
# stage's Mods\mods.log), modprobe_<session>.raw.txt (the session's raw log, debug strings included).
HERE="$(cd "$(dirname "$0")" && pwd)"   # tools/harness/gates
MAIN="$(cygpath -w "${EE_GATES_MAIN:-$(cd "$HERE/../../.." && pwd)}")"   # the checkout whose data trees and toolchain are used
S="${EE_GATES_OUT:-$(cygpath -u "$MAIN")/build/gates}"; mkdir -p "$S"   # what the gate writes
root=$1; inst=$2
case "$inst" in ''|*[!0-9]*) echo "usage: modprobe.sh ROOT INSTANCE (1..32)"; exit 2;; esac
[ "$inst" -ge 1 ] && [ "$inst" -le 32 ] || { echo "usage: modprobe.sh ROOT INSTANCE (1..32)"; exit 2; }
export PATH="/c/Program Files/LLVM/bin:/c/Program Files/7-Zip:$PATH"
export EE_TOOLCHAIN="$MAIN\\toolchain"
export EE_SDL3="${EE_SDL3:-$MAIN\\build\\xbuild\\windows-x86_64\\sdl3}"
export EE_OPEN_DATA="${EE_OPEN_DATA:-$MAIN\\build\\open_data}"
# (only the switches each session sets below)
unset EE_TEST_NATIVE_PROBE EE_TEST_OVERRIDE_PROBE EE_TEST_MOD_EVENT EE_TEST_MOD_TABLES EE_TEST_SYNC EE_TEST_REPLAY \
      EE_TEST_SEED EE_TEST_LOCKSTEP EE_DATA_ROOT
cd "$root" || exit 1

running() {
  if tasklist | grep -i -E "empire|EE-AOC"; then
    echo "REFUSED: a game process is running (above); it holds the single-copy lock. Close it and run again."; exit 3
  fi
}
running
[ -f "build/clang-ee-test/exe/Empire Earth.exe" ] || { echo "build/clang-ee-test is not built: wtgate.sh $root build ee"; exit 1; }

# ---- the native modules, for ROOT's Empire Earth test build (-> build/clang-ee-test/mods/<folder>/)
for probe in native_probe override_probe override_probe_over state_probe; do
  python -I build.py -j 6 --game ee --test-profile windowed-software --native-mod "tests/$probe" \
    --native-program EE-AOC.exe > "$S/modprobe_build_$probe.log" 2>&1
  code=$?; tail -n 1 "$S/modprobe_build_$probe.log" | cut -c1-220
  if [ $code -ne 0 ] || [ ! -f "build/clang-ee-test/mods/$probe/mod.ini" ]; then
    echo "FAILED: the native module of tests/$probe did not build ($S/modprobe_build_$probe.log)"; exit 1
  fi
done

# ---- the data tree of the probe sessions: tree-ee-binary, Data hard linked, plus Mods\ with the probes
tree="$S/modprobe_tree_$inst"
python -I - "$MAIN\\build\\open_data\\tree-ee-binary" "$(cygpath -w "$tree")" <<'EOF' || exit 1
import os, pathlib, shutil, stat, sys
src, dst = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
if not (src / "open_data.json").exists():
    sys.exit(f"{src} has no open_data.json: not a data tree")
if dst.exists():
    def writable(func, path, info):   # (a read-only link, as the stage's attrib -R is for)
        os.chmod(path, stat.S_IWRITE)
        func(path)
    shutil.rmtree(dst, onerror=writable)   # (hard links: the source tree's files stay)
dst.mkdir(parents=True)
for item in src.iterdir():
    if item.name.lower() in ("data", "mods"):
        continue
    (shutil.copy2 if item.is_file() else shutil.copytree)(item, dst / item.name)
n = 0
for f in (src / "Data").rglob("*"):
    t = dst / "Data" / f.relative_to(src / "Data")
    if f.is_dir():
        t.mkdir(parents=True, exist_ok=True)
        continue
    t.parent.mkdir(parents=True, exist_ok=True)
    try:
        os.link(f, t)
    except OSError:
        shutil.copy2(f, t)
    n += 1
print(f"data tree {dst}: {n} files of {src}")
EOF
mkdir -p "$tree/Mods"
cp -r build/clang-ee-test/mods/native_probe build/clang-ee-test/mods/override_probe build/clang-ee-test/mods/override_probe_over build/clang-ee-test/mods/state_probe "$tree/Mods/" || exit 1
mkdir -p "$tree/Mods/props_probe" && cp tests/props_probe/mod.ini tests/props_probe/main.lua "$tree/Mods/props_probe/" || exit 1
mkdir -p "$tree/Mods/research_probe" && cp tests/research_probe/mod.ini tests/research_probe/main.lua "$tree/Mods/research_probe/" || exit 1
ls "$tree/Mods"/*
treew=$(cygpath -w "$tree")
stage="$root/build/boot/windowed_f_$inst"
raw="$root/build/boot/windowed_f_$inst.session.raw.txt"
save="$S/modprobe_props.ees"

# session NAME ON_FOLDERS [extra harness args]: one short ai-game with only ON_FOLDERS switched on (one folder, or
# several in one word with spaces between; the load order is the order below; the EE_TEST_* switches come from the
# caller's environment prefix)
session() {
  local run=$1 on=$2; shift 2
  running
  attrib -R "build\\boot\\windowed_f_$inst\\*" //S //D > /dev/null 2>&1
  rm -f "$S/modprobe_$run.log" "$S/modprobe_$run.mods.log" "$S/modprobe_$run.raw.txt"
  local pins=()
  for f in native_probe override_probe override_probe_over props_probe state_probe research_probe; do
    case " $on " in *" $f "*) pins+=(--config-pin "[Mods]$f=1");; *) pins+=(--config-pin "[Mods]$f=0");; esac
  done
  echo "--- session $run ($on on)"
  EE_GAME=ee EE_HARNESS_OPEN_DATA="$treew" \
  python -I tools/harness/game_session.py --build-dir build/clang-ee-test --instance "$inst" --quiet --exercise ai-game \
    --ai-players 1 --map-size Small --difficulty Hard --lobby "185=Nano Age" --time-factor 32 --no-render --pt-rate 40 --timeout 900000 \
    "${pins[@]}" "$@" > "$S/modprobe_$run.log" 2>&1
  echo "session $run: harness exit $?"
  grep -a "AI GAME\|FAILED\|^STOP\|TEST load-save\|LOADED\|SAVE written" "$S/modprobe_$run.log" | cut -c1-200
  cp "$stage/Mods/mods.log" "$S/modprobe_$run.mods.log" 2>/dev/null || echo "session $run: no Mods\\mods.log in $stage"
  cp "$raw" "$S/modprobe_$run.raw.txt" 2>/dev/null
}

EE_TEST_NATIVE_PROBE=1 EE_TEST_MOD_EVENT=players_created session native native_probe --max-game-seconds 30
EE_TEST_OVERRIDE_PROBE=1 session override override_probe --max-game-seconds 30
EE_TEST_OVERRIDE_PROBE=2 session override_over "override_probe override_probe_over" --max-game-seconds 30
rm -f "$save"
EE_TEST_MOD_EVENT=players_created session props_save props_probe --max-game-seconds 120 --save-at-pt 400 \
  --stop-after-save --save-out "$(cygpath -m "$save")"
if [ -s "$save" ]; then
  session props_load props_probe --max-game-seconds 40 --load-save "$(cygpath -m "$save")"
else
  echo "session props_load: not run, props_save wrote no $save"; rm -f "$S/modprobe_props_load.mods.log" "$S/modprobe_props_load.raw.txt"
fi
session props_new props_probe --max-game-seconds 40
state_save="$S/modprobe_state.ees"; rm -f "$state_save"
session state_save state_probe --max-game-seconds 120 --save-at-pt 400 --stop-after-save --save-out "$(cygpath -m "$state_save")"
if [ -s "$state_save" ]; then
  session state_load state_probe --max-game-seconds 40 --load-save "$(cygpath -m "$state_save")"
else
  echo "session state_load: not run, state_save wrote no $state_save"; rm -f "$S/modprobe_state_load.mods.log" "$S/modprobe_state_load.raw.txt"
fi
session research research_probe --max-game-seconds 60

# ---- the lines
pat='TEST ONLY (override )?probe (PASS|FAIL)'
bad=0
lines() { tr -d '\r' 2>/dev/null < "$1" | grep -a -E "$pat"; }
count() { tr -d '\r' 2>/dev/null < "$1" | grep -a -c -E "$2"; }
# need RUN WHAT MIN PATTERN: a line the probe writes when the path ran, at least MIN times
need() {
  local n; n=$(cat "$S/modprobe_$1.mods.log" 2>/dev/null | tr -d '\r' | grep -a -c -E "$4")
  [ "$n" -ge "$3" ] && return
  echo "MISSING $1: $2 ($n line(s), want $3)"; bad=1
}
# none RUN WHAT PATTERN: a line the probe must not write in that session
none() {
  local n; n=$(cat "$S/modprobe_$1.mods.log" 2>/dev/null | tr -d '\r' | grep -a -c -E "$3")
  [ "$n" -eq 0 ] && return
  echo "UNEXPECTED $1: $2 ($n line(s), want none)"; bad=1
}
for run in native override override_over props_save props_load props_new state_save state_load research; do
  echo "=== $run: $S/modprobe_$run.mods.log"
  lines "$S/modprobe_$run.mods.log"
  echo "=== $run: debug strings ($S/modprobe_$run.raw.txt)"
  lines "$S/modprobe_$run.raw.txt"
  grep -a -E "announced, [0-9]+ handler|NOT RUNNING|is dropped|native module .* (started|overrides)" \
    "$S/modprobe_$run.mods.log" 2>/dev/null | tr -d '\r'
  if grep -a -q "is dropped" "$S/modprobe_$run.mods.log" 2>/dev/null; then echo "MISSING $run: a saved property was dropped"; bad=1; fi
done
need native "EEModMain's last line" 1 'native_probe: TEST ONLY probe (PASS|FAIL) [0-9]+ of the probes failed'
need native "the handler of players_created (EE_TEST_MOD_EVENT, game start)" 2 "TEST ONLY probe (PASS|FAIL) \(f\) the game called"
need native "the handlers of game_started and tick_end taken" 1 \
  'native_probe: TEST ONLY probe PASS \(i\) the host.s mOn: game_started taken, tick_end taken'
need native "the handler of game_started (the ai-game's start), before any tick's end" 1 \
  'native_probe: TEST ONLY probe PASS \(i\) the game called the module.s handler of game_started, before any tick'
need native "the handler of tick_end, game_started heard before the first" 1 \
  'native_probe: TEST ONLY probe PASS \(i\) the game called the module.s handler of tick_end, game_started heard before'
need override "the module's overrides called" 4 'override_probe: TEST ONLY override probe (PASS|FAIL) \(a\) the override of'
need override "the fixture's four calls, overridden" 4 'TEST ONLY override probe (PASS|FAIL) the .*; overridden\)'
need override_over "the second probe's overrides called, the first's underneath" 4 'override_probe_over: TEST ONLY override probe (PASS|FAIL) \(b\) the override laid over'
need override_over "the first probe's overrides called from the second's" 4 'override_probe: TEST ONLY override probe (PASS|FAIL) \(a\) the override of'
need override_over "the fixture's four calls, overridden twice" 4 'TEST ONLY override probe (PASS|FAIL) the .*; overridden twice\)'
need override_over "the log naming what each override was laid over" 4 'override_probe_over: its native module overrides .*, over the override of'
need props_save "the handler's last line (EE_TEST_MOD_EVENT, game start)" 2 'props_probe: TEST ONLY probe (PASS|FAIL) [0-9]+ of the probes failed'
# (the kept values: tests/props_probe/main.lua's second part)
need props_save "the kept values at their defaults at each players_created (call 1 and the game's)" 2 \
  'props_probe: TEST ONLY probe PASS new game: defaults \(players_created call [0-9]+:'
need props_save "call 1's values put back at the game's players_created (call 1 ran outside a game)" 1 \
  'props_probe: TEST ONLY probe \(players_created call 1 ran outside a game, no player_tick since'
need props_save "the first tick reading the values the game's players_created set" 1 \
  'props_probe: TEST ONLY probe PASS first tick: kept values are the SET ones of players_created call [0-9]+, the last of this process'
k=$(tr -d '\r' < "$S/modprobe_props_save.mods.log" 2>/dev/null | grep -a -o -E \
  'PASS first tick: kept values are the SET ones of players_created call [0-9]+, the last' | head -n 1 | grep -o -E 'call [0-9]+' | cut -c6-)
need props_load "the first tick reading props_save's values (call ${k:-?}), set by no players_created of this process: the save and the load" 1 \
  "props_probe: TEST ONLY probe PASS first tick: kept values are the SET ones of players_created call ${k:-NONE}, which this process did not run: from the saved game"
none props_load "a new game's line (players_created is not announced for a loaded game)" 'new game: '
none props_load "the checks' last line (players_created is not announced for a loaded game)" 'TEST ONLY probe (PASS|FAIL) [0-9]+ of the probes failed'
# (the game's flow: tests/props_probe/main.lua's third part)
need props_save "game_started, after the game's players_created and before the first tick" 1 \
  'props_probe: TEST ONLY probe PASS game_started: heard after players_created call [0-9]+ and before the first tick'
need props_save "game_saving, before the save" 1 \
  'props_probe: TEST ONLY probe PASS game_saving: heard before the save, in a game that runs'
none props_save "game_loaded (a new game)" 'TEST ONLY probe (PASS|FAIL) game_loaded'
need props_load "game_loaded, before the first tick, the save's values there" 1 \
  'props_probe: TEST ONLY probe PASS game_loaded: heard before the first tick, the kept values the save.s already'
none props_load "game_started (a loaded game announces game_loaded alone)" 'TEST ONLY probe (PASS|FAIL) game_started'
need props_new "game_started, after the game's players_created and before the first tick" 1 \
  'props_probe: TEST ONLY probe PASS game_started: heard after players_created call 1 and before the first tick'
none props_new "game_loaded (a new game)" 'TEST ONLY probe (PASS|FAIL) game_loaded'
need props_new "the kept values at their defaults at the new game's players_created" 1 \
  'props_probe: TEST ONLY probe PASS new game: defaults \(players_created call 1:'
none props_new "a value put back (no players_created outside a game without EE_TEST_MOD_EVENT)" 'ran outside a game'
need props_new "the handler's last line (game start)" 1 'props_probe: TEST ONLY probe (PASS|FAIL) [0-9]+ of the probes failed'
need props_new "the first tick reading the values the game's players_created set" 1 \
  'props_probe: TEST ONLY probe PASS first tick: kept values are the SET ones of players_created call 1, the last of this process'
for run in props_save props_load props_new; do
  none "$run" "a first tick that is not the SET values" 'TEST ONLY probe FAIL first tick'
done
# (a module's own saved state: tests/state_probe)
need native "mKeepSavedState refused for a cosmetic mod" 1 \
  'native_probe: TEST ONLY probe PASS \(h\) from EEModMain of a cosmetic mod: mKeepSavedState refused'
need state_save "mKeepSavedState: no writer refused, the two taken, a second refused" 1 \
  'state_probe: TEST ONLY probe PASS \(a\) the host.s mKeepSavedState: with no writer refused, the module.s writer and reader taken, a second registration refused'
need state_save "the host's log of the registration" 1 'state_probe: its native module keeps a saved state of its own'
need state_save "the writer called by the save" 1 'state_probe: TEST ONLY probe PASS saved state written \(16 bytes, write [0-9]+\)'
none state_save "a reader's call (a new game is begun from no file)" 'saved state read'
need state_load "the reader given the save's 16 bytes" 1 'state_probe: TEST ONLY probe PASS saved state read back \(16 bytes, write [0-9]+\)'
none state_load "the reader told none for a save that holds the state" 'saved state read: none'
none state_load "a writer's call (nothing is saved in this session)" 'saved state written'
# (a player's research and resources, the hook age_gate: tests/research_probe)
need research "the checks at game_started, none failed" 1 'research_probe: TEST ONLY probe game_started: 0 failed'
need research "the age_gate counts at the 50th tick, none failed" 1 'research_probe: TEST ONLY probe all: 0 failed'
echo "=== counts"
for probe in native:native override:"override override_over" props:"props_save props_load props_new" state:"state_save state_load" research:research; do
  name=${probe%%:*}; pass=0; fail=0
  for run in ${probe#*:}; do
    for f in "$S/modprobe_$run.mods.log" "$S/modprobe_$run.raw.txt"; do
      p=$(count "$f" 'TEST ONLY (override )?probe PASS'); q=$(count "$f" 'TEST ONLY (override )?probe FAIL')
      pass=$((pass + p)); fail=$((fail + q))
    done
  done
  echo "$name: PASS $pass FAIL $fail"
  [ "$fail" -gt 0 ] && bad=1
  [ $((pass + fail)) -eq 0 ] && { echo "$name: NO LINE"; bad=1; }
done
exit $bad
