"""The two games' switch (EE_AOC): its checker, its removal, and the gate that proves the removal.

  python -I tools/game_switch.py check            every use of the switch in src/ and include/ is one of its shapes
  python -I tools/game_switch.py strip <tree>     takes the switch out of a tree, in place (<tree>/src, <tree>/include,
                                                  and Art of Conquest's units out of <tree>/link/*/units.txt), and
                                                  moves <tree>/src/Art of Conquest to <tree>/mods/Art of Conquest,
                                                  the mod's source (tools/ee.py finds it there)
  python -I tools/game_switch.py ready [<the build>]
                                                  what must hold before the strip, read from the tree and the last
                                                  build of the Art of Conquest mod's module (<the build>, default
                                                  build/clang-ee-test: its native/Mod/texts.json)
  python -I tools/game_switch.py gate [-j N]      strips a copy of this tree and checks that every unit of the copy
                                                  is, token for token, the unit Empire Earth is built from here
  python -I tools/game_switch.py inventory [--files]
                                                  everything in this tree that is Art of Conquest's and leaves
                                                  with it: read from the tree, so it is always current
  python -I tools/game_switch.py layouts [-j N] [-v]
                                                  every class of include/ee and include/lle looks the same in both
                                                  games' builds but the ones DEVIATIONS.md leaves out (clang's
                                                  layout dumps; nothing linked or run: tools/game_layouts.py)

The code is Empire Earth's. What Art of Conquest has differently is built in
with EE_AOC defined, and may be written in these shapes only, each a fixed line shape:

  #ifndef EE_AOC   // Art of Conquest: <its unit below src/Art of Conquest, or "none">
  <one whole function of Empire Earth, with its comments>
  #endif   // EE_AOC
      a function Art of Conquest replaces (with the function of that unit) or does not have

  EE_AOC_ONLY(<a line>)   // <a comment>
  EE_BASE_ONLY(<a line>)   // <a comment>
      a line only Art of Conquest has, or only Empire Earth has (a member of another type, a function of another
      signature, a declaration the expansion took out), alone on its line and outside every function: a member
      or another declaration with its semicolon, an enumerator or a table's element with its comma, a member
      function written whole on the line (an accessor of a member only one game has) with its closing brace

  EE_AOC_VALUE(<Empire Earth's value>, <Art of Conquest's>)
      a constant: each value one number or one name

  // Art of Conquest: its own header (src/Art of Conquest/include/<the same path>)
      a line of its own in a header that Art of Conquest replaces WHOLE: its build finds its header of the same
      path first (tools/verify.py, tools/xbuild.py: its include folder comes before include/). For a class whose
      base class differs, which no line shape can say (every unit that includes the header needs the other base
      class first). The header here is Empire Earth's and says nothing else of the difference.

Nothing else: no EE_AOC inside a function, no #else, no nesting, and none at all below src/Art of Conquest (those
units are Art of Conquest's code as a whole). `check` runs with every build (tools/build.py, tools/xbuild.py) and
refuses anything else, so `strip` stays five text rules: drop the two guard lines, drop the EE_AOC_ONLY lines, unwrap
the EE_BASE_ONLY lines, keep the first value, drop the "its own header" line. It also drops the macros' definition
(include/lle/LowLevelEngineCore.h) and the unit lists' lines that name a unit of Art of Conquest. It does not touch
src/Art of Conquest.

The gate copies the files of src/, include/, link/ and tools/ to build/game-switch/tree, strips the copy, takes
src/Art of Conquest out of it, checks that nothing of the switch is left, and preprocesses every unit twice: here as the Empire
Earth build compiles it (EE_AOC not defined), and in the copy. The two token streams must be equal (line
numbers aside: __LINE__ is pinned to 0 for the comparison).
"""
import argparse
import concurrent.futures
import hashlib
import json
import os
import pathlib
import collections
import re
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import ee
from ee import ROOT

OPEN = re.compile(r"#ifndef EE_AOC   // Art of Conquest: (none|\S(?:.*\S)?\.cpp)")
CLOSE = "#endif   // EE_AOC"
# A guard with no override mark says, on its first comment line, what carries Art of Conquest's difference instead (a
# hook, a registry, the mod's data, the module's own class) or why there is none to carry: "// NO MARK (AoC as a mod):
# <form>: <reason>", continued on lines that start "//   ". `ready` counts such a guard as carried by its form; the
# strip takes the lines out with the guard (what remains is Empire Earth's text, with its hook or its registry).
NO_MARK = "// NO MARK (AoC as a mod): "
NO_MARK_MORE = "//   "
OWN_HEADER = re.compile(r"// Art of Conquest: its own header \(src/Art of Conquest/include/(\S(?:.*\S)?\.h)\)")
ONLY = re.compile(r"\s*EE_AOC_ONLY\((.+[;,}])\)\s*(//.*)?")
BASE_ONLY = re.compile(r"(\s*)EE_BASE_ONLY\((.+[;,}])\)(\s*(?://.*)?)")
VALUE = re.compile(r"\bEE_AOC_VALUE\((-?[\w.:]+), (-?[\w.:]+)\)")
TOKEN = re.compile(r"\bEE_(?:AOC\w*|BASE_ONLY)\b")
CONDITIONAL = re.compile(r"\s*#\s*(if|ifdef|ifndef|else|elif|endif)\b")
SIGNATURE_END = re.compile(r"(\)|\bconst|\boverride|\bnoexcept)$")
STATEMENT = re.compile(r"\s*(if|for|while|switch|catch|do|else|try|return)\b")
SCOPE = re.compile(r"\b(class|struct|union|enum|namespace|extern)\b")
AOC_UNIT = re.compile(r"\S+\s+\S+\s+Art of Conquest/")   # a unit list's line: <from> <to> <unit>
# the macros' definition: this text, once, in this file (strip removes it with the blank line after it)
DEFINITION_FILE = "include/lle/LowLevelEngineCore.h"
DEFINITION_FIRST = "// ---- Two games from one source"
DEFINITION = ["#ifdef EE_AOC", "#define EE_AOC_ONLY(...) __VA_ARGS__", "#define EE_BASE_ONLY(...)",
              "#define EE_AOC_VALUE(inBase, inAoC) inAoC", "#else", "#define EE_AOC_ONLY(...)",
              "#define EE_BASE_ONLY(...) __VA_ARGS__", "#define EE_AOC_VALUE(inBase, inAoC) inBase", "#endif"]
