"""The marked-override entry: the build step that opens a marked function of the game for a mod's native module to
replace (include/ee/EEModOverride.h, the mark EE_OVERRIDABLE). Nothing in it knows a function or a mod: the marks in
the source are the only list.

  python -I tools/override_entry.py names <exe lib dir>      the marked functions of a linked build (its overridable.json)
  python -I tools/override_entry.py check                    every mark stands in a unit of the builds' lists

The game's side (tools/build.py, tools/xbuild.py; clang_build.compile_to and xbuild's compile):
  - A unit holds a mark when a line of its own text is EE_OVERRIDABLE(kind) (unit_is_marked) and the preprocessor
    keeps that line (marks_kept, over the unit's preprocessed text: a mark in a block an #if leaves out is none of
    that build's). Such a unit compiles in two steps: the compiler to unoptimised textual IR (-emit-llvm -S, the
    optimiser's passes off), rewrite() over that IR, then the compiler again on the rewritten IR with the unit's own
    switches. The same driver and switches give the same code as the one-step compile: python -I
    tools/override_same.py compiles each marked unit both ways with rewrite() skipped and compares the objects' code
    (a separate command, not a step of every build). A unit without a mark, or whose marks the preprocessor all
    leaves out, compiles as it always did.
  - A mark stands in a unit of the builds' lists: a mark in a header or an included file would give its function
    no slot, so a build with --checks stops on one (check_or_exit, with game_switch's check).
  - rewrite() renames each marked function F to F$base and adds a new F of the same calling convention and attributes
    whose one instruction is a musttail call through F$slot, a writable variable that starts as &F$base. Every
    reference to F (calls, the virtual table, an address taken) is the new F's. Refused, with the line: a mark on a
    function that is not a definition of this unit with external linkage (an inline, a template's instance, a static,
    a declaration only), a function of variable arguments, a mark whose next line is not the marked definition.
  - The unit's marked functions are written beside its object (<object>.overridable.json: name, kind, signature).
    The link puts every object's list in one table (table_source: gEEModOverridables, ee/EEModOverride.h), writes
    <exe dir>/lib/overridable.json for a module's build, and exports every F$base (tools/game_exports.py).

A module's side (tools/build.py --native-mod): module_scan() reads the IR of the module's units (emitted beside its
one-step compile) and lists each definition whose name is a marked function of the exe it is built for; a
definition of that name with another signature stops the build. module_source() writes the module's override table
(EEModOverrides) and, for each override, the module's variable F$next: the function underneath it, which the loader
(src/Empire Earth/Mods/EEModNative.cpp) fills in as it sets the slots.

Names are the compiler's decorated names (Microsoft's on Windows, Itanium's on Linux and macOS); F$base, F$slot and
F$next are the decorated name with "$base" / "$slot" / "$next" after it, for every kind of function alike (a
constructor has no name of its own to put a word in).

POSIX: on Itanium a constructor has two entries, C1 and C2, and the compiler makes C1 an alias of C2 when they are
the same. The mark's annotation then names C2, the definition, and where the unit itself calls C1 it names C1 as
well. An alias is no definition and needs no slot: its callers reach the aliased function, whose slot they go
through. So rewrite() passes over a marked name that is an alias of another marked function of the unit.
"""
import json
import os
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
# The tree's sources (the mark check reads src/ and include/)
ROOT_SRC = pathlib.Path(__file__).resolve().parent.parent / "src"

# The mark as the source writes it, alone on its line (ee/EEModOverride.h)
MARK = re.compile(r"^[ \t]*EE_OVERRIDABLE\(\s*(\w+)\s*\)[ \t]*\r?$", re.M)
# The kinds, by the annotation's text (EE_OVERRIDABLE_<kind>) -> their number in the table (EEModOverrideKind)
KINDS = {"simulation": 0, "ai": 1, "presentation": 2}
ANNOTATION_PREFIX = "ee.overridable."
BASE = "$base"
SLOT = "$slot"
NEXT = "$next"

