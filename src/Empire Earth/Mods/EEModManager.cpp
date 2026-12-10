// EEModManager: the game's mods folder and its load order (new unit, not in the original game; ee/EEModManager.h).
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "platform/PlatConfig.h"
#include "platform/PlatFile.h"
#include "platform/PlatPath.h"
#include "platform/PlatString.h"

#include "ee/EEClassRegistry.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModEvents.h"
#include "ee/EEModManager.h"
#include "ee/EEModCamera.h"
#include "ee/EEModMapSizes.h"
#include "ee/EEModOverride.h"
#include "ee/EEModProperties.h"
#include "ee/EEModSaveLayout.h"
#include "ee/EEModSavedState.h"
#include "ee/EEModSync.h"

EEModManager gModManager;

static const char* const kModsFolder = "Mods\\";
static const char* const kLoadOrderSection = "Mods";   // the game's config.ini: "<mod folder> = 0|1", in load order
static const char* const kLogFile = "mods.log";
// Without the blanks around it
static std::string EEModTrim(const std::string& inText)
{
    size_t theFirst = inText.find_first_not_of(" \t\r\n");
    if (theFirst == std::string::npos)
        return std::string();
    return inText.substr(theFirst, inText.find_last_not_of(" \t\r\n") - theFirst + 1);
}

// A whole file -> its bytes; false when it cannot be read
static bool EEModReadFile(const std::string& inPath, std::string& outData)
{
    FILE* theFile = PlatFOpen(inPath.c_str(), "rb");
    if (theFile == NULL)
        return false;
    outData.clear();
    char theChunk[4096];
    size_t theRead;
    while ((theRead = fread(theChunk, 1, sizeof(theChunk), theFile)) > 0)
        outData.append(theChunk, theRead);
    fclose(theFile);
    return true;
}

bool EEModIniFile::Read(const std::string& inPath)
{
    this->mSections.clear();
    std::string theText;
    if (!EEModReadFile(inPath, theText))
        return false;
    size_t theStart = 0;
    while (theStart < theText.size()) {
        size_t theEnd = theText.find('\n', theStart);
        if (theEnd == std::string::npos)
            theEnd = theText.size();
        std::string theLine = EEModTrim(theText.substr(theStart, theEnd - theStart));
        theStart = theEnd + 1;
        if (theLine.empty() || theLine[0] == ';' || theLine[0] == '#')
            continue;
        if (theLine[0] == '[' && theLine[theLine.size() - 1] == ']') {
            Section theSection;
            theSection.mName = EEModTrim(theLine.substr(1, theLine.size() - 2));
            this->mSections.push_back(theSection);
            continue;
        }
        size_t theEquals = theLine.find('=');
        if (theEquals == std::string::npos || this->mSections.empty())
            continue;
        this->mSections.back().mValues.push_back(
            std::make_pair(EEModTrim(theLine.substr(0, theEquals)), EEModTrim(theLine.substr(theEquals + 1))));
    }
    return true;
}

const EEModIniFile::Section* EEModIniFile::FindSection(const char* inName) const
{
    for (size_t i = 0; i < this->mSections.size(); i++) {
        if (PlatStrICmp(this->mSections[i].mName.c_str(), inName) == 0)
            return &this->mSections[i];
    }
    return NULL;
}

std::string EEModIniFile::Get(const char* inSection, const char* inName, const char* inDefault) const
{
    const Section* theSection = this->FindSection(inSection);
    if (theSection != NULL) {
        for (size_t i = 0; i < theSection->mValues.size(); i++) {
            if (PlatStrICmp(theSection->mValues[i].first.c_str(), inName) == 0)
                return theSection->mValues[i].second;
        }
    }
    return inDefault;
}

