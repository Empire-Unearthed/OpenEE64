// EEModSaveBlock: the mods of a saved game (new unit, not in the original game; ee/EEModSaveBlock.h).
#include <windows.h>
#include <string.h>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "platform/PlatString.h"
#include "lle/FSFileSpec.h"

#include "ee/EEModCivilizations.h"
#include "ee/EEModManager.h"
#include "ee/EEModProperties.h"
#include "ee/EEModSaveBlock.h"
#include "ee/EEModSaveLayout.h"
#include "ee/EEModSavedState.h"
#include "ee/EESaveGameFiles.h"

#include "EEModBlockData.h"

static const unsigned char kMark[8] = {'E', 'E', 'M', 'O', 'D', 'S', 0, 0};
static const uint32_t kFormat = 1;
static const uint32_t kLongestBlock = 0x4000000;   // (a block claiming more is not one)
// The kinds of the sections that follow the mods (ee/EEModSaveBlock.h)
static const uint32_t kSectionProperties = 1;   // the saved property store's values
static const uint32_t kSectionCivilizations = 2;   // the players' civilizations as the mods have them

long EEModWriteSaveBlock(FSFile& inFile)
{
    std::vector<unsigned char> theBody;
    uint32_t theCount = 0;
    for (unsigned long i = 0; i < gModManager.GetActiveCount(); i++) {
        const EEMod& theMod = gModManager.GetActive(i);
        if (!theMod.mIsSimulation)
            continue;
        theCount++;
        EEModPutText(theBody, theMod.mID);
        EEModPutText(theBody, theMod.mName);
        EEModPutText(theBody, theMod.mVersion);
        // (the mod's own saved state, as its module's writer gives it: ee/EEModSavedState.h. A block longer than
        // kLongestBlock is not read: a state that would take this one there is left out. The 8 is the state's
        // length and the mods' count, both of which the block's length counts)
        std::vector<unsigned char> theState;
        EEModWriteOwnState(theMod.mID, theState);
        if (theBody.size() + theState.size() + 8 > kLongestBlock) {
            gModManager.Log("%s: its saved state of %lu bytes would take the saved game's mods block past %lu bytes: "
                            "not saved", theMod.mFolder.c_str(), (unsigned long)theState.size(),
                            (unsigned long)kLongestBlock);
            theState.clear();
        }
        EEModPut32(theBody, (uint32_t)theState.size());
        theBody.insert(theBody.end(), theState.begin(), theState.end());
    }
    if (theCount == 0)
        return kErrorOK;
    // (a field is a running simulation mod's: a cosmetic mod declares none)
    if (EEModHasProperties()) {
        EEModPut32(theBody, kSectionProperties);
        EEModWriteProperties(theBody);
    }
    if (EEModHasCivilizationState()) {
        EEModPut32(theBody, kSectionCivilizations);
        EEModWriteCivilizations(theBody);
    }
    std::vector<unsigned char> theBlock(kMark, kMark + sizeof(kMark));
    EEModPut32(theBlock, kFormat);
    EEModPut32(theBlock, (uint32_t)theBody.size() + 4);
    EEModPut32(theBlock, theCount);
    theBlock.insert(theBlock.end(), theBody.begin(), theBody.end());
    unsigned long theWritten = 0;
    return inFile.Write(&theBlock[0], (unsigned long)theBlock.size(), theWritten);
}

// The block's body where the file stands -> empty when no block is there
static void EEModReadBody(FSFile& inFile, std::vector<unsigned char>& outBody)
{
    outBody.clear();
    unsigned char theHead[sizeof(kMark) + 8];
    unsigned long theRead = 0;
    if (inFile.Read(theHead, sizeof(theHead), theRead) != kErrorOK || theRead != sizeof(theHead) ||
        memcmp(theHead, kMark, sizeof(kMark)) != 0)
        return;
    uint32_t theFormat, theLength;
    memcpy(&theFormat, theHead + sizeof(kMark), 4);
    memcpy(&theLength, theHead + sizeof(kMark) + 4, 4);
    if (theFormat == kFormat && theLength >= 4 && theLength <= kLongestBlock) {
        outBody.resize(theLength);
        if (inFile.Read(&outBody[0], theLength, theRead) != kErrorOK || theRead != theLength)
            outBody.clear();
    }
}

// The mods a block's body names, and its sections of the saved property store and of the civilizations (each empty
// when it has none)
static void EEModReadMods(const std::vector<unsigned char>& inBody, std::vector<EEModSavedMod>& outMods,
                          std::vector<unsigned char>& outProperties, std::vector<unsigned char>& outCivilizations)
{
    outMods.clear();
    outProperties.clear();
    outCivilizations.clear();
    if (inBody.empty())
        return;
    EEModBlockReader theReader(inBody);
    uint32_t theCount = theReader.Read32();
    for (uint32_t i = 0; i < theCount && theReader.mIsOK; i++) {
        EEModSavedMod theMod;
        theMod.mID = theReader.ReadText();
        theMod.mName = theReader.ReadText();
        theMod.mVersion = theReader.ReadText();
        theReader.ReadBytes(theMod.mState);
        if (theReader.mIsOK)
            outMods.push_back(theMod);
    }
    // (the sections after the mods, each a kind and its bytes; a kind this game does not know is passed over. A block
    // made before the store ends after its mods)
    while (theReader.mIsOK && theReader.mAt < inBody.size()) {
        uint32_t theKind = theReader.Read32();
        std::vector<unsigned char> theSection;
        theReader.ReadBytes(theSection);
        if (theReader.mIsOK && theKind == kSectionProperties)
            outProperties.swap(theSection);
        else if (theReader.mIsOK && theKind == kSectionCivilizations)
            outCivilizations.swap(theSection);
    }
    if (!theReader.mIsOK) {
        outProperties.clear();
        outCivilizations.clear();
    }
}