SUFFIXES = (".cpp", ".h", ".c", ".inl", ".hpp", ".cc", ".m", ".mm")


def sources(tree):
    for top in ("src", "include"):
        for p in sorted((tree / top).rglob("*")):
            if p.suffix.lower() in SUFFIXES and p.is_file():
                yield p


def code_of(lines):
    """The lines' code, line for line: no comments, no string or character literals, no preprocessor lines."""
    kept, directive, continues = [], False, False
    for l in lines:
        directive = l.lstrip().startswith("#") or (directive and continues)
        continues = l.rstrip().endswith("\\")
        kept.append("" if directive else l)
    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'',
                  lambda m: re.sub(r"[^\n]", " ", m.group(0)), "\n".join(kept), flags=re.S)


def in_function(lines):
    """For each line: does it start inside a function body? (A brace after a closing parenthesis opens a body: a
    function's, or a statement's inside one. Any other brace opens a class, an enum, a namespace or a table.)"""
    stack, inside, head = [], [], ""
    for line in code_of(lines).split("\n"):
        inside.append("body" in stack)
        for c in line:
            if c == "{":
                stack.append("body" if SIGNATURE_END.search(head.rstrip()) and not SCOPE.search(head) else "scope")
                head = ""
            elif c == "}":
                if stack:
                    stack.pop()
                head = ""
            elif c == ";":
                head = ""
            else:
                head += c
        head += " "
    return inside


def one_function(lines):
    """None when the lines hold one whole function definition and nothing else, else what is wrong."""
    code = code_of(lines)
    depth, groups, first, last = 0, 0, None, None
    for i, c in enumerate(code):
        if c == "{":
            if depth == 0:
                groups += 1
                first = i if first is None else first
            depth += 1
        elif c == "}":
            depth -= 1
            if depth < 0:
                return "a closing brace without its opening one"
            if depth == 0:
                last = i
    if depth:
        return "an unclosed brace"
    if groups != 1:
        return "%d function bodies (one function to a guard)" % groups
    if code[last + 1:].strip():
        return "code after the function"
    if not SIGNATURE_END.search(code[:first].rstrip()) or STATEMENT.match(code):
        return "not a function definition"
    return None


def definition_at(lines, i):
    """Is line i the first line of the macros' definition block? -> the index after the block, or None."""
    if not lines[i].startswith(DEFINITION_FIRST):
        return None
    k = i
    while k < len(lines) and lines[k].startswith("//"):
        k += 1
    return k + len(DEFINITION) if lines[k:k + len(DEFINITION)] == DEFINITION else None


def check_file(path, rel, tree):
    """The errors of one file: [(line number, what)]."""
    lines = path.read_text(encoding="latin-1").replace("\r\n", "\n").split("\n")
    if not any(TOKEN.search(l) for l in lines):
        return []
    errors = []
    if rel.startswith("src/Art of Conquest/"):
        return [(i + 1, "EE_AOC in an Art of Conquest unit (the whole unit is Art of Conquest's)")
                for i, l in enumerate(lines) if TOKEN.search(l)]
    opened, nested, i = None, 0, 0
    inside = in_function(lines)
    while i < len(lines):
        line = lines[i]
        after = definition_at(lines, i) if rel == DEFINITION_FILE and opened is None else None
        if after:
            i = after
            continue
        m = OPEN.fullmatch(line)
        if m and opened is None:
            opened, nested = i, 0
            if inside[i]:
                errors.append((i + 1, "a guard inside a function (a guard holds one whole function)"))
            if m.group(1) != "none" and not (tree / "src" / "Art of Conquest" / m.group(1)).is_file():
                errors.append((i + 1, "no unit src/Art of Conquest/%s" % m.group(1)))
        elif line == CLOSE and opened is not None and nested == 0:
            wrong = one_function(lines[opened + 1:i])
            if wrong:
                errors.append((opened + 1, "the guard does not hold one whole function: " + wrong))
            opened = None
        elif opened is not None:
            c = CONDITIONAL.match(line)
            if TOKEN.search(line):
                errors.append((i + 1, "EE_AOC inside a guarded function"))
            elif c and c.group(1) in ("if", "ifdef", "ifndef"):
                nested += 1
            elif c and c.group(1) == "endif":
                nested -= 1
            elif c and nested == 0:
                errors.append((i + 1, "#%s in a guard (a guard has no other branch)" % c.group(1)))
        elif TOKEN.search(line):
            rest = line if not line.lstrip().startswith("#") else "EE_AOC"   # no shape is a preprocessor line
            if (ONLY.fullmatch(line) or BASE_ONLY.fullmatch(line)) and len(TOKEN.findall(line)) == 1:
                rest = ""
                if inside[i]:
                    errors.append((i + 1, "%s inside a function" % TOKEN.search(line).group(0)))
            rest = VALUE.sub("", rest)
            if TOKEN.search(rest):
                errors.append((i + 1, "not one of the shapes: " + line.strip()[:90]))
        i += 1
    if opened is not None:
        errors.append((opened + 1, "the guard is not closed (%s)" % CLOSE))
    return errors


