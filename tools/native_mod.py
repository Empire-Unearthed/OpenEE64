#!/usr/bin/env python3
"""A mod's native module, one step for every platform: the Art of Conquest mod's (src/Art of Conquest/Mod) is built
with it by tools/build.py on Windows and by tools/xbuild.py on Linux and macOS.

What the step is, on each platform alike: the module's own units (every .cpp and .c of the mod folder, its mod.ini's
[Mod] Native naming the module); the texts of the game's marked functions in the source tree its build description
names (module.build's Overrides: tools/override_texts.py); its override table (tools/override_entry.py); the program it
is for (EEModProgram, read by src/Empire Earth/Mods/EEModNative.cpp); then the mod's other files copied beside the
module into <out>/mods/<its folder>.

What a platform gives it (a Platform): how a unit is compiled and its IR emitted (the compiler and its flags), the
program's exported names and its marked functions, whose decorated names the IR carries (Microsoft's on Windows,
Itanium's elsewhere), and how the module is linked against the program and checked. A fix to what the module is goes
here, once; a fix to how one platform compiles or links goes to that platform's Platform."""

import collections
import concurrent.futures
import hashlib
import json
import os
import pathlib
import re
import shutil
import sys

import ee
import override_entry
import override_texts

# A native module's units, by suffix: C++ and C (another language's unit is refused, not left out unbuilt), and what
# of a mod's folder is the module's source and so not copied into the built mod
NATIVE_UNIT_SUFFIXES = (".cpp", ".c")
NATIVE_OTHER_UNIT_SUFFIXES = (".cc", ".cxx", ".c++", ".cp", ".m", ".mm")
NATIVE_SOURCE_SUFFIXES = (*NATIVE_UNIT_SUFFIXES, ".h", ".hpp", ".hxx", ".hh", ".inl", ".obj", ".o", ".lib", ".pdb",
                          ".exp", ".build")
# A native module's build description, in its mod's folder (not copied into the built mod either): its line
# Overrides = <a folder>, relative to the mod's folder, names a source tree laid out as src/ whose texts of the game's
# marked functions the module compiles too (tools/override_texts.py: which ones follows from the marks); its lines
# Together = <functions, with commas> and Together.<a group's name> = ... each name a group of functions that come
# together or not at all (the readers and writers of one saved record, the functions of one storage: half of them
# would write what the other half cannot read). A function is its qualified name, or its decorated name where the
# qualified one names overloads (Microsoft's: on Linux and macOS the Itanium name of the same overload is taken,
# marked_name); its line Same = <functions, with commas> names callees one text for their callers and its line
# Required = <functions, with commas> the functions the module must carry: one not carried fails the build.
# How the module's own units are compiled (unit_options): its line Access = all compiles its C++ units with every
# member of the game's classes reachable, private and protected too (a module that reads the game's objects as they
# are); Include = <folders, with commas>, relative to the mod's folder, are searched for its units' headers after
# the mod's folder; CFlags = <flags> are given to its C units after the platform's own, in clang's spelling (a C
# unit is compiled as standard C with the platform's C compiler and the game's float model, none of the game's C++
# dialect); Libs.windows = <libraries, with commas> (link_libs) are the Windows libraries the module links besides
# the game's own list (winhttp, uxtheme ...; a module links no library by a #pragma: the link names every one)
NATIVE_DESCRIPTION = "module.build"


def mod_ini_value(path, key):
    """The value of key in a mod.ini's [Mod] section as the game reads it (EEModIniFile: the first [Mod] section, the
    first line of that key, either in any case, ; and # lines skipped, the value trimmed) -> None when it has none."""
    section = None
    seen_mod = False
    for line in pathlib.Path(path).read_text(encoding="latin-1").split("\n"):
        line = line.strip(" \t\r\n")
        if not line or line[0] in ";#":
            continue
        if line[0] == "[" and line[-1] == "]":
            section = line[1:-1].strip(" \t\r\n").lower()
            if section == "mod" and seen_mod:
                section = "mod (again)"   # (the game reads the first only)
            seen_mod = seen_mod or section == "mod"
            continue
        k, eq, v = line.partition("=")
        if eq and section == "mod" and k.strip(" \t\r\n").lower() == key.lower():
            return v.strip(" \t\r\n")
    return None