void EEModReadSaveBlock(FSFileSpec& inFile, std::vector<EEModSavedMod>& outMods)
{
    outMods.clear();
    uint32_t theSaveLength = 0;
    std::vector<unsigned char> theBody;
    if (inFile.SetPosition(0, kFileOriginBegin, false) == kErrorOK && inFile.Read(theSaveLength) == kErrorOK &&
        inFile.SetPosition((long)theSaveLength, kFileOriginCurrent, false) == kErrorOK)
        EEModReadBody(inFile, theBody);
    inFile.SetPosition(0, kFileOriginBegin, false);
    std::vector<unsigned char> theProperties;
    std::vector<unsigned char> theCivilizations;
    EEModReadMods(theBody, outMods, theProperties, theCivilizations);
}

bool EEModHasSavedState()
{
    return EEModHasProperties() || EEModKeepsCivilizations() || EEModHasOwnStates();
}

void EEModReadSavedState(FSFile& inFile)
{
    std::vector<unsigned char> theBody;
    EEModReadBody(inFile, theBody);
    std::vector<EEModSavedMod> theMods;
    std::vector<unsigned char> theProperties;
    std::vector<unsigned char> theCivilizations;
    EEModReadMods(theBody, theMods, theProperties, theCivilizations);
    if (EEModHasProperties())
        EEModReadProperties(theProperties);
    if (EEModKeepsCivilizations())
        EEModReadCivilizations(theCivilizations);
    if (EEModHasOwnStates())
        EEModReadOwnStates(theMods);
}

void EEModKeepSavedState(bool inLoaded)
{
    if (EEModHasProperties())
        EEModKeepSavedProperties(inLoaded);
    if (EEModKeepsCivilizations())
        EEModKeepSavedCivilizations(inLoaded);
    else if (inLoaded)
        EEModPublishAllTextureLooks();   // (a cosmetic mod's texture looks: drawing only)
    // (last: a module's reader finds the store's values the save's)
    if (EEModHasOwnStates())
        EEModKeepSavedOwnStates(inLoaded);
}

void EEModReadSaveBlockHere(FSFile& inFile, std::vector<EEModSavedMod>& outMods)
{
    std::vector<unsigned char> theBody;
    EEModReadBody(inFile, theBody);
    std::vector<unsigned char> theProperties;
    std::vector<unsigned char> theCivilizations;
    EEModReadMods(theBody, outMods, theProperties, theCivilizations);
}

static void EEModListAdd(std::string& ioList, const std::string& inItem)
{
    if (!ioList.empty())
        ioList += ", ";
    ioList += inItem;
}

std::string EEModSaveWarning(FSFileSpec& inFile)
{
    std::vector<EEModSavedMod> theSaved;
    EEModReadSaveBlock(inFile, theSaved);
    // (a save with no block that the standing save layout's owner reads as its own, ee/EEModSaveLayout.h: saved
    // with that mod as it is here, as far as the file can say)
    if (theSaved.empty()) {
        const EEMod* theOwner = EEModGetOwnerOfSaveWithNoBlock(EEGetSaveGameMinorVersion(inFile));
        if (theOwner != NULL) {
            EEModSavedMod theMod;
            theMod.mID = theOwner->mID;
            theMod.mName = theOwner->mName;
            theMod.mVersion = theOwner->mVersion;
            theSaved.push_back(theMod);
        }
    }
    std::string theMissing, theChanged, theAdded;
    size_t theSame = 0;
    for (size_t i = 0; i < theSaved.size(); i++) {
        const EEMod* theMine = gModManager.FindActive(theSaved[i].mID);
        if (theMine == NULL || !theMine->mIsSimulation)
            EEModListAdd(theMissing, theSaved[i].mName + " " + theSaved[i].mVersion);
        else if (theMine->mVersion != theSaved[i].mVersion)
            EEModListAdd(theChanged, theMine->mName + " (the save: " + theSaved[i].mVersion + ", here: " + theMine->mVersion + ")");
        else
            theSame++;
    }
    size_t theRunning = 0;
    bool theSameOrder = theSame == theSaved.size();
    for (unsigned long i = 0; i < gModManager.GetActiveCount(); i++) {
        const EEMod& theMod = gModManager.GetActive(i);
        if (!theMod.mIsSimulation)
            continue;
        bool theFound = false;
        for (size_t k = 0; k < theSaved.size(); k++)
            theFound = theFound || PlatStrICmp(theSaved[k].mID.c_str(), theMod.mID.c_str()) == 0;
        if (!theFound)
            EEModListAdd(theAdded, theMod.mName + " " + theMod.mVersion);
        else if (theSameOrder && (theRunning >= theSaved.size() ||
                                  PlatStrICmp(theSaved[theRunning].mID.c_str(), theMod.mID.c_str()) != 0))
            theSameOrder = false;
        theRunning++;
    }
    if (theMissing.empty() && theChanged.empty() && theAdded.empty() && theSameOrder)
        return std::string();
    std::string theText = "This game was saved with other mods than the ones that are on now, so it may not play as it did, "
                          "or may not load at all.";
    if (!theMissing.empty())
        theText += "\n\nIn the save, not on now: " + theMissing + ".";
    if (!theChanged.empty())
        theText += "\n\nNot the same as in the save: " + theChanged + ".";
    if (!theAdded.empty())
        theText += "\n\nOn now, not in the save: " + theAdded + ".";
    if (theMissing.empty() && theChanged.empty() && theAdded.empty())
        theText += "\n\nThe same mods, in another load order.";
    theText += "\n\nLoad it anyway?";
    return theText;
}
