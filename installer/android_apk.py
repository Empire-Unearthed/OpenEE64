"""Builds the Android APK without Gradle: javac, d8, aapt2, zip, zipalign, apksigner.

  python -I installer/android_apk.py                 -> build/android/openee64.apk (debug-signed, game data bundled)
  python -I installer/android_apk.py --data DIR      the Data folder to bundle (default data/)
  python -I installer/android_apk.py --root DIR      a whole data root to bundle (OpenEE64: Data, Strings, Mods, ...)
  python -I installer/android_apk.py --no-data       code only (quick builds; the data must then be pushed by hand)
  python -I installer/android_apk.py --setup         no game data: the APK sets the game up on the phone from the
                                                 player's setup program (EE_Setup.exe), as the desktop installers do
  --version 1.0.6     the app's version name (ci-1a2b3c4 for a build check's). Its versionCode is the count of commits
                      in the history (git rev-list --count HEAD), so a later build of develop or a later release always
                      installs over an earlier one, either way round: Android refuses a lower versionCode. Without
                      --version: the manifest's.

Signed with the release key when EE_ANDROID_KEYSTORE names a keystore (with EE_ANDROID_KEYSTORE_PASSWORD,
EE_ANDROID_KEY_ALIAS and EE_ANDROID_KEY_PASSWORD: the release workflow's secrets), else with a local debug key made on
the first build. Android installs an update only over an app signed with the same key, and putting one in place of
the other means uninstalling first, which deletes the app's files: the game set up on the phone, with its saved games.

--setup packs the installer's kit for Android (installer/make_kit.py --platform android: it needs the build's Art of
Conquest mod), the installer's scripts, CPython's Android build (toolchain/python-android-dl/prefix, the official
python.org build) and the runner that embeds it (installer/android/eesetup.c). The launcher asks for the setup program
(or takes one copied with adb into the app's files folder) and runs the setup in a process of its own, which ends
with it (src/Platform/Android/java/.../Setup.java). Such an APK holds none of the game's data.

The bundled data is the game's loose Data folder without the player's saved games, packed as assets/data.zip; the
launcher activity unpacks it into the app's external files folder on the first run. It is retail-derived content:
keep the APK for your own devices.

Needs: tools/xbuild.py game --target android-arm64 (libmain.so), toolchain/android-sdk (cmdline-tools'
sdkmanager: build-tools;35.0.0 platforms;android-34), toolchain/android-ndk-r27c (llvm-strip), a JDK.
SDL's Java glue (zlib licence) comes from toolchain/src/SDL3-<ver>/android-project; the activity and the touch
controls are src/Platform/Android/java.
"""
import argparse
import hashlib
import os
import pathlib
import shutil
import subprocess
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
TC = ROOT / "toolchain"
SDK = TC / "android-sdk"
BT = SDK / "build-tools" / "35.0.0"
JAR = SDK / "platforms" / "android-34" / "android.jar"
sys.path.insert(0, str(ROOT / "tools"))
import xbuild   # noqa: E402  (the NDK and SDL3 the game is built with)

NDK_BIN = xbuild.NDK / "bin"
SDL_JAVA = TC / "src" / f"SDL3-{xbuild.SDL_VERSION}" / "android-project" / "app" / "src" / "main" / "java"
# the build tools' names on this machine: d8 and apksigner are scripts (batch files on Windows)
EXE, SCRIPT = (".exe", ".bat") if sys.platform == "win32" else ("", "")
OUT = ROOT / "build" / "android"
LIB = ROOT / "build" / "xbuild" / "android-arm64" / "game" / "libmain.so"
KEYSTORE = TC / "android-debug.keystore"
PY = TC / "python-android-dl" / "prefix"   # CPython's Android build (arm64): libpython and its standard library
PY_VER = "3.14"
PY_LIBS = ("libpython3.14.so", "libcrypto_python.so", "libssl_python.so", "libsqlite3_python.so")
# what the setup never imports: left out of the APK
PY_SKIP = {"test", "idlelib", "tkinter", "turtledemo", "ensurepip", "venv", "pydoc_data", "__phello__", "curses",
           "site-packages", "_pyrepl", "unittest", "xmlrpc", "wsgiref", "sqlite3", "dbm", "config-3.14-aarch64-linux-android"}
SETUP_OUT = ROOT / "build" / "android-setup"
DATA_CACHE = ROOT / "build" / "android-data"
DEFAULT_DATA = ROOT / "data"
SKIP_TOP = ("Saved Games", "config.ini", "Users", "install.json")   # the player's saves (and their copies) never go into an APK
SEED_USERS = ("Users", "default", "Civilizations")   # NeoEE's civilizations: seeds, the launcher never overwrites one


