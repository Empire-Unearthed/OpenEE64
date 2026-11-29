#!/bin/bash
# MAIN SESSION ONLY (it starts the game in harness sessions); never given to a helper.
# Gates G7 and G3 of Art of Conquest as a mod (design section 30, order of work S14): ROOT's Empire Earth exe with the
# Art of Conquest mod on, played and recorded PT by PT under the pins of the stored retail Art of Conquest recording
# (f0.retail.evidence; the pins wtgate.sh aoc plays), and compared by tools/harness/differential/cross.py with
#   G7  a recording of ROOT's Art of Conquest build made here under the same pins (today's reference)
#   G3  the stored retail Art of Conquest recording
# and, as the baseline of both, ROOT's Art of Conquest build with the retail recording (wtgate.sh aoc's comparison).
#   aocmod_cross.sh ROOT INSTANCE      ROOT: a checkout of OpenEE64 (this one or a worktree); INSTANCE 1..32
# ROOT's two test builds must be LINKED (wtgate.sh ROOT build ee, wtgate.sh ROOT build aoc): build/clang-ee-test with
# the mod folder its build makes, mods/Art of Conquest (aoc.dll for its exe, data.lua from the installs, mod.ini), and
# build/clang-test. Nothing is built here.
# Environment: AOCMOD_FILES=0 stages the mod folder exactly as the build made it (no files laid in, see below).
#
# How the session of Empire Earth's exe with the mod is staged (tools/harness, wave 5):
# - game_session.py --build-dir build/clang-ee-test --as-built: the exe is staged under its own name, Empire Earth.exe
#   (aoc.dll imports from the program by that name; src/Empire Earth/Mods/EEModNative.cpp refuses it under EE-AOC.exe).
# - --mod "Art of Conquest": the build's mod folder is copied into the stage's Mods folder, over what this script's
#   data tree has there, and switched on ([Mods]Art of Conquest = 1); exe_boot.stage_mod checks first that aoc.dll
#   carries the exe's build stamp and imports from Empire Earth.exe.
# - The data tree (aocmod_tree_INSTANCE here): the main checkout's tree-ee-binary, Data hard linked (Empire Earth's
#   data, as for the base gates), plus Mods\Art of Conquest\Data holding, hard linked from tree-binary (the tree the
#   Art of Conquest build plays on), every file of Art of Conquest's Data that Empire Earth's lacks or holds with other
#   bytes, except the db tables: the mod's data.lua makes those from Empire Earth's at the start. A GATE FIXTURE until
#   the build puts Art of Conquest's own files into the mod (the design's section 30, the assets part): textures,
#   models, sounds, random map scripts, AI scripts, civilizations, lobby resources, campaigns. Of the tables only
#   dbcivpowers.dat is laid in: the mod's module needs it and the mod's mod.ini says so (Data\db\dbcivpowers.dat from an
#   Art of Conquest install). dbrandommap.dat and dbterraingraytextures.dat differ between the games and are in no
#   form of the mod (data.lua's proof leaves them out): Empire Earth's are read. A mod's Data folder is searched ahead
#   of the game's (EEModAddDataDirectories), so these files are found where the game looks them up through its data
#   path; one it looks up another way stays Empire Earth's (what a run shows). The root files that differ between the
#   two trees are only listed.
# - The recorder (record.py) hashes for Empire Earth's exe the members it hashes for the original (fields.reference),
#   read by name from Empire Earth's layout; the members that build holds otherwise are listed offline first
#   (fields.py --reference) and none that the hashes take may be among them.
# - The last epoch is the last line of the lobby's list (ai_game.py, 185=#-1): Space Age when the mod's epoch is there.
#   The three records' lobby choices (lobby.json: line by line) are compared: another set-up is NOT THE SAME GAME.
#
# What PASS takes (each failed one is named, and the gate exits 1):
# - each session: the harness exits 0 with its AI GAME end line (a stall or crash has none), its stream reaches the PT
#   that line names; for the mod's session, Mods\mods.log has Art of Conquest on, its native module aoc.dll started,
#   and no NOT RUNNING line of it;
# - the three lobby records the same choices;
# - each comparison (cross.py --json): whole (beyond the known members below, by the snapshots: cross.py --known),
#   float, terrain, rng and nunits identical over the common PTs, and the
#   common PTs every PT of the shorter stream (inputs and ct.left are printed, not taken: the retail recording's inputs
#   column differs from the builds' from early on, as wtgate.sh aoc shows). The retail recording runs longer than a
#   session's 600 game seconds, so G3 covers what the mod's session played, not the retail recording's whole length.
# A PASS is of Empire Earth's exe with the build's mod folder AND this gate's fixture (the files laid into
# Mods\Art of Conquest\Data, below): not of the mod as built alone. The PASS line says which.
#
# Known (session 5, wave 7; DEVIATIONS.md, FIXES.md):
#   mU356, mU35E   retail Art of Conquest's own unset memory: no code of either game writes or reads them (a search of
#                  both trees finds only Empire Earth's ctor's 0), nothing saves, hashes or sends them, and retail
#                  holds the allocator's fill there (47789 = 0xbaad, half of 0xbaadf00d at offsets 2 mod 4). Under the
#                  mod Empire Earth's EEComplexUnit ctor runs and leaves 0: it stays (the ctor is two texts, by the
#                  orchestrator's ruling), so these two differ from retail in every unit, and mean nothing.
#   mDisabledReason  retail's own unset memory: its ctor never writes it before SetDisabled (0xbaadf00d at PT 0);
#                  both our builds start it at 0 (FIXES.md, EEComplexUnit::EEComplexUnit, zero-init), so it differs
#                  from retail only, never between our builds. No rule reads it before SetDisabled writes it
#                  (IsProtected tests mIsDisabled first); a saved game stores it (retail: the fill; ours: 0).
#                  record.EXCLUDE classes it 'zerofill'.
#
# Logs (here): aocmod_<run>.log (the session's output), aocmod_<run>.lobby.json, aocmod_ee.mods.log (the stage's
# Mods\mods.log), aocmod_<comparison>.txt / .json (cross.py), aocmod_reference.txt (fields.py --reference),
# aocmod_<run>.evidence (the evidence folder).
HERE="$(cd "$(dirname "$0")" && pwd)"   # tools/harness/gates
MAIN="$(cygpath -w "${EE_GATES_MAIN:-$(cd "$HERE/../../.." && pwd)}")"   # the checkout whose data trees and toolchain are used
S="${EE_GATES_OUT:-$(cygpath -u "$MAIN")/build/gates}"; mkdir -p "$S"   # what the gate writes
R="$(cygpath -u "${EE_GATES_RECORDINGS:?set EE_GATES_RECORDINGS to the recordings folder (saves/, NAME.retail.evidence): README.md}")"
root=$1; inst=$2
case "$inst" in ''|*[!0-9]*) echo "usage: aocmod_cross.sh ROOT INSTANCE (1..32)"; exit 2;; esac
[ "$inst" -ge 1 ] && [ "$inst" -le 32 ] || { echo "usage: aocmod_cross.sh ROOT INSTANCE (1..32)"; exit 2; }
export PATH="/c/Program Files/LLVM/bin:/c/Program Files/7-Zip:$PATH"
export EE_TOOLCHAIN="$MAIN\\toolchain"
export EE_SDL3="$MAIN\\build\\xbuild\\windows-x86_64\\sdl3"
export EE_OPEN_DATA="$MAIN\\build\\open_data"
unset EE_TEST_NATIVE_PROBE EE_TEST_OVERRIDE_PROBE EE_TEST_MOD_EVENT EE_TEST_MOD_TABLES EE_TEST_SYNC EE_TEST_REPLAY \
      EE_TEST_SEED EE_TEST_LOCKSTEP EE_DATA_ROOT EE_HARNESS_OPEN_DATA EE_HARNESS_TEXT_DB EE_HARNESS_OPEN_ASSETS