# What may stand before a definition's return type: linkage, preemption, visibility, storage (a marked function's
# linkage must be external: REFUSED_LINKAGE)
REFUSED_LINKAGE = {"private", "internal", "available_externally", "linkonce", "linkonce_odr", "weak", "weak_odr",
                   "common", "extern_weak", "appending"}
PLAIN_KEYWORDS = {"external", "dso_local", "dso_preemptable", "default", "hidden", "protected", "dllimport",
                  "dllexport"}
# A return value's attributes (those with an argument take it in parentheses, align takes a number)
RETURN_ATTRIBUTES = {"noundef", "nonnull", "noalias", "zeroext", "signext", "noext", "inreg", "dereferenceable",
                     "dereferenceable_or_null", "align", "range", "nofpclass"}
# A calling convention's keyword (cc <n>: a numbered one)
CALLING_CONVENTION = re.compile(r"^(ccc|fastcc|coldcc|tailcc|swiftcc|swifttailcc|anyregcc|ghccc|webkit_jscc|"
                                r"cxx_fast_tlscc|cfguard_checkcc|preserve_\w+cc|x86_\w+cc|arm_\w+cc|aarch64_\w+cc|"
                                r"win64cc|intel_ocl_bicc|cc\d*)$")
# A parameter's attributes a call does not take from the definition (a hint of the callee's own body)
CALLEE_ONLY = {"returned"}


def unit_is_marked(path):
    """Whether the unit's own text holds a mark (a line that is EE_OVERRIDABLE(kind) and nothing else)."""
    return MARK.search(pathlib.Path(path).read_text(encoding="latin-1")) is not None


# The files of src/ and include/ the mark check reads (a unit, a header, an included text)
SOURCE_SUFFIXES = {".c", ".cpp", ".cc", ".cxx", ".h", ".hpp", ".hh", ".hxx", ".inl", ".ipp"}


def mark_lines(text):
    """The line numbers of a text's marks (MARK), a mark inside a /* */ comment left out (a // line is none)."""
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    return [text.count("\n", 0, m.start()) + 1 for m in MARK.finditer(text)]


def build_units(extra=()):
    """Every unit the builds' lists name, of either game (tools/units.py: each module's list and extra units, the
    library members, Art of Conquest's units but its mod's native module: ee.aoc_units), with `extra` (a POSIX
    build's platform units) -> a set of normalised paths. The lists are read as the Art of Conquest build reads them,
    whichever game is built: that build's lists hold the other's, and a unit list's Art of Conquest line counts."""
    import ee
    import units
    paths = [ROOT_SRC / rel for rel in units.LIB_UNITS.values()] + [pathlib.Path(p) for p in extra]
    game, ee.GAME = ee.GAME, "aoc"   # the lists only (module_units, aoc_units), not the modules' flags (set_game)
    try:
        for mod in units.MODULES:
            paths += [p for _, _, p in ee.module_units(mod)] + [ROOT_SRC / rel for rel in units.EXTRA_UNITS.get(mod, [])]
        paths += [p for mod in ee.GAME_MODULES for p in ee.aoc_units(mod)]
    finally:
        ee.GAME = game
    return {os.path.normcase(str(pathlib.Path(p).resolve())) for p in paths}


def check(extra=()):
    """Every mark (EE_OVERRIDABLE(kind) alone on its line) under src/ and include/ that does not stand in a unit of
    the builds' lists (build_units): the build looks for marks in a unit's own text only, so a mark in a header or
    an included file would give its function no slot -> [(file, line)]. The macro's definition and the marks in
    comments are none."""
    have = build_units(extra)
    found = []
    for top in (ROOT_SRC, ROOT_SRC.parent / "include"):
        for p in sorted(top.rglob("*")):
            if p.suffix.lower() not in SOURCE_SUFFIXES or not p.is_file():
                continue
            text = p.read_text(encoding="latin-1")
            if "EE_OVERRIDABLE(" not in text or os.path.normcase(str(p.resolve())) in have:
                continue
            found += [(p.relative_to(ROOT_SRC.parent).as_posix(), n) for n in mark_lines(text)]
    return found


