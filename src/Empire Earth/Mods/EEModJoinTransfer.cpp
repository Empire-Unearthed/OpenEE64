// EEModJoinTransfer: the join package between a host of ours and a joining player of ours (new unit, not in the
// original game; ee/EEModJoinTransfer.h): the engine's two hooks, the host's packages by slot, the joining player's
// receiver, the word of the lobby's answer, and the wait as the game is made. The package's bytes and its sides are
// Mods/EEModJoinWire.cpp's.
//
// Locks: sTransferLock guards everything here. It is taken after the engine's (the host's tick lock, as a player
// connects) and before the engine's cipher lock, which a send takes. It is never held with the synced files' own
// (Mods/EEModSyncGame.cpp): the files are encoded before it is taken, and the two are ended one after the other.
//
// Threads: only two send, each through what the engine hands its hook as a datagram comes: the host's connection
// thread, and the joining player's receive thread (NESynchronousClient::Receive reads the connection in step with the
// main thread, which closes and frees it). The loading thread only waits: a connection it kept could be freed under it.
#include <windows.h>
#include <stdlib.h>
#include <stdint.h>

#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/NEConnection.h"
#include "lle/NEMessageID.h"
#include "lle/NEServer.h"
#include "lle/NESynchronousCommunications.h"

#include "ee/EECommunications.h"
#include "ee/EEModManager.h"
#include "ee/EEModJoin.h"
#include "ee/EEModSync.h"
#include "ee/EEModJoinWire.h"
#include "ee/EEModJoinTransfer.h"
#include "ee/wonapi/WONBuffer.h"

// The engine's hooks (NESynchronousClient::Receive, NESynchronousServer::ProcessPendingPlayerInputs)
extern bool (*gNEClientDatagramHook)(NEConnection* inConnection, const unsigned char* inData, unsigned long inSize);
extern bool (*gNEServerDatagramHook)(NEServer* inServer, unsigned long inSlot, const unsigned char* inData,
                                     unsigned long inSize);

static_assert(kLongestJoinName == EEModManager::kLongestName, "a mod's id and a setting's key go whole");

// The host: the most packages it keeps at once, and how long one is kept with nothing from its player (ms)
static const size_t kMostJoinPackages = 16;
static const uint32_t kJoinHostIdle = 120000;
// The joining player as the game is made: how often the wait looks at the time (the receive thread wakes it sooner)
static const std::chrono::milliseconds kJoinAwaitStep(100);

static std::mutex sTransferLock;
static std::condition_variable sTransferChanged;            // a piece came: the wait looks again
static std::map<unsigned long, EEModJoinOffer> sOffers;     // the host's packages, by slot
static uint32_t sMadeCount;                                 // the host: packages made (their ids)
static EEModJoinReceiver sReceiver;                         // the joining player's package
static uint32_t sJoinCount;                                 // joins ended (EEModEndJoinTransfer): a wait's join is gone
static bool sIsHostOurs;                                    // the joining player: this game's host is one of ours
static bool sIsReplyOurs;                                   // the last lobby join's answer was a host of ours'
static bool sIsReplyPackage;                                // and it said a package comes
static unsigned long sDropCount;                            // TEST ONLY (EE_TEST_MOD_JOIN_DROP)

static uint32_t EEModJoinNow()
{
    return (uint32_t)TMGetTime();
}

// TEST ONLY: with EE_TEST_MOD_JOIN_DIRECT set, a join without the lobby (a test's direct join, tools/harness) is
// one of ours on both sides: the host makes a package for any player, the player waits for it and takes his host
// for one of ours
static bool EEModJoinTestDirect()
{
    static const bool sIsDirect = getenv("EE_TEST_MOD_JOIN_DIRECT") != NULL;
    return sIsDirect;
}

// TEST ONLY: with EE_TEST_MOD_JOIN_DROP=N, every Nth datagram of the transfer that comes is dropped (under
// sTransferLock)
static bool EEModJoinTestDrop()
{
    static const char* sText = getenv("EE_TEST_MOD_JOIN_DROP");
    static const unsigned long sEvery = sText != NULL ? strtoul(sText, NULL, 10) : 0;
    return sEvery != 0 && ++sDropCount % sEvery == 0;
}

