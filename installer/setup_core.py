"""OpenEE64's setup: everything the installer does, with no window (installer/setup_app.py is the window).

  python -I installer/setup_core.py --classic DIR [--aoc DIR] [--dest DIR] [--kit DIR]

The kit (installer/make_kit.py) is the prebuilt game for one platform plus the data tools:

  kit/kit.json           {"platform": "windows" | "macos" | "linux", "version": "..."}
  kit/game/              Empire Earth.exe | Empire Earth.app | empire-earth
  kit/Mods/              NeoEE, and Art of Conquest's native module with its mod.ini
  kit/Strings/, kit/Data/  the game's own files that the original's data lacks
  kit/Fonts/             Noto Sans CJK, the Korean and Chinese characters' font (a Korean or Chinese install's only)
  kit/source/            tools/, include/, src/: what the data tools read (they run as they do in the repository)

The game's data comes from the player's own installs: Empire Earth's data as the game reads it
(tools/open_data.py build --ee --binary), and the Art of Conquest mod's tables, strings and files made from the two
installs (tools/data_mod.py make). Nothing is written into the installs. An install may also be given as the setup
program it comes from (an Inno Setup one, such as the Empire Earth Community's EE_Setup.exe): its games are unpacked
for the install (installer/inno_setup.py) and removed after it.

The install's language (tools/languages.py) is its Empire Earth folder's (its Language.dll's text) or, from a setup
program, which holds every language, the one chosen. It goes into the data root as Language\\<id>.txt, the install's
texts of the game's strings (tools/lang_strings.py), with the font its characters need (Fonts\\), and the Art of
Conquest mod's strings are made in it (ee/EELanguage.h says what the game does with them).
"""
import argparse
import contextlib
import io
import json
import os
import pathlib
import platform
import runpy
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(1, str(pathlib.Path(__file__).resolve().parent.parent / "tools"))   # (packed: in the program)
import inno_setup  # noqa: E402
import languages  # noqa: E402
import setup_text  # noqa: E402

PRODUCT = "OpenEE64"
INSTALL_RECORD = "install.json"
# what a player's own files are: never replaced by an update
PLAYER_FILES = ("config.ini", "Users", "Mods/NeoEE.ini", "Mods/Art of Conquest.ini")


def this_platform():
    if sys.platform == "win32":
        return "windows"
    if sys.platform == "darwin":
        return "macos"
    if sys.platform == "android":   # (the APK's setup: docs/ANDROID.md)
        return "android"
    return "linux"


_UNPACKED_KIT = None


def kit_dir(arg=None):
    """the kit: the one given, the one frozen into the installer (on macOS an archive, kit.tar, unpacked once into a
    temporary folder: installer/package.py), or the one installer/make_kit.py made"""
    global _UNPACKED_KIT
    if arg:
        return pathlib.Path(arg).resolve()
    if getattr(sys, "frozen", False):
        frozen = pathlib.Path(sys._MEIPASS)
        if (frozen / "kit").is_dir() or not (frozen / "kit.tar").is_file():
            return frozen / "kit"
        if _UNPACKED_KIT is None:
            into = pathlib.Path(tempfile.mkdtemp(prefix="openee64-kit-"))
            with tarfile.open(frozen / "kit.tar") as archive:
                archive.extractall(into, filter="tar")
            _UNPACKED_KIT = into / "kit"
        return _UNPACKED_KIT
    return pathlib.Path(__file__).resolve().parent.parent / "build" / "kit"


def kit_info(kit):
    return json.loads((kit / "kit.json").read_text(encoding="utf-8"))


# ---- the installs


def is_classic(d):
    """Empire Earth's own install: its Data folder and its program or its data archive (or a setup program that
    holds one)"""
    d = pathlib.Path(d)
    if d.is_file():
        games = setup_games(d)
        return games is not None and games[0] is not None
    return (d / "Data").is_dir() and ((d / "Empire Earth.exe").is_file() or (d / "Data" / "data.ssa").is_file()) \
        and not (d / "EE-AOC.exe").is_file()


