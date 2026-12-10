// EEModNative: the running mods' native modules (new unit, not in the original game; ee/EEModNative.h).
#include <stdio.h>
#include <string.h>

#include <list>
#include <string>
#include <vector>

#include "platform/PlatFile.h"
#include "platform/PlatLibrary.h"
#include "platform/PlatPath.h"
#include "platform/PlatString.h"

#include "ee/EEModCivilizations.h"
#include "ee/EEModCamera.h"
#include "ee/EEModManager.h"
#include "ee/EEModMapSizes.h"
#include "ee/EEModNative.h"
#include "ee/EEModOverride.h"
#include "ee/EEModProperties.h"
#include "ee/EEModSaveLayout.h"
#include "ee/EEModSavedState.h"
#include "ee/EEModSync.h"
#include "ee/EEModTables.h"

#include "EEModDatabase.h"

// What a module's build puts in it (tools/build.py --native-mod): this text and the program's file name it imports
// from, as one string ("EE-MOD-PROGRAM <program>"). A module is not tied to a build of the game: it reaches the
// game's functions and variables by their names, and any build that has them loads it
static const char kProgramMark[] = "EE-MOD-PROGRAM ";

// The mods of the modules given their EEModMain, each a copy of its running mod as its module was started: what the
// module holds (EEModMain's inMod) and names to the host from then on, for the session. In a list, so that a copy
// never moves: the running mods' own entries move when LeaveOut takes one out before them (ee/EEModManager.h)
static std::list<EEMod> sModuleMods;

// Whether inMod is a mod the game gave a module (sModuleMods), with no word when it is not: a walk of the few modules'
// mods by address, cheap enough for the calls made in play
static bool EEModHostIsModule(const EEMod& inMod)
{
    for (std::list<EEMod>::const_iterator it = sModuleMods.begin(); it != sModuleMods.end(); ++it) {
        if (&*it == &inMod)
            return true;
    }
    return false;
}

// A module's call refused that names a mod the game did not give it, logged with inWhat (what it asked for)
static void EEModHostRefuseUnknown(const char* inWhat)
{
    // (its fields are not read: it may be no mod at all)
    gModManager.Log("a native module asked for %s, naming a mod the game did not give it: refused", inWhat);
}

// Whether inMod is a mod the game gave a module -> false, logged with inWhat (what the module asked for), when it is
// not (ee/EEModNative.h)
static bool EEModHostIsGiven(const EEMod& inMod, const std::string& inWhat)
{
    if (EEModHostIsModule(inMod))
        return true;
    EEModHostRefuseUnknown(inWhat.c_str());
    return false;
}

// Whether inMod's mod is still running: among the running mods and no script failed it (ee/EEModNative.h)
static bool EEModHostIsRunning(const EEMod& inMod)
{
    return gModManager.FindActive(inMod.mID) != NULL && gModDatabase.GetFailure(inMod.mID).empty();
}

// The mod whose module's EEModMain runs (EEModStartNative), NULL from when it returned: a saved property is declared
// only then (ee/EEModProperties.h), as a script declares one only while it first runs
static const EEMod* sStartingNative;

static void EEModHostLog(const EEMod& inMod, const char* inText)
{
    if (!EEModHostIsGiven(inMod, "a line in the log"))
        return;
    gModManager.Log("%s: %s", inMod.mFolder.c_str(), inText);
}

static unsigned long EEModHostGetSetting(const EEMod& inMod, const char* inKey, char* outText, unsigned long inSize)
{
    // (a mod left out has no setting: GetSetting's answer for a mod that is not running)
    std::string theValue;
    if (EEModHostIsGiven(inMod, std::string("the setting \"") + (inKey != NULL ? inKey : "") + "\"") &&
        EEModHostIsRunning(inMod) && inKey != NULL)
        theValue = gModManager.GetSetting(inMod.mID, inKey);
    if (inSize > 0) {
        size_t theCount = theValue.size() < inSize - 1 ? theValue.size() : inSize - 1;
        memcpy(outText, theValue.c_str(), theCount);
        outText[theCount] = 0;
    }
    return (unsigned long)theValue.size();
}