void EEModIniFile::Set(const char* inSection, const char* inName, const std::string& inValue)
{
    Section* theSection = NULL;
    for (size_t i = 0; i < this->mSections.size() && theSection == NULL; i++) {
        if (PlatStrICmp(this->mSections[i].mName.c_str(), inSection) == 0)
            theSection = &this->mSections[i];
    }
    if (theSection == NULL) {
        Section theNew;
        theNew.mName = inSection;
        this->mSections.push_back(theNew);
        theSection = &this->mSections.back();
    }
    for (size_t i = 0; i < theSection->mValues.size(); i++) {
        if (PlatStrICmp(theSection->mValues[i].first.c_str(), inName) == 0) {
            theSection->mValues[i].second = inValue;
            return;
        }
    }
    theSection->mValues.push_back(std::make_pair(std::string(inName), inValue));
}

bool EEModIniFile::Write(const std::string& inPath, const char* inHead) const
{
    FILE* theFile = PlatFOpen(inPath.c_str(), "wb");
    if (theFile == NULL)
        return false;
    if (inHead != NULL)
        fprintf(theFile, "; %s\r\n", inHead);
    for (size_t i = 0; i < this->mSections.size(); i++) {
        fprintf(theFile, "[%s]\r\n", this->mSections[i].mName.c_str());
        for (size_t k = 0; k < this->mSections[i].mValues.size(); k++)
            fprintf(theFile, "%s = %s\r\n", this->mSections[i].mValues[k].first.c_str(),
                    this->mSections[i].mValues[k].second.c_str());
    }
    return fclose(theFile) == 0;
}

EEModManager::EEModManager()
    : mHasStarted(false), mHasHostSettings(false), mHasModsChecksum(false), mModsChecksum(0)
{
}

void EEModManager::Log(const char* inFormat, ...)
{
    if (this->mModsDirectory.empty())
        return;
    FILE* theFile = PlatFOpen((this->mModsDirectory + kLogFile).c_str(), "ab");
    if (theFile == NULL)
        return;
    va_list theArguments;
    va_start(theArguments, inFormat);
    vfprintf(theFile, inFormat, theArguments);
    va_end(theArguments);
    fputs("\r\n", theFile);
    fclose(theFile);
}