def is_aoc(d):
    """The Art of Conquest's install: its Data folder and its program (or a setup program that holds one)"""
    d = pathlib.Path(d)
    if d.is_file():
        games = setup_games(d)
        return games is not None and games[1] is not None
    return (d / "Data").is_dir() and (d / "EE-AOC.exe").is_file()


# ---- a setup program in place of the installs

# The Empire Earth Community's setup program (EE_Setup.exe, empireearth.eu) holds both games. What is taken from it
# is what the original games are: its components for them, in the language chosen (its language\<tag>, a tag of
# tools/languages.py), with their intro movies. Its other components (dreXmod, HD content, more civilizations, map
# packs, DirectX wrappers) change the original's files and are left out. From a setup program with no components,
# all its files are taken.
SETUP_LANGUAGE = "en"   # (the setup program's own language: its messages, which the files do not depend on)
_SETUP_GAMES = {}


def setup_components(lang):
    return ("game", "gameaoc", "language", "language\\" + lang.tag, "additional\\movies")


def setup_games(path):
    """-> (Classic's folder, the Art of Conquest's folder) among a setup program's files, each the parts of its path
    under the program's folder (None for a game it lacks); None when the file is no setup program this reads or holds
    neither game"""
    path = pathlib.Path(path)
    try:
        stat = path.stat()
    except OSError:
        return None
    key = (str(path.resolve()), stat.st_size, stat.st_mtime_ns)
    if key not in _SETUP_GAMES:
        try:
            files = inno_setup.Installer(path).files(setup_components(languages.ENGLISH), SETUP_LANGUAGE).values()
        except (inno_setup.SetupError, OSError):
            files = []
        named = {tuple(part.lower() for part in e.parts): e.parts for e in files}

        def install_in(program, also_not=None):
            """-> the folder of the first program named so with a Data folder beside it (and not the other)"""
            for lower, parts in sorted(named.items()):
                folder = lower[:-1]
                if lower[-1] == program and any(q[:len(folder) + 1] == folder + ("data",) for q in named) \
                        and (also_not is None or folder + (also_not,) not in named):
                    return parts[:-1]
            return None

        classic, aoc = install_in("empire earth.exe", also_not="ee-aoc.exe"), install_in("ee-aoc.exe")
        _SETUP_GAMES[key] = None if classic is None and aoc is None else (classic, aoc)
    return _SETUP_GAMES[key]


def unpack_setups(classic, aoc, into, progress, lang):
    """-> (classic, aoc) as folders: a setup program given for either unpacked into into (each program once), in the
    language lang"""
    unpacked = {}
    found = []
    for which, chosen in enumerate((classic, aoc)):
        if chosen is None or not chosen.is_file():
            found.append(chosen)
            continue
        if chosen not in unpacked:
            unpacked[chosen] = into / str(len(unpacked))
            progress.on_line(f"unpacking {chosen.name}")
            inno_setup.Installer(chosen).extract(
                unpacked[chosen], setup_components(lang), SETUP_LANGUAGE,
                lambda *item: progress.on_files("unpacked", *item))
        found.append(unpacked[chosen].joinpath(*setup_games(chosen)[which]))
    return found[0], found[1]


def install_language(classic, chosen=None):
    """-> (the language an install from classic is in, whether it is the one chosen): a setup program's, which holds
    every language, is the chosen one (English when none is); a folder's is its Language.dll's (English without one)"""
    chosen = chosen or languages.ENGLISH
    if not classic:
        return chosen, True
    path = pathlib.Path(classic)
    if path.is_file():
        return chosen, True
    try:
        key = (str(path.resolve()), path.stat().st_mtime_ns)
    except OSError:
        return languages.ENGLISH, False
    if key not in _FOLDER_LANGUAGES:   # (the window asks as the player types: the dll is read once)
        _FOLDER_LANGUAGES[key] = languages.folder_language(path) or languages.ENGLISH
    return _FOLDER_LANGUAGES[key], False