// Whether the module of inMod may still register: inMod is a mod the game gave a module, its mod runs and no script
// failed it -> false, logged with inWhat (what it asked for), when one of them does not hold (ee/EEModNative.h)
static bool EEModHostMayRegister(const EEMod& inMod, const std::string& inWhat)
{
    if (!EEModHostIsGiven(inMod, inWhat))
        return false;
    if (EEModHostIsRunning(inMod))
        return true;
    gModManager.Log("%s: its native module asked for %s, and the mod is left out of this start: refused",
                    inMod.mFolder.c_str(), inWhat.c_str());
    return false;
}

// Whether the call of inMod's module is from its EEModMain (sStartingNative), where every registration is made ->
// false, logged with inWhat (what it asked for), when it is not (ee/EEModNative.h)
static bool EEModHostIsStarting(const EEMod& inMod, const std::string& inWhat)
{
    if (sStartingNative == &inMod)
        return true;
    gModManager.Log("%s: its native module asked for %s outside its EEModMain: refused", inMod.mFolder.c_str(),
                    inWhat.c_str());
    return false;
}

static bool EEModHostOn(const EEMod& inMod, const char* inEvent, EEModFunction inFunction)
{
    std::string theWhat = std::string("the event \"") + (inEvent != NULL ? inEvent : "") + "\"";
    if (!EEModHostMayRegister(inMod, theWhat) || !EEModHostIsStarting(inMod, theWhat))
        return false;
    if (inFunction == NULL) {
        gModManager.Log("%s: its native module asked for the event \"%s\" with no function", inMod.mFolder.c_str(),
                        inEvent);
        return false;
    }
    if (!EEModAddHandler(inMod, inEvent, inFunction, NULL, 0)) {
        gModManager.Log("%s: its native module asked for the event \"%s\", which there is not", inMod.mFolder.c_str(),
                        inEvent);
        return false;
    }
    gModManager.Log("%s: its native module listens for %s", inMod.mFolder.c_str(), inEvent);
    return true;
}

static void EEModHostRegisterClass(const EEMod& inMod, EEClassRegistry& ioRegistry, long inKind,
                                   EEClassRegistry::Function inFunction, const char* inName)
{
    char theKind[32];
    sprintf(theKind, "%ld", inKind);
    std::string theWhat = std::string("a class of the kind ") + theKind;
    if (!EEModHostMayRegister(inMod, theWhat) || !EEModHostIsStarting(inMod, theWhat))
        return;
    ioRegistry.Register(inMod.mID, inKind, inFunction, inName);
}

static long EEModHostDeclareProperty(const EEMod& inMod, long inOn, const char* inName, long inType, double inDefault)
{
    std::string theName = inName != NULL ? inName : "";
    if (!EEModHostMayRegister(inMod, "the saved property \"" + theName + "\""))
        return -1;
    std::string theWhy;
    long theField = -1;
    if (sStartingNative != &inMod)
        theWhy = "a saved property is declared from the module's EEModMain, as the mods start";
    else
        theField = EEModDeclareProperty(inMod, inOn, theName, inType, inDefault, false, theWhy);
    if (theField < 0)
        gModManager.Log("%s: its native module declares no saved property: %s", inMod.mFolder.c_str(), theWhy.c_str());
    else
        gModManager.Log("%s: its native module declares the saved property %s", inMod.mFolder.c_str(), theName.c_str());
    return theField;
}

// (the two calls of the store are made in play: the text of a refusal is made only for one)
static double EEModHostGetProperty(const EEMod& inMod, long inField, long inOwner)
{
    if (!EEModHostIsModule(inMod)) {
        EEModHostRefuseUnknown("the value of a saved property");
        return 0.0;
    }
    if (!EEModIsPropertyOf(inField, inMod.mID))
        return 0.0;
    return EEModGetProperty(inField, inOwner);
}

