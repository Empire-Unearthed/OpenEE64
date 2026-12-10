"""The build's modules, targets and compile jobs.

Units come from link/<module>/units.txt (in link order), or every .cpp of the module's source folder when the module
has no unit list; each compiles with its module's flags (ee.MODULE_FLAGS) or its own `// UNIT-FLAGS:` line. Library
code built from source (LIB_UNITS: the PKWARE DCL implode/explode, dmusic, cgltf and stb_image for the engine,
miniaudio for the mixer)
is compiled with the modules that link it.
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from ee import LINK_DIR, MODULE_FLAGS, ROOT, aoc_units, module_units

# Every module is linked into the one exe (no DLLs): the game, its image libraries, the engine with libjpeg, and the
# plug-ins (TCP protocol, mixer, Default random maps, the DX7 T&L renderer), registered in PIMModule.cpp.
MODULES = ["tcp", "mixer", "default", "lle", "jpeg", "dx7hrtnl", "exeimg", "won", "exe"]
TARGETS = ["exe"]
TARGET_MODULES = {"exe": ["exe", "exeimg", "won", "lle", "jpeg", "tcp", "mixer", "default", "dx7hrtnl"]}
PART_OF = {m: "exe" for m in MODULES if m != "exe"}
# units a module links besides its own: the platform layer's implementation (include/platform/, src/Platform/<os>/)
# with the engine, the open model/texture formats (glTF, PNG: tools/eemodel) with the engine, and new game units that
# have no address in the original (the db text loader, ...)
PLATFORM_UNITS = ["Platform/Win32/PlatTime.cpp", "Platform/Win32/PlatThread.cpp", "Platform/Win32/PlatString.cpp",
                  "Platform/Common/PlatConfig.cpp", "Platform/Win32/PlatFile.cpp", "Platform/Win32/PlatPath.cpp",
                  "Platform/Win32/PlatSocket.cpp", "Platform/Win32/PlatMessage.cpp",
                  "Platform/Win32/PlatLibrary.cpp",
                  # the window, its events and input (SDL3; docs/PORT.md step 4.3)
                  "Platform/SDL/PlatWindow.cpp", "Platform/SDL/PlatCursor.cpp",
                  # text (stb_truetype) with the fonts built in (docs/PORT.md step 4.5)
                  "Platform/Common/PlatFont.cpp", "Platform/Common/PlatFontData.c"]
OPEN_FORMAT_UNITS = ["Low-Level Engine/Graphics Engine/GEOpenFormats.cpp",
                     "Low-Level Engine/Graphics Engine/GEOpenFormatsFile.cpp",
                     # a texture with layers laid on it (lle/GETextureLayers.h)
                     "Low-Level Engine/Graphics Engine/GETextureLayers.cpp"]
# the general MIDI instruments of the music, built in (EE.sf2 next to the unit)
MUSIC_UNITS = ["Low-Level Engine/Sound Engine/SEGeneralMIDI.c"]
# the widescreen layout (DEVIATIONS.md): the engine's part; the HUD's rules are with the game's units below
LAYOUT_UNITS = ["Low-Level Engine/User Interface/UIAnchor.cpp"]
EXTRA_UNITS = {"lle": PLATFORM_UNITS + OPEN_FORMAT_UNITS + MUSIC_UNITS + LAYOUT_UNITS,
               "exe": ["Empire Earth/Database/EEDataText.cpp", "Empire Earth/Database/EEDataTextFile.cpp",
                       # the mods (include/ee/EEModManager.h): the Mods folder, the tables as the mods change them,
                       # their scripts and Lua itself (src/ThirdParty/lua, built by EEModLua.cpp)
                       "Empire Earth/Mods/EEModManager.cpp", "Empire Earth/Mods/EEModTable.cpp",
                       "Empire Earth/Mods/EEModDatabase.cpp", "Empire Earth/Mods/EEModScript.cpp",
                       "Empire Earth/Mods/EEModLua.cpp", "Empire Earth/Mods/EEModSaveBlock.cpp",
                       "Empire Earth/Mods/EEModSettingsPage.cpp", "Empire Earth/Mods/EEModOptions.cpp", "Empire Earth/Mods/EEModEvents.cpp", "Empire Earth/Mods/EEModConfigPatch.cpp",
                       "Empire Earth/Mods/EEModNative.cpp", "Empire Earth/Mods/EEModStrings.cpp",
                       # the saved property store (include/ee/EEModProperties.h)
                       "Empire Earth/Mods/EEModProperties.cpp",
                       # a player's civilization and technologies as a mod asks them (include/ee/EEModPlayers.h)
                       "Empire Earth/Mods/EEModPlayers.cpp",
                       # what a civilization is to the mods, its tags and traits (include/ee/EEModCivilizations.h)
                       "Empire Earth/Mods/EEModCivilizations.cpp",
                       "Empire Earth/Mods/EEModCivilizationTags.cpp",
                       "Empire Earth/Mods/EEModCivilizationCategories.cpp",
                       "Empire Earth/Mods/EEModPremadeCivilizations.cpp",
                       # a unit's line of upgrades a mod declares (ee.upgrade_line; Mods/EEModDatabase.h)
                       "Empire Earth/Mods/EEModUpgradeLines.cpp",
                       # the map sizes the mods add after the game's six (include/ee/EEModMapSizes.h)
                       "Empire Earth/Mods/EEModMapSizes.cpp",
                       # the camera's shape the mods declare (include/ee/EEModCamera.h)
                       "Empire Earth/Mods/EEModCamera.cpp",
                       # what a mod reads of the game's sounds (include/ee/EEModSound.h)
                       "Empire Earth/Mods/EEModSound.cpp",
                       # what a mod adds to the game's screens (ee.ui; include/ee/EEModUI.h)
                       "Empire Earth/Mods/EEModUI.cpp",
                       # a mod's commands, sent into a tick (include/ee/EEModCommands.h)
                       "Empire Earth/Mods/EEModCommands.cpp",
                       # the classes the game makes by kind, and the mods' own (include/ee/EEClassRegistry.h)
                       "Empire Earth/Mods/EEClassRegistry.cpp",
                       # a running mod's save layout (include/ee/EEModSaveLayout.h)
                       "Empire Earth/Mods/EEModSaveLayout.cpp",
                       # a mod's own saved state, its native module's bytes (include/ee/EEModSavedState.h)
                       "Empire Earth/Mods/EEModSavedState.cpp",
                       # the mods of a game with other players (include/ee/EEModJoin.h), and the join package
                       # between a host and a player of ours (include/ee/EEModJoinWire.h, EEModJoinTransfer.h)
                       "Empire Earth/Mods/EEModJoin.cpp", "Empire Earth/Mods/EEModJoinWire.cpp",
                       "Empire Earth/Mods/EEModJoinTransfer.cpp",
                       # the files of a mod every player of a game reads alike (include/ee/EEModSync.h)
                       "Empire Earth/Mods/EEModSync.cpp", "Empire Earth/Mods/EEModSyncGame.cpp",
                       # the version text and join checksum the game presents (include/ee/EEJoinIdentity.h)
                       "Empire Earth/Communications/EEJoinIdentity.cpp",
                       # TEST ONLY: the POSIX test driver's in-process UI fixture (EE_TEST_UI; tools/harness/posix_game.py)
                       "Empire Earth/Empire Earth/EETestFixture.cpp",
                       # the unit classes' roles (include/ee/EEUnitRoles.h)
                       "Empire Earth/Units/EEUnitRoles.cpp",
                       # the language strings and their keys, generated from Language.rc and ee/EEStringIDs.h
                       # (tools/lang_strings.py)
                       "Empire Earth/Language/LanguageStrings.cpp", "Empire Earth/Language/LanguageKeys.cpp",
                       # the install's language: its code page, texts and fonts (include/ee/EELanguage.h)
                       "Empire Earth/Language/EELanguage.cpp",
                       # a unit with no code range of its own (every member was ICF-folded into another unit's)
                       "Empire Earth/Calamities/EEGlobalCalamityClass.cpp",
                       "Empire Earth/User Interface Thread/EEUIAnchorRules.cpp",
                       # the rasterizer's effects from config.ini's [Graphics] (include/ee/EEGraphicsEffects.h)
                       "Empire Earth/Empire Earth/EEGraphicsEffects.cpp",
                       # the game options' choices of both set-up screens (include/ee/EEGameOptionChoices.h)
                       "Empire Earth/Empire Earth/EEGameOptionChoices.cpp",
                       # the scenario editor's band of the mods' rows above a tab's bottom panel
                       # (include/ee/EESEPanelBand.h)
                       "Empire Earth/Scenario Editor/EESEPanelBand.cpp"]}


def _won_extra_units():
    """The WON library's units that no unit list names (link/won/units.txt lists the ones with an original address;
    the lobby glue, WONLobby/GameCode, is in the exe's list): every other .cpp under src/Empire Earth/WONAPI."""
    listed = {p.resolve() for mod in ("won", "exe") for _, _, p in module_units(mod)}
    won = ROOT / "src" / "Empire Earth" / "WONAPI"
    return [p.relative_to(ROOT / "src").as_posix() for p in sorted(won.rglob("*.cpp"))
            if p.resolve() not in listed and p.name not in WON_NOT_LINKED]


