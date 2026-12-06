"""The network messages' wire members: a check, by reading source, of what a message's bytes depend on.

  python -I tools/wire_check.py check [--aoc]     every message's wire members, sizes and order (exit 1 on a failure)
  python -I tools/wire_check.py list [--aoc]      the table: per message, its members on the wire with their types,
                                                  and what its bytes depend on

A message (the engine's, src/Low-Level Engine/Network Engine/NEMessage.cpp; the game's,
src/Empire Earth/Communications/EEMessage.cpp; the mod layer's, src/Empire Earth/Mods/EEModJoin.cpp,
EEModCivilizationTags.cpp and EEModSyncGame.cpp, which a game sends only to our own players; with --aoc also Art of Conquest's own,
src/Art of Conquest/Empire Earth/Communications/EEMessage.cpp) is written by its ExportMessage and read by its
ImportMessage, member by member with memcpy(..., sizeof(member)), strings by their Export / Import (UWideString: a
4-byte length, the bytes, a 2-byte end: no wchar_t on the wire). `check` reads each member's declared type in the
message headers (include/lle/NEMessage.h, include/ee/EEMessage.h, Art of Conquest's EEMessageAoC.h) and wants

  - a member written with memcpy(..., sizeof(member)) of a type of fixed width: unsigned char, char, bool, short,
    unsigned short, int32_t, uint32_t, float, an array of them, or a plain struct of floats with no virtual method
    (GE2DPoint, GEVector: read from their headers). A `long` (4 bytes on Windows, 8 on Linux and macOS), a pointer,
    size_t or anything else is a failure;
  - a loop's local (a count, an element) declared with such a type in the function;
  - ImportMessage reading the members ExportMessage writes, in the same order (EEMChangeFormation writes mB14 and does
    not read it: retail's own, kept);
  - where ExportSize returns a constant (no string, no loop): 4 (the header) + the members' sizes equals it. A size
    that is EE_AOC_VALUE(a, b) is checked with the game's own value (a without --aoc) and listed as Art of Conquest's
    width.

What it does not check. A memcpy whose length is not a sizeof (a compressed unit list, a whole nested message's
bytes) is taken as a run of bytes, the same on every data model, without looking at what the member's type is. It
does not check the bytes against retail's game (no capture is compared). It does not read the WON lobby's buffers
(LobbyModel.cpp, EELobbyGame.cpp and EEWonNetGameInfo, which a retail join also depends on): those were checked by
reading only (their AppendLong / ReadLong take and give an int32_t, EEWonNetGameInfo's counts are uint32_t). The
compiler's own sizes were compared with these once by a probe compiled for the three data models, which is not in
the repository.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
AOC = '--aoc' in sys.argv
# (the mod layer's own messages are declared in their units: the host's settings, a civilization's tags)
JOIN = ROOT / 'src/Empire Earth/Mods/EEModJoin.cpp'
TAGS = ROOT / 'src/Empire Earth/Mods/EEModCivilizationTags.cpp'
FILES = ROOT / 'src/Empire Earth/Mods/EEModSyncGame.cpp'
HEADERS = [ROOT / 'include/lle/NEMessage.h', ROOT / 'include/ee/EEMessage.h', JOIN, TAGS, FILES]
UNITS = [ROOT / 'src/Low-Level Engine/Network Engine/NEMessage.cpp', ROOT / 'src/Empire Earth/Communications/EEMessage.cpp',
         JOIN, TAGS, FILES]
if AOC:
    HEADERS.append(ROOT / 'src/Art of Conquest/include/ee/EEMessageAoC.h')
    UNITS.append(ROOT / 'src/Art of Conquest/Empire Earth/Communications/EEMessage.cpp')
SIZES = {'unsigned char': 1, 'char': 1, 'signed char': 1, 'bool': 1, 'uint8_t': 1, 'int8_t': 1, 'short': 2,
         'unsigned short': 2, 'int16_t': 2, 'uint16_t': 2, 'int32_t': 4, 'uint32_t': 4, 'float': 4}
PLAIN_STRUCTS = {'GE2DPoint': ROOT / 'include/lle/GE2DPoint.h', 'GEVector': ROOT / 'include/lle/GEVector.h'}
KEPT_ASYMMETRY = {('EEMChangeFormation', 'mB14')}


def read(path):
    return path.read_text(encoding='latin-1')


def plain_struct_size(name, path):
    """A struct of float members and no virtual method -> its size, else None"""
    m = re.search(r'^class (?:LLE_API )?%s\s*\{(.*?)^\};' % name, read(path), re.S | re.M)
    if m is None or 'virtual' in m.group(1):
        return None
    members = re.findall(r'^\s+([A-Za-z_][\w ]*?)\s+(m\w+)(?:\s*,\s*(m\w+))*;', m.group(1), re.M)
    if not members or any(t != 'float' for t, *_ in members):
        return None
    return 4 * sum(1 + sum(1 for n in rest if n) for _, _, *rest in members)


for name, path in PLAIN_STRUCTS.items():
    size = plain_struct_size(name, path)
    if size is not None:
        SIZES[name] = size

members, parents = {}, {}
for h in HEADERS:
    for m in re.finditer(r'^class (?:LLE_API )?(\w+)\s*:\s*public (\w+)\s*\{(.*?)^\};', read(h), re.S | re.M):
        cls, parent, body = m.groups()
        parents[cls] = parent
        found = members.setdefault(cls, {})
        for mm in re.finditer(r'^\s+((?:const )?[A-Za-z_][\w:<>, \*]*?[\w>\*])\s+(m\w+)(\[[^\]]*\])?;', body, re.M):
            found[mm.group(2)] = (mm.group(1), mm.group(3))


def member_type(cls, name):
    while cls:
        if name in members.get(cls, {}):
            return members[cls][name]
        cls = parents.get(cls)
    return None


def type_size(type_name, array):
    if type_name not in SIZES:
        return None
    if not array:
        return SIZES[type_name]
    count = array.strip('[]')
    try:
        return SIZES[type_name] * int(count, 0)
    except ValueError:
        return None


def wire_fields(cls, body):
    """The members (and loop locals) a body moves, in order: (name, type, size, is_local)"""
    fields = []
    locals_ = dict((n, t) for t, n in re.findall(r'\b((?:unsigned )?(?:char|short|long)|bool|u?int(?:8|16|32|64)_t|'
                                                 r'float|size_t)\s+(the\w+)\b', body))
    for m in re.finditer(r'memcpy\(([^;]*)\);', body):
        sz = re.search(r'sizeof\(([^()]*)\)\s*$', m.group(1))
        expr = sz.group(1) if sz else ''
        me = re.match(r'this->(m\w+)$', expr.strip())
        if me:
            t = member_type(cls, me.group(1))
            fields.append((me.group(1), t and t[0] + (t[1] or ''), t and type_size(*t), False))
            continue
        ml = re.match(r'(the\w+)$', expr.strip())
        if ml:
            t = locals_.get(ml.group(1))
            fields.append((ml.group(1), t, SIZES.get(t), True))
            continue
        run = m.group(1).rsplit(',', 1)[-1].strip()
        fields.append((run, 'bytes', 'bytes', True))   # (a run of bytes: the same on every data model)
    for m in re.finditer(r'this->(m\w+)\.(?:Export|Import)\(', body):
        fields.append((m.group(1), 'UWideString', 'string', False))
    return fields


rows, failures = [], []
# (with --aoc, a message whose texts Art of Conquest has is checked in its texts, not in the base game's)
replaced = set(re.findall(r'^void (\w+)::(?:ExportMessage|ImportMessage)\(', read(UNITS[-1]), re.M)) if AOC else set()
# (a message's size where its texts' unit has none: Art of Conquest's attack message has the shared one)
sizes = {}
for unit in UNITS:
    for m in re.finditer(r'^unsigned long (\w+)::ExportSize\(\)[^\n]*\n\{(.*?)\n\}', read(unit), re.S | re.M):
        sizes[m.group(1)] = ' '.join(m.group(2).split())
for unit in UNITS:
    text = read(unit)
    bodies = {}
    for m in re.finditer(r'^void (\w+)::(ExportMessage|ImportMessage)\(.*?\n\{(.*?)\n\}', text, re.S | re.M):
        bodies.setdefault(m.group(1), {})[m.group(2)] = m.group(3)
    for cls, fns in sorted(bodies.items()):
        if cls in replaced and unit != UNITS[-1]:
            continue
        out = wire_fields(cls, fns.get('ExportMessage', ''))
        inn = wire_fields(cls, fns.get('ImportMessage', ''))
        notes = []
        for name, t, size, is_local in out + inn:
            if size is None:
                failures.append(f'{cls}: {name} ({t or "type not found"}) has no fixed width on the wire')
        out_names = [f[0] for f in out if (cls, f[0]) not in KEPT_ASYMMETRY and f[1] != 'bytes']
        in_names = [f[0] for f in inn if f[1] != 'bytes']
        if 'ExportMessage' in fns and 'ImportMessage' in fns and out_names != in_names:
            failures.append(f'{cls}: ImportMessage reads {in_names}, ExportMessage writes {out_names}')
        size_text = sizes.get(cls, '')
        aoc = re.search(r'EE_AOC_VALUE\((\d+),\s*(\d+)\)', size_text)
        if aoc:
            notes.append(f'Art of Conquest width ({aoc.group(1)} / {aoc.group(2)} bytes)')
        const = re.fullmatch(r'return (\d+);', size_text)
        expected = int(const.group(1)) if const else None
        if aoc and size_text.startswith('return EE_AOC_VALUE'):
            expected = int(aoc.group(2 if AOC else 1))
        if expected is not None and all(isinstance(f[2], int) for f in out) and not any(f[3] for f in out):
            total = 4 + sum(f[2] for f in out)
            if total != expected:
                failures.append(f'{cls}: 4 + its members = {total} bytes, ExportSize {expected}')
        for name, t, size, is_local in out:
            if t == 'bytes':
                notes.append(f'a run of bytes ({name})')
            if t in PLAIN_STRUCTS:
                notes.append(f'{name} a struct of floats ({size} bytes, no padding)')
        rows.append((unit.parent.name if 'Art of Conquest' not in str(unit) else 'Art of Conquest', cls,
                     ', '.join(f'{n}:{t}' for n, t, _, _ in out), '; '.join(notes)))

if sys.argv[1:2] == ['list']:
    print('unit | message | on the wire, in order (name:type) | depends on')
    for r in rows:
        print(' | '.join(r))
elif sys.argv[1:2] == ['check']:
    for f in failures:
        print('FAIL', f)
    print(f'wire_check: {len(rows)} messages, {len(failures)} failure(s)' + (" (Art of Conquest's too)" if AOC else ''))
    sys.exit(1 if failures else 0)
else:
    print(__doc__)
    sys.exit(2)
