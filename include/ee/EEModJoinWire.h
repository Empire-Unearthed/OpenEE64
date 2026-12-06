// EEModJoinWire: the join package's bytes and its two sides, with nothing of the game's (new unit, not in the original
// game; Mods/EEModJoinWire.cpp, the game's side in Mods/EEModJoinTransfer.cpp, ee/EEModJoinTransfer.h).
//
// A joining player of ours gets from a host of ours one package: the host's settings of its running simulation mods
// that apply at once (ee/EEModJoin.h), then its synced files (EEModSyncEncode, ee/EEModSync.h):
//
//     u32 S | S bytes of settings | the synced files' stream
//
// The settings: a u16 count, then each as a u8 length and its mod's id, a u8 length and its key, a u32 length and its
// value. The package goes as datagrams of its own on the game's socket, to the joining player's slot alone and outside
// the communications ticks, so no other player sees a byte of it. The joining player pulls it: he asks for ranges of
// pieces, the host answers each ask and sends nothing unasked, and pieces are placed by their number in whatever order
// they come.
//
// DATA, host to joining player, kJoinDataHeader + n bytes (little-endian; byte 0 is the engine's cipher key,
// overwritten as the datagram goes):
//
//     0 key | 1 0xfe | 2 kind 1 | 3 0 | 4 u32 id | 8 u32 total | 12 u64 digest | 20 u32 piece | 24 u16 n | 26 bytes
//
// REQUEST and END, joining player to host, kJoinAskSize bytes:
//
//     0 key | 1 0xff | 2 kind (2 REQUEST, 3 END) | 3 status | 4 u32 id | 8 u32 from | 12 u32 to (not included)
//
// END's status is 0 when the package came whole and its digest is the one it was sent with, 1 when it failed; END's
// from and to are not read. The id is the host's, a number other than 0 that tells one package from another; the
// player's first REQUEST, before any piece came, has the id 0 (his package, whichever it is) and asks for the first
// piece alone. The digest is EEModSyncDigest of the whole package. Neither original game knows the kinds 0xfe and
// 0xff: its factory has nothing for them, and drops such a datagram (NEMessage::ConvertMemoryToMessage); ours never
// let them reach it (the hooks of NESynchronousClient::Receive and NESynchronousServer::ProcessPendingPlayerInputs).
//
// Everything received is read as what a stranger sent: every datagram against its true length, every length and
// count against what is left and against the limits below, and nothing copied before every check has passed.
#ifndef EE_EEMODJOINWIRE_H
#define EE_EEMODJOINWIRE_H

#include <stdint.h>

#include <string>
#include <vector>

#include "ee/EEModSync.h"

// The datagrams' kinds (the engine's type byte, byte 1) and what byte 2 says
static const unsigned char kJoinDataType = 0xfe;
static const unsigned char kJoinAskType = 0xff;
enum { kJoinData = 1, kJoinRequest = 2, kJoinEnd = 3 };

// The longest datagram: the receive buffer of a player's game (NESynchronousClient::Receive)
static const unsigned long kJoinLongestDatagram = 0x240;
// A DATA datagram with no bytes, and the most bytes of the package one carries (so the longest DATA is the longest
// datagram)
static const unsigned long kJoinDataHeader = 26;
static const unsigned long kJoinPiece = kJoinLongestDatagram - kJoinDataHeader;
// A REQUEST or an END (far under the host's receive buffer of 0x200, NESynchronousServer::ProcessPendingPlayerInputs)
static const unsigned long kJoinAskSize = 16;
// The most pieces asked for and not yet come: about 16 KB, under what any system's socket keeps for the game while
// nobody reads it (the game never sets it), which the ticks share. New pieces are asked for once kJoinAskBatch of the
// window are free, so it stays nearly full with an ask for every few pieces that come
static const uint32_t kJoinWindow = 30;
static const uint32_t kJoinAskBatch = 8;

