"""Prepare a directory to play the build: the exe, the unified open game data (tools/open_data.py) and the movies
converted for the build's player.

  python -I tools/make_play_dir.py OUT [--exe PATH | --posix-exe PATH] [--data TREE|BUNDLE.zip] [--movies DIR ...]
                                       [--force]

OUT gets:
  - the program (default: build/clang/exe/EE-AOC.exe; --exe for another, under its own name: Empire Earth.exe);
  - the game data: Data (one loose tree: db tables as text, models as glTF, textures as PNG, the rest as shipped),
    Users, WONLobby.cfg and zzWONVersion.cfg, from --data: a tree made by `tools/open_data.py build` or the bundle made
    by `tools/open_data.py pack` (default: build/open_data/tree, built from the two installs when missing). No
    data.ssa and nothing of the original Empire Earth's install is needed or referenced. Empire Earth's program
    (Empire Earth.exe, empire-earth) takes Empire Earth's own tree (`open_data.py build --ee`; default:
    build/open_data/tree-ee), never the merged one: a program and a tree of different games are refused, because
    each game reads its own db tables (other record sizes) and the wrong ones stop it at start-up;
  - Mods: the mods that come with the game (mods/) and, for Empire Earth's exe, the one the build made from the
    installs beside the program (<the build>/mods/Art of Conquest, tools/data_mod.py), each off until its player turns it on;
  - Data/Movies: every Bink movie (.bik) found in the --movies directories (an extracted retail disc, an installation
    that has Data\\Movies) converted to MPEG-1 (.mpg, tools/convert_movies.py, needs ffmpeg). Encodes are cached in
    build/play_cache/movies (keyed by file name and size), so a second play directory costs a copy. The build plays
    X.mpg when the game asks for X.bik.
Run OUT\\EE-AOC.exe. The game keeps its settings in OUT\\config.ini (it creates the file). OUT must be outside the
repository or under its build/ folder (git-ignored). --force replaces an existing OUT made by this script.

Linux and macOS (--posix-exe PATH: the game built by tools/xbuild.py game, e.g.
build/xbuild/linux-x86_64/game/ee-aoc): OUT gets that program as ee-aoc (Empire Earth's, built with xbuild.py game
--game ee, as empire-earth) instead of EE-AOC.exe and OUT/run.sh, which runs it with EE_DATA_ROOT=OUT (the program's
own directory is the default data root anyway). Prepare OUT anywhere and copy it to the other system.
"""
import argparse
import json
import pathlib
import shutil
import subprocess
import sys
import time
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
TREES = {"aoc": ROOT / "build" / "open_data" / "tree", "ee": ROOT / "build" / "open_data" / "tree-ee"}
GAMES = {"aoc": "Empire Earth: The Art of Conquest", "ee": "Empire Earth"}
# the game a program is, by its name (tools/ee.py EXE_NAMES, tools/xbuild.py GAME_NAMES)
PROGRAMS = {"ee-aoc.exe": "aoc", "ee-aoc": "aoc", "empire earth.exe": "ee", "empire-earth": "ee"}
CACHE = ROOT / "build" / "play_cache" / "movies"


def check_out(out):
    out = out.resolve()
    if out.is_relative_to(ROOT) and not out.is_relative_to(ROOT / "build"):
        sys.exit(f"{out} is inside the repository: use a folder outside it or under build/")
    install = pathlib.Path(r"C:\Program Files (x86)\Empire Earth")
    if out == install or out.is_relative_to(install):
        sys.exit(f"{out} is inside {install}: the installs are never written")
    return out


def data_game(data):
    """the game a tree or bundle was built for (open_data.json), None when it does not say (made before it did)"""
    try:
        if data.suffix.lower() == ".zip":
            with zipfile.ZipFile(data) as z:
                text = z.read("open_data.json")
        else:
            text = (data / "open_data.json").read_bytes()
    except (KeyError, OSError):
        return None
    return json.loads(text).get("game")


def copy_data(data, out):
    """the tree's or the bundle's game files into OUT -> what they were built from (open_data.json)"""
    if data.suffix.lower() == ".zip":
        with zipfile.ZipFile(data) as z:
            z.extractall(out)
    else:
        for item in data.iterdir():
            if item.is_dir():
                shutil.copytree(item, out / item.name)
            else:
                shutil.copy2(item, out / item.name)
    made = out / "open_data.json"
    info = json.loads(made.read_text(encoding="utf-8")) if made.exists() else {}
    if info.get("binary"):
        print("data: a --binary tree (db tables, models and textures in their binary forms)")
    return info


def movies(out, sources):
    """Convert every .bik in the sources into OUT/Data/Movies/<name>.mpg (through the cache)."""
    found = {}
    for d in sources:
        for p in pathlib.Path(d).rglob("*"):
            if p.suffix.lower() == ".bik" and p.is_file():
                found.setdefault(p.name.lower(), p)
    if not found:
        print("movies: none (pass --movies with an extracted retail disc or an installation that has "
              "Data\\Movies): the game skips its movies")
        return 0
    CACHE.mkdir(parents=True, exist_ok=True)
    todo = []
    for key, src in sorted(found.items()):
        cached = CACHE / f"{src.stem}.{src.stat().st_size}.mpg"
        if not cached.exists():
            todo.append((src, cached))
    if todo:
        work = CACHE / "work"
        if work.exists():
            shutil.rmtree(work)
        work.mkdir()
        for src, _ in todo:
            shutil.copy2(src, work / src.name)
        print(f"movies: encoding {len(todo)} of {len(found)} (the rest are cached)", flush=True)
        r = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "convert_movies.py"), str(work)])
        if r.returncode:
            sys.exit("movies: tools/convert_movies.py failed")
        for src, cached in todo:
            (work / f"{src.stem}.mpg").replace(cached)
        shutil.rmtree(work)
    dest = out / "Data" / "Movies"
    dest.mkdir(parents=True, exist_ok=True)
    for key, src in sorted(found.items()):
        shutil.copy2(CACHE / f"{src.stem}.{src.stat().st_size}.mpg", dest / f"{src.stem}.mpg")
    print(f"movies: {len(found)} converted into {dest}")
    return len(found)