def data_files(data):
    for p in sorted(data.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(data)
        if rel.parts[0].startswith(SKIP_TOP) and rel.parts[:3] != SEED_USERS:
            continue
        yield p, rel


def pack_data(data, prefix="Data/"):
    """-> (data.zip path, version string, uncompressed bytes); rebuilt only when a file changed."""
    files = list(data_files(data))
    sig = hashlib.sha1()
    total = 0
    for p, rel in files:
        st = p.stat()
        sig.update(f"{rel.as_posix()}|{st.st_size}|{st.st_mtime_ns};".encode())
        total += st.st_size
    version = sig.hexdigest()[:16]
    DATA_CACHE.mkdir(parents=True, exist_ok=True)
    out = DATA_CACHE / f"data-{version}.zip"
    if not out.exists():
        for old in DATA_CACHE.glob("data-*.zip"):
            old.unlink()
        print(f"packing {len(files)} data files ({total // (1 << 20)} MB) ...", flush=True)
        tmp = out.with_suffix(".tmp")
        with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED, compresslevel=1) as z:
            for p, rel in files:
                z.write(p, prefix + rel.as_posix())
        tmp.rename(out)
    return out, version, total


def python_zip():
    """-> python.zip: the standard library under lib/python3.14 (the embedded Python's home)"""
    out = SETUP_OUT / "python.zip"
    stdlib = PY / "lib" / f"python{PY_VER}"
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for p in sorted(stdlib.rglob("*")):
            rel = p.relative_to(stdlib)
            if not p.is_file() or rel.parts[0] in PY_SKIP or "__pycache__" in rel.parts:
                continue
            if rel.parts[0] == "lib-dynload" and p.name.startswith(("_test", "_ctypes_test", "_xxtestfuzz")):
                continue
            z.write(p, f"lib/python{PY_VER}/{rel.as_posix()}")
    return out


def setup_parts():
    """-> (setup.zip, the runner library): the installer's kit for Android and its scripts, and libeesetup.so"""
    SETUP_OUT.mkdir(parents=True, exist_ok=True)
    kit = SETUP_OUT / "kit"
    run([sys.executable, "-I", ROOT / "installer" / "make_kit.py", "--platform", "android", "--no-movie-converter", "--out", kit])
    out = SETUP_OUT / "setup.zip"
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        z.write(ROOT / "installer" / "android" / "android_setup.py", "android_setup.py")
        for p in sorted((ROOT / "installer").glob("*.py")):
            if p.name != "android_apk.py":   # (the APK's builder, not the setup's)
                z.write(p, f"installer/{p.name}")
        for p in sorted(kit.rglob("*")):
            if p.is_file() and "__pycache__" not in p.parts:
                z.write(p, f"kit/{p.relative_to(kit).as_posix()}")
    t = xbuild.Target("android-arm64")
    runner = SETUP_OUT / "libeesetup.so"
    run([t.clang(cxx=False), *t.base_flags(), "-O2", "-shared", "-I", PY / "include" / f"python{PY_VER}",
         "-o", runner, ROOT / "installer" / "android" / "eesetup.c", "-L", PY / "lib", f"-lpython{PY_VER}", "-llog",
         "-Wl,-z,max-page-size=16384"])
    return out, runner, kit


def version_code():
    """-> the count of commits in the history: the app's versionCode (a shallow clone has no count to give)"""
    def git(*args):
        return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()
    if git("rev-parse", "--is-shallow-repository") == "true":
        sys.exit("a shallow clone: the commit count is the APK's versionCode (CI: actions/checkout's fetch-depth: 0)")
    return int(git("rev-list", "--count", "HEAD"))