// Every folder of Mods\ with a mod.ini, by folder name
void EEModManager::FindMods()
{
    this->mMods.clear();
    std::vector<std::string> theFolders;
    PlatFindData theEntry;
    PlatFind* theFind = PlatFindFirst((this->mModsDirectory + "*").c_str(), &theEntry);
    if (theFind != NULL) {
        do {
            if ((theEntry.mAttributes & PLAT_ATTR_DIRECTORY) != 0 && theEntry.mName[0] != '.')
                theFolders.push_back(theEntry.mName);
        } while (PlatFindNext(theFind, &theEntry) == PLAT_FILE_OK);
        PlatFindClose(theFind);
    }
    std::sort(theFolders.begin(), theFolders.end());
    for (size_t i = 0; i < theFolders.size(); i++) {
        EEMod theMod;
        theMod.mFolder = theFolders[i];
        theMod.mDirectory = this->mModsDirectory + theFolders[i] + "\\";
        EEModIniFile theIni;
        if (!theIni.Read(theMod.mDirectory + "mod.ini") || theIni.FindSection("Mod") == NULL)
            continue;   // not a mod: a folder of the player's own
        theMod.mID = theIni.Get("Mod", "Id", theMod.mFolder.c_str());
        if (theMod.mID.size() > kLongestName)
            theMod.mProblem = "its Id is longer than " + std::to_string(kLongestName) + " characters";
        theMod.mName = theIni.Get("Mod", "Name", theMod.mFolder.c_str());
        theMod.mVersion = theIni.Get("Mod", "Version", "");
        theMod.mDescription = theIni.Get("Mod", "Description", "");
        theMod.mNative = theIni.Get("Mod", "Native", "");
        theMod.mWindowTitle = theIni.Get("Mod", "WindowTitle", "");
        theMod.mGameVersion = theIni.Get("Mod", "GameVersion", "");
        theMod.mJoinChecksums = theIni.Get("Mod", "JoinChecksums", "");
        theMod.mCommunity = theIni.Get("Mod", "Community", "");
        std::string theKind = theIni.Get("Mod", "Kind", "simulation");
        theMod.mIsSimulation = PlatStrICmp(theKind.c_str(), "cosmetic") != 0;
        theMod.mIsDefaultOn = theIni.Get("Mod", "DefaultOn", "0") == std::string("1");
        if (theMod.mIsSimulation && PlatStrICmp(theKind.c_str(), "simulation") != 0)
            this->Log("%s: Kind = %s is neither simulation nor cosmetic: taken as simulation", theMod.mFolder.c_str(),
                      theKind.c_str());
        std::string theRequires = theIni.Get("Mod", "Requires", "");
        size_t theStart = 0;
        while (theStart <= theRequires.size()) {
            size_t theComma = theRequires.find(',', theStart);
            if (theComma == std::string::npos)
                theComma = theRequires.size();
            std::string theID = EEModTrim(theRequires.substr(theStart, theComma - theStart));
            if (!theID.empty())
                theMod.mRequires.push_back(theID);
            theStart = theComma + 1;
        }
        // (the files every player of a game reads alike, ee/EEModSync.h: a simulation mod's only, as nothing of a
        // cosmetic mod changes a game; an entry against the rules keeps the mod from running)
        const std::string theSync = theIni.Get("Mod", "Sync", "");
        std::string theSyncWhy;
        if (!theSync.empty() && !theMod.mIsSimulation)
            this->Log("%s: Sync is a simulation mod's, and the mod is cosmetic: not read", theMod.mFolder.c_str());
        else if (!EEModSyncParseEntries(theSync, theMod.mSync, theSyncWhy)) {
            theMod.mSync.clear();
            if (theMod.mProblem.empty())
                theMod.mProblem = "its Sync: " + theSyncWhy;
        }
        this->ReadOptions(theMod);
        this->mMods.push_back(theMod);
    }
}

// Orders the mods found as the game's config.ini lists them ([Mods]) and switches each on or off as it says; the
// folders it does not list follow, off unless their mod.ini says DefaultOn = 1, and the list is then written again
void EEModManager::ApplyLoadOrder()
{
    // the section is read from the file itself: its lines' order is the load order
    EEModIniFile theIni;
    char thePath[PLAT_MAX_PATH];
    if (PlatConfigGetPath(thePath, sizeof(thePath)) != 0)
        theIni.Read(thePath);
    const EEModIniFile::Section* theSection = theIni.FindSection(kLoadOrderSection);
    std::vector<EEMod> theOrdered;
    if (theSection != NULL) {
        for (size_t i = 0; i < theSection->mValues.size(); i++) {
            for (size_t k = 0; k < this->mMods.size(); k++) {
                if (PlatStrICmp(this->mMods[k].mFolder.c_str(), theSection->mValues[i].first.c_str()) != 0)
                    continue;
                this->mMods[k].mIsEnabled = theSection->mValues[i].second == "1";
                theOrdered.push_back(this->mMods[k]);
                this->mMods.erase(this->mMods.begin() + k);
                break;
            }
        }
    }
    bool theHasNew = !this->mMods.empty();
    for (size_t k = 0; k < this->mMods.size(); k++) {
        this->mMods[k].mIsEnabled = this->mMods[k].mIsDefaultOn;
        theOrdered.push_back(this->mMods[k]);
    }
    this->mMods = theOrdered;
    if (theHasNew)
        this->SaveLoadOrder();
}

