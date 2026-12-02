"""The languages Empire Earth was translated to, as the installer and the data tools name them (ee/EELanguage.h is
the game's side): each one's tag (the Empire Earth Community setup program's component, language\\<tag>), its
Windows language id (the game's Language\\<id>.txt), its name in itself, its Windows ANSI code page and, for Korean
and Chinese, the Noto Sans CJK font (its region's subset, tools/fetch_posix.py cjk) the game draws its
characters with.

Also what a Language.dll's text is in (its strings' own language tags are not to be trusted: the community's German,
French, Spanish, Italian and Polish translations are tagged US English), and the language of the system the
installer runs on. Standard library only: the installer's own process imports it.
"""
import collections
import os
import pathlib
import re
import struct
import subprocess
import sys

Language = collections.namedtuple("Language", "tag id name codepage font")

LANGUAGES = [
    Language("en", 0x0409, "English", 1252, None),
    Language("de", 0x0407, "Deutsch", 1252, None),
    Language("es", 0x0C0A, "Español", 1252, None),
    Language("fr", 0x040C, "Français", 1252, None),
    Language("it", 0x0410, "Italiano", 1252, None),
    Language("pl", 0x0415, "Polski", 1250, None),
    Language("pt_BR", 0x0416, "Português (Brasil)", 1252, None),
    Language("ru", 0x0419, "Русский", 1251, None),
    Language("ko", 0x0412, "한국어", 949, "NotoSansKR"),
    Language("zh_CN", 0x0804, "简体中文", 936, "NotoSansSC"),
    Language("zh_TW", 0x0404, "繁體中文", 950, "NotoSansTC"),
]
ENGLISH = LANGUAGES[0]
_BY_TAG = {lang.tag.lower(): lang for lang in LANGUAGES}
_BY_ID = {lang.id: lang for lang in LANGUAGES}
CODECS = {1250: "cp1250", 1251: "cp1251", 1252: "cp1252", 936: "gbk", 949: "cp949", 950: "cp950"}
FONT_WEIGHTS = ("Regular", "Bold")   # (a CJK font's files: <font>-<weight>.otf)


def by_tag(tag):
    """-> the language of a tag (en, pt_BR; any letter case, - for _), None for none of them"""
    return _BY_TAG.get((tag or "").replace("-", "_").lower())


def by_id(language_id):
    """-> the language of a Windows language id: its own, else the one of its primary language (Chinese: of its
    script), None for none of them"""
    if language_id in _BY_ID:
        return _BY_ID[language_id]
    primary, sub = language_id & 0x3FF, language_id >> 10
    if primary == 0x04:
        return by_tag("zh_CN" if sub in (2, 4) else "zh_TW")
    for lang in LANGUAGES:
        if lang.id & 0x3FF == primary:
            return lang
    return None


def codec(lang):
    """-> the Python codec of a language's code page"""
    return CODECS[lang.codepage]


def encode(text, lang):
    """the game's text of a string, in the language's code page ('?' for a character it lacks)"""
    return text.encode(codec(lang), errors="replace")


# ---- a Language.dll's strings

def dll_blocks(path):
    """A Windows module's RT_STRING resources -> {language id: {block: {string id: text}}}: each block of 16 strings
    in each language it has (an empty string included, as LoadString finds it missing)"""
    data = pathlib.Path(path).read_bytes()
    if data[:2] != b"MZ":
        raise ValueError(f"{path}: not a Windows module")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError(f"{path}: not a Windows module")
    sections, optional = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    magic = struct.unpack_from("<H", data, pe + 24)[0]
    directory = pe + 24 + (96 if magic == 0x10B else 112) + 2 * 8   # (the resource directory's entry)
    rva = struct.unpack_from("<I", data, directory)[0]
    table = pe + 24 + optional
    for i in range(sections):
        vsize, vaddr, raw_size, raw = struct.unpack_from("<IIII", data, table + 40 * i + 8)
        if vaddr <= rva < vaddr + max(vsize, raw_size):
            root = raw + rva - vaddr
            break
    else:
        raise ValueError(f"{path}: no resources")

    def entries(at):
        named, ids = struct.unpack_from("<HH", data, root + at + 12)
        for k in range(named + ids):
            yield struct.unpack_from("<II", data, root + at + 16 + 8 * k)

    out = {}
    for kind, offset in entries(0):
        if kind != 6 or not offset & 0x80000000:
            continue
        for block, offset2 in entries(offset & 0x7FFFFFFF):
            if not offset2 & 0x80000000:
                continue
            for language, offset3 in entries(offset2 & 0x7FFFFFFF):
                data_rva, _ = struct.unpack_from("<II", data, root + offset3)
                q = root + data_rva - rva
                texts = out.setdefault(language, {}).setdefault(block, {})
                for k in range(16):
                    n = struct.unpack_from("<H", data, q)[0]
                    texts[((block - 1) << 4) | k] = data[q + 2:q + 2 + 2 * n].decode("utf-16-le")
                    q += 2 + 2 * n
    return out


def dll_texts(path):
    """-> {string id: text} of a Language.dll, each block in the first language it has (empty strings left out)"""
    strings = {}
    for blocks in dll_blocks(path).values():
        for block_texts in blocks.values():
            for sid, text in block_texts.items():
                if text and sid not in strings:
                    strings[sid] = text
    return strings


# ---- what language a text is in

