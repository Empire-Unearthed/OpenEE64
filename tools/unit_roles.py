"""The unit roles (include/ee/EEUnitRoles.h) and the unit-kind tests that ask them: the gate that proves each one.

  python -I tools/unit_roles.py check [--data DIR]   the roles' rules and every converted test agree with the code
                                                     and with the original tests over both retail unit tables
  python -I tools/unit_roles.py list                 the roles and the converted tests, by property, with counts
  python -I tools/unit_roles.py eval EXPR [--game ee|aoc] [--data DIR] [--show]
                                                     how many unit classes EXPR is true for (exploring a test)
  python -I tools/unit_roles.py same EXPR1 EXPR2 [--game ee|aoc] [--data DIR] [--show]
                                                     the unit classes on which two tests differ

A test in the game's code about what kind of unit something is (a list of unit types, a category) becomes a
question asked of the unit's data, so that Empire Earth's text and Art of Conquest's become one text. The question
is a field the unit already has, a property its class kind already answers (IsBuilding, IsLandBuilding), or a role:
a named yes / no of the unit class (EEUnitClass::HasRole). A role's rule is the test the code had, written once on
the unit's type and category (inUnitType, inCategory: the record's mUnitType and mCategory), in EEUnitRoleRule
(src/Empire Earth/Units/EEUnitRoles.cpp; Art of Conquest's in its unit of the same path), and every unit class gets
its roles from it when it is made.

The tests converted so far are listed in tools/unit_roles.json, one entry per test:
  {"property": the name the entry is counted under (a role, or the field form's name),
   "file": the unit (below src/, Empire Earth's), "function": the function the test is in,
   "now": the test as the code has it now (its exact text, spaces aside),
   "ee": Empire Earth's original test, "aoc": Art of Conquest's (null where that game had no such test),
   and, where the code reaches the test only for some units, "where": the code's test before it (its text in the
   function), or dynamic_cast<C*>(this) != NULL for a method of the unit class C, which is asked only of its units}
`check` wants, for every entry: the text of "now" in that function in Empire Earth's text (which is the shared
text once the two games' functions are one), with a "// DEVIATION (AoC as a mod)" mark on one of its lines, the
line before or the comment lines right above; and, for every unit class of each retail table, "now" evaluated in
that game equal to that game's original test (on the units "where" holds for, when it is given). For every role:
its name in kUnitRoleNames once, its rule in both games' EEUnitRoleRule, and Art of Conquest's rule equal to Empire
Earth's on every unit of Empire Earth's table (so the base game's units keep their answers when Art of Conquest is a
mod). `check` runs with every build
(tools/build.py, tools/xbuild.py): the text part always, the data part when the retail tables are there (--data
DIR, else $EE_OPEN_DATA, else build/open_data: a folder with tree-ee-binary/Data/Db and tree-binary/Data/Db, made
by tools/open_data.py).

How a test is evaluated: a unit class is the record it is made from (every record with a unit type and a category
the game makes a class of: CreateUnitClasses makes the enabled ones, the disabled are checked too); a member is
the record's field of the same name (GetX() is mX); a constant is its value in include/ee; a method of the unit
class (IsBuilding, IsAirBase, HasRole ...) is evaluated from its body in that game's text, by the class the
category makes (the class chain read from the headers), when its body is one return of a test. An original test
that called a method gives that method's original body in place of the call. Nothing is named by hand: what the
tool cannot read from the code is an error.
"""
import argparse
import json
import os
import pathlib
import re
import struct
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'eedata'))
import game_switch   # noqa: E402

ROOT = HERE.parent
SITES = HERE / 'unit_roles.json'
ROLES_UNIT = 'src/Empire Earth/Units/EEUnitRoles.cpp'
ROLES_HEADER = 'include/ee/EEUnitRoles.h'
import ee   # noqa: E402
AOC_DIR = ee.AOC_SRC.relative_to(ee.ROOT).as_posix() + '/'   # (src/, or mods/ once the switch is stripped)
MARK = '// DEVIATION (AoC as a mod)'
TABLES = {'ee': ('tree-ee-binary', 'specs.json'), 'aoc': ('tree-binary', 'specs.aoc.json')}