// The mods that would run with the list as it stands: the ones switched on, each after the mods it requires; a mod
// whose requirement is missing or off does not run (mProblem says why)
std::vector<EEMod> EEModManager::ResolveActive() const
{
    std::vector<EEMod> thePending;
    for (size_t i = 0; i < this->mMods.size(); i++) {
        if (this->mMods[i].mIsEnabled)
            thePending.push_back(this->mMods[i]);
    }
    // a requirement that is not among them takes its mod out, and then the mods requiring that one
    bool theChanged = true;
    while (theChanged) {
        theChanged = false;
        for (size_t i = 0; i < thePending.size(); i++) {
            if (!thePending[i].mProblem.empty())
                continue;
            for (size_t r = 0; r < thePending[i].mRequires.size(); r++) {
                bool theFound = false;
                for (size_t k = 0; k < thePending.size(); k++) {
                    theFound = theFound || (thePending[k].mProblem.empty() &&
                                            PlatStrICmp(thePending[k].mID.c_str(), thePending[i].mRequires[r].c_str()) == 0);
                }
                if (!theFound) {
                    thePending[i].mProblem = "it requires " + thePending[i].mRequires[r] + ", which is not on";
                    theChanged = true;
                    break;
                }
            }
        }
    }
    std::vector<EEMod> theResult;
    theChanged = true;
    while (theChanged) {
        theChanged = false;
        for (size_t i = 0; i < thePending.size(); i++) {
            if (!thePending[i].mProblem.empty())
                continue;
            bool theReady = true;
            for (size_t r = 0; r < thePending[i].mRequires.size() && theReady; r++) {
                theReady = false;
                for (size_t k = 0; k < theResult.size(); k++)
                    theReady = theReady || PlatStrICmp(theResult[k].mID.c_str(), thePending[i].mRequires[r].c_str()) == 0;
            }
            if (!theReady)
                continue;
            theResult.push_back(thePending[i]);
            thePending.erase(thePending.begin() + i);
            theChanged = true;
            break;   // from the top again: the list's own order wherever the requirements allow it
        }
    }
    // what is left requires itself through others
    for (size_t i = 0; i < thePending.size(); i++) {
        if (thePending[i].mProblem.empty())
            thePending[i].mProblem = "its requirements form a circle";
        theResult.push_back(thePending[i]);
    }
    return theResult;
}

void EEModManager::Startup()
{
    if (this->mHasStarted)
        return;
    this->mHasStarted = true;
    char theRoot[PLAT_MAX_PATH];
    if (PlatPathGetDataRoot(theRoot, sizeof(theRoot)) == 0)
        return;
    this->mModsDirectory = std::string(theRoot) + kModsFolder;
    if (PlatPathGetAttributes(this->mModsDirectory.c_str()) == PLAT_ATTR_INVALID) {
        this->mModsDirectory.clear();   // no Mods folder: no mods, no log, nothing written
        return;
    }
    PlatDeleteFile((this->mModsDirectory + kLogFile).c_str());
    this->FindMods();
    this->ApplyLoadOrder();
    std::vector<EEMod> theResolved = this->ResolveActive();
    this->Log("%lu mod folder(s) found", (unsigned long)this->mMods.size());
    for (size_t i = 0; i < this->mMods.size(); i++) {
        if (!this->mMods[i].mIsEnabled)
            this->Log("  off  %s (%s %s)", this->mMods[i].mFolder.c_str(), this->mMods[i].mID.c_str(),
                      this->mMods[i].mVersion.c_str());
    }
    for (size_t i = 0; i < theResolved.size(); i++) {
        if (!theResolved[i].mProblem.empty()) {
            this->Log("  NOT RUNNING  %s: %s", theResolved[i].mFolder.c_str(), theResolved[i].mProblem.c_str());
            continue;
        }
        this->Log("  on   %s (%s %s, %s)", theResolved[i].mFolder.c_str(), theResolved[i].mID.c_str(),
                  theResolved[i].mVersion.c_str(), theResolved[i].mIsSimulation ? "simulation" : "cosmetic");
        this->mActive.push_back(theResolved[i]);
    }
}

