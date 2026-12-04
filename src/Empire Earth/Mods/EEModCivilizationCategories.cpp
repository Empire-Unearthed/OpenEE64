// EEModCivilizationCategories: the categories of civilization upgrades the mods add to the Civilization Builder's
// (new unit, not in the original game; ee/EEModCivilizations.h).
#include <windows.h>
#include <string.h>

#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"

#include "ee/EECivilizationManager.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModDataFiles.h"
#include "ee/EEModManager.h"

#include "EEModDatabase.h"

// A category a mod added, and its number in the game's table once the categories loaded
struct EEModAddedCategory {
    std::string mModID;
    EEModCivilizationCategory mCategory;
    long mNumber;                           // -1 until EEModMakeCivilizationCategories gives it a place
    long mScriptCategory;                   // a script's: its place in sScriptCategories; -1 for a module's
};

// A power of a script's category: the trait it gives, of the same name
struct EEModScriptPower {
    std::string mName;
    std::string mKey;                       // its name's string key (civ_power_<the name as a tag>)
    long mCost;                             // its points in the Civilization Builder
};

// A category a script declared (ee.civ_builder.category)
struct EEModScriptCategory {
    std::string mModID;
    std::string mName;
    std::string mKey;                       // its name's string key (civ_category_<the name as a tag>)
    std::vector<EEModScriptPower> mPowers;  // its levels from kCivilizationFirstPowerLevel, in the order declared
};

static std::vector<EEModAddedCategory> sCategories;
// How many categories the game's file has: the table's first ones
static unsigned long sFileCategories;
static std::vector<EEModScriptCategory> sScriptCategories;

// The value of a power's level: none of the game's levels reads it, but a level of value 0 is not on offer
// (EECBUIListBox::FormatUpgrade); Art of Conquest's powers' value
static const float kPowerLevelValue = 0.01f;
// The unit set of a script's category, the game's category Civ - General's: a bought level is applied once for each
// unit class of the set, its trait granted once
static const long kPowersUnitSet = 0x66;

bool EEModAddCivilizationCategory(const std::string& inModID, const EEModCivilizationCategory& inCategory,
                                  std::string& outWhy)
{
    if (inCategory.mMake == NULL || inCategory.mApplyLevel == NULL) {
        outWhy = "a category has a function that makes its record and one that applies its levels";
        return false;
    }
    EEModAddedCategory theAdded;
    theAdded.mModID = inModID;
    theAdded.mCategory = inCategory;
    theAdded.mNumber = -1;
    theAdded.mScriptCategory = -1;
    sCategories.push_back(theAdded);
    return true;
}

bool EEModAddsCivilizationCategories()
{
    return !sCategories.empty();
}

// The categories dropped: the mod's (its module's and its scripts'), or every script's when inModID is NULL
static void EEModDropCategoriesOf(const std::string* inModID)
{
    std::vector<EEModAddedCategory> theKept;
    std::vector<EEModScriptCategory> theScripts;
    for (size_t i = 0; i < sCategories.size(); i++) {
        EEModAddedCategory theAdded = sCategories[i];
        if (inModID != NULL ? theAdded.mModID == *inModID : theAdded.mScriptCategory >= 0)
            continue;
        if (theAdded.mScriptCategory >= 0) {
            theScripts.push_back(sScriptCategories[theAdded.mScriptCategory]);
            theAdded.mScriptCategory = (long)theScripts.size() - 1;
        }
        theKept.push_back(theAdded);
    }
    sCategories = theKept;
    sScriptCategories = theScripts;
}

void EEModDropCivilizationCategories(const std::string& inModID)
{
    EEModDropCategoriesOf(&inModID);
}

void EEModDropScriptCivilizationCategories()
{
    EEModDropCategoriesOf(NULL);
}

// The next category to place, of those not yet placed (inIsPlaced): the one that asks for the table's next number,
// else the first that asks for none, else the first that asks for one it cannot have -> -1 when all are placed
static long EEModNextCategory(const std::vector<bool>& inIsPlaced, unsigned long inNumber)
{
    long theFree = -1;
    long theAny = -1;
    for (size_t i = 0; i < sCategories.size(); i++) {
        if (inIsPlaced[i])
            continue;
        if (sCategories[i].mCategory.mNumber == inNumber)
            return (long)i;
        if (theFree < 0 && sCategories[i].mCategory.mNumber == 0)
            theFree = (long)i;
        if (theAny < 0)
            theAny = (long)i;
    }
    return theFree >= 0 ? theFree : theAny;
}

