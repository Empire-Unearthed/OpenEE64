"""The data facts behind the function pairs the base game took from Art of Conquest (DEVIATIONS.md, "Art of Conquest
as a mod"): each pair whose sameness in a base game rests on what Empire Earth's retail tables hold.

  python -I tools/adopt_facts.py check [--data DIR]   every fact holds over Empire Earth's retail tables

A fact selects the rows of one table by a field (the kind of thing the function is about, its value the constant of
include/ee the code names, or one of several), or takes every row of the table (no field), and wants a test true on
every selected row (the rows with an mID below 0, the table's holes, aside); a fact with no test (None) is of the
other kind: it wants the field to select no row at all (Empire Earth has no such thing). One fact, texture_names, is
over every table's strings and the models' texture names against the data's files. The tables are read as
tools/unit_roles.py reads them (--data DIR, else $EE_OPEN_DATA, else build/open_data: a folder with
tree-ee-binary/Data/Db, made by tools/open_data.py): a row is its one-value fields, its strings (the text up to the
NUL) and its lead strings, by name. Art of Conquest's tables are counted too, to show where its text differs: they
need not hold. `check` runs with every build (tools/build.py, tools/xbuild.py) when the retail tables are there.
"""
import argparse
import functools
import json
import os
import pathlib
import re
import struct
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'eedata'))

ROOT = HERE.parent
TABLES = {'ee': ('tree-ee-binary', 'specs.json'), 'aoc': ('tree-binary', 'specs.aoc.json')}

# EEUnitClass ctor: the categories whose kind is the building kind (kUnitKindBuilding), and the flags it then adds to
# the kind
BUILDING_CATEGORIES = ('kUnitCategoryBuilding', 'kUnitCategoryBuilding19', 'kUnitCategoryNavalBuilding',
                       'kUnitCategoryMiningBuilding', 'kUnitCategoryGate')
KIND_FLAGS_ADDED = ('mCanEnterAirTransports', 'mCanEnterLandTransports', 'mCanEnterSeaTransports',
                    'mCanEnterFortresses')

