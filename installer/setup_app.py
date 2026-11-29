"""OpenEE64's installer window: the player points at their Empire Earth and Art of Conquest installs, and
installer/setup_core.py does the rest.

  python installer/setup_app.py [--kit DIR]

Art: installer/art/side.png (the picture down the left side, 260 x 560) is used when it is there; without it the
side is drawn.
"""
import pathlib
import queue
import sys
import threading
import time
import tkinter as tk
import traceback
from tkinter import filedialog, ttk

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import setup_core  # noqa: E402

WIDTH, HEIGHT = 820, 560
SIDE = 260
COLORS = dict(
    bg="#14161b", panel="#1c1f26", field="#252932", line="#2f3440", text="#e9e6df", dim="#9a9890",
    gold="#d4a64a", gold_dark="#a77f2f", good="#6fbf73", bad="#e0735f", side_top="#3a2a14", side_bottom="#0e0f12")


def size_text(n):
    """bytes as Explorer writes them: 512 KB, 37.5 MB, 1.2 GB"""
    for unit, size in (("GB", 1 << 30), ("MB", 1 << 20), ("KB", 1 << 10)):
        if n >= size:
            value = n / size
            return f"{value:.1f} {unit}" if value < 100 else f"{value:.0f} {unit}"
    return f"{n:.0f} bytes"


def time_text(seconds):
    seconds = max(1, int(seconds + 0.5))
    if seconds < 60:
        return f"About {seconds} second{'s' if seconds != 1 else ''}"
    minutes = (seconds + 30) // 60
    return f"About {minutes} minute{'s' if minutes != 1 else ''}"


def resource(*parts):
    base = pathlib.Path(getattr(sys, "_MEIPASS", pathlib.Path(__file__).resolve().parent))
    return base.joinpath(*parts)