void EEModMakeCivilizationCategories(EECivilizationManager& ioManager, long inLastDatabaseID, long inLastIndex)
{
    const unsigned long theRoom = sizeof(ioManager.mCategories) / sizeof(ioManager.mCategories[0]);
    std::vector<bool> theIsPlaced(sCategories.size(), false);
    sFileCategories = ioManager.mCategoryCount;
    for (long i = EEModNextCategory(theIsPlaced, ioManager.mCategoryCount); i >= 0;
         i = EEModNextCategory(theIsPlaced, ioManager.mCategoryCount)) {
        theIsPlaced[i] = true;
        EEModAddedCategory& theAdded = sCategories[i];
        const unsigned long theWanted = theAdded.mCategory.mNumber;
        if (ioManager.mCategoryCount >= theRoom) {
            gModManager.Log("%s: its civilization category %s is not added: the table's %lu are taken",
                            theAdded.mModID.c_str(), theAdded.mCategory.mName, theRoom);
            continue;
        }
        if (theWanted != 0 && theWanted != ioManager.mCategoryCount)
            gModManager.Log("%s: its civilization category %s is not number %lu, as it asks: it is number %lu",
                            theAdded.mModID.c_str(), theAdded.mCategory.mName, theWanted, ioManager.mCategoryCount);
        EECivilizationCategoryEntry theEntry;
        memset(&theEntry, 0, sizeof(EECivilizationCategoryEntry));
        theEntry.mDatabaseID = ++inLastDatabaseID;
        theEntry.mIndex = ++inLastIndex;
        theAdded.mNumber = ioManager.mCategoryCount;
        theAdded.mCategory.mMake(theAdded.mNumber, theEntry);
        ioManager.AddCategory(theEntry);
    }
}

bool EEModIsFixedCategory(unsigned long inCategory)
{
    if (inCategory < sFileCategories)
        return true;
    for (size_t i = 0; i < sCategories.size(); i++) {
        if (sCategories[i].mNumber == (long)inCategory)
            return sCategories[i].mCategory.mNumber == inCategory;
    }
    return false;
}

bool EEModApplyCivilizationLevel(unsigned long inCategory, EEUnitClassUpgrade* inUpgrade, unsigned long inIndex,
                                 long inUnitType, float inValue, EEPlayer* inPlayer)
{
    for (size_t i = 0; i < sCategories.size(); i++) {
        if (sCategories[i].mNumber == (long)inCategory)
            return sCategories[i].mCategory.mApplyLevel(inCategory, inUpgrade, inIndex, inUnitType, inValue,
                                                        inPlayer);
    }
    return false;
}

long EEModGetCivilizationLevelNameID(unsigned long inCategory, unsigned long inIndex)
{
    for (size_t i = 0; i < sCategories.size(); i++) {
        const EEModAddedCategory& theAdded = sCategories[i];
        if (theAdded.mNumber == (long)inCategory && theAdded.mCategory.mLevelNameID != NULL)
            return theAdded.mCategory.mLevelNameID(inCategory, inIndex);
    }
    return -1;
}

// ---- the scripts' categories

// The script's category of the game's number inCategory
static const EEModScriptCategory* EEModFindScriptCategory(unsigned long inCategory)
{
    for (size_t i = 0; i < sCategories.size(); i++) {
        if (sCategories[i].mNumber == (long)inCategory && sCategories[i].mScriptCategory >= 0)
            return &sScriptCategories[sCategories[i].mScriptCategory];
    }
    return NULL;
}

// The power of the script's category at that level -> NULL below its powers and past them
static const EEModScriptPower* EEModFindScriptPower(unsigned long inCategory, unsigned long inIndex)
{
    const EEModScriptCategory* theCategory = EEModFindScriptCategory(inCategory);
    if (theCategory == NULL || inIndex < kCivilizationFirstPowerLevel ||
        inIndex - kCivilizationFirstPowerLevel >= theCategory->mPowers.size())
        return NULL;
    return &theCategory->mPowers[inIndex - kCivilizationFirstPowerLevel];
}

