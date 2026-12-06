"""PKWARE Data Compression Library "explode": unpacks a "PK01" block (a data.ssa entry, a saved game's chunk).

explode(block) -> bytes: a whole PK01 block (its 12-byte header, whose size it checks, then the implode stream).

The work is done by tools/eedata/eeblast.c, a small native library, the one way the tools unpack: many times
faster than Python, and without Python's interpreter lock, so threads unpack several entries at once. The library
is at build/tools/eeblast/ (in the installer's kit, beside its source as the kit's build made it). When it is not
there, or its source has changed since it was made, it is made there with the build's compiler (Windows: the
LLVM clang-cl and lld-link of tools/ee.py; elsewhere cc) the first time it is needed; a machine that can neither
load nor make it stops with why.
"""
import ctypes
import hashlib
import os
import pathlib
import struct
import subprocess
import sys
import threading

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
SOURCE = HERE / "eeblast.c"
OUT = ROOT / "build" / "tools" / "eeblast"
NAME = {"win32": "eeblast.dll", "darwin": "libeeblast.dylib"}.get(sys.platform, "libeeblast.so")
ERRORS = {-1: "the input ends early", -2: "a bad literal flag", -3: "a bad dictionary size",
          -4: "a distance too far back", -5: "more bytes than its header says", -10: "it ran out of codes"}

_lib = None
_lock = threading.Lock()


def source_hash():
    return hashlib.sha256(SOURCE.read_bytes()).hexdigest()


def build(target=None):
    """the library made into OUT from SOURCE -> its path (exits with why when it cannot be made). target: a
    tools/xbuild.py Target to cross-compile it for (made into build/tools/eeblast-<its name>, not loadable here)"""
    out = OUT.with_name(OUT.name + "-" + target.name) if target else OUT
    out.mkdir(parents=True, exist_ok=True)
    lib = out / (NAME if target is None else "libeeblast.so")
    if target is not None:
        steps = [([str(target.clang(cxx=False)), *target.base_flags(), "-O2", "-shared", "-o", str(lib), str(SOURCE)],
                  None)]
    elif sys.platform == "win32":
        sys.path.insert(0, str(ROOT / "tools"))
        import ee
        msvc, sdk, _, _ = ee.modern_dirs()
        include = ";".join(str(d) for d in (msvc / "include", sdk / "ucrt", sdk / "um", sdk / "shared"))
        obj = out / "eeblast.obj"
        steps = [([str(ee.CLANG), "/nologo", "/c", "/O2", "/MT", "/W3", "/Fo" + str(obj), str(SOURCE)],
                  dict(os.environ, INCLUDE=include)),
                 ([str(ee.LLD_LINK), "/nologo", "/DLL", "/OUT:" + str(lib), str(obj), *ee.lib_paths(),
                   *ee.RUNTIME_LIBS], None)]
    else:
        cc = os.environ.get("CC") or "cc"
        flags = ["-dynamiclib"] if sys.platform == "darwin" else ["-shared", "-fPIC"]
        steps = [([cc, "-O2", "-fvisibility=hidden", *flags, "-o", str(lib), str(SOURCE)], None)]
    for cmd, env in steps:
        try:
            r = subprocess.run(cmd, env=env, capture_output=True, text=True)
        except OSError as e:
            sys.exit(f"tools/eedata/eeblast.c cannot be built here ({e}): install the build's compiler "
                     f"(README.md, Building from source)")
        if r.returncode:
            sys.exit(f"tools/eedata/eeblast.c does not build:\n{(r.stdout + r.stderr).strip()[:2000]}")
    (out / "eeblast.source").write_text(source_hash() + "\n", encoding="ascii")
    return lib


def library():
    """the loaded library, made first when it is missing or older than its source"""
    global _lib
    with _lock:
        if _lib is None:
            lib = OUT / NAME
            stamp = OUT / "eeblast.source"
            current = lib.is_file() and stamp.is_file() and \
                stamp.read_text(encoding="ascii").strip() == source_hash()
            if not current:
                lib = build()
            _lib = ctypes.CDLL(str(lib))
            _lib.eeblast_explode.restype = ctypes.c_longlong
            _lib.eeblast_explode.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t]
        return _lib


def explode(block):
    """a whole PK01 block -> its unpacked bytes"""
    if len(block) < 12 or block[:4] != b"PK01":
        raise ValueError("explode: not a PK01 block")
    size, = struct.unpack_from("<I", block, 4)
    out = ctypes.create_string_buffer(size)
    payload = bytes(block[12:])
    n = library().eeblast_explode(payload, len(payload), out, size)
    if n < 0:
        raise ValueError(f"explode: {ERRORS.get(n, n)}")
    if n != size:
        raise ValueError(f"PK01 block unpacks to {n} bytes, its header says {size}")
    return out.raw
