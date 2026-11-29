"""The installer's movie converter: ffmpeg built from its source with only what turns the game's Bink movies into the
MPEG-1 the game plays (tools/convert_movies.py's format), a few MB instead of a full ffmpeg.

  python -I tools/build_ffmpeg.py [-j N]

-> build/tools/ffmpeg/ffmpeg (Windows: ffmpeg.exe) and build/tools/ffmpeg/BUILD.txt (its version, where its source
is, and how it was configured: ffmpeg is LGPL, and the installer carries it as a separate program, so this is what
its licence asks us to give). Kept while its source and this file are what it was made from.

It reads Bink (demuxer bink; decoders bink, binkaudio_rdft, binkaudio_dct) and writes an MPEG program stream
(muxer mpeg) of MPEG-1 video (mpeg1video) and MP2 audio (mp2), with the filters the conversion's frame rate, pixel
format and sample rate take. Needs a C compiler and make: macOS and Linux their own (cc), Windows MSYS2's
(C:\\msys64, its mingw64 gcc and make: pacman -S make mingw-w64-x86_64-gcc).
"""
import argparse
import hashlib
import os
import pathlib
import shutil
import subprocess
import sys
import tarfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import fetch_posix   # noqa: E402  (fetch: the sha256-pinned download into toolchain/dl)

VERSION = "7.1.1"
URL = f"https://ffmpeg.org/releases/ffmpeg-{VERSION}.tar.xz"
PIN = "733984395e0dbbe5c046abda2dc49a5544e7e0e1e2366bba849222ae9e3a03b1"
OUT = ROOT / "build" / "tools" / "ffmpeg"
WORK = ROOT / "build" / "tools" / "ffmpeg-src"
EXE = "ffmpeg.exe" if sys.platform == "win32" else "ffmpeg"
MSYS = pathlib.Path(os.environ.get("EE_MSYS2", r"C:\msys64"))

CONFIGURE = [
    "--disable-everything", "--disable-autodetect", "--disable-network", "--disable-doc", "--disable-debug",
    "--disable-ffplay", "--disable-ffprobe", "--disable-avdevice", "--disable-x86asm",
    "--enable-static", "--disable-shared",
    "--enable-avcodec", "--enable-avformat", "--enable-avfilter", "--enable-swscale", "--enable-swresample",
    "--enable-protocol=file,pipe",
    "--enable-demuxer=bink",
    "--enable-decoder=bink,binkaudio_rdft,binkaudio_dct",
    "--enable-encoder=mpeg1video,mp2",
    "--enable-muxer=mpeg1system",   # (the program stream; -f mpeg)
    "--enable-filter=scale,format,aformat,aresample,fps,null,anull,setpts,asetpts,trim,atrim",
]


def made_from():
    return hashlib.sha256((PIN + "\n" + pathlib.Path(__file__).read_text(encoding="utf-8")).encode()).hexdigest()


def shell_path(p):
    """a Windows path as MSYS2's shell writes it (C:\\x -> /c/x)"""
    p = str(pathlib.Path(p).resolve()).replace("\\", "/")
    return "/" + p[0].lower() + p[2:] if len(p) > 1 and p[1] == ":" else p


def run(script, cwd):
    """a shell line in the source folder: MSYS2's bash (with its mingw64 tools) on Windows, sh elsewhere"""
    if sys.platform == "win32":
        bash = MSYS / "usr" / "bin" / "bash.exe"
        if not bash.is_file():
            sys.exit(f"MSYS2 is not at {MSYS} (set EE_MSYS2): ffmpeg is built with its gcc and make "
                     "(https://www.msys2.org; pacman -S make mingw-w64-x86_64-gcc)")
        env = dict(os.environ, MSYSTEM="MINGW64", CHERE_INVOKING="1")
        cmd = [str(bash), "-lc", f"cd '{shell_path(cwd)}' && {script}"]
    else:
        env, cmd = None, ["sh", "-c", script]
    r = subprocess.run(cmd, cwd=cwd, env=env)
    if r.returncode:
        sys.exit(f"ffmpeg's build failed at: {script.split('&&')[0].strip()[:120]}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    a = ap.parse_args()
    stamp = OUT / "made-from"
    if (OUT / EXE).is_file() and stamp.is_file() and stamp.read_text().strip() == made_from():
        print(f"ffmpeg: unchanged, kept -> {OUT / EXE}")
        return 0
    tarball = fetch_posix.fetch(f"ffmpeg-{VERSION}.tar.xz", URL, PIN, [])
    if WORK.exists():
        shutil.rmtree(WORK)
    WORK.mkdir(parents=True)
    with tarfile.open(tarball) as t:
        t.extractall(WORK, filter="data")
    src = WORK / f"ffmpeg-{VERSION}"
    flags = list(CONFIGURE)
    if sys.platform == "win32":
        flags += ["--target-os=mingw32", "--extra-ldflags=-static"]
    configure = "./configure " + " ".join(flags)
    run(f"{configure} && make -j{a.j} ffmpeg{'.exe' if sys.platform == 'win32' else ''}", src)
    OUT.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src / EXE, OUT / EXE)
    if sys.platform != "win32":
        subprocess.run(["strip", str(OUT / EXE)], check=False)
    else:
        strip = MSYS / "mingw64" / "bin" / "strip.exe"
        if strip.is_file():
            subprocess.run([str(strip), str(OUT / EXE)], check=False)
    shutil.copy2(src / "COPYING.LGPLv2.1", OUT / "COPYING.LGPLv2.1")
    (OUT / "BUILD.txt").write_text(
        f"ffmpeg {VERSION}, built from its unmodified source by OpenEE64's tools/build_ffmpeg.py.\n"
        f"Source: {URL} (sha256 {PIN})\n"
        f"Licence: GNU LGPL 2.1 or later (COPYING.LGPLv2.1); OpenEE64's installer runs it as a separate program.\n"
        f"Configured with: {configure}\n", encoding="utf-8")
    stamp.write_text(made_from() + "\n")
    shutil.rmtree(WORK, ignore_errors=True)
    print(f"ffmpeg {VERSION}: {OUT / EXE} ({(OUT / EXE).stat().st_size // 1024} KB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