cd "$root" || exit 1
# AOCMOD_RETAIL: another stored retail recording (a file holding its evidence folder; default f0.retail.evidence), and
# AOCMOD_GAME: the pins of its game in place of f0's (default "--ai-players 2 --map-size Small --max-game-seconds 600";
# a map type, a start epoch and the like as --map-type NAME, --lobby 183=NAME), as that recording was made
retail=$(cat "${AOCMOD_RETAIL:-$R/f0.retail.evidence}")
read -r -a game <<< "${AOCMOD_GAME:---ai-players 2 --map-size Small --max-game-seconds 600}"
mod="build/clang-ee-test/mods/Art of Conquest"

# AOCMOD_PARALLEL=1 (default off): several cross runs side by side, one INSTANCE each (the harness arms the mutex
# bypass); a game process is then refused only when its program is NOT a harness stage's (build\boot\windowed_f_N),
# so the owner's own exe still stops the run. AOCMOD_TAG names this run's files here (aocmod_TAG_*; default none:
# aocmod_*); in parallel mode the builds' fields.json is not removed (another run may be reading it).
P="$S/aocmod${AOCMOD_TAG:+_$AOCMOD_TAG}_"
running() {
  if [ "${AOCMOD_PARALLEL:-0}" = 1 ]; then
    local other
    other=$(powershell -NoProfile -Command "Get-Process | Where-Object { \$_.ProcessName -match 'empire|EE-AOC' -and \$_.Path -notlike '*\build\boot\windowed_f_*' } | ForEach-Object { \$_.Id.ToString() + ' ' + \$_.Path }" | tr -d '\r')
    if [ -n "$other" ]; then
      echo "$other"; echo "REFUSED: a game that is not a harness stage's is running (above). Close it and run again."; exit 3
    fi
  elif tasklist | grep -i -E "empire|EE-AOC"; then
    echo "REFUSED: a game process is running (above); it holds the single-copy lock. Close it and run again."; exit 3
  fi
}
running
[ -f "build/clang-ee-test/exe/Empire Earth.exe" ] || { echo "build/clang-ee-test is not linked: wtgate.sh $root build ee"; exit 1; }
[ -f "build/clang-test/exe/EE-AOC.exe" ] || { echo "build/clang-test is not linked: wtgate.sh $root build aoc"; exit 1; }
for f in mod.ini aoc.dll data.lua; do
  [ -f "$mod/$f" ] || { echo "$mod/$f is missing: the Empire Earth build makes the mod folder (wtgate.sh $root build ee)"; exit 1; }
