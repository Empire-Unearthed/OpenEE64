"""The exe's exports, by rule: what a native mod (a library in a mod's folder, src/Empire Earth/Mods/EEModNative.cpp)
links against. tools/build.py runs it at every link of the exe; nothing in it knows a mod.

  python -I tools/game_exports.py stats <build dir>     the counts of the last link's .def (build/clang-ee-test ...)

Two parts, each a rule over what the link puts in the exe:

  - The game's and the engine's own code: every function and variable that the game's own units define (the units of
    the game's modules, tools/ee.py GAME_MODULES, with the platform layer and the mods' units they link). Left out:
    the units of the third-party libraries (src/ThirdParty, the WON library's folder, and a unit that builds a
    library whole: one that #includes a .c source of src/ThirdParty, as Lua's), the TEST ONLY unit (EETestFixture.cpp:
    the native probe gets what it needs of it handed over, tests/native_probe), the C and C++ runtime's and the
    standard library's names (std:: and the other runtime scopes, names starting with "_"), a marked function's slot
    (F$slot, tools/override_entry.py: its own text F$base is exported, the TEST ONLY unit's too), what the compiler makes
    (string constants,
    floating-point constants, RTTI and virtual tables, dynamic initialisers, thread-safe static guards), the deleting
    destructors (reached only through a virtual table), and whatever has no name outside its unit (an anonymous
    namespace, a function's local static). A variable is exported DATA. The virtual tables of the game's own classes
    are exported DATA too (not the runtime's, not a local class's): a module's text that makes or sets an object of a
    game class (a constructor) uses the exe's table, as the exe's objects of the class do (tools/build.py
    --native-mod imports it, tools/override_texts.py import_tables).
  - The C runtime's state that a mod has to share with the exe: the heap and the files. The exe links the static
    runtime, and a library linked with its own static runtime has its own heap and its own table of open files, so
    memory freed on the other side or a FILE* the other side opened would break. The exe therefore exports every
    function of the UCRT's heap and stdio parts (the members of libucrt.lib from those folders) and the C++ allocation
    functions (the global operator new and delete in all their forms, ??2 ??3 ??_U ??_V), and a mod links the exe's
    import library before its runtime: its malloc, free, new, delete, fopen, fprintf ... are then the exe's, and a
    FILE*'s reads and writes reach the exe's table of open files from inside the exe's own stdio. Each module keeps
    its own: a member that holds a part's start and end (an *initialize* function: the heap handle, the new handler,
    the stdio table's set-up with its own stdin / stdout / stderr), and the lowio part (the table of file handles
    itself, which those starts fill; a mod that calls _open, _read or _write on a handle of the exe's would miss).
    Exporting the parts puts all of them in the exe, also what the game itself never calls. The names are
    exe/lib/runtime_exports.txt: a mod's build (tools/build.py --native-mod) refuses a module that has a copy of its
    own of any of them.

A native mod is not tied to a build of the exe: it imports these names, and any build that exports the ones it
uses loads it. Nothing stamps the exe or a module and nothing checks one against the other (EEModNative.cpp).
"""
import json
import pathlib
import re
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import ee
from ee import ROOT

# What the compiler makes, by the decorated name's start: string and floating-point constants, RTTI, virtual and
# virtual-base tables, dynamic initialisers and atexit destructors, thread-safe static guards, exception and unwind
# tables, imports
COMPILER_NAMES = re.compile(r"^(\?\?_C@|__real@|__xmm@|__ymm@|\?\?_R|\?\?_7|\?\?_8|\?\?__E|\?\?__F|\?_Init_thread|"
                            r"\?\$TSS|_TI\d|_CTA|_CT\?|\$|\.|__imp_)")
# A virtual table (its class: what comes before "::`vftable'" in its demangled name)
VIRTUAL_TABLE = re.compile(r"^\?\?_7")
# The scalar and vector deleting destructors: reached only through a virtual table
DELETING_DESTRUCTOR = re.compile(r"^\?\?_[GE]")
# The scopes of the runtime and the standard library (the outermost scope of a demangled name)
RUNTIME_SCOPES = {"std", "stdext", "Concurrency", "concurrency"}
# The UCRT parts whose state a mod shares with the exe (its heap, its streams), and the C++ allocation functions
RUNTIME_PARTS = ("heap", "stdio")
ALLOCATION = re.compile(r"^\?\?(2|3|_U|_V)@")
NM_LINE = re.compile(r"^(.*\.obj): (?:[0-9a-f]+ |\s+)(\w) (.*)$", re.I)
LIB_NM_LINE = re.compile(r"^.*?\.lib:(.*?\.obj): (?:[0-9a-f]+ )?(\w) (.*)$", re.I)
# A unit's #include of a C source whole (a third-party library built inside one of the game's units)
INCLUDED_C_SOURCE = re.compile(r'^\s*#\s*include\s+"([^"]+\.c)"', re.M)


