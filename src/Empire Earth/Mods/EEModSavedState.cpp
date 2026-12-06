// EEModSavedState: a mod's own saved state (new unit, not in the original game; ee/EEModSavedState.h).
#include <stddef.h>

#include <string>
#include <vector>

#include "platform/PlatString.h"

#include "ee/EEModSaveBlock.h"
#include "ee/EEModSavedState.h"

// A mod's writer and reader of its saved state
struct EEModOwnState {
    std::string mModID;
    EEModWriteStateFunction mWrite;
    EEModReadStateFunction mRead;
};

// The running mods' writers and readers, in the order their modules registered them: the load order of the mods
static std::vector<EEModOwnState> sOwnStates;
// The mods of the save being loaded (EEModReadOwnStates), for EEModKeepSavedOwnStates
static std::vector<EEModSavedMod> sSavedMods;

// The registration of the mod inModID -> its index in sOwnStates, -1 when it has none
static long EEModFindOwnState(const std::string& inModID)
{
    for (size_t i = 0; i < sOwnStates.size(); i++) {
        if (PlatStrICmp(sOwnStates[i].mModID.c_str(), inModID.c_str()) == 0)
            return (long)i;
    }
    return -1;
}

bool EEModHasOwnStates()
{
    return !sOwnStates.empty();
}

bool EEModRegisterOwnState(const std::string& inModID, EEModWriteStateFunction inWrite, EEModReadStateFunction inRead,
                           std::string& outWhy)
{
    if (EEModFindOwnState(inModID) >= 0) {
        outWhy = "the mod registered its writer and its reader already";
        return false;
    }
    EEModOwnState theState = {inModID, inWrite, inRead};
    sOwnStates.push_back(theState);
    return true;
}

void EEModDropOwnState(const std::string& inModID)
{
    const long theIndex = EEModFindOwnState(inModID);
    if (theIndex >= 0)
        sOwnStates.erase(sOwnStates.begin() + theIndex);
}

void EEModWriteOwnState(const std::string& inModID, std::vector<unsigned char>& outState)
{
    outState.clear();
    const long theIndex = EEModFindOwnState(inModID);
    if (theIndex >= 0)
        sOwnStates[theIndex].mWrite(outState);
}

void EEModReadOwnStates(const std::vector<EEModSavedMod>& inMods)
{
    sSavedMods = inMods;
}

void EEModKeepSavedOwnStates(bool inLoaded)
{
    if (inLoaded) {
        for (size_t i = 0; i < sOwnStates.size(); i++) {
            // (the save's entry of the same mod, by its id)
            const std::vector<unsigned char>* theBytes = NULL;
            for (size_t k = 0; k < sSavedMods.size() && theBytes == NULL; k++) {
                if (PlatStrICmp(sSavedMods[k].mID.c_str(), sOwnStates[i].mModID.c_str()) == 0)
                    theBytes = &sSavedMods[k].mState;
            }
            if (theBytes != NULL && !theBytes->empty())
                sOwnStates[i].mRead(&(*theBytes)[0], (unsigned long)theBytes->size());
            else
                sOwnStates[i].mRead(NULL, 0);
        }
    }
    sSavedMods.clear();
}
