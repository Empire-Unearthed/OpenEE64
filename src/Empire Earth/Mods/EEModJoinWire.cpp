// EEModJoinWire: the join package's bytes and its two sides (new unit, not in the original game; ee/EEModJoinWire.h).
// Nothing here knows the game: the game's side is Mods/EEModJoinTransfer.cpp, and a test builds this unit with
// Mods/EEModSync.cpp and the platform layer alone (tests/mods/mod_join_test.cpp).
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "ee/EEModJoinWire.h"

// ---- numbers little-endian, whatever the system's order

static void EEModJoinPut(unsigned char* outBytes, uint64_t inValue, int inCount)
{
    for (int i = 0; i < inCount; i++)
        outBytes[i] = (unsigned char)(inValue >> (8 * i));
}

static uint64_t EEModJoinGet(const unsigned char* inBytes, int inCount)
{
    uint64_t theValue = 0;
    for (int i = 0; i < inCount; i++)
        theValue |= (uint64_t)inBytes[i] << (8 * i);
    return theValue;
}

// A received section read with every count checked against what is left
class EEModJoinReader {
public:
    EEModJoinReader(const std::string& inBytes) : mBytes(inBytes), mAt(0) {}
    bool Take(int inCount, uint64_t& outValue)
    {
        if ((size_t)inCount > this->mBytes.size() - this->mAt)
            return false;
        outValue = EEModJoinGet((const unsigned char*)this->mBytes.data() + this->mAt, inCount);
        this->mAt += inCount;
        return true;
    }
    bool TakeBytes(uint64_t inCount, std::string& outBytes)
    {
        if (inCount > this->mBytes.size() - this->mAt)
            return false;
        outBytes.assign(this->mBytes, this->mAt, (size_t)inCount);
        this->mAt += (size_t)inCount;
        return true;
    }
    bool IsAtEnd() const { return this->mAt == this->mBytes.size(); }

private:
    const std::string& mBytes;
    size_t mAt;
};

static std::string EEModJoinHex(uint32_t inValue)
{
    char theText[16];
    snprintf(theText, sizeof(theText), "%08x", (unsigned)inValue);
    return theText;
}

// ---- the datagrams

uint32_t EEModJoinPieceCount(uint32_t inTotal)
{
    return (uint32_t)(((uint64_t)inTotal + kJoinPiece - 1) / kJoinPiece);
}

unsigned long EEModMakeJoinData(unsigned char* outDatagram, uint32_t inID, uint64_t inDigest,
                                const std::string& inPackage, uint32_t inPiece)
{
    const unsigned long theTotal = (unsigned long)inPackage.size();
    const unsigned long theAt = (unsigned long)inPiece * kJoinPiece;
    const unsigned long theSize = theAt < theTotal ? std::min(kJoinPiece, theTotal - theAt) : 0;
    outDatagram[0] = 0;
    outDatagram[1] = kJoinDataType;
    outDatagram[2] = kJoinData;
    outDatagram[3] = 0;
    EEModJoinPut(outDatagram + 4, inID, 4);
    EEModJoinPut(outDatagram + 8, theTotal, 4);
    EEModJoinPut(outDatagram + 12, inDigest, 8);
    EEModJoinPut(outDatagram + 20, inPiece, 4);
    EEModJoinPut(outDatagram + 24, theSize, 2);
    if (theSize > 0)
        memcpy(outDatagram + kJoinDataHeader, inPackage.data() + theAt, theSize);
    return kJoinDataHeader + theSize;
}

