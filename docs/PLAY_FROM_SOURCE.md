# Playing a build you made yourself

The installers on the Releases page do all of this for you. This page is for a build made from source
(README.md, "Building from source"). Either way you need your own copy of Empire Earth: the build holds the
program, not the game's data.

## 1. Build the game

The commands of README.md, "Building from source". They leave the program in `build/clang-ee/exe` (Windows) or
`build/xbuild/<target>/game` (macOS: `macos-arm64`; Linux: `linux-x86_64`), with the Art of Conquest mod beside it.

## 2. Make a folder to play from

There are two ways. The first is what the installer does and is the one to take unless you want the game's data
as loose, editable files.

**The installer's setup, run from source.** It asks where your Empire Earth is (and Art of Conquest, if you have
it) and where to put the game, then makes the game's folder as a released installer would:

```
python -I installer/make_kit.py
python installer/setup_app.py
```

**A play folder with the data as loose files** (`tools/make_play_dir.py`). It converts the data of your installs
to the open formats (text tables, glTF models, PNG textures) and puts them with the program in a folder of your
choice, outside the repository or under its `build/`:

```
python -I tools/make_play_dir.py OUT --exe "build/clang-ee/exe/Empire Earth.exe"
python3 -I tools/make_play_dir.py OUT --posix-exe build/xbuild/linux-x86_64/game/empire-earth
```

The first line is Windows', the second Linux's (macOS: `macos-arm64` in the path). Your installs are looked for
in their default place; name them with `EE_BASE_GAME_DIR` (Empire Earth) and `EE_GAME_DIR` (Art of Conquest)
when they are elsewhere. `--movies DIR` adds the movies of a disc or an install, converted (needs ffmpeg). The
comment at the top of `tools/make_play_dir.py` lists every option.

## 3. Run it

The setup's folder runs as an installed game does. A play folder: `OUT\Empire Earth.exe` on Windows, `OUT/run.sh`
on Linux and macOS. The game keeps its settings in `config.ini` in that folder.

More on the build itself (its rules, its checks, what GitHub builds on every push) is in [BUILD.md](BUILD.md).