# the WON GUI toolkit's Win32/GDI backend (link/won/units.txt lists it): replaced on every OS by the backend on the
# platform layer (WONGUI/Plat*.cpp, include/ee/wonapi/WONLobbyPlatform.h; docs/PORT_LEARNINGS.md "The WON library from
# source")
WON_REPLACED = {"MSWindowManager.cpp", "MSWindow.cpp", "MSGraphics.cpp", "MSNativeImage.cpp", "MSRawImage.cpp",
                "MSFont.cpp", "DisplayContext.cpp", "BMPDecoderPlatform.cpp", "Clipboard.cpp", "MSSound.cpp"}
# WONAPI sources not linked: a reconstruction whose every function the original unit StringParser.cpp already defines
# (same bodies; linking both is a duplicate symbol); WON SDK sources the original exe did not contain and nothing
# references (the GameSpy query/report support, the Win32 open/save file dialog, the Winsock event-driven socket
# thread backends: the game runs WON's polling SocketThreadSimple; WinSkin, the Windows desktop-theme reader)
WON_NOT_LINKED = {"StringParserFormat.cpp", "GameSpySupport.cpp", "MSFileDialog.cpp", "SocketThreadWinsock2.cpp",
                  "SocketThreadEx_Windows.cpp", "WinSkin.cpp"}


