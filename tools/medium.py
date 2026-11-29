"""The medium: what a place is and where a unit may go, as the code asks it of the data. The check of its facts.

  python -I tools/medium.py check [--data DIR]   the facts the medium's one texts rest on, over the retail data

Space is a terrain type of the tables (dbterrain's mTerrainType, kTerrainSpace in include/ee/EEMap.h), a movement
domain of the unit classes (kMovementSpace, set by the class ctor from the space categories) and a characteristic
of a random map (PlanetsMap, IsSpaceMap, the moons). Where Empire Earth's text and Art of Conquest's differed only
by asking about space, the two are one text: the code asks, and the data says whether there is any. That leaves
Empire Earth's game as it was only if its data has none of it. `check` reads, from the base game's install as
tools/open_data.py made it (--data DIR, else $EE_OPEN_DATA, else build/open_data: tree-ee-binary), and wants:

  - no terrain record of the space type, and none of a type above it (the class's terrain table is cleared there,
    and the unit's terrain mask's bit 14 is the class's forest crossing: EEUnitClassUpgrade::Init);
  - no unit record of the space categories (the classes of the movement domain space, the space transport);
  - no random map script that names a map characteristic but the ones the base generator defines with no space
    bit (PlanetsMap, EarthMap, MarsMap), nor a define that Art of Conquest's generator alone has (IsSpaceMap, the
    moons): the names its InitializeDefines adds and the base generator's does not (their tokens are declared in
    both games, so the base game would read such a word: no retail script holds one);
  - no map the base game loads from a file (every scenario of its campaigns, Data/Campaigns/*.ssa, and of
    Data/Scenarios and Data/Saved Games) whose map characteristics (EEMap::Load's mMapCharacteristics) have a
    space bit, nor a tile whose water info (GETerrainMesh::Load's byte) has the space bit kWaterInfoSpace
    (include/lle/GETerrainMeshFlags.h): EEMap::Load retypes such a tile to space.

A scenario's map is its chunk 4 (EEMap::Save: RTSMap::Save's tiles and terrain mesh, then the base terrain, the
characteristics and the cliff terrain; saves up to 0.203 end with the characteristics). Its mesh is found from the
end by the map's size (the chunk's first two words), as GETerrainMesh::CreateFlatMesh lays the rows out, and its
own size words must agree. Art of Conquest's install (tree-binary), when it is there, is read too, to show that the
check sees space where there is some: its table must have a terrain record of the space type and one of its
campaign maps a space tile. Every name and number is read from the headers: nothing is named by hand. Without the
data the check says so and passes (the builds' call).
"""
import argparse
import json
import os
import pathlib
import re
import struct
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE / 'eedata'))
sys.path.insert(0, str(HERE))
import ee   # noqa: E402  (whether the two-game switch is stripped)

TREES = {'ee': ('tree-ee-binary', 'specs.json'), 'aoc': ('tree-binary', 'specs.aoc.json')}
TERRAIN_HEADER = ROOT / 'include' / 'ee' / 'EEMap.h'
CLASS_HEADER = ROOT / 'include' / 'ee' / 'EEUnitClassIDs.h'
RM_HEADER = ROOT / 'include' / 'ee' / 'EERandomMapIDs.h'
MESH_HEADER = ROOT / 'include' / 'lle' / 'GETerrainMeshFlags.h'
MAP_CHUNK = 4               # EESaveLoad's chunk tag of the map (EEMap::Save)
OLD_MAP_MINOR = 0xcb        # EEMap::Load: a save of version 0 up to this minor has no cliff terrain after them
SPACE_CATEGORIES = ('kUnitCategorySpaceship', 'kUnitCategorySpaceBuilding', 'kUnitCategorySpaceTransport',
                    'kUnitCategoryPlanetSpaceship')


def enum_value(path, name):
    m = re.search(r'\b' + name + r'\s*=\s*(0x[0-9a-fA-F]+|\d+)', path.read_text())
    if m is None:
        raise SystemExit(f'{name} is not in {path.relative_to(ROOT)}')
    return int(m.group(1), 0)


def data_dir(arg):
    for d in (arg, os.environ.get('EE_OPEN_DATA'), ROOT / 'build' / 'open_data'):
        if d and (pathlib.Path(d) / TREES['ee'][0] / 'Data' / 'Db' / 'dbterrain.dat').is_file():
            return pathlib.Path(d)
    return None


def records(data, game, table):
    import binfmt
    folder, spec_name = TREES[game]
    spec = json.loads((HERE / 'eedata' / spec_name).read_text())
    fields = {f['name']: f for f in spec['structs'][spec['tables'][table]['struct']]['fields']}
    t = binfmt.parse(table, (data / folder / 'Data' / 'Db' / (table + '.dat')).read_bytes(), spec)
    return [{n: binfmt.field_value(f, r.rec) for n, f in fields.items() if f['type'] == 's32'} for r in t.rows]