bool EEModParseJoinData(const unsigned char* inDatagram, unsigned long inSize, EEModJoinData& outData)
{
    // (the size first: nothing past inSize is read. A count that is not what came is also how a datagram cut short
    // by the system shows)
    if (inSize < kJoinDataHeader || inSize > kJoinLongestDatagram)
        return false;
    if (inDatagram[1] != kJoinDataType || inDatagram[2] != kJoinData || inDatagram[3] != 0)
        return false;
    const unsigned long theSize = (unsigned long)EEModJoinGet(inDatagram + 24, 2);
    if (theSize != inSize - kJoinDataHeader || theSize < 1 || theSize > kJoinPiece)
        return false;
    const uint32_t theID = (uint32_t)EEModJoinGet(inDatagram + 4, 4);
    const uint32_t theTotal = (uint32_t)EEModJoinGet(inDatagram + 8, 4);
    if (theID == 0 || theTotal < kShortestJoinPackage || theTotal > kLongestJoinPackage)
        return false;
    const uint32_t thePiece = (uint32_t)EEModJoinGet(inDatagram + 20, 4);
    const uint32_t theCount = EEModJoinPieceCount(theTotal);
    if (thePiece >= theCount)
        return false;
    if (theSize != (thePiece == theCount - 1 ? theTotal - thePiece * kJoinPiece : kJoinPiece))
        return false;
    outData.mID = theID;
    outData.mTotal = theTotal;
    outData.mDigest = EEModJoinGet(inDatagram + 12, 8);
    outData.mPiece = thePiece;
    outData.mBytes = inDatagram + kJoinDataHeader;
    outData.mSize = theSize;
    return true;
}

void EEModMakeJoinAsk(unsigned char* outDatagram, const EEModJoinAsk& inAsk)
{
    outDatagram[0] = 0;
    outDatagram[1] = kJoinAskType;
    outDatagram[2] = inAsk.mKind;
    outDatagram[3] = inAsk.mStatus;
    EEModJoinPut(outDatagram + 4, inAsk.mID, 4);
    EEModJoinPut(outDatagram + 8, inAsk.mFrom, 4);
    EEModJoinPut(outDatagram + 12, inAsk.mTo, 4);
}

bool EEModParseJoinAsk(const unsigned char* inDatagram, unsigned long inSize, EEModJoinAsk& outAsk)
{
    if (inSize != kJoinAskSize || inDatagram[1] != kJoinAskType)
        return false;
    EEModJoinAsk theAsk;
    theAsk.mKind = inDatagram[2];
    theAsk.mStatus = inDatagram[3];
    theAsk.mID = (uint32_t)EEModJoinGet(inDatagram + 4, 4);
    theAsk.mFrom = (uint32_t)EEModJoinGet(inDatagram + 8, 4);
    theAsk.mTo = (uint32_t)EEModJoinGet(inDatagram + 12, 4);
    if (theAsk.mKind == kJoinRequest) {
        if (theAsk.mStatus != 0 || theAsk.mFrom >= theAsk.mTo)
            return false;
    } else if (theAsk.mKind == kJoinEnd) {
        if (theAsk.mStatus > 1)
            return false;
    } else
        return false;
    outAsk = theAsk;
    return true;
}

// ---- the settings and the package

// Whether a setting can go: its id and key of 1..kLongestJoinName bytes with no control character, its value of at
// most kLongestHostSettingValue bytes with no 0 in it (they are C strings to the game)
static bool EEModJoinSettingFits(const EEModJoinSetting& inSetting)
{
    const std::string* theNames[2] = {&inSetting.mModID, &inSetting.mKey};
    for (int k = 0; k < 2; k++) {
        const std::string& theName = *theNames[k];
        if (theName.empty() || theName.size() > kLongestJoinName)
            return false;
        for (size_t i = 0; i < theName.size(); i++) {
            if ((unsigned char)theName[i] < 0x20 || theName[i] == 0x7f)
                return false;
        }
    }
    return inSetting.mValue.size() <= kLongestHostSettingValue &&
           inSetting.mValue.find('\0') == std::string::npos;
}

