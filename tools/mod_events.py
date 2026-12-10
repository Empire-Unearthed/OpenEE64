"""The mods' events (include/ee/EEModEvents.h): the check that every event is on record as an opening in the game's code.

  python -I tools/mod_events.py check     the table, its ids, the game's announcing lines and DEVIATIONS.md agree
  python -I tools/mod_events.py list      the events, what a handler is given and what they mean (the modders' list,
                                          from the table)

An event (a hook) is a moment the game announces to the running mods. The table of them is kModEvents in
src/Empire Earth/Mods/EEModEvents.cpp, each at its place in kModEventID (include/ee/EEModEvents.h). The line of the
game's own code where a moment is announced is an opening in that code, so for every event of the table `check` wants:

  - its id in kModEventID at the event's place in the table, made of the event's words: unit_placed,
    kModEventUnitPlaced;
  - ONE line of the game's code outside the Mods folder that carries a `// DEVIATION` mark (`// DEVIATION:` or
    `// DEVIATION (AoC as a mod):`) and names the event: the one place it is announced. An event the game announces
    in more than one function (can_afford: the two tests of what a player can afford) has one such line in each, and
    its entry names each of those functions (`EEPlayer::CanAffordScaled`);
  - an entry of its own in DEVIATIONS.md under the section "## Hooks": a line "### `<the event's name>`".

And the key words of the scenario editor's keys (ee.ui.editor_key): the table between "(the key words: start)" and
"(the key words: end)" in src/Empire Earth/Mods/EEModUI.cpp names every key of include/lle/ISKeyCode.h but kKeyNone.

And the other way round: no entry under "## Hooks" for an event the table does not have, and no
EEModFireEvent("<name>") or EEModAnnounceGameBegins("<name>") anywhere for a name that is not in the table. `check`
runs with every build (tools/build.py, tools/xbuild.py) and refuses anything else.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
TABLE = ROOT / 'src' / 'Empire Earth' / 'Mods' / 'EEModEvents.cpp'
HEADER = ROOT / 'include' / 'ee' / 'EEModEvents.h'
MODS = ROOT / 'src' / 'Empire Earth' / 'Mods'
DEVIATIONS = ROOT / 'docs' / 'DEVIATIONS.md'
HOOKS = '## Hooks'
KEY_CODES = ROOT / 'include' / 'lle' / 'ISKeyCode.h'
KEY_WORDS = ROOT / 'src' / 'Empire Earth' / 'Mods' / 'EEModUI.cpp'
MARK = re.compile(r'// DEVIATION( \([^)]*\))?:')
LITERALS = r'(?:\s*"(?:[^"\\]|\\.)*")+'


def joined(text):
    """the C string literals of text, as one string"""
    return ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', text)).replace('\\"', '"')


def events():
    """the table: [(name, arguments, description)]"""
    text = TABLE.read_text(encoding='latin-1')
    body = text[text.index('const EEModEvent kModEvents['):]
    body = body[body.index('{') + 1:body.index('};')]
    found = []
    for m in re.finditer(r'\{\s*"([a-z0-9_]+)"\s*,(%s)\s*,(%s)\s*\}' % (LITERALS, LITERALS), body):
        found.append((m.group(1), joined(m.group(2)), joined(m.group(3))))
    return found


def ids():
    """kModEventID's names in order, kModEventCount left out"""
    text = HEADER.read_text(encoding='latin-1')
    body = text[text.index('enum EEModEventID'):]
    body = body[body.index('{') + 1:body.index('}')]
    return [name for name in re.findall(r'\b(kModEvent\w+)', body) if name != 'kModEventCount']


def id_of(name):
    """unit_placed -> kModEventUnitPlaced"""
    return 'kModEvent' + ''.join(word.capitalize() for word in name.split('_'))


# A function's definition: its first line, at the line's start, the function's name before its '('
DEFINITION = re.compile(r'^[A-Za-z_][\w:<>,*&\s~]*?\b([A-Za-z_]\w*(?:::~?[A-Za-z_]\w*)*)\s*\(')


def function_of(lines, number):
    """the name of the function that line number (1-based) of lines is in: the nearest definition above it"""
    for line in reversed(lines[:number - 1]):
        if line[:1] in ('', ' ', '\t', '{', '}', '#', '/') or line.rstrip().endswith(';'):
            continue
        m = DEFINITION.match(line)
        if m:
            return m.group(1)
    return None


def sources():
    for folder in ('src', 'include'):
        for path in (ROOT / folder).rglob('*'):
            if path.suffix in ('.cpp', '.h', '.c', '.inc') and 'ThirdParty' not in path.parts:
                yield path


