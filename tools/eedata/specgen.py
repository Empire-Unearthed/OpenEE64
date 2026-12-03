"""Generate the table specs (specs.json) from the record structs in the sources plus overlay.py.

Each struct is parsed from its source file (STRUCT_SOURCES) with MSVC x86 natural alignment; its size is checked
against the source's static_assert (or COMMENT_SIZES). Every byte of a record gets a field of one class:

  named   a member the game reads: exported to the text under its source name
  label   the row's name where the game never reads it (a member called mLabel): exported as the text-only
          `label` (written back to the same bytes, so a person can tell the rows apart)
  unused  a member the game never reads (mUnused*, the source's _gap/mUndecoded gaps): not in the text; the
          importer writes overlay.DEFAULTS or zero
  pad     alignment padding: not in the text, zero

Which members the game reads is decided by the sources (tools/eedata/census.py lists every read of every record
member); an exported field must have a real name, never an offset name (checked here).

Field types: s8 u8 s16 u16 s32 u32 f32 bool (one byte), str (char[N], NUL-terminated text), raw (bytes; unused
only), pad, pair_f32 (two floats). count > 1 makes an array (str: N).

Two games (tools/game_switch.py): specs.json describes Empire Earth's tables, specs.aoc.json Art of Conquest's. Each
is made from the sources as that game's build reads them (the switch's line shapes; Art of Conquest's own header of
the same path first) with overlay.py's knowledge of that game. $EE_GAME names the game (Art of Conquest when unset,
like the build).
"""
import json
import os
import pathlib
import re
import struct

import sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import overlay  # noqa: E402
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent))
import ee  # noqa: E402  (where Art of Conquest's tree is)

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
GAME = os.environ.get('EE_GAME', 'aoc')
SPEC_FILES = {'ee': HERE / 'specs.json', 'aoc': HERE / 'specs.aoc.json'}
FORMAT_VERSION = 2

TYPES = {'char': ('s8', 1), 'signed char': ('s8', 1), 'unsigned char': ('u8', 1), 'bool': ('bool', 1),
         'short': ('s16', 2), 'unsigned short': ('u16', 2), 'long': ('s32', 4), 'unsigned long': ('u32', 4),
         'int': ('s32', 4), 'unsigned int': ('u32', 4), 'float': ('f32', 4), 'EECalamityKind': ('s32', 4),
         'int32': ('s32', 4), 'EECivilizationUpgradeValue': ('pair_f32', 8), 'WORD': ('u16', 2),
         'DWORD': ('u32', 4), 'BYTE': ('u8', 1), 'int8_t': ('s8', 1), 'uint8_t': ('u8', 1), 'int16_t': ('s16', 2),
         'uint16_t': ('u16', 2), 'int32_t': ('s32', 4), 'uint32_t': ('u32', 4)}
SIZES = {'s8': 1, 'u8': 1, 'bool': 1, 's16': 2, 'u16': 2, 's32': 4, 'u32': 4, 'f32': 4, 'pair_f32': 8, 'str': 1,
         'raw': 1, 'pad': 1}
EXPORTED = ('named', 'label')
FIELD = re.compile(r'^\s*(?:volatile\s+)?((?:unsigned\s+|signed\s+)?\w+)\s+(\w+)\s*(\[[^\]]+\])?\s*;\s*(?://\s*(.*))?$')
GAP = re.compile(r'^(_gap\w*|_u[0-9A-Fa-f]+|mUndecoded\w*)$')
PADNAME = re.compile(r'^(mPad\w*|_pad\w*)$')
# offset-only or placeholder names: never allowed for a field the text carries
OFFSET_NAME = re.compile(r'^(m[LUCBF][0-9A-Fa-f]{2,3}|mU[0-9a-f]{3}|mUnknown\w*|mBoolPlaceholder\d|u_0x\w+|_\w+)$')


# the game switch's line shapes (tools/game_switch.py), as a struct's source has them
AOC_ONLY = re.compile(r'^(\s*)EE_AOC_ONLY\((.+[;,])\)(\s*(?://.*)?)$')
BASE_ONLY = re.compile(r'^(\s*)EE_BASE_ONLY\((.+[;,])\)(\s*(?://.*)?)$')
AOC_VALUE = re.compile(r'\bEE_AOC_VALUE\((-?[\w.:]+), (-?[\w.:]+)\)')


def source_path(name, game):
    """A struct's source file for a game: Art of Conquest's own header of the path when it has one. None: the game
    has no such source."""
    rel = overlay.STRUCT_SOURCES[name]
    own = ee.AOC_SRC.relative_to(ROOT) / rel   # (src/, or mods/ once the switch is stripped)
    if game == 'aoc' and (ROOT / own).is_file():
        return own.as_posix()
    return rel if (ROOT / rel).is_file() else None


