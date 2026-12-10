// EEModNative: a mod's native module, its C++ code in a library the game loads (new unit, not in the original game;
// Mods/EEModNative.cpp).
//
// A mod names its module in its mod.ini (ee/EEModManager.h):
//
//     [Mod]
//     Native = MyMod                the module MyMod.dll in the mod's folder (Linux: MyMod.so, macOS: MyMod.dylib)
//
// The modules load as the mods start (EEModDatabase::Start): after the mod list is read and before any mod's script
// runs, every running mod's module in load order, on the game's main thread, before the game's own data is loaded.
// The game calls each module's EEModMain once, with what it may do (EEModHost) and its mod (an EEMod the game holds for
// the module: a copy of the running mod as the module started, which never moves and outlives its mod's leaving; the
// one the module names to the host from then on), and never unloads it. A module that
// is missing, cannot be loaded, has no EEModMain, whose EEModMain fails or
// registered a table of its own that is not there (ee/EEModTables.h: looked up as EEModMain returns, in the mod's Data
// folder and on the game's path) takes its mod out of the running mods for this start, and the mods that require it
// (EEModManager::LeaveOut):
// Mods\mods.log and a message say why, its Data folders are not searched and its scripts do not run. Unlike a
// script's failure, this can happen on one machine and not on another with the same mods, so such a mod counts in
// neither the mods' checksum nor the saved game's mods block: a game whose other players run it refuses this one as
// any mismatch. A module that loads counts in both as its mod does, by the mod's id and version (its file is not
// read).
//
// What a module may do, and when (the game holds a module to the first three; the host checks the last):
//   - Nothing outside EEModMain: its static initialisers make only its own objects, and touch nothing of the game's.
//     A module is loaded before its mod can be taken out, and it stays loaded after.
//   - EEModMain changes the game only through EEModHost (what the host will let it register: a handler, a class, a
//     slot), never by writing the game's variables or tables itself.
//   - EEModMain gives anything but 0 only before its first registration. Each registration names its EEMod, so that
//     the registrations of a mod left out later are dropped with it (EEModDropRegistrations, ee/EEModManager.h).
//     What a module registers so far: its handlers of the events (mOn, ee/EEModEvents.h), its classes
//     (mRegisterClass, ee/EEClassRegistry.h), the readers of its own tables (mRegisterClass with gModTableReaders,
//     ee/EEModTables.h), its fields of the saved property store (mDeclareProperty, ee/EEModProperties.h), its
//     mod's save layout (mRegisterSaveLayout, ee/EEModSaveLayout.h), its categories of civilization upgrades
//     (mAddCivilizationCategory, ee/EEModCivilizations.h), the writer and the reader of its own saved state
//     (mKeepSavedState, ee/EEModSavedState.h), its map sizes (mAddMapSize, ee/EEModMapSizes.h) and its camera's
//     shape (mSetCameraShape, ee/EEModCamera.h). Its overrides of the game's marked functions are no call: the
//     module defines them, its build lists them, and the game sets them once EEModMain succeeded
//     (ee/EEModOverride.h).
//   - The scenario editor's controls, band rows and keys of a mod (ee/EEModUI.h, "the scenario editor") are not
//     registrations: they are made by the module's handlers of the editor's made events each time the editor opens
//     (EEUIFScenarioEditor::AddBandRow, AddModControl, AddBeside, AddTriggerEvent, AddModHotKey), and refused and
//     logged at any other time; its closed events delete what the module made itself, which the editor took from
//     the form first. Asked at any time: EEUIFScenarioEditor::NewControlID, FindModControl, FindBandRow, and
//     EEModResumeEditorCreateMap (ee/EEModEvents.h). Each of these that takes an
//     EEMod takes the module's own, the one its EEModMain was given (kept for its handlers, as for the host's calls).
//     An example: ee/EEModEvents.h, the scenario editor's events.
//   - Every one of these registrations is made only from EEModMain, on the game's main thread as the mods start: one
//     asked at any other time (from a handler, from a thread of the module's) is refused and logged, as the game's
//     other threads read what was registered without a lock, and the game would change on one machine's schedule.
//
// A mod left out, by what failed:
//   - its module (above), or the module of a mod it requires: EEModManager::LeaveOut takes it out of the running
//     mods, with the running mods that require it, each logged NOT RUNNING.
//   - its script, or the script of a mod it requires: EEModDatabase::RunScripts marks it failed, and with it the
//     running mods that require it (EEModManager::FindRequirers, the mods LeaveOut takes out with a mod), each
//     logged NOT RUNNING; its scripts do not run any more, and the tables are made again without them. It stays in
//     the list of the running mods, marked failed (EEModDatabase::GetFailure).
// What is left of such a mod, the same both ways where the mod is gone:
//   - its handlers of the events: dropped, its native module's and its scripts' (EEModDropRegistrations; a failed
//     script's state is closed, and the scripts that run again make the other mods' handlers again);
//   - its classes (ee/EEClassRegistry.h): dropped; the kinds are the game's own again, or an earlier mod's;
//   - its overrides of the game's marked functions (ee/EEModOverride.h): dropped; what lay under them again;
//   - the writer and the reader of its own saved state (ee/EEModSavedState.h): dropped; neither is called again, and
//     a save holds no bytes of the mod;
//   - what its module asks of EEModHost after that: refused (mOn, mRegisterClass, mRegisterSaveLayout and
//     mKeepSavedState log it and register nothing; mDeclareProperty declares nothing; mGetSetting answers as for a
//     mod that has no such setting; mCountSyncedFiles answers -1); mLog still writes its line;
//   - its Data folders, its own and those its script chose (ee.mod.use): not searched (EEModAddDataDirectories);
//   - its Config folders, the same ones: not read (EEModManager::PatchConfigText, FindConfigFile);
//   - the key it keeps for the lobby (Mods\<folder>.ini's [Lobby]): not given (EEModGetLobbyKey);
//   - its entry on the Mods page and its Mods\<folder>.ini: kept both ways, as the player's list is (a start does
//     not change the list);
//   - the mods' checksum: a mod its module left out counts in it no more, as it can fail on one machine and not on
//     another with the same mods, so a game whose other players run it refuses this one. A mod its script failed
//     still counts, as it did: a script fails alike on every machine with the same mods, and a player without the
//     mod is refused as by any other mod;
//   - the saved game's mods block: the same as the mods' checksum (left out by its module: not in it; by its script:
//     in it, as it was).
// A module whose mod was left out either way stays loaded.
//
// A module is built for one build of the game (tools/build.py --native-mod <the mod's folder>), with the flags of
// the game's own units and EE_MOD_NATIVE. It is not tied to that build: nothing checks which build
// loads it, and it reaches the game by the names of its functions and variables. It is linked against the program (on Windows the program's import
// library): the game's classes, functions and variables are the program's own, and so are the heap and the open
// files (malloc, free, new, delete, fopen, fprintf ... are the program's), so memory and a FILE* cross between the
// module and the game both ways. Not shared on Windows (tools/game_exports.py): the module's own stdin, stdout and
// stderr (its stdio table's start is its own: a module's printf does not reach the game's stdout), and the table of
// low-level file handles (a handle number of the game's, from _open or _fileno of a FILE* the game opened, means
// nothing to the module's _read, _write or _get_osfhandle). A variable of the game the module reads or writes is
// declared EE_DATA (ee/EEModData.h). On Windows a module reaches the program by its file name: the program has to
// run under the name it was built as (Empire Earth.exe).
#ifndef EE_MODNATIVE_H
#define EE_MODNATIVE_H

