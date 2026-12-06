// EEModJoin: the mods of a game with other players (new unit, not in the original game; ee/EEModJoin.h).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <set>
#include <mutex>

#include "lle/LowLevelEngine.h"
#include "lle/NEMessage.h"
#include "lle/NEMessageID.h"
#include "lle/NESynchronousCommunications.h"
#include "lle/NESynchronousClient.h"

#include "ee/EECommunications.h"
#include "ee/EEClient.h"
#include "ee/EEMessage.h"
#include "ee/EEClassRegistry.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModManager.h"
#include "ee/EEModJoin.h"
#include "ee/EEModSync.h"
#include "ee/EEJoinIdentity.h"
#include "ee/wonapi/WONBuffer.h"
#include "platform/PlatString.h"

#include "EEModDatabase.h"

// The longest list of mods a refused join's answer carries (the lobby's message box shows it whole)
static const size_t kLongestRefusalList = 1000;

// The longest settings message (EEMModSettings::ExportSize). The host puts its inputs into one communications tick a
// datagram of 0x240 bytes carries, and takes an input into a tick only while its size, the tick's and 0x1c stay under
// 0x240 (NESynchronousServer::SendCommunicationsTick; an empty tick is 13 bytes, NEMCommunicationsTick::ExportSize):
// an input of 535 bytes or more would never leave the host's queue, and every input after it would wait behind it.
// 0x200 is under that, and is the host's own receive buffer (NESynchronousServer::ProcessPendingPlayerInputs), so
// reading a received one stops within it. A received one is read against 0x200 from its own start, not against the
// bytes received: the engine gives a message's maker its bytes alone (NEMessage::ConvertMemoryToMessage), and a tick
// learns each input's size from the message it made (NEMPlayerInput::ImportMessage, ExportSize). So one placed
// late in a tick's datagram can read past the datagram, as the original's messages with a string can; only the host
// sends one, and a player takes one from the host alone.
static const unsigned long kLongestSettingsMessage = 0x200;
// The longest value a joining player puts together from pieces (a host's message claiming more is cut off there): far
// more than any config.ini setting holds
static const size_t kLongestSettingValue = 0x10000;

// One entry of a settings message: a setting of the host's, whole or a piece of its value. A value longer than the
// room a message has left goes as pieces in a row, over as many messages as it takes, each but the last marked
// mContinues; the joining player joins them up (EEModTakeSettingPieces). So any value can be sent.
struct EEModSettingPiece {
    EEModManager::HostSetting mSetting;     // its mValue: the piece of the value this entry carries
    bool mContinues;                        // the value goes on in the next entry
};

// The host's settings for a joining player (kMessageModSettings): the selection id every game message carries, then
// how many entries, then each as its mod's id, its key and its piece of the value, in the strings' wire form
// (UWideString), and a byte: 1 when the value goes on in the next entry. The host sends as many as its settings
// take (EEModSendHostSettings).
class EEMModSettings : public EEMessage {
public:
    EEMModSettings(unsigned char* inData) { this->ImportMessage(inData); }
    EEMModSettings() : EEMessage(kMessageModSettings, false), mIsWhole(true) { this->mFastSelectionID = 0; }
    virtual void ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize);
    virtual unsigned long ExportSize();
    virtual void ImportMessage(unsigned char* inPayloadPointer);
    virtual bool IsResponse(NEMessage* inMessage) { return false; }
    virtual void Execute();
    virtual char* GetMessageLabel() const { return const_cast<char*>("Mod Settings"); }

    static const unsigned long kEmptyStringSize = 6;   // an empty string's wire form: a 4-byte length and a 2-byte end
    static const unsigned long kContinuesSize = 1;     // an entry's byte that says its value goes on
    // The fewest bytes one entry takes: three empty strings and its byte
    static const unsigned long kShortestPiece = 3 * kEmptyStringSize + kContinuesSize;
    // A message with no entry: the header, the selection id and the count
    static const unsigned long kEmptySize = 4 + sizeof(mFastSelectionID) + sizeof(uint32_t);
    // A mod's Id and a setting's key are at most EEModManager::kLongestName characters, so an entry of the longest of
    // both, alone in a message, still carries this much of its value: every value can be sent
    static const unsigned long kLeastValueRoom = 64;
    static_assert(kEmptySize + 2 * (EEModManager::kLongestName + kEmptyStringSize) + kEmptyStringSize + kLeastValueRoom +
                          kContinuesSize <= kLongestSettingsMessage,
                  "a settings message has room for an entry of the longest Id and key, and some of its value");

    // What an entry of this setting, with inValueBytes of its value, adds to the message's size
    static unsigned long GetPieceSize(const EEModManager::HostSetting& inSetting, size_t inValueBytes)
    {
        return UWideString(inSetting.mModID.c_str()).GetExportSize() + UWideString(inSetting.mKey.c_str()).GetExportSize() +
               kEmptyStringSize + (unsigned long)inValueBytes + kContinuesSize;
    }
    // How many bytes of inSetting's value one more entry in this message can carry: below 0 when not even an entry
    // with none fits
    long GetRoomForValue(const EEModManager::HostSetting& inSetting)
    {
        return (long)kLongestSettingsMessage - (long)this->ExportSize() - (long)GetPieceSize(inSetting, 0);
    }

    std::vector<EEModSettingPiece> mPieces;
    bool mIsWhole;                          // false: a received one read past its count or kLongestSettingsMessage
};

