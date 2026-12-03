"""A native module's texts of the game's marked functions, taken from a source tree laid out as src/ (the module's
build description names the tree: tools/build.py's native module step). Nothing in it knows a function or a mod: the
marks (EE_OVERRIDABLE, the exe's overridable.json) say which functions, the tree says whose text (its include folder:
the headers the tree's build has of its own).

  python -I tools/override_texts.py list <the build>     what the last module build carried and left out, with why
                                                          (<the build>/native/<the module's folder>/texts.json)

For every marked function of the exe (its unit, below src/), the tree's text of it is the definition of that name in
the tree's unit of the same path, else in the one unit of the tree that defines it. Each of the tree's units that
holds such a text is written again into the module's build folder with only the definitions it needs, every other
line where it was (`#line` names the source, so that a diagnostic names the source's line): its marked functions,
the unit's own helpers they name (static, template and inline definitions) and the functions of the game that only
the tree has (a callee the exe does not export: its text comes too, from the tree, with what it needs in its turn).
The same holds for a function the module's own units call that neither the exe nor
they define (a class the module brings whole calling a function only the tree has): its text comes from the tree's
one unit that defines it, under the same rules, and one left out is reported before the link (which would not find
it). A definition the module does not take is left out as blank lines, a free function's as its declaration. A variable
the tree's unit defines with external linkage is left out too: the carried text uses the exe's (or the module's own)
variable of that name. The written units compile against the exe's headers, as the module's own units do, each in
the view of the headers of the game's module it belongs to (tools/build.py). Nothing of the tree is copied into the
repository: the written units are build output (the folder is cleared at each build).

A marked function is left out, with the reason, when (the first word is the kind of obstacle):
  constant        its text names a value the two games' headers give differently (tools/game_switch.py: an
                  EE_AOC_VALUE in the name's definition: a value, or an array's length, where the text indexes the
                  array or takes its size; an array that is a class's member where the text is of that class, names
                  it or touches it in its IR); the module, built with the exe's headers, would compute with the exe's.
                  The text is read with the macros of the exe's headers and of its unit expanded, and so are the
                  inline functions of the exe's headers its IR reaches
  aoc-only-line   its text needs a declaration the exe's headers do not have (an EE_AOC_ONLY line, a header the tree
                  has of its own, a wider argument list): the compiler's error names it
  aoc-only-callee a function or a variable it needs has no text in the tree, or that text is left out in its turn
                  (a text in a unit the module cannot compile: a C unit, a unit of another view)
  differing-callee
                  it calls a function the exe exports whose text the tree has otherwise, itself or through the tree's
                  callees it brings: the module would run the tree's caller on the exe's callee, the text of neither
                  game. It comes when the callee comes too (the module carries it, or its own units define it: an
                  override of its own is Art of Conquest's text) or the two texts are one (or the
                  module's build description declares them one for their callers, its key Same: the exe's text
                  differs only by what a hook carries, which the module's handler does)
  layout          it touches what still differs between the games' layouts (tools/game_layouts.py LEFT_OUT, DIFFERING):
                  a class whose bases or virtual tables differ (the class in the function's IR or in the IR of the
                  inline and local functions it reaches; where it does not compile, the class its text names); of
                  another class, a member one game lacks or gives another type (its text names the member, and is of
                  the class, names it or touches it in its IR); or an object's bytes (a numeric offset added to an
                  object's address, the address cast to a byte pointer or to a number), which are a layout's
  together        the module's build description names it with other functions that come together or not at all
                  (a line Together or Together.<name>), and one of them is left out
  at-risk         it uses a member of its class (or a static of its unit) that a marked function of the same class
                  (or unit) the module leaves out writes otherwise in the two games' texts: the module's text would meet
                  the exe's writes, as in no game (a Together group of the two carries them or neither)
  static          it uses a variable of the tree's unit that a definition the module does not carry uses too (that
                  one runs the exe's text, which knows nothing of the variable), or a variable that neither the exe
                  nor the module defines
  other           anything else: the compiler's first error, no text of the function in the tree, a text of another
                  signature (another decorated name), a variable of the game declared without EE_DATA, a text in a unit
                  of the game's module whose view of the headers a native module cannot take (tools/build.py); a
                  function of the runtime with a state of its own that the exe does not export (STATEFUL_RUNTIME: the
                  module's copy of the runtime keeps another state). The module's two identities of its own are no
                  refusal (import_tables): the table of a game class the exe exports is the exe's, and the address
                  of a function of the exe that a text takes is the exe's, read from the import table; a table the
                  exe does not export the exe never makes (a class only the tree has a text of)
The rules run again until nothing more is left out: what is carried compiles and needs nothing the exe or the module
does not give.

The rules read the two games' build switch (EE_AOC_VALUE, EE_AOC_ONLY: tools/game_switch.py) and the classes whose
layouts still differ (tools/game_layouts.py LEFT_OUT). They hold for every native module whose build description
names a tree, not for one mod's: a third-party module's text that names such a value or touches such a class is left
out too. That is transitional: they go with the switch, when it is stripped.
"""
import concurrent.futures
import json
import pathlib
import re
import shutil
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import game_switch
from ee import ROOT

# A diagnostic of the compiler: file(line,col): error: text (and its notes)
# (clang-cl's "file(line,column): error: ...", and clang's "file:line:column: error: ..." on Linux and macOS)
DIAGNOSTIC = re.compile(r"^(.*?)(?:\(|:)(\d+)(?:,\d+\)\s*:|:\d+:)\s*(error|fatal error|note): (.*)$")
# The line of a unit that includes the header a diagnostic below it is in
INCLUDED_FROM = re.compile(r"^In file included from (.*):(\d+):$")
# A global of the IR: its name, quoted or not
GLOBAL_NAME = r'@("(?:[^"\\]|\\.)*"|[-a-zA-Z$._0-9]+)'
REFERENCE = re.compile(GLOBAL_NAME)
DEFINE = re.compile(r"^define ([^@]*)" + GLOBAL_NAME + r"\(")
VARIABLE = re.compile(r"^" + GLOBAL_NAME + r" = ([^\[{\"%]*?)\b(global|constant|alias) ")
LOCAL_LINKAGE = {"internal", "private", "linkonce_odr", "linkonce", "weak_odr", "available_externally"}
# Names of the C++ runtime and the standard library in a decorated name
# (read in the name's own part, before its "@@": a parameter's type may be the library's)
RUNTIME_NAME = re.compile(r"@std@$|@stdext@$|@__std|^\?\?[23]@|^\?\?_[UV]@|^\?terminate@$|^\?_|^\?\?\$?_")
IDENTIFIER = re.compile(r"[A-Za-z_]\w*")
# Whose decorated names the IR carries: Microsoft's (Windows, tools/build.py), or Itanium's (Linux and macOS,
# tools/xbuild.py's native module step: use_itanium). The IR names a symbol without Mach-O's underscore.
ITANIUM = False
# What the C++ runtime and the standard library are named in a demangled Itanium name
ITANIUM_RUNTIME = re.compile(r"^(?:std::|__cxxabiv1::|__gnu_cxx::|__cxa_|__gxx_|operator new|operator delete|"
                             r"(?:vtable|typeinfo|typeinfo name|VTT|guard variable) for (?:std::|__cxxabiv1::))")
# What a demangled Itanium name says that is no function or variable of the source by its qualified name
ITANIUM_NOT_NAMED = ("vtable for ", "typeinfo for ", "typeinfo name for ", "VTT for ", "construction vtable for ",
                     "guard variable for ", "non-virtual thunk to ", "virtual thunk to ", "covariant return thunk to ",
                     "reference temporary ", "TLS ", "transaction clone for ")


def use_itanium(on=True):
    """The names of the IR this tool reads are Itanium's (Linux, macOS), not Microsoft's"""
    global ITANIUM
    ITANIUM = on


def is_decorated(name):
    """Whether a name of the IR is a C++ decorated name (not a C name)"""
    return name.startswith("_Z") if ITANIUM else name.startswith("?")


def is_runtime(name):
    """Whether a decorated name is the C++ runtime's or the standard library's (the module's link finds it)"""
    if ITANIUM:
        full = itanium_demangled(name)
        return bool(full and ITANIUM_RUNTIME.match(full))
    return bool(RUNTIME_NAME.search(name.split("@@")[0] + "@"))


_ITANIUM_CACHE = {}


def itanium_demangled(name):
    """An Itanium decorated name -> its whole demangled text (with its parameters), or None. The C++ runtime's own
    demangler (__cxa_demangle) where this Python can load it, else llvm-cxxfilt or c++filt."""
    if name in _ITANIUM_CACHE:
        return _ITANIUM_CACHE[name]
    out = None
    fn = _cxa_demangle()
    if fn is not None:
        import ctypes
        status = ctypes.c_int(0)
        res = fn(name.encode("latin-1"), None, None, ctypes.byref(status))
        if res and status.value == 0:
            out = ctypes.cast(res, ctypes.c_char_p).value.decode("latin-1")
            _libc_free(res)
    else:
        import subprocess
        tool = shutil.which("llvm-cxxfilt") or shutil.which("c++filt")
        if tool:
            r = subprocess.run([tool], input=name + "\n", capture_output=True, text=True)
            text = r.stdout.strip()
            out = text if text and text != name else None
    _ITANIUM_CACHE[name] = out
    return out


