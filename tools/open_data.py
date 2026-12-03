"""open_data: the game's data as one loose Data tree (open formats where they exist) and the bundle a playthrough needs.

  python -I tools/open_data.py build OUT [--game DIR] [--base DIR] [--ee] [--binary] [--force]
        OUT/Data: every file of both data.ssa archives and of both installs' loose Data, merged in the game's search
        order; db tables as text (tools/eedata), models as glTF (tools/eemodel), textures as PNG (tools/eemodel);
        OUT/Users (the install's), OUT/WONLobby.cfg, OUT/zzWONVersion.cfg, OUT/open_data.json (what was built).
        --binary: the same tree with the binary forms (.dat, .cem, .sst/.tga) unconverted (a test variant).
        --ee: Empire Earth's own tree, for the Empire Earth build (build.py / xbuild.py --game ee): the original
        game's install alone (--base names it), nothing of Art of Conquest. The merged tree does not serve that
        build: Art of Conquest's files win in it, and its db tables have other record sizes than Empire Earth reads.
  python -I tools/open_data.py pack OUT.zip [--tree DIR] [--game DIR] [--base DIR] [--ee]
        the bundle: the open tree (built into build/open_data/tree, with --ee build/open_data/tree-ee, unless --tree
        names one), fonts/ (Liberation, with its LICENSE and AUTHORS) and README.txt. OUT must be under build/ or
        outside the repository.
  python -I tools/open_data.py check DIR
        counts per folder of a tree or bundle and the rules it must keep (no data.ssa, no dxm, no binary file that has
        an open replacement)

The merge follows the original game's data path (EEShowSinglePlayerScreen; tools/eemodel/sources.py): this install's
Data folder, the original game's Data folder, this install's data.ssa, the original game's data.ssa. The first place
that has a name (compared without case) wins. The original game's folder therefore beats this install's archive; the
build reports every such clash. Left out: Data\\dxm (a community mod), an install's loose Data\\Db (a patch's
tables, NeoEE's: INSTALL_SKIP), the data.ssa archives themselves, Bink movies
(.bik; tools/make_play_dir.py --movies converts them) and the original game's own campaigns (its Data\\Campaigns:
Art of Conquest never lists them; merged in, they would appear as custom campaigns). The campaign archives (Data\\Campaigns\\*.ssa) stay archives: a
campaign is a package by design (its name, description, author, password and required civilization are archive tags,
the campaign editor writes .ssa files, built-in campaigns are checked against the archive's checksum and the progress
files are keyed by it).

With --ee the path is the original game's alone: its Data folder, then its data.ssa, its campaigns included (they
are that game's own), and the db tables are read by Empire Earth's record layouts (tools/eedata/specs.json).

--game defaults to $EE_GAME_DIR, else the Art of Conquest install; --base to $EE_BASE_GAME_DIR, else the original
game's install. Both are only read. Game data never goes into the repository outside build/.
"""
import argparse
import collections
import json
import os
import pathlib
import shutil
import sys
import time
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tools' / 'eemodel'))
sys.path.insert(0, str(ROOT / 'tools' / 'eedata'))
import sources   # noqa: E402  (tools/eemodel: the game's data path)
import ssa       # noqa: E402

TREES = {'aoc': ROOT / 'build' / 'open_data' / 'tree', 'ee': ROOT / 'build' / 'open_data' / 'tree-ee'}
FONTS = ROOT / 'toolchain' / 'fonts'
SKIP_DIRS = {'dxm'}                       # Data\dxm: a community mod
# the original game's own campaigns: Art of Conquest never lists them (its campaign screen lists its own
# Data\Campaigns; the original's were reachable only by name), merged in they would appear as custom campaigns
BASE_ONLY_SKIP = {'campaigns'}
# an install's loose Data\Db: a patch's tables (NeoEE's installer puts its own there), never the game's own, which
# are all in data.ssa; read, they would bring the patch's changes in under the mod that makes them (NeoEE's)
INSTALL_SKIP = {'db'}
SKIP_EXT = {'.bik'}                      # movies: converted by make_play_dir.py --movies
ROOT_FILES = ['WONLobby.cfg', 'zzWONVersion.cfg']
# empty folders the game expects (it creates the user folders itself too)
EMPTY_DIRS = ['Saved Games', 'Scenarios', 'Unit AI Scripts', 'Movies', 'Music']