def check_or_exit(extra=()):
    """The builds' call: stops the build on a mark that is not in a unit of the builds' lists (check)."""
    found = check(extra)
    for rel, n in found:
        print(f"{rel}({n}): EE_OVERRIDABLE: a mark stands in the .cpp the build compiles (a unit of its lists), "
              "directly above the function's definition; here the function would get no slot", flush=True)
    if found:
        sys.exit("a mark (EE_OVERRIDABLE) stands outside the units the build compiles (tools/override_entry.py check)")


# A line marker of the preprocessor's output (# 12 "file" ..., or #line 12 "file" in Microsoft's form)
LINE_MARKER = re.compile(r'^#(?:line)?[ \t]+(\d+)[ \t]+"((?:[^"\\]|\\.)*)"')


def marks_kept(preprocessed, unit):
    """The lines of the unit's own text (unit: its file) whose mark the preprocessor kept, from its output with line
    markers -> a set of line numbers. A mark in a block an #if leaves out is no mark of that build: the unit holds a
    mark for the build only when this set is not empty."""
    kept, line, own = set(), 0, False
    for text in preprocessed.split("\n"):
        m = LINE_MARKER.match(text)
        if m:
            line = int(m.group(1))
            own = _same_file(m.group(2).replace("\\\\", "\\"), unit)
            continue
        if own and '"' + ANNOTATION_PREFIX in text:
            kept.add(line)
        line += 1
    return kept


def _quoted(name):
    return '@"' + name + '"'


# An alias of the IR: @name = <linkage and attributes> alias <type>, ptr @aliasee
ALIAS = re.compile(r'^@("(?:[^"\\]|\\.)*"|[-a-zA-Z$._0-9]+) = .*\balias\b.*,\s*ptr @("(?:[^"\\]|\\.)*"|[-a-zA-Z$._0-9]+)\s*$')


def _ir_name(text):
    """A global's name as the IR writes it (quoted or not; an asm label's with the escape \\01 before it, which keeps
    it as written) -> the name."""
    return re.sub(r"^\\01", "", text.strip('"'))


def _matching(text, start):
    """The index of the bracket that closes the one at text[start], over (), [], {}, <> and quoted strings."""
    pairs = {"(": ")", "[": "]", "{": "}", "<": ">"}
    stack, i, quote = [], start, False
    while i < len(text):
        c = text[i]
        if quote:
            quote = c != '"'
        elif c == '"':
            quote = True
        elif c in pairs:
            stack.append(pairs[c])
        elif stack and c == stack[-1]:
            stack.pop()
            if not stack:
                return i
        i += 1
    raise ValueError("unbalanced: " + text[start:start + 80])


def _split_top(text, sep=","):
    """text split at each sep outside brackets and quotes."""
    out, depth, quote, cur = [], 0, False, []
    for c in text:
        if quote:
            quote = c != '"'
        elif c == '"':
            quote = True
        elif c in "([{<":
            depth += 1
        elif c in ")]}>":
            depth -= 1
        elif c == sep and depth == 0:
            out.append("".join(cur).strip())
            cur = []
            continue
        cur.append(c)
    if "".join(cur).strip():
        out.append("".join(cur).strip())
    return out


def _tokens(text):
    """text's tokens, a bracketed group or a quoted string kept with the token it follows (align(8), "x y")."""
    out, i = [], 0
    while i < len(text):
        if text[i].isspace():
            i += 1
            continue
        j = i
        while j < len(text) and not text[j].isspace():
            if text[j] in "([{<\"":
                j = (_matching(text, j) if text[j] != '"' else text.index('"', j + 1)) + 1
            else:
                j += 1
        out.append(text[i:j])
        i = j
    return out


