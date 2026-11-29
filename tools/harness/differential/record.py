"""Cross-build differential (TEST ONLY): per-PT record of a staged EE-AOC session, by member name.

Read-only (ReadProcessMemory). The harness debugger (exe_boot --pt-sync RVA NAME) stops the game at the START of every
physics tick (the instruction after EEPhysics::Tick's `mTicksToProcess--`: the state after the previous PT, plus this
PT's clock/RNG pre-step) and waits while this process reads it, as for ee's sampler.py. What is read is named, not
positioned: every member of the recorded classes comes from fields.py, so the record of the original image (VC6
layout) and the record of one of this fork's builds (x86_64) are made of the same members in the same order and
compare line for line (cross.py).

  the original     python -I record.py --stage <stage> --out <stream> [--sync-name NAME]        (no --map)
                   ee's tools/boot session starts it instead of its own sampler: EE_DIFF_SAMPLER=<this file>,
                   --diff-stream auto --diff-hasher python (see docs in tools/harness/README.md)
  a build          python -I record.py --stage <stage> --map <build>/exe/EE-AOC.map --out <stream> [--program NAME]
                   (tools/harness/game_session.py --diff-stream starts it: differential/session_hook.py)

A build of either game is recorded by the reference's members (fields.reference: retail Art of Conquest's, the
original's), read where the build's own layout has them: so Empire Earth's exe running Art of Conquest as a mod
compares with the original's record and with Art of Conquest's build's. The header says the build's game, the
reference's members it lacks (`absent`: none the hashes take, or the record stops) and its own the reference does not
have (`extra`, left out of the hashes).

Stream (text; gzip when the name ends in .gz): '#' + JSON header, then one line per PT

  <pt> <rng> <maprng> <nunits> <inputs> <ct>.<left> <whole> <float> <terrain> <player 0 whole>/<float> ...

  pt       mNumTicksDone while it advances; after the engine end (it freezes, PTs go on) the previous key + 1
  whole    hash of every whole-number member (integers, bools, enums; a pointer to a unit as that unit's id, the unit
           class by name, the goal's kind and id) of the physics clock, the players and their units, units without a
           player included, of each unit's statistics (its class as upgraded for its player: EEUnitClassUpgrade)
           and the number of its waypoints. FLOAT: the same over the floating-point members. A difference in `float` alone is a
           rounding difference that has not yet changed a decision; `whole` moves when it has.
           The waypoints themselves (a position and two distances each) are in `float`.
  terrain  hash of the terrain mesh's heights (every point's z, row by row): floats the units' heights come from
  ct.left  mCurrentTick and mTicksToProcess (communication-tick batching: shown, not hashed)
  rng, maprng, nunits, inputs as ee's stream (maprng and inputs are not in the hashes, as there)
  With --hash-every N only every Nth PT and the snapshot PTs are read whole; the others end after ct.left, nunits "-".

Snapshots (every --snapshot-every PT, at every --full-at PT, and at the --stop-after PT; <stream>.snap.jsonl.gz):
one JSON line with the raw bytes of the physics object, each player, each unit and each statistics record in this
image's layout, the unit references as ids and the class names, and the terrain heights (as floats, row by row,
each row with its first column) whenever they differ from the last snapshot's. cross.py decodes them through fields.py
and names the members that differ.

Not recorded: members of the other standard containers (the unit's queues, the player's statistics series), the computer
players' AI objects (ee's ai column), and the members listed in EXCLUDE below with their reasons.
"""
import argparse, ctypes, gzip, hashlib, json, operator, pathlib, struct, sys, time
from ctypes import wintypes

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import fields as F   # noqa: E402

VERSION = 6

# the original image's addresses (ee's differential/layout.py ORIGINAL)
ORIGINAL = dict(physics=0x9318f0, world=0x930d40, inputs=0x931cf0, vt_complex=0x846ddc, vt_unit=0x847a20)
# a build's, by name from its map
NAMES = dict(physics='?gPhysics@@3PEAVEEPhysics@@EA', world='?gWorld@@3VEEWorld@@A', inputs='?gU531CF0@@3JA',
             vt_complex='??_7EEComplexUnit@@6B@', vt_unit='??_7EEUnit@@6B@')
