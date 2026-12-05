// EEModDatabase: the db tables as the running mods change them (new unit, not in the original game; EEModDatabase.h).
#include <stdlib.h>
#include <windows.h>
#include <stdio.h>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "platform/PlatFile.h"
#include "platform/PlatMessage.h"
#include "platform/PlatString.h"
#include "lle/GEColor.h"
#include "lle/FSFileSpec.h"
#include "lle/FSMemoryFile.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"

#include "ee/EEClassRegistry.h"
#include "ee/EEModEvents.h"
#include "ee/EEModManager.h"
#include "ee/EEModDataFiles.h"
#include "ee/EEModNative.h"
#include "ee/EEUnitRoles.h"

#include "../Database/EEDataText.h"
#include "EEModDatabase.h"
#include "EEModSettingsPage.h"
#include "EEModTable.h"
#include "lle/UResourceFile.h"
#include "lle/UWideString.h"
#include "ee/EEStringIDs.h"
#include "ee/EETechTreeTechID.h"
#include "ee/EEModUI.h"

extern UResourceFile* gResource;   // the game's strings (ee/EmpireEarth.h)
extern UWideString gGameVersion;   // the version a client presents to a host (ee/EmpireEarth.h)

EEModDatabase gModDatabase;

// "db\dbWorld.dat" -> "dbworld"; empty when the name is not a .dat's
static std::string EEModTableStem(const std::string& inName)
{
    size_t theSlash = inName.find_last_of("\\/");
    std::string theStem = theSlash == std::string::npos ? inName : inName.substr(theSlash + 1);
    if (theStem.size() <= 4 || PlatStrICmp(theStem.c_str() + theStem.size() - 4, ".dat") != 0)
        return std::string();
    theStem.resize(theStem.size() - 4);
    for (size_t i = 0; i < theStem.size(); i++) {
        if (theStem[i] >= 'A' && theStem[i] <= 'Z')
            theStem[i] += 'a' - 'A';
    }
    return theStem;
}

// the running simulation mods' Data folders, as the data path searches them (ee/EEModDataFiles.h)
static std::vector<std::string> sDataFolders;

const std::vector<std::string>& EEModDataFolders()
{
    return sDataFolders;
}

bool EEModFindDataFile(const std::string& inRelative, std::string& outPath)
{
    for (size_t i = 0; i < sDataFolders.size(); i++) {
        std::string thePath = sDataFolders[i] + inRelative;
        unsigned long theAttributes = PlatPathGetAttributes(thePath.c_str());
        if (theAttributes != PLAT_ATTR_INVALID && (theAttributes & PLAT_ATTR_DIRECTORY) == 0) {
            outPath = thePath;
            return true;
        }
    }
    return false;
}

void EEModAddDataDirectories(FSPath* inPath)
{
    // the mods start first, here and nowhere else, their scripts on the game's own files: a script says which of its
    // mod's folders are used
    gModDatabase.Start(inPath);
    sDataFolders.clear();   // (the folders of the path being made: a path made again lists them again)
    if (gModManager.GetModCount() == 0)
        return;
    for (unsigned long i = 0; i < gModManager.GetActiveCount(); i++) {
        const EEMod& theMod = gModManager.GetActive(i);
        // (a mod whose script failed, or the script of a mod it requires, is gone here as a mod left out is:
        // ee/EEModNative.h)
        if (!gModDatabase.GetFailure(theMod.mID).empty())
            continue;
        std::vector<std::string> theRoots = theMod.GetRoots();
        for (size_t k = 0; k < theRoots.size(); k++) {
            std::string theData = theRoots[k] + "Data\\";
            if (PlatPathGetAttributes(theData.c_str()) == PLAT_ATTR_INVALID)
                continue;
            inPath->AddDirectory(FSFileSpec(UString(theData.c_str())), false);   // (in front)
            // (the folders a reader of its own files asks, the random map's: a simulation mod's only, as what they
            // hold is the simulation's and the join's checksum leaves a cosmetic mod out)
            if (theMod.mIsSimulation)
                sDataFolders.insert(sDataFolders.begin(), theData);   // (in front, as on the path)
            else if (PlatPathGetAttributes((theData + "Random Map Scripts").c_str()) != PLAT_ATTR_INVALID)
                gModManager.Log("%s: its %sData\\Random Map Scripts are not read: a cosmetic mod brings no map script",
                                theMod.mFolder.c_str(), k == 0 ? "" : (theMod.mLayers[k - 1] + "\\").c_str());
            gModManager.Log("%s: its %sData folder is searched ahead of the game's", theMod.mFolder.c_str(),
                            k == 0 ? "" : (theMod.mLayers[k - 1] + "\\").c_str());
        }
    }
}