class GateError(Exception):
    pass


# ---- the two games' texts ----

def strip_comments(t):
    t = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), t, flags=re.S)
    out = []
    for line in t.split('\n'):
        # (a line with no // keeps all of it, and one whose first // has no quote before it is cut there: the
        # character walk below gives both the same, and most lines are one or the other)
        first = line.find('//')
        if first < 0:
            out.append(line)
            continue
        if '"' not in line[:first] and "'" not in line[:first]:
            out.append(line[:first])
            continue
        i, q, cut = 0, None, len(line)
        while i < len(line) - 1:
            c = line[i]
            if q:
                if c == '\\':
                    i += 1
                elif c == q:
                    q = None
            elif c in '"\'':
                q = c
            elif c == '/' and line[i + 1] == '/':
                cut = i
                break
            i += 1
        out.append(line[:cut])
    return '\n'.join(out)


def aoc_text(text):
    """A file of Empire Earth's as the Art of Conquest build compiles it (the switch's shapes, tools/game_switch.py)."""
    out, inside = [], False
    for line in text.replace('\r\n', '\n').split('\n'):
        if game_switch.OPEN.fullmatch(line):
            inside = True
            continue
        if line == game_switch.CLOSE:
            inside = False
            continue
        if inside or game_switch.BASE_ONLY.fullmatch(line):
            out.append('')
            continue
        m = game_switch.ONLY.fullmatch(line)
        if m:
            out.append(m.group(1))
            continue
        out.append(game_switch.VALUE.sub(lambda v: v.group(2), line))
    return '\n'.join(out)


