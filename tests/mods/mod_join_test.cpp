// Tests of the join package's wire and its two sides (include/ee/EEModJoinWire.h,
// src/Empire Earth/Mods/EEModJoinWire.cpp), the same source on every system: built and run by
// `python -I tools/xbuild.py synctest` with EEModSync.cpp and the platform layer alone. Packages of every size that
// matters go from an offer to a receiver over the test's channel, with datagrams lost, sent twice and late, and must
// come byte for byte; then every way a stranger's datagram, settings, package or lobby answer can be wrong is fed to
// its reader, and the game's wait is ended as it should be. Prints one line per failed check and a summary;
// the exit code is the number of failed checks (capped at 100).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "ee/EEModSync.h"
#include "ee/EEModJoinWire.h"

static int sChecks;
static int sFailures;
static const char* sSection = "";

#define CHECK(c) Check((c), #c, __LINE__)

static void Check(bool inOk, const char* inText, int inLine)
{
    sChecks++;
    if (!inOk) {
        sFailures++;
        printf("FAIL [%s] line %d: %s\n", sSection, inLine, inText);
        fflush(stdout);
    }
}

static void Section(const char* inName)
{
    sSection = inName;
    printf("-- %s\n", inName);
    fflush(stdout);
}

// ---- a small generator of its own, the same run on every system (no rand: its sequence differs between C runtimes)

static uint64_t sRandom = 0x9E3779B97F4A7C15ull;
static uint32_t Random()
{
    sRandom ^= sRandom << 13;
    sRandom ^= sRandom >> 7;
    sRandom ^= sRandom << 17;
    return (uint32_t)sRandom;
}

static std::string RandomBytes(size_t inSize)
{
    std::string theBytes(inSize, '\0');
    for (size_t i = 0; i < inSize; i++)
        theBytes[i] = (char)Random();
    return theBytes;
}

static void Put32(unsigned char* outBytes, uint32_t inValue)
{
    for (int i = 0; i < 4; i++)
        outBytes[i] = (unsigned char)(inValue >> (8 * i));
}

static void Put16(unsigned char* outBytes, uint32_t inValue)
{
    outBytes[0] = (unsigned char)inValue;
    outBytes[1] = (unsigned char)(inValue >> 8);
}

// A link that keeps what it is given
class TestLink : public EEModJoinLink {
public:
    virtual bool Send(unsigned char* ioDatagram, unsigned long inSize)
    {
        mSent.push_back(std::string((const char*)ioDatagram, inSize));
        return true;
    }
    virtual void Note(const std::string& inText) { mNotes.push_back(inText); }
    // The last datagram sent, read as an ask -> false when it is not one
    bool LastAsk(EEModJoinAsk& outAsk) const
    {
        return !mSent.empty() &&
               EEModParseJoinAsk((const unsigned char*)mSent.back().data(), (unsigned long)mSent.back().size(), outAsk);
    }
    std::vector<std::string> mSent;
    std::vector<std::string> mNotes;
};

// ---- the datagrams

static bool ParseData(const unsigned char* inBytes, unsigned long inSize)
{
    EEModJoinData theData;
    return EEModParseJoinData(inBytes, inSize, theData);
}