def _type_of(param):
    """The type a parameter's text starts with ("ptr", "i32", "%struct.X", "{ i32, i32 }", "ptr addrspace(1)")."""
    param = param.strip()
    if param[0] in "{[<":
        return param[:_matching(param, 0) + 1]
    tokens = _tokens(param)
    if len(tokens) > 1 and tokens[1].startswith("addrspace("):
        return tokens[0] + " " + tokens[1]
    return tokens[0]


class Definition:
    """A `define` line of textual IR, taken apart: prefix (linkage ... return type), name, parameters, suffix."""
    HEAD = re.compile(r'^define (.*?)@("(?:[^"\\]|\\.)*"|[-a-zA-Z$._0-9]+)\(')

    def __init__(self, line):
        m = self.HEAD.match(line)
        if not m:
            raise ValueError("not a definition: " + line[:120])
        self.line = line
        self.prefix = m.group(1)
        self.name = _ir_name(m.group(2))
        self.rest = line[m.end() - 1:]   # from the parameters' parenthesis on
        close = _matching(line, m.end() - 1)
        self.params = _split_top(line[m.end():close])
        self.suffix = line[close + 1:].rstrip()
        if not self.suffix.endswith("{"):
            raise ValueError("a definition's line that does not open its body: " + line[:120])
        self.suffix = self.suffix[:-1].rstrip()
        # linkage, preemption, visibility, storage and calling convention come first, then the return value's
        # attributes, then its type
        rest = _tokens(self.prefix)
        self.linkage, self.cconv = [], []
        while rest and (rest[0] in PLAIN_KEYWORDS or rest[0] in REFUSED_LINKAGE or CALLING_CONVENTION.match(rest[0])):
            t = rest.pop(0)
            if t in REFUSED_LINKAGE:
                self.linkage.append(t)
            elif CALLING_CONVENTION.match(t):
                self.cconv.append(t + (" " + rest.pop(0) if t == "cc" and rest else ""))
        self.return_attributes = []
        while rest and (rest[0].split("(")[0] in RETURN_ATTRIBUTES):
            self.return_attributes.append(rest.pop(0))
            if self.return_attributes[-1] == "align" and rest:
                self.return_attributes[-1] += " " + rest.pop(0)
        self.return_type = " ".join(rest)
        self.is_varargs = any(p == "..." for p in self.params)

    def signature(self):
        """Its calling convention, return type and parameter types, as one text (a module's override must match)."""
        return " ".join(self.cconv + [self.return_type]) + " (" + ", ".join(
            "..." if p == "..." else _type_of(p) for p in self.params) + ")"


def _string_constants(text):
    """{global: its text} of the IR's c"..." constants (the annotations' texts)."""
    out = {}
    # (a backslash is written \\, a byte that is not printable \ and two hex digits)
    for m in re.finditer(r'^(@[-\w.$]+) = .*?constant \[\d+ x i8\] c"((?:[^"\\]|\\\\|\\[0-9A-Fa-f]{2})*)"', text, re.M):
        out[m.group(1)] = re.sub(r"\\(\\|[0-9A-Fa-f]{2})", lambda x: "\\" if x.group(1) == "\\" else chr(int(x.group(1), 16)),
                                 m.group(2)).rstrip("\0")
    return out


ANNOTATION = re.compile(r'\{ ptr @("(?:[^"\\]|\\.)*"|[-\w$.]+), ptr (@[-\w$.]+), ptr (@[-\w$.]+), i32 (\d+), '
                        r'ptr (?:null|@[-\w$.]+) \}')


def marked_functions(text):
    """[(name, kind, line, file)] of the IR's annotations that are marks (ee.overridable.<kind>), in their order (file:
    the source file the annotation stands in, as the compiler wrote it)."""
    head = next((l for l in text.splitlines() if l.startswith("@llvm.global.annotations = ")), None)
    if head is None:
        return []
    strings = _string_constants(text)
    out = []
    for m in ANNOTATION.finditer(head):
        what = strings.get(m.group(2), "")
        if not what.startswith(ANNOTATION_PREFIX):
            continue
        kind = what[len(ANNOTATION_PREFIX):]
        if kind not in KINDS:
            raise ValueError(f"an annotation of the kind {kind!r}, which there is not")
        out.append((_ir_name(m.group(1)), kind, int(m.group(4)), strings.get(m.group(3), "")))
    return out