void EEModDatabase::Start(FSPath* inPath)
{
    if (this->mHasStarted)
        return;
    this->mHasStarted = true;
    gModManager.Startup();   // (first: the message kinds registered next depend on the running mods, ee/EEModJoin.h)
    EERegisterGameClasses();   // (the game's own, with or without mods: a mod's module registers over them)
    if (gModManager.GetModCount() == 0)
        return;   // no mod folder: nothing of the mods' runs
    UResourceFile::sStringOverride = EEModGetText;   // (the mods' texts by key: EEModStrings.cpp)
    this->mPath = inPath;
    this->mPath->Reference();   // (kept for the session: the game replaces its data path, a script asks later)
    EEModLoadNatives(this->mPath);   // (a mod whose module fails is no longer among the running ones)
    // the game's version, shown and presented to a host or a client: a running simulation mod's when one states it
    // (mod.ini's GameVersion; its window title, WindowTitle, is taken where the window is made, EEInitializePart1)
    if (gModManager.GetGameVersion() != NULL)
        gGameVersion = UWideString(gModManager.GetGameVersion());
    gModManager.LogStatedNames();
    this->RunScripts();
}

void EEModDatabase::ShowLeftOut(const std::string& inName, const std::string& inWhy,
                                const std::vector<std::string>& inWithIt)
{
    std::string theText = "The mod \"" + inName + "\" has a problem and is left out of this game:\n\n" + inWhy;
    if (!inWithIt.empty()) {
        theText += "\n\nThe mods that require it are left out with it:";
        for (size_t i = 0; i < inWithIt.size(); i++)
            theText += "\n    " + inWithIt[i];
    }
    PlatMessageShow("Empire Earth: mod", theText.c_str(), PLAT_MESSAGE_ERROR);
}

EEModDatabase::EEModDatabase()
    : mFirstEpoch(-1), mPath(NULL), mHasStarted(false), mHasPrerequisites(false)
{
}

void EEModDatabase::Clear()
{
    for (std::map<std::string, EEModTable*>::iterator it = this->mTables.begin(); it != this->mTables.end(); ++it)
        delete it->second;
    this->mTables.clear();
    this->mPrerequisites.clear();
    this->mDependents.clear();
    this->mWithoutEpoch.clear();
    for (unsigned long i = 0; i < kModOwnNumberCount; i++)
        this->mOwnNumbers[i].clear();
    this->mEpochNames.clear();
    this->mEpochSources.clear();
    this->mFirstEpoch = -1;
    EEModClearStrings();   // (the texts and new strings the mods gave)
    this->mHasPrerequisites = false;
    EEModClearUnitRoles();   // (the roles the scripts set: ee/EEUnitRoles.h)
}

void EEModDatabase::DropTable(const std::string& inName)
{
    std::map<std::string, EEModTable*>::iterator theFound = this->mTables.find(EEModTableStem(inName + ".dat"));
    if (theFound != this->mTables.end()) {
        delete theFound->second;
        this->mTables.erase(theFound);
    }
}

static const char kTechTreeTable[] = "dbtechtree";

