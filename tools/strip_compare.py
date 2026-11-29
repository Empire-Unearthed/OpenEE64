"""strip_compare: the native module of Art of Conquest before and after the strip (tools/game_switch.py strip), so that
the strip loses nothing the module carries and changes no value silently (the hazard: a two-valued constant of the
exe's headers that a carried text names keeps only Empire Earth's value once the switch is gone).

  python -I tools/strip_compare.py keep BUILD DIR      before the strip: BUILD's module record (native/Mod/texts.json)
                                                       and the IR of every unit the module compiled (native/Mod/**.ll)
                                                       copied to DIR (outside the tree: the strip moves folders)
  python -I tools/strip_compare.py compare DIR BUILD   after the strip and its build: the same of BUILD against DIR.
                                                       Exit 1 when a function carried before is not carried now, or a
                                                       unit's IR differs but for the file paths of its assertions; what
                                                       was gained, and a function left out for another reason (the
                                                       strip turns "aoc-only-line" into the compiler's error), are shown

BUILD is a build folder (build/clang-ee-test). The IR is compared with its debug metadata, attributes and the
strings that hold a source file's path set aside: the tree's folder is src/Art of Conquest before the strip and mods/
Art of Conquest after, which only the assertions' file names show.
"""
import difflib
import json
import pathlib
import re
import shutil
import sys

MOD = pathlib.Path("native") / "Mod"


def record(build):
    path = pathlib.Path(build) / MOD / "texts.json"
    if not path.is_file():
        sys.exit(f"{path} is missing: build the Empire Earth exe with its module first (tools/build.py --game ee)")
    return json.loads(path.read_text())


def units(folder):
    return {p.relative_to(folder).as_posix(): p for p in pathlib.Path(folder).rglob("*.ll")}


def keep(build, out):
    out = pathlib.Path(out)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    rec = record(build)
    (out / "texts.json").write_text(json.dumps(rec))
    mod = pathlib.Path(build) / MOD
    found = units(mod)
    for rel, p in found.items():
        (out / "ir" / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(p, out / "ir" / rel)
    print(f"strip_compare keep: {len(rec['carried'])} carried, {len(rec['left_out'])} left out, {len(found)} units' "
          f"IR -> {out}")


PATH_STRING = re.compile(r'\?\?_C@_0\w+@\w+@C\?3\?[12][^"]*')
PATH_CONST = re.compile(r'\[\d+ x i8\] c"C:[^"]*"')


def ir_lines(path):
    out = []
    for line in path.read_text(errors="replace").splitlines():
        if line.startswith(("!", "source_filename", "; ModuleID", "attributes #")) or "!DI" in line:
            continue
        line = re.sub(r", !dbg !\d+", "", line)
        line = re.sub(r"!\w+ !\d+", "", line)
        line = PATH_STRING.sub("PATH", line)
        line = PATH_CONST.sub("PATH", line)
        out.append(line.rstrip())
    return out


def same_reason(a, b):
    for x in ("src/Art of Conquest", "src\\Art of Conquest"):
        a = a.replace(x, "mods" + x[3:])
    return a == b


def compare(kept, build):
    kept = pathlib.Path(kept)
    before = json.loads((kept / "texts.json").read_text())
    after = record(build)
    problems = []
    cb, ca = ({e["name"] for e in r["carried"]} for r in (before, after))
    lb, la = ({e["name"]: e["why"] for e in r["left_out"]} for r in (before, after))
    for n in sorted(cb - ca):
        problems.append(f"no longer carried: {n} ({la.get(n, 'not marked now')[:120]})")
    changed = []
    for n in sorted(set(lb) & set(la)):
        if not same_reason(lb[n], la[n]):
            changed.append(n)
            print(f"  left out for another reason: {n}\n    before: {lb[n][:150]}\n    after:  {la[n][:150]}")
    ir_before, ir_after = units(kept / "ir"), units(pathlib.Path(build) / MOD)
    for rel in sorted(set(ir_before) - set(ir_after)):
        problems.append(f"a unit the module no longer compiles: {rel}")
    differing = 0
    for rel in sorted(set(ir_before) & set(ir_after)):
        x, y = ir_lines(ir_before[rel]), ir_lines(ir_after[rel])
        if x != y:
            differing += 1
            lines = [l for l in difflib.unified_diff(x, y, lineterm="", n=0)
                     if l[:1] in "+-" and l[:3] not in ("+++", "---")]
            problems.append(f"{rel}: its IR differs ({len(lines)} lines), first: {lines[0][:140] if lines else ''}")
    print(f"strip_compare: carried {len(cb)} -> {len(ca)} (gained {len(ca - cb)}: {', '.join(sorted(ca - cb)[:6])}), "
          f"left out {len(lb)} -> {len(la)}, {len(changed)} for another reason; {len(set(ir_before) & set(ir_after))} "
          f"units' IR compared, {differing} differ but for their assertions' file paths")
    for p in problems:
        print("  " + p)
    if problems:
        print("strip_compare: NOT the same module (above)")
        return 1
    print("strip_compare: the same module: nothing lost, no value changed")
    return 0


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in ("keep", "compare"):
        sys.exit(__doc__)
    if sys.argv[1] == "keep":
        keep(sys.argv[2], sys.argv[3])
        return 0
    return compare(sys.argv[2], sys.argv[3])


if __name__ == "__main__":
    sys.exit(main())