TICK = '?Tick@EEPhysics@@UEAAXXZ'

# Members left out of the hashes (they stay in the snapshots, and cross.py reports them in their own class).
# The reasons are ee's (its differential/layout.py), by the members' names here:
#  noise    differs between two runs of the same image with the same pins
#  ui       written on the UI thread at a wall-time-dependent PT (the civilization builder's flags), or a TMGetTime()
#           stamp that only throttles the acknowledgement sound
#  render   written by the graphics thread (mHiddenFlags only in its bits 0x33; mCloaked doubles as the farm's tile
#           variant; mNumAreaEffects is decremented by the marching icons)
#  media    the statistics record's load state of its sounds and buttons (loaded when first shown or heard)
#  effects  an effect handle: the effect manager numbers the effects it creates, and creates only those the player's
#           effect detail preference lets through (EEEffectManager::CreateUnitEffect), so the number is the machine's
#           (the game's own out-of-sync checksum leaves the handles out too)
#  zerofill the `fixes` branch zero-initialises it where the original reads uninitialised memory until SetDisabled
#           writes it (FIXES.md): never equal between the original and a build of this fork
EXCLUDE = {'mReferenceCount': 'noise',
           'mCivilizationLocked': 'ui', 'mCivilizationChosen': 'ui', 'mLastAcknowledgementTime': 'ui',
           'mLastAcknowledgedGroup': 'ui',
           'mCloaked': 'render', 'mNumAreaEffects': 'render',
           'mMediaCount': 'media', 'mButtonLoadCount': 'media', 'mIsLoadingMedia': 'media', 'mIsLoadingButtons': 'media',
           'mConversionEffect.mValue': 'effects', 'mHealEffect.mValue': 'effects', 'mFireEffect.mValue': 'effects',
           'mDisabledReason': 'zerofill'}
MASKS = {'mHiddenFlags': 0x33}   # member -> its render-written bits (cleared before hashing)
# mInitialContactLocation only means something while mInitialContactHeading is set (not -10000.0f): hashed as zeros
# otherwise (ee: a new unit's value varied between two runs of the original)
ZERO_IF = [('mInitialContactHeading', 0xc61c4000, 'mInitialContactLocation.')]
PHYSICS_WHOLE = ['mRandom.mSeed', 'mTickRandom', 'mNumTicksDone', 'mGameTime']
PHYSICS_FLOAT = ['mGameClock', 'mTickTime']
UNIT_POINTERS = ('RTSUnit *', 'EEUnit *', 'EEComplexUnit *')
GOAL = ['mKind', 'mID']


def taken(leaf):
    """Whether the hashes take a leaf (fields.Leaf): a whole number or float not in EXCLUDE, or a pointer to a unit."""
    return (leaf.kind in 'if' and leaf.name not in EXCLUDE) or (leaf.kind == 'p' and leaf.type in UNIT_POINTERS)

k32 = ctypes.WinDLL('kernel32', use_last_error=True)
k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]; k32.OpenProcess.restype = wintypes.HANDLE
k32.ReadProcessMemory.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                  ctypes.POINTER(ctypes.c_size_t)]
k32.ReadProcessMemory.restype = wintypes.BOOL
k32.OpenEventW.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.LPCWSTR]; k32.OpenEventW.restype = wintypes.HANDLE
k32.SetEvent.argtypes = [wintypes.HANDLE]; k32.ResetEvent.argtypes = [wintypes.HANDLE]
k32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]; k32.WaitForSingleObject.restype = wintypes.DWORD
k32.GetExitCodeProcess.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
k32.CloseHandle.argtypes = [wintypes.HANDLE]
k32.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
psapi = ctypes.WinDLL('psapi', use_last_error=True)
psapi.EnumProcesses.argtypes = [ctypes.POINTER(wintypes.DWORD), wintypes.DWORD, ctypes.POINTER(wintypes.DWORD)]
psapi.EnumProcessModulesEx.argtypes = [wintypes.HANDLE, ctypes.POINTER(ctypes.c_void_p), wintypes.DWORD,
                                       ctypes.POINTER(wintypes.DWORD), wintypes.DWORD]

CHUNK = 0x1000


