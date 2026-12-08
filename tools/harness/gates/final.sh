#!/bin/bash
# MAIN SESSION ONLY (it starts the game in harness sessions); never given to a helper.
# THE FINAL TEST of Art of Conquest as a mod (the owner: one full test of everything, at the very end). Six steps, each
# a game at a time (a session refuses to start while any game process is up: it holds the single-copy lock), each
# step's results kept in its own file, then ONE table: test | PASS, or what failed first (the first differing PT or
# tick, and the first member where the comparison names one).
#   final.sh ROOT switch   [STEP]   the tree while the two-game switch stands (both games' builds)
#   final.sh ROOT stripped [STEP]   after the strip (tools/game_switch.py strip): no Art of Conquest build
# ROOT: a checkout of OpenEE64 (this one or a worktree). STEP (1..6) runs that step alone and prints the
# table of every step whose results are kept (here: final_<mode>/step<N>.result). Without STEP: 1 to 6 in order.
# FINAL_INSTANCE (default 5): the harness instance (the stage build/boot/windowed_f_<n>, the data tree here).
#
# The steps (each command is the one the existing gates run; their notes say why each pin is what it is):
#   1  both games built and linked (wtgate.sh build; stripped: Empire Earth's alone), the mod folder made (aoc.dll,
#      data.lua; the build runs data_mod's make and check, and the fact tools: data_facts, adopt_facts, medium);
#      the static checks (game_switch, override_entry, mod_events, mod_kinds, unit_roles); switch mode: game_switch.py
#      ready, its four counts (shown; "no" is expected until the strip, and does not fail the step); with
#      tools/strip_compare.py, switch mode keeps the module (final_kept_<root's name>) and stripped mode proves its own
#      the same (nothing carried lost, no unit's IR changed): run switch 1 before the strip.
#   2  the base game: BigMatch.ees loaded and the retail recording replayed (random state over 137,085 ticks,
#      rec_compare: wtgate.sh big's command), and the mod tests (modprobe.sh: overrides, native module, saved
#      properties).
#   3  switch mode: the Art of Conquest build against the five stored retail recordings (f0 and w7A..w7D: the pins of
#      each, phase4/handoff/wave7/divergences.md), cross.py: whole, float, terrain, rng, nunits identical over every
#      PT of the shorter stream.
#   4  Empire Earth's exe WITH the Art of Conquest mod against the same five recordings (aocmod_cross.sh's session:
#      --as-built --mod, its data tree with the gate's fixture of Art of Conquest's files; mods.log: the mod on, its
#      module started, not left out), the same rule; switch mode: also against step 3's stream of the same recording.
#   5  the exe with the mod, f0's pins: the game saved at a third of it, pinned (--save-at-pt N --save-pinned: the
#      game queues the save itself at PT N, EETestFixture.cpp's EE_TEST_SAVE_AT_PT, written at the next turn's start
#      as a player's save is; with --lockstep the same PT in every run and build), then loaded in a new process and
#      played on (--load-save). Switch mode: the Art of Conquest build makes the same pinned save and loads its own,
#      and the two loaded games' streams are compared (cross.py, the usual rule): the mod's save and load against the
#      build that is retail's equal. Not against the unsaved game: a loaded game does not continue exactly as the
#      unbroken one in EITHER build (the Play session, divergences.md "Save at a third"), so that comparison could
#      never pass. Stripped mode (no Art of Conquest build): the mod's save loaded twice, the two streams compared
#      (the load is deterministic).
#   6  the base exe with NO mod: a save made before tonight (saves/GiganticMatch.ees, 2026-11-18: Unknown and seven
#      Computer players in its header) loaded and played on under its retail recording (rec_compare of
#      saves/GiganticMatch.rng, whose clock runs to 3,366,570 ms: 3,500 game seconds cover it, as BigMatch's 5,200
#      cover its 5,073). (BigMatch, step 2, is one too.)
# Expected times (from tonight's runs): 1 about 20 min (stripped 10), 2 about 15, 3 about 15, 4 about 20, 5 about 16
# (four sessions in switch mode), 6 about 30 (3,500 game seconds of a gigantic map; not timed yet): some 115 minutes.
HERE="$(cd "$(dirname "$0")" && pwd)"   # tools/harness/gates
MAIN="$(cygpath -w "${EE_GATES_MAIN:-$(cd "$HERE/../../.." && pwd)}")"   # the checkout whose data trees and toolchain are used
S="${EE_GATES_OUT:-$(cygpath -u "$MAIN")/build/gates}"; mkdir -p "$S"   # what the gate writes
REC="$(cygpath -u "${EE_GATES_RECORDINGS:?set EE_GATES_RECORDINGS to the recordings folder (saves/, NAME.retail.evidence): README.md}")"
root=$1; mode=$2; only=$3
case "$mode" in switch|stripped) ;; *) echo "usage: final.sh ROOT switch|stripped [STEP 1..6]"; exit 2;; esac
case "$only" in ''|[1-6]) ;; *) echo "usage: final.sh ROOT switch|stripped [STEP 1..6]"; exit 2;; esac
inst=${FINAL_INSTANCE:-5}
export PATH="/c/Program Files/LLVM/bin:/c/Program Files/7-Zip:$PATH"
export EE_TOOLCHAIN="$MAIN\\toolchain"
export EE_SDL3="$MAIN\\build\\xbuild\\windows-x86_64\\sdl3"
export EE_OPEN_DATA="$MAIN\\build\\open_data"
unset EE_TEST_NATIVE_PROBE EE_TEST_OVERRIDE_PROBE EE_TEST_MOD_EVENT EE_TEST_MOD_TABLES EE_TEST_SYNC EE_TEST_REPLAY \
      EE_TEST_SEED EE_TEST_LOCKSTEP EE_DATA_ROOT EE_HARNESS_OPEN_DATA EE_HARNESS_TEXT_DB EE_HARNESS_OPEN_ASSETS