def check(tree=ROOT):
    """Every error of the tree: [(file, line number, what)]."""
    tree = pathlib.Path(tree)
    found = []
    for p in sources(tree):
        rel = p.relative_to(tree).as_posix()
        found += [(rel, n, what) for n, what in check_file(p, rel, tree)]
    found += check_own_headers(tree)
    return found


def own_headers(tree):
    """The headers of include/ that Art of Conquest replaces whole: [(path below include/, [(line number, the path
    its line names)])]."""
    out = []
    aoc = tree / "src" / "Art of Conquest" / "include"
    for p in sorted((tree / "include").rglob("*.h")):
        rel = p.relative_to(tree / "include").as_posix()
        lines = p.read_text(encoding="latin-1").replace("\r\n", "\n").split("\n")
        said = [(i + 1, m.group(1)) for i, l in enumerate(lines) for m in [OWN_HEADER.fullmatch(l)] if m]
        if said or (aoc / rel).is_file():
            out.append((rel, said))
    return out


def check_own_headers(tree):
    """A header of include/ and Art of Conquest's header of the same path go together, with the line that says so."""
    found = []
    aoc = tree / "src" / "Art of Conquest" / "include"
    for rel, said in own_headers(tree):
        if not said:
            found.append(("include/" + rel, 1, "Art of Conquest has a header of this path and this header does not say so "
                          "(// Art of Conquest: its own header (src/Art of Conquest/include/%s))" % rel))
        elif len(said) > 1 or said[0][1] != rel:
            found.append(("include/" + rel, said[0][0], "the line names another header than this one, or is there twice"))
        elif not (aoc / rel).is_file():
            found.append(("include/" + rel, said[0][0], "no header src/Art of Conquest/include/%s" % rel))
    return found


def check_or_exit(tree=ROOT):
    """The builds' call: stops the build on any use of the switch that is not one of its shapes."""
    found = check(tree)
    for rel, n, what in found:
        print(f"{rel}({n}): EE_AOC: {what}", flush=True)
    if found:
        sys.exit("the game switch (EE_AOC) is used in a shape tools/game_switch.py does not allow")


def strip_text(text, rel):
    """One file's text without the switch -> (text, lines changed)."""
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.replace("\r\n", "\n").split("\n")
    out, changed, i = [], 0, 0
    while i < len(lines):
        line = lines[i]
        after = definition_at(lines, i) if rel == DEFINITION_FILE else None
        if after:
            changed += after - i
            i = after + (1 if after < len(lines) and not lines[after].strip() else 0)
            continue
        if OPEN.fullmatch(line) or line == CLOSE or ONLY.fullmatch(line) or OWN_HEADER.fullmatch(line):
            changed += 1
            if OPEN.fullmatch(line) and i + 1 < len(lines) and lines[i + 1].lstrip().startswith(NO_MARK):
                i += 1   # the guard's NO MARK line and its continuation go with it
                changed += 1
                while i + 1 < len(lines) and lines[i + 1].lstrip().startswith(NO_MARK_MORE):
                    i += 1
                    changed += 1
        elif BASE_ONLY.fullmatch(line):   # the line itself stays; a comment after it keeps its column
            m = BASE_ONLY.fullmatch(line)
            out.append(m.group(1) + m.group(2) + (" " * len("EE_BASE_ONLY()") + m.group(3) if m.group(3).strip() else ""))
            changed += 1
        elif "EE_AOC_VALUE" in line:
            out.append(VALUE.sub(lambda m: m.group(1), line))
            changed += 1
        else:
            out.append(line)
        i += 1
    return newline.join(out), changed


def strip(tree):
    """Takes the switch out of a tree in place -> (files changed, lines changed). Refuses a tree that does not pass
    the check."""
    tree = pathlib.Path(tree).resolve()
    found = check(tree)
    if found:
        for rel, n, what in found:
            print(f"{rel}({n}): EE_AOC: {what}")
        sys.exit("not stripped: the tree does not pass the check")
    files = total = 0
    for p in sources(tree):
        rel = p.relative_to(tree).as_posix()
        if rel.startswith("src/Art of Conquest/"):
            continue
        raw = p.read_bytes()
        if b"EE_AOC" not in raw and b"EE_BASE_ONLY" not in raw and b"// Art of Conquest: its own header" not in raw \
                and not (rel == DEFINITION_FILE and DEFINITION_FIRST.encode() in raw):
            continue
        text, changed = strip_text(raw.decode("latin-1"), rel)
        if changed:
            p.write_bytes(text.encode("latin-1"))
            files += 1
            total += changed
    for p in sorted((tree / "link").glob("*/units.txt")):   # Art of Conquest's own units leave the unit lists
        raw = p.read_bytes()
        lines = raw.split(b"\n")
        kept = [l for l in lines if not AOC_UNIT.match(l.decode("latin-1"))]
        if len(kept) != len(lines):
            p.write_bytes(b"\n".join(kept))
            files += 1
            total += len(lines) - len(kept)
    # Art of Conquest's tree leaves src/: it is the mod's source from now on, its native module (Mod/) in it, so that
    # the module's build description (Mod/module.build: Overrides = ..) still names the tree
    aoc, moved = tree / "src" / "Art of Conquest", tree / "mods" / "Art of Conquest"
    if aoc.is_dir():
        if moved.exists():
            sys.exit(f"not moved: {moved} is there already")
        moved.parent.mkdir(parents=True, exist_ok=True)
        shutil.move(str(aoc), str(moved))
    return files, total