// A script's category's record: its name, the unit set Civ - General's, no cost per pick, a level for each power
static void EEModMakeScriptCategory(unsigned long inCategory, EECivilizationCategoryEntry& ioEntry)
{
    const EEModScriptCategory* theCategory = EEModFindScriptCategory(inCategory);
    ioEntry.mNameID = EEModFindString(theCategory->mKey);
    ioEntry.mUnitSet = kPowersUnitSet;
    for (size_t i = 0; i < theCategory->mPowers.size(); i++) {
        EECivilizationUpgradeValue& theLevel = ioEntry.mLevels[kCivilizationFirstPowerLevel - 1 + i];
        theLevel.mValue = kPowerLevelValue;
        theLevel.mBonus = theCategory->mPowers[i].mCost / 100.0f;
    }
}

// A power bought: its trait the player's (asked once for each unit class of the category's unit set: granted the first
// time, EEModGrantPlayerTrait)
static bool EEModApplyScriptLevel(unsigned long inCategory, EEUnitClassUpgrade* inUpgrade, unsigned long inIndex,
                                  long inUnitType, float inValue, EEPlayer* inPlayer)
{
    const EEModScriptPower* thePower = EEModFindScriptPower(inCategory, inIndex);
    if (thePower == NULL)
        return false;
    EEModGrantPlayerTrait(inPlayer, EEModFindScriptCategory(inCategory)->mModID, thePower->mName);
    return true;
}

static long EEModScriptLevelNameID(unsigned long inCategory, unsigned long inIndex)
{
    const EEModScriptPower* thePower = EEModFindScriptPower(inCategory, inIndex);
    return thePower != NULL ? EEModFindString(thePower->mKey) : -1;
}

// The string of the key: the mod's text of it (its Strings file's, or a script's ee.text) where it has one, else inText
static bool EEModNameString(const std::string& inKey, const std::string& inText, std::string& outWhy)
{
    if (EEModFindString(inKey) >= 0 || EEModSetText(inKey, inText) >= 0)
        return true;
    outWhy = "no id is left for its name's new string \"" + inKey + "\"";
    return false;
}

long EEModAddScriptCategory(const std::string& inModID, const std::string& inName, std::string& outWhy)
{
    // (a civilization file names a category by its name alone: another mod's of the same name refused)
    for (size_t i = 0; i < sScriptCategories.size(); i++) {
        if (EEModTagKey(sScriptCategories[i].mName) != EEModTagKey(inName))
            continue;
        if (sScriptCategories[i].mModID == inModID)
            return (long)i;
        outWhy = "the mod " + sScriptCategories[i].mModID + " has a category of that name";
        return -1;
    }
    for (size_t i = 0; i < sCategories.size(); i++) {
        if (sCategories[i].mScriptCategory < 0 && EEModTagKey(sCategories[i].mCategory.mName) == EEModTagKey(inName)) {
            outWhy = "the mod " + sCategories[i].mModID + " has a category of that name";
            return -1;
        }
    }
    EEModScriptCategory theCategory;
    theCategory.mModID = inModID;
    theCategory.mName = inName;
    theCategory.mKey = "civ_category_" + EEModTagKey(inName);
    if (!EEModNameString(theCategory.mKey, inName, outWhy))
        return -1;
    EEModAddedCategory theAdded;
    theAdded.mModID = inModID;
    theAdded.mCategory.mName = "of a script";
    theAdded.mCategory.mNumber = 0;
    theAdded.mCategory.mMake = EEModMakeScriptCategory;
    theAdded.mCategory.mApplyLevel = EEModApplyScriptLevel;
    theAdded.mCategory.mLevelNameID = EEModScriptLevelNameID;
    theAdded.mNumber = -1;
    theAdded.mScriptCategory = (long)sScriptCategories.size();
    sScriptCategories.push_back(theCategory);
    sCategories.push_back(theAdded);
    return theAdded.mScriptCategory;
}

