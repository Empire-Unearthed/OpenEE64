"""Cross-build differential (TEST ONLY): the recorded classes' members by name and type, in either layout.

The original image and this fork's builds hold the same game state in different layouts (VC6: 32-bit pointers, Dinkum
2.33 containers; the builds: x86_64, MSVC's STL), so a per-PT record of one cannot be compared with the other's byte
for byte. Here every recorded class is a list of LEAVES named by member path ("mPhysicalModel.mLocation.mMatrix[5]"),
each with its kind and its offset in the layout asked for:

  kind  'i' whole number (integers, bools, enums), 'f' floating point, 'p' pointer (never compared by value: the
        recorder turns a pointer to a unit into the unit's id, see record.py REFS)
  size  bytes (the same in both layouts for 'i' and 'f'; a pointer has the layout's pointer size)
  type  the member's (element) type as the build's dump prints it

Members of a standard container are not leaves (the two libraries' containers differ); the container is listed in
`containers` by member path and type.

The member TYPES are read from clang's record-layout dump of the build (layout_gen.dump: the same dump layout.json
comes from, with the type column kept), compiled as the build's own game compiles it (the program in <build>/exe:
EE-AOC.exe Art of Conquest's, Empire Earth.exe Empire Earth's; tools/ee.py EXE_NAMES), and cached in
<build>/fields.json with that game. The VC6 OFFSETS are the reference's (tools/harness/vc6_layout.json.gz) by member
path; a leaf missing there, or overlapping its neighbour there, stops the table's construction.

The REFERENCE is the member set record.py hashes for every image: the original's, retail Art of Conquest's (the VC6
layout with Art of Conquest's types, from build/clang-test's dump as Art of Conquest's build compiles it, whichever
game the environment names). A build of either game is recorded by those members' names (reference(cls)); a member
the reference has and a build lacks, or holds with another kind or size, is listed by --reference.

  import fields as F
  t = F.Table('EEComplexUnit', F.VC6)          # or F.Table('EEComplexUnit', build_dir)
  t.leaves                                     # [Leaf(name, kind, size, offset, type)], sorted by name
  t.size, t.pointer
  t.value(raw, 'mHitPoints')                   # the member's value in a record's bytes
  t.picker('f')(raw)                           # the bytes of every float leaf, in name order (the same in any layout)
  python -I tools/harness/differential/fields.py [--build build/clang-test] [CLASS]     (prints the tables)
  python -I tools/harness/differential/fields.py --build build/clang-ee-test --reference
        the reference's members the build lacks or holds with another kind or size, class by class, and the build's
        members the reference does not have; exit 1 when a member the hashes take is among them (offline: the dumps)
"""
import argparse, collections, importlib.util, json, operator, pathlib, re, struct, sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
# tools/harness/layout.py by path: this folder has ee's layout.py (the VC6 field tables) under the same name
_spec = importlib.util.spec_from_file_location('harness_layout', HERE.parent / 'layout.py')
L = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(L)

VC6 = 'vc6'
GAME_KEY = '(game)'   # fields.json: the game whose dumps it holds (no class has this name)
# the classes record.py reads, and the unit of the build whose dump shows each
CLASSES = {'EEComplexUnit': ('exe', 'Empire Earth/Units/EEComplexUnit.cpp'),
           'EEUnit': ('exe', 'Empire Earth/Units/EEComplexUnit.cpp'),
           'RTSUnit': ('exe', 'Empire Earth/Units/EEComplexUnit.cpp'),
           'EEUnitGoal': ('exe', 'Empire Earth/Units/EEComplexUnit.cpp'),
           'EEUnitClassUpgrade': ('exe', 'Empire Earth/Units/EEComplexUnit.cpp'),
           'EEPlayer': ('exe', 'Empire Earth/Player/EEPlayer.cpp'),
           'EEPhysics': ('exe', 'Empire Earth/Physics Thread/EEPhysics.cpp')}

