"""The facts of the retail tables a shared text stands on: the proof that a number read from the data in place of a
constant, or Art of Conquest's text taken by Empire Earth, gives each game what its original gave.

  python -I tools/data_facts.py check [--data DIR]   every fact below, over both games' retail tables

A fact is a statement about the tables the game loads, evaluated over the retail tables (both games' where both
games read the text, Empire Earth's where Art of Conquest's text is taken because Empire Earth's data never reaches
what it adds). Each names the code it stands for; DEVIATIONS.md ("Art of Conquest as a mod") gives it as the reason.
The tables are read as the game reads them: DIR (else $EE_OPEN_DATA, else build/open_data) holds
tree-ee-binary/Data/Db and tree-binary/Data/Db, made by tools/open_data.py. Nothing here names a row: the numbers
are the original code's constants. `check` runs with every build (tools/build.py, tools/xbuild.py) when the retail
tables are there.
"""
import argparse
import json
import os
import pathlib
import re
import struct
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'eedata'))
import binfmt   # noqa: E402

ROOT = HERE.parent
TABLES = {'ee': ('tree-ee-binary', 'specs.json'), 'aoc': ('tree-binary', 'specs.aoc.json')}
NONE = (-1, 0xffffffff)

# the original code's constants
kUnitCategoryBomb = 0xb                          # include/ee/EEUnitClassIDs.h
kFamilyBound = {'ee': 0x39, 'aoc': 0x3c}         # EEUnitSet::AddFamily: a family below it
kDamageTableLimit = {'ee': 57, 'aoc': 60}        # EETerrainTypeTable::LoadDamageTables: the most rows it took
kDamageColumns = 0x44                            # EEDamageTableRecord::mDamage: a damage row's columns
kSpaceClasses = (0x300, 0x2ff, 0x2fd, 0x2fe)     # EECPCivilizationManager: anti-air, gate, tower, wall
kOriginalEpochCount = {'ee': 14, 'aoc': 15}      # include/ee/EETechTreeTechID.h
kTechEpochSpace = 14                             # include/ee/EETechTreeTechID.h
kUnitSetParatrooperBombers = 0x96               # EEUnitClass::CreateUnitClasses (Art of Conquest's): mIsParatrooperBomber
kUnitSetBoobyTraps = 0x97                       # EEUnitClass::CreateUnitClasses (Art of Conquest's): mIsBoobyTrap
kWorldDamageScales = 0x59                       # EETerrainTypeTable::LoadDamageTables (Art of Conquest's): world row
kUnitTypeParatrooperPlane = 0x2e1                # include/ee/EEUnitClassIDs.h
kUnitTypeNavyYard = 0x41                         # include/ee/EEUnitClassIDs.h
kUnitCategoryBuilding = 2                        # include/ee/EEUnitClassIDs.h


# Art of Conquest's gUnitClassStore (0x367 entries), for once the two-game switch is stripped and
# the source holds Empire Earth's alone
kAoCUnitClassStore = 0x367


def unit_class_store():
    """{game: entries} of gUnitClassStore, the original's class table, as its EE_AOC_VALUE in Units/EEUnitClass.cpp
    gives them (once the switch is stripped: its one value, Empire Earth's, and Art of Conquest's record above)"""
    text = (ROOT / 'src' / 'Empire Earth' / 'Units' / 'EEUnitClass.cpp').read_text()
    m = re.search(r'\bgUnitClassStore\[EE_AOC_VALUE\((0x[0-9a-fA-F]+|\d+),\s*(0x[0-9a-fA-F]+|\d+)\)\]', text)
    if m is None:
        m = re.search(r'\bgUnitClassStore\[(0x[0-9a-fA-F]+|\d+)\]', text)
        return {'ee': int(m.group(1), 0), 'aoc': kAoCUnitClassStore}
    return {'ee': int(m.group(1), 0), 'aoc': int(m.group(2), 0)}


kUnitClassTableSize = unit_class_store()         # Units/EEUnitClass.cpp: gUnitClassStore, the original's table


def data_dir(arg):
    for d in (arg, os.environ.get('EE_OPEN_DATA'), ROOT / 'build' / 'open_data'):
        if d and all((pathlib.Path(d) / t / 'Data' / 'Db').is_dir() for t, _ in TABLES.values()):
            return pathlib.Path(d)
    return None


class Game:
    def __init__(self, name, data):
        self.name = name
        folder, spec_name = TABLES[name]
        self.db = data / folder / 'Data' / 'Db'
        self.spec = json.loads((HERE / 'eedata' / spec_name).read_text())

    def table(self, name):
        return binfmt.parse(name, self.data(name), self.spec)

    def data(self, name):
        return (self.db / (name + '.dat')).read_bytes()

    def field(self, table, name):
        st = self.spec['structs'][self.spec['tables'][table]['struct']]
        return next(f for f in st['fields'] if f['name'] == name)

    def value(self, table, row, name):
        f = self.field(table, name)
        v = binfmt.field_value(f, row.rec)
        if f['type'] == 'f32':
            return struct.unpack('<f', struct.pack('<I', v))[0]
        return v