static void TestData()
{
    Section("DATA");
    const std::string thePackage = RandomBytes(3 * kJoinPiece + 7);
    const uint64_t theDigest = EEModSyncDigest(thePackage.data(), thePackage.size());
    CHECK(EEModJoinPieceCount((uint32_t)thePackage.size()) == 4);
    CHECK(EEModJoinPieceCount(kJoinPiece) == 1);
    CHECK(EEModJoinPieceCount(kJoinPiece + 1) == 2);
    CHECK(EEModJoinPieceCount((uint32_t)kLongestJoinPackage) == (kLongestJoinPackage + kJoinPiece - 1) / kJoinPiece);
    unsigned char theDatagram[kJoinLongestDatagram + 64];
    for (uint32_t p = 0; p < 4; p++) {
        const unsigned long theSize = EEModMakeJoinData(theDatagram, 0x1234, theDigest, thePackage, p);
        CHECK(theSize == kJoinDataHeader + (p < 3 ? kJoinPiece : 7));
        CHECK(theSize <= kJoinLongestDatagram);
        EEModJoinData theData;
        CHECK(EEModParseJoinData(theDatagram, theSize, theData));
        CHECK(theData.mID == 0x1234 && theData.mTotal == thePackage.size() && theData.mDigest == theDigest);
        CHECK(theData.mPiece == p && theData.mBytes == theDatagram + kJoinDataHeader);
        const std::string theBytes((const char*)theData.mBytes, theData.mSize);
        CHECK(theBytes == thePackage.substr(p * kJoinPiece, theData.mSize));
    }
    // (a full piece: the longest datagram)
    unsigned long theSize = EEModMakeJoinData(theDatagram, 0x1234, theDigest, thePackage, 0);
    CHECK(theSize == kJoinLongestDatagram);
    // (cut short, or longer than the buffer: never read)
    CHECK(!ParseData(theDatagram, kJoinDataHeader - 1));
    CHECK(!ParseData(theDatagram, 0));
    CHECK(!ParseData(theDatagram, kJoinLongestDatagram + 1));
    CHECK(!ParseData(theDatagram, theSize - 1));
    // (a length that is not what came)
    unsigned char theCopy[kJoinLongestDatagram + 64];
    memcpy(theCopy, theDatagram, sizeof(theCopy));
    Put16(theCopy + 24, kJoinPiece - 1);
    CHECK(!ParseData(theCopy, theSize));
    Put16(theCopy + 24, kJoinPiece + 1);
    CHECK(!ParseData(theCopy, theSize));
    // (no bytes)
    theSize = EEModMakeJoinData(theDatagram, 0x1234, theDigest, thePackage, 4);
    CHECK(theSize == kJoinDataHeader);
    CHECK(!ParseData(theDatagram, theSize));
    // (the last piece's length against the total)
    theSize = EEModMakeJoinData(theDatagram, 0x1234, theDigest, thePackage, 3);
    memcpy(theCopy, theDatagram, sizeof(theCopy));
    Put32(theCopy + 8, (uint32_t)thePackage.size() + 1);
    CHECK(!ParseData(theCopy, theSize));
    // (a piece that is not one of the package's)
    memcpy(theCopy, theDatagram, sizeof(theCopy));
    Put32(theCopy + 20, 4);
    CHECK(!ParseData(theCopy, theSize));
    Put32(theCopy + 20, 0xffffffff);
    CHECK(!ParseData(theCopy, theSize));
    // (a full piece said to be the last one, which is short)
    theSize = EEModMakeJoinData(theDatagram, 0x1234, theDigest, thePackage, 0);
    memcpy(theCopy, theDatagram, sizeof(theCopy));
    Put32(theCopy + 20, 3);
    CHECK(!ParseData(theCopy, theSize));
    // (totals and ids)
    const uint32_t theTotals[] = {0, 9, (uint32_t)kLongestJoinPackage + 1, 0xffffffff};
    for (size_t i = 0; i < sizeof(theTotals) / sizeof(theTotals[0]); i++) {
        memcpy(theCopy, theDatagram, sizeof(theCopy));
        Put32(theCopy + 8, theTotals[i]);
        CHECK(!ParseData(theCopy, theSize));
    }
    memcpy(theCopy, theDatagram, sizeof(theCopy));
    Put32(theCopy + 8, (uint32_t)kLongestJoinPackage);
    CHECK(ParseData(theCopy, theSize));
    memcpy(theCopy, theDatagram, sizeof(theCopy));
    Put32(theCopy + 4, 0);
    CHECK(!ParseData(theCopy, theSize));
    // (the kind's bytes)
    for (int b = 1; b <= 3; b++) {
        memcpy(theCopy, theDatagram, sizeof(theCopy));
        theCopy[b] ^= 0x40;
        CHECK(!ParseData(theCopy, theSize));
    }
    // (byte 0 is the engine's)
    memcpy(theCopy, theDatagram, sizeof(theCopy));
    theCopy[0] = 0x5a;
    CHECK(ParseData(theCopy, theSize));
    // (the shortest package: one piece of 10 bytes)
    const std::string theSmall = RandomBytes(kShortestJoinPackage);
    theSize = EEModMakeJoinData(theDatagram, 7, 0, theSmall, 0);
    CHECK(ParseData(theDatagram, theSize));
    // (random bytes are never taken past what came: run under AddressSanitizer by the fuzzer, here only not wrong)
    for (int i = 0; i < 20000; i++) {
        const unsigned long theLength = Random() % (kJoinLongestDatagram + 2);
        std::vector<unsigned char> theBytes(theLength + 1);
        for (unsigned long k = 0; k < theLength; k++)
            theBytes[k] = (unsigned char)Random();
        if (theLength > 3) {
            theBytes[1] = kJoinDataType;
            theBytes[2] = kJoinData;
            theBytes[3] = 0;
        }
        EEModJoinData theData;
        if (EEModParseJoinData(&theBytes[0], theLength, theData)) {
            CHECK(theData.mSize + kJoinDataHeader == theLength);
            CHECK((uint64_t)theData.mPiece * kJoinPiece + theData.mSize <= theData.mTotal);
        }
    }
}

static void TestAsks()
{
    Section("REQUEST and END");
    EEModJoinAsk theAsk;
    theAsk.mKind = kJoinRequest;
    theAsk.mID = 0xdeadbeef;
    theAsk.mFrom = 3;
    theAsk.mTo = 33;
    unsigned char theDatagram[kJoinAskSize + 4];
    memset(theDatagram, 0, sizeof(theDatagram));
    EEModMakeJoinAsk(theDatagram, theAsk);
    EEModJoinAsk theBack;
    CHECK(EEModParseJoinAsk(theDatagram, kJoinAskSize, theBack));
    CHECK(theBack.mKind == kJoinRequest && theBack.mStatus == 0 && theBack.mID == 0xdeadbeef);
    CHECK(theBack.mFrom == 3 && theBack.mTo == 33);
    CHECK(!EEModParseJoinAsk(theDatagram, kJoinAskSize - 1, theBack));
    CHECK(!EEModParseJoinAsk(theDatagram, kJoinAskSize + 1, theBack));
    // (an empty range, or one backwards)
    theAsk.mFrom = 33;
    EEModMakeJoinAsk(theDatagram, theAsk);
    CHECK(!EEModParseJoinAsk(theDatagram, kJoinAskSize, theBack));
    theAsk.mFrom = 34;
    EEModMakeJoinAsk(theDatagram, theAsk);
    CHECK(!EEModParseJoinAsk(theDatagram, kJoinAskSize, theBack));
    // (a REQUEST with a status, a kind no ask has)
    theAsk.mFrom = 3;
    theAsk.mStatus = 1;
    EEModMakeJoinAsk(theDatagram, theAsk);
    CHECK(!EEModParseJoinAsk(theDatagram, kJoinAskSize, theBack));
    theAsk.mStatus = 0;
    const unsigned char theKinds[] = {0, kJoinData, 4, 0xff};
    for (size_t i = 0; i < sizeof(theKinds); i++) {
        theAsk.mKind = theKinds[i];
        EEModMakeJoinAsk(theDatagram, theAsk);
        CHECK(!EEModParseJoinAsk(theDatagram, kJoinAskSize, theBack));
    }
    // (END: status 0 or 1, its range not read)
    theAsk.mKind = kJoinEnd;
    theAsk.mFrom = 9;
    theAsk.mTo = 2;
    for (unsigned char s = 0; s < 4; s++) {
        theAsk.mStatus = s;
        EEModMakeJoinAsk(theDatagram, theAsk);
        CHECK(EEModParseJoinAsk(theDatagram, kJoinAskSize, theBack) == (s <= 1));
    }
    // (not an ask's type)
    theAsk.mStatus = 0;
    EEModMakeJoinAsk(theDatagram, theAsk);
    theDatagram[1] = kJoinDataType;
    CHECK(!EEModParseJoinAsk(theDatagram, kJoinAskSize, theBack));
}