void EEModDatabase::ReadPrerequisites()
{
    if (this->mHasPrerequisites)
        return;
    this->mHasPrerequisites = true;
    std::map<std::string, EEModTable*>::iterator theFound = this->mTables.find(kTechTreeTable);
    if (theFound == this->mTables.end() || !(theFound->second->HasOwnLists() || theFound->second->HasOwnMarks()))
        return;
    EEModTable* theTable = theFound->second;
    for (long i = 0; i < theTable->GetRowCount(); i++) {
        EEModValue theID;
        std::string theError;
        if (!(theTable->HasOwnList(i) || theTable->HasOwnMark(i)) || !theTable->Get(i, "mID", 0, theID, theError))
            continue;
        if (theTable->HasOwnMark(i))
            this->mWithoutEpoch[(long)theID.mNumber] = theTable->GetOwnMark(i);
        if (!theTable->HasOwnList(i))
            continue;
        const std::vector<long>& theList = theTable->GetOwnList(i);
        this->mPrerequisites[(long)theID.mNumber] = theList;
        for (unsigned long k = 0; k < theList.size(); k++)
            this->mDependents[theList[k]].push_back((long)theID.mNumber);
    }
}

bool EEModDatabase::GetPrerequisites(long inID, std::vector<long>& outList)
{
    this->ReadPrerequisites();
    std::map<long, std::vector<long> >::const_iterator theList = this->mPrerequisites.find(inID);
    if (theList == this->mPrerequisites.end())
        return false;
    outList = theList->second;
    return true;
}

void EEModDatabase::GetDependents(long inID, std::vector<long>& outList)
{
    this->ReadPrerequisites();
    std::map<long, std::vector<long> >::const_iterator theList = this->mDependents.find(inID);
    if (theList != this->mDependents.end())
        outList = theList->second;
}

bool EEModDatabase::GetHasNoEpoch(long inID, bool& outHasNoEpoch)
{
    this->ReadPrerequisites();
    std::map<long, bool>::const_iterator theMark = this->mWithoutEpoch.find(inID);
    if (theMark == this->mWithoutEpoch.end())
        return false;
    outHasNoEpoch = theMark->second;
    return true;
}

// (read once, where the scripts have run: RunScripts; the game's threads only read them from then on. A unit's row
// is keyed by its unit_type, a technology's by its id, another table's by its place, which is the record's index in
// the file the game reads)
void EEModDatabase::ReadOwnNumbers()
{
    for (std::map<std::string, EEModTable*>::iterator it = this->mTables.begin(); it != this->mTables.end(); ++it) {
        EEModTable* theTable = it->second;
        for (unsigned long k = 0; k < kModOwnNumberCount; k++) {
            const char* theField = EEModGetOwnNumberName((EEModOwnNumber)k);
            if (!theTable->IsOwnNumber(theField))
                continue;
            for (long i = 0; i < theTable->GetRowCount(); i++) {
                if (!theTable->HasOwnNumber(i, theField))
                    continue;
                long theKey = i;
                if (it->first == "dbobjects" || it->first == "dbtechtree") {
                    EEModValue theType;
                    std::string theError;
                    if (!theTable->Get(i, it->first == "dbobjects" ? "mUnitType" : "mID", 0, theType, theError))
                        continue;
                    theKey = (long)theType.mNumber;
                }
                this->mOwnNumbers[k][theKey] = theTable->GetOwnNumber(i, theField);
            }
        }
    }
}

bool EEModDatabase::GetOwnNumber(EEModOwnNumber inNumber, long inKey, double& outValue) const
{
    std::map<long, double>::const_iterator theNumber = this->mOwnNumbers[inNumber].find(inKey);
    if (theNumber == this->mOwnNumbers[inNumber].end())
        return false;
    outValue = theNumber->second;
    return true;
}

bool EEModDatabase::FirstOwnNumberKey(EEModOwnNumber inNumber, long& outKey) const
{
    for (std::map<long, double>::const_iterator it = this->mOwnNumbers[inNumber].begin();
         it != this->mOwnNumbers[inNumber].end(); ++it) {
        if (it->second != 0.0) {
            outKey = it->first;
            return true;
        }
    }
    return false;
}

bool EEModGetOwnNumber(EEModOwnNumber inNumber, long inKey, double& outValue)
{
    return gModDatabase.GetOwnNumber(inNumber, inKey, outValue);
}

bool EEModFirstOwnNumberKey(EEModOwnNumber inNumber, long& outKey)
{
    return gModDatabase.FirstOwnNumberKey(inNumber, outKey);
}

