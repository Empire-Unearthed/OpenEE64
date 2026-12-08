// EEModJoin: the mods of a game with other players (new unit, not in the original game; ee/EEModJoin.h).
#include <windows.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <set>
#include <mutex>

#include "lle/LowLevelEngine.h"
#include "lle/NEMessage.h"

#include "ee/EEMessage.h"
#include "ee/EEClassRegistry.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModManager.h"
#include "ee/EEModJoin.h"
#include "ee/EEModSync.h"
#include "ee/EEModJoinWire.h"
#include "ee/EEModJoinTransfer.h"
#include "ee/EEModCommands.h"
#include "ee/EEJoinIdentity.h"
#include "ee/wonapi/WONBuffer.h"

#include "EEModDatabase.h"

// The longest list of mods a refused join's answer carries (the lobby's message box shows it whole)
static const size_t kLongestRefusalList = 1000;

// (the running mods are fixed once EEModManager::Startup has run; a mod left out later is no longer among them)
bool EEModRunsSimulation()
{
    for (unsigned long i = 0; i < gModManager.GetActiveCount(); i++) {
        if (gModManager.GetActive(i).mIsSimulation)
            return true;
    }
    return false;
}

static NEMessage* EEModBuildModCommandMessage(unsigned char* inMemory)
{
    // (as the tags message: the original's kind again once every simulation mod is left out)
    if (!EEModRunsSimulation())
        return EEMessage::BuildEEMessage(inMemory);
    return EEModBuildCommandMessage(inMemory);
}

static NEMessage* EEModBuildTagsMessage(unsigned char* inMemory)
{
    // (every simulation mod left out since the kind was registered, EEModManager::LeaveOut: the kind is the
    // original's again, which its factory does not know)
    if (!EEModRunsSimulation())
        return EEMessage::BuildEEMessage(inMemory);
    return EEModBuildCivilizationTagsMessage(inMemory);
}

void EERegisterMessageClasses()
{
    // (only when a simulation mod runs this start: with none the kind is the original's, which the game's factory
    // alone makes, and a retail player's game may be in this one. The running mods were fixed before this by
    // EEModDatabase::Start, which runs EEModManager::Startup ahead of the registrations; and the engine's datagram
    // hooks stay unset)
    if (EEModRunsSimulation()) {
        gMessageClasses.RegisterOwn(kMessageCivilizationTags, EEModBuildTagsMessage);
        EEModInstallJoinTransfer();   // (the join package's datagrams, ee/EEModJoinTransfer.h)
        gMessageClasses.RegisterOwn(kMessageModCommand, EEModBuildModCommandMessage);
    }
}

void EEModEndHostSettings()
{
    gModManager.EndHostSettings();
    EEModEndSyncedFiles();  // (and the last game's synced files and join package, ee/EEModSync.h)
}

// ---- a join request

static std::mutex sOurPlayersLock;          // (the lobby's thread writes the names, the game's connection reads them)
static std::set<std::string> sOurPlayers;   // the names of the players whose last join request was one of ours

void EEModWriteJoinRequest(WONAPI::WriteBuffer& outBuffer)
{
    outBuffer.AppendLong((int32_t)kOurJoinMarker);
    outBuffer.AppendLong((int32_t)gModManager.GetModsChecksum());
    EEModWriteSyncedDigests(outBuffer);
}

short EEModReadJoinRequest(WONAPI::ReadBuffer& inBuffer, const char* inName)
{
    // (a retail player's request ends with the original's fields)
    const bool theIsOurs = inBuffer.Available() >= 8 && (uint32_t)inBuffer.ReadLong() == kOurJoinMarker;
    {
        std::lock_guard<std::mutex> theLock(sOurPlayersLock);
        if (theIsOurs)
            sOurPlayers.insert(inName);
        else
            sOurPlayers.erase(inName);
    }
    if (theIsOurs && (uint32_t)inBuffer.ReadLong() != (uint32_t)gModManager.GetModsChecksum())
        return 10002;   // (the original's refusal for other files: EEModJoinRefusalText says the mods differ)
    if (theIsOurs)
        EEModReadSyncedDigests(inBuffer, inName);
    return 0;
}

bool EEModIsOurPlayer(const char* inName)
{
    std::lock_guard<std::mutex> theLock(sOurPlayersLock);
    return sOurPlayers.count(inName) != 0;
}

// ---- a refused join

static bool sIsRefusingHostOurs;        // the host of the last refused join is one of ours (it sent more than a status)
static std::string sRefusingHostMods;   // the simulation mods it named (none: empty)
static unsigned long sRefusingHostSum;  // their checksum (EEModManager::GetModsChecksum: 0 when it runs none)