// ---- the host's side against asks a stranger could send

static void TestOffer()
{
    Section("the host's side");
    const std::string thePackage = RandomBytes(100 * kJoinPiece);   // 100 pieces
    EEModJoinOffer theOffer("p", 0x51, thePackage, 1000);
    CHECK(theOffer.mPieceCount == 100);
    CHECK(theOffer.mDigest == EEModSyncDigest(thePackage.data(), thePackage.size()));
    // (asks a stranger could send: none is served, and none makes it done)
    EEModJoinOffer theServed("p", 0x51, thePackage, 0);
    TestLink theServedLink;
    EEModJoinAsk theAsk;
    theAsk.mKind = kJoinRequest;
    theAsk.mID = 0x52;   // another package's
    theAsk.mFrom = 0;
    theAsk.mTo = 10;
    theServed.OnAsk(theAsk, 10, theServedLink);
    theAsk.mID = 0x51;
    theAsk.mTo = 101;    // past the package
    theServed.OnAsk(theAsk, 10, theServedLink);
    theAsk.mFrom = 0;
    theAsk.mTo = kJoinWindow + 1;   // past the window
    theServed.OnAsk(theAsk, 10, theServedLink);
    theAsk.mID = 0;
    theServed.OnAsk(theAsk, 10, theServedLink);   // the first ask's id, past the window
    theAsk.mKind = kJoinEnd;
    theAsk.mID = 0x50;   // another package's END
    theServed.OnAsk(theAsk, 10, theServedLink);
    theAsk.mID = 0;      // an END of the first ask's id
    theServed.OnAsk(theAsk, 10, theServedLink);
    CHECK(theServedLink.mSent.empty() && !theServed.mIsDone);
    CHECK(theServedLink.mNotes.size() == 1);   // (said once)
    // (the player's first ask, of the id 0: the first piece, of the package's own id)
    theAsk.mKind = kJoinRequest;
    theAsk.mID = 0;
    theAsk.mFrom = 0;
    theAsk.mTo = 1;
    theServed.OnAsk(theAsk, 15, theServedLink);
    CHECK(theServedLink.mSent.size() == 1 && theServed.mLastHeard == 15);
    EEModJoinData theData;
    CHECK(EEModParseJoinData((const unsigned char*)theServedLink.mSent.back().data(),
                             (unsigned long)theServedLink.mSent.back().size(), theData));
    CHECK(theData.mID == 0x51 && theData.mPiece == 0);
    // (the id 0 for more than the first piece, or another piece: nothing sent; said once already, above)
    const size_t theNotesBefore = theServedLink.mNotes.size();
    theAsk.mTo = kJoinWindow;
    theServed.OnAsk(theAsk, 16, theServedLink);
    theAsk.mFrom = 1;
    theAsk.mTo = 2;
    theServed.OnAsk(theAsk, 17, theServedLink);
    CHECK(theServedLink.mSent.size() == 1 && theServed.mLastHeard == 15);
    CHECK(theServedLink.mNotes.size() == theNotesBefore);
    // (a full window, then the last pieces)
    theAsk.mID = 0x51;
    theAsk.mFrom = 0;
    theAsk.mTo = kJoinWindow;
    theServed.OnAsk(theAsk, 20, theServedLink);
    CHECK(theServedLink.mSent.size() == 1 + kJoinWindow);
    theAsk.mFrom = 99;
    theAsk.mTo = 100;
    theServed.OnAsk(theAsk, 20, theServedLink);
    CHECK(theServedLink.mSent.size() == 1 + kJoinWindow + 1);
    CHECK(EEModParseJoinData((const unsigned char*)theServedLink.mSent.back().data(),
                             (unsigned long)theServedLink.mSent.back().size(), theData));
    CHECK(theData.mPiece == 99);
    // (a player who asks for ever: dropped at its budget)
    theAsk.mFrom = 0;
    theAsk.mTo = kJoinWindow;
    for (int i = 0; i < 1000 && !theServed.mIsDone; i++)
        theServed.OnAsk(theAsk, 30, theServedLink);
    CHECK(theServed.mIsDone);
    CHECK(theServed.mServed <= theServed.GetBudget() + kJoinWindow);
    // (an END: done)
    EEModJoinOffer theEnded("p", 0x51, thePackage, 0);
    TestLink theEndedLink;
    theAsk.mKind = kJoinEnd;
    theAsk.mStatus = 0;
    theAsk.mID = 0x51;
    theEnded.OnAsk(theAsk, 40, theEndedLink);
    CHECK(theEnded.mIsDone && theEnded.mWhy.find("has it all") == 0);
    theAsk.mKind = kJoinRequest;
    theAsk.mFrom = 0;
    theAsk.mTo = 1;
    theEnded.OnAsk(theAsk, 50, theEndedLink);
    CHECK(theEndedLink.mSent.empty());
}

