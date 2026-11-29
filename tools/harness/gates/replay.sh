#!/bin/bash
# The Empire Earth build loads a save and replays a recording of the original game (EmpireEarthGold's ee_trace,
# converted by rec_convert.py: saves/NAME.replay + saves/NAME.rng), then is compared with the recording.
#   replay.sh RUN NAME AI_PLAYERS SECONDS [extra harness args]
HERE="$(cd "$(dirname "$0")" && pwd)"   # tools/harness/gates
MAIN="$(cygpath -w "${EE_GATES_MAIN:-$(cd "$HERE/../../.." && pwd)}")"   # the checkout whose data trees and toolchain are used
S="${EE_GATES_OUT:-$(cygpath -u "$MAIN")/build/gates}"; mkdir -p "$S"   # what the gate writes
R="$(cygpath -u "${EE_GATES_RECORDINGS:?set EE_GATES_RECORDINGS to the recordings folder (saves/, NAME.retail.evidence): README.md}")"
run=$1; name=$2; ais=$3; secs=$4; shift 4
export PATH="/c/Program Files/LLVM/bin:/c/Program Files/7-Zip:$PATH"
cd "$(cygpath -u "$MAIN")" && attrib -R "build\boot\windowed_f_2\*" //S //D > /dev/null 2>&1
rm -f "$S/$run.build.run.log"
# NOSYNC=1: no per-tick sync log (its checksum call faults on a repair goal without a technology: BigMatch 29:44)
sync="$(cygpath -m "$MAIN")/build/boot/windowed_f_2/sync.log"; [ -n "$NOSYNC" ] && sync=
# (the harness makes the stage anew and lets the game open files only inside it: the replay file is put there once it is up)
( for i in $(seq 1 300); do sleep 0.2; grep -q "^LIVE TEST" "$S/$run.build.run.log" 2>/dev/null && [ ! -f build/boot/windowed_f_2/replay.txt ] && cp "$R/saves/$name.human" build/boot/windowed_f_2/replay.txt; done ) &
EE_GAME=ee EE_HARNESS_OPEN_DATA="$MAIN\\build\\open_data\\tree-ee-binary" \
EE_TEST_SYNC="$sync" EE_TEST_REPLAY="$(cygpath -m "$MAIN")/build/boot/windowed_f_2/replay.txt" \
python -I tools/harness/game_session.py --build-dir build/clang-ee-test --instance 2 --quiet --lockstep --exercise ai-game \
  --ai-players "$ais" --map-size Small --difficulty Hard --max-game-seconds "$secs" --time-factor 32 --no-render \
  --pt-rate ${PTRATE:-44} --timeout 6000000 --load-save "$(cygpath -m "$R")/saves/$name.ees" \
  --diff-stream auto --diff-snapshot-every 500 --diff-hash-every ${HASHEVERY:-100} "$@" > "$S/$run.build.run.log" 2>&1
B=$(grep "^EVIDENCE" "$S/$run.build.run.log" | tail -1 | cut -d' ' -f2 | tr -d '\r'); echo "$B" > "$S/$run.evidence"
grep -a "AI GAME\|FAILED" "$S/$run.build.run.log" | cut -c1-200
grep -a "TEST replay" "$(cygpath -u "$MAIN")"/build/boot/windowed_f_2.session.raw.txt "$S/$run.build.run.log" | cut -c1-200 | head -12
[ -n "$NOSYNC" ] && exit 0
cp "$(cygpath -u "$MAIN")"/build/boot/windowed_f_2/sync.log "$S/$run.sync.log"
python -I "$HERE/rec_compare.py" "$R/saves/$name.rng" "$S/$run.sync.log"
