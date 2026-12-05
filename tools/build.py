"""Build the game from source: one statically linked x86_64 EE-AOC.exe (clang-cl + lld-link, the MSVC STL and the
static UCRT).

  python -I tools/build.py [-j N] [--out DIR] [--opt X] [--test-profile windowed-software]
                           [--sanitize-null] [--sanitize-bounds] [--sanitize-address] [--compile-only]

-> <out>/exe/EE-AOC.exe (--game ee: Empire Earth.exe) with its .map and .pdb (default out: build/clang), linked at the fixed image base 0x400000
(as the x64 build has always run). x86_64 is the only target (--x64 is accepted and ignored). The exe holds the game
with its image libraries (libpng/zlib/libjpeg), the engine, the plug-ins the original loaded as DLLs (TCP
protocol, the mixer, the Default random map generator, the DX7 T&L renderer; registered in PIMModule.cpp) and the
language resources, with miniaudio, dmusic and pl_mpeg for sound, music and movies. Only Windows system DLLs are
imported. Every unit is compiled first (tools/clang_build.py, objects in <out>/obj), then linked: one plain lld-link
of every object, the image libraries (an archive), the Windows SDK import libraries, the static libraries (SDL3,
wgpu-native) and runtime, and the resources.
Every symbol is defined in source (the WON library too: module won). A unit that holds a mark (EE_OVERRIDABLE,
include/ee/EEModOverride.h) compiles in two steps, the link makes the exe's table of the marked functions' slots, and
a native module's definitions of marked functions are its overrides (tools/override_entry.py).

--test-profile windowed-software (TEST ONLY; default out build/clang-test): images for the headless live-game
harness (tools/harness). The windowed and 32-bit display policy is compiled into the exe by text rules on the
staged copies of a few units (TEST_PROFILES, each refusing unless it matches its expected count), and
every function the harness hooks at its entry is kept out of line (HARNESS_HOOKS). src/ is never changed.

--sanitize-null (TEST ONLY; out gains -nullsan): with the null-pointer and pointer-overflow
UBSan checks in recover mode and tools/harness/ubsan_minimal.c's handlers in every image: each distinct site the
game reaches is logged once ("EE-UBSAN <check> <module>+<rva>").
--sanitize-bounds (TEST ONLY; out gains -boundsan): the same for an array index out of its bounds, and the standard
containers check theirs (a bad one stops the game at its site).
--sanitize-address (TEST ONLY; out gains -asan): AddressSanitizer on the heap and the stack; its dll is put beside
the exe and has to be on the PATH of a harness session, which also wants EE_HARNESS_WAIT_SCALE=10 (the build is
slow to start) and ASAN_OPTIONS=detect_odr_violation=0. A report is in the session's raw log.

Only what changed is built again (--full: everything). Each step keeps a record of what it was made from beside
what it made, and is left alone while that is what it would be made from now:
  - a unit is compiled again when its own text, its command, a file it included when it was last compiled (the
    compiler's own list, kept beside its object as <object>.deps: the system's headers too) or any tool of tools/
    has changed, or when a file of include/ or src/ that is no unit was added, removed or renamed (that can change
    which file an #include finds in a unit that never named it). So a change of one .cpp compiles one unit, and a
    change of a header compiles the units that include it;
  - the exe is linked again when a unit was compiled again or a library it links has changed;
  - layout.json is written again when a header or one of the units it reads has changed;
  - a native module (the Art of Conquest mod's) is built again when the exe's exported names or marked functions,
    a header, its own folder or the tree of its texts (src/Art of Conquest) has changed, or one of the exe's units
    that holds a mark or a two-game guard (marked_units_state: the module's build reads their texts to tell which
    functions it may carry). It is not tied to a build of the exe (no stamp), so a change inside any other unit of
    the exe leaves it as it is. When it is built again, each of its compile steps whose unit and included files
    are what they were is taken from the build before (tools/native_mod.py KeptSteps), and the data the mod's
    folder holds is left as it is.
Every step says how long it took. The source's rule checks (tools/game_switch.py and the like) run with --checks
only: they take minutes and change nothing of what is built.

The build also writes <out>/layout.json (the record layouts the harness reads offsets from; tools/harness/layout_gen.py).
Empire Earth's build (--game ee, the exe a mod is for) also makes the Art of Conquest mod into
<out>/mods/Art of Conquest: its native module (src/Art of Conquest/Mod: its mod.ini and its units), built for the
exe as --native-mod does (--compile-only: its units compiled, nothing linked; not with a sanitizer), and its data
from the two games' installs, proven, when they are there (tools/data_mod.py build_step: data.lua, its powers table,
its strings by key and the expansion's other files in its Data folder).
"""
import argparse
import concurrent.futures
import hashlib
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import clang_build
import units
import verify
import ee
import game_switch
import mod_events
import mod_kinds
import unit_roles
import medium
import adopt_facts
import data_facts
import data_mod
import override_entry
import override_texts
from ee import CLANG, LLD_LINK, LLVM_LIB, MODULE_FLAGS, ROOT, RUNTIME_LIBS, lib_paths, module_units