SCALARS = {'long': ('i', 4), 'unsigned long': ('i', 4), 'int': ('i', 4), 'unsigned int': ('i', 4), 'short': ('i', 2),
           'unsigned short': ('i', 2), 'char': ('i', 1), 'unsigned char': ('i', 1), 'signed char': ('i', 1),
           '_Bool': ('i', 1), 'wchar_t': ('i', 2), 'long long': ('i', 8), 'unsigned long long': ('i', 8),
           'float': ('f', 4), 'double': ('f', 8), 'DWORD': ('i', 4), 'WORD': ('i', 2), 'BYTE': ('i', 1),
           'uint8_t': ('i', 1), 'uint16_t': ('i', 2), 'uint32_t': ('i', 4), 'int32_t': ('i', 4), 'uint64_t': ('i', 8)}
POINTERS = ('pointer', 'const_pointer', '_Mapptr', 'HANDLE', 'HWND')
LINE = re.compile(r'^\s*(\d+)(?::(\d+)-(\d+))? \|( *)(.*)$')
ARRAY = re.compile(r'^(.*?)\s*((?:\[\d+\])+)$')
TAG = re.compile(r'^((class|struct|union|enum|const|volatile) )+')

Leaf = collections.namedtuple('Leaf', 'name kind size offset type')
FORMATS = {('i', 1): 'B', ('i', 2): 'H', ('i', 4): 'I', ('i', 8): 'Q', ('f', 4): 'f', ('f', 8): 'd', ('p', 4): 'I', ('p', 8): 'Q'}


def parse(text, into):
    """Every record of a dump -> into[class] = [(depth, offset, type, name)]: the lines below the record's own,
    bases flattened (their members join the derived class's, as in layout.json), vftable pointers left out."""
    for block in text.split('*** Dumping AST Record Layout')[1:]:
        lines = block.strip('\n').splitlines()
        m = LINE.match(lines[0])
        if not m:
            continue
        name = re.sub(r'^(class|struct|union) ', '', m.group(5).strip())
        if name in into:
            continue
        rows, shift = [], []   # shift: depths of the open base subobjects (their children move up one level each)
        for l in lines[1:]:
            if '[sizeof=' in l:
                break
            m = LINE.match(l)
            if not m:
                continue
            off, depth, decl = int(m.group(1)), (len(m.group(4)) - 1) // 2, m.group(5).strip()
            shift = [d for d in shift if d < depth]
            if decl.endswith(('(base)', '(base) (empty)', '(primary base)')) or '(virtual base)' in decl:
                shift.append(depth)
                continue
            if 'vftable pointer' in decl or 'vbtable pointer' in decl:
                continue
            typ, _, member = decl.rpartition(' ')
            rows.append((depth - len(shift), off, typ, member, m.group(2) is not None))
        into[name] = rows


def members(rows):
    """A record's rows -> ([(path, type)] of its leaves, {path: type} of its standard containers). Bit-fields and
    the members below a container are left out."""
    leaves, containers, stack, skip = [], {}, [], None
    for i, (depth, off, typ, member, bits) in enumerate(rows):
        del stack[depth - 1:]
        stack.append(member)
        if skip is not None and depth > skip:
            continue
        skip = None
        path = '.'.join(stack)
        if re.match(r'^(class |struct )?std::', typ):
            containers[path] = typ
            skip = depth
        elif not bits and not (i + 1 < len(rows) and rows[i + 1][0] > depth):
            leaves.append((path, typ))
    return leaves, containers


def build_game(build_dir):
    """The game a build directory holds: 'aoc' or 'ee', by the program in <build_dir>/exe (the newer when both are
    there, as hbuild.Build stages it)."""
    sys.path.insert(0, str(ROOT / 'tools'))
    import ee
    found = [(p.stat().st_mtime, game) for game, name in ee.EXE_NAMES.items()
             for p in [pathlib.Path(build_dir) / 'exe' / name] if p.exists()]
    if not found:
        raise SystemExit('%s: no %s in its exe folder: which game it is cannot be told'
                         % (build_dir, ' or '.join(ee.EXE_NAMES.values())))
    return max(found)[1]