// The host's link to the player of a slot: the engine's raw send to his address (no tick, nothing kept to resend)
class EEModHostLink : public EEModJoinLink {
public:
    EEModHostLink(NEServer* inServer, unsigned long inSlot) : mServer(inServer), mSlot(inSlot) {}
    virtual bool Send(unsigned char* ioDatagram, unsigned long inSize)
    {
        return this->mServer->SendTo(this->mSlot, ioDatagram, inSize) == kErrorOK;
    }
    virtual void Note(const std::string& inText)
    {
        gModManager.Log("join package for slot %lu: %s", this->mSlot, inText.c_str());
    }

private:
    NEServer* mServer;
    unsigned long mSlot;
};

// The joining player's link to the host: his connection's own send (no throttle, no recorder)
class EEModPlayerLink : public EEModJoinLink {
public:
    EEModPlayerLink(NEConnection* inConnection) : mConnection(inConnection) {}
    virtual bool Send(unsigned char* ioDatagram, unsigned long inSize)
    {
        return this->mConnection != NULL && this->mConnection->Send(ioDatagram, inSize) == kErrorOK;
    }
    virtual void Note(const std::string& inText) { gModManager.Log("join package: %s", inText.c_str()); }

private:
    NEConnection* mConnection;
};

// ---- the host

// The packages done or idle dropped, what each ended with logged (under sTransferLock)
static void EEModDropOffers(uint32_t inNow)
{
    for (std::map<unsigned long, EEModJoinOffer>::iterator it = sOffers.begin(); it != sOffers.end();) {
        if (it->second.mIsDone)
            gModManager.Log("join package for slot %lu: %s", it->first, it->second.mWhy.c_str());
        else if (inNow - it->second.mLastHeard > kJoinHostIdle)
            gModManager.Log("join package for slot %lu: nothing from its player for %lu s: dropped", it->first,
                            (unsigned long)(kJoinHostIdle / 1000));
        else {
            ++it;
            continue;
        }
        it = sOffers.erase(it);
    }
}

// The hook of NESynchronousServer::ProcessPendingPlayerInputs (the host's connection thread): a REQUEST or an END
// taken, a stray DATA dropped; any other datagram goes on to the engine. The host sends a piece only as a REQUEST
// asks, which no retail game sends.
static bool EEModHostDatagram(NEServer* inServer, unsigned long inSlot, const unsigned char* inData,
                              unsigned long inSize)
{
    // (a datagram of 1 byte has no kind: the buffer's next byte is an earlier datagram's)
    if (inSize < 2 || (inData[1] != kJoinAskType && inData[1] != kJoinDataType))
        return false;
    std::lock_guard<std::mutex> theLock(sTransferLock);
    const uint32_t theNow = EEModJoinNow();
    EEModDropOffers(theNow);
    // (packages are kept by the engine's 1-byte slot, EEModOpenJoinTransfer's: an index past the players' slots,
    // which the engine cuts to another slot's, has none)
    std::map<unsigned long, EEModJoinOffer>::iterator theOffer = inSlot < kSlotServer ? sOffers.find(inSlot)
                                                                                     : sOffers.end();
    EEModJoinAsk theAsk;
    if (inData[1] == kJoinAskType && theOffer != sOffers.end() && !EEModJoinTestDrop() &&
        EEModParseJoinAsk(inData, inSize, theAsk)) {
        EEModHostLink theLink(inServer, inSlot);
        theOffer->second.OnAsk(theAsk, theNow, theLink);
        EEModDropOffers(theNow);
    }
    return true;
}

std::string EEModEncodeHostSettings(std::vector<std::string>& outLeftOut)
{
    const std::vector<EEModManager::HostSetting> theHosts = gModManager.GetHostSettings();
    std::vector<EEModJoinSetting> theSettings(theHosts.size());
    for (size_t i = 0; i < theHosts.size(); i++) {
        theSettings[i].mModID = theHosts[i].mModID;
        theSettings[i].mKey = theHosts[i].mKey;
        theSettings[i].mValue = theHosts[i].mValue;
    }
    return EEModEncodeJoinSettings(theSettings, outLeftOut);
}

