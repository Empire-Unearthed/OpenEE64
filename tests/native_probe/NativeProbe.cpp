// TEST ONLY: the native probe, a mod's native module (mod.ini beside it; built by
// python -I build.py --game ee --test-profile windowed-software --native-mod tests/native_probe; the game run with
// EE_TEST_NATIVE_PROBE=1). Its EEModMain proves, each in a line of Mods\mods.log, that a module and the game share
// what they have to share (ee/EEModNative.h); the game's side is the fixture's (EETestFixture.cpp,
// EETestNativeProbe*), which the exe does not export: it hands the module their table (EETestNativeProbePartners)
// before EEModMain:
//   (a) memory and files: a block the module allocated is freed by the game and one the game allocated is freed by
//       the module (malloc / free, new / delete, a std::string), and the module's heap and file functions are the
//       game's own; a FILE* the game opened is written by the module, the game closes it and reads it back;
//   (b) a class: the module's subclass of a game class (EEUIEWheelZoom) is handed to the game, which calls its
//       virtual method and deletes it through its virtual destructor;
//   (c) dynamic_cast across the two: the game casts the module's object to the game's class, the module casts an
//       object the game made, to the game's class (found) and to its own (not found);
//   (d) a static initialiser of the module read a variable of the game (gResource) as the game has it;
//   (e) the module writes a variable of the game (gResource, put back at once) and the game reads the write;
//   (f) the host's mOn (ee/EEModEvents.h) refuses an event there is not and takes a handler of players_created,
//       which says so when the game announces it (EE_TEST_MOD_EVENT=players_created announces it at once);
//   (g) the host's mDeclareProperty (ee/EEModProperties.h) refuses a field of this mod, a cosmetic one, from EEModMain,
//       and any field from the handler of players_created (outside EEModMain); mGetProperty and mSetProperty refuse a
//       field that is not the mod's. (A simulation mod's fields are the script probe's: tests/props_probe.)
//   (h) the host's mKeepSavedState (ee/EEModSavedState.h) refuses the writer and the reader of this mod, a cosmetic
//       one. (A simulation mod's saved state is the state probe's: tests/state_probe.)
//   (i) the game's flow (ee/EEModEvents.h): the module's handlers of game_started and tick_end each say so the first
//       time the game calls them, tick_end's also that game_started came before the first tick's end.
//   (j) the scenario editor's events (ee/EEModEvents.h): mOn takes a handler of each of the twelve; each says so the
//       first time the game calls it, editor_units_made with the index it was given; an AddBandRow from
//       editor_units_update (outside the tabs' made moments) is refused.
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <new>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/UIEvent.h"
#include "ee/EEUIEWheelZoom.h"
#include "ee/EmpireEarth.h"
#include "ee/EEModData.h"
#include "ee/EEModManager.h"
#include "ee/EEModNative.h"
#include "ee/EEModProperties.h"
#include "ee/EEModEvents.h"
#include "lle/UIForm.h"
#include "ee/EECivilization.h"
#include "ee/EEUIFScenarioEditor.h"

// the fixture's side in the game (EETestFixture.cpp), from the table it hands over
static void* (*EETestNativeProbeAllocate)(unsigned long inSize);
static void (*EETestNativeProbeFree)(void* inBlock);
static std::string* (*EETestNativeProbeNewString)(unsigned long inLength);
static void (*EETestNativeProbeDeleteString)(std::string* inText);
static void (*EETestNativeProbeRuntime)(void** outAddresses, unsigned long inCount);
static FILE* (*EETestNativeProbeOpen)(const std::string& inPath);
static long (*EETestNativeProbeClose)(FILE* inFile, const std::string& inPath, std::string& outFirstLine);
static long (*EETestNativeProbeTake)(UIEvent* inEvent, bool& outIsZoom);
static UIEvent* (*EETestNativeProbeMake)();
static UResourceFile* (*EETestNativeProbeResource)();
static bool sHasPartners;