// The running simulation mods, by name and version, in load order ("A 1.0, B 2.1"; empty when none runs)
static std::string EEModSimulationList()
{
    std::string theList;
    for (unsigned long i = 0; i < gModManager.GetActiveCount(); i++) {
        const EEMod& theMod = gModManager.GetActive(i);
        if (!theMod.mIsSimulation)
            continue;
        if (!theList.empty())
            theList += ", ";
        theList += theMod.mVersion.empty() ? theMod.mName : theMod.mName + " " + theMod.mVersion;
    }
    return theList.size() <= kLongestRefusalList ? theList : theList.substr(0, kLongestRefusalList) + "...";
}

void EEModWriteJoinRefusal(WONAPI::WriteBuffer& outBuffer, short inStatus)
{
    // (10001 a wrong version, 10002 other files: EELobbyGame::HandleJoinGameRequestHook's refusals that name the mods)
    if (inStatus != 10001 && inStatus != 10002)
        return;
    // (its simulation mods by name, then their checksum, so that the refused player can tell whether the mods or the
    // game itself differ)
    outBuffer.AppendString(EEModSimulationList(), 2);
    outBuffer.AppendLong((int32_t)gModManager.GetModsChecksum());
}

void EEModReadJoinRefusal(WONAPI::ReadBuffer& inBuffer)
{
    sRefusingHostMods.clear();
    sRefusingHostSum = 0;
    // (a retail host sends nothing after the status; ours its mods' list and checksum, each in full)
    sIsRefusingHostOurs = inBuffer.Available() > 0;
    if (inBuffer.Available() < 2)
        return;
    // (ReadString's form, its length checked against what is left first: a read past the end would throw)
    unsigned long theLength = (unsigned short)inBuffer.ReadShort();
    if ((unsigned long)inBuffer.Available() < theLength)
        return;
    inBuffer.ReadRawString(sRefusingHostMods, theLength);
    if (sRefusingHostMods.size() > kLongestRefusalList + 3)
        sRefusingHostMods.resize(kLongestRefusalList + 3);
    if (inBuffer.Available() >= 4)
        sRefusingHostSum = (uint32_t)inBuffer.ReadLong();
}

bool EEModJoinRefusedByRetailHost()
{
    return !sIsRefusingHostOurs;
}

// inText with its first %s replaced by inList (a text of the game's Strings file, never a format of printf's)
static std::string EEModFilledText(const std::string& inText, const std::string& inList)
{
    std::string theText = inText;
    const size_t thePlace = theText.find("%s");
    if (thePlace != std::string::npos)
        theText.replace(thePlace, 2, inList);
    return theText;
}

std::wstring EEModLobbyCommunity(const wchar_t* inGameOwn)
{
    const char* theStated = gModManager.GetCommunity();
    if (theStated == NULL)
        return std::wstring(inGameOwn);
    std::wstring theCommunity;
    for (const char* c = theStated; *c != 0; c++)
        theCommunity += (wchar_t)(unsigned char)*c;   // (a community's name is ASCII)
    return theCommunity;
}

std::string EEModJoinRefusalText()
{
    // (a retail host refused every identity the game presents: ee/EEJoinIdentity.h. It says nothing of mods)
    if (!sIsRefusingHostOurs)
        return "\n\n" + EEModFilledText(EEModGameString("mod_join_retail_host"), EEJoinIdentityVersions());
    std::string theMine = EEModSimulationList();
    // (its mods' checksum says whether they are what differs)
    if (sRefusingHostSum == gModManager.GetModsChecksum()) {
        // (the same mods, files and Startup settings: the game itself is what the host refused, its data or version)
        if (theMine.empty())
            return std::string();
        return "\n\n" + EEModFilledText(EEModGameString("mod_join_mods_match"), theMine);
    }
    if (sRefusingHostMods.empty() && theMine.empty())
        return std::string();
    // (the texts are the game's own, by key, in its Strings files: EEModGameString)
    std::string theText = "\n\n";
    if (sRefusingHostMods.empty())
        theText += EEModGameString("mod_join_host_runs_none");
    else
        theText += EEModFilledText(EEModGameString("mod_join_host_runs"), sRefusingHostMods);
    theText += "\n";
    if (theMine.empty())
        theText += EEModGameString("mod_join_you_run_none");
    else
        theText += EEModFilledText(EEModGameString("mod_join_you_run"), theMine);
    theText += "\n";
    if (theMine == sRefusingHostMods)
        theText += EEModGameString("mod_join_same_mods_differ");
    else
        theText += EEModGameString("mod_join_needs_same_mods");
    return theText;
}