class Game:
    """One game's sources as its build compiles them: {path below the root: text}."""

    def __init__(self, name, tree=ROOT):
        self.name, self.tree, self.texts = name, tree, {}
        for folder in ('src', 'include'):
            for p in (tree / folder).rglob('*'):
                if p.suffix not in ('.cpp', '.h') or 'ThirdParty' in p.parts:
                    continue
                rel = p.relative_to(tree).as_posix()
                if rel.startswith(AOC_DIR):
                    continue
                raw = p.read_bytes().decode('latin-1')
                self.texts[rel] = game_switch.strip_text(raw, rel)[0] if name == 'ee' else aoc_text(raw)
        if name == 'aoc':
            for p in (tree / AOC_DIR).rglob('*'):
                if p.suffix not in ('.cpp', '.h'):
                    continue
                rel = p.relative_to(tree / AOC_DIR).as_posix()
                key = rel if rel.startswith('include/') else AOC_DIR + rel
                # (once the switch is stripped the exe's unit of that path has no guards left: Art of Conquest's
                # unit stands in its place, as its build compiled its own unit there)
                if ee.STRIPPED and not rel.startswith('include/') and ('src/' + rel) in self.texts:
                    del self.texts['src/' + rel]
                self.texts[key] = p.read_bytes().decode('latin-1').replace('\r\n', '\n')
        self.code = {rel: strip_comments(t) for rel, t in self.texts.items()}
        self.constants = self._constants()
        self.parents = {}
        for rel, t in self.code.items():
            if rel.endswith('.h'):
                for m in re.finditer(r'^class\s+(\w+)\s*:\s*public\s+(\w+)', t, re.M):
                    self.parents[m.group(1)] = m.group(2)
        self.category_classes = self._category_classes()
        self._methods = {}

    def _constants(self):
        raw = {}
        for rel, t in self.code.items():
            if rel.startswith('include/') or rel.endswith('.h'):
                for m in re.finditer(r'\b(k[A-Z]\w*)\s*=\s*([^,;{}\n]+?)\s*[,}\n]', t):
                    raw.setdefault(m.group(1), m.group(2).strip())
        values = {}
        for _ in range(4):
            for k, v in raw.items():
                if k in values:
                    continue
                e = re.sub(r'\b(k[A-Z]\w*)\b', lambda m: str(values.get(m.group(1), 'None')), v)
                e = re.sub(r'(0x[0-9a-fA-F]+|\d+)[uUlL]+\b', r'\1', e)
                if 'None' in e or not re.fullmatch(r'[\s\d xXa-fA-F|&<>()+\-~]+', e):
                    continue
                try:
                    values[k] = int(eval(e, {'__builtins__': {}}))
                except Exception:
                    pass
        return values

    def function(self, qualified):
        """[(path, text)] of every definition of the function (comments stripped): out of line in a unit, or a
        member written whole in its class in a header."""
        found = []
        head = re.compile(r'(?<![\w:~])' + re.escape(qualified) + r'\s*\(([^;{}]*?)\)\s*(?:const\s*)?\{')
        for rel, t in self.code.items():
            if not rel.endswith('.cpp') and '::' in qualified:
                continue
            for m in head.finditer(t):
                end = body_end(t, m.end() - 1)
                if end > 0:
                    found.append((rel, t[m.start():end]))
        if not found and '::' in qualified:
            cls, name = qualified.rsplit('::', 1)
            for rel, t in self.code.items():
                if not rel.endswith('.h'):
                    continue
                for m in re.finditer(r'^class\s+' + re.escape(cls) + r'\b[^;{]*\{', t, re.M):
                    body = t[m.end():body_end(t, m.end() - 1)]
                    for f in re.finditer(r'(?<![\w~])' + re.escape(name) + r'\s*\(([^;{}]*?)\)\s*(?:const\s*)?\{', body):
                        found.append((rel, body[f.start():body_end(body, f.end() - 1)]))
        return found

    def _category_classes(self):
        defs = self.function('EEUnitClass::CreateUnitClasses')
        if len(defs) != 1:
            raise GateError('%s: EEUnitClass::CreateUnitClasses found %d times' % (self.name, len(defs)))
        out, pending = {}, []
        for m in re.finditer(r'case\s+(k\w+)\s*:|new\s+(EEUC\w+)\s*\(|break\s*;', defs[0][1]):
            if m.group(1):
                pending.append(self.constants[m.group(1)])
            elif m.group(2):
                for c in pending:
                    out[c] = m.group(2)
                pending = []
            else:
                pending = []
        if not out:
            raise GateError('%s: no category read from EEUnitClass::CreateUnitClasses' % self.name)
        return out

    def method(self, cls, name):
        """The test a method of unit class cls returns: (class it is defined in, expression); the class chain is
        walked up to EEUnitClass."""
        key = (cls, name)
        if key in self._methods:
            return self._methods[key]
        c = cls
        while c:
            for rel, body in self.function('%s::%s' % (c, name)):
                self._methods[key] = (c, one_return(body, '%s::%s' % (c, name)))
                return self._methods[key]
            c = self.parents.get(c) if c != 'EEUnitClass' else None
        raise GateError('%s: %s::%s: no definition in the class chain' % (self.name, cls, name))


def body_end(t, start):
    depth, i, q = 0, start, None
    while i < len(t):
        c = t[i]
        if q:
            if c == '\\':
                i += 1
            elif c == q:
                q = None
        elif c in '"\'':
            q = c
        elif c == '{':
            depth += 1
        elif c == '}':
            depth -= 1
            if depth == 0:
                return i + 1
        i += 1
    return -1


def one_return(body, what):
    m = re.fullmatch(r'[^{]*\{\s*return\s+(.*?);\s*\}', body, re.S)
    if not m:
        raise GateError('%s: its body is not one return of a test' % what)
    return m.group(1)


def normal(text):
    return re.sub(r'\s+', ' ', text).strip()


# ---- the retail unit tables ----