unsigned long EEModManager::GetModsChecksum()
{
    if (this->mHasModsChecksum)
        return this->mModsChecksum;
    unsigned long theSum = 0;
    for (size_t i = 0; i < this->mActive.size(); i++) {
        if (!this->mActive[i].mIsSimulation)
            continue;
        theSum = (theSum * 31 + 1) & 0xfffffffful;
        // (its id and version: a mod's version stands for its files, which are not read. They differ per platform
        // (a native module is a .dll, .dylib or .so) and with what a build makes from its installs, so the same
        // version of a mod is trusted to play alike everywhere)
        const std::string theName = this->mActive[i].mID + "\n" + this->mActive[i].mVersion;
        for (size_t n = 0; n < theName.size(); n++)
            theSum = (theSum * 31 + (unsigned char)theName[n]) & 0xfffffffful;
        // (and its settings read while the data loads, as this player has them: they are part of how the mod plays, and
        // a game cannot give them to a joining player. The others it does, within the package's limits:
        // ee/EEModJoinWire.h. A cosmetic one never counts: each player keeps his own)
        for (size_t k = 0; k < this->mActive[i].mOptions.size(); k++) {
            const EEModOption& theOption = this->mActive[i].mOptions[k];
            if (theOption.mIsCosmetic || !theOption.mIsStartup)
                continue;
            const std::string theText = theOption.mKey + "=" + theOption.mValue;
            for (size_t n = 0; n < theText.size(); n++)
                theSum = (theSum * 31 + (unsigned char)theText[n]) & 0xfffffffful;
        }
        // (and what its native module registered in the class registries: ee/EEClassRegistry.h)
        EEClassRegistry::AddModToChecksum(this->mActive[i].mID, theSum);
        // (two players' logs side by side show which mod's share differs)
        this->Log("mods checksum: after %s %s, %08lx", this->mActive[i].mID.c_str(),
                  this->mActive[i].mVersion.c_str(), theSum);
    }
    this->mModsChecksum = theSum;
    this->mHasModsChecksum = true;
    return theSum;
}

// The last running simulation mod whose field (its member inField) is stated -> NULL when none states it
static const EEMod* EEModStating(const std::vector<EEMod>& inActive, std::string EEMod::* inField)
{
    const EEMod* theMod = NULL;
    for (size_t i = 0; i < inActive.size(); i++) {
        if (inActive[i].mIsSimulation && !(inActive[i].*inField).empty())
            theMod = &inActive[i];
    }
    return theMod;
}

const char* EEModManager::GetWindowTitle() const
{
    const EEMod* theMod = EEModStating(this->mActive, &EEMod::mWindowTitle);
    return theMod != NULL ? theMod->mWindowTitle.c_str() : NULL;
}

const char* EEModManager::GetGameVersion() const
{
    const EEMod* theMod = EEModStating(this->mActive, &EEMod::mGameVersion);
    return theMod != NULL ? theMod->mGameVersion.c_str() : NULL;
}

const char* EEModManager::GetJoinChecksums() const
{
    const EEMod* theMod = EEModStating(this->mActive, &EEMod::mJoinChecksums);
    return theMod != NULL ? theMod->mJoinChecksums.c_str() : NULL;
}

const char* EEModManager::GetCommunity() const
{
    const EEMod* theMod = EEModStating(this->mActive, &EEMod::mCommunity);
    return theMod != NULL ? theMod->mCommunity.c_str() : NULL;
}