_CXA = []


def _cxa_demangle():
    if not _CXA:
        import ctypes
        import ctypes.util
        found = None
        for lib in ("c++abi", "stdc++", "c++"):
            path = ctypes.util.find_library(lib)
            if not path:
                continue
            try:
                found = getattr(ctypes.CDLL(path), "__cxa_demangle")
            except (OSError, AttributeError):
                continue
            found.restype = ctypes.c_void_p
            found.argtypes = [ctypes.c_char_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ctypes.c_int)]
            break
        _CXA.append(found)
    return _CXA[0]


def _libc_free(pointer):
    import ctypes
    import ctypes.util
    ctypes.CDLL(ctypes.util.find_library("c")).free(ctypes.c_void_p(pointer))


def _itanium_qualified(name):
    """An Itanium decorated name -> the qualified name (as demangled: Scope::Name, a constructor Class::Class, a
    destructor Class::~Class, an operator Class::operator=), or None for a template's, a local entity's, or what
    names no function or variable (a table, a thunk). A name that is not decorated is a C++ global's or a C name's:
    itself, when it is an identifier."""
    if not name.startswith("_Z"):
        return name if re.fullmatch(r"[A-Za-z_]\w*", name) else None
    full = itanium_demangled(name)
    if not full or full.startswith(ITANIUM_NOT_NAMED):
        return None
    # (the qualified name ends where the parameters start: the first parenthesis at the top level, after an
    # operator's own symbol)
    depth, i = 0, 0
    while i < len(full):
        c = full[i]
        if full.startswith("operator", i) and (i == 0 or full[i - 1] in ": "):
            j = i + len("operator")
            m = re.match(r"\s*(\(\)|\[\]|new\[\]|delete\[\]|[^\w\s(]+|\w[\w\s:*&<>]*?(?=\())", full[j:])
            i = j + (m.end() if m else 0)
            continue
        if c == "<":
            depth += 1
        elif c == ">":
            depth -= 1
        elif c == "(" and depth == 0:
            break
        i += 1
    head, rest = full[:i], full[i:]
    # (a template's, a local entity's: a name in a function's scope)
    if "<" in head or "::" in rest.split(")")[-1] or "(anonymous namespace)" in head:
        return None
    return head.replace(" ", "") if head.startswith("operator") or "::operator" in head else head.strip()
# A header's include_alias: the name its includers write
INCLUDE_ALIAS = re.compile(r'#\s*pragma\s+include_alias\s*\(\s*"([^"]+)"')
# Words a diagnostic quotes that name no declaration
NOT_NAMES = {"this", "long", "unsigned", "short", "char", "int", "bool", "float", "double", "void", "const", "signed",
             "class", "struct", "enum", "true", "false", "NULL", "auto", "static", "virtual", "inline"}
DECLARE = re.compile(r"^declare ([^@]*)" + GLOBAL_NAME + r"\(")
# The functions of the C runtime that keep a state of their own (the generator, the tokenizer's place, the locale,
# errno): a module's copy of the runtime keeps another one
STATEFUL_RUNTIME = {"rand", "srand", "strtok", "wcstok", "setlocale", "_wsetlocale", "_errno"}
# An object's bytes in a text: its address cast to a byte pointer or to a number, a byte pointer and a number added
BYTE_POINTER = r"(?:const\s+)?(?:unsigned\s+|signed\s+)?(?:char|BYTE|byte|UCHAR|u?int8_t|UInt8|SInt8)\s*(?:const\s*)?\*"
POINTER_NUMBER = (r"(?:u?intptr_t|size_t|ptrdiff_t|DWORD_PTR|UINT_PTR|INT_PTR|ULONG_PTR|LONG_PTR|u?int(?:32|64)_t|"
                  r"__int64|DWORD|int|long|unsigned(?:\s+(?:int|long))?)")
ADDRESS = r"(?:this\b(?!\s*->)|&)"   # (this, not a member through it; the address of anything)
NUMBER = r"(?:0[xX][0-9a-fA-F]+|\d+)\b"
RAW_OFFSET = re.compile("|".join([
    rf"\(\s*{BYTE_POINTER}\s*\)\s*\(?\s*{ADDRESS}",
    rf"_cast\s*<\s*{BYTE_POINTER}\s*>\s*\(\s*{ADDRESS}",
    rf"\(\s*{POINTER_NUMBER}\s*\)\s*\(?\s*{ADDRESS}",
    rf"reinterpret_cast\s*<\s*{POINTER_NUMBER}\s*>\s*\(\s*{ADDRESS}",   # (an address as a number, not a pointer's value)
    rf"\(\s*{BYTE_POINTER}\s*\)\s*\(?[\w\s.&>-]*\)?\s*\+\s*{NUMBER}",
    rf"\bthis\s*\)?\s*\+\s*{NUMBER}"]))
# A word of the code (not the letters inside a number)
WORD = re.compile(r"\b[A-Za-z_]\w*")
DEFINE_MACRO = re.compile(r"\s*#\s*define\s+([A-Za-z_]\w*)(\(([^)]*)\))?\s*(.*)$")
TWO_VALUES = re.compile(r"\bEE_AOC_VALUE\s*\(([^,()]+),\s*([^()]+)\)")
# The mark of an overridable function (include/ee/EEModOverride.h)
MARK = re.compile(r"\bEE_OVERRIDABLE\s*\([^)]*\)")


class Definition:
    """A top-level part of a unit's text: a function's definition (with the comment lines above it) or another
    statement (a declaration, a variable, a class)."""

    def __init__(self, start, end, head, is_function):
        self.start, self.end = start, end   # line indices, end not included
        self.head = " ".join(head.split())
        self.is_function = is_function
        # (the exe's mark before a definition is not its name: the exe's text of a marked function is found too)
        named = MARK.sub("", self.head)
        m = re.search(r"((?:[A-Za-z_]\w*\s*::\s*)*operator\s*(?:\(\)|[^\s(]+))\s*\(", named) or \
            re.search(r"((?:[A-Za-z_]\w*\s*::\s*)*~?[A-Za-z_]\w*)\s*\(", named)
        self.name = re.sub(r"\s+", "", m.group(1)) if m and is_function else None
        words = self.head.split()
        self.is_static = "static" in words[:3]
        # a definition the unit keeps to itself: the compiler gives each unit that uses it its own
        self.is_local = self.is_static or self.head.startswith("template") or "inline" in words[:3]
        self.is_member = bool(self.name and "::" in self.name)

    def has_arity(self, arity):
        """Whether the function takes arity arguments as the IR counts them (this one for a member), or arity is None."""
        if arity is None or not self.name:
            return True
        leaf = self.name.split("::")[-1]
        at = self.head.find(leaf + "(")
        if at < 0:
            return True
        inner, depth = "", 0
        for c in self.head[at + len(leaf):]:
            depth += c == "("
            depth -= c == ")"
            if depth == 0:
                break
            inner += c
        params = top_level_split(inner[1:])
        count = 0 if params in ([""], ["void"]) else len(params)
        return count + (1 if self.is_member else 0) == arity

    def declaration(self):
        """A free function's declaration (its head with a semicolon)."""
        return self.head + ";"


def split_unit(text):
    """A unit's text -> (its lines, its top-level definitions in their order)."""
    lines = text.replace("\r\n", "\n").split("\n")
    code = game_switch.code_of(lines).split("\n")
    out, depth, head, head_line, body, head_text = [], 0, "", None, None, ""
    for i, line in enumerate(code):
        for c in line:
            if depth == 0 and head_line is None and not c.isspace():
                head_line = i
            if c == "{":
                if depth == 0:
                    h = head.strip()
                    body = game_switch.SIGNATURE_END.search(h) is not None and \
                        not game_switch.SCOPE.search(h.split("(")[0]) and \
                        "=" not in re.sub(r"\boperator\s*[^\s(]+", "", h).split("(")[0]
                    head_text = h
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0 and body:
                    out.append(Definition(head_line, i + 1, head_text, True))
                    head, head_line, body = "", None, None
            elif c == ";" and depth == 0:
                out.append(Definition(head_line, i + 1, head, False))
                head, head_line, body = "", None, None
            elif depth == 0:
                head += c
        if depth == 0:
            head += " "
    # a function's comment lines above it are its own
    taken = {k for d in out for k in range(d.start, d.end)}
    for d in out:
        if d.is_function:
            while d.start > 0 and d.start - 1 not in taken and lines[d.start - 1].lstrip().startswith("//"):
                d.start -= 1
                taken.add(d.start)
    return lines, out


def identifiers(lines):
    return set(IDENTIFIER.findall(game_switch.code_of(lines)))


