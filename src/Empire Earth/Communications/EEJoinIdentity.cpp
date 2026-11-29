// EEJoinIdentity: the version text and join checksum the game presents to a host (new unit, not in the original
// game; ee/EEJoinIdentity.h).
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"

#include "ee/EmpireEarth.h"
#include "ee/EEModManager.h"
#include "ee/EEJoinIdentity.h"

// The game's own identities' checksums, the one presented first first (ee/EEJoinIdentity.h): Empire Earth's, a
// NeoEE install's, then EE_Setup.exe's, then GOG's and Steam's (Art of Conquest's are its mod's: mod.ini's
// JoinChecksums)
static const uint32_t kGameJoinChecksums[] = {336547494, 244944266, 244943774};

// The version text's low bits of the checksum (the original's: EEInitializeNetwork)
static const uint32_t kVersionChecksumBits = 0x1fff;

struct EEJoinIdentity {
    uint32_t mChecksum;
    std::string mVersion;   // the game's version from its "v" on, then the checksum's low bits
};

static std::vector<EEJoinIdentity> sIdentities;
static size_t sPresented = 0;   // the index of the identity presented

// inText without the spaces and tabs it begins and ends with
static std::string EEJoinTrimmed(const std::string& inText)
{
    const size_t theFirst = inText.find_first_not_of(" \t");
    if (theFirst == std::string::npos)
        return std::string();
    return inText.substr(theFirst, inText.find_last_not_of(" \t") - theFirst + 1);
}

// A mod's JoinChecksums ("237718113, 237717621") as numbers -> empty, the whole of it logged, when an item is not a
// checksum (the game's own identities are presented then)
static std::vector<uint32_t> EEJoinParseChecksums(const char* inList)
{
    std::vector<uint32_t> theChecksums;
    const std::string theList = inList;
    size_t theStart = 0;
    for (;;) {
        const size_t theEnd = theList.find(',', theStart);
        const size_t theLength = theEnd == std::string::npos ? std::string::npos : theEnd - theStart;
        const std::string theItem = EEJoinTrimmed(theList.substr(theStart, theLength));
        // (decimal digits, at most 32 bits)
        const bool theIsNumber = !theItem.empty() && theItem.size() <= 10 &&
                                 theItem.find_first_not_of("0123456789") == std::string::npos &&
                                 strtoull(theItem.c_str(), NULL, 10) <= 0xffffffffull;
        if (!theIsNumber) {
            gModManager.Log("JoinChecksums = %s: \"%s\" is not a checksum (a number up to 4294967295): the game's own "
                            "are presented", inList, theItem.c_str());
            return std::vector<uint32_t>();
        }
        theChecksums.push_back((uint32_t)strtoull(theItem.c_str(), NULL, 10));
        if (theEnd == std::string::npos)
            return theChecksums;
        theStart = theEnd + 1;
    }
}

// Presents the identity at inIndex: the game's gBinaryChecksum and gGameVersion become its
static void EEJoinPresent(size_t inIndex)
{
    sPresented = inIndex;
    gBinaryChecksum = sIdentities[inIndex].mChecksum;
    gGameVersion = sIdentities[inIndex].mVersion.c_str();
}

void EEJoinIdentityStart()
{
    std::vector<uint32_t> theChecksums;
    const char* theStated = gModManager.GetJoinChecksums();
    if (theStated != NULL)
        theChecksums = EEJoinParseChecksums(theStated);
    if (theChecksums.empty())
        theChecksums.assign(kGameJoinChecksums,
                            kGameJoinChecksums + sizeof(kGameJoinChecksums) / sizeof(*kGameJoinChecksums));
    // (the original's version text: the game's version from its "v" on, gGameVersion as the game or a mod states it)
    const UWideString theVersion(gGameVersion);
    const std::string theBase =
        (const char*)theVersion.GetIndexedSubstring(theVersion.Find("v", 0), theVersion.GetLength() - 1);
    sIdentities.clear();
    for (size_t i = 0; i < theChecksums.size(); i++) {
        char theSuffix[8];
        snprintf(theSuffix, sizeof(theSuffix), ".%04lu", (unsigned long)(theChecksums[i] & kVersionChecksumBits));
        EEJoinIdentity theIdentity;
        theIdentity.mChecksum = theChecksums[i];
        theIdentity.mVersion = theBase + theSuffix;
        sIdentities.push_back(theIdentity);
    }
    EEJoinPresent(0);
}

void EEJoinIdentityPresentFirst()
{
    EEJoinPresent(0);
}

bool EEJoinIdentityPresentNext()
{
    if (sPresented + 1 >= sIdentities.size())
        return false;
    EEJoinPresent(sPresented + 1);
    return true;
}

EEJoinMatch EEJoinIdentityMatch(const char* inVersion, unsigned long inChecksum)
{
    EEJoinMatch theMatch = kJoinOtherVersion;
    for (size_t i = 0; i < sIdentities.size(); i++) {
        if (sIdentities[i].mVersion != inVersion)
            continue;
        if (sIdentities[i].mChecksum == (uint32_t)inChecksum)
            return kJoinMatches;
        theMatch = kJoinOtherChecksum;
    }
    return theMatch;
}

std::string EEJoinIdentityVersions()
{
    std::string theVersions;
    for (size_t i = 0; i < sIdentities.size(); i++) {
        if (i > 0)
            theVersions += ", ";
        theVersions += sIdentities[i].mVersion;
    }
    return theVersions;
}