def _same_file(written, unit):
    """Whether a file name as the compiler wrote it (an annotation's) is the unit's own file."""
    def leaf(path):
        return pathlib.PurePath(str(path).replace("\\", "/")).name.lower()
    return leaf(written) == leaf(unit)


def rewrite(text, source_text=None, unit="the unit", source_file=None, kept=None):
    """The unit's IR with each marked function F renamed F$base and a new F that jumps through F$slot -> (the IR, the
    marked functions [{name, kind, signature}]). source_text: the unit's own text, whose mark lines must each stand
    directly above a marked definition; source_file: the file the compiler was given (its name is the one the
    annotations carry; unit when not given); kept: the mark lines the preprocessor kept (marks_kept), the only ones
    checked (every mark line when not given). Raises ValueError with what is wrong."""
    marks = marked_functions(text)
    lines = text.split("\n")
    defines = {}
    for i, line in enumerate(lines):
        m = Definition.HEAD.match(line)
        if m:
            defines[_ir_name(m.group(2))] = i
    if source_text is not None:
        # every mark line stands directly above a definition the compiler marked (its line: the next one)
        # (a mark of a file the unit includes is not this unit's: its line number says nothing of the unit's text)
        seen = {line for _, _, line, written in marks if _same_file(written, source_file or unit)}
        for m in MARK.finditer(source_text):
            at = source_text.count("\n", 0, m.start()) + 1
            if kept is not None and at not in kept:
                continue
            if m.group(1) not in KINDS:
                raise ValueError(f"{unit}({at}): EE_OVERRIDABLE({m.group(1)}): the kinds are " + ", ".join(KINDS))
            if at + 1 not in seen:
                raise ValueError(f"{unit}({at}): the mark is not directly above a definition of a function this unit "
                                 "compiles (a mark stands on its own line, above the definition's first line)")
    # the unit's aliases (Itanium: a constructor's C1 for its C2): name -> the function it stands for
    aliases = {}
    for line in lines:
        m = ALIAS.match(line)
        if m:
            aliases[_ir_name(m.group(1))] = _ir_name(m.group(2))
    marked_names = {name for name, _, _, _ in marks}
    entries, slots, done = [], [], set()
    for name, kind, line, _ in marks:
        if name in done:
            continue
        done.add(name)
        if name not in defines and aliases.get(name) in marked_names and aliases[name] in defines:
            continue   # (an alias of a marked function: that one has the slot)
        if name not in defines:
            raise ValueError(f"{unit}({line}): {name} is marked, and this unit has no definition of it (a mark "
                             "stands on a definition, not on a declaration, and the function is not inline)")
        i = defines[name]
        d = Definition(lines[i])
        if d.linkage:
            raise ValueError(f"{unit}({line}): {name} is marked and has the linkage {' '.join(d.linkage)}: a marked "
                             "function is one definition of external linkage (not inline, not static, not a "
                             "template's instance)")
        if d.is_varargs:
            raise ValueError(f"{unit}({line}): {name} is marked and takes variable arguments, which a slot cannot "
                             "forward")
        if re.search(r"\b(comdat|prefix|prologue)\b", d.suffix):
            raise ValueError(f"{unit}({line}): {name} is marked and its definition has a comdat, prefix or prologue")
        # the game's own text, renamed
        lines[i] = "define " + d.prefix + _quoted(name + BASE) + d.rest
        # the new F: the same convention and attributes, its body one jump through the slot
        suffix = re.sub(r'\s*(section "[^"]*"|personality .*?(?=\s!|$)|gc "[^"]*"|!\S+ !\d+)', "", d.suffix).strip()
        args = []
        for p in d.params:
            args.append(" ".join(t for t in _tokens(p) if t not in CALLEE_ONLY))
        call = " ".join(["musttail call", *d.cconv, *d.return_attributes, d.return_type])
        body = [f"  %ee.slot = load ptr, ptr {_quoted(name + SLOT)}, align 8"]
        if d.return_type == "void":
            body += [f"  {call} %ee.slot({', '.join(args)})", "  ret void"]
        else:
            body += [f"  %ee.result = {call} %ee.slot({', '.join(args)})", f"  ret {d.return_type} %ee.result"]
        thunk = ["", f"; the marked function {name}: its slot (tools/override_entry.py)",
                 "define " + d.prefix + _quoted(name) + "(" + ", ".join(d.params) + ")" + (" " + suffix if suffix else "")
                 + " {", *body, "}"]
        slots.append((i, thunk))
        entries.append({"name": name, "kind": kind, "signature": d.signature()})
    if not entries:
        return text, []
    # each new F after its base's body; the slots before the first function
    out = []
    pending = dict(slots)
    open_at = None
    for i, line in enumerate(lines):
        out.append(line)
        if i in pending:
            open_at = i
        if open_at is not None and line == "}":
            out.extend(pending.pop(open_at))
            open_at = None
    if pending:
        names = ", ".join(entries[[i for i, _ in slots].index(k)]["name"] for k in pending)
        raise ValueError(f"{unit}: the end of the definition of {names} (a line that is \"}}\" alone) was not found in "
                         "the IR, so its slot's function could not be written")
    first = next(k for k, l in enumerate(out) if l.startswith(("define ", "declare ")))
    globals_ = [f"{_quoted(e['name'] + SLOT)} = dso_local global ptr {_quoted(e['name'] + BASE)}, align 8"
                for e in entries]
    out[first:first] = ["; the slots of the marked functions (tools/override_entry.py)", *globals_, ""]
    return "\n".join(out), entries