def fact_families(g):
    """EEUnitSet::AddFamily: a family below the family table's row count (gU4E8714: the count at the start of the
    file, which LoadDamageTables takes when it is at most its limit) is one below the original's bound, for every
    family a unit set of the table names (the sets the loader makes: id above 0)"""
    rows = struct.unpack_from('<I', g.data('dbfamily'))[0]
    bad = []
    if rows > kDamageTableLimit[g.name] or rows != len(g.table('dbfamily').rows):
        bad.append(rows)
    for r in g.table('dbunitset').rows:
        if g.value('dbunitset', r, 'mID') <= 0:
            continue
        for v in g.value('dbunitset', r, 'mFamilies'):
            if (0 < v < kFamilyBound[g.name]) != (0 < v < rows):
                bad.append(v)
    return bad, '%d families, %d in the unit sets differ' % (rows, len(bad))


def fact_damage_rows(g):
    """EETerrainTypeTable::LoadDamageTables: the family table's rows (the count at the start of dbfamily.dat) are at
    most the original's limit, which is at most a row's columns: the loader bounded by the columns takes the table
    the original took, and fills it the same"""
    rows = struct.unpack_from('<I', g.data('dbfamily'))[0]
    bad = [rows] if rows > kDamageTableLimit[g.name] or kDamageTableLimit[g.name] > kDamageColumns else []
    return bad, '%d families, the original took %d at most' % (rows, kDamageTableLimit[g.name])


def fact_bomb_launchers(g):
    """EEUCBomb::LaunchProjectile: no class whose projectile is a bomb has a launch pitch (a bomb's launcher is the
    class that fires it: EEUnitClass::LaunchProjectile, LaunchFromTurret)"""
    objects = g.table('dbobjects').rows
    bombs = {g.value('dbobjects', r, 'mUnitType') for r in objects
             if g.value('dbobjects', r, 'mCategory') == kUnitCategoryBomb}
    bad = [g.value('dbobjects', r, 'mUnitType') for r in objects
           if g.value('dbobjects', r, 'mUnitType') not in NONE
           and g.value('dbobjects', r, 'mProjectileType') in bombs and g.value('dbobjects', r, 'mLaunchPitch') != 0.0]
    return bad, '%d bomb classes, %d launchers with a pitch' % (len(bombs), len(bad))


def fact_no_space_epoch(g):
    """EECPCivilizationManager's GetAntiAirClass, GetGateClass, GetTowerClass, GetWallClass: the tech tree's epochs
    are the original's, each at its place, and none is the space epoch"""
    epochs = g.table('dbtechtree').epochs
    ids = [g.value('dbtechtree', e.epoch, 'mID') for e in epochs]
    bad = [i for i in ids if i == kTechEpochSpace]
    if ids != list(range(kOriginalEpochCount[g.name])):
        bad.append(ids)
    return bad, '%d epochs' % len(ids)


def fact_space_classes(g):
    """EECPCivilizationManager's GetAntiAirClass, GetGateClass, GetTowerClass, GetWallClass: the tech tree's epochs
    are the original's, each at its place, and the unit class table holds each space epoch class (a class of the
    table is the unit type of a row: EEUnitClass::RegisterUnitClass)"""
    epochs = g.table('dbtechtree').epochs
    ids = [g.value('dbtechtree', e.epoch, 'mID') for e in epochs]
    types = {g.value('dbobjects', r, 'mUnitType') for r in g.table('dbobjects').rows}
    bad = [c for c in kSpaceClasses if c not in types]
    if ids != list(range(kOriginalEpochCount[g.name])):
        bad.append(ids)
    return bad, '%d epochs, %d of %d space classes held' % (len(ids), len(kSpaceClasses) - len(bad), len(kSpaceClasses))


def fact_unit_class_table(g):
    """EEGrowUnitClassTable (EEUnitClass::CreateUnitClasses, RegisterUnitClass): the unit table's rows (the count at
    the start of dbobjects.dat, which gDatabaseObjects takes) are no more than the original's class table holds, and
    every unit type a row registers is below it: the class table keeps the original's store and its size"""
    rows = struct.unpack_from('<I', g.data('dbobjects'))[0]
    bad = []
    if rows > kUnitClassTableSize[g.name] or rows != len(g.table('dbobjects').rows):
        bad.append(rows)
    for r in g.table('dbobjects').rows:
        v = g.value('dbobjects', r, 'mUnitType')
        if v not in NONE and not 0 <= v < kUnitClassTableSize[g.name]:
            bad.append(v)
    return bad, '%d rows, a table of %d' % (rows, kUnitClassTableSize[g.name])