done
[ -d "$retail" ] || { echo "the retail recording $retail is missing"; exit 1; }

# ---- offline: the recorded members Empire Earth's build holds otherwise than the reference
[ "${AOCMOD_PARALLEL:-0}" = 1 ] || rm -f build/clang-ee-test/fields.json build/clang-test/fields.json   # (made again from the two builds' dumps, each as its own game)
python -I tools/harness/differential/fields.py --build build/clang-ee-test --reference > "${P}reference.txt" 2>&1
code=$?; grep -E "lacked|elsewhere|extra|container|REFUSED|NOT IN" "${P}reference.txt" | cut -c1-200
if [ $code -ne 0 ]; then echo "FAILED: fields.py --reference (${P}reference.txt): Empire Earth's build cannot be recorded as the reference"; exit 1; fi

# ---- the data tree of the mod's session
tree="${P}tree_$inst"
python -I - "$MAIN\\build\\open_data\\tree-ee-binary" "$MAIN\\build\\open_data\\tree-binary" "$(cygpath -w "$tree")" \
  "${AOCMOD_FILES:-1}" > "${P}tree.txt" 2>&1 <<'EOF' || { cat "${P}tree.txt"; exit 1; }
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
cat "${P}tree.txt"
fixture=$(grep -a -m1 "^Mods.Art of Conquest.Data: " "${P}tree.txt" | tr -d '\r')
treew=$(cygpath -w "$tree")
stage="$root/build/boot/windowed_f_$inst"