def data_dir(arg):
    for d in (arg, os.environ.get('EE_OPEN_DATA'), ROOT / 'build' / 'open_data'):
        if d and all((pathlib.Path(d) / t / 'Data' / 'Db' / 'dbobjects.dat').is_file() for t, _ in TABLES.values()):
            return pathlib.Path(d)
    return None


def unit_classes(game, data):
    """Every record of the game's retail table that has a unit type and a category the game makes a class of (the
    game makes classes of the enabled ones; the disabled are checked too): [{field: value}] (the record's fields,
    floats as floats), each with 'row', 'name' and the class its category makes."""
    import binfmt
    folder, spec_name = TABLES[game.name]
    spec = json.loads((HERE / 'eedata' / spec_name).read_text())
    tspec = spec['tables']['dbobjects']
    fields = [f for f in spec['structs'][tspec['struct']]['fields'] if f['type'] in ('s32', 'u32', 'bool', 'f32')
              and f['count'] == 1]
    table = binfmt.parse('dbobjects', (data / folder / 'Data' / 'Db' / 'dbobjects.dat').read_bytes(), spec)
    out = []
    for row, r in enumerate(table.rows):
        rec = {}
        for f in fields:
            v = binfmt.field_value(f, r.rec)
            rec[f['name']] = struct.unpack('<f', struct.pack('<I', v))[0] if f['type'] == 'f32' else v
        name = binfmt.field_value(next(f for f in spec['structs'][tspec['struct']]['fields']
                                       if f['name'] == 'mName'), r.rec)[0].decode('latin-1')
        if rec['mUnitType'] in (-1, 0xffffffff):
            continue
        cls = game.category_classes.get(rec['mCategory'])
        if cls is None:
            continue
        rec['row'], rec['class'], rec['name'] = row, cls, name
        out.append(rec)
    return out


# ---- a test, evaluated on a unit class ----

class Evaluator:
    def __init__(self, game, roles):
        self.game, self.roles, self._compiled = game, roles, {}

    def compile(self, expr):
        if expr in self._compiled:
            return self._compiled[expr]
        e = strip_comments(expr)
        e = re.sub(r'dynamic_cast\s*<\s*(\w+)\s*\*\s*>\s*\(\s*this\s*\)\s*!=\s*NULL', r'_ISA_\1', e)   # the class kind
        e = re.sub(r'\(\s*\*\s*\w+\s*\)\s*\.\s*(?=\w)', '', e)   # (*theItem).mUnit->X: mUnit->X
        e = re.sub(r'(?:\b\w+(?:\([^()]*\)|\[[^\[\]]*\])?\s*->\s*)+(?=\w)', '', e)   # theUnits[i]->GetClass()->X: X
        e = re.sub(r'\bthis\s*->\s*', '', e)
        e = re.sub(r'\bGet(\w+)\(\s*\)', lambda m: 'm' + m.group(1) if not m.group(1).startswith('Is') else m.group(0), e)
        e = re.sub(r'\b(\w+)\(([^()]*)\)', lambda m: '_call(%r, %r, u)' % (m.group(1), m.group(2).strip()), e)
        e = re.sub(r'(\d+\.\d*|\.\d+)f\b', r'\1', e)
        e = re.sub(r'\b(0x[0-9a-fA-F]+|\d+)[uUlL]+\b', r'\1', e)
        e = e.replace('&&', ' and ').replace('||', ' or ')
        e = re.sub(r'!(?!=)', ' not ', e)
        e = re.sub(r'\btrue\b', 'True', e)
        e = re.sub(r'\bfalse\b', 'False', e)
        e = re.sub(r'\bNULL\b', '0', e)

        def name(m):
            n = m.group(0)
            if n in ('and', 'or', 'not', 'True', 'False', '_call', 'u'):
                return n
            if n.startswith('_ISA_'):
                return '_call(%r, %r, u)' % ('IsA', n[5:])
            if re.fullmatch(r'k[A-Z]\w*', n):
                if n not in self.game.constants:
                    raise GateError('%s: %s: no such constant' % (self.game.name, n))
                return str(self.game.constants[n])
            if re.fullmatch(r'm[A-Z]\w*', n):
                return 'u[%r]' % n
            raise GateError('%s: %r in %r: not a member, a constant or a method' % (self.game.name, n, expr))
        e = re.sub(r"'[^']*'|\b[A-Za-z_]\w*\b", lambda m: m.group(0) if m.group(0).startswith("'") else name(m), e)
        code = compile('bool(%s)' % e, expr, 'eval')
        self._compiled[expr] = code
        return code

    def __call__(self, expr, unit):
        try:
            return eval(self.compile(expr), {'__builtins__': {'bool': bool}, '_call': self._call, 'u': Unit(unit)})
        except KeyError as e:
            raise GateError('%s: %s in %r: the record has no such field' % (self.game.name, e, expr))

    def _call(self, name, args, unit):
        if name == 'IsA':
            c = unit.record['class']
            while c and c != args:
                c = self.game.parents.get(c) if c != 'EEUnitClass' else None
            return c == args
        if name == 'HasRole':
            role = self.roles.name_of(args)
            return self(self.roles.rule(self.game.name, role), unit.record)
        if args:
            raise GateError('%s: %s(%s): only methods without arguments are evaluated' % (self.game.name, name, args))
        _, expr = self.game.method(unit.record['class'], name)
        return self(expr, unit.record)