static bool EEModHostSetProperty(const EEMod& inMod, long inField, long inOwner, double inValue)
{
    if (!EEModHostIsModule(inMod)) {
        EEModHostRefuseUnknown("a value of a saved property");
        return false;
    }
    std::string theWhy = "the field is not one of its own";
    if (EEModIsPropertyOf(inField, inMod.mID) && EEModSetProperty(inField, inOwner, inValue, theWhy))
        return true;
    gModManager.Log("%s: its native module's value of a saved property is refused: %s", inMod.mFolder.c_str(),
                    theWhy.c_str());
    return false;
}

static bool EEModHostRegisterSaveLayout(const EEMod& inMod, unsigned long inMinorVersion, bool inReadsFilesWithNoBlock,
                                        unsigned long inOriginalEpochCount)
{
    char theVersion[32];
    sprintf(theVersion, "%lu", inMinorVersion);
    if (!EEModHostMayRegister(inMod, std::string("the save layout ") + theVersion))
        return false;
    std::string theWhy;
    // (a layout set later would change the version a game in play is written with)
    if (sStartingNative != &inMod)
        theWhy = std::string("the save layout ") + theVersion + " outside its EEModMain";
    else if (!inMod.mIsSimulation)
        theWhy = "a save layout, and the mod is cosmetic (a cosmetic mod puts nothing in a saved game)";
    else if (EEModRegisterSaveLayout(inMod.mID, inMinorVersion, inReadsFilesWithNoBlock, inOriginalEpochCount, theWhy)) {
        gModManager.Log("%s: its native module registered the save layout %s%s", inMod.mFolder.c_str(), theVersion,
                        inReadsFilesWithNoBlock ? ", and reads its files that carry no mods block" : "");
        return true;
    }
    gModManager.Log("%s: its native module asked for %s: refused", inMod.mFolder.c_str(), theWhy.c_str());
    return false;
}

static long EEModHostFindString(const char* inKey)
{
    return inKey != NULL ? EEModFindString(inKey) : -1;
}

static bool EEModHostAddCivilizationCategory(const EEMod& inMod, const EEModCivilizationCategory& inCategory)
{
    std::string theWhat = std::string("the civilization category ") + (inCategory.mName != NULL ? inCategory.mName : "");
    if (!EEModHostMayRegister(inMod, theWhat) || !EEModHostIsStarting(inMod, theWhat))
        return false;
    std::string theWhy;
    if (!inMod.mIsSimulation)
        theWhy = "the mod is cosmetic (a cosmetic mod changes nothing of a game)";
    else if (inCategory.mName == NULL)
        theWhy = "a category has a name";
    else if (EEModAddCivilizationCategory(inMod.mID, inCategory, theWhy)) {
        gModManager.Log("%s: its native module adds %s", inMod.mFolder.c_str(), theWhat.c_str());
        return true;
    }
    gModManager.Log("%s: its native module asked for %s: refused, %s", inMod.mFolder.c_str(), theWhat.c_str(),
                    theWhy.c_str());
    return false;
}

static bool EEModHostKeepSavedState(const EEMod& inMod, EEModWriteStateFunction inWrite,
                                    EEModReadStateFunction inRead)
{
    std::string theWhat = "a saved state of its own";
    if (!EEModHostMayRegister(inMod, theWhat) || !EEModHostIsStarting(inMod, theWhat))
        return false;
    std::string theWhy;
    if (!inMod.mIsSimulation)
        theWhy = "the mod is cosmetic (a cosmetic mod puts nothing in a saved game)";
    else if (inWrite == NULL || inRead == NULL)
        theWhy = "a saved state has a writer and a reader";
    else if (EEModRegisterOwnState(inMod.mID, inWrite, inRead, theWhy)) {
        gModManager.Log("%s: its native module keeps %s", inMod.mFolder.c_str(), theWhat.c_str());
        return true;
    }
    gModManager.Log("%s: its native module asked for %s: refused, %s", inMod.mFolder.c_str(), theWhat.c_str(),
                    theWhy.c_str());
    return false;
}

