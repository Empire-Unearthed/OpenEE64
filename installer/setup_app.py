"""OpenEE64's installer window: the player points at their Empire Earth and Art of Conquest installs, and
installer/setup_core.py does the rest.

  python installer/setup_app.py [--kit DIR]

Art: installer/art/side.png (the picture down the left side, 260 x 560) is used when it is there; without it the
side is drawn.

The window speaks the system's language (tools/languages.py) when it is one the game was translated to, else
English; the globe at the bottom of the side chooses another (installer/setup_text.py has the words). From a setup
program, which holds every language, the game is installed in that language; from a game folder, in the folder's.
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
import languages  # noqa: E402  (tools/: setup_core puts it on the path)
import setup_text  # noqa: E402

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


def time_text(ui, seconds):
    """the time left, in the language ui"""
    seconds = max(1, int(seconds + 0.5))
    if seconds < 60:
        return setup_text.text(ui, "seconds_left", n=seconds)
    return setup_text.text(ui, "minutes_left", n=(seconds + 30) // 60)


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
        self.ui = languages.system_language()   # (the window's language, and a setup program's install's)
        self.page = None                          # (the page shown: drawn again in another language)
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
        self.title(self.t("window_title"))
        self.welcome()

    def t(self, key, **values):
        return setup_text.text(self.ui.tag, key, **values)

    def set_language(self, lang):
        """the window in another language: its side and the page it shows drawn again"""
        self.ui = lang
        self.title(self.t("window_title"))
        self.side.destroy()
        self._side()
        if self.page is not None:
            self.page()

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
        self.side = c
        art = resource("art", "side.png")
        if art.is_file():
            self._art = tk.PhotoImage(file=str(art))
            c.create_image(0, 0, image=self._art, anchor="nw")
            self._language_button(c)
            return
        top, bottom = COLORS["side_top"], COLORS["side_bottom"]
        a = [int(top[i:i + 2], 16) for i in (1, 3, 5)]
        b = [int(bottom[i:i + 2], 16) for i in (1, 3, 5)]
        for y in range(HEIGHT):
            t = y / HEIGHT
            col = "#%02x%02x%02x" % tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))
            c.create_line(0, y, SIDE, y, fill=col)
        c.create_text(SIDE // 2, 120, text="OpenEE64", fill=COLORS["gold"], font=(self.font[0], 26, "bold"))
        c.create_text(SIDE // 2, 160, text=self.t("side_subtitle"), fill=COLORS["text"], font=self.font)
        c.create_line(40, 190, SIDE - 40, 190, fill=COLORS["gold_dark"])
        version = self.info.get("version") or ""
        if version:
            c.create_text(SIDE // 2, HEIGHT - 70, text=self.t("version", version=version), fill=COLORS["dim"],
                          font=self.font_small)
        self._language_button(c)

    def _language_button(self, c):
        """the globe and the window's language at the side's bottom: a click lists the languages, each in itself"""
        x, y, r = 30, HEIGHT - 32, 9
        tag = "language"
        c.create_oval(x - r, y - r, x + r, y + r, outline=COLORS["gold"], width=1.5, tags=tag)
        c.create_oval(x - r * 0.45, y - r, x + r * 0.45, y + r, outline=COLORS["gold"], width=1, tags=tag)
        c.create_line(x - r, y, x + r, y, fill=COLORS["gold"], tags=tag)
        c.create_line(x - r * 0.85, y - r * 0.5, x + r * 0.85, y - r * 0.5, fill=COLORS["gold"], tags=tag)
        c.create_line(x - r * 0.85, y + r * 0.5, x + r * 0.85, y + r * 0.5, fill=COLORS["gold"], tags=tag)
        c.create_text(x + r + 10, y, text=self.ui.name, anchor="w", fill=COLORS["text"], font=self.font, tags=tag)
        # (a clear rectangle under them all, so that the whole of it takes the click)
        c.tag_lower(c.create_rectangle(x - r - 6, y - r - 6, SIDE - 16, y + r + 6, outline="", fill="", tags=tag))
        menu = tk.Menu(self, tearoff=0)
        choice = tk.StringVar(value=self.ui.tag)
        for lang in languages.LANGUAGES:
            menu.add_radiobutton(label=lang.name, value=lang.tag, variable=choice,
                                 command=lambda lang=lang: self.set_language(lang))
        self._language_menu = (menu, choice)   # (kept: Tk's variable goes with its last reference)
        c.tag_bind(tag, "<Button-1>", lambda e: menu.tk_popup(e.x_root, e.y_root))
        c.tag_bind(tag, "<Enter>", lambda e: c.configure(cursor="hand2"))
        c.tag_bind(tag, "<Leave>", lambda e: c.configure(cursor=""))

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
        self.page = self.welcome
        self.label(self.body, self.t("welcome_title"), "title").place(x=30, y=40)
        self.label(self.body, self.t("welcome_body"), wraplength=WIDTH - SIDE - 60).place(x=30, y=100)
        self.footer(self.button(self.body, self.t("next"), self.locate, primary=True),
                    self.button(self.body, self.t("cancel"), self.destroy))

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
                                                filetypes=[(self.t("setup_programs"), "*.exe"),
                                                           (self.t("all_files"), "*")])
            if chosen:
                var.set(chosen)
                if on_setup:
                    on_setup(chosen)

        browse_button = self.button(self.body, self.t("browse"), browse_folder)
        if setups:
            menu = tk.Menu(self, tearoff=0)
            menu.add_command(label=self.t("its_folder"), command=browse_folder)
            menu.add_command(label=self.t("its_setup"), command=browse_setup)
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
        self.page = self.locate
        self.label(self.body, self.t("games_title"), "title").place(x=30, y=30)
        self.checks = {}
        def setup_chosen(path):   # (a setup program that holds both games stands for both)
            if not self.aoc.get().strip() and setup_core.is_aoc(path):
                self.aoc.set(path)

        self.folder_row(80, self.t("classic_title"), self.t("classic_hint"),
                        self.classic, setup_core.is_classic, setups=True, on_setup=setup_chosen)
        self.folder_row(180, self.t("aoc_title"), self.t("aoc_hint"),
                        self.aoc, lambda v: not v.strip() or setup_core.is_aoc(v), setups=True)
        self.folder_row(280, self.t("dest_title"), self.t("dest_hint"),
                        self.dest, lambda v: bool(v.strip()))
        if self.info["platform"] != "macos":
            tk.Checkbutton(self.body, text="  " + self.t("shortcuts_windows" if self.info["platform"] == "windows"
                                                          else "shortcuts_linux"), variable=self.shortcuts,
                           font=self.font, bg=COLORS["bg"], fg=COLORS["text"], selectcolor=COLORS["field"],
                           activebackground=COLORS["bg"], activeforeground=COLORS["text"],
                           highlightthickness=0, bd=0).place(x=26, y=384)
        self.language_line = self.label(self.body, "", "small", wraplength=WIDTH - SIDE - 60)
        self.language_line.place(x=30, y=414)
        self.problem = self.label(self.body, "", "small", fg=COLORS["bad"], wraplength=WIDTH - SIDE - 60)
        self.problem.place(x=30, y=446)
        self.install_button = self.button(self.body, self.t("install"), self.start, primary=True)
        self.footer(self.install_button, self.button(self.body, self.t("back"), self.welcome))
        self.validate()

    def validate(self):
        if not hasattr(self, "install_button") or not self.install_button.winfo_exists():
            return
        classic = self.classic.get().strip() or None
        problems = setup_core.check_inputs(classic, self.aoc.get().strip() or None,
                                           self.dest.get().strip() or None, self.ui.tag)
        self.problem.configure(text=problems[0] if problems and classic else "")
        self.install_button.configure(state="disabled" if problems else "normal")
        text = ""
        if classic and setup_core.is_classic(classic):
            lang, chosen = setup_core.install_language(classic, self.ui)
            text = self.t("language_setup" if chosen else "language_folder", name=lang.name)
        self.language_line.configure(text=text)

    def start(self):
        self.clear()
        self.page = None   # (the language stays as it is while it installs)
        self.side.tag_unbind("language", "<Button-1>")
        self.label(self.body, self.t("installing"), "title").place(x=30, y=30)
        self.step = self.label(self.body, self.t("starting"), "head")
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
                                         shortcuts=self.shortcuts.get(), language=self.ui, ui=self.ui.tag)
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
        text = self.t("files_done", done=f"{done:,}", total=f"{total:,}")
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
                speed = f"{self.t('per_second', rate=size_text(rate))}  ·  {time_text(self.ui.tag, left)}"
            elif done > first_done:
                rate = (done - first_done) / spent
                left = (total - done) / rate
                speed = f"{self.t('files_per_second', rate=f'{rate:,.0f}')}  ·  {time_text(self.ui.tag, left)}"
        self.speed.configure(text=speed)
        self.item.configure(text=name.replace("\\", "/")[-70:] if done < total else "")

    def show_movie(self, movie, movies, frames, total_frames, name, now):
        self.amount.configure(text=self.t("movie_progress", movie=movie, movies=movies, frames=f"{frames:,}",
                                          total=f"{total_frames:,}"))
        _, began, first_frames, _ = self.phase
        spent = now - began
        speed = ""
        if spent >= 1.0 and frames > first_frames and frames < total_frames:
            rate = (frames - first_frames) / spent
            speed = (f"{self.t('frames_per_second', rate=f'{rate:,.0f}')}  ·  "
                     f"{time_text(self.ui.tag, (total_frames - frames) / rate)}")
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
                    self.step_count.configure(text=self.t("step_of", n=min(done + 1, total), total=total)
                                              if done < total else "")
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
        self.label(self.body, self.t("ready_title"), "title").place(x=30, y=40)
        self.label(self.body, self.t("ready_body", dest=self.dest.get()),
                   wraplength=WIDTH - SIDE - 60).place(x=30, y=100)
        self.footer(self.button(self.body, self.t("play"), self.play, primary=True),
                    self.button(self.body, self.t("close"), self.destroy))

    def failed(self, detail):
        self.step.configure(text=self.t("failed"), fg=COLORS["bad"])
        self.log.configure(state="normal")
        self.log.insert("end", "\n" + detail + "\n")
        self.log.see("end")
        self.log.configure(state="disabled")
        self.side.destroy()   # (the language can be chosen again)
        self._side()
        self.footer(self.button(self.body, self.t("back"), self.locate, primary=True),
                    self.button(self.body, self.t("close"), self.destroy))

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