def table_source(entries, darwin=False):
    """The exe's table of its slots (gEEModOverridables, ee/EEModOverride.h) as a C unit, from every marked unit's
    list in link order. darwin: Mach-O's names start with an underscore the IR's do not show."""
    lead = "_" if darwin else ""
    out = ["/* GENERATED at the link by tools/override_entry.py: the exe's marked functions and their slots",
           "   (include/ee/EEModOverride.h; src/Empire Earth/Mods/EEModNative.cpp walks it) */",
           "struct EEModOverridable {", "    const char* mName;", "    long mKind;", "    void** mSlot;",
           "    void* mBase;", "};"]
    for k, e in enumerate(entries):
        out.append(f'extern void* kSlot{k} __asm__("{lead}{e["name"]}{SLOT}");')
        out.append(f'extern void kBase{k}(void) __asm__("{lead}{e["name"]}{BASE}");')
    rows = [f'    {{"{e["name"]}", {KINDS[e["kind"]]}, &kSlot{k}, (void*)&kBase{k}}},' for k, e in enumerate(entries)]
    out.append("const struct EEModOverridable gEEModOverridables[%d] = {" % max(1, len(entries)))
    out += rows or ["    {0, 0, 0, 0},"]
    out.append("};")
    out.append(f"const unsigned long gEEModOverridableCount = {len(entries)};")
    return "\n".join(out) + "\n"


def read_unit_lists(objects):
    """Every marked function of the objects' units, in the objects' order (their <object>.overridable.json) -> [{name,
    kind, signature}]; exits when a name is marked twice."""
    out, seen = [], {}
    for o in objects:
        side = pathlib.Path(str(o) + ".overridable.json")
        if not side.exists():
            continue
        for e in json.loads(side.read_text()):
            if e["name"] in seen:
                sys.exit(f"{e['name']} is marked in two units: {seen[e['name']]}, {o}")
            seen[e["name"]] = o
            out.append(e)
    return out