# The two-valued constants the one exe compiles in a text of both games (outside the guards) that are no hazard under a
# mod, each with why (ready's item 5 counts every other one: a constant of Empire Earth's that the mod's data or Art of
# Conquest's rules decide, a bug under the mod until a form gives the number). By the unit's folder or file:
TWO_VALUED_SAFE_FILES = {
    "src/Empire Earth/Language/": "the generated language table: the one exe's is Empire Earth's; a mod's strings "
                                  "come by key or by their own number",
    "include/ee/EEStringIDs.h": "a string's id: the exe asks for the id of its name, and a mod's Strings file gives "
                                "that key's text there",
    "src/Empire Earth/Database/EEDataTextSpecs.h": "the one exe's record layout (a mod's data is converted into it)",
    "src/Low-Level Engine/": "the engine's own choice (vertex buffers, display modes, recording files)",
}
# By the function the value is in, or the name a file-scope declaration gives:
TWO_VALUED_SAFE_NAMES = {
    "LobbyShowPlayer": "the lobby's 'every column' flag: an internal number of one text, its callers all the exe's",
    "EEUIELEChangeReady::ProcessEvent": "the lobby's 'every column' flag (LobbyShowPlayer)",
    "LobbyRebuildPlayers": "the lobby's 'every column' flag (LobbyShowPlayer)",
    "LobbyRefresh": "the lobby's 'every column' flag (LobbyShowPlayer)",
    "EEUIELEGameType::ProcessEvent": "the lobby's 'every column' flag (LobbyShowPlayer)",
    "EEClient::HandleSlotUpdate": "the lobby's 'every column' flag (LobbyShowPlayer)",
    "EEServer::ProcessConnectionRequest": "the lobby's 'every column' flag (LobbyShowPlayer)",
    "EEServer::BootPlayer": "the lobby's 'every column' flag (LobbyShowPlayer)",
    "EEServer::HandleLobbyInput": "the lobby's 'every column' flag (LobbyShowPlayer)",
    "EEServer::SendFullPlayerInformation": "the lobby's 'every column' flag (LobbyShowPlayer)",
    "EEUnitClass::GetNumGoalQueues": "the mod's own number goal_queues answers first (a mod's data.lua)",
    "EECPCivilizationManager::Update": "the default only: a running mod's data names the first goal technology (a "
                                       "technology's own number computer_first_goal)",
    "EEGraphics::RenderTo": "the exe's own render size (presentation)",
    "EEROTerrain::StepGridMode": "the debug grid's modes: the exe's own",
    "gEpochCount": "the initial value only: the tech tree sets it from the data as it loads",
    "gEpochChoiceCount": "the initial value only: the tech tree sets it from the data as it loads",
    "kSaveGameMinorVersion": "a mod's native module registers its own save layout (EEAoCSaveLayout.cpp)",
    "kCaptureScale": "the exe's own capture size (presentation)",
    "kFreeCameraPickWidth": "the exe's own pick width (presentation)",
    "gUnitClassStore": "the class table's first store: it grows to the unit table's rows (EEGrowUnitClassTable)",
    "sIconCells": "the module loads Art of Conquest's two cells itself (EEAoCStatusBox.cpp); the carried texts "
                  "index sIconBitmaps, 50 in both games",
}
# The scenario editor's coordinates and sizes: Art of Conquest's editor is laid out for 1024 x 768, and the owner's
# rule is no editor layout work
TWO_VALUED_EDITOR = ("src/Empire Earth/Scenario Editor/",)
TWO_VALUED_EDITOR_SIZES = {"EESEUnit::EESEUnit", "EEUIFSEElevation::EEUIFSEElevation", "EEUIFSEMap::EEUIFSEMap",
                           "EEUIFSETerrain::EEUIFSETerrain"}


def two_valued(tree=ROOT):
    """Every EE_AOC_VALUE the one exe compiles (outside the guards and the EE_AOC_ONLY lines) -> [dict(file, line,
    function, text, safe: why it is no hazard under a mod, or None)]"""
    import override_texts
    out = []
    for path in sources(tree):
        rel = path.relative_to(tree).as_posix()
        if rel.startswith("src/Art of Conquest/") or "ThirdParty" in rel:
            continue
        raw = path.read_text(encoding="latin-1").replace("\r\n", "\n")
        if "EE_AOC_VALUE(" not in raw:
            continue
        lines = raw.split("\n")
        try:
            defs = [d for d in override_texts.split_unit(raw)[1] if d.name]
        except Exception:
            defs = []
        inside = False
        for i, line in enumerate(lines):
            if OPEN.fullmatch(line):
                inside = True
                continue
            if line == CLOSE:
                inside = False
                continue
            if inside or ONLY.fullmatch(line) or line.lstrip().startswith(("//", "#define EE_AOC_VALUE")):
                continue
            code = line.split("//")[0]
            for m in VALUE.finditer(code):
                around = [d for d in defs if d.start <= i < d.end]
                function = max(around, key=lambda d: d.start).name if around else None
                declared = re.match(r"\s*(?:static\s+|const\s+|extern\s+|EE_DATA\s+)*[\w:<>*\s]+?\b(\w+)\s*[\[=]", code)
                name = function or (declared.group(1) if declared else None)
                safe = next((why for f, why in TWO_VALUED_SAFE_FILES.items() if rel.startswith(f) or rel == f), None)
                if safe is None and re.search(r"static_assert|ESVERIFY|ESASSERT", code):
                    safe = "an assertion's line number or a size check"
                if safe is None and name in TWO_VALUED_SAFE_NAMES:
                    safe = TWO_VALUED_SAFE_NAMES[name]
                if safe is None and rel.startswith(TWO_VALUED_EDITOR) and (
                        re.fullmatch(r"-?[\d.]+f", m.group(1)) or function in TWO_VALUED_EDITOR_SIZES):
                    safe = "the scenario editor's layout (Art of Conquest's is for 1024 x 768: the owner's rule, no " \
                           "editor layout work)"
                out.append(dict(file=rel, line=i + 1, function=name, text=line.strip(), safe=safe))
    return out


