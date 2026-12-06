// EEModSync: the game's side of the files of a mod every player of a game reads alike (new unit, not in the
// original game; ee/EEModSync.h): the message that carries a host's files, the digests of a join request, the files
// put together as a game is made, and what a mod's native module reads of them.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/NEMessage.h"
#include "lle/NEMessageID.h"
#include "lle/NESynchronousCommunications.h"
#include "lle/NESynchronousClient.h"

#include "ee/EECommunications.h"
#include "ee/EEClient.h"
#include "ee/EEMessage.h"
#include "ee/EEModManager.h"
#include "ee/EEModSync.h"
#include "ee/wonapi/WONBuffer.h"

#include "EEModDatabase.h"

// The longest files message, as the settings message's (EEModJoin.cpp kLongestSettingsMessage: what a tick's
// datagram takes, and what a received one is read against from its own start)
static const unsigned long kLongestFilesMessage = 0x200;

// A piece of a host's stream of synced files (kMessageModFiles): the selection id every game message carries, the
// stream's whole length, where in it the piece starts, the piece's length and its bytes. The host sends the pieces in
// order, before the game starts loading (EEModSendHostFiles).
class EEMModFiles : public EEMessage {
public:
    EEMModFiles(unsigned char* inData) : mTotal(0), mAt(0), mIsWhole(true) { this->ImportMessage(inData); }
    EEMModFiles() : EEMessage(kMessageModFiles, false), mTotal(0), mAt(0), mIsWhole(true) { this->mFastSelectionID = 0; }
    virtual void ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize);
    virtual unsigned long ExportSize();
    virtual void ImportMessage(unsigned char* inPayloadPointer);
    virtual bool IsResponse(NEMessage* inMessage) { return false; }
    virtual void Execute();
    virtual char* GetMessageLabel() const { return const_cast<char*>("Mod Files"); }

    // A message with no bytes: the header, the selection id, the total, the place and the count
    static const unsigned long kEmptySize = 4 + sizeof(mFastSelectionID) + 4 + 4 + 2;
    // The most bytes of the stream one message carries
    static const unsigned long kLongestPiece = kLongestFilesMessage - kEmptySize;

    uint32_t mTotal;
    uint32_t mAt;
    std::string mPiece;
    bool mIsWhole;                          // false: a received one read past kLongestFilesMessage
};

unsigned long EEMModFiles::ExportSize()
{
    return EEMModFiles::kEmptySize + (unsigned long)this->mPiece.size();
}