cd "$root" || exit 1
name=$(basename "$root")
OUT="$S/final_$mode"; mkdir -p "$OUT"
L="$OUT/logs"; mkdir -p "$L"
stage="$root/build/boot/windowed_f_$inst"
mod="build/clang-ee-test/mods/Art of Conquest"

# The five stored retail Art of Conquest recordings and their pins (divergences.md: "Retail Art of Conquest recordings")
RECS="f0 w7A w7B w7C w7D"
pins() {
  case "$1" in
  f0)  echo "--ai-players 2 --map-size Small --max-game-seconds 600";;
  w7A) echo "--ai-players 4 --map-size Medium --max-game-seconds 1200";;
  w7B) echo "--ai-players 2 --map-size Small --max-game-seconds 600 --lobby 183=#11";;
  w7C) echo "--ai-players 2 --map-size Small --map-type #5 --max-game-seconds 600 --lobby 183=#12";;
  w7D) echo "--ai-players 2 --map-size Small --map-type #7 --max-game-seconds 600 --lobby 183=#14";;
  esac
}

# result STEP TEST VERDICT: one line of the table, kept in the step's file
result() { echo "$1 | $2 | $3" >> "$OUT/step$1.result"; echo "  $2: $3"; }
begin() { rm -f "$OUT/step$1.result"; echo; echo "===== step $1: $2"; }

running() {
  if tasklist | grep -i -E "empire|EE-AOC" > /dev/null; then
    tasklist | grep -i -E "empire|EE-AOC"
    echo "REFUSED: a game process is running (above); it holds the single-copy lock. Close it and run again."; exit 3
  fi
}