# Microsoft's codes of the operators in a decorated name (??4 operator=, ...), as a definition's name writes them
OPERATORS = {"2": "new", "3": "delete", "4": "=", "5": ">>", "6": "<<", "7": "!", "8": "==", "9": "!=", "A": "[]",
             "C": "->", "D": "*", "E": "++", "F": "--", "G": "-", "H": "+", "I": "&", "J": "->*", "K": "/", "L": "%",
             "M": "<", "N": "<=", "O": ">", "P": ">=", "Q": ",", "R": "()", "S": "~", "T": "^", "U": "|", "V": "&&",
             "W": "||", "X": "*=", "Y": "+=", "Z": "-=", "_0": "/=", "_1": "%=", "_2": ">>=", "_3": "<<=", "_4": "&=",
             "_5": "|=", "_6": "^="}


def demangled(name):
    """A decorated name (Microsoft's) -> the qualified name of the function or variable (Scope::Name; a constructor
    Class::Class, a destructor Class::~Class, an operator Class::operator= as a definition's name is written, without
    blanks), or None for a name of another form. Itanium's names on Linux and macOS (use_itanium)."""
    if ITANIUM:
        return _itanium_qualified(name)
    m = re.match(r"^\?\?(_[0-6]|[2-9A-Z])((?:[A-Za-z_]\w*@)*)@", name)
    if m and m.group(1) in OPERATORS:
        scopes = [s for s in m.group(2).split("@") if s]
        return "::".join(list(reversed(scopes)) + ["operator" + OPERATORS[m.group(1)]])
    m = re.match(r"^\?(\?[01])?([A-Za-z_]\w*)((?:@[A-Za-z_]\w*)*)@@", name)
    if not m:
        return None
    scopes = [s for s in m.group(3).split("@") if s]
    if m.group(1):
        scopes = [m.group(2)] + scopes
        last = m.group(2) if m.group(1) == "?0" else "~" + m.group(2)
    else:
        last = m.group(2)
    return "::".join(list(reversed(scopes)) + [last])


def value_names():
    """The names whose definition in the exe's headers holds an EE_AOC_VALUE of two values -> {name: [(the class an
    array of that length is a member of, else None; is an array's length; the line)]}: a member's name is the class's
    own, another class may have a member of that name."""
    out = {}
    for p in sorted((ROOT / "include").rglob("*.h")):
        raw = p.read_text(encoding="latin-1").split("\n")
        scopes, depth, pending = [], 0, None   # the classes the line is in: (name, its brace depth)
        for line, code in zip(raw, game_switch.code_of(raw).split("\n")):
            for m in re.finditer(r"([A-Za-z_]\w*)\s*(=|\[)\s*EE_AOC_VALUE\(([^,]+),\s*([^)]+)\)", code):
                if m.group(3).strip() != m.group(4).strip():
                    is_array = m.group(2) == "["
                    cls = scopes[-1][0] if is_array and scopes and scopes[-1][1] == depth else None
                    out.setdefault(m.group(1), []).append(
                        (cls, is_array, f"{p.relative_to(ROOT).as_posix()}: {line.strip()[:90]}"))
            m = re.match(r"\s*(?:template\s*<[^;]*>\s*)?(?:class|struct)\s+(?:[A-Z_]+_API\s+)?([A-Za-z_]\w*)\b[^;()]*$",
                         code)
            if m:
                pending = m.group(1)
            for c in code:
                if c == "{":
                    depth += 1
                    if pending:
                        scopes.append((pending, depth))
                        pending = None
                elif c == "}":
                    if scopes and scopes[-1][1] == depth:
                        scopes.pop()
                    depth -= 1
                elif c == ";":
                    pending = None
    return out


def indexes_or_sizes(name, code):
    """Does the code index the array `name` or take its size?"""
    return re.search(r"\bsizeof\s*\(?\s*(?:this->)?" + name + r"\b", code) is not None or \
        re.search(r"\b" + name + r"\s*\[", code) is not None


def touches(cls, body):
    """Does the IR text touch the class (its type in an address computation, an object of it)?"""
    return re.search(r"%(?:class|struct)\." + cls + r"(?![\w])", body) is not None


def macro_table(lines, out=None):
    """The macros the lines define -> {name: [(its parameters, or None for a macro without; its body)]} (added to
    out); the build switch's own macros are left as they are, for the rules to read."""
    out = {} if out is None else out
    lines = list(lines)
    i = 0
    while i < len(lines):
        line = lines[i].rstrip("\r")
        while line.endswith("\\") and i + 1 < len(lines):
            i += 1
            line = line[:-1] + " " + lines[i].rstrip("\r")
        i += 1
        m = DEFINE_MACRO.match(line)
        if not m or game_switch.TOKEN.fullmatch(m.group(1)):
            continue
        body = game_switch.code_of([m.group(4)]).strip()
        params = [p.strip() for p in m.group(3).split(",") if p.strip()] if m.group(2) else None
        if (params, body) not in out.setdefault(m.group(1), []):
            out[m.group(1)].append((params, body))
    return out


_HEADER_MACROS = []


def header_macros():
    """The macros of the exe's headers (macro_table)."""
    if not _HEADER_MACROS:
        table = {}
        for p in sorted((ROOT / "include").rglob("*.h")):
            macro_table(p.read_text(encoding="latin-1").split("\n"), table)
        _HEADER_MACROS.append(table)
    return _HEADER_MACROS[0]


def _arguments(code, at):
    """A macro's arguments, the parenthesis at `at` -> ([the arguments], the index after the closing one), or
    (None, at) when it does not close."""
    depth, start, out = 0, at + 1, []
    for k in range(at, len(code)):
        c = code[k]
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                out.append(code[start:k])
                return [a.strip() for a in out], k + 1
        elif c == "," and depth == 1:
            out.append(code[start:k])
            start = k + 1
    return None, at


def expanded(code, table, hidden=frozenset()):
    """The code with the table's macros expanded (each in its turn, a macro not inside its own expansion; every form
    of a macro defined more than once, side by side): the text the compiler reads, for what it names."""
    out, i = [], 0
    while True:
        m = WORD.search(code, i)
        if not m:
            out.append(code[i:])
            return "".join(out)
        name = m.group(0)
        out.append(code[i:m.start()])
        i = m.end()
        forms = table.get(name) if name not in hidden and len(hidden) < 32 else None
        if not forms:
            out.append(name)
            continue
        args, after = None, i
        j = i + len(code[i:]) - len(code[i:].lstrip())
        if j < len(code) and code[j] == "(" and any(p is not None for p, _ in forms):
            args, after = _arguments(code, j)
        texts = []
        for params, body in forms:
            if params is None:
                texts.append(body)
            elif args is not None:
                given = dict(zip(params, args))
                if params and params[-1] == "...":
                    given["__VA_ARGS__"] = ", ".join(args[len(params) - 1:])
                body = re.sub(r"#\s*#|#", " ", body)
                texts.append(WORD.sub(lambda w: given.get(w.group(0), w.group(0)), body))
        if not texts:
            out.append(name)
            continue
        i = after
        out.append(" " + expanded(" ; ".join(texts), table, hidden | {name}) + " ")


def constant_rule(code, cls, values):
    """The constant rule over a text's code (its macros expanded): why, or None. cls: the class the text is of."""
    for m in TWO_VALUES.finditer(code):
        if m.group(1).strip() != m.group(2).strip():
            return f"constant: {' '.join(m.group(0).split())}"
    used = set(IDENTIFIER.findall(code))
    for v in sorted(used & set(values)):
        for owner, is_array, where in values[v]:
            if is_array and not indexes_or_sizes(v, code):
                continue
            if owner and owner != cls and owner not in used:   # (another class's member? its IR tells)
                continue
            return f"constant: {v} ({where})"
    return None


_HEADER_FUNCTIONS = []


def header_functions():
    """The functions the exe's headers define (in a class's body, or at the top level) -> {qualified name: [the code
    of each body of that name]}."""
    if _HEADER_FUNCTIONS:
        return _HEADER_FUNCTIONS[0]
    out = {}
    for p in sorted((ROOT / "include").rglob("*.h")):
        code = game_switch.code_of(p.read_text(encoding="latin-1").split("\n"))
        scopes, depth, head, inside = [], 0, "", None   # inside: (the function's name, its depth, its body's start)
        for k, c in enumerate(code):
            if inside is not None:
                if c == "{":
                    depth += 1
                elif c == "}":
                    depth -= 1
                    if depth == inside[1]:
                        out.setdefault(inside[0], []).append(code[inside[2]:k + 1])
                        inside, head = None, ""
                continue
            if c == "{":
                h = re.sub(r"^(?:(?:public|protected|private)\s*:\s*)+", "", " ".join(head.split()))
                is_body = game_switch.SIGNATURE_END.search(h) is not None and \
                    not game_switch.SCOPE.search(h.split("(")[0]) and \
                    "=" not in re.sub(r"\boperator\s*[^\s(]+", "", h).split("(")[0]
                name = Definition(0, 0, h, True).name if is_body else None
                if name:
                    if "::" not in name:
                        name = "::".join([s for s, _ in scopes] + [name])
                    inside = (name, depth, k)
                    depth += 1
                    continue
                m = re.match(r"(?:template\s*<[^;]*>\s*)?(?:class|struct)\s+(?:[A-Z_]+_API\s+)?([A-Za-z_]\w*)\b[^;()]*$", h)
                depth += 1
                if m:
                    scopes.append((m.group(1), depth))
                head = ""
            elif c == "}":
                if scopes and scopes[-1][1] == depth:
                    scopes.pop()
                depth -= 1
                head = ""
            elif c == ";":
                head = ""
            else:
                head += c
    _HEADER_FUNCTIONS.append(out)
    return out