void EEMModFiles::ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize)
{
    unsigned long theMessageSize = this->ExportSize();
    *outPayloadPointer = new unsigned char[theMessageSize];
    if (*outPayloadPointer == NULL)
        return;
    unsigned long theLocation = this->ExportHeader(*outPayloadPointer);
    memcpy(*outPayloadPointer + theLocation, &this->mFastSelectionID, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
    memcpy(*outPayloadPointer + theLocation, &this->mTotal, sizeof(this->mTotal));
    theLocation += sizeof(this->mTotal);
    memcpy(*outPayloadPointer + theLocation, &this->mAt, sizeof(this->mAt));
    theLocation += sizeof(this->mAt);
    uint16_t theCount = (uint16_t)this->mPiece.size();
    memcpy(*outPayloadPointer + theLocation, &theCount, sizeof(theCount));
    theLocation += sizeof(theCount);
    memcpy(*outPayloadPointer + theLocation, this->mPiece.data(), theCount);
    theLocation += theCount;
    ESVERIFY(theLocation == theMessageSize);
    outMessageSize = theMessageSize;
}

// (the received bytes are not trusted: a count that would read past kLongestFilesMessage leaves the message not
// whole, and nothing of its bytes is read)
void EEMModFiles::ImportMessage(unsigned char* inPayloadPointer)
{
    ESVERIFY(inPayloadPointer != NULL);
    unsigned long theLocation = this->ImportHeader(inPayloadPointer);
    memcpy(&this->mFastSelectionID, inPayloadPointer + theLocation, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
    memcpy(&this->mTotal, inPayloadPointer + theLocation, sizeof(this->mTotal));
    theLocation += sizeof(this->mTotal);
    memcpy(&this->mAt, inPayloadPointer + theLocation, sizeof(this->mAt));
    theLocation += sizeof(this->mAt);
    uint16_t theCount = 0;
    memcpy(&theCount, inPayloadPointer + theLocation, sizeof(theCount));
    theLocation += sizeof(theCount);
    this->mIsWhole = theCount <= kLongestFilesMessage - theLocation;
    this->mPiece.clear();
    if (this->mIsWhole)
        this->mPiece.assign((const char*)inPayloadPointer + theLocation, theCount);
}

// ---- the state: what the threads share (the game's connection takes the host's pieces, the loading thread puts the
// files together, a module's handler reads them), under one lock

// A host's stream as its pieces come (a joining player's side)
struct EEModSyncReceiver {
    EEModSyncReceiver() : mIsReceiving(false), mTotal(0) {}
    // The piece inPiece, at inAt of a stream of inTotal bytes, taken: it must follow the last -> false when the
    // stream is no use from here on (mProblem says why; said once, as it fails)
    bool Take(uint32_t inTotal, uint32_t inAt, const std::string& inPiece);

    bool mIsReceiving;              // a stream began coming
    uint32_t mTotal;                // its whole length
    std::string mBytes;             // its bytes so far
    std::string mProblem;           // why it cannot be used (empty: nothing wrong so far)
};

bool EEModSyncReceiver::Take(uint32_t inTotal, uint32_t inAt, const std::string& inPiece)
{
    if (!this->mProblem.empty())
        return false;
    if (!this->mIsReceiving) {
        this->mIsReceiving = true;
        this->mTotal = inTotal;
        if (inTotal > kLongestSyncedStream)
            this->mProblem = "the host's files are longer than a game's limits";
    }
    if (this->mProblem.empty() && (inTotal != this->mTotal || inAt != this->mBytes.size()))
        this->mProblem = "the host's files came out of order";
    if (this->mProblem.empty() && inPiece.size() > this->mTotal - this->mBytes.size())
        this->mProblem = "the host's files are longer than they said";
    if (!this->mProblem.empty()) {
        this->mBytes.clear();
        return false;
    }
    this->mBytes += inPiece;
    return true;
}

static std::mutex sLock;
static bool sHasOwn;                                    // sOwn read since the last game was forgotten
static bool sHasSent;                                   // the host: sOwn sent to a joining player since then
static std::vector<EEModSyncedMod> sOwn;                // this PC's own synced files (the host's: what it sends)
static EEModSyncReceiver sReceiver;                     // the host's stream (a joining player)
static bool sIsSealed;                                  // the files of the game made stand (EEModSealSyncedFiles)
static std::vector<EEModSyncedMod> sSealed;             // they, by mod
static std::map<std::string, std::set<uint64_t> > sHas; // the host: the digests each joining player listed, by name

std::vector<EEModSyncDeclaration> EEModSyncDeclarations()
{
    std::vector<EEModSyncDeclaration> theMods;
    for (unsigned long i = 0; i < gModManager.GetActiveCount(); i++) {
        const EEMod& theMod = gModManager.GetActive(i);
        if (!theMod.mIsSimulation || theMod.mSync.empty())
            continue;
        EEModSyncDeclaration theDeclaration;
        theDeclaration.mID = theMod.mID;
        theDeclaration.mDirectory = theMod.mDirectory;
        theDeclaration.mEntries = theMod.mSync;
        theMods.push_back(theDeclaration);
    }
    return theMods;
}

// This PC's own files read once since the last game was forgotten (under sLock), what was left out logged
static void EEModSyncReadOwnOnce(const std::vector<EEModSyncDeclaration>& inMods)
{
    if (sHasOwn)
        return;
    std::vector<std::string> theNotes;
    EEModSyncReadOwn(inMods, sOwn, theNotes);
    for (size_t i = 0; i < theNotes.size(); i++)
        gModManager.Log("synced files: %s", theNotes[i].c_str());
    sHasOwn = true;
}

void EEModEndSyncedFiles()
{
    std::lock_guard<std::mutex> theLock(sLock);
    sHasOwn = false;
    sHasSent = false;
    sOwn.clear();
    sReceiver = EEModSyncReceiver();
    sIsSealed = false;
    sSealed.clear();
}

// ---- the join request's digests

void EEModWriteSyncedDigests(WONAPI::WriteBuffer& outBuffer)
{
    const std::vector<EEModSyncDeclaration> theMods = EEModSyncDeclarations();
    std::vector<uint64_t> theDigests;
    if (!theMods.empty()) {
        // (read for the request alone: the files the game is made with are read again then, EEModSealSyncedFiles)
        std::vector<EEModSyncedMod> theOwn;
        std::vector<std::string> theNotes;
        EEModSyncReadOwn(theMods, theOwn, theNotes);
        EEModSyncOwnDigests(theOwn, theDigests);
    }
    outBuffer.AppendShort((short)theDigests.size());
    for (size_t i = 0; i < theDigests.size(); i++) {
        outBuffer.AppendLong((int32_t)(uint32_t)theDigests[i]);
        outBuffer.AppendLong((int32_t)(uint32_t)(theDigests[i] >> 32));
    }
}

void EEModReadSyncedDigests(WONAPI::ReadBuffer& inBuffer, const char* inName)
{
    std::set<uint64_t> theDigests;
    // (a request without them, or with more than a player lists: none taken, and the host sends every file)
    if (inBuffer.Available() >= 2) {
        const unsigned long theCount = (unsigned short)inBuffer.ReadShort();
        if (theCount <= kMostSyncedFiles && (unsigned long)inBuffer.Available() >= theCount * 8) {
            for (unsigned long i = 0; i < theCount; i++) {
                const uint64_t theLow = (uint32_t)inBuffer.ReadLong();
                const uint64_t theHigh = (uint32_t)inBuffer.ReadLong();
                theDigests.insert(theLow | (theHigh << 32));
            }
        }
    }
    std::lock_guard<std::mutex> theLock(sLock);
    // (one entry per name a lobby has joined with: a name's last request stands, as EEModIsOurPlayer's)
    if (theDigests.empty())
        sHas.erase(inName);
    else
        sHas[inName] = theDigests;
}

// ---- the host's files sent

unsigned long EEModSendHostFiles(unsigned char inSlot, const char* inName)
{
    const std::vector<EEModSyncDeclaration> theMods = EEModSyncDeclarations();
    if (theMods.empty())
        return 0;
    std::string theStream;
    size_t theFiles = 0, theCarried = 0;
    {
        std::lock_guard<std::mutex> theLock(sLock);
        EEModSyncReadOwnOnce(theMods);
        std::map<std::string, std::set<uint64_t> >::const_iterator theHas = sHas.find(inName);
        const std::set<uint64_t> theNone;
        const std::set<uint64_t>& theDigests = theHas != sHas.end() ? theHas->second : theNone;
        theStream = EEModSyncEncode(sOwn, &theDigests);
        sHasSent = true;
        for (size_t m = 0; m < sOwn.size(); m++) {
            theFiles += sOwn[m].mFiles.size();
            for (size_t f = 0; f < sOwn[m].mFiles.size(); f++)
                theCarried += theDigests.count(sOwn[m].mFiles[f].mDigest) == 0 ? 1 : 0;
        }
    }
    unsigned long theCount = 0;
    for (size_t theAt = 0; theAt < theStream.size(); theAt += EEMModFiles::kLongestPiece) {
        EEMModFiles* theMessage = new EEMModFiles;
        theMessage->mTotal = (uint32_t)theStream.size();
        theMessage->mAt = (uint32_t)theAt;
        theMessage->mPiece = theStream.substr(theAt, EEMModFiles::kLongestPiece);
        gCommunications->ProcessLocalUserInput(theMessage, inSlot);
        theCount++;
    }
    gModManager.Log("synced files: %lu of %lu sent to the player of slot %u (the others he has), %lu bytes in %lu "
                    "messages",
                    (unsigned long)theCarried, (unsigned long)theFiles, (unsigned)inSlot,
                    (unsigned long)theStream.size(), theCount);
    return theCount;
}

// ---- a joining player's side

void EEMModFiles::Execute()
{
    // (the host sends it to a joining player: the host's own game takes nothing)
    if (gCommunications == NULL || !gCommunications->IsClient())
        return;
    // (taken only from the host, and only before the game is made: the files a game plays cannot change once it is)
    const char* theWhy = NULL;
    if (!this->mIsWhole)
        theWhy = "not whole";
    else if (this->GetOriginatingSlot() != kSlotServer)
        theWhy = "not the host's";
    else if (static_cast<EEClient*>(gCommunications)->mHasLoaded)
        theWhy = "the game has loaded";
    std::lock_guard<std::mutex> theLock(sLock);
    if (theWhy == NULL && sIsSealed)
        theWhy = "the game was made";
    if (theWhy != NULL) {
        gModManager.Log("a files message from slot %u dropped: %s", (unsigned)this->GetOriginatingSlot(), theWhy);
        return;
    }
    const bool theWasFailed = !sReceiver.mProblem.empty();
    if (!sReceiver.Take(this->mTotal, this->mAt, this->mPiece) && !theWasFailed)
        gModManager.Log("synced files: %s", sReceiver.mProblem.c_str());
}

NEMessage* EEModBuildFilesMessage(unsigned char* inMemory)
{
    return new EEMModFiles(inMemory);
}

// The message a player is shown when his host's files cannot be used (inWhy: what is wrong)
static std::string EEModSyncFailure(const std::string& inWhy)
{
    std::string theText = EEModGameString("mod_sync_failed");
    const size_t thePlace = theText.find("%s");
    if (thePlace != std::string::npos)
        theText.replace(thePlace, 2, inWhy);
    return theText;
}

// EEModSealSyncedFiles' work, under sLock
static bool EEModSealUnderLock(const std::vector<EEModSyncDeclaration>& theMods, std::string& outWhy)
{
    const bool theIsJoining = gCommunications != NULL && gCommunications->IsClient();
    std::lock_guard<std::mutex> theLock(sLock);
    // (a game the host or a player alone makes reads his files as it is made, as a restart or a load from the game's
    // menu does, which forget nothing; the host who sent them to a joining player plays those he sent)
    if (!theIsJoining) {
        sIsSealed = false;
        if (!sHasSent)
            sHasOwn = false;
    }
    if (sIsSealed)
        return true;
    sSealed.clear();
    if (theMods.empty()) {
        sIsSealed = true;
        return true;
    }
    EEModSyncReadOwnOnce(theMods);
    const bool theIsReceived = theIsJoining && sReceiver.mIsReceiving;
    if (theIsReceived) {
        std::string theWhy = sReceiver.mProblem;
        if (theWhy.empty() && sReceiver.mBytes.size() != sReceiver.mTotal)
            theWhy = "only " + std::to_string(sReceiver.mBytes.size()) + " of their " +
                     std::to_string(sReceiver.mTotal) + " bytes came";
        std::vector<EEModSyncedMod> theSet;
        if (theWhy.empty() && EEModSyncDecode(sReceiver.mBytes, theSet, theWhy) &&
            EEModSyncResolve(theSet, theMods, sOwn, theWhy))
            theWhy.clear();
        if (!theWhy.empty()) {
            gModManager.Log("synced files: the host's cannot be used: %s", theWhy.c_str());
            outWhy = EEModSyncFailure(theWhy);
            return false;
        }
        sSealed = theSet;
    } else {
        // (the host, a player alone, or a joining player whose host sent none: a host of the original game, or one
        // he did not join through the lobby: his own)
        if (theIsJoining)
            gModManager.Log("synced files: none came from the host: this PC's own are played");
        sSealed = sOwn;
    }
    sReceiver.mBytes.clear();
    sIsSealed = true;
    for (size_t m = 0; m < sSealed.size(); m++) {
        size_t theBytes = 0;
        for (size_t f = 0; f < sSealed[m].mFiles.size(); f++)
            theBytes += sSealed[m].mFiles[f].mBytes.size();
        gModManager.Log("synced files: %s plays %lu files, %lu bytes%s", sSealed[m].mID.c_str(),
                        (unsigned long)sSealed[m].mFiles.size(), (unsigned long)theBytes,
                        theIsReceived ? " (the host's)" : "");
    }
    return true;
}

void EETestFixtureModSyncLoopback();   // EETestFixture.cpp (TEST ONLY)

bool EEModSealSyncedFiles(std::string& outWhy)
{
    if (!EEModSealUnderLock(EEModSyncDeclarations(), outWhy))
        return false;
    EETestFixtureModSyncLoopback();   // TEST ONLY: nothing unless EE_TEST_MOD_SYNC_LOOPBACK is set
    return true;
}

// ---- what a module reads (EEModHost, Mods/EEModNative.cpp)

// The sealed files of the mod inModID (under sLock) -> NULL when none stand
static const EEModSyncedMod* EEModSyncFind(const std::string& inModID)
{
    if (!sIsSealed)
        return NULL;
    for (size_t m = 0; m < sSealed.size(); m++) {
        if (sSealed[m].mID == inModID)
            return &sSealed[m];
    }
    return NULL;
}

long EEModCountSyncedFiles(const std::string& inModID)
{
    std::lock_guard<std::mutex> theLock(sLock);
    const EEModSyncedMod* theMod = EEModSyncFind(inModID);
    return theMod != NULL ? (long)theMod->mFiles.size() : -1;
}

bool EEModGetSyncedFileName(const std::string& inModID, unsigned long inIndex, std::string& outPath)
{
    std::lock_guard<std::mutex> theLock(sLock);
    const EEModSyncedMod* theMod = EEModSyncFind(inModID);
    if (theMod == NULL || inIndex >= theMod->mFiles.size())
        return false;
    outPath = theMod->mFiles[inIndex].mPath;
    return true;
}

bool EEModReadSyncedFile(const std::string& inModID, unsigned long inIndex, void* outData, unsigned long inSize,
                         unsigned long& outSize)
{
    std::lock_guard<std::mutex> theLock(sLock);
    const EEModSyncedMod* theMod = EEModSyncFind(inModID);
    if (theMod == NULL || inIndex >= theMod->mFiles.size())
        return false;
    const std::string& theBytes = theMod->mFiles[inIndex].mBytes;
    outSize = (unsigned long)theBytes.size();
    if (outData != NULL)
        memcpy(outData, theBytes.data(), theBytes.size() < inSize ? theBytes.size() : inSize);
    return true;
}

// ---- TEST ONLY (EETestFixture.cpp, EE_TEST_MOD_SYNC_LOOPBACK)

bool EEModSyncLoopback(std::string& outReport)
{
    const std::vector<EEModSyncDeclaration> theMods = EEModSyncDeclarations();
    std::vector<EEModSyncedMod> theSealed;
    {
        std::lock_guard<std::mutex> theLock(sLock);
        if (!sIsSealed) {
            outReport = "no game's synced files stand";
            return false;
        }
        theSealed = sSealed;
    }
    // (a joining player who has every other file: some go, some are his own)
    std::vector<EEModSyncedMod> theHis(theSealed.size());
    std::set<uint64_t> theHas;
    size_t theCount = 0;
    for (size_t m = 0; m < theSealed.size(); m++) {
        theHis[m].mID = theSealed[m].mID;
        for (size_t f = 0; f < theSealed[m].mFiles.size(); f++, theCount++) {
            if (theCount % 2 == 0)
                continue;
            theHis[m].mFiles.push_back(theSealed[m].mFiles[f]);
            theHas.insert(theSealed[m].mFiles[f].mDigest);
        }
    }
    // (the host's stream in the messages it sends, each written to its bytes and made again from them by the
    // game's factory as a received one is, its piece taken as Execute takes it)
    const std::string theStream = EEModSyncEncode(theSealed, &theHas);
    EEModSyncReceiver theReceiver;
    unsigned long theMessages = 0;
    for (size_t theAt = 0; theAt < theStream.size(); theAt += EEMModFiles::kLongestPiece, theMessages++) {
        EEMModFiles* theSent = new EEMModFiles;
        theSent->mTotal = (uint32_t)theStream.size();
        theSent->mAt = (uint32_t)theAt;
        theSent->mPiece = theStream.substr(theAt, EEMModFiles::kLongestPiece);
        unsigned char* theBytes = NULL;
        unsigned long theSize = 0;
        theSent->ExportMessage(&theBytes, theSize);
        theSent->Dereference();
        if (theBytes == NULL || theSize > kLongestFilesMessage) {
            outReport = "a message of " + std::to_string(theSize) + " bytes";
            delete[] theBytes;
            return false;
        }
        // (read against kLongestFilesMessage from its start, as a received one in a tick's datagram)
        std::vector<unsigned char> theReceived(kLongestFilesMessage, 0);
        memcpy(&theReceived[0], theBytes, theSize);
        delete[] theBytes;
        NEMessage* theMade = EEModBuildFilesMessage(&theReceived[0]);
        EEMModFiles* theTaken = static_cast<EEMModFiles*>(theMade);
        const bool theOK = theTaken->mIsWhole && theTaken->ExportSize() == theSize &&
                           theReceiver.Take(theTaken->mTotal, theTaken->mAt, theTaken->mPiece);
        theMade->Dereference();
        if (!theOK) {
            outReport = "message " + std::to_string(theMessages) + " not taken: " + theReceiver.mProblem;
            return false;
        }
    }
    std::vector<EEModSyncedMod> theSet;
    std::string theWhy;
    if (theReceiver.mBytes.size() != theStream.size() || !EEModSyncDecode(theReceiver.mBytes, theSet, theWhy) ||
        !EEModSyncResolve(theSet, theMods, theHis, theWhy)) {
        outReport = "not put together: " + theWhy;
        return false;
    }
    for (size_t m = 0; m < theSealed.size(); m++) {
        bool theSame = theSet[m].mID == theSealed[m].mID && theSet[m].mFiles.size() == theSealed[m].mFiles.size();
        for (size_t f = 0; theSame && f < theSealed[m].mFiles.size(); f++)
            theSame = theSet[m].mFiles[f].mPath == theSealed[m].mFiles[f].mPath &&
                      theSet[m].mFiles[f].mBytes == theSealed[m].mFiles[f].mBytes;
        if (!theSame) {
            outReport = theSealed[m].mID + ": the files put together are not the host's";
            return false;
        }
    }
    outReport = std::to_string(theCount) + " files, " + std::to_string(theStream.size()) + " bytes in " +
                std::to_string(theMessages) + " messages, " + std::to_string(theHas.size()) +
                " of them the player's own: put together as the host's";
    return true;
}