class Proc:
    """ReadProcessMemory with a per-sample page cache (units come from memory pools: neighbours share pages)."""
    def __init__(self, pid, pointer):
        self.pid, self.P, self.PF = pid, pointer, '<I' if pointer == 4 else '<Q'
        self.h = k32.OpenProcess(0x1410, False, pid)   # VM_READ | QUERY_INFORMATION | QUERY_LIMITED_INFORMATION
        if not self.h:
            raise ctypes.WinError(ctypes.get_last_error())
        self.cache = {}
        self.buf = ctypes.create_string_buffer(CHUNK)
        self.got = ctypes.c_size_t()
        self.reads = 0

    def alive(self):
        code = wintypes.DWORD()
        return k32.GetExitCodeProcess(self.h, ctypes.byref(code)) and code.value == 259

    def base(self):
        """The load address of the process's exe (its first module). A process found while it is still being created
        has no module list yet (ERROR_PARTIAL_COPY): waited for."""
        mods = (ctypes.c_void_p * 1)(); need = wintypes.DWORD()
        deadline = time.monotonic() + 60
        while not psapi.EnumProcessModulesEx(self.h, mods, ctypes.sizeof(mods), ctypes.byref(need), 0x3):
            if ctypes.get_last_error() != 299 or time.monotonic() > deadline or not self.alive():
                raise ctypes.WinError(ctypes.get_last_error())
            time.sleep(0.05)
        return mods[0] or 0

    def page(self, p):
        b = self.cache.get(p)
        if b is None:
            self.reads += 1
            if not k32.ReadProcessMemory(self.h, p, self.buf, CHUNK, ctypes.byref(self.got)) or self.got.value != CHUNK:
                raise OSError('read failed at %x' % p)
            b = self.cache[p] = self.buf.raw
        return b

    def read(self, va, n):
        p = va & ~(CHUNK - 1)
        if va + n <= p + CHUNK:
            return self.page(p)[va - p:va - p + n]
        out = bytearray()
        while n:
            p = va & ~(CHUNK - 1); k = min(n, p + CHUNK - va)
            out += self.page(p)[va - p:va - p + k]; va += k; n -= k
        return bytes(out)

    def u32(self, va):
        return struct.unpack('<I', self.read(va, 4))[0]

    def ptr(self, va):
        return struct.unpack(self.PF, self.read(va, self.P))[0]

    def new_sample(self):
        self.cache.clear()


