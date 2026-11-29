"""TEST ONLY: `--lockstep` for a game session (timing only; no game state is written and no input changes).

The game's server sends communication ticks on a wall-clock thread, so an input the simulation posts from inside a
physics tick (EEMReplantFarms when any player's granary completes) rides whichever CT that thread happens to be at:
two runs of the same game under the same pins part there. ee's harness closes this with its scripted-human driver
(EE_HUMAN_LOCKSTEP=1: a thread inside the game holds the server's CT lock until physics has executed every PT already
sent). Here the same gate is kept by the harness debugger from outside (exe_boot.c --lockstep): the send thread is
held at the entry of NESynchronousServer::SendCommunicationsTick while physics is behind and released at the end of
the physics tick that catches up. Use it for every run that is compared with another (differential/cross.py).

The image is not patched; the harness logs `TEST lockstep ...`.
"""
import pathlib

SEND_SYMBOL = '?SendCommunicationsTick@NESynchronousServer@@AEAAX_N0@Z'
TICK_SYMBOL = '?Tick@EEPhysics@@UEAAXXZ'
PHYSICS_SYMBOL = '?gPhysics@@3PEAVEEPhysics@@EA'


def add_session_arguments(ap):
    ap.add_argument('--lockstep', action='store_true',
                    help='TEST ONLY: the harness debugger lets the server send a communication tick only when physics '
                         'has executed every PT already sent (tools/harness/lockstep.py)')


def prepare_session(ctx):
    if not getattr(ctx['args'], 'lockstep', False):
        return None
    import layout
    from fulllink_locator import LinkMap, after_rmw
    lm = LinkMap(ctx['map'])
    lay = layout.Layout(pathlib.Path(ctx['map']).resolve().parent.parent)
    send = lm.rva(SEND_SYMBOL)
    end = after_rmw(lm, pathlib.Path(ctx['stage']) / ctx.get('program', 'EE-AOC.exe'), TICK_SYMBOL, 0,
                    lay.field('EEPhysics', 'mNumTicksDone'))
    args = [send, end, lm.rva(PHYSICS_SYMBOL), lay.field('EEPhysics', 'mNumTicksDone'), lay.field('EEPhysics', 'mGameOver'),
            lay.field('NESynchronousServer', 'mCurrentPhysicsTick')]
    return dict(send_rva='%x' % send, end_rva='%x' % end, harness_extra=['--lockstep'] + ['%x' % v for v in args],
                interventions=[dict(kind='lockstep', test_only=True, timing_only=True, symbols=[SEND_SYMBOL, TICK_SYMBOL],
                                    detail='harness guards at SendCommunicationsTick (rva %x) and at the end of each '
                                           'physics tick (rva %x): a CT is sent only when physics has executed every '
                                           'PT already sent' % (send, end))])


def finish_session(ctx, lines):
    if not getattr(ctx['args'], 'lockstep', False):
        return None
    return dict(log=[l for l in lines if l.startswith('TEST lockstep')][-4:])
