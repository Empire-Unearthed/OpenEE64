"""Shared paths, module table, compiler flags and toolchain locations of the build (clang-cl + lld-link, MSVC STL)."""
import os
import pathlib
ROOT = pathlib.Path(__file__).resolve().parent.parent
LINK_DIR = ROOT / "link"
TOOLCHAIN = pathlib.Path(os.environ.get("EE_TOOLCHAIN", ROOT / "toolchain"))   # downloaded headers (DX7 SDK)
# Where units are staged to compile: inside the checkout's build folder, so that every checkout has its own. The
# original was built from C:\EEX, and its assertions name their files by that path; the compiler is told to write
# the staged path as that one (clang_build.py), so the game's strings are the original's wherever it is staged.
ORIG_SRC_ROOT = pathlib.Path(os.environ.get("EE_ORIG_SRC_ROOT", ROOT / "build" / "eex"))
ORIG_SRC_NAME = r"C:\EEX"   # the original's build tree, as __FILE__ gives it
MODULE_SRC = {
    "tcp": "Low-Level Engine/Network Engine/TCP Protocol",
    "mixer": "Low-Level Engine/Sound Engine/Mixer",
    "default": "Empire Earth/Random Map/Random Map Generators/Default",
    "lle": "Low-Level Engine",
    "dx7hrtnl": "Low-Level Engine/Graphics Engine/DX7 Display Plug-ins",
    "exe": "",
    "jpeg": "ThirdParty/libjpeg",
    "exeimg": "ThirdParty",
    "won": "Empire Earth/WONAPI",
}
EEX_INCLUDE_DIRS = ["Low-Level Engine/Thread System", "Low-Level Engine/Graphics Engine",
                    "Empire Earth/Database", "Empire Earth/AI Thread"]


def module_src(mod):
    return ROOT / "src" / MODULE_SRC.get(mod, mod)


# per-module flags (clang-cl syntax; the optimisation level comes from the build's --opt). Every module is linked
# into the one exe: the static runtime (-MT) and EE_STATIC (no dllexport/dllimport). The other defines select the
# header views the modules were reconstructed with (the engine's, the plug-ins', the game's).
MODULE_FLAGS = {
    "tcp": "-MT -GR -DEE_STATIC",
    "mixer": "-MT -GR -DEE_STATIC",
    "default": "-MT -GR -DEE_STATIC",
    "lle": "-MT -GR -DEE_STATIC -DLOWLEVELENGINE_EXPORTS -DDM_STATIC",
    "dx7hrtnl": "-MT -GR -DEE_STATIC -DLLE_CURRENT_HEADERS",
    "exe": "-MT -GR -DEE_STATIC -DLLE_CURRENT_HEADERS -DLLE_EXE_HEADERS",
    "jpeg": "-MT",
    "exeimg": "-MT",
    # the WON library (online lobby, routing, the lobby GUI toolkit): C++ exceptions on (it was built -GX)
    "won": "-MT -GR -EHsc -DEE_STATIC",
}
MODULE_FILES = {m: "EE-AOC.exe" for m in MODULE_FLAGS}
# the linked program's file name: the retail games' own (tools/game_switch.py: Art of Conquest's goes with it)
EXE_NAMES = {"aoc": "EE-AOC.exe", "ee": "Empire Earth.exe"}


def exe_name():
    return EXE_NAMES[GAME]

# ---- the two games (tools/game_switch.py) ----
# The code is Empire Earth's. The Art of Conquest build (the default; EE_GAME=ee, or build.py --game ee, builds Empire
# Earth) defines EE_AOC and adds the units below src/Art of Conquest: its version of every function that differs.
AOC_SRC = ROOT / "src" / "Art of Conquest"
# The strip of the switch (tools/game_switch.py strip) moves that folder to mods/, where it is the Art of Conquest
# mod's source (its native module, Mod/, and the tree of the texts the module carries); the tools find it there then
STRIPPED_AOC_SRC = ROOT / "mods" / "Art of Conquest"
if not AOC_SRC.is_dir() and STRIPPED_AOC_SRC.is_dir():
    AOC_SRC = STRIPPED_AOC_SRC
# Whether the switch is gone from this tree (the strip ran): its macros are no longer defined. A tool that reads a
# value of Art of Conquest's build from the source (an EE_AOC_VALUE's second value) reads the one value then, and
# Art of Conquest's from its own data or the record the tool keeps
STRIPPED = "EE_AOC_VALUE" not in (ROOT / "include" / "lle" / "LowLevelEngineCore.h").read_text(encoding="latin-1")
# The Art of Conquest mod's native module (its mod.ini, its units, the headers they share with Art of Conquest's
# build): tools/build.py builds it for Empire Earth's exe; Art of Conquest's build compiles of it only the units
# its unit list names, and finds its headers
AOC_MOD_SRC = AOC_SRC / "Mod"
GAME_MODULES = ["tcp", "mixer", "default", "lle", "dx7hrtnl", "exe", "won"]   # the modules of game code
_GAME_FLAGS = dict(MODULE_FLAGS)
GAME = None


def set_game(game):
    global GAME
    GAME = game
    for mod in GAME_MODULES:
        MODULE_FLAGS[mod] = _GAME_FLAGS[mod] + (" -DEE_AOC" if game == "aoc" else "")


set_game(os.environ.get("EE_GAME", "aoc"))


def aoc_base(path):
    """The folder below src/ that a unit below src/Art of Conquest stands for (None for any other path)."""
    path = pathlib.Path(path).resolve()
    return ROOT / "src" / path.relative_to(AOC_SRC).parent if path.is_relative_to(AOC_SRC) else None