README = """{title} - open data bundle
{rule}

Derived from the retail game: private, do not redistribute.

What this is
  The data a playthrough of the empire_earth_next build of {title} needs, as one loose
  Data folder: {contents}
  The database tables are text (CSV/YAML), the models glTF 2.0 and the textures PNG; sounds (.wav, .mp3), unit AI
  scripts (.tai), random map scripts (.rmv), civilizations (.civ), the music (DirectMusic .sgt/.sty/.dls) and the
  campaign packages (.ssa) are as shipped.
  {needs}

How to use it
  Unpack it next to the game program ({programs}) so that the program, Data and
  Users are in one folder, and run the program. The game keeps its settings in config.ini in that folder (it
  creates the file). On Linux/macOS the data may also live elsewhere: set EE_DATA_ROOT to the unpacked folder.
  tools/make_play_dir.py in the source repository prepares such a folder from this bundle.

Not included
  Movies (no .bik on the source installation; make_play_dir.py --movies converts them from a retail disc).

Contents
  Data/            the game data (Data/db: tables as text; Data/Models: glTF; Data/Textures: PNG)
  Users/           the default user folder
  fonts/           Liberation fonts 2.1.5 (SIL Open Font License, see fonts/LICENSE), the build's text fonts
  WONLobby.cfg, zzWONVersion.cfg   the online lobby's configuration (the WON services no longer exist)
  open_data.json   what the bundle was built from
"""
README_PARTS = {
    'aoc': dict(title='Empire Earth: The Art of Conquest',
                contents='the contents of both retail data.ssa archives (Art of Conquest and the original Empire '
                         'Earth) and\n  the original game\'s loose data, merged in the game\'s own search order.',
                needs='Neither a data.ssa archive nor an installation of the original Empire Earth is needed.',
                programs='EE-AOC.exe on Windows, ee-aoc on Linux/macOS'),
    'ee': dict(title='Empire Earth',
               contents='the contents of the retail data.ssa archive and the game\'s loose data, and nothing of '
                        'Art of Conquest\n  (this build reads Empire Earth\'s own tables).',
               needs='Neither the data.ssa archive nor an installation of the game is needed.',
               programs='Empire Earth.exe on Windows, empire-earth on Linux/macOS'),
}


def readme(game):
    parts = README_PARTS[game]
    return README.format(rule='=' * len(parts['title'] + ' - open data bundle'), **parts)


def tree_game(tree):
    """the game a tree was built for (open_data.json; a tree from before --ee is the merged one)"""
    return json.loads((pathlib.Path(tree) / 'open_data.json').read_text(encoding='utf-8')).get('game', 'aoc')


def installs(a):
    """the game the command is for and the installs it reads -> (game, --game, --base)"""
    if not a.ee:
        return 'aoc', a.game, a.base
    if a.game:
        sys.exit('--ee reads the original game\'s install alone: name it with --base (--game is Art of Conquest\'s)')
    base = a.base or os.environ.get('EE_BASE_GAME_DIR') or sources.BASE
    return 'ee', base, base   # one install as both: one place on the path (sources.game_dirs)


def outside_repo(p):
    p = pathlib.Path(p).resolve()
    if p.is_relative_to(ROOT) and not p.is_relative_to(ROOT / 'build'):
        sys.exit(f'{p} is inside the repository: game data only goes under build/ or outside it')
    for d in (sources.AOC, sources.BASE):
        if p == d.resolve() or p.is_relative_to(d.resolve()):
            sys.exit(f'{p} is inside the game install {d}: the installs are only read')
    return p