# session RUN [harness args]: one harness game, recorded (the build and its data from the arguments and the
# environment) -> its evidence folder in $L/RUN.evidence, its end PT in $L/RUN.end ("" when the game did not end)
session() {
  local run=$1; shift
  running
  attrib -R "build\boot\windowed_f_$inst\*" //S //D > /dev/null 2>&1
  rm -f build/*/fields.json "$L/$run.log" "$L/$run.evidence" "$L/$run.end"
  echo "--- session $run"
  python -I tools/harness/game_session.py --instance "$inst" --quiet --exercise ai-game \
    --difficulty Hard --time-factor 32 --no-render --seed 2 --pt-rate 40 --lockstep \
    --diff-stream auto --diff-snapshot-every 100 --timeout 2400000 "$@" > "$L/$run.log" 2>&1
  local code=$?
  grep -a "AI GAME\|FAILED\|^STOP\|REFUSED\|SAVE written\|LOADED" "$L/$run.log" | cut -c1-200
  grep -a -o "EVIDENCE .*" "$L/$run.log" | cut -d' ' -f2 | tr -d '\r' | tail -n 1 > "$L/$run.evidence"
  grep -a -o "^AI GAME [^:]*: PT [0-9]*" "$L/$run.log" | tail -n 1 | grep -o "[0-9]*$" > "$L/$run.end"
  [ $code -eq 0 ] || echo "session $run: the harness exited $code"
  return $code
}

# verdict_cross NAME A B: cross.py of two streams -> "PASS (n PTs)" or what differs first (kind, PT, the first member)
verdict_cross() {
  local name=$1 a=$2 b=$3
  rm -f "$L/$name.json"
  python -I tools/harness/differential/cross.py "$a" "$b" --json "$L/$name.json" > "$L/$name.txt" 2>&1
  python -I - "$L/$name.json" "$L/$name.txt" <<'EOF'
import json, pathlib, re, sys
path, text = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]).read_text(errors="replace")
if "NOT COMPARABLE" in text:
    print("FAIL: not comparable (%s)" % text[text.index("NOT COMPARABLE"):].splitlines()[0][:120]); sys.exit()
if not path.exists():
    print("FAIL: cross.py wrote no result (%s)" % sys.argv[2]); sys.exit()
r = json.loads(path.read_text())
kinds = [k for k in ("whole", "float", "terrain", "rng", "nunits") if k in r["first"]]
if kinds:
    k = min(kinds, key=lambda k: r["first"][k])
    m = re.search(r"by member: ([^ ,]+)", text)
    print("FAIL: %s first differs at PT %d%s" % (k, r["first"][k], ", member %s" % m.group(1) if m else ""))
elif r["common"] != min(r["a_pts"], r["b_pts"]):
    print("FAIL: %d common PTs, not the shorter stream's %d" % (r["common"], min(r["a_pts"], r["b_pts"])))
else:
    print("PASS (%d PTs, to PT %d)" % (r["common"], r["last"]))
EOF
}

# replay RUN NAME AIS SECONDS: Empire Earth's exe, no mod, loads saves/NAME.ees and replays the retail recording
# (wtgate.sh big's command) -> rec_compare of saves/NAME.rng in $L/RUN.compare
replay() {
  local run=$1 save=$2 ais=$3 secs=$4
  running
  rm -f build/*/fields.json "$L/$run.log" "$L/$run.compare"
  attrib -R "build\\boot\\windowed_f_$inst\\*" //S //D > /dev/null 2>&1
  echo "--- replay $run ($save)"
  ( for i in $(seq 1 300); do sleep 0.2; grep -q "^LIVE TEST" "$L/$run.log" 2>/dev/null && [ ! -f "$stage/replay.txt" ] \
      && cp "$REC/saves/$save.human" "$stage/replay.txt"; done ) &
  EE_GAME=ee EE_HARNESS_OPEN_DATA="$MAIN\\build\\open_data\\tree-ee-binary" \
  EE_TEST_SYNC="$(cygpath -m "$stage")/sync.log" EE_TEST_REPLAY="$(cygpath -m "$stage")/replay.txt" \
  python -I tools/harness/game_session.py --build-dir build/clang-ee-test --instance "$inst" --quiet --lockstep \
    --exercise ai-game --ai-players "$ais" --map-size Small --difficulty Hard --max-game-seconds "$secs" \
    --time-factor 32 --no-render --pt-rate 44 --timeout 6000000 --load-save "$(cygpath -m "$REC/saves/$save.ees")" \
    --diff-stream auto --diff-snapshot-every 500 --diff-hash-every 100 > "$L/$run.log" 2>&1
  wait
  grep -a "AI GAME\|FAILED\|STOP crash" "$L/$run.log" | cut -c1-160
  cp "$stage/sync.log" "$L/$run.sync.log" 2>/dev/null
  python -I "$HERE/rec_compare.py" "$REC/saves/$save.rng" "$L/$run.sync.log" > "$L/$run.compare" 2>&1
  cat "$L/$run.compare"
}
verdict_replay() {
  local run=$1
  if grep -q "random state identical over all compared ticks" "$L/$run.compare" 2>/dev/null; then
    echo "PASS ($(grep -o "[0-9]* compared" "$L/$run.compare" | head -n 1) ticks)"
  else
    echo "FAIL: $(grep -v "^recording:" "$L/$run.compare" 2>/dev/null | head -n 1 | cut -c1-140)"
  fi
}