def map_types():
    """The base generator's map characteristics by name (InitializeMapTypes' AddMapType calls with a number)."""
    unit = ROOT / 'src' / 'Empire Earth' / 'Random Map' / 'Random Map Generators' / 'Default' / 'Unit10.cpp'
    return {m.group(1): int(m.group(2), 0)
            for m in re.finditer(r'AddMapType\("(\w+)",\s*"(0x[0-9A-Fa-f]+|\d+)"\)', unit.read_text())}


def aoc_defines():
    """The random map defines only Art of Conquest's generator has: the names its InitializeDefines adds (AddDefine)
    that the base generator's does not. Their tokens are declared in both games (include/ee/EERandomMapIDs.h), so
    the base game's ParseLine may know them: what keeps the base game as it was is that no script of its names
    one, which the check below wants."""
    unit = pathlib.Path('Empire Earth') / 'Random Map' / 'Random Map Generators' / 'Default' / 'Unit10.cpp'
    names = [set(re.findall(r'AddDefine\("(\w+)"', (root / unit).read_text(encoding='latin-1')))
             if (root / unit).is_file() else set()
             for root in (ROOT / 'src', pathlib.Path(ee.AOC_SRC))]
    return sorted(names[1] - names[0])


def mesh_counts(inWidth, inHeight):
    """-> (tiles, points) of a mesh of that size, as GETerrainMesh::CreateFlatMesh lays out its rows."""
    rows, start, end, falling, rising, tiles = inWidth + inHeight, inHeight - 1, inHeight, True, True, 0
    for _ in range(rows):
        tiles += end - start + 1
        if falling:
            if start != 0:
                start -= 1
            else:
                falling = False
        else:
            start += 1
        if rising:
            if end != rows - 1:
                end += 1
            else:
                rising = False
        else:
            end -= 1
    rows, start, end, falling, rising, bottom, top, points = inWidth + inHeight + 1, inHeight - 1, inHeight + 1, \
        True, True, 0, 0, 0
    for _ in range(rows):
        points += end - start + 1
        if falling:
            if start != 0:
                start -= 1
            else:
                bottom += 1
                falling = bottom != 2
        else:
            start += 1
        if rising:
            if end != rows - 1:
                end += 1
            else:
                top += 1
                rising = top != 2
        else:
            end -= 1
    return tiles, points


def map_chunk(d):
    """-> (minor version, the map chunk's bytes) of a scenario or saved game, its chunk chain found by scanning."""
    import blast
    for o in range(0x40, min(len(d), 300000)):
        p, found = o, []
        while p + 16 <= len(d):
            major, minor, tag, size = struct.unpack_from('<4I', d, p)
            if tag < 1 or tag > 12 or size > len(d) - p - 16:
                break
            found.append((minor, tag, d[p + 16:p + 16 + size]))
            p += 16 + size
        if p == len(d) and len(found) >= 5:
            for minor, tag, chunk in found:
                if tag == MAP_CHUNK:
                    return minor, blast.explode(chunk) if chunk[:4] == b'PK01' else chunk
    return None, None


def loaded_maps(data, game):
    """-> [(name, characteristics, the tiles' water info bytes, or an error text)] of every map file of the install."""
    import ssa
    base = data / TREES[game][0] / 'Data'
    files = []
    for archive in sorted((base / 'Campaigns').glob('*.ssa')):
        entries, _tags, d = ssa.read_ssa(archive)
        for name, (start, length) in entries.items():
            if name.lower().endswith('.scn'):
                files.append((f'{archive.name}: {name}', ssa.entry_bytes(d, start, length)))
    for folder in ('Scenarios', 'Saved Games'):
        for p in sorted((base / folder).glob('*')):
            if p.suffix.lower() in ('.scn', '.ees'):
                d = p.read_bytes()
                files.append((f'{folder}/{p.name}', ssa.entry_bytes(d, 0, len(d))))
    out = []
    for name, d in files:
        minor, chunk = map_chunk(d)
        if chunk is None:
            out.append((name, None, None, 'no map chunk found'))
            continue
        width, height = struct.unpack_from('<ii', chunk, 0)
        tiles, points = mesh_counts(width, height)
        tail = 4 if minor <= OLD_MAP_MINOR else 8
        mesh = len(chunk) - tail - 4 - (8 + 2 * tiles + 5 * points + 4)
        if mesh < 0 or struct.unpack_from('<ii', chunk, mesh) != (width, height):
            out.append((name, None, None, f'no terrain mesh of the map\'s size {width} x {height} at its end'))
            continue
        characteristics, = struct.unpack_from('<I', chunk, len(chunk) - tail)
        out.append((name, characteristics, chunk[mesh + 9:mesh + 8 + 2 * tiles:2], None))
    return out


