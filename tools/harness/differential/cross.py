"""Cross-build differential (TEST ONLY): compare two record.py streams PT by PT and name what differs first.

  python -I tools/harness/differential/cross.py A B [--pt N ...] [--all] [--known MEMBER ...] [--json OUT]

A, B: a stream (diff.stream.gz) or the evidence folder holding it; either may be the original image's record or a
build's (record.py writes the same members in the same order for both; the headers' `definition` must agree).

Stream pass: the first PT at which each column differs, the whole-number state (`whole`: every integer, bool, enum,
unit reference, class and goal of the clock, the players and their units) apart from the floating-point state
(`float`). maprng is not compared (seeded outside the pins: it differs between two runs of the same image).

Member pass: at the first PT `whole` differs and the first PT `float` differs (or the PTs given with --pt), when both
records hold a snapshot of that PT, each side's raw objects are decoded through its own layout (fields.py) and every
differing member is listed by object and name: the clock, each player, each unit by id. Floats are shown with their
distance in units in the last place. Members left out of the hashes (record.EXCLUDE) are listed apart with their
reason. Without a snapshot at that PT the command to take one is printed (both runs repeat under the same pins).

Known members (--known, repeatable): members the caller knows differ between the two records and mean nothing (a
retail game's unset memory). The stream hashes them (the stored recording of the original fixes its member set), so
once one differs the `whole` column of that object, player and the world says "differs" at every later PT and hides
any real difference behind it. With --known, when `whole` differs, every PT both records hold a snapshot of (the
recorder takes one every 100 PTs) is decoded and the first one with a differing whole-number member that is not known
is named: `whole beyond known`, a difference at that snapshot or after the one before it (record both again with
--diff-full-at for the exact PT). The exit status then takes `whole beyond known` in place of `whole`; a `whole` that
differs in known members only at every snapshot counts as identical. Without snapshots past the first difference
the scan cannot clear it, and `whole` stands.

Exit status: 0 identical over the common PTs (hashed state: whole, float, terrain), 1 different, 2 not comparable.
--json OUT: the stream pass (`first`: column -> PT, each column that differs), how far each stream and the common
PTs reach (common, last; a_pts, a_last, b_pts, b_last), and the member rows by PT (`members`); with --known also
`known` (the names), `scanned` (the snapshot PTs decoded), and in `first` 'whole beyond known' when there is one.
"""
import argparse, collections, gzip, json, pathlib, struct, sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import fields as F    # noqa: E402
import record as R    # noqa: E402

COLUMNS = ['rng', 'maprng', 'nunits', 'inputs', 'ct.left', 'whole', 'float', 'terrain']
GAMES = {'aoc': 'Art of Conquest', 'ee': 'Empire Earth'}   # a header's game (record.py)


class Stream:
    def __init__(self, path):
        path = pathlib.Path(path)
        self.path = path / 'diff.stream.gz' if path.is_dir() else path
        self.header, self.rows, self.end = None, {}, None
        opener = gzip.open if self.path.suffix == '.gz' else open
        with opener(self.path, 'rt', encoding='ascii') as f:
            for line in f:
                if line.startswith('#end'):
                    self.end = json.loads(line[4:])
                elif line.startswith('#'):
                    self.header = json.loads(line[1:])
                elif line.strip():
                    cells = line.split()
                    self.rows[int(cells[0])] = cells[1:]
        if not self.header or self.header.get('tool', '').rsplit('/', 1)[-1] != 'record.py':
            sys.exit('%s: not a record.py stream' % self.path)
        self.layout = F.VC6 if self.header['layout'] == F.VC6 else self.header['layout']
        self.name = '%s%s (%s)' % (self.header['image'], ', %s' % GAMES[self.header['game']] if 'game' in self.header
                                   else '', self.path.parent.name)
        self.snap_path = self.path.with_name(self.path.name.removesuffix('.gz').removesuffix('.txt') + '.snap.jsonl.gz')

    def snapshot_pts(self):
        """The PTs this record holds a snapshot of."""
        if not self.snap_path.exists():
            return []
        with gzip.open(self.snap_path, 'rt', encoding='ascii') as f:
            return [int(line[7:line.index(',')]) for line in f]

    def snapshots(self, pts):
        """{pt: snapshot} for the PTs asked for that this record holds."""
        out, want = {}, set(pts)
        if not want or not self.snap_path.exists():
            return out
        terrain = None   # the heights are written when they change: a snapshot without them has the last ones
        with gzip.open(self.snap_path, 'rt', encoding='ascii') as f:
            for line in f:
                pt = int(line[7:line.index(',')])   # '{"pt": N, ...'
                if pt in want or '"terrain"' in line:
                    snap = json.loads(line)
                    terrain = snap.get('terrain', terrain)
                    if pt in want:
                        out[pt] = dict(snap, terrain=terrain)
                        if len(out) == len(want):
                            break
        return out

    def tables(self):
        if not hasattr(self, '_tables'):   # built once: a scan over the snapshots asks for them at every PT
            types = F.reference_types() if self.layout == F.VC6 else F.typed(self.layout)
            self._tables = {cls: F.Table(cls, self.layout, types) for cls in F.CLASSES}
        return self._tables