std::string EEModEncodeJoinSettings(const std::vector<EEModJoinSetting>& inSettings,
                                    std::vector<std::string>& outLeftOut)
{
    std::string theEntries;
    unsigned long theCount = 0;
    for (size_t i = 0; i < inSettings.size(); i++) {
        const EEModJoinSetting& theSetting = inSettings[i];
        const size_t theSize = 1 + theSetting.mModID.size() + 1 + theSetting.mKey.size() + 4 + theSetting.mValue.size();
        if (!EEModJoinSettingFits(theSetting) || theCount == kMostHostSettings ||
            theSize > kLongestSettingsSection - 2 - theEntries.size()) {
            outLeftOut.push_back(theSetting.mKey + " of " + theSetting.mModID);
            continue;
        }
        unsigned char theLength[4];
        EEModJoinPut(theLength, theSetting.mModID.size(), 1);
        theEntries.append((const char*)theLength, 1);
        theEntries += theSetting.mModID;
        EEModJoinPut(theLength, theSetting.mKey.size(), 1);
        theEntries.append((const char*)theLength, 1);
        theEntries += theSetting.mKey;
        EEModJoinPut(theLength, theSetting.mValue.size(), 4);
        theEntries.append((const char*)theLength, 4);
        theEntries += theSetting.mValue;
        theCount++;
    }
    unsigned char theCountBytes[2];
    EEModJoinPut(theCountBytes, theCount, 2);
    return std::string((const char*)theCountBytes, 2) + theEntries;
}

bool EEModDecodeJoinSettings(const std::string& inSection, std::vector<EEModJoinSetting>& outSettings,
                             std::string& outWhy)
{
    outSettings.clear();
    EEModJoinReader theReader(inSection);
    uint64_t theCount = 0;
    if (inSection.size() > kLongestSettingsSection || !theReader.Take(2, theCount) || theCount > kMostHostSettings) {
        outWhy = "the host's settings are over their limits";
        return false;
    }
    for (uint64_t i = 0; i < theCount; i++) {
        EEModJoinSetting theSetting;
        uint64_t theIDLength = 0, theKeyLength = 0, theValueLength = 0;
        if (!theReader.Take(1, theIDLength) || !theReader.TakeBytes(theIDLength, theSetting.mModID) ||
            !theReader.Take(1, theKeyLength) || !theReader.TakeBytes(theKeyLength, theSetting.mKey) ||
            !theReader.Take(4, theValueLength) || theValueLength > kLongestHostSettingValue ||
            !theReader.TakeBytes(theValueLength, theSetting.mValue)) {
            outWhy = "the host's settings are not whole";
            return false;
        }
        if (!EEModJoinSettingFits(theSetting)) {
            outWhy = "the host's settings hold a name or value no setting has";
            return false;
        }
        outSettings.push_back(theSetting);
    }
    if (!theReader.IsAtEnd()) {
        outWhy = "the host's settings have bytes after their end";
        return false;
    }
    return true;
}

std::string EEModMakeJoinPackage(const std::string& inSettings, const std::string& inFiles)
{
    unsigned char theSize[4];
    EEModJoinPut(theSize, inSettings.size(), 4);
    std::string thePackage((const char*)theSize, 4);
    thePackage += inSettings;
    thePackage += inFiles;
    return thePackage;
}

bool EEModSplitJoinPackage(const std::string& inPackage, std::string& outSettings, std::string& outFiles,
                           std::string& outWhy)
{
    if (inPackage.size() < kShortestJoinPackage || inPackage.size() > kLongestJoinPackage) {
        outWhy = "the host's package is not one a game takes";
        return false;
    }
    const uint64_t theSettings = EEModJoinGet((const unsigned char*)inPackage.data(), 4);
    if (theSettings > kLongestSettingsSection || theSettings > inPackage.size() - 4) {
        outWhy = "the host's settings are over their limits";
        return false;
    }
    const size_t theFiles = inPackage.size() - 4 - (size_t)theSettings;
    if (theFiles < kShortestJoinFiles || theFiles > kLongestSyncedStream) {
        outWhy = "the host's files are not whole";
        return false;
    }
    outSettings.assign(inPackage, 4, (size_t)theSettings);
    outFiles.assign(inPackage, 4 + (size_t)theSettings, theFiles);
    return true;
}

