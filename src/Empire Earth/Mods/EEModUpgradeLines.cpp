// EEModUpgradeLines: a unit's line of upgrades declared by a mod, ee.upgrade_line (new unit, not in the original game;
// EEModDatabase.h). The rows are the game's own kind of upgrade, as its Musketeer to Grenadier is: a technology of
// kind 7 whose researched event makes the new unit's technology available (an effect of kind 8), the old unit's
// obsolete (kind 9) and every unit of the old class one of the new (kind 19); the new unit's technology in the old
// one's slot, the upgrade in the slot above it, both in the research lists of the buildings that train the old unit.
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include <map>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/UResourceFile.h"
#include "lle/UWideString.h"

#include "ee/EEEvent.h"
#include "ee/EEModManager.h"

#include "EEModDatabase.h"
#include "EEModTable.h"

extern UResourceFile* gResource;   // the game's strings (ee/EmpireEarth.h)

// A technology researched once at a building (an upgrade, a research), not a unit trained (EETechTreeNode::mKind)
static const long kTechKindResearch = 7;
// The command panel's slots run 16 to a row: the slot above another is 16 on (phase4/MODDING_API_DESIGN.md section 6)
static const long kSlotsPerRow = 16;
// The costs of a technology's record by resource (EEResourceType: food 2 to iron 6), EEModUpgradeLine::mCosts' order
static const char* const kCostFields[] = {"mCost2", "mCost3", "mCost4", "mCost5", "mCost6"};

// The mod that made the line out of each unit class, by class: whose line a later one replaces
static std::map<long, std::string> sLineMods;

// The tables a line reads and writes, with the first error any read or write met
struct EEModLineTables {
    EEModTable* mTree;
    EEModTable* mUnits;
    EEModTable* mEvents;
    EEModTable* mEffects;
    EEModTable* mButtons;
    std::string mError;

    long Get(EEModTable* inTable, long inRow, const char* inField, long inIndex = 0)
    {
        EEModValue theValue;
        std::string theError;
        if (inRow < 0 || inRow >= inTable->GetRowCount()
            || !inTable->Get(inRow, inField, inIndex, theValue, theError)) {
            if (this->mError.empty())
                this->mError = inTable->GetName() + " " + inField + ": " + theError;
            return 0;
        }
        return (long)theValue.mNumber;
    }

    void Set(EEModTable* inTable, long inRow, const char* inField, double inValue, long inIndex = 0)
    {
        std::string theError;
        if (!inTable->Set(inRow, inField, inIndex, EEModValue(inValue), theError) && this->mError.empty())
            this->mError = inTable->GetName() + " " + inField + ": " + theError;
    }

    void SetText(EEModTable* inTable, long inRow, const char* inField, const std::string& inText)
    {
        std::string theError;
        if (!inTable->Set(inRow, inField, 0, EEModValue(inText), theError) && this->mError.empty())
            this->mError = inTable->GetName() + " " + inField + ": " + theError;
    }

    // The technology of that id -> its row, -1 when no technology has it (an epoch's own row is no technology)
    long FindTechnology(long inID)
    {
        if (inID <= 0)
            return -1;
        for (long i = 0; i < this->mTree->GetRowCount(); i++) {
            if (this->mTree->FindGroupHead(i) != i && this->Get(this->mTree, i, "mID") == inID)
                return i;
        }
        return -1;
    }

    // The unit of that class -> its row, -1 when none
    long FindUnit(long inClass)
    {
        for (long i = 0; i < this->mUnits->GetRowCount(); i++) {
            if (this->Get(this->mUnits, i, "mUnitType") == inClass)
                return i;
        }
        return -1;
    }

