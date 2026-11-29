// EEModSaveLayout: the save layout of a running mod (new unit, not in the original game; ee/EEModSaveLayout.h).
#include <windows.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"   // (with <vector>, what ee/EESaveGameFiles.h requires)
#include "platform/PlatString.h"

#include "ee/EEModManager.h"
#include "ee/EEModSaveBlock.h"
#include "ee/EEModSaveLayout.h"
#include "ee/EESaveGameFiles.h"
#include "ee/EETechTreeTechID.h"   // kOriginalEpochCount

// The version the Empire Earth build wrote before it wrote the original's 231 (DEVIATIONS.md, "The epochs are a
// chain"): such a save, with no mods block, is the game's own layout, and is taken while no mod's layout stands
static const unsigned long kEarlierSaveGameMinorVersion = 250;

// The id of the mod whose layout stands; empty while the game writes its own
static std::string sLayoutModID;
// Whether that mod reads the files of its layout that carry no mods block too
static bool sLayoutReadsFilesWithNoBlock;
// The epoch count of the original game whose layout it is (a saved option's "random epoch" value)
static unsigned long sLayoutEpochCount;

bool EEModRegisterSaveLayout(const std::string& inModID, unsigned long inMinorVersion, bool inReadsFilesWithNoBlock,
                             unsigned long inOriginalEpochCount, std::string& outWhy)
{
    char theText[96];
    if (inMinorVersion <= kSaveGameMinorVersion) {
        sprintf(theText, "the version %lu, which is not above the game's own (%lu)", inMinorVersion,
                kSaveGameMinorVersion);
        outWhy = theText;
        return false;
    }
    if (!sLayoutModID.empty() && PlatStrICmp(sLayoutModID.c_str(), inModID.c_str()) != 0) {
        const EEMod* theOther = gModManager.FindActive(sLayoutModID);
        outWhy = "a save layout while the mod " + (theOther != NULL ? theOther->mName : sLayoutModID) + "'s stands";
        return false;
    }
    sLayoutModID = inModID;
    sLayoutReadsFilesWithNoBlock = inReadsFilesWithNoBlock;
    sLayoutEpochCount = inOriginalEpochCount;
    gSaveGameMinorVersion = inMinorVersion;
    return true;
}

void EEModDropSaveLayout(const std::string& inModID)
{
    if (sLayoutModID.empty() || PlatStrICmp(sLayoutModID.c_str(), inModID.c_str()) != 0)
        return;
    sLayoutModID.clear();
    sLayoutReadsFilesWithNoBlock = false;
    gSaveGameMinorVersion = kSaveGameMinorVersion;
}

const EEMod* EEModGetOwnerOfSaveWithNoBlock(unsigned long inMinorVersion)
{
    if (sLayoutModID.empty() || !sLayoutReadsFilesWithNoBlock || inMinorVersion <= kSaveGameMinorVersion ||
        inMinorVersion > gSaveGameMinorVersion)
        return NULL;
    return gModManager.FindActive(sLayoutModID);
}

long EEModSavedEpochCount(unsigned long inMinorVersion)
{
    if (sLayoutModID.empty() || inMinorVersion <= kSaveGameMinorVersion || inMinorVersion > gSaveGameMinorVersion)
        return kOriginalEpochCount;
    return (long)sLayoutEpochCount;
}

long EEModOwnEpochCount()
{
    return EEModSavedEpochCount(gSaveGameMinorVersion);
}

bool EEModTakesSaveLayout(unsigned long inMinorVersion, FSFile& inSave, std::string& outWhy)
{
    outWhy.clear();
    if (inMinorVersion <= kSaveGameMinorVersion)
        return true;
    std::vector<EEModSavedMod> theSaved;
    EEModReadSaveBlockHere(inSave, theSaved);
    if (theSaved.empty()) {
        if (sLayoutModID.empty())
            return inMinorVersion <= kEarlierSaveGameMinorVersion;
        return EEModGetOwnerOfSaveWithNoBlock(inMinorVersion) != NULL;
    }
    bool theIsListed = false;
    std::string theMissing, theAll;
    for (size_t i = 0; i < theSaved.size(); i++) {
        const EEMod* theMine = gModManager.FindActive(theSaved[i].mID);
        std::string theName = theSaved[i].mName + " " + theSaved[i].mVersion;
        theAll += (theAll.empty() ? "" : ", ") + theName;
        if (theMine == NULL || !theMine->mIsSimulation)
            theMissing += (theMissing.empty() ? "" : ", ") + theName;
        else if (!sLayoutModID.empty() && PlatStrICmp(sLayoutModID.c_str(), theSaved[i].mID.c_str()) == 0)
            theIsListed = true;
    }
    if (theIsListed && inMinorVersion <= gSaveGameMinorVersion)
        return true;
    if (!theMissing.empty())
        outWhy = "This game was saved with mods that are not on now, and cannot be loaded without them: " + theMissing +
                 ".";
    else
        outWhy = "This game was saved with a save layout that the mods on now do not read. Its mods: " + theAll + ".";
    return false;
}