// ---- a lobby join's answer

std::string EEModMakeJoinReply(bool inPackage)
{
    unsigned char theBytes[kJoinReplySize];
    EEModJoinPut(theBytes, kOurJoinMarker, 4);
    theBytes[4] = inPackage ? kJoinReplyPackage : 0;
    return std::string((const char*)theBytes, kJoinReplySize);
}

bool EEModParseJoinReply(const unsigned char* inBytes, unsigned long inSize, bool& outPackage)
{
    outPackage = false;
    if (inBytes == NULL || inSize < kJoinReplySize || EEModJoinGet(inBytes, 4) != kOurJoinMarker)
        return false;
    outPackage = (inBytes[4] & kJoinReplyPackage) != 0;
    return true;
}

// ---- what a side says once

// A receiver's or an offer's (their mNoted's bits)
enum { kNotedUnexpected = 1, kNotedOther = 2, kNotedAsk = 4, kNotedMalformed = 8 };

static void EEModJoinNoteOnce(unsigned long& ioNoted, unsigned long inBit, const std::string& inText,
                              EEModJoinLink& ioLink)
{
    if ((ioNoted & inBit) != 0)
        return;
    ioNoted |= inBit;
    ioLink.Note(inText);
}

// ---- the joining player's side

EEModJoinReceiver::EEModJoinReceiver()
    : mState(kNotExpected), mID(0), mTotal(0), mDigest(0), mPieceCount(0), mPrefix(0), mAsked(0), mBegan(0),
      mLastProgress(0), mLastAsk(0), mLastEnd(0), mWait(kJoinFirstWait), mAnswerTime(0), mTimedFrom(0), mTimedTo(0),
      mTimedAt(0), mDatagrams(0), mDuplicates(0), mReasks(0), mIsTaken(false), mNoted(0)
{
}

void EEModJoinReceiver::Expect()
{
    if (this->mState == kNotExpected)
        this->mState = kExpected;
}

void EEModJoinReceiver::SendAsk(unsigned char inKind, unsigned char inStatus, uint32_t inFrom, uint32_t inTo,
                                uint32_t inNow, EEModJoinLink& ioLink)
{
    EEModJoinAsk theAsk;
    theAsk.mKind = inKind;
    theAsk.mStatus = inStatus;
    theAsk.mID = this->mID;
    theAsk.mFrom = inFrom;
    theAsk.mTo = inTo;
    unsigned char theDatagram[kJoinAskSize];
    EEModMakeJoinAsk(theDatagram, theAsk);
    // (one that does not go is as one lost: the wait asks again)
    ioLink.Send(theDatagram, kJoinAskSize);
    if (inKind == kJoinEnd)
        this->mLastEnd = inNow;
    else
        this->mLastAsk = inNow;
}

void EEModJoinReceiver::TakeDatagram(const unsigned char* inDatagram, unsigned long inSize, uint32_t inNow,
                                     EEModJoinLink& ioLink)
{
    EEModJoinData theData;
    if (EEModParseJoinData(inDatagram, inSize, theData))
        this->TakeData(theData, inNow, ioLink);
    else
        EEModJoinNoteOnce(this->mNoted, kNotedMalformed,
                          "a malformed piece of " + std::to_string(inSize) + " bytes dropped", ioLink);
}