class Installer(tk.Tk):
    def __init__(self, kit=None):
        super().__init__()
        self.kit = setup_core.kit_dir(kit)
        try:
            self.info = setup_core.kit_info(self.kit)
        except OSError:
            self.info = dict(platform=setup_core.this_platform(), version="")
        self.title("OpenEE64 Setup")
        self.geometry(f"{WIDTH}x{HEIGHT}")
        self.resizable(False, False)
        self.configure(bg=COLORS["bg"])
        self.events = queue.Queue()
        self.program = None
        self._style()
        self._side()
        self.body = tk.Frame(self, bg=COLORS["bg"])
        self.body.place(x=SIDE, y=0, width=WIDTH - SIDE, height=HEIGHT)
        classic, aoc = setup_core.find_installs()
        self.classic = tk.StringVar(value=str(classic) if classic else "")
        self.aoc = tk.StringVar(value=str(aoc) if aoc else "")
        self.dest = tk.StringVar(value=str(setup_core.default_dest(self.info["platform"])))
        self.shortcuts = tk.BooleanVar(value=self.info["platform"] != "macos")
        self.welcome()

    # ---- look

    def _style(self):
        s = ttk.Style(self)
        s.theme_use("clam")
        s.configure("Gold.Horizontal.TProgressbar", troughcolor=COLORS["field"], background=COLORS["gold"],
                    bordercolor=COLORS["line"], lightcolor=COLORS["gold"], darkcolor=COLORS["gold_dark"])
        self.font = ("Segoe UI", 10) if sys.platform == "win32" else ("Helvetica", 12)
        self.font_small = (self.font[0], self.font[1] - 1)
        self.font_title = (self.font[0], self.font[1] + 10, "bold")
        self.font_head = (self.font[0], self.font[1] + 3, "bold")

    def _side(self):
        c = tk.Canvas(self, width=SIDE, height=HEIGHT, highlightthickness=0, bg=COLORS["side_bottom"])
        c.place(x=0, y=0)
        art = resource("art", "side.png")
        if art.is_file():
            self._art = tk.PhotoImage(file=str(art))
            c.create_image(0, 0, image=self._art, anchor="nw")
            return
        top, bottom = COLORS["side_top"], COLORS["side_bottom"]
        a = [int(top[i:i + 2], 16) for i in (1, 3, 5)]
        b = [int(bottom[i:i + 2], 16) for i in (1, 3, 5)]
        for y in range(HEIGHT):
            t = y / HEIGHT
            col = "#%02x%02x%02x" % tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))
            c.create_line(0, y, SIDE, y, fill=col)
        c.create_text(SIDE // 2, 120, text="OpenEE64", fill=COLORS["gold"], font=(self.font[0], 26, "bold"))
        c.create_text(SIDE // 2, 160, text="Empire Earth, 64-bit", fill=COLORS["text"], font=self.font)
        c.create_line(40, 190, SIDE - 40, 190, fill=COLORS["gold_dark"])
        version = self.info.get("version") or ""
        if version:
            c.create_text(SIDE // 2, HEIGHT - 30, text=f"version {version}", fill=COLORS["dim"], font=self.font_small)

    def clear(self):
        for w in self.body.winfo_children():
            w.destroy()

    def label(self, parent, text, kind="text", **kw):
        font = dict(text=self.font, title=self.font_title, head=self.font_head, small=self.font_small)[kind]
        fg = COLORS["dim"] if kind == "small" else (COLORS["gold"] if kind == "title" else COLORS["text"])
        return tk.Label(parent, text=text, font=font, fg=kw.pop("fg", fg), bg=kw.pop("bg", COLORS["bg"]),
                        justify="left", anchor="w", **kw)

    def button(self, parent, text, command, primary=False, state="normal"):
        bg = COLORS["gold"] if primary else COLORS["field"]
        fg = COLORS["bg"] if primary else COLORS["text"]
        b = tk.Button(parent, text=text, command=command, font=(self.font[0], self.font[1], "bold" if primary else ""),
                      bg=bg, fg=fg, activebackground=COLORS["gold_dark"] if primary else COLORS["line"],
                      activeforeground=fg, relief="flat", bd=0, padx=18, pady=7, cursor="hand2", state=state,
                      disabledforeground=COLORS["dim"])
        return b

    def footer(self, *buttons):
        bar = tk.Frame(self.body, bg=COLORS["bg"])
        bar.place(x=30, y=HEIGHT - 70, width=WIDTH - SIDE - 60, height=44)
        for b in reversed(buttons):
            b.pack(in_=bar, side="right", padx=(10, 0))
            b.lift(bar)   # (made before the bar: without this the bar covers them)
        return bar

    # ---- pages

    def welcome(self):
        self.clear()
        self.label(self.body, "Welcome", "title").place(x=30, y=40)
        self.label(self.body, (
            "OpenEE64 is Empire Earth rebuilt as a modern 64-bit game for Windows, macOS and Linux.\n\n"
            "It plays with your own copy of the game. Setup reads your Empire Earth and Art of Conquest "
            "folders (or their setup program), builds the game's data from them, and installs:\n\n"
            "   •  the game, with its intro movies\n"
            "   •  Art of Conquest as a mod (turn it on in the game's Mods page)\n"
            "   •  NeoEE, for online play\n\n"
            "Your original game folders and setup programs are only read, never changed."),
            wraplength=WIDTH - SIDE - 60).place(x=30, y=100)
        self.footer(self.button(self.body, "Next", self.locate, primary=True),
                    self.button(self.body, "Cancel", self.destroy))

    def folder_row(self, y, title, hint, var, check, setups=False, on_setup=None):
        """a place the player chooses: a folder, or (setups) a folder or a setup program, on_setup(its path) told of
        a setup program chosen"""
        self.label(self.body, title, "head").place(x=30, y=y)
        self.label(self.body, hint, "small").place(x=30, y=y + 26)
        entry = tk.Entry(self.body, textvariable=var, font=self.font, bg=COLORS["field"], fg=COLORS["text"],
                         insertbackground=COLORS["text"], relief="flat", highlightthickness=1,
                         highlightbackground=COLORS["line"], highlightcolor=COLORS["gold"])
        entry.place(x=30, y=y + 52, width=WIDTH - SIDE - 200, height=30)
        mark = tk.Label(self.body, font=(self.font[0], self.font[1] + 2, "bold"), bg=COLORS["bg"])
        mark.place(x=WIDTH - SIDE - 164, y=y + 54)

        def start_in():
            given = pathlib.Path(var.get().strip()) if var.get().strip() else None
            return str(given.parent if given and given.is_file() else given or pathlib.Path.home())

        def browse_folder():
            chosen = filedialog.askdirectory(parent=self, initialdir=start_in(), title=title)
            if chosen:
                var.set(chosen)

        def browse_setup():
            chosen = filedialog.askopenfilename(parent=self, initialdir=start_in(), title=title,
                                                filetypes=[("Setup programs", "*.exe"), ("All files", "*")])
            if chosen:
                var.set(chosen)
                if on_setup:
                    on_setup(chosen)

        browse_button = self.button(self.body, "Browse…", browse_folder)
        if setups:
            menu = tk.Menu(self, tearoff=0)
            menu.add_command(label="Its folder…", command=browse_folder)
            menu.add_command(label="Its setup program…", command=browse_setup)
            browse_button.configure(command=lambda: menu.tk_popup(browse_button.winfo_rootx(),
                                                                  browse_button.winfo_rooty() +
                                                                  browse_button.winfo_height()))
        browse_button.place(x=WIDTH - SIDE - 140, y=y + 50, width=110)

        def update(*_):
            if not mark.winfo_exists():   # (the page is gone: this row's watch goes with it)
                var.trace_remove("write", watch)
                return
            ok = check(var.get())
            mark.configure(text="✓" if ok else ("✗" if var.get().strip() else ""),
                           fg=COLORS["good"] if ok else COLORS["bad"])
            self.validate()
        watch = var.trace_add("write", update)
        self.after(0, update)

    def locate(self):
        self.clear()
        self.label(self.body, "Your games", "title").place(x=30, y=30)
        self.checks = {}
        def setup_chosen(path):   # (a setup program that holds both games stands for both)
            if not self.aoc.get().strip() and setup_core.is_aoc(path):
                self.aoc.set(path)

        self.folder_row(80, "Empire Earth (Classic)",
                        "The folder with Empire Earth.exe and its Data folder, or its setup program.",
                        self.classic, setup_core.is_classic, setups=True, on_setup=setup_chosen)
        self.folder_row(180, "Empire Earth: The Art of Conquest",
                        "The folder with EE-AOC.exe, or its setup program. Leave empty to install without it.",
                        self.aoc, lambda v: not v.strip() or setup_core.is_aoc(v), setups=True)
        self.folder_row(280, "Install OpenEE64 in", "Any folder you like; it is made when it does not exist.",
                        self.dest, lambda v: bool(v.strip()))
        if self.info["platform"] != "macos":
            tk.Checkbutton(self.body, text="  Add Start menu and desktop shortcuts" if self.info["platform"] ==
                           "windows" else "  Add to the applications menu", variable=self.shortcuts,
                           font=self.font, bg=COLORS["bg"], fg=COLORS["text"], selectcolor=COLORS["field"],
                           activebackground=COLORS["bg"], activeforeground=COLORS["text"],
                           highlightthickness=0, bd=0).place(x=26, y=384)
        self.problem = self.label(self.body, "", "small", fg=COLORS["bad"], wraplength=WIDTH - SIDE - 60)
        self.problem.place(x=30, y=420)
        self.install_button = self.button(self.body, "Install", self.start, primary=True)
        self.footer(self.install_button, self.button(self.body, "Back", self.welcome))
        self.validate()

    def validate(self):
        if not hasattr(self, "install_button") or not self.install_button.winfo_exists():
            return
        problems = setup_core.check_inputs(self.classic.get().strip() or None, self.aoc.get().strip() or None,
                                           self.dest.get().strip() or None)
        self.problem.configure(text=problems[0] if problems and self.classic.get().strip() else "")
        self.install_button.configure(state="disabled" if problems else "normal")

    def start(self):
        self.clear()
        self.label(self.body, "Installing", "title").place(x=30, y=30)
        self.step = self.label(self.body, "Starting…", "head")
        self.step.place(x=30, y=86)
        self.step_count = self.label(self.body, "", "small")
        self.step_count.place(x=30, y=112)
        self.bar = ttk.Progressbar(self.body, style="Gold.Horizontal.TProgressbar", maximum=1000)
        self.bar.place(x=30, y=140, width=WIDTH - SIDE - 60, height=14)
        self.amount = self.label(self.body, "", "text")
        self.amount.place(x=30, y=164)
        self.speed = self.label(self.body, "", "small")
        self.speed.place(x=30, y=188)
        self.item = self.label(self.body, "", "small", width=62)
        self.item.place(x=30, y=208)
        frame = tk.Frame(self.body, bg=COLORS["panel"], highlightthickness=1, highlightbackground=COLORS["line"])
        frame.place(x=30, y=240, width=WIDTH - SIDE - 60, height=HEIGHT - 330)
        self.log = tk.Text(frame, font=(("Consolas" if sys.platform == "win32" else "Menlo"), 9),
                           bg=COLORS["panel"], fg=COLORS["dim"], relief="flat", wrap="word", state="disabled",
                           padx=8, pady=6)
        self.log.pack(fill="both", expand=True)
        self.footer()
        self.phase = None          # (label, its start time, its first byte and item counts) of a counted phase
        self.marquee = False
        args = (self.classic.get().strip(), self.aoc.get().strip() or None, self.dest.get().strip())
        threading.Thread(target=self.work, args=args, daemon=True).start()
        self.after(100, self.poll)

    def work(self, classic, aoc, dest):
        progress = setup_core.Progress(
            on_step=lambda t, d, n: self.events.put(("step", t, d, n)),
            on_line=lambda line: self.events.put(("line", line)),
            on_stage=lambda text: self.events.put(("stage", text)),
            on_files=lambda *item: self.events.put(("files",) + item))
        try:
            program = setup_core.install(classic, aoc, dest, kit=self.kit, progress=progress,
                                         shortcuts=self.shortcuts.get())
            self.events.put(("done", program))
        except Exception as e:
            detail = str(e) if isinstance(e, RuntimeError) else traceback.format_exc()
            self.events.put(("failed", detail))

    # ---- the progress, as Explorer shows a copy: items and sizes of the whole, speed, time left, the item

    def set_marquee(self, on):
        if on and not self.marquee:
            self.bar.configure(mode="indeterminate")
            self.bar.start(12)
        elif not on and self.marquee:
            self.bar.stop()
            self.bar.configure(mode="determinate")
        self.marquee = on

    def show_stage(self, text):
        """a phase whose amount is not known before it ends: what it is, and the bar sweeping"""
        self.phase = None
        self.set_marquee(True)
        self.amount.configure(text=text + "…")
        self.speed.configure(text="")
        self.item.configure(text="")

    def show_files(self, label, done, total, done_bytes, total_bytes, name):
        now = time.monotonic()
        if self.phase is None or self.phase[0] != (label, total, total_bytes) or done < self.phase[3]:
            self.phase = [(label, total, total_bytes), now, done_bytes, done]
        self.set_marquee(False)
        share = done_bytes / total_bytes if total_bytes else done / total if total else 1
        self.bar["value"] = 1000 * share
        if label == "movie":   # (a movie's amounts are frames: setup_core.convert_movies)
            return self.show_movie(done, total, done_bytes, total_bytes, name, now)
        verb = {"files": "copied", "copied": "copied", "moved": "moved", "compared": "compared"}.get(label, label)
        text = f"{done:,} of {total:,} files {verb}"
        if total_bytes:
            text += f"  ·  {size_text(done_bytes)} of {size_text(total_bytes)}"
        self.amount.configure(text=text)
        _, began, first_bytes, first_done = self.phase
        spent = now - began
        speed = ""
        if spent >= 1.0 and done < total:
            if total_bytes and done_bytes > first_bytes:
                rate = (done_bytes - first_bytes) / spent
                left = (total_bytes - done_bytes) / rate
                speed = f"{size_text(rate)}/s  ·  {time_text(left)} remaining"
            elif done > first_done:
                rate = (done - first_done) / spent
                left = (total - done) / rate
                speed = f"{rate:,.0f} files/s  ·  {time_text(left)} remaining"
        self.speed.configure(text=speed)
        self.item.configure(text=name.replace("\\", "/")[-70:] if done < total else "")

    def show_movie(self, movie, movies, frames, total_frames, name, now):
        self.amount.configure(text=f"Movie {movie} of {movies}  ·  frame {frames:,} of {total_frames:,}")
        _, began, first_frames, _ = self.phase
        spent = now - began
        speed = ""
        if spent >= 1.0 and frames > first_frames and frames < total_frames:
            rate = (frames - first_frames) / spent
            speed = f"{rate:,.0f} frames/s  ·  {time_text((total_frames - frames) / rate)} remaining"
        self.speed.configure(text=speed)
        self.item.configure(text=name if frames < total_frames else "")

    def poll(self):
        files = None
        try:
            while True:
                event = self.events.get_nowait()
                if event[0] == "step":
                    _, title, done, total = event
                    self.step.configure(text=title)
                    self.step_count.configure(text=f"Step {min(done + 1, total)} of {total}" if done < total else "")
                    if done >= total:
                        self.set_marquee(False)
                        self.bar["value"] = 1000
                elif event[0] == "stage":
                    files = None
                    self.show_stage(event[1])
                elif event[0] == "files":
                    files = event[1:]
                elif event[0] == "line":
                    self.log.configure(state="normal")
                    self.log.insert("end", event[1] + "\n")
                    self.log.see("end")
                    self.log.configure(state="disabled")
                elif event[0] == "done":
                    self.set_marquee(False)
                    self.program = event[1]
                    return self.finished()
                elif event[0] == "failed":
                    self.set_marquee(False)
                    return self.failed(event[1])
        except queue.Empty:
            pass
        if files is not None:   # (only the latest of a burst is drawn)
            self.show_files(*files)
        self.after(100, self.poll)

    def finished(self):
        self.clear()
        self.label(self.body, "Ready to play", "title").place(x=30, y=40)
        self.label(self.body, (
            f"OpenEE64 is installed in\n{self.dest.get()}\n\n"
            "To play the expansion, open Mods in the game's menu and turn on Art of Conquest. "
            "To play online, turn on NeoEE."), wraplength=WIDTH - SIDE - 60).place(x=30, y=100)
        self.footer(self.button(self.body, "Play", self.play, primary=True),
                    self.button(self.body, "Close", self.destroy))

    def failed(self, detail):
        self.step.configure(text="Setup could not finish", fg=COLORS["bad"])
        self.log.configure(state="normal")
        self.log.insert("end", "\n" + detail + "\n")
        self.log.see("end")
        self.log.configure(state="disabled")
        self.footer(self.button(self.body, "Back", self.locate, primary=True),
                    self.button(self.body, "Close", self.destroy))

    def play(self):
        if self.program:
            setup_core.launch(self.program)
        self.destroy()


def main():
    # (no window: setup_core's options, for a scripted install and for testing the packed installer; its lines go
    # to OpenEE64-Setup.log in the temporary folder when the program has no console)
    if any(arg in sys.argv for arg in ("--classic", "--aoc", "--dest")):
        sys.exit(setup_core.main())
    kit = None
    if "--kit" in sys.argv:
        kit = sys.argv[sys.argv.index("--kit") + 1]
    Installer(kit).mainloop()


if __name__ == "__main__":
    main()