# (the pair, the table, the selecting field (None: every row), the constant its value is (or a tuple: any of them; a
# number where the code names its value as one), the test every selected row passes (None: the field selects no row))
FACTS = [
    ('EECCFire::Start, Initialize, LoadMedia', 'dbcalamity', 'mClassEnum', 'kCalamityFire',
     'mGraphicEffectID1 names a graphic effect', lambda row, ids: row['mGraphicEffectID1'] > 0
     and row['mGraphicEffectID1'] in ids['dbgfxeffects']),
    ('EEE2DSmokePlume::Step', 'dbgfxeffects', 'mKind', 'kEffect2DSmokePlume',
     'mFlag1 is not set', lambda row, ids: not row['mFlag1']),
    ('EETerrainTable::LoadTextures, EELoadTerrainPreviews', 'dbterrain', None, None,
     'mTextureName has no dot', lambda row, ids: b'.' not in row['mTextureName']),
    ('UIBFull::LoadBackground, UIFullBackground::LoadBackground', 'dbuiback', None, None,
     'mTextureFile has no dot', lambda row, ids: b'.' not in row['mTextureFile']),
    ('EEE2DImpact::DrawPass6', 'dbgfxeffects', 'mKind', 'kEffect2DImpact',
     'mIntParam1 is 0', lambda row, ids: not row['mIntParam1']),
    ('EEE2DImpact::DrawPass6 (EEE2DMuzzleFlash::DrawPass6 forwards to it)', 'dbgfxeffects', 'mKind',
     'kEffect2DMuzzleFlash', 'mIntParam1 is 0', lambda row, ids: not row['mIntParam1']),
    ('EEUIFMainGame::GetAttackStance, UpdateCursorKind', 'dbobjects', 'mCategory', BUILDING_CATEGORIES,
     'no flag the class adds to its kind (%s) is set' % ', '.join(KIND_FLAGS_ADDED),
     lambda row, ids: not any(row[f] for f in KIND_FLAGS_ADDED)),
    ('EEUCBuilding::SelectUnitToRelease', 'dbobjects', 'mFamily', 'kUnitFamilySpaceFighter',
     'no unit is of the family', None),
    ('EEPMAirplane::Step0, Step1, Step4 (the roll added to the bank is never -0)', 'dbobjects', 'mCategory',
     ('kUnitCategoryAirplane', 'kUnitCategoryAirAnimal'), 'mMaxRoll is above 0', lambda row, ids: row['mMaxRoll'] > 0),
    # EEUnitClass::GetNumGoalQueues: an airplane (the role airplane: its category) has two goal queues unless its unit
    # type is the airport's (four). The rows mirror EEUnitRoleRule's rule for kUnitRoleAirplane (its category): when
    # that rule or the role's entries widen, widen this selection with it
    ('EEMScrambleAircraft::Execute', 'dbobjects', 'mCategory', 'kUnitCategoryAirplane',
     'mUnitType is not kUnitTypeAirport', lambda row, ids: row['mUnitType'] != constant('kUnitTypeAirport')),
    ('EEE3DIcon::Step, DrawPass6 (EEE3DGoal inherits them)', 'dbgfxeffects', 'mKind', ('kEffect3DIcon', 'kEffect3DGoal'),
     'mIntParam2 is not above 0 (no scrolling texture)', lambda row, ids: not row['mIntParam2'] > 0),
    ('EEE3DIcon::Queue (EEE3DGoal inherits it)', 'dbgfxeffects', 'mKind', ('kEffect3DIcon', 'kEffect3DGoal'),
     'mParam10 is not above 0 (no fade-in)', lambda row, ids: not row['mParam10'] > 0),
    ('ApplyEventAttribute', 'dbeffects', None, None,
     'no effect of kind 2 (EEEvent::RunEffect: an attribute) sets the attribute 42 to 45 (a terrain, the '
     'regeneration, the power, the name)', lambda row, ids: not (row['mKind'] == 2 and 42 <= row['mAttribute'] <= 45)),
    # EEUCHelicopter::Update: the stats' regeneration is the class's (EEUnitClassUpgrade::Init; the fact above: no
    # effect sets the attribute 43), so "above 0" asks what "not 0" asked when no class's is below 0
    ('EEUCHelicopter::Update', 'dbobjects', None, None,
     'mRegeneration is not below 0', lambda row, ids: row['mRegeneration'] >= 0),
    ('EEE3DMultiEffect (its three ctors)', 'dbgfxeffects', 'mKind', 'kEffect3DMultiEffect',
     'mLinkedEffectIndex3 names no effect (LoadTable links it to NULL)',
     lambda row, ids: row['mLinkedEffectIndex3'] not in ids['dbgfxeffects places']),
    # EEUIFMGMainGroup::Open: UIForm::GetControl is the form's control at that index, its dbuicontrols row (by mFormID
    # and mFormIndex), or NULL
    ('EEUIFMGMainGroup::Open', 'dbuicontrols', 'mFormIndex', ('kMainGameSmallStatusBar', 'kMainGameMiddleStatusBar'),
     'mFormID is not the main game form\'s (kFormMainGame)', lambda row, ids: row['mFormID'] != constant('kFormMainGame')),
    ('EEAEManager::CollectEffects', 'dbareaeffect', None, None,
     'a row that makes a template (mID above 0: EEAEManager::Load) has mRadius above 0',
     lambda row, ids: row['mID'] <= 0 or row['mRadius'] > 0),
    ('EETechTreeNode::GetIsAvailable', 'dbtechtree', 'mKind', 3, 'no epoch or tech is of the kind', None),
    ('EEPlayer::RecountHeroesAndTeleporters', 'dbobjects', 'mUnitType', 'kUnitTypeTeleporter',
     'no unit is of the unit type', None),
    # EEUnitClass's ctor: mResearchTechnologies holds the record's first mNumAttributes ids, where Empire Earth's held
    # all 200 of mAttributes and the count; its readers read below the count
    ('EEUnitClass ctor (mResearchTechnologies)', 'dbobjects', None, None,
     'mNumAttributes is 0 to 200 (the ids of mAttributes)', lambda row, ids: 0 <= row['mNumAttributes'] <= 200),
    ('EERenderObject::FillUnit, FillGhostRecords (the two heights)', 'dbobjects', 'mUnitType',
     ('kUnitTypeSpaceTurret', 'kUnitTypeOrbitalSpaceStation'), 'no unit is of the types', None),
    ('EEUnitClass::FindImpactUnit', 'dbobjects', 'mUnitType',
     ('kUnitTypeFlamingArrow', 'kUnitTypePilum', 'kUnitTypeCpICBM', 'kUnitTypeMeteor'), 'no unit is of the types', None),

    # EECPResourceCenter::FindBuildSite: a class is the unit class table's entry at its unit type, so a type no row
    # has is never asked for a site
    ('EECPResourceCenter::FindBuildSite', 'dbobjects', 'mUnitType', ('kUnitTypePriestTower', 'kUnitTypeCpMissileBase'),
     'no unit is of the unit type', None),
    ('EEComplexUnit::QueueResearch', 'dbtechtree', 'mKind', 3, 'no epoch or tech is of the kind', None),

    # EEE3DTracers::Step: at the path's end a tracer places its graphic effect's first linked effect, where one is
    ('EEE3DTracers::Step', 'dbgfxeffects', 'mKind', 'kEffect3DTracers',
     'mLinkedEffectIndex1 names no effect (LoadTable links it to NULL)',
     lambda row, ids: row['mLinkedEffectIndex1'] not in ids['dbgfxeffects places']),
    # EECPCivilizationManager::ChooseTransportClass: the computer player's count of its space docks (EECPUnitManager
    # files a unit by its class's unit type)
    ('EECPCivilizationManager::ChooseTransportClass', 'dbobjects', 'mUnitType', 'kUnitTypeSpaceDock',
     'no unit is of the type', None),
    ('EEUnitClass::LevelGround (the two heights)', 'dbobjects', 'mUnitType',
     ('kUnitTypeSpaceTurret', 'kUnitTypeOrbitalSpaceStation'), 'no unit is of the types', None),

    # EEPlayer::mAirTraffic: four controls in both games, Empire Earth's texts make two; a class's air traffic type
    # less one is the control its texts index
    ('EEPlayer::mAirTraffic (Empire Earth\'s texts index the first two)', 'dbobjects', None, None,
     'mAirTrafficType is 0 to 2', lambda row, ids: 0 <= row['mAirTrafficType'] <= 2),
]