class Unit:
    def __init__(self, record):
        self.record = record

    def __getitem__(self, k):
        return self.record[k]


# ---- the roles in the code ----

class Roles:
    """kUnitRoles (names, in the order of the enum) and both games' EEUnitRoleRule."""

    def __init__(self, games):
        self.games = games
        header = games['ee'].code.get(ROLES_HEADER)
        unit = games['ee'].code.get(ROLES_UNIT)
        if header is None or unit is None:
            raise GateError('%s or %s is missing' % (ROLES_HEADER, ROLES_UNIT))
        enum = re.search(r'enum\s+EEUnitRole\s*\{(.*?)\}', header, re.S)
        if not enum:
            raise GateError('%s: no enum EEUnitRole' % ROLES_HEADER)
        self.ids = [x.split('=')[0].strip() for x in enum.group(1).split(',') if x.strip()]
        if not self.ids or self.ids[-1] != 'kUnitRoleCount':
            raise GateError('%s: EEUnitRole must end with kUnitRoleCount' % ROLES_HEADER)
        self.ids = self.ids[:-1]
        table = re.search(r'kUnitRoleNames\s*\[\s*kUnitRoleCount\s*\]\s*=\s*\{(.*?)\}', unit, re.S)
        if not table:
            raise GateError('%s: no kUnitRoleNames[kUnitRoleCount]' % ROLES_UNIT)
        self.names = re.findall(r'"([a-z0-9_]+)"', table.group(1))
        self.rules = {}
        for g, game in games.items():
            defs = game.function('EEUnitRoleRule')
            if len(defs) != 1:
                raise GateError('%s: EEUnitRoleRule defined %d times' % (g, len(defs)))
            rules = {}
            for m in re.finditer(r'case\s+(kUnitRole\w+)\s*:\s*return\s+(.*?);', defs[0][1], re.S):
                rules[m.group(1)] = re.sub(r'\bin(UnitType|Category)\b', r'm\1', m.group(2))
            self.rules[g] = (defs[0][0], rules)

    def problems(self):
        out = []
        if len(self.names) != len(self.ids):
            out.append('%s: kUnitRoleNames has %d names, EEUnitRole %d roles' % (ROLES_UNIT, len(self.names),
                                                                                 len(self.ids)))
        for n in self.names:
            if self.names.count(n) > 1:
                out.append('the role %s is named twice' % n)
        for g, (rel, rules) in self.rules.items():
            for i in self.ids:
                if i not in rules:
                    out.append('%s: EEUnitRoleRule has no rule for %s' % (rel, i))
            for i in rules:
                if i not in self.ids:
                    out.append('%s: EEUnitRoleRule: %s is not a role' % (rel, i))
        return out

    def name_of(self, ident):
        if ident not in self.ids:
            raise GateError('%s: not a role' % ident)
        return ident

    def rule(self, game, ident):
        return self.rules[game][1][ident]