def source_text(name, game):
    """A struct's source as the game's build reads it."""
    text = (ROOT / source_path(name, game)).read_text(encoding='latin-1')
    keep, drop = (AOC_ONLY, BASE_ONLY) if game == 'aoc' else (BASE_ONLY, AOC_ONLY)
    out = []
    for ln in text.split('\n'):
        if drop.match(ln):
            continue
        m = keep.match(ln)
        if m:
            ln = m.group(1) + m.group(2) + m.group(3)
        out.append(AOC_VALUE.sub(lambda v: v.group(2 if game == 'aoc' else 1), ln))
    return '\n'.join(out)


def _eval_size(expr):
    if not re.fullmatch(r'[0-9a-fA-FxX+*/() -]+', expr):
        raise ValueError(f'array size {expr!r}')
    return int(eval(expr.replace('/', '//')))   # literals and arithmetic only (checked above)


def _body(text, name):
    m = re.search(r'struct\s+' + name + r'\s*\{', text)
    if not m:
        raise SystemExit(f'struct {name} not found')
    i = j = m.end()
    depth = 1
    while depth:
        depth += {'{': 1, '}': -1}.get(text[j], 0)
        j += 1
    return text[i:j - 1]


def source_fields(name, game):
    """[(offset, type, source name, count, comment)] of a source struct, x86 natural layout, with pad entries."""
    text = source_text(name, game)
    out, off, maxal, depth = [], 0, 1, 0
    for ln in _body(text, name).split('\n'):
        s = ln.strip()
        if depth:   # inside an inline member function body
            depth += s.count('{') - s.count('}')
            continue
        if '(' in s.split('//')[0]:
            depth = max(0, s.count('{') - s.count('}'))
            continue
        m = FIELD.match(ln)
        if not m:
            continue
        t, n, arr, cmt = m.groups()
        if t in ('static', 'return', 'class', 'struct', 'virtual'):
            continue
        if t not in TYPES:
            raise SystemExit(f'{name}.{n}: unknown type {t}')
        code, sz = TYPES[t]
        cnt = _eval_size(arr[1:-1]) if arr else 1
        al = 4 if code == 'pair_f32' else sz
        maxal = max(maxal, al)
        if off % al:
            out.append((off, 'pad', None, al - off % al, 'alignment padding'))
            off += al - off % al
        out.append((off, code, n, cnt, (cmt or '').strip()))
        off += sz * cnt
    if off % maxal:
        out.append((off, 'pad', None, maxal - off % maxal, 'tail padding'))
        off += maxal - off % maxal
    return out, off


def static_assert_size(name, game):
    text = source_text(name, game)
    m = re.search(r'static_assert\s*\(\s*sizeof\s*\(\s*' + name + r'\s*\)\s*==\s*(0x[0-9a-fA-F]+|\d+)', text)
    if m:
        return int(m.group(1), 0), 'static_assert'
    if name in overlay.COMMENT_SIZES:
        return overlay.COMMENT_SIZES[name], 'comment'
    return None, None


def _field(name, off, typ, count, cls, comment, member=None):
    return dict(name=name, member=member or name, off=off, type=typ, count=count, cls=cls, comment=comment)


def _split_gap(sname, gname, off, size, out):
    """A source gap: bytes nothing reads."""
    out.append(_field(gname, off, 'raw', size, 'unused', 'unread gap'))


def _classify(sname, n):
    if PADNAME.match(n):
        return 'pad'
    if n == 'mLabel':
        return 'label'
    if n.startswith('mUnused'):
        return 'unused'
    if OFFSET_NAME.match(n):
        raise SystemExit(f'{sname}.{n}: an offset-only name for a field the game reads (name it from its readers, '
                         f'or mUnused* when nothing reads it)')
    return 'named'