bool EEModJoinReceiver::TakeData(const EEModJoinData& inData, uint32_t inNow, EEModJoinLink& ioLink)
{
    this->mDatagrams++;
    if (this->mState == kNotExpected) {
        EEModJoinNoteOnce(this->mNoted, kNotedUnexpected, "a package came but none was expected: dropped", ioLink);
        return false;
    }
    if (this->mState == kWhole || this->mState == kFailed) {
        // (the host did not hear the END: it goes again, at most once a wait)
        if (inData.mID == this->mID && inNow - this->mLastEnd >= this->mWait)
            this->SendAsk(kJoinEnd, this->mState == kWhole ? 0 : 1, 0, 0, inNow, ioLink);
        return false;
    }
    if (this->mState == kExpected) {
        // (its first piece says what the package is: every other must say the same)
        this->mID = inData.mID;
        this->mTotal = inData.mTotal;
        this->mDigest = inData.mDigest;
        this->mPieceCount = EEModJoinPieceCount(inData.mTotal);
        this->mBytes.assign(inData.mTotal, '\0');
        this->mHave.assign(this->mPieceCount, false);
        this->mAskedAt.assign(this->mPieceCount, this->mLastAsk);
        this->mState = kReceiving;
        this->mBegan = this->mLastProgress = this->mLastAsk = inNow;
        ioLink.Note("began: " + std::to_string(this->mTotal) + " bytes in " + std::to_string(this->mPieceCount) +
                    " pieces, id " + EEModJoinHex(this->mID));
    } else if (inData.mID != this->mID || inData.mTotal != this->mTotal || inData.mDigest != this->mDigest) {
        EEModJoinNoteOnce(this->mNoted, kNotedOther, "a piece of another package dropped", ioLink);
        return false;
    }
    const bool theIsNew = !this->mHave[inData.mPiece];
    if (theIsNew) {
        // (EEModParseJoinData checked the piece and its length against this total)
        memcpy(&this->mBytes[(size_t)inData.mPiece * kJoinPiece], inData.mBytes, inData.mSize);
        this->mHave[inData.mPiece] = true;
        this->mLastProgress = inNow;
        while (this->mPrefix < this->mPieceCount && this->mHave[this->mPrefix])
            this->mPrefix++;
        // (the time an answer takes, from the first answer to an ask that went once: Karn's rule)
        if (inData.mPiece >= this->mTimedFrom && inData.mPiece < this->mTimedTo) {
            const uint32_t theTime = std::max<uint32_t>(inNow - this->mTimedAt, 1);
            this->mAnswerTime = this->mAnswerTime == 0 ? theTime : (7 * this->mAnswerTime + theTime) / 8;
            this->mTimedTo = this->mTimedFrom;
        }
        this->mWait = this->mAnswerTime == 0
                          ? kJoinFirstWait
                          : std::min(std::max(2 * this->mAnswerTime, kJoinShortestWait), kJoinLongestWait);
    } else
        this->mDuplicates++;
    this->Pump(inNow, ioLink);
    return theIsNew;
}