def native_units(folder):
    """The native module of the mod folder `folder` -> its mod.ini's [Mod] Native and its units (every .cpp and .c below
    the folder); exits when it has no Native or a unit of another language."""
    folder = pathlib.Path(folder)
    name = mod_ini_value(folder / "mod.ini", "Native") if (folder / "mod.ini").exists() else None
    if not name:
        sys.exit(f"{folder / 'mod.ini'}: no [Mod] Native = <name>")
    other = sorted(f for f in folder.rglob("*") if f.is_file() and f.suffix.lower() in NATIVE_OTHER_UNIT_SUFFIXES)
    if other:
        sys.exit(f"{folder}: a native module's units are {' and '.join(NATIVE_UNIT_SUFFIXES)} files; not built: "
                 + ", ".join(str(f.relative_to(folder)) for f in other))
    return name, sorted(f for f in folder.rglob("*") if f.is_file() and f.suffix.lower() in NATIVE_UNIT_SUFFIXES)


def native_description(folder):
    """The native module's build description (NATIVE_DESCRIPTION in the mod folder `folder`) -> {key: value}, empty
    when it has none (; and # lines skipped, keys in any case)."""
    path = pathlib.Path(folder) / NATIVE_DESCRIPTION
    out = {}
    if path.exists():
        for line in path.read_text(encoding="latin-1").split("\n"):
            line = line.strip(" \t\r\n")
            k, eq, v = line.partition("=")
            if line and line[0] not in ";#" and eq:
                out[k.strip().lower()] = v.strip()
    return out


def unit_options(folder):
    """How the native module of the mod folder `folder` compiles its own units, from its build description ->
    {"access": its C++ units reach every member, "include": its include folders (absolute), "cflags": its C units'
    own flags}; exits on an Access other than all."""
    folder = pathlib.Path(folder)
    description = native_description(folder)
    access = description.get("access", "").lower()
    if access not in ("", "all"):
        sys.exit(f"{folder / NATIVE_DESCRIPTION}: Access = {description['access']}: the one value is all")
    return {"access": access == "all",
            "include": [str((folder / d.strip()).resolve()) for d in description.get("include", "").split(",")
                        if d.strip()],
            "cflags": description.get("cflags", "").split()}


def link_libs(folder):
    """The Windows libraries the native module of the mod folder `folder` links besides the game's, from its build
    description (Libs.windows = a, b: a.lib, b.lib)"""
    return [x.strip() if x.strip().lower().endswith(".lib") else x.strip() + ".lib"
            for x in native_description(folder).get("libs.windows", "").split(",") if x.strip()]


def is_c_unit(src):
    """Whether a native module's unit is C (else C++)"""
    return pathlib.Path(src).suffix.lower() == ".c"


def native_view(rel):
    """The game's module a unit of a native module's tree belongs to, by its path below src/ (tools/ee.py MODULE_SRC):
    the module whose view of the headers (its flags) the unit is compiled in."""
    return max((m for m in ee.GAME_MODULES if rel.startswith(ee.MODULE_SRC[m])), key=lambda m: len(ee.MODULE_SRC[m]))


def itanium_name(name, marked):
    """A function the build description names by Microsoft's decorated name (an overload) -> the Itanium name of the
    marked function it is: the overload of that qualified name whose parameters name the same classes, in the same
    order. Another name is itself."""
    if not name.startswith("?"):
        return name
    override_texts.use_itanium(False)
    qualified = override_texts.demangled(name)
    override_texts.use_itanium(True)
    classes = re.findall(r"[VU]([A-Za-z_]\w*)@@", name.split("@@", 1)[1]) if "@@" in name else []
    found = []
    for e in marked:
        if override_texts.demangled(e["name"]) != qualified:
            continue
        full = override_texts.itanium_demangled(e["name"]) or ""
        params = re.findall(r"[A-Za-z_]\w*", full[full.find("("):]) if "(" in full else []
        if [p for p in params if p in classes] == classes:
            found.append(e["name"])
    if len(found) != 1:
        sys.exit(f"{NATIVE_DESCRIPTION} names {name} ({qualified}): {len(found)} marked functions of this build match it")
    return found[0]