def only_lines(tree_root, headers=()):
    """The names on lines only the other game's build has: ({name: where} of the exe's headers' EE_AOC_ONLY lines and
    of the headers the tree's build has of its own (its include folder), the names the exe's headers have elsewhere
    left out; {name: where} of every EE_AOC_ONLY line). headers: the module's headers every written unit includes
    first (carry): a header of the tree's own that one of them names by an include_alias is the module's, compiled
    with its classes, and its names are no other game's."""
    every, base = {}, set()
    for p in sorted((ROOT / "include").rglob("*.h")):
        rel = p.relative_to(ROOT).as_posix()
        kept = []
        for n, line in enumerate(p.read_text(encoding="latin-1").split("\n"), 1):
            m = game_switch.ONLY.fullmatch(line.rstrip("\r"))
            if m:
                for name in IDENTIFIER.findall(game_switch.code_of([m.group(1)])):
                    every.setdefault(name, f"{rel}:{n}")
            else:
                kept.append(line)
        base |= identifiers(kept)
    own = pathlib.Path(tree_root) / "include"
    aliased = set()
    for h in headers:
        aliased |= set(INCLUDE_ALIAS.findall(pathlib.Path(h).read_text(encoding="latin-1")))
    mine = {}
    for p in sorted(own.rglob("*.h")):
        if p.relative_to(own).as_posix() in aliased:
            continue
        for name in identifiers(p.read_text(encoding="latin-1").split("\n")):
            mine.setdefault(name, f"its own header {p.relative_to(own).as_posix()}")
    only = {n: w for n, w in {**mine, **every}.items() if n not in base and n not in NOT_NAMES}
    return only, every


class Tree:
    """The tree's units: their definitions, found by name."""

    def __init__(self, root, leave_out=()):
        self.root = pathlib.Path(root)
        self.units = {}
        self.c_units = set()   # (a C unit's text is found, for a callee, but the module compiles C++ units only)
        for p in sorted([*self.root.rglob("*.cpp"), *self.root.rglob("*.c")]):
            if any(p.is_relative_to(x) for x in leave_out):
                continue
            rel = p.relative_to(self.root).as_posix()
            self.units[rel] = split_unit(p.read_text(encoding="latin-1"))
            if p.suffix == ".c":
                self.c_units.add(rel)
        self.by_name = {}
        self.variables = set()   # the names of the variables the tree's units define (a C-linkage name is the bare one)
        for rel, (_, defs) in self.units.items():
            for d in defs:
                if d.name:
                    self.by_name.setdefault(d.name, set()).add(rel)
                elif not d.is_function and d.head and \
                        not re.match(r"(extern|typedef|class|struct|union|enum|using|template|namespace)\b", d.head):
                    left = d.head.split("=")[0].split("[")[0]
                    names = IDENTIFIER.findall(left)
                    if names and "(" not in left:
                        self.variables.add(names[-1])

    def find(self, name, rel=None):
        """The unit of the tree that defines name: rel when it does, else the one unit that does -> its path or None."""
        units = self.by_name.get(name, set())
        if rel in units:
            return rel
        return next(iter(units)) if len(units) == 1 else None

    def uses(self, unit, d):
        """The names a definition of the unit's text names (kept from the first time they are asked for)."""
        if not hasattr(d, "used"):
            d.used = identifiers(self.units[unit][0][d.start:d.end])
        return d.used

    def local_classes(self, unit):
        """The classes and structs the unit defines itself (not in a header)."""
        lines, defs = self.units[unit]
        return {m.group(1) for d in defs if not d.is_function
                for m in [re.match(r"(?:struct|class)\s+([A-Za-z_]\w*)\b[^;]*$", d.head)] if m}

    def text(self, unit, name, arity=None):
        """The lines of the definitions of name in the unit (of the overloads, those of arity arguments when it is
        given)."""
        lines, defs = self.units[unit]
        return [l for d in defs if d.name == name and d.has_arity(arity) for l in lines[d.start:d.end]]


def top_level_split(text):
    """A list's text split at its commas outside brackets, each part stripped."""
    parts, depth, part = [], 0, ""
    for c in text:
        if c in "(<[{":
            depth += 1
        elif c in ")>]}":
            depth -= 1
        if c == "," and depth == 0:
            parts.append(part.strip())
            part = ""
        else:
            part += c
    return parts + [part.strip()]


def declared_arity(ir, name):
    """The arguments a function the IR declares or defines takes (a hidden return pointer, sret, not counted), or None."""
    # (quoted, as Microsoft's names always are; an Itanium name is quoted only when it has a character that needs it)
    m = re.search(r'^(?:declare|define) [^\n]*?@(?:"' + re.escape(name) + r'"|' + re.escape(name) + r')\(([^\n]*)\)',
                  ir, re.M)
    if not m:
        return None
    params = [p for p in top_level_split(m.group(1)) if p]
    return len([p for p in params if "sret" not in p])


def class_of(name):
    return name.rsplit("::", 1)[0] if name and "::" in name else None


def _leaf(name):
    return re.split(r"::", name.split("(")[0])[-1].strip("~ *&")


# A statement that writes a name (an assignment, compound or not, an increment or decrement): the name, through this->
# or bare, an index after it allowed
WRITE = (r"(?:\+\+|--)\s*(?:this\s*->\s*)?{0}\b|(?<![\w.>]){0}\s*(?:\[[^\]]*\]\s*)*"
         r"(?:[-+*/%|&^]|<<|>>)?=(?!=)|(?:this\s*->\s*){0}\s*(?:\[[^\]]*\]\s*)*(?:[-+*/%|&^]|<<|>>)?=(?!=)|"
         r"(?:this\s*->\s*)?{0}\s*(?:\+\+|--)")


def writes(code, names):
    """The statements of a normalised text (statements split at ; { }) that write each of names -> {name: the set of
    those statements}, the names it writes only."""
    out = {}
    for statement in re.split(r"[;{}]", code):
        s = statement.strip()
        for n in names:
            if n in s and re.search(WRITE.format(re.escape(n)), s):
                out.setdefault(n, set()).add(s)
    return out


def normalised(lines):
    """A definition's code, for comparing two texts of it: no comments, no preprocessor lines, no mark, one space."""
    code = MARK.sub("", game_switch.code_of(lines))
    return " ".join(code.split())


def classify(function, errors, only, every):
    """The compiler's errors in a definition ([(message, notes)]) -> the obstacle's words, or None when none of them
    names a declaration only the other game's build has."""
    for message, notes in errors:
        m = re.search(r"'([^']+)' file not found", message)
        if m:
            return f"aoc-only-line: the header {m.group(1)}, which only the tree's build has"
        for name in re.findall(r"'([^']+)'", message):
            if _leaf(name) in only:
                return f"aoc-only-line: {_leaf(name)} ({only[_leaf(name)]})"
        m = re.search(r"no member named '([^']+)' in '([^']+)'", message)
        if m and m.group(1) in every:
            return f"aoc-only-line: {m.group(2)}::{m.group(1)} ({every[m.group(1)]})"
        if re.search(r"too (many|few) arguments|no matching (member )?function|out-of-line definition", message):
            for text in [message, *notes]:
                for name in re.findall(r"'([^']+)'", text):
                    if _leaf(name) in every and not re.match(r"(in|out|io)[A-Z]", _leaf(name)):
                        return f"aoc-only-line: {name}, of another argument list ({every[_leaf(name)]})"
    if _leaf(function) in every:
        return f"aoc-only-line: {function}, declared otherwise in the other game's build ({every[_leaf(function)]})"
    return None


def parse_ir(text):
    """A unit's IR -> {functions: {name: {local, body, refs}}, variables: {name: {defined, local, constant, imported,
    source, refs, emitted}}, declared: the names of the functions it declares and does not define}."""
    functions, variables, declared = {}, {}, set()
    lines = text.split("\n")
    i = 0
    while i < len(lines):
        line = lines[i]
        m = DEFINE.match(line)
        d = DECLARE.match(line)
        if d:
            declared.add(d.group(2).strip('"'))
        elif m:
            name = m.group(2).strip('"')
            body = [line]
            i += 1
            while i < len(lines) and lines[i] != "}":
                body.append(lines[i])
                i += 1
            refs = {r.strip('"') for b in body for r in REFERENCE.findall(b)}
            refs.discard(name)
            functions[name] = {"local": any(w in LOCAL_LINKAGE for w in m.group(1).split()), "body": body, "refs": refs}
        else:
            m = VARIABLE.match(line)
            if m:
                name = m.group(1).strip('"')
                words = m.group(2).split()
                refs = {r.strip('"') for r in REFERENCE.findall(line[m.end():])}
                variables[name] = {"defined": "external" not in words and "extern_weak" not in words,
                                   "local": any(w in LOCAL_LINKAGE for w in words),
                                   "constant": m.group(3) != "global",
                                   # (Itanium: a module binds a declared variable to the program's by its name,
                                   # with no mark: EE_DATA is nothing there, ee/EEModData.h)
                                   "imported": "dllimport" in words or (ITANIUM and "external" in words),
                                   "source": (demangled(name) or "::").split("::")[-1] or None,
                                   "line": line, "refs": refs - {name},
                                   # (a definition the unit's object holds)
                                   "emitted": "external" not in words and "extern_weak" not in words and
                                   "available_externally" not in words}
        i += 1
    return {"functions": functions, "variables": variables, "declared": declared}


