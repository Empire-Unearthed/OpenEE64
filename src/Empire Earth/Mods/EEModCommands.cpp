// EEModCommands: a mod's commands, sent as a game message into a tick (ee/EEModCommands.h). New unit, not in the
// original game.

#include <windows.h>
#include <string.h>
#include <stdint.h>

#include <map>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/NEMessage.h"
#include "lle/NEMessageID.h"
#include "lle/NESynchronousCommunications.h"
#include "platform/PlatThread.h"

#include "ee/EECommunications.h"
#include "ee/EEMessage.h"
#include "ee/EEClassRegistry.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEModCommands.h"
#include "ee/EEModJoin.h"
#include "ee/EEModManager.h"

// ---- the commands the scripts declared

struct EEModCommand {
    std::string mModID;
    std::string mName;
    std::string mLabel;                     // what its handler runs as: "command <name>"
    void* mState;
    int mReference;
};
static std::vector<EEModCommand> sCommands;   // declared while the scripts first run, read by the ticks after

// How many commands of each mod have run in this game's ticks: written by the simulation's thread, read by the
// interface's (ee/EEModUI.h)
static PlatMutex* sRunsLock;
static std::map<std::string, unsigned long> sRuns;

static const EEModCommand* EEModFindCommand(const std::string& inModID, const std::string& inName)
{
    for (size_t i = 0; i < sCommands.size(); i++)
        if (sCommands[i].mModID == inModID && sCommands[i].mName == inName)
            return &sCommands[i];
    return NULL;
}

bool EEModAddCommand(const std::string& inModID, const std::string& inName, void* inState, int inReference,
                     std::string& outError)
{
    if (inName.empty() || inName.size() > kLongestCommandName) {
        outError = "a command's name is 1 to " + std::to_string(kLongestCommandName) + " bytes";
        return false;
    }
    if (inModID.size() > kLongestCommandName) {
        outError = "the mod's Id is longer than a command carries (" + std::to_string(kLongestCommandName) + " bytes)";
        return false;
    }
    if (EEModFindCommand(inModID, inName) != NULL) {
        outError = "the mod has a command \"" + inName + "\" already";
        return false;
    }
    if (sRunsLock == NULL)
        sRunsLock = PlatMutexCreate();
    EEModCommand theCommand;
    theCommand.mModID = inModID;
    theCommand.mName = inName;
    theCommand.mLabel = "command " + inName;
    theCommand.mState = inState;
    theCommand.mReference = inReference;
    sCommands.push_back(theCommand);
    return true;
}

void EEModCommandsGameBegins()
{
    if (sRunsLock == NULL)
        return;
    PlatMutexLock(sRunsLock);
    sRuns.clear();
    PlatMutexUnlock(sRunsLock);
}

void EEModDropCommands()
{
    sCommands.clear();
    EEModCommandsGameBegins();
}

unsigned long EEModCommandsRun(const std::string& inModID)
{
    if (sRunsLock == NULL)
        return 0;
    PlatMutexLock(sRunsLock);
    std::map<std::string, unsigned long>::const_iterator theRuns = sRuns.find(inModID);
    const unsigned long theCount = theRuns == sRuns.end() ? 0 : theRuns->second;
    PlatMutexUnlock(sRunsLock);
    return theCount;
}

// ---- the message

// A mod's command (kMessageModCommand): the selection id every game message carries, the mod's id and the command's
// name (each its length, one byte, then its bytes), how many values (one byte), then each value: its kind (one byte),
// then a text's length (one byte) and bytes, or any other's 8 bytes (a double, as the store keeps its values). The
// sending player is the slot the message came from
class EEMModCommand : public EEMessage {
public:
    EEMModCommand(unsigned char* inData) : mIsWhole(true) { this->ImportMessage(inData); }
    EEMModCommand() : EEMessage(kMessageModCommand, false), mIsWhole(true) { this->mFastSelectionID = 0; }
    virtual void ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize);
    virtual unsigned long ExportSize();
    virtual void ImportMessage(unsigned char* inPayloadPointer);
    virtual bool IsResponse(NEMessage* inMessage) { return false; }
    virtual void Execute();
    virtual char* GetMessageLabel() const { return const_cast<char*>("Mod Command"); }

    std::string mModID;
    std::string mName;
    std::vector<EEModCommandValue> mValues;
    bool mIsWhole;                          // false: a received one that reads past kLongestCommandMessage

    // The header, the selection id, the two lengths and the count
    static const unsigned long kEmptySize = 4 + sizeof(mFastSelectionID) + 1 + 1 + 1;
};

