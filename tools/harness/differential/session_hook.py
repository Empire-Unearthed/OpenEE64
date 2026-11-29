"""Differential harness (TEST ONLY): game_session.py plugin that runs the per-PT recorder next to a session.

Options (all opt-in; without --diff-stream nothing happens):
  --diff-stream PATH|auto   stream output (auto: <evidence>/diff.stream.gz); snapshots beside it (*.snap.jsonl.gz)
  --diff-snapshot-every N   full snapshot every N PT (default 100; 0 = none)
  --diff-full-at A,B        full snapshots at these PTs
  --diff-hash-every N       read and hash the units only every N PT (default 1: every PT; a long session)
  --diff-stop-after X       end the session after PT X (the recorder writes <stage>/stop.request)

The harness stops the game at the start of each PT (exe_boot --pt-sync) while differential/record.py reads it by
member name; the stream compares with the original's (recorded by the same record.py under ee's tools/boot session)
through differential/cross.py. ee's own sampler, C hasher and stream compare (sampler.py, ptsync.h, compare.py,
dump.py, layout.py, ai_layout.py in this folder) read the VC6 layout only and are not used for this fork's builds.
"""
import pathlib, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))


def add_session_arguments(ap):
    g = ap.add_argument_group('differential recorder (TEST ONLY)')
    g.add_argument('--diff-stream', help='per-PT stream path, or "auto" (<evidence>/diff.stream.gz)')
    g.add_argument('--diff-snapshot-every', type=int, default=100)
    g.add_argument('--diff-full-at', default='')
    g.add_argument('--diff-hash-every', type=int, default=1)
    g.add_argument('--diff-stop-after', type=int)


def _out(ctx):
    a = ctx['args']
    return (pathlib.Path(ctx['evidence']) / 'diff.stream.gz') if a.diff_stream == 'auto' else pathlib.Path(a.diff_stream).resolve()


def prepare_session(ctx):
    a = ctx['args']
    if not getattr(a, 'diff_stream', None):
        return None
    import record as R
    rva = R.resolve(ctx['map'], pathlib.Path(ctx['stage']) / ctx.get('program', 'EE-AOC.exe'))
    return dict(stream=str(_out(ctx)), pt_sync_rva='%x' % rva['pt_sync'], sync_name=ctx['name'],
                harness_extra=['--pt-sync', '%x' % rva['pt_sync'], ctx['name']],
                interventions=[dict(kind='pt-sync', test_only=True, read_only=True,
                                    detail='harness guard at the start of each physics tick (rva %x); the game waits '
                                           'while tools/harness/differential/record.py reads memory' % rva['pt_sync'])])


class _Run:
    def __init__(self, cmd, log):
        self.log = open(log, 'w', encoding='utf-8')
        self.cmd = cmd
        self.p = subprocess.Popen(cmd, stdout=self.log, stderr=subprocess.STDOUT, creationflags=0x08000000)

    def stop(self):
        try:
            self.p.wait(timeout=120)
        except subprocess.TimeoutExpired:
            self.p.kill(); self.p.wait()
        self.log.close()
        return dict(command=self.cmd, exit=self.p.returncode, log=self.log.name)


def recorder_command(ctx):
    a = ctx['args']
    cmd = [sys.executable, '-I', str(HERE / 'record.py'), '--stage', str(ctx['stage']), '--out', str(_out(ctx)),
           '--map', str(ctx['map']), '--sync-name', ctx['name'], '--snapshot-every', str(a.diff_snapshot_every),
           '--program', ctx.get('program', 'EE-AOC.exe')]
    if a.diff_full_at:
        cmd += ['--full-at', a.diff_full_at]
    if a.diff_hash_every > 1:
        cmd += ['--hash-every', str(a.diff_hash_every)]
    if a.diff_stop_after is not None:
        cmd += ['--stop-after', str(a.diff_stop_after)]
    return cmd


def start_session(ctx):
    if not getattr(ctx['args'], 'diff_stream', None):
        return None
    out = _out(ctx)
    out.parent.mkdir(parents=True, exist_ok=True)
    return _Run(recorder_command(ctx), str(out) + '.record.log')


def finish_session(ctx, lines):
    if not getattr(ctx['args'], 'diff_stream', None):
        return None
    return dict(pt_sync_lines=[l for l in lines if l.startswith('TEST pt sync')][-3:])