// (a mod left out has no synced files: its module reads none, as a mod without a Sync)
static long EEModHostCountSyncedFiles(const EEMod& inMod)
{
    if (!EEModHostIsGiven(inMod, "its synced files") || !EEModHostIsRunning(inMod))
        return -1;
    return EEModCountSyncedFiles(inMod.mID);
}

static unsigned long EEModHostGetSyncedFileName(const EEMod& inMod, unsigned long inIndex, char* outPath,
                                                unsigned long inSize)
{
    std::string thePath;
    if (!EEModHostIsGiven(inMod, "a synced file's name") || !EEModHostIsRunning(inMod) ||
        !EEModGetSyncedFileName(inMod.mID, inIndex, thePath))
        thePath.clear();
    if (inSize > 0 && outPath != NULL) {
        size_t theCount = thePath.size() < inSize - 1 ? thePath.size() : inSize - 1;
        memcpy(outPath, thePath.c_str(), theCount);
        outPath[theCount] = 0;
    }
    return (unsigned long)thePath.size();
}

static bool EEModHostReadSyncedFile(const EEMod& inMod, unsigned long inIndex, void* outData, unsigned long inSize,
                                    unsigned long* outSize)
{
    unsigned long theSize = 0;
    const bool theIsThere = EEModHostIsGiven(inMod, "a synced file") && EEModHostIsRunning(inMod) &&
                            EEModReadSyncedFile(inMod.mID, inIndex, outData, inSize, theSize);
    if (outSize != NULL)
        *outSize = theIsThere ? theSize : 0;
    return theIsThere;
}

static bool EEModHostAddMapSize(const EEMod& inMod, const char* inName, const char* inText, long inWidth,
                                long inHeight)
{
    std::string theWhat = std::string("the map size ") + (inName != NULL ? inName : "");
    if (!EEModHostMayRegister(inMod, theWhat) || !EEModHostIsStarting(inMod, theWhat))
        return false;
    std::string theWhy;
    if (inName == NULL)
        theWhy = "a size has a name";
    else
        EEModAddMapSize(inMod, inName, inText != NULL ? inText : "", inWidth, inHeight, false, theWhy);
    if (!theWhy.empty()) {
        gModManager.Log("%s: its native module asked for %s: refused, %s", inMod.mFolder.c_str(), theWhat.c_str(),
                        theWhy.c_str());
        return false;
    }
    gModManager.Log("%s: its native module adds %s, %ld x %ld tiles", inMod.mFolder.c_str(), theWhat.c_str(), inWidth,
                    inHeight);
    return true;
}

static bool EEModHostSetCameraShape(const EEMod& inMod, float inFieldOfView, float inViewDistance, float inFogStart)
{
    static const std::string kWhat = "the camera's shape";
    if (!EEModHostMayRegister(inMod, kWhat) || !EEModHostIsStarting(inMod, kWhat))
        return false;
    std::string theWhy;
    const EEModCameraShape theShape = {inFieldOfView, inViewDistance, inFogStart};
    if (!EEModDeclareCameraShape(inMod.mID, theShape, false, theWhy)) {
        gModManager.Log("%s: its native module asked for %s: refused, %s", inMod.mFolder.c_str(), kWhat.c_str(),
                        theWhy.c_str());
        return false;
    }
    gModManager.Log("%s: its native module declares %s: field of view %g, view distance %g, fog start %g (0: the "
                    "game's)", inMod.mFolder.c_str(), kWhat.c_str(), inFieldOfView, inViewDistance, inFogStart);
    return true;
}

static const EEModHost kModHost = {EEModHostOn, EEModHostLog, EEModHostGetSetting, EEModHostRegisterClass,
                                   EEModHostDeclareProperty, EEModHostGetProperty, EEModHostSetProperty,
                                   EEModHostRegisterSaveLayout, EEModHostFindString, EEModHostAddCivilizationCategory,
                                   EEModHostKeepSavedState, EEModHostCountSyncedFiles, EEModHostGetSyncedFileName,
                                   EEModHostReadSyncedFile, EEModHostAddMapSize, EEModHostSetCameraShape};

