"""Makes the one-file installer for this platform from the kit (installer/make_kit.py), with PyInstaller.

  python -m pip install pyinstaller
  python -I installer/package.py [--kit DIR] [--version TEXT]

-> build/dist/OpenEE64-Setup-<version>-windows.exe, OpenEE64-Setup-<version>-macos.dmg (or .zip where hdiutil is
missing), OpenEE64-Setup-<version>-linux (a program). The player needs nothing else: Python, Tk and the data tools
travel inside it.
"""
import argparse
import ast
import json
import os
import pathlib
import shutil
import subprocess
import sys
import tarfile
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
HERE = ROOT / "installer"


def stdlib_imports(folder):
    """every standard library module the data tools import (they run from the kit's source folder, so PyInstaller
    cannot see them by itself)"""
    found = set()
    for p in folder.rglob("*.py"):
        try:
            tree = ast.parse(p.read_text(encoding="utf-8", errors="replace"))
        except SyntaxError:
            continue
        for n in ast.walk(tree):
            names = []
            if isinstance(n, ast.Import):
                names = [a.name for a in n.names]
            elif isinstance(n, ast.ImportFrom) and n.level == 0 and n.module:
                names = [n.module]
            for name in names:
                if name.split(".")[0] in sys.stdlib_module_names:
                    found.add(name.split(".")[0])
    return sorted(found)


def is_package(name):
    import importlib.util
    spec = importlib.util.find_spec(name)
    return spec is not None and spec.submodule_search_locations is not None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--kit", type=pathlib.Path, default=ROOT / "build" / "kit")
    ap.add_argument("--version", default=None)
    a = ap.parse_args()
    kit = a.kit.resolve()
    info = json.loads((kit / "kit.json").read_text(encoding="utf-8"))
    version = a.version or info.get("version") or "dev"
    plat = info["platform"]
    name = f"OpenEE64-Setup-{version}-{plat}"
    work = ROOT / "build" / "pyinstaller"
    dist = ROOT / "build" / "dist"
    if work.exists():
        shutil.rmtree(work)
    dist.mkdir(parents=True, exist_ok=True)
    sep = os.pathsep
    # macOS: the kit goes in as one archive (kit.tar, unpacked by setup_core.kit_dir). As a folder, PyInstaller moves
    # the game's executable (inside the game's own .app) to Contents/Frameworks and the folders round it to
    # Contents/Resources, each linked to the other: the links loop, and neither codesign nor the installer can read it
    kit_data = f"{kit}{sep}kit"
    if plat == "macos":
        work.mkdir(parents=True, exist_ok=True)
        with tarfile.open(work / "kit.tar", "w") as archive:
            archive.add(kit, arcname="kit")
        kit_data = f"{work / 'kit.tar'}{sep}."
    args = [sys.executable, "-m", "PyInstaller", "--noconfirm", "--clean", "--windowed", "--name", name,
            "--workpath", str(work / "work"), "--specpath", str(work), "--distpath", str(work / "dist"),
            "--paths", str(HERE), "--paths", str(ROOT / "tools"),   # (tools/languages.py: setup_core's too)
            "--add-data", kit_data]
    if (HERE / "art").is_dir():
        args += ["--add-data", f"{HERE / 'art'}{sep}art"]
    icon = {"windows": HERE / "art" / "icon.ico", "macos": HERE / "art" / "icon.icns"}.get(plat)
    if icon and icon.is_file():
        args += ["--icon", str(icon)]
    if plat != "macos":
        args.append("--onefile")
    # (a package whole: `from ctypes import wintypes` names a submodule that no import statement shows)
    for module in stdlib_imports(kit / "source" / "tools"):
        args += ["--collect-submodules", module] if is_package(module) else ["--hidden-import", module]
    args.append(str(HERE / "setup_app.py"))
    subprocess.run(args, check=True)
    built = work / "dist"
    if plat == "windows":
        out = dist / f"{name}.exe"
        shutil.copy2(built / f"{name}.exe", out)
    elif plat == "linux":
        out = dist / name
        shutil.copy2(built / name, out)
        out.chmod(0o755)
    else:
        app = built / f"{name}.app"
        final = built / "OpenEE64 Setup.app"
        if final.exists():
            shutil.rmtree(final)
        app.rename(final)
        if shutil.which("codesign"):
            subprocess.run(["codesign", "--force", "--deep", "--sign", "-", str(final)], check=True)
        if shutil.which("hdiutil"):
            out = dist / f"{name}.dmg"
            out.unlink(missing_ok=True)
            # "hdiutil: create failed - Resource busy" comes now and then on a build machine (something else still
            # reads the new .app); the same command a few seconds later succeeds
            for attempt in range(5):
                made = subprocess.run(["hdiutil", "create", "-volname", "OpenEE64 Setup", "-srcfolder", str(final),
                                       "-ov", "-format", "UDZO", str(out)])
                if made.returncode == 0:
                    break
                print(f"installer: hdiutil failed (attempt {attempt + 1} of 5)")
                time.sleep(10)
            else:
                sys.exit("installer: hdiutil could not make the disk image")
        else:
            out = dist / f"{name}.zip"
            shutil.make_archive(str(out.with_suffix("")), "zip", built, final.name)
    print(f"installer: {out} ({out.stat().st_size // (1024 * 1024)} MB)")


if __name__ == "__main__":
    main()
