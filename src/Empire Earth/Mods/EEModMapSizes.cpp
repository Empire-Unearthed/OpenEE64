// EEModMapSizes: the map sizes the mods add after the game's six (new unit, not in the original game;
// ee/EEModMapSizes.h).
#include <windows.h>

#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/UResourceFile.h"

#include "platform/PlatString.h"

#include "ee/EmpireEarth.h"
#include "ee/EEModManager.h"
#include "ee/EEModMapSizes.h"

#include "EEModDatabase.h"

// A size a mod added
struct EEModMapSize {
    std::string mModID;
    std::string mName;
    std::string mText;                      // its shown name's string key
    long mWidth;
    long mHeight;
    bool mIsScript;                         // a script's (ee.map_size), else its native module's
};

// The mods' sizes in load order: the size 6 first
static std::vector<EEModMapSize> sMapSizes;

bool EEModAddMapSize(const EEMod& inMod, const std::string& inName, const std::string& inText, long inWidth,
                     long inHeight, bool inIsScript, std::string& outWhy)
{
    if (!inMod.mIsSimulation) {
        outWhy = "a cosmetic mod adds no map size: the map's sides are the simulation's (Kind = simulation in its "
                 "mod.ini for a mod that does)";
        return false;
    }
    if (inWidth < kModMapSideLeast || inWidth > kModMapSideMost || inHeight < kModMapSideLeast
        || inHeight > kModMapSideMost) {
        outWhy = "its sides are 42 to 500 tiles";
        return false;
    }
    for (size_t i = 0; i < sMapSizes.size(); i++) {
        if (PlatStrICmp(sMapSizes[i].mModID.c_str(), inMod.mID.c_str()) == 0 && sMapSizes[i].mName == inName) {
            outWhy = "the mod has a size of that name";
            return false;
        }
    }
    EEModMapSize theSize;
    theSize.mModID = inMod.mID;
    theSize.mName = inName;
    theSize.mText = inText;
    theSize.mWidth = inWidth;
    theSize.mHeight = inHeight;
    theSize.mIsScript = inIsScript;
    // (after every size of a mod before it or of its own: the load order, then the order the mod added them in. A
    // native module adds its sizes before any script runs)
    const unsigned long thePlace = EEModLoadPlace(inMod.mID);
    size_t theAt = 0;
    while (theAt < sMapSizes.size() && EEModLoadPlace(sMapSizes[theAt].mModID) <= thePlace)
        theAt++;
    sMapSizes.insert(sMapSizes.begin() + theAt, theSize);
    return true;
}

unsigned long EEModGetMapSizeCount()
{
    return (unsigned long)sMapSizes.size();
}

bool EEModGetMapSizeDimensions(long inSize, long& outWidth, long& outHeight)
{
    if (inSize < kGameMapSizeCount || inSize - kGameMapSizeCount >= (long)sMapSizes.size())
        return false;
    outWidth = sMapSizes[inSize - kGameMapSizeCount].mWidth;
    outHeight = sMapSizes[inSize - kGameMapSizeCount].mHeight;
    return true;
}

bool EEModGetMapSizeName(long inSize, UWideString& outName)
{
    if (inSize < kGameMapSizeCount || inSize - kGameMapSizeCount >= (long)sMapSizes.size())
        return false;
    const EEModMapSize& theSize = sMapSizes[inSize - kGameMapSizeCount];
    const long theID = theSize.mText.empty() ? -1 : EEModFindString(theSize.mText);
    if (theID < 0 || gResource->GetString(theID, outName) != kErrorOK || (const char*)outName == NULL)
        outName = UWideString(EEModGameText(theSize.mName).c_str());
    return true;
}

// Every size of inModID (every mod's when it is NULL) dropped, a script's only when inScriptsOnly
static void EEModDropSizes(const std::string* inModID, bool inScriptsOnly)
{
    for (size_t i = sMapSizes.size(); i-- > 0;) {
        if ((inModID == NULL || PlatStrICmp(sMapSizes[i].mModID.c_str(), inModID->c_str()) == 0) &&
            (!inScriptsOnly || sMapSizes[i].mIsScript))
            sMapSizes.erase(sMapSizes.begin() + i);
    }
}

void EEModDropMapSizes(const std::string& inModID)
{
    EEModDropSizes(&inModID, false);
}

void EEModDropScriptMapSizes()
{
    EEModDropSizes(NULL, true);
}
