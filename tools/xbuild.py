"""Cross-platform builds: the platform layer's tests, the portable test programs and the Linux/macOS compile census.

  python -I tools/xbuild.py test     [--target T] [--no-run] [--no-network]     platform layer tests (tests/platform)
  python -I tools/xbuild.py synctest [--target T] [--no-run] [--fuzz SECONDS]   mods' synced files, join package
  python -I tools/xbuild.py editortest [--target T] [--no-run]                  the scenario editor's band of the
                                                                                mods' rows (tests/editor)
  python -I tools/xbuild.py fonttest [--target T] [--no-run]                    text rasteriser test (PlatFont)
  python -I tools/xbuild.py tcptest  [--target T] [--no-run]                    TCP/IP plug-in loopback (tools/tcp_test)
  python -I tools/xbuild.py wontest  [--target T] [--no-run]                    WON wire format and sockets (tests/won)
  python -I tools/xbuild.py sdl3     [--target T]                               SDL3 as a static library (CMake)
  python -I tools/xbuild.py sdltest  [--target T] [--no-run] [--frames N]       SDL3 window + wgpu surface test
  python -I tools/xbuild.py census   [--target T] [--dialect ms|gnu] [-j N] [--only TEXT] [module ...]
  python -I tools/xbuild.py game     [--target T] [-j N] [--debug] [--incremental] [--smoke] [--sanitize address|undefined]
                                     [--game aoc|ee]                            the game (POSIX targets): ee-aoc, or
                                                                                empire-earth with --game ee
  python -I tools/xbuild.py icon                                                macOS: the layered icon -> Assets.car
  python -I tools/xbuild.py targets                                             what each target needs, and if it is here

Targets (--target, default: the host):
  windows-x86_64   clang-cl, the MSVC runtime and the Windows SDK (VS 2022 Build Tools; tools/ee.py), src/Platform/Win32
  linux-x86_64     clang --target=x86_64-linux-gnu: native on Linux, else against the Debian sysroot that
                   tools/fetch_posix.py fetches (cross-compiles and links here; runs only on Linux); src/Platform/Posix
  macos-arm64      clang -arch arm64 / x86_64 with the Xcode SDK: native on macOS only (the SDK may not be copied to
  macos-x86_64     another system: see docs/PORT_LEARNINGS.md "Linux and macOS"); src/Platform/Posix

The census compiles every unit of the game (tools/units.py, the same list as the Windows build) for a POSIX target
with -fsyntax-only and include/compat/ in front (the Windows-only headers: <windows.h> -> platform/wintypes.h, types
and macros only, and the MSVC runtime headers on the platform layer). It writes <out>/census.tsv (unit, result,
first error) and <out>/census_errors.tsv (every error), ranks the blockers (missing names by the units they stop,
error classes) and prints the units that compile. --dialect ms keeps the Microsoft language extensions the Windows
build uses (-fms-extensions -fms-compatibility -fdelayed-template-parsing); gnu drops them.

Outputs go to build/xbuild/<target>/ (env EE_XBUILD_OUT overrides). Nothing here touches tools/build.py's outputs.
"""
import argparse
import concurrent.futures
import hashlib
import json
import os
import pathlib
import platform
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import ee  # noqa: E402  (paths and the Windows toolchain)

ROOT = ee.ROOT
TC = ee.TOOLCHAIN
OUT = pathlib.Path(os.environ.get("EE_XBUILD_OUT", ROOT / "build" / "xbuild"))
IS_WINDOWS = sys.platform == "win32"
IS_LINUX = sys.platform.startswith("linux")
IS_MACOS = sys.platform == "darwin"

PLATFORM_HEADERS = ROOT / "include"
POSIX_IMPL = ["PlatTime.cpp", "PlatThread.cpp", "PlatFile.cpp", "PlatPath.cpp",
              "PlatString.cpp", "PlatSocket.cpp", "PlatMessage.cpp", "PlatLibrary.cpp"]
WIN32_IMPL = ["PlatTime.cpp", "PlatThread.cpp", "PlatFile.cpp", "PlatPath.cpp",
              "PlatString.cpp", "PlatSocket.cpp", "PlatMessage.cpp", "PlatLibrary.cpp"]
COMMON_IMPL = ["PlatFont.cpp", "PlatConfig.cpp"]   # src/Platform/Common: the same code on every system
WIN32_SYSLIBS = ["kernel32.lib", "user32.lib", "advapi32.lib", "ole32.lib", "winmm.lib", "ws2_32.lib",
                 "iphlpapi.lib", "shell32.lib", "gdi32.lib", "imm32.lib", "version.lib", "setupapi.lib",
                 "oleaut32.lib", "uuid.lib", "cfgmgr32.lib", "propsys.lib", "d3d12.lib", "dxgi.lib",
                 "d3dcompiler.lib", "opengl32.lib", "ntdll.lib", "bcrypt.lib", "userenv.lib", "dwmapi.lib",
                 "runtimeobject.lib", "synchronization.lib", "ws2_32.lib"]

# ---- targets


class Target:
    def __init__(self, name):
        self.name = name
        self.os = name.split("-")[0]
        self.arch = name.split("-")[1]
        self.out = OUT / name

    @property
    def posix(self):
        return self.os in ("linux", "macos", "android")

    @property
    def exe_suffix(self):
        return ".exe" if self.os == "windows" else ""

    def native(self):
        """True when this machine runs the target's programs."""
        host = host_target_name()
        if host == self.name:
            return True
        return IS_MACOS and self.os == "macos" and self.arch == "x86_64" and platform.machine() == "arm64" \
            and shutil.which("arch") is not None and os.environ.get("EE_XBUILD_ROSETTA") == "1"

    # --- the compiler
    def sysroot(self):
        if self.os == "linux" and not IS_LINUX:
            root = TC / "sysroot" / "debian_bullseye_amd64"
            if not root.exists():
                sys.exit(f"{root} is missing: python -I tools/fetch_posix.py sysroot")
            return root
        return None

    def clang(self, cxx=True):
        if self.os == "windows":
            return str(ee.CLANG)
        if self.os == "android":
            return str(NDK / "bin" / (("clang++" if cxx else "clang") + HOST_EXE))
        env = os.environ.get("CXX" if cxx else "CC")
        if env:
            return env
        if IS_WINDOWS:
            return str(ee.LLVM / ("clang++.exe" if cxx else "clang.exe"))
        return "clang++" if cxx else "clang"

    def base_flags(self):
        """Target flags for a POSIX compile (no language or warning flags)."""
        if self.os == "linux":
            f = ["--target=x86_64-linux-gnu"]
            root = self.sysroot()
            if root:
                f += [f"--sysroot={root}"]
            return f
        if self.os == "android":
            # -fsigned-char: AArch64 Linux/Android make a plain char unsigned; x86-64 and Apple arm64 make it signed,
            # and the simulation must read its bytes as they do (lockstep with the other builds)
            return [f"--target=aarch64-linux-android{ANDROID_API}", f"--sysroot={NDK / 'sysroot'}", "-fPIC",
                    "-fsigned-char"]
        if self.os == "macos":
            arch = "arm64" if self.arch == "arm64" else "x86_64"
            f = ["-arch", arch, "-mmacosx-version-min=" + ("11.0" if arch == "arm64" else "10.15")]
            if IS_MACOS:
                sdk = subprocess.run(["xcrun", "--show-sdk-path"], capture_output=True, text=True).stdout.strip()
                if sdk:
                    f += ["-isysroot", sdk]
            else:
                f = [f"--target={'arm64' if arch == 'arm64' else 'x86_64'}-apple-macos11"]
            return f
        raise SystemExit(f"{self.name}: not a POSIX target")

    def link_flags(self):
        if self.os == "linux":
            f = self.base_flags()
            if not IS_LINUX:
                f += ["-fuse-ld=lld"]
            return f + ["-pthread"]
        return self.base_flags()

    def can_build(self):
        """'' when this machine can build for the target, else why not."""
        if self.os == "windows":
            return "" if IS_WINDOWS else "Windows builds run on Windows only"
        if self.os == "android":
            return "" if (NDK / "bin" / ("clang" + HOST_EXE)).exists() else f"no NDK at {NDK}"
        if self.os == "macos" and not IS_MACOS:
            return "macOS builds need the Xcode SDK: they run on macOS (CI: macos-latest)"
        if self.os == "linux" and not IS_LINUX and not (TC / "sysroot" / "debian_bullseye_amd64").exists():
            return "no Linux sysroot: python -I tools/fetch_posix.py sysroot"
        return ""


def host_target_name():
    m = platform.machine().lower()
    arch = "arm64" if m in ("arm64", "aarch64") else "x86_64"
    if IS_WINDOWS:
        return "windows-x86_64"
    if IS_MACOS:
        return f"macos-{arch}"
    return f"linux-{arch}"


TARGETS = ["windows-x86_64", "linux-x86_64", "macos-arm64", "macos-x86_64", "android-arm64"]
# the NDK's tools for this machine (docs/ANDROID.md, "Building")
HOST_EXE = ".exe" if IS_WINDOWS else ""
NDK = TC / "android-ndk-r27c" / "toolchains" / "llvm" / "prebuilt" / (
    "windows-x86_64" if IS_WINDOWS else "darwin-x86_64" if IS_MACOS else "linux-x86_64")
ANDROID_API = 26