// TEST ONLY: the native probe's partners handed to its module, and the override probe's calls of the marked
// functions once the modules started (EETestFixture.cpp)
void EETestFixtureNativeModule(PlatLibrary* inLibrary);
void EETestFixtureOverrideProbe();

// One override in a marked function's slot: the mod whose module defines it, the definition, and the module's
// variable for the function underneath it (F$next, ee/EEModOverride.h)
struct EEModLaidOverride {
    std::string mModID;
    void* mFunction;
    void** mNext;
};

// The overrides laid over each of the exe's marked functions (gEEModOverridables, by its index), in load order: the
// game calls the last one's, each one's F$next is the one before it, and the first one's the game's own text. Empty
// where the game's own text stands in the slot; as long as the table once the first module's overrides are checked
static std::vector<std::vector<EEModLaidOverride> > sLaidOverrides;

static const char* const kOverrideKindNames[] = {"simulation", "ai", "presentation"};

static const char* EEModOverrideKindName(long inKind)
{
    return inKind >= kModOverrideSimulation && inKind <= kModOverridePresentation ? kOverrideKindNames[inKind] : "?";
}

// The exe's marked function of the decorated name inName -> its index in gEEModOverridables, -1 when none is
static long EEModFindOverridable(const char* inName)
{
    for (unsigned long i = 0; i < gEEModOverridableCount; i++) {
        if (inName != NULL && strcmp(gEEModOverridables[i].mName, inName) == 0)
            return (long)i;
    }
    return -1;
}

// The slot of the marked function inIndex and every F$next of the overrides laid over it, set from the list: each
// override is handed the one before it, the first the game's own text, and the slot holds the last
static void EEModLinkOverrides(unsigned long inIndex)
{
    void* theUnderneath = gEEModOverridables[inIndex].mBase;
    const std::vector<EEModLaidOverride>& theLaid = sLaidOverrides[inIndex];
    for (unsigned long i = 0; i < theLaid.size(); i++) {
        *theLaid[i].mNext = theUnderneath;
        theUnderneath = theLaid[i].mFunction;
    }
    *gEEModOverridables[inIndex].mSlot = theUnderneath;
}

// The override table of inMod's module (ee/EEModOverride.h) checked before its EEModMain runs (the module's static
// initialisers have run at its load) -> false
// with outWhy: a table that counts overrides and holds none, a name that is not a marked
// function of this build, one the table names twice, an override without its F$next, or a cosmetic mod's override of
// a function that is not presentation
static bool EEModCheckOverrides(const EEMod& inMod, const EEModOverrideTable& inTable, const std::string& inFile,
                                std::string& outWhy)
{
    sLaidOverrides.resize(gEEModOverridableCount);
    if (inTable.mCount > 0 && inTable.mOverrides == NULL) {
        outWhy = "its native module " + inFile + " has a table of overrides that counts overrides and holds none";
        return false;
    }
    for (unsigned long i = 0; i < inTable.mCount; i++) {
        const char* theName = inTable.mOverrides[i].mName;
        long theIndex = EEModFindOverridable(theName);
        if (theIndex < 0 || inTable.mOverrides[i].mFunction == NULL) {
            outWhy = "its native module " + inFile + " overrides " + (theName != NULL ? theName : "(no name)") +
                     ", which is not a marked function of this build of the game";
            return false;
        }
        for (unsigned long k = 0; k < i; k++) {
            if (strcmp(inTable.mOverrides[k].mName, theName) == 0) {
                outWhy = "its native module " + inFile + " overrides " + theName + " twice";
                return false;
            }
        }
        if (inTable.mOverrides[i].mNext == NULL) {
            outWhy = "its native module " + inFile + " overrides " + theName + " and has no place for the function "
                     "underneath it: it was not built as a mod's module";
            return false;
        }
        long theKind = gEEModOverridables[theIndex].mKind;
        if (!inMod.mIsSimulation && theKind != kModOverridePresentation) {
            outWhy = "its native module " + inFile + " overrides " + theName + ", a function of the kind " +
                     EEModOverrideKindName(theKind) + ", and the mod is cosmetic (a cosmetic mod overrides only "
                     "presentation functions)";
            return false;
        }
    }
    return true;
}