void EEModManager::LogStatedNames()
{
    const char* const theKeys[] = {"WindowTitle", "GameVersion", "JoinChecksums", "Community"};
    std::string EEMod::* const theFields[] = {&EEMod::mWindowTitle, &EEMod::mGameVersion, &EEMod::mJoinChecksums,
                                              &EEMod::mCommunity};
    static_assert(sizeof(theKeys) / sizeof(*theKeys) == sizeof(theFields) / sizeof(*theFields), "a key per field");
    for (size_t k = 0; k < sizeof(theKeys) / sizeof(*theKeys); k++) {
        const EEMod* theTaken = EEModStating(this->mActive, theFields[k]);
        for (size_t i = 0; i < this->mActive.size(); i++) {
            const EEMod& theMod = this->mActive[i];
            if ((theMod.*theFields[k]).empty())
                continue;
            if (&theMod == theTaken)
                this->Log("%s = %s: %s's (the game's own replaced)", theKeys[k], (theMod.*theFields[k]).c_str(),
                          theMod.mFolder.c_str());
            else if (!theMod.mIsSimulation)
                this->Log("%s = %s of %s not taken: a cosmetic mod's", theKeys[k], (theMod.*theFields[k]).c_str(),
                          theMod.mFolder.c_str());
            else
                this->Log("%s = %s of %s not taken: %s states one later in the load order", theKeys[k],
                          (theMod.*theFields[k]).c_str(), theMod.mFolder.c_str(), theTaken->mFolder.c_str());
        }
    }
}

const EEMod* EEModManager::FindActive(const std::string& inID) const
{
    for (size_t i = 0; i < this->mActive.size(); i++) {
        if (PlatStrICmp(this->mActive[i].mID.c_str(), inID.c_str()) == 0)
            return &this->mActive[i];
    }
    return NULL;
}

bool EEModManager::IsActiveBefore(const std::string& inID, const EEMod& inThan) const
{
    for (size_t i = 0; i < this->mActive.size(); i++) {
        if (&this->mActive[i] == &inThan || this->mActive[i].mID == inThan.mID)
            return false;
        if (PlatStrICmp(this->mActive[i].mID.c_str(), inID.c_str()) == 0)
            return true;
    }
    return false;
}

void EEModManager::ClearLayers()
{
    for (size_t i = 0; i < this->mActive.size(); i++)
        this->mActive[i].mLayers.clear();
}

void EEModManager::FindRequirers(const std::string& inID, std::vector<std::string>& outIDs,
                                 std::vector<std::string>& outWhy) const
{
    std::vector<std::string> theFound(1, inID);
    for (size_t g = 0; g < theFound.size(); g++) {
        // (a mod that requires it goes with it, as ResolveActive takes out a mod whose requirement is not on)
        for (size_t i = 0; i < this->mActive.size(); i++) {
            bool theIsFound = false;
            for (size_t f = 0; f < theFound.size() && !theIsFound; f++)
                theIsFound = PlatStrICmp(this->mActive[i].mID.c_str(), theFound[f].c_str()) == 0;
            if (theIsFound)
                continue;
            for (size_t r = 0; r < this->mActive[i].mRequires.size(); r++) {
                if (PlatStrICmp(this->mActive[i].mRequires[r].c_str(), theFound[g].c_str()) != 0)
                    continue;
                theFound.push_back(this->mActive[i].mID);
                outIDs.push_back(this->mActive[i].mID);
                outWhy.push_back("it requires " + theFound[g] + ", which is not running");
                break;
            }
        }
    }
}

std::vector<std::string> EEModManager::LeaveOut(const std::string& inID, const std::string& inWhy)
{
    std::vector<std::string> theGone(1, inID);
    std::vector<std::string> theWhy(1, inWhy);
    this->FindRequirers(inID, theGone, theWhy);
    std::vector<std::string> theRequirers;
    for (size_t g = 0; g < theGone.size(); g++) {
        for (size_t i = 0; i < this->mActive.size(); i++) {
            if (PlatStrICmp(this->mActive[i].mID.c_str(), theGone[g].c_str()) != 0)
                continue;
            this->Log("%s: NOT RUNNING, %s", this->mActive[i].mFolder.c_str(), theWhy[g].c_str());
            EEModDropRegistrations(this->mActive[i].mID);   // (what its native module registered goes with it)
            if (g > 0)
                theRequirers.push_back(this->mActive[i].mName);
            this->mLeftOut.push_back(this->mActive[i].mFolder);
            this->mActive.erase(this->mActive.begin() + i);
            break;
        }
    }
    return theRequirers;
}