# ---- the converted tests ----

def sites():
    entries = json.loads(SITES.read_text(encoding='utf-8'))
    for e in entries:
        for k in ('property', 'file', 'function', 'now', 'ee', 'aoc'):
            if k not in e:
                raise GateError('%s: an entry without "%s": %r' % (SITES.name, k, e))
    return entries


def text_problems(games, entries):
    out = []
    raw = {}
    game = games['ee']
    for e in entries:
        defs = [d for d in game.function(e['function']) if d[0] == e['file']]
        if not defs:
            out.append('%s: %s: not found in Empire Earth\'s text' % (e['file'], e['function']))
            continue
        if not any(normal(e['now']) in normal(d[1]) for d in defs):
            out.append('%s: %s: the test "%s" is not there' % (e['file'], e['function'], e['now']))
            continue
        where = e.get('where')
        own = re.fullmatch(r'dynamic_cast\s*<\s*(\w+)\s*\*\s*>\s*\(\s*this\s*\)\s*!=\s*NULL', where or '')
        if where is not None and not (own and e['function'].startswith(own.group(1) + '::')) \
                and not any(normal(where) in normal(d[1]) for d in defs):
            out.append('%s: %s: the test "%s" it is reached under is not there' % (e['file'], e['function'], where))
            continue
        if e['file'] not in raw:
            raw[e['file']] = game.texts[e['file']]
        if not marked(raw[e['file']], e['function'], e['now']):
            out.append('%s: %s: the test "%s" has no "%s" mark' % (e['file'], e['function'], e['now'], MARK))
    return out


def marked(text, function, now):
    """the test's lines, the line before or the comment lines right above them carry the mark"""
    lines = text.split('\n')
    want = normal(now)
    code = [normal(strip_comments(l)) for l in lines]
    for i in range(len(lines)):
        joined = ''
        for j in range(i, min(i + 8, len(lines))):
            joined = normal(joined + ' ' + code[j])
            if want in joined:
                if want not in normal(' '.join(code[i + 1:j + 1])):
                    k = i
                    while k > 0 and lines[k - 1].lstrip().startswith('//'):
                        k -= 1
                    span = lines[max(0, min(k, i - 1)):j + 1]
                    if any(MARK in l for l in span):
                        return True
                break
    return False


def data_problems(games, roles, entries, data, counts):
    out = []
    units = {g: unit_classes(game, data) for g, game in games.items()}
    evals = {g: Evaluator(game, roles) for g, game in games.items()}
    for g in games:
        counts['units ' + g] = len(units[g])
    for i in roles.ids:
        base, aoc = roles.rule('ee', i), roles.rule('aoc', i)
        n = sum(evals['ee'](base, u) != evals['ee'](aoc, u) for u in units['ee'])
        if n:
            out.append('the role %s: Art of Conquest\'s rule differs from Empire Earth\'s on %d unit classes of '
                       'Empire Earth\'s table' % (i, n))
        counts['role ' + i] = {g: sum(evals[g](roles.rule(g, i), u) for u in units[g]) for g in games}
    for e in entries:
        for g in games:
            # (once the two-game switch is stripped, Art of Conquest's roles are its mod's data, which tools/data_mod.py
            # check proves; the exe's rules are Empire Earth's alone)
            if e[g] is None or (g == 'aoc' and ee.STRIPPED):
                continue
            bad = [u for u in units[g] if (e.get('where') is None or evals[g](e['where'], u))
                   and evals[g](e['now'], u) != evals[g](e[g], u)]
            if bad:
                out.append('%s: %s: "%s" differs from %s\'s original test "%s" on %d unit classes'
                           % (e['file'], e['function'], e['now'], g, e[g], len(bad)))
            counts.setdefault('tests', 0)
            counts['tests'] += 1
    return out


