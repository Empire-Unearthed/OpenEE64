"""An Inno Setup installer read without running it: the files it installs into its application folder ({app}),
extracted to a folder, so a game's setup program (the Empire Earth Community's EE_Setup.exe, say) can stand for its
install.

  python -I installer/inno_setup.py list SETUP.exe
  python -I installer/inno_setup.py extract SETUP.exe DIR

The format is Inno Setup's own; innoextract (https://constexpr.org/innoextract/, zlib licence) documents it, and
this reads it as innoextract does, for the installers it covers: Unicode installers of Inno Setup 6.0 to 6.2 whose
data is inside the .exe and not encrypted (tried on EE_Setup.exe, an Inno Setup 6.1 one). Anything else is refused
with the reason. The header blocks must read to their exact ends, and every file is checked against the checksum the
installer records for it, so a layout read wrong stops with an error, not with wrong files.
"""
import argparse
import bz2
import dataclasses
import hashlib
import lzma
import os
import pathlib
import re
import shutil
import struct
import sys
import zlib

# the versions this reads: their headers' layout is the one below
OLDEST = (6, 0, 0)
NEWEST = (6, 2, 99)


class SetupError(RuntimeError):
    """the file is no installer this reads, or its data does not check out (the reason, in words for a player)"""


@dataclasses.dataclass
class Location:
    """where a file's bytes are: a compressed chunk of the setup data, and the file's place in it"""
    chunk_offset: int
    chunk_size: int
    offset: int
    size: int
    sha1: bytes
    filetime: int
    compressed: bool
    encrypted: bool
    call_filter: bool


@dataclasses.dataclass
class Entry:
    """a file the installer installs: where it goes (its parts under {app}), where its bytes are, and what it is
    installed with (its conditions: on the components chosen, the tasks, the setup's language)"""
    parts: tuple
    location: Location
    components: str
    tasks: str
    languages: str


# ---- reading the stored values


class Fields:
    """the values of a header block, in the order they are stored (little-endian; strings as their length then
    their bytes, UTF-16 in a Unicode installer)"""

    def __init__(self, data):
        self.data = data
        self.pos = 0

    def take(self, n):
        if self.pos + n > len(self.data):
            raise SetupError("the installer's header ends early")
        value = self.data[self.pos:self.pos + n]
        self.pos += n
        return value

    def number(self, fmt):
        return struct.unpack("<" + fmt, self.take(struct.calcsize(fmt)))[0]

    def text(self):
        return self.take(self.number("I")).decode("utf-16-le", "replace")

    def texts(self, n):
        for _ in range(n):
            self.take(self.number("I"))

    def flags(self, count):
        """a set of count flags, as Inno packs them: a bit each, in bytes, three bytes padded to four"""
        size = (count + 7) // 8
        value = int.from_bytes(self.take(size), "little")
        if size == 3:
            self.take(1)
        return value

    def windows_versions(self):
        self.take(2 * 10)   # (the Windows an item needs and the one it stops at: Windows and NT versions, service pack)

    def at_end(self):
        return self.pos == len(self.data)


# ---- the installer's parts