def find_pid(stage, program='EE-AOC.exe'):
    """The game process whose image is the stage dir's program (parallel instances: one per stage)."""
    want = str((pathlib.Path(stage) / program).resolve()).lower()
    arr = (wintypes.DWORD * 4096)(); got = wintypes.DWORD()
    psapi.EnumProcesses(arr, ctypes.sizeof(arr), ctypes.byref(got))
    for pid in arr[:got.value // 4]:
        h = k32.OpenProcess(0x1000, False, pid)
        if not h:
            continue
        name = ctypes.create_unicode_buffer(1024); size = wintypes.DWORD(1024)
        ok = k32.QueryFullProcessImageNameW(h, 0, name, ctypes.byref(size))
        k32.CloseHandle(h)
        if ok and name.value.lower() == want:
            return pid
    return None


def build_dir(map_path):
    """<build>/exe/EE-AOC.map -> <build> (where layout.json is)."""
    return pathlib.Path(map_path).resolve().parent.parent


def resolve(map_path=None, exe_path=None):
    """RVAs of a build's globals by name from its map, plus 'pt_sync': the instruction after the single
    `dec dword [reg+disp32]` of mTicksToProcess in EEPhysics::Tick (the START of every PT; ee's layout.resolve).
    Without a map: the original image's addresses (its fixed base 0x400000 taken off)."""
    if not map_path:
        return {k: v - 0x400000 for k, v in ORIGINAL.items()}
    sys.path.insert(0, str(HERE.parent))
    from fulllink_locator import LinkMap, after_rmw
    lm = LinkMap(map_path)
    a = {k: lm.rva(v) for k, v in NAMES.items()}
    a['pt_sync'] = after_rmw(lm, exe_path or pathlib.Path(map_path).with_suffix('.exe'), TICK, 1,
                             F.L.Layout(build_dir(map_path)).field('EEPhysics', 'mTicksToProcess'))
    return a


def h64(*parts):
    h = hashlib.blake2b(digest_size=8)
    for p in parts:
        h.update(p)
    return h


class Record:
    """One class's table in the image's layout, with what the hashes take from it: the reference's members
    (fields.reference: retail Art of Conquest's), by name, in the reference's order, whichever game the image is. A
    member the hashes take that the image lacks, or holds with another kind or size, stops the record (fields.py
    --reference lists them); the image's members the reference does not have are left out of the hashes (`extra`),
    and so are the reference's pointers other than to a unit that the image lacks (`absent`: in no hash)."""
    def __init__(self, cls, layout, types):
        self.t = t = F.Table(cls, layout, types)
        self.size = t.size
        lacked, other, extra, _ = F.differences(cls, t)
        hashed = [l.name for l in lacked + [l for l, _ in other] if taken(l)]
        if hashed:
            raise SystemExit('record: %s of %s: %s hashed and not in this image as the reference has them (fields.py '
                             '--reference)' % (cls, layout, ', '.join(hashed)))
        self.absent = [l.name for l in lacked]
        self.extra = [l.name for l in extra]
        others = {l.name for l, _ in other}
        names = [l.name for l in F.reference(cls).leaves if l.name in t.by_name and l.name not in others]
        self.whole = t.picker('i', EXCLUDE, names)
        self.float = t.picker('f', EXCLUDE, names)
        self.refs = [(n, t.by_name[n].offset) for n in names if t.by_name[n].kind == 'p' and taken(t.by_name[n])]
        self.masks = [(t.by_name[n].offset, 0xff & ~bits) for n, bits in MASKS.items() if n in t.by_name]
        self.zero_if = [(t.by_name[m].offset, v, [(l.offset, l.size) for l in t.leaves if l.name.startswith(prefix)])
                        for m, v, prefix in ZERO_IF if m in t.by_name]

    def hashed(self, raw):
        """raw with the masked bits cleared and the conditional members zeroed (what the pickers read)."""
        if not self.masks and not self.zero_if:
            return raw
        b = bytearray(raw)
        for off, keep in self.masks:
            b[off] &= keep
        for off, value, spans in self.zero_if:
            if struct.unpack_from('<I', b, off)[0] == value:
                for o, n in spans:
                    b[o:o + n] = bytes(n)
        return b


def definition():
    """What the hashes are made of, by name (no offsets): the same text for the original and for a build, and the
    header's `definition` digest. Two streams compare only when theirs are equal. (It is the reference's, the same
    for the image of either game: a build is recorded by the reference's members.)"""
    types = F.reference_types()
    rows = []
    for cls in sorted(F.CLASSES):
        t = F.Table(cls, F.VC6, types)
        rows.append((cls, [(l.name, l.kind, l.size, l.type if l.kind == 'p' else '') for l in t.leaves]))
    return hashlib.sha1(repr((VERSION, rows, sorted(EXCLUDE.items()), sorted(MASKS.items()), ZERO_IF, PHYSICS_WHOLE,
                              PHYSICS_FLOAT, UNIT_POINTERS, GOAL)).encode()).hexdigest()[:12]


class Sampler:
    def __init__(self, proc, addr, layout):
        self.p, self.a = proc, addr
        types = F.reference_types() if layout == F.VC6 else F.typed(layout)
        rec = lambda cls: Record(cls, layout, types)
        self.complex, self.unit, self.rts = rec('EEComplexUnit'), rec('EEUnit'), rec('RTSUnit')
        self.player, self.physics, self.goal = rec('EEPlayer'), rec('EEPhysics'), rec('EEUnitGoal')
        self.stats = rec('EEUnitClassUpgrade')
        lay = F.L.reference() if layout == F.VC6 else F.L.Layout(layout)
        f = lay.field
        self.world_units = f('EEWorld', 'mUnits') + f('RTSDummyUnit', 'mFirst')
        self.world_head = f('EEWorld', 'mUnits')
        self.world_players, self.world_nplayers, self.world_map = f('EEWorld', 'mPlayers'), f('EEWorld', 'mNumPlayers'), f('EEWorld', 'mMap')
        self.map_random = f('EEMap', 'mRandom.mSeed')
        # the terrain mesh's point rows: {mStart, mCount, mPoints} each, a point's z first (layout.json hangs a plain
        # struct's members below its first one: fields.Table._offset)
        sub = lambda cls, name: next(v for k, v in lay.records[cls]['fields'].items() if k == name or k.endswith('.' + name))
        mesh = f('EEMap', 'mTerrainMesh')
        self.mesh_rows, self.mesh_count = mesh + f('GETerrainMesh', 'mPointRows'), mesh + f('GETerrainMesh', 'mPointRowCount')
        row, point = 'GETerrainMesh::GETMPointRow', 'GETerrainMesh::GETMPoint'
        self.row = (lay.size(row), sub(row, 'mStart'), sub(row, 'mCount'), sub(row, 'mPoints'))
        self.point = (lay.size(point), sub(point, 'mZ'))
        self.pickers = {}
        self.last_terrain = None
        # a unit's waypoints: a deque of EEComplexUnitWaypoint (five floats in either layout). Element _Myoff + i is in
        # map block (_Myoff + i) / per-block, wrapping at _Mapsize; Dinkum 2.33's blocks hold 4096 bytes of elements,
        # MSVC's one element of this size (ee's ptsync.h reads the original's the same way)
        dq = lambda name: next(v for k, v in lay.records['EEComplexUnit']['fields'].items()
                               if k.startswith('mWaypoints.') and k.endswith('.' + name))
        self.waypoints = (dq('_Map'), dq('_Mapsize'), dq('_Myoff'), dq('_Mysize'))
        self.waypoint_size = lay.size('EEComplexUnitWaypoint')
        self.waypoints_per_block = max(1, 4096 // self.waypoint_size) if layout == F.VC6 else 1
        self.link_next = f('RTSUnitLink', 'mNext')
        self.class_name = (f('EEUnitClass', 'mName.mString'), f('EEUnitClass', 'mName.mLength'))
        r = self.rts.t.by_name
        self.unit_id, self.unit_node, self.unit_player = r['mUnitID'].offset, r['mTileNode'].offset, r['mPlayer'].offset
        self.unit_class = self.unit.t.by_name['mUnitClass'].offset
        self.unit_stats = self.unit.t.by_name['mStats'].offset
        self.unit_goal = self.complex.t.by_name['mGoalState'].offset
        self.classes = {}

    def ref(self, ptr):
        """A unit pointer as the unit's id (-1 none, -2 not readable)."""
        if not ptr:
            return 0xffffffff
        try:
            return self.p.u32(ptr + self.unit_id)
        except OSError:
            return 0xfffffffe

    def class_of(self, ptr):
        """The unit class's name (classes are loaded once: cached for the run)."""
        v = self.classes.get(ptr)
        if v is None:
            try:
                s, n = self.p.ptr(ptr + self.class_name[0]), self.p.u32(ptr + self.class_name[1])
                v = self.p.read(s, min(n, 96)).decode('latin-1') if s and n else ''
            except OSError:
                v = '?'
            self.classes[ptr] = v
        return v

    def terrain(self, mp):
        """The terrain mesh's heights: per point row its first column and count (2 x u32), then the points' z."""
        p = self.p
        rows, count = p.ptr(mp + self.mesh_rows), p.u32(mp + self.mesh_count)
        size, start, number, points = self.row
        psize, z = self.point
        out = []
        for r in range(min(count, 4096)) if rows else ():
            head = p.read(rows + r * size, size)
            first, n = struct.unpack_from('<I', head, start)[0], struct.unpack_from('<I', head, number)[0]
            at = struct.unpack_from(p.PF, head, points)[0]
            out.append(struct.pack('<2I', first, n))
            if at and 0 < n <= 4096:
                pick = self.pickers.get(n)
                if pick is None:
                    index = [k * psize + z + b for k in range(n) for b in range(4)]
                    pick = self.pickers[n] = operator.itemgetter(*index)
                out.append(bytes(pick(p.read(at, n * psize))))
        return b''.join(out)

    def path(self, b):
        """A complex unit's waypoints, their bytes one after the other (at most 256)."""
        p = self.p
        table, mapsize, first, count = (struct.unpack_from(p.PF, b, off)[0] for off in self.waypoints)
        if not table or not mapsize or not 0 < count <= 256:
            return b''
        out = []
        per, size = self.waypoints_per_block, self.waypoint_size
        for i in range(count):
            block, slot = divmod(first + i, per)
            at = p.ptr(table + (block % mapsize) * p.P)
            out.append(p.read(at + slot * size, size) if at else bytes(size))
        return b''.join(out)

    def light(self):
        """A PT between two hashed ones (--hash-every): the random states, inputs and tick counters only."""
        p, a = self.p, self.a
        p.new_sample()
        pb = p.read(p.ptr(a['physics']), self.physics.size)
        pv = lambda n: self.physics.t.value(pb, n)
        mp = p.ptr(a['world'] + self.world_map)
        return '%08x %08x - %d %d.%d' % (pv('mRandom.mSeed'), p.u32(mp + self.map_random) if mp else 0, p.u32(a['inputs']),
                                         pv('mCurrentTick'), pv('mTicksToProcess'))

    def sample(self, full=False):
        p, a, P = self.p, self.a, self.p.P
        p.new_sample()
        ph = self.physics
        pb = p.read(p.ptr(a['physics']), ph.size)
        pv = lambda n: ph.t.value(pb, n)
        world = a['world']
        nplayers = min(p.u32(world + self.world_nplayers), 17)
        players = [p.ptr(world + self.world_players + P * i) for i in range(nplayers)]
        mp = p.ptr(world + self.world_map)
        maprng = p.u32(mp + self.map_random) if mp else 0
        inputs = p.u32(a['inputs'])
        index = {ptr: i for i, ptr in enumerate(players) if ptr}
        hw = [h64() for _ in range(nplayers + 1)]; hf = [h64() for _ in range(nplayers + 1)]   # [-1]: no player
        snap = dict(physics=pb.hex(), maprng=maprng, inputs=inputs, players=[], units=[], stats=[]) if full else None
        stats = {}   # statistics record -> (whole bytes, float bytes, its index in the snapshot): shared by a class's units
        for i, pl in enumerate(players):
            if not pl:
                continue
            b = p.read(pl, self.player.size)
            hb = self.player.hashed(b)
            hw[i].update(self.player.whole(hb)); hf[i].update(self.player.float(hb))
            if full:
                snap['players'].append(dict(index=i, raw=b.hex()))
        head = world + self.world_head
        u = p.ptr(world + self.world_units)
        n = 0
        while u and u != head and n < 200000:
            vt = p.ptr(u)
            r, kind = (self.complex, 0) if vt == a['vt_complex'] else (self.unit, 1) if vt == a['vt_unit'] else (self.rts, 2)
            b = p.read(u, r.size)
            player = struct.unpack_from(p.PF, b, self.unit_player)[0]
            cls = self.class_of(struct.unpack_from(p.PF, b, self.unit_class)[0]) if kind < 2 else ''
            refs = [self.ref(struct.unpack_from(p.PF, b, off)[0]) for _, off in r.refs]
            goal = b''
            if kind == 0:
                g = struct.unpack_from(p.PF, b, self.unit_goal)[0]
                if g:
                    goal = p.read(g, self.goal.size)
            hb = r.hashed(b)
            k = index.get(player, nplayers)
            hw[k].update(r.whole(hb)); hw[k].update(struct.pack('<B%dI' % len(refs), kind, *refs)); hw[k].update(cls.encode('latin-1'))
            if goal:
                hw[k].update(struct.pack('<2I', *[self.goal.t.value(goal, m) for m in GOAL]))
            hf[k].update(r.float(hb))
            path = b''
            if kind == 0:
                try:
                    path = self.path(b)
                except OSError:
                    path = b'?'
                hw[k].update(struct.pack('<I', len(path))); hf[k].update(path)
            st = struct.unpack_from(p.PF, b, self.unit_stats)[0] if kind < 2 else 0
            if st:
                if st not in stats:
                    sb = p.read(st, self.stats.size)
                    stats[st] = (self.stats.whole(sb), self.stats.float(sb), len(stats))
                    if full:
                        snap['stats'].append(dict(player=index.get(player, -1), cls=cls, raw=sb.hex()))
                hw[k].update(stats[st][0]); hf[k].update(stats[st][1])
            if full:
                snap['units'].append(dict(id=struct.unpack_from('<I', b, self.unit_id)[0], player=index.get(player, -1),
                                          kind=('complex', 'unit', 'other')[kind], cls=cls, raw=b.hex(), goal=goal.hex(),
                                          stats=stats[st][2] if st else -1, path=path.hex(),
                                          refs=dict(zip([name for name, _ in r.refs], refs))))
            n += 1
            link = struct.unpack_from(p.PF, b, self.unit_node)[0]
            if not link:
                break
            u = p.ptr(link + self.link_next)
        heights = self.terrain(mp) if mp else b''
        terrain = h64(heights).hexdigest()[:8]
        if full and terrain != self.last_terrain:
            snap['terrain'] = heights.hex(); self.last_terrain = terrain
        dw = [x.digest() for x in hw]; df = [x.digest() for x in hf]
        whole = h64(struct.pack('<%dI' % (len(PHYSICS_WHOLE) + 1), *[pv(m) for m in PHYSICS_WHOLE], n), *dw).hexdigest()
        flt = h64(struct.pack('<%df' % len(PHYSICS_FLOAT), *[pv(m) for m in PHYSICS_FLOAT]), *df).hexdigest()
        line = '%08x %08x %d %d %d.%d %s %s %s %s' % (pv('mRandom.mSeed'), maprng, n, inputs, pv('mCurrentTick'),
                                                      pv('mTicksToProcess'), whole, flt, terrain,
                                                   ' '.join('%s/%s' % (w.hex()[:8], f.hex()[:8]) for w, f in zip(dw, df)))
        return pv('mNumTicksDone'), line, snap


def open_events(name):
    acc = 0x00100002   # SYNCHRONIZE | EVENT_MODIFY_STATE
    ev = [k32.OpenEventW(acc, False, 'Local\\ee_ptsync_%s_%s' % (name, k)) for k in ('req', 'ack', 'on')]
    return ev if all(ev) else None


def opener(path):
    path = pathlib.Path(path); path.parent.mkdir(parents=True, exist_ok=True)
    return gzip.open(path, 'wt', encoding='ascii', compresslevel=6) if path.suffix == '.gz' else open(path, 'w', encoding='ascii')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--stage', required=True, help='stage dir (build/boot/<name>); the game is the --program running from it')
    ap.add_argument('--program', default='EE-AOC.exe', help='the file name the stage holds the game under (default '
                                                           'EE-AOC.exe; game_session.py --as-built: the build\'s own)')
    ap.add_argument('--map', help="a build's map (<build>/exe/EE-AOC.map: addresses by name, layout.json beside); omit "
                                  'for the original image')
    ap.add_argument('--exe', help='accepted for ee\'s session hook (the image is the one in the stage)')
    ap.add_argument('--out', required=True, help='stream path (.gz to compress); snapshots go to <out minus .gz/.txt>.snap.jsonl.gz')
    ap.add_argument('--mode', choices=['sync'], default='sync', help='accepted for ee\'s session hook')
    ap.add_argument('--sync-name', help='event name shared with exe_boot --pt-sync (default: the stage dir name)')
    ap.add_argument('--snapshot-every', type=int, default=100, help='full snapshot every N PT (0: none)')
    ap.add_argument('--full-at', default='', help='comma list of PTs with a full snapshot')
    ap.add_argument('--hash-every', type=int, default=1, help='units, players and terrain are read and hashed every N PT '
                                                             'and at the snapshots; the other PTs hold "-" for nunits '
                                                             'and no hashes (a long session: the walk is most of its time)')
    ap.add_argument('--stop-after', type=int, help='after this PT: full snapshot, write <stage>/stop.request and exit')
    ap.add_argument('--wait', type=float, default=1800, help='seconds to wait for the game process / events')
    a = ap.parse_args()
    layout = build_dir(a.map) if a.map else F.VC6
    rva = resolve(a.map)
    name = a.sync_name or pathlib.Path(a.stage).name
    full_at = {int(x) for x in a.full_at.split(',') if x}
    out = pathlib.Path(a.out)
    snap_path = out.with_name(out.name.removesuffix('.gz').removesuffix('.txt') + '.snap.jsonl.gz')
    deadline = time.monotonic() + a.wait
    while not (events := open_events(name)):
        if time.monotonic() > deadline:
            sys.exit('record: no pt-sync events %s (harness not started with --pt-sync?)' % name)
        time.sleep(0.05)
    while (pid := find_pid(a.stage, a.program)) is None:
        if time.monotonic() > deadline:
            k32.ResetEvent(events[2])
            sys.exit('record: no game process')
        time.sleep(0.1)
    proc = Proc(pid, 4 if layout == F.VC6 else 8)
    base = proc.base()
    addr = {k: base + v for k, v in rva.items()}
    s = Sampler(proc, addr, layout)
    k32.SetEvent(events[2])   # attach (the process exists long before its first PT)
    print('attached to pt sync', name, flush=True)
    records = (s.complex, s.unit, s.rts, s.player, s.physics, s.goal, s.stats)
    header = dict(tool='tools/harness/differential/record.py', version=VERSION, image='build' if a.map else 'original',
                  layout=str(layout), map=a.map, pid=pid, sync_name=name, snapshot_every=a.snapshot_every,
                  game=F.build_game(layout) if a.map else 'aoc', program=a.program,
                  absent={r.t.cls: r.absent for r in records if r.absent}, extra={r.t.cls: r.extra for r in records if r.extra},
                  definition=definition(), base='%x' % base, addresses={k: '%x' % v for k, v in addr.items()},
                  columns='pt rng maprng nunits inputs ct.left whole float terrain player0..n-1,none (whole/float)',
                  started=time.time())
    stream = opener(out)
    snaps = gzip.open(snap_path, 'wt', encoding='ascii', compresslevel=4)
    stream.write('#' + json.dumps(header) + '\n')
    print('recording pid', pid, '->', out, flush=True)
    nsamples = nfail = nsnaps = 0; t_sample = 0.0; t0 = time.perf_counter()
    last_ticks = last_key = None
    try:
        while True:
            if k32.WaitForSingleObject(events[0], 500) != 0:
                if not proc.alive():
                    break
                continue
            line = snap = None
            try:
                ts = time.perf_counter()
                proc.new_sample()
                ticks = proc.u32(proc.ptr(addr['physics']) + s.physics.t.by_name['mNumTicksDone'].offset)
                # key rule (ee's ptsync.h): mNumTicksDone while it advances, else the previous key + 1 (engine end)
                pt = last_key + 1 if last_ticks is not None and ticks == last_ticks else ticks
                last_ticks = ticks; last_key = pt
                stop = a.stop_after is not None and pt >= a.stop_after
                full = (a.snapshot_every and pt % a.snapshot_every == 0) or pt in full_at or stop
                if a.hash_every > 1 and pt % a.hash_every and not full:
                    line = s.light()
                else:
                    _, line, snap = s.sample(full)
                if snap:
                    snap = dict(pt=pt, **snap)
                t_sample += time.perf_counter() - ts
            except OSError as e:
                nfail += 1
                print('sample failed:', e, flush=True)
            k32.SetEvent(events[1])
            if line is None:
                continue
            stream.write('%d %s\n' % (pt, line))
            nsamples += 1
            if snap:
                snaps.write(json.dumps(snap) + '\n'); nsnaps += 1
            if nsamples % 2000 == 0:
                stream.flush()
                print('pt %d samples %d mean %.2f ms/sample reads %d' % (pt, nsamples, 1000 * t_sample / nsamples, proc.reads), flush=True)
            if stop:
                (pathlib.Path(a.stage) / 'stop.request').write_text('record --stop-after %d\n' % pt)
                print('stop after PT', pt, flush=True)
                break
    finally:
        k32.ResetEvent(events[2])
        k32.SetEvent(events[1])   # never leave the debugger waiting
        trailer = dict(samples=nsamples, snapshots=nsnaps, failures=nfail, last_pt=last_key, wall=time.perf_counter() - t0,
                       sample_ms=1000 * t_sample / max(nsamples, 1))
        stream.write('#end ' + json.dumps(trailer) + '\n')
        stream.close()
        snaps.close()
        print('done', json.dumps(trailer), flush=True)


if __name__ == '__main__':
    main()