bad=0
# session RUN [harness args]: the ai-game of the retail recording's pins, recorded (the build and its data come from
# the caller's arguments and environment); bad=1 unless the harness exits 0 with the AI GAME end line, and end_RUN
# holds the PT that line names (the stream must reach it: checked with the comparisons)
session() {
  local run=$1; shift
  running
  attrib -R "build\boot\windowed_f_$inst\*" //S //D > /dev/null 2>&1
  rm -f "${P}$run.log" "${P}$run.evidence" "${P}$run.lobby.json"
  echo "--- session $run"
  python -I tools/harness/game_session.py --instance "$inst" --quiet --exercise ai-game "${game[@]}" \
    --difficulty Hard --time-factor 32 --no-render --seed 2 --pt-rate 40 --lockstep \
    --diff-stream auto --diff-snapshot-every 100 --timeout 2400000 "$@" > "${P}$run.log" 2>&1
  local code=$?
  echo "session $run: harness exit $code"
  grep -a "AI GAME\|FAILED\|^STOP\|mods: \|REFUSED\|record: " "${P}$run.log" | cut -c1-200
  [ $code -eq 0 ] || { echo "FAILED: session $run: the harness exited $code"; bad=1; }
  local end; end=$(grep -a -o "^AI GAME [^:]*: PT [0-9]*" "${P}$run.log" | tail -n 1 | grep -o "[0-9]*$")
  [ -n "$end" ] || { echo "FAILED: session $run: no AI GAME end line (the game did not play to its end)"; bad=1; }
  eval "end_$run=\${end:-0}"
  local xe; xe=$(grep -a -o "EVIDENCE .*" "${P}$run.log" | cut -d' ' -f2 | tr -d '\r')
  echo "$xe" > "${P}$run.evidence"
  [ -n "$xe" ] && tail -n 1 "$xe/diff.stream.gz.record.log" 2>/dev/null | cut -c1-160
  [ -n "$xe" ] && cp "$xe/lobby.json" "${P}$run.lobby.json" 2>/dev/null
}

# the Art of Conquest build (as wtgate.sh aoc plays it), then Empire Earth's exe with the mod: one after the other
# (no EE_GAME: fields.typed takes each build's game from its exe, and the reference is always Art of Conquest's)
EE_HARNESS_OPEN_DATA="$MAIN\build\open_data\tree-binary" session aoc
EE_HARNESS_OPEN_DATA="$treew" session ee --build-dir build/clang-ee-test --as-built --mod "Art of Conquest"
cp "$stage/Mods/mods.log" "${P}ee.mods.log" 2>/dev/null || echo "session ee: no Mods\mods.log in $stage"
echo "=== the mods (aocmod_ee.mods.log)"
grep -a -i -E "left out|failed|refused|started|running|searched|overrides|error" "${P}ee.mods.log" 2>/dev/null | tr -d '\r' | cut -c1-200
# (the lines EEModManager::ResolveMods and EEModLoadNatives write: src/Empire Earth/Mods)
mods=$(tr -d '\r' < "${P}ee.mods.log" 2>/dev/null)
echo "$mods" | grep -q "^  on   Art of Conquest (" || { echo "FAILED: mods.log: Art of Conquest is not on"; bad=1; }
echo "$mods" | grep -q "^Art of Conquest: its native module aoc.dll started" \
  || { echo "FAILED: mods.log: Art of Conquest's native module aoc.dll did not start"; bad=1; }
if echo "$mods" | grep -q -E "^(Art of Conquest: NOT RUNNING|  NOT RUNNING  Art of Conquest:)"; then
  echo "FAILED: mods.log: Art of Conquest is NOT RUNNING (above)"; bad=1
fi

# ---- the set-ups: the lobby lines each record chose
python -I - "$retail/lobby.json" "${P}aoc.lobby.json" "${P}ee.lobby.json" <<'EOF' || bad=1
import json, pathlib, sys
names = ("retail", "Art of Conquest build", "Empire Earth exe + mod")
chosen = []
for path in sys.argv[1:]:
    p = pathlib.Path(path)
    chosen.append({c["control"]: c["line"] for c in json.loads(p.read_text())["chosen"]} if p.exists() else None)