void EEModOpenJoinTransfer(unsigned char inSlot, const char* inName)
{
    if (!EEModRunsSimulation() || (!EEModIsOurPlayer(inName) && !EEModJoinTestDirect()))
        return;
    {
        // (a connection request he sent again, its answer lost: the same package kept, with its id)
        std::lock_guard<std::mutex> theLock(sTransferLock);
        std::map<unsigned long, EEModJoinOffer>::iterator theOld = sOffers.find(inSlot);
        if (theOld != sOffers.end() && theOld->second.mName == inName && !theOld->second.mIsDone) {
            theOld->second.mLastHeard = EEModJoinNow();
            gModManager.Log("join package for slot %u: connected again: the same kept", (unsigned)inSlot);
            return;
        }
    }
    // (made before the lock is taken: the files under the synced files' own lock, EEModEncodeHostFiles)
    std::vector<std::string> theLeftOut;
    const std::string theSection = EEModEncodeHostSettings(theLeftOut);
    for (size_t i = 0; i < theLeftOut.size(); i++)
        gModManager.Log("%s cannot be sent to a joining player: left out", theLeftOut[i].c_str());
    unsigned long theCarried = 0, theFiles = 0;
    const std::string theStream = EEModEncodeHostFiles(inName, theCarried, theFiles);
    const std::string thePackage = EEModMakeJoinPackage(theSection, theStream);
    if (thePackage.size() > kLongestJoinPackage) {
        gModManager.Log("join package for slot %u: %lu bytes, over a package's limit: not sent", (unsigned)inSlot,
                        (unsigned long)thePackage.size());
        return;
    }
    std::lock_guard<std::mutex> theLock(sTransferLock);
    const uint32_t theNow = EEModJoinNow();
    EEModDropOffers(theNow);
    // (an id of its own: the package told from any other this host makes, for this slot or another)
    const uint32_t theSeed[3] = {theNow, ++sMadeCount, inSlot};
    const uint64_t theDigest = EEModSyncDigest(theSeed, sizeof(theSeed));
    uint32_t theID = (uint32_t)(theDigest ^ (theDigest >> 32));
    if (theID == 0)
        theID = 1;
    if (sOffers.count(inSlot) == 0 && sOffers.size() >= kMostJoinPackages) {
        std::map<unsigned long, EEModJoinOffer>::iterator theOldest = sOffers.begin();
        for (std::map<unsigned long, EEModJoinOffer>::iterator it = sOffers.begin(); it != sOffers.end(); ++it) {
            if (theNow - it->second.mLastHeard > theNow - theOldest->second.mLastHeard)
                theOldest = it;
        }
        gModManager.Log("join package for slot %lu: dropped for a newer one", theOldest->first);
        sOffers.erase(theOldest);
    }
    sOffers[inSlot] = EEModJoinOffer(inName, theID, thePackage, theNow);
    gModManager.Log("join package for slot %u: %lu bytes (%lu of settings, %lu of %lu files carried), id %08x",
                    (unsigned)inSlot, (unsigned long)thePackage.size(), (unsigned long)theSection.size(), theCarried,
                    theFiles, (unsigned)theID);
}

void EEModWriteJoinReply(WONAPI::WriteBuffer& outBuffer, const char* inName)
{
    // (a retail player's answer is the original's: he never learns of a package)
    if (!EEModIsOurPlayer(inName))
        return;
    const std::string theReply = EEModMakeJoinReply(EEModRunsSimulation());
    outBuffer.AppendBytes(theReply.data(), (unsigned long)theReply.size());
}

// ---- the joining player

// The hook of NESynchronousClient::Receive (the receive thread): a DATA taken, a stray REQUEST or END dropped; any
// other datagram (the host's ticks among them) is a moment to ask for what is missing, and goes on to the engine
static bool EEModClientDatagram(NEConnection* inConnection, const unsigned char* inData, unsigned long inSize)
{
    // (a datagram of 1 byte has no kind: the buffer's next byte is an earlier datagram's)
    if (inSize < 2)
        return false;
    std::lock_guard<std::mutex> theLock(sTransferLock);
    EEModPlayerLink theLink(inConnection);
    if (inData[1] == kJoinDataType) {
        if (!EEModJoinTestDrop()) {
            sReceiver.TakeDatagram(inData, inSize, EEModJoinNow(), theLink);
            sTransferChanged.notify_all();
        }
        return true;
    }
    if (inData[1] == kJoinAskType)
        return true;
    sReceiver.Pump(EEModJoinNow(), theLink);
    return false;
}