double EEModGetUnitNumber(long inUnitType, EEModOwnNumber inNumber)
{
    double theNumber = 0.0;
    gModDatabase.GetOwnNumber(inNumber, inUnitType, theNumber);
    return theNumber;
}

void EEModGetHasNoEpoch(long inID, bool& ioHasNoEpoch)
{
    bool theHasNoEpoch = false;
    if (gModDatabase.GetHasNoEpoch(inID, theHasNoEpoch))
        ioHasNoEpoch = theHasNoEpoch;
}

std::string EEModGetOriginalEpochTitle(long inStableID)
{
    UWideString theText;
    if (inStableID < 0 || inStableID >= kOriginalEpochCount || gResource == NULL
        || gResource->GetString(IDS_EPOCH_NAME_FIRST + inStableID, theText) != 0 || (const char*)theText == NULL)
        return std::string();
    return std::string((const char*)theText);
}

bool EEModGetEpochName(long inStableID, std::string& outName)
{
    std::map<long, std::string>::const_iterator theName = gModDatabase.mEpochNames.find(inStableID);
    if (theName == gModDatabase.mEpochNames.end())
        return false;
    outName = theName->second;
    return true;
}

// (a string of the interface's own, as the Mods page's tool tips are: EEModSetInterfaceText)
long EEModGetEpochNameID(long inStableID)
{
    std::string theName;
    if (!EEModGetEpochName(inStableID, theName))
        return -1;
    char theKey[48];
    sprintf(theKey, "epoch_name_%ld", inStableID);
    return EEModSetInterfaceText(theKey, theName);
}

long EEModGetEpochSource(long inStableID)
{
    std::map<long, long>::const_iterator theSource = gModDatabase.mEpochSources.find(inStableID);
    return theSource == gModDatabase.mEpochSources.end() ? -1 : theSource->second;
}

long EEModGetFirstEpoch()
{
    return gModDatabase.mFirstEpoch;
}

void EEModGetPrerequisites(long inID, std::vector<long>& ioPrerequisites)
{
    std::vector<long> theList;
    if (gModDatabase.GetPrerequisites(inID, theList))
        ioPrerequisites = theList;
}

void EEModGetDependents(long inID, std::vector<long>& outDependents)
{
    gModDatabase.GetDependents(inID, outDependents);
}

std::string EEModDatabase::GetFailure(const std::string& inModID) const
{
    std::map<std::string, std::string>::const_iterator theFound = this->mFailures.find(inModID);
    return theFound == this->mFailures.end() ? std::string() : theFound->second;
}

EEModTable* EEModDatabase::GetTable(const std::string& inName, std::string& outError)
{
    std::string theStem = EEModTableStem(inName + ".dat");
    std::map<std::string, EEModTable*>::iterator theFound = this->mTables.find(theStem);
    if (theFound != this->mTables.end())
        return theFound->second;
    const EEDTTable* theSpec = EEModTable::FindSpec(theStem);
    if (theSpec == NULL) {
        outError = "there is no table " + inName;
        return NULL;
    }
    std::vector<unsigned char> theData;
    if (this->mPath == NULL || !EEDbReadBaseFile(this->mPath, UString(("db\\" + theStem + ".dat").c_str()), theData)) {
        outError = "the table " + inName + " cannot be read";
        return NULL;
    }
    EEModTable* theTable = new EEModTable;
    if (!theTable->Load(theSpec, theData, outError)) {
        delete theTable;
        return NULL;
    }
    this->mTables[theStem] = theTable;
    return theTable;
}