#include "ee/EEClassRegistry.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModEvents.h"
#include "ee/EEModProperties.h"
#include "ee/EEModSavedState.h"

class EEMod;

// What a native module may do, given to its EEModMain: what a later registration of a module goes through. A module
// may be loaded by another build of the game than the one it was built for: nothing checks that they agree on this struct.
struct EEModHost {
    // inFunction, the module's function of the event inEvent's own type (ee/EEModEvents.h: EEModUnitKilledFunction
    // for "unit_killed" ...), cast to EEModFunction, called each time the game announces the event, after the
    // handlers of the mods before inMod and those inMod registered before -> false when there is no such event, when
    // inMod was left out or the call is not from its EEModMain (above), or when inMod is not the EEMod the game gave a
    // module (its EEModMain's)
    bool (*mOn)(const EEMod& inMod, const char* inEvent, EEModFunction inFunction);
    // A line into Mods\mods.log, after the mod's folder name; nothing when inMod is not the EEMod the game gave a module
    void (*mLog)(const EEMod& inMod, const char* inText);
    // The mod's setting inKey as it stands (EEModManager::GetSetting), at most inSize - 1 bytes of it into outText ->
    // its whole length; 0 when the mod has no such setting, was left out (above) or inMod is not the EEMod the game
    // gave a module
    unsigned long (*mGetSetting)(const EEMod& inMod, const char* inKey, char* outText, unsigned long inSize);
    // The module's function for the kind inKind of the registry ioRegistry (ee/EEClassRegistry.h; inName where the
    // registry asks by name, else NULL), registered for the mod: over the game's own and every earlier mod's;
    // nothing when inMod was left out or the call is not from its EEModMain (above), or inMod is not the EEMod the
    // game gave a module. EEModRegisterClass (below) gives the function in the registry's own form.
    void (*mRegisterClass)(const EEMod& inMod, EEClassRegistry& ioRegistry, long inKind,
                           EEClassRegistry::Function inFunction, const char* inName);
    // A field of the saved property store declared for inMod (ee/EEModProperties.h): on inOn (kModPropertyGame,
    // kModPropertyPlayer, kModPropertyUnit), named inName, of the type inType (kModPropertyWhole, kModPropertyNumber,
    // kModPropertyYesNo), its default inDefault (true / false as 1 / 0) -> its number for mGetProperty and
    // mSetProperty; -1 when it is refused (logged: the call is not from inMod's EEModMain (above), inMod was left out,
    // is cosmetic, declared the name already ...)
    long (*mDeclareProperty)(const EEMod& inMod, long inOn, const char* inName, long inType, double inDefault);
    // The value of inMod's field inField for inOwner (a player's number, a unit's id: mPlayerID, mUnitID; 0 for the
    // game), its default when none was set; 0 for a field that is not inMod's, or when inMod is not the EEMod the game
    // gave a module (logged)
    double (*mGetProperty)(const EEMod& inMod, long inField, long inOwner);
    // The value set -> false when it is refused (logged: a value the field's type does not take, a field that is not
    // inMod's, an owner other than 0 for a field of the game, a handler that is not the simulation's:
    // EEModIsOutsideSimulation, ee/EEModEvents.h; inMod is not the EEMod the game gave a module)
    bool (*mSetProperty)(const EEMod& inMod, long inField, long inOwner, double inValue);
    // The mod's save layout, the version inMinorVersion above the game's own (ee/EEModSaveLayout.h): while the mod
    // runs the game writes it, and takes a save of it whose mods block names the mod. It is only the number every
    // Load and Save is given: the mod's code reads and writes by it in the classes the mod registered
    // (mRegisterClass: its own kinds, and its class for a kind of the game's whose record it adds to); records a mod
    // adds to the game's classes made by no kind need its overrides of their Load and Save (the marked ones,
    // ee/EEModOverride.h). inReadsFilesWithNoBlock: the files of a version above the game's own and not above
    // inMinorVersion that carry no mods block are the mod's too, and are taken while it runs (the files of another
    // program that writes this layout: a saved game, a scenario, a campaign) -> false when inMod was left out or the
    // call is not from its EEModMain (above), is cosmetic (a cosmetic mod puts nothing in a saved game), the version
    // is not above the game's own or another mod's layout stands. inOriginalEpochCount: the epoch count of the original
    // game whose layout it is (a saved option's "random epoch" value; a mod of no original game's layout: the game's)
    bool (*mRegisterSaveLayout)(const EEMod& inMod, unsigned long inMinorVersion, bool inReadsFilesWithNoBlock,
                                unsigned long inOriginalEpochCount);
    // The id of the string of the key inKey (Mods/EEModStrings.cpp: the game's string or a mod's new one) -> -1 when
    // there is none. A module gives its texts in its mod's Strings file, as the mod's scripts do. A game's string has
    // its id always; a mod's new string has one only once the mods' scripts have run (EEModDatabase::RunScripts, after
    // EEModMain), and may have another after they run again (a mod's script failed): a module asks for it where it
    // uses it (in a handler), never keeps one from EEModMain.
    long (*mFindString)(const char* inKey);
    // A category of civilization upgrades the mod adds to the Civilization Builder's (ee/EEModCivilizations.h: its
    // record made, and its levels applied, by the module's functions) -> false when it is refused (logged: the call is
    // not from inMod's EEModMain (above), inMod was left out or is cosmetic, the category has no name or function)
    bool (*mAddCivilizationCategory)(const EEMod& inMod, const EEModCivilizationCategory& inCategory);
    // The mod's own saved state (ee/EEModSavedState.h): inWrite gives the module's bytes each time a game is saved,
    // kept in the mod's entry of the save's mods block, and inRead is given them back, or NULL and 0 when the file
    // holds none of the mod, once for every file the game loads -> false when it is refused (logged: the call is
    // not from inMod's EEModMain (above), inMod was left out or is cosmetic (a cosmetic mod puts nothing in a saved
    // game), a function is NULL, the mod registered its two already)
    bool (*mKeepSavedState)(const EEMod& inMod, EEModWriteStateFunction inWrite, EEModReadStateFunction inRead);
    // The mod's synced files of the game being made or played (mod.ini's Sync, ee/EEModSync.h: the host's in a game
    // of ours with other players, this PC's own else), the same on every PC of the game, from as the game is made
    // (an override of EEGameState::Create, a handler of game_started) until the next game -> how many; -1 when no
    // game was made since the last ended, the mod has no Sync, was left out (above), or inMod is not the EEMod the
    // game gave a module. A module reads its synced files through these alone, never from its folder: the folder is
    // this PC's, the synced files are the game's. They are bytes another PC sent: a module reads them as it reads
    // what a player wrote, and never runs them.
    long (*mCountSyncedFiles)(const EEMod& inMod);
    // The inIndex-th synced file's path below the mod's folder ('/' between its parts: "data/a.txt"; in the order of
    // the paths' bytes), at most inSize - 1 bytes of it into outPath -> its whole length; 0 past the last one (or
    // where mCountSyncedFiles gives -1)
    unsigned long (*mGetSyncedFileName)(const EEMod& inMod, unsigned long inIndex, char* outPath, unsigned long inSize);
    // The inIndex-th synced file's bytes, at most inSize of them into outData (NULL: none) -> true and its size into
    // *outSize; false past the last one (or where mCountSyncedFiles gives -1)
    bool (*mReadSyncedFile)(const EEMod& inMod, unsigned long inIndex, void* outData, unsigned long inSize,
                            unsigned long* outSize);
    // A map size the mod adds after the game's six and the sizes of the mods before it (ee/EEModMapSizes.h), named
    // inName (in Mods\mods.log, and shown when no text has the key), its shown name the string of the key inText (the
    // mod's Strings file's; NULL: the name), inWidth x inHeight tiles -> false when it is refused (logged: the call
    // is not from inMod's EEModMain (above), inMod was left out or is cosmetic (the map's sides are the
    // simulation's), a side outside 42 .. 500, a name the mod gave a size already)
    bool (*mAddMapSize)(const EEMod& inMod, const char* inName, const char* inText, long inWidth, long inHeight);
    // The camera's shape the mod declares (ee/EEModCamera.h): inFieldOfView in degrees, inViewDistance at the normal
    // zoom, inFogStart a fraction of the rear clipping distance, each 0 to leave it to the game (or an earlier mod) ->
    // false when it is refused (logged: the call is not from inMod's EEModMain (above), inMod was left out, a field
    // out of its range). A cosmetic mod's too: it is what is drawn
    bool (*mSetCameraShape)(const EEMod& inMod, float inFieldOfView, float inViewDistance, float inFogStart);
};

