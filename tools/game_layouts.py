"""The two games' classes compared: what a dll built against the exe's headers sees (tools/game_switch.py layouts).

  python -I tools/game_switch.py layouts [-j N] [-v]

Art of Conquest becomes a mod of the one exe: its dll is built against the same headers as the exe, so every class of
include/ee and include/lle must look the same in both games' builds, except the ones DEVIATIONS.md ("Art of Conquest
as a mod", the "Left out" paragraph) leaves out, which are listed below (LEFT_OUT). A unit that includes each header
is compiled twice, as the Empire Earth build compiles it and as Art of Conquest's build does (EE_AOC defined, Art of
Conquest's own headers first), with clang's record-layout and virtual-table dumps; nothing is linked or run. For
every class defined at the top level of a header there, both games must give the same size, the same own fields
(offset, type, name), the same bases and the same virtual tables (slot by slot, the class that defines a slot's body
aside). A class only one build sees whole is a difference too.

A table is dumped where the unit's code needs it; the unit is compiled with a tail that destroys an object of each
class through its virtual destructor, which needs every table of the class (without access checks: a destructor may
be protected). A class with virtual functions but no
virtual destructor has its tables compared where the unit needs them anyway, and is counted when no unit does.

Exits 1 on any difference not in LEFT_OUT, on an entry of LEFT_OUT that no longer differs (the list must stay
exactly what is left out), and on a class whose differences DIFFERING does not give as the builds do.
"""
import collections
import concurrent.futures
import os
import pathlib
import re
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import clang_build
import ee
import units
import verify
from ee import CLANG, ROOT

# What DEVIATIONS.md leaves out ("Art of Conquest as a mod": the "Left out" paragraph), class by class: these may
# differ between the games' builds, and must.
LEFT_OUT = {
    # the on-disk records belong to the file-layout step
    "EEEventEffect": "an on-disk record",
    "EETechTreeRecord": "an on-disk record",
    "EEUnitClassRecord": "an on-disk record",
    # members whose type differs between the games (the base game's code uses its own)
    "EEUnitClass": "mPopLimitBonus, Empire Earth's alone",
    # the header Art of Conquest replaces whole that this step leaves as it is (its other one, lle/UIListBox.h,
    # differs in inline bodies only)
    "EEUCAirplane": "Art of Conquest's own header (src/Art of Conquest/include/ee/EEUCAirplane.h)",
}
# What differs of each class of LEFT_OUT (the dumps must say the same): the names of its own fields one game lacks or
# gives another type, or None where its bases, table pointers or virtual tables differ (then name lookup and virtual
# dispatch mean something else in the other game: the whole class differs). tools/override_texts.py reads it.
DIFFERING = {
    "EEEventEffect": ("mRunOnLoad", "mUnused3", "mUnused4", "mUnused5", "mUnused6", "mUnused7", "mUnused8"),
    "EETechTreeRecord": ("mAvailableWithEpoch", "mResearchedWithEpoch", "mUnused9"),
    "EEUnitClassRecord": ("mCanMoveInSpace", "mHasSpecialAttack", "mPackedType", "mPopLimitBonus", "mRemainsType",
                          "mUnused18", "mUnusedFlag5"),
    "EEUnitClass": ("mPopLimitBonus",),
    "EEUCAirplane": None,   # (its bases: EEUnitClass here, EEUCLandable there)
}

# Of DIFFERING's members, the fields of a record that a text asks only through an accessor with a line per game
# (ee/EEUnitClassRecord.h, ee/EETechTreeRecord.h, ee/EEEvent.h): tools/override_texts.py does not refuse a text for
# naming one (a text that named the field itself would not compile against the exe's headers, and a class of the game
# may have a member of that name: EEUnitClass::mHasSpecialAttack)
BY_ACCESSOR = {
    "EEUnitClassRecord": ("mCanMoveInSpace", "mHasSpecialAttack", "mPackedType", "mRemainsType"),
    "EETechTreeRecord": ("mResearchedWithEpoch",),
    "EEEventEffect": ("mRunOnLoad",),
}