def itanium_alias_target(info, name):
    """The function this unit's IR defines under an alias of name, or None. Clang emits Itanium's complete
    constructor and destructor (C1, D1, D0) as aliases of the base ones (C2, D2): a call names the alias and the
    text is the base, one definition."""
    var = info["variables"].get(name)
    if var is None or not var["defined"] or not re.search(r"\balias\b", var["line"]):
        return None
    for ref in var["refs"]:
        if ref in info["functions"]:
            return ref
    return None


def reach(info, name, seen=None, exported=()):
    """The names a function of the IR reaches that the IR does not define (through the unit's own local functions and
    the local variables they name: virtual tables, tables of functions). exported: the exe's names: a virtual table
    the exe exports is the exe's in the module (import_tables), and what it names is not the function's to reach."""
    seen = seen if seen is not None else {name}
    out = set()
    refs = info["functions"][name]["refs"] if name in info["functions"] else info["variables"][name]["refs"]
    for r in refs:
        if r in seen:
            continue
        seen.add(r)
        f = info["functions"].get(r)
        v = info["variables"].get(r)
        if f is not None:
            if f["local"]:
                out |= reach(info, r, seen, exported)
        elif v is not None and v["defined"]:   # (a virtual table, a table of functions: what it names)
            if not (r[:4] in ("??_7", "??_S") and "??_7" + r[4:] in exported) and \
                    not (ITANIUM and r[:4] in ("_ZTV", "_ZTI", "_ZTS") and r in exported):
                out |= reach(info, r, seen, exported)
        else:
            out.add(r)
    return out


def reach_text(info, name, seen=None):
    """The IR text of a function and of the unit's own local functions and variables it reaches."""
    seen = seen if seen is not None else {name}
    if name in info["functions"]:
        out, refs = list(info["functions"][name]["body"]), info["functions"][name]["refs"]
    else:
        out, refs = [info["variables"][name]["line"]], info["variables"][name]["refs"]
    for r in refs:
        f, v = info["functions"].get(r), info["variables"].get(r)
        if r not in seen and ((f is not None and f["local"]) or (v is not None and v["defined"] and v["local"])):
            seen.add(r)
            out += reach_text(info, r, seen)
    return out


def import_tables(text, exported, carried=()):
    """A unit's IR text with the exe's identities made the exe's (exported: the exe's names) -> (the text, their
    names). A module has two identities of its own that would differ from the exe's: a virtual table it makes, and the
    address it takes of a function (its import thunk). So every virtual table the unit defines that the exe exports
    becomes a declaration of the exe's (dllimport): a text that makes or sets an object of a game class gives it the
    exe's table, as the exe's objects of the class have; a local table (??_S: the copy the compiler makes of an
    imported class's table, the engine's classes) becomes the exe's ??_7 too. And every function of the exe whose
    address the unit takes (not only calls) is declared dllimport: the address it stores or passes is the exe's own,
    read from the import table. A table the exe does not export is one the exe never makes (a class only the tree has
    a text of): the module's is the only one. carried: the functions the module carries (their decorated names): a
    unit that declares one dllimport (a member of an engine class, imported in the exe's view) calls the module's own,
    so the declaration loses its dllimport (else the link brings the exe's beside it)."""
    if ITANIUM:
        return _import_tables_itanium(text, exported)
    lines = text.split("\n")
    names = set()
    for line in lines:
        m = re.match(r'^@"(\?\?_[7S][^"]*)" = ', line)
        if m and "??_7" + m.group(1)[4:] in exported and " external " not in line.split("=", 1)[1][:24]:
            names.add(m.group(1))
    declared = {}
    for i, line in enumerate(lines):
        m = re.match(r'^declare (?:dso_local )?.*?@"(\?[^"]+)"\(', line)
        if m and m.group(1) in exported and " dllimport " not in line:
            declared[m.group(1)] = i
    taken = set()
    for line in lines:
        if line.startswith(("declare ", "define ")) or not declared:
            continue
        for n in re.findall(r'\bptr @"(\?[^"]+)"(?!\()', line):
            if n in declared:
                taken.add(n)
    own = {i: m.group(1) for i, line in enumerate(lines)
           for m in [re.match(r'^declare dllimport [^\n]*?@"(\?[^"]+)"\(', line)] if m and m.group(1) in carried}
    if not names and not taken and not own:
        return text, []
    local = {n: "??_7" + n[4:] for n in names if n.startswith("??_S")}
    out = []
    for i, line in enumerate(lines):
        m = re.match(r'^@"(\?\?_[7S][^"]*)" = ', line)
        if m and m.group(1) in names:
            out.append(f'@"{"??_7" + m.group(1)[4:]}" = external dllimport constant ptr')
            continue
        # (the table's comdat and the private array an alias of it points into: the table is the exe's now)
        if any(line.startswith(f'$"{n}" = comdat') for n in names):
            continue
        if line.startswith("@") and any(f'comdat($"{n}")' in line for n in names):
            continue
        if i in own:
            line = "declare " + line[len("declare dllimport "):]
        elif line.startswith("declare ") and any(declared.get(n) == i for n in taken):
            line = "declare dllimport " + line[len("declare "):].replace("dso_local ", "", 1)
        for n, table in local.items():
            line = line.replace(f'@"{n}"', f'@"{table}"')
        out.append(line)
    return "\n".join(out), sorted({"??_7" + n[4:] for n in names} | taken | set(own.values()))


def _import_tables_itanium(text, exported):
    """import_tables on Linux and macOS: every virtual table, type information and type name the unit defines that
    the exe exports becomes a declaration of the exe's (the module binds it to the program's by its name), so that a
    text that makes or sets an object of a game class gives it the exe's table, and a cast compares the exe's type
    information. An address of a function the unit takes stays the module's: Itanium has no import thunk, and a
    carried function's address is its text's."""
    lines = text.split("\n")
    names = set()
    for line in lines:
        m = re.match(r'^@"?(_ZT[VIS][^" ]*)"? = ([^\[{"%]*?)\b(?:global|constant) ', line)
        if m and m.group(1) in exported and "external" not in m.group(2).split():
            names.add(m.group(1))
    if not names:
        return text, []
    out = []
    for line in lines:
        m = re.match(r'^@"?(_ZT[VIS][^" ]*)"? = ', line)
        if m and m.group(1) in names:
            out.append(f"@{_quoted_ir(m.group(1))} = external constant ptr")
            continue
        m = re.match(r'^\$"?(_ZT[VIS][^" ]*)"? = comdat', line)
        if m and m.group(1) in names:
            continue
        out.append(line)
    return "\n".join(out), sorted(names)


def _quoted_ir(name):
    return name if re.fullmatch(r"[-a-zA-Z$._][-a-zA-Z$._0-9]*", name) else f'"{name}"'