unsigned long EEMModCommand::ExportSize()
{
    unsigned long theSize = EEMModCommand::kEmptySize + (unsigned long)this->mModID.size()
                            + (unsigned long)this->mName.size();
    for (size_t i = 0; i < this->mValues.size(); i++)
        theSize += 1 + (this->mValues[i].mKind == EEModCommandValue::kText
                            ? 1 + (unsigned long)this->mValues[i].mText.size() : (unsigned long)sizeof(double));
    return theSize;
}

static void EEModPutText(unsigned char* ioData, unsigned long& ioLocation, const std::string& inText)
{
    ioData[ioLocation++] = (unsigned char)inText.size();
    memcpy(ioData + ioLocation, inText.data(), inText.size());
    ioLocation += (unsigned long)inText.size();
}

void EEMModCommand::ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize)
{
    unsigned long theMessageSize = this->ExportSize();
    *outPayloadPointer = new unsigned char[theMessageSize];
    if (*outPayloadPointer == NULL)
        return;
    unsigned char* theData = *outPayloadPointer;
    unsigned long theLocation = this->ExportHeader(theData);
    memcpy(theData + theLocation, &this->mFastSelectionID, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
    EEModPutText(theData, theLocation, this->mModID);
    EEModPutText(theData, theLocation, this->mName);
    theData[theLocation++] = (unsigned char)this->mValues.size();
    for (size_t i = 0; i < this->mValues.size(); i++) {
        theData[theLocation++] = this->mValues[i].mKind;
        if (this->mValues[i].mKind == EEModCommandValue::kText)
            EEModPutText(theData, theLocation, this->mValues[i].mText);
        else {
            memcpy(theData + theLocation, &this->mValues[i].mValue, sizeof(double));
            theLocation += sizeof(double);
        }
    }
    ESVERIFY(theLocation == theMessageSize);
    outMessageSize = theMessageSize;
}

// A received one is read against kLongestCommandMessage from its own start, as the settings message is (EEModJoin.cpp):
// the engine gives a message's maker its bytes alone, never their count. Unlike the settings message, any player sends
// one: a malformed one late in a tick's datagram can be read past the datagram, as the original's messages with a
// text can, by at most kLongestCommandMessage bytes
static bool EEModTakeText(const unsigned char* inData, unsigned long& ioLocation, std::string& outText)
{
    if (ioLocation + 1 > kLongestCommandMessage)
        return false;
    const unsigned long theLength = inData[ioLocation++];
    if (ioLocation + theLength > kLongestCommandMessage)
        return false;
    outText.assign((const char*)inData + ioLocation, theLength);
    ioLocation += theLength;
    return true;
}

void EEMModCommand::ImportMessage(unsigned char* inPayloadPointer)
{
    ESVERIFY(inPayloadPointer != NULL);
    unsigned long theLocation = this->ImportHeader(inPayloadPointer);
    memcpy(&this->mFastSelectionID, inPayloadPointer + theLocation, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
    this->mValues.clear();
    this->mIsWhole = EEModTakeText(inPayloadPointer, theLocation, this->mModID)
                     && EEModTakeText(inPayloadPointer, theLocation, this->mName)
                     && theLocation + 1 <= kLongestCommandMessage;
    if (!this->mIsWhole)
        return;
    const unsigned long theCount = inPayloadPointer[theLocation++];
    this->mIsWhole = theCount <= kModCommandValues;
    for (unsigned long i = 0; this->mIsWhole && i < theCount; i++) {
        EEModCommandValue theValue;
        theValue.mValue = 0.0;
        this->mIsWhole = theLocation + 1 <= kLongestCommandMessage;
        if (!this->mIsWhole)
            break;
        theValue.mKind = inPayloadPointer[theLocation++];
        if (theValue.mKind == EEModCommandValue::kText)
            this->mIsWhole = EEModTakeText(inPayloadPointer, theLocation, theValue.mText);
        else if (theValue.mKind >= EEModCommandValue::kWhole && theValue.mKind <= EEModCommandValue::kYesNo) {
            this->mIsWhole = theLocation + sizeof(double) <= kLongestCommandMessage;
            if (this->mIsWhole) {
                memcpy(&theValue.mValue, inPayloadPointer + theLocation, sizeof(double));
                theLocation += sizeof(double);
            }
        } else
            this->mIsWhole = false;
        if (this->mIsWhole)
            this->mValues.push_back(theValue);
    }
}

void EEMModCommand::Execute()
{
    EEPlayer* thePlayer = gWorld.GetPlayerBySlot(this->GetOriginatingSlot());
    if (!this->mIsWhole || thePlayer == NULL) {
        gModManager.Log("a mod's command dropped: %s", this->mIsWhole ? "no player sent it" : "not whole");
        return;
    }
    // (every machine of the game runs the same simulation mods: the join refuses a player whose differ)
    const EEMod* theMod = gModManager.FindActive(this->mModID);
    const EEModCommand* theCommand = EEModFindCommand(this->mModID, this->mName);
    if (theMod == NULL || !theMod->mIsSimulation || theCommand == NULL) {
        gModManager.Log("player %ld's command \"%s\" of the mod %s dropped: no running simulation mod has it",
                        (long)thePlayer->GetPlayerID(), this->mName.c_str(), this->mModID.c_str());
        return;
    }
    EEModCallCommand(theCommand->mState, theCommand->mReference, theCommand->mModID, theCommand->mLabel.c_str(),
                     (long)thePlayer->GetPlayerID(), this->mValues);
    if (sRunsLock == NULL)
        return;
    PlatMutexLock(sRunsLock);
    sRuns[this->mModID]++;
    PlatMutexUnlock(sRunsLock);
}

bool EEModSendCommand(const std::string& inModID, const std::string& inName,
                      const std::vector<EEModCommandValue>& inValues, std::string& outError)
{
    outError.clear();
    if (EEModFindCommand(inModID, inName) == NULL) {
        outError = "the mod has no command \"" + inName + "\" (ee.command declares one)";
        return false;
    }
    if (gCommunications == NULL || gWorld.GetNumPlayers() == 0) {
        outError = "no game is in play";
        return false;
    }
    if (inValues.size() > kModCommandValues) {
        outError = "a command carries " + std::to_string(kModCommandValues) + " values at most";
        return false;
    }
    for (size_t i = 0; i < inValues.size(); i++)
        if (inValues[i].mKind == EEModCommandValue::kText && inValues[i].mText.size() > kLongestCommandText) {
            outError = "a command's text is " + std::to_string(kLongestCommandText) + " bytes at most";
            return false;
        }
    EEMModCommand* theMessage = new EEMModCommand;
    theMessage->mModID = inModID;
    theMessage->mName = inName;
    theMessage->mValues = inValues;
    if (theMessage->ExportSize() > kLongestCommandMessage) {
        theMessage->Dereference();
        outError = "the command's values are longer than a command carries ("
                   + std::to_string(kLongestCommandMessage) + " bytes in all)";
        return false;
    }
    // (as the game's own buttons send theirs: into a tick, on every machine of the game, alone or not. Dropped, the
    // engine releases it: a player's inputs past ten a second, or any while a game of several machines is paused)
    return gCommunications->ProcessLocalUserInput(theMessage, kSlotNone) == kErrorOK;
}

NEMessage* EEModBuildCommandMessage(unsigned char* inMemory)
{
    return new EEMModCommand(inMemory);
}
