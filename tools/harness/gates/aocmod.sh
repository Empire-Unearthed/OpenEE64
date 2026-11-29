#!/bin/bash
# MAIN SESSION ONLY (it starts the game in a harness session); never given to a helper.
# The Empire Earth test build of ROOT (build/clang-ee-test) started with the Art of Conquest mod on, one short ai-game,
# then the mod's lines of Mods\mods.log, every line that says something was left out or failed, whether the game
# reached PT 400, and whether leaving it as a player does (options, Exit, Yes, the post game summary, its Exit) got
# back to the menu beneath the summary.
#   aocmod.sh ROOT INSTANCE [LAST_EPOCH]
#     ROOT: a checkout of OpenEE64 (this one or a worktree); INSTANCE 1..32; LAST_EPOCH the lobby's last
#     epoch (default "Space Age", the ai-game exercise's own: the mod adds that epoch; modprobe.sh passes "Nano Age"
#     for the base game)
# ROOT's Empire Earth test build must be built and linked with the game data (wtgate.sh ROOT build ee, or build.py
# --game ee --test-profile windowed-software with EE_OPEN_DATA set): its link step makes the mod's folder,
# build/clang-ee-test/mods/Art of Conquest (tools/data_mod.py build_step: data.lua, Data\Db\dbcivpowers.dat,
# Strings\<language>.txt and the expansion's files in Data, beside the native module aoc.dll and the mod.ini).
#
# How the mod reaches the staged game (read from the code, nothing new in the harness), as in modprobe.sh:
# - The game's mods folder is <data root>\Mods\ (EEModManager::Startup); exe_boot.stage remakes the stage
#   build/boot/windowed_f_INSTANCE at every session and copies into it every root folder of the data tree
#   EE_HARNESS_OPEN_DATA names but Data (exe_boot.stage_tree: Mods is copied, about 190 MB with the mod's Data), so
#   the session gets a data tree of its own, aocmod_tree_INSTANCE here: the main checkout's tree-ee-binary with its
#   Data hard linked, and Mods\Art of Conquest.
# - The mod is switched on by its folder's name in config.ini [Mods] (EEModManager::ApplyLoadOrder), which the harness
#   writes fresh from --config-pin "[Mods]Art of Conquest=1" (exe_boot.config_text).
# - Its native module: the harness stages every test build's program as EE-AOC.exe (hbuild.TARGET_FILES) and the
#   loader refuses a module stamped for another program name, while the build's own aoc.dll is stamped for "Empire
#   Earth.exe" (the --game ee default). So the module is built again here, tools/build.py --native-mod
#   "src/Art of Conquest/Mod" --native-program EE-AOC.exe (into build/clang-ee-test/mods/Mod, the module folder's
#   name), and the staged mod is that aoc.dll and mod.ini with the rest of the build's mod folder (hard links).
# - Every line of the mods goes to Mods\mods.log (gModManager.Log, the mod's lines prefixed with its folder); the
#   table reader's backstop (EEDbLoadModTables: "a running mod's table, not found / not read") is an ESVerify, in the
#   session's raw log (debug strings), searched too.
#
# - A mod left out at start (its table not there, its module refused) raises a message box (EEModDatabase::
#   ShowLeftOut) that waits for a click: the game then never runs, and the session ends at the harness's --timeout,
#   held here at 6 minutes (start, the hash of the mod's folder, about 190 MB, EEModHashFolder, and a 120 s game at
#   time factor 32 take far less), and the gate says NOT REACHED with the left-out line of mods.log.
# - The stage and the mod's Data are hard links: the stage's attrib -R and writable() below change the attribute of
#   the one file, the build's mod folder's and the tree's (or the install's) it was linked from; nothing writes in
#   them.
# - The times: the staging and the session (start to stop) are printed, as the start's cost of the mod's folder
#   (hashed at every start, as a multiplayer join hashes it) is to be measured; compare with modprobe.sh's session.
#
# Logs: aocmod_build.log (the module), aocmod_session.log (the session's output), aocmod_session.mods.log (the
# stage's Mods\mods.log), aocmod_session.raw.txt (the session's raw log, debug strings included).
HERE="$(cd "$(dirname "$0")" && pwd)"   # tools/harness/gates
MAIN="$(cygpath -w "${EE_GATES_MAIN:-$(cd "$HERE/../../.." && pwd)}")"   # the checkout whose data trees and toolchain are used
S="${EE_GATES_OUT:-$(cygpath -u "$MAIN")/build/gates}"; mkdir -p "$S"   # what the gate writes
R="$(cygpath -u "${EE_GATES_RECORDINGS:?set EE_GATES_RECORDINGS to the recordings folder (saves/, NAME.retail.evidence): README.md}")"
root=$1; inst=$2; last=${3:-Space Age}
case "$inst" in ''|*[!0-9]*) echo "usage: aocmod.sh ROOT INSTANCE (1..32) [LAST_EPOCH]"; exit 2;; esac
[ "$inst" -ge 1 ] && [ "$inst" -le 32 ] || { echo "usage: aocmod.sh ROOT INSTANCE (1..32) [LAST_EPOCH]"; exit 2; }
export PATH="/c/Program Files/LLVM/bin:/c/Program Files/7-Zip:$PATH"
export EE_TOOLCHAIN="$MAIN\\toolchain"
export EE_SDL3="${EE_SDL3:-$MAIN\\build\\xbuild\\windows-x86_64\\sdl3}"
export EE_OPEN_DATA="${EE_OPEN_DATA:-$MAIN\\build\\open_data}"
unset EE_TEST_NATIVE_PROBE EE_TEST_OVERRIDE_PROBE EE_TEST_MOD_EVENT EE_TEST_MOD_TABLES EE_TEST_SYNC EE_TEST_REPLAY \
      EE_TEST_SEED EE_TEST_LOCKSTEP EE_DATA_ROOT