template <class T> static bool Partner(void* (*inFind)(const char* inName), const char* inName, T& outPartner)
{
    outPartner = (T)inFind(inName);
    return outPartner != NULL;
}

EE_MOD_EXPORT void EETestNativeProbePartners(void* (*inFind)(const char* inName))
{
    sHasPartners = Partner(inFind, "EETestNativeProbeAllocate", EETestNativeProbeAllocate)
                   && Partner(inFind, "EETestNativeProbeFree", EETestNativeProbeFree)
                   && Partner(inFind, "EETestNativeProbeNewString", EETestNativeProbeNewString)
                   && Partner(inFind, "EETestNativeProbeDeleteString", EETestNativeProbeDeleteString)
                   && Partner(inFind, "EETestNativeProbeRuntime", EETestNativeProbeRuntime)
                   && Partner(inFind, "EETestNativeProbeOpen", EETestNativeProbeOpen)
                   && Partner(inFind, "EETestNativeProbeClose", EETestNativeProbeClose)
                   && Partner(inFind, "EETestNativeProbeTake", EETestNativeProbeTake)
                   && Partner(inFind, "EETestNativeProbeMake", EETestNativeProbeMake)
                   && Partner(inFind, "EETestNativeProbeResource", EETestNativeProbeResource);
}

// (a) where the module's calls of the heap and file functions go: the slots of its import table, filled by the
// loader with the game's addresses (the same order as EETestNativeProbeRuntime's)
extern "C" void* const sImportMalloc __asm__("__imp_malloc");
extern "C" void* const sImportFree __asm__("__imp_free");
extern "C" void* const sImportNew __asm__("__imp_??2@YAPEAX_K@Z");
extern "C" void* const sImportDelete __asm__("__imp_??3@YAXPEAX_K@Z");
extern "C" void* const sImportFWrite __asm__("__imp_fwrite");
extern "C" void* const sImportPrintf __asm__("__imp___stdio_common_vfprintf");

// (d) read while the module loads, before EEModMain
static UResourceFile* const sResourceAtLoad = gResource;

static const EEModHost* sHost;
static const EEMod* sMod;
static unsigned long sFailures;

static void Say(bool inPassed, const char* inFormat, ...)
{
    char theText[1024];
    va_list theArguments;
    va_start(theArguments, inFormat);
    vsnprintf(theText, sizeof(theText), inFormat, theArguments);
    va_end(theArguments);
    char theLine[1100];
    snprintf(theLine, sizeof(theLine), "TEST ONLY probe %s %s", inPassed ? "PASS" : "FAIL", theText);
    sHost->mLog(*sMod, theLine);
    sFailures += inPassed ? 0 : 1;
}

// (b) the module's own subclass of a game class
static bool sProcessed;
static bool sDeleted;

class ProbeZoom : public EEUIEWheelZoom {
public:
    virtual ~ProbeZoom() { sDeleted = true; }
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        sProcessed = true;
        return 0x5eed;
    }
    std::string mPadding = std::string(300, 'p');   // (on the heap: the game's delete frees it)
};

