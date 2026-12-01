"""The game's language strings as a C++ table, generated from Language.rc's STRINGTABLE blocks.

Two games (tools/game_switch.py): src/Empire Earth/Language/Language.rc holds Empire Earth's
resources. Art of Conquest's are its differences, src/Art of Conquest/Empire Earth/Language/Language.rc: a string
there replaces the base game's string of that id or adds one, an empty string takes the base game's string out, and
its other resources (a dialog) are added. While that file exists the table carries both games, each differing string
on its own line: EE_BASE_ONLY(...) for Empire Earth's text, EE_AOC_ONLY(...) for Art of Conquest's. Without it the
table is Empire Earth's alone (what tools/game_switch.py strip leaves of the table, to the byte).

  python -I tools/lang_strings.py            writes src/Empire Earth/Language/LanguageStrings.cpp and LanguageKeys.cpp
  python -I tools/lang_strings.py --check    fails when those files are not what Language.rc gives (build.py runs it)
  python -I tools/lang_strings.py --check-res FILE.res
                                             also compares the table with the string tables rc.exe compiled
  python -I tools/lang_strings.py --keyed Language.dll --game ee|aoc --out DIR
                                             a retail Language.dll's strings as a mod's keyed file (below), under
                                             build/ only: DIR/Strings/<language>.txt

UResourceFile::GetString used to read them with LoadStringA from the exe's resources (Language.dll's, linked in);
the table holds exactly what LoadStringA returned on a Western Windows: each UTF-16 string converted to the ANSI code
page 1252 (characters it lacks become '?', WideCharToMultiByte's default), with an empty string counting as missing
(LoadStringA returns 0 for it). The table's language is the script's LANGUAGE statement (MAKELANGID). Strings are
sorted by id for a binary search. The same table serves every system, so the POSIX game needs no resource reader.

Every string has a key, made from its name by one rule: its name in include/ee/EEStringIDs.h without IDS_, in lower
case (IDS_NEXT_GRAPH -> next_graph); a string the header has no name for is named as the header names a text it
cannot name, IDS_0x<its id in hex> (0x7d47). A game's name of an id is the header's enumerator of that game's value
(the enumerators are the texts with another id in each game), else its #define (the header's numbers are Art of
Conquest's: where Empire Earth's string of an id is an enumerator's, the #define of that id names Art of Conquest's
string there). The header's names are made from Art of Conquest's English text, which each name's comment shows: a
#define whose comment is not Empire Earth's text of its id (their letters and digits, the comment's up to its "...")
names another text than the base game's, so the string is named, in both games, from Empire Earth's text as the header
names a text: its first 6 words (a, an, the left out; an apostrophe joins), in upper case, joined by _, with _<its id
in hex> when the header has the name; IDS_0x<its id in hex> for a text without a letter. Art of Conquest's text of
that string is an edit of the base game's (--keyed). The block names after "ranges indexed by the code" name no
string. The ids stay the game's own: the
keys are a second table, LanguageKeys.cpp, sorted by key, which the mods find a string's id in (Mods/EEModStrings.cpp).

A mod gives texts by key in one UTF-8 file per language, Strings/<language>.txt in its folder (the language as 4 hex
digits, 0409 for English, as EmpireEarthGold's Strings files): a line `key = text`, `\\n` a line break, `\\\\` a
backslash, a line starting with ; a comment; the text is all that follows "= " up to the line's end. --keyed makes
that file from a retail Language.dll: an input converted on the way in. The dll's ids are its game's (--game), read
through that game's keys; the file holds the strings whose text is not the base game's text of that key (all of a
localized dll's; Art of Conquest's new and changed ones, not its moved ones).
"""
import argparse
import os
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
RC = ROOT / "src" / "Empire Earth" / "Language" / "Language.rc"
sys.path.insert(0, str(ROOT / "tools"))
import ee   # noqa: E402  (where Art of Conquest's tree is: src/, or mods/ once the switch is stripped)
AOC_RC = ee.AOC_SRC / "Empire Earth" / "Language" / "Language.rc"
OUT = ROOT / "src" / "Empire Earth" / "Language" / "LanguageStrings.cpp"
KEYS_OUT = ROOT / "src" / "Empire Earth" / "Language" / "LanguageKeys.cpp"
NAMES = ROOT / "include" / "ee" / "EEStringIDs.h"
ENTRY = re.compile(r'^\s*(-?\d+|0x[0-9a-fA-F]+)\s*,\s*L?"((?:[^"]|"")*)"\s*$')
DEFINE = re.compile(r"^#define (IDS_\w+)[ \t]+(\d+)\b[ \t]*(?://[ ]?(.*))?$", re.M)
ENUM = re.compile(r"^enum \{ (IDS_\w+) = (?:EE_AOC_VALUE\((\d+), (\d+)\)|(\d+)) \};", re.M)
DEFINE_NAME = re.compile(r"^(?:#define|enum \{) (IDS_\w+)", re.M)
NAME_WORDS, NAME_LEFT_OUT = 6, {"a", "an", "the"}
RANGES = "// ranges indexed by the code"