def carry(tree_root, marked, exported, module_defined, compile_ir, work, jobs=8, leave_out=(), view=None, needed=(),
          same=(), together=(), headers=()):
    """The texts of the marked functions (marked: the exe's overridable.json, each with its unit) from the tree at
    tree_root, written into work/texts -> (the written units [(path, [their include folders], their path in the
    tree)], the record {carried, left_out, callees, needed, needed_left_out}). exported: the names the exe exports
    (code and data); module_defined: the names the module's own units define; compile_ir(path, includes, unit) ->
    (ok, log, IR text) compiles a written unit to IR (the optimiser's passes off); view(unit) -> why a unit of the tree
    cannot be compiled in its module's view of the headers, or None. needed: the decorated names of the functions the
    module's own units call that neither the exe nor they define: the tree's texts of them come too, under the same
    rules, as a marked function's callees do (the one unit of the tree that defines each; one left out is a name the
    module's link will not find). same: the qualified names of the functions whose two texts the module's build
    description declares one for their callers (its key Same: the exe's text differs only by what a hook carries,
    which the module's handler does): a caller does not wait on them as a differing callee. together: lists of marked
    functions (each a qualified name, or a decorated one where the qualified name names overloads) that the module's
    build description has come together or not at all (functions that are right only as a whole: the readers and
    writers of one saved record, the functions of one storage): when one of a list is left out, or is no marked
    function, the others of that list are left out too; each list on its own."""
    import game_layouts
    layouts = game_layouts.LEFT_OUT
    # (a class whose bases or virtual tables differ is left out whole; of another, the members that differ)
    whole = {c for c in layouts if game_layouts.DIFFERING.get(c) is None}
    members = {}   # a member that differs -> the classes it is a member of
    for c in sorted(layouts):
        for member in game_layouts.DIFFERING.get(c) or ():
            if member not in game_layouts.BY_ACCESSOR.get(c, ()):   # (asked by an accessor: game_layouts.py)
                members.setdefault(member, []).append(c)
    tree = Tree(tree_root, leave_out)
    values = value_names()
    unit_macros = {}

    def macro_code(unit, lines):
        """The code of lines of the tree's unit, the macros of the exe's headers and of the unit expanded."""
        if unit not in unit_macros:
            table = {k: list(v) for k, v in header_macros().items()}
            unit_macros[unit] = macro_table(tree.units[unit][0], table)
        return expanded(game_switch.code_of(lines), unit_macros[unit])
    only, every = only_lines(tree_root, headers)
    # (a function the module's own units need is a root as a marked function is, of the kind "needed", found in the
    # one unit of the tree that defines it)
    marked = [*marked, *({"name": n, "kind": "needed"} for n in sorted(set(needed)))]
    by_name = {e["name"]: e for e in marked}
    out_dir = pathlib.Path(work) / "texts"
    # (only this build's units: a unit an earlier build wrote may be one this build does not)
    shutil.rmtree(out_dir, ignore_errors=True)
    out_dir.mkdir(parents=True, exist_ok=True)

    base_units = {}

    def base_text(unit, name, arity=None):
        """The exe's text of name in its unit of the tree unit's path (normalised; of the overloads, those of arity
        arguments when it is given), or None."""
        if unit not in base_units:
            path = ROOT / "src" / unit
            base_units[unit] = split_unit(path.read_text(encoding="latin-1")) if path.exists() else ([], [])
        lines, defs = base_units[unit]
        text = [l for d in defs if d.name == name and d.has_arity(arity) for l in lines[d.start:d.end]]
        return normalised(text) if text else None

    def unit_refused(unit):
        """Why the module cannot compile a unit of the tree, or None."""
        if unit in tree.c_units:
            return f"{unit} is a C unit (the module compiles C++ units only)"
        return view(unit) if view else None
    left_out = {}   # a marked function's decorated name -> why
    roots = {}   # a marked function's decorated name -> (its tree unit, its qualified name)
    for e in marked:
        unit = e.get("unit")
        qualified = demangled(e["name"])
        found = tree.find(qualified, unit) if qualified and (unit or e["kind"] == "needed") else None
        if class_of(qualified) in whole:
            left_out[e["name"]] = f"layout: {class_of(qualified)} ({layouts[class_of(qualified)]})"
            continue
        if not found:
            left_out[e["name"]] = f"other: no text of {qualified or e['name']} in the tree"
            continue
        if unit_refused(found):
            left_out[e["name"]] = f"other: {unit_refused(found)}"
            continue
        roots[e["name"]] = (found, qualified)

    def text_rule(key):
        """The rules read from a definition's text alone (its class, the members and values it names, an object's
        bytes) -> why, or None."""
        unit, name = key
        cls = class_of(name)
        if cls in whole:
            return f"layout: {cls} ({layouts[cls]})"
        lines = tree.text(unit, name)
        used = identifiers(lines)
        for member in sorted(used & set(members)):
            for owner in members[member]:
                if owner == cls or owner in used:   # (another class's member? its IR tells)
                    return f"layout: {owner}::{member} ({layouts[owner]})"
        code = game_switch.code_of(lines)
        for m in RAW_OFFSET.finditer(code):
            # (the address of a local the text declares, of a type whose layout is one in both games: its bytes are
            # that one layout's, as a record read into it)
            local = re.match(r"\s*([A-Za-z_]\w*)\s*[,)]", code[m.end():]) if m.group(0).rstrip().endswith("&") else None
            decl = re.search(rf"\b([A-Za-z_]\w*)\s+{local.group(1)}\s*[;=(\[{{]", code) if local else None
            if decl and decl.group(1) not in layouts and decl.group(1) not in ("char", "void"):
                continue
            return f"layout: an object's bytes ({' '.join(m.group(0).split())}), which are a layout's"
        return constant_rule(macro_code(unit, lines), cls, values)
    dropped = {}   # (tree unit, qualified name) of a definition that cannot come -> why
    blanked = {}   # tree unit -> the line indices of statements left out
    blanked_why = []   # each statement left out for its own error: {unit, line, statement, why}
    needs = {}   # (unit, name) -> set of (unit, name) it needs (callees from the tree)
    last = {}

    def at_risk_pairs(carried):
        """The half-carried families: a carried text that uses a member of its class (or a static of its unit) that a
        marked function of the same class (or unit) the module leaves out writes, where the two games' texts of the
        left-out function write it otherwise: the module's text would meet the exe's writes, as in no game ->
        [{carried, left_out, name, why}]."""
        at_risk = []
        texts_of = {}
        for decorated, (unit, name) in roots.items():
            texts_of[decorated] = normalised(tree.text(unit, name))
        unit_statics = {}
        for decorated in left_out:
            if decorated not in roots or by_name[decorated]["kind"] == "needed":
                continue
            unit, name = roots[decorated]
            base = base_text(unit, name)
            if base is None:
                continue
            if unit not in unit_statics:
                lines, defs = tree.units[unit]
                unit_statics[unit] = {w for d in defs if not d.is_function and d.is_static
                                      for w in IDENTIFIER.findall(d.head.split("=")[0].split("(")[0])[-1:]}
            cls = class_of(name)
            tree_code = texts_of[decorated]
            candidates = set(re.findall(r"\b(m[A-Z]\w*)\b", tree_code + " " + base)) if cls else set()
            candidates |= unit_statics[unit]
            tree_writes, base_writes = writes(tree_code, candidates), writes(base, candidates)
            differing = {n for n in set(tree_writes) | set(base_writes)
                         if tree_writes.get(n, set()) != base_writes.get(n, set())}
            if not differing:
                continue
            for other in carried:
                if other == decorated or by_name[other]["kind"] == "needed":
                    continue
                o_unit, o_name = roots[other]
                same_class = cls is not None and class_of(o_name) == cls
                if not same_class and o_unit != unit:
                    continue
                used = set(IDENTIFIER.findall(texts_of[other]))
                for n in sorted(differing & used):
                    if n in unit_statics[unit] and o_unit != unit:
                        continue
                    if not n.startswith("m") or same_class or n in unit_statics[unit]:
                        at_risk.append({"carried": o_name, "left_out": name, "name": n, "why": left_out[decorated]})
        # the other way round, across classes: a carried text that writes a member otherwise than the exe's text of it,
        # where a function of ANY class that runs the exe's text under the mod (a marked one left out, or a guarded one
        # not marked whose two texts differ) reads that member: the exe's reader meets Art of Conquest's writes (the
        # terrain mesh's visibilities, read by the rasterizer's DrawTerrainMaterial)
        # (a reader left out for a reason of its own, not by this rule or a group: else one refusal would make the next;
        # an unmarked guard with no form, or one whose form says it is not built: a named form carries its function)
        readers = []
        for decorated in left_out:
            if decorated in roots and by_name[decorated]["kind"] != "needed" and                     not left_out[decorated].startswith(("at-risk", "together")):
                unit, name = roots[decorated]
                readers.append((name, texts_of[decorated], left_out[decorated]))
        for unit, name, form in unmarked_guards():
            if (not form or form.startswith("not built")) and unit in tree.units and tree.text(unit, name):
                readers.append((name, normalised(tree.text(unit, name)), f"not marked: {form or 'no form'}"))
        for other in carried:
            if by_name[other]["kind"] == "needed":
                continue
            o_unit, o_name = roots[other]
            base = base_text(o_unit, o_name)
            if base is None:
                continue
            mine = texts_of[other]
            names = set(re.findall(r"\b(m[A-Z]\w*)\b", mine + " " + base))
            tree_writes, base_writes = writes(mine, names), writes(base, names)
            differing = {n for n in set(tree_writes) | set(base_writes)
                         if tree_writes.get(n, set()) != base_writes.get(n, set())}
            for r_name, r_text, why in readers:
                if r_name == o_name or class_of(r_name) == class_of(o_name):
                    continue
                for n in sorted(differing & set(IDENTIFIER.findall(r_text))):
                    at_risk.append({"carried": o_name, "left_out": r_name, "name": n, "why": why, "reads": True})
        return at_risk

    def unmarked_guards():
        """The functions in a two-game guard with no override mark (each with its form, or None): (tree unit, name,
        form), their text in the tree's unit of the same path."""
        if not unmarked_cache:
            for g in game_switch.guarded_functions(ROOT):
                if not g["mark"] and g["function"] and g["file"].startswith("src/"):
                    unmarked_cache.append((g["file"][4:], g["function"], g["form"]))
        return unmarked_cache
    unmarked_cache = []

    while True:
        # the definitions each unit gives: the roots, the callees they need, the unit's own helpers they name
        want, parents = {}, {}

        def add(key, parent):
            if key in dropped:
                return
            parents.setdefault(key, set())
            if parent:
                parents[key].add(parent)
            unit, name = key
            if name in want.setdefault(unit, set()):
                return
            want[unit].add(name)
            lines, defs = tree.units[unit]
            used = identifiers(tree.text(unit, name))
            for h in defs:
                if h.is_function and h.is_local and h.name and h.name.split("::")[-1] in used:
                    add((unit, h.name), key)
            for k in needs.get(key, ()):
                add(k, key)
        for decorated, key in roots.items():
            if decorated not in left_out:
                add(key, None)
        written = {}
        for unit, names in sorted(want.items()):
            lines, defs = tree.units[unit]
            keep = list(lines)
            for d in defs:
                if d.is_function and d.name not in names:
                    for k in range(d.start, d.end):
                        keep[k] = ""
                    if not d.is_member and not d.is_local:   # (a free function the unit's text may call stays declared)
                        keep[d.end - 1] = d.declaration()
                elif not d.is_function and d.start in blanked.get(unit, ()):
                    for k in range(d.start, d.end):
                        keep[k] = ""
            src = (pathlib.Path(tree_root) / unit).resolve()
            # (the line directive stands for the source's line 0: the unit's first line follows it as its line 1)
            # (the module's headers first: the tree's own headers they name by an include_alias are found)
            text = "".join(f'#include "{pathlib.Path(h).as_posix()}"\n' for h in headers) + \
                f'#line 1 "{src.as_posix()}"\n' + "\n".join(keep) + "\n"
            path = out_dir / unit
            path.parent.mkdir(parents=True, exist_ok=True)
            if not path.exists() or path.read_text(encoding="latin-1") != text:
                path.write_text(text, encoding="latin-1")
            written[unit] = (path, [ROOT / "src" / pathlib.PurePosixPath(unit).parent, src.parent], text)
        todo = [u for u in written if last.get(u, (None,))[0] != written[u][2]]
        with concurrent.futures.ThreadPoolExecutor(jobs) as ex:
            for u, result in zip(todo, ex.map(lambda u: compile_ir(*written[u][:2], u), todo)):
                last[u] = (written[u][2], *result)
                written[u][0].with_suffix(".log").write_text(result[1])
                if not result[0]:   # (the last refusal of each unit, for whoever reads why)
                    written[u][0].with_suffix(".refused.log").write_text(result[1])
        changed = False
        root_keys = set(roots.values())

        def drop(key, why):
            """A definition that cannot come: the marked functions that need it are left out."""
            todo_, seen = [(key, why)], set()
            while todo_:
                k, w = todo_.pop()
                if k in seen:
                    continue
                seen.add(k)
                for decorated, root in roots.items():
                    if root == k and decorated not in left_out:
                        left_out[decorated] = w
                if k not in root_keys:
                    dropped[k] = w
                for p in parents.get(k, ()):
                    todo_.append((p, w if k in root_keys else f"aoc-only-callee: {k[1]} ({w})"))
        # the rules read from the texts
        for key in list(parents):
            why = text_rule(key)
            if why:
                drop(key, why)
                changed = True
        if changed:
            continue
        for unit in written:
            _, ok, log, ir = last[unit]
            if ok:
                continue
            lines, defs = tree.units[unit]
            errors = []
            included_at = None   # (the unit's #include line of the header an error is in, as the compiler names it)
            for l in log.split("\n"):
                m = INCLUDED_FROM.match(l.strip())
                if m:
                    if included_at is None and \
                            pathlib.PurePath(m.group(1).replace("\\", "/")).name == pathlib.PurePosixPath(unit).name:
                        included_at = int(m.group(2)) - 1
                    continue
                m = DIAGNOSTIC.match(l.strip())
                if not m:
                    continue
                own = pathlib.PurePath(m.group(1).replace("\\", "/")).name == pathlib.PurePosixPath(unit).name
                if m.group(3) == "note":
                    if errors:
                        errors[-1][2].append(m.group(4))
                elif own:
                    errors.append((int(m.group(2)) - 1, m.group(4), []))
                elif included_at is not None:   # (an error in a header of the tree's the unit includes: its line)
                    errors.append((included_at, m.group(4), []))
                if m.group(3) != "note":
                    included_at = None
            if not errors:
                raise SystemExit(f"{unit}: it does not compile, and not in its own lines:\n{log[-3000:]}")
            failed = {}   # a definition's name -> its errors, in their order
            for at, message, notes in errors:
                owner = next((d for d in defs if d.start <= at < d.end), None)
                if owner is None:   # a loose line (an #include): left out as a statement
                    owner = Definition(at, at + 1, "", False)
                    defs.append(owner)
                    defs.sort(key=lambda d: d.start)
                if owner.is_function:
                    failed.setdefault(owner.name, []).append((message, notes))
                elif owner.start not in blanked.setdefault(unit, set()):
                    blanked[unit].add(owner.start)
                    # (why, for whoever reads the record: the statement's first line and the compiler's error)
                    blanked_why.append({"unit": unit, "line": owner.start + 1,
                                        "statement": lines[owner.start].strip()[:120], "why": message})
                    changed = True
            for name, its in failed.items():
                key = (unit, name)
                if key not in parents or key in dropped or any(r == key and d in left_out for d, r in roots.items()):
                    continue
                why = classify(name, its, only, every)
                used = identifiers(tree.text(unit, name))
                # (no IR to tell whether it touches the class: it names the class, or the member)
                for cls in sorted(whole):
                    if not why and cls in used:
                        why = f"layout: {cls} ({layouts[cls]}): {its[0][0]}"
                for member in sorted(used & set(members)):
                    if not why:
                        why = f"layout: {members[member][0]}::{member} ({layouts[members[member][0]]}): {its[0][0]}"
                drop(key, why or "other: " + its[0][0])
                changed = True
        if changed:
            continue
        # every unit compiles: what each carried definition reaches
        carried_now = {d for d in roots if d not in left_out}
        defined = set()
        infos = {u: parse_ir(last[u][3]) for u in written}
        for info in infos.values():
            defined |= {n for n, f in info["functions"].items() if not f["local"]}
        for unit, info in infos.items():
            lines, defs = tree.units[unit]
            # a variable the unit defines with external linkage that the exe or the module has: its definition goes
            for n, v in info["variables"].items():
                if v["defined"] and not v["local"] and v["source"] and (n in exported or n in module_defined):
                    for d in defs:
                        if not d.is_function and d.start not in blanked.setdefault(unit, set()) and \
                                v["source"] in IDENTIFIER.findall(d.head) and not d.head.startswith("extern"):
                            blanked[unit].add(d.start)
                            changed = True
        if changed:
            continue
        for unit, info in infos.items():
            lines, defs = tree.units[unit]
            # the unit's own variables (static), and the variables of the tree's only (defined here with external
            # linkage: the tree's other units may use them too)
            statics = {v["source"] for v in info["variables"].values()
                       if v["defined"] and v["local"] and not v["constant"] and v["source"]}
            shared = {v["source"] for v in info["variables"].values()
                      if v["defined"] and not v["local"] and not v["constant"] and v["source"]}
            for n, f in info["functions"].items():
                if f["local"]:
                    continue
                key = (unit, demangled(n))
                if key not in parents or key in dropped:
                    continue
                text = tree.text(*key)
                used = identifiers(text)
                code = macro_code(unit, text)
                why = None
                reached = {n}   # (with the unit's own local functions and variables it reaches)
                lines_ir = reach_text(info, n, reached)
                body = "\n".join(lines_ir)
                # (the class in its IR, or in that of the inline and local functions it reaches)
                for cls in sorted(whole):
                    if touches(cls, body):
                        why = f"layout: {cls} ({layouts[cls]}), touched in its IR"
                        break
                for member in sorted(used & set(members)):
                    for owner in members[member]:
                        if not why and touches(owner, body):
                            why = f"layout: {owner}::{member} ({layouts[owner]}), its class touched in its IR"
                for v in sorted(set(IDENTIFIER.findall(code)) & set(values)):
                    for owner, is_array, where in values[v]:
                        if not why and owner and is_array and indexes_or_sizes(v, code) and touches(owner, body):
                            why = f"constant: {v} ({where})"
                # (the inline functions of the exe's headers it reaches: the exe's text, with the exe's values)
                for r in sorted(reached):
                    q = demangled(r) if r in info["functions"] else None
                    for inline in header_functions().get(q, ()) if not why else ():
                        found = constant_rule(expanded(inline, header_macros()), class_of(q), values)
                        if found:
                            why = f"{found}, through {q} of the exe's headers"
                            break
                for leaf in sorted(reach(info, n, exported=exported)):
                    if why:
                        break
                    v = info["variables"].get(leaf)
                    if leaf in exported:
                        if v is not None and not v["imported"]:
                            why = f"other: {demangled(leaf) or leaf}, a variable of the game, is declared without EE_DATA"
                        # (a callee the module defines itself, carried or in its own units, is the module's text:
                        # its overrides are Art of Conquest's, so a caller does not wait on it)
                        elif v is None and leaf not in carried_now and leaf not in module_defined and \
                                leaf not in defined:
                            lq = demangled(leaf) or leaf
                            found = tree.find(lq, unit)
                            # (of overloads, the one called: its argument count in the IR's declaration)
                            arity = declared_arity(last[unit][3], leaf)
                            mine = tree.text(found, lq, arity) if found else []
                            # (no text of that overload in the tree: Art of Conquest's build runs the exe's)
                            if mine and lq not in same and normalised(mine) != base_text(found, lq, arity):
                                # (a member of a class the unit defines itself, a helper of its own: its text comes
                                # from the tree with its caller, as the unit's other helpers do)
                                if found == unit and class_of(lq) in tree.local_classes(unit):
                                    if (found, lq) not in needs.setdefault(key, set()):
                                        needs[key].add((found, lq))
                                        changed = True
                                else:
                                    why = f"differing-callee: {lq} (the exe's text, which is not the tree's)"
                        continue
                    if leaf in module_defined or leaf in defined:
                        continue
                    if is_decorated(leaf):
                        if is_runtime(leaf):
                            continue   # the runtime's: the link finds them
                        lq = demangled(leaf)
                    elif leaf in tree.by_name or leaf in tree.variables:
                        lq = leaf   # a C-linkage name the tree defines
                    elif leaf in STATEFUL_RUNTIME:
                        why = (f"other: {leaf}, a function of the runtime with a state of its own that the exe does not "
                               f"export (the module's copy keeps another state)")
                        break
                    else:
                        continue   # the runtime's and the system's: the link finds them
                    # (Itanium: a class's virtual table and type information are made only by the unit of its key
                    # function, its first virtual function defined out of line, where Microsoft's are made by every
                    # unit that needs them. A class only the tree has brings its member functions' texts, the key
                    # function's among them, as a callee does)
                    if ITANIUM and v is not None and leaf[:4] in ("_ZTV", "_ZTI", "_ZTS"):
                        full = itanium_demangled(leaf) or ""
                        cls = full.split(" for ", 1)[1] if " for " in full else None
                        members = sorted(q for q in tree.by_name if cls and class_of(q) == cls)
                        if not members:
                            why = f"static: {full or leaf}, a variable neither the exe nor the module has"
                            break
                        for q in members:
                            mine_at = tree.find(q, unit)
                            if mine_at is None:
                                why = f"aoc-only-callee: {q} (no one text in the tree), for {full}"
                            elif (mine_at, q) in dropped:
                                why = f"aoc-only-callee: {q} ({dropped[(mine_at, q)]}), for {full}"
                            elif unit_refused(mine_at):
                                why = f"aoc-only-callee: {q} ({unit_refused(mine_at)}), for {full}"
                            elif (mine_at, q) not in needs.setdefault(key, set()):
                                needs[key].add((mine_at, q))
                                changed = True
                            if why:
                                break
                        if why:
                            break
                        continue
                    if v is not None:
                        why = f"static: {lq or leaf}, a variable neither the exe nor the module has"
                        break
                    found = tree.find(lq, unit) if lq else None
                    if not found:
                        why = f"aoc-only-callee: {lq or leaf} (no text in the tree)"
                    elif (found, lq) in dropped:
                        why = f"aoc-only-callee: {lq} ({dropped[(found, lq)]})"
                    elif unit_refused(found):
                        why = f"aoc-only-callee: {lq} ({unit_refused(found)})"
                    elif (found, lq) not in needs.setdefault(key, set()):
                        needs[key].add((found, lq))
                        changed = True
                # the unit's variables it uses: every definition of the unit that uses one is carried too
                for name in sorted(statics & used):
                    for other in defs:
                        if not why and other.is_function and other.name and (unit, other.name) not in parents and \
                                name in tree.uses(unit, other):
                            why = f"static: {name} (also used by {other.name}, which the module does not carry)"
                for name in sorted(shared & used):
                    for other_unit, (other_lines, other_defs) in tree.units.items():
                        for other in other_defs:
                            if not why and other.is_function and other.name and \
                                    (other_unit, other.name) not in parents and \
                                    name in tree.uses(other_unit, other):
                                why = (f"static: {name}, a variable of the tree's (also used by {other.name}, "
                                       f"{other_unit}, which the module does not carry)")
                if why:
                    drop(key, why)
                    changed = True
        if changed:
            continue
        # a marked function whose text has another signature: the module defines another name.
        # Itanium's complete constructor and destructor are aliases of the base ones in the same unit, so the
        # call's name is not itself a definition
        for decorated, key in roots.items():
            # (a function already left out: its unit may not have been written)
            if decorated in left_out:
                continue
            info = infos[key[0]]
            if decorated not in info["functions"] and itanium_alias_target(info, decorated) is None:
                left_out[decorated] = f"other: the tree's text of {key[1]} has another signature (another decorated name)"
                changed = True
        # the functions the build description names together: all of each list, or none of it
        for group in together:
            def named(decorated, key):
                return decorated in group or key[1] in group
            came = {decorated for decorated, key in roots.items() if decorated not in left_out}
            came |= {roots[d][1] for d in came}
            missing = sorted(set(group) - came)
            for decorated, key in roots.items():
                if missing and named(decorated, key) and decorated not in left_out:
                    why = next((w for d, w in left_out.items() if d == missing[0] or demangled(d) == missing[0]),
                               "not a marked function")
                    drop(key, f"together: {missing[0]} does not come ({why}), and the build description has these "
                              f"functions come together or not at all")
                    changed = True
        # the half-carried families: a carried text that meets a left-out function's other writes is left out too
        # (the two would come together or not at all: a Together group of them is the cure)
        if not changed:
            for risk in at_risk_pairs([d for d in roots if d not in left_out]):
                key = next((k for d, k in roots.items() if k[1] == risk["carried"] and d not in left_out), None)
                if key is not None and key not in dropped:
                    if risk.get("reads"):
                        drop(key, f"at-risk: it writes {risk['name']} otherwise than the exe's text, and "
                                  f"{risk['left_out']}, which runs the exe's text ({risk['why']}), reads it; a Together "
                                  f"group of the two (the reader marked) would carry them")
                    else:
                        drop(key, f"at-risk: it uses {risk['name']}, which {risk['left_out']}, left out "
                                  f"({risk['why']}), writes otherwise in the two games' texts; a Together group of the "
                                  f"two would carry them")
                    changed = True
        if not changed:
            break
    carried = sorted(n for n in roots if n not in left_out)
    at_risk = at_risk_pairs(carried)
    is_needed = {n for n, e in by_name.items() if e["kind"] == "needed"}
    left = sorted(left_out.items(), key=lambda x: demangled(x[0]) or x[0])
    record = {"carried": [{"name": n, "function": roots[n][1], "text": roots[n][0], "kind": by_name[n]["kind"]}
                          for n in carried if n not in is_needed],
              "left_out": [{"name": n, "function": demangled(n) or n, "kind": by_name[n]["kind"], "why": w}
                           for n, w in left if n not in is_needed],
              "callees": sorted(f"{u}: {q}" for (u, q) in parents if (u, q) not in root_keys),
              "needed": [{"name": n, "function": roots[n][1], "text": roots[n][0]} for n in carried if n in is_needed],
              "needed_left_out": [{"name": n, "function": demangled(n) or n, "why": w}
                                  for n, w in left if n in is_needed],
              "statements_left_out": blanked_why,
              "at_risk": at_risk}
    # (a unit an earlier round wrote that the last one does not: only its refusal is kept, for whoever reads why)
    final = {written[u][0].with_suffix("") for u in written}
    for f in sorted(out_dir.rglob("*")):
        if f.is_file() and not f.name.endswith(".refused.log") and f.parent / f.name.split(".")[0] not in final:
            f.unlink()
    return [(*written[u][:2], u) for u in sorted(written)], record


