"""The APK's setup: the installer (installer/setup_core.py) run on the phone, as the desktop installers run it.

The launcher (android/java/.../LauncherActivity.java) runs this in its own process through libeesetup.so
(android/native/eesetup.c, an embedded Python), once the player's Empire Earth setup program (the Empire Earth
Community's EE_Setup.exe) is in the app's files folder:

    android_setup.py KIT SETUP_EXE DATA_ROOT STATUS_FILE

KIT is the installer's kit for Android (installer/make_kit.py --platform android, unpacked from the APK beside the
installer's own scripts); DATA_ROOT is the game's data root. Both games are taken from the one setup program, as
the desktop installer takes them. STATUS_FILE is rewritten as the setup goes (JSON: the step, its number, the
steps, the latest line, the progress inside the step) and ends with "result": "ok" or the reason it failed.
"""
import json
import os
import pathlib
import shutil
import sys
import time
import traceback


def main(argv):
    kit, setup, root, status_path = (pathlib.Path(p) for p in argv[1:5])
    installer = kit.parent / "installer"
    sys.path[:0] = [str(installer), str(kit / "source" / "tools")]
    import setup_core

    # (the system log: the tools' own output is redirected into on_line while they run, so not to sys.stdout)
    log = sys.__stdout__
    state = {"step": "", "done": 0, "total": 1, "line": "", "detail": "", "result": None}
    last = [0.0]

    def write(force=False):
        now = time.monotonic()
        if not force and now - last[0] < 0.25:   # (the launcher reads it a few times a second)
            return
        last[0] = now
        tmp = status_path.with_suffix(".tmp")
        tmp.write_text(json.dumps(state), encoding="utf-8")
        os.replace(tmp, status_path)

    def on_step(title, done, total):
        state.update(step=title, done=done, total=total, detail="")
        print(f"[{done}/{total}] {title}", flush=True, file=log)
        write(True)

    def on_line(line):
        state["line"] = line
        print("    " + line, flush=True, file=log)
        write()

    def on_stage(text):
        state["detail"] = text
        write()

    def on_files(label, done, total, *rest):
        bytes_done, bytes_total = (rest + (0, 0))[:2]
        share = f" ({100 * bytes_done // bytes_total}%)" if bytes_total else ""
        state["detail"] = f"{label} {done} of {total}{share}"
        write()

    progress = setup_core.Progress(on_step, on_line, on_stage, on_files)
    try:
        root.mkdir(parents=True, exist_ok=True)
        # (the kit's game folder is empty on Android, the program being the APK's libmain.so, and a zip keeps no
        # empty folder)
        (kit / "game").mkdir(exist_ok=True)
        setup_core.install(setup, setup, root, kit=kit, progress=progress, shortcuts=False)
        # (the games unpacked from the setup program: the desktop keeps them for an update; a phone needs the room)
        shutil.rmtree(root / setup_core.SETUP_ORIGINALS, ignore_errors=True)
        state["result"] = "ok"
    except BaseException as e:   # (SystemExit too: a tool that stops says why)
        traceback.print_exc(file=sys.__stderr__)
        state["result"] = str(e) or type(e).__name__
    write(True)
    code = 0 if state["result"] == "ok" else 1
    # the process ends here, the interpreter with it: an interpreter's shutdown (the tools' threads, their loaded
    # libraries) can stall or fail, and nothing of Python is to stay alive (the launcher reads the status file)
    sys.stdout.flush()
    sys.stderr.flush()
    os._exit(code)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
