"""The kinds a mod's script names things by, against the db tables' layouts: the check that the two cannot drift apart.

  python -I tools/mod_kinds.py check      the kinds, the layouts and the fields' script names agree
  python -I tools/mod_kinds.py list       each table, its kind's word and its fields' script names

A kind (unit, technology, ...) is a global of a mod's script for one db table: the list is kKinds in
src/Empire Earth/Mods/EEModScript.cpp. The tables are the layouts of both games (tools/eedata/specs.json and
specs.aoc.json, which src/Empire Earth/Database/EEDataTextSpecs.h is generated from). `check` wants:

  - every table of a layout a kind's, but the ones closed to scripts (CLOSED, each with its reason);
  - every kind a table of a layout, no word or table twice, no closed table a kind;
  - in every table, each name a script can give a field (the layout's name in any case, the name
    EEModTable::MakeFieldName makes of it) the name of one field only: EEModTable::FindLayoutName never chooses;
  - every field EEModTable::HoldsStringID takes for a string's id (a script writes and reads it as the string's key)
    one whole number of 32 bits of the record; the fields that hold a string's id in some rows only (ROW_NUMBERS: a
    number control's mStringTableBegin and mStringTableEnd hold its number, EEModHoldsStringID in EEModScript.cpp)
    fields of their table, as is the field that tells the rows apart;
  - every read field of a struct a script's stats_of / costs_of copies from (tools/eedata/overlay.py COPY_GROUPS) a
    stat or identity, with its reason, the same in both games, and the mods' own numbers of those names in that group.

`check` runs with every build (tools/build.py, tools/xbuild.py) and refuses anything else.
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPT = ROOT / 'src' / 'Empire Earth' / 'Mods' / 'EEModScript.cpp'
TABLE = ROOT / 'src' / 'Empire Earth' / 'Mods' / 'EEModTable.cpp'
SPECS = [ROOT / 'tools' / 'eedata' / 'specs.json', ROOT / 'tools' / 'eedata' / 'specs.aoc.json']

# The tables no kind is for, on purpose -> why
CLOSED = {
    'dbcivpowers': 'the civ powers\' table and the manager that reads it belong to a mod\'s native module, not to its '
                   'scripts',
}


def kinds():
    """kKinds: [(word, table)]"""
    text = SCRIPT.read_text(encoding='latin-1')
    body = text[text.index('} kKinds[] = {'):]
    body = body[:body.index('};')]
    return re.findall(r'\{\s*"([a-z_]+)"\s*,\s*"([a-z]+)"\s*\}', body)


def make_field_name(name):
    """EEModTable::MakeFieldName"""
    start = 0
    while start < len(name) and name[start] == '_':
        start += 1
    if len(name) - start >= 2 and name[start] == 'm' and (name[start + 1].isupper() or name[start + 1].isdigit()):
        start += 1
    out = ''
    for i in range(start, len(name)):
        c = name[i]
        if c.isupper() and i > start:
            before = name[i - 1]
            run_end = before.isupper() and i + 1 < len(name) and name[i + 1].islower()
            if before.islower() or before.isdigit() or run_end:
                out += '_'
        out += c.lower()
    return out


# The fields HoldsStringID takes for a string's id that hold one in some rows only -> the field that tells the rows apart
# (EEModHoldsStringID: a number control's, kNumberControlTypes, holds the number the control shows)
ROW_NUMBERS = {
    ('dbuicontrols', 'mStringTableBegin'): 'mControlType',
    ('dbuicontrols', 'mStringTableEnd'): 'mControlType',
}


def holds_string_id(name):
    """EEModTable::HoldsStringID: String in the layout's name, or the name ends in NameID (any case)"""
    return 'String' in name or (len(name) > 6 and name[-6:].lower() == 'nameid')


def string_id_problems():
    out, count = [], 0
    for path in SPECS:
        spec = json.loads(path.read_bytes())
        for table, t in sorted(spec['tables'].items()):
            fields = {f['name']: f for f in spec['structs'][t['struct']]['fields'] if f['cls'] in ('named', 'label')}
            for name in field_names(spec, table):
                if not holds_string_id(name):
                    continue
                count += 1
                f = fields.get(name)
                if f is None or f['type'] not in ('s32', 'u32') or f['count'] != 1:
                    out.append('%s (%s): %s is taken for a string\'s id (EEModTable::HoldsStringID) and is no whole '
                               'number of 32 bits of the record' % (table, path.name, name))
                if (table, name) in ROW_NUMBERS and ROW_NUMBERS[table, name] not in fields:
                    out.append('%s (%s): %s holds a string\'s id by its row\'s %s, which the table has not'
                               % (table, path.name, name, ROW_NUMBERS[table, name]))
        for table, name in ROW_NUMBERS:
            if table not in spec['tables'] or name not in field_names(spec, table):
                out.append('%s (%s): no field %s, which ROW_NUMBERS names' % (table, path.name, name))
    # kNumberControlTypes: the values of the control types its comment names (lle/UIControlsTable.h)
    text = SCRIPT.read_text(encoding='latin-1')
    m = re.search(r'((?://[^\n]*\n)+)static const long kNumberControlTypes\[\] = \{([^}]*)\};', text)
    header = (ROOT / 'include' / 'lle' / 'UIControlsTable.h').read_text(encoding='latin-1')
    enum = {n: int(v, 0) for n, v in re.findall(r'^\s*(kDbControl\w+) = (0x[0-9a-fA-F]+|\d+),', header, re.M)}
    named = sorted(enum.get(n, -1) for n in re.findall(r'kDbControl\w+', m.group(1))) if m else None
    if named is None or named != sorted(int(v, 0) for v in re.findall(r'0x[0-9a-fA-F]+|\d+', m.group(2))):
        out.append('EEModScript.cpp: kNumberControlTypes is not the values of the control types its comment names')
    return out, count