def aoc_units(mod):
    """Art of Conquest's units of a module that no unit list names: src/Art of Conquest/<a path below src>, in the
    module whose source folder that path is in. (A unit list names a unit of Art of Conquest's that has its place in
    the link order: a whole unit only that game has.) The mod's native module (AOC_MOD_SRC) is none of them."""
    def owner(rel):
        return max((m for m in GAME_MODULES if rel.startswith(MODULE_SRC[m])), key=lambda m: len(MODULE_SRC[m]))
    if GAME != "aoc":
        return []
    listed = {p for m in GAME_MODULES for _, _, p in module_units(m) if p.is_relative_to(AOC_SRC)}
    return [p for p in sorted(AOC_SRC.rglob("*.cpp"))
            if not p.is_relative_to(AOC_MOD_SRC) and owner(p.relative_to(AOC_SRC).as_posix()) == mod
            and p not in listed]

# ---- toolchain (LLVM, the MSVC STL and the Windows SDK of VS 2022 Build Tools; env overrides) ----
LLVM = pathlib.Path(os.environ.get("EE_LLVM", r"C:\Program Files\LLVM\bin"))
CLANG = LLVM / "clang-cl.exe"
LLD_LINK = LLVM / "lld-link.exe"
LLVM_LIB = LLVM / "llvm-lib.exe"
LLVM_NM = LLVM / "llvm-nm.exe"
# A program put in front of each plain unit compile (CI: "ccache", .github/workflows/ci.yml); none by default.
# A unit that compiles in two steps through its IR (an EE_OVERRIDABLE mark) is compiled without it.
COMPILER_LAUNCHER = os.environ.get("EE_COMPILER_LAUNCHER", "").split()


def _newest(d):
    subs = [p for p in pathlib.Path(d).iterdir() if p.is_dir()] if pathlib.Path(d).exists() else []
    if not subs:
        raise SystemExit(f"nothing in {d}: install VS 2022 Build Tools with the C++ workload (see README)")
    return max(subs, key=lambda p: [int(x) if x.isdigit() else 0 for x in p.name.split(".")])


_VS = None


def _vs_install():
    """The newest Visual Studio installation with the x86/x64 C++ tools (vswhere; any edition: Build Tools here,
    Enterprise on CI runners)."""
    global _VS
    if _VS is None:
        import subprocess
        vswhere = pathlib.Path(r"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe")
        path = ""
        if vswhere.exists():
            path = subprocess.run([str(vswhere), "-latest", "-products", "*", "-requires",
                                   "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
                                  capture_output=True, text=True).stdout.strip()
        if not path:
            raise SystemExit("no Visual Studio with the C++ x86/x64 tools: install VS 2022 Build Tools with the C++ "
                             "workload (README), or set EE_MSVC_DIR")
        _VS = pathlib.Path(path.splitlines()[0])
    return _VS


def modern_dirs():
    """(MSVC tools dir, Windows SDK include dir, Windows SDK lib dir, Windows SDK bin dir)."""
    msvc = os.environ.get("EE_MSVC_DIR")
    if not msvc:
        msvc = _newest(_vs_install() / "VC" / "Tools" / "MSVC")
    msvc = pathlib.Path(msvc)
    kits = pathlib.Path(os.environ.get("EE_WINSDK_ROOT", r"C:\Program Files (x86)\Windows Kits\10"))
    sdk_inc = pathlib.Path(os.environ.get("EE_WINSDK_DIR") or _newest(kits / "Include"))
    return msvc, sdk_inc, kits / "Lib" / sdk_inc.name, kits / "bin" / sdk_inc.name


# the one target of the build: x86_64 (the MSVC and Windows SDK library directories are named "x64")
ARCH = "x64"


def wgpu_dir():
    """wgpu-native x86_64 (tools/fetch_wgpu.py): toolchain/wgpu/x86_64."""
    return TOOLCHAIN / "wgpu" / "x86_64"


def sdl3_dir():
    """SDL3 3.4.18, static, for windows-x86_64 (built from the pinned sources by tools/xbuild.py sdl3; EE_SDL3
    overrides): <dir>/include, <dir>/lib/SDL3-static.lib."""
    return pathlib.Path(os.environ.get("EE_SDL3", ROOT / "build" / "xbuild" / "windows-x86_64" / "sdl3"))


def lib_paths():
    """The /LIBPATH: arguments for the x64 MSVC runtime and Windows SDK libraries."""
    msvc, _, sdk_lib, _ = modern_dirs()
    return [f"/LIBPATH:{msvc / 'lib' / ARCH}", f"/LIBPATH:{sdk_lib / 'ucrt' / ARCH}",
            f"/LIBPATH:{sdk_lib / 'um' / ARCH}"]


# the static runtime: MSVC CRT + vcruntime + UCRT + the MSVC STL (+ kernel32, which their startup code imports)
RUNTIME_LIBS = ["libcmt.lib", "libvcruntime.lib", "libucrt.lib", "libcpmt.lib", "oldnames.lib", "kernel32.lib"]


def module_filename(mod):
    if mod not in MODULE_FILES:
        raise SystemExit(f"unknown module {mod!r}; known: {', '.join(MODULE_FILES)}")
    return MODULE_FILES[mod]


def module_units(mod):
    uf = LINK_DIR / mod / "units.txt"
    if not uf.exists():
        return [(None, None, p) for p in sorted(module_src(mod).glob("*.cpp"))]
    units = []
    for line in open(uf):
        line = line.split("#", 1)[0].strip()
        if line:
            lo, hi, name = line.split(None, 2)
            if name.startswith("Art of Conquest/"):   # a whole unit only Art of Conquest has, at its place in the order
                if GAME == "aoc":
                    units.append((int(lo, 16), int(hi, 16), ROOT / "src" / name.strip()))
                continue
            units.append((int(lo, 16), int(hi, 16), module_src(mod) / name.strip()))
    return units