class Platform:
    """What a platform gives the step. A platform's build makes one, with the program's names when it links:
      itanium: the IR's decorated names are Itanium's (else Microsoft's); underscore: the object file puts _ before
        every name (Mach-O); obj_suffix: its object files'
      program: the program's file name the module is for (EEModProgram); exported: the program's exported names, as
        the IR names them; game_names: those of them that are the game's (not its runtime's, which it exports for
        the modules on Windows); marked: the program's marked functions (its overridable.json)
    and its functions, each -> (ok, the compiler's log):
      emit_ir(src, ir, includes, view, all_errors, listed): the unit's IR, the optimiser's passes off
      compile(src, obj, includes, view, listed): the unit (a .cpp, or its IR: a .ll) to its object
        (listed: a file the step writes the files it included to, a JSON list of their paths, when it can tell)
    and link(work, name, objs) -> the module's file (exits on a failure), check(work, name, module) (exits on a
    failure). includes: a written text's own folders; view: the game's module whose flags the unit takes.
      state: what every step of the platform is made from besides its unit and the files the unit includes (the
        compiler, the flags' sources, the names of the headers); none: no step is kept from an earlier build
        (KeptSteps)."""
    state = None
    itanium = False
    underscore = False
    obj_suffix = ".obj"
    program = ""
    exported = frozenset()
    game_names = frozenset()
    marked = ()

    def emit_ir(self, src, ir, includes, view, all_errors=False, listed=None):
        raise NotImplementedError

    def compile(self, src, obj, includes, view, listed=None):
        raise NotImplementedError

    def link(self, work, name, objs):
        raise NotImplementedError

    def check(self, work, name, module):
        pass

    def marked_name(self, name):
        """A function as the build description names it -> as this platform's IR names it"""
        return itanium_name(name, self.marked) if self.itanium else name