// ---- the joining player's side against datagrams a stranger could send

static void Feed(EEModJoinReceiver& ioReceiver, uint32_t inID, uint64_t inDigest, const std::string& inPackage,
                 uint32_t inPiece, uint32_t inNow, EEModJoinLink& ioLink)
{
    unsigned char theDatagram[kJoinLongestDatagram];
    const unsigned long theSize = EEModMakeJoinData(theDatagram, inID, inDigest, inPackage, inPiece);
    EEModJoinData theData;
    const bool theIsParsed = EEModParseJoinData(theDatagram, theSize, theData);
    CHECK(theIsParsed);   // (every caller feeds a piece inside its package)
    if (theIsParsed)
        ioReceiver.TakeData(theData, inNow, ioLink);
}

static void TestReceiver()
{
    Section("the joining player's side");
    const std::string thePackage = RandomBytes(40 * kJoinPiece + 3);   // 41 pieces
    const uint64_t theDigest = EEModSyncDigest(thePackage.data(), thePackage.size());
    // (none expected: dropped, nothing sent)
    {
        EEModJoinReceiver theReceiver;
        TestLink theLink;
        Feed(theReceiver, 9, theDigest, thePackage, 0, 0, theLink);
        CHECK(theReceiver.mState == EEModJoinReceiver::kNotExpected && theLink.mSent.empty());
        CHECK(theReceiver.mBytes.empty());
    }
    // (the first piece says what the package is; another package's pieces are dropped, its total, id or digest)
    {
        EEModJoinReceiver theReceiver;
        theReceiver.Expect();
        TestLink theLink;
        Feed(theReceiver, 9, theDigest, thePackage, 5, 0, theLink);
        CHECK(theReceiver.mState == EEModJoinReceiver::kReceiving && theReceiver.mID == 9);
        CHECK(theReceiver.mTotal == thePackage.size() && theReceiver.mPieceCount == 41);
        EEModJoinAsk theAsk;
        CHECK(theLink.LastAsk(theAsk) && theAsk.mKind == kJoinRequest);
        CHECK(theAsk.mFrom == 0 && theAsk.mTo == kJoinWindow);
        const std::string theOther = thePackage + "xyz";
        const size_t theSent = theLink.mSent.size();
        Feed(theReceiver, 10, theDigest, thePackage, 1, 10, theLink);        // another id
        Feed(theReceiver, 9, theDigest, theOther, 1, 10, theLink);           // another total
        Feed(theReceiver, 9, theDigest ^ 1, thePackage, 1, 10, theLink);     // another digest
        CHECK(!theReceiver.mHave[1] && theLink.mSent.size() == theSent);
        // (the rest, each piece twice and backwards)
        for (uint32_t p = 41; p-- > 0;) {
            Feed(theReceiver, 9, theDigest, thePackage, p, 20, theLink);
            Feed(theReceiver, 9, theDigest, thePackage, p, 20, theLink);
        }
        CHECK(theReceiver.mState == EEModJoinReceiver::kWhole);
        CHECK(theLink.LastAsk(theAsk) && theAsk.mKind == kJoinEnd && theAsk.mStatus == 0 && theAsk.mID == 9);
        CHECK(theReceiver.mDuplicates >= 41);
        // (a piece after: the END again, at most once a wait)
        const size_t theEnds = theLink.mSent.size();
        Feed(theReceiver, 9, theDigest, thePackage, 3, 21, theLink);
        CHECK(theLink.mSent.size() == theEnds);
        Feed(theReceiver, 9, theDigest, thePackage, 3, 20 + theReceiver.mWait, theLink);
        CHECK(theLink.mSent.size() == theEnds + 1 && theLink.LastAsk(theAsk) && theAsk.mKind == kJoinEnd);
        Feed(theReceiver, 10, theDigest, thePackage, 3, 100000, theLink);   // another package's
        CHECK(theLink.mSent.size() == theEnds + 1);
        const std::string theTaken = theReceiver.TakePackage();
        CHECK(theTaken == thePackage);
        CHECK(theReceiver.TakePackage().empty());
    }
    // (every piece, but not what its digest said: failed, and said so)
    {
        EEModJoinReceiver theReceiver;
        theReceiver.Expect();
        TestLink theLink;
        for (uint32_t p = 0; p < 41; p++)
            Feed(theReceiver, 9, theDigest ^ 0x100, thePackage, p, p, theLink);
        CHECK(theReceiver.mState == EEModJoinReceiver::kFailed && !theReceiver.mProblem.empty());
        EEModJoinAsk theAsk;
        CHECK(theLink.LastAsk(theAsk) && theAsk.mKind == kJoinEnd && theAsk.mStatus == 1);
        CHECK(theReceiver.TakePackage().empty());
    }
    // (a wait after they were asked for, the pieces not here asked for again, each run within the window, and not
    // again within a wait, while other pieces come or not)
    {
        EEModJoinReceiver theReceiver;
        theReceiver.Expect();
        TestLink theLink;
        Feed(theReceiver, 9, theDigest, thePackage, 0, 0, theLink);
        for (uint32_t p = 1; p < kJoinWindow; p++) {
            if (p != 3 && p != 7 && p != 8)
                Feed(theReceiver, 9, theDigest, thePackage, p, 10, theLink);
        }
        const size_t theSent = theLink.mSent.size();
        theReceiver.Pump(theReceiver.mWait - 1, theLink);
        CHECK(theLink.mSent.size() == theSent);
        const uint32_t theAgainAt = theReceiver.mWait + 50;
        theReceiver.Pump(theAgainAt, theLink);
        CHECK(theLink.mSent.size() >= theSent + 2);
        const size_t theAgain = theLink.mSent.size();
        Feed(theReceiver, 9, theDigest, thePackage, 1, theAgainAt + 1, theLink);
        theReceiver.Pump(theAgainAt + 2, theLink);
        CHECK(theLink.mSent.size() == theAgain);
        bool theAsked3 = false, theAsked78 = false;
        for (size_t i = theSent; i < theLink.mSent.size(); i++) {
            EEModJoinAsk theAsk;
            const std::string& theBytes = theLink.mSent[i];
            if (!EEModParseJoinAsk((const unsigned char*)theBytes.data(), (unsigned long)theBytes.size(), theAsk))
                continue;
            theAsked3 = theAsked3 || (theAsk.mFrom == 3 && theAsk.mTo == 4);
            theAsked78 = theAsked78 || (theAsk.mFrom == 7 && theAsk.mTo == 9);
            CHECK(theAsk.mTo - theAsk.mFrom <= kJoinWindow && theAsk.mTo <= 41);
        }
        CHECK(theAsked3 && theAsked78);
        CHECK(theReceiver.mReasks >= 2);
    }
    // (the first piece asked for, of the id 0, again every kJoinFirstWait; then the window kept full, a batch at a
    // time)
    {
        EEModJoinReceiver theReceiver;
        TestLink theLink;
        theReceiver.Pump(0, theLink);
        CHECK(theLink.mSent.empty());   // (none expected: nothing asked)
        theReceiver.Expect();
        theReceiver.Pump(0, theLink);
        EEModJoinAsk theAsk;
        CHECK(theLink.mSent.size() == 1 && theLink.LastAsk(theAsk));
        CHECK(theAsk.mKind == kJoinRequest && theAsk.mID == 0 && theAsk.mFrom == 0 && theAsk.mTo == 1);
        theReceiver.Pump(kJoinFirstWait - 1, theLink);
        CHECK(theLink.mSent.size() == 1);
        uint32_t theNow = 0;
        for (int i = 0; i < 10; i++) {
            theNow += kJoinFirstWait;
            theReceiver.Pump(theNow, theLink);
            theReceiver.Pump(theNow + kJoinFirstWait - 1, theLink);
        }
        CHECK(theLink.mSent.size() == 11 && theReceiver.mReasks == 10 && theLink.LastAsk(theAsk));
        CHECK(theAsk.mID == 0 && theAsk.mFrom == 0 && theAsk.mTo == 1);
        Feed(theReceiver, 9, theDigest, thePackage, 0, theNow + 10, theLink);
        CHECK(theReceiver.mState == EEModJoinReceiver::kReceiving && theLink.LastAsk(theAsk));
        CHECK(theAsk.mID == 9 && theAsk.mFrom == 1 && theAsk.mTo == 1 + kJoinWindow);
        const size_t theSent = theLink.mSent.size();
        for (uint32_t p = 1; p < kJoinAskBatch; p++)
            Feed(theReceiver, 9, theDigest, thePackage, p, theNow + 20, theLink);
        CHECK(theLink.mSent.size() == theSent);
        Feed(theReceiver, 9, theDigest, thePackage, kJoinAskBatch, theNow + 20, theLink);
        CHECK(theLink.mSent.size() == theSent + 1 && theLink.LastAsk(theAsk));
        CHECK(theAsk.mFrom == 1 + kJoinWindow && theAsk.mTo == 1 + kJoinAskBatch + kJoinWindow);
        // (a datagram of the kind that is no DATA: dropped, said once)
        const unsigned char theBad[4] = {0, kJoinDataType, kJoinData, 0};
        theReceiver.TakeDatagram(theBad, sizeof(theBad), theNow + 30, theLink);
        theReceiver.TakeDatagram(theBad, sizeof(theBad), theNow + 30, theLink);
        CHECK(theLink.mSent.size() == theSent + 1 && theLink.mNotes.size() == 2);   // (began, and the malformed one)
    }

    Section("the wait as the game is made");
    {
        // (nothing came: kJoinAwaitStall from the wait's start)
        EEModJoinReceiver theReceiver;
        CHECK(theReceiver.GetWaitEnd(1000000, 0).empty());   // (none expected: no wait)
        theReceiver.Expect();
        CHECK(theReceiver.GetWaitEnd(5000 + kJoinAwaitStall - 1, 5000).empty());
        CHECK(theReceiver.GetWaitEnd(5000 + kJoinAwaitStall, 5000) == "the host's package did not come");
        // (it came before the wait began: the stall counts from the wait's start)
        TestLink theLink;
        Feed(theReceiver, 9, theDigest, thePackage, 0, 100, theLink);
        CHECK(theReceiver.GetWaitEnd(5000 + kJoinAwaitStall - 1, 5000).empty());
        CHECK(theReceiver.GetWaitEnd(5000 + kJoinAwaitStall, 5000) == "the host's package stopped coming");
        // (a new piece within the wait: the stall counts from it; kJoinAwaitLimit in all, whatever comes)
        uint32_t theNow = 5000;
        for (uint32_t p = 1; p < 40; p++) {
            theNow += kJoinAwaitStall - 1;
            CHECK(theReceiver.GetWaitEnd(theNow, 5000).empty() == (theNow - 5000 < kJoinAwaitLimit));
            Feed(theReceiver, 9, theDigest, thePackage, p, theNow, theLink);
        }
        CHECK(theReceiver.GetWaitEnd(theNow + 1, 5000) == "the host's package took too long");
        // (the clock's wrap)
        EEModJoinReceiver theWrapped;
        theWrapped.Expect();
        CHECK(theWrapped.GetWaitEnd(100, 0xffffff00u).empty());
        CHECK(!theWrapped.GetWaitEnd(0xffffff00u + kJoinAwaitStall, 0xffffff00u).empty());
        // (whole: no end; failed: its reason)
        Feed(theReceiver, 9, theDigest, thePackage, 40, theNow, theLink);
        CHECK(theReceiver.mState == EEModJoinReceiver::kWhole && theReceiver.GetWaitEnd(theNow, 5000).empty());
        EEModJoinReceiver theFailed;
        theFailed.Expect();
        for (uint32_t p = 0; p < 41; p++)
            Feed(theFailed, 9, theDigest ^ 1, thePackage, p, 0, theLink);
        CHECK(theFailed.mState == EEModJoinReceiver::kFailed && theFailed.GetWaitEnd(1, 0) == theFailed.mProblem);
    }
}