def resource(exe, kind, name):
    """-> (offset, size) in the file of a resource of a Windows program (PE), None when it has none"""
    def u16(at):
        return struct.unpack_from("<H", exe, at)[0]

    def u32(at):
        return struct.unpack_from("<I", exe, at)[0]

    if exe[:2] != b"MZ":
        return None
    pe = u32(0x3C)
    if exe[pe:pe + 4] != b"PE\0\0":
        return None
    sections, optional_size = u16(pe + 6), u16(pe + 20)
    optional = pe + 24
    directories = optional + (96 if u16(optional) == 0x10B else 112)
    root_rva = u32(directories + 2 * 8)
    table = optional + optional_size
    spans = [(u32(table + i * 40 + 12), u32(table + i * 40 + 8), u32(table + i * 40 + 20)) for i in range(sections)]

    def offset_of(rva):
        for start, size, raw in spans:
            if start <= rva < start + max(size, 1):
                return raw + rva - start
        raise SetupError("the installer's resources are not where its header says")

    if not root_rva:
        return None
    root = offset_of(root_rva)

    def child(directory, wanted):
        """-> the entry of the directory with the id wanted (the first when wanted is None)"""
        named, ids = u16(directory + 12), u16(directory + 14)
        for i in range(named + ids):
            at = directory + 16 + i * 8
            if wanted is None or (i >= named and u32(at) == wanted):
                return u32(at + 4)
        return None

    found = child(root, kind)
    if found is None or not found & 0x80000000:
        return None
    found = child(root + (found & 0x7FFFFFFF), name)
    if found is None or not found & 0x80000000:
        return None
    found = child(root + (found & 0x7FFFFFFF), None)   # (its first language)
    if found is None or found & 0x80000000:
        return None
    return offset_of(u32(root + found)), u32(root + found + 4)


RT_RCDATA = 10
OFFSET_TABLE = 11111
OFFSET_TABLE_MAGIC = b"rDlPtS\xcd\xe6\xd7\x7b\x0b\x2a"   # (Inno Setup 5.1.5 and later)


def offset_table(exe):
    """-> (where the headers start, where the data starts) in the .exe"""
    found = resource(exe, RT_RCDATA, OFFSET_TABLE)
    if found is None:
        raise SetupError("this is not an Inno Setup installer (or one older than Inno Setup 5.1.5)")
    at, _ = found
    if exe[at:at + 12] != OFFSET_TABLE_MAGIC:
        raise SetupError("this Inno Setup installer is older than Inno Setup 5.1.5")
    # magic, revision, (unused), the setup program's offset, size and checksum, the headers' and the data's offsets
    values = struct.unpack_from("<8I", exe, at + 12)
    if zlib.crc32(exe[at:at + 12 + 7 * 4]) != values[7]:
        raise SetupError("the installer is damaged (its offset table's checksum is wrong)")
    return values[5], values[6]


def setup_version(exe, at):
    text = exe[at:at + 64].split(b"\0")[0].decode("latin-1")
    m = re.match(r"Inno Setup Setup Data \((\d+)\.(\d+)\.(\d+)\)( \(u\))?", text)
    if not m:
        raise SetupError(f"this Inno Setup installer's data is of a kind this does not read ({text!r})")
    version = tuple(int(g) for g in m.groups()[:3])
    if not m.group(4) or not OLDEST <= version <= NEWEST:
        raise SetupError(f"this installer was made with Inno Setup {'.'.join(map(str, version))}"
                         f"{'' if m.group(4) else ' (not Unicode)'}; this reads Unicode installers of Inno Setup "
                         f"{OLDEST[0]}.{OLDEST[1]} to {NEWEST[0]}.{NEWEST[1]}")
    return version