# classes laid out two ways in one game's units, each for its reason; the census takes the larger layout. Any other
# class laid out two ways fails (one definition)
TWO_LAYOUTS = {
    "EERandomMap": "the generator PIM's state (ee/EERandomMap.h, Default.dll's) and the exe's class "
                   "(ee/EERandomMapClass.h), two modules",
    "EEUnitPicker": "its members declared only where lle/GEViewport.h came first (the header's device)",
}
# a field's type as two units spell it ('class UWideString' where it is only declared)
TAG = re.compile(r"\b(?:class|struct|union|enum) ")

HEADER_DIRS = [ROOT / "include" / "ee", ROOT / "include" / "lle"]
CLASS_DEF = re.compile(r"^(class|struct) (\w+)(?:\s+final)?\s*(?::[^;{]*)?\{", re.M)
INCLUDE = re.compile(r'^\s*#\s*include\s*"((?:ee|lle)/[^"]+\.h)"', re.M)
RECORD = re.compile(r"^\*\*\* Dumping AST Record Layout\n\s*0 \| (?:class|struct|union) (\S+)\n((?:.*\n)*?)"
                    r"\s*\| \[sizeof=(\d+)[^\]]*\]", re.M)
TABLE = re.compile(r"^VFTable for ('[^\n]*') \((\d+) entries\)\.\n((?:[ \t]+.*\n)*)", re.M)
FIELD = re.compile(r"^\s*([\d:-]+) \|( +)(.*)$")
QUALIFIER = re.compile(r"\b[A-Za-z_]\w*(?:<[^()]*>)?::(?=~?[A-Za-z_]\w*\()")


def header_classes():
    """{class name: header} of every class and struct defined at the top level of a header of include/ee, include/lle."""
    out = {}
    for d in HEADER_DIRS:
        for h in sorted(d.glob("*.h")):
            text = h.read_text(encoding="latin-1")
            for m in CLASS_DEF.finditer(text):
                before = text[:m.start()].rstrip("\n").rsplit("\n", 1)[-1]
                if not before.lstrip().startswith("template"):   # a template has no one layout
                    out.setdefault(m.group(2), (m.group(1), h))
    return out


def chosen_units(classes):
    """The base game's exe units (built by both games) that between them include every header of `classes`: for
    each header, the first unit that includes it itself."""
    ee.set_game("ee")
    base = [s for m in units.MODULES for _, s, _ in units.jobs_for(m)
            if pathlib.Path(s).suffix == ".cpp" and not pathlib.Path(s).resolve().is_relative_to(ee.AOC_SRC)
            and "ThirdParty" not in pathlib.Path(s).parts]
    wanted = {h.relative_to(ROOT / "include").as_posix() for _, h in classes.values()}
    first = {}
    for s in base:
        for inc in INCLUDE.findall(pathlib.Path(s).read_text(encoding="latin-1")):
            if inc in wanted and inc not in first:
                first[inc] = s
    return sorted(set(first.values())), wanted - set(first)


def tail(classes):
    """The census tail of a unit: every class declared, and each one complete here destroyed through its virtual
    destructor (which needs every table of the class)."""
    lines = ["", "// census tail (tools/game_layouts.py)", "#include <type_traits>"]
    lines += [f"{kind} {name};" for name, (kind, _) in sorted(classes.items())]
    lines += ["template <class T, class = void> struct EECensusComplete { static const bool value = false; };",
              "template <class T> struct EECensusComplete<T, decltype(void(sizeof(T)))> "
              "{ static const bool value = true; };",
              "template <class T> void EECensusTables(T* inObject)",
              "{",
              "    if constexpr (EECensusComplete<T>::value) {",
              "        if constexpr (std::has_virtual_destructor<T>::value)",
              "            inObject->~T();",
              "    }",
              "}"]
    lines += [f"template void EECensusTables< ::{name}>(::{name}*);" for name in sorted(classes)]   # a unit may use a namespace
    return "\n".join(lines) + "\n"