def ulps(a, b, size):
    """Distance between two floats' bit patterns in units in the last place (None across a NaN)."""
    fmt, bits = ('<i', 31) if size == 4 else ('<q', 63)
    x, y = (struct.unpack(fmt, v)[0] for v in (a, b))
    x, y = (v if v >= 0 else -(v & ((1 << bits) - 1)) for v in (x, y))   # sign-magnitude -> ordered integers
    return abs(x - y)


def show(kind, size, raw):
    if kind == 'f':
        return '%.9g' % struct.unpack('<f' if size == 4 else '<d', raw)[0] + ' (%s)' % raw[::-1].hex()
    v = int.from_bytes(raw, 'little')
    return '%d' % v if v < 0x10000 else '%d (%#x)' % (v, v)


def members(ta, tb, ra, rb, hashed=None):
    """Differing leaves of one object: [(class, name, kind, a, b, ulps)]. class: 'whole' / 'float' when the member is
    in the hashes, else the reason it is not (record.EXCLUDE's, 'mask', 'unhashed'), or 'absent': a member only one
    side's layout has (never one the hashes take: record.Record refuses to record without it)."""
    out = []
    za, zb = bytes(R.Record.hashed(RECORDS[ta], ra)), bytes(R.Record.hashed(RECORDS[tb], rb))
    for lb in tb.leaves:
        if lb.kind != 'p' and lb.name not in ta.by_name:
            out.append(('absent', lb.name, lb.kind, '-', show(lb.kind, lb.size, rb[lb.offset:lb.offset + lb.size]), None))
    for la in ta.leaves:
        if la.kind == 'p':
            continue
        lb = tb.by_name.get(la.name)
        if lb is None:
            out.append(('absent', la.name, la.kind, show(la.kind, la.size, ra[la.offset:la.offset + la.size]), '-', None))
            continue
        a, b = ra[la.offset:la.offset + la.size], rb[lb.offset:lb.offset + lb.size]
        if a == b:
            continue
        if la.name in R.EXCLUDE:
            cls = R.EXCLUDE[la.name]
        elif hashed is not None and la.name not in hashed:
            cls = 'unhashed'
        elif za[la.offset:la.offset + la.size] == zb[lb.offset:lb.offset + lb.size]:
            cls = 'mask'   # equal once the render-written bits / the unset conditional members are taken out
        else:
            cls = 'float' if la.kind == 'f' else 'whole'
        out.append((cls, la.name, la.kind, show(la.kind, la.size, a), show(la.kind, la.size, b),
                    ulps(a, b, la.size) if la.kind == 'f' else None))
    return out


RECORDS = {}   # Table -> record.Record (masks and conditional members of that layout)


