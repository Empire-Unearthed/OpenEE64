"""Puts together the installer's kit for this platform from a finished build (installer/setup_core.py says what a
kit holds).

  python -I installer/make_kit.py [--out DIR] [--version TEXT]

Windows takes tools/build.py --game ee's build (build/clang-ee); macOS and Linux take tools/xbuild.py game --game ee's
(build/xbuild/<target>/game). The Art of Conquest mod's folder keeps what the build compiled (its module, mod.ini,
config.ini): its data is made on the player's machine from their installs.
"""
import argparse
import json
import pathlib
import platform
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
AOC = "Art of Conquest"
# what tools/data_mod.py makes in the mod's folder from the installs: never in a kit
MADE_FROM_INSTALLS = {"data.lua", "Data", "Strings", "Config"}
# what the data tools read from the repository (tools/open_data.py, tools/data_mod.py and theirs)
SOURCE_PARTS = ("tools", "include", "src")
SOURCE_SKIP = {"__pycache__", "ThirdParty"}


def platform_name():
    return {"win32": "windows", "darwin": "macos"}.get(sys.platform, "linux")


def aoc_native_library(mod_ini, name):
    """mod.ini's Native as the library file this platform loads (aoc.dll, aoc.dylib, aoc.so) -> None when it
    names none."""
    section = None
    native = None
    for line in pathlib.Path(mod_ini).read_text(encoding="latin-1").splitlines():
        line = line.strip()
        if not line or line[0] in ";#":
            continue
        if line[0] == "[" and line[-1] == "]":
            section = line[1:-1].strip().lower()
            continue
        key, eq, value = line.partition("=")
        if eq and section == "mod" and key.strip().lower() == "native":
            native = value.strip()
            break
    if not native:
        return None
    return native + {"windows": ".dll", "macos": ".dylib"}.get(name, ".so")


def xbuild_target():
    # (tools/xbuild.py host_target_name)
    machine = platform.machine().lower()
    arch = "arm64" if machine in ("arm64", "aarch64") else "x86_64"
    return f"{'macos' if sys.platform == 'darwin' else 'linux'}-{arch}"


def build_outputs(name):
    """-> (the game's files to copy, the build's Art of Conquest mod folder)"""
    if name == "windows":
        out = ROOT / "build" / "clang-ee"
        return [out / "exe" / "Empire Earth.exe"], out / "mods" / AOC
    game = ROOT / "build" / "xbuild" / xbuild_target() / "game"
    if name == "macos":
        return [game / "Empire Earth.app"], game / "mods" / AOC
    return [game / "empire-earth"], game / "mods" / AOC


def copy_source(dst):
    def skip(folder, names):
        return [n for n in names if n in SOURCE_SKIP or n.endswith(".pyc")]
    for part in SOURCE_PARTS:
        shutil.copytree(ROOT / part, dst / part, ignore=skip)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", type=pathlib.Path, default=ROOT / "build" / "kit")
    ap.add_argument("--version", default="dev")
    a = ap.parse_args()
    name = platform_name()
    game_files, aoc_built = build_outputs(name)
    for f in game_files:
        if not f.exists():
            sys.exit(f"{f} is missing: build the game first (README.md, Building from source)")
    has_aoc = (aoc_built / "mod.ini").is_file()
    if not has_aoc:
        print(f"warning: {aoc_built} has no mod.ini: this kit has no Art of Conquest mod")
    elif (lib := aoc_native_library(aoc_built / "mod.ini", name)) and not (aoc_built / lib).is_file():
        # (mod.ini names the module; without the library the game leaves the mod out)
        print(f"warning: {aoc_built / lib} is missing: the game leaves Art of Conquest out")
    kit = a.out.resolve()
    if kit.exists():
        shutil.rmtree(kit)
    (kit / "game").mkdir(parents=True)
    for f in game_files:
        if f.is_dir():
            shutil.copytree(f, kit / "game" / f.name, symlinks=True)
            if name == "macos":
                # the bundle's data root is filled by the installer: nothing the build left there comes along
                for extra in ("Mods", "Strings"):
                    shutil.rmtree(kit / "game" / f.name / "Contents" / "Resources" / extra, ignore_errors=True)
        else:
            shutil.copy2(f, kit / "game" / f.name)
    mods = kit / "Mods"
    for mod in (ROOT / "mods").iterdir():
        if mod.is_dir():
            shutil.copytree(mod, mods / mod.name)
    if has_aoc:
        (mods / AOC).mkdir(parents=True)
        for item in aoc_built.iterdir():
            if item.name in MADE_FROM_INSTALLS:
                continue
            if item.is_dir():
                shutil.copytree(item, mods / AOC / item.name)
            else:
                shutil.copy2(item, mods / AOC / item.name)
    shutil.copytree(ROOT / "src" / "Empire Earth" / "Data", kit / "Data")
    shutil.copytree(ROOT / "src" / "Empire Earth" / "Language" / "Strings", kit / "Strings")
    # the Korean and Chinese characters' fonts (tools/fetch_posix.py cjk): a Korean or Chinese install takes its own
    cjk = ROOT / "toolchain" / "fonts-cjk"
    if (cjk / "LICENSE").is_file():
        (kit / "Fonts").mkdir()
        for f in [*sorted(cjk.glob("*.otf")), cjk / "LICENSE"]:
            shutil.copy2(f, kit / "Fonts" / f.name)
    else:
        print(f"warning: {cjk} has no fonts (python -I tools/fetch_posix.py cjk): this kit's Korean and Chinese "
              "installs show no characters of theirs")
    copy_source(kit / "source")
    # the data tools' unpacker, built here (tools/eedata/blast.py): in the kit where those tools look for it
    sys.path.insert(0, str(ROOT / "tools" / "eedata"))
    import blast
    blast.library()
    shutil.copytree(blast.OUT, kit / "source" / "build" / "tools" / "eeblast",
                    ignore=shutil.ignore_patterns("*.obj", "*.lib", "*.exp"))
    # the movie converter (tools/build_ffmpeg.py: kept when it is current), with its licence and build notes
    sys.path.insert(0, str(ROOT / "tools"))
    import build_ffmpeg
    saved = sys.argv
    sys.argv = [saved[0]]
    try:
        build_ffmpeg.main()
    finally:
        sys.argv = saved
    shutil.copytree(build_ffmpeg.OUT, kit / "ffmpeg", ignore=shutil.ignore_patterns("made-from"))
    (kit / "kit.json").write_text(json.dumps(dict(platform=name, version=a.version, aoc=has_aoc), indent=2) + "\n",
                                  encoding="utf-8")
    size = sum(p.stat().st_size for p in kit.rglob("*") if p.is_file())
    print(f"kit for {name}, version {a.version}: {kit} ({size // (1024 * 1024)} MB)")


if __name__ == "__main__":
    main()