def lzma1(props):
    """-> a decompressor of LZMA1 with its 5 property bytes (lc, lp, pb packed; the dictionary's size)"""
    p = props[0]
    if p > 9 * 5 * 5:
        raise SetupError("the installer is damaged (bad LZMA properties)")
    dictionary = max(struct.unpack_from("<I", props, 1)[0], 4096)
    return lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[dict(
        id=lzma.FILTER_LZMA1, dict_size=dictionary, lc=p % 9, lp=p % 45 // 9, pb=p // 45)])


def header_block(exe, at):
    """-> (a header block's values, where the next block starts): its 4 KiB pieces checked and put together, and
    unpacked when it is compressed"""
    crc, size, compressed = struct.unpack_from("<IIB", exe, at)
    if zlib.crc32(exe[at + 4:at + 9]) != crc:
        raise SetupError("the installer is damaged (a header block's checksum is wrong)")
    pos, end = at + 9, at + 9 + size
    pieces = []
    while pos < end:
        piece_crc = struct.unpack_from("<I", exe, pos)[0]
        piece = exe[pos + 4:min(pos + 4 + 4096, end)]
        if zlib.crc32(piece) != piece_crc:
            raise SetupError("the installer is damaged (a header block's checksum is wrong)")
        pieces.append(piece)
        pos += 4 + len(piece)
    data = b"".join(pieces)
    if compressed:
        data = lzma1(data[:5]).decompress(data[5:])
    return data, end


# ---- the headers


COMPRESSION = ("stored", "zlib", "bzip2", "lzma1", "lzma2")


def read_headers(exe, at, version):
    """-> (the compression of the data's chunks, the files, the data's locations): the two header blocks read,
    every entry before the files read past, so that the reading ends exactly at each block's end"""
    data, next_block = header_block(exe, at + 64)
    h = Fields(data)
    h.texts(34)                                       # the app's names, ids, texts and script
    counts = [h.number("I") for _ in range(16)]       # languages .. uninstall runs
    (languages, messages, permissions, types, components, tasks, directories, files, data_entries, icons,
     ini_entries, registry_entries, deletes, uninstall_deletes, runs, uninstall_runs) = counts
    h.windows_versions()
    h.take(4 + 4)                                     # background colours
    h.take(1 + 4 + 4)                                 # wizard style and size
    h.take(1)                                         # image alpha
    h.take(20 + 8)                                    # password hash and salt
    h.take(8 + 4)                                     # extra disk space, slices per disk
    h.take(1 + 1 + 1 + 1 + 1 + 1)                     # uninstall log, dir exists, privileges (and overrides), language
    compression = h.number("B")
    h.take(1 + 1 + 1 + 1 + 8)                         # architectures, dir and group pages, uninstall size
    options = h.flags(48)
    encrypted = bool(options & (1 << 36))

    for _ in range(languages):
        h.texts(10)
        h.take(4 + 4 * 4 + 1)
    for _ in range(messages):
        h.texts(2)
        h.take(4)
    for _ in range(permissions):
        h.texts(1)
    for _ in range(types):
        h.texts(4)
        h.windows_versions()
        h.take(1 + 1 + 8)
    for _ in range(components):
        h.texts(5)
        h.take(8 + 4 + 1)
        h.windows_versions()
        h.take(1 + 8)
    for _ in range(tasks):
        h.texts(6)
        h.take(4 + 1)
        h.windows_versions()
        h.take(1)
    for _ in range(directories):
        h.texts(1 + 6)
        h.take(4)
        h.windows_versions()
        h.take(2 + 1)
    file_entries = []
    for _ in range(files):
        h.texts(1)                                    # source
        destination = h.text()
        h.texts(2)                                    # font, assembly
        components, tasks, languages = h.text(), h.text(), h.text()
        h.texts(3)                                    # its check and scripts (run by the installer, not read here)
        h.windows_versions()
        location = h.number("I")
        h.take(4 + 8 + 2)                             # attributes, external size, permission
        h.flags(32)
        h.take(1)                                     # type
        file_entries.append((destination, location, components, tasks, languages))
    for _ in range(icons):
        h.texts(6 + 6 + 1)
        if version >= (6, 1, 0):
            h.take(16)                                # toast activator
        h.windows_versions()
        h.take(4 + 4 + 1 + 2)
        h.flags(7 if version >= (6, 1, 0) else 6)
    for _ in range(ini_entries):
        h.texts(4 + 6)
        h.windows_versions()
        h.flags(5)
    for _ in range(registry_entries):
        h.texts(3 + 6)
        h.windows_versions()
        h.take(4 + 2 + 1)
        h.flags(12)
    for _ in range(deletes + uninstall_deletes):
        h.texts(1 + 6)
        h.windows_versions()
        h.take(1)
    for _ in range(runs + uninstall_runs):
        h.texts(7 + 6)
        h.windows_versions()
        h.take(4 + 1)
        h.flags(11 if version >= (6, 1, 0) else 10)
    for _ in range(2):                                # the wizard's images, large and small
        h.texts(h.number("I"))
    if COMPRESSION[compression] in ("zlib", "bzip2"):
        h.texts(1)                                    # its decompressor
    if encrypted:
        h.texts(1)                                    # its decryptor
    if not h.at_end():
        raise SetupError("the installer's header is not laid out as expected for its version")

    data, _ = header_block(exe, next_block)
    d = Fields(data)
    locations = []
    for _ in range(data_entries):
        first_slice, last_slice, chunk_offset = d.number("I"), d.number("I"), d.number("I")
        offset, size, chunk_size = d.number("Q"), d.number("Q"), d.number("Q")
        sha1, filetime = d.take(20), d.number("q")
        d.take(8)                                     # file version
        bits = d.flags(11)
        if first_slice or last_slice:
            raise SetupError("this installer's data is in more than one file; this reads one-file installers")
        locations.append(Location(chunk_offset, chunk_size, offset, size, sha1, filetime, compressed=bool(bits & 1 << 7),
                                  encrypted=bool(bits & 1 << 6), call_filter=bool(bits & 1 << 4)))
    if not d.at_end():
        raise SetupError("the installer's data list is not laid out as expected for its version")
    return COMPRESSION[compression] if compression < len(COMPRESSION) else None, file_entries, locations


def app_parts(destination):
    """-> the parts of a destination under {app} (None for any other place: the system's, a temporary file's)"""
    parts = destination.replace("/", "\\").split("\\")
    if parts[0].lower() != "{app}":
        return None
    parts = tuple(p for p in parts[1:] if p not in ("", "."))
    if not parts or ".." in parts or any(":" in p or "{" in p for p in parts):
        return None
    return parts


class Installer:
    """an Inno Setup installer's files (the ones it puts in its application folder)"""

    def __init__(self, path):
        self.path = pathlib.Path(path)
        try:
            self.read()
        except (struct.error, IndexError, ValueError, lzma.LZMAError, zlib.error) as e:
            raise SetupError(f"this is not an Inno Setup installer this reads ({e})") from e

    def read(self):
        with open(self.path, "rb") as f:
            headers_at, self.data_at = offset_table(f.read(16 << 20))   # (the loader program and its resources)
            if not self.data_at:
                raise SetupError("this installer's data is in separate files; this reads one-file installers")
            f.seek(headers_at)
            headers = f.read(64 << 20)                # (the headers, wherever the installer put them)
        self.version = setup_version(headers, 0)
        self.compression, files, locations = read_headers(headers, 0, self.version)
        self.entries = []
        for destination, index, components, tasks, languages in files:
            parts = app_parts(destination)
            if parts is not None and index < len(locations):
                self.entries.append(Entry(parts, locations[index], components, tasks, languages))
        if any(e.location.encrypted for e in self.entries):
            raise SetupError("this installer's files are encrypted (it asks for a password)")
        if self.compression is None:
            raise SetupError("this installer's data is compressed in a way this does not read")

    def files(self, components=None, language=None):
        """-> {its path under the application folder: its entry}: the files installed with the components chosen
        (every one when None), in the setup's language (a language's name in the installer, e.g. "en"), and with
        no task chosen; where several are for one path, the last, which the installer writes last"""
        chosen_components = None if components is None else {c.lower() for c in components}
        chosen = {}
        for e in self.entries:
            if chosen_components is not None and not condition(e.components, chosen_components):
                continue
            if e.tasks.strip() and not condition(e.tasks, set()):
                continue
            if e.languages.strip() and (language is None or not condition(e.languages, {language.lower()})):
                continue
            chosen["/".join(e.parts).lower()] = e
        return chosen

    def extract(self, dest, components=None, language=None, progress=None):
        """the files (files(components, language)) written into dest, each checked against its checksum;
        progress(files done, files, bytes done, bytes, the file's path) as they go"""
        dest = pathlib.Path(dest)
        chosen = list(self.files(components, language).values())
        total = sum(e.location.size for e in chosen)
        done = count = 0
        by_chunk = {}
        for e in chosen:
            by_chunk.setdefault(e.location.chunk_offset, []).append(e)
        with open(self.path, "rb") as f:
            for chunk_offset in sorted(by_chunk):
                entries = sorted(by_chunk[chunk_offset], key=lambda e: e.location.offset)
                chunk = Chunk(f, self.data_at + chunk_offset, entries[0].location, self.compression)
                written = {}                          # (a file's bytes stored once for several paths: its first)
                for e in entries:
                    loc = e.location
                    target = dest.joinpath(*e.parts)
                    target.parent.mkdir(parents=True, exist_ok=True)
                    if id(loc) in written:
                        shutil.copy2(written[id(loc)], target)
                        done, count = done + loc.size, count + 1
                        if progress:
                            progress(count, len(chosen), done, total, "/".join(e.parts))
                        continue
                    written[id(loc)] = target
                    chunk.skip_to(loc.offset)
                    digest = hashlib.sha1()
                    with open(target, "wb") as out:
                        if loc.call_filter:   # (a program's code: its calls' addresses are stored absolute)
                            body = undo_call_filter(chunk.read(loc.size))
                            digest.update(body)
                            out.write(body)
                        else:
                            left = loc.size
                            while left:
                                piece = chunk.read(min(left, 1 << 20))
                                digest.update(piece)
                                out.write(piece)
                                left -= len(piece)
                    if digest.digest() != loc.sha1:
                        raise SetupError(f"the installer is damaged ({'/'.join(e.parts)} does not match its checksum)")
                    when = (loc.filetime - 116444736000000000) / 10_000_000   # (Windows' time: 100 ns from 1601)
                    if when > 0:
                        os.utime(target, (when, when))
                    done, count = done + loc.size, count + 1
                    if progress:
                        progress(count, len(chosen), done, total, "/".join(e.parts))


_TOKEN = re.compile(r"\s*(\(|\)|[^\s()]+)")


def condition(text, chosen):
    """-> whether an entry's condition on names (components, tasks or languages: "a and (b or not c)", or a list,
    "a b", which is either) holds with the names chosen (lower case); an empty one always does"""
    tokens = [t.lower() for t in _TOKEN.findall(text)]
    if not tokens:
        return True
    pos = 0

    def peek():
        return tokens[pos] if pos < len(tokens) else None

    def either():
        nonlocal pos
        value = both()
        while peek() not in (None, ")"):
            if peek() == "or":
                pos += 1
            value = both() or value
        return value

    def both():
        nonlocal pos
        value = one()
        while peek() == "and":
            pos += 1
            value = one() and value
        return value

    def one():
        nonlocal pos
        token = peek()
        if token is None:
            raise SetupError(f"the installer has a condition this does not read ({text!r})")
        pos += 1
        if token == "not":
            return not one()
        if token == "(":
            value = either()
            if peek() != ")":
                raise SetupError(f"the installer has a condition this does not read ({text!r})")
            pos += 1
            return value
        return token.lstrip("*!") in chosen

    value = either()
    if pos != len(tokens):
        raise SetupError(f"the installer has a condition this does not read ({text!r})")
    return value


class Chunk:
    """a compressed chunk of the setup data, read from its start (files are found in it by their offset)"""

    def __init__(self, f, at, location, compression):
        f.seek(at)
        if f.read(4) != b"zlb\x1a":
            raise SetupError("the installer is damaged (a data chunk is not where its header says)")
        self.f, self.left = f, location.chunk_size
        self.method = compression if location.compressed else "stored"
        self.decompressor = None
        self.buffer = bytearray()
        self.pos = 0                                  # (how much of the unpacked chunk has been taken)

    def fill(self, n):
        while len(self.buffer) < n:
            if not self.left:
                raise SetupError("the installer is damaged (a data chunk ends early)")
            data = self.f.read(min(self.left, 1 << 18))
            if not data:
                raise SetupError("the installer is cut short")
            self.left -= len(data)
            if self.decompressor is None:
                self.decompressor = self.start(data)
                data = self.leading
            self.buffer += self.decompressor.decompress(data) if self.decompressor is not _STORED else data

    def start(self, data):
        """-> the decompressor for the chunk's method (its leading property bytes taken from data)"""
        self.leading = data
        if self.method == "stored":
            return _STORED
        if self.method == "zlib":
            return zlib.decompressobj()
        if self.method == "bzip2":
            return bz2.BZ2Decompressor()
        if self.method == "lzma1":
            self.leading = data[5:]
            return lzma1(data[:5])
        p = data[0]                                   # lzma2: its one property byte, the dictionary's size
        if p > 40:
            raise SetupError("the installer is damaged (bad LZMA2 properties)")
        self.leading = data[1:]
        dictionary = 0xFFFFFFFF if p == 40 else (2 | (p & 1)) << (p // 2 + 11)
        return lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[dict(id=lzma.FILTER_LZMA2, dict_size=dictionary)])

    def read(self, n):
        self.fill(n)
        piece = bytes(self.buffer[:n])
        del self.buffer[:n]
        self.pos += n
        return piece

    def skip_to(self, offset):
        if offset < self.pos:
            raise SetupError("the installer's files overlap in its data")
        while self.pos < offset:
            self.read(min(offset - self.pos, 1 << 20))


_STORED = object()
_CALL = re.compile(rb"[\xe8\xe9]")


def undo_call_filter(data):
    """a program's code as it was: Inno Setup (5.3.9 and later) stores the addresses of its CALL and JMP
    instructions made absolute, for a better compression, and flips the high byte of a backward one"""
    out = bytearray(data)
    i = 0
    while True:
        m = _CALL.search(out, i)
        if not m:
            break
        i = m.end()                                   # (the bytes read so far)
        if 0x10000 - ((i - 1) % 0x10000) < 5:         # an instruction across 64 KiB blocks is left as it is
            continue
        if i + 4 > len(out):
            break
        if out[i + 3] in (0x00, 0xFF):
            rel = (out[i] | out[i + 1] << 8 | out[i + 2] << 16) - ((i + 4) & 0xFFFFFF)
            out[i:i + 3] = (rel & 0xFFFFFF).to_bytes(3, "little")
            if rel & 0x800000:
                out[i + 3] ^= 0xFF
        i += 4
    return bytes(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="command", required=True)
    listing = sub.add_parser("list")
    listing.add_argument("setup")
    extract = sub.add_parser("extract")
    extract.add_argument("setup")
    extract.add_argument("dest")
    for p in (listing, extract):
        p.add_argument("--components", help="the components chosen, by their names, with commas (all when not given)")
        p.add_argument("--language", help="the setup's language, by its name in the installer (e.g. en)")
    a = ap.parse_args()
    components = a.components.split(",") if a.components else None
    try:
        installer = Installer(a.setup)
        if a.command == "list":
            files = installer.files(components, a.language)
            for name, e in sorted(files.items()):
                print(f"{e.location.size:12d}  {'/'.join(e.parts)}")
            print(f"Inno Setup {'.'.join(map(str, installer.version))}, {installer.compression}: {len(files)} files, "
                  f"{sum(e.location.size for e in files.values()) / 1e6:.0f} MB")
        else:
            def show(count, files, done, total, name):
                print(f"\r{done * 100 // max(total, 1):3d}%  {name[:70]:70s}", end="", flush=True)
            installer.extract(a.dest, components, a.language, show)
            print(f"\nextracted into {a.dest}")
    except SetupError as e:
        print(e, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