def typed(build_dir, game=None):
    """{class: {'leaves': [[path, type]], 'containers': {path: type}, 'first': its first member}} for CLASSES and
    every record that is an array member's element, from the build's dumps compiled as `game` compiles them (default:
    the build's own, build_game); cached in <build_dir>/fields.json with its game (rebuilt when layout.json is newer
    or the game is another)."""
    build_dir = pathlib.Path(build_dir)
    game = game or build_game(build_dir)
    cache = build_dir / 'fields.json'
    layout = build_dir / 'layout.json'
    if cache.exists() and (not layout.exists() or cache.stat().st_mtime >= layout.stat().st_mtime):
        out = json.loads(cache.read_text())
        if out.pop(GAME_KEY, None) == game and all(cls in out for cls in CLASSES):
            return out
    sys.path.insert(0, str(HERE.parent))
    sys.path.insert(0, str(ROOT / 'tools'))
    import ee
    import layout_gen   # compiles: needs the build's toolchain
    records, out = {}, {}
    was = ee.GAME
    ee.set_game(game)
    try:
        for mod, rel in sorted(set(CLASSES.values())):
            parse(layout_gen.dump(mod, rel), records)
    finally:
        ee.set_game(was)
    todo = list(CLASSES)
    while todo:
        cls = todo.pop()
        if cls in out:
            continue
        leaves, containers = members(records[cls])
        out[cls] = dict(leaves=leaves, containers=containers, first=records[cls][0][3] if records[cls] else None)
        for _, typ in leaves:
            m = ARRAY.match(typ)
            if m and TAG.sub('', m.group(1)) in records:
                todo.append(TAG.sub('', m.group(1)))
    cache.parent.mkdir(parents=True, exist_ok=True)
    cache.write_text(json.dumps(dict(out, **{GAME_KEY: game}), indent=0, sort_keys=True))
    return out


def default_build():
    return ROOT / 'build' / 'clang-test'


def reference_types():
    """The reference's types: the dumps of Art of Conquest's build (build/clang-test), compiled as that game's build
    compiles them, whatever game the environment names."""
    return typed(default_build(), 'aoc')


_REFERENCE = {}


def reference(cls):
    """The reference's table of cls: the original's layout (VC6) with Art of Conquest's types, the members every
    record hashes."""
    if cls not in _REFERENCE:
        _REFERENCE[cls] = Table(cls, VC6, reference_types())
    return _REFERENCE[cls]