// ---- the settings, the package, the lobby's answer

static EEModJoinSetting Setting(const std::string& inID, const std::string& inKey, const std::string& inValue)
{
    EEModJoinSetting theSetting;
    theSetting.mModID = inID;
    theSetting.mKey = inKey;
    theSetting.mValue = inValue;
    return theSetting;
}

static bool SameSettings(const std::vector<EEModJoinSetting>& inA, const std::vector<EEModJoinSetting>& inB)
{
    if (inA.size() != inB.size())
        return false;
    for (size_t i = 0; i < inA.size(); i++) {
        if (inA[i].mModID != inB[i].mModID || inA[i].mKey != inB[i].mKey || inA[i].mValue != inB[i].mValue)
            return false;
    }
    return true;
}

static void TestSettings()
{
    Section("settings");
    std::vector<EEModJoinSetting> theSettings;
    theSettings.push_back(Setting("ageofai", "Difficulty", "3"));
    theSettings.push_back(Setting("aoc", "Empty", ""));
    theSettings.push_back(Setting(std::string(kLongestJoinName, 'm'), std::string(kLongestJoinName, 'k'),
                                  std::string(kLongestHostSettingValue, 'v')));
    std::vector<std::string> theLeftOut;
    const std::string theSection = EEModEncodeJoinSettings(theSettings, theLeftOut);
    CHECK(theLeftOut.empty());
    std::vector<EEModJoinSetting> theBack;
    std::string theWhy;
    CHECK(EEModDecodeJoinSettings(theSection, theBack, theWhy));
    CHECK(SameSettings(theSettings, theBack));
    // (none)
    const std::string theNone = EEModEncodeJoinSettings(std::vector<EEModJoinSetting>(), theLeftOut);
    CHECK(theNone.size() == 2 && EEModDecodeJoinSettings(theNone, theBack, theWhy) && theBack.empty());
    // (each limit: left out on the host's side)
    std::vector<EEModJoinSetting> theBad;
    theBad.push_back(Setting("", "k", "v"));
    theBad.push_back(Setting("m", "", "v"));
    theBad.push_back(Setting(std::string(kLongestJoinName + 1, 'm'), "k", "v"));
    theBad.push_back(Setting("m", std::string(kLongestJoinName + 1, 'k'), "v"));
    theBad.push_back(Setting("m", "k", std::string(kLongestHostSettingValue + 1, 'v')));
    theBad.push_back(Setting("m\n", "k", "v"));
    theBad.push_back(Setting("m", "k\x7f", "v"));
    theBad.push_back(Setting("m", "k", std::string("v\0w", 3)));
    theLeftOut.clear();
    const std::string theEmpty = EEModEncodeJoinSettings(theBad, theLeftOut);
    CHECK(theLeftOut.size() == theBad.size());
    CHECK(EEModDecodeJoinSettings(theEmpty, theBack, theWhy) && theBack.empty());
    // (the count and the section's size)
    std::vector<EEModJoinSetting> theMany(kMostHostSettings + 5, Setting("m", "k", "v"));
    theLeftOut.clear();
    CHECK(EEModDecodeJoinSettings(EEModEncodeJoinSettings(theMany, theLeftOut), theBack, theWhy));
    CHECK(theBack.size() == kMostHostSettings && theLeftOut.size() == 5);
    std::vector<EEModJoinSetting> theBig(8, Setting("m", "k", std::string(kLongestHostSettingValue, 'v')));
    theLeftOut.clear();
    const std::string theFull = EEModEncodeJoinSettings(theBig, theLeftOut);
    CHECK(theFull.size() <= kLongestSettingsSection && theLeftOut.size() == 5);
    CHECK(EEModDecodeJoinSettings(theFull, theBack, theWhy) && theBack.size() == 3);
    // (a stranger's sections: cut short, bytes after the end, counts and lengths made huge, names no setting has)
    for (size_t n = 0; n < theSection.size(); n++)
        CHECK(!EEModDecodeJoinSettings(theSection.substr(0, n), theBack, theWhy));
    CHECK(!EEModDecodeJoinSettings(theSection + "x", theBack, theWhy));
    CHECK(!EEModDecodeJoinSettings(std::string("\xff\xff", 2), theBack, theWhy));
    // (one setting "m" "k" "v": a u16 count, a u8 length and "m" (byte 3), a u8 length and "k", a u32 value length)
    std::string theHuge = EEModEncodeJoinSettings(std::vector<EEModJoinSetting>(1, Setting("m", "k", "v")), theLeftOut);
    Put32((unsigned char*)&theHuge[2 + 1 + 1 + 1 + 1], 0xffffffff);
    CHECK(!EEModDecodeJoinSettings(theHuge, theBack, theWhy));
    std::string theBadName =
        EEModEncodeJoinSettings(std::vector<EEModJoinSetting>(1, Setting("m", "k", "v")), theLeftOut);
    theBadName[3] = '\n';
    CHECK(!EEModDecodeJoinSettings(theBadName, theBack, theWhy));
    CHECK(!EEModDecodeJoinSettings(std::string(kLongestSettingsSection + 1, '\0'), theBack, theWhy));
    for (int i = 0; i < 20000; i++) {
        std::string theBytes = theSection.substr(0, 40 + Random() % 40);
        theBytes[Random() % theBytes.size()] = (char)Random();
        if (EEModDecodeJoinSettings(theBytes, theBack, theWhy)) {
            for (size_t k = 0; k < theBack.size(); k++)
                CHECK(theBack[k].mModID.size() <= kLongestJoinName && theBack[k].mKey.size() <= kLongestJoinName);
        }
    }

    Section("package");
    std::vector<EEModSyncedMod> theNoMods;
    const std::string theFiles = EEModSyncEncode(theNoMods, NULL);
    const std::string thePackage = EEModMakeJoinPackage(theSection, theFiles);
    std::string theSettingsBack, theFilesBack;
    CHECK(EEModSplitJoinPackage(thePackage, theSettingsBack, theFilesBack, theWhy));
    CHECK(theSettingsBack == theSection && theFilesBack == theFiles);
    const std::string theShortest = EEModMakeJoinPackage(theNone, theFiles);
    CHECK(theShortest.size() == kShortestJoinPackage);
    CHECK(EEModSplitJoinPackage(theShortest, theSettingsBack, theFilesBack, theWhy));
    const std::string theCut = theShortest.substr(0, kShortestJoinPackage - 1);
    CHECK(!EEModSplitJoinPackage(theCut, theSettingsBack, theFilesBack, theWhy));
    CHECK(!EEModSplitJoinPackage(std::string(), theSettingsBack, theFilesBack, theWhy));
    // (a settings' size past the package, past its limit, or leaving under a stream's 4 bytes)
    std::string theWrong = thePackage;
    Put32((unsigned char*)&theWrong[0], (uint32_t)thePackage.size());
    CHECK(!EEModSplitJoinPackage(theWrong, theSettingsBack, theFilesBack, theWhy));
    Put32((unsigned char*)&theWrong[0], 0xffffffff);
    CHECK(!EEModSplitJoinPackage(theWrong, theSettingsBack, theFilesBack, theWhy));
    Put32((unsigned char*)&theWrong[0], (uint32_t)thePackage.size() - 4 - 3);
    CHECK(!EEModSplitJoinPackage(theWrong, theSettingsBack, theFilesBack, theWhy));
    std::string theLong(kLongestJoinPackage + 1, '\0');
    CHECK(!EEModSplitJoinPackage(theLong, theSettingsBack, theFilesBack, theWhy));
    Put32((unsigned char*)&theLong[0], (uint32_t)kLongestSettingsSection + 1);
    theLong.resize(kLongestJoinPackage);
    CHECK(!EEModSplitJoinPackage(theLong, theSettingsBack, theFilesBack, theWhy));
    Put32((unsigned char*)&theLong[0], 0);   // (the files past their limit)
    CHECK(!EEModSplitJoinPackage(theLong, theSettingsBack, theFilesBack, theWhy));
    Put32((unsigned char*)&theLong[0], (uint32_t)kLongestSettingsSection);
    CHECK(EEModSplitJoinPackage(theLong, theSettingsBack, theFilesBack, theWhy));

    Section("the lobby's answer");
    bool thePackageComes = false;
    std::string theReply = EEModMakeJoinReply(true);
    CHECK(theReply.size() == kJoinReplySize);
    const unsigned char* theBytes = (const unsigned char*)theReply.data();
    CHECK(EEModParseJoinReply(theBytes, kJoinReplySize, thePackageComes) && thePackageComes);
    CHECK(theReply.substr(0, 4) == "OE64");
    theReply = EEModMakeJoinReply(false);
    theBytes = (const unsigned char*)theReply.data();
    CHECK(EEModParseJoinReply(theBytes, kJoinReplySize, thePackageComes) && !thePackageComes);
    // (a retail host's answer has nothing after it; one cut short, or not ours)
    CHECK(!EEModParseJoinReply(NULL, 0, thePackageComes) && !thePackageComes);
    theReply = EEModMakeJoinReply(true);
    CHECK(!EEModParseJoinReply((const unsigned char*)theReply.data(), kJoinReplySize - 1, thePackageComes));
    CHECK(!thePackageComes);
    theReply[0] = 'X';
    CHECK(!EEModParseJoinReply((const unsigned char*)theReply.data(), kJoinReplySize, thePackageComes));
    CHECK(!thePackageComes);
}