unsigned long EEMModSettings::ExportSize()
{
    unsigned long theSize = EEMModSettings::kEmptySize;
    for (size_t i = 0; i < this->mPieces.size(); i++)
        theSize += EEMModSettings::GetPieceSize(this->mPieces[i].mSetting, this->mPieces[i].mSetting.mValue.size());
    return theSize;
}

void EEMModSettings::ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize)
{
    unsigned long theMessageSize = this->ExportSize();
    *outPayloadPointer = new unsigned char[theMessageSize];
    if (*outPayloadPointer == NULL)
        return;
    unsigned long theLocation = this->ExportHeader(*outPayloadPointer);
    memcpy(*outPayloadPointer + theLocation, &this->mFastSelectionID, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
    uint32_t theCount = (uint32_t)this->mPieces.size();
    memcpy(*outPayloadPointer + theLocation, &theCount, sizeof(theCount));
    theLocation += sizeof(theCount);
    for (size_t i = 0; i < this->mPieces.size(); i++) {
        const EEModManager::HostSetting& theSetting = this->mPieces[i].mSetting;
        const char* theTexts[3] = {theSetting.mModID.c_str(), theSetting.mKey.c_str(), theSetting.mValue.c_str()};
        for (int k = 0; k < 3; k++) {
            UWideString theText(theTexts[k]);
            theText.Export(*outPayloadPointer + theLocation);
            theLocation += theText.GetExportSize();
        }
        unsigned char theContinues = this->mPieces[i].mContinues ? 1 : 0;
        memcpy(*outPayloadPointer + theLocation, &theContinues, sizeof(theContinues));
        theLocation += sizeof(theContinues);
    }
    ESVERIFY(theLocation == theMessageSize);
    outMessageSize = theMessageSize;
}

// Whether the received string at inLocation (UWideString's wire form) lies within kLongestSettingsMessage, its
// 2-byte end included
static bool EEModStringFits(const unsigned char* inData, unsigned long inLocation)
{
    if (inLocation + 4 > kLongestSettingsMessage)
        return false;
    uint32_t theSize;   // the bytes after the length, the end's 2 included
    memcpy(&theSize, inData + inLocation, 4);
    return theSize >= 2 && theSize <= kLongestSettingsMessage - inLocation - 4 &&
           inData[inLocation + 4 + theSize - 2] == 0;
}

// (the received bytes are not trusted: no count of more entries than kLongestSettingsMessage holds, and no string or
// byte read unless it lies within it; anything else leaves the message not whole)
void EEMModSettings::ImportMessage(unsigned char* inPayloadPointer)
{
    ESVERIFY(inPayloadPointer != NULL);
    unsigned long theLocation = this->ImportHeader(inPayloadPointer);
    memcpy(&this->mFastSelectionID, inPayloadPointer + theLocation, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
    uint32_t theCount = 0;
    memcpy(&theCount, inPayloadPointer + theLocation, sizeof(theCount));
    theLocation += sizeof(theCount);
    this->mPieces.clear();
    this->mIsWhole = theCount <= (kLongestSettingsMessage - theLocation) / kShortestPiece;
    for (uint32_t i = 0; this->mIsWhole && i < theCount; i++) {
        UWideString theTexts[3];
        for (int k = 0; k < 3 && this->mIsWhole; k++) {
            this->mIsWhole = EEModStringFits(inPayloadPointer, theLocation);
            if (this->mIsWhole)
                theLocation += theTexts[k].Import(inPayloadPointer + theLocation);
        }
        this->mIsWhole = this->mIsWhole && theLocation + kContinuesSize <= kLongestSettingsMessage;
        if (!this->mIsWhole)
            break;
        unsigned char theContinues;
        memcpy(&theContinues, inPayloadPointer + theLocation, sizeof(theContinues));
        theLocation += sizeof(theContinues);
        EEModSettingPiece thePiece;
        thePiece.mSetting.mModID = (const char*)theTexts[0];
        thePiece.mSetting.mKey = (const char*)theTexts[1];
        thePiece.mSetting.mValue = (const char*)theTexts[2];
        thePiece.mContinues = theContinues != 0;
        this->mPieces.push_back(thePiece);
    }
}

// The value being put together from the host's pieces (the joining player's side; a join begins with none)
static EEModManager::HostSetting sJoining;
static bool sIsJoining = false;     // pieces of sJoining came, and its last has not
static bool sIsCutOff = false;      // sJoining passed kLongestSettingValue: its pieces are dropped up to its last

// The host's entries, in the order they came -> the settings whose last piece is among them, their values whole
static std::vector<EEModManager::HostSetting> EEModTakeSettingPieces(const std::vector<EEModSettingPiece>& inPieces)
{
    std::vector<EEModManager::HostSetting> theWhole;
    for (size_t i = 0; i < inPieces.size(); i++) {
        const EEModManager::HostSetting& thePiece = inPieces[i].mSetting;
        if (sIsJoining && (sJoining.mModID != thePiece.mModID || sJoining.mKey != thePiece.mKey)) {
            gModManager.Log("the host's %s of %s ended before its last piece: left out", sJoining.mKey.c_str(),
                            sJoining.mModID.c_str());
            sIsJoining = false;
        }
        if (!sIsJoining) {
            sJoining = thePiece;
            sIsJoining = true;
            sIsCutOff = false;
        } else if (!sIsCutOff)
            sJoining.mValue += thePiece.mValue;
        if (!sIsCutOff && sJoining.mValue.size() > kLongestSettingValue) {
            gModManager.Log("the host's %s of %s is longer than %lu bytes: left out", sJoining.mKey.c_str(),
                            sJoining.mModID.c_str(), (unsigned long)kLongestSettingValue);
            sIsCutOff = true;
            sJoining.mValue.clear();
        }
        if (inPieces[i].mContinues)
            continue;
        if (!sIsCutOff)
            theWhole.push_back(sJoining);
        sIsJoining = false;
    }
    return theWhole;
}

void EEMModSettings::Execute()
{
    // (the host sends it to a joining player: the host's own game, whose values they are, takes nothing)
    if (gCommunications == NULL || !gCommunications->IsClient())
        return;
    // (taken only from the host, and only while the game has not loaded: the values a game plays cannot change once
    // it runs, and the game's other threads read them unlocked from then on)
    const char* theWhy = NULL;
    if (!this->mIsWhole)
        theWhy = "not whole";
    else if (this->GetOriginatingSlot() != kSlotServer)
        theWhy = "not the host's";
    else if (static_cast<EEClient*>(gCommunications)->mHasLoaded)
        theWhy = "the game has loaded";
    if (theWhy != NULL) {
        gModManager.Log("a settings message from slot %u dropped: %s", (unsigned)this->GetOriginatingSlot(), theWhy);
        return;
    }
    std::vector<EEModManager::HostSetting> theSettings = EEModTakeSettingPieces(this->mPieces);
    if (!theSettings.empty())
        gModManager.SetHostSettings(theSettings);
}

// Whether a simulation mod runs (the running mods are fixed once EEModManager::Startup has run; a mod left out later
// is no longer among them)
static bool EEModRunsSimulation()
{
    for (unsigned long i = 0; i < gModManager.GetActiveCount(); i++) {
        if (gModManager.GetActive(i).mIsSimulation)
            return true;
    }
    return false;
}

static NEMessage* EEModBuildSettingsMessage(unsigned char* inMemory)
{
    // (every simulation mod left out since the kind was registered, EEModManager::LeaveOut: the kind is the
    // original's again, which its factory does not know)
    if (!EEModRunsSimulation())
        return EEMessage::BuildEEMessage(inMemory);
    return new EEMModSettings(inMemory);
}

static NEMessage* EEModBuildSyncedFilesMessage(unsigned char* inMemory)
{
    // (as the settings message: the original's kind again once every simulation mod is left out)
    if (!EEModRunsSimulation())
        return EEMessage::BuildEEMessage(inMemory);
    return EEModBuildFilesMessage(inMemory);
}

static NEMessage* EEModBuildTagsMessage(unsigned char* inMemory)
{
    // (as the settings message: the original's kind again once every simulation mod is left out)
    if (!EEModRunsSimulation())
        return EEMessage::BuildEEMessage(inMemory);
    return EEModBuildCivilizationTagsMessage(inMemory);
}

void EERegisterMessageClasses()
{
    // (only when a simulation mod runs this start: with none the kind is the original's, which the game's factory
    // alone makes, and a retail player's game may be in this one. The running mods were fixed before this by
    // EEModDatabase::Start, which runs EEModManager::Startup ahead of the registrations)
    if (EEModRunsSimulation()) {
        gMessageClasses.RegisterOwn(kMessageModSettings, EEModBuildSettingsMessage);
        gMessageClasses.RegisterOwn(kMessageCivilizationTags, EEModBuildTagsMessage);
        gMessageClasses.RegisterOwn(kMessageModFiles, EEModBuildSyncedFilesMessage);
    }
}

// The bytes of the whole characters in the first inBytes of inText (a value is cut between characters, never inside one)
static size_t EEModWholeCharacters(const unsigned char* inText, size_t inBytes)
{
    return PlatMbsNBCnt(inText, PlatMbsNCCnt(inText, inBytes));
}

unsigned long EEModSendHostSettings(unsigned char inSlot)
{
    std::vector<EEModManager::HostSetting> theSettings = gModManager.GetHostSettings();
    unsigned long theCount = 0;
    EEMModSettings* theMessage = new EEMModSettings;
    for (size_t i = 0; i < theSettings.size(); i++) {
        const EEModManager::HostSetting& theSetting = theSettings[i];
        const unsigned char* theValue = (const unsigned char*)theSetting.mValue.c_str();
        size_t theSent = 0;
        for (;;) {
            // (as much of what is left of the value as the message has room for)
            long theRoom = theMessage->GetRoomForValue(theSetting);
            size_t theLeft = theSetting.mValue.size() - theSent;
            size_t theTaken = theRoom < 0 ? 0 : EEModWholeCharacters(theValue + theSent,
                                                                     theLeft < (size_t)theRoom ? theLeft : (size_t)theRoom);
            if (theRoom < 0 || (theTaken == 0 && theLeft > 0)) {
                if (theMessage->mPieces.empty()) {   // (kLeastValueRoom: never, with its Id and key in their bounds)
                    gModManager.Log("%s of %s cannot be sent to a joining player: left out", theSetting.mKey.c_str(),
                                    theSetting.mModID.c_str());
                    break;
                }
                // (the message is full: it goes, and the value goes on in the next one)
                gCommunications->ProcessLocalUserInput(theMessage, inSlot);
                theCount++;
                theMessage = new EEMModSettings;
                continue;
            }
            EEModSettingPiece thePiece;
            thePiece.mSetting.mModID = theSetting.mModID;
            thePiece.mSetting.mKey = theSetting.mKey;
            thePiece.mSetting.mValue = theSetting.mValue.substr(theSent, theTaken);
            thePiece.mContinues = theTaken < theLeft;
            theMessage->mPieces.push_back(thePiece);
            theSent += theTaken;
            if (!thePiece.mContinues)
                break;
        }
    }
    if (!theMessage->mPieces.empty()) {
        gCommunications->ProcessLocalUserInput(theMessage, inSlot);
        theCount++;
    } else
        theMessage->Dereference();
    return theCount;
}

void EEModEndHostSettings()
{
    sIsJoining = false;     // (a value the last join left in pieces is no longer coming)
    gModManager.EndHostSettings();
    EEModEndSyncedFiles();  // (and the last game's synced files, ee/EEModSync.h)
}

// ---- a join request

// What marks a join request as one of our players' (the bytes "OE64" read as a number); the player's simulation mods'
// checksum follows it
static const uint32_t kOurJoinMarker = 0x3436454f;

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