# the commonest short words of each Latin-script translation, and the letters only it has of them
_WORDS = {
    "en": "the of and to you your is are with this for be can not",
    "de": "der die das und ist nicht sie mit ein eine zu den für von auf werden",
    "es": "el los las del que y para por una con no es se su al",
    "fr": "le la les des du et est une pour vous pas dans sur au ne",
    "it": "il della di che per non una con sono gli le del al delle è",
    "pl": "i w nie się na z jest do to że jednostki lub oraz",
    "pt_BR": "o os do da dos das que para não uma com você em ao",
}
_LETTERS = {"de": "äöüß", "es": "ñ¿¡", "fr": "çœêè", "it": "ìò", "pl": "ąęłńśźżć", "pt_BR": "ãõ"}
# characters of the Chinese words a game's text has many of, in their simplified and in their traditional form
_SIMPLIFIED = "国这们个时为说对会来过还没后发现动经问长门车东书马见风开关战军单级资队击伤"
_TRADITIONAL = "國這們個時為說對會來過還沒後發現動經問長門車東書馬見風開關戰軍單級資隊擊傷"


def detect(texts, tagged=None):
    """-> the language (of LANGUAGES) a collection of texts is in: by their script (Hangul, Chinese characters,
    Cyrillic), the simplified or traditional forms of Chinese characters (or the strings' tag, when it is Chinese), and
    among the Latin-script ones by their commonest words and own letters"""
    text = " ".join(texts)
    scripts = collections.Counter()
    for ch in text:
        if ch.isalpha():
            if "가" <= ch <= "힣" or "ᄀ" <= ch <= "ᇿ" or "㄰" <= ch <= "㆏":
                scripts["hangul"] += 1
            elif "一" <= ch <= "鿿":
                scripts["han"] += 1
            elif "Ѐ" <= ch <= "ӿ":
                scripts["cyrillic"] += 1
            else:
                scripts["latin"] += 1
    script = scripts.most_common(1)[0][0] if scripts else "latin"
    if script == "hangul":
        return by_tag("ko")
    if script == "han":
        if tagged is not None and tagged & 0x3FF == 0x04:
            return by_id(tagged)
        simplified = sum(text.count(ch) for ch in _SIMPLIFIED)
        traditional = sum(text.count(ch) for ch in _TRADITIONAL)
        return by_tag("zh_TW" if traditional > simplified else "zh_CN")
    if script == "cyrillic":
        return by_tag("ru")
    words = collections.Counter(re.findall(r"[^\W\d_]+", text.lower()))
    scores = {}
    for tag, common in _WORDS.items():
        scores[tag] = sum(words[w] for w in common.split())
        scores[tag] += 5 * sum(text.lower().count(ch) for ch in _LETTERS.get(tag, ""))
    return by_tag(max(scores, key=scores.get))


def dll_language(path):
    """-> the language of a Language.dll's text (detect), None when it is no module with strings"""
    try:
        blocks = dll_blocks(path)
    except (OSError, ValueError, struct.error):
        return None
    if not blocks:
        return None
    tagged = max(blocks, key=lambda language: len(blocks[language]))
    texts = [t for b in blocks.values() for block_texts in b.values() for t in block_texts.values() if t]
    return detect(texts, tagged)


def folder_language(folder):
    """-> the language of a game folder's Language.dll (detect), None without one"""
    for p in pathlib.Path(folder).iterdir() if pathlib.Path(folder).is_dir() else ():
        if p.name.lower() == "language.dll" and p.is_file():
            return dll_language(p)
    return None


# ---- the system's language

def _windows_language():
    import ctypes
    return by_id(ctypes.windll.kernel32.GetUserDefaultUILanguage())


def _macos_language():
    # (the order of the system's Language & Region settings; an app opened from the Finder has no LANG)
    try:
        out = subprocess.run(["defaults", "read", "-g", "AppleLanguages"], capture_output=True, text=True,
                             timeout=5).stdout
    except (OSError, subprocess.SubprocessError):
        return None
    for name in re.findall(r'"?([A-Za-z]{2,3}(?:-[A-Za-z0-9]+)*)"?', out):
        lang = _from_locale_name(name)
        if lang is not None:
            return lang
    return None


def _from_locale_name(name):
    """-> the language of a locale's name (ru_RU.UTF-8, pt-BR, zh-Hant-TW, zh_HK), None for one of none of them"""
    name = name.split(".")[0].split("@")[0].replace("-", "_")
    parts = name.split("_")
    base = parts[0].lower()
    if base == "zh":
        rest = [p.lower() for p in parts[1:]]
        traditional = "hant" in rest or any(r in ("tw", "hk", "mo") for r in rest)
        return by_tag("zh_TW" if traditional else "zh_CN")
    if base == "pt":
        return by_tag("pt_BR")
    return by_tag(base)


def _posix_language():
    for var in ("LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"):
        value = os.environ.get(var, "")
        for name in value.split(":"):
            if name and name not in ("C", "POSIX"):
                lang = _from_locale_name(name)
                if lang is not None:
                    return lang
                if var != "LANGUAGE":
                    return None   # (the first one set decides, as setlocale reads them)
    return None


def system_language():
    """-> the language (of LANGUAGES) the system shows its own text in, English when it is none of them"""
    try:
        if sys.platform == "win32":
            lang = _windows_language()
        elif sys.platform == "darwin":
            lang = _macos_language() or _posix_language()
        else:
            lang = _posix_language()
    except Exception:   # (a convenience: the player picks the language anyway)
        lang = None
    return lang or ENGLISH


if __name__ == "__main__":
    for arg in sys.argv[1:] or ["."]:
        p = pathlib.Path(arg)
        lang = folder_language(p) if p.is_dir() else dll_language(p)
        print(f"{arg}: {lang.tag if lang else 'no Language.dll'}")
    print(f"system: {system_language().tag}")
