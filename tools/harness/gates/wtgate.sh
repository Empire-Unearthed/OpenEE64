#!/bin/bash
# MAIN SESSION ONLY, between waves; never given to a helper (owner's hard rule, 2026-11-22).
# The gates for a WORKTREE of OpenEE64 (a checkout other than the main one), so several can be proven side by side.
#   wtgate.sh ROOT build ee|aoc [jobs]   build that game's test build in ROOT (build/clang-ee-test | build/clang-test)
#   wtgate.sh ROOT big  INSTANCE         replay the retail BigMatch recording in ROOT's Empire Earth test build and
#                                    compare the random state tick by tick with the recording
#   wtgate.sh ROOT aoc  INSTANCE         play ROOT's Art of Conquest test build against the stored retail AoC recording
# ROOT is the worktree's folder (a worktree of this repository). Each worktree uses its own INSTANCE number (2..9) so
# that the stage folders and the game instances do not collide. The game data comes from the main checkout's trees.
HERE="$(cd "$(dirname "$0")" && pwd)"   # tools/harness/gates
MAIN="$(cygpath -w "${EE_GATES_MAIN:-$(cd "$HERE/../../.." && pwd)}")"   # the checkout whose data trees and toolchain are used
S="${EE_GATES_OUT:-$(cygpath -u "$MAIN")/build/gates}"; mkdir -p "$S"   # what the gate writes
R="$(cygpath -u "${EE_GATES_RECORDINGS:?set EE_GATES_RECORDINGS to the recordings folder (saves/, NAME.retail.evidence): README.md}")"
root=$1; what=$2; inst=${3:-2}
name=$(basename "$root")
export PATH="/c/Program Files/LLVM/bin:/c/Program Files/7-Zip:$PATH"
export EE_TOOLCHAIN="$MAIN\\toolchain"
cd "$root" || exit 1
case "$what" in
build)
  game=$3; jobs=${4:-6}
  if [ "$game" = ee ]; then python -I build.py -j "$jobs" --game ee --test-profile windowed-software > "$S/wt_$name.build_ee.log" 2>&1
  else python -I build.py -j "$jobs" --test-profile windowed-software > "$S/wt_$name.build_aoc.log" 2>&1; fi
  f="$S/wt_$name.build_$game.log"; [ "$game" = ee ] || f="$S/wt_$name.build_aoc.log"
  grep -n "error" -A3 "$f" | head -24 | cut -c1-220; tail -n 1 "$f"
  ;;
big)
  run="wt_${name}_big"; stage="$root/build/boot/windowed_f_$inst"
  rm -f "$root"/build/*/fields.json "$S/$run.build.run.log"
  attrib -R "build\\boot\\windowed_f_$inst\\*" //S //D > /dev/null 2>&1
  ( for i in $(seq 1 300); do sleep 0.2; grep -q "^LIVE TEST" "$S/$run.build.run.log" 2>/dev/null && [ ! -f "$stage/replay.txt" ] && cp "$R/saves/BigMatch.human" "$stage/replay.txt"; done ) &
  EE_GAME=ee EE_HARNESS_OPEN_DATA="$MAIN\\build\\open_data\\tree-ee-binary" \
  EE_TEST_SYNC="$(cygpath -m "$stage")/sync.log" EE_TEST_REPLAY="$(cygpath -m "$stage")/replay.txt" \
  python -I tools/harness/game_session.py --build-dir build/clang-ee-test --instance "$inst" --quiet --lockstep --exercise ai-game \
    --ai-players 3 --map-size Small --difficulty Hard --max-game-seconds 5200 --time-factor 32 --no-render \
    --pt-rate 44 --timeout 6000000 --load-save "$(cygpath -m "$R")/saves/BigMatch.ees" \
    --diff-stream auto --diff-snapshot-every 500 --diff-hash-every 100 > "$S/$run.build.run.log" 2>&1
  grep -a "AI GAME\|FAILED\|STOP crash" "$S/$run.build.run.log" | cut -c1-160
  cp "$stage/sync.log" "$S/$run.sync.log" 2>/dev/null
  python -I "$HERE/rec_compare.py" "$R/saves/BigMatch.rng" "$S/$run.sync.log"
  ;;
aoc)
  run="wt_${name}_aoc"; retail=$(cat "$R/f0.retail.evidence")
  rm -f "$root"/build/*/fields.json
  EE_HARNESS_OPEN_DATA="$MAIN\\build\\open_data\\tree-binary" \
  python -I tools/harness/game_session.py --instance "$inst" --quiet --exercise ai-game --ai-players 2 --map-size Small \
    --difficulty Hard --max-game-seconds 600 --time-factor 32 --no-render --seed 2 --pt-rate 40 --lockstep \
    --diff-stream auto --diff-snapshot-every 100 --timeout 2400000 > "$S/$run.log" 2>&1
  XE=$(grep -o "EVIDENCE .*" "$S/$run.log" | cut -d' ' -f2 | tr -d '\r')
  grep -a "FAILED\|STOP crash" "$S/$run.log" | cut -c1-160
  python -I tools/harness/differential/cross.py "$retail" "$XE" --json "$S/$run.json" > "$S/$run.txt" 2>&1
  sed -n 3,9p "$S/$run.txt"; grep -n "^PT \|by member" "$S/$run.txt" | cut -c1-250
  ;;
*) echo "usage: wtgate.sh ROOT build ee|aoc [jobs] | big INSTANCE | aoc INSTANCE"; exit 2;;
esac
