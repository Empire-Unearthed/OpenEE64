# The build: its rules, its checks and its arithmetic

How the game is compiled and linked, what is checked on every push, and how it keeps the original's floating-point
arithmetic on every target.

## Rules of the build

- Compiler flags (`tools/clang_build.py`): x86_64 (SSE2 floating point), MSVC 19.44 compatibility, C++17, `/GS-`,
  `-fno-strict-aliasing -fwrapv`. The game's own code also gets `-ffp-eval-method=double -ffp-contract=off` on
  every target ("Floating point" below). The last two tame undefined behaviour the code relies on; removing them is planned
  work (`-fno-delete-null-pointer-checks` went once the sanitizer games came back clean) (`tools/clang_ubdiff.py`, `build.py --sanitize-null`; see
  PORT_LEARNINGS.md).
- One image, one plain lld-link: every module's objects (engine and plug-ins first), the image libraries, the
  Windows SDK import libraries (and a one-line .def for DINPUT.dll), the static libraries and runtime. The engine and renderer
  units still declare their classes `dllexport` (clang-cl's vector deleting destructors; PORT_LEARNINGS.md "One
  static exe"), so the exe has an export table. A unit's `// UNIT-FLAGS:` line only adds its defines now.
- `link/` holds only the units' lists (`<module>/units.txt`, link order). The frozen VC6 layout reference
  `tools/harness/vc6_layout.json.gz` serves the harness (VC6 offsets translated by member name).
- Test-only builds (`--test-profile`, `--sanitize-null`) change only staged copies of a few units; `src/` is never
  edited by a build.

## The checks of every push

`.github/workflows/ci.yml` runs on GitHub for every push to `develop` and every pull request, on Windows, macOS and
Linux at once, and marks the commit passed or failed (the Actions tab holds the runs and their logs; a member can
also start one there by hand, on any branch). Changes to `docs/` and to `.md` files alone start none. Each system:

| Step | What it catches |
|---|---|
| Platform layer tests (`xbuild.py test`) | the files, threads, timers and sockets every system gives the game |
| Text rasteriser test (`fonttest`) | the built-in fonts and their drawing |
| TCP/IP plug-in test (`tcptest`) | a game's connection, over loopback, through the plug-in LAN and direct play use |
| WON tests (`wontest`) | the wire format and sockets of online play |
| Game | every unit compiles and the game links: what a change made on one system most often breaks on another |
| Game smoke test (Linux, macOS) | the built game starts without its data: a window, the wgpu device, 30 frames |
| Installer | the kit and the one-file installer, kept as the run's download for 7 days |

Run any of them the same way on your own machine (`python -I tools/xbuild.py tcptest`). None needs the original
game, so none plays one: a played game, and the same game compared between systems, is `tools/harness`, on a machine
that has the game ("Floating point" below, `tools/harness/README.md`).

**What a run does not build again.** A run starts on an empty machine, so two things are brought to it, both kept
from `develop`'s runs only (pull requests read them and leave none of their own; one of each a system, the older
ones deleted):

- *The build folder of `develop`'s last run* (`build/clang-ee`; on macOS and Linux `build/xbuild/<target>/game`).
  The build then leaves alone what has not changed, as it does on your own machine: a unit, the exe, `layout.json`,
  the Art of Conquest module, each by its record of what it was made from (`tools/build.py`; on macOS and Linux
  `tools/xbuild.py game --incremental`, which also leaves the source's rule checks alone while the source is what
  they passed on). A unit's record holds the files it included when it was last compiled, so a changed header
  compiles the units that include it and no others; the module's compile steps are kept the same way. A build of
  everything is one flag away: `--full` on Windows, and on macOS and Linux the build without `--incremental`.
  A file's time is the checkout's on every run, so there a changed file is told by its content
  (`EE_STATE_BY_CONTENT=1`; unset on your own machine, where its size and time tell it).
  A build folder made on another image of GitHub's machine (other system headers and libraries, which the
  records do not cover) is not brought back.