bool EEModAddScriptPower(long inCategory, const std::string& inName, long inCost,
                         const std::vector<std::pair<long, long> >& inReplacements,
                         const std::vector<EEModLook>& inLooks, std::string& outWhy)
{
    EEModScriptCategory& theCategory = sScriptCategories[inCategory];
    const unsigned long theLevels = sizeof(EECivilizationCategoryEntry::mLevels) / sizeof(EECivilizationUpgradeValue);
    if (theCategory.mPowers.size() >= theLevels - (kCivilizationFirstPowerLevel - 1)) {
        outWhy = "the category has all the powers it has room for";
        return false;
    }
    EEModScriptPower thePower;
    thePower.mName = inName;
    thePower.mKey = "civ_power_" + EEModTagKey(inName);
    thePower.mCost = inCost;
    if (!EEModNameString(thePower.mKey, inName, outWhy))
        return false;
    std::vector<std::string> theNoTags;
    if (!EEModDeclareTrait(theCategory.mModID, inName, inReplacements, inLooks, theNoTags, outWhy))
        return false;
    theCategory.mPowers.push_back(thePower);
    return true;
}

// ---- an upgrade's names

// The name of the category of that number: a mod's category's own, else its row's label (dbcivilization)
static std::string EEModCategoryName(unsigned long inCategory)
{
    for (size_t i = 0; i < sCategories.size(); i++) {
        const EEModAddedCategory& theAdded = sCategories[i];
        if (theAdded.mNumber != (long)inCategory)
            continue;
        if (theAdded.mScriptCategory >= 0)
            return sScriptCategories[theAdded.mScriptCategory].mName;
        return theAdded.mCategory.mName;
    }
    const char* theLabel = gCivilizationManager.mCategories[inCategory].mLabel;
    return std::string(theLabel, strnlen(theLabel, sizeof(EECivilizationCategoryEntry::mLabel)));
}

// The string id of a level's name, as the Civilization Builder names it (EECBUIListBox::FormatUpgrade)
static long EEModLevelNameID(unsigned long inCategory, unsigned long inIndex)
{
    long theNameID = EEModGetCivilizationLevelNameID(inCategory, inIndex);
    if (theNameID < 0)
        theNameID = inIndex < kCivilizationFirstPowerLevel ? inIndex + IDS_CIV_BONUS_BASE
                                                           : inIndex + IDS_CIV_POWER_BASE;
    return theNameID;
}

bool EEModGetUpgradeName(unsigned short inUpgrade, std::string& outCategory, std::string& outLevel)
{
    unsigned long theCategory = inUpgrade >> 6;
    if (theCategory < kGameCivilizationCategories || theCategory >= gCivilizationManager.mCategoryCount)
        return false;
    outCategory = EEModCategoryName(theCategory);
    outLevel = EEModGetStringKey(EEModLevelNameID(theCategory, inUpgrade & 0x3f));
    return !outCategory.empty() && !outLevel.empty();
}

bool EEModFindUpgrade(const std::string& inCategory, const std::string& inLevel, unsigned short& outUpgrade)
{
    const long theLevelID = EEModFindString(inLevel);
    if (theLevelID < 0)
        return false;
    for (unsigned long c = 0; c < gCivilizationManager.mCategoryCount; c++) {
        if (PlatStrICmp(EEModCategoryName(c).c_str(), inCategory.c_str()) != 0)
            continue;
        const EECivilizationCategoryEntry& theEntry = gCivilizationManager.mCategories[c];
        // (a level of value 0 is not on offer, EECBUIListBox::FormatUpgrade)
        for (unsigned long i = 1; i <= gCivilizationManager.mLevelCount; i++) {
            if (theEntry.mLevels[i - 1].mValue != 0.0f && EEModLevelNameID(c, i) == theLevelID) {
                outUpgrade = (unsigned short)((c << 6) | i);
                return true;
            }
        }
    }
    return false;
}

void EEModLogCivilizationCategories()
{
    if (gModManager.GetActiveCount() == 0)
        return;
    for (unsigned long c = 0; c < gCivilizationManager.mCategoryCount; c++) {
        const EECivilizationCategoryEntry& theEntry = gCivilizationManager.mCategories[c];
        std::string theLevels;
        // (a level of value 0 is not on offer, EECBUIListBox::FormatUpgrade)
        for (unsigned long i = 1; i <= gCivilizationManager.mLevelCount; i++) {
            std::string theKey = theEntry.mLevels[i - 1].mValue != 0.0f ? EEModGetStringKey(EEModLevelNameID(c, i))
                                                                          : std::string();
            if (!theKey.empty())
                theLevels += (theLevels.empty() ? "" : ", ") + theKey;
        }
        gModManager.Log("civilization category %lu \"%s\": %s", c, EEModCategoryName(c).c_str(),
                        theLevels.empty() ? "no level on offer" : theLevels.c_str());
    }
}