class Place:
    """One place on the data path: a loose Data folder or a data.ssa archive. names: {lower name: name as stored}."""

    def __init__(self, label, folder=None, archive=None, skip=()):
        self.label, self.folder, self.archive = label, folder, archive
        self.names = {}
        self.dirs = []   # a loose folder's subfolders (also the empty ones), as spelled
        self.tags = []
        if archive is not None:
            entries, self.tags, self._data = ssa.read_ssa(archive)
            self._entries = entries
            self.names = {n.lower(): n for n in entries}
        else:
            for dirpath, dirnames, filenames in os.walk(folder):
                rel = pathlib.Path(dirpath).relative_to(folder)
                if rel.parts and (rel.parts[0].lower() in SKIP_DIRS or rel.parts[0].lower() in skip):
                    dirnames[:] = []
                    continue
                if rel.parts:
                    self.dirs.append('\\'.join(rel.parts))
                for f in filenames:
                    name = '\\'.join(rel.parts + (f,))
                    if name.lower() == 'data.ssa' or pathlib.Path(f).suffix.lower() in SKIP_EXT:
                        continue
                    self.names[name.lower()] = name

    def read(self, name):
        if self.archive is not None:
            return ssa.entry_bytes(self._data, *self._entries[self.names[name]])
        return (self.folder / self.names[name].replace('\\', os.sep)).read_bytes()

    def size(self, name):
        """the bytes a name takes here: a loose file's size, an archive entry's stored length"""
        if self.archive is not None:
            return self._entries[self.names[name]][1]
        return (self.folder / self.names[name].replace('\\', os.sep)).stat().st_size


def places(game, base):
    dirs = sources.game_dirs(game, base)
    out = [Place(f'{d.name}\\Data', folder=d / 'Data', skip=INSTALL_SKIP | (BASE_ONLY_SKIP if i else set()))
           for i, d in enumerate(dirs)]
    for d in dirs:
        if (d / 'Data' / 'data.ssa').is_file():
            out.append(Place(f'{d.name}\\Data\\data.ssa', archive=d / 'Data' / 'data.ssa'))
    return dirs, out


def canonical_dirs(places_):
    """{lower folder path: its spelling}: the loose folders' spelling first (Models, Sounds), else Title Case for a
    folder only the archives have (civilizations -> Civilizations), so a case-sensitive file system gets one folder"""
    out = {}
    for p in sorted(places_, key=lambda p: p.folder is None):   # every loose folder before any archive
        for name in [d + '\\-' for d in p.dirs] + list(p.names.values()):
            parts = name.split('\\')[:-1]
            for i in range(len(parts)):
                key = '\\'.join(parts[:i + 1]).lower()
                if key not in out:
                    spelled = parts[i] if p.folder is not None else parts[i].title() if parts[i].islower() else parts[i]
                    out[key] = (out['\\'.join(parts[:i]).lower()] + '\\' if i else '') + spelled
    return out


def spell(name, dirs):
    parts = name.split('\\')
    if len(parts) == 1:
        return name
    return dirs['\\'.join(parts[:-1]).lower()] + '\\' + parts[-1]


def db_tables(game):
    import specgen
    specgen.GAME = game   # tools/eemodel reads dbgraphics by it too
    return specgen.load()