// The limits of the settings: their section's bytes, their count, a mod's id or a key (EEModManager::kLongestName),
// a value
static const unsigned long kLongestSettingsSection = 0x40000;
static const unsigned long kMostHostSettings = 1024;
static const unsigned long kLongestJoinName = 64;
static const unsigned long kLongestHostSettingValue = 0x10000;
// The shortest synced files' stream (of no mod), the shortest package (its settings' size, no setting, that stream)
// and the longest
static const unsigned long kShortestJoinFiles = 4;
static const unsigned long kShortestJoinPackage = 4 + 2 + kShortestJoinFiles;
static const unsigned long kLongestJoinPackage = 4 + kLongestSettingsSection + (unsigned long)kLongestSyncedStream;

// The joining player's wait for an answer to an ask (ms): kJoinFirstWait before he has timed one, then twice the
// time answers take, within kJoinShortestWait..kJoinLongestWait, doubled at each wait that runs out until a new piece
// comes
static const uint32_t kJoinFirstWait = 500;
static const uint32_t kJoinShortestWait = 200;
static const uint32_t kJoinLongestWait = 2000;
// The joining player's game as it is made: the longest wait for the package with nothing new, and in all (ms)
static const uint32_t kJoinAwaitStall = 15000;
static const uint32_t kJoinAwaitLimit = 120000;

// A received DATA (mBytes points into the datagram)
struct EEModJoinData {
    uint32_t mID;
    uint32_t mTotal;
    uint64_t mDigest;
    uint32_t mPiece;
    const unsigned char* mBytes;
    unsigned long mSize;
};

// A REQUEST or an END
struct EEModJoinAsk {
    EEModJoinAsk() : mKind(kJoinRequest), mStatus(0), mID(0), mFrom(0), mTo(0) {}
    unsigned char mKind;
    unsigned char mStatus;
    uint32_t mID;
    uint32_t mFrom;
    uint32_t mTo;
};

// How many pieces a package of inTotal bytes goes in
uint32_t EEModJoinPieceCount(uint32_t inTotal);
// The DATA of the piece inPiece of inPackage written to outDatagram (kJoinLongestDatagram bytes) -> its size
unsigned long EEModMakeJoinData(unsigned char* outDatagram, uint32_t inID, uint64_t inDigest,
                                const std::string& inPackage, uint32_t inPiece);
// A received datagram of inSize bytes read as a DATA -> false when it is not a well-formed one (kJoinDataType, its
// size, an id, a total within the limits, a piece of it and that piece's length)
bool EEModParseJoinData(const unsigned char* inDatagram, unsigned long inSize, EEModJoinData& outData);
// inAsk written to outDatagram (kJoinAskSize bytes)
void EEModMakeJoinAsk(unsigned char* outDatagram, const EEModJoinAsk& inAsk);
// A received datagram read as a REQUEST or an END -> false when it is not a well-formed one (a REQUEST's range against
// a package's pieces is the host's to check)
bool EEModParseJoinAsk(const unsigned char* inDatagram, unsigned long inSize, EEModJoinAsk& outAsk);

// A host's setting that applies at once (EEModManager::HostSetting, which this unit does not see)
struct EEModJoinSetting {
    std::string mModID;
    std::string mKey;
    std::string mValue;
};
// The settings' section -> outLeftOut: a line for each setting beyond the limits or holding a character no setting
// has (its key and mod), left out
std::string EEModEncodeJoinSettings(const std::vector<EEModJoinSetting>& inSettings,
                                    std::vector<std::string>& outLeftOut);
// A received section -> its settings into outSettings; false when it is not one whole section within the limits
// (outWhy)
bool EEModDecodeJoinSettings(const std::string& inSection, std::vector<EEModJoinSetting>& outSettings,
                             std::string& outWhy);