def run(cmd, env=None, cwd=None, quiet=False):
    if not quiet:
        print("  " + " ".join(str(c) for c in cmd[:6]) + (" ..." if len(cmd) > 6 else ""), flush=True)
    r = subprocess.run([str(c) for c in cmd], env=env, cwd=cwd, capture_output=True, text=True,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if r.returncode:
        sys.stdout.write(r.stdout + r.stderr)
        sys.exit(f"failed ({r.returncode}): {cmd[0]}")
    return r


def windows_env():
    """INCLUDE / LIB for clang-cl and lld-link (x64): the MSVC runtime and the Windows SDK."""
    msvc, sdk, sdk_lib, _ = ee.modern_dirs()
    env = dict(os.environ)
    env["INCLUDE"] = os.pathsep.join([str(msvc / "include"), str(sdk / "ucrt"), str(sdk / "um"), str(sdk / "shared"),
                                      str(sdk / "winrt")])
    env["LIB"] = os.pathsep.join([str(msvc / "lib" / "x64"), str(sdk_lib / "ucrt" / "x64"),
                                  str(sdk_lib / "um" / "x64")])
    return env


WIN_CXX = ["--target=x86_64-pc-windows-msvc", "/nologo", "/std:c++17", "/EHsc", "/MT", "/O1", "/GS-", "/W3",
           "-Wno-deprecated-declarations"]
POSIX_CXX = ["-std=c++17", "-O1", "-g", "-Wall", "-Wno-unused-function"]


def build_program(target, name, sources, includes=(), defines=(), libs=(), extra_link=(), c_sources=()):
    """Compiles and links one test program -> its path."""
    out = target.out / name
    out.mkdir(parents=True, exist_ok=True)
    exe = out / (name + target.exe_suffix)
    objs = []
    if target.os == "windows":
        env = windows_env()
        for src in [*sources, *c_sources]:
            obj = out / (pathlib.Path(src).stem + ".obj")
            is_c = str(src).endswith(".c")
            flags = [f for f in WIN_CXX if not (is_c and f.startswith("/std"))]
            run([target.clang(), *flags, "/c", *[f"/I{i}" for i in includes], *[f"/D{d}" for d in defines],
                 f"/Fo{obj}", src], env=env)
            objs.append(obj)
        run([ee.LLD_LINK, "/nologo", f"/OUT:{exe}", "/SUBSYSTEM:CONSOLE", "/DEBUG", *objs, *libs,
             "libcmt.lib", "libvcruntime.lib", "libucrt.lib", "libcpmt.lib", "oldnames.lib", *WIN32_SYSLIBS,
             *extra_link], env=env)
        return exe
    base = target.base_flags()
    for src in [*sources, *c_sources]:
        obj = out / (pathlib.Path(src).stem + ".o")
        is_c = str(src).endswith(".c")
        flags = ["-std=c11", "-O1", "-g"] if is_c else POSIX_CXX
        run([target.clang(cxx=not is_c), *base, *flags, "-c", *[f"-I{i}" for i in includes],
             *[f"-D{d}" for d in defines], "-o", obj, src])
        objs.append(obj)
    run([target.clang(), *target.link_flags(), "-o", exe, *objs, *libs, *extra_link])
    return exe


def platform_sources(target):
    impl = ROOT / "src" / "Platform" / ("Win32" if target.os == "windows" else "Posix")
    names = WIN32_IMPL if target.os == "windows" else POSIX_IMPL
    return [impl / n for n in names] + [ROOT / "src" / "Platform" / "Common" / n for n in COMMON_IMPL]


def run_program(target, exe, args=(), env=None):
    if not target.native():
        print(f"{exe.name}: built for {target.name}; this machine cannot run it (not run)")
        return 0
    print(f"running {exe.name} {' '.join(args)}", flush=True)
    r = subprocess.run([str(exe), *args], env=env)
    print(f"{exe.name}: exit {r.returncode}")
    return r.returncode


# ---- test / fonttest


def cmd_test(a):
    t = Target(a.target)
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    srcs = [*platform_sources(t), ROOT / "tests" / "platform" / "plat_test.cpp"]
    # (macOS: PlatMessage's PlatSystemHardwareSerial reads the machine's serial number through IOKit)
    libs = [] if t.os == "windows" else (["-ldl"] if t.os == "linux" else
                                         ["-framework", "IOKit", "-framework", "CoreFoundation"])
    exe = build_program(t, "plat_test", srcs, includes=[PLATFORM_HEADERS, ROOT / "src" / "ThirdParty" / "stb",
                                                       codepage_tables(t)], libs=libs)
    print(f"built {exe}")
    if a.no_run:
        return 0
    return run_program(t, exe, ["--no-network"] if a.no_network else [])


def cmd_synctest(a):
    """The synced files' rules and stream (tests/mods/mod_sync_test.cpp: EEModSync.cpp and the platform layer) and the
    join package's wire and its two sides (tests/mods/mod_join_test.cpp: EEModJoinWire.cpp too); with --fuzz SECONDS
    also each reader under libFuzzer and AddressSanitizer for SECONDS (tests/mods/mod_sync_fuzz.cpp,
    tests/mods/mod_join_fuzz.cpp: Windows and Linux)."""
    t = Target(a.target)
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    mods = ROOT / "src" / "Empire Earth" / "Mods"
    tests = ROOT / "tests" / "mods"
    sync = [mods / "EEModSync.cpp"]
    join = [*sync, mods / "EEModJoinWire.cpp"]
    libs = [] if t.os == "windows" else (["-ldl"] if t.os == "linux" else
                                         ["-framework", "IOKit", "-framework", "CoreFoundation"])
    includes = [PLATFORM_HEADERS, ROOT / "include", ROOT / "src" / "ThirdParty" / "stb", codepage_tables(t)]
    exes = []
    for name, core in (("mod_sync_test", sync), ("mod_join_test", join)):
        exe = build_program(t, name, [*platform_sources(t), *core, tests / (name + ".cpp")], includes=includes,
                            libs=libs)
        print(f"built {exe}")
        exes.append(exe)
    if a.no_run:
        return 0
    for exe in exes:
        result = run_program(t, exe)
        if result:
            return result
    if not a.fuzz:
        return 0
    if t.os not in ("windows", "linux"):
        print("mod_sync_fuzz, mod_join_fuzz: Windows and Linux only (not built)")
        return 0
    for name, core in (("mod_sync_fuzz", sync), ("mod_join_fuzz", join)):
        result = synctest_fuzz(t, name, core, tests / (name + ".cpp"), includes, a.fuzz)
        if result:
            return result
    return 0


def cmd_editortest(a):
    """The scenario editor's band of the mods' rows above a tab's bottom panel (tests/editor/panel_band_test.cpp:
    EESEPanelBand.cpp alone, plain arithmetic)."""
    t = Target(a.target)
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    band = ROOT / "src" / "Empire Earth" / "Scenario Editor" / "EESEPanelBand.cpp"
    exe = build_program(t, "panel_band_test", [band, ROOT / "tests" / "editor" / "panel_band_test.cpp"],
                        includes=[ROOT / "include"])
    print(f"built {exe}")
    if a.no_run:
        return 0
    return run_program(t, exe)


def synctest_fuzz(t, name, core, harness, includes, seconds):
    """One reader under libFuzzer and AddressSanitizer, in a program of its own (libFuzzer brings its main,
    AddressSanitizer its own runtime): core, the units fuzzed, with harness; run for seconds -> its exit code."""
    out = t.out / name
    out.mkdir(parents=True, exist_ok=True)
    fuzz = out / (name + t.exe_suffix)
    fuzzed = [*core, harness]
    if t.os == "windows":
        objs = []
        for src in [*platform_sources(t), *fuzzed]:
            obj = out / (pathlib.Path(src).stem + ".obj")
            # (every unit with AddressSanitizer: its annotations of the standard containers must agree)
            # (and with the standard containers' annotations off, as libFuzzer's own library is built)
            flags = WIN_CXX + ["/Zi", "-fsanitize=address", "/D_DISABLE_STRING_ANNOTATION",
                               "/D_DISABLE_VECTOR_ANNOTATION"]
            if src in fuzzed:
                flags += ["-fsanitize=fuzzer"]
            run([t.clang(), *flags, "/c", *[f"/I{i}" for i in includes], f"/Fo{obj}", src], env=windows_env())
            objs.append(obj)
        # (clang-cl links: it knows which of its sanitizers' runtimes go with /MT)
        run([t.clang(), "--target=x86_64-pc-windows-msvc", "/nologo", "-fsanitize=fuzzer,address", "/MT", *objs,
             f"/Fe{fuzz}", "/link", "/SUBSYSTEM:CONSOLE", "/DEBUG", *WIN32_SYSLIBS], env=windows_env())
        rt = max((ee.LLVM.parent / "lib" / "clang").iterdir()) / "lib" / "windows"
        for dll in (rt / "clang_rt.asan_dynamic-x86_64.dll", ee.LLVM / "clang_rt.asan_dynamic-x86_64.dll"):
            if dll.exists():
                shutil.copy2(dll, out)
                break
    else:
        base = t.base_flags()
        objs = []
        for src in [*platform_sources(t), *fuzzed]:
            obj = out / (pathlib.Path(src).stem + ".o")
            flags = [*POSIX_CXX, *(["-fsanitize=fuzzer,address"] if src in fuzzed else ["-fsanitize=address"])]
            run([t.clang(), *base, *flags, "-c", *[f"-I{i}" for i in includes], "-o", obj, src])
            objs.append(obj)
        run([t.clang(), *t.link_flags(), "-fsanitize=fuzzer,address", "-o", fuzz, *objs, "-ldl", "-lpthread"])
    print(f"built {fuzz}")
    corpus = out / "corpus"
    corpus.mkdir(exist_ok=True)
    return run_program(t, fuzz, [f"-max_total_time={seconds}", "-max_len=4096", "-print_final_stats=1", str(corpus)])


def font_dir():
    d = TC / "fonts"
    if not (d / "LiberationSans-Regular.ttf").exists():
        sys.exit(f"{d} has no Liberation fonts: python -I tools/fetch_posix.py fonts")
    return d


def cmd_fonttest(a):
    t = Target(a.target)
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    srcs = [ROOT / "src" / "Platform" / "Common" / "PlatFont.cpp", ROOT / "tests" / "platform" / "font_test.cpp",
            *[s for s in platform_sources(t) if s.name == "PlatString.cpp"]]   # (the fonts read the code page)
    exe = build_program(t, "font_test", srcs, includes=[PLATFORM_HEADERS, ROOT / "src" / "ThirdParty" / "stb",
                                                       codepage_tables(t)])
    print(f"built {exe}")
    if a.no_run:
        return 0
    return run_program(t, exe, [str(font_dir())])


# ---- tcptest: the TCP/IP network plug-in over 127.0.0.1 (tools/tcp_test/tcp_test.cpp)

TCP_UNIT = ROOT / "src" / "Low-Level Engine" / "Network Engine" / "TCP Protocol" / "TCP Protocol.cpp"
# the engine units the plug-in links with (tcp_test.cpp stands in for the rest)
TCP_ENGINE_UNITS = [ROOT / "src" / "Low-Level Engine" / p for p in (
    "Utilities/UString.cpp", "Utilities/UWideString.cpp", "Network Engine/NEProtocolConfiguration.cpp",
    "Thread System/TSCriticalSection.cpp", "Thread System/TSEvent.cpp")]


def cmd_tcptest(a):
    t = Target(a.target)
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    out = t.out / "tcp_test"
    out.mkdir(parents=True, exist_ok=True)
    exe = out / ("tcp_test" + t.exe_suffix)
    game = [TCP_UNIT, *TCP_ENGINE_UNITS, ROOT / "tools" / "tcp_test" / "tcp_test.cpp"]
    # the game's include path and dialect (tools/clang_build.py; on POSIX the census's, include/compat/ first)
    inc = [ROOT / "include", TCP_UNIT.parent, *[ROOT / "src" / d for d in ee.EEX_INCLUDE_DIRS]]
    defs = ["EE_STATIC", "WIN32", "NDEBUG", "_WINDOWS"]
    # the engine units with the engine's module define (tools/ee.py MODULE_FLAGS "lle")
    unit_defs = lambda src: [*defs, *(["LOWLEVELENGINE_EXPORTS"] if src in TCP_ENGINE_UNITS else [])]
    objs = []
    if t.os == "windows":
        env = windows_env()
        game_flags = ["-fms-compatibility", "-fms-extensions", "-fms-compatibility-version=19.44", "/Zc:wchar_t",
                      "-fdelayed-template-parsing", "-fno-strict-aliasing", "-fwrapv", "/GR", "-Wno-everything"]
        for src in [*game, *platform_sources(t)]:
            obj = out / (pathlib.Path(src).stem.replace(" ", "_") + ".obj")
            flags = WIN_CXX + (game_flags if src in game else [f"/I{ROOT / 'src' / 'ThirdParty' / 'stb'}"])
            if src in TCP_ENGINE_UNITS:   # no exported inline members or vtables of the engine classes it does not link
                flags = flags + ["/Zc:dllexportInlines-"]
            run([t.clang(), *flags, "/c", *[f"/I{i}" for i in inc], *[f"/D{d}" for d in unit_defs(src)],
                 f"/Fo{obj}", src], env=env)
            objs.append(obj)
        run([ee.LLD_LINK, "/nologo", f"/OUT:{exe}", "/SUBSYSTEM:CONSOLE", "/DEBUG", *objs, "libcmt.lib",
             "libvcruntime.lib", "libucrt.lib", "libcpmt.lib", "oldnames.lib", *WIN32_SYSLIBS], env=env)
    else:
        base = t.base_flags()
        # the game's dialect, as the game's own build and wontest have it (macOS and Linux each need its additions)
        game_flags = [*game_dialect_flags(t, True), "-fno-strict-aliasing", "-fwrapv", "-w"]
        for src in [*game, *platform_sources(t)]:
            obj = out / (pathlib.Path(src).stem.replace(" ", "_") + ".o")
            if src in game:
                # -O0: with __OPTIMIZE__ glibc's inline string.h needs the GNU macros -fms-compatibility hides
                flags = ["-std=c++17", "-O0", "-g", *game_flags, f"-I{COMPAT}", *[f"-I{i}" for i in inc],
                         *[f"-D{d}" for d in unit_defs(src)]]
            else:
                flags = [*POSIX_CXX, f"-I{PLATFORM_HEADERS}", f"-I{ROOT / 'src' / 'ThirdParty' / 'stb'}",
                         f"-I{codepage_tables(t)}"]
            run([t.clang(), *base, *flags, "-c", "-o", obj, src])
            objs.append(obj)
        # (macOS: the platform layer's machine id reads the hardware serial, as plat_test links it)
        run([t.clang(), *t.link_flags(), "-o", exe, *objs,
             *(["-ldl"] if t.os == "linux" else ["-framework", "IOKit", "-framework", "CoreFoundation"])])
    print(f"built {exe}")
    if a.no_run:
        return 0
    return run_program(t, exe)


# ---- wontest: the WON library's wire format and socket layer (tests/won), built like the game's units

WON_SRC = ROOT / "src" / "Empire Earth" / "WONAPI"
# program -> the WON units it links besides its test source and the platform layer
WON_TESTS = {
    "won_wire_test": [WON_SRC / "WONCommon" / f for f in ("ReadBuffer.cpp", "WriteBuffer.cpp", "ByteBuffer.cpp")],
    "won_socket_test": [WON_SRC / "WONSocket" / f for f in ("AsyncSocket.cpp", "AsyncSocketDefaults.cpp",
                                                            "AsyncSocketInternet.cpp", "IPAddr.cpp", "NetStats.cpp")],
}


def build_won_test(t, name, units):
    """One tests/won program: its source and WON units in the game's dialect and include path (module won's defines),
    the platform layer as standard code -> the executable."""
    out = t.out / "won_test" / name
    out.mkdir(parents=True, exist_ok=True)
    exe = out / (name + t.exe_suffix)
    game = [ROOT / "tests" / "won" / f"{name}.cpp", *units]
    inc = [ROOT / "include", *[ROOT / "src" / d for d in ee.EEX_INCLUDE_DIRS]]
    defs = ["EE_STATIC", "WIN32", "NDEBUG", "_WINDOWS"]
    objs = []
    if t.os == "windows":
        env = windows_env()
        game_flags = ["-fms-compatibility", "-fms-extensions", "-fms-compatibility-version=19.44", "/Zc:wchar_t",
                      "-fdelayed-template-parsing", "-fno-strict-aliasing", "-fwrapv", "/GR", "/EHsc",
                      "-Wno-everything"]
        for src in [*game, *platform_sources(t)]:
            obj = out / (pathlib.Path(src).stem.replace(" ", "_") + ".obj")
            flags = WIN_CXX + (game_flags if src in game else [f"/I{ROOT / 'src' / 'ThirdParty' / 'stb'}"])
            run([t.clang(), *flags, "/c", *[f"/I{i}" for i in inc], *[f"/D{d}" for d in defs], f"/Fo{obj}", src],
                env=env)
            objs.append(obj)
        run([ee.LLD_LINK, "/nologo", f"/OUT:{exe}", "/SUBSYSTEM:CONSOLE", "/DEBUG", *objs, "libcmt.lib",
             "libvcruntime.lib", "libucrt.lib", "libcpmt.lib", "oldnames.lib", *WIN32_SYSLIBS], env=env)
    else:
        base = t.base_flags()
        for src in [*game, *platform_sources(t)]:
            obj = out / (pathlib.Path(src).stem.replace(" ", "_") + ".o")
            if src in game:
                # -O0: with __OPTIMIZE__ glibc's inline string.h needs the GNU macros -fms-compatibility hides
                flags = ["-std=c++17", "-O0", "-g", *game_dialect_flags(t, True), "-fno-strict-aliasing", "-fwrapv",
                         "-w", f"-I{COMPAT}", *[f"-I{i}" for i in inc], *[f"-D{d}" for d in defs]]
            else:
                flags = [*POSIX_CXX, f"-I{PLATFORM_HEADERS}", f"-I{ROOT / 'src' / 'ThirdParty' / 'stb'}",
                         f"-I{codepage_tables(t)}"]
            run([t.clang(), *base, *flags, "-c", "-o", obj, src])
            objs.append(obj)
        run([t.clang(), *t.link_flags(), "-o", exe, *objs,
             *(["-ldl", "-lpthread"] if t.os == "linux" else ["-framework", "IOKit", "-framework", "CoreFoundation"])])
    return exe


def cmd_wontest(a):
    t = Target(a.target)
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    result = 0
    for name, units in WON_TESTS.items():
        exe = build_won_test(t, name, units)
        print(f"built {exe}")
        if not a.no_run:
            result |= run_program(t, exe)
    return result


# ---- SDL3


SDL_VERSION = "3.4.18"


def sdl_source():
    d = TC / "src" / f"SDL3-{SDL_VERSION}"
    if not (d / "CMakeLists.txt").exists():
        sys.exit(f"{d} is missing: python -I tools/fetch_posix.py sdl3")
    return d


def sdl_prefix(t):
    return t.out / "sdl3"


def cmake_exe():
    for c in (os.environ.get("EE_CMAKE"), shutil.which("cmake"), r"C:\Program Files\CMake\bin\cmake.exe"):
        if c and pathlib.Path(c).exists():
            return c
    sys.exit("cmake not found (winget install Kitware.CMake; apt install cmake; brew install cmake)")


def ninja_exe():
    for c in (os.environ.get("EE_NINJA"), shutil.which("ninja"), str(TC / "pytools" / "bin" / "ninja.exe"),
              os.path.expandvars(r"%LOCALAPPDATA%\Microsoft\WinGet\Links\ninja.exe")):
        if c and pathlib.Path(c).exists():
            return c
    return None


# SDL subsystems the game uses: video (window, events, keyboard/mouse, clipboard, text input/IME), the message box.
# Audio stays on miniaudio, so SDL's audio, camera, haptic, joystick, sensor, HID and GPU are off; X11 and Wayland
# (Linux), Cocoa/Metal (macOS) and Win32 come with video.
SDL_OPTIONS = ["-DSDL_STATIC=ON", "-DSDL_SHARED=OFF", "-DSDL_TEST_LIBRARY=OFF", "-DSDL_TESTS=OFF",
               "-DSDL_EXAMPLES=OFF", "-DSDL_INSTALL=ON", "-DSDL_AUDIO=OFF", "-DSDL_CAMERA=OFF", "-DSDL_HAPTIC=OFF",
               "-DSDL_JOYSTICK=OFF", "-DSDL_SENSOR=OFF", "-DSDL_HIDAPI=OFF", "-DSDL_POWER=OFF", "-DSDL_GPU=OFF",
               "-DSDL_RENDER=OFF", "-DSDL_DIALOG=OFF", "-DSDL_TRAY=OFF", "-DCMAKE_BUILD_TYPE=Release",
               "-DSDL_DISABLE_INSTALL_DOCS=ON"]


def cmd_sdl3(a):
    t = Target(a.target)
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    src = sdl_source()
    build = t.out / "sdl3-build"
    prefix = sdl_prefix(t)
    cmake = cmake_exe()
    # CMake reads backslashes in -D values as escapes: forward slashes throughout
    gen = ["-G", "Ninja", f"-DCMAKE_MAKE_PROGRAM={pathlib.Path(ninja_exe()).as_posix()}"] if ninja_exe() else []
    if (build / "CMakeCache.txt").exists() and a.fresh:
        shutil.rmtree(build)
    args = [cmake, "-S", src, "-B", build, *gen, f"-DCMAKE_INSTALL_PREFIX={prefix.as_posix()}", *SDL_OPTIONS]
    env = dict(os.environ)
    if t.os == "windows":
        env = windows_env()
        args += [f"-DCMAKE_C_COMPILER={ee.CLANG.as_posix()}", f"-DCMAKE_CXX_COMPILER={ee.CLANG.as_posix()}",
                 f"-DCMAKE_LINKER={ee.LLD_LINK.as_posix()}", f"-DCMAKE_AR={ee.LLVM_LIB.as_posix()}",
                 "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded", "-DCMAKE_C_FLAGS=--target=x86_64-pc-windows-msvc",
                 "-DCMAKE_RC_COMPILER=" + (ee.LLVM / "llvm-rc.exe").as_posix(), "-DSDL_LIBC=ON"]
    elif t.os == "linux" and not IS_LINUX:
        tcf = build.parent / "linux-x86_64.toolchain.cmake"
        build.parent.mkdir(parents=True, exist_ok=True)
        root = t.sysroot().as_posix()
        llvm = ee.LLVM.as_posix()
        tcf.write_text(f"""set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_SYSROOT "{root}")
set(CMAKE_C_COMPILER "{llvm}/clang.exe")
set(CMAKE_CXX_COMPILER "{llvm}/clang++.exe")
set(CMAKE_C_COMPILER_TARGET x86_64-linux-gnu)
set(CMAKE_CXX_COMPILER_TARGET x86_64-linux-gnu)
set(CMAKE_AR "{llvm}/llvm-ar.exe")
set(CMAKE_RANLIB "{llvm}/llvm-ranlib.exe")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
""")
        # no pkg-config and no wayland-scanner on Windows: X11 only in a cross build (CI builds Wayland too)
        args += [f"-DCMAKE_TOOLCHAIN_FILE={tcf}", "-DSDL_WAYLAND=OFF", "-DSDL_X11=ON", "-DSDL_X11_SHARED=ON",
                 "-DSDL_PIPEWIRE=OFF", "-DSDL_PULSEAUDIO=OFF", "-DSDL_ALSA=OFF", "-DSDL_JACK=OFF",
                 "-DSDL_SNDIO=OFF", "-DSDL_DBUS=OFF", "-DSDL_IBUS=OFF", "-DSDL_LIBUDEV=OFF",
                 "-DSDL_KMSDRM=OFF", "-DSDL_OPENGL=ON", "-DSDL_VULKAN=ON"]
    elif t.os == "android":
        args += [f"-DCMAKE_TOOLCHAIN_FILE={(NDK.parents[3] / 'build' / 'cmake' / 'android.toolchain.cmake').as_posix()}",
                 "-DANDROID_ABI=arm64-v8a", f"-DANDROID_PLATFORM=android-{ANDROID_API}", "-DANDROID_STL=c++_static",
                 "-DSDL_OPENGLES=OFF", "-DSDL_VULKAN=ON"]   # (GX draws with wgpu on Vulkan; SDL has no use for EGL)
    elif t.os == "macos":
        args += [f"-DCMAKE_OSX_ARCHITECTURES={'arm64' if t.arch == 'arm64' else 'x86_64'}",
                 "-DCMAKE_OSX_DEPLOYMENT_TARGET=" + ("11.0" if t.arch == "arm64" else "10.15")]
    run(args, env=env)
    run([cmake, "--build", build, "--config", "Release", "-j", str(a.j)], env=env)
    run([cmake, "--install", build, "--config", "Release"], env=env)
    print(f"SDL3 {SDL_VERSION} (static) -> {prefix}")
    return 0


def sdl_libs(t):
    prefix = sdl_prefix(t)
    if t.os == "windows":
        lib = prefix / "lib" / "SDL3-static.lib"
        if not lib.exists():
            sys.exit(f"{lib} is missing: python -I tools/xbuild.py sdl3 --target {t.name}")
        return [lib]
    lib = prefix / "lib" / "libSDL3.a"
    if not lib.exists():
        lib64 = prefix / "lib64" / "libSDL3.a"
        if lib64.exists():
            lib = lib64
        else:
            sys.exit(f"{lib} is missing: python -I tools/xbuild.py sdl3 --target {t.name}")
    if t.os == "linux":
        return [lib, "-ldl", "-lm", "-lpthread", "-lrt"]
    if t.os == "android":
        # whole archive: SDL's JNI entry points (SDLActivity's native methods) are referenced only from Java
        return ["-Wl,--whole-archive", lib, "-Wl,--no-whole-archive", "-llog", "-landroid", "-ldl", "-lm"]
    return [lib, "-framework", "Cocoa", "-framework", "IOKit", "-framework", "CoreVideo", "-framework", "Metal",
            "-framework", "QuartzCore", "-framework", "Carbon", "-framework", "ForceFeedback",
            "-framework", "GameController", "-framework", "CoreHaptics", "-framework", "UniformTypeIdentifiers",
            "-framework", "AVFoundation", "-framework", "CoreMedia", "-framework", "CoreAudio",
            "-framework", "AudioToolbox", "-liconv"]


def wgpu_dir(t):
    name = {"windows-x86_64": "x86_64", "linux-x86_64": "linux-x86_64", "macos-arm64": "macos-aarch64",
            "macos-x86_64": "macos-x86_64", "android-arm64": "android-aarch64"}[t.name]
    d = TC / "wgpu" / name
    lib = d / "lib" / ("wgpu_native.lib" if t.os == "windows" else "libwgpu_native.a")
    if not lib.exists():
        sys.exit(f"{lib} is missing: python -I tools/" + ("fetch_wgpu.py" if t.os == "windows" else
                                                           "fetch_posix.py wgpu"))
    return d, lib


def cmd_sdltest(a):
    t = Target(a.target)
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    wgpu, wlib = wgpu_dir(t)
    # the window layer on SDL3 (src/Platform/SDL) with the platform layer it uses; on Windows the Win32 key-state
    # file (PlatInput.cpp) is the game's and stays out: the SDL file implements the same functions
    srcs = [ROOT / "tools" / "sdl_test" / "sdl_test.cpp", ROOT / "src" / "Platform" / "SDL" / "PlatWindow.cpp",
            ROOT / "src" / "Platform" / "SDL" / "PlatCursor.cpp",
            ROOT / "src" / "Platform" / "Common" / "PlatFont.cpp",
            ROOT / "src" / "Platform" / "Common" / "PlatSim.cpp",   # gPlatSimMode, PlatDebugGetHandler (PlatWindow uses them)
            *[s for s in platform_sources(t)
              if s.name in ("PlatMessage.cpp", "PlatThread.cpp", "PlatTime.cpp", "PlatString.cpp")]]
    libs = [*sdl_libs(t), wlib]
    if t.os == "linux":
        libs += ["-lm", "-ldl"]
    exe = build_program(t, "sdl_test", srcs,
                        includes=[sdl_prefix(t) / "include", wgpu / "include", PLATFORM_HEADERS,
                                  ROOT / "src" / "ThirdParty" / "stb", codepage_tables(t)],
                        libs=libs, defines=["SDL_MAIN_HANDLED"])
    print(f"built {exe}")
    if a.no_run:
        return 0
    args = ["--frames", str(a.frames)]
    if (TC / "fonts" / "LiberationSans-Regular.ttf").exists():
        args += ["--fonts", str(TC / "fonts")]
    return run_program(t, exe, args)


# ---- the compile census

COMPAT = ROOT / "include" / "compat"
DIAG = re.compile(r"^(.*?):(\d+):(\d+): (error|fatal error): (.*)$", re.M)
UNDECLARED = re.compile(r"use of undeclared identifier '([^']+)'|unknown type name '([^']+)'|"
                        r"no type named '([^']+)' in the global namespace|"
                        r"no member named '([^']+)' in the global namespace|"
                        r"'([^']+)' file not found|use of undeclared label '([^']+)'")


def classify(msg):
    """An error class with names masked (the census's ranking key)."""
    return re.sub(r"'[^']*'", "'X'", re.sub(r"\(aka '[^']*'\)", "", msg)).strip()


# what clang-cl's Microsoft mode lets through on Windows that a GNU target with the same dialect flags refuses (the
# Windows build compiles them): the address of a temporary (`&GE3DPoint(...)` arguments) and narrowing in braced
# initializers (Windows' long and unsigned long are both 32-bit; LP64's are not, the values are small)
MS_DIALECT_LENIENCE = ["-Wno-address-of-temporary", "-Wno-c++11-narrowing"]

# Linux: -fms-compatibility hides the __GCC_ATOMIC_* macros, which libstdc++'s <atomic> reads: atomic_flag's
# TEST_AND_SET value, and every type's lock-free level (2, always, on x86_64 and arm64)
LINUX_ATOMIC_MACROS = ["-D__GCC_ATOMIC_TEST_AND_SET_TRUEVAL=1"] + [
    f"-D__GCC_ATOMIC_{k}_LOCK_FREE=2"
    for k in ("BOOL", "CHAR", "CHAR8_T", "CHAR16_T", "CHAR32_T", "WCHAR_T", "SHORT", "INT", "LONG", "LLONG", "POINTER")]


def census_flags(t, dialect):
    f = [*t.base_flags(), "-fsyntax-only", "-ferror-limit=0", "-fno-color-diagnostics", "-w",
         "-fno-strict-aliasing", "-fwrapv", "-DNDEBUG"]
    if dialect == "ms":
        f += ["-fms-extensions", "-fms-compatibility", "-fdelayed-template-parsing",
              "-fms-compatibility-version=19.44", *MS_DIALECT_LENIENCE, *MACOS_GNUC(t)]
        if t.os == "linux":   # as the game build (game_dialect_flags)
            f += LINUX_ATOMIC_MACROS
    elif dialect == "msext":   # the extensions without -fms-compatibility (which retypes va_list on Darwin)
        f += ["-fms-extensions", "-fdelayed-template-parsing"]
    return f


def census_job(t, job, dialect, inc, logdir):
    mod, src, flags = job
    import verify   # unit_flags: the module flags plus a unit's // UNIT-FLAGS: defines
    defs = [x for x in verify.unit_flags(src, flags).split() if x.startswith(("-D", "/D"))]
    defs = ["-D" + d[2:] for d in defs]
    is_c = str(src).lower().endswith(".c")
    # the Microsoft dialect is the game's (C++ units); C code, the vendored libraries and the platform layer are
    # standard code (-fms-compatibility on a GNU target also hides __STDC__ and the __GCC_ATOMIC_* macros that zlib
    # and libstdc++'s <atomic> test)
    rel = pathlib.Path(src).resolve().relative_to(ROOT / "src").as_posix()
    if is_c or rel.startswith(("ThirdParty/", "Platform/")):
        dialect = "gnu"
    std = ["-x", "c", "-std=gnu11"] if is_c else ["-x", "c++", "-std=gnu++17" if dialect != "ms" else "-std=c++17"]
    own = []
    p = pathlib.Path(src).resolve()
    third = ROOT / "src" / "ThirdParty"
    if p.is_relative_to(third):
        lib = third / p.relative_to(third).parts[0]
        if (lib / "include_dirs.txt").exists():
            own = [str(lib / d.strip()) for d in (lib / "include_dirs.txt").read_text().splitlines() if d.strip()]
    if ee.aoc_base(p):   # an Art of Conquest unit includes the headers of the folder it stands for
        own.append(str(ee.aoc_base(p)))
    cmd = [t.clang(cxx=not is_c), *census_flags(t, dialect), *std, *defs, f"-I{p.parent}",
           *[f"-I{i}" for i in own], *[f"-I{i}" for i in inc], str(p)]
    r = subprocess.run(cmd, capture_output=True, text=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    log = (r.stdout + r.stderr)
    return job, r.returncode == 0, log


def cmd_census(a):
    t = Target(a.target)
    if not t.posix:
        sys.exit("the census is for a POSIX target (the Windows build is tools/build.py)")
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    import game_switch
    import mod_events
    import mod_kinds
    import unit_roles
    import medium
    import adopt_facts
    import data_facts
    import override_entry
    import units
    game_switch.check_or_exit()
    override_entry.check_or_exit(platform_sources(t))
    mod_events.check_or_exit()
    mod_kinds.check_or_exit()
    unit_roles.check_or_exit()
    medium.check_or_exit()
    adopt_facts.check_or_exit()
    data_facts.check_or_exit()
    mods = a.modules or units.MODULES
    jobs = [j for m in mods for j in units.jobs_for(m)] + units.lib_jobs(mods)
    jobs = [j for j in jobs if "Platform/Win32" not in units.rel_src(j[1]).as_posix()]
    if a.only:
        jobs = [j for j in jobs if a.only in str(j[1])]
    # the include path of the Windows build (verify.include_paths) minus the MSVC/SDK directories, with the compat
    # headers first; the platform layer's POSIX implementation replaces src/Platform/Win32 (compiled as units here)
    inc = [COMPAT, *([ee.AOC_SRC / "include", ee.AOC_MOD_SRC] if ee.GAME == "aoc" else []), ROOT / "include",
           ROOT / "src" / "ThirdParty" / "dmusic" / "include",
           ROOT / "src" / "ThirdParty" / "lua" / "src",   # (the mods' units: src/Empire Earth/Mods)
           ROOT / "src" / "ThirdParty" / "stb",
           *[ROOT / "src" / d for d in ee.EEX_INCLUDE_DIRS]]
    wgpu_plat = {"linux": "linux-x86_64", "android": "android-aarch64"}.get(t.os, "macos-aarch64")
    wgpu_inc = TC / "wgpu" / wgpu_plat / "include"
    if wgpu_inc.exists():
        inc.append(wgpu_inc)
    if (TC / "src" / f"SDL3-{SDL_VERSION}" / "include").exists():   # the window layer (src/Platform/SDL)
        inc.append(TC / "src" / f"SDL3-{SDL_VERSION}" / "include")
    if (TC / "fonts").exists():   # the built-in fonts for compilers without #embed
        inc.append(font_arrays(t))
    inc.append(general_midi_array(t))   # and the built-in general MIDI set
    inc.append(codepage_tables(t))   # and the code pages of the platform layer's text
    have = {pathlib.Path(j[1]).resolve() for j in jobs}
    for s in platform_sources(t):
        if pathlib.Path(s).resolve() not in have:
            jobs.append(("platform", s, ""))
    out = t.out / f"census-{a.dialect}"
    out.mkdir(parents=True, exist_ok=True)
    logdir = out / "log"
    if logdir.exists():
        shutil.rmtree(logdir)
    t0 = time.time()
    results = []
    with concurrent.futures.ThreadPoolExecutor(max(1, a.j)) as ex:
        for job, ok, log in ex.map(lambda j: census_job(t, j, a.dialect, inc, logdir), jobs):
            results.append((job, ok, log))
    rows, errs = [], []
    by_class, by_name, by_header, by_file = {}, {}, {}, {}
    mod_counts = {}
    lp64_only = 0   # units whose only errors are the record-size asserts (the LP64 work, docs/PORT.md)
    for job, ok, log in results:
        rel = units.rel_src(job[1]).as_posix()
        mc = mod_counts.setdefault(job[0], [0, 0])
        mc[0 if ok else 1] += 1
        diags = DIAG.findall(log)
        first = ""
        names, classes, files = set(), set(), set()
        for f, line, col, kind, msg in diags:
            fp = pathlib.Path(f)
            try:
                frel = fp.resolve().relative_to(ROOT).as_posix()
            except (ValueError, OSError):
                frel = f
            errs.append((rel, frel, line, msg))
            if not first:
                first = f"{pathlib.Path(frel).name}:{line}: {msg}"
            classes.add(classify(msg))
            files.add(frel)
            m = UNDECLARED.search(msg)
            if m:
                names.add(next(g for g in m.groups() if g))
            if kind == "fatal error" and "file not found" in msg:
                by_header[msg] = by_header.get(msg, 0) + 1
        for c in classes:
            by_class[c] = by_class.get(c, 0) + 1
        for n in names:
            by_name[n] = by_name.get(n, 0) + 1
        for fl in files:
            by_file[fl] = by_file.get(fl, 0) + 1
        if not ok and classes and all(c.startswith("static assertion failed") and "on-disk record" in c
                                      for c in classes):
            lp64_only += 1
        if not ok:
            (logdir / (rel.replace("/", "__") + ".log")).parent.mkdir(parents=True, exist_ok=True)
            (logdir / (rel.replace("/", "__") + ".log")).write_text(log, encoding="utf-8")
        rows.append((job[0], rel, "ok" if ok else "fail", str(len(diags)), first))
    rows.sort()
    (out / "census.tsv").write_text("".join("\t".join(r) + "\n" for r in rows), encoding="utf-8")
    (out / "census_errors.tsv").write_text("".join("\t".join(map(str, e)) + "\n" for e in sorted(set(errs))),
                                           encoding="utf-8")
    n_ok = sum(1 for r in rows if r[2] == "ok")
    print(f"\n{t.name} census ({a.dialect} dialect): {n_ok}/{len(rows)} units compile "
          f"({time.time() - t0:.0f} s) -> {out}")
    for m, (ok, bad) in sorted(mod_counts.items()):
        print(f"  {m:9} {ok:4} compile  {bad:4} fail")
    print(f"  {lp64_only} more fail only on the on-disk record size asserts (long is 64-bit: the LP64 work)")
    print("\nfiles the errors are in (units; first 25):")
    for fl, k in sorted(by_file.items(), key=lambda kv: -kv[1])[:25]:
        print(f"  {k:5}  {fl}")
    print("\nmissing names (units they stop; first 40):")
    for n, k in sorted(by_name.items(), key=lambda kv: -kv[1])[:40]:
        print(f"  {k:5}  {n}")
    print("\nerror classes (units; first 30):")
    for c, k in sorted(by_class.items(), key=lambda kv: -kv[1])[:30]:
        print(f"  {k:5}  {c[:150]}")
    if by_header:
        print("\nmissing headers:")
        for h, k in sorted(by_header.items(), key=lambda kv: -kv[1])[:20]:
            print(f"  {k:5}  {h}")
    summary = out / "summary.txt"
    with open(summary, "w", encoding="utf-8") as f:
        f.write(f"{t.name} {a.dialect}: {n_ok}/{len(rows)} units compile, {lp64_only} more fail only on the "
                f"record-size asserts\n")
        for m, (ok, bad) in sorted(mod_counts.items()):
            f.write(f"{m}\t{ok}\t{bad}\n")
        f.write("\n# files the errors are in\n")
        for fl, k in sorted(by_file.items(), key=lambda kv: -kv[1]):
            f.write(f"{k}\t{fl}\n")
        f.write("\n# missing names\n")
        for n, k in sorted(by_name.items(), key=lambda kv: -kv[1]):
            f.write(f"{k}\t{n}\n")
        f.write("\n# error classes\n")
        for c, k in sorted(by_class.items(), key=lambda kv: -kv[1]):
            f.write(f"{k}\t{c}\n")
    return 0


# ---- the game


# the game's names on a POSIX target, by game (tools/ee.py: EE_GAME; on Windows ee.exe_name()): the program, the
# macOS bundle's name and its identifier
GAME_NAMES = {"aoc": ("ee-aoc", "Empire Earth AoC", "net.empire-earth-next.aoc"),
              "ee": ("empire-earth", "Empire Earth", "net.empire-earth-next.ee")}


FONT_ARRAYS = [("kSansRegular", "LiberationSans-Regular.ttf"), ("kSansBold", "LiberationSans-Bold.ttf"),
               ("kSansItalic", "LiberationSans-Italic.ttf"), ("kSansBoldItalic", "LiberationSans-BoldItalic.ttf"),
               ("kSerifRegular", "LiberationSerif-Regular.ttf"), ("kSerifBold", "LiberationSerif-Bold.ttf"),
               ("kSerifItalic", "LiberationSerif-Italic.ttf"), ("kSerifBoldItalic", "LiberationSerif-BoldItalic.ttf"),
               ("kMonoRegular", "LiberationMono-Regular.ttf"), ("kMonoBold", "LiberationMono-Bold.ttf"),
               ("kMonoItalic", "LiberationMono-Italic.ttf"), ("kMonoBoldItalic", "LiberationMono-BoldItalic.ttf")]


def font_arrays(t):
    """<out>/gen/PlatFontDataArrays.h: the built-in fonts as C arrays, for compilers without #embed (clang < 19,
    Apple clang) -> the directory"""
    gen = t.out / "gen"
    header = gen / "PlatFontDataArrays.h"
    sources = [TC / "fonts" / f for _, f in FONT_ARRAYS]
    for s in sources:
        if not s.exists():
            sys.exit(f"{s} is missing: python -I tools/fetch_posix.py fonts")
    if header.exists() and all(header.stat().st_mtime > s.stat().st_mtime for s in sources):
        return gen
    gen.mkdir(parents=True, exist_ok=True)
    lines = ["/* GENERATED by tools/xbuild.py from toolchain/fonts (src/Platform/Common/PlatFontData.c) */"]
    for name, f in FONT_ARRAYS:
        data = (TC / "fonts" / f).read_bytes()
        lines.append(f"static const unsigned char {name}[] = {{")
        for k in range(0, len(data), 32):
            lines.append(",".join(str(b) for b in data[k:k + 32]) + ",")
        lines.append("};")
    header.write_text("\n".join(lines) + "\n")
    return gen


def codepage_tables(t):
    """<out>/gen/PlatCodePageTables.h: the game's code pages for the platform layer's text outside Windows
    (src/Platform/Posix/PlatString.cpp; tools/codepages.py) -> the directory"""
    gen = t.out / "gen"
    header = gen / "PlatCodePageTables.h"
    source = ROOT / "tools" / "codepages.py"
    if header.exists() and header.stat().st_mtime > source.stat().st_mtime:
        return gen
    gen.mkdir(parents=True, exist_ok=True)
    run([sys.executable, "-I", str(source), str(header)])
    return gen


def general_midi_array(t):
    """<out>/gen/SEGeneralMIDIArray.h: the built-in general MIDI set as a C array, for compilers without #embed (as
    font_arrays) -> the directory"""
    gen = t.out / "gen"
    header = gen / "SEGeneralMIDIArray.h"
    source = ROOT / "src" / "Low-Level Engine" / "Sound Engine" / "EE.sf2"
    if header.exists() and header.stat().st_mtime > source.stat().st_mtime:
        return gen
    gen.mkdir(parents=True, exist_ok=True)
    data = source.read_bytes()
    lines = ["/* GENERATED by tools/xbuild.py from EE.sf2 (src/Low-Level Engine/Sound Engine/SEGeneralMIDI.c) */",
             "static const unsigned char kGeneralMIDI[] = {"]
    for k in range(0, len(data), 32):
        lines.append(",".join(str(b) for b in data[k:k + 32]) + ",")
    lines.append("};")
    header.write_text("\n".join(lines) + "\n")
    return gen


def game_dialect_flags(t, cxx_game):
    """The game's C++ units keep the Microsoft dialect of the Windows build (with the lenience clang-cl's Microsoft
    mode has, MS_DIALECT_LENIENCE); C, the vendored libraries and the platform layer are standard code. Optimised
    builds undefine __OPTIMIZE__ for the headers only: glibc's optimised inline string functions need GNU mode
    (__asm__ labels, __extern_always_inline), which -fms-compatibility switches off; the code is optimised all the
    same."""
    if not cxx_game:
        return []
    # libstdc++ compares type_info inline only when the compiler says it supports weak symbols (__GXX_WEAK__, which
    # -fms-compatibility does not define); otherwise it calls an out-of-line operator== the library does not export
    f = ["-fms-extensions", "-fdelayed-template-parsing", *MS_DIALECT_LENIENCE, "-D__GXX_TYPEINFO_EQUALITY_INLINE=1",
         "-fms-compatibility", "-fms-compatibility-version=19.44", *MACOS_GNUC(t)]
    # the sized operator delete (void*, size_t), as the Windows build has it: clang before 19 leaves it out unless
    # told, and a unit that names it (EETestFixture.cpp) then does not compile
    f += ["-fsized-deallocation"]
    # Linux: -fms-compatibility also hides the __GCC_ATOMIC_* macros libstdc++'s <atomic> reads (LINUX_ATOMIC_MACROS)
    if t.os == "linux":
        f += LINUX_ATOMIC_MACROS
        # Linux: functions returning std::string mangle with libstdc++'s [abi:cxx11] tag or without it depending on
        # whether glibc's <string.h> came before <string> in the unit (in this dialect); units that include the
        # compat <windows.h> first get it first, units that start with <string> did not, and the two halves of a call
        # did not link (GUIStringData::GetString). Every game unit sees <string.h> first.
        f += ["-include", "string.h"]
        # Linux: clang makes a constructor's complete-object form (C1) a second name of its base form (C2) when the
        # two are one text, where macOS makes two functions. A mark then names C2 alone while callers name C1, and a
        # native module's build (tools/override_texts.py) took every such constructor for one it does not carry:
        # the Art of Conquest module left 172 of the game's marked functions out. Two functions, as on macOS.
        # (the compiler's own switch: its driver passes over -mno-constructor-aliases)
        f += ["-Xclang", "-mno-constructor-aliases"]
    return f


def MACOS_GNUC(t):
    """macOS: -fms-compatibility stops clang defining __GNUC__, and the SDK then types __darwin_va_list as void*
    against clang's __builtin_va_list (every unit failed on it): claim GCC 4.2.1 as clang normally does"""
    return ["-fgnuc-version=4.2.1"] if t.os == "macos" else []


def game_job_command(t, job, out, inc, opt):
    mod, src, flags = job
    import clang_build   # float_model: the game's float arithmetic, the same on every target
    import verify
    src = pathlib.Path(src).resolve()
    rel = src.relative_to(ROOT / "src").as_posix()
    is_c = src.suffix.lower() == ".c"
    plain = is_c or rel.startswith(("ThirdParty/", "Platform/"))
    defs = ["-D" + d[2:] for d in verify.unit_flags(src, flags).split() if d.startswith(("-D", "/D"))]
    own = []
    third = ROOT / "src" / "ThirdParty"
    if src.is_relative_to(third):
        lib = third / src.relative_to(third).parts[0]
        if (lib / "include_dirs.txt").exists():
            own = [str(lib / d.strip()) for d in (lib / "include_dirs.txt").read_text().splitlines() if d.strip()]
    if ee.aoc_base(src):   # an Art of Conquest unit includes the headers of the folder it stands for
        own.append(str(ee.aoc_base(src)))
    std = ["-x", "c", "-std=gnu11"] if is_c else ["-x", "c++", "-std=gnu++17" if plain else "-std=c++17"]
    obj = out / "obj" / (rel.replace("/", "__").replace(" ", "_") + ".o")
    # the float model types a float expression double (clang: -ffp-eval-method=double), and libstdc++'s C++17
    # special maths functions (<cmath> includes bits/specfun.h: hypergf, cyl_bessel_if ...) do not compile so: their
    # templates take one type for every argument, and an inline function of the header instantiates them in every
    # unit that includes <cmath>. The game calls none of them, so a unit with the float model takes <cmath>
    # without that header (its include guard, given as defined). libc++ has no such header: nothing there
    model = clang_build.float_model(src, clang_cl=False)
    if model and not is_c:
        model = [*model, "-D_GLIBCXX_BITS_SPECFUN_H=1"]
    cmd = [t.clang(cxx=not is_c), *t.base_flags(), "-c", *std, *opt, "-g", "-w", "-fno-strict-aliasing", "-fwrapv",
           *model,
           "-U__OPTIMIZE__", "-DNDEBUG", *game_dialect_flags(t, not plain), *defs,
           f"-I{src.parent}", *[f"-I{i}" for i in own], *[f"-I{i}" for i in inc], "-o", str(obj), str(src)]
    return obj, cmd


def depfile_files(path, src):
    """A compiler's dependency file (-MD -MF: "<object>: <file> <file> ...", a space or a # in a name behind a
    backslash, a line carried on by one) -> the files it names besides the unit itself, absolute and sorted; None
    when it is not there or one of its names is not a file (the unit is then compiled again next time)."""
    try:
        text = pathlib.Path(path).read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    text = text.replace("\\\r\n", " ").replace("\\\n", " ")
    at = text.find(": ")
    if at < 0:
        return None
    names, cur, i, body = [], "", 0, text[at + 2:]
    while i < len(body):
        c = body[i]
        if c == "\\" and i + 1 < len(body) and body[i + 1] in " #":
            cur += body[i + 1]
            i += 2
            continue
        if c == "$" and body[i + 1:i + 2] == "$":
            cur += "$"
            i += 2
            continue
        if c in " \t\r\n":
            if cur:
                names.append(cur)
            cur = ""
        else:
            cur += c
        i += 1
    if cur:
        names.append(cur)
    unit = os.path.abspath(str(src))
    found = sorted({os.path.abspath(n) for n in names} - {unit})
    return found if all(os.path.isfile(n) for n in found) else None


def marks_kept(job, cmd):
    """The mark lines of a unit's own text that the preprocessor keeps with the unit's switches, as
    tools/clang_build.py marks_kept -> (ok, the set of lines; or the log). It costs one more preprocess of every unit
    whose text holds a mark, kept or not (only build time)."""
    import override_entry
    at = cmd.index("-o")
    pre = [c for c in cmd[:at] if c != "-c"] + ["-E", cmd[-1]]
    r = subprocess.run([str(c) for c in pre], capture_output=True, encoding="latin-1",
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if r.returncode:
        return False, r.stdout[-4000:] + r.stderr
    return True, override_entry.marks_kept(r.stdout, job[1])


def compile_marked(job, obj, cmd, side, kept=None, depfile=None):
    """A unit that holds a mark (EE_OVERRIDABLE, tools/override_entry.py), as tools/clang_build.py compile_marked: its
    IR (<obj>.ll, the optimiser's passes off), the IR with the marked functions' entries (<obj>.entry.ll), and that
    IR compiled with the unit's own switches -> (ok, log); its marked functions into side. kept: the mark lines the
    preprocessor keeps (marks_kept)."""
    import override_entry
    ir, entry = obj.with_suffix(".ll"), obj.with_suffix(".entry.ll")
    at = cmd.index("-o")
    # (depfile: the files the unit includes, written by the step that reads them)
    first = [c for c in cmd[:at] if c != "-c"] + ["-S", "-emit-llvm", "-Xclang", "-disable-llvm-passes",
                                                  *(["-MD", "-MF", depfile] if depfile else []), "-o", ir, cmd[-1]]
    no_window = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    r = subprocess.run([str(c) for c in first], capture_output=True, text=True, creationflags=no_window)
    if r.returncode:
        return False, r.stdout + r.stderr
    rel = units_rel(job[1])
    try:
        text, entries = override_entry.rewrite(ir.read_text(encoding="latin-1"),
                                               pathlib.Path(job[1]).read_text(encoding="latin-1"), rel,
                                               job[1], kept)
    except ValueError as e:
        return False, f"{rel}: error: {e}"
    entry.write_text(text, encoding="latin-1")
    # (the same switches, the IR in place of the unit: "-x c++ -std=..." becomes "-x ir")
    x = cmd.index("-x")
    second = [*cmd[:x], "-x", "ir", *[c for c in cmd[x + 2:-1] if not str(c).startswith("-std=")], entry]
    r = subprocess.run([str(c) for c in second], capture_output=True, text=True, creationflags=no_window)
    if r.returncode == 0:
        # (each with its unit, below src/, as tools/clang_build.py writes it: a module's build finds the text of it
        # there, tools/override_texts.py)
        side.write_text(json.dumps([{**e, "unit": str(rel)} for e in entries], indent=1) + "\n")
    return r.returncode == 0, r.stdout + r.stderr


def units_rel(src):
    import units
    return str(units.rel_src(src))


def cmd_game(a):
    """Builds the game for a POSIX target: every unit of the Windows exe (tools/units.py) with the POSIX platform
    layer, SDL3 and wgpu-native, one link -> <out>/game/ee-aoc (macOS: also <out>/game/Empire Earth AoC.app); with --game ee,
    empire-earth and Empire Earth.app, and the Art of Conquest mod in <out>/game/mods/Art of Conquest when its install is there
    (tools/data_mod.py). --incremental: only what changed is built again."""
    ee.set_game(a.game)
    t = Target(a.target)
    if not t.posix:
        sys.exit("the game for Windows is tools/build.py")
    why = t.can_build()
    if why:
        sys.exit(f"{t.name}: {why}")
    import game_switch
    import mod_events
    import mod_kinds
    import unit_roles
    import medium
    import adopt_facts
    import data_facts
    import override_entry
    import units
    import build as records   # a step's record of what it was made from (tools/build.py: digest, files_state, kept)
    out = t.out / ("game" if not a.sanitize else f"game-{a.sanitize}")
    (out / "obj").mkdir(parents=True, exist_ok=True)
    # the source's rules: with --incremental not run again while the source, the headers and the tools are those
    # they last passed on (and the retail data is where it was: some of them read it when it is there)
    checks_record = out / "checks.sig"
    checks_from = records.digest(
        records.files_state(records.tree_files(ROOT / "src") + records.tree_files(ROOT / "include")
                            + records.tree_files(ROOT / "tools")),
        os.environ.get("EE_OPEN_DATA", ""), (ROOT / "build" / "open_data").exists(), t.name, ee.GAME)
    if a.incremental and records.kept(checks_record, checks_from):
        print("checks: the source is unchanged, not run again", flush=True)
    else:
        checks_record.unlink(missing_ok=True)
        game_switch.check_or_exit()
        override_entry.check_or_exit(platform_sources(t))
        mod_events.check_or_exit()
        mod_kinds.check_or_exit()
        unit_roles.check_or_exit()
        medium.check_or_exit()
        adopt_facts.check_or_exit()
        data_facts.check_or_exit()
        checks_record.write_text(checks_from)
    if not (sdl_prefix(t) / "include" / "SDL3" / "SDL.h").exists():
        cmd_sdl3(argparse.Namespace(target=t.name, j=a.j, fresh=False))
    wgpu, wlib = wgpu_dir(t)
    mods = units.TARGET_MODULES["exe"]
    jobs = [j for m in mods for j in units.jobs_for(m)] + units.lib_jobs(mods)
    jobs = [j for j in jobs if "Platform/Win32" not in units.rel_src(j[1]).as_posix()]
    if t.os == "android":   # (no system pointer: the platform's own cursor calls, src/Platform/Android/PlatAndroid.cpp)
        jobs = [j for j in jobs if not units.rel_src(j[1]).as_posix().endswith("Platform/SDL/PlatCursor.cpp")]
    have = {pathlib.Path(j[1]).resolve() for j in jobs}
    for s in platform_sources(t):
        if pathlib.Path(s).resolve() not in have:
            jobs.append(("platform", s, ""))
    if t.os == "android":   # SDL_main entry, data root and the JNI input bridge of the touch-controls overlay
        jobs.append(("platform", ROOT / "src" / "Platform" / "Android" / "PlatAndroid.cpp", ""))
    # the image libraries' libjpeg is the engine's (as build.py links it); the image units go into an archive
    jobs = [j for j in jobs if not (j[0] == "exeimg" and units.rel_src(j[1]).parts[1] == "libjpeg")]
    inc = [COMPAT, *([ee.AOC_SRC / "include", ee.AOC_MOD_SRC] if ee.GAME == "aoc" else []), ROOT / "include",
           ROOT / "src" / "ThirdParty" / "dmusic" / "include",
           ROOT / "src" / "ThirdParty" / "lua" / "src",   # (the mods' units: src/Empire Earth/Mods)
           ROOT / "src" / "ThirdParty" / "stb", *[ROOT / "src" / d for d in ee.EEX_INCLUDE_DIRS],
           wgpu / "include", sdl_prefix(t) / "include", font_arrays(t), general_midi_array(t), codepage_tables(t)]
    opt = ["-O1"] if not a.debug else ["-O0"]
    san = [f"-fsanitize={a.sanitize}", "-fno-omit-frame-pointer"] if a.sanitize else []
    opt += san
    t0 = time.time()
    commands = [(j,) + game_job_command(t, j, out, inc, opt) for j in jobs]
    # --incremental, as tools/build.py: a unit's record (<its object>.sig) is its command, its text, the files it
    # included when it was last compiled (<its object>.deps, from the compiler's dependency file: the system's
    # headers too) and what every unit holds: the tools, the compiler and the names (not the contents) of every
    # file of include/ and src/ that is not itself a unit. So a change of one .cpp compiles one unit, a change of a
    # header the units that include it, and a header added, removed or renamed every unit (it can change which
    # file an #include finds in a unit that never named it)
    own = {pathlib.Path(j[1]).resolve() for j in jobs
           if not pathlib.Path(j[1]).resolve().is_relative_to(ROOT / "src" / "ThirdParty")}
    data = (ROOT / "src" / "Empire Earth" / "Data").resolve()
    compiler = subprocess.run([t.clang(), "--version"], capture_output=True, text=True).stdout
    outside = [pathlib.Path(i).resolve() for i in inc]
    outside = [i for i in outside if not i.is_relative_to(ROOT / "src") and not i.is_relative_to(ROOT / "include")]
    non_units = [f for f in records.tree_files(ROOT / "include") + records.tree_files(ROOT / "src")
                 if f.resolve() not in own and not f.resolve().is_relative_to(data)]
    names = sorted(str(f.relative_to(ROOT)) for f in non_units) + sorted(
        str(f) for i in outside for f in records.tree_files(i))
    base = records.digest(names, records.files_state(records.tree_files(ROOT / "tools")), compiler, t.name,
                          ee.GAME) if a.incremental else ""
    # (the native module's record keeps the contents of every header: its build reads the tree's texts by its own
    # rules, not by one compiler's list)
    shared = records.digest(base, records.files_state(non_units),
                            *[records.files_state(records.tree_files(i)) for i in outside]) if a.incremental else ""

    def compile_one(item):
        job, obj, cmd = item
        record = pathlib.Path(str(obj) + ".sig")
        listed = pathlib.Path(str(obj) + ".deps")
        depfile = str(obj) + ".d"
        text = hashlib.sha256(pathlib.Path(job[1]).read_bytes()).hexdigest() if a.incremental else ""

        def made_from():
            included = records.included_state(obj)
            return None if included is None else records.digest([str(c) for c in cmd], text, base, included)
        if a.incremental:
            was = made_from()
            if was is not None and records.kept(record, was, obj):
                return job, obj, True, "", False
        record.unlink(missing_ok=True)
        listed.unlink(missing_ok=True)
        side = pathlib.Path(str(obj) + ".overridable.json")
        side.unlink(missing_ok=True)

        def done(ok, log):
            # (the files this compile included; without their list the unit has no record and compiles next time)
            deps = depfile_files(depfile, job[1]) if ok else None
            if deps is not None:
                listed.write_text(json.dumps(deps, indent=0) + "\n")
                if a.incremental:
                    record.write_text(made_from())
            return job, obj, ok, log, True
        if "c++" in cmd and override_entry.unit_is_marked(job[1]):
            ok, kept = marks_kept(job, cmd)
            if not ok:
                return done(False, kept)
            if kept:
                return done(*compile_marked(job, obj, cmd, side, kept, depfile))
        at = cmd.index("-o")
        r = subprocess.run([*ee.COMPILER_LAUNCHER, *(str(c) for c in cmd[:at]), "-MD", "-MF", depfile,
                            *(str(c) for c in cmd[at:])], capture_output=True, text=True,
                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        return done(r.returncode == 0, r.stdout + r.stderr)
    failed, objs, compiled = [], [], 0
    with concurrent.futures.ThreadPoolExecutor(max(1, a.j)) as ex:
        for job, obj, ok, log, ran in ex.map(compile_one, commands):
            compiled += ran
            if ok:
                objs.append((job, obj))
            else:
                failed.append(job)
                print(f"FAILED {units.rel_src(job[1])}\n{log[-1500:]}", flush=True)
    print(f"{compiled - len(failed)}/{len(commands)} units compiled ({len(commands) - compiled} unchanged) in "
          f"{time.time() - t0:.0f} s -> {out / 'obj'}", flush=True)
    if failed:
        return 1
    # link order as build.py's: the engine and the plug-ins (and their libraries) first, then the game, then the
    # image libraries as an archive
    first = [o for j, o in objs if j[0] not in ("exe", "exeimg")]
    game = [o for j, o in objs if j[0] == "exe"]
    img = [o for j, o in objs if j[0] == "exeimg"]
    archive = out / "libexeimg.a"
    archive.unlink(missing_ok=True)
    ar = str(ee.LLVM / "llvm-ar.exe") if IS_WINDOWS else (shutil.which("llvm-ar") or "ar")
    run([ar, "rcs", archive, *img])
    game_name, app_name, app_id = GAME_NAMES[ee.GAME]
    exe = out / game_name
    rsp = out / "link.rsp"
    # the table of the marked functions' slots (tools/override_entry.py; Itanium's names, Mach-O's with their
    # underscore); every F$base is exported with the rest (-rdynamic)
    marked = override_entry.read_unit_lists([*first, *game])
    (out / "overridable.json").write_text(json.dumps(marked, indent=1) + "\n")
    table_src = out / "EEModOverridables.c"
    table_src.write_text(override_entry.table_source(marked, darwin=t.os == "macos"))
    table_obj = out / "EEModOverridables.o"
    run([t.clang(cxx=False), *t.base_flags(), "-c", "-o", table_obj, table_src])
    rsp.write_text("".join(f'"{pathlib.Path(o).as_posix()}"\n' for o in [*first, *game, table_obj]))
    libs = [archive, *sdl_libs(t), wlib]
    if t.os == "linux":
        # (-rdynamic: the program's own names are there for a native mod to bind to, as the Windows exe exports them)
        libs += ["-ldl", "-lm", "-lpthread", "-rdynamic"]
    elif t.os == "android":
        libs += ["-llog", "-landroid", "-ldl", "-lm"]
    else:
        libs += ["-framework", "Metal", "-framework", "QuartzCore", "-framework", "Foundation"]
    if t.os == "android":   # a shared library the SDL activity loads (libmain.so), libc++ linked in
        exe = out / "libmain.so"
        # (its soname: a native mod's module names it as what it needs, and the loader finds it already loaded; its
        # names, the C++ library's included, are exported for the module to bind to, as -rdynamic does on Linux)
        libs = ["-shared", "-Wl,-soname,libmain.so", "-static-libstdc++", "-Wl,-z,max-page-size=16384", *libs]
    run([t.clang(), *t.link_flags(), *san, "-o", exe, f"@{rsp}", *libs])
    print(f"built {exe} ({exe.stat().st_size // 1024} KB) in {time.time() - t0:.0f} s")
    if ee.GAME == "ee":
        # the game's own mod with a native module, Art of Conquest: its module (tools/native_mod.py, the step
        # tools/build.py takes on Windows too), then its data, made from the installs (tools/data_mod.py: the
        # installs, or the binary trees of $EE_OPEN_DATA or build/open_data), both in <out>/mods/Art of Conquest.
        # Not with a sanitizer (the module would have to be built with it too)
        import data_mod
        import native_mod
        if not a.sanitize:
            # with --incremental left alone while what it is made from is unchanged, as tools/build.py
            # build_native_mod: the program's exported names and marked functions (not its code), the shared
            # state, its folder, the tree of its texts and the game's units that hold a mark or a two-game guard
            folder = pathlib.Path(ee.AOC_MOD_SRC).resolve()
            tree = native_mod.native_description(folder).get("overrides")
            tree = (folder / tree).resolve() if tree else None
            module = out / "mods" / data_mod.MOD["folder"] / (native_mod.native_units(folder)[0]
                                                              + NATIVE_SUFFIX[t.os])
            module_record = out / "native" / (folder.name + ".sig")
            module_from = records.digest(
                hashlib.sha256((out / "overridable.json").read_bytes()).hexdigest(),
                sorted(native_exported(t, exe)), shared, records.files_state(records.tree_files(folder)),
                records.files_state(records.tree_files(tree)) if tree else "", records.marked_units_state(tree),
                opt, exe.name) if a.incremental else ""
            if a.incremental and records.kept(module_record, module_from, module):
                print(f"native module: unchanged, kept -> {module}", flush=True)
            else:
                module_record.unlink(missing_ok=True)
                native_mod.build(posix_module(t, out, ee.AOC_MOD_SRC, inc, opt, base or None), out,
                                 ee.AOC_MOD_SRC, data_mod.MOD["folder"], a.j, keep=a.incremental)
                if a.incremental:
                    module_record.write_text(module_from)
        data_mod.build_step(out)
    if t.os == "macos":
        app = out / f"{app_name}.app" / "Contents"
        if app.parent.exists():
            shutil.rmtree(app.parent)
        (app / "MacOS").mkdir(parents=True)
        (app / "Resources").mkdir()
        shutil.copy2(exe, app / "MacOS" / game_name)
        # the icon: the logo on a rounded plate (Apple's 824 px shape in a 1024 px image), every size up to 1024
        shutil.copy2(ROOT / MACOS_ICON, app / "Resources" / "AppIcon.icns")
        # macOS 26 and later draw the icon from Assets.car when the bundle has one and Info.plist names it
        # (the layered icon, compiled once by "xbuild.py icon"); older systems keep to AppIcon.icns
        layered = (ROOT / MACOS_ICON_ASSETS).exists()
        if layered:
            shutil.copy2(ROOT / MACOS_ICON_ASSETS, app / "Resources" / "Assets.car")
        # the game's own texts by key that the original's string table lacks (EEModGameString: the mods' join refusal,
        # their pages), in the data root's Strings as tools/build.py puts them beside the exe
        shutil.copytree(ROOT / "src" / "Empire Earth" / "Language" / "Strings", app / "Resources" / "Strings")
        # the mods the build made (<out>/mods: Art of Conquest), in the data root's Mods, where the game finds its mods
        # (EEModManager), as tools/make_play_dir.py puts a Windows build's beside its exe
        if (out / "mods").is_dir():
            shutil.copytree(out / "mods", app / "Resources" / "Mods")
        (app / "Info.plist").write_text(MACOS_INFO_PLIST.format(
            program=game_name, name=app_name, identifier=app_id, layered_icon=MACOS_LAYERED_ICON_KEY if layered else ""))
        # signed (ad hoc) as the bundle, so the program's identity is the bundle's identifier with Info.plist bound:
        # the linker's own signature names the program only (empire-earth), and macOS's Local Network permission,
        # asked for and kept by the bundle's identifier, never applied to it: every datagram or connection to another
        # machine of the network failed (EHOSTUNREACH: LAN games not seen, a join refused). The permission is asked
        # once (NSLocalNetworkUsageDescription above) and kept across builds, as the identifier stays the same
        if shutil.which("codesign"):
            run(["codesign", "--force", "--sign", "-", str(app.parent)])
        print(f"app bundle {app.parent} (put the game's data in Contents/Resources, or set EE_DATA_ROOT)")
    if a.smoke and t.native():
        return run_program(t, exe, ["--smoke-test"])
    return 0


def cmd_icon(a):
    """Compiles the layered icon (src/Empire Earth/res/AppIcon.icon: the background and the logo as two images, and
    icon.json) into src/Empire Earth/res/Assets.car, to commit. The tool is actool, which comes with Xcode 26 and
    not with the Command Line Tools alone; the game's build only copies the result, so it needs no Xcode."""
    if sys.platform != "darwin":
        sys.exit("the layered icon compiles on macOS only (actool, from Xcode 26)")
    if subprocess.run(["xcrun", "--find", "actool"], capture_output=True).returncode:
        sys.exit("no actool: install Xcode 26 and select it (sudo xcode-select -s /Applications/Xcode.app)")
    out = OUT / "icon"
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    # the name after --app-icon is the .icon's own, and the one Info.plist's CFBundleIconName gives
    run(["xcrun", "actool", ROOT / MACOS_LAYERED_ICON, "--compile", out, "--output-format", "human-readable-text",
         "--notices", "--warnings", "--errors", "--output-partial-info-plist", out / "partial.plist",
         "--app-icon", "AppIcon", "--include-all-app-icons", "--enable-on-demand-resources", "NO",
         "--development-region", "en", "--target-device", "mac", "--minimum-deployment-target", "26.0",
         "--platform", "macosx"])
    if not (out / "Assets.car").exists():
        sys.exit(f"actool wrote no Assets.car (see {out})")
    shutil.copy2(out / "Assets.car", ROOT / MACOS_ICON_ASSETS)
    print(f"wrote {MACOS_ICON_ASSETS} ({(out / 'Assets.car').stat().st_size // 1024} KB): commit it")
    return 0


MACOS_ICON = "src/Empire Earth/res/AppIcon.icns"
MACOS_LAYERED_ICON = "src/Empire Earth/res/AppIcon.icon"
MACOS_ICON_ASSETS = "src/Empire Earth/res/Assets.car"
MACOS_LAYERED_ICON_KEY = "\n    <key>CFBundleIconName</key><string>AppIcon</string>"
MACOS_INFO_PLIST = """<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleExecutable</key><string>{program}</string>
    <key>CFBundleIconFile</key><string>AppIcon</string>{layered_icon}
    <key>CFBundleIdentifier</key><string>{identifier}</string>
    <key>CFBundleName</key><string>{name}</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>1.0</string>
    <key>LSMinimumSystemVersion</key><string>11.0</string>
    <key>NSHighResolutionCapable</key><false/>
    <key>NSLocalNetworkUsageDescription</key><string>Empire Earth finds and joins LAN games on your local network.</string>
</dict>
</plist>
"""


# ---- a mod's native module on Linux and macOS: one step for every platform, tools/native_mod.py; what is Linux's
# and macOS's of it (the compiler's command, the program's names, the link) is PosixModule's here
NATIVE_SUFFIX = {"macos": ".dylib", "linux": ".so", "android": ".so"}   # (include/platform/PlatLibrary.h PLAT_LIBRARY_SUFFIX)


def native_exported(t, exe):
    """The names the program gives a module to bind to (its defined external symbols), as the IR names them: on
    macOS without the underscore Mach-O puts before every name"""
    if t.os == "macos":
        r = subprocess.run(["nm", "-gUj", str(exe)], capture_output=True, text=True)
        return {n[1:] if n.startswith("_") else n for n in r.stdout.split()}
    nm = str(ee.LLVM_NM) if IS_WINDOWS else shutil.which("llvm-nm") or shutil.which("nm")
    r = subprocess.run([nm, "-D", "--defined-only", "--format=just-symbols", str(exe)], capture_output=True, text=True)
    return {n.split("@")[0] for n in r.stdout.split()}


def posix_module(t, out, folder, game_inc, opt, state=None):
    """Linux's and macOS's part of a native module (tools/native_mod.py) for the program in <out>: clang with the
    game's dialect and the module's flags; Itanium's names (on macOS with Mach-O's underscore). It is linked against
    the program: on macOS a bundle whose names the program gives (-bundle_loader: a name neither gives fails the link,
    as it would fail the load); on Linux a shared object linked -Bsymbolic (its references to its own definitions
    stay its own: an override is the module's text, not the program's slot, ee/EEModOverride.h). The C library and
    the C++ library are the system's, one for the program and its modules: memory and files cross both ways."""
    import clang_build
    import native_mod
    import verify
    folder = pathlib.Path(folder).resolve()
    exe = out / ("libmain.so" if t.os == "android" else GAME_NAMES[ee.GAME][0])
    # the headers as tools/build.py gives them on Windows: the original's staged headers, the mod's folder, a text's
    # own folders, then the game's (there in INCLUDE, searched last): a mod's `#pragma include_alias` of
    # "../include/..." finds its own tree's header before the game's
    eex = [ROOT / "src" / d for d in ee.EEX_INCLUDE_DIRS]
    game = [i for i in game_inc if pathlib.Path(i) not in eex]

    import build as records
    options = native_mod.unit_options(folder)
    steps_state = None if state is None else records.digest(state, [str(o) for o in opt], str(folder),
                                                            json.dumps(options, sort_keys=True))

    class PosixModule(native_mod.Platform):
        itanium = True
        # (what its steps are made from besides a unit and what it includes; none: no step kept, native_mod.KeptSteps)
        state = steps_state
        underscore = t.os == "macos"
        obj_suffix = ".o"
        program = exe.name
        exported = native_exported(t, exe)
        game_names = exported
        marked = json.loads((out / "overridable.json").read_text())

        def head(self, src, view, includes, ir_input=False):
            folders = [f"-I{i}" for i in [pathlib.Path(src).parent, *eex, folder, *includes, *options["include"],
                                          *game]]
            model = list(clang_build.FLOAT_MODEL)
            if t.os == "linux":
                model += ["-fPIC"]
            if native_mod.is_c_unit(src):   # standard C with the game's float model and the module's CFlags
                return [t.clang(cxx=False), *t.base_flags(), "-x", "c", "-std=gnu17", *opt, "-g", "-w",
                        "-fno-strict-aliasing", "-fwrapv", *model, "-DNDEBUG", "-DEE_MOD_NATIVE", *folders,
                        *options["cflags"]]
            flags = " ".join(f for f in ee.MODULE_FLAGS[view].split() if f != "-DEE_STATIC") + " -DEE_MOD_NATIVE"
            defs = ["-D" + d[2:] for d in verify.unit_flags(src, flags).split() if d.startswith(("-D", "/D"))]
            if t.os == "linux":
                model += ["-D_GLIBCXX_BITS_SPECFUN_H=1"]
            lang = ["-x", "ir"] if ir_input else ["-x", "c++", "-std=c++17"]
            return [t.clang(cxx=True), *t.base_flags(), *lang, *opt, "-g", "-w", "-fno-strict-aliasing", "-fwrapv",
                    *model, "-U__OPTIMIZE__", "-DNDEBUG", *game_dialect_flags(t, True), *defs, *folders,
                    *(["-fno-access-control"] if options["access"] else [])]

        def step(self, cmd, src=None, listed=None):
            """listed: the files the step included (the compiler's dependency file), written there as a JSON list;
            not written when the compiler made none (a failed step)"""
            dep = str(listed) + ".d" if listed else None
            r = subprocess.run([str(c) for c in cmd] + (["-MD", "-MF", dep] if dep else []), capture_output=True,
                               text=True)
            if dep:
                files = depfile_files(dep, src)
                pathlib.Path(dep).unlink(missing_ok=True)
                if files is not None:
                    pathlib.Path(listed).write_text(json.dumps(files))
            return r.returncode == 0, r.stdout + r.stderr

        def emit_ir(self, src, ir, includes, view, all_errors=False, listed=None):
            return self.step([*self.head(src, view, includes), "-S", "-emit-llvm", "-Xclang", "-disable-llvm-passes",
                              *(["-ferror-limit=0"] if all_errors else []), "-o", str(ir), str(src)], src, listed)

        def compile(self, src, obj, includes, view, listed=None):
            ir_input = pathlib.Path(src).suffix == ".ll"
            return self.step([*self.head(src, view, includes, ir_input), "-c", "-o", str(obj), str(src)], src,
                             None if ir_input else listed)

        def link(self, work, name, objs):
            lib = work / (name + NATIVE_SUFFIX[t.os])
            after = []
            if t.os == "macos":
                link = [t.clang(cxx=True), *t.base_flags(), "-bundle", "-bundle_loader", str(exe), "-o", str(lib)]
            elif t.os == "android":
                # linked against the game's libmain.so (it needs it by its soname; the loader binds the module to
                # the copy already loaded) and the C++ library in it: no C++ library of its own, one for both
                link = [t.clang(cxx=True), *t.base_flags(), "-shared", "-Wl,-Bsymbolic", "-nostdlib++",
                        "-Wl,-z,max-page-size=16384", "-o", str(lib)]
                after = [str(exe)]
            else:
                link = [t.clang(cxx=True), *t.base_flags(), "-shared", "-fPIC", "-Wl,-Bsymbolic", "-o", str(lib)]
            ok, log = self.step([*link, *[str(o) for o in objs], *after])
            (work / "link.log").write_text(log)
            if not ok:
                sys.exit(f"native module {name}: the link failed ({work / 'link.log'}):\n{log[-3000:]}")
            return lib

    return PosixModule()


def cmd_targets(a):
    host = host_target_name()
    for name in TARGETS:
        t = Target(name)
        why = t.can_build()
        print(f"{name:16} {'host' if name == host else '    '}  {'builds here' if not why else why}"
              f"{'; runs here' if not why and t.native() else ''}")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("test", "synctest", "editortest", "fonttest", "tcptest", "wontest", "sdl3", "sdltest", "census", "game", "icon",
                 "targets"):
        p = sub.add_parser(name)
        p.add_argument("--target", default=host_target_name(), choices=TARGETS)
        p.add_argument("-j", type=int, default=3)
        if name in ("test", "synctest", "editortest", "fonttest", "tcptest", "wontest", "sdltest"):
            p.add_argument("--no-run", action="store_true")
        if name == "synctest":
            p.add_argument("--fuzz", type=int, default=0, metavar="SECONDS",
                           help="then each reader under libFuzzer for SECONDS (Windows, Linux)")
        if name == "test":
            p.add_argument("--no-network", action="store_true")
        if name == "sdltest":
            p.add_argument("--frames", type=int, default=60)
        if name == "sdl3":
            p.add_argument("--fresh", action="store_true", help="configure from scratch")
        if name == "game":
            p.add_argument("--debug", action="store_true", help="-O0")
            p.add_argument("--incremental", action="store_true",
                           help="build again only what changed: each step keeps a record of what it was made from "
                                "(as tools/build.py does)")
            p.add_argument("--smoke", action="store_true", help="run the built game with --smoke-test (native only)")
            p.add_argument("--game", choices=["aoc", "ee"], default=ee.GAME,
                           help="aoc: Art of Conquest (the default, or EE_GAME); ee: Empire Earth")
            p.add_argument("--sanitize", choices=["address", "undefined"],
                           help="clang sanitizer build -> <out>/game-<sanitizer>/ (POSIX debugging)")
        if name == "census":
            p.add_argument("--dialect", choices=["ms", "msext", "gnu"], default="ms")
            p.add_argument("--only")
            p.add_argument("modules", nargs="*")
    a = ap.parse_args()
    sys.exit({"test": cmd_test, "synctest": cmd_synctest, "editortest": cmd_editortest, "fonttest": cmd_fonttest, "tcptest": cmd_tcptest, "wontest": cmd_wontest, "sdl3": cmd_sdl3, "sdltest": cmd_sdltest,
              "census": cmd_census, "game": cmd_game, "icon": cmd_icon, "targets": cmd_targets}[a.cmd](a))


if __name__ == "__main__":
    main()