def command(src, game, classes, out_dir):
    """The compile of one unit as `game`'s build compiles it, with the census tail and the dumps (call with that
    game set: the include path and flags are read from ee's state)."""
    ee.set_game(game)
    jobs = {pathlib.Path(s).resolve(): (m, s, f) for m in units.MODULES for m, s, f in units.jobs_for(m)}
    _, s, flags = jobs[pathlib.Path(src).resolve()]
    flags = verify.unit_flags(s, flags)
    staged = verify.stage_source(s)
    iflags, inc = verify.include_paths(staged)
    census = staged.with_name(f"{staged.stem}.census-{game}.cpp")
    census.write_text(f'#include "{staged.name}"\n' + tail(classes), encoding="latin-1")
    obj = out_dir / f"{staged.stem}.{game}.obj"
    base = [f for f in clang_build.CLANG_FLAGS if f != "/c"]
    return ([str(CLANG), *base, "/std:c++17", *clang_build.clang_flags(flags, "-O0"), *verify.DEFINES.split(), *iflags,
             "/c", f"/Fo{obj}", "-Xclang", "-fdump-record-layouts-complete", "-Xclang",
             "-fdump-record-layouts-canonical", "-Xclang", "-fdump-vtable-layouts", "-Xclang", "-fno-access-control",
             str(census)], inc, census, obj)