# the mod sessions' data tree (aocmod_cross.sh's: tree-ee-binary, and Mods\Art of Conquest\Data with Art of
# Conquest's own files, the gate's fixture), made once here
tree="$S/final_tree_$inst"; treew=$(cygpath -w "$tree")
make_tree() {
  [ -f "$tree/open_data.json" ] && return 0
  python -I - "$MAIN\\build\\open_data\\tree-ee-binary" "$MAIN\\build\\open_data\\tree-binary" "$treew" 1 \
    > "$L/tree.txt" 2>&1 <<'EOF' || { cat "$L/tree.txt"; return 1; }
import filecmp, os, pathlib, shutil, stat, sys
base, aoc, dst, files = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]), sys.argv[4] != "0"
for t in (base, aoc):
    if not (t / "open_data.json").exists():
        sys.exit(f"{t} has no open_data.json: not a data tree")
if dst.exists():
    def writable(func, path, info):   # (a read-only link, as the stage's attrib -R is for)
        os.chmod(path, stat.S_IWRITE)
        func(path)
    shutil.rmtree(dst, onerror=writable)   # (hard links: the source trees' files stay)
dst.mkdir(parents=True)
def link(f, t):
    t.parent.mkdir(parents=True, exist_ok=True)
    try:
        os.link(f, t)
    except OSError:
        shutil.copy2(f, t)
for item in base.iterdir():
    if item.name.lower() in ("data", "mods"):   # (open_data.json is copied: the harness builds a tree that lacks it)
        continue
    (shutil.copy2 if item.is_file() else shutil.copytree)(item, dst / item.name)
n = 0
for f in (base / "Data").rglob("*"):
    if f.is_file():
        link(f, dst / "Data" / f.relative_to(base / "Data"))
        n += 1
print(f"data tree {dst}: {n} files of {base}")
# Art of Conquest's own files of Data, for the mod's Data folder (the db tables but dbcivpowers.dat left out)
own = {f.relative_to(base / "Data").as_posix().lower(): f for f in (base / "Data").rglob("*") if f.is_file()}
laid, kinds, tables = 0, {}, []
for f in sorted((aoc / "Data").rglob("*")):
    if not f.is_file():
        continue
    rel = f.relative_to(aoc / "Data")
    there = own.get(rel.as_posix().lower())
    if there is not None and there.stat().st_size == f.stat().st_size and filecmp.cmp(f, there, shallow=False):
        continue
    if rel.parts[0].lower() == "db" and rel.name.lower() != "dbcivpowers.dat":
        tables.append(rel.name)
        continue
    if files or rel.name.lower() == "dbcivpowers.dat":
        link(f, dst / "Mods" / "Art of Conquest" / "Data" / rel)
        laid += 1
        kinds[rel.parts[0]] = kinds.get(rel.parts[0], 0) + 1
print(f"Mods\\Art of Conquest\\Data: {laid} of Art of Conquest's files laid in ({', '.join(f'{k} {v}' for k, v in sorted(kinds.items()))})"
      + ("" if files else " (AOCMOD_FILES=0: the table the mod needs only)"))
print(f"tables that differ, left to the mod's data.lua (or Empire Earth's where data.lua has none): {len(tables)}")
roots = sorted(({i.name for i in base.iterdir()} ^ {i.name for i in aoc.iterdir()}) - {"open_data.json"})
for i in sorted(aoc.iterdir()):
    j = base / i.name
    if i.is_file() and j.is_file() and i.name != "open_data.json" and not filecmp.cmp(i, j, shallow=False):
        roots.append(i.name)