def main():
    if len(sys.argv) != 3 or sys.argv[1] != "list":
        sys.exit(__doc__.split("\n\n")[1])
    found = sorted(pathlib.Path(sys.argv[2]).glob("native/*/texts.json"))
    if not found:
        sys.exit(f"no module of {sys.argv[2]} has a build description that names a tree")
    for path in found:
        record = json.loads(path.read_text())
        print(f"{path.parent.name}: carried {len(record['carried'])}, left out {len(record['left_out'])}, "
              f"definitions they need from the tree {len(record['callees'])}")
        for e in record["carried"]:
            print(f"  carried    {e['kind']:12} {e['function']}    ({e['text']})")
        for e in record["callees"]:
            print(f"  needed     {e}")
        for e in record["left_out"]:
            print(f"  left out   {e['kind']:12} {e['function']}: {e['why']}")
        print(f"  the module's own units' callees from the tree: {len(record.get('needed', []))} carried, "
              f"{len(record.get('needed_left_out', []))} left out")
        for e in record.get("needed", []):
            print(f"  own callee {e['function']}    ({e['text']})")
        for e in record.get("needed_left_out", []):
            print(f"  not found  {e['function']}: {e['why']}")
        for e in record.get("statements_left_out", []):
            print(f"  statement  {e['unit']}:{e['line']} {e['statement']}: {e['why']}")


if __name__ == "__main__":
    main()