def unescape(s):
    """An rc string literal's body -> its text (rc.exe's escapes: "" \\n \\t \\r \\a \\\\ \\" \\xHHHH \\ooo)."""
    out, i = [], 0
    while i < len(s):
        c = s[i]
        if c == '"' and s[i + 1:i + 2] == '"':
            out.append('"')
            i += 2
        elif c == "\\" and i + 1 < len(s):
            n = s[i + 1]
            if n in "nrtab\\\"":
                out.append({"n": "\n", "r": "\r", "t": "\t", "a": "\a", "b": "\b", "\\": "\\", '"': '"'}[n])
                i += 2
            elif n in "xX":
                m = re.match(r"[0-9a-fA-F]{1,4}", s[i + 2:])
                out.append(chr(int(m.group(0), 16)))
                i += 2 + len(m.group(0))
            elif n in "01234567":
                m = re.match(r"[0-7]{1,3}", s[i + 1:])
                out.append(chr(int(m.group(0), 8)))
                i += 1 + len(m.group(0))
            else:
                out.append(n)
                i += 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def parse_rc(path=RC):
    """-> (language id, {id: text})"""
    text = path.read_text(encoding="utf-8")
    m = re.search(r"^LANGUAGE\s+(0x[0-9a-fA-F]+|\d+)\s*,\s*(0x[0-9a-fA-F]+|\d+)", text, re.M)
    language = (int(m.group(2), 0) << 10) | int(m.group(1), 0) if m else 0x409
    strings, inside = {}, False
    lines = text.splitlines()
    for i, line in enumerate(lines):
        s = line.strip()
        if s == "STRINGTABLE":
            inside = None
            continue
        if inside is None and s == "BEGIN":
            inside = True
            continue
        if inside and s == "END":
            inside = False
            continue
        if inside:
            e = ENTRY.match(line)
            if not e:
                sys.exit(f"{path.name}:{i + 1}: not a string entry: {line!r}")
            sid = int(e.group(1), 0) & 0xffff
            if sid in strings:
                sys.exit(f"{path.name}:{i + 1}: string {sid} twice")
            strings[sid] = unescape(e.group(2))
    return language, strings


def game_strings():
    """-> (language id, Empire Earth's {id: text}, Art of Conquest's {id: text} or None without its file)"""
    language, base = parse_rc()
    base = {k: v for k, v in base.items() if v}
    if not AOC_RC.exists():
        return language, base, None
    aoc = dict(base)
    for sid, text in parse_rc(AOC_RC)[1].items():
        if text:
            aoc[sid] = text
        else:
            aoc.pop(sid, None)
    return language, base, aoc


