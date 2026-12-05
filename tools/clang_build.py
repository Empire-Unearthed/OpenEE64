"""Compile the game's units with clang-cl: x86_64, MSVC ABI, the MSVC STL and the UCRT (VS 2022 Build Tools).

  python -I tools/clang_build.py [-j N] [--out DIR] [--opt X] [--only TEXT] [--census] [module ...]

The units, their order and their defines come from link/<module>/units.txt and tools/ee.py. Flags:
  - clang-cl --target=x86_64-pc-windows-msvc (SSE2 floating point), MSVC 19.44 compatibility, C++17 (C units: C),
    native wchar_t, /GS- (no stack cookies);
  - -fno-strict-aliasing -fwrapv: the code relies on both (the original compiler never exploited that undefined
    behaviour; docs/PORT_LEARNINGS.md has the plan to drop them; -fno-delete-null-pointer-checks is gone);
  - --census (alias --x64): the pointer-size warnings on (X64_WARNINGS), every diagnostic to
    <out>/x64_census.tsv (default out build/clang-census);
  - a unit's `// UNIT-FLAGS:` line adds its defines to the module flags (its VC6 code-generation switches are
    ignored).
Every unit is staged under build/eex (tools/verify.py; ee.ORIG_SRC_ROOT) before it is compiled. A unit that holds a
mark (EE_OVERRIDABLE, include/ee/EEModOverride.h) compiles in two steps through its IR (tools/override_entry.py).

Objects go to <out>/obj/<module>/<unit>.obj (default out: build/clang). A failed unit's diagnostics go to
<out>/log/<module>/<unit>.log; the summary ranks the most frequent errors (names masked). The full build
(compile + link) is tools/build.py.
"""
import argparse
import concurrent.futures
import json
import os
import pathlib
import re
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import units
import verify
import ee
import override_entry
from ee import CLANG, ROOT

CLANG_FLAGS = ["--target=x86_64-pc-windows-msvc", "/nologo", "/c", "-fms-compatibility", "-fms-extensions",
               "-fms-compatibility-version=19.44", "/Zc:wchar_t", "-fdelayed-template-parsing", "/GS-",
               "-fno-strict-aliasing", "-fwrapv",
               "-Wno-everything", "-ferror-limit=0", "-fno-color-diagnostics"]
# The game's own code evaluates float expressions in double and rounds a value when it is stored, as the original's
# x87 code did at the 53-bit precision the game sets (UMSetFloatingPointPrecision): the simulation's results depend
# on it (docs/BUILD.md "Floating point"). No fused multiply-add: it rounds once where the original rounded twice. The
# third-party libraries keep their own arithmetic.
FLOAT_MODEL = ["-ffp-eval-method=double", "-ffp-contract=off"]
# The C++ standard of every C++ unit, the game's and a native mod's (tools/build.py --native-mod): a module's inline
# functions and standard types have to be the exe's
CXX_STANDARD = "/std:c++17"


def float_model(src, clang_cl=True):
    """The float-model flags for one source (none for src/ThirdParty), in clang-cl's or clang's spelling."""
    if "ThirdParty" in pathlib.Path(src).resolve().relative_to(ROOT / "src").parts[:1]:
        return []
    return ["/clang:" + f for f in FLOAT_MODEL] if clang_cl else list(FLOAT_MODEL)


# old code-generation switches a `// UNIT-FLAGS:` line may still carry (the build's --opt decides)
DROP = re.compile(r"^[-/](G[3-7B]|Zm\d+|Zi|Z7|O[12dsxty]|Ob\d|Og|Gy|Gf|GF)$")
ERROR = re.compile(r"^(.*?)\((\d+),\d+\)\s*:\s*error: (.*)$", re.M)


def clang_flags(flags, opt):
    # the build links the static runtime only: a -MD left in a flag string becomes -MT
    return [{"-MD": "-MT", "/MD": "-MT"}.get(f, f) for f in flags.split() if not DROP.match(f)] + opt.split()