// The package of a settings' section and a synced files' stream
std::string EEModMakeJoinPackage(const std::string& inSettings, const std::string& inFiles);
// A received package -> its two parts; false when they are not within the limits (outWhy). Each part is read by its
// own reader after this (EEModDecodeJoinSettings, EEModSyncDecode).
bool EEModSplitJoinPackage(const std::string& inPackage, std::string& outSettings, std::string& outFiles,
                           std::string& outWhy);

// What marks a lobby join's request from a player of ours (ee/EEModJoin.h), and its answer from a host of ours: the
// bytes "OE64" read as a number. The answer's is followed by a byte of flags: kJoinReplyPackage, the host will offer
// the joining player a package
static const uint32_t kOurJoinMarker = 0x3436454f;
static const unsigned char kJoinReplyPackage = 1;
static const unsigned long kJoinReplySize = 5;
// The bytes a host of ours puts after a lobby join's answer (inPackage: kJoinReplyPackage)
std::string EEModMakeJoinReply(bool inPackage);
// The bytes after a lobby join's answer (inSize of them) -> false when they are not ours (a retail host sends none);
// outPackage whether a package will come
bool EEModParseJoinReply(const unsigned char* inBytes, unsigned long inSize, bool& outPackage);

// What a side of a transfer sends and says, given by its owner (the game's connection, or a test's channel)
class EEModJoinLink {
public:
    virtual ~EEModJoinLink() {}
    // One datagram sent (byte 0 is the engine's, and the bytes are enciphered in place) -> false when it did not go
    virtual bool Send(unsigned char* ioDatagram, unsigned long inSize) = 0;
    // A line for the log
    virtual void Note(const std::string& inText) = 0;
};

// The joining player's side: the package as its pieces come. inNow is a clock in ms (its wrap is taken into account);
// nothing here reads a clock or sends but through the link.
class EEModJoinReceiver {
public:
    enum State {
        kNotExpected,       // no package was said to come (a retail host, a direct join, a host with no simulation mod)
        kExpected,          // one was said to come: nothing yet
        kReceiving,         // its first piece came
        kWhole,             // every piece came and its digest is the one it was sent with
        kFailed             // it will never be whole and right (mProblem)
    };
    EEModJoinReceiver();
    // A package is said to come
    void Expect();
    // A received datagram of the kind kJoinDataType (inSize bytes) read as a DATA and taken (TakeData); a malformed
    // one dropped, said once
    void TakeDatagram(const unsigned char* inDatagram, unsigned long inSize, uint32_t inNow, EEModJoinLink& ioLink);
    // A received DATA taken: placed, and the next ask sent (Pump) -> true when it was a piece not yet here
    bool TakeData(const EEModJoinData& inData, uint32_t inNow, EEModJoinLink& ioLink);
    // The asks the package needs now: the first piece until one comes (asked again every kJoinFirstWait); then new
    // pieces once kJoinAskBatch of the window are free, and each piece not here a wait after it was asked for, again;
    // the END once every piece is here
    void Pump(uint32_t inNow, EEModJoinLink& ioLink);
    // Whether a game waiting since inStart for a package said to come stops waiting -> why it does (for the player),
    // empty while it goes on: it failed, nothing new came for kJoinAwaitStall (since the wait began, or since the last
    // new piece if that came later), or the wait took kJoinAwaitLimit in all
    std::string GetWaitEnd(uint32_t inNow, uint32_t inStart) const;
    // The whole package, given away (the receiver keeps its state, and answers a host that did not hear the END)
    std::string TakePackage();