_FOLDER_LANGUAGES = {}


def candidate_roots():
    """places an install is usually found, per system (an install copied from Windows, or a Wine prefix's)"""
    roots = []
    if sys.platform == "win32":
        for env in ("ProgramFiles(x86)", "ProgramFiles", "ProgramW6432"):
            if os.environ.get(env):
                roots.append(pathlib.Path(os.environ[env]))
        for drive in "CDEFG":
            roots += [pathlib.Path(f"{drive}:/"), pathlib.Path(f"{drive}:/Games"), pathlib.Path(f"{drive}:/GOG Games")]
        for env in ("ProgramFiles(x86)", "ProgramFiles"):
            if os.environ.get(env):
                roots.append(pathlib.Path(os.environ[env]) / "GOG Galaxy" / "Games")
    else:
        home = pathlib.Path.home()
        roots += [home, home / "Games", home / "Applications", pathlib.Path("/Applications"),
                  home / ".wine" / "drive_c" / "Program Files (x86)", home / ".wine" / "drive_c" / "Program Files",
                  home / ".wine" / "drive_c" / "GOG Games"]
    return [r for r in roots if r.is_dir()]


def find_installs():
    """-> (classic, aoc): the first install of each found in the usual places, None where none is"""
    classic = aoc = None
    seen = set()

    def look(d, depth):
        nonlocal classic, aoc
        try:
            key = d.resolve()
        except OSError:
            return
        if key in seen:
            return
        seen.add(key)
        if aoc is None and is_aoc(d):
            aoc = d
        elif classic is None and is_classic(d):
            classic = d
        if depth == 0:
            return
        try:
            subs = [s for s in d.iterdir() if s.is_dir()]
        except OSError:
            return
        for s in subs:
            name = s.name.lower()
            if depth == 2 and "empire" not in name and "sierra" not in name and "ee" not in name.split():
                continue
            look(s, depth - 1)

    for root in candidate_roots():
        look(root, 2)
        if classic and aoc:
            break
    return classic, aoc


def default_dest(platform_name):
    home = pathlib.Path.home()
    if platform_name == "windows":
        base = pathlib.Path(os.environ.get("LOCALAPPDATA") or home / "AppData" / "Local")
        return base / "Programs" / PRODUCT
    if platform_name == "macos":
        return pathlib.Path("/Applications")
    return home / ".local" / "share" / PRODUCT


def check_inputs(classic, aoc, dest, ui="en"):
    """-> the problems, in words for the player in the language ui (empty when it can go ahead)"""
    problems = []
    if not classic or not is_classic(classic):
        problems.append(setup_text.text(ui, "problem_classic"))
    if aoc and not is_aoc(aoc):
        problems.append(setup_text.text(ui, "problem_aoc"))
    if dest:
        d = pathlib.Path(dest).resolve()
        for src in (classic, aoc):
            if src and (d == pathlib.Path(src).resolve() or d.is_relative_to(pathlib.Path(src).resolve())):
                problems.append(setup_text.text(ui, "problem_dest"))
                break
    return problems


# ---- the steps


_LOG = None


def _console():
    """the process's own output, or OpenEE64-Setup.log in the temporary folder when it has none (a windowed
    program); never the tools' captured output"""
    global _LOG
    if sys.__stdout__ is not None:
        return sys.__stdout__
    if _LOG is None:
        import tempfile
        _LOG = open(pathlib.Path(tempfile.gettempdir()) / "OpenEE64-Setup.log", "a", encoding="utf-8")
    return _LOG