def apply_overlay(staged, rules):
    """A copy of the staged unit rewritten with (old, new, expected count) text rules, next to it (so its sibling
    headers resolve) under a per-compile name (two modules may compile the same unit in parallel) -> its path. Test
    profiles only; the source tree is never touched. Refuses when a rule does not match exactly its expected count."""
    staged = pathlib.Path(staged)
    raw = staged.read_bytes()
    crlf = b"\r\n" in raw
    text = raw.decode("latin-1").replace("\r\n", "\n")
    for old, new, want in rules:
        if old is None:   # append to the unit
            text = text.rstrip("\n") + "\n\n" + new
            continue
        n = text.count(old)
        if n != want:
            raise SystemExit(f"overlay {staged.name}: {old!r} matches {n} times, expected {want}")
        text = text.replace(old, new)
    copy = staged.with_name(f"{staged.stem}.test{os.getpid()}-{threading.get_ident()}{staged.suffix}")
    copy.write_bytes((text.replace("\n", "\r\n") if crlf else text).encode("latin-1"))
    return copy


def unit_command(src, flags, opt, extra=()):
    """The compiler's command for one unit, up to its file -> (the command, the staged unit, the INCLUDE variable)."""
    flags = verify.unit_flags(src, flags)
    staged = verify.stage_source(src)
    iflags, inc = verify.include_paths(staged)
    std = [] if str(src).lower().endswith(".c") else [CXX_STANDARD]
    # (__FILE__ names the original's build tree, not the folder the unit is staged in: ee.ORIG_SRC_NAME)
    named = f"/clang:-fmacro-prefix-map={verify.ORIG_SRC_ROOT}={ee.ORIG_SRC_NAME}"
    head = [str(CLANG), *CLANG_FLAGS, *float_model(src), *std, *clang_flags(flags, opt), *extra, named,
            *verify.DEFINES.split(), *iflags]
    return head, staged, inc


def compile_to(src, flags, obj, opt, overlays=None, extra=()):
    """Compile one source with clang-cl into obj -> (ok, log). overlays: {source path relative to src/: rules}
    (apply_overlay) for a test profile; extra: more clang-cl arguments. A unit that holds a mark (EE_OVERRIDABLE,
    tools/override_entry.py) compiles in two steps through its IR, its marked functions written beside the object
    (<obj>.overridable.json); any other unit in one, as it always did. The files the unit included are written
    beside the object too (<obj>.deps, a JSON list): what the build's record of the unit is made from
    (tools/build.py compile_all)."""
    rules = overlays.get(str(units.rel_src(src))) if overlays else None
    head, staged, inc = unit_command(src, flags, opt, extra)
    if rules:
        staged = apply_overlay(staged, rules)
    pathlib.Path(obj).parent.mkdir(parents=True, exist_ok=True)
    side = pathlib.Path(str(obj) + ".overridable.json")
    side.unlink(missing_ok=True)
    listed = pathlib.Path(str(obj) + ".deps")
    listed.unlink(missing_ok=True)
    env = dict(os.environ, INCLUDE=inc)
    no_window = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    try:
        if not str(src).lower().endswith(".c") and "/Zs" not in extra and override_entry.unit_is_marked(staged):
            ok, kept, deps = marks_kept(head, staged, inc)
            if not ok:
                return False, kept
            if kept:
                ok, log = compile_marked(head, staged, obj, inc, side, units.rel_src(src), kept)
                if ok:
                    listed.write_text(json.dumps(deps, indent=0) + "\n")
                return ok, log
        r = subprocess.run([*ee.COMPILER_LAUNCHER, *head, "/showIncludes", f"/Fo{obj}", str(staged)], env=env,
                           capture_output=True, text=True, creationflags=no_window)
        deps, out = included_files(r.stdout)
        if r.returncode == 0:
            if not deps and ee.COMPILER_LAUNCHER:
                # (a launcher that answered from its cache without the compiler's notes: the unit is preprocessed
                # once more for them, so the list never depends on what the launcher keeps)
                scan = subprocess.run([*head, "/E", "/showIncludes", str(staged)], env=env, stdout=subprocess.DEVNULL,
                                      stderr=subprocess.PIPE, encoding="latin-1", creationflags=no_window)
                deps = included_files(scan.stderr)[0]
            listed.write_text(json.dumps(deps, indent=0) + "\n")
        return r.returncode == 0, (out + r.stderr).strip()
    finally:
        if rules:
            staged.unlink(missing_ok=True)


# A unit's IR as the front end makes it: textual, the optimiser's passes off (the second step runs them)
IR_FLAGS = ["/clang:-emit-llvm", "/clang:-S", "-Xclang", "-disable-llvm-passes"]