def problems(arg, counts):
    data = data_dir(arg)
    if data is None:
        return []
    counts['data'] = True
    found = []
    space = enum_value(TERRAIN_HEADER, 'kTerrainSpace')
    types = sorted({r['mTerrainType'] for r in records(data, 'ee', 'dbterrain')})
    counts['terrain types'] = types
    for t in types:
        if t >= space:
            found.append(f'Empire Earth\'s dbterrain has a record of terrain type {t} (space is {space}): the space '
                         'tests are no longer neutral there')
    categories = {enum_value(CLASS_HEADER, n): n for n in SPACE_CATEGORIES}
    units = records(data, 'ee', 'dbobjects')
    counts['units'] = len(units)
    for r in units:
        if r['mCategory'] in categories:
            found.append(f'Empire Earth\'s dbobjects has a unit of the category {categories[r["mCategory"]]}')
    space_bits = enum_value(RM_HEADER, 'kRMMapPlanetsMap') | enum_value(RM_HEADER, 'kRMMapEarthMap') | \
        enum_value(RM_HEADER, 'kRMMapMarsMap')
    known = map_types()
    banned = aoc_defines()
    # (once the switch is stripped the exe has none of those defines: no script can use one)
    if not banned and not ee.STRIPPED:
        found.append("no random map define that Art of Conquest's generator alone has was found in the two "
                     "generators' InitializeDefines")
    scripts = sorted((data / TREES['ee'][0] / 'Data' / 'Random Map Scripts').rglob('*.rmv'))
    counts['scripts'] = len(scripts)
    for p in scripts:
        text = p.read_text(encoding='latin-1')
        for m in re.finditer(r'^\s*MapCharacteristics\s+(.*)$', text, re.M):
            for word in m.group(1).split('//')[0].split():
                value = known.get(word)
                if value is None:
                    value = int(word, 0) if re.fullmatch(r'0x[0-9A-Fa-f]+|\d+', word) else None
                if value is None or value & space_bits:
                    found.append(f'{p.name}: MapCharacteristics {word} (unknown, or a space characteristic)')
        for word in banned:
            if re.search(r'\b' + word + r'\b', text):
                found.append(f'{p.name}: names {word}, a define of Art of Conquest\'s generator')
    space_tile = enum_value(MESH_HEADER, 'kWaterInfoSpace')
    maps = loaded_maps(data, 'ee')
    counts['maps'] = len(maps)
    for name, characteristics, water, error in maps:
        if error is not None:
            found.append(f'{name}: {error} (the check cannot read it)')
            continue
        if characteristics & space_bits:
            found.append(f'{name}: map characteristics {characteristics:#x} have a space bit')
        spaced = sum(1 for b in water if b & space_tile)
        if spaced:
            found.append(f'{name}: {spaced} tiles of the terrain mesh have the space bit {space_tile:#x}')
    if (data / TREES['aoc'][0] / 'Data' / 'Db' / 'dbterrain.dat').is_file():
        aoc = {r['mTerrainType'] for r in records(data, 'aoc', 'dbterrain')}
        counts['aoc space'] = space in aoc
        if space not in aoc:
            found.append(f'Art of Conquest\'s dbterrain has no record of terrain type {space}: the check reads the '
                         'wrong field')
        aoc_maps = loaded_maps(data, 'aoc')
        counts['aoc space maps'] = sum(1 for _n, _c, water, _e in aoc_maps
                                       if water is not None and any(b & space_tile for b in water))
        if not counts['aoc space maps']:
            found.append('no campaign map of Art of Conquest\'s has a space tile: the check reads the wrong byte')
    return found


def check_or_exit(arg=None):
    """The builds' call."""
    counts = {}
    found = problems(arg, counts)
    for line in found:
        print(line, flush=True)
    if found:
        sys.exit('the medium (tools/medium.py): Empire Earth\'s data has space in it')
    if counts.get('data') is None:
        print('medium: the retail data is not here (--data, $EE_OPEN_DATA), not checked', flush=True)
    return counts


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('command', choices=['check'])
    ap.add_argument('--data')
    a = ap.parse_args()
    counts = check_or_exit(a.data)
    if counts.get('data'):
        print(f'medium: Empire Earth\'s terrain types {counts["terrain types"]}, {counts["units"]} unit records, '
              f'{counts["scripts"]} random map scripts, {counts["maps"]} maps loaded from files: no space; Art of '
              f'Conquest\'s table has the space type: {counts.get("aoc space", "not read")}, its maps with space '
              f'tiles: {counts.get("aoc space maps", "not read")}')


if __name__ == '__main__':
    main()