def key_of(name):
    """A string's name in EEStringIDs.h -> its key (the one rule)"""
    return name[len("IDS_"):].lower()


def letters(text):
    """A text's letters and digits, in lower case (what tells whether a name's text is a string's)"""
    return re.sub(r"[^0-9a-z]", "", text.lower())


def text_name(text, sid):
    """A text -> the name the header makes of it (the module's doc)"""
    words = re.findall(r"[0-9A-Za-z]+", re.sub("['’]", "", text))
    words = [w for w in words if w.lower() not in NAME_LEFT_OUT][:NAME_WORDS]
    if not re.search(r"[A-Za-z]", "".join(words)):
        return "IDS_0x%X" % sid
    return "IDS_" + "_".join(words).upper()


def string_names():
    """EEStringIDs.h's names of strings -> [(name, Empire Earth's id, Art of Conquest's id, is an enumerator)], a
    #define that names another text than Empire Earth's of its id named from Empire Earth's text (the module's doc)"""
    text = NAMES.read_text(encoding="utf-8")
    text = text[:text.index(RANGES)]
    _, base = parse_rc()
    names = []
    for m in ENUM.finditer(text):
        sid = int(m.group(2) or m.group(4))
        names.append((m.group(1), sid, int(m.group(3)) if m.group(3) else sid, True))
    held = {sid for _, sid, _, _ in names}   # (an enumerator names Empire Earth's string of that id)
    defines, other = [], set()
    for m in DEFINE.finditer(text):
        name, sid, shown = m.group(1), int(m.group(2)), (m.group(3) or "").rstrip()
        shown = letters(re.sub(r"\\[ntr]", " ", shown[:-3] if shown.endswith("...") else shown))
        other_text = base.get(sid) and sid not in held and not name.startswith("IDS_0x") \
            and not letters(base[sid]).startswith(shown)
        defines.append((name, sid, other_text))
        if other_text:
            other.add(name)
    taken = set(DEFINE_NAME.findall(text)) - other   # (the names the strings keep)
    for name, sid, other_text in defines:
        if other_text:
            name = text_name(base[sid], sid)
            if name in taken:
                name += "_%X" % sid
            taken.add(name)
        names.append((name, sid, sid, False))
    return names


def game_keys(strings, game):
    """A game's strings {id: text} -> {id: key}; game 0 for Empire Earth's ids, 1 for Art of Conquest's"""
    by_id = {}
    for name, *ids, is_enum in string_names():
        by_id.setdefault(ids[game], []).append((not is_enum, name))
    keys = {}
    for sid in strings:
        named = sorted(by_id.get(sid, []))
        if len(named) > 1 and named[0][0] == named[1][0]:
            sys.exit(f"{NAMES.name}: string {sid} has two names, {named[0][1]} and {named[1][1]}")
        keys[sid] = key_of(named[0][1]) if named else key_of("IDS_0x%X" % sid)
    seen = {}
    for sid, key in sorted(keys.items()):
        if key in seen:
            sys.exit(f"{NAMES.name}: the key {key} names the strings {seen[key]} and {sid}")
        seen[key] = sid
    return keys


def rc_literal(text):
    out = []
    for c in text:
        if c == '"':
            out.append('""')
        elif c in "\\\n\r\t":
            out.append({"\\": "\\\\", "\n": "\\n", "\r": "\\r", "\t": "\\t"}[c])
        elif 0x20 <= ord(c) < 0x7f:
            out.append(c)
        else:
            out.append("\\x%04x" % ord(c))
    return 'L"' + "".join(out) + '"'