TEST_PROFILES = {
    "windowed-software": {
        # windowed: the settings default and EEGamePreferences::Load keep mFullScreen false, whatever "Full Screen"
        # is stored
        "Empire Earth/Empire Earth/EEPreferences.cpp": [
            ("    this->mFullScreen = true;", "    this->mFullScreen = false;   // TEST PROFILE windowed", 1),
            ("        this->mSettings.mFullScreen = theValue == 1;",
             "        this->mSettings.mFullScreen = false;   // TEST PROFILE windowed", 1)],
        # 32-bit display: the bit-depth checks accept and store 32 where they accepted/stored 16, and the
        # no-matching-mode fallback is 32 (the renderer runs on wgpu, WARP on a machine without a GPU); WinMain
        # loads the harness's presentation bridge when it is staged (the DLL builds' plug-in scan loaded every DLL
        # of the folder)
        "Empire Earth/Empire Earth/Empire Earth.cpp": [
            ("int inShowCommand)\n{\n",
             "int inShowCommand)\n{\n    LoadLibraryA(\"TestPresentation.dll\");   // TEST PROFILE: the harness's presentation bridge\n", 1),
            ("mGameBitDepth != 16)", "mGameBitDepth != 32)", 1),
            ("mTextureBitDepth != 16)", "mTextureBitDepth != 32)", 1),
            ("mGameBitDepth = 16;", "mGameBitDepth = 32;", 2),
            ("mTextureBitDepth = 16;", "mTextureBitDepth = 32;", 1)],
    },
}
# Functions the harness hooks at their entry with a debugger breakpoint: kept out of line in the test profile, so a
# call inside their own unit cannot be inlined past the hook.
HARNESS_HOOKS = [
    ("Empire Earth/Empire Earth/EEWorld.cpp", "void EEWorld::RemovePlayerFromGame(bool inHasWon, unsigned long inPlayerID)"),
    ("Empire Earth/Player/EEPlayer.cpp", "void EEPlayer::SetGameResult(long inState)"),
    ("Empire Earth/Physics Thread/EEPhysics.cpp", "void EEPhysics::ReportStatistics()"),
    ("Empire Earth/Physics Thread/EEPhysics.cpp", "void EEPhysics::Tick()"),
    ("Empire Earth/Communications/EEMessage.cpp", "void EEMStartLoading::Execute()"),
    ("Empire Earth/Empire Earth/Empire Earth.cpp", "bool EECreateInstanceMutex()"),
    ("Empire Earth/User Interface Thread/EEWonNetAvailableGameFormManager.cpp",
     "bool EEPointUnitOrTile(const GE2DPoint& inPoint, EETile*& outTile, GE3DPoint& outPoint, bool inFlag)"),
    ("RTS Engine/Graphics/RTSGraphics.cpp", "unsigned long RTSGraphics::Main(void* inGraphics)"),
]
for _unit, _decl in HARNESS_HOOKS:
    TEST_PROFILES["windowed-software"].setdefault(_unit, []).append(
        ("\n" + _decl + "\n", "\n__declspec(noinline) " + _decl + "   // TEST PROFILE: harness hook\n", 1))
SANITIZE_CHECKS = "null,pointer-overflow,nonnull-attribute,returns-nonnull-attribute"


def digest(*parts):
    """One hash of the parts' texts (a step's record of what it was made from)."""
    h = hashlib.sha256()
    for part in parts:
        h.update(str(part).encode("utf-8", "replace"))
        h.update(b"\0")
    return h.hexdigest()


_CONTENT = {}


def files_state(files):
    """The state of files: a hash of each one's path, size and time of its last change. With EE_STATE_BY_CONTENT
    set, of each one's path and content instead: for a machine whose files are checked out anew for every build
    (their times are then the checkout's) and whose build folder is the one an earlier build left
    (.github/workflows/ci.yml)."""
    by_content = bool(os.environ.get("EE_STATE_BY_CONTENT"))
    rows = []
    for f in sorted(set(pathlib.Path(f) for f in files)):
        try:
            if by_content:
                if f not in _CONTENT:
                    _CONTENT[f] = hashlib.sha256(f.read_bytes()).hexdigest()
                rows.append(f"{f}|{_CONTENT[f]}")
            else:
                s = f.stat()
                rows.append(f"{f}|{s.st_size}|{s.st_mtime_ns}")
        except OSError:
            rows.append(f"{f}|missing")
    return digest(*rows)


_ROWS = {}


def listed_state(paths):
    """files_state for a long list of files named by text (a unit's included files), each file looked at once a
    run."""
    by_content = bool(os.environ.get("EE_STATE_BY_CONTENT"))
    rows = []
    for f in paths:
        row = _ROWS.get(f)
        if row is None:
            try:
                if by_content:
                    row = f"{f}|{hashlib.sha256(pathlib.Path(f).read_bytes()).hexdigest()}"
                else:
                    s = os.stat(f)
                    row = f"{f}|{s.st_size}|{s.st_mtime_ns}"
            except OSError:
                row = f"{f}|missing"
            _ROWS[f] = row
        rows.append(row)
    return digest(*rows)


def included_state(obj):
    """The state of the files a unit included when it was last compiled (<obj>.deps, tools/clang_build.py
    compile_to; tools/xbuild.py), or None when there is no list of them."""
    try:
        return listed_state(json.loads(pathlib.Path(str(obj) + ".deps").read_text()))
    except (OSError, ValueError):
        return None


def tree_files(root):
    return [f for f in pathlib.Path(root).rglob("*") if f.is_file() and "__pycache__" not in f.parts]


def marked_units_state(tree=None):
    """The state of the game's sources that hold an override mark, a two-game guard or a guard's form (the texts
    tools/override_texts.py reads to tell which functions a native module may carry), the module's own tree aside."""
    tokens = (b"EE_OVERRIDABLE(", b"#ifndef EE_AOC", b"NO MARK (AoC as a mod)")
    found = []
    for f in tree_files(ROOT / "src"):
        if f.suffix.lower() not in (".cpp", ".h", ".inl") or (tree and f.resolve().is_relative_to(tree)):
            continue
        try:
            data = f.read_bytes()
        except OSError:
            continue
        if any(t in data for t in tokens):
            found.append(f)
    return files_state(found)


def unit_jobs(targets=None):
    """[(module, source, flags)] of every unit the targets link (default: the build's)."""
    mods = [m for t in (targets or units.TARGETS) for m in units.TARGET_MODULES.get(t, [t])]
    return [j for m in mods for j in units.jobs_for(m)] + units.lib_jobs(mods)