TEST_UNIT = ROOT / "src" / "Empire Earth" / "Empire Earth" / "EETestFixture.cpp"


def test_units(jobs):
    """The TEST ONLY unit's compile jobs among jobs (its functions the game's own texts call are exported: test_hooks)."""
    return [job for job in jobs if pathlib.Path(job[1]).resolve() == TEST_UNIT.resolve()]


def test_hooks(test_objects, objects, workdir):
    """The functions the TEST ONLY unit defines that the game's own units call (its hooks: each does nothing unless its
    test variable is set) -> their decorated names. A native module's text of a game function that calls one (the tree's
    text calls the same hook) finds it in the exe as it finds any game function."""
    if not test_objects:
        return set()
    defined = {NM_LINE.match(l).group(3) for l in _nm(test_objects, workdir / "nm.rsp", False)
               if NM_LINE.match(l) and NM_LINE.match(l).group(2) == "T"}
    rsp = workdir / "nm.rsp"
    rsp.write_text("".join(f'"{o}"\n' for o in objects))
    r = subprocess.run([str(ee.LLVM_NM), "--undefined-only", "--print-file-name", f"@{rsp}"], capture_output=True,
                       text=True, errors="replace", creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    called = {l.split()[-1] for l in r.stdout.splitlines() if l.strip()}
    return defined & called


def own_units(jobs):
    """The game's own units of the compile jobs [(module, source, flags)] -> the same list without the third-party
    libraries' units and the TEST ONLY unit."""
    won = ee.module_src("won").resolve()
    third = (ROOT / "src" / "ThirdParty").resolve()
    test = TEST_UNIT.resolve()
    third_sources = {p.name.lower() for p in third.rglob("*.c")}
    out = []
    for job in jobs:
        src = pathlib.Path(job[1]).resolve()
        if src.is_relative_to(third) or src.is_relative_to(won) or src == test:
            continue
        # (a unit that builds a third-party library whole: its names are the library's)
        included = INCLUDED_C_SOURCE.findall(src.read_text(errors="replace"))
        if any(pathlib.PurePosixPath(name).name.lower() in third_sources for name in included):
            continue
        out.append(job)
    return out


def _nm(objects, rsp, demangle):
    rsp.write_text("".join(f'"{o}"\n' for o in objects))
    cmd = [str(ee.LLVM_NM), "--defined-only", "--extern-only", "--print-file-name", f"@{rsp}"]
    if demangle:
        cmd.insert(1, "-C")
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace",
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if r.returncode:
        sys.exit(f"llvm-nm failed: {r.stderr[-2000:]}")
    return r.stdout.splitlines()


def _outer_scope(demangled):
    """The outermost scope of a demangled MS name ('std' for 'public: void __cdecl std::vector<...>::f(...)', '' for
    a name at global scope); None when the name has a local or anonymous scope (a '`' in its qualified part)."""
    s = demangled
    for pre in ("public: ", "protected: ", "private: ", "static ", "virtual ", "[thunk]:"):
        s = s.replace(pre, " ")
    s = s.strip()
    # mask what is inside <>, () and `' so that the qualified name's own '::' and blanks are found
    masked, depth, quote = [], 0, False
    for c in s:
        if c == "`":
            quote = True
        if quote or depth:
            masked.append("#")
        else:
            masked.append(c)
        if c == "'" and quote:
            quote = False
        elif c in "<(" and not quote:
            depth += 1
        elif c in ">)" and not quote and depth:
            depth -= 1
    k = "".join(masked)
    cut = k.find("(")
    head = s[:cut if cut >= 0 else len(s)].rstrip()
    khead = k[:len(head)]
    start = max(khead.rfind(" "), khead.rfind("*"), khead.rfind("&")) + 1
    name, kname = head[start:], khead[start:]
    if "`" in name:
        return None
    parts = kname.split("::")
    if len(parts) == 1:
        return ""
    return re.sub(r"<.*$", "", name[:len(parts[0])]).lstrip("&*")


def game_symbols(objects, workdir):
    """{decorated name: 'func'|'data'} of what the rule exports from the objects of the game's own units, and the
    counts of what it left out by reason."""
    mangled = _nm(objects, workdir / "nm.rsp", False)
    demangled = _nm(objects, workdir / "nm.rsp", True)
    if len(mangled) != len(demangled):
        sys.exit("llvm-nm: the demangled listing does not match the decorated one")
    kept, left = {}, {}
    for a, b in zip(mangled, demangled):
        ma, mb = NM_LINE.match(a), NM_LINE.match(b)
        if not ma or not mb:
            continue
        kind = "func" if ma.group(2).upper() == "T" else "data"
        name, readable = ma.group(3), mb.group(3)
        reason = None
        if name.endswith("$slot"):
            reason = "an override's slot"   # (the loader reaches it through the exe's table, ee/EEModOverride.h)
        elif name.endswith("$base"):
            reason = None                   # (a marked function's own text: write's bases)
        elif VIRTUAL_TABLE.match(name):
            # (the game's class's own: its scope is the game's, not the runtime's nor a local one)
            cls = readable.replace("const ", "", 1).split("::`vftable'")[0]
            scope = _outer_scope(cls + "::f()") if "`" not in cls and "?A0x" not in name else None
            if scope is None or scope in RUNTIME_SCOPES or scope.startswith("_") or cls == "type_info":
                reason = "made by the compiler"
        elif COMPILER_NAMES.match(name):
            reason = "made by the compiler"
        elif DELETING_DESTRUCTOR.match(name):
            reason = "deleting destructor"
        elif not name.startswith("?"):
            reason = "runtime" if name.startswith("_") else None
        else:
            scope = _outer_scope(readable)
            if scope is None:
                reason = "local or anonymous"
            elif scope in RUNTIME_SCOPES or scope.startswith("_") or ALLOCATION.match(name):
                reason = "runtime"
        if reason:
            left[reason] = left.get(reason, 0) + 1
            continue
        # (an inline function or a template's instance is defined in every unit that uses it: one name)
        kept[name] = kind if kept.get(name, kind) == kind else "func"
    return kept, left


def runtime_symbols():
    """The decorated names of the runtime functions the exe exports for the mods (the module doc)."""
    msvc, _, sdk_lib, _ = ee.modern_dirs()
    out = set()
    ucrt = sdk_lib / "ucrt" / ee.ARCH / "libucrt.lib"
    r = subprocess.run([str(ee.LLVM_NM), "--defined-only", "--extern-only", "--print-file-name", str(ucrt)],
                       capture_output=True, text=True, errors="replace")
    members = {}
    for line in r.stdout.splitlines():
        m = LIB_NM_LINE.match(line)
        if m:
            members.setdefault(m.group(1), []).append((m.group(2), m.group(3)))
    elsewhere = set()   # (the functions a member of another part defines too)
    for member, names in members.items():
        # (the member's folder: ...\src\appcrt\<part>\mt\objfre\amd64\x.obj)
        folders = [f for f in member.split("\\") if f != ".."]
        part = folders[len(folders) - 1 - folders[::-1].index("mt") - 1] if "mt" in folders else ""
        # (a member that holds a part's start, an *initialize* function, is each module's own, whole)
        if part not in RUNTIME_PARTS or any("initialize" in n.lower() for _, n in names):
            elsewhere.update(n for k, n in names if k == "T")
            continue
        out.update(n for k, n in names if k == "T" and not n.startswith("?"))
    # (a function members of other parts define too is an inline copy the runtime puts in each, _ischartype_l: no
    # part's state, and a module's own copy of it, from a member it needs of another part, holds none)
    out -= elsewhere
    for lib in ("libcmt.lib", "libvcruntime.lib"):
        r = subprocess.run([str(ee.LLVM_NM), "--defined-only", "--extern-only", "--print-file-name",
                            str(msvc / "lib" / ee.ARCH / lib)], capture_output=True, text=True, errors="replace")
        for line in r.stdout.splitlines():
            m = LIB_NM_LINE.match(line)
            if m and m.group(2) == "T" and ALLOCATION.match(m.group(3)):
                out.add(m.group(3))
    return out


def write(lib_dir, objects, bases=(), test_objects=()):
    """Writes <lib_dir>/exports.def from the objects of the game's own units and the marked functions' own texts
    (bases: every F$base of the link, tools/override_entry.py, the TEST ONLY unit's too: what a module that overrides
    F calls for the game's text), the TEST ONLY unit's hooks the game's units call (test_objects: its objects,
    test_hooks) -> the counts (also
    <lib_dir>/exports.json)."""
    lib_dir = pathlib.Path(lib_dir)
    game, left = game_symbols(objects, lib_dir)
    for name in bases:
        game[name] = "func"
    for name in test_hooks(test_objects, objects, lib_dir):
        game[name] = "func"
    runtime = runtime_symbols() - set(game)
    lines = ["EXPORTS"]
    for name in sorted(game):
        lines.append(f"    {name}" + (" DATA" if game[name] == "data" else ""))
    for name in sorted(runtime):
        lines.append(f"    {name}")
    text = "\n".join(lines) + "\n"
    (lib_dir / "exports.def").write_text(text)
    (lib_dir / "runtime_exports.txt").write_text("".join(n + "\n" for n in sorted(runtime)))
    counts = {"exports": len(game) + len(runtime), "functions": sum(1 for k in game.values() if k == "func"),
              "data": sum(1 for k in game.values() if k == "data"), "runtime": len(runtime),
              "left out": dict(sorted(left.items()))}
    (lib_dir / "exports.json").write_text(json.dumps(counts, indent=1) + "\n")
    return counts


def main():
    if len(sys.argv) != 3 or sys.argv[1] != "stats":
        sys.exit(__doc__.split("\n\n")[1])
    print((pathlib.Path(sys.argv[2]) / "exe" / "lib" / "exports.json").read_text())


if __name__ == "__main__":
    main()