void EEModJoinReceiver::Pump(uint32_t inNow, EEModJoinLink& ioLink)
{
    if (this->mState == kExpected) {
        // (the first piece, of the id 0: the host sends nothing unasked. Asked again every kJoinFirstWait until it
        // comes, a datagram of 16 bytes; timed only while it went once)
        if (this->mAsked != 0 && inNow - this->mLastAsk < kJoinFirstWait)
            return;
        if (this->mAsked == 0) {
            this->mTimedFrom = 0;
            this->mTimedTo = 1;
            this->mTimedAt = inNow;
        } else {
            this->mTimedTo = this->mTimedFrom;
            this->mReasks++;
        }
        this->SendAsk(kJoinRequest, 0, 0, 1, inNow, ioLink);
        this->mAsked = 1;
        return;
    }
    if (this->mState != kReceiving)
        return;
    if (this->mPrefix == this->mPieceCount) {
        const bool theIsRight = EEModSyncDigest(this->mBytes.data(), this->mBytes.size()) == this->mDigest;
        if (theIsRight) {
            this->mState = kWhole;
            ioLink.Note("whole in " + std::to_string(inNow - this->mBegan) + " ms, " +
                        std::to_string(this->mDatagrams) + " datagrams, " + std::to_string(this->mDuplicates) +
                        " duplicates, " + std::to_string(this->mReasks) + " asked again");
        } else {
            this->mState = kFailed;
            this->mProblem = "the host's package is not what it said";
            std::string().swap(this->mBytes);
            ioLink.Note(this->mProblem);
        }
        std::vector<bool>().swap(this->mHave);
        std::vector<uint32_t>().swap(this->mAskedAt);
        this->SendAsk(kJoinEnd, theIsRight ? 0 : 1, 0, 0, inNow, ioLink);
        return;
    }
    if (this->mAsked < this->mPrefix)
        this->mAsked = this->mPrefix;
    // (new pieces once a batch of the window is free: mAsked is never past the window, mPrefix + kJoinWindow)
    if (this->mAsked < this->mPieceCount && this->mPrefix + kJoinWindow - this->mAsked >= kJoinAskBatch) {
        const uint32_t theTo = std::min(this->mPrefix + kJoinWindow, this->mPieceCount);
        if (this->mTimedTo == this->mTimedFrom) {
            this->mTimedFrom = this->mAsked;
            this->mTimedTo = theTo;
            this->mTimedAt = inNow;
        }
        this->SendAsk(kJoinRequest, 0, this->mAsked, theTo, inNow, ioLink);
        for (uint32_t p = this->mAsked; p < theTo; p++)
            this->mAskedAt[p] = inNow;
        this->mAsked = theTo;
    }
    // (each run of the pieces asked for a wait ago and not here asked for again, so a piece that only comes late is
    // never asked for twice within a wait)
    bool theIsAgain = false;
    const uint32_t theEnd = std::min(this->mAsked, this->mPrefix + kJoinWindow);
    for (uint32_t theFrom = this->mPrefix; theFrom < theEnd;) {
        if (this->mHave[theFrom] || inNow - this->mAskedAt[theFrom] < this->mWait) {
            theFrom++;
            continue;
        }
        uint32_t theTo = theFrom + 1;
        while (theTo < theEnd && !this->mHave[theTo] && inNow - this->mAskedAt[theTo] >= this->mWait)
            theTo++;
        this->SendAsk(kJoinRequest, 0, theFrom, theTo, inNow, ioLink);
        for (uint32_t p = theFrom; p < theTo; p++)
            this->mAskedAt[p] = inNow;
        this->mReasks++;
        theIsAgain = true;
        theFrom = theTo;
    }
    if (!theIsAgain)
        return;
    // (an answer now may be to either ask: none is timed)
    this->mTimedTo = this->mTimedFrom;
    this->mWait = std::min(2 * this->mWait, kJoinLongestWait);
}

std::string EEModJoinReceiver::GetWaitEnd(uint32_t inNow, uint32_t inStart) const
{
    if (this->mState == kFailed)
        return this->mProblem;
    if (this->mState != kExpected && this->mState != kReceiving)
        return std::string();
    const uint32_t theWaited = inNow - inStart;
    const uint32_t theQuiet = inNow - this->mLastProgress;
    const uint32_t theIdle = this->mState == kReceiving && theQuiet < theWaited ? theQuiet : theWaited;
    if (theIdle >= kJoinAwaitStall)
        return this->mState == kExpected ? "the host's package did not come" : "the host's package stopped coming";
    if (theWaited >= kJoinAwaitLimit)
        return "the host's package took too long";
    return std::string();
}

std::string EEModJoinReceiver::TakePackage()
{
    std::string thePackage;
    if (this->mState == kWhole && !this->mIsTaken)
        thePackage.swap(this->mBytes);
    this->mIsTaken = true;
    return thePackage;
}

// ---- the host's side