_SHARED = {}


def shared_state(unit_sources=None):
    """The state of what every unit is taken to depend on: every file of include/ and src/ that is not itself one of
    the units compiled (unit_sources; a third-party source stays in: a unit may #include it), the tools, the compiler
    and the places the build takes libraries and headers from. Default: the build's units. Taken once a run."""
    if unit_sources is None:
        if "units" not in _SHARED:
            _SHARED["units"] = shared_state([j[1] for j in unit_jobs()])
        return _SHARED["units"]
    own = {pathlib.Path(s).resolve() for s in unit_sources
           if not pathlib.Path(s).resolve().is_relative_to(verify.THIRD_PARTY)}
    # (the game's own data files are no source: a picture changed there rebuilds nothing)
    data = (ROOT / "src" / "Empire Earth" / "Data").resolve()
    files = [f for f in tree_files(ROOT / "include") + tree_files(ROOT / "src")
             if f.resolve() not in own and not f.resolve().is_relative_to(data)]
    return digest(files_state(files), files_state(tree_files(ROOT / "tools")), files_state([CLANG, LLD_LINK]),
                  os.environ.get("EE_TOOLCHAIN", ""), os.environ.get("EE_SDL3", ""), ee.GAME)


def units_base(unit_sources=None):
    """What every unit's record holds besides the unit's own: the tools, the compiler, the places the build takes
    libraries and headers from, and the names (not the contents) of every file of include/ and src/ that is not a
    unit. A unit's record is made from the files it included (included_state), so a header's change compiles the
    units that include it; but a header added, removed or renamed can change which file an #include finds in a unit
    that never named it, so that compiles every unit."""
    key = ("base", None if unit_sources is None else tuple(sorted(str(s) for s in unit_sources)))
    if key not in _SHARED:
        sources = unit_sources if unit_sources is not None else [j[1] for j in unit_jobs()]
        own = {pathlib.Path(s).resolve() for s in sources
               if not pathlib.Path(s).resolve().is_relative_to(verify.THIRD_PARTY)}
        data = (ROOT / "src" / "Empire Earth" / "Data").resolve()
        names = sorted(str(f.relative_to(ROOT)) for f in tree_files(ROOT / "include") + tree_files(ROOT / "src")
                       if f.resolve() not in own and not f.resolve().is_relative_to(data))
        _SHARED[key] = digest(names, files_state(tree_files(ROOT / "tools")), files_state([CLANG, LLD_LINK]),
                              os.environ.get("EE_TOOLCHAIN", ""), os.environ.get("EE_SDL3", ""), ee.GAME)
    return _SHARED[key]


def kept(record, made_from, *made):
    """Whether a step may be left alone: its record holds made_from and everything it made is there."""
    try:
        return pathlib.Path(record).read_text() == made_from and all(pathlib.Path(m).exists() for m in made)
    except OSError:
        return False


def compile_all(targets, out, opt, jobs, overlays=None, extra=(), full=False):
    """Compile every unit the targets link that has changed (full: every one), in parallel -> (objs(source, flags) ->
    object path, what the objects were made from: one hash of every unit's record); exits on a failure. A unit's
    record (<its object>.sig) is its command, its text, the files it included when it was last compiled
    (<its object>.deps) and what every unit holds (units_base)."""
    work = unit_jobs(targets)
    for j in work:
        verify.include_paths(verify.stage_source(j[1]))
    shared = units_base() if targets == units.TARGETS else units_base([j[1] for j in work])
    table, failed, records, compiled = {}, [], [], 0
    t0 = time.time()

    def one(job):
        obj = units.obj_path(out, job)
        head, _, inc = clang_build.unit_command(job[1], job[2], opt, extra)
        rules = overlays.get(str(units.rel_src(job[1]))) if overlays else None
        text = hashlib.sha256(pathlib.Path(job[1]).read_bytes()).hexdigest()
        record = pathlib.Path(str(obj) + ".sig")
        included = included_state(obj)
        made_from = digest(head, inc, rules, opt, text, shared, included)
        if not full and included is not None and kept(record, made_from, obj):
            return job, True, "", made_from, False
        record.unlink(missing_ok=True)
        job, ok, log = clang_build.compile_one(job, out, opt, overlays, extra)
        # (the record is of the files this compile included)
        made_from = digest(head, inc, rules, opt, text, shared, included_state(obj))
        if ok:
            record.write_text(made_from)
        return job, ok, log, made_from, True

    with concurrent.futures.ThreadPoolExecutor(jobs) as ex:
        for job, ok, log, made_from, ran in ex.map(one, work):
            compiled += ran
            records.append(made_from)
            if ok:
                table[(str(units.rel_src(job[1])), verify.unit_flags(job[1], job[2]))] = units.obj_path(out, job)
            else:
                failed.append(job)
                print(f"FAILED {job[0]} {units.rel_src(job[1])}\n{log[-2000:]}", flush=True)
    print(f"{compiled - len(failed)}/{len(work)} units compiled ({len(work) - compiled} unchanged) in "
          f"{time.time() - t0:.0f} s -> {out / 'obj'}", flush=True)
    if failed:
        sys.exit(1)

    def objs(src, flags):
        key = (str(units.rel_src(src)), verify.unit_flags(src, flags))
        if key not in table:
            sys.exit(f"{key[0]} was not compiled with flags {key[1]!r}")
        return table[key]
    return objs, digest(shared, *records)