void EEModReadJoinReply(WONAPI::ReadBuffer& inBuffer)
{
    // (a retail host's answer ends with the original's fields)
    bool theIsOurs = false, theIsPackage = false;
    if (inBuffer.Available() >= (int)kJoinReplySize)
        theIsOurs = EEModParseJoinReply((const unsigned char*)inBuffer.ReadBytes(kJoinReplySize), kJoinReplySize,
                                        theIsPackage);
    std::lock_guard<std::mutex> theLock(sTransferLock);
    sIsReplyOurs = theIsOurs;
    sIsReplyPackage = theIsOurs && theIsPackage;
    gModManager.Log("the lobby's host: %s", !theIsOurs ? "a retail game" : theIsPackage ? "one of ours, with a package"
                                                                                         : "one of ours");
}

void EEModBeginLobbyJoin()
{
    EEModEndHostSettings();
    std::lock_guard<std::mutex> theLock(sTransferLock);
    if (sIsReplyPackage)
        sReceiver.Expect();
    sIsHostOurs = sIsReplyOurs;
}

bool EEModHostIsOurs()
{
    if ((gCommunications != NULL && gCommunications->IsServer()) || EEModJoinTestDirect())
        return true;
    std::lock_guard<std::mutex> theLock(sTransferLock);
    return sIsHostOurs;
}

void EEModForgetHostIsOurs()
{
    std::lock_guard<std::mutex> theLock(sTransferLock);
    sIsHostOurs = false;
}

void EEModEndJoinTransfer()
{
    std::lock_guard<std::mutex> theLock(sTransferLock);
    sOffers.clear();
    sReceiver = EEModJoinReceiver();
    sIsHostOurs = false;
    sJoinCount++;
    sTransferChanged.notify_all();   // (a wait for the join that ended stops: EEModTakeJoinPackage)
    // TEST ONLY: a join without the lobby waits for the host's package when a simulation mod runs
    // (EE_TEST_MOD_JOIN_DIRECT; a lobby join's answer decides again, EEModBeginLobbyJoin)
    if (EEModJoinTestDirect() && EEModRunsSimulation())
        sReceiver.Expect();
}

bool EEModTakeJoinPackage(std::string& outFiles, bool& outCame, std::string& outWhy)
{
    outCame = false;
    outFiles.clear();
    if (gCommunications == NULL || !gCommunications->IsClient())
        return true;
    std::unique_lock<std::mutex> theLock(sTransferLock);
    if (sReceiver.mState == EEModJoinReceiver::kNotExpected || sReceiver.mIsTaken)
        return true;
    // (the receive thread takes the pieces and asks for the rest as the host's datagrams come: this thread waits)
    // (the player may leave the game while it waits, and join another: the wait is for this join's package only)
    const uint32_t theStart = EEModJoinNow();
    const uint32_t theJoin = sJoinCount;
    while (sReceiver.mState != EEModJoinReceiver::kWhole) {
        outWhy = theJoin != sJoinCount ? "the join ended" : sReceiver.GetWaitEnd(EEModJoinNow(), theStart);
        if (!outWhy.empty()) {
            gModManager.Log("join package: %s", outWhy.c_str());
            return false;
        }
        sTransferChanged.wait_for(theLock, kJoinAwaitStep);
    }
    const std::string thePackage = sReceiver.TakePackage();
    theLock.unlock();
    std::string theSection;
    std::vector<EEModJoinSetting> theSettings;
    if (!EEModSplitJoinPackage(thePackage, theSection, outFiles, outWhy) ||
        !EEModDecodeJoinSettings(theSection, theSettings, outWhy)) {
        gModManager.Log("join package: %s", outWhy.c_str());
        return false;
    }
    // (taken on the loading thread before the game is made: the game's threads read the values with no lock only
    // once it is, and the values a game plays never change)
    if (!theSettings.empty()) {
        std::vector<EEModManager::HostSetting> theHosts(theSettings.size());
        for (size_t i = 0; i < theSettings.size(); i++) {
            theHosts[i].mModID = theSettings[i].mModID;
            theHosts[i].mKey = theSettings[i].mKey;
            theHosts[i].mValue = theSettings[i].mValue;
        }
        gModManager.SetHostSettings(theHosts);
    }
    outCame = true;
    return true;
}

void EEModInstallJoinTransfer()
{
    gNEClientDatagramHook = EEModClientDatagram;
    gNEServerDatagramHook = EEModHostDatagram;
}