def problems():
    table = events()
    names = [name for name, _, _ in table]
    out = []
    if not table:
        out.append('%s: no event read from kModEvents' % TABLE.relative_to(ROOT))
    for name in names:
        if names.count(name) > 1:
            out.append('the event %s is in the table more than once' % name)
        if not re.fullmatch(r'[a-z][a-z0-9]*(_[a-z0-9]+)*', name):
            out.append('the event %s: a name is lower case words joined by "_", the area first' % name)
    if ids() != [id_of(name) for name in names]:
        out.append('%s: kModEventID is not the table\'s events in its order (%s)'
                   % (HEADER.relative_to(ROOT), ', '.join(id_of(name) for name in names)))
    marked = {}
    for path in sources():
        text = path.read_text(encoding='latin-1')
        inside = MODS in path.parents or path.name == 'EEModEvents.h'
        lines = text.split('\n')
        for number, line in enumerate(lines, 1):
            for caller, fired in re.findall(r'(EEModFireEvent|EEModAnnounceGameBegins)\(\s*"([^"]*)"', line):
                if fired not in names:
                    out.append('%s(%d): %s("%s"): no such event in the table'
                               % (path.relative_to(ROOT), number, caller, fired))
            if not inside and MARK.search(line):
                for name in names:
                    if re.search(r'\b%s\b' % re.escape(name), line):
                        marked.setdefault(name, []).append(('%s(%d)' % (path.relative_to(ROOT), number),
                                                            function_of(lines, number)))
    text = DEVIATIONS.read_text(encoding='utf-8')
    entries = {}
    if HOOKS + '\n' not in text:
        out.append('DEVIATIONS.md has no section "%s"' % HOOKS)
    else:
        section = text[text.index(HOOKS + '\n') + len(HOOKS):]
        end = re.search(r'^## ', section, re.M)
        section = section[:end.start()] if end else section
        heads = list(re.finditer(r'^### `([^`]+)`', section, re.M))
        for k, head in enumerate(heads):
            entries[head.group(1)] = section[head.end():heads[k + 1].start() if k + 1 < len(heads) else len(section)]
    for name in names:
        if name not in marked:
            out.append('the event %s: no line of the game\'s code (outside the Mods folder) carries "// DEVIATION" and '
                       'its name' % name)
        elif len(marked[name]) > 1:
            places = [place for place, _ in marked[name]]
            functions = [function for _, function in marked[name]]
            if None in functions or len(set(functions)) < len(functions):
                out.append('the event %s: more than one marked line names it in one function (%s): an event is '
                           'announced at one place of a function' % (name, ', '.join(places)))
            elif name in entries:
                for place, function in marked[name]:
                    if '`%s`' % function not in entries[name]:
                        out.append('the event %s is announced in %s (%s), which its entry under "%s" does not name as '
                                   '`%s`' % (name, function, place, HOOKS, function))
        if name not in entries:
            out.append('the event %s: no entry "### `%s`" in DEVIATIONS.md under "%s"' % (name, name, HOOKS))
    for name in entries:
        if name not in names:
            out.append('DEVIATIONS.md, "%s": an entry for %s, which is not an event of the table' % (HOOKS, name))
    return out


def key_problems():
    keys = set(re.findall(r'^\s*(kKey\w+)\s*=', KEY_CODES.read_text(encoding='latin-1'), re.M)) - {'kKeyNone'}
    text = KEY_WORDS.read_text(encoding='latin-1')
    start, end = text.find('(the key words: start)'), text.find('(the key words: end)')
    if start < 0 or end < start:
        return ['%s: no key word table between "(the key words: start)" and "(the key words: end)"'
                % KEY_WORDS.relative_to(ROOT)]
    named = set(re.findall(r'\{\s*"[^"]+"\s*,\s*(kKey\w+)\s*\}', text[start:end]))
    return ['%s: the key %s of %s has no key word' % (KEY_WORDS.relative_to(ROOT), key, KEY_CODES.name)
            for key in sorted(keys - named)]


def check_or_exit():
    found = problems() + key_problems()
    if found:
        for line in found:
            print(line)
        sys.exit('the mods\' events (tools/mod_events.py) are not all on record as openings')


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1] == 'list':
        for name, arguments, description in events():
            print('%s(%s)\n    %s\n' % (name, arguments, description))
    elif len(sys.argv) == 2 and sys.argv[1] == 'check':
        check_or_exit()
        print('mod events: %d, each a marked opening with its entry under "%s"' % (len(events()), HOOKS))
    else:
        sys.exit(__doc__)