def struct_spec(sname, game):
    if sname in overlay.VIRTUAL_STRUCTS:
        fields, off = [], 0
        for n, t, c, cls in overlay.VIRTUAL_STRUCTS[sname]:
            fields.append(_field('label' if cls == 'label' else n, off, t, c, cls, 'layout decoded from the data', n))
            off += SIZES[t] * c
        return dict(name=sname, size=off, source=None, size_check=None, fields=fields, defaults={})
    raw, size = source_fields(sname, game)
    fields = []
    for off, code, n, cnt, cmt in raw:
        if code == 'pad':
            fields.append(_field(f'pad_0x{off:03x}', off, 'pad', cnt, 'pad', cmt))
        elif GAP.match(n):
            _split_gap(sname, n, off, SIZES[code] * cnt, fields)
        else:
            cls = _classify(sname, n)
            if code in ('s8', 'u8') and cnt > 1:
                code = 'str' if code == 's8' and cls in EXPORTED else 'raw'
            if cls == 'pad':
                code = 'pad'
            if code == 'raw' and cls in EXPORTED:
                raise SystemExit(f'{sname}.{n}: a byte array the game reads (declare it with its element type)')
            if cls == 'unused' and code != 'raw':   # an unread member: its bytes only (the type is not the text's)
                cnt, code = cnt * SIZES[code], 'raw'
            fields.append(_field('label' if cls == 'label' else n, off, code, cnt, cls, cmt, n))
    want, how = static_assert_size(sname, game)
    if sname in overlay.FILE_ARRAYS.get(game, {}):   # the file's record: the struct's first bytes, fewer of its last array
        member, count_name, size_name = overlay.FILE_ARRAYS[game][sname]
        text = source_text(sname, game)
        count, file_size = (int(_eval_size(re.search(r'\b' + n + r'\s*=\s*([^;]+);', text).group(1)))
                            for n in (count_name, size_name))
        last = fields[-1]
        if last['member'] != member or count > last['count']:
            raise SystemExit(f'overlay.FILE_ARRAYS: {sname}.{member} is not its last array, or holds fewer than '
                             f'{count}')
        last['count'] = count
        size = last['off'] + SIZES[last['type']] * count
        if size != file_size:
            raise SystemExit(f'overlay.FILE_ARRAYS: {sname}: {count} of {member} make {size} bytes, {size_name} is '
                             f'{file_size}')
        want, how = file_size, size_name
    defaults = {}
    for member, v in overlay.DEFAULTS.get(sname, {}).items():
        f = next((f for f in fields if f['member'] == member), None)
        if f is None:
            raise SystemExit(f'overlay.DEFAULTS: {sname}.{member} is not a member')
        defaults[f['name']] = v
    return dict(name=sname, size=size, source=source_path(sname, game), size_check=[want, how], fields=fields,
                defaults=defaults)


def _bits(f, v):
    """A spec value (int, float, list) -> the field's stored integer(s) (f32 as bits)."""
    if isinstance(v, list):
        return [_bits(f, x) for x in v]
    if f['type'] == 'str':
        return str(v)
    if f['type'] == 'f32':
        return struct.unpack('<I', struct.pack('<f', float(v)))[0]
    return int(v)


def copy_groups(structs):
    """What stats_of / costs_of copies (overlay.COPY_GROUPS): every read field of those structs gets its group (`copy`:
    stat or identity) and its reason (`why`)."""
    for sname, s in structs.items():
        groups = overlay.COPY_GROUPS.get(sname)
        if groups is None:
            continue
        for f in s['fields']:
            if f['cls'] != 'named':   # (a text-only label is the row's name to a person: no group)
                continue
            if f['member'] not in groups:
                raise SystemExit(f'overlay.COPY_GROUPS: {sname}.{f["member"]} has no group (stat or identity)')
            f['copy'], f['why'] = groups[f['member']]


def generate(game=None):
    game = game or GAME
    game_tables = {n: t for n, t in overlay.TABLES.items() if game == 'aoc' or n not in overlay.AOC_TABLES}
    holes = overlay.AOC_HOLES if game == 'aoc' else overlay.HOLES
    row_names = overlay.ROW_NAMES if game == 'aoc' else {}
    row_fields = overlay.ROW_FIELDS if game == 'aoc' else {}
    structs = {}
    for t in game_tables.values():
        if t['struct'] not in structs:
            structs[t['struct']] = struct_spec(t['struct'], game)
    for s in structs.values():   # every byte covered exactly once, names unique
        o = 0
        names = set()
        for f in s['fields']:
            assert f['off'] == o, (s['name'], f)
            assert f['name'] not in names, (s['name'], f['name'])
            names.add(f['name'])
            o += SIZES[f['type']] * f['count']
        assert o == s['size'], s['name']
    copy_groups(structs)
    tables = {}
    for name, t in game_tables.items():
        t = dict(t)
        st = structs[t['struct']]
        byname = {f['name']: f for f in st['fields']}
        hole = {}
        for k, v in holes.get(name, {}).items():
            if k not in byname or byname[k]['cls'] not in EXPORTED:
                raise SystemExit(f'overlay.HOLES: {name}.{k} is not a field the text carries')
            hole[k] = _bits(byname[k], v)
        t['hole'] = hole
        if name in row_fields:
            t['row_fields'] = {str(k): v for k, v in row_fields[name].items()}
        tables[name] = t
    return dict(format=FORMAT_VERSION, generator='tools/eedata/specgen.py', tables=tables,
                row_names={t: {str(k): v for k, v in r.items()} for t, r in row_names.items()},
                structs=structs)


def dumps(spec):
    return (json.dumps(spec, indent=1, sort_keys=False) + '\n').encode('utf-8')


def load(game=None):
    return json.loads(SPEC_FILES[game or GAME].read_bytes())


if __name__ == '__main__':
    for game, path in SPEC_FILES.items():
        path.write_bytes(dumps(generate(game)))
        print(f'-> {path}')