static void ProbeMemory()
{
    void* theBlock = malloc(1 << 20);
    memset(theBlock, 0x5a, 1 << 20);
    EETestNativeProbeFree(theBlock);
    void* theGames = EETestNativeProbeAllocate(1 << 20);
    memset(theGames, 0xa5, 1 << 20);
    free(theGames);
    std::string* theText = new std::string(5000, 'm');
    EETestNativeProbeDeleteString(theText);
    std::string* theGamesText = EETestNativeProbeNewString(7000);
    bool theRight = theGamesText->size() == 7000 && (*theGamesText)[6999] == 'g';
    theGamesText->append(9000, 'm');   // (grown here: freed there, made again here)
    delete theGamesText;
    Say(theRight, "(a) memory: 1 MB malloc'd here freed by the game, 1 MB malloc'd by the game freed here, a 5000 "
        "character std::string new'd here deleted by the game, a 7000 character one new'd by the game grown and "
        "deleted here");
    void* theGame[6];
    EETestNativeProbeRuntime(theGame, 6);
    const void* theMine[6] = {sImportMalloc, sImportFree, sImportNew, sImportDelete, sImportFWrite, sImportPrintf};
    const char* const theNames[6] = {"malloc", "free", "operator new", "operator delete", "fwrite",
                                     "__stdio_common_vfprintf"};
    for (int i = 0; i < 6; i++)
        Say(theMine[i] == theGame[i], "(a) the module's %s is the game's: %p, the game's %p", theNames[i], theMine[i],
            theGame[i]);
    std::string thePath = sMod->mDirectory + "probe-file.txt";
    FILE* theFile = EETestNativeProbeOpen(thePath);
    long theWritten = 0;
    if (theFile != NULL) {
        for (int i = 0; i < 4000; i++)
            theWritten += fprintf(theFile, "line %04d written by the module into the game's FILE*\n", i);
    }
    std::string theFirst;
    long theSize = theFile != NULL ? EETestNativeProbeClose(theFile, thePath, theFirst) : -1;
    Say(theFile != NULL && theSize == theWritten && theWritten > 100000,
        "(a) a FILE* the game opened: the module wrote %ld bytes with fprintf, the game closed it and read %ld back, "
        "first line \"%s\"", theWritten, theSize, theFirst.c_str());
}

static void ProbeClasses()
{
    bool theIsZoom = false;
    long theResult = EETestNativeProbeTake(new ProbeZoom, theIsZoom);
    Say(theResult == 0x5eed && sProcessed, "(b) the game called the module's ProbeZoom::ProcessEvent: it gave %#lx",
        (unsigned long)theResult);
    Say(sDeleted, "(b) the game deleted the module's object through its virtual destructor: ~ProbeZoom %s",
        sDeleted ? "ran" : "did not run");
    Say(theIsZoom, "(c) the game's dynamic_cast<EEUIEWheelZoom*> of the module's object: %s",
        theIsZoom ? "found" : "NULL");
    UIEvent* theGames = EETestNativeProbeMake();
    EEUIEWheelZoom* theZoom = dynamic_cast<EEUIEWheelZoom*>(theGames);
    ProbeZoom* theProbe = dynamic_cast<ProbeZoom*>(theGames);
    Say(theZoom != NULL && theProbe == NULL, "(c) the module's dynamic_cast of the game's object: to EEUIEWheelZoom* "
        "%s, to ProbeZoom* %s", theZoom != NULL ? "found" : "NULL", theProbe != NULL ? "found" : "NULL");
    delete theGames;
}

// (g) a saved property declared, and its values read and written, where the host refuses them -> how many it refused
// of the three
static unsigned long ProbeRefusedProperty()
{
    long theField = sHost->mDeclareProperty(*sMod, kModPropertyUnit, "probe_charge", kModPropertyWhole, 0.0);
    bool theSet = sHost->mSetProperty(*sMod, theField, 1, 5.0);
    double theValue = sHost->mGetProperty(*sMod, theField, 1);
    return (theField < 0 ? 1 : 0) + (!theSet ? 1 : 0) + (theValue == 0.0 ? 1 : 0);
}

// (f) the module's handler of players_created
static void ProbePlayersCreated()
{
    Say(true, "(f) the game called the module's handler of players_created");
    Say(ProbeRefusedProperty() == 3, "(g) from the handler of players_created: mDeclareProperty refused, then "
        "mSetProperty and mGetProperty of no field refused");
}

// (i) the module's handlers of game_started and tick_end: one line each, the first time
static bool sGameStarted;
static bool sTickEnded;

static void ProbeGameStarted()
{
    if (!sGameStarted)
        Say(!sTickEnded, "(i) the game called the module's handler of game_started, %s", sTickEnded ?
            "AFTER a tick's end" : "before any tick's end");
    sGameStarted = true;
}

static void ProbeTickEnd()
{
    if (!sTickEnded)
        Say(sGameStarted, "(i) the game called the module's handler of tick_end, game_started %s before the first "
            "tick's end", sGameStarted ? "heard" : "NOT heard");
    sTickEnded = true;
}