def static_libs():
    """System libraries the engine and the window layer link statically (SDL3: tools/xbuild.py sdl3), then the
    renderer's wgpu-native of the target (static, tools/fetch_wgpu.py) with the system libraries its DX12/Vulkan
    backends and the Rust standard library import."""
    return ["ole32.lib", "winmm.lib", "user32.lib",
            # the window layer: SDL3 (static) and the system libraries it imports besides the ones below
            str(ee.sdl3_dir() / "lib" / "SDL3-static.lib"), "setupapi.lib", "version.lib", "cfgmgr32.lib",
            "imm32.lib",
            str(ee.wgpu_dir() / "lib" / "wgpu_native.lib"), "gdi32.lib", "advapi32.lib", "ws2_32.lib",
            "userenv.lib", "ntdll.lib", "bcrypt.lib", "oleaut32.lib", "d3d12.lib", "dxgi.lib", "d3dcompiler.lib",
            "opengl32.lib", "propsys.lib", "runtimeobject.lib", "uuid.lib", "synchronization.lib", "shell32.lib",
            "dwmapi.lib"]


LINK_FLAGS = ["/INCREMENTAL:NO", "/OPT:REF", "/OPT:ICF", "/MACHINE:X64", "/SUBSYSTEM:WINDOWS", "/NODEFAULTLIB",
              "/FIXED", "/BASE:0x400000", "/HIGHENTROPYVA:NO", "/ENTRY:WinMainCRTStartup", "/ERRORLIMIT:0", "/DEBUG"]
# Windows system DLLs the game imports (the Windows SDK's import libraries), in the order of the original images'
# import tables: a name both WSOCK32 (Winsock 1.1: the TCP protocol's) and WS2_32 export resolves to WSOCK32's
SDK_LIBS = ["imm32.lib", "kernel32.lib", "user32.lib", "gdi32.lib", "shell32.lib", "ole32.lib", "wsock32.lib",
            "advapi32.lib", "winmm.lib", "iphlpapi.lib", "ws2_32.lib"]



def run(cmd, cwd):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    return r.returncode, (r.stdout + r.stderr).strip()


def link_exe(out, objs, extra_libs):
    """One lld-link of the exe: every object (the engine's and the plug-ins' first: global constructors run in
    object order, and the game's use engine globals, as when the engine DLL loaded first), the image libraries as an
    archive (only the members the game uses), the import and static libraries, the resources and the static
    runtime -> 0 when it links with no unresolved and no duplicate symbol."""
    import rsrc_rebuild
    print("--- exe: link", flush=True)
    dst = out / "exe"
    lib = dst / "lib"
    shutil.rmtree(lib, ignore_errors=True)
    lib.mkdir(parents=True)
    game, img = [], []
    for mod in ("exe", "exeimg"):
        for _, _, p in module_units(mod):
            if mod == "exeimg" and units.rel_src(p).parts[1] == "libjpeg":
                continue   # the engine's libjpeg (module jpeg, every file) serves the game too
            (game if mod == "exe" else img).append(objs(p, MODULE_FLAGS[mod]))
    rest = [m for m in units.TARGET_MODULES["exe"] if m not in ("exe", "exeimg")]
    first = [objs(j[1], j[2]) for m in rest for j in units.jobs_for(m)] + [objs(j[1], j[2]) for j in units.lib_jobs(rest)]
    game += [objs(ROOT / "src" / rel, MODULE_FLAGS["exe"]) for rel in units.EXTRA_UNITS.get("exe", [])]
    game += [objs(p, MODULE_FLAGS["exe"]) for p in ee.aoc_units("exe")]
    (lib / "exeimg.rsp").write_text("".join(f'"{o}"\n' for o in img))
    for cmd in ([str(LLVM_LIB), "/nologo", "/out:exeimg.lib", "@exeimg.rsp"],):
        code, log = run(cmd, lib)
        if code:
            sys.exit(f"{cmd[-1]}: {log}")
    # the language strings are a generated table (LanguageStrings.cpp): it must be current and equal to rc.exe's.
    # Art of Conquest's resource script is put together from Empire Earth's and its own differences
    import lang_strings
    if lang_strings.OUT.read_bytes().decode("latin-1") != lang_strings.generate() or \
            lang_strings.KEYS_OUT.read_bytes().decode("latin-1") != lang_strings.generate_keys():
        sys.exit(f"{lang_strings.OUT} or its keys are stale: python -I tools/lang_strings.py")
    # the retail installs' strings by key, as a mod's Strings file (an input converted on the way in: build/ only)
    lang_strings.write_retail(out / "strings")
    _, theBase, theAoC = lang_strings.game_strings()
    theScript = lang_strings.aoc_rc(out / "rsrc-language-aoc") if ee.GAME == "aoc" and theAoC is not None \
        else ROOT / "src" / units.LANGUAGE_RC
    res = [rsrc_rebuild.compile_rc(units.EXE_RC, out / "rsrc"),
           rsrc_rebuild.compile_rc(theScript, out / "rsrc-language")]
    if (theAoC if ee.GAME == "aoc" and theAoC is not None else theBase) != lang_strings.parse_res(res[1]):
        sys.exit("the language string table differs from rc.exe's string tables (tools/lang_strings.py --check-res)")
    # the exe's exports, by rule (tools/game_exports.py): the game's own functions and variables and the runtime's
    # heap and files, for the native mods
    import game_exports
    jobs = [j for m in ee.GAME_MODULES for j in units.jobs_for(m)]
    own = [objs(j[1], j[2]) for j in game_exports.own_units(jobs)]
    test = [objs(j[1], j[2]) for j in game_exports.test_units(jobs)]
    # the marked functions of every unit (tools/override_entry.py): one table of their slots, and each one's game
    # text (F$base) exported for the modules that override it
    marked = override_entry.read_unit_lists([*first, *game])
    (lib / "overridable.json").write_text(json.dumps(marked, indent=1) + "\n")
    (lib / "EEModOverridables.c").write_text(override_entry.table_source(marked))
    t0 = time.time()
    counts = game_exports.write(lib, own, [e["name"] + override_entry.BASE for e in marked], test)
    print(f"exe: the export list written in {time.time() - t0:.0f} s", flush=True)
    table = lib / "EEModOverridables.obj"
    for source, obj in (("EEModOverridables.c", table),):
        code, log = run([str(CLANG), "--target=x86_64-pc-windows-msvc", "/nologo", "/c", "/Zl", source,
                         f"/Fo{obj.name}"], lib)
        if code:
            sys.exit(f"{source}: {log}")
    inputs = [*first, *[x for x in extra_libs if str(x).lower().endswith(".obj")], *game, table,
              lib / "exeimg.lib",
              *SDK_LIBS, *[x for x in extra_libs if not str(x).lower().endswith(".obj")],
              *static_libs(), *res, *RUNTIME_LIBS]
    rsp = dst / "link.rsp"
    rsp.write_text("".join(f'"{x}"\n' for x in inputs))
    exe = dst / ee.exe_name()
    for other in ee.EXE_NAMES.values():   # also the other game's program of an earlier build of this folder
        for suffix in (".exe", ".map", ".pdb", ".lib"):
            (dst / other).with_suffix(suffix).unlink(missing_ok=True)
    t0 = time.time()
    code, log = run([str(LLD_LINK), "/nologo", *LINK_FLAGS, f"/OUT:{exe.name}", f"/MAP:{exe.stem}.map",
                     f"/PDB:{exe.stem}.pdb", f"/DEF:{lib / 'exports.def'}", *lib_paths(), f"@{rsp.name}"], dst)
    print(f"exe: lld-link ran {time.time() - t0:.0f} s", flush=True)
    log = "\n".join(l for l in log.splitlines() if "ignoring section .debug$S with unrecognized magic" not in l)
    (dst / "link.log").write_text(log)
    unresolved = sorted(set(re.findall(r"undefined symbol: (.+)", log)))
    duplicates = sorted(set(re.findall(r"duplicate symbol: (.+)", log)))
    for kind, names in (("unresolved", unresolved), ("duplicate", duplicates)):
        if names:
            print(f"exe: {len(names)} {kind} symbol(s): " + "; ".join(names[:20]))
    ok = code == 0 and not unresolved and not duplicates and exe.exists()
    print(f"exe: {'ok' if ok else 'FAILED (' + str(dst / 'link.log') + ')'}: {len(inputs)} inputs, "
          f"{len(unresolved)} unresolved, {len(duplicates)} duplicates -> {exe}", flush=True)
    print(f"exe: {counts['exports']} exports for the native mods ({counts['functions']} functions, {counts['data']} "
          f"variables of the game's own units, {counts['runtime']} of the runtime's heap and files); "
          f"{len(marked)} marked functions a module may override", flush=True)
    return 0 if ok else 1