def module_scan(texts, exe_entries, game_names=()):
    """The overrides of a module: the definitions in its units' IR (texts: {unit: IR}) whose names are marked
    functions of the exe (exe_entries, its overridable.json) -> their names, in the exe's order; exits on a definition
    of a marked name with another signature, an inline one, or two of one name. A definition of a name the game
    exports (game_names) and did not mark is the module's own copy, which the game never calls: it is warned of (a
    function not marked yet, or a signature that differs and so gives another decorated name)."""
    marked = {e["name"]: e for e in exe_entries}
    game_names = set(game_names)
    found = {}
    for unit, text in texts.items():
        for line in text.split("\n"):
            m = Definition.HEAD.match(line)
            if not m:
                continue
            name = _ir_name(m.group(2))
            if name not in marked:
                if name in game_names and not Definition(line).linkage:
                    print(f"{unit}: warning: it defines {name}, a function of the game that is not marked "
                          "(EE_OVERRIDABLE): the definition is the module's own copy and the game never calls it",
                          flush=True)
                continue
            d = Definition(line)
            want = marked[d.name]
            if d.linkage:
                sys.exit(f"{unit}: its definition of the marked function {d.name} has the linkage "
                         f"{' '.join(d.linkage)}: an override is defined out of line, of external linkage")
            if d.signature() != want["signature"]:
                sys.exit(f"{unit}: its definition of the marked function {d.name} has the signature {d.signature()}, "
                         f"the game's is {want['signature']}")
            if d.name in found:
                sys.exit(f"{d.name} is defined in two units of the module: {found[d.name]}, {unit}")
            found[d.name] = unit
    return [e["name"] for e in exe_entries if e["name"] in found]


def module_source(names, darwin=False):
    """The module's override table (EEModOverrides, ee/EEModOverride.h) as a C++ unit of the module, with each
    override's F$next: the module's variable for the function underneath, which the loader fills in (the module's own
    units declare it as a pointer to a function, by the same name). darwin: Mach-O's names start with an underscore
    the IR's do not show (the table's names are the IR's, as the exe's table has them)."""
    lead = "_" if darwin else ""
    out = ["// GENERATED by tools/override_entry.py at the module's build: the marked functions of the game this module",
           "// defines, and for each the function underneath its definition, F$next (ee/EEModOverride.h;",
           "// src/Empire Earth/Mods/EEModNative.cpp)",
           '#include <stddef.h>', '#include "ee/EEModNative.h"', '#include "ee/EEModOverride.h"']
    for k, n in enumerate(names):
        out.append(f'extern "C" void EEModOverride{k}() __asm__("{lead}{n}");')
        out.append(f'extern "C" void* EEModNext{k} __asm__("{lead}{n}{NEXT}");')
        out.append(f"void* EEModNext{k} = NULL;")
    out.append("static const EEModOverride kOverrides[%d] = {" % max(1, len(names)))
    out += ([f'    {{"{n}", (void*)&EEModOverride{k}, &EEModNext{k}}},' for k, n in enumerate(names)]
            or ["    {NULL, NULL, NULL},"])
    out.append("};")
    out.append(f'EE_MOD_EXPORT const EEModOverrideTable EEModOverrides = {{{len(names)}, kOverrides}};')
    return "\n".join(out) + "\n"


def main():
    if sys.argv[1:] == ["check"]:
        check_or_exit()
        print("override_entry check: every mark stands in a unit of the builds' lists")
        return
    if len(sys.argv) != 3 or sys.argv[1] != "names":
        sys.exit(__doc__.split("\n\n")[1])
    path = pathlib.Path(sys.argv[2]) / "overridable.json"
    if not path.exists():
        sys.exit(f"{path} is missing: link the game first (tools/build.py)")
    for e in json.loads(path.read_text()):
        print(f"{e['kind']:12} {e['name']}    {e['signature']}")


if __name__ == "__main__":
    main()