class Progress:
    """the installer's reports: a step's title and share, the tools' lines, and the progress inside a step:
    on_stage(text) for a phase whose amount is not known before it ends, on_files(label, done, total, bytes done,
    bytes total, name) for an item of a counted one (tools/ee_progress.py)"""

    def __init__(self, on_step=None, on_line=None, on_stage=None, on_files=None):
        self.on_step = on_step or (lambda title, done, total: print(f"[{done}/{total}] {title}", flush=True,
                                                                    file=_console()))
        self.on_line = on_line or (lambda line: print("    " + line, flush=True, file=_console()))
        self.on_stage = on_stage or (lambda text: print("    " + text + "...", flush=True, file=_console()))
        self.on_files = on_files or (lambda *item: None)


class _Lines(io.TextIOBase):
    """a tool's output: its progress lines (tools/ee_progress.py) to the progress, the rest as lines"""

    def __init__(self, progress):
        self.progress = progress
        self.part = ""

    def write(self, s):
        self.part += s
        while "\n" in self.part:
            line, self.part = self.part.split("\n", 1)
            if line.startswith("@stage\t"):
                self.progress.on_stage(line[7:])
            elif line.startswith("@files\t"):
                f = line.split("\t")
                self.progress.on_files(f[1], int(f[2]), int(f[3]), int(f[4]), int(f[5]), f[6] if len(f) > 6 else "")
            elif line.strip():
                self.progress.on_line(line.rstrip())
        return len(s)


def run_tool(kit, script, args, progress):
    """one of the data tools, in this process, as `python -I tools/<script> args` would run it"""
    path = kit / "source" / "tools" / script
    saved_argv, saved_path = sys.argv[:], sys.path[:]
    sys.argv = [str(path), *map(str, args)]
    sys.path.insert(0, str(path.parent))
    # (the tools report their progress when EE_PROGRESS is 1, read as tools/ee_progress.py is first imported)
    os.environ["EE_PROGRESS"] = "1"
    sys.modules.pop("ee_progress", None)
    out = _Lines(progress)
    code = 0
    try:
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            runpy.run_path(str(path), run_name="__main__")
    except SystemExit as e:
        if isinstance(e.code, str):
            progress.on_line(e.code)
            code = 1
        else:
            code = e.code or 0
    finally:
        sys.argv, sys.path = saved_argv, saved_path
    if code:
        raise RuntimeError(f"{script} failed (see the lines above)")


def tree_files(src):
    """-> [(file, its path under src)] of a folder, [(src, None)] of a file"""
    src = pathlib.Path(src)
    if not src.is_dir():
        return [(src, None)]
    return [(f, f.relative_to(src)) for f in sorted(src.rglob("*")) if f.is_file() or f.is_symlink()]


class Copier:
    """files copied (or moved) with their progress, counted and sized before the first one, as Explorer does"""

    def __init__(self, progress, label="copied"):
        self.progress, self.label = progress, label
        self.jobs = []
        self.folders = []

    def add(self, src, dst):
        for f, rel in tree_files(src):
            self.jobs.append((f, pathlib.Path(dst) / rel if rel is not None else pathlib.Path(dst)))
        # (its empty folders too: the game's Saved Games, Scenarios and Movies start empty)
        if pathlib.Path(src).is_dir():
            self.folders += [pathlib.Path(dst) / d.relative_to(src) for d in pathlib.Path(src).rglob("*")
                             if d.is_dir() and not d.is_symlink() and not any(d.iterdir())]
            self.folders.append(pathlib.Path(dst))

    def run(self, move=False):
        for d in self.folders:
            d.mkdir(parents=True, exist_ok=True)
        self.folders = []
        sizes = [f.lstat().st_size for f, _ in self.jobs]
        total, done = sum(sizes), 0
        for i, (f, target) in enumerate(self.jobs):
            target.parent.mkdir(parents=True, exist_ok=True)
            if move:
                os.replace(f, target)   # (the same drive: the work folder is inside the install's)
            elif f.is_symlink():
                if target.exists() or target.is_symlink():
                    target.unlink()
                os.symlink(os.readlink(f), target)
            else:
                shutil.copy2(f, target)
            done += sizes[i]
            self.progress.on_files(self.label, i + 1, len(self.jobs), done, total, f.name)
        self.jobs = []


