// EEAoCCampaigns: Art of Conquest's built-in campaigns' names and checksums for its mod's native module (new unit, not
// in the original game). Art of Conquest's build defines them in Empire Earth.cpp (its lines only, its init chains
// 0x53eef8.. and .data); the exe defines none of them (it names no mod), so the module defines them for its texts of
// the game's marked functions that read them (the campaign forms, EELoadNetworkSettings). The same definitions.
#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "lle/UWideString.h"

#include "ee/EmpireEarth.h"

UWideString gCampaignAOCRoman("AOCRoman");
UWideString gCampaignAOCPacific("AOCPacific");
UWideString gCampaignAOCAsian("AOCAsian");
long gAOCRomanChecksum = 1;
long gAOCPacificChecksum = 1;
long gAOCAsianChecksum = 1;
