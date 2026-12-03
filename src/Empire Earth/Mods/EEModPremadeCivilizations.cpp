// EEModPremadeCivilizations: the premade civilizations the mods declare (new unit, not in the original game;
// ee/EEModCivilizations.h).
#include <windows.h>
#include <string.h>

#include <string>
#include <utility>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/FSFileSpec.h"

#include "ee/EECivilizationManager.h"
#include "ee/EETechTreeTechID.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModManager.h"

// A premade civilization a mod declared, and its upgrades once the categories loaded
struct EEModDeclaredCivilization {
    std::string mModID;
    EEModCivilizationDeclaration mDeclaration;
    bool mIsMade;                                           // its row's checksum made (EEModMakeDeclaredCivilizations)
    std::vector<unsigned short> mUpgrades;                  // the ones the running game has
};

static std::vector<EEModDeclaredCivilization> sDeclared;

void EEModDeclareCivilization(const std::string& inModID, const EEModCivilizationDeclaration& inDeclaration)
{
    EEModDeclaredCivilization theDeclared;
    theDeclared.mModID = inModID;
    theDeclared.mDeclaration = inDeclaration;
    theDeclared.mIsMade = false;
    sDeclared.push_back(theDeclared);
}

std::string EEModGetCivilizationDeclarer(const std::string& inFile)
{
    for (size_t i = 0; i < sDeclared.size(); i++) {
        if (PlatStrICmp(sDeclared[i].mDeclaration.mFile.c_str(), inFile.c_str()) == 0)
            return sDeclared[i].mModID;
    }
    return std::string();
}

// What the mod declared, or every mod's when inModID is NULL, dropped
static void EEModDropDeclaredOf(const std::string* inModID)
{
    size_t theKept = 0;
    for (size_t i = 0; i < sDeclared.size(); i++) {
        if (inModID == NULL || sDeclared[i].mModID == *inModID)
            continue;
        sDeclared[theKept++] = sDeclared[i];
    }
    sDeclared.resize(theKept);
}

void EEModDropCivilizationDeclarations(const std::string& inModID)
{
    EEModDropDeclaredOf(&inModID);
}

void EEModDropScriptCivilizationDeclarations()
{
    EEModDropDeclaredOf(NULL);
}

// The upgrades of a civilization file in the mod's folder (Data\Civilizations\<inFile>), read as EELoadCivilization
// reads one (EEModReadCivilizationFile), and its tags -> false when it cannot be read
static bool EEModReadDeclaredFile(const EEModDeclaredCivilization& inDeclared, std::vector<unsigned short>& outUpgrades,
                                  std::vector<std::string>& outTags)
{
    const EEMod* theMod = gModManager.FindActive(inDeclared.mModID);
    if (theMod == NULL)
        return false;
    std::string thePath = theMod->mDirectory + "Data\\Civilizations\\" + inDeclared.mDeclaration.mCivilizationFile;
    FSFileSpec theFile(UString(thePath.c_str()));
    if (theFile.Open(kFileAccessRead) != kErrorOK)
        return false;
    UWideString theName;
    const bool theIsRead = EEModReadCivilizationFile(theFile, theName, outUpgrades, outTags) == kErrorOK;
    theFile.Close();
    return theIsRead;
}

void EEModMakeDeclaredCivilizations(std::vector<EECivilizationEntry>& ioCivilizations)
{
    EEModLogCivilizationCategories();
    for (size_t i = 0; i < sDeclared.size(); i++) {
        EEModDeclaredCivilization& theDeclared = sDeclared[i];
        const EEModCivilizationDeclaration& theDeclaration = theDeclared.mDeclaration;
        const EEMod* theMod = gModManager.FindActive(theDeclared.mModID);
        const char* theFolder = theMod != NULL ? theMod->mFolder.c_str() : theDeclared.mModID.c_str();
        theDeclared.mUpgrades.clear();
        if (theDeclaration.mCivilizationFile.empty()) {
            for (size_t k = 0; k < theDeclaration.mUpgrades.size(); k++) {
                unsigned short theUpgrade;
                if (EEModFindUpgrade(theDeclaration.mUpgrades[k].first, theDeclaration.mUpgrades[k].second, theUpgrade))
                    theDeclared.mUpgrades.push_back(theUpgrade);
                else
                    gModManager.Log("%s: its civilization %s: the upgrade %s of the category \"%s\" left out: no running "
                                    "mod has it", theFolder, theDeclaration.mFile.c_str(),
                                    theDeclaration.mUpgrades[k].second.c_str(),
                                    theDeclaration.mUpgrades[k].first.c_str());
            }
        } else {
            std::vector<std::string> theTags;
            if (!EEModReadDeclaredFile(theDeclared, theDeclared.mUpgrades, theTags))
                gModManager.Log("%s: its civilization %s: its file Data\\Civilizations\\%s cannot be read: it has no "
                                "upgrades", theFolder, theDeclaration.mFile.c_str(),
                                theDeclaration.mCivilizationFile.c_str());
            for (size_t k = 0; k < theTags.size(); k++)
                EEModAddPremadeTag(theDeclared.mModID, theDeclaration.mFile, theTags[k]);
        }
        // (the premade's checksum as the game counts a civilization's: MatchesPremadeCivilization)
        UWideString theName(theDeclaration.mFile.c_str());
        long theChecksum = (long)theDeclared.mUpgrades.size();
        for (int k = 0; k < theName.GetLength(); k++)
            theChecksum += theName[k];
        for (size_t k = 0; k < theDeclared.mUpgrades.size(); k++)
            theChecksum += theDeclared.mUpgrades[k];
        for (size_t k = 0; k < ioCivilizations.size(); k++) {
            if (PlatStrICmp(ioCivilizations[k].mFileName, theDeclaration.mFile.c_str()) == 0)
                ioCivilizations[k].mChecksum = theChecksum;
        }
        theDeclared.mIsMade = true;
    }
}

bool EEModLoadDeclaredCivilization(const UString& inName, UWideString& outName,
                                   std::vector<unsigned short>& outUpgrades)
{
    for (size_t i = 0; i < sDeclared.size(); i++) {
        const EEModDeclaredCivilization& theDeclared = sDeclared[i];
        if (!theDeclared.mIsMade || !inName.EqualsIgnoreCase(theDeclared.mDeclaration.mFile.c_str()))
            continue;
        outName = UWideString(theDeclared.mDeclaration.mFile.c_str());
        outUpgrades = theDeclared.mUpgrades;
        return true;
    }
    return false;
}

void EEModAddComputerCivilizations(long inEpoch, std::vector<UString>& ioNames)
{
    for (size_t i = 0; i < sDeclared.size(); i++) {
        const EEModCivilizationDeclaration& theDeclaration = sDeclared[i].mDeclaration;
        if (sDeclared[i].mIsMade && theDeclaration.mComputersFrom >= 0 &&
            inEpoch >= EEEpochFrom(theDeclaration.mComputersFrom) && inEpoch <= EEEpochFrom(theDeclaration.mComputersTo))
            ioNames.push_back(UString(theDeclaration.mFile.c_str()));
    }
}