    State mState;
    uint32_t mID;
    uint32_t mTotal;
    uint64_t mDigest;
    uint32_t mPieceCount;
    std::string mBytes;             // the package, its pieces placed as they come
    std::vector<bool> mHave;        // the pieces here
    std::vector<uint32_t> mAskedAt; // when each piece asked for was last asked for
    uint32_t mPrefix;               // the first piece not here
    uint32_t mAsked;                // the end of the pieces asked for once (1 once the first piece was)
    uint32_t mBegan;                // when the first piece came
    uint32_t mLastProgress;         // when the last new piece came
    uint32_t mLastAsk;              // when the last ask went
    uint32_t mLastEnd;              // when the last END went
    uint32_t mWait;                 // how long an answer is waited for
    uint32_t mAnswerTime;           // the time answers take, smoothed (0: not timed yet)
    uint32_t mTimedFrom;            // the range of the ask being timed (asked once, not again: Karn's rule)
    uint32_t mTimedTo;
    uint32_t mTimedAt;
    std::string mProblem;
    unsigned long mDatagrams;       // DATA taken in
    unsigned long mDuplicates;      // pieces that came twice
    unsigned long mReasks;          // asks for pieces asked for before
    bool mIsTaken;                  // TakePackage gave the bytes away
    unsigned long mNoted;           // what was said once (bits)
private:
    void SendAsk(unsigned char inKind, unsigned char inStatus, uint32_t inFrom, uint32_t inTo, uint32_t inNow,
                 EEModJoinLink& ioLink);
};

// The host's side for one joining player: his package, served as he asks (nothing is sent unasked). inNow as the
// receiver's.
class EEModJoinOffer {
public:
    EEModJoinOffer() : mID(0), mDigest(0), mPieceCount(0), mBegan(0), mLastHeard(0), mServed(0), mIsDone(false),
                       mNoted(0) {}
    EEModJoinOffer(const std::string& inName, uint32_t inID, const std::string& inPackage, uint32_t inNow);
    // A REQUEST or an END of his came: the pieces asked for sent, or the transfer over (mIsDone). A REQUEST of the id
    // 0 is his first, for this package whatever its id
    void OnAsk(const EEModJoinAsk& inAsk, uint32_t inNow, EEModJoinLink& ioLink);
    // The most pieces served before he is taken to ask for ever (only lost pieces are sent again: reached at about
    // 85 % lost)
    unsigned long GetBudget() const { return 8 * (unsigned long)this->mPieceCount + 2 * kJoinWindow; }

    std::string mName;              // the joining player's name
    uint32_t mID;
    uint64_t mDigest;
    std::string mPackage;
    uint32_t mPieceCount;
    uint32_t mBegan;
    uint32_t mLastHeard;            // when it was made or asked for again, or the last ask came
    unsigned long mServed;          // pieces sent
    bool mIsDone;                   // to be dropped (mWhy)
    std::string mWhy;
    unsigned long mNoted;           // what was said once (bits)
private:
    bool SendPiece(uint32_t inPiece, EEModJoinLink& ioLink);
};

// TEST ONLY (tests/mods/mod_join_test.cpp, EEModSyncLoopback): a package carried from an offer to a receiver over a
// channel of its own, in a clock of its own: each datagram lost, sent twice or late by the chances given, from a seed,
// so a run is the same on every system. The host's other datagrams (a tick) come every 350 ms, and the joining
// player's side runs only as the host's datagrams come, as in the game.
struct EEModJoinChannel {
    EEModJoinChannel() : mSeed(1), mLoss(0), mRepeat(0), mDelay(20), mJitter(0), mLimit(kJoinAwaitLimit) {}
    uint32_t mSeed;
    unsigned mLoss;                 // percent of datagrams lost, each way
    unsigned mRepeat;               // percent sent twice
    unsigned mDelay;                // ms a datagram takes
    unsigned mJitter;               // ms more at random (so later ones may come first)
    uint32_t mLimit;                // ms run at most
};
struct EEModJoinRun {
    EEModJoinRun() : mTime(0), mIsEndHeard(false) {}
    EEModJoinReceiver mReceiver;
    EEModJoinOffer mOffer;
    std::string mPackage;           // the package the receiver gave (empty: none)
    uint32_t mTime;                 // ms until the receiver was whole or failed (or the limit)
    bool mIsEndHeard;               // the host heard the END
    std::vector<std::string> mNotes;
};
void EEModJoinSimulate(const std::string& inPackage, const EEModJoinChannel& inChannel, EEModJoinRun& outRun);

#endif