def cmd_build(a, out=None):
    out = outside_repo(out or a.out)
    if out.exists():
        if not a.force:
            sys.exit(f'{out} exists: pass --force to replace it')
        if not (out / 'open_data.json').exists():
            sys.exit(f'{out} exists and was not made by this tool (no open_data.json): refusing to delete it')
        shutil.rmtree(out)
    t0 = time.time()
    game, a.game, a.base = installs(a)
    import ee_progress
    ee_progress.stage('Reading the game folder and its data archive')
    dirs, plcs = places(a.game, a.base)
    if not dirs:
        sys.exit(f'{a.base} has no Data folder: name the original game\'s install with --base' if game == 'ee' else
                 f'no install with a Data folder ({a.game}; {a.base}): name them with --game / --base')
    if len(dirs) < 2 and game == 'aoc':
        print(f'warning: only {[str(d) for d in dirs]} found: the tree lacks the other install\'s data', flush=True)
    for p in plcs:
        print(f'  {p.label}: {len(p.names)} files', flush=True)
    winner = {}
    clashes = collections.Counter()
    for p in plcs:
        for low in p.names:
            if low in winner:
                clashes[(winner[low].label, p.label)] += 1
            else:
                winner[low] = p
    spelled = canonical_dirs(plcs)
    data = out / 'Data'
    data.mkdir(parents=True)
    report = dict(made=time.strftime('%Y-%m-%d %H:%M:%S'), game=game, binary=bool(a.binary),
                  sources=[dict(place=p.label, files=len(p.names), tags=dict(p.tags)) for p in plcs],
                  shadowed={f'{k[1]} under {k[0]}': v for k, v in sorted(clashes.items())})
    converted = set()   # lower names replaced by an open form
    if not a.binary:
        # db tables -> text (tools/eedata): the 37 tables with a text form; the two without stay .dat
        import tables
        spec = db_tables(game)
        (data / 'db').mkdir()
        for t, info in sorted(spec['tables'].items()):
            name = f'db\\{t}.dat'
            if name not in winner:
                sys.exit(f'{name} is on no data path place')
            ext = '.yaml' if info['format'] == 'yaml' else '.csv'
            (data / 'db' / f'{t}{ext}').write_bytes(tables.export(t, winner[name].read(name), spec))
            converted.add(name)
        print(f'db: {len(spec["tables"])} tables as text', flush=True)
        # The text tables are written to Data/db. The archive spells that folder Db. On a case-sensitive
        # system those are two directories, and the game's lookup of db\<file> opens the exact db and never
        # sees Db\dbrandommap.dat (the tables with no text form). They belong next to the text.
        spelled['db'] = 'db'
        # models -> glTF, textures -> PNG (tools/eemodel export: the same data path, resolved as the game does)
        import eemodel
        ns = argparse.Namespace(game=a.game, base=a.base, names=None)
        log = []
        real_print = print

        def capture(*args, **kw):
            log.append(' '.join(str(x) for x in args))
            real_print(*args, **kw)
        eemodel.print = capture
        eemodel.cmd_export(ns, out=data)
        eemodel.print = real_print
        skipped = [ln for ln in log if ln.startswith('skipped ')]
        report['models_skipped'] = skipped
        models = {p.stem.lower() for p in (data / 'Models').glob('*.gltf')}
        pngs = {p.stem.split('@')[0].lower() for p in (data / 'Textures').glob('*.png')}
        for low in winner:
            stem = low.rsplit('\\', 1)[-1].rsplit('.', 1)[0]
            if low.startswith('models\\') and low.endswith('.cem') and '\\' not in low[7:] and stem in models:
                converted.add(low)
            if low.startswith('textures\\') and low.endswith(('.tga', '.sst')) and '\\' not in low[9:] and stem in pngs:
                converted.add(low)
        report['models_gltf'] = len(models)
        report['textures_png'] = len(pngs)
    copied = collections.Counter()
    todo = [(low, p) for low, p in sorted(winner.items()) if low not in converted]
    # (the installer's progress, ee_progress: a loose file by its size, an archive's by the bytes it takes there)
    sizes = [p.size(low) for low, p in todo] if ee_progress.ON else [0] * len(todo)
    total_bytes, done_bytes = sum(sizes), 0
    targets = [data / spell(p.names[low], spelled).replace('\\', os.sep) for low, p in todo]
    for d in sorted({t.parent for t in targets}):
        d.mkdir(parents=True, exist_ok=True)

    def put(i):
        low, p = todo[i]
        if p.folder is not None:
            shutil.copy2(p.folder / p.names[low].replace('\\', os.sep), targets[i])
        else:
            targets[i].write_bytes(p.read(low))
        return i
    # (several at once: the unpacking, tools/eedata/eeblast.c, and the writes run outside Python's interpreter lock)
    import concurrent.futures
    with concurrent.futures.ThreadPoolExecutor(min(16, os.cpu_count() or 4)) as pool:
        for done, i in enumerate(pool.map(put, range(len(todo))), 1):
            low, p = todo[i]
            copied[pathlib.Path(low).suffix or '(none)'] += 1
            done_bytes += sizes[i]
            ee_progress.files('files', done, len(todo), done_bytes, total_bytes, p.names[low])
    ee_progress.stage('Checking the game data')
    for d in EMPTY_DIRS:
        # A folder of another spelling may already hold the files (Unit Ai Scripts vs Unit AI Scripts).
        # Creating the empty exact name hides them: the lookup is case-insensitive and an exact directory wins.
        if any(child.is_dir() and child.name.lower() == d.lower() for child in data.iterdir()):
            continue
        (data / d).mkdir(exist_ok=True)
    report['copied'] = dict(sorted(copied.items()))
    install = dirs[0]
    if (install / 'Users').is_dir():
        shutil.copytree(install / 'Users', out / 'Users')
    else:   # an install that was never started has no Users folder yet
        (out / 'Users').mkdir(exist_ok=True)
    for f in ROOT_FILES:
        if (install / f).is_file():
            shutil.copy2(install / f, out / f)
    report['files'] = sum(1 for _ in out.rglob('*') if _.is_file()) + 1
    (out / 'open_data.json').write_bytes((json.dumps(report, indent=2) + '\n').encode())
    for k, v in report['shadowed'].items():
        print(f'  shadowed: {v} files of {k}', flush=True)
    print(f'tree: {report["files"]} files in {time.time() - t0:.0f} s -> {out}', flush=True)
    return out