def aoc_rc(out):
    """Art of Conquest's whole resource script, put together from the two files -> its path below out."""
    _, _, aoc = game_strings()
    base, over = RC.read_text(encoding="utf-8"), AOC_RC.read_text(encoding="utf-8")
    head = base[:base.index("STRINGTABLE")]
    more = "".join(l + "\n" for l in over[:over.index("STRINGTABLE")].splitlines() if not l.startswith("//")).strip("\n")
    blocks = {}
    for sid in sorted(aoc):
        blocks.setdefault(sid >> 4, []).append("    %d, %s\n" % (sid, rc_literal(aoc[sid])))
    text = head + (more + "\n\n" if more else "") + "\n".join("STRINGTABLE\nBEGIN\n" + "".join(b) + "END\n" for b in blocks.values())
    path = pathlib.Path(out) / "Language.rc"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")
    return path


def parse_res(path):
    """The RT_STRING entries of a compiled .res -> {id: text}"""
    data = pathlib.Path(path).read_bytes()
    strings, pos = {}, 0
    while pos + 8 <= len(data):
        size, header = struct.unpack_from("<II", data, pos)
        p = pos + 8

        def ordinal_or_name(p):
            if struct.unpack_from("<H", data, p)[0] == 0xffff:
                return struct.unpack_from("<H", data, p + 2)[0], p + 4
            q = p
            while struct.unpack_from("<H", data, q)[0]:
                q += 2
            return data[p:q].decode("utf-16-le"), q + 2
        rtype, p = ordinal_or_name(p)
        name, p = ordinal_or_name(p)
        body = pos + header
        if rtype == 6 and isinstance(name, int):
            q = body
            for k in range(16):
                n = struct.unpack_from("<H", data, q)[0]
                if n:
                    strings[((name - 1) << 4) | k] = data[q + 2:q + 2 + 2 * n].decode("utf-16-le")
                q += 2 + 2 * n
        pos = (body + size + 3) & ~3
    return strings


def ansi(text):
    return text.encode("cp1252", errors="replace")


def c_literal(b):
    out = []
    for x in b:
        c = chr(x)
        if c == "\\":
            out.append("\\\\")
        elif c == '"':
            out.append('\\"')
        elif c == "\n":
            out.append("\\n")
        elif c == "\t":
            out.append("\\t")
        elif c == "\r":
            out.append("\\r")
        elif 0x20 <= x < 0x7f and c != "?":   # '?' escaped: no trigraphs
            out.append(c)
        else:
            out.append(f"\\{x:03o}")
    return '"' + "".join(out) + '"'


def generate():
    language, base, aoc = game_strings()
    if ee.STRIPPED:   # (one game: what the strip leaves of the table)
        aoc = None
    count = str(len(base)) if aoc is None or len(aoc) == len(base) else f"EE_AOC_VALUE({len(base)}, {len(aoc)})"
    lines = ["// GENERATED by tools/lang_strings.py from Language.rc: do not edit (python -I tools/lang_strings.py).",
             "// The language strings UResourceFile::GetString returns (what LoadStringA gave on a Western Windows:",
             "// code page 1252), sorted by id.",
             "#include <windows.h>",
             "",
             '#include "lle/LowLevelEngineCore.h"',
             '#include "lle/UResourceStrings.h"',
             "",
             f"extern const unsigned short gResourceStringsLanguage = 0x{language:x};",
             f"extern const unsigned long gResourceStringCount = {count};",
             "extern const UResourceString gResourceStrings[] = {"]
    for sid in sorted(set(base) | set(aoc or {})):
        b, a = base.get(sid), (aoc if aoc is not None else base).get(sid)
        if a == b:
            lines.append(f"    {{{sid}, {c_literal(ansi(b))}}},")
            continue
        if b is not None:
            lines.append(f"    EE_BASE_ONLY({{{sid}, {c_literal(ansi(b))}}},)")
        if a is not None:
            lines.append(f"    EE_AOC_ONLY({{{sid}, {c_literal(ansi(a))}}},)")
    lines.append("};")
    return "\n".join(lines) + "\n"


