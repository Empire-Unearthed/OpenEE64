// EEModSync: the game's side of the files of a mod every player of a game reads alike (new unit, not in the
// original game; ee/EEModSync.h): the digests of a join request, the stream a host puts in a joining player's package,
// the files put together as a game is made, and what a mod's native module reads of them.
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
#include "lle/NESynchronousCommunications.h"

#include "ee/EECommunications.h"
#include "ee/EEModManager.h"
#include "ee/EEModSync.h"
#include "ee/EEModJoinWire.h"
#include "ee/EEModJoinTransfer.h"
#include "ee/wonapi/WONBuffer.h"

#include "EEModDatabase.h"

// ---- the state: what the threads share (the host's connection encodes its files, the loading thread puts them
// together, a module's handler reads them), under one lock

static std::mutex sLock;
static bool sHasOwn;                                    // sOwn read since the last game was forgotten
static bool sHasSent;                                   // the host: sOwn sent to a joining player since then
static std::vector<EEModSyncedMod> sOwn;                // this PC's own synced files (the host's: what it sends)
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
    EEModEndJoinTransfer();   // (its own lock, never held with this one: Mods/EEModJoinTransfer.cpp)
    std::lock_guard<std::mutex> theLock(sLock);
    sHasOwn = false;
    sHasSent = false;
    sOwn.clear();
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

// ---- the host's files for a joining player

std::string EEModEncodeHostFiles(const char* inName, unsigned long& outCarried, unsigned long& outFiles)
{
    outCarried = outFiles = 0;
    const std::vector<EEModSyncDeclaration> theMods = EEModSyncDeclarations();
    if (theMods.empty())
        return EEModSyncEncode(std::vector<EEModSyncedMod>(), NULL);
    std::lock_guard<std::mutex> theLock(sLock);
    EEModSyncReadOwnOnce(theMods);
    std::map<std::string, std::set<uint64_t> >::const_iterator theHas = sHas.find(inName);
    const std::set<uint64_t> theNone;
    const std::set<uint64_t>& theDigests = theHas != sHas.end() ? theHas->second : theNone;
    sHasSent = true;
    for (size_t m = 0; m < sOwn.size(); m++) {
        outFiles += (unsigned long)sOwn[m].mFiles.size();
        for (size_t f = 0; f < sOwn[m].mFiles.size(); f++)
            outCarried += theDigests.count(sOwn[m].mFiles[f].mDigest) == 0 ? 1 : 0;
    }
    return EEModSyncEncode(sOwn, &theDigests);
}

// ---- a joining player's side

// The message a player is shown when his host's files cannot be used (inWhy: what is wrong)
static std::string EEModSyncFailure(const std::string& inWhy)
{
    std::string theText = EEModGameString("mod_sync_failed");
    const size_t thePlace = theText.find("%s");
    if (thePlace != std::string::npos)
        theText.replace(thePlace, 2, inWhy);
    return theText;
}

// EEModSealSyncedFiles' work, under sLock (inFiles: the stream of the host's package, NULL when none came)
static bool EEModSealUnderLock(const std::vector<EEModSyncDeclaration>& theMods, const std::string* inFiles,
                               std::string& outWhy)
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
    const bool theIsReceived = theIsJoining && inFiles != NULL;
    if (theIsReceived) {
        std::string theWhy;
        std::vector<EEModSyncedMod> theSet;
        if (EEModSyncDecode(*inFiles, theSet, theWhy) && EEModSyncResolve(theSet, theMods, sOwn, theWhy))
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
    // (a joining player's package first, without sLock: the wait takes the transfer's lock alone)
    std::string theFiles, theWhy;
    bool theCame = false;
    if (!EEModTakeJoinPackage(theFiles, theCame, theWhy)) {
        outWhy = EEModSyncFailure(theWhy);
        return false;
    }
    if (!EEModSealUnderLock(EEModSyncDeclarations(), theCame ? &theFiles : NULL, outWhy))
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
    // (the host's package: its settings and the files, carried to the player over a channel that loses a tenth of
    // the datagrams and sends some twice and some late, as the transfer carries it; then taken apart as his game
    // takes it)
    std::vector<std::string> theLeftOut;
    const std::string theSection = EEModEncodeHostSettings(theLeftOut);
    const size_t theHostCount = gModManager.GetHostSettings().size();
    const std::string thePackage = EEModMakeJoinPackage(theSection, EEModSyncEncode(theSealed, &theHas));
    EEModJoinChannel theChannel;
    theChannel.mSeed = 0x5eed;
    theChannel.mLoss = 10;
    theChannel.mRepeat = 5;
    theChannel.mDelay = 30;
    theChannel.mJitter = 40;
    EEModJoinRun theRun;
    EEModJoinSimulate(thePackage, theChannel, theRun);
    if (theRun.mReceiver.mState != EEModJoinReceiver::kWhole || theRun.mPackage != thePackage) {
        outReport = "the package did not come whole: " + theRun.mReceiver.mProblem;
        return false;
    }
    std::string theSectionCame, theStream, theWhy;
    std::vector<EEModJoinSetting> theSettingsCame;
    std::vector<EEModSyncedMod> theSet;
    if (!EEModSplitJoinPackage(theRun.mPackage, theSectionCame, theStream, theWhy) ||
        !EEModDecodeJoinSettings(theSectionCame, theSettingsCame, theWhy) ||
        !EEModSyncDecode(theStream, theSet, theWhy) || !EEModSyncResolve(theSet, theMods, theHis, theWhy)) {
        outReport = "not put together: " + theWhy;
        return false;
    }
    std::vector<std::string> theNone;
    if (theSettingsCame.size() + theLeftOut.size() != theHostCount ||
        EEModEncodeJoinSettings(theSettingsCame, theNone) != theSection) {
        outReport = "the settings put together are not the host's";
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
    outReport = std::to_string(theCount) + " files (" + std::to_string(theHas.size()) +
                " of them the player's own) and " + std::to_string(theSettingsCame.size()) +
                " settings, a package of " + std::to_string(thePackage.size()) + " bytes, whole in " +
                std::to_string(theRun.mTime) + " ms of the test's clock (" + std::to_string(theRun.mOffer.mServed) +
                " datagrams served, " + std::to_string(theRun.mReceiver.mReasks) +
                " asked again): put together as the host's";
    return true;
}