cd "$root" || exit 1
mod="Art of Conquest"
made="build/clang-ee-test/mods/$mod"

running() {
  if tasklist | grep -i -E "empire|EE-AOC"; then
    echo "REFUSED: a game process is running (above); it holds the single-copy lock. Close it and run again."; exit 3
  fi
}
running
[ -f "build/clang-ee-test/exe/Empire Earth.exe" ] || { echo "build/clang-ee-test is not built: wtgate.sh $root build ee"; exit 1; }
for f in data.lua mod.ini "Data/Db/dbcivpowers.dat"; do
  [ -f "$made/$f" ] || { echo "$made/$f is missing: the build made no Art of Conquest mod (no install, no EE_OPEN_DATA?)"; exit 1; }
done

# ---- the native module, for the program name the harness stages (-> build/clang-ee-test/mods/Mod/)
python -I build.py -j 6 --game ee --test-profile windowed-software --native-mod "src/Art of Conquest/Mod" \
  --native-program EE-AOC.exe > "$S/aocmod_build.log" 2>&1
code=$?; grep -a "native module" "$S/aocmod_build.log" | cut -c1-220
if [ $code -ne 0 ] || [ ! -f "build/clang-ee-test/mods/Mod/aoc.dll" ]; then
  echo "FAILED: the Art of Conquest module did not build ($S/aocmod_build.log)"; exit 1
fi

# ---- the data tree of the session: tree-ee-binary, Data hard linked, plus Mods\Art of Conquest
tree="$S/aocmod_tree_$inst"
t0=$SECONDS
python -I - "$MAIN\\build\\open_data\\tree-ee-binary" "$(cygpath -w "$tree")" "$(cygpath -w "$made")" \
  "$(cygpath -w build/clang-ee-test/mods/Mod)" "$mod" <<'EOF' || exit 1
import os, pathlib, shutil, stat, sys
src, dst, made, module = (pathlib.Path(x) for x in sys.argv[1:5])
name = sys.argv[5]
if not (src / "open_data.json").exists():
    sys.exit(f"{src} has no open_data.json: not a data tree")
if dst.exists():
    def writable(func, path, info):   # (a read-only link, as the stage's attrib -R is for)
        os.chmod(path, stat.S_IWRITE)
        func(path)
    shutil.rmtree(dst, onerror=writable)   # (hard links: the source files stay)
dst.mkdir(parents=True)

def link(f, t):
    t.parent.mkdir(parents=True, exist_ok=True)
    try:
        os.link(f, t)
    except OSError:
        shutil.copy2(f, t)

for item in src.iterdir():
    if item.name.lower() in ("data", "mods"):
        continue
    (shutil.copy2 if item.is_file() else shutil.copytree)(item, dst / item.name)
n = 0
for f in (src / "Data").rglob("*"):
    if f.is_file():
        link(f, dst / "Data" / f.relative_to(src / "Data"))
        n += 1
print(f"data tree {dst}: {n} files of {src}")
# the mod: the build's folder but its native module, which comes from the module built for the staged program
target = dst / "Mods" / name
m = 0
for f in made.rglob("*"):
    if f.is_file() and f.relative_to(made).as_posix().lower() not in ("aoc.dll", "mod.ini"):
        link(f, target / f.relative_to(made))
        m += 1