// ---- whole transfers over the test's channel

static void Transfer(size_t inSize, unsigned inLoss, unsigned inRepeat, unsigned inJitter, uint32_t inSeed,
                     uint32_t inLongest, unsigned inDelay = 30)
{
    const std::string thePackage = RandomBytes(inSize);
    EEModJoinChannel theChannel;
    theChannel.mSeed = inSeed;
    theChannel.mLoss = inLoss;
    theChannel.mRepeat = inRepeat;
    theChannel.mDelay = inDelay;
    theChannel.mJitter = inJitter;
    EEModJoinRun theRun;
    EEModJoinSimulate(thePackage, theChannel, theRun);
    const bool theIsWhole = theRun.mReceiver.mState == EEModJoinReceiver::kWhole && theRun.mPackage == thePackage;
    printf("   %8lu bytes, delay %3u, %2u%% lost, %2u%% twice, jitter %3u: %s in %6lu ms, %6lu served (budget %lu), "
           "%5lu asked again%s\n",
           (unsigned long)inSize, inDelay, inLoss, inRepeat, inJitter, theIsWhole ? "whole" : "NOT WHOLE",
           (unsigned long)theRun.mTime, theRun.mOffer.mServed, theRun.mOffer.GetBudget(), theRun.mReceiver.mReasks,
           theRun.mIsEndHeard ? "" : ", END not heard");
    CHECK(theIsWhole);
    CHECK(theRun.mTime <= inLongest);
    // (lost pieces alone are sent again: the budget is never reached)
    CHECK(theRun.mOffer.mWhy.find("budget") == std::string::npos);
    CHECK(theRun.mOffer.mServed <= theRun.mOffer.GetBudget());
    if (inLoss == 0)
        CHECK(theRun.mIsEndHeard && theRun.mOffer.mIsDone);
}