    // The effects of the technology's researched event that convert units (kind 19) -> their rows
    std::vector<long> GetConversions(long inTech)
    {
        std::vector<long> theConversions;
        const long theEvent = this->Get(this->mTree, inTech, "mResearchedEvent");
        if (theEvent <= 0 || theEvent >= this->mEvents->GetRowCount())
            return theConversions;
        const long theCount = this->mEvents->GetFieldCount(theEvent, "effects");
        for (long k = 0; k < theCount; k++) {
            const long theEffect = this->Get(this->mEvents, theEvent, "effects", k);
            if (theEffect > 0 && theEffect < this->mEffects->GetRowCount()
                && this->Get(this->mEffects, theEffect, "mKind") == kEffectKindConvertUnits)
                theConversions.push_back(theEffect);
        }
        return theConversions;
    }

    // The upgrade (a shown technology whose event converts units) out of the class inClass (inField "mUnitClass")
    // or into it ("mNewUnitClass") -> its row, -1 when none
    long FindUpgrade(long inClass, const char* inField)
    {
        for (long i = 0; i < this->mTree->GetRowCount(); i++) {
            if (this->mTree->FindGroupHead(i) == i || this->Get(this->mTree, i, "mObsoletedByDefault") != 0)
                continue;
            std::vector<long> theConversions = this->GetConversions(i);
            for (size_t k = 0; k < theConversions.size(); k++) {
                if (this->Get(this->mEffects, theConversions[k], inField) == inClass)
                    return i;
            }
        }
        return -1;
    }

    // The epoch's place in the chain of epochs (the first's 0) -> -1 when the epoch of that id is out of the chain
    long GetEpochPlace(long inID)
    {
        if (this->mEpochPlaces.empty()) {
            std::map<long, long> theNexts;
            for (long i = 0; i < this->mTree->GetRowCount(); i++) {
                if (this->mTree->FindGroupHead(i) == i)
                    theNexts[this->Get(this->mTree, i, "mID")] = this->Get(this->mTree, i, "mNextEpoch");
            }
            long theEpoch = gModDatabase.mFirstEpoch >= 0 ? gModDatabase.mFirstEpoch : this->Get(this->mTree, 0, "mID");
            // (the chain from its first; an epoch out of it, or a loop's second time round, stops it)
            for (long thePlace = 0; theNexts.count(theEpoch) != 0 && this->mEpochPlaces.count(theEpoch) == 0;
                 thePlace++) {
                this->mEpochPlaces[theEpoch] = thePlace;
                theEpoch = theNexts[theEpoch];
            }
        }
        std::map<long, long>::const_iterator thePlace = this->mEpochPlaces.find(inID);
        return thePlace != this->mEpochPlaces.end() ? thePlace->second : -1;
    }
    std::map<long, long> mEpochPlaces;   // (by epoch id, read when first asked: a line moves no epoch)

    // The tech tree's row of the serial inSerial now (a row made moves the rows after it)
    long Tech(unsigned long inSerial) const { return this->mTree->FindRowBySerial(inSerial); }

    // A technology made a copy of the one of the serial inFrom under the epoch of the serial inHead, with an id of its
    // own and the name inName -> its serial
    unsigned long CopyTechnology(unsigned long inFrom, unsigned long inHead, const std::string& inName)
    {
        long theRow = this->mTree->AddRow(this->Tech(inFrom), -1);
        if (this->mTree->FindGroupHead(theRow) != this->Tech(inHead))
            theRow = this->mTree->MoveToGroup(theRow, this->Tech(inHead));
        this->mTree->SetOwnMark(theRow, false);
        this->Set(this->mTree, theRow, "mID", (double)this->mTree->FindFreeTechnologyID(this->Tech(inHead)));
        this->SetText(this->mTree, theRow, "label", inName);
        return this->mTree->GetRowSerial(theRow);
    }

    // The technology's prerequisites given whole, as a script's prerequisites = { ... } gives them
    void SetPrerequisites(long inTech, const std::vector<long>& inList)
    {
        static const char* const kFields[] = {"mPrerequisite1", "mPrerequisite2", "mPrerequisite3", "mPrerequisite4"};
        for (unsigned long i = 0; i < sizeof(kFields) / sizeof(kFields[0]); i++)
            this->Set(this->mTree, inTech, kFields[i], 0.0);
        this->mTree->SetOwnList(inTech, inList);
    }