// Runs the running mods' data scripts in load order. A mod whose script fails is left out, with the running mods that
// require it, and the tables are made again from the game's own files without them, so nothing of a half-run script
// stays.
void EEModDatabase::RunScripts()
{
    bool theAgain = true;
    while (theAgain) {
        theAgain = false;
        this->Clear();
        EEModCloseScripts();
        gModManager.ClearLayers();
        for (unsigned long i = 0; i < gModManager.GetActiveCount() && !theAgain; i++) {
            const EEMod& theMod = gModManager.GetActive(i);
            if (this->mFailures.count(theMod.mID) != 0)
                continue;
            std::string theError;
            long theFileCount = 0;
            EEModReadStrings(theMod, theMod.mDirectory);   // (its texts by key: its scripts may name its new strings)
            if (EEModRunScripts(theMod, theError, theFileCount)) {
                if (theFileCount < 0)
                    gModManager.Log("%s: its main.lua ran", theMod.mFolder.c_str());
                else if (theFileCount > 0)
                    gModManager.Log("%s: its %ld Lua file(s) ran", theMod.mFolder.c_str(), theFileCount);
                continue;
            }
            this->mFailures[theMod.mID] = theError;
            gModManager.Log("%s: NOT RUNNING, its script failed: %s", theMod.mFolder.c_str(), theError.c_str());
            // (the running mods that require it fail with it, the ones LeaveOut would take out with it: each is
            // logged and its registrations are dropped, and it stays among the running mods as its requirement does,
            // ee/EEModNative.h)
            std::vector<std::string> theRequirers;
            std::vector<std::string> theWhy;
            gModManager.FindRequirers(theMod.mID, theRequirers, theWhy);
            std::vector<std::string> theNames;
            for (size_t k = 0; k < theRequirers.size(); k++) {
                const EEMod* theRequirer = gModManager.FindActive(theRequirers[k]);
                if (theRequirer == NULL || this->mFailures.count(theRequirer->mID) != 0)
                    continue;
                this->mFailures[theRequirer->mID] = theWhy[k];
                gModManager.Log("%s: NOT RUNNING, %s", theRequirer->mFolder.c_str(), theWhy[k].c_str());
                EEModDropRegistrations(theRequirer->mID);
                theNames.push_back(theRequirer->mName);
            }
            ShowLeftOut(theMod.mName, theError, theNames);
            theAgain = true;
        }
    }
    // the rows' own numbers the scripts gave (EEModGetOwnNumber), once, before any game asks
    this->ReadOwnNumbers();
    // the events of ee.ui.on's handlers, on the controls and forms as the scripts left them (ee/EEModUI.h)
    EEModUIWriteEvents();
    // the Game Settings screen's Mods page, at places of the screen the mods' controls do not take
    EEModSettingsAddControls(*this);
    for (std::map<std::string, EEModTable*>::iterator it = this->mTables.begin(); it != this->mTables.end(); ++it) {
        if (it->second->IsChanged())
            gModManager.Log("table %s: changed by the mods (%ld rows)", it->first.c_str(), it->second->GetRowCount());
    }
    // TEST ONLY: an event announced once the scripts have run, to try a handler without playing up to its moment (an
    // event its handlers are given nothing for)
    const char* theTestEvent = getenv("EE_TEST_MOD_EVENT");
    const EEModEvent* theEvent = theTestEvent != NULL ? EEModFindEvent(theTestEvent) : NULL;
    if (theEvent != NULL && theEvent->mArguments[0] == 0)
        gModManager.Log("TEST ONLY: %s announced, %lu handler(s) ran", theTestEvent, EEModFireEvent(theTestEvent));
}

bool EEModDatabase::FindFile(const UString& inName, FSFileSpec*& outFile)
{
    // (the mods have started: EEModAddDataDirectories, before the game reads any table. Asked before, it would find
    // no mod)
    if (gModManager.GetModCount() == 0)
        return false;   // no mod folder: nothing of the mods' is there
    std::map<std::string, EEModTable*>::iterator theFound = this->mTables.find(EEModTableStem((const char*)inName));
    if (theFound == this->mTables.end() || !theFound->second->IsChanged())
        return false;
    std::vector<unsigned char> theData;
    theFound->second->Save(theData);
    unsigned char* theBuffer = new unsigned char[theData.size() ? theData.size() : 1];
    if (!theData.empty())
        memcpy(theBuffer, &theData[0], theData.size());
    outFile = new FSMemoryFile(theBuffer, (unsigned long)theData.size(), 1000, true);   // owns theBuffer
    return true;
}