class Table:
    """One class's leaves in one layout: VC6 (the original image) or a build directory's."""

    def __init__(self, cls, layout=VC6, types=None):
        self.cls, self.vc6 = cls, layout == VC6
        self.types = types or (reference_types() if self.vc6 else typed(layout))
        self.records = L.reference() if self.vc6 else L.Layout(layout)
        self.pointer = 4 if self.vc6 else 8
        self.size = self.records.size(cls)
        self.unknown = []
        self.absent = []
        self.containers = {}
        for p, t in self.types[cls]['containers'].items():
            try:
                self.containers[p] = (t, self.records.field(cls, p))
            except KeyError:
                if self.vc6:
                    raise
                self.absent.append(p)
        self.leaves = sorted(self._expand(cls, '', 0))
        self.by_name = {l.name: l for l in self.leaves}
        self._check()

    def _expand(self, cls, prefix, base):
        for path, typ in self.types[cls]['leaves']:
            try:
                off = base + self._offset(cls, path)
            except KeyError:
                # a member the build's game does not have (fields.json lists Art of Conquest's too; an Empire Earth
                # build's layout.json holds its own): left out of that build's record
                if self.vc6:
                    raise
                self.absent.append(prefix + path)
                continue
            m = ARRAY.match(typ)
            dims = [int(d) for d in re.findall(r'\d+', m.group(2))] if m else []
            elem = TAG.sub('', m.group(1) if m else typ)
            count = 1
            for d in dims:
                count *= d
            if elem in self.types and dims:   # an array of records: each element's leaves
                step = self.records.size(elem)
                for k in range(count):
                    yield from self._expand(elem, '%s%s[%d].' % (prefix, path, k), off + k * step)
                continue
            if elem.endswith('*') or '(*)' in elem or elem in POINTERS:
                kind, size = 'p', self.pointer
            elif elem in SCALARS:
                kind, size = SCALARS[elem]
            else:
                self.unknown.append((prefix + path, typ))
                continue
            for k in range(count):
                yield Leaf(prefix + path + ('[%d]' % k if dims else ''), kind, size, off + k * size, elem)

    def _offset(self, cls, path):
        """A member's offset in its record. layout.json's paths of a record without a base or a vftable pointer hang
        below the record's first member (layout_gen.parse keeps it on its stack): looked up that way too."""
        f = self.records.records[cls]['fields']
        return f[path] if path in f else f[self.types[cls]['first'] + '.' + path]

    def _check(self):
        """No two leaves of different members may overlap, and none may pass the record's end (a union's members
        share their bytes: allowed when they start together)."""
        rows = sorted(self.leaves, key=lambda l: (l.offset, l.size))
        for a, b in zip(rows, rows[1:]):
            if a.offset + a.size > b.offset and a.offset != b.offset:
                raise SystemExit('%s (%s): %s +%#x size %d overlaps %s +%#x' % (self.cls, 'vc6' if self.vc6 else 'build',
                                                                           a.name, a.offset, a.size, b.name, b.offset))
        if rows and rows[-1].offset + rows[-1].size > self.size:
            raise SystemExit('%s: %s passes the end of the record' % (self.cls, rows[-1].name))

    def value(self, raw, name):
        """The member's value in a record's bytes: an unsigned integer, a float, or a pointer as an integer."""
        l = self.by_name[name]
        return struct.unpack_from('<' + FORMATS[l.kind, l.size], raw, l.offset)[0]

    def picker(self, kind, without=(), names=None):
        """raw -> the bytes of every leaf of this kind except the named ones, in name order: the same bytes in any
        layout when the members hold the same values. names: the leaves to take, in their order (another table's
        names, each of which this one must have), instead of this table's own."""
        leaves = self.leaves if names is None else [self.by_name[n] for n in names]
        index = [l.offset + k for l in leaves if l.kind == kind and l.name not in without for k in range(l.size)]
        if not index:
            return lambda raw: b''
        get = operator.itemgetter(*index)
        return (lambda raw: bytes(get(raw))) if len(index) > 1 else (lambda raw: bytes((get(raw),)))

    def label(self, off):
        """The leaf covering a byte offset of the record (name+delta), or the offset itself."""
        for l in self.leaves:
            if l.offset <= off < l.offset + l.size:
                return l.name + ('+%d' % (off - l.offset) if off != l.offset else '')
        return '+%#x' % off


def differences(cls, table):
    """What a build's table of cls holds otherwise than the reference: (lacked: the reference's leaves it has none of,
    other: [(reference leaf, its leaf)] of another kind or size (a pointer's size aside), extra: its leaves the
    reference has none of, containers: (the reference's it lacks, its own the reference lacks))."""
    ref = reference(cls)
    lacked = [l for l in ref.leaves if l.name not in table.by_name]
    other = [(l, table.by_name[l.name]) for l in ref.leaves if l.name in table.by_name
             and (l.kind != table.by_name[l.name].kind or (l.kind != 'p' and l.size != table.by_name[l.name].size))]
    extra = [l for l in table.leaves if l.name not in ref.by_name]
    containers = (sorted(set(ref.containers) - set(table.containers)), sorted(set(table.containers) - set(ref.containers)))
    return lacked, other, extra, containers