static void ProbeEvents()
{
    bool theRefused = !sHost->mOn(*sMod, "no_such_event", (EEModFunction)&ProbePlayersCreated);
    bool theTaken = sHost->mOn(*sMod, "players_created", (EEModFunction)&ProbePlayersCreated);
    Say(theRefused && theTaken, "(f) the host's mOn: an event there is not %s, players_created %s",
        theRefused ? "refused" : "taken", theTaken ? "taken" : "refused");
    bool theStartTaken = sHost->mOn(*sMod, "game_started", (EEModFunction)&ProbeGameStarted);
    bool theTickTaken = sHost->mOn(*sMod, "tick_end", (EEModFunction)&ProbeTickEnd);
    Say(theStartTaken && theTickTaken, "(i) the host's mOn: game_started %s, tick_end %s",
        theStartTaken ? "taken" : "refused", theTickTaken ? "taken" : "refused");
}

// (j) the scenario editor's events: one line each, the first time it is called
enum { kProbeEditorEventCount = 12 };
static const char* const kProbeEditorEvents[kProbeEditorEventCount] = {
    "editor_map_made", "editor_map_closed", "editor_elevation_made", "editor_elevation_closed",
    "editor_terrain_made", "editor_terrain_closed", "editor_units_made", "editor_units_closed",
    "editor_units_update", "editor_made", "editor_unit_listed", "editor_create_map"};
static bool sEditorHeard[kProbeEditorEventCount];

static bool ProbeEditorFirst(long inEvent)
{
    const bool theFirst = !sEditorHeard[inEvent];
    sEditorHeard[inEvent] = true;
    return theFirst;
}

static void ProbeEditorHeard(long inEvent)
{
    if (ProbeEditorFirst(inEvent))
        Say(true, "(j) the game called the module's handler of %s", kProbeEditorEvents[inEvent]);
}

static void ProbeEditorMapMade(EEUIFSEMap*, EEUIFScenarioEditor*, unsigned long&) { ProbeEditorHeard(0); }
static void ProbeEditorMapClosed(EEUIFSEMap*, EEUIFScenarioEditor*) { ProbeEditorHeard(1); }
static void ProbeEditorElevationMade(EEUIFSEElevation*, EEUIFScenarioEditor*, unsigned long&) { ProbeEditorHeard(2); }
static void ProbeEditorElevationClosed(EEUIFSEElevation*, EEUIFScenarioEditor*) { ProbeEditorHeard(3); }
static void ProbeEditorTerrainMade(EEUIFSETerrain*, EEUIFScenarioEditor*, unsigned long&) { ProbeEditorHeard(4); }
static void ProbeEditorTerrainClosed(EEUIFSETerrain*, EEUIFScenarioEditor*) { ProbeEditorHeard(5); }

static void ProbeEditorUnitsMade(EESEUnit*, EEUIFScenarioEditor*, unsigned long& ioIndex)
{
    if (ProbeEditorFirst(6))
        Say(true, "(j) the game called the module's handler of editor_units_made, the next control index %lu", ioIndex);
}

static void ProbeEditorUnitsClosed(EESEUnit*, EEUIFScenarioEditor*) { ProbeEditorHeard(7); }

static void ProbeEditorUnitsUpdate(EESEUnit*, EEUIFScenarioEditor* inEditor)
{
    if (!ProbeEditorFirst(8))
        return;
    // (deliberate: a row asked for outside the tabs' made moments, which the editor refuses and logs)
    const unsigned long theRow = inEditor->AddBandRow(*sMod, "ProbeLate", kEditorTabUnits, 18.0f, 4.0f);
    Say(theRow == kSENoBandRow, "(j) the game called the module's handler of editor_units_update; an AddBandRow from "
        "it %s", theRow == kSENoBandRow ? "refused" : "TAKEN");
}

static void ProbeEditorMade(EEUIFScenarioEditor*, unsigned long&) { ProbeEditorHeard(9); }