def run(cmd):
    args, inc, census, obj = cmd
    r = subprocess.run(args, env=dict(os.environ, INCLUDE=inc), capture_output=True, text=True, errors="replace",
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    for p in (census, obj):
        p.unlink(missing_ok=True)
    return r.returncode, r.stdout, r.stderr


def parse(text, names):
    """({class: (size, [own lines])}, {class: {table: [slots]}}) of a dump, for the classes in `names`. A table is
    named by the class whose table pointer it fills and the class (the bases between them may differ)."""
    records, tables = {}, collections.defaultdict(dict)
    for name, body, size in RECORD.findall(text):
        if name not in names or name in records:
            continue
        own = []
        for line in body.splitlines():
            m = FIELD.match(line)
            if m and len(m.group(2)) == 3:   # depth 1: the class's own bases, table pointers and fields
                own.append((m.group(1), m.group(3).strip()))
        records[name] = (int(size), own)
    for path, count, body in TABLE.findall(text):
        quoted = re.findall(r"'([^']*)'", path)
        name, table = quoted[-1], f"{quoted[0]} in {quoted[-1]}"
        if name in names and table not in tables[name]:
            tables[name][table] = [f"{count} entries", *(s.strip() for s in body.splitlines() if s.strip())]
    return records, tables


def spelled(rec):
    """A record with its fields' types spelled one way."""
    return rec[0], [(offset, TAG.sub("", text)) for offset, text in rec[1]]


def first_difference(a, b):
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            return f"[{i}] {x}  /  {y}"
    return f"{len(a)} lines / {len(b)} lines"


def plain(slots):
    """A table's slots without the class that gives each its body."""
    return [QUALIFIER.sub("", s) for s in slots]


def held(lines, names):
    """The classes of `names` that a class's own lines hold by value: its bases and its fields' record types."""
    out = set()
    for _, text in lines:
        if "*" in text or "&" in text:
            continue
        for word in re.findall(r"\b\w+\b", re.sub(r"\((?:primary |virtual )*base\)", "", text)):
            if word in names:
                out.add(word)
    return out


def tables_differ(ta, tb):
    return set(ta) != set(tb) or any(plain(ta[t]) != plain(tb[t]) for t in ta)


def differing_members(a, b, ta, tb):
    """What of a class differs between the builds, as DIFFERING says it: the names of its own fields one build lacks
    or gives another type (sorted), or None where it is whole in one build only or its bases, table pointers or
    tables differ. A table differs here also where only the class that gives a slot its body does (plain() leaves
    that out): a call through the slot runs another function in the other game."""
    if a is None or b is None or tables_differ(ta, tb) or ta != tb:
        return None
    shapes = []
    for record in (a, b):
        structure, fields = [], {}
        for _, text in record[1]:
            if re.search(r"\((?:primary |virtual )*base\)$|(?:vftable|vbtable) pointer\)$|\bv[fb]ptr\b", text):
                structure.append(text)
            else:
                kind, _, name = text.rpartition(" ")
                fields[name] = kind
        shapes.append((structure, fields))
    (sa, fa), (sb, fb) = shapes
    if sa != sb:
        return None
    return tuple(sorted(n for n in set(fa) | set(fb) if fa.get(n) != fb.get(n)))


def compare(name, a, b, ta, tb, loose, causes_tables=False):
    """Why a class differs between the builds ([] when it does not). `loose`: one of what it holds differs, so its
    offsets may differ with it, and its tables too where a table of what it holds differs (`causes_tables`)."""
    why = []
    if (a is None) != (b is None):
        return [f"whole in the {'Art of Conquest' if a is None else 'Empire Earth'} build only"]
    if a is not None:
        if not loose and a[0] != b[0]:
            why.append(f"size {a[0]} / {b[0]}")
        la, lb = ([t for _, t in x[1]] if loose else [f"{o} {t}" for o, t in x[1]] for x in (a, b))
        if la != lb:
            why.append("fields: " + first_difference(la, lb))
    for table in sorted(set(ta) | set(tb)):
        x, y = ta.get(table), tb.get(table)
        if loose and causes_tables:
            continue
        if x is None or y is None:
            why.append(f"table {table} in the {'Empire Earth' if y is None else 'Art of Conquest'} build only")
            continue
        x, y = plain(x), plain(y)
        if x != y:
            why.append(f"table {table}: " + first_difference(x, y))
    return why


def layouts(jobs_n, verbose=False):
    classes = header_classes()
    chosen, uncovered = chosen_units(classes)
    out_dir = ROOT / "build" / "game-layouts"
    out_dir.mkdir(parents=True, exist_ok=True)
    cmds = {(u, g): command(u, g, classes, out_dir) for g in ("ee", "aoc") for u in chosen}
    ee.set_game(os.environ.get("EE_GAME", "aoc"))
    seen = {"ee": ({}, collections.defaultdict(dict)), "aoc": ({}, collections.defaultdict(dict))}
    failed, twice, where = [], [], {"ee": {}, "aoc": {}}
    # the dumps are read in the units' order, not as they finish: a class seen in several units is taken from the
    # same one in both games every run, and each later unit's layout of it must be the same (one definition)
    with concurrent.futures.ThreadPoolExecutor(jobs_n) as ex:
        futs = {k: ex.submit(run, c) for k, c in cmds.items()}
        for unit, game in sorted(futs):
            code, stdout, stderr = futs[unit, game].result()
            if code != 0:
                failed.append(f"{pathlib.Path(unit).relative_to(ROOT / 'src')} ({game}): "
                              + (stderr.strip().splitlines() or ["no message"])[0][:200])
                continue
            records, tables = parse(stdout, classes)
            for name, rec in records.items():
                kept = seen[game][0].setdefault(name, rec)
                first = where[game].setdefault(name, unit)
                if name in TWO_LAYOUTS:
                    if rec[0] > kept[0]:
                        seen[game][0][name] = rec
                elif spelled(kept) != spelled(rec):
                    twice.append(f"{name} ({game}): {pathlib.Path(first).relative_to(ROOT / 'src')} / "
                                 f"{pathlib.Path(unit).relative_to(ROOT / 'src')}: "
                                 + (f"{kept[0]} / {rec[0]} bytes" if kept[0] != rec[0]
                                    else first_difference(kept[1], rec[1])))
            for name, t in tables.items():
                for path, slots in t.items():
                    seen[game][1][name].setdefault(path, slots)
    if failed:
        print("\n".join(f"DID NOT COMPILE {f}" for f in sorted(failed)))
        return 1
    for t in twice:
        print(f"TWO LAYOUTS {t}")
    (ee_rec, ee_tab), (aoc_rec, aoc_tab) = seen["ee"], seen["aoc"]
    strict = {n: compare(n, ee_rec.get(n), aoc_rec.get(n), ee_tab.get(n, {}), aoc_tab.get(n, {}), False)
              for n in classes}
    differ = {n for n, w in strict.items() if w}
    # a class that holds a class that differs (a base, a field by value) differs with it; it is a difference of its
    # own only where its own fields or the slots it gives bodies differ
    own, follows = {}, {}
    for n in sorted(differ):
        a, b = ee_rec.get(n), aoc_rec.get(n)
        causes = (held(a[1], differ) | held(b[1], differ)) - {n} if a is not None and b is not None else set()
        moved = any(tables_differ(ee_tab.get(c, {}), aoc_tab.get(c, {})) for c in causes)
        why = compare(n, a, b, ee_tab.get(n, {}), aoc_tab.get(n, {}), True, moved) if causes else strict[n]
        if why:
            own[n] = why
        else:
            follows[n] = sorted(causes)
    unexpected = {n: w for n, w in own.items() if n not in LEFT_OUT}
    stale = sorted(n for n in LEFT_OUT if n not in own)
    for n in sorted(own):
        if n in unexpected or verbose:
            tag = "left out" if n in LEFT_OUT else "DIFFERS"
            print(f"{tag:9} {n} ({classes[n][1].relative_to(ROOT).as_posix()}): " + "; ".join(own[n][:3])
                  + (f"; and {len(own[n]) - 3} more" if len(own[n]) > 3 else ""))
    if verbose:
        for n in sorted(follows):
            print(f"follows   {n}: with {', '.join(follows[n])}")
    for n in stale:
        print(f"STALE     {n}: in LEFT_OUT ({LEFT_OUT[n]}) but the same in both games")
    # what differs of each class left out, as DIFFERING says it
    wrong = []
    for n in sorted(n for n in LEFT_OUT if n in own):
        found = differing_members(ee_rec.get(n), aoc_rec.get(n), ee_tab.get(n, {}), aoc_tab.get(n, {}))
        said = DIFFERING.get(n, "nothing")
        if said is None and found is None or isinstance(said, tuple) and found == tuple(sorted(said)):
            continue
        wrong.append(n)
        print(f"DIFFERING {n}: the list says {said}, the builds differ in "
              + (", ".join(found) if found is not None else "its bases, table pointers or tables"))
    for n in sorted(n for n in DIFFERING if n not in LEFT_OUT):
        wrong.append(n)
        print(f"DIFFERING {n}: in the list but not in LEFT_OUT")
    polymorphic = [n for n, r in ee_rec.items() if any("vftable pointer" in t or "vfptr" in t for _, t in r[1])]
    no_table = sorted(n for n in polymorphic if n not in ee_tab)
    complete = sum(1 for n in classes if n in ee_rec or n in aoc_rec)
    print(f"game layouts: {len(chosen)} units, {complete} of {len(classes)} classes seen whole"
          + (f" ({len(uncovered)} headers no unit includes)" if uncovered else "")
          + f"; {len(own)} differ, {len(own) - len(unexpected)} of them left out (DEVIATIONS.md), {len(follows)} more"
          f" with what they hold"
          + (f"; {len(no_table)} with a table pointer but no table seen" if no_table else "")
          + (f"; {len(twice)} with two layouts" if twice else "")
          + f" -> {'PASS' if not unexpected and not stale and not wrong and not twice else 'FAIL'}")
    return 1 if unexpected or stale or wrong or twice else 0