def report_reference(build):
    """--reference: the recorded classes' members a build holds otherwise than the reference, each said hashed or
    not (record.py), checked against what tools/game_layouts.py says differs between the games (DIFFERING) -> exit
    status (1: a hashed member is lacked or of another form, or a difference game_layouts does not give)."""
    sys.path.insert(0, str(HERE))
    import record as R
    sys.path.insert(0, str(ROOT / 'tools'))
    import game_layouts
    hashed = R.taken
    top = lambda name: re.split(r'[.\[]', name, 1)[0]
    aoc = (default_build() / 'layout.json').exists() and pathlib.Path(build) != default_build().resolve()
    bad = 0
    print('reference: the original\'s layout (VC6) with the types of Art of Conquest\'s build (%s); build %s (%s)'
          % (default_build(), build, build_game(build)))
    for cls in sorted(CLASSES):
        t = Table(cls, build)
        lacked, other, extra, (gone, added) = differences(cls, t)
        differing = game_layouts.DIFFERING.get(cls, ())
        print('%s: %d of the reference\'s %d leaves read by name; %d lacked, %d of another form, %d not in the reference'
              % (cls, len(reference(cls).leaves) - len(lacked), len(reference(cls).leaves), len(lacked), len(other),
                 len(extra)) + ('; game_layouts DIFFERING: %s' % ', '.join(differing) if differing else ''))
        for l in lacked:
            print('  lacked    %-40s %s %d %s (%s)' % (l.name, l.kind, l.size, l.type, 'HASHED' if hashed(l) else
                                                    'not hashed: in the snapshots only'))
        for l, m in other:
            print('  elsewhere %-40s reference %s %d %s, build %s %d %s (%s)' % (l.name, l.kind, l.size, l.type, m.kind,
                  m.size, m.type, 'HASHED' if hashed(l) else 'not hashed: in the snapshots only'))
        for l in extra:
            print('  extra     %-40s %s %d %s (not in the reference: not hashed)' % (l.name, l.kind, l.size, l.type))
        for p in gone:
            print('  container %-40s the reference\'s, not the build\'s (containers are not recorded)' % p)
        for p in added:
            print('  container %-40s the build\'s, not the reference\'s (containers are not recorded)' % p)
        if aoc:
            own = Table(cls, default_build(), reference_types()).by_name
            moved = [l.name for l in t.leaves if l.name in own and l.offset != own[l.name].offset]
            if moved:
                print('  at other offsets than in Art of Conquest\'s build (read by name, no effect): %d leaves of %d '
                      'members, first %s' % (len(moved), len({top(n) for n in moved}), ', '.join(moved[:4])))
        for l in lacked + [l for l, _ in other]:   # (record.Record: the build's own members are left out of the hashes)
            if hashed(l):
                print('  REFUSED: %s %s is hashed and the build cannot give it as the reference has it' % (cls, l.name))
                bad = 1
        for name in {top(l.name) for l in lacked + extra + [l for l, _ in other]} | {top(p) for p in gone + added}:
            if name not in differing:
                print('  NOT IN game_layouts.DIFFERING: %s %s (tools/game_layouts.py does not say it differs)' % (cls, name))
                bad = 1
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--build', default=str(default_build()))
    ap.add_argument('--reference', action='store_true', help='the members the build holds otherwise than the reference')
    ap.add_argument('cls', nargs='*', default=sorted(CLASSES))
    a = ap.parse_args()
    if a.reference:
        sys.exit(report_reference(pathlib.Path(a.build).resolve()))
    for cls in a.cls:
        o, n = Table(cls, VC6, reference_types()), Table(cls, a.build)
        kinds = collections.Counter(l.kind for l in n.leaves)
        print('%s: vc6 size %#x, build size %#x; %d leaves (%d whole, %d float, %d pointer), %d containers, %d of unknown type'
              % (cls, o.size, n.size, len(n.leaves), kinds['i'], kinds['f'], kinds['p'], len(n.containers), len(n.unknown)))
        for name, typ in n.unknown:
            print('  unknown type: %s %s' % (typ, name))
        if len(a.cls) == 1:
            for l in n.leaves:
                print('  %s %d  vc6 +%#05x  build +%#05x  %s' % (l.kind, l.size, o.by_name[l.name].offset, l.offset, l.name))
            for p, (t, off) in sorted(n.containers.items()):
                print('  container build +%#05x  %s  %s' % (off, p, t[:90]))


if __name__ == '__main__':
    main()