// The overrides of inMod's module laid over the functions they name (its table checked, its EEModMain succeeded):
// over the game's own text, or over the override of a mod earlier in the load order, which the log names
static void EEModSetOverrides(const EEMod& inMod, const EEModOverrideTable& inTable)
{
    for (unsigned long i = 0; i < inTable.mCount; i++) {
        long theIndex = EEModFindOverridable(inTable.mOverrides[i].mName);
        std::vector<EEModLaidOverride>& theLaid = sLaidOverrides[theIndex];
        std::string theOver;
        if (!theLaid.empty()) {
            const EEMod* theOther = gModManager.FindActive(theLaid.back().mModID);
            theOver = ", over the override of " + (theOther != NULL ? theOther->mName : theLaid.back().mModID);
        }
        EEModLaidOverride theOverride = {inMod.mID, inTable.mOverrides[i].mFunction, inTable.mOverrides[i].mNext};
        theLaid.push_back(theOverride);
        EEModLinkOverrides((unsigned long)theIndex);
        gModManager.Log("%s: its native module overrides %s (%s)%s", inMod.mFolder.c_str(), inTable.mOverrides[i].mName,
                        EEModOverrideKindName(gEEModOverridables[theIndex].mKind), theOver.c_str());
    }
}

void EEModDropOverrides(const std::string& inModID)
{
    for (unsigned long i = 0; i < sLaidOverrides.size(); i++) {
        std::vector<EEModLaidOverride>& theLaid = sLaidOverrides[i];
        bool theWasLaid = false;
        for (unsigned long k = theLaid.size(); k-- > 0;) {
            if (PlatStrICmp(theLaid[k].mModID.c_str(), inModID.c_str()) != 0)
                continue;
            theLaid.erase(theLaid.begin() + k);
            theWasLaid = true;
        }
        if (theWasLaid)
            EEModLinkOverrides(i);
    }
}

// The program's name a module's file carries, read before any of its code runs -> false when the file cannot be
// read, carries none, or has the mark more than once (which of them is the name cannot be told)
static bool EEModReadProgram(const std::string& inPath, std::string& outProgram)
{
    FILE* theFile = PlatFOpen(inPath.c_str(), "rb");
    if (theFile == NULL)
        return false;
    std::string theData;
    char theChunk[65536];
    size_t theRead;
    while ((theRead = fread(theChunk, 1, sizeof(theChunk), theFile)) > 0)
        theData.append(theChunk, theRead);
    fclose(theFile);
    size_t theMark = theData.find(kProgramMark);
    if (theMark == std::string::npos || theData.find(kProgramMark, theMark + 1) != std::string::npos)
        return false;
    size_t theStart = theMark + sizeof(kProgramMark) - 1;
    size_t theEnd = theData.find('\0', theStart);
    outProgram = theData.substr(theStart, theEnd == std::string::npos ? std::string::npos : theEnd - theStart);
    return true;
}