def texture_names(data):
    """(holds, the fact's line) of GETextureManager::LoadTexture and ReloadTexture, GETexture::Load: Art of Conquest's
    text asks for a name's .tga before its .sst and takes a name that holds ".sst" as it is, so in a base game it loads
    what Empire Earth's loaded when no name it is asked for holds ".sst" and none is the stem of a .tga file of the data
    (or, given its _n or _row_column, as the terrains and the full backgrounds are, the start of one). The names it is
    asked for are the tables' strings, the models' texture names and the code's own (none of those a .tga's stem, by
    reading: DEVIATIONS.md); the .tga files are the ones the code names whole (GEFindTargaFile)."""
    sys.path.insert(0, str(HERE / 'eemodel'))
    import binfmt
    import cem
    folder, spec_name = TABLES['ee']
    tree = data / folder / 'Data'
    stems = {str(f.relative_to(tree).with_suffix('')).lower() for f in tree.rglob('*') if f.suffix.lower() == '.tga'}

    def reaches(name):
        name = name.lower()
        return '.sst' in name or name in stems or any(s.startswith(name + '_') for s in stems)

    spec = json.loads((HERE / 'eedata' / spec_name).read_text())
    cells = found = 0
    for table, about in sorted(spec['tables'].items()):
        path = tree / 'Db' / (table + '.dat')
        if not path.is_file():
            continue
        parsed = binfmt.parse(table, path.read_bytes(), spec)
        records = parsed.rows if parsed.epochs is None else \
            [r for e in parsed.epochs for r in [e.epoch] + list(e.nodes) if r is not None]
        strings = [f for f in spec['structs'][about['struct']]['fields'] if f['type'] == 'str']
        for r in records:
            for f in strings:
                v = binfmt.field_value(f, r.rec)
                for text in (v if isinstance(v, list) else [v]):
                    text = text[0] if isinstance(text, tuple) else text
                    cells += 1
                    found += reaches(text.split(b'\0')[0].decode('latin-1'))
    models = 0
    for path in sorted(tree.rglob('*.cem')):
        try:
            root = cem.read(path.read_bytes())
        except cem.CemError:
            continue    # not a model: the game's loader refuses it too (no "SSMF" tag) and loads none of its textures
        for model, _ in cem.walk(root):
            for material in model.materials:
                name = cem.cstr(material.texture).decode('latin-1')
                models += 1
                found += reaches(name) or reaches('textures\\' + name)
    return found == 0, ('GETextureManager::LoadTexture, ReloadTexture, GETexture::Load: no string of a table (%d) '
                        'and no texture name of a model (%d) holds ".sst" or names one of the %d .tga files of the '
                        'data: Empire Earth %d of %d' % (cells, models, len(stems), cells + models - found,
                                                        cells + models))


@functools.lru_cache(maxsize=None)
def constant(name):
    """The value of an enum constant or #define of include/ee."""
    pat = re.compile(r'\b%s\s*=\s*(0x[0-9a-fA-F]+|\d+)' % re.escape(name))
    for header in sorted((ROOT / 'include' / 'ee').glob('*.h')):
        m = pat.search(header.read_text(encoding='latin-1'))
        if m:
            return int(m.group(1), 0)
    sys.exit('%s: not in include/ee' % name)