def posix_files(exe, out, game):
    """The POSIX game and a launcher (the game's directory is its data root; its settings go to config.ini there)"""
    name = "empire-earth" if game == "ee" else "ee-aoc"
    shutil.copy2(exe, out / name)
    (out / "run.sh").write_bytes(f'#!/bin/sh\n# {GAMES[game]} (tools/make_play_dir.py --posix-exe)\n'
                                 f'here="$(cd "$(dirname "$0")" && pwd)"\n'
                                 f'EE_DATA_ROOT="$here" exec "$here/{name}" "$@"\n'.encode())
    for p in (out / name, out / "run.sh"):
        p.chmod(0o755)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("out", type=pathlib.Path)
    ap.add_argument("--exe", type=pathlib.Path)
    ap.add_argument("--data", type=pathlib.Path,
                    help="the unified data: a tools/open_data.py tree or bundle (default build/open_data/tree)")
    ap.add_argument("--movies", type=pathlib.Path, action="append", default=[],
                    help="a directory with .bik movies (repeatable)")
    ap.add_argument("--force", action="store_true", help="replace an existing OUT")
    ap.add_argument("--posix-exe", type=pathlib.Path,
                    help="the Linux/macOS game (tools/xbuild.py game) in place of EE-AOC.exe")
    a = ap.parse_args()
    exe = a.posix_exe or a.exe or ROOT / "build" / "clang" / "exe" / "EE-AOC.exe"
    if not exe.exists():
        sys.exit(f"{exe} does not exist: build it first (python -I build.py)")
    named = PROGRAMS.get(pathlib.Path(exe).name.lower())   # None: a program under another name, taken as it comes
    game = named or "aoc"
    tree = TREES[game]
    data = a.data or tree
    if a.data is None and not (tree / "open_data.json").exists():
        print(f"data: building {tree} from the installs (tools/open_data.py build)", flush=True)
        r = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "open_data.py"), "build", str(tree), "--force",
                            *(["--ee"] if game == "ee" else [])])
        if r.returncode:
            sys.exit("tools/open_data.py build failed")
    if not data.exists():
        sys.exit(f"{data} does not exist: make it with tools/open_data.py build or pack")
    of = data_game(data)
    if named and of not in (None, game):
        sys.exit(f"{data} is the data of {GAMES[of]} and {pathlib.Path(exe).name} is {GAMES[game]}: each game reads "
                 f"its own db tables" + (" (Empire Earth's tree: open_data.py build --ee)" if game == "ee" else ""))
    out = check_out(a.out)
    if out.exists():
        if not a.force:
            sys.exit(f"{out} exists: pass --force to replace it")
        if not (out / "play.json").exists():
            sys.exit(f"{out} exists and was not made by this script (no play.json): refusing to delete it")
        shutil.rmtree(out)
    out.mkdir(parents=True)
    t0 = time.time()
    print(f"game data from {data}", flush=True)
    info = copy_data(data, out)
    if a.posix_exe:
        posix_files(exe, out, game)
    else:
        shutil.copy2(exe, out / pathlib.Path(exe).name)
    # the game's own data files that the original's data lacks (src/Empire Earth/Data: the main menu's title picture)
    shutil.copytree(ROOT / "src" / "Empire Earth" / "Data", out / "Data", dirs_exist_ok=True)
    # the mods that come with the game (mods/; include/ee/EEModManager.h): each is off until its player turns it on
    if (ROOT / "mods").is_dir():
        shutil.copytree(ROOT / "mods", out / "Mods")
    # and the ones the build made beside the program from the installs (tools/data_mod.py: <out>/mods of the build),
    # for Empire Earth's exe alone: they are changes to Empire Earth's tables (an Art of Conquest build may share the
    # folder with an earlier Empire Earth build)
    sys.path.insert(0, str(ROOT / "tools"))
    import data_mod
    for made in (pathlib.Path(exe).resolve().parent / "mods", pathlib.Path(exe).resolve().parent.parent / "mods"):
        folder = made / data_mod.MOD["folder"]
        if game == "ee" and (folder / "mod.ini").is_file() and not (out / "Mods" / folder.name).exists():
            shutil.copytree(folder, out / "Mods" / folder.name)
            print(f"mod {folder.name} from {made}")
            break
    count = movies(out, a.movies)
    (out / "play.json").write_bytes((json.dumps(dict(
        exe=str(exe), data=str(data), data_binary=bool(info.get("binary")), movies=count,
        made=time.strftime("%Y-%m-%d %H:%M:%S")), indent=2) + "\n").encode())
    print(f"ready in {time.time() - t0:.0f} s: run {out / ('run.sh' if a.posix_exe else pathlib.Path(exe).name)}")


if __name__ == "__main__":
    main()
