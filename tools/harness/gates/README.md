# Gates

A gate is a check a change has to pass before it merges. Each of these plays the game under the harness
(`tools/harness/game_session.py`) and proves that a change did not alter what the game computes, tick by tick.

| Gate | Proves | Run |
|---|---|---|
| `wtgate.sh ROOT build ee\|aoc [JOBS]` | builds ROOT's test build (`build/clang-ee-test` or `build/clang-test`); needed by every gate below | before the others |
| `wtgate.sh ROOT big INSTANCE` | **replay**: the Empire Earth build loads a retail match's save, is fed its recorded inputs, and its random state matches the retail recording at every tick | after any change to the simulation |
| `replay.sh RUN NAME AI_PLAYERS SECONDS` | the same replay for any recording in `saves/` | as above |
| `wtgate.sh ROOT aoc INSTANCE` | the Art of Conquest build against the stored retail AoC recording | AoC changes |
| `aocmod_cross.sh ROOT INSTANCE` | **AoC as a mod**: Empire Earth's exe with the AoC mod on, against the retail AoC recording (G3) and against the AoC build (G7) | changes to AoC as a mod |
| `aocmod.sh ROOT INSTANCE` | the exe with the AoC mod on starts, plays a short game and leaves cleanly; nothing of the mod is left out | mod loading |
| `modprobe.sh ROOT INSTANCE` | the test mods in `tests/` (native module, overrides, property store, saves) | changes to the mod layer |
| `final.sh ROOT switch\|stripped [STEP]` | the full test of AoC as a mod, in six steps: builds and static checks, the replay and mod probes, AoC against five retail recordings, the exe with the mod against them, a save and load, an old save played on; one table at the end | before a release |

`ROOT` is a checkout of this repository (this one or a worktree). `INSTANCE` (1..32) keeps the stage folders of
gates run side by side apart. `rec_compare.py` compares a build's sync log with a recording.

## What they need

- **Windows with Git Bash.** The scripts use `cygpath` and `attrib`; they are not yet run on macOS or Linux.
- **The build's environment**: `EE_SDL3` and `EE_OPEN_DATA` (defaults: this checkout's `build/xbuild/...` and
  `build/open_data`), and the open data trees `tree-ee-binary` and `tree-binary` (`tools/open_data.py`).
- **`EE_GATES_RECORDINGS`**: the folder of the retail recordings. They are not in the repository (they come from retail
  games). The folder holds:
  - `saves/NAME.ees`, `NAME.human`, `NAME.rng`: a retail match's save, its recorded inputs and its random state per
    tick;
  - `NAME.retail.evidence`: a line naming a retail run's evidence folder (`f0.retail.evidence` is the AoC reference).
- Optional: `EE_GATES_OUT` (default `build/gates`) for what the gates write; `EE_GATES_MAIN` for the checkout whose data
  trees are used, when ROOT is a worktree without them.

## Rules

- **No game may be open.** The game holds a single-copy lock: a gate cannot start while it runs, and a player's game
  will not open while a gate runs.
- A gate passes only on its PASS line (or, for replays, an identical comparison). The exit code alone is not proof.