def generate_keys():
    _, base, aoc = game_strings()
    if ee.STRIPPED:   # (one game: what the strip leaves of the table)
        aoc = None
    base_keys = {k: sid for sid, k in game_keys(base, 0).items()}
    aoc_keys = {k: sid for sid, k in game_keys(aoc, 1).items()} if aoc is not None else base_keys
    count = str(len(base_keys)) if len(aoc_keys) == len(base_keys) \
        else f"EE_AOC_VALUE({len(base_keys)}, {len(aoc_keys)})"
    lines = ["// GENERATED by tools/lang_strings.py from Language.rc and ee/EEStringIDs.h: do not edit (python -I",
             "// tools/lang_strings.py). The language strings' keys (a string's name in ee/EEStringIDs.h without IDS_, in",
             "// lower case; 0x<its id in hex> where it has none; made from Empire Earth's text where the header's name",
             "// is another text's: tools/lang_strings.py) and their ids, sorted by key: the mods name a string by its",
             "// key (Mods/EEModStrings.cpp).",
             "#include <windows.h>",
             "",
             '#include "lle/LowLevelEngineCore.h"',
             '#include "lle/UResourceStrings.h"',
             "",
             f"extern const unsigned long gResourceStringKeyCount = {count};",
             "extern const UResourceStringKey gResourceStringKeys[] = {"]
    for key in sorted(set(base_keys) | set(aoc_keys)):
        b, a = base_keys.get(key), aoc_keys.get(key)
        if a == b:
            lines.append(f'    {{"{key}", {b}}},')
        elif a is not None and b is not None:
            lines.append(f'    {{"{key}", EE_AOC_VALUE({b}, {a})}},')
        elif b is not None:
            lines.append(f'    EE_BASE_ONLY({{"{key}", {b}}},)')
        else:
            lines.append(f'    EE_AOC_ONLY({{"{key}", {a}}},)')
    lines.append("};")
    return "\n".join(lines) + "\n"


def parse_dll(path):
    """A Language.dll's RT_STRING resources -> {language id: {id: text}} for each language its blocks name (a neutral
    one, primary language 0, only when it names no other): of a retail dll, its one language; of one a patch or an
    edition has added blocks to in another (an English install's of 0x409 and 0x809, or of 0x409 and neutral), each of
    them. Each language's strings are every block as Windows' resource loader finds it for that language: the block in
    that language, else in one of its primary language, else a neutral one, else US English's, else the block's first,
    so that each language has all the dll's strings. An empty string counts as missing, as LoadStringA has it"""
    data = pathlib.Path(path).read_bytes()
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        sys.exit(f"{path}: not a Windows module")
    sections, optional = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    magic = struct.unpack_from("<H", data, pe + 24)[0]
    directory = pe + 24 + (96 if magic == 0x10b else 112) + 2 * 8   # the resource directory's entry
    rva = struct.unpack_from("<I", data, directory)[0]
    table = pe + 24 + optional
    for i in range(sections):
        vsize, vaddr, raw_size, raw = struct.unpack_from("<IIII", data, table + 40 * i + 8)
        if vaddr <= rva < vaddr + max(vsize, raw_size):
            root = raw + rva - vaddr
            break
    else:
        sys.exit(f"{path}: no resources")

    def entries(at):
        named, ids = struct.unpack_from("<HH", data, root + at + 12)
        for k in range(named + ids):
            name, offset = struct.unpack_from("<II", data, root + at + 16 + 8 * k)
            yield name, offset

    languages = {}   # {language id: {block: {id: text}}}
    for rtype, offset in entries(0):
        if rtype != 6:
            continue
        for block, offset2 in entries(offset & 0x7fffffff):
            for language, offset3 in entries(offset2 & 0x7fffffff):
                data_rva, size = struct.unpack_from("<II", data, root + offset3)
                q = root + data_rva - rva
                texts = languages.setdefault(language, {}).setdefault(block, {})
                for k in range(16):
                    n = struct.unpack_from("<H", data, q)[0]
                    texts[((block - 1) << 4) | k] = data[q + 2:q + 2 + 2 * n].decode("utf-16-le")
                    q += 2 + 2 * n
    if not languages:
        sys.exit(f"{path}: no strings")

    def found(language, block):
        names = [n for n in languages if block in languages[n]]
        for match in (lambda n: n == language, lambda n: n & 0x3ff == language & 0x3ff, lambda n: n & 0x3ff == 0,
                      lambda n: n == 0x409, lambda n: True):
            for n in names:
                if match(n):
                    return languages[n][block]

    named = [n for n in languages if n & 0x3ff != 0] or list(languages)
    blocks = sorted({block for texts in languages.values() for block in texts})
    out = {}
    for language in named:
        strings = {}
        for block in blocks:
            strings.update(found(language, block))
        out[language] = {k: v for k, v in strings.items() if v}
    return out