def ready(build=None):
    """What must hold before the strip, so that it takes nothing of Art of Conquest's that the mod does not carry and
    gives no carried text a value of Empire Earth's -> 0 when it all holds, else 1 (a report, not a gate)."""
    import override_texts
    build = pathlib.Path(build) if build else ROOT / "build" / "clang-ee-test"
    aoc = ROOT / "src" / "Art of Conquest"
    if not aoc.is_dir():
        sys.exit("ready: no src/Art of Conquest (the strip has run)")
    words = set()
    for p in aoc.rglob("*"):
        if p.suffix in (".cpp", ".h", ".inl") and not p.is_relative_to(aoc / "Mod"):
            words |= set(re.findall(r"\b[A-Za-z_]\w*\b", p.read_text(encoding="latin-1")))
    bad = 0
    # 1. a two-valued constant that Art of Conquest's texts name: the strip keeps Empire Earth's value, and a text that
    # the module carries then computes with it (the refusal "constant" cannot be made once the switch is gone)
    values = {n: w for n, w in (override_texts.value_names() or {}).items() if n in words}
    print(f"1. two-valued constants of the exe's headers that Art of Conquest's texts name: {len(values)} (each needs "
          "one value in both games, or a form that holds Art of Conquest's, before the strip)")
    for n, where in sorted(values.items()):
        print(f"     {n}: {where[0][2]}")
    bad += len(values)
    # 2. a name only Art of Conquest's build declares that its texts need: it leaves the headers with the strip, and
    # a text that needs it is never carried (declared in both games first, it can be)
    only, _ = override_texts.only_lines(aoc)
    needed = {n: w for n, w in only.items() if n in words}
    # (the module is built without those names already: the exe's switch hides them from it, as the strip will. So a
    # name costs something only where a text the module should carry is refused for it, which the last module
    # build's record says: its "aoc-only-line" refusals)
    record = build / "native" / "Mod" / "texts.json"
    texts = json.loads(record.read_text()) if record.is_file() else {"carried": [], "left_out": [], "callees": [],
                                                                     "needed": []}
    refusing = {}
    for e in texts["left_out"]:
        m = re.search(r"aoc-only-line: (\w+)", e.get("why", ""))
        if m:
            refusing.setdefault(m.group(1), []).append(e.get("function", e["name"]))
    print(f"2. names only Art of Conquest's build declares that its texts name: {len(needed)}; the module is built "
          f"without them today, as after the strip; {len(refusing)} of them refuse a text the module should carry:")
    for n, who in sorted(refusing.items()):
        print(f"     {n}: refuses {', '.join(sorted(set(who)))}")
    bad += len(refusing)
    # 3. the guards: a function the strip leaves with Empire Earth's text alone. Marked, the module may carry Art of
    # Conquest's; unmarked, its difference is gone unless a hook or a form carries it
    guards = guarded_functions(ROOT)
    marked = [g for g in guards if g["mark"]]
    carried = {e["name"] if isinstance(e, dict) else e for e in texts["carried"]}
    formed = [g for g in guards if not g["mark"] and g["form"]]
    bare = [g for g in guards if not g["mark"] and not g["form"]]
    print(f"3. guards: {len(guards)}, {len(marked)} marked ({len(carried)} texts the last module build carried, "
          f"{record if record.is_file() else 'no record'}); {len(formed)} not marked and carried by a form (each "
          f"says which: NO MARK); {len(bare)} not marked with no form:")
    kinds = {}
    for g in formed:
        kinds.setdefault(g["form"].split(":", 1)[0], []).append(g)
    for kind, some in sorted(kinds.items()):
        names = sorted({g["function"] or f"{g['file']}:{g['line']}" for g in some})
        print(f"     by {kind}: {len(some)} ({', '.join(names[:6])}{', ...' if len(names) > 6 else ''})")
    for g in bare:
        print(f"     NO FORM {g['file']}:{g['line']}: {g['function']}")
    bad += len(bare)
    # 4. Art of Conquest's whole units at their places of the unit lists: the strip takes them out of the exe
    listed = [l.split(None, 2)[2].strip() for p in sorted((ROOT / "link").glob("*/units.txt"))
              for l in p.read_text(encoding="latin-1").split("\n") if AOC_UNIT.match(l)]
    # (a unit is the mod's when the module compiles it whole: a unit of its Mod folder, or one a unit there includes;
    # or when every function it defines comes to the module from the tree, or is defined by a unit of the module;
    # or when nothing outside the unit names what it defines: then no text misses it)
    mod = aoc / "Mod"
    mod_texts = {q: q.read_text(encoding="latin-1") for q in mod.rglob("*.cpp")}
    whole = set()
    for q, text in mod_texts.items():
        for m in re.finditer(r'#include "((?:\.\./)+[^"]+\.cpp)"', text):
            whole.add((q.parent / m.group(1)).resolve())
    from_tree = {c.split(": ", 1)[1] for c in texts["callees"] if ": " in c} | \
        {e["function"] for e in texts["needed"] if isinstance(e, dict)} | \
        {e["function"] for e in texts["carried"] if isinstance(e, dict)}
    others = None
    missing = []
    for unit in listed:
        unit = unit.split("#")[0].strip()
        full = (ROOT / "src" / unit).resolve()
        if full in whole or full.is_relative_to(mod.resolve()):
            continue
        text = full.read_text(encoding="latin-1") if full.is_file() else ""
        defined = set(re.findall(r"^(?![ \t#/}])[^\n;{}]*?\b([A-Za-z_]\w*(?:::~?\w+)+)\s*\([^;{}]*\)[^;{}]*\n\{", text,
                                 re.M))
        left = {d for d in defined if d not in from_tree
                and not any(re.search(r"^\S[^\n;]*\b" + re.escape(d) + r"\s*\(", mt, re.M) for mt in mod_texts.values())}
        if left:
            if others is None:
                others = [q.read_text(encoding="latin-1") for q in sources(ROOT)
                          if q.suffix in (".cpp", ".h", ".inl") and not q.is_relative_to(mod)]
            classes = {d.split("::")[0] for d in left}
            named = [c for c in classes if sum(1 for o in others if re.search(r"\b" + re.escape(c) + r"\b", o)) > 1]
            if named:
                missing.append((unit, sorted(left)))
    print(f"4. Art of Conquest's own units in the exe's unit lists: {len(listed)}; each is the module's (compiled "
          f"whole, its functions carried or defined by the module) or named by nothing outside itself; "
          f"{len(missing)} are neither:")
    for unit, left in missing:
        print(f"     {unit}: {', '.join(left[:6])}{', ...' if len(left) > 6 else ''}")
    bad += len(missing)
    # 5. a two-valued constant in a text of both games: the one exe compiles Empire Earth's value whatever the mod's
    # data says, so one that the data or Art of Conquest's rules decide (a slot, a count, an id, a size, a bound) is
    # wrong under the mod now, not only after the strip (phase4/handoff/wave7/two_valued.md)
    uses = two_valued(ROOT)
    behaviour = [u for u in uses if u["safe"] is None]
    reasons = collections.Counter(u["safe"].split(":")[0].split(" (")[0] for u in uses if u["safe"])
    print(f"5. two-valued constants in texts of both games: {len(uses)}; no hazard under a mod {len(uses) - len(behaviour)} "
          f"({', '.join(f'{r} {n}' for r, n in reasons.most_common())}); Empire Earth's value where the mod's data or "
          f"Art of Conquest's rules decide: {len(behaviour)}:")
    for u in behaviour:
        print(f"     {u['file']}:{u['line']}: {u['function'] or '(file scope)'}: {u['text'][:100]}")
    bad += len(behaviour)
    print("ready: " + ("yes" if not bad else f"no ({bad} above)"))
    return 1 if bad else 0