def folder_counts(root):
    """{top folder: (files, bytes)} of a tree"""
    out = collections.defaultdict(lambda: [0, 0])
    for p in pathlib.Path(root).rglob('*'):
        if p.is_file():
            rel = p.relative_to(root).parts
            key = '/'.join(rel[:2]) if rel[0] == 'Data' and len(rel) > 2 else rel[0] if len(rel) > 1 else '.'
            out[key][0] += 1
            out[key][1] += p.stat().st_size
    return dict(sorted(out.items()))


def check_tree(root):
    """the bundle's rules -> list of problems"""
    root = pathlib.Path(root)
    problems = []
    data = root / 'Data'
    if not (data / 'db').is_dir():
        problems.append('no Data/db')
    for p in root.rglob('*'):
        rel = p.relative_to(root)
        low = [x.lower() for x in rel.parts]
        if 'dxm' in low:
            problems.append(f'{rel}: the dxm mod')
        if p.is_file():
            if p.name.lower() == 'data.ssa':
                problems.append(f'{rel}: a data.ssa archive')
            if p.suffix.lower() == '.bik':
                problems.append(f'{rel}: a Bink movie')
            stem = p.stem.lower()
            sib = p.with_suffix
            if p.suffix.lower() == '.cem' and (sib('.gltf').exists() or sib('.glb').exists()):
                problems.append(f'{rel}: a .cem next to its glTF')
            if p.suffix.lower() in ('.sst', '.tga') and sib('.png').exists() and low[:2] == ['data', 'textures']:
                problems.append(f'{rel}: a texture next to its PNG')
            if p.suffix.lower() == '.dat' and (sib('.csv').exists() or sib('.yaml').exists()):
                problems.append(f'{rel}: a db table next to its text')
            del stem
    # Two names that differ only by case are one folder on Windows and two here. The exact one hides the other
    # from the game's case-insensitive lookup (Data/db vs Data/Db, Unit AI Scripts vs Unit Ai Scripts).
    for dirpath, dirnames, filenames in os.walk(root):
        parent = pathlib.Path(dirpath).relative_to(root)
        for kind, names in (('directory', dirnames), ('file', filenames)):
            seen = {}
            for n in names:
                seen.setdefault(n.lower(), []).append(n)
            for group in seen.values():
                if len(group) > 1:
                    problems.append(f'{parent}: {kind}s differ only by case: {", ".join(group)}')
    return problems