def keyed_line(key, text, number=None):
    """A line of a mod's Strings file; with number, the string's own number (key #number = text: EEModStrings.cpp)"""
    name = key if number is None else "%s #%d" % (key, number)
    return name + " = " + text.replace("\\", "\\\\").replace("\n", "\\n")


GET_STRING = re.compile(r"\bGetString\s*\(\s*(0x[0-9a-fA-F]+|\d+)\s*[,)]")
IDS_NAME = re.compile(r"\bIDS_\w+")


def string_ranges():
    """EEStringIDs.h's ranges indexed by the code -> {its name (_FIRST or _BASE): (Art of Conquest's first id it may
    give, the id past its last)}: a _FIRST range is _COUNT strings from _FIRST; a _BASE range is indexed from above
    _BASE by an index the code has (the civilization powers' from 0x26), so the window is _BASE .. _BASE + _COUNT + 0x40"""
    text = NAMES.read_text(encoding="utf-8")
    text = text[text.index(RANGES):]
    values = {}
    for m in re.finditer(r"^#define (IDS_\w+) (\d+)", text, re.M):
        values[m.group(1)] = int(m.group(2))
    for m in re.finditer(r"^enum \{ (IDS_\w+) = EE_AOC_VALUE\((\d+), (\d+)\) \};", text, re.M):
        values[m.group(1)] = int(m.group(3))   # (Art of Conquest's)
    out = {}
    for name, value in values.items():
        stem, _, kind = name.rpartition("_")
        count = values.get(stem + "_COUNT")
        if kind in ("FIRST", "BASE") and count is not None:
            out[name] = (value, value + count) if kind == "FIRST" else (value, value + count + 0x40)
    return out


def asked_by_number(tree=None):
    """The ids of Art of Conquest's strings that its texts and its mod's native module ask for by number (every IDS_
    name of its tree's code, comments set aside, by Art of Conquest's id of that name; every id of a range of the code
    whose _FIRST or _BASE it names, string_ranges; and every literal id given to a GetString) -> a set of ids. Its own
    string tables (Language.rc, a header of the names) are not code."""
    tree = pathlib.Path(tree or ee.AOC_SRC)
    by_name = {name: aoc for name, _, aoc, _ in string_names()}
    ranges = string_ranges()
    ids = set()
    for path in tree.rglob("*"):
        if path.suffix.lower() not in (".cpp", ".h", ".c") or path.name in ("EEStringIDs.h",):
            continue
        text = path.read_text(encoding="latin-1")
        text = re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.S)
        for name in IDS_NAME.findall(text):
            if name in by_name:
                ids.add(by_name[name])
            if name in ranges:
                ids.update(range(*ranges[name]))
        for value in GET_STRING.findall(text):
            ids.add(int(value, 0))
    return ids


def write_keyed(dll, game, out, numbered=()):
    """A retail Language.dll's strings (game: whose ids they are, "ee" or "aoc") -> out/Strings/<language>.txt for each
    language it has, the strings whose text is not the base game's of that key, in the dll's order of ids -> [(a file,
    its line count)]"""
    source = (f"{pathlib.Path(dll).resolve()} ({game}): private, the text of that file (an install's, which a mod "
              "there may have changed)")
    return [write_keyed_strings(language, strings, game, out, source, numbered)
            for language, strings in sorted(parse_dll(dll).items())]