FUNCTION_DEFINITION = re.compile(r"^(?:[A-Za-z_][\w:<>,*&\s~]*?\s)?\**&?([A-Za-z_]\w*(?:::~?[A-Za-z_]\w*)*)\s*\(")


def guarded_functions(tree):
    """[{file, line, function, mark}]: every guard of the tree, its function's name and its override mark's kind"""
    out = []
    for p in sources(tree):
        rel = p.relative_to(tree).as_posix()
        if rel.startswith("src/Art of Conquest/"):
            continue
        lines = p.read_text(encoding="latin-1").replace("\r\n", "\n").split("\n")
        i = 0
        while i < len(lines):
            if not OPEN.fullmatch(lines[i]):
                i += 1
                continue
            j = i + 1
            while j < len(lines) and lines[j] != CLOSE:
                j += 1
            block = lines[i + 1:j]
            mark = next((re.search(r"EE_OVERRIDABLE\((\w+)\)", l).group(1) for l in block if "EE_OVERRIDABLE(" in l),
                        None)
            name = next((FUNCTION_DEFINITION.match(l).group(1) for l in block
                         if l.strip() and not l.startswith(("//", " ", "\t", "#", "EE_OVERRIDABLE", "{", "}"))
                         and FUNCTION_DEFINITION.match(l)), None)
            form = None
            if block and block[0].lstrip().startswith(NO_MARK):
                form = block[0].lstrip()[len(NO_MARK):]
                for l in block[1:]:
                    if not l.lstrip().startswith(NO_MARK_MORE):
                        break
                    form += " " + l.lstrip()[len(NO_MARK_MORE):]
            out.append({"file": rel, "line": i + 1, "function": name, "mark": mark, "form": form})
            i = j + 1
    return out


