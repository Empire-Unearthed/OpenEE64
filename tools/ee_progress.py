"""Progress of a long data step, for the installer's window (installer/setup_core.py): lines it reads instead of
showing, printed only when EE_PROGRESS=1 (a build or a person running a tool sees none of them).

  @stage<TAB>text                                          a phase whose amount is not known before it ends
  @files<TAB>label<TAB>done<TAB>total<TAB>bytes done<TAB>bytes total<TAB>name   one item of a counted phase
"""
import os
import time

ON = os.environ.get("EE_PROGRESS") == "1"
_last = 0.0


def stage(text):
    if ON:
        print("@stage\t" + text, flush=True)


def files(label, done, total, done_bytes=0, total_bytes=0, name=""):
    """an item of a counted phase done (at most twenty lines a second, and always the last)"""
    global _last
    if not ON:
        return
    now = time.monotonic()
    if done < total and now - _last < 0.05:
        return
    _last = now
    print(f"@files\t{label}\t{done}\t{total}\t{done_bytes}\t{total_bytes}\t{name}", flush=True)