print(f"root items that differ between the trees (not laid in): {', '.join(roots) or 'none'}")
EOF
  cat "$L/tree.txt"
}
# the mod's session: Empire Earth's exe as built, the mod on, on the data tree above; plus mods.log's lines
mod_session() {
  local run=$1; shift
  make_tree || return 1
  EE_HARNESS_OPEN_DATA="$treew" session "$run" --build-dir build/clang-ee-test --as-built --mod "Art of Conquest" "$@"
  local code=$?
  cp "$stage/Mods/mods.log" "$L/$run.mods.log" 2>/dev/null
  return $code
}
verdict_mods() {
  local m; m=$(tr -d '\r' < "$L/$1.mods.log" 2>/dev/null)
  echo "$m" | grep -q "^  on   Art of Conquest (" || { echo "FAIL: mods.log: Art of Conquest is not on"; return; }
  echo "$m" | grep -q "^Art of Conquest: its native module aoc.dll started" \
    || { echo "FAIL: mods.log: its native module aoc.dll did not start"; return; }
  echo "$m" | grep -q -E "^(Art of Conquest: NOT RUNNING|  NOT RUNNING  Art of Conquest:)" \
    && { echo "FAIL: mods.log: Art of Conquest is NOT RUNNING"; return; }
  echo "PASS"
}
ended() { [ -s "$L/$1.end" ] && [ -s "$L/$1.evidence" ]; }