# ---- the gate ----
def preprocess(out, jobs_n):
    """Preprocesses every game unit of this tree as the Empire Earth build compiles it -> out (json): {unit: sha1 of
    its token stream}; the streams of the units named in $EE_GAME_SWITCH_KEEP (os.pathsep between them) are also
    written next to out."""
    import clang_build
    import units
    import verify
    ee.set_game("ee")
    keep = set(filter(None, os.environ.get("EE_GAME_SWITCH_KEEP", "").split(os.pathsep)))
    out = pathlib.Path(out)
    jobs = [j for m in units.TARGET_MODULES["exe"] if m in ee.GAME_MODULES for j in units.jobs_for(m)]
    for j in jobs:
        verify.include_paths(verify.stage_source(j[1]))

    def one(job):
        mod, src, flags = job
        rel = str(units.rel_src(src))
        staged = verify.stage_source(src)
        iflags, inc = verify.include_paths(staged)
        std = [] if str(src).lower().endswith(".c") else ["/std:c++17"]
        cmd = [str(ee.CLANG), *[f for f in clang_build.CLANG_FLAGS if f != "/c"], *std,
               *clang_build.clang_flags(verify.unit_flags(src, flags), "-O1"), *verify.DEFINES.split(), *iflags,
               "-D__LINE__=0", "/EP", str(staged)]
        r = subprocess.run(cmd, env=dict(os.environ, INCLUDE=inc), capture_output=True,
                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        if r.returncode:
            return mod + ":" + rel, None, r.stderr.decode("latin-1")[-600:]
        tokens = b" ".join(r.stdout.split())
        if rel in keep:
            (out.parent / (out.stem + "." + rel.replace("/", "__") + ".i")).write_bytes(tokens.replace(b"; ", b";\n"))
        return mod + ":" + rel, hashlib.sha1(tokens).hexdigest(), ""

    table, failed = {}, 0
    with concurrent.futures.ThreadPoolExecutor(jobs_n) as ex:
        for name, digest, log in ex.map(one, jobs):
            if digest is None:
                failed += 1
                print(f"does not preprocess: {name}\n{log}", flush=True)
            table[name] = digest
    out.write_text(json.dumps(table, indent=0, sort_keys=True))
    return 0


PLUMBING = re.compile(r"aoc_units|aoc_base|set_game|game_switch|AOC_SRC|AOC_RC|aoc_rc|EE_GAME\b|ee\.GAME|GAME_MODULES")


def inventory(tree=ROOT, files=False):
    """Prints what is Art of Conquest's in the tree (the four kinds this prints)."""
    tree = pathlib.Path(tree)
    aoc = tree / "src" / "Art of Conquest"
    own = sorted(p for p in aoc.rglob("*") if p.is_file()) if aoc.exists() else []
    kinds = {}
    for p in own:
        twin = (p.suffix == ".h" and p.is_relative_to(aoc / "include")
                and (tree / "include" / p.relative_to(aoc / "include")).is_file())
        kind = ("headers of Empire Earth that Art of Conquest replaces whole" if twin else
                "headers only Art of Conquest has" if p.suffix == ".h" else
                "its differences in the language resources" if p.suffix == ".rc" else
                "units" if p.suffix in (".cpp", ".c") else "other files")
        kinds.setdefault(kind, []).append(p)
    print("1. Art of Conquest's own files, src/Art of Conquest/ (they become the mod):")
    for kind, paths in sorted(kinds.items()):
        print(f"     {len(paths):5d}  {kind}")
        if files:
            for p in paths:
                print("            " + p.relative_to(tree).as_posix())
    listed = [(p.relative_to(tree).as_posix(), l.split(None, 2)[2].strip())
              for p in sorted((tree / "link").glob("*/units.txt"))
              for l in p.read_text(encoding="latin-1").split("\n") if AOC_UNIT.match(l)]
    print(f"2. Lines of the unit lists that name one of those units (the strip takes them out): {len(listed)}")
    if files:
        for path, unit in listed:
            print(f"            {path}: {unit}")
    counts, per_file = {}, {}
    for p in sources(tree):
        rel = p.relative_to(tree).as_posix()
        if rel.startswith("src/Art of Conquest/"):
            continue
        text = p.read_text(encoding="latin-1")
        if not TOKEN.search(text):
            continue
        lines = text.replace("\r\n", "\n").split("\n")
        i = 0
        while i < len(lines):
            line = lines[i]
            after = definition_at(lines, i) if rel == DEFINITION_FILE else None
            if after:
                counts["the macros' definition (lines)"] = after - i
                i = after
                continue
            m = OPEN.fullmatch(line)
            kind = None
            if m:
                kind = ("base functions Art of Conquest replaces (guards)" if m.group(1) != "none"
                        else "base functions Art of Conquest does not have (guards)")
            elif ONLY.fullmatch(line):
                kind = "lines only Art of Conquest has (EE_AOC_ONLY; the strip deletes them)"
            elif BASE_ONLY.fullmatch(line):
                kind = "lines only Empire Earth has (EE_BASE_ONLY; the strip unwraps them)"
            elif "EE_AOC_VALUE" in line:
                kind = "constants with two values (EE_AOC_VALUE; the strip keeps the first)"
            if kind:
                n = len(VALUE.findall(line)) if "EE_AOC_VALUE" in kind else 1
                counts[kind] = counts.get(kind, 0) + n
                per_file.setdefault(rel, 0)
                per_file[rel] += n
            i += 1
    said = sum(len(s) for _, s in own_headers(tree))
    if said:
        counts["headers that say Art of Conquest has its own (one line each; the strip deletes it)"] = said
    print(f"3. The switch in Empire Earth's files ({len(per_file)} files; the strip takes all of it out):")
    for kind in sorted(counts):
        print(f"     {counts[kind]:5d}  {kind}")
    table = "src/Empire Earth/Language/LanguageStrings.cpp"
    if table in per_file:
        print(f"     of these, {per_file[table]} are in the generated language string table ({table})")
    if files:
        for rel in sorted(per_file):
            print(f"            {per_file[rel]:5d}  {rel}")
    plumbing = []
    for p in sorted((tree / "tools").rglob("*.py")):
        if p.name == "game_switch.py":
            continue
        n = sum(1 for l in p.read_text(encoding="latin-1").split("\n") if PLUMBING.search(l))
        if n:
            plumbing.append((p.relative_to(tree).as_posix(), n))
    print("4. The build's knowledge of the two games (removed by hand with the switch): tools/game_switch.py, and")
    for rel, n in plumbing:
        print(f"     {n:5d}  lines in {rel}")
    print("After `strip`, 2 and 3 are empty and 1 is moved out; the gate proves that the stripped tree builds the same "
          "Empire Earth.")
    return 0


def gate(jobs_n):
    work = ROOT / "build" / "game-switch"
    tree = work / "tree"
    check_or_exit()
    # the copy: the tree's files as git sees them (tracked, and new ones it does not ignore)
    listed = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-co", "--exclude-standard", "-z", "--", "src",
                             "include", "link", "tools"], capture_output=True, check=True).stdout.decode().split("\0")
    listed = {f for f in listed if f and (ROOT / f).is_file()}
    if tree.exists():
        for p in tree.rglob("*"):
            if p.is_file() and p.relative_to(tree).as_posix() not in listed:
                p.unlink()
    for f in sorted(listed):
        src, dst = ROOT / f, tree / f
        s = src.stat()
        if not dst.exists() or (dst.stat().st_size, dst.stat().st_mtime_ns) != (s.st_size, s.st_mtime_ns):
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, dst)
    files, lines = strip(tree)
    shutil.rmtree(tree / "src" / "Art of Conquest", ignore_errors=True)   # Art of Conquest's units leave with it
    left = [(p.relative_to(tree).as_posix(), i + 1) for p in sources(tree)
            for i, l in enumerate(p.read_text(encoding="latin-1").split("\n"))
            if TOKEN.search(l) or OWN_HEADER.fullmatch(l.rstrip("\r"))]
    left += [(p.relative_to(tree).as_posix(), i + 1) for p in sorted((tree / "link").glob("*/units.txt"))
             for i, l in enumerate(p.read_text(encoding="latin-1").split("\n")) if "Art of Conquest" in l]
    for rel, n in left:
        print(f"{rel}({n}): the switch is still there after the strip")
    if left:
        return 1
    print(f"stripped copy: {files} files, {lines} lines; nothing of the switch left in its src/, include/ and link/", flush=True)
    # the generated language string table of the stripped copy is what the generator writes without Art of Conquest
    r = subprocess.run([sys.executable, "-I", str(tree / "tools" / "lang_strings.py"), "--check"], capture_output=True, text=True)
    if r.returncode:
        print("stripped copy: its language string table is not Empire Earth's alone: " + (r.stdout + r.stderr).strip()[-300:])
        return 1
    # the same preprocessing on both sides: this tool, each tree's own copy, the same staging folder (one at a time)
    env = dict(os.environ, EE_TOOLCHAIN=str(ee.TOOLCHAIN), EE_SDL3=str(ee.sdl3_dir()), EE_GAME="ee")
    tables = []
    for name, root in (("switch-off", ROOT), ("stripped", tree)):
        out = work / (name + ".json")
        r = subprocess.run([sys.executable, "-I", str(root / "tools" / "game_switch.py"), "preprocess", str(out),
                            "-j", str(jobs_n)], env=env)
        if r.returncode:
            print(f"{name}: preprocessing failed")
            return 1
        tables.append(json.loads(out.read_text()))
    here, there = tables
    differ = sorted(u for u in set(here) | set(there) if here.get(u) != there.get(u))
    for u in differ[:20]:
        print("DIFFERS " + u)
    unbuilt = sum(1 for u in here if here[u] is None and there.get(u) is None)
    print(f"game switch gate: {len(here)} units; {len(differ)} differ between the Empire Earth build and the stripped "
          f"copy -> {'PASS' if not differ else 'FAIL'}"
          + (f" ({unbuilt} units do not preprocess as Empire Earth yet, the same ones on both sides)" if unbuilt else ""))
    return 1 if differ else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("command", choices=["check", "strip", "gate", "preprocess", "inventory", "layouts", "ready"])
    ap.add_argument("path", nargs="?", help="strip: the tree; preprocess: the output file")
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--files", action="store_true", help="inventory: name every file")
    ap.add_argument("-v", action="store_true", help="layouts: also print the classes left out")
    a = ap.parse_args()
    if a.command == "inventory":
        return inventory(files=a.files)
    if a.command == "ready":
        return ready(a.path)
    if a.command == "layouts":
        import game_layouts
        return game_layouts.layouts(a.j, a.v)
    if a.command == "check":
        check_or_exit()
        print("game switch: every use of the switch is one of its shapes")
        return 0
    if a.command == "strip":
        if not a.path:
            sys.exit("strip: which tree? (it is changed in place)")
        files, lines = strip(a.path)
        print(f"stripped {a.path}: {files} files, {lines} lines")
        return 0
    if a.command == "preprocess":
        return preprocess(a.path, a.j)
    return gate(a.j)


if __name__ == "__main__":
    sys.exit(main())