def fact_paratrooper_bombers(g):
    """EECPASGUAirBomber::Retarget, EECPASGAir::GoIdle: the unit set of the paratrooper bombers (mIsParatrooperBomber)
    holds the paratrooper plane's unit type and nothing else (no family, no included set; EEUnitSet::Contains), so
    the flag answers as Art of Conquest's test of that unit type on every class"""
    sets = [r for r in g.table('dbunitset').rows if g.value('dbunitset', r, 'mID') == kUnitSetParatrooperBombers]
    bad = []
    if len(sets) != 1:
        bad.append(len(sets))
    for r in sets:
        types = [v for v in g.value('dbunitset', r, 'mUnitTypes') if v not in NONE]
        families = [v for v in g.value('dbunitset', r, 'mFamilies') if v not in NONE and v != 0]
        if types != [kUnitTypeParatrooperPlane] or families or g.value('dbunitset', r, 'mIncludedSet') not in NONE:
            bad.append((types, families))
    return bad, '%d sets of the id, %d differ' % (len(sets), len(bad))


def fact_no_flag_sets(g):
    """EEUnitClass::CreateUnitClasses: Empire Earth's unit set table has no set of the paratrooper bombers (0x96) or
    of the booby traps (0x97), so the flags Art of Conquest's lines set from them (mIsParatrooperBomber,
    mIsBoobyTrap) are false on every class of a base game, as Empire Earth's text set them"""
    ids = [g.value('dbunitset', r, 'mID') for r in g.table('dbunitset').rows]
    bad = [i for i in (kUnitSetParatrooperBombers, kUnitSetBoobyTraps) if i in ids]
    return bad, '%d sets, the largest id %d' % (len(ids), max(i for i in ids if i not in NONE))


def fact_world_rows(g):
    """EETerrainTypeTable::LoadDamageTables: Empire Earth's world table has no row 0x59 (the damage tables' two scales,
    Art of Conquest's), so EEWorldTable's read with a default gives the original's 0.714 and 1.4"""
    count = len(g.table('dbworld').rows)
    return ([count] if count > kWorldDamageScales else []), '%d rows' % count


def fact_navy_yard_building(g):
    """EEUnitClass::GetNumGoalQueues, one text: Empire Earth's navy yard (unit type 0x41) is a building (category 2), so
    Art of Conquest's navy yard line, its value Empire Earth's 2, answers as Empire Earth's building rule did"""
    rows = [r for r in g.table('dbobjects').rows if g.value('dbobjects', r, 'mUnitType') == kUnitTypeNavyYard]
    categories = [g.value('dbobjects', r, 'mCategory') for r in rows]
    bad = [c for c in categories if c != kUnitCategoryBuilding]
    return (bad if rows else ['none']), '%d navy yards, %d not buildings' % (len(rows), len(bad))


FACTS = [('ee', fact_families), ('aoc', fact_families), ('ee', fact_damage_rows), ('ee', fact_bomb_launchers),
         ('ee', fact_no_space_epoch), ('aoc', fact_space_classes), ('ee', fact_unit_class_table),
         ('aoc', fact_unit_class_table), ('aoc', fact_paratrooper_bombers),
         ('ee', fact_no_flag_sets), ('ee', fact_world_rows), ('ee', fact_navy_yard_building)]


def results(data):
    """[(holds, the fact's lines)], one per fact."""
    games = {}
    out = []
    for name, fact in FACTS:
        g = games.setdefault(name, Game(name, data))
        bad, what = fact(g)
        lines = ['%s %s: %s: %s' % ('ok  ' if not bad else 'FAIL', name, fact.__name__[5:], what)]
        if bad:
            lines.append('     %s' % fact.__doc__.split('\n')[0])
        out.append((not bad, lines))
    return out


def check_or_exit(arg=None):
    """The builds' call."""
    data = data_dir(arg)
    if data is None:
        print('data facts: the retail tables are not here (--data, $EE_OPEN_DATA), not checked', flush=True)
        return None
    found = [lines for holds, lines in results(data) if not holds]
    for lines in found:
        for line in lines:
            print(line, flush=True)
    if found:
        sys.exit('the data facts (tools/data_facts.py): %d of %d do not hold' % (len(found), len(FACTS)))
    return data


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('command', choices=['check'])
    ap.add_argument('--data')
    a = ap.parse_args()
    data = data_dir(a.data)
    if data is None:
        sys.exit('the retail tables are not here (--data DIR, $EE_OPEN_DATA)')
    failed = 0
    for holds, lines in results(data):
        for line in lines:
            print(line)
        failed += not holds
    print('data facts: %d of %d hold' % (len(FACTS) - failed, len(FACTS)))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