# ---------------------------------------------------------------- the steps
step1() {
  begin 1 "builds, static checks, readiness"
  local t0; t0=$(date +%s)
  bash "$HERE/wtgate.sh" "$root" build ee 20
  local exe="build/clang-ee-test/exe/Empire Earth.exe"
  if [ -f "$exe" ] && [ "$(stat -c %Y "$exe")" -ge "$t0" ] && [ -f "$mod/aoc.dll" ] && [ -f "$mod/data.lua" ]; then
    result 1 "Empire Earth built and linked, the mod folder made" "PASS"
  else
    result 1 "Empire Earth built and linked, the mod folder made" \
      "FAIL: $(grep -a -m1 -i "error\|Traceback\|failed" "$S/wt_$name.build_ee.log" | cut -c1-120)"
  fi
  if [ "$mode" = switch ]; then
    bash "$HERE/wtgate.sh" "$root" build aoc 20
    local aoc="build/clang-test/exe/EE-AOC.exe"
    if [ -f "$aoc" ] && [ "$(stat -c %Y "$aoc")" -ge "$t0" ]; then result 1 "Art of Conquest built and linked" "PASS"
    else result 1 "Art of Conquest built and linked" \
      "FAIL: $(grep -a -m1 -i "error\|Traceback\|failed" "$S/wt_$name.build_aoc.log" | cut -c1-120)"; fi
  fi
  local c
  for c in "game_switch.py check" "override_entry.py check" "mod_events.py check" "mod_kinds.py check" \
           "unit_roles.py check --data $MAIN\\build\\open_data"; do
    local tool=${c%% *} args=${c#* }
    python -I "tools/$tool" $args > "$L/check_${tool%.py}.txt" 2>&1
    if [ $? -eq 0 ]; then result 1 "static check: $tool" "PASS"
    else result 1 "static check: $tool" "FAIL: $(grep -a -v "^\s*$" "$L/check_${tool%.py}.txt" | head -n 1 | cut -c1-120)"; fi
  done
  if [ "$mode" = switch ]; then
    python -I tools/game_switch.py ready > "$L/ready.txt" 2>&1
    result 1 "game_switch.py ready (counts; not a failure before the strip)" \
      "$(grep -E "^[1-4]\. " "$L/ready.txt" | grep -o -E ": [0-9]+" | tr -d ': ' | paste -sd/ -) ($(grep -o "^ready: [a-z]*" "$L/ready.txt"))"
  fi
  # the strip's proof for the native module (tools/strip_compare.py, where the tree has it): switch mode keeps this
  # build's module (its record and every unit's IR) in $kept; stripped mode compares its own with it: nothing the
  # module carried lost, no unit's IR changed but for its assertions' file paths
  local kept="$S/final_kept_$name"
  if [ -f tools/strip_compare.py ] && [ "$mode" = switch ]; then
    if python -I tools/strip_compare.py keep build/clang-ee-test "$(cygpath -w "$kept")" > "$L/strip_keep.txt" 2>&1; then
      result 1 "the module kept for the strip's proof (strip_compare keep)" \
        "PASS ($(grep -o "[0-9]* carried" "$L/strip_keep.txt"))"
    else result 1 "the module kept for the strip's proof (strip_compare keep)" "FAIL: $L/strip_keep.txt"; fi
  elif [ -f tools/strip_compare.py ] && [ -d "$kept" ]; then
    python -I tools/strip_compare.py compare "$(cygpath -w "$kept")" build/clang-ee-test > "$L/strip_compare.txt" 2>&1
    if [ $? -eq 0 ]; then result 1 "the module the same as before the strip (strip_compare)" "PASS"
    else result 1 "the module the same as before the strip (strip_compare)" \
      "FAIL: $(grep -a -m1 "^  " "$L/strip_compare.txt" | cut -c1-120)"; fi
  elif [ "$mode" = stripped ]; then
    result 1 "the module the same as before the strip (strip_compare)" \
      "FAIL: nothing kept ($kept: run final.sh ROOT switch 1 before the strip)"
  fi
}

step2() {
  begin 2 "the base game: BigMatch, the mod tests"
  replay big BigMatch 3 5200
  result 2 "base: BigMatch random state (137,085 ticks)" "$(verdict_replay big)"
  running
  bash "$HERE/modprobe.sh" "$root" "$inst" > "$L/modprobe.txt" 2>&1
  if [ $? -eq 0 ]; then result 2 "mod tests (modprobe: overrides, native module, saved properties)" "PASS"
  else result 2 "mod tests (modprobe: overrides, native module, saved properties)" \
    "FAIL: $(grep -a -m1 -E "^(MISSING|UNEXPECTED|FAILED|REFUSED)" "$L/modprobe.txt" | cut -c1-120)"; fi
}

step3() {
  begin 3 "the Art of Conquest build against the five retail recordings"
  if [ "$mode" = stripped ]; then result 3 "the Art of Conquest build" "n/a (stripped: no Art of Conquest build)"; return; fi
  [ -f build/clang-test/exe/EE-AOC.exe ] || { result 3 "the Art of Conquest build" "FAIL: not linked (step 1)"; return; }
  local rec
  for rec in $RECS; do
    local retail; retail=$(cat "$REC/$rec.retail.evidence")
    # shellcheck disable=SC2046
    EE_HARNESS_OPEN_DATA="$MAIN\\build\\open_data\\tree-binary" session "aoc_$rec" $(pins "$rec")
    if ! ended "aoc_$rec"; then result 3 "AoC build vs retail $rec" "FAIL: the game did not play to its end ($L/aoc_$rec.log)"
    else result 3 "AoC build vs retail $rec" "$(verdict_cross "aoc_vs_$rec" "$retail" "$(cat "$L/aoc_$rec.evidence")")"; fi
  done
}

step4() {
  begin 4 "Empire Earth's exe with the Art of Conquest mod against the five retail recordings"
  [ -f "$mod/aoc.dll" ] || { result 4 "the exe with the mod" "FAIL: no mod folder (step 1)"; return; }
  rm -f build/clang-ee-test/fields.json
  python -I tools/harness/differential/fields.py --build build/clang-ee-test --reference > "$L/reference.txt" 2>&1 \
    || { result 4 "the exe's build recorded as the reference (fields.py)" "FAIL: $L/reference.txt"; return; }
  local rec
  for rec in $RECS; do
    local retail; retail=$(cat "$REC/$rec.retail.evidence")
    # shellcheck disable=SC2046
    mod_session "mod_$rec" $(pins "$rec")
    local mods; mods=$(verdict_mods "mod_$rec")
    if [ "$mods" != PASS ]; then result 4 "exe + mod vs retail $rec" "$mods"; continue; fi
    if ! ended "mod_$rec"; then result 4 "exe + mod vs retail $rec" "FAIL: the game did not play to its end ($L/mod_$rec.log)"; continue; fi
    result 4 "exe + mod vs retail $rec" "$(verdict_cross "mod_vs_$rec" "$retail" "$(cat "$L/mod_$rec.evidence")")"
    if [ "$mode" = switch ] && ended "aoc_$rec"; then
      result 4 "exe + mod vs the AoC build, $rec" \
        "$(verdict_cross "mod_vs_aoc_$rec" "$(cat "$L/aoc_$rec.evidence")" "$(cat "$L/mod_$rec.evidence")")"
    fi
  done
}

step5() {
  begin 5 "the exe with the mod: saved at a third (pinned), loaded, played on"
  [ -f "$mod/aoc.dll" ] || { result 5 "save and load with the mod" "FAIL: no mod folder (step 1)"; return; }
  # the save's PT: a third of f0's game with the mod (step 4's f0 session, or played here)
  # shellcheck disable=SC2046
  ended mod_f0 || mod_session mod_f0 $(pins f0)
  ended mod_f0 || { result 5 "save and load with the mod" "FAIL: the unsaved game did not play to its end"; return; }
  local end at save="$L/final_mod.ees" asave="$L/final_aoc.ees"
  end=$(cat "$L/mod_f0.end"); at=$((end / 3)); rm -f "$save" "$asave"
  # shellcheck disable=SC2046
  mod_session mod_save $(pins f0) --save-at-pt "$at" --save-pinned --stop-after-save --save-out "$(cygpath -m "$save")"
  [ -s "$save" ] || { result 5 "pinned save at PT $at with the mod" "FAIL: no save written ($L/mod_save.log)"; return; }
  result 5 "pinned save at PT $at with the mod" "PASS ($(stat -c %s "$save") bytes, $(grep -a -o "TEST save-pinned at PT [0-9]*" "$L/mod_save.log" | tail -n 1))"
  # shellcheck disable=SC2046
  mod_session mod_load $(pins f0) --load-save "$(cygpath -m "$save")"
  local mods; mods=$(verdict_mods mod_load)
  [ "$mods" = PASS ] || { result 5 "the loaded game with the mod" "$mods"; return; }
  ended mod_load || { result 5 "the loaded game played on to its end" "FAIL: it did not end ($L/mod_load.log)"; return; }
  result 5 "the loaded game played on to its end" "PASS (PT $(cat "$L/mod_load.end"))"
  if [ "$mode" = switch ]; then
    # the Art of Conquest build: the same pinned save of the same game, loaded in its own build
    # shellcheck disable=SC2046
    EE_HARNESS_OPEN_DATA="$MAIN\\build\\open_data\\tree-binary" session aoc_save $(pins f0) --save-at-pt "$at" --save-pinned \
      --stop-after-save --save-out "$(cygpath -m "$asave")"
    [ -s "$asave" ] || { result 5 "the AoC build's pinned save at PT $at" "FAIL: no save written ($L/aoc_save.log)"; return; }
    # shellcheck disable=SC2046
    EE_HARNESS_OPEN_DATA="$MAIN\\build\\open_data\\tree-binary" session aoc_load $(pins f0) --load-save "$(cygpath -m "$asave")"
    ended aoc_load || { result 5 "the AoC build's loaded game" "FAIL: it did not end ($L/aoc_load.log)"; return; }
    result 5 "the loaded game: exe + mod vs the AoC build, the same pinned save" \
      "$(verdict_cross mod_load_vs_aoc_load "$(cat "$L/aoc_load.evidence")" "$(cat "$L/mod_load.evidence")")"
  else
    # stripped: no Art of Conquest build; the mod's save loaded again, the two loaded games compared
    # shellcheck disable=SC2046
    mod_session mod_load2 $(pins f0) --load-save "$(cygpath -m "$save")"
    ended mod_load2 || { result 5 "the save loaded a second time" "FAIL: it did not end ($L/mod_load2.log)"; return; }
    result 5 "the loaded game: twice from the same save, the same stream" \
      "$(verdict_cross mod_load_twice "$(cat "$L/mod_load.evidence")" "$(cat "$L/mod_load2.evidence")")"
  fi
}

step6() {
  begin 6 "the base exe, no mod: a save made before tonight, played on"
  replay gigantic GiganticMatch 7 3500
  result 6 "base: GiganticMatch.ees (2026-11-18) loaded and replayed" "$(verdict_replay gigantic)"
}

for n in 1 2 3 4 5 6; do
  [ -z "$only" ] || [ "$only" = "$n" ] || continue
  "step$n"
done

echo
echo "===== THE FINAL TEST ($mode mode, $root, $(git log --oneline -1 | cut -c1-60))"
printf '%-4s | %-72s | %s\n' step test result
for n in 1 2 3 4 5 6; do
  [ -f "$OUT/step$n.result" ] && sed 's/ | / | /' "$OUT/step$n.result" | awk -F' [|] ' '{printf "%-4s | %-72s | %s\n", $1, $2, $3}'
  [ -f "$OUT/step$n.result" ] || printf '%-4s | %-72s | %s\n' "$n" "(not run)" ""
done
fails=$(cat "$OUT"/step*.result 2>/dev/null | grep -c " | FAIL")
echo "failed: $fails"
[ "$fails" -eq 0 ]