static void TestTransfers()
{
    Section("transfers");
    const size_t theSizes[] = {kShortestJoinPackage, kJoinPiece - 1, kJoinPiece, kJoinPiece + 1, 150 * 1024};
    const unsigned theLosses[] = {0, 1, 10, 30};
    uint32_t theSeed = 1;
    for (size_t s = 0; s < sizeof(theSizes) / sizeof(theSizes[0]); s++) {
        for (size_t l = 0; l < sizeof(theLosses) / sizeof(theLosses[0]); l++) {
            // (as long as a few first asks lost and the asks' waits at their longest allow; 150 KB about a second)
            const uint32_t theLongest = theSizes[s] > 100000 ? (theLosses[l] == 0 ? 3000 : 30000) : 20000;
            Transfer(theSizes[s], theLosses[l], 0, 0, theSeed++, theLongest);
            Transfer(theSizes[s], theLosses[l], 5, 40, theSeed++, theLongest);
        }
    }
    // (the longest package: a lossless channel, a lossy one, and one slow and lossy, 250 ms there and back and 3 %
    // lost, within the game's wait)
    Transfer(kLongestJoinPackage, 0, 0, 0, theSeed++, 60000);
    Transfer(kLongestJoinPackage, 1, 5, 40, theSeed++, 60000);
    Transfer(kLongestJoinPackage, 3, 0, 0, theSeed++, kJoinAwaitLimit, 125);
    // (the same seed: the same run)
    const std::string thePackage = RandomBytes(20000);
    EEModJoinChannel theChannel;
    theChannel.mSeed = 77;
    theChannel.mLoss = 10;
    theChannel.mRepeat = 5;
    theChannel.mJitter = 40;
    EEModJoinRun theFirst, theSecond;
    EEModJoinSimulate(thePackage, theChannel, theFirst);
    EEModJoinSimulate(thePackage, theChannel, theSecond);
    CHECK(theFirst.mTime == theSecond.mTime && theFirst.mOffer.mServed == theSecond.mOffer.mServed);
    CHECK(theFirst.mNotes == theSecond.mNotes);
    // (every datagram lost: nothing served, and the game stops waiting once kJoinAwaitStall passed)
    theChannel.mLoss = 100;
    theChannel.mLimit = 30000;
    EEModJoinRun theLost;
    EEModJoinSimulate(thePackage, theChannel, theLost);
    CHECK(theLost.mReceiver.mState == EEModJoinReceiver::kExpected && theLost.mPackage.empty());
    CHECK(theLost.mOffer.mServed == 0);
    CHECK(theLost.mReceiver.GetWaitEnd(theChannel.mLimit, 0) == "the host's package did not come");
}

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    TestData();
    TestAsks();
    TestOffer();
    TestReceiver();
    TestSettings();
    TestTransfers();
    printf("%d checks, %d failed\n", sChecks, sFailures);
    return sFailures > 100 ? 100 : sFailures;
}