// Loads and starts one mod's module, the tables it registered looked up on inPath -> false with outWhy
static bool EEModStartNative(const EEMod& inMod, FSPath* inPath, std::string& outWhy)
{
    std::string theFile = inMod.mNative + PLAT_LIBRARY_SUFFIX;
    std::string thePath = inMod.mDirectory + theFile;
    if (PlatPathGetAttributes(thePath.c_str()) == PLAT_ATTR_INVALID) {
        outWhy = "its native module " + theFile + " is missing";
        return false;
    }
    std::string theProgram;
    if (!EEModReadProgram(thePath, theProgram)) {
        outWhy = "its native module " + theFile + " does not name the program it imports from, or names more than "
                 "one: it was not built as a mod's module";
        return false;
    }
#ifdef _WIN32
    // (it imports from the program by that file name: under another, Windows would load it a second program)
    char theName[PLAT_MAX_PATH];
    theName[0] = 0;
    if (PlatPathGetExecutableName(theName, sizeof(theName)) == 0 || PlatStrICmp(theName, theProgram.c_str()) != 0) {
        outWhy = "its native module " + theFile + " needs the game to run as " + theProgram + ", and it runs as " +
                 theName;
        return false;
    }
#endif
    PlatLibrary* theLibrary = PlatLibraryOpen(thePath.c_str());
    if (theLibrary == NULL) {
        outWhy = "its native module " + theFile + " cannot be loaded: " + PlatLibraryError();
        return false;
    }
    EEModMainFunction theMain = (EEModMainFunction)PlatLibrarySymbol(theLibrary, "EEModMain");
    if (theMain == NULL) {
        outWhy = "its native module " + theFile + " has no EEModMain";
        return false;
    }
    // (its overrides are checked before EEModMain runs, its static initialisers having run at its load, and set
    // once EEModMain succeeded)
    const EEModOverrideTable* theOverrides = (const EEModOverrideTable*)PlatLibrarySymbol(theLibrary, "EEModOverrides");
    if (theOverrides != NULL && !EEModCheckOverrides(inMod, *theOverrides, theFile, outWhy))
        return false;
    EETestFixtureNativeModule(theLibrary);   // TEST ONLY (nothing unless EE_TEST_NATIVE_PROBE is set)
    sModuleMods.push_back(inMod);
    sStartingNative = &sModuleMods.back();
    long theResult = theMain(&kModHost, sModuleMods.back());
    sStartingNative = NULL;
    if (theResult != 0) {
        char theNumber[32];
        sprintf(theNumber, "%ld", theResult);
        outWhy = "its native module " + theFile + " did not start (EEModMain gave " + theNumber + ")";
        return false;
    }
    // (each table the module registered is looked up now, while the mod can still be left out: EEDbLoadModTables
    // reads them once the game's data loads, where a table not found stops the game's start)
    for (const EEClassRegistry::Entry* theEntry = gModTableReaders.GetFirst(); theEntry != NULL;
         theEntry = theEntry->mNext) {
        if (theEntry->mName == NULL || theEntry->mModID != inMod.mID || EEDbHasModTable(inPath, inMod, theEntry->mName))
            continue;
        outWhy = "its native module " + theFile + " reads the table " + theEntry->mName + ", which is neither in the "
                 "mod's Data folder nor in the game's: turn the mod off, or add the file";
        return false;
    }
    if (theOverrides != NULL)
        EEModSetOverrides(sModuleMods.back(), *theOverrides);
    return true;
}

void EEModLoadNatives(FSPath* inPath)
{
    unsigned long i = 0;
    while (i < gModManager.GetActiveCount()) {
        const EEMod& theMod = gModManager.GetActive(i);
        if (theMod.mNative.empty()) {
            i++;
            continue;
        }
        std::string theWhy;
        if (EEModStartNative(theMod, inPath, theWhy)) {
            gModManager.Log("%s: its native module %s%s started", theMod.mFolder.c_str(), theMod.mNative.c_str(),
                            PLAT_LIBRARY_SUFFIX);
            i++;
            continue;
        }
        // (taken out of the running mods, with the ones that require it, all later in the load order: the next mod
        // to look at is then at i)
        std::string theName = theMod.mName;
        std::string theID = theMod.mID;
        EEModDatabase::ShowLeftOut(theName, theWhy, gModManager.LeaveOut(theID, theWhy));
    }
    EETestFixtureOverrideProbe();   // TEST ONLY (nothing unless EE_TEST_OVERRIDE_PROBE is set)
}
