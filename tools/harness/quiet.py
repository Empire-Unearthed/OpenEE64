"""TEST ONLY: `--quiet` for a game session: nothing of it is seen or heard on the desktop in use.

- The game is started on its own desktop of the window station (exe_boot.c --desktop EE-harness-<stage>): its window
  is created there, so it is not shown, takes no input focus and cannot hold the pointer, and several sessions
  (--instance K) run side by side while the machine is used. The UI fixture drives the game through the bridge, not
  through the pointer, and the frames the exercises check are read back from the renderer, so both work unchanged;
  the harness's end-of-run screenshot of the screen is not taken.
- The game's own settings are pinned to silence in the stage's config.ini: `Sound Volume = 0`, `Music Volume = 0`
  (the mixer still opens its device and runs).

The image is not patched and no game state is written.
"""

PINS = ['Sound Volume=0', 'Music Volume=0']


def add_session_arguments(ap):
    ap.add_argument('--quiet', action='store_true',
                    help='TEST ONLY: the game runs on its own desktop (no window shown, no focus taken) with the sound '
                         'and music volumes pinned to 0 (tools/harness/quiet.py)')


def prepare_session(ctx):
    if not getattr(ctx['args'], 'quiet', False):
        return None
    desktop = 'EE-harness-' + ctx['name']
    return dict(desktop=desktop, harness_extra=['--desktop', desktop], config=PINS,
                interventions=[dict(kind='quiet', test_only=True, desktop=desktop, config=PINS)])