def write_keyed_strings(language, strings, game, out, source, numbered=()):
    """The same of a game's strings ({id: text}, game: whose ids they are) in a language, read from source (said in the
    file's first line), the strings of numbered that the one exe's table has not with their own numbers (key #number =
    text: what the game's or a mod's code asks for by number) -> the file and its line count"""
    out = pathlib.Path(out).resolve()
    if not out.is_relative_to(ROOT / "build") and out.is_relative_to(ROOT):
        sys.exit(f"{out} is inside the repository: what is made from a game's files goes under build/ only")
    keys = game_keys(strings, 1 if game == "aoc" else 0)
    _, base, _ = game_strings()
    base = {k: base[sid] for sid, k in game_keys(base, 0).items()}
    exe_ids = set(game_strings()[1])
    lines = [keyed_line(keys[sid], strings[sid], sid if sid in numbered and sid not in exe_ids else None)
             for sid in sorted(strings) if base.get(keys[sid]) != strings[sid]]
    path = out / "Strings" / ("%04x.txt" % language)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(f"; made by tools/lang_strings.py --keyed from {source}\n"
                    + "".join(l + "\n" for l in lines), encoding="utf-8", newline="\r\n")
    return path, len(lines)


def write_retail(out):
    """The build's step: the retail installs' Language.dll ($EE_BASE_GAME_DIR, $EE_GAME_DIR, else the installs of
    tools/eemodel/sources.py) as keyed files, out/<game>/Strings/<language>.txt; an install that is not there is said
    and left"""
    sys.path.insert(0, str(ROOT / "tools" / "eemodel"))
    import sources
    for game, folder in (("ee", os.environ.get("EE_BASE_GAME_DIR") or sources.BASE),
                         ("aoc", os.environ.get("EE_GAME_DIR") or sources.AOC)):
        dll = pathlib.Path(folder) / "Language.dll"
        if not dll.is_file():
            print(f"--- strings: no {dll}: {game}'s keyed strings not made", flush=True)
            continue
        for path, count in write_keyed(dll, game, pathlib.Path(out) / game):
            print(f"--- strings: {path} ({count} texts by key, from {dll})", flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--check-res", type=pathlib.Path)
    ap.add_argument("--keyed", type=pathlib.Path, metavar="LANGUAGE_DLL")
    ap.add_argument("--game", choices=["ee", "aoc"])
    ap.add_argument("--out", type=pathlib.Path)
    a = ap.parse_args()
    if a.keyed:
        if not a.game or not a.out:
            sys.exit("--keyed takes --game (whose ids the dll has) and --out")
        for path, count in write_keyed(a.keyed, a.game, a.out):
            print(f"wrote {path}: {count} texts by key")
        return
    text, keys = generate(), generate_keys()
    if a.check_res:
        _, rc, _ = game_strings()
        res = parse_res(a.check_res)
        bad = [k for k in sorted(set(rc) | set(res)) if rc.get(k) != res.get(k)]
        if bad:
            sys.exit(f"{len(bad)} strings differ from {a.check_res}: first {bad[:10]}")
        print(f"{len(rc)} strings equal to {a.check_res.name}'s")
    if a.check:
        for path, want in ((OUT, text), (KEYS_OUT, keys)):
            have = path.read_bytes().decode("latin-1") if path.exists() else ""
            if have != want:
                sys.exit(f"{path} is stale: run python -I tools/lang_strings.py")
        return
    if not a.check_res:
        for path, want in ((OUT, text), (KEYS_OUT, keys)):
            path.write_bytes(want.encode("latin-1"))
            print(f"wrote {path}")


if __name__ == "__main__":
    main()