    // A new effect at the effects' end, of the kind inKind on the technology inTech -> its row (its number)
    long AddEffect(long inKind, long inTech, long inFrom, long inTo)
    {
        const long theRow = this->mEffects->AddRow(0, -1);
        static const char* const kZero[] = {"mValue", "mOffset", "mFactor", "mAreaEffect", "mTerrainType"};
        static const char* const kNone[] = {"mUnitSet", "mMediaIndex", "mAttribute", "mSoundID"};
        for (unsigned long i = 0; i < sizeof(kZero) / sizeof(kZero[0]); i++)
            this->Set(this->mEffects, theRow, kZero[i], 0.0);
        for (unsigned long i = 0; i < sizeof(kNone) / sizeof(kNone[0]); i++)
            this->Set(this->mEffects, theRow, kNone[i], -1.0);
        this->Set(this->mEffects, theRow, "mKind", (double)inKind);
        this->Set(this->mEffects, theRow, "mTechnology", (double)inTech);
        this->Set(this->mEffects, theRow, "mUnitClass", (double)inFrom);
        this->Set(this->mEffects, theRow, "mNewUnitClass", (double)inTo);
        return theRow;
    }

    // A new button, a copy of inFrom's, in the slot inSlot with the hot key inHotKey, named inName -> its row
    long AddButton(long inFrom, long inSlot, long inHotKey, const std::string& inName)
    {
        const long theRow = this->mButtons->AddRow(inFrom, -1);
        this->SetText(this->mButtons, theRow, "label", inName);
        this->Set(this->mButtons, theRow, "mPosition", (double)inSlot);
        this->Set(this->mButtons, theRow, "mHotKey", (double)inHotKey);
        return theRow;
    }

    // The technology inID added to the research list of the unit of the class inClass, unless it is there (its room
    // the caller's to check)
    void AddResearch(long inClass, long inID)
    {
        const long theUnit = this->FindUnit(inClass);
        if (theUnit < 0)
            return;
        const long theCount = this->Get(this->mUnits, theUnit, "mNumAttributes");
        for (long i = 0; i < theCount; i++) {
            if (this->Get(this->mUnits, theUnit, "mAttributes", i) == inID)
                return;
        }
        this->Set(this->mUnits, theUnit, "mAttributes", (double)inID, theCount);
        this->Set(this->mUnits, theUnit, "mNumAttributes", (double)(theCount + 1));
    }
};

// The text of the game's string inID (UTF-8), in the install's language -> empty when there is none
static std::string EEModStringText(long inID)
{
    UWideString theText;
    if (inID <= 0 || !(EEModGetText(inID, theText) || (gResource != NULL && gResource->GetString(inID, theText) == 0))
        || (const char*)theText == NULL)
        return std::string();
    return EEModScriptText((const char*)theText);
}

// The string id of the name of an upgrade into the unit whose name is the string inNameID, of the class inClass: the
// string "<the unit's name's key>_upgrade" a mod gives, else a new one of that key made of the game's "Upgrade to %s"
// (mod_upgrade_to, in the install's language) and the unit's name, as a civilization's upgrade into a replacing unit
// is named (EEModCivilizations.cpp) -> -1 when no id is left
static long EEModUpgradeNameString(long inNameID, long inClass)
{
    std::string theKey = EEModGetStringKey(inNameID);
    if (theKey.empty()) {
        char theNumbered[32];
        snprintf(theNumbered, sizeof(theNumbered), "unit_%ld", inClass);
        theKey = theNumbered;
    }
    theKey += "_upgrade";
    const long theID = EEModFindString(theKey);
    if (theID >= 0)
        return theID;
    std::string theName = EEModScriptText(EEModGameString("mod_upgrade_to").c_str());
    const size_t theAt = theName.find("%s");
    if (theAt != std::string::npos)
        theName.replace(theAt, 2, EEModStringText(inNameID));
    return EEModSetText(theKey, theName);
}