def problems(data_arg=None, counts=None, quiet_data=False):
    counts = {} if counts is None else counts
    games = {'ee': Game('ee'), 'aoc': Game('aoc')}
    roles = Roles(games)
    entries = sites()
    found = roles.problems() + text_problems(games, entries)
    data = data_dir(data_arg)
    if data is None:
        counts['data'] = None
    else:
        counts['data'] = str(data)
        found += data_problems(games, roles, entries, data, counts)
    return found


def check_or_exit():
    """The builds' call."""
    counts = {}
    try:
        found = problems(None, counts)
    except GateError as e:
        found = [str(e)]
    for line in found:
        print(line, flush=True)
    if found:
        sys.exit('the unit roles (tools/unit_roles.py) do not agree with the code or with the original tests')
    if counts.get('data') is None:
        print('unit roles: the code checked; the retail tables are not here (--data, $EE_OPEN_DATA), their part '
              'not run', flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('command', choices=['check', 'list', 'eval', 'same'])
    ap.add_argument('exprs', nargs='*')
    ap.add_argument('--data')
    ap.add_argument('--game', choices=['ee', 'aoc'])
    ap.add_argument('--show', action='store_true', help='print the rows (game data: never into the repository)')
    a = ap.parse_args()
    try:
        if a.command == 'check':
            counts = {}
            found = problems(a.data, counts)
            for line in found:
                print(line)
            if found:
                sys.exit('%d problems' % len(found))
            entries = sites()
            print('unit roles: %d roles, %d converted tests (%d properties), the text of each where the code has it, '
                  'marked' % (len(Roles({'ee': Game('ee'), 'aoc': Game('aoc')}).ids), len(entries),
                              len({e['property'] for e in entries})))
            if counts['data'] is None:
                sys.exit('the retail tables are not here (--data DIR, $EE_OPEN_DATA): their part not run')
            print('over the retail tables (%s): %d unit classes of Empire Earth, %d of Art of Conquest; %d original '
                  'tests equal to the code\'s on every one' % (counts['data'], counts['units ee'],
                                                                counts['units aoc'], counts.get('tests', 0)))
            for k, v in counts.items():
                if k.startswith('role '):
                    print('  %s: Empire Earth %d, Art of Conquest %d unit classes' % (k[5:], v['ee'], v['aoc']))
        elif a.command == 'list':
            entries = sites()
            by = {}
            for e in entries:
                by.setdefault(e['property'], []).append(e)
            for p, es in sorted(by.items()):
                print('%s: %d tests in %d functions' % (p, len(es), len({x['function'] for x in es})))
        else:
            games = {g: Game(g) for g in (('ee', 'aoc') if a.game is None else (a.game,))}
            if 'ee' not in games:
                games['ee'] = Game('ee')
            roles = Roles({'ee': games['ee'], 'aoc': games.get('aoc') or Game('aoc')})
            data = data_dir(a.data)
            if data is None:
                sys.exit('the retail tables are not here (--data DIR, $EE_OPEN_DATA)')
            for g in (('ee', 'aoc') if a.game is None else (a.game,)):
                ev = Evaluator(games[g], roles)
                units = unit_classes(games[g], data)
                if a.command == 'eval':
                    hit = [u for u in units if ev(a.exprs[0], u)]
                    print('%s: %d of %d unit classes' % (g, len(hit), len(units)))
                else:
                    hit = [u for u in units if ev(a.exprs[0], u) != ev(a.exprs[1], u)]
                    print('%s: they differ on %d of %d unit classes' % (g, len(hit), len(units)))
                if a.show:
                    for u in hit:
                        print('    %4d %-40s category %d type %d' % (u['row'], u['name'], u['mCategory'], u['mUnitType']))
    except GateError as e:
        sys.exit(str(e))


if __name__ == '__main__':
    main()
