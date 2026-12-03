"""Generate the C++ table specs (src/Empire Earth/Database/EEDataTextSpecs.h) from specs.json, so the game's text
loader and the Python converter read one layout description.

  python -I tools/eedata/eedata.py cppgen [--check]

The header holds both games' tables (specs.json: Empire Earth's, specs.aoc.json: Art of Conquest's). Where they
differ it uses the game switch's line shapes (tools/game_switch.py): a number as EE_AOC_VALUE(base, aoc), a row or a
whole array only one game has as one EE_AOC_ONLY / EE_BASE_ONLY line.
"""
import pathlib
import sys

import binfmt
import scalars
import specgen

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = ROOT / 'src' / 'Empire Earth' / 'Database' / 'EEDataTextSpecs.h'
TYPES = ['s8', 'u8', 'bool', 's16', 'u16', 's32', 'u32', 'f32', 'pair_f32', 'str']
CONTAINERS = ['count', 'lead', 'fixed', 'events', 'techtree']


def _c(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def _bytes(b, indent):
    """A byte string as C string literals, 32 bytes a line (the literal's own NUL is not part of it)."""
    return ('\n' + indent).join('"' + ''.join(f'\\x{x:02x}' for x in b[i:i + 32]) + '"' for i in range(0, len(b), 32))


def _record(b):
    """A record's bytes for the header: 0 when they are all zero."""
    return _bytes(b, '     ') if any(b) else '0'


def _record1(b):
    """The same on one line (for a line only one game has)."""
    return ' '.join('"' + ''.join(f'\\x{x:02x}' for x in b[i:i + 32]) + '"' for i in range(0, len(b), 32)) if any(b) else '0'


def _value(ee, aoc):
    """A number of the two games."""
    return ee if ee == aoc else f'EE_AOC_VALUE({ee}, {aoc})'


def _games(ee, aoc):
    """One game's line(s), or both games': [lines]. ee / aoc: a list of lines, or None when the game has none."""
    if ee == aoc:
        return ee
    out = []
    if ee is not None:
        out.append('    EE_BASE_ONLY(' + ' '.join(x.strip() for x in ee) + ')')
    if aoc is not None:
        out.append('    EE_AOC_ONLY(' + ' '.join(x.strip() for x in aoc) + ')')
    return out


def _field_row(f, off=None, count=None):
    off = off or '0x%03x' % f['off']
    stat = ', true' if f.get('copy') == 'stat' else ''
    return f'{{{_c(f["name"])}, {off}, {count or f["count"]}, kEEDT_{f["type"]}{stat}}},'


def _field_rows(ee, aoc):
    """The rows of a struct's field table: the fields both games have in one order, each at its game's offset, and
    between them the ones only one game has."""
    fe, fa = binfmt.exported(ee['fields']), binfmt.exported(aoc['fields'])
    ne, na = {f['name'] for f in fe}, {f['name'] for f in fa}
    rows, i, j = [], 0, 0
    while i < len(fe) or j < len(fa):
        if j < len(fa) and fa[j]['name'] not in ne:
            rows.append('    EE_AOC_ONLY(' + _field_row(fa[j]) + ')')
            j += 1
        elif i < len(fe) and fe[i]['name'] not in na:
            rows.append('    EE_BASE_ONLY(' + _field_row(fe[i]) + ')')
            i += 1
        else:
            e, f = fe[i], fa[j]
            assert e['name'] == f['name'] and e['type'] == f['type'] and e.get('copy') == f.get('copy'),                 (ee['name'], e['name'], f['name'])
            rows.append('    ' + _field_row(f, _value(f'0x{e["off"]:03x}', f'0x{f["off"]:03x}'), _value(e['count'], f['count'])))
            i += 1
            j += 1
    return rows


def _struct_row(sname, s):
    return [f'    {{{_c(sname)}, {s["size"]}, kEEDTFields_{sname}, sizeof(kEEDTFields_{sname}) / sizeof(EEDTField),',
            '     ' + _record(binfmt.base_record(s)) + '},']


def _struct_row1(sname, s):
    return [f'{{{_c(sname)}, {s["size"]}, kEEDTFields_{sname}, sizeof(kEEDTFields_{sname}) / sizeof(EEDTField), '
            + _record1(binfmt.base_record(s)) + '},']


def _table_row(spec, name, one):
    t = spec['tables'][name]
    lead = f'kEEDTLead_{name}, {len(t["lead"])}' if t.get('lead') else '0, 0'
    lst = f'{_c(t["list"][0])}, {"true" if t["list"][1] == "s32" else "false"}' if t.get('list') else '0, false'
    rn = spec.get('row_names', {}).get(name)
    rows = f'kEEDTRows_{name}, {len(rn)}' if rn else '0, 0'
    head = (f'{{{_c(name)}, kEEDTC_{t["container"]}, {"true" if t["format"] == "yaml" else "false"}, '
            f'&kEEDTStructs[kEEDTStruct_{t["struct"]}], {lead}, {lst}, {rows},')
    hole = binfmt.hole_record(t, spec['structs'][t['struct']])
    if one:
        return [head + ' ' + _record1(hole) + '},']
    return ['    ' + head, '     ' + _record(hole) + '},']


def _row_names(spec, name):
    rn = spec.get('row_names', {}).get(name)
    if not rn:
        return None
    return ([f'static const EEDTRowName kEEDTRows_{name}[] = {{']
            + [f'    {{{int(k)}, {_c(v)}}},' for k, v in sorted(rn.items(), key=lambda kv: int(kv[0]))] + ['};'])


def _lead(spec, name):
    t = spec['tables'].get(name)
    if not t or not t.get('lead'):
        return None
    return [f'static const char* const kEEDTLead_{name}[] = {{' + ', '.join(_c(x) for x in t['lead']) + '};']


def _flat(lines):
    """Lines one game has, as the switch wants them: unindented when they are both games'."""
    return [] if lines is None else lines


def generate(ee=None, aoc=None):
    ee = ee or specgen.load('ee')
    aoc = aoc or specgen.load('aoc')
    assert ee['format'] == aoc['format']
    es, as_ = ee['structs'], aoc['structs']
    assert [n for n in as_ if n in es] == list(es), 'the struct orders of the two games'
    assert [n for n in aoc['tables'] if n in ee['tables']] == list(ee['tables']), 'the table orders of the two games'
    o = []
    o.append('// GENERATED by tools/eedata/cppgen.py from tools/eedata/specs.json and specs.aoc.json: do not edit (eedata.py')
    o.append('// cppgen). The db table layouts for the text loader (EEDataText.cpp); the Python converter reads the same specs.')
    o.append('#ifndef EE_DATATEXTSPECS_H')
    o.append('#define EE_DATATEXTSPECS_H')
    o.append('')
    o.append('#include <windows.h>                  // (the next header needs it)')
    o.append('#include "lle/LowLevelEngineCore.h"   // the macros of the game switch')
    o.append('')
    o.append(f'#define EEDT_FORMAT_VERSION {ee["format"]}')
    o.append('')
    o.append('enum EEDTType { ' + ', '.join(f'kEEDT_{t}' for t in TYPES) + ' };')
    o.append('enum EEDTContainer { ' + ', '.join(f'kEEDTC_{c}' for c in CONTAINERS) + ' };')
    o.append('')
    o.append('// mIsStat: a field that stats_of / costs_of copies (tools/eedata/overlay.py COPY_GROUPS)')
    o.append('struct EEDTField { const char* mName; unsigned short mOffset; unsigned short mCount; unsigned char mType; '
             'bool mIsStat; };')
    o.append('struct EEDTStruct { const char* mName; unsigned long mSize; const EEDTField* mFields; unsigned long mFieldCount;')
    o.append('                   const char* mBase; };   // the record every row starts from (zero + defaults; 0: all zero)')
    o.append('struct EEDTRowName { long mRow; const char* mName; };')
    o.append('struct EEDTTable {')
    o.append('    const char* mName;            // file stem (db\\<name>.dat)')
    o.append('    unsigned char mContainer;     // EEDTContainer')
    o.append('    bool mYaml;                   // text form: .yaml (else .csv)')
    o.append('    const EEDTStruct* mRecord;')
    o.append('    const char* const* mLead;     // lead string specs: "Name", "Name[n]", "A|B[n]" (interleaved pairs)')
    o.append('    unsigned long mLeadCount;')
    o.append('    const char* mListName;        // trailing list (events, techtree) or 0')
    o.append('    bool mListSigned;')
    o.append('    const EEDTRowName* mRowNames; // text-only checked row labels')
    o.append('    unsigned long mRowNameCount;')
    o.append('    const char* mHole;            // the record of an unlisted row (an empty database row; 0: all zero)')
    o.append('};')
    o.append('')
    o.append('// record sizes (EEDataTextFile.cpp static_asserts them against the structs the loaders read)')
    o.append('enum EEDTRecordSize {')
    for sname, s in as_.items():
        if sname in es:
            o.append(f'    kEEDTSize_{sname} = {_value(es[sname]["size"], s["size"])},')
        else:
            o.append(f'    EE_AOC_ONLY(kEEDTSize_{sname} = {s["size"]},)')
    o.append('};')
    o.append('')
    o.append('// the records by name: an index into kEEDTStructs')
    o.append('enum EEDTStructIndex {')
    for sname in as_:
        o.append(f'    kEEDTStruct_{sname},' if sname in es else f'    EE_AOC_ONLY(kEEDTStruct_{sname},)')
    o.append('};')
    o.append('')
    for sname, s in as_.items():
        sym = 'kEEDTFields_' + sname
        if sname in es:
            o.append(f'static const EEDTField {sym}[] = {{')
            o += _field_rows(es[sname], s)
            o.append('};')
        else:
            o.append(f'EE_AOC_ONLY(static const EEDTField {sym}[] = {{ '
                     + ' '.join(_field_row(f) for f in binfmt.exported(s['fields'])) + ' };)')
    o.append('')
    o.append('static const EEDTStruct kEEDTStructs[] = {')
    for sname, s in as_.items():
        e = es.get(sname)
        if e is not None and _struct_row(sname, e) == _struct_row(sname, s):
            o += _struct_row(sname, s)
        else:
            o += _games(None if e is None else _struct_row1(sname, e), _struct_row1(sname, s))
    o.append('};')
    o.append('')
    for name in aoc['tables']:
        for make in (_lead, _row_names):
            le, la = make(ee, name), make(aoc, name)
            if le == la:
                o += _flat(la)
            else:
                o += [x.strip() for x in _games(le, la)]
    o.append('')
    o.append('static const EEDTTable kEEDTTables[] = {')
    for name in aoc['tables']:
        if name in ee['tables'] and _table_row(ee, name, False) == _table_row(aoc, name, False):
            o += _table_row(aoc, name, False)
        else:
            o += _games(_table_row(ee, name, True) if name in ee['tables'] else None, _table_row(aoc, name, True))
    o.append('};')
    o.append('static const unsigned long kEEDTTableCount = sizeof(kEEDTTables) / sizeof(EEDTTable);')
    o.append('')
    o.append('// CP-1252 byte -> Unicode code point (the five undefined bytes map to the C1 code point of the same value)')
    o.append('static const unsigned short kEEDTCodePage[256] = {')
    cps = [ord(scalars.decode_str(bytes([b]))) for b in range(256)]
    for i in range(0, 256, 16):
        o.append('    ' + ', '.join(f'0x{c:04x}' for c in cps[i:i + 16]) + ',')
    o.append('};')
    o.append('')
    o.append('#endif')
    return ('\n'.join(o) + '\n').encode('ascii')


def run(a):
    new = generate()
    if a.check:
        ok = OUT.exists() and OUT.read_bytes() == new
        print(f'{OUT.name} is ' + ('up to date' if ok else 'STALE: run eedata.py cppgen'))
        return 0 if ok else 1
    OUT.write_bytes(new)
    print(f'-> {OUT}')
    return 0