# A native module (the Art of Conquest mod's): one step for every platform, tools/native_mod.py; what is Windows' of
# it (the compiler's command, the program's import library, the link and its check) is WindowsModule's here
from native_mod import (NATIVE_UNIT_SUFFIXES, NATIVE_OTHER_UNIT_SUFFIXES, NATIVE_SOURCE_SUFFIXES,  # noqa: F401
                        NATIVE_DESCRIPTION, mod_ini_value, native_units, native_description, native_view)
import native_mod
# The game's own mod with a native module, built with Empire Earth's exe: its folder's name among the built mods (its
# source: tools/ee.py AOC_MOD_SRC), the folder its data is made into too (tools/data_mod.py)
AOC_MOD_NAME = data_mod.MOD["folder"]


def native_head(folder, opt, includes=(), module="exe", src=None, options=None):
    """The compiler's command for a native module's unit, up to its files -> (the command, the INCLUDE variable): the
    game's own units' flags (the exe module's, or `module`'s: its view of the headers) for a module: no EE_STATIC (the
    engine's classes are imported, LLE_API), EE_MOD_NATIVE (EE_DATA imports the game's variables); the mod folder's
    headers, then `includes`. options: the module's own (native_mod.unit_options): its include folders, every member
    reachable for its C++ units (Access = all); a C unit (`src`) is standard C with the game's float model and the
    module's CFlags, none of the game's C++ dialect."""
    options = options or {"access": False, "include": [], "cflags": []}
    folders = [f"/I{folder}", *[f"/I{d}" for d in (*includes, *options["include"])]]
    iflags, inc = verify.include_paths(None)
    if src is not None and native_mod.is_c_unit(src):
        return [str(CLANG), "--target=x86_64-pc-windows-msvc", "/nologo", "/c", "/TC", "/GS-", "-MT", "-fwrapv",
                "-ferror-limit=0", "-fno-color-diagnostics", *["/clang:" + f for f in clang_build.FLOAT_MODEL],
                *opt.split(), "-DEE_MOD_NATIVE", *iflags, *folders,
                *["/clang:" + f for f in options["cflags"]]], inc
    flags = " ".join(f for f in MODULE_FLAGS[module].split() if f != "-DEE_STATIC") + " -DEE_MOD_NATIVE"
    return [str(CLANG), *clang_build.CLANG_FLAGS, *["/clang:" + f for f in clang_build.FLOAT_MODEL],
            clang_build.CXX_STANDARD, *clang_build.clang_flags(flags, opt), *verify.DEFINES.split(), *iflags,
            *folders, *(["/clang:-fno-access-control"] if options["access"] else [])], inc