if any(c is None for c in chosen):
    sys.exit("lobby: %s has no lobby.json (the session did not reach the lobby's start)"
             % ", ".join(n for n, c in zip(names, chosen) if c is None))
for n, c in zip(names, chosen):
    print("lobby %-24s last epoch %r, map %r %r, difficulty %r" % (n, c.get(185), c.get(179), c.get(177), c.get(207)))
other = [(k, [c.get(k) for c in chosen]) for k in sorted(set().union(*chosen)) if len({c.get(k) for c in chosen}) > 1]
for k, v in other:
    print("lobby control %d differs: %s" % (k, " | ".join("%s %r" % (n, x) for n, x in zip(names, v))))
if other:
    sys.exit("NOT THE SAME GAME: the lobby choices differ")
print("lobby: the same choices in the three records")
EOF

# ---- the comparisons
# compare NAME A B [END]: cross.py of A and B; bad=1 unless whole, float, terrain, rng and nunits are identical over
# the common PTs, the common PTs are every PT of the shorter stream, and (END given: B is a session's stream) B
# reaches PT END, the session's AI GAME end
compare() {
  local name=$1 a=$2 b=$3 end=$4
  rm -f "${P}$name.json"
  # the known members below (cross.py --known): the stream's `whole` hashes them, so cross.py clears `whole` by the
  # snapshots (every 100 PTs) with them left out, and names the first snapshot where another whole member differs
  python -I tools/harness/differential/cross.py "$a" "$b" --known mU356 --known mU35E --known mDisabledReason \
    --json "${P}$name.json" > "${P}$name.txt" 2>&1
  local code=$?
  echo "=== $name: cross.py exit $code (0 identical, 1 different, 2 not comparable): ${P}$name.txt"
  sed -n 1,10p "${P}$name.txt"; grep -n "^PT \|by member\|NOT COMPARABLE\|beyond known" "${P}$name.txt" | cut -c1-250
  [ $code -eq 0 ] || bad=1
  python -I - "${P}$name.json" "$name" "$end" <<'EOF' || bad=1
import json, pathlib, sys
path, name, end = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3]
if not path.exists():
    sys.exit("FAILED: %s: cross.py wrote no result" % name)
r = json.loads(path.read_text())
bad = ["%s first differs at PT %d" % (k, r["first"][k]) for k in ("rng", "nunits") if k in r["first"]]
if r["common"] != min(r["a_pts"], r["b_pts"]) or r["last"] != min(r["a_last"], r["b_last"]):
    bad.append("the common PTs (%d, to PT %d) are not the shorter stream's (A %d to PT %d, B %d to PT %d)"
               % (r["common"], r["last"], r["a_pts"], r["a_last"], r["b_pts"], r["b_last"]))
if end and r["b_last"] < int(end):
    bad.append("B's stream ends at PT %d, before its session's end at PT %s" % (r["b_last"], end))
for b in bad:
    print("FAILED: %s: %s" % (name, b))
sys.exit(1 if bad else 0)
EOF
}
xa=$(cat "${P}aoc.evidence"); xe=$(cat "${P}ee.evidence")
[ -n "$xa" ] && [ -f "$xa/diff.stream.gz" ] || { echo "FAILED: the Art of Conquest build's session left no record"; exit 1; }
[ -n "$xe" ] && [ -f "$xe/diff.stream.gz" ] || { echo "FAILED: the session of Empire Earth's exe with the mod left no record"; exit 1; }
compare baseline "$retail" "$xa" "$end_aoc"
compare g7 "$xa" "$xe" "$end_ee"
compare g3 "$retail" "$xe" "$end_ee"
if [ $bad -eq 0 ]; then
  echo "PASS: G7 and G3 identical (whole beyond the known members, float, terrain, rng, nunits over every PT of the shorter stream; the baseline too)"
  echo "      of Empire Earth's exe with the build's Art of Conquest mod folder and this gate's fixture: $fixture"
else
  echo "NOT PASSED (above)"
fi
exit $bad