def cmd_check(a):
    root = pathlib.Path(a.dir)
    if root.suffix.lower() == '.zip':
        with zipfile.ZipFile(root) as z:
            names = z.namelist()
            c = collections.Counter()
            for n in names:
                parts = n.split('/')
                c['/'.join(parts[:2]) if parts[0] == 'Data' and len(parts) > 2 else parts[0] if len(parts) > 1 else '.'] += 1
            for k, v in sorted(c.items()):
                print(f'  {k}: {v} files')
            print(f'{len(names)} files, {root.stat().st_size / 1e6:.1f} MB')
        return 0
    for k, (n, b) in folder_counts(root).items():
        print(f'  {k}: {n} files, {b / 1e6:.1f} MB')
    problems = check_tree(root)
    for p in problems[:50]:
        print('PROBLEM', p)
    print(f'{len(problems)} problems')
    return 1 if problems else 0


def cmd_pack(a):
    zip_path = outside_repo(a.out)
    if a.tree:
        tree = pathlib.Path(a.tree)
        if a.ee != (tree_game(tree) == 'ee'):
            sys.exit(f'{tree} is the tree of {README_PARTS[tree_game(tree)]["title"]}: pack it with' +
                     ('out' if a.ee else '') + ' --ee')
    else:
        tree = TREES['ee' if a.ee else 'aoc']
        if not (tree / 'open_data.json').exists() or json.loads((tree / 'open_data.json').read_text())['binary']:
            a.force, a.binary = True, False
            cmd_build(a, out=tree)
    problems = check_tree(tree)
    if problems:
        sys.exit('the tree breaks the bundle rules:\n  ' + '\n  '.join(problems[:20]))
    if not (FONTS / 'LICENSE').exists():
        sys.exit(f'{FONTS} has no fonts: python -I tools/fetch_posix.py fonts')
    zip_path.parent.mkdir(parents=True, exist_ok=True)
    tmp = zip_path.with_name(zip_path.name + '.part')
    t0 = time.time()
    n = 0
    with zipfile.ZipFile(tmp, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for p in sorted(tree.rglob('*')):
            if p.is_file():
                z.write(p, p.relative_to(tree).as_posix())
                n += 1
            elif p.is_dir() and not any(p.iterdir()):
                z.write(p, p.relative_to(tree).as_posix() + '/')   # an empty folder the game expects
        for p in sorted(FONTS.iterdir()):
            if p.is_file() and not p.name.startswith('.'):
                z.write(p, 'fonts/' + p.name)
                n += 1
        z.writestr('README.txt', readme(tree_game(tree)).replace('\n', '\r\n'))
        n += 1
    tmp.replace(zip_path)
    print(f'{zip_path}: {n} files, {zip_path.stat().st_size / 1e6:.1f} MB in {time.time() - t0:.0f} s')
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    sub = ap.add_subparsers(dest='cmd', required=True)
    for name in ('build', 'pack'):
        p = sub.add_parser(name)
        p.add_argument('out')
        p.add_argument('--game')
        p.add_argument('--base')
        p.add_argument('--ee', action='store_true', help='Empire Earth\'s own tree: the original game\'s install alone')
        if name == 'build':
            p.add_argument('--binary', action='store_true')
            p.add_argument('--force', action='store_true')
        else:
            p.add_argument('--tree')
    p = sub.add_parser('check')
    p.add_argument('dir')
    a = ap.parse_args()
    if a.cmd == 'build':
        cmd_build(a)
        return 0
    return {'pack': cmd_pack, 'check': cmd_check}[a.cmd](a)


if __name__ == '__main__':
    sys.exit(main())