- *The compiler cache.* Every plain unit compile goes through [ccache](https://ccache.dev)
  (`EE_COMPILER_LAUNCHER=ccache`, read by `tools/ee.py`; unset on your own machine). It serves a run that has
  no build folder to start from (another image, a builder's own change): the units whose text and headers are
  still those of an earlier run come from it. A unit with an `EE_OVERRIDABLE` mark compiles in two steps
  through its IR and is not cached.

SDL3 is kept the same way, until `tools/fetch_posix.py` or `tools/xbuild.py` changes. Both stores are GitHub's
cache of the repository (Actions, Caches), not files of it; GitHub deletes one unused for 7 days.

**Linux is built on Ubuntu 22.04**, not on the latest: a program runs on the glibc it was built with and on every
later one, so the older system's (2.35) lets the game run on more of them (Ubuntu 22.04, Debian 12, Mint 21 and
all after). A step fails the run when the program or the Art of Conquest module asks for a newer one.

**A release** is `.github/workflows/release.yml`: a tag such as `v1.0.5` builds the three installers and makes a
*draft* release of them with their SHA-256 sums. It is public once a member has looked it over and pressed Publish
on its page. Its build is a whole one, with the compiler cache and the SDL3 of `develop`'s runs.

## Floating point: the original's arithmetic

The simulation must give the original's numbers tick for tick (saved games, recorded games and lockstep multiplayer
with the 2001 build depend on it), and a float that is one unit in the last place off changes a decision sooner or
later: a unit brakes on a slope it should not feel, a herd turns the other way, the random generator is asked once
more, and the two games part. `tools/harness/differential/` plays the original and a build side by side and names
the first tick and member that differ.

The original is VC6 code for the x87 at the 53-bit precision the game sets (`UMSetFloatingPointPrecision`). There a
float expression is computed in double precision on the FPU stack, and a value becomes a float only when it is
stored to one in memory. The port keeps that arithmetic on every target with two means:

- **The build**: `-ffp-eval-method=double` (float expressions are evaluated in double) and `-ffp-contract=off` (no
  fused multiply-add, which rounds once where the original rounded twice) for the game's own code
  (`clang_build.float_model`; the third-party libraries keep their own arithmetic). Under it an expression that
  mixes float variables has type double, so a few overloaded calls needed a third overload
  (`GE2DPoint`/`GERectangle` setters and constructors, `EEPhysics::GetRandom`).
- **The source**, where the compiler cannot know what VC6 did (each place carries a `// port:` comment):
  - a float local the original keeps on the FPU stack is never rounded: it is a `double` here;
  - a function that returns a float it has just computed returns it on the FPU stack, unrounded, and its caller
    goes on with that value: such functions return `double` (`URandom::Generate`, the `UMArc*` functions, the
    distance and dot-product helpers, `GETerrainMesh::GetMeshZ` ...); a `(float)` cast that stored nothing in the
    original is gone;
  - a value the original stores as a float but keeps using from the stack (`fst`) is two values: a double for the
    stack's uses and its float for the later ones;
  - a partial result the original spills as a float across a call rounds there, with an explicit `(float)`;
  - VC6 compiles a division by a float literal that is not a power of two as a multiplication by the float
    reciprocal (`x / 10.0f` is `x * 0.1f`, `/ 1000.0f` is `* 0.001f`): written as the multiplication (a division by
    a named constant stays a division);
  - VC6 may add three or more terms, or multiply three or more factors, in another order than the source: where an
    intermediate is inexact the expression is written in the original's order;
  - a conversion to `long` through `fistp` (`UMFloatToLong` and the floor and ceiling built on it) gives the x87's
    integer indefinite, 0x80000000, for a value no long holds (0 / 0 when a building's flight time is rescaled).

Which case a line is comes from the original's code: the retail images' disassembly, and the listing VC6 makes of the
reconstruction's source, where each local appears by name. The listing is not always the retail code (the
reconstruction is not exact everywhere): where the two differ in their x87 instructions, retail decides.

Two things that are not arithmetic had the same effect and are kept the original's way on every library:

- **The order of equal elements after a sort.** `std::sort` leaves it to the library, and the computer player takes
  the first of the nearest tiles, the first of the equally good sites. The game sorts with `USort`
  (`lle/USort.h`): the original library's sort spelled out, as `EEAIRandomShuffle` is for its `random_shuffle`.
- **Views of one object through two types.** `EEUnitClassImprovementTable` is how the unit classes read an
  `EEUCUpgradeTable`; its first member stands for that object's vptr and is a pointer (as a `long` every factor of
  the table was read four bytes off on x64, and no improvement could be bought).

State (2026-11-16): eight set-ups play identically to the original in every recorded member, tick for tick,
248,101 ticks in all: 2 to 4 computer players; Tiny to Large maps; Continental, Large Islands, Highlands,
Mediterranean, Plains and Planets; standard and Deathmatch; starting in the Prehistoric, Middle, Atomic and Space
ages (so with ships, aircraft, torpedoes and spacecraft). Recorded: the clock and the random generator, the players,
every unit with its goal and waypoints, the units' statistics and the terrain; not recorded: the computer players'
own objects (what they do is). Not yet covered: a C cast to `long` of a float no long holds (the original's `__ftol`
keeps the low 32 bits of a 64-bit conversion; none met in these games), saved games, a human's commands, and a run
on Linux or macOS (the simulation calls no C library function but `sqrt`: its cosines and arc cosines are tables).