def compare_snapshot(A, B, sa, sb):
    """[(object, class, member, a, b, ulps)] for one PT's two snapshots."""
    ta, tb = A.tables(), B.tables()
    for s, t in ((A, ta), (B, tb)):
        if all(table in RECORDS for table in t.values()):
            continue
        types = F.reference_types() if s.layout == F.VC6 else F.typed(s.layout)
        for cls, table in t.items():
            RECORDS[table] = R.Record(cls, s.layout, types)
    rows = []
    hx = bytes.fromhex
    physics = set(R.PHYSICS_WHOLE + R.PHYSICS_FLOAT)
    for m in members(ta['EEPhysics'], tb['EEPhysics'], hx(sa['physics']), hx(sb['physics']), physics):
        rows.append(('clock',) + m)
    pa, pb = ({p['index']: p for p in s['players']} for s in (sa, sb))
    for i in sorted(set(pa) | set(pb)):
        if i not in pa or i not in pb:
            rows.append(('player %d' % i, 'whole', '(present)', 'i', str(i in pa), str(i in pb), None))
            continue
        for m in members(ta['EEPlayer'], tb['EEPlayer'], hx(pa[i]['raw']), hx(pb[i]['raw'])):
            rows.append(('player %d' % i,) + m)
    xa, xb = ({(x['player'], x['cls']): x for x in s['stats']} for s in (sa, sb))   # one record per player and class
    for key in sorted(set(xa) | set(xb)):
        who = 'statistics of %s, %s' % (key[1], 'player %d' % key[0] if key[0] >= 0 else 'no player')
        if key not in xa or key not in xb:
            rows.append((who, 'whole', '(present)', 'i', str(key in xa), str(key in xb), None))
            continue
        for m in members(ta['EEUnitClassUpgrade'], tb['EEUnitClassUpgrade'], hx(xa[key]['raw']), hx(xb[key]['raw'])):
            rows.append((who,) + m)
    rows += terrain_rows(sa.get('terrain'), sb.get('terrain'))
    ua, ub = ({u['id']: u for u in s['units']} for s in (sa, sb))
    order = [u['id'] for u in sa['units']] + [u['id'] for u in sb['units'] if u['id'] not in ua]
    for uid in order:
        a, b = ua.get(uid), ub.get(uid)
        who = lambda u: 'unit %d (%s, %s)' % (uid, u['cls'] or u['kind'], 'player %d' % u['player'] if u['player'] >= 0 else 'no player')
        if a is None or b is None:
            rows.append((who(a or b), 'whole', '(present)', 'i', str(a is not None), str(b is not None), None))
            continue
        for key in ('kind', 'cls', 'player'):
            if a[key] != b[key]:
                rows.append((who(a), 'whole', '(%s)' % key, 'i', str(a[key]), str(b[key]), None))
        if a['kind'] != b['kind']:
            continue
        cls = dict(complex='EEComplexUnit', unit='EEUnit', other='RTSUnit')[a['kind']]
        for m in members(ta[cls], tb[cls], hx(a['raw']), hx(b['raw'])):
            rows.append((who(a),) + m)
        for name in sorted(set(a['refs']) | set(b['refs'])):
            if a['refs'].get(name) != b['refs'].get(name):
                rows.append((who(a), 'whole', name + ' (unit id)', 'i', str(a['refs'].get(name)), str(b['refs'].get(name)), None))
        wa, wb = hx(a.get('path', '')), hx(b.get('path', ''))
        if len(wa) != len(wb):
            rows.append((who(a), 'whole', 'mWaypoints (count)', 'i', str(len(wa) // 20), str(len(wb) // 20), None))
        else:
            for k in range(0, len(wa), 4):
                if wa[k:k + 4] != wb[k:k + 4]:
                    part = ('mLocation.mX', 'mLocation.mY', 'mLocation.mZ', 'mDistance', 'mStartDistance')[k % 20 // 4]
                    rows.append((who(a), 'float', 'mWaypoints[%d].%s' % (k // 20, part), 'f', show('f', 4, wa[k:k + 4]),
                                 show('f', 4, wb[k:k + 4]), ulps(wa[k:k + 4], wb[k:k + 4], 4)))
        if bool(a['goal']) != bool(b['goal']):
            rows.append((who(a), 'whole', 'mGoalState (present)', 'i', str(bool(a['goal'])), str(bool(b['goal'])), None))
        elif a['goal']:
            for m in members(ta['EEUnitGoal'], tb['EEUnitGoal'], hx(a['goal']), hx(b['goal']), set(R.GOAL)):
                rows.append((who(a) + ' goal',) + m)
    if [u['id'] for u in sa['units']] != [u['id'] for u in sb['units']] and set(ua) == set(ub):
        rows.append(('world', 'whole', '(unit list order)', 'i', '', '', None))
    return rows


def terrain_rows(a, b):
    """The terrain points whose heights differ: (object, class, member, a, b, ulps) rows."""
    if not a or not b or a == b:
        return []
    def points(blob):
        raw, out, at, row = bytes.fromhex(blob), {}, 0, 0
        while at < len(raw):
            first, n = struct.unpack_from('<2I', raw, at); at += 8
            if 0 < n <= 4096:
                for k in range(n):
                    out[first + k, row] = raw[at + 4 * k:at + 4 * k + 4]
                at += 4 * n
            row += 1
        return out
    pa, pb = points(a), points(b)
    rows = []
    for key in sorted(set(pa) | set(pb)):
        x, y = pa.get(key), pb.get(key)
        if x != y:
            rows.append(('terrain', 'float', 'point (%d, %d)' % key, 'f', show('f', 4, x) if x else '-',
                         show('f', 4, y) if y else '-', ulps(x, y, 4) if x and y else None))
    return rows


def report(pt, rows, limit):
    by = collections.defaultdict(list)
    for r in rows:
        by[r[1]].append(r)
    print('PT %d: %d differing members (%s)' % (pt, len(rows), ', '.join('%s %d' % (c, len(v)) for c, v in sorted(by.items())) or 'none'))
    for cls in ('whole', 'float', 'mask', 'unhashed', *sorted(set(by) - {'whole', 'float', 'mask', 'unhashed'})):
        if cls not in by:
            continue
        names = collections.Counter(r[2] for r in by[cls])
        worst = max((r[6] or 0) for r in by[cls])
        print('  %s: %d members in %d objects%s' % (cls, len(by[cls]), len({r[0] for r in by[cls]}),
                                                  '; largest distance %d ulp' % worst if cls == 'float' else ''))
        print('    by member: ' + ', '.join('%s x%d' % nc for nc in names.most_common(12)) + (' ...' if len(names) > 12 else ''))
        for r in by[cls][:limit]:
            print('    %s  %s: %s | %s%s' % (r[0], r[2], r[4], r[5], '  (%d ulp)' % r[6] if r[6] is not None else ''))
        if len(by[cls]) > limit:
            print('    ... %d more (--all)' % (len(by[cls]) - limit))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('a'); ap.add_argument('b')
    ap.add_argument('--pt', type=int, action='append', help='also compare the snapshots of this PT (repeatable)')
    ap.add_argument('--all', action='store_true', help='list every differing member (default: the first 12 per class)')
    ap.add_argument('--known', action='append', default=[], metavar='MEMBER',
                    help='a member known to differ (repeatable): see "Known members" above')
    ap.add_argument('--json', help='write the stream result and the member rows here')
    a = ap.parse_args()
    A, B = Stream(a.a), Stream(a.b)
    print('A %s\nB %s' % (A.name, B.name))
    if A.header['definition'] != B.header['definition']:
        print('NOT COMPARABLE: the two records hash different member sets (definition %s / %s)'
              % (A.header['definition'], B.header['definition']))
        return 2
    common = sorted(set(A.rows) & set(B.rows))
    if not common:
        print('NOT COMPARABLE: no common PT')
        return 2
    first = {}
    nplayers = min(len(A.rows[common[0]]), len(B.rows[common[0]])) - len(COLUMNS)
    names = COLUMNS + ['player %d' % i for i in range(nplayers - 1)] + ['no player']
    for pt in common:
        ra, rb = A.rows[pt], B.rows[pt]
        for k, name in enumerate(names):
            if name in first or k >= len(ra) or k >= len(rb):
                continue
            if k < len(COLUMNS):
                if ra[k] != rb[k]:
                    first[name] = pt
            else:
                (wa, fa), (wb, fb) = ra[k].split('/'), rb[k].split('/')
                if wa != wb:
                    first.setdefault(name + ' whole', pt)
                if fa != fb:
                    first.setdefault(name + ' float', pt)
                if name + ' whole' in first and name + ' float' in first:
                    first[name] = pt
    print('%d common PTs (%d..%d); A has %d, B has %d' % (len(common), common[0], common[-1], len(A.rows), len(B.rows)))
    for name in ('whole', 'float', 'terrain', 'rng', 'nunits', 'inputs', 'ct.left'):
        print('  %-8s %s' % (name, 'first differs at PT %d' % first[name] if name in first else 'identical over all common PTs'))
    for name in sorted(k for k in first if k.endswith((' whole', ' float'))):
        print('  %-16s first differs at PT %d' % (name, first[name]))
    if 'maprng' in first:
        print('  (maprng differs from PT %d: seeded outside the pins, not compared)' % first['maprng'])
    known, scanned = set(a.known), []
    if known and 'whole' in first:
        # the snapshots from the stream's first `whole` difference on, until one has a whole member not known
        both = sorted(set(A.snapshot_pts()) & set(B.snapshot_pts()) & set(common))
        before = [pt for pt in both if pt < first['whole']]
        cleared = before[-1] if before else None   # the last PT the stream says agrees whole and has a snapshot
        todo = [pt for pt in both if pt >= first['whole']]
        sa, sb = A.snapshots(todo), B.snapshots(todo)   # each file read once
        for pt in todo:
            scanned.append(pt)
            rows = [r for r in compare_snapshot(A, B, sa[pt], sb[pt]) if r[1] == 'whole' and r[2] not in known]
            if rows:
                first['whole beyond known'] = pt
                print('  whole beyond known (%s): first differs at the snapshot of PT %d, after the one of PT %s '
                      '(%d snapshots decoded): %s' % (', '.join(sorted(known)), pt, cleared, len(scanned),
                                                      ', '.join(sorted({r[2] for r in rows}))[:300]))
                break
            cleared = pt
        else:
            last = max(common)
            if scanned and cleared == max(both) and max(both) >= last - 100:
                print('  whole beyond known (%s): identical at all %d snapshots from PT %d to PT %d'
                      % (', '.join(sorted(known)), len(scanned), scanned[0], cleared))
            else:
                first['whole beyond known'] = first['whole']
                print('  whole beyond known (%s): NOT CLEARED: no snapshot of both records near the stream\'s end '
                      '(last %s, common to PT %d): `whole` stands' % (', '.join(sorted(known)), cleared, last))
    pts = sorted({first[k] for k in ('whole', 'float', 'terrain', 'whole beyond known') if k in first} | set(a.pt or []))
    sa, sb = A.snapshots(pts), B.snapshots(pts)
    result = dict(a=str(A.path), b=str(B.path), common=len(common), last=common[-1], a_pts=len(A.rows),
                  b_pts=len(B.rows), a_last=max(A.rows), b_last=max(B.rows), first=first, members={})
    if known:
        result.update(known=sorted(known), scanned=scanned)
    for pt in pts:
        if pt not in sa or pt not in sb:
            print('PT %d: no snapshot in %s; record both again with --diff-full-at %d (same pins)'
                  % (pt, ' and '.join(s.name for s, snaps in ((A, sa), (B, sb)) if pt not in snaps), pt))
            continue
        rows = compare_snapshot(A, B, sa[pt], sb[pt])
        report(pt, rows, 10 ** 9 if a.all else 12)
        result['members'][pt] = rows
    if a.json:
        pathlib.Path(a.json).write_text(json.dumps(result, indent=1))
    whole = 'whole beyond known' if known and 'whole' in first else 'whole'
    return 1 if whole in first or 'float' in first or 'terrain' in first else 0


if __name__ == '__main__':
    sys.exit(main())