class WindowsModule(native_mod.Platform):
    """Windows' part of a native module (tools/native_mod.py): clang-cl with the game's flags; the module imports
    from the program through an import library made from the exe's export table under the program's file name; one
    lld-link DLL on the program's runtime, checked to have no runtime of its own. lib: the exe's lib folder (its
    exports.def, overridable.json, runtime_exports.txt); none: compile only."""

    def __init__(self, folder, opt, lib=None, exe=None, program=None):
        self.folder, self.opt, self.lib, self.exe = folder, opt, lib, exe
        self.program = program or (exe.name if exe else "")
        self.options = native_mod.unit_options(folder)
        self.state = digest(units_base(), opt, str(folder), json.dumps(self.options, sort_keys=True))
        if lib is not None:
            self.marked = json.loads((lib / "overridable.json").read_text()) if (lib / "overridable.json").exists() else []
            self.exported = {l.split()[0] for l in (lib / "exports.def").read_text().splitlines()[1:] if l.strip()}
            # (a definition of a function the game exports and does not mark is warned of: the game never calls it)
            self.game_names = self.exported - set((lib / "runtime_exports.txt").read_text().split())

    def _run(self, cmd, inc, listed=None):
        """listed: the files the step included (/showIncludes), written there as a JSON list"""
        r = subprocess.run([*cmd, *(["/showIncludes"] if listed else [])], env=dict(os.environ, INCLUDE=inc),
                           capture_output=True, text=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        log = r.stdout + r.stderr
        if listed:
            files, log = clang_build.included_files(log)
            pathlib.Path(listed).write_text(json.dumps(files))
        return r.returncode == 0, log

    def emit_ir(self, src, ir, includes, view, all_errors=False, listed=None):
        head, inc = native_head(self.folder, self.opt, includes, view, src, self.options)
        return self._run([*head, *clang_build.IR_FLAGS, *(["/clang:-ferror-limit=0"] if all_errors else []),
                          f"/clang:-o{ir}", str(src)], inc, listed)

    def compile(self, src, obj, includes, view, listed=None):
        head, inc = native_head(self.folder, self.opt, includes, view, src, self.options)
        return self._run([*head, f"/Fo{obj}", str(src)], inc, listed)

    def import_library(self, work):
        """The program as the module reaches it: an import library made from the exe's export table under the
        program's file name (a variable DATA: what the game's own .def says, and whatever lies outside the code)"""
        lib, exe = self.lib, self.exe
        data = {l.split()[0] for l in (lib / "exports.def").read_text().splitlines()[1:] if l.endswith(" DATA")}
        readobj = str(ee.LLVM / "llvm-readobj.exe")
        text = subprocess.run([readobj, "--sections", str(exe)], capture_output=True, text=True).stdout
        sections = []
        for block in text.split("Section {")[1:]:
            rva = int(re.search(r"VirtualAddress: (0x[0-9A-Fa-f]+)", block).group(1), 16)
            size = int(re.search(r"VirtualSize: (0x[0-9A-Fa-f]+)", block).group(1), 16)
            sections.append({"rva": rva, "size": size, "code": "IMAGE_SCN_MEM_EXECUTE" in block})
        text = subprocess.run([readobj, "--coff-exports", str(exe)], capture_output=True, text=True).stdout
        names = re.findall(r"^\s*Name: (.*)$", text, re.M)
        rvas = [int(x, 16) for x in re.findall(r"^\s*RVA: (0x[0-9A-Fa-f]+)", text, re.M)]
        if len(names) != len(rvas) or not names:
            sys.exit(f"{exe}: its export table cannot be read")
        code = [(s["rva"], s["rva"] + s["size"]) for s in sections if s.get("code")]
        lines = [f'LIBRARY "{self.program}"', "EXPORTS"]
        for n, rva in zip(names, rvas):
            is_code = any(lo <= rva < hi for lo, hi in code)
            lines.append(f"    {n}" + (" DATA" if n in data or not is_code else ""))
        (work / "program.def").write_text("\n".join(lines) + "\n")
        implib = work / (pathlib.Path(self.program).stem + ".lib")
        code_, log = run([str(LLVM_LIB), "/nologo", "/machine:x64", f"/def:{work / 'program.def'}", f"/out:{implib}"],
                         work)
        if code_:
            sys.exit(f"the program's import library: {log}")
        return implib

    def link(self, work, name, objs):
        # the program's import library before the runtime: the module's heap and file functions are the program's
        implib = self.import_library(work)
        dll = work / (name + ".dll")
        code_, log = run([str(LLD_LINK), "/nologo", "/DLL", "/INCREMENTAL:NO", "/OPT:REF", "/MACHINE:X64",
                          "/NODEFAULTLIB", "/DEBUG", f"/OUT:{dll.name}", f"/MAP:{name}.map", f"/PDB:{name}.pdb",
                          "/ERRORLIMIT:0", *[str(o) for o in objs], str(implib), *lib_paths(), *SDK_LIBS,
                          *[x for x in self.options["libs.windows"] if x.lower() not in SDK_LIBS], *RUNTIME_LIBS], work)
        log = "\n".join(l for l in log.splitlines() if "ignoring section .debug$S with unrecognized magic" not in l)
        (work / "link.log").write_text(log)
        if code_ or not dll.exists():
            sys.exit(f"native module {name}: the link failed ({work / 'link.log'}):\n{log[-3000:]}")
        return dll

    def check(self, work, name, module):
        # none of the runtime functions the program exports for the mods (its heap and files) is the module's own copy
        shared = set((self.lib / "runtime_exports.txt").read_text().split())
        own = []
        for line in (work / f"{name}.map").read_text(errors="replace").splitlines():
            mm = re.match(r"^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+[0-9a-f]{16}\s+(.*)$", line)
            if mm and mm.group(1) in shared and not mm.group(2).strip().lower().endswith(".exe"):
                own.append(f"{mm.group(1)} ({mm.group(2).strip()})")
        if own:
            sys.exit(f"native module {name}: it has its own copy of {len(own)} of the program's runtime functions, "
                     f"which would give it a heap or files of its own: " + "; ".join(own[:20]))


def compile_native_mod(out, folder, opt, jobs=8):
    """--compile-only: the units of the native module of the mod folder `folder` compiled, into
    <out>/native/<the folder's name>; nothing linked."""
    folder = pathlib.Path(folder).resolve()
    name, sources = native_units(folder)
    work = out / "native" / folder.name
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    objs, _ = native_mod.compile_units(WindowsModule(folder, opt), work, name, sources, jobs, scan=False)
    print(f"native module {name} of {folder}: {len(objs)} units compiled, nothing linked", flush=True)


def build_native_mod(out, folder, opt, program=None, dst_name=None, jobs=8, full=False):
    """--native-mod: the native module of the mod folder `folder` (tools/native_mod.py) for the exe in <out>/exe, into
    <out>/mods/<dst_name, else the folder's name>/ with the mod's other files -> 0 when it built and passed the link
    check. Left alone when nothing it is made from changed."""
    folder = pathlib.Path(folder).resolve()
    exe_dir = out / "exe"
    lib = exe_dir / "lib"
    exe = exe_dir / ee.exe_name()
    if not exe.exists() or not (lib / "exports.def").exists():
        sys.exit(f"{exe} is not built: build the game first (the same --game and --test-profile)")
    name, _ = native_units(folder)
    dst = out / "mods" / (dst_name or folder.name)
    # what the module is made from: the exe's exported names and marked functions (not its code: a module is not
    # tied to a build), the headers and tools (shared_state, the module's own units and its tree's among them), its
    # folder and the tree its build description names
    tree = native_description(folder).get("overrides")
    made_from = digest(*[hashlib.sha256((lib / n).read_bytes()).hexdigest() if (lib / n).exists() else ""
                         for n in ("exports.def", "overridable.json", "runtime_exports.txt")],
                       shared_state(), files_state(tree_files(folder)),
                       files_state(tree_files((folder / tree).resolve())) if tree else "",
                       marked_units_state((folder / tree).resolve() if tree else None), opt,
                       program or exe.name, dst_name or folder.name)
    made_record = out / "native" / (folder.name + ".sig")
    if not full and kept(made_record, made_from, dst / (name + ".dll")):
        print(f"native module {name}: unchanged, kept -> {dst / (name + '.dll')}", flush=True)
        return 0
    made_record.unlink(missing_ok=True)
    native_mod.build(WindowsModule(folder, opt, lib, exe, program), out, folder, dst_name, jobs, keep=not full)
    made_record.write_text(made_from)
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", help="output root (default build/clang, build/clang-test with --test-profile)")
    ap.add_argument("--opt", default="-O1", help="clang-cl optimisation (default -O1)")
    ap.add_argument("--x64", action="store_true", help=argparse.SUPPRESS)   # x86_64 is the only target
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--test-profile", choices=sorted(TEST_PROFILES), help="TEST ONLY: see the module doc")
    ap.add_argument("--sanitize-null", action="store_true", help="TEST ONLY: see the module doc")
    ap.add_argument("--sanitize-address", action="store_true",
                    help="TEST ONLY (out gains -asan): AddressSanitizer in every unit; a bad read or write of memory "
                         "stops the game at its site with a report")
    ap.add_argument("--sanitize-bounds", action="store_true",
                    help="TEST ONLY (out gains -boundsan): every index past a fixed array's end is logged once per site "
                         "(EE-UBSAN out_of_bounds <module>+<rva>, the game goes on), and the standard containers check "
                         "their indices (a bad one stops the game at its site)")
    ap.add_argument("--compile-only", action="store_true", help="compile every unit, link nothing")
    ap.add_argument("--full", action="store_true", help="build everything again, also what has not changed")
    ap.add_argument("--checks", action="store_true",
                    help="run the source's rule checks first (game_switch, override_entry, mod_events, mod_kinds, "
                         "unit_roles, medium, adopt_facts, data_facts): minutes; for before a commit")
    ap.add_argument("--game", choices=["aoc", "ee"], default=ee.GAME,
                    help="aoc: Art of Conquest (the default); ee: Empire Earth (out: build/clang-ee)")
    ap.add_argument("--native-mod", metavar="FOLDER",
                    help="build the native module of the mod folder FOLDER (its mod.ini's Native) for this build's exe "
                         "(built before, with the same --game, --test-profile and --out), into <out>/mods/<its name>; "
                         "the game is not built")
    ap.add_argument("--native-program", metavar="NAME",
                    help="TEST ONLY, with --native-mod: the module imports from the program under the file name NAME "
                         "(the harness stages every test build's program as EE-AOC.exe)")
    a = ap.parse_args()
    ee.set_game(a.game)
    # the source's rules (each tool's own check): with --checks only. They read the whole source and take minutes,
    # and the exe does not come out otherwise for them: run them before a commit, not before every build
    if a.checks:
        for tool in (game_switch, override_entry, mod_events, mod_kinds, unit_roles, medium, adopt_facts, data_facts):
            t_start = time.time()
            tool.check_or_exit()
            print(f"check {tool.__name__}: {time.time() - t_start:.0f} s", flush=True)
    for tool in (CLANG, LLD_LINK):
        if not tool.exists():
            sys.exit(f"{tool} is missing: install LLVM (winget install LLVM.LLVM) or set EE_LLVM")
    if not (ee.wgpu_dir() / "lib" / "wgpu_native.lib").exists():
        sys.exit(f"{ee.wgpu_dir()} is missing: python -I tools/fetch_wgpu.py")
    if not (ee.sdl3_dir() / "lib" / "SDL3-static.lib").exists():   # the window layer: SDL3 from its pinned sources
        r = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "xbuild.py"), "sdl3", "--target",
                            "windows-x86_64", "-j", str(a.j)])
        if r.returncode or not (ee.sdl3_dir() / "lib" / "SDL3-static.lib").exists():
            sys.exit("SDL3 did not build: python -I tools/fetch_posix.py sdl3, then python -I tools/xbuild.py sdl3")
    kind = ("clang" if a.game == "aoc" else "clang-ee") + ("-test" if a.test_profile else "")
    out = pathlib.Path(a.out or ROOT / "build" / (kind + ("-nullsan" if a.sanitize_null else "")
                                                 + ("-boundsan" if a.sanitize_bounds else "")
                                                 + ("-asan" if a.sanitize_address else ""))).resolve()
    out.mkdir(parents=True, exist_ok=True)
    if a.native_mod:
        sys.exit(build_native_mod(out, a.native_mod, a.opt, a.native_program, jobs=a.j, full=a.full))
    overlays = TEST_PROFILES.get(a.test_profile)
    extra, extra_libs = (), []
    if a.sanitize_null or a.sanitize_bounds:
        checks = SANITIZE_CHECKS if a.sanitize_null else "array-bounds"
        extra = (f"-fsanitize={checks}", "-fsanitize-minimal-runtime", f"-fsanitize-recover={checks}")
        if a.sanitize_bounds:
            extra += ("-D_MSVC_STL_HARDENING=1",)
        ubsan = out / "ubsan_minimal.obj"
        r = subprocess.run([str(CLANG), "--target=x86_64-pc-windows-msvc", "/nologo", "/c", "/O1", "/Zl", "/GS-",
                            str(ROOT / "tools" / "harness" / "ubsan_minimal.c"), f"/Fo{ubsan}"],
                           capture_output=True, text=True)
        if r.returncode:
            sys.exit(f"ubsan_minimal.c: {r.stdout}{r.stderr}")
        extra_libs.append(str(ubsan))
    if a.sanitize_address:   # TEST ONLY: the runtime is a dll beside the exe; the thunk joins the static CRT to it
        rt = sorted((ee.LLVM.parent / "lib" / "clang").glob("*/lib/windows"))[-1]
        # (the globals are left alone: the linker folds equal string constants of different units into one, which
        # the checker takes for one global reaching into the next)
        extra += ("-fsanitize=address", "-Xclang", "-mllvm", "-Xclang", "-asan-globals=0")
        extra_libs += [str(rt / "clang_rt.asan_dynamic-x86_64.lib"),
                       "/wholearchive:" + str(rt / "clang_rt.asan_static_runtime_thunk-x86_64.lib")]
        (out / "exe").mkdir(parents=True, exist_ok=True)
        shutil.copy2(rt / "clang_rt.asan_dynamic-x86_64.dll", out / "exe")
    t0 = time.time()
    objs, objects_state = compile_all(units.TARGETS, out, a.opt, a.j, overlays, extra, a.full)
    # the Art of Conquest mod's native module, with Empire Earth's exe (not with a sanitizer's: the module has none)
    aoc_mod = a.game == "ee" and not (a.sanitize_null or a.sanitize_bounds or a.sanitize_address)
    if a.compile_only:
        if aoc_mod:
            compile_native_mod(out, ee.AOC_MOD_SRC, a.opt, a.j)
        return
    # the exe: linked again when a unit was compiled again or a library it links has changed
    step = time.time()
    exe_record = out / "exe" / "exe.sig"
    exe_from = digest(objects_state, extra_libs, files_state([x for x in static_libs() if os.path.isabs(x)]))
    exe_lib = out / "exe" / "lib"
    if not a.full and kept(exe_record, exe_from, out / "exe" / ee.exe_name(), exe_lib / "exports.def",
                           exe_lib / "overridable.json", exe_lib / "runtime_exports.txt"):
        print(f"exe: ok, unchanged, kept -> {out / 'exe' / ee.exe_name()}", flush=True)
        result = 0
    else:
        exe_record.unlink(missing_ok=True)
        result = link_exe(out, objs, extra_libs)
        if result == 0:
            exe_record.write_text(exe_from)
    print(f"exe: the step took {time.time() - step:.0f} s", flush=True)
    step = time.time()
    sys.path.insert(0, str(ROOT / "tools" / "harness"))   # the record layouts the harness reads offsets from
    import layout_gen
    layout_record = out / "layout.sig"
    layout_from = digest(shared_state(), overlays, extra,
                         files_state([ROOT / "src" / rel for _, rel in layout_gen.UNITS]))
    if not a.full and kept(layout_record, layout_from, out / "layout.json"):
        print(f"layout: unchanged, kept -> {out / 'layout.json'}", flush=True)
    else:
        layout_record.unlink(missing_ok=True)
        layout_gen.generate(out, overlays, extra)
        layout_record.write_text(layout_from)
    print(f"layout: the step took {time.time() - step:.0f} s", flush=True)
    if result == 0:
        # the game's own texts by key that the original's string table lacks (Mods/EEModStrings.cpp, EEModGameString):
        # its Strings folder beside <out>/mods (a play folder's data root holds both, beside the exe)
        shutil.copytree(ROOT / "src" / "Empire Earth" / "Language" / "Strings", out / "Strings", dirs_exist_ok=True)
        # and the game's own data files that the original's data lacks (the main menu's title picture): its Data
        # folder, whose files go into a play folder's Data
        shutil.copytree(ROOT / "src" / "Empire Earth" / "Data", out / "Data", dirs_exist_ok=True)
    if result == 0 and aoc_mod:
        step = time.time()
        build_native_mod(out, ee.AOC_MOD_SRC, a.opt, dst_name=AOC_MOD_NAME, jobs=a.j, full=a.full)
        print(f"native module: the step took {time.time() - step:.0f} s", flush=True)
    if a.game == "ee" and result == 0:
        # the mods the build makes for the exe from the installs (tools/data_mod.py): Art of Conquest's data, in
        # <out>/mods, beside its native module, when its install is there
        step = time.time()
        data_mod.build_step(out)
        print(f"data mod: the step took {time.time() - step:.0f} s", flush=True)
    print(f"built in {time.time() - t0:.0f} s -> {out}")
    sys.exit(result)


if __name__ == "__main__":
    main()