class KeptSteps:
    """A platform whose two compile steps are kept from the build before: a step is its kind, the platform's state,
    its unit's path and text, its folders and its view; its result (whether it passed, the compiler's log, the file
    it made) is taken again while the files it included then are byte for byte what they were, and made again
    otherwise. The results are in `folder`, outside the module's work folder (which every build starts empty); the
    ones a build did not take are deleted when it ends (prune). A step is only a compile of one unit: which
    functions the module carries is worked out again every build, from results that are the compiler's own.
    A build's speed only: what is built is what a build without it builds."""

    def __init__(self, plat, folder):
        self.plat, self.folder, self.taken, self.rows = plat, pathlib.Path(folder), set(), {}
        self.made, self.kept = 0, 0
        self.folder.mkdir(parents=True, exist_ok=True)

    def __getattr__(self, name):
        return getattr(self.plat, name)

    def state(self, files):
        """The contents of the files a step included (each read once a build)"""
        h = hashlib.sha256()
        for f in files:
            row = self.rows.get(f)
            if row is None:
                try:
                    row = hashlib.sha256(pathlib.Path(f).read_bytes()).hexdigest()
                except OSError:
                    row = "missing"
                self.rows[f] = row
            h.update(f"{f}|{row}\n".encode())
        return h.hexdigest()

    def step(self, kind, src, made, includes, view, run):
        src, made = pathlib.Path(src), pathlib.Path(made)
        h = hashlib.sha256()
        for part in (kind, self.plat.state, str(src), hashlib.sha256(src.read_bytes()).hexdigest(), str(made), view,
                     *[str(i) for i in includes]):
            h.update(str(part).encode() + b"\0")
        key = h.hexdigest()
        record, result = self.folder / (key + ".json"), self.folder / (key + ".made")
        try:
            was = json.loads(record.read_text(encoding="utf-8"))
            if was["state"] == self.state(was["files"]) and (result.exists() or not was["ok"]):
                if was["ok"]:
                    shutil.copyfile(result, made)
                self.taken.add(key)
                self.kept += 1
                return was["ok"], was["log"]
        except (OSError, ValueError, KeyError):
            pass
        self.made += 1
        listed = made.with_name(made.name + ".deps")
        listed.unlink(missing_ok=True)
        ok, log = run(listed)
        try:
            # (an IR text includes nothing; a step that could not tell what it included is not kept)
            files = [] if src.suffix == ".ll" else json.loads(listed.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            return ok, log
        record.unlink(missing_ok=True)
        if ok:
            shutil.copyfile(made, result)
        record.write_text(json.dumps({"ok": ok, "log": log, "files": files, "state": self.state(files)}),
                          encoding="utf-8")
        self.taken.add(key)
        return ok, log

    def emit_ir(self, src, ir, includes, view, all_errors=False, listed=None):
        return self.step("ir-all" if all_errors else "ir", src, ir, includes, view,
                         lambda listed: self.plat.emit_ir(src, ir, includes, view, all_errors, listed))

    def compile(self, src, obj, includes, view, listed=None):
        return self.step("object", src, obj, includes, view,
                         lambda listed: self.plat.compile(src, obj, includes, view, listed))

    def prune(self):
        """The results this build did not take deleted -> (the steps taken from before, the steps made)"""
        for f in self.folder.iterdir():
            if f.stem not in self.taken:
                f.unlink(missing_ok=True)
        return self.kept, self.made


def compile_units(plat, work, name, sources, jobs, scan=True, includes=None, views=None, imports=None, carried=()):
    """A native module's units compiled into `work` (a written text of the tree: its object beside it) -> the objects
    and, with scan, each unit's IR ({unit: its text}: for the overrides it defines, tools/override_entry.py
    module_scan); exits on a failure. includes: {unit: its own include folders}; views: {unit: the game's module whose
    view of the headers it is compiled in} (else the exe module's); imports: the program's exported names, whose
    virtual tables a text of the tree takes from the program (override_texts.import_tables, carried: the functions
    the module carries)."""
    # a unit's object in `work` by its file's name; units of one name in different folders of the mod (api/unit.cpp,
    # api/gen/unit.cpp) or with different suffixes (api/x.c, api/x.cpp) by their path from the folder above them all,
    # its suffix kept (unit_cpp and gen__unit_cpp, x_c and x_cpp), so that neither overwrites the other
    own = [pathlib.Path(s) for s in sources if not (includes and pathlib.Path(s) in includes)]
    stems = collections.Counter(s.stem.lower() for s in own)
    top = pathlib.Path(os.path.commonpath([str(s.parent) for s in own])) if own else None

    def object_name(src):
        if stems[src.stem.lower()] < 2:
            return src.stem
        return "__".join(src.relative_to(top).parts).replace(".", "_")

    # (a name made from a path can be another unit's own, x.c and x.cpp beside x_c.cpp: compared without case, as
    # Windows names files)
    names = collections.Counter(object_name(s).lower() for s in own)
    clash = sorted(n for n, c in names.items() if c > 1)
    if clash:
        sys.exit(f"native module {name}: units build to one object ({', '.join(clash)}): rename one")

    def one(src):
        src = pathlib.Path(src)
        inc = (includes or {}).get(src, ())
        view = (views or {}).get(src, "exe")
        obj = (src.with_suffix(plat.obj_suffix) if includes and src in includes
               else work / (object_name(src) + plat.obj_suffix))
        ir = obj.with_suffix(".ll")
        text = None
        tables = []
        if scan or (imports is not None and includes and src in includes):
            ok, log = plat.emit_ir(src, ir, inc, view)
            if not ok:
                return src, None, None, log
            text = ir.read_text(encoding="latin-1")
            # (a text of the tree that makes the virtual table of a game class the program exports, or takes the
            # address of a function of the program, takes the program's: its IR with them made the program's,
            # compiled to its object)
            if imports is not None and includes and src in includes:
                text, tables = override_texts.import_tables(text, imports, carried)
                if tables:
                    ir.write_text(text, encoding="latin-1", newline="\n")
        ok, log = plat.compile(ir if tables else src, obj, inc, view)
        return src, (obj if ok else None), text, log
    objs, texts = [], {}
    with concurrent.futures.ThreadPoolExecutor(max(1, jobs)) as ex:
        for src, obj, text, log in ex.map(one, sources):
            if obj is None:
                sys.exit(f"native module {name}: FAILED {src}\n{log[-3000:]}")
            objs.append(obj)
            if scan:
                texts[str(src)] = text
    return objs, texts


def build(plat, out, folder, dst_name=None, jobs=8, keep=True):
    """The native module of the mod folder `folder` for the program `plat` describes, into
    <out>/mods/<dst_name, else the folder's name>/ with the mod's other files (its work in <out>/native/<the folder's
    name>) -> the module's file in the built mod. keep: its compile steps are taken from the build before where
    what they read is unchanged (KeptSteps, in <out>/native/<the folder's name>.kept; a platform with a state);
    not keep: every step is made, and none is left for a later build."""
    override_texts.use_itanium(plat.itanium)
    folder = pathlib.Path(folder).resolve()
    steps = out / "native" / (folder.name + ".kept")
    if keep and plat.state is not None:
        plat = KeptSteps(plat, steps)
    else:
        shutil.rmtree(steps, ignore_errors=True)
    name, sources = native_units(folder)
    description = native_description(folder)
    work = out / "native" / folder.name
    dst = out / "mods" / (dst_name or folder.name)
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    # the built mod's folder holds what this step puts there and what the data step does (tools/data_mod.py, which
    # is made from other things and keeps its own record): with keep only this step's files of the build before
    # are taken out (their list beside the work folder), so a module built again does not make the data again
    put_record = out / "native" / (folder.name + ".put.json")
    try:
        put = json.loads(put_record.read_text(encoding="utf-8")) if keep else None
    except (OSError, ValueError):
        put = None
    put_record.unlink(missing_ok=True)
    if put is None:
        shutil.rmtree(dst, ignore_errors=True)
    else:
        for f in put:
            (dst / f).unlink(missing_ok=True)
    print(f"--- native module {name} of {folder}", flush=True)
    marked = list(plat.marked)
    exported = set(plat.exported)
    # the program the module is for (EEModNative.cpp reads it from the file before any of the module's code runs).
    # The module is not tied to a build of the game
    (work / "EEModProgram.cpp").write_text(
        "// GENERATED by tools/native_mod.py: the program this module is for (src/Empire Earth/Mods/EEModNative.cpp)\n"
        '#include "ee/EEModNative.h"\n'
        f'EE_MOD_EXPORT const char EEModProgram[] = "EE-MOD-PROGRAM {plat.program}";\n')
    # the marked functions of the game the module defines: its override table
    # (tools/override_entry.py; the loader sets their slots, ee/EEModOverride.h)
    objs, texts = compile_units(plat, work, name, sources, jobs)
    # the texts of the game's marked functions in the source tree the module's build description names
    # (tools/override_texts.py), compiled as the module's own units
    tree = description.get("overrides")
    if tree:
        tree = (folder / tree).resolve()
        own, called = set(), set()
        for text in texts.values():
            info = override_texts.parse_ir(text)
            own |= {n for n, f in info["functions"].items() if not f["local"]}
            own |= {n for n, v in info["variables"].items() if v["defined"] and not v["local"]}
            called |= info["declared"]
        # (the functions of the game the module's own units call that neither the program nor they define: their
        # texts come from the tree too; the runtime's are the link's)
        needed = sorted(n for n in called - own - exported
                        if override_texts.is_decorated(n) and not override_texts.is_runtime(n))

        def compile_ir(src, includes, unit):
            ir = pathlib.Path(src).with_suffix(".ll")
            ok, log = plat.emit_ir(pathlib.Path(src), ir, includes, native_view(unit), all_errors=True)
            return ok, log, ir.read_text(encoding="latin-1") if ok else ""
        # (the functions the description declares one text for their callers: its key Same, names separated by commas)
        same = {s.strip() for s in description.get("same", "").split(",") if s.strip()}
        # (the groups that come together or not at all: its key Together and every Together.<name>)
        together = [[plat.marked_name(n.strip()) for n in v.split(",") if n.strip()]
                    for k, v in sorted(description.items()) if k == "together" or k.startswith("together.")]
        # (its headers every written unit of the tree includes first: its key Headers, paths in its folder)
        headers = [folder / h.strip() for h in description.get("headers", "").split(",") if h.strip()]
        # (a marked function the module's own units define is the module's text of it, not the tree's)
        written, record = override_texts.carry(tree, [e for e in marked if e["name"] not in own], exported, own,
                                               compile_ir, work, jobs, leave_out=[folder],
                                               needed=needed, same=same,
                                               together=[g for g in together if g], headers=headers)
        (work / "texts.json").write_text(json.dumps(record, indent=1) + "\n")
        # (the functions the module must carry: its key Required, plain or decorated names; one not carried fails the
        # build, naming why, where its absence would be silent and wrong rather than a missing feature)
        required = [plat.marked_name(n.strip()) for n in description.get("required", "").split(",") if n.strip()]
        has = {e["name"] for e in record["carried"]} | {e["function"] for e in record["carried"]} | \
            {e["name"] for e in marked if e["name"] in own} | \
            {override_texts.demangled(e["name"]) for e in marked if e["name"] in own}
        missing = [(n, next((e["why"] for e in record["left_out"] if n in (e["name"], e["function"])),
                            "no marked function of that name")) for n in required if n not in has]
        if missing:
            sys.exit(f"native module {name}: its build description requires functions it does not carry: " +
                     "; ".join(f"{n}: {why}" for n, why in missing))
        print(f"native module {name}: the texts of {len(record['carried'])} of the game's marked functions from "
              f"{tree} ({len(record['callees'])} definitions they need with them); {len(record['left_out'])} left out "
              f"({work / 'texts.json'})", flush=True)
        print(f"native module {name}: of the {len(needed)} functions its own units call that only the tree has, "
              f"{len(record['needed'])} carried", flush=True)
        for e in record["needed_left_out"]:
            print(f"native module {name}: not carried, its link will not find it: {e['function']}: {e['why']}",
                  flush=True)
        more, more_texts = compile_units(plat, work, name, [p for p, _, _ in written], jobs,
                                         includes={p: i for p, i, _ in written},
                                         views={p: native_view(u) for p, _, u in written}, imports=exported,
                                         carried={e["name"] for e in record["carried"] + record["needed"]})
        objs += more
        texts.update(more_texts)
    overrides = override_entry.module_scan(texts, marked, set(plat.game_names))
    (work / "EEModOverrides.cpp").write_text(override_entry.module_source(overrides, darwin=plat.underscore))
    more, _ = compile_units(plat, work, name, [work / "EEModProgram.cpp", work / "EEModOverrides.cpp"], jobs,
                            scan=False)
    objs += more
    print(f"native module {name}: overrides {len(overrides)} of the game's {len(marked)} marked functions"
          + (": " + ", ".join(overrides) if overrides else ""), flush=True)
    module = plat.link(work, name, objs)
    plat.check(work, name, module)
    dst.mkdir(parents=True, exist_ok=True)
    put = [module.name]
    for f in folder.rglob("*"):
        if f.is_file() and f.suffix.lower() not in NATIVE_SOURCE_SUFFIXES:
            (dst / f.relative_to(folder)).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(f, dst / f.relative_to(folder))
            put.append(f.relative_to(folder).as_posix())
    shutil.copy2(module, dst / module.name)
    put_record.write_text(json.dumps(put), encoding="utf-8")
    if isinstance(plat, KeptSteps):
        taken, made = plat.prune()
        print(f"native module {name}: {made} compile steps made, {taken} taken from the build before", flush=True)
    print(f"native module {name}: ok, {len(objs)} units, for {plat.program} -> {dst / module.name}", flush=True)
    return dst / module.name