# The files a unit includes, as the compiler names them while it reads the unit (/showIncludes: one note a file, on
# the standard output of a compile and on the standard error of a preprocess)
INCLUDED = re.compile(r"^Note: including file:[ \t]*(.*?)[ \t]*\r?$\n?", re.M)


def included_files(text):
    """A compile's output with /showIncludes -> (the files it included, absolute, sorted; the output without their
    notes)."""
    found = sorted({os.path.abspath(f) for f in INCLUDED.findall(text) if f})
    return found, INCLUDED.sub("", text)


def marks_kept(head, staged, inc):
    """The mark lines of a unit's own text that the preprocessor keeps with the unit's switches (a mark in a block an
    #if leaves out is none of this build's: override_entry.marks_kept) -> (ok, the set of lines; or the log, the
    files the unit includes). It costs one more preprocess (/E) of every unit whose text holds a mark, kept or not
    (the Art of Conquest build's guarded units too): only build time."""
    r = subprocess.run([*head, "/E", "/showIncludes", str(staged)], env=dict(os.environ, INCLUDE=inc),
                       capture_output=True, encoding="latin-1",
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    deps, err = included_files(r.stderr)
    if r.returncode:
        return False, (r.stdout[-4000:] + err).strip(), deps
    return True, override_entry.marks_kept(r.stdout, staged), deps


def compile_marked(head, staged, obj, inc, side, rel, kept=None):
    """A unit that holds a mark: its IR (<obj>.ll, the optimiser's passes off), the IR with the marked functions'
    entries (<obj>.entry.ll, tools/override_entry.py), and that IR compiled with the unit's own switches -> (ok, log).
    kept: the mark lines the preprocessor keeps (marks_kept)."""
    ir = pathlib.Path(str(obj) + ".ll")
    entry = pathlib.Path(str(obj) + ".entry.ll")
    env = dict(os.environ, INCLUDE=inc)
    no_window = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    # (clang-cl takes /Fo for objects only: the IR's file is given as clang's -o)
    r = subprocess.run([*head, *IR_FLAGS, f"/clang:-o{ir}", str(staged)], env=env, capture_output=True, text=True,
                       creationflags=no_window)
    if r.returncode:
        return False, (r.stdout + r.stderr).strip()
    try:
        text, entries = override_entry.rewrite(ir.read_text(encoding="latin-1"),
                                               pathlib.Path(staged).read_text(encoding="latin-1"), str(rel),
                                               staged, kept)
    except ValueError as e:
        return False, f"{rel}: error: {e}"
    entry.write_text(text, encoding="latin-1")
    # (the same driver and switches as the one-step compile, given the IR in place of the unit)
    r = subprocess.run([*head, f"/Fo{obj}", str(entry)], env=env, capture_output=True, text=True,
                       creationflags=no_window)
    if r.returncode == 0:
        # (each with its unit, below src/: a module's build finds the text of it there, tools/override_texts.py)
        side.write_text(json.dumps([{**e, "unit": str(rel)} for e in entries], indent=1) + "\n")
    return r.returncode == 0, (r.stdout + r.stderr).strip()


def compile_one(job, out, opt, overlays=None, extra=()):
    mod, src, flags = job
    rel = units.rel_src(src)
    ok, log = compile_to(src, flags, out / "obj" / mod / rel.with_suffix(".obj"), opt, overlays, extra)
    logf = out / "log" / mod / rel.with_suffix(".log")
    if ok:
        logf.unlink(missing_ok=True)
    else:
        logf.parent.mkdir(parents=True, exist_ok=True)
        logf.write_text(log)
    return job, ok, log


# the 64-bit census: casts that lose a pointer's upper half, integers turned into pointers, and 64-bit values
# (size_t, ptrdiff_t, pointer differences) narrowed into 32-bit integers
X64_WARNINGS = ["-Wpointer-to-int-cast", "-Wvoid-pointer-to-int-cast", "-Wint-to-pointer-cast",
                "-Wint-to-void-pointer-cast", "-Wshorten-64-to-32"]


def set_census():
    """Turn the pointer-size warnings (X64_WARNINGS) on for every later compile (the 64-bit census)."""
    global CLANG_FLAGS
    CLANG_FLAGS = CLANG_FLAGS + [w for w in X64_WARNINGS if w not in CLANG_FLAGS]


DIAG = re.compile(r"^(.*?)\((\d+),\d+\)\s*:\s*(warning|error): (.*?)(?: \[(-W[\w-]+)\])?$", re.M)


def x64_census(out, logs):
    """Every diagnostic of a --x64 compile -> <out>/x64_census.tsv (file, line, kind, flag, message), deduplicated
    (headers are seen by many units), and a summary by warning class and by file."""
    rows = set()
    for job, log in logs:
        for f, line, kind, msg, flag in DIAG.findall(log):
            rel = pathlib.Path(f)
            try:
                rel = rel.resolve().relative_to(verify.ORIG_SRC_ROOT.resolve())
            except ValueError:
                try:
                    rel = rel.resolve().relative_to(ROOT)
                except ValueError:
                    pass
            rows.add((str(rel).replace("\\", "/"), int(line), kind, flag or kind, msg))
    path = out / "x64_census.tsv"
    path.write_text("".join("\t".join(map(str, r)) + "\n" for r in sorted(rows)), encoding="utf-8")
    by_flag, by_file = {}, {}
    for f, _, _, flag, _ in rows:
        by_flag[flag] = by_flag.get(flag, 0) + 1
        by_file[(flag, f)] = by_file.get((flag, f), 0) + 1
    print(f"\nx64 census: {len(rows)} distinct sites -> {path}")
    for flag, n in sorted(by_flag.items(), key=lambda kv: -kv[1]):
        print(f"{n:7}  {flag}")
        for (fl, f), k in sorted(((k, v) for k, v in by_file.items() if k[0] == flag), key=lambda kv: -kv[1])[:5]:
            print(f"           {k:5} {f}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("names", nargs="*", metavar="module", help=f"default: all ({' '.join(units.MODULES)})")
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--out", default=str(ROOT / "build" / "clang"))
    ap.add_argument("--opt", default="-O1", help="clang-cl optimisation (default -O1)")
    ap.add_argument("--only", help="compile only units whose path contains this text")
    ap.add_argument("--census", "--x64", action="store_true", dest="census",
                    help="64-bit census (default out build/clang-census): the pointer-size warnings on; every "
                         "diagnostic goes to <out>/x64_census.tsv (see X64_WARNINGS)")
    a = ap.parse_args()
    if not CLANG.exists():
        sys.exit(f"{CLANG} is missing: install LLVM (winget install LLVM.LLVM) or set EE_LLVM")
    if a.census:
        set_census()
        if a.out == str(ROOT / "build" / "clang"):
            a.out = str(ROOT / "build" / "clang-census")
    mods = a.names or units.MODULES
    jobs = [j for m in mods for j in units.jobs_for(m)] + units.lib_jobs(mods)
    if a.only:
        jobs = [j for j in jobs if a.only in str(j[1])]
    out = pathlib.Path(a.out).resolve()
    for j in jobs:
        verify.include_paths(verify.stage_source(j[1]))
    t0 = time.time()
    done, errors, logs = {}, {}, []
    with concurrent.futures.ThreadPoolExecutor(max(1, a.j)) as ex:
        for job, ok, log in ex.map(lambda j: compile_one(j, out, a.opt), jobs):
            done.setdefault(job[0], [0, 0])[0 if ok else 1] += 1
            logs.append((job, log))
            if not ok:
                errs = ERROR.findall(log)
                first = errs[0] if errs else ("?", "?", log.splitlines()[-1] if log else "no output")
                print(f"FAILED {job[0]} {units.rel_src(job[1])}: {len(errs)} errors; first: "
                      f"{pathlib.Path(first[0]).name}({first[1]}): {first[2]}", flush=True)
                for f, _, msg in errs:
                    key = (pathlib.Path(f).name, re.sub(r"'[^']*'", "'X'", msg))
                    errors[key] = errors.get(key, 0) + 1
    print()
    for m, (ok, bad) in done.items():
        print(f"{m:9} {ok:4} compiled  {bad:3} failed")
    n_bad = sum(b for _, b in done.values())
    print(f"{len(jobs) - n_bad}/{len(jobs)} units compiled in {time.time() - t0:.0f} s -> {out / 'obj'}")
    if a.census:
        x64_census(out, logs)
    if errors:
        print("\nmost frequent errors (file, message with names masked):")
        for (f, msg), n in sorted(errors.items(), key=lambda kv: -kv[1])[:40]:
            print(f"{n:6}  {f}: {msg}")
    sys.exit(1 if n_bad else 0)


if __name__ == "__main__":
    main()