EEModJoinOffer::EEModJoinOffer(const std::string& inName, uint32_t inID, const std::string& inPackage, uint32_t inNow)
    : mName(inName), mID(inID), mDigest(EEModSyncDigest(inPackage.data(), inPackage.size())), mPackage(inPackage),
      mPieceCount(EEModJoinPieceCount((uint32_t)inPackage.size())), mBegan(inNow), mLastHeard(inNow), mServed(0),
      mIsDone(false), mNoted(0)
{
}

bool EEModJoinOffer::SendPiece(uint32_t inPiece, EEModJoinLink& ioLink)
{
    // (writable: the engine enciphers a datagram in place)
    unsigned char theDatagram[kJoinLongestDatagram];
    const unsigned long theSize = EEModMakeJoinData(theDatagram, this->mID, this->mDigest, this->mPackage, inPiece);
    if (!ioLink.Send(theDatagram, theSize))
        return false;
    this->mServed++;
    return true;
}

void EEModJoinOffer::OnAsk(const EEModJoinAsk& inAsk, uint32_t inNow, EEModJoinLink& ioLink)
{
    if (this->mIsDone)
        return;
    const char* theWhy = NULL;
    // (the id 0 asks for the first piece alone: who does not know the id gets one datagram per ask, never a window
    // of them, so a forged source address cannot turn the host into a loud echo)
    if (inAsk.mID != this->mID && (inAsk.mID != 0 || inAsk.mKind != kJoinRequest))
        theWhy = "an ask for another package dropped";
    else if (inAsk.mID == 0 && (inAsk.mFrom != 0 || inAsk.mTo != 1))
        theWhy = "a first ask for more than the first piece dropped";
    else if (inAsk.mKind == kJoinRequest && (inAsk.mTo > this->mPieceCount || inAsk.mTo - inAsk.mFrom > kJoinWindow))
        theWhy = "an ask past the package or the window dropped";
    if (theWhy != NULL) {
        EEModJoinNoteOnce(this->mNoted, kNotedAsk, theWhy, ioLink);
        return;
    }
    this->mLastHeard = inNow;
    if (inAsk.mKind == kJoinEnd) {
        this->mIsDone = true;
        this->mWhy = std::string(inAsk.mStatus == 0 ? "has it all" : "failed (his reason is in his own log)") +
                     " after " + std::to_string(inNow - this->mBegan) + " ms, " + std::to_string(this->mServed) +
                     " datagrams served";
        return;
    }
    for (uint32_t thePiece = inAsk.mFrom; thePiece < inAsk.mTo; thePiece++) {
        // (one that would block, and the rest: he asks again)
        if (!this->SendPiece(thePiece, ioLink))
            break;
    }
    if (this->mServed > this->GetBudget()) {
        this->mIsDone = true;
        this->mWhy = "served past its budget of " + std::to_string(this->GetBudget()) + " datagrams: dropped";
    }
}

// ---- TEST ONLY: the package over a channel of its own

// A datagram on its way
struct EEModJoinFlight {
    bool mIsToHost;
    std::string mBytes;
};

class EEModJoinTestLink : public EEModJoinLink {
public:
    EEModJoinTestLink(const EEModJoinChannel& inChannel, const uint32_t& inNow, uint32_t& ioRandom,
                      std::multimap<uint32_t, EEModJoinFlight>& ioFlights, std::vector<std::string>& ioNotes,
                      bool inIsToHost, const char* inSide)
        : mChannel(inChannel), mNow(inNow), mRandom(ioRandom), mFlights(ioFlights), mNotes(ioNotes),
          mIsToHost(inIsToHost), mSide(inSide)
    {
    }
    virtual bool Send(unsigned char* ioDatagram, unsigned long inSize)
    {
        // (a datagram lost on the way went, as far as its sender can tell)
        if (this->Next() % 100 < this->mChannel.mLoss)
            return true;
        const int theCopies = this->Next() % 100 < this->mChannel.mRepeat ? 2 : 1;
        for (int i = 0; i < theCopies; i++) {
            EEModJoinFlight theFlight;
            theFlight.mIsToHost = this->mIsToHost;
            theFlight.mBytes.assign((const char*)ioDatagram, inSize);
            const uint32_t theJitter = this->mChannel.mJitter == 0 ? 0 : this->Next() % (this->mChannel.mJitter + 1);
            this->mFlights.insert(std::make_pair(this->mNow + this->mChannel.mDelay + theJitter, theFlight));
        }
        return true;
    }
    virtual void Note(const std::string& inText) { this->mNotes.push_back(std::string(this->mSide) + ": " + inText); }

private:
    uint32_t Next()
    {
        this->mRandom ^= this->mRandom << 13;
        this->mRandom ^= this->mRandom >> 17;
        this->mRandom ^= this->mRandom << 5;
        return this->mRandom;
    }
    const EEModJoinChannel& mChannel;
    const uint32_t& mNow;
    uint32_t& mRandom;
    std::multimap<uint32_t, EEModJoinFlight>& mFlights;
    std::vector<std::string>& mNotes;
    bool mIsToHost;
    const char* mSide;
};