EXTRA_UNITS["won"] = _won_extra_units()
LIB_UNITS = {"miniaudio": "ThirdParty/miniaudio/miniaudio.c", "pl_mpeg": "ThirdParty/pl_mpeg/pl_mpeg.c",
             "implode": "ThirdParty/pkdcl/implode.c", "explode": "ThirdParty/pkdcl/explode.c",
             "cgltf": "ThirdParty/cgltf/cgltf.c", "stb_image": "ThirdParty/stb_image/stb_image.c"}
# dmusic (DirectMusic reimplementation, src/ThirdParty/dmusic): every source (the POSIX thread file is empty on Windows)
_DMUSIC = sorted(p for p in (ROOT / "src" / "ThirdParty" / "dmusic").rglob("*.c"))
LIB_UNITS.update({"dmusic-" + p.relative_to(ROOT / "src" / "ThirdParty" / "dmusic").with_suffix("").as_posix()
                  .replace("/", "-"): p.relative_to(ROOT / "src").as_posix() for p in _DMUSIC})
LIB_MEMBERS = {"mixer": ["miniaudio"], "dx7hrtnl": ["pl_mpeg"], "lle": ["implode", "explode", "cgltf", "stb_image"] + sorted(
    n for n in LIB_UNITS if n.startswith("dmusic-"))}
LANGUAGE_RC = pathlib.PurePosixPath("Empire Earth/Language/Language.rc")
EXE_RC = ROOT / "src" / "Empire Earth" / "EE-AOC.rc"


def rel_src(path):
    p = pathlib.Path(path).resolve()
    if not p.is_relative_to(ROOT / "src"):
        raise SystemExit(f"{path} is not under src/")
    return pathlib.PurePosixPath(p.relative_to(ROOT / "src").as_posix())


def jobs_for(mod):
    """[(module, source, flags)] of a module's units (and the shared extra units it links)."""
    paths = [p for _, _, p in module_units(mod)] + [ROOT / "src" / rel for rel in EXTRA_UNITS.get(mod, [])]
    if mod == "won":
        paths = [p for p in paths if p.name not in WON_REPLACED]
    paths += aoc_units(mod)
    for p in paths:
        if not p.exists():
            sys.exit(f"{mod}: unit {p} does not exist")
    return [(mod, p, MODULE_FLAGS[mod]) for p in paths]


def lib_jobs(mods):
    """[("lib", source, flags)] of the library members the modules link."""
    return [("lib", ROOT / "src" / LIB_UNITS[n], MODULE_FLAGS[m]) for m in mods for n in LIB_MEMBERS.get(m, [])]


def obj_path(out, job):
    return pathlib.Path(out) / "obj" / job[0] / rel_src(job[1]).with_suffix(".obj")