def data_dir(arg):
    for d in (arg, os.environ.get('EE_OPEN_DATA'), ROOT / 'build' / 'open_data'):
        if d and (pathlib.Path(d) / TABLES['ee'][0] / 'Data' / 'Db').is_dir():
            return pathlib.Path(d)
    return None


@functools.lru_cache(maxsize=None)
def rows(data, game, table):
    """Every record of a retail table: [{field: value}] (its one-value fields, floats as floats; its strings and its
    lead strings as their text bytes)."""
    import binfmt
    folder, spec_name = TABLES[game]
    spec = json.loads((HERE / 'eedata' / spec_name).read_text())
    fields = [f for f in spec['structs'][spec['tables'][table]['struct']]['fields']
              if (f['type'] in ('s32', 'u32', 'bool', 'f32') and f['count'] == 1) or f['type'] == 'str']
    lead = spec['tables'][table].get('lead', [])
    parsed = binfmt.parse(table, (data / folder / 'Data' / 'Db' / (table + '.dat')).read_bytes(), spec)
    # dbtechtree keeps its rows in epochs: the epochs' own records, then their techs (the slots that hold one)
    found = parsed.rows if parsed.epochs is None else \
        [r for e in parsed.epochs for r in [e.epoch] + list(e.nodes) if r is not None]
    out = []
    for r in found:
        rec = {}
        for f in fields:
            v = binfmt.field_value(f, r.rec)
            if f['type'] == 'str':
                v = v[0]
            elif f['type'] == 'f32':
                v = struct.unpack('<f', struct.pack('<I', v))[0]
            rec[f['name']] = v
        if len(lead) == len(r.lead):
            rec.update(zip(lead, r.lead))
        out.append(rec)
    return out


def results(data):
    """[(holds, the fact's line)], one per fact."""
    out = []
    for pair, table, field, names, what, test in FACTS:
        if field is None:
            values, which = None, 'every row'
        else:
            names = names if isinstance(names, tuple) else (names,)
            values = {n if isinstance(n, int) else constant(n) for n in names}
            which = '%s %s' % (field, ' or '.join(str(n) for n in names))
        counts = {}
        for game in ('ee', 'aoc'):
            if not (data / TABLES[game][0] / 'Data' / 'Db').is_dir():
                continue
            # a graphic effect's ids, and the places of the rows EEGraphicEffect::LoadTable makes an effect of (an mID
            # above 0): a linked effect's index is a place
            effects = rows(data, game, 'dbgfxeffects')
            ids = {'dbgfxeffects': {r['mID'] for r in effects},
                   'dbgfxeffects places': {i for i, r in enumerate(effects) if r['mID'] > 0}}
            chosen = [r for r in rows(data, game, table)
                      if r.get('mID', 0) >= 0 and (values is None or r[field] in values)]
            counts[game] = (len(chosen), sum(1 for r in chosen if test is None or test(r, ids)))
        n, good = counts['ee']
        if test is None:
            line = '%s: %s of %s (%s selects no row): Empire Earth %d rows' % (pair, what, table, which, n)
            if 'aoc' in counts:
                line += ', Art of Conquest %d' % counts['aoc'][0]
            out.append((n == 0, line))
            continue
        line = '%s: %s of %s (%s): Empire Earth %d of %d' % (pair, what, table, which, good, n)
        if 'aoc' in counts:
            line += ', Art of Conquest %d of %d' % (counts['aoc'][1], counts['aoc'][0])
        out.append((n == good, line))
    out.append(texture_names(data))
    return out


def check_or_exit(arg=None):
    """The builds' call."""
    data = data_dir(arg)
    if data is None:
        print('adopt facts: the retail tables are not here (--data, $EE_OPEN_DATA), not checked', flush=True)
        return None
    found = [line for holds, line in results(data) if not holds]
    for line in found:
        print('FAILS: ' + line, flush=True)
    if found:
        sys.exit('the adopt facts (tools/adopt_facts.py): %d do not hold over Empire Earth\'s retail tables'
                 % len(found))
    return data


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('command', choices=['check'])
    ap.add_argument('--data')
    a = ap.parse_args()
    data = data_dir(a.data)
    if data is None:
        sys.exit('the retail tables are not here (--data DIR, $EE_OPEN_DATA)')
    failed = 0
    for holds, line in results(data):
        failed += not holds
        print(('' if holds else 'FAILS: ') + line)
    if failed:
        sys.exit('%d facts do not hold over Empire Earth\'s retail tables' % failed)
    print('adopt facts: %d, each true on every selected row of Empire Earth\'s retail tables, or selecting none where'
          ' it has no test, and the texture names\' (%s)' % (len(FACTS), data))


if __name__ == '__main__':
    main()