bool EEModAddUpgradeLine(const EEMod& inMod, const EEModUpgradeLine& inLine, long& outUpgrade, std::string& outError)
{
    EEModLineTables theTables;
    EEModTable** const theWanted[] = {&theTables.mTree, &theTables.mUnits, &theTables.mEvents, &theTables.mEffects,
                                      &theTables.mButtons};
    const char* const theNames[] = {"dbtechtree", "dbobjects", "dbevents", "dbeffects", "dbbuttons"};
    for (unsigned long i = 0; i < sizeof(theNames) / sizeof(theNames[0]); i++) {
        *theWanted[i] = gModDatabase.GetTable(theNames[i], outError);
        if (*theWanted[i] == NULL)
            return false;
    }
    EEModTable* const theTree = theTables.mTree;
    EEModTable* const theUnits = theTables.mUnits;

    // ---- what the line is made from, every refusal before any row is made
    if (inLine.mOld == inLine.mNew) {
        outError = "the old unit and the new one are the same unit";
        return false;
    }
    const long theOldClass = theTables.Get(theUnits, inLine.mOld, "mUnitType");
    const long theNewClass = theTables.Get(theUnits, inLine.mNew, "mUnitType");
    const std::string theOldName = theUnits->GetRowName(inLine.mOld);
    const std::string theNewName = theUnits->GetRowName(inLine.mNew);
    const long theOldTech = theTables.FindTechnology(theTables.Get(theUnits, inLine.mOld, "mTechnology"));
    if (theOldTech < 0) {
        outError = "the old unit, " + theOldName + ", has no technology that trains it";
        return false;
    }
    const long theEpochID = theTables.Get(theTree, inLine.mEpoch, "mID");
    const long theOldEpoch = theTables.Get(theTree, theTree->FindGroupHead(theOldTech), "mID");
    if (theTables.GetEpochPlace(theEpochID) < theTables.GetEpochPlace(theOldEpoch)) {
        outError = "the upgrade's epoch comes before " + theOldName + "'s own";
        return false;
    }
    long theNewTech = theTables.FindTechnology(theTables.Get(theUnits, inLine.mNew, "mTechnology"));
    if (theNewTech == theOldTech)
        theNewTech = -1;
    // the upgrade into the old unit: the new one needs it, as Grenadier Upgrade needs Musketeer Upgrade, and gives
    // its cost and time; else another unit upgrade of a building that trains the old unit, the latest of the epochs
    // up to the line's, gives its time
    const long theInto = theTables.FindUpgrade(theOldClass, "mNewUnitClass");
    const long theOldBuilding = theTree->GetFieldCount(theOldTech, "parents") > 0
                                    ? theTables.Get(theTree, theOldTech, "parents") : -1;
    long theLike = theInto;
    long theLikePlace = -1;
    for (long i = 0; i < theTree->GetRowCount() && theInto < 0; i++) {
        if (theTree->FindGroupHead(i) == i || theTables.Get(theTree, i, "mKind") != kTechKindResearch
            || theTables.GetConversions(i).empty())
            continue;
        bool theAtBuilding = false;
        for (long k = 0; k < theTree->GetFieldCount(i, "parents"); k++)
            theAtBuilding = theAtBuilding || theTables.Get(theTree, i, "parents", k) == theOldBuilding;
        const long thePlace = theTables.GetEpochPlace(theTables.Get(theTree, theTree->FindGroupHead(i), "mID"));
        if (theAtBuilding && thePlace <= theTables.GetEpochPlace(theEpochID) && thePlace > theLikePlace) {
            theLike = i;
            theLikePlace = thePlace;
        }
    }
    if (!inLine.mHasCosts && theInto < 0) {
        outError = "no upgrade turns another unit into " + theOldName + " to take the cost from: give cost = { ... }";
        return false;
    }
    for (long k = 0; k < theTree->GetFieldCount(theOldTech, "parents"); k++) {
        const long theBuilding = theTables.FindUnit(theTables.Get(theTree, theOldTech, "parents", k));
        if (theBuilding >= 0 && theTables.Get(theUnits, theBuilding, "mNumAttributes") + 2
                                    > theUnits->GetFieldCount(theBuilding, "mAttributes")) {
            outError = "the research list of " + theUnits->GetRowName(theBuilding) + " has no room for the line";
            return false;
        }
    }
    if (!theTables.mError.empty()) {
        outError = theTables.mError;
        return false;
    }

    // ---- a line out of the old unit there already, the game's or a mod's: the later one wins, the earlier is hidden
    const long theReplaced = theTables.FindUpgrade(theOldClass, "mUnitClass");
    if (theReplaced >= 0) {
        std::map<long, std::string>::const_iterator theMod = sLineMods.find(theOldClass);
        gModManager.Log("%s: ee.upgrade_line: %s -> %s replaces %s's upgrade \"%s\"", inMod.mFolder.c_str(),
                        theOldName.c_str(), theNewName.c_str(),
                        theMod != sLineMods.end() ? theMod->second.c_str() : "the game",
                        theTree->GetRowName(theReplaced).c_str());
        theTables.Set(theTree, theReplaced, "mObsoletedByDefault", 1.0);
    }
    sLineMods[theOldClass] = inMod.mFolder;

    // (the tech tree's rows by their serials from here: each technology made moves the rows after it)
    const unsigned long theEpoch = theTree->GetRowSerial(inLine.mEpoch);
    const unsigned long theOld = theTree->GetRowSerial(theOldTech);
    const long theOldID = theTables.Get(theTree, theOldTech, "mID");
    const long theOldHotKey = theTables.Get(theTree, theOldTech, "mHotKey");
    const long theOldButton = theTables.Get(theTree, theOldTech, "mButton");
    const long theOldSlot = theTables.Get(theTables.mButtons, theOldButton, "mPosition");
    std::vector<long> theBuildings;
    for (long k = 0; k < theTree->GetFieldCount(theOldTech, "parents"); k++)
        theBuildings.push_back(theTables.Get(theTree, theOldTech, "parents", k));
    long theCosts[sizeof(kCostFields) / sizeof(kCostFields[0])];
    for (unsigned long i = 0; i < sizeof(kCostFields) / sizeof(kCostFields[0]); i++)
        theCosts[i] = inLine.mHasCosts ? inLine.mCosts[i] : theTables.Get(theTree, theInto, kCostFields[i]);
    const long theBuildTime = theLike >= 0 ? theTables.Get(theTree, theLike, "mBuildTime") : -1;
    const long theLikeButton = theLike >= 0 ? theTables.Get(theTree, theLike, "mButton") : theOldButton;
    const long theIntoID = theInto >= 0 ? theTables.Get(theTree, theInto, "mID") : 0;
    const long theIntoButton = theInto >= 0 ? theTables.Get(theTree, theInto, "mButton") : -1;

    // ---- the new unit's technology: its own, shown, else one made from the old unit's
    const std::string theUpgradeName = theNewName + " Upgrade";
    unsigned long theNew;
    if (theNewTech >= 0) {
        theNew = theTree->GetRowSerial(theNewTech);
    } else {
        theNew = theTables.CopyTechnology(theOld, theEpoch, theNewName);
        theTables.Set(theTree, theTables.Tech(theNew), "mUnitClass", (double)theNewClass);
        theTables.Set(theUnits, inLine.mNew, "mTechnology",
                      (double)theTables.Get(theTree, theTables.Tech(theNew), "mID"));
    }
    theTables.Set(theTree, theTables.Tech(theNew), "mObsoletedByDefault", 0.0);
    theTables.Set(theTree, theTables.Tech(theNew), "mHotKey", (double)theOldHotKey);
    long theNewButton = theTables.Get(theTree, theTables.Tech(theNew), "mButton");
    if (theNewButton <= 0 || theNewButton >= theTables.mButtons->GetRowCount())
        theNewButton = theOldButton;
    theTables.Set(theTree, theTables.Tech(theNew), "mButton",
                  (double)theTables.AddButton(theNewButton, theOldSlot,
                                              theTables.Get(theTables.mButtons, theOldButton, "mHotKey"), theNewName));
    const long theNewID = theTables.Get(theTree, theTables.Tech(theNew), "mID");

    // ---- the upgrade: a research of the old unit's buildings, in the line's epoch
    const long theUpgrade = theTables.Tech(theTables.CopyTechnology(theOld, theEpoch, theUpgradeName));
    const long theUpgradeID = theTables.Get(theTree, theUpgrade, "mID");
    theTables.Set(theTree, theUpgrade, "mKind", (double)kTechKindResearch);
    theTables.Set(theTree, theUpgrade, "mMakesUnit", 0.0);
    theTables.Set(theTree, theUpgrade, "mUnitClass", 0.0);
    theTables.Set(theTree, theUpgrade, "mHotKey", -1.0);
    theTables.Set(theTree, theUpgrade, "mObsoleteEvent", 0.0);
    theTables.Set(theTree, theUpgrade, "mObsoletedByDefault", 0.0);
    theTables.Set(theTree, theUpgrade, "mCountsTowardEpoch", 0.0);
    const long theNameID = EEModUpgradeNameString(theTables.Get(theUnits, inLine.mNew, "mNameStringID"), theNewClass);
    theTables.Set(theTree, theUpgrade, "mNameID", theNameID >= 0 ? (double)theNameID : 0.0);
    for (unsigned long i = 0; i < sizeof(kCostFields) / sizeof(kCostFields[0]); i++)
        theTables.Set(theTree, theUpgrade, kCostFields[i], (double)theCosts[i]);
    if (theBuildTime >= 0)
        theTables.Set(theTree, theUpgrade, "mBuildTime", (double)theBuildTime);
    std::vector<long> theNeeds;
    if (theInto >= 0)
        theNeeds.push_back(theIntoID);
    theTables.SetPrerequisites(theUpgrade, theNeeds);
    // its button: the one of the upgrade into the old unit, else a copy of a unit upgrade's (its picture) in the slot
    // above the old unit's
    const long theUpgradeButton = theInto >= 0 ? theIntoButton
                                               : theTables.AddButton(theLikeButton, theOldSlot + kSlotsPerRow, -1,
                                                                     theUpgradeName);
    theTables.Set(theTree, theUpgrade, "mButton", (double)theUpgradeButton);

    // ---- the upgrade's researched event: the new unit's technology available, the old one's obsolete, every old
    // unit a new one
    std::vector<double> theEffects;
    theEffects.push_back((double)theTables.AddEffect(kEffectKindSetPrerequisite, theNewID, -1, -1));
    theEffects.push_back((double)theTables.AddEffect(kEffectKindMakeObsolete, theOldID, -1, -1));
    theEffects.push_back((double)theTables.AddEffect(kEffectKindConvertUnits, theNewID, theOldClass, theNewClass));
    const long theEvent = theTables.mEvents->AddRow(0, -1);
    theTables.SetText(theTables.mEvents, theEvent, "label", theUpgradeName + " Researched");
    std::string theError;
    if (!theTables.mEvents->SetList(theEvent, "effects", theEffects, theError) && theTables.mError.empty())
        theTables.mError = "dbevents effects: " + theError;
    theTables.Set(theTree, theUpgrade, "mResearchedEvent", (double)theEvent);
    theTables.SetPrerequisites(theTables.Tech(theNew), std::vector<long>(1, theUpgradeID));

    // ---- both on the panels of the buildings that train the old unit (room checked above)
    for (size_t k = 0; k < theBuildings.size(); k++) {
        theTables.AddResearch(theBuildings[k], theUpgradeID);
        theTables.AddResearch(theBuildings[k], theNewID);
    }
    if (!theTables.mError.empty()) {
        outError = theTables.mError;
        return false;
    }
    gModManager.Log("%s: ee.upgrade_line: %s -> %s, upgrade %ld (%s), event %ld", inMod.mFolder.c_str(),
                    theOldName.c_str(), theNewName.c_str(), theUpgradeID, theUpgradeName.c_str(), theEvent);
    outUpgrade = theUpgrade;
    return true;
}

void EEModDropUpgradeLines()
{
    sLineMods.clear();
}