void EEModJoinSimulate(const std::string& inPackage, const EEModJoinChannel& inChannel, EEModJoinRun& outRun)
{
    outRun = EEModJoinRun();
    uint32_t theNow = 0;
    uint32_t theRandom = inChannel.mSeed != 0 ? inChannel.mSeed : 1;
    std::multimap<uint32_t, EEModJoinFlight> theFlights;
    EEModJoinTestLink theHost(inChannel, theNow, theRandom, theFlights, outRun.mNotes, false, "host");
    EEModJoinTestLink thePlayer(inChannel, theNow, theRandom, theFlights, outRun.mNotes, true, "player");
    outRun.mOffer = EEModJoinOffer("player", 0x0e64d00d, inPackage, 0);
    outRun.mReceiver.Expect();
    outRun.mTime = inChannel.mLimit;
    bool theIsOver = false;
    uint32_t theOverAt = 0;
    for (theNow = 0; theNow <= inChannel.mLimit; theNow += 10) {
        // (the datagrams due, in the order they come)
        while (!theFlights.empty() && theFlights.begin()->first <= theNow) {
            const EEModJoinFlight theFlight = theFlights.begin()->second;
            theFlights.erase(theFlights.begin());
            const unsigned char* theBytes = (const unsigned char*)theFlight.mBytes.data();
            const unsigned long theSize = (unsigned long)theFlight.mBytes.size();
            if (theFlight.mIsToHost) {
                EEModJoinAsk theAsk;
                if (EEModParseJoinAsk(theBytes, theSize, theAsk)) {
                    outRun.mOffer.OnAsk(theAsk, theNow, theHost);
                    outRun.mIsEndHeard = outRun.mIsEndHeard || (theAsk.mKind == kJoinEnd && outRun.mOffer.mIsDone);
                }
            } else if (theBytes[1] == kJoinDataType)
                outRun.mReceiver.TakeDatagram(theBytes, theSize, theNow, thePlayer);
            else
                outRun.mReceiver.Pump(theNow, thePlayer);
        }
        // (the host's tick every 350 ms: a datagram of any kind but the package's, here the engine's tick's 0x26)
        if (theNow % 350 == 0) {
            unsigned char theTick[2] = {0, 0x26};
            theHost.Send(theTick, 2);
        }
        const EEModJoinReceiver::State theState = outRun.mReceiver.mState;
        const bool theIsEnded = theState == EEModJoinReceiver::kWhole || theState == EEModJoinReceiver::kFailed;
        if (theIsEnded && !theIsOver) {
            theIsOver = true;
            theOverAt = theNow;
            outRun.mTime = theNow;
        }
        // (the END heard, or a while for it to be)
        if (theIsOver && (outRun.mIsEndHeard || theNow - theOverAt >= 5000))
            break;
    }
    outRun.mPackage = outRun.mReceiver.TakePackage();
}