static bool ProbeEditorUnitListed(long, long, long, bool inListed)
{
    ProbeEditorHeard(10);
    return inListed;
}

static bool ProbeEditorCreateMap(EEUIFSEMap*, long, long, bool inCreate)
{
    ProbeEditorHeard(11);
    return inCreate;
}

static void ProbeEditorEvents()
{
    const EEModFunction theHandlers[kProbeEditorEventCount] = {
        (EEModFunction)&ProbeEditorMapMade, (EEModFunction)&ProbeEditorMapClosed,
        (EEModFunction)&ProbeEditorElevationMade, (EEModFunction)&ProbeEditorElevationClosed,
        (EEModFunction)&ProbeEditorTerrainMade, (EEModFunction)&ProbeEditorTerrainClosed,
        (EEModFunction)&ProbeEditorUnitsMade, (EEModFunction)&ProbeEditorUnitsClosed,
        (EEModFunction)&ProbeEditorUnitsUpdate, (EEModFunction)&ProbeEditorMade,
        (EEModFunction)&ProbeEditorUnitListed, (EEModFunction)&ProbeEditorCreateMap};
    long theTaken = 0;
    for (long i = 0; i < kProbeEditorEventCount; i++)
        theTaken += sHost->mOn(*sMod, kProbeEditorEvents[i], theHandlers[i]) ? 1 : 0;
    Say(theTaken == kProbeEditorEventCount, "(j) the host's mOn: %ld of the scenario editor's %d events taken",
        theTaken, (int)kProbeEditorEventCount);
}

// (h) a writer and a reader of a saved state, which the host refuses a cosmetic mod: neither is ever called
static void ProbeWriteState(std::vector<unsigned char>& outState)
{
    Say(false, "(h) the game called the writer of a cosmetic mod's saved state");
}

static void ProbeReadState(const unsigned char* inState, unsigned long inSize)
{
    Say(false, "(h) the game called the reader of a cosmetic mod's saved state");
}

static void ProbeVariables()
{
    UResourceFile* theGames = EETestNativeProbeResource();
    Say(sResourceAtLoad != NULL && sResourceAtLoad == theGames,
        "(d) the module's static initialiser read gResource %p, the game's gResource is %p", (void*)sResourceAtLoad,
        (void*)theGames);
    // (put back before EEModMain returns: the modules start on the game's main thread, before its data is loaded)
    UResourceFile* theRead = gResource;
    UResourceFile* theWritten = (UResourceFile*)&sProcessed;
    gResource = theWritten;
    UResourceFile* theSeen = EETestNativeProbeResource();
    gResource = theRead;
    Say(theSeen == theWritten && EETestNativeProbeResource() == theRead, "(e) the module wrote gResource %p, the game "
        "read %p; put back to %p, the game reads %p", (void*)theWritten, (void*)theSeen, (void*)theRead,
        (void*)EETestNativeProbeResource());
}

EE_MOD_EXPORT long EEModMain(const EEModHost* inHost, const EEMod& inMod)
{
    sHost = inHost;
    sMod = &inMod;
    if (!sHasPartners) {
        Say(false, "the fixture's partners were not handed over (the game runs without EE_TEST_NATIVE_PROBE)");
        return 1;
    }
    ProbeMemory();
    ProbeClasses();
    ProbeVariables();
    ProbeEvents();
    ProbeEditorEvents();
    Say(ProbeRefusedProperty() == 3, "(g) from EEModMain of a cosmetic mod: mDeclareProperty refused, then mSetProperty "
        "and mGetProperty of no field refused");
    Say(!inHost->mKeepSavedState(inMod, &ProbeWriteState, &ProbeReadState), "(h) from EEModMain of a cosmetic mod: "
        "mKeepSavedState refused");
    char theSetting[64];
    inHost->mGetSetting(inMod, "unused", theSetting, sizeof(theSetting));
    Say(sFailures == 0, "%lu of the probes failed", sFailures);
    return 0;
}
