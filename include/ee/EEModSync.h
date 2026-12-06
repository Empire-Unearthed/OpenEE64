// EEModSync: the files of a mod every player of a game reads alike (new unit, not in the original game;
// Mods/EEModSync.cpp, the game's side in Mods/EEModSyncGame.cpp).
//
// A simulation mod whose play depends on files a player may change (Age of AI's personalities: text files a player
// edits and adds) names them in its mod.ini:
//
//     [Mod]
//     Sync = ageofai/personalities/*.eeai, ageofai/personalities/mod/*.eeai
//
// Each entry is a path below the mod's folder, '/' between its parts ('\' is taken as '/'): its folders, then a file
// name in which '*' stands for any run of characters, ending in an extension of its own ("*.eeai", "rules.txt").
// A part holds letters, digits and the characters  ._-()[]+&',!#@=~ only (no '%', '$', quotes, braces, none a
// system keeps for itself, no control character, nothing past ASCII), does not start with '.', and is no device
// name of Windows; a path is at most kLongestSyncedPath bytes. The extension may not be one of code: what a program or
// a script runs (EEModSyncIsCodeExtension: .dll, .exe, .lua, .bat ...). A mod.ini whose Sync breaks one of these rules
// keeps its mod from running (EEMod::mProblem says why). A cosmetic mod's Sync is not read (nothing of a cosmetic mod
// changes a game).
//
// What a game reads. As a game is made (EEDataPreLoading::LoadGame, before EEGameState::Create) the game puts
// together, for every running simulation mod with a Sync, its synced files: the files matching the entries, in its
// folder, each with its path below the folder and its bytes. The host and a player alone take their own files, read
// as each game is made (the host who sent them to a joining player: those he sent). A player of ours who joined a
// host of ours takes the host's: the host sends them as he joins (below). From then on
// the mod reads them, and only them, through its native module (EEModHost's mCountSyncedFiles, mGetSyncedFileName,
// mReadSyncedFile, ee/EEModNative.h), until the next game is made: the same files on every PC, whatever each
// player's folder holds. The files stay in memory: the game writes none of them anywhere, and runs, loads or opens
// none of them; they are bytes a mod's own code reads. A mod must read them as what they are: data another PC sent,
// which its code checks as it would a file a player wrote, and never runs as code of the program's.
//
// Limits, the same on every PC, so that two PCs with the same files put together the same: at most kMostSyncedFiles
// files and kMostSyncedBytes bytes in all mods together, a file at most kLongestSyncedFile bytes. A file over a
// limit, or whose name breaks the rules above, is left out (Mods\mods.log says so); the files are taken in load
// order, then by their paths' bytes.
//
// How they travel. A joining player of ours lists, in his lobby join request (after the mods' checksum,
// ee/EEModJoin.h), a digest of each of his own synced files (EEModSyncDigest: 64 bits of its bytes and their count),
// so that the host need not send what he has. The host's game puts in his join package, after its settings, its
// synced files as one stream (EEModEncodeHostFiles, EEModSyncEncode: each mod's id and each file's path, size and
// digest, and the bytes of those whose digest his list lacks), and sends it to him alone, outside the communications
// ticks (ee/EEModJoinTransfer.h). As the game is made his game waits for the whole package and puts the files
// together (EEModSyncResolve): a sent file's bytes must have the digest the host names, an unsent one is his own file
// of that digest, every mod must be one he runs with a Sync, every path a valid one his own mod.ini's entries match.
// When anything is missing or wrong the game is not made: he leaves it with a message, which is better than playing
// other files than the others and going out of step. A digest is never a reason to refuse a player: it only spares
// sending a file he already has.
//
// The digests and the stream are read as what a stranger sent: every count, length and size is checked against what
// is left of the bytes and against the limits before it is used, and no reason a stream is refused for holds its
// bytes (a path is shown only once it is found valid, a mod's id only once it is found the player's own). A join
// forgets what an earlier host sent; an input a client sends as the host's is dropped by the host.
#ifndef EE_EEMODSYNC_H
#define EE_EEMODSYNC_H

#include <stddef.h>
#include <stdint.h>

#include <set>
#include <string>
#include <vector>

// The limits of the synced files of a game (above)
static const size_t kMostSyncedFiles = 256;
static const size_t kMostSyncedBytes = 2u << 20;
static const size_t kLongestSyncedFile = 1u << 20;
static const size_t kLongestSyncedPath = 200;
// The longest mod Id a stream carries (EEModManager::kLongestName: a longer one keeps its mod from running)
static const size_t kLongestSyncedID = 64;
// The longest stream a host can send: the bytes, and each file's path, size, digest and carried byte, and each mod's
// id and file count (EEModSyncEncode)
static const size_t kLongestSyncedStream =
    kMostSyncedBytes + kMostSyncedFiles * (2 + kLongestSyncedPath + 4 + 8 + 1) + 4 +
    kMostSyncedFiles * (1 + kLongestSyncedID + 4);

// A synced file: its path below its mod's folder ('/' between parts), its bytes, their digest
struct EEModSyncedFile {
    EEModSyncedFile() : mSize(0), mDigest(0), mIsCarried(true) {}
    std::string mPath;
    std::string mBytes;
    uint32_t mSize;           // the bytes' count (a received file not carried: the host's file's)
    uint64_t mDigest;         // EEModSyncDigest of the bytes
    bool mIsCarried;          // a received stream's file: its bytes came with it (else the player has them)
};

