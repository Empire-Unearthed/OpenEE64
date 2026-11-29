"""The check that the two-step compile of a marked unit gives the code the one-step compile gives, rewrite() aside
(tools/override_entry.py): a function without the mark compiles exactly as before.

  python -I tools/override_same.py [-j N] [--game aoc|ee] [--opt X] [--only TEXT] [--out DIR]

Each unit of the build's lists whose own text holds a mark (override_entry.unit_is_marked) is compiled twice with the
unit's own switches (tools/clang_build.py unit_command): once in one step, as a unit without a mark compiles; once
in the two steps of a marked unit (its IR with the optimiser's passes off, then that IR compiled), with rewrite()
skipped. The objects' code sections are compared (llvm-objdump: every instruction's bytes and relocations, by
section and symbol); a unit whose two objects differ is printed with the first lines that differ, and the command
exits 1. Objects in <out>/<module>/ (default out: build/override-same). Windows (clang-cl) only; a separate command,
not a step of every build: it compiles every marked unit twice more.
"""
import argparse
import concurrent.futures
import difflib
import os
import pathlib
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import clang_build
import ee
import override_entry
import units
import verify
from ee import ROOT

OBJDUMP = ee.LLVM / "llvm-objdump.exe"


def code_of(obj):
    """An object's code sections as llvm-objdump shows them (instructions with their bytes, relocations), without
    the line that names the file -> the lines; None when it cannot be read."""
    r = subprocess.run([str(OBJDUMP), "--disassemble", "--reloc", str(obj)], capture_output=True, text=True,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if r.returncode:
        return None
    return [l for l in r.stdout.splitlines() if l.strip() and "file format" not in l]


def compare_unit(job, out, opt):
    """One marked unit compiled in one step and in two (rewrite() skipped) -> (job, the same, what differs)."""
    mod, src, flags = job
    head, staged, inc = clang_build.unit_command(src, flags, opt)
    base = out / mod / units.rel_src(src).with_suffix("")
    base.parent.mkdir(parents=True, exist_ok=True)
    one, ir, two = (pathlib.Path(str(base) + s) for s in (".one.obj", ".ll", ".two.obj"))
    env = dict(os.environ, INCLUDE=inc)
    no_window = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    # (the second step: the same driver and switches, given the IR in place of the unit, as compile_marked)
    for cmd in ([*head, f"/Fo{one}", str(staged)], [*head, *clang_build.IR_FLAGS, f"/clang:-o{ir}", str(staged)],
                [*head, f"/Fo{two}", str(ir)]):
        r = subprocess.run(cmd, env=env, capture_output=True, text=True, creationflags=no_window)
        if r.returncode:
            return job, False, "it does not compile:\n" + (r.stdout + r.stderr)[-2000:]
    first, second = code_of(one), code_of(two)
    if first is None or second is None:
        return job, False, "llvm-objdump cannot read its objects"
    if first == second:
        return job, True, ""
    diff = difflib.unified_diff(first, second, "one step", "two steps", n=2, lineterm="")
    return job, False, "\n".join(list(diff)[:40])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--game", choices=["aoc", "ee"], default=ee.GAME)
    ap.add_argument("--opt", default="-O1", help="clang-cl optimisation (default -O1, as tools/build.py)")
    ap.add_argument("--only", help="only units whose path contains this text")
    ap.add_argument("--out", default=str(ROOT / "build" / "override-same"))
    a = ap.parse_args()
    ee.set_game(a.game)
    for tool in (ee.CLANG, OBJDUMP):
        if not tool.exists():
            sys.exit(f"{tool} is missing: install LLVM (winget install LLVM.LLVM) or set EE_LLVM")
    mods = units.TARGET_MODULES["exe"]
    jobs = [j for m in mods for j in units.jobs_for(m)]
    if a.only:
        jobs = [j for j in jobs if a.only in str(j[1])]
    marked = []
    for j in jobs:
        staged = verify.stage_source(j[1])
        verify.include_paths(staged)
        if not str(j[1]).lower().endswith(".c") and override_entry.unit_is_marked(staged):
            marked.append(j)
    out = pathlib.Path(a.out).resolve()
    t0 = time.time()
    bad = 0
    with concurrent.futures.ThreadPoolExecutor(max(1, a.j)) as ex:
        for job, same, what in ex.map(lambda j: compare_unit(j, out, a.opt), marked):
            if not same:
                bad += 1
                print(f"DIFFERS {job[0]} {units.rel_src(job[1])}: {what}", flush=True)
    print(f"{len(marked) - bad}/{len(marked)} marked units give the same code in one step and in two "
          f"({time.time() - t0:.0f} s) -> {out}")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