for f in ("aoc.dll", "mod.ini"):
    link(module / f, target / f)
print(f"mod {target}: {m} files of {made}, aoc.dll and mod.ini of {module}")
EOF
echo "staging: $((SECONDS - t0)) s"
treew=$(cygpath -w "$tree")
stage="$root/build/boot/windowed_f_$inst"
raw="$root/build/boot/windowed_f_$inst.session.raw.txt"

# ---- the session: one short ai-game with the mod on
running
attrib -R "build\\boot\\windowed_f_$inst\\*" //S //D > /dev/null 2>&1
rm -f "$S/aocmod_session.log" "$S/aocmod_session.mods.log" "$S/aocmod_session.raw.txt"
echo "--- session ($mod on, last epoch $last)"
t0=$SECONDS
EE_GAME=ee EE_HARNESS_OPEN_DATA="$treew" \
python -I tools/harness/game_session.py --build-dir build/clang-ee-test --instance "$inst" --quiet --exercise ai-game \
  --ai-players 1 --map-size Small --difficulty Hard --lobby "185=$last" --time-factor 32 --no-render --pt-rate 40 \
  --timeout 360000 --max-game-seconds 120 --quit-to-summary --config-pin "[Mods]$mod=1" > "$S/aocmod_session.log" 2>&1
echo "session: harness exit $?, $((SECONDS - t0)) s"
grep -a "AI GAME\|QUIT\|SUMMARY EXIT\|FAILED\|^STOP\|Traceback\|Error" "$S/aocmod_session.log" | cut -c1-220
cp "$stage/Mods/mods.log" "$S/aocmod_session.mods.log" 2>/dev/null || echo "session: no Mods\\mods.log in $stage"
cp "$raw" "$S/aocmod_session.raw.txt" 2>/dev/null

# ---- the lines
log="$S/aocmod_session.mods.log"
echo "=== the mod's lines ($log; each new string's line counted, not shown)"
tr -d '\r' < "$log" 2>/dev/null | grep -a -F "$mod" | grep -a -v -E '" is a new string \([0-9-]+\)'
echo "(new strings: $(tr -d '\r' < "$log" 2>/dev/null | grep -a -F "$mod" | grep -a -c -E '" is a new string \([0-9-]+\)') line(s))"
echo "=== left out, not running, failed or refused (mods.log)"
tr -d '\r' < "$log" 2>/dev/null | grep -a -i -E "left out|not running|fail|error|refus|cannot|not found|not read|problem"
echo "=== the same in the debug strings ($S/aocmod_session.raw.txt)"
tr -d '\r' < "$S/aocmod_session.raw.txt" 2>/dev/null | grep -a -i -E "a running mod's table|left out|ESVerify|assert" | head -n 40
echo "=== PT 400"
pt=$(grep -a -o -E "AI GAME [^:]+: PT [0-9]+" "$S/aocmod_session.log" | tail -n 1 | grep -o -E "[0-9]+$")
on=$(tr -d '\r' < "$log" 2>/dev/null | grep -a -c -E "^ +on +$mod \(")
if [ -z "$pt" ]; then
  echo "PT 400: NOT REACHED (no AI GAME line: the game did not run to a stop)"; bad=1
elif [ "$pt" -ge 400 ]; then
  echo "PT 400: REACHED (the game stopped at PT $pt)"; bad=0
else
  echo "PT 400: NOT REACHED (the game stopped at PT $pt)"; bad=1
fi
# the way a player leaves the game: options, Exit, Yes, the post game summary, its Exit, back to the menu the player came
# from (the form beneath the summary: single player over the main menu; --quit-to-summary;
# the summary's Exit crashed with the Art of Conquest mod on: a control deleted twice, fixed by its form's own slots)
echo "=== quit to the post game summary and Exit"
back=$(tr -d '\r' < "$S/aocmod_session.log" | grep -a -o "SUMMARY EXIT: back to form .*" | tail -n 1)
if [ -n "$back" ]; then
  echo "summary Exit: REACHED (${back#SUMMARY EXIT: })"
else
  echo "summary Exit: NOT REACHED ($(tr -d '\r' < "$S/aocmod_session.log" | grep -a -o "QUIT .*\|quit to summary: .*" | tail -n 1))"; bad=1
fi
[ "$on" -ge 1 ] || { echo "the mod is not in mods.log's load order as on"; bad=1; }
if tr -d '\r' < "$log" 2>/dev/null | grep -a -q -F -e "$mod: NOT RUNNING" -e "NOT RUNNING  $mod:"; then
  echo "the mod was left out"; bad=1
fi
exit $bad