def field_names(spec, table):
    """EEModTable::GetFieldNames: the lead strings' names, the record's fields (the ones the text form has), the
    trailing list"""
    t = spec['tables'][table]
    out = []
    for lead in t.get('lead') or []:
        names = lead.split('[')[0]
        out += names.split('|')
    out += [f['name'] for f in spec['structs'][t['struct']]['fields'] if f['cls'] in ('named', 'label')]
    if t.get('list'):
        out.append(t['list'][0])
    return out


def layouts():
    """{table: {game's spec file name: [field names]}}"""
    out = {}
    for path in SPECS:
        spec = json.loads(path.read_bytes())
        for table in spec['tables']:
            out.setdefault(table, {})[path.name] = field_names(spec, table)
    return out


def problems():
    out = []
    found = kinds()
    tables = layouts()
    if not found:
        out.append('%s: no kind read from kKinds' % SCRIPT.relative_to(ROOT))
    words = [w for w, _ in found]
    stems = [t for _, t in found]
    for word, table in found:
        if words.count(word) > 1:
            out.append('the kind %s is in kKinds more than once' % word)
        if stems.count(table) > 1:
            out.append('the table %s has more than one kind' % table)
        if table not in tables:
            out.append('the kind %s: %s is no table of the layouts' % (word, table))
        if table in CLOSED:
            out.append('the kind %s: %s is closed to scripts (%s)' % (word, table, CLOSED[table]))
    for table in sorted(tables):
        if table not in stems and table not in CLOSED:
            out.append('the table %s has no kind in kKinds (or a line in CLOSED, tools/mod_kinds.py, that says why)'
                       % table)
    for table in sorted(CLOSED):
        if table not in tables:
            out.append('CLOSED names %s, which is no table of the layouts' % table)
    for table, games in sorted(tables.items()):
        for game, names in sorted(games.items()):
            owner = {}
            for name in names:
                for key in {name.lower(), make_field_name(name)}:
                    if key in owner and owner[key].lower() != name.lower():
                        out.append('%s (%s): %s and %s both answer to the name %s' % (table, game, owner[key], name, key))
                    owner.setdefault(key, name)
    return out + string_id_problems()[0] + copy_group_problems()


def copy_group_problems():
    """What a script's stats_of / costs_of copies (tools/eedata/overlay.py COPY_GROUPS, written into the specs by
    specgen.py): every read field of a struct that has groups has one (stat or identity) and a reason, in both games'
    specs; a struct's field has one group in both; and each of the mods' own numbers (kModOwnNumbers, EEModTable.cpp)
    named as a field of the record of its table is in that field's group."""
    out = []
    groups = {}   # (struct, field) -> group
    tables = {}   # table -> struct
    for path in SPECS:
        spec = json.loads(path.read_text(encoding='utf-8'))
        for table, t in spec['tables'].items():
            tables[table] = t['struct']
        for sname, st in spec['structs'].items():
            if not any('copy' in f for f in st['fields']):
                continue
            for f in st['fields']:
                if f['cls'] != 'named':
                    continue
                if f.get('copy') not in ('stat', 'identity') or not f.get('why'):
                    out.append('%s: %s.%s has no copy group or no reason (tools/eedata/overlay.py COPY_GROUPS)'
                               % (path.name, sname, f['name']))
                    continue
                if groups.setdefault((sname, f['name']), f['copy']) != f['copy']:
                    out.append('%s.%s: stat in one game, identity in the other' % (sname, f['name']))
    text = TABLE.read_text(encoding='latin-1')
    body = text[text.index('} kModOwnNumbers[kModOwnNumberCount] = {'):]
    body = body[:body.index('};')]
    for table, field, stat in re.findall(r'\{"(\w+)", "(\w+)", (true|false)\}', body):
        for (sname, name), group in groups.items():
            if tables.get(table) == sname and make_field_name(name) == field and (group == 'stat') != (stat == 'true'):
                out.append('kModOwnNumbers (%s): %s %s is %s, its record field %s.%s is %s'
                           % (TABLE.relative_to(ROOT), table, field, 'a stat' if stat == 'true' else 'identity',
                              sname, name, group))
    return out


def check_or_exit():
    found = problems()
    if found:
        for line in found:
            print(line)
        sys.exit('the mods\' kinds (tools/mod_kinds.py) and the tables\' layouts do not agree')


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1] == 'list':
        words = {t: w for w, t in kinds()}
        for table, games in sorted(layouts().items()):
            names = sorted({make_field_name(n) for g in games.values() for n in g})
            print('%s  %s\n    %s\n' % (table, words.get(table, '(closed: %s)' % CLOSED.get(table, '?')), ' '.join(names)))
    elif len(sys.argv) == 2 and sys.argv[1] == 'check':
        check_or_exit()
        print('mod kinds: %d, one for each table of the layouts but %d closed (%s); no two fields of a table answer to '
              'one name; %d fields of the layouts hold a string\'s id (%d of a table in some rows only)'
              % (len(kinds()), len(CLOSED), ', '.join(sorted(CLOSED)), string_id_problems()[1], len(ROW_NUMBERS)))
    else:
        sys.exit(__doc__)