// A module's registration of its function for a kind, in the registry's own form F (EEModHost::mRegisterClass)
template <class F>
inline void EEModRegisterClass(const EEModHost* inHost, const EEMod& inMod, EEClassRegistryOf<F>& ioRegistry,
                               long inKind, F inFunction, const char* inName = NULL)
{
    inHost->mRegisterClass(inMod, ioRegistry, inKind, reinterpret_cast<EEClassRegistry::Function>(inFunction), inName);
}

// A module's own names the game looks for
#if defined(_WIN32)
#define EE_MOD_EXPORT extern "C" __declspec(dllexport)
#else
#define EE_MOD_EXPORT extern "C" __attribute__((visibility("default")))
#endif
// The module's start: once, as the mods start -> 0 when it started; anything else leaves its mod out (what it logged
// says why). inMod stays where it is for the session (above): the module may keep it and name it in every call to the
// host. A module defines it as
//     EE_MOD_EXPORT long EEModMain(const EEModHost* inHost, const EEMod& inMod)
typedef long (*EEModMainFunction)(const EEModHost* inHost, const EEMod& inMod);

// The game's side: loads the running mods' modules in load order and starts each (EEModDatabase::Start), each table
// a module registers looked up on inPath (the game's path the tables are read from) and in its mod's own Data folder.
// A mod whose module fails is taken out of the running mods (EEModManager::LeaveOut). A table is not looked for in
// another mod's Data folder, nor in a folder its mod's script chooses later (ee.mod.use): a table only such a folder
// has leaves the mod out, although EEDbLoadModTables would find it.
class FSPath;
void EEModLoadNatives(FSPath* inPath);

#endif