def run(cmd, **kw):
    print("  " + " ".join(str(c) for c in cmd)[:220], flush=True)
    subprocess.run([str(c) for c in cmd], check=True, **kw)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", type=pathlib.Path, default=DEFAULT_DATA)
    ap.add_argument("--root", type=pathlib.Path)
    ap.add_argument("--no-data", action="store_true")
    ap.add_argument("--setup", action="store_true", help="no data: the setup on the phone (see above)")
    ap.add_argument("--version", help="the app's version (see above)")
    args = ap.parse_args()
    bundle = None
    setup = None
    if args.setup:
        if not (PY / "lib" / PY_LIBS[0]).is_file():
            sys.exit(f"no CPython Android build at {PY} (python.org's python-{PY_VER}.x-aarch64-linux-android)")
        setup = setup_parts()
        setup = (*setup, python_zip())
    elif not args.no_data:
        if not args.root and not args.data.is_dir():
            sys.exit(f"no Data folder at {args.data} (--data DIR, or --no-data)")
        if args.root:
            if not (args.root / "Data").is_dir():
                sys.exit(f"no Data folder in {args.root}")
            bundle = pack_data(args.root, "")
        else:
            bundle = pack_data(args.data)
    for p in (BT, JAR, LIB, SDL_JAVA):
        if not p.exists():
            sys.exit(f"missing {p}")
    if OUT.exists():
        shutil.rmtree(OUT)
    (OUT / "classes").mkdir(parents=True)
    sources = [*SDL_JAVA.rglob("*.java"), *(ROOT / "src" / "Platform" / "Android" / "java").rglob("*.java")]
    run(["javac", "--release", "8", "-encoding", "UTF-8", "-Xlint:-options", "-classpath", JAR, "-d", OUT / "classes",
         *sources])
    # (one jar for d8: the classes one by one make a command line longer than cmd.exe takes, d8.bat being a batch file)
    classes = OUT / "classes.jar"
    with zipfile.ZipFile(classes, "w", zipfile.ZIP_STORED) as z:
        for p in sorted((OUT / "classes").rglob("*.class")):
            z.write(p, p.relative_to(OUT / "classes").as_posix())
    (OUT / "dex").mkdir()
    run([BT / ("d8" + SCRIPT), "--release", "--min-api", "26", "--lib", JAR, "--output", OUT / "dex", classes])
    base = OUT / "base.apk"
    version = ["--version-name", args.version, "--version-code", str(version_code()),
               "--replace-version"] if args.version else []
    run([BT / ("aapt2" + EXE), "link", "-o", base, "-I", JAR, "--manifest", ROOT / "src" / "Platform" / "Android" / "AndroidManifest.xml",
         "--min-sdk-version", "26", "--target-sdk-version", "34", *version])
    stripped = OUT / "libmain.so"
    run([NDK_BIN / ("llvm-strip" + EXE), "--strip-all", "-o", stripped, LIB])
    unaligned = OUT / "unaligned.apk"
    with zipfile.ZipFile(base) as src, zipfile.ZipFile(unaligned, "w", zipfile.ZIP_DEFLATED) as dst:
        for item in src.infolist():
            dst.writestr(item, src.read(item.filename))
        dst.write(OUT / "dex" / "classes.dex", "classes.dex")
        dst.write(stripped, "lib/arm64-v8a/libmain.so")
        # a mod's native module (Mods/<mod>/<name>.so) also as lib/arm64-v8a/libmod_<name>.so: an app may load code
        # only from there (PlatLibraryOpen falls back to that name); the data keeps its copy, which the game checks
        if args.root:
            for so in sorted(args.root.glob("Mods/*/*.so")):
                dst.write(so, f"lib/arm64-v8a/libmod_{so.name}")
                print(f"  mod module {so.relative_to(args.root)} -> lib/arm64-v8a/libmod_{so.name}")
        if setup:   # the setup's runner, Python and its libraries; the kit's Art of Conquest module as above
            setup_zip, runner, kit, py_zip = setup
            dst.write(runner, "lib/arm64-v8a/libeesetup.so")
            for name in PY_LIBS:
                dst.write(PY / "lib" / name, f"lib/arm64-v8a/{name}")
            for so in sorted(kit.glob("Mods/*/*.so")):
                dst.write(so, f"lib/arm64-v8a/libmod_{so.name}")
                print(f"  mod module {so.relative_to(kit)} -> lib/arm64-v8a/libmod_{so.name}")
            dst.write(setup_zip, "assets/setup.zip", compress_type=zipfile.ZIP_STORED)
            dst.write(py_zip, "assets/python.zip", compress_type=zipfile.ZIP_STORED)
        # the controls editor's built-in presets (Presets.java); default.json is also a first run's controls (Profile.java)
        presets = ROOT / "src" / "Platform" / "Android" / "presets"
        for p in sorted(presets.glob("*.json")) if presets.is_dir() else []:
            dst.write(p, f"assets/presets/{p.name}")
        if bundle:   # one stored asset: it is already compressed, and the launcher streams it
            zpath, version, total = bundle
            dst.write(zpath, "assets/data.zip", compress_type=zipfile.ZIP_STORED)
            dst.writestr("assets/data.version", version)
            dst.writestr("assets/data.size", str(total))
    aligned = OUT / "aligned.apk"
    run([BT / ("zipalign" + EXE), "-f", "-p", "4", unaligned, aligned])
    apk = OUT / "openee64.apk"
    release = os.environ.get("EE_ANDROID_KEYSTORE")
    if release:   # the release key; its passwords stay in the environment (apksigner reads them from there)
        for name in ("EE_ANDROID_KEYSTORE_PASSWORD", "EE_ANDROID_KEY_ALIAS", "EE_ANDROID_KEY_PASSWORD"):
            if not os.environ.get(name):
                sys.exit(f"EE_ANDROID_KEYSTORE is set but {name} is not")
        print(f"  signing with the release key ({os.environ['EE_ANDROID_KEY_ALIAS']})")
        run([BT / ("apksigner" + SCRIPT), "sign", "--ks", release, "--ks-key-alias", os.environ["EE_ANDROID_KEY_ALIAS"],
             "--ks-pass", "env:EE_ANDROID_KEYSTORE_PASSWORD", "--key-pass", "env:EE_ANDROID_KEY_PASSWORD",
             "--out", apk, aligned])
    else:
        if not KEYSTORE.exists():   # a local debug key, only for sideloading onto the developer's own phone
            run(["keytool", "-genkeypair", "-keystore", KEYSTORE, "-alias", "debug", "-keyalg", "RSA",
                 "-keysize", "2048", "-validity", "10000", "-storepass", "android", "-keypass", "android",
                 "-dname", "CN=Android Debug,O=Android,C=US"])
        run([BT / ("apksigner" + SCRIPT), "sign", "--ks", KEYSTORE, "--ks-pass", "pass:android", "--key-pass",
             "pass:android", "--out", apk, aligned])
    print(f"built {apk} ({apk.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