// A mod's synced files, by path ('/' between parts, ordered by the paths' bytes)
struct EEModSyncedMod {
    std::string mID;
    std::vector<EEModSyncedFile> mFiles;
};

// A running mod's Sync (its id, its folder in the game's form with its trailing separator, its entries)
struct EEModSyncDeclaration {
    std::string mID;
    std::string mDirectory;
    std::vector<std::string> mEntries;
};

// mod.ini's Sync text -> its entries ('\' made '/', spaces around each trimmed) into outEntries; false when one
// breaks a rule (outWhy says which and why)
bool EEModSyncParseEntries(const std::string& inText, std::vector<std::string>& outEntries, std::string& outWhy);
// Whether inPath is a valid synced file's path (the rules above, its last part a file name without '*') -> false
// with outWhy
bool EEModSyncIsValidPath(const std::string& inPath, std::string& outWhy);
// Whether the extension of the file name inName (from its last '.') is code's, ignoring ASCII case
bool EEModSyncIsCodeExtension(const std::string& inName);
// Whether the path inPath is one the entry inEntry names: the same folders, its file name matching the entry's
// ('*' any run of characters, ASCII case ignored)
bool EEModSyncMatches(const std::string& inEntry, const std::string& inPath);
// The digest of a file's bytes: FNV-1a over 64 bits of the bytes, then of their count
uint64_t EEModSyncDigest(const void* inBytes, size_t inSize);

// Every running mod's synced files as this PC's folders hold them (inMods in load order), the limits applied in that
// order -> into outSet, a mod with none too; outNotes: what was left out, and why (a line each)
void EEModSyncReadOwn(const std::vector<EEModSyncDeclaration>& inMods, std::vector<EEModSyncedMod>& outSet,
                      std::vector<std::string>& outNotes);

// The stream a host sends: inSet, the bytes of only the files whose digest inHas lacks (NULL: every file's)
std::string EEModSyncEncode(const std::vector<EEModSyncedMod>& inSet, const std::set<uint64_t>* inHas);
// A received stream -> its mods and files into outSet (a file not carried has no bytes); false when it is not a
// whole stream within the limits, or a path is not valid (outWhy). Nothing else is checked here: EEModSyncResolve.
bool EEModSyncDecode(const std::string& inStream, std::vector<EEModSyncedMod>& outSet, std::string& outWhy);
// A decoded stream made the game's synced files: every mod one of inMods (and every one of inMods there, in its
// order), every path one of its mod's entries matches, no two alike (ASCII case ignored), a carried file's bytes of
// its size and digest, a file not carried taken from inOwn (any file there of its size and digest) -> false when
// one of these fails (outWhy)
bool EEModSyncResolve(std::vector<EEModSyncedMod>& ioSet, const std::vector<EEModSyncDeclaration>& inMods,
                      const std::vector<EEModSyncedMod>& inOwn, std::string& outWhy);

// The digests a joining player lists in his join request (EEModWriteJoinRequest): at most kMostSyncedFiles
void EEModSyncOwnDigests(const std::vector<EEModSyncedMod>& inSet, std::vector<uint64_t>& outDigests);

// ---- the game's side (Mods/EEModSyncGame.cpp)

namespace WONAPI {
class ReadBuffer;
class WriteBuffer;
}

// The running simulation mods with a Sync, in load order -> none when no such mod runs
std::vector<EEModSyncDeclaration> EEModSyncDeclarations();
// A joining player: the digests of his own synced files, after his join request's mods' checksum
void EEModWriteSyncedDigests(WONAPI::WriteBuffer& outBuffer);
// The host: the digests after a join request's checksum from the player named inName (none: a request without them)
void EEModReadSyncedDigests(WONAPI::ReadBuffer& inBuffer, const char* inName);
// The host: its synced files' stream for the joining player named inName (the bytes of only those his join request
// did not list) -> a stream of no mod when no running simulation mod has a Sync; outCarried of outFiles files carry
// their bytes
std::string EEModEncodeHostFiles(const char* inName, unsigned long& outCarried, unsigned long& outFiles);
// What the last game's synced files were forgotten: a game of this player's own begins, a join begins or the main
// menu opens (EEModEndHostSettings' places)
void EEModEndSyncedFiles();
// The game about to be made: its synced files put together (above), a joining player's once his join package came
// (EEModTakeJoinPackage, which also sets its settings) -> false when it did not come whole, or its files are not
// right; outWhy then the message the player is shown
bool EEModSealSyncedFiles(std::string& outWhy);
// A running mod's synced files of the game made (EEModSealSyncedFiles): -1 when no game was made since the last was
// forgotten, or the mod has no Sync; else how many
long EEModCountSyncedFiles(const std::string& inModID);
// The inIndex-th one's path below the mod's folder -> false past the last (or as EEModCountSyncedFiles' -1)
bool EEModGetSyncedFileName(const std::string& inModID, unsigned long inIndex, std::string& outPath);
// The inIndex-th one's bytes, at most inSize of them copied to outData -> false past the last; outSize its size
bool EEModReadSyncedFile(const std::string& inModID, unsigned long inIndex, void* outData, unsigned long inSize,
                         unsigned long& outSize);
// TEST ONLY (EETestFixture.cpp, EE_TEST_MOD_SYNC_LOOPBACK): the game's join package (the host's settings, and its
// synced files for a joining player who has every other one) carried over a channel that loses, repeats and reorders
// datagrams (EEModJoinSimulate), taken apart and put together as his game does, in this one process -> false where
// that fails or gives other files or settings (outReport says what happened)
bool EEModSyncLoopback(std::string& outReport);

#endif