def copy_tree(src, dst, progress=None):
    """a folder in place of dst's"""
    if dst.exists():
        shutil.rmtree(dst)
    c = Copier(progress or Progress())
    c.add(src, dst)
    c.run()


def merge_tree(src, dst, progress=None):
    """a folder's files over dst's"""
    c = Copier(progress or Progress())
    c.add(src, dst)
    c.run()


def place_data(tree, root, progress):
    """the data tree's files moved into the data root; a player's own ones (Users) kept on an update"""
    c = Copier(progress, "moved")
    for item in tree.iterdir():
        target = root / item.name
        if item.name in PLAYER_FILES and target.exists():
            continue
        c.add(item, target)
    c.run(move=True)


def movie_jobs(data, into):
    """-> [(an install's .bik, the .mpg in the install's data it becomes)]: every movie under its Data folder"""
    return [(bik, into / bik.relative_to(data).with_suffix(".mpg"))
            for bik in sorted(pathlib.Path(data).rglob("*")) if bik.suffix.lower() == ".bik" and bik.is_file()]


def movie_frames(ffmpeg, bik):
    """the frames a movie becomes at the conversion's 30 a second (ffmpeg's reading of its length), 0 when unknown"""
    r = subprocess.run([str(ffmpeg), "-hide_banner", "-i", str(bik)], capture_output=True, text=True,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    import re
    m = re.search(r"Duration: (\d+):(\d+):(\d+(?:\.\d+)?)", r.stderr)
    return int((int(m.group(1)) * 3600 + int(m.group(2)) * 60 + float(m.group(3))) * 30) if m else 0


def convert_movies(kit, jobs, progress):
    """the movies converted by the kit's ffmpeg (tools/build_ffmpeg.py) with tools/convert_movies.py's settings,
    frame by frame in the progress; one already converted (an update) is kept"""
    ffmpeg = kit / "ffmpeg" / ("ffmpeg.exe" if sys.platform == "win32" else "ffmpeg")
    sys.path.insert(0, str(kit / "source" / "tools"))
    import convert_movies as settings
    jobs = [(bik, mpg) for bik, mpg in jobs if not (mpg.is_file() and mpg.stat().st_mtime >= bik.stat().st_mtime)]
    if not jobs:
        progress.on_line("movies: none to convert")
        return
    frames = [movie_frames(ffmpeg, bik) for bik, _ in jobs]
    total, before = sum(frames), 0
    for i, ((bik, mpg), count) in enumerate(zip(jobs, frames)):
        mpg.parent.mkdir(parents=True, exist_ok=True)
        cmd = settings.ffmpeg_args(ffmpeg, bik, mpg)
        cmd[1:1] = ["-nostats", "-progress", "pipe:1"]
        proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        for line in proc.stdout:
            if line.startswith("frame="):
                done = min(int(line[6:].strip() or 0), count) if count else 0
                progress.on_files("movie", i + 1, len(jobs), before + done, total, bik.name)
        err = proc.stderr.read()
        if proc.wait():
            mpg.unlink(missing_ok=True)
            raise RuntimeError(f"{bik.name} could not be converted: {err.strip()[-400:]}")
        before += count
        progress.on_files("movie", i + 1, len(jobs), before, total, bik.name)
        progress.on_line(f"movie {bik.name} -> {mpg.name} ({mpg.stat().st_size // 1024} KB)")


def data_root_of(dest, platform_name):
    """-> (where the program goes, the game's data root) for this platform"""
    if platform_name == "macos":
        app = dest / "Empire Earth.app"
        return app, app / "Contents" / "Resources"
    return dest, dest


SETUP_ORIGINALS = ".setup-originals"   # (in the install's folder: the games unpacked from a setup program)


def install(classic, aoc, dest, kit=None, progress=None, shortcuts=True, language=None, ui="en"):
    """the whole install (or an update of an earlier one) -> the program to start. language: the language chosen (of
    tools/languages.py) for an install from a setup program (a folder's is its own); ui: the language of the steps'
    names"""
    dest = pathlib.Path(dest or default_dest(this_platform())).resolve()
    try:
        return _install(classic, aoc, dest, kit, progress, shortcuts, language, ui)
    finally:
        shutil.rmtree(dest / SETUP_ORIGINALS, ignore_errors=True)


def place_language(kit, classic, root, lang, progress):
    """the install's language in the data root: Language\\<id>.txt, its texts of the game's strings from Classic's
    Language.dll (none without one: the game's own English), and Fonts\\, the font its characters need (none for a
    language the built-in fonts draw); an earlier install's of another language go"""
    folder = root / "Language"
    shutil.rmtree(folder, ignore_errors=True)
    dll = next((p for p in classic.iterdir() if p.name.lower() == "language.dll" and p.is_file()), None)
    if dll is not None:
        run_tool(kit, "lang_strings.py", ["--keyed", dll, "--game", "ee", "--out", root, "--language",
                                          "%04x" % lang.id, "--folder", "Language"], progress)
    fonts = root / "Fonts"
    shutil.rmtree(fonts, ignore_errors=True)
    if lang.font:
        fonts.mkdir(parents=True)
        for weight in languages.FONT_WEIGHTS:
            name = f"{lang.font}-{weight}.otf"
            if (kit / "Fonts" / name).is_file():
                shutil.copy2(kit / "Fonts" / name, fonts / name)
            else:
                progress.on_line(f"this installer has no {name}: {lang.name}'s characters may not show")
    progress.on_line(f"language: {lang.name} ({lang.tag}, %04x)" % lang.id)


def _install(classic, aoc, dest, kit, progress, shortcuts, language, ui):
    progress = progress or Progress()
    kit = kit_dir(kit)
    info = kit_info(kit)
    platform_name = info["platform"]
    if platform_name != this_platform():
        raise RuntimeError(f"this installer holds the {platform_name} game; this is {this_platform()}")
    classic = pathlib.Path(classic).resolve()
    aoc = pathlib.Path(aoc).resolve() if aoc else None
    problems = check_inputs(classic, aoc, dest)
    if problems:
        raise RuntimeError("\n".join(problems))
    program_dir, root = data_root_of(dest, platform_name)
    record_path = root / INSTALL_RECORD
    earlier = {}
    if record_path.is_file():
        try:
            earlier = json.loads(record_path.read_text(encoding="utf-8"))
        except ValueError:
            earlier = {}
    update = bool(earlier)
    same_data = update and earlier.get("classic") == str(classic) and (root / "Data" / "Db").is_dir()
    chosen = dict(classic=str(classic), aoc=str(aoc) if aoc else "")   # (the record keeps what the player chose)
    setups = [p for p in (classic, aoc) if p is not None and p.is_file()]
    lang, _ = install_language(classic, languages.by_tag(language) if isinstance(language, str) else language)
    chosen["language"] = lang.tag
    steps = [setup_text.text(ui, key) for key in
             (["step_unpack"] if setups else []) + ["step_copy", "step_build" if not same_data else "step_keep",
                                                    "step_mods", "step_aoc", "step_movies", "step_finish"]]
    total = len(steps)
    t0 = time.time()
    numbers = iter(range(total))

    def next_step():
        n = next(numbers)
        progress.on_step(steps[n], n, total)

    # 0. the games, from their setup program
    if setups:
        next_step()
        classic, aoc = unpack_setups(classic, aoc, dest / SETUP_ORIGINALS, progress, lang)

    # 1. the program
    next_step()
    dest.mkdir(parents=True, exist_ok=True)
    if platform_name == "macos":
        app_src = kit / "game" / "Empire Earth.app"
        if program_dir.exists():
            # (the data root is inside the bundle: everything but the program and its own resources stays)
            for part in ("MacOS", "Info.plist", "_CodeSignature"):
                p = program_dir / "Contents" / part
                if p.is_dir():
                    shutil.rmtree(p)
                elif p.exists():
                    p.unlink()
            merge_tree(app_src, program_dir, progress)
        else:
            copy_tree(app_src, program_dir, progress)
        program = program_dir
    else:
        c = Copier(progress)
        for item in (kit / "game").iterdir():
            target = program_dir / item.name
            if item.is_dir() and target.exists():
                shutil.rmtree(target)
            c.add(item, target)
        c.run()
        program = program_dir / ("Empire Earth.exe" if platform_name == "windows" else "empire-earth")
        if platform_name == "linux":
            program.chmod(0o755)
    root.mkdir(parents=True, exist_ok=True)

    # 2. the game data, from the Classic install
    next_step()
    if not same_data:
        work = dest / ".setup-work"
        if work.exists():
            shutil.rmtree(work)
        work.mkdir(parents=True)
        tree = work / "data"
        run_tool(kit, "open_data.py", ["build", tree, "--ee", "--binary", "--base", classic, "--force"], progress)
        place_data(tree, root, progress)
        shutil.rmtree(work, ignore_errors=True)
    # the game's own files the original's data lacks, and its texts by key
    merge_tree(kit / "Data", root / "Data", progress)
    copy_tree(kit / "Strings", root / "Strings", progress)
    place_language(kit, classic, root, lang, progress)

    # 3. the mods that come with the game (each off until its player turns it on in the game's Mods page)
    next_step()
    mods = root / "Mods"
    mods.mkdir(exist_ok=True)
    for mod in (kit / "Mods").iterdir():
        if mod.is_dir() and mod.name != "Art of Conquest":
            copy_tree(mod, mods / mod.name, progress)
            progress.on_line(f"mod {mod.name}")

    # 4. Art of Conquest as a mod: its module, and its data made from the two installs
    next_step()
    aoc_mod = mods / "Art of Conquest"
    if aoc and not info.get("aoc", True):
        progress.on_line("this installer's game has no Art of Conquest mod yet on this system: it is left out")
    elif aoc:
        copy_tree(kit / "Mods" / "Art of Conquest", aoc_mod, progress)
        run_tool(kit, "data_mod.py", ["make", aoc_mod, "--game", aoc, "--base", classic,
                                      "--language", "%04x" % lang.id], progress)
    else:
        progress.on_line("no Art of Conquest install chosen: the Art of Conquest mod is left out (run the installer "
                         "again with it to add it)")
        if aoc_mod.exists():
            shutil.rmtree(aoc_mod)

    # 5. the intro movies (and any a campaign brings): the installs' Bink movies as the MPEG-1 the game plays, each
    # game's into its own data (Art of Conquest's into its mod, which plays them when it is on)
    next_step()
    jobs = movie_jobs(classic / "Data", root / "Data")
    if aoc and aoc_mod.is_dir():
        jobs += movie_jobs(aoc / "Data", aoc_mod / "Data")
    if (kit / "ffmpeg").is_dir():
        convert_movies(kit, jobs, progress)
    else:   # (Android's kit has no movie converter: the game starts without its intro movies)
        progress.on_line("movies: this installer has no converter, they are left out")

    # 6. the system's side: signature, launcher entries, the record
    next_step()
    if platform_name == "macos" and shutil.which("codesign"):
        # (the data is inside the bundle: it is signed again as a whole, ad hoc, as the build signs it)
        subprocess.run(["codesign", "--force", "--deep", "--sign", "-", str(program_dir)], check=False,
                       capture_output=True)
        subprocess.run(["xattr", "-dr", "com.apple.quarantine", str(program_dir)], check=False, capture_output=True)
    if shortcuts:
        try:
            make_shortcuts(platform_name, program, root)
        except Exception as e:   # a shortcut is a convenience: the game is installed without one
            progress.on_line(f"no shortcut made ({e})")
    record = dict(product=PRODUCT, version=info.get("version", ""), platform=platform_name, **chosen,
                  program=str(program),
                  installed=time.strftime("%Y-%m-%d %H:%M:%S"))
    record_path.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    progress.on_step(setup_text.text(ui, "step_done", seconds=f"{time.time() - t0:.0f}"), total, total)
    return program


def make_shortcuts(platform_name, program, root):
    if platform_name == "windows":
        appdata = pathlib.Path(os.environ["APPDATA"])
        places = [appdata / "Microsoft" / "Windows" / "Start Menu" / "Programs" / f"{PRODUCT}.lnk",
                  pathlib.Path.home() / "Desktop" / f"{PRODUCT}.lnk"]
        # (the paths go in the environment: words after -Command join the script's text, they are no $args)
        script = ("$s=(New-Object -ComObject WScript.Shell).CreateShortcut($env:OPENEE64_LINK);"
                  "$s.TargetPath=$env:OPENEE64_TARGET;$s.WorkingDirectory=$env:OPENEE64_FOLDER;$s.Save()")
        for lnk in places:
            env = dict(os.environ, OPENEE64_LINK=str(lnk), OPENEE64_TARGET=str(program), OPENEE64_FOLDER=str(root))
            subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", script], check=True,
                           capture_output=True, env=env, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    elif platform_name == "linux":
        apps = pathlib.Path.home() / ".local" / "share" / "applications"
        apps.mkdir(parents=True, exist_ok=True)
        (apps / "openee64.desktop").write_text(
            "[Desktop Entry]\nType=Application\nName=OpenEE64\nComment=Empire Earth, 64-bit\n"
            f"Exec=\"{program}\"\nPath={root}\nTerminal=false\nCategories=Game;StrategyGame;\n", encoding="utf-8")


def launch(program):
    program = pathlib.Path(program)
    if sys.platform == "darwin":
        subprocess.Popen(["open", str(program)])
    else:
        subprocess.Popen([str(program)], cwd=str(program.parent),
                         creationflags=getattr(subprocess, "DETACHED_PROCESS", 0))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--classic", help="Empire Earth's install (found when not given)")
    ap.add_argument("--aoc", help="The Art of Conquest's install (found when not given)")
    ap.add_argument("--dest", help="where OpenEE64 goes")
    ap.add_argument("--kit", help="the kit (installer/make_kit.py) when not the installer's own")
    ap.add_argument("--language", help="a setup program's language to install (en, de, ru, ko, zh_CN ...; default the "
                                       "system's); a folder's install is in the folder's own")
    ap.add_argument("--no-shortcuts", action="store_true")
    a = ap.parse_args()
    classic, aoc = a.classic, a.aoc
    if not classic or not aoc:
        found_classic, found_aoc = find_installs()
        classic = classic or found_classic
        aoc = aoc or found_aoc
    print(f"Empire Earth: {classic or 'not found'}\nArt of Conquest: {aoc or 'not found'}", file=_console(),
          flush=True)
    try:
        chosen = languages.by_tag(a.language) if a.language else languages.system_language()
        if chosen is None:
            raise RuntimeError(f"no language {a.language}: one of " + ", ".join(x.tag for x in languages.LANGUAGES))
        program = install(classic, aoc, a.dest, a.kit, shortcuts=not a.no_shortcuts, language=chosen)
    except Exception as e:
        print(str(e) if isinstance(e, RuntimeError) else __import__("traceback").format_exc(), file=_console(),
              flush=True)
        return 1
    print(f"installed: {program}", file=_console(), flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