void EEModDropRegistrations(const std::string& inModID)
{
    EEModDropHandlers(inModID);          // its handlers of the events, its scripts' and its native module's
    EEClassRegistry::DropMod(inModID);   // its native module's classes: the game's own again (or an earlier mod's)
    EEModDropProperties(inModID);        // its fields of the saved property store, its script's and its module's
    EEModDropCivilizations(inModID);     // its script's civilization tags and traits
    EEModDropMapSizes(inModID);          // its map sizes, its script's and its native module's
    EEModDropCameraShapes(inModID);      // its camera shapes, its script's and its native module's
    EEModDropSaveLayout(inModID);        // its native module's save layout: the game writes its own again
    EEModDropOwnState(inModID);          // its native module's writer and reader of its own saved state
    EEModDropOverrides(inModID);         // its module's overrides: what lay under them again (ee/EEModOverride.h)
}

std::vector<std::string> EEMod::GetRoots() const
{
    std::vector<std::string> theRoots(1, this->mDirectory);
    for (size_t i = 0; i < this->mLayers.size(); i++)
        theRoots.push_back(this->mDirectory + this->mLayers[i] + "\\");
    return theRoots;
}

void EEModManager::SetEnabled(unsigned long inIndex, bool inEnabled)
{
    if (inIndex < this->mMods.size())
        this->mMods[inIndex].mIsEnabled = inEnabled;
}

void EEModManager::Move(unsigned long inFrom, unsigned long inTo)
{
    if (inFrom >= this->mMods.size() || inTo >= this->mMods.size() || inFrom == inTo)
        return;
    EEMod theMod = this->mMods[inFrom];
    this->mMods.erase(this->mMods.begin() + inFrom);
    this->mMods.insert(this->mMods.begin() + inTo, theMod);
}

bool EEModManager::NeedsRestart() const
{
    std::vector<EEMod> theResolved = this->ResolveActive();
    size_t theCount = 0;
    for (size_t i = 0; i < theResolved.size(); i++) {
        if (!theResolved[i].mProblem.empty())
            continue;
        // (a mod this start left out, LeaveOut: the list did not change it)
        bool theIsLeftOut = false;
        for (size_t k = 0; k < this->mLeftOut.size(); k++)
            theIsLeftOut = theIsLeftOut || this->mLeftOut[k] == theResolved[i].mFolder;
        if (theIsLeftOut)
            continue;
        if (theCount >= this->mActive.size() || this->mActive[theCount].mFolder != theResolved[i].mFolder)
            return true;
        // (a running mod's data script read its Startup settings when the game started; the others apply at once)
        const EEMod& theRunning = this->mActive[theCount];
        if (theRunning.mOptions.size() != theResolved[i].mOptions.size())
            return true;
        for (size_t k = 0; k < theRunning.mOptions.size(); k++) {
            if (theRunning.mOptions[k].mIsStartup && theRunning.mOptions[k].mValue != theResolved[i].mOptions[k].mValue)
                return true;
        }
        theCount++;
    }
    return theCount != this->mActive.size();
}

bool EEModManager::SaveLoadOrder() const
{
    if (this->mModsDirectory.empty())
        return false;
    // the section is made again whole, so its lines stand in the list's order
    PlatConfigDelete(kLoadOrderSection, NULL);
    bool theOK = true;
    for (size_t i = 0; i < this->mMods.size(); i++)
        theOK = PlatConfigSetInt(kLoadOrderSection, this->mMods[i].mFolder.c_str(), this->mMods[i].mIsEnabled ? 1 : 0) != 0
                && theOK;
    return theOK;
}

void EEModManager::ReloadLoadOrder()
{
    if (this->mModsDirectory.empty())
        return;
    this->FindMods();
    this->ApplyLoadOrder();
}
