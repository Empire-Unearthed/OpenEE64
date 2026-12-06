// Tests of the synced files' rules and stream (include/ee/EEModSync.h, src/Empire Earth/Mods/EEModSync.cpp), the
// same source on every system: built and run by `python -I tools/xbuild.py synctest` with the platform layer alone.
// A host's files are read from a folder, sent as a stream to a player who has some of them, and put together on his
// side; then every way a stranger's stream can be wrong is fed to the reader: cut short, bytes changed at random,
// counts and lengths made huge, made up whole. Prints one line per failed check and a summary; the exit code is the
// number of failed checks (capped at 100).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <set>
#include <string>
#include <vector>

#include "platform/PlatFile.h"

#include "ee/EEModSync.h"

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

static bool Entries(const char* inText, std::vector<std::string>* outEntries = NULL)
{
    std::vector<std::string> theEntries;
    std::string theWhy;
    const bool theOK = EEModSyncParseEntries(inText, theEntries, theWhy);
    if (outEntries != NULL)
        *outEntries = theEntries;
    return theOK;
}

static bool ValidPath(const char* inPath)
{
    std::string theWhy;
    return EEModSyncIsValidPath(inPath, theWhy);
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

// ---- files of a test folder

static std::string sRoot;   // the test's folder in the game's form, with its trailing separator

static void MakeFolder(const std::string& inPath)
{
    PlatCreateDirectory(inPath.c_str());
}

static void WriteFile(const std::string& inPath, const std::string& inBytes)
{
    // (PlatFileCreateNew fails when the file is there: a test run's folder is new)
    PlatFileCreateNew(inPath.c_str());
    PlatFile* theFile = PlatFileOpen(inPath.c_str(), PLAT_FILE_WRITE);
    if (theFile == NULL) {
        printf("cannot write %s\n", inPath.c_str());
        return;
    }
    uint32_t theWritten = 0;
    if (!inBytes.empty())
        PlatFileWrite(theFile, inBytes.data(), (uint32_t)inBytes.size(), &theWritten);
    PlatFileTruncate(theFile);
    PlatFileClose(theFile);
}

static const EEModSyncedFile* FindFile(const std::vector<EEModSyncedMod>& inSet, const std::string& inPath)
{
    for (size_t m = 0; m < inSet.size(); m++)
        for (size_t f = 0; f < inSet[m].mFiles.size(); f++)
            if (inSet[m].mFiles[f].mPath == inPath)
                return &inSet[m].mFiles[f];
    return NULL;
}

static bool SameSets(const std::vector<EEModSyncedMod>& inLeft, const std::vector<EEModSyncedMod>& inRight)
{
    if (inLeft.size() != inRight.size())
        return false;
    for (size_t m = 0; m < inLeft.size(); m++) {
        if (inLeft[m].mID != inRight[m].mID || inLeft[m].mFiles.size() != inRight[m].mFiles.size())
            return false;
        for (size_t f = 0; f < inLeft[m].mFiles.size(); f++) {
            const EEModSyncedFile& a = inLeft[m].mFiles[f];
            const EEModSyncedFile& b = inRight[m].mFiles[f];
            if (a.mPath != b.mPath || a.mBytes != b.mBytes || a.mDigest != b.mDigest)
                return false;
        }
    }
    return true;
}

static void TestEntries()
{
    Section("entries");
    std::vector<std::string> theEntries;
    CHECK(Entries("ageofai/personalities/*.eeai, ageofai/personalities/mod/*.eeai", &theEntries));
    CHECK(theEntries.size() == 2 && theEntries[1] == "ageofai/personalities/mod/*.eeai");
    CHECK(Entries("data\\rules.txt", &theEntries) && theEntries.size() == 1 && theEntries[0] == "data/rules.txt");
    CHECK(Entries("", &theEntries) && theEntries.empty());
    CHECK(Entries(" , ,", &theEntries) && theEntries.empty());
    CHECK(Entries("a b/c-d_e.f.txt"));
    CHECK(Entries("x*y*.txt"));
    // (out of the mod's folder, or not a plain path)
    CHECK(!Entries("../x.txt"));
    CHECK(!Entries("a/../x.txt"));
    CHECK(!Entries("./x.txt"));
    CHECK(!Entries("/x.txt"));
    CHECK(!Entries("C:/x.txt"));
    CHECK(!Entries("C:x.txt"));
    CHECK(!Entries("\\\\server\\share\\x.txt"));
    CHECK(!Entries("a//x.txt"));
    CHECK(!Entries("a/"));
    CHECK(!Entries(".hidden/x.txt"));
    CHECK(!Entries("a/.x.txt"));
    CHECK(!Entries("a./x.txt"));
    CHECK(!Entries("a /x.txt"));
    CHECK(!Entries(" a/x.txt , b/ c.txt"));
    CHECK(!Entries("a/x.txt."));
    CHECK(!Entries("a:b.txt"));
    CHECK(!Entries("a?.txt"));
    CHECK(!Entries("a\xC3\xA4.txt"));
    CHECK(!Entries("a\tb.txt"));
    // (devices of Windows)
    CHECK(!Entries("con.txt"));
    CHECK(!Entries("a/NUL.txt"));
    CHECK(!Entries("Com1.txt"));
    CHECK(!Entries("lpt9/x.txt"));
    CHECK(Entries("console.txt"));
    CHECK(Entries("com10.txt"));
    // (a match in a folder, or none in the extension, or no extension)
    CHECK(!Entries("a*/x.txt"));
    CHECK(!Entries("*/x.txt"));
    CHECK(!Entries("a/*"));
    CHECK(!Entries("a/*.*"));
    CHECK(!Entries("a/x.t*"));
    CHECK(!Entries("a/x"));
    CHECK(!Entries("a/x."));
    // (code: never)
    CHECK(!Entries("*.dll"));
    CHECK(!Entries("bin/*.DLL"));
    CHECK(!Entries("*.so"));
    CHECK(!Entries("*.dylib"));
    CHECK(!Entries("*.exe"));
    CHECK(!Entries("scripts/*.lua"));
    CHECK(!Entries("*.bat"));
    CHECK(!Entries("*.ps1"));
    CHECK(!Entries("*.sh"));
    CHECK(!Entries("x.txt, *.js"));
    CHECK(!Entries("*.py"));
    CHECK(!Entries("*.html"));
    CHECK(!Entries(std::string(kLongestSyncedPath, 'a').append(".txt").c_str()));
    CHECK(Entries(std::string(kLongestSyncedPath - 4, 'a').append(".txt").c_str()));
    CHECK(EEModSyncIsCodeExtension("a.DlL") && EEModSyncIsCodeExtension("x.tar.exe") &&
          !EEModSyncIsCodeExtension("a.eeai") && !EEModSyncIsCodeExtension("exe") &&
          !EEModSyncIsCodeExtension("a.exe.txt"));

    Section("paths");
    CHECK(ValidPath("ageofai/personalities/fuchs.eeai"));
    CHECK(!ValidPath("ageofai/personalities/*.eeai"));
    CHECK(!ValidPath("../fuchs.eeai"));
    CHECK(!ValidPath("a\\b.txt"));
    CHECK(!ValidPath("a/b.dll"));
    CHECK(!ValidPath(""));
    CHECK(!ValidPath("a/b.txt/"));
    std::string theWhy;
    CHECK(!EEModSyncIsValidPath(std::string("a\0b.txt", 7), theWhy));

    Section("matches");
    CHECK(EEModSyncMatches("a/*.eeai", "a/fuchs.eeai"));
    CHECK(EEModSyncMatches("a/*.eeai", "a/FUCHS.EEAI"));
    CHECK(EEModSyncMatches("a/*.eeai", "a/.eeai") == true);   // (a name the path rules refuse anyway)
    CHECK(!EEModSyncMatches("a/*.eeai", "a/b/fuchs.eeai"));
    CHECK(!EEModSyncMatches("a/*.eeai", "A/fuchs.eeai"));
    CHECK(!EEModSyncMatches("a/*.eeai", "fuchs.eeai"));
    CHECK(!EEModSyncMatches("a/*.eeai", "a/fuchs.eeaix"));
    CHECK(!EEModSyncMatches("a/*.eeai", "a/fuchs.eeai.dll"));
    CHECK(EEModSyncMatches("*.txt", "x.txt"));
    CHECK(!EEModSyncMatches("*.txt", "a/x.txt"));
    CHECK(EEModSyncMatches("x*y*.txt", "x1y2.txt") && !EEModSyncMatches("x*y*.txt", "x12.txt"));
    CHECK(EEModSyncMatches("rules.txt", "rules.txt") && !EEModSyncMatches("rules.txt", "rules2.txt"));

    Section("digest");
    CHECK(EEModSyncDigest("", 0) != EEModSyncDigest("\0", 1));
    CHECK(EEModSyncDigest("ab", 2) != EEModSyncDigest("ba", 2));
    CHECK(EEModSyncDigest("abc", 3) == EEModSyncDigest("abc", 3));
    // (fixed: a digest is the same on every system and in every build)
    CHECK(EEModSyncDigest("", 0) == 0xa8c7f832281a39c5ull);
    CHECK(EEModSyncDigest("abc", 3) == 0xe5f49fafdcdf1048ull);
}

// The host's folder and the joining player's: the player has some of the host's files, one of them changed, one of
// his own the host has not, and files that must be left out on both sides
static std::vector<EEModSyncDeclaration> MakeFolders(std::string& outHost, std::string& outPlayer)
{
    outHost = sRoot + "host\\";
    outPlayer = sRoot + "player\\";
    const std::string theSides[2] = {outHost, outPlayer};
    for (int s = 0; s < 2; s++) {
        const std::string& d = theSides[s];
        MakeFolder(d);
        MakeFolder(d + "ageofai");
        MakeFolder(d + "ageofai\\personalities");
        MakeFolder(d + "ageofai\\personalities\\mod");
        MakeFolder(d + "ageofai\\personalities\\sub.eeai");   // (a folder whose name matches: never a file)
        WriteFile(d + "ageofai\\personalities\\fuchs.eeai", "class fuchs : computer;\n");
        WriteFile(d + "ageofai\\personalities\\ritter.eeai", s == 0 ? "class ritter : computer; // host's\n"
                                                                    : "class ritter : computer; // player's\n");
        WriteFile(d + "ageofai\\personalities\\mod\\computer.eeai", "abstract class computer;\n");
        WriteFile(d + "ageofai\\personalities\\evil.dll", "MZ");
        WriteFile(d + "ageofai\\personalities\\notes.txt", "not declared");
        WriteFile(d + "ageofai\\personalities\\folder.link", "C:\\Windows");
        WriteFile(d + "ageofai\\personalities\\bad name%.eeai", "a name the rules refuse");
        WriteFile(d + "ageofai\\personalities\\fuchs - Copy (2).eeai", "a copy's name the rules take");
        WriteFile(d + "ageofai\\personalities\\empty.eeai", "");
    }
    WriteFile(outHost + "ageofai\\personalities\\haendler.eeai", "class haendler : computer;\n");
    WriteFile(outPlayer + "ageofai\\personalities\\mine.eeai", "class mine : computer;\n");
    // (too long: left out)
    WriteFile(outHost + "ageofai\\personalities\\huge.eeai", std::string(kLongestSyncedFile + 1, 'x'));
    std::vector<EEModSyncDeclaration> theMods(1);
    theMods[0].mID = "ageofai";
    Entries("ageofai/personalities/*.eeai, ageofai/personalities/mod/*.eeai", &theMods[0].mEntries);
    return theMods;
}

static void TestOwnAndStream()
{
    Section("own files");
    std::string theHostDir, thePlayerDir;
    std::vector<EEModSyncDeclaration> theMods = MakeFolders(theHostDir, thePlayerDir);
    std::vector<EEModSyncDeclaration> theHostMods = theMods, thePlayerMods = theMods;
    theHostMods[0].mDirectory = theHostDir;
    thePlayerMods[0].mDirectory = thePlayerDir;
    std::vector<EEModSyncedMod> theHost, thePlayer;
    std::vector<std::string> theNotes;
    EEModSyncReadOwn(theHostMods, theHost, theNotes);
    for (size_t i = 0; i < theNotes.size(); i++)
        printf("   (host: %s)\n", theNotes[i].c_str());
    CHECK(theHost.size() == 1 && theHost[0].mID == "ageofai");
    CHECK(theHost[0].mFiles.size() == 6);
    CHECK(FindFile(theHost, "ageofai/personalities/fuchs.eeai") != NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/haendler.eeai") != NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/empty.eeai") != NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/mod/computer.eeai") != NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/huge.eeai") == NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/evil.dll") == NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/notes.txt") == NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/folder.link") == NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/bad name%.eeai") == NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/fuchs - Copy (2).eeai") != NULL);
    CHECK(FindFile(theHost, "ageofai/personalities/sub.eeai") == NULL);
    bool theIsOrdered = true;
    for (size_t f = 1; f < theHost[0].mFiles.size(); f++)
        theIsOrdered = theIsOrdered && theHost[0].mFiles[f - 1].mPath < theHost[0].mFiles[f].mPath;
    CHECK(theIsOrdered);
    theNotes.clear();
    EEModSyncReadOwn(thePlayerMods, thePlayer, theNotes);
    CHECK(thePlayer.size() == 1 && thePlayer[0].mFiles.size() == 6);

    Section("a join: only what the player lacks is sent");
    std::vector<uint64_t> theDigests;
    EEModSyncOwnDigests(thePlayer, theDigests);
    const std::set<uint64_t> theHas(theDigests.begin(), theDigests.end());
    const std::string theStream = EEModSyncEncode(theHost, &theHas);
    const std::string theWhole = EEModSyncEncode(theHost, NULL);
    CHECK(theStream.size() < theWhole.size());
    std::vector<EEModSyncedMod> theReceived;
    std::string theWhy;
    CHECK(EEModSyncDecode(theStream, theReceived, theWhy));
    CHECK(theReceived.size() == 1 && theReceived[0].mFiles.size() == theHost[0].mFiles.size());
    // (sent: ritter, which he has otherwise, and haendler, which he lacks; fuchs, empty and computer he has)
    size_t theCarried = 0;
    for (size_t f = 0; f < theReceived[0].mFiles.size(); f++)
        theCarried += theReceived[0].mFiles[f].mIsCarried ? 1 : 0;
    CHECK(theCarried == 2);
    CHECK(EEModSyncResolve(theReceived, thePlayerMods, thePlayer, theWhy));
    CHECK(SameSets(theReceived, theHost));
    CHECK(FindFile(theReceived, "ageofai/personalities/mine.eeai") == NULL);
    CHECK(FindFile(theReceived, "ageofai/personalities/ritter.eeai")->mBytes.find("host's") != std::string::npos);

    Section("a join: the whole stream");
    theReceived.clear();
    CHECK(EEModSyncDecode(theWhole, theReceived, theWhy) && EEModSyncResolve(theReceived, thePlayerMods,
                                                                              std::vector<EEModSyncedMod>(), theWhy));
    CHECK(SameSets(theReceived, theHost));

    Section("a join: what the player claims to have and has not");
    std::set<uint64_t> theAll;
    for (size_t f = 0; f < theHost[0].mFiles.size(); f++)
        theAll.insert(theHost[0].mFiles[f].mDigest);
    theReceived.clear();
    CHECK(EEModSyncDecode(EEModSyncEncode(theHost, &theAll), theReceived, theWhy));
    CHECK(!EEModSyncResolve(theReceived, thePlayerMods, thePlayer, theWhy));

    Section("resolve refuses");
    {
        // (another mod)
        std::vector<EEModSyncedMod> theOther = theHost;
        theOther[0].mID = "other\r\n\x81";
        std::vector<EEModSyncedMod> theSet;
        CHECK(EEModSyncDecode(EEModSyncEncode(theOther, NULL), theSet, theWhy));
        CHECK(!EEModSyncResolve(theSet, thePlayerMods, thePlayer, theWhy));
        CHECK(theWhy.find('\r') == std::string::npos);   // (the host's id is not shown)
        // (a mod more, or one fewer)
        std::vector<EEModSyncedMod> theTwo = theHost;
        theTwo.push_back(theHost[0]);
        CHECK(EEModSyncDecode(EEModSyncEncode(theTwo, NULL), theSet, theWhy));
        CHECK(!EEModSyncResolve(theSet, thePlayerMods, thePlayer, theWhy));
        CHECK(EEModSyncDecode(EEModSyncEncode(std::vector<EEModSyncedMod>(), NULL), theSet, theWhy));
        CHECK(!EEModSyncResolve(theSet, thePlayerMods, thePlayer, theWhy));
        // (a path the player's Sync does not name, though a valid one)
        std::vector<EEModSyncedMod> theUndeclared = theHost;
        theUndeclared[0].mFiles[0].mPath = "ageofai/notes.txt";
        CHECK(EEModSyncDecode(EEModSyncEncode(theUndeclared, NULL), theSet, theWhy));
        CHECK(!EEModSyncResolve(theSet, thePlayerMods, thePlayer, theWhy));
        // (the bytes changed on the way: their digest is not the host's)
        std::string theChanged = theWhole;
        const size_t theAt = theChanged.find("class fuchs");
        CHECK(theAt != std::string::npos);
        theChanged[theAt] = 'C';
        CHECK(EEModSyncDecode(theChanged, theSet, theWhy));
        CHECK(!EEModSyncResolve(theSet, thePlayerMods, thePlayer, theWhy));
        // (two paths alike but for case)
        std::vector<EEModSyncedMod> theTwins(1);
        theTwins[0].mID = "ageofai";
        EEModSyncedFile a, b;
        a.mPath = "ageofai/personalities/A.eeai";
        b.mPath = "ageofai/personalities/a.eeai";
        a.mDigest = b.mDigest = EEModSyncDigest("", 0);
        theTwins[0].mFiles.push_back(a);
        theTwins[0].mFiles.push_back(b);
        CHECK(EEModSyncDecode(EEModSyncEncode(theTwins, NULL), theSet, theWhy));
        CHECK(!EEModSyncResolve(theSet, thePlayerMods, thePlayer, theWhy));
    }

    Section("decode refuses");
    {
        std::vector<EEModSyncedMod> theSet;
        // (every stream cut short)
        bool theNoneTaken = true;
        for (size_t n = 0; n < theWhole.size(); n++)
            theNoneTaken = theNoneTaken && !EEModSyncDecode(theWhole.substr(0, n), theSet, theWhy);
        CHECK(theNoneTaken);
        // (a byte after the end)
        CHECK(!EEModSyncDecode(theWhole + "x", theSet, theWhy));
        // (out of order, or twice)
        std::vector<EEModSyncedMod> theTwice = theHost;
        theTwice[0].mFiles.push_back(theHost[0].mFiles[0]);
        CHECK(!EEModSyncDecode(EEModSyncEncode(theTwice, NULL), theSet, theWhy));
        // (paths a host may not send: each in a stream of its own)
        const char* const kBad[] = {"../x.eeai", "a/../../x.eeai", "/etc/passwd.eeai", "C:/x.eeai", "a\\b.eeai",
                                    "x.dll", "x.lua", ".x.eeai", "a//b.eeai", "con.eeai", "", "*.eeai",
                                    "ageofai/personalities/evil.so"};
        for (size_t i = 0; i < sizeof(kBad) / sizeof(kBad[0]); i++) {
            std::vector<EEModSyncedMod> theOne(1);
            theOne[0].mID = "ageofai";
            EEModSyncedFile theFile;
            theFile.mPath = kBad[i];
            theFile.mBytes = "x";
            theFile.mDigest = EEModSyncDigest("x", 1);
            theOne[0].mFiles.push_back(theFile);
            if (EEModSyncDecode(EEModSyncEncode(theOne, NULL), theSet, theWhy))
                printf("   taken: \"%s\"\n", kBad[i]);
            CHECK(!EEModSyncDecode(EEModSyncEncode(theOne, NULL), theSet, theWhy));
        }
        // (a path with a 0 in it)
        std::vector<EEModSyncedMod> theZero(1);
        theZero[0].mID = "ageofai";
        EEModSyncedFile theFile;
        theFile.mPath = std::string("ageofai/x.eeai\0.dll", 19);
        theZero[0].mFiles.push_back(theFile);
        CHECK(!EEModSyncDecode(EEModSyncEncode(theZero, NULL), theSet, theWhy));
        // (a refusal's reason, shown to the player, holds none of the host's bytes: a long path of double-byte
        // characters, a mod id of control characters)
        std::vector<EEModSyncedMod> theStrange(1);
        theStrange[0].mID = std::string("\x81\x41\r\n\x1b[2J", 8);
        EEModSyncedFile theWide;
        for (int i = 0; i < 600; i++)
            theWide.mPath += "\x81\x41";
        theStrange[0].mFiles.push_back(theWide);
        CHECK(!EEModSyncDecode(EEModSyncEncode(theStrange, NULL), theSet, theWhy));
        CHECK(theWhy.find('\x81') == std::string::npos && theWhy.find('\r') == std::string::npos &&
              theWhy.size() < 200);
        theStrange[0].mFiles[0].mPath = "ageofai/x\x1b.eeai";
        CHECK(!EEModSyncDecode(EEModSyncEncode(theStrange, NULL), theSet, theWhy));
        CHECK(theWhy.find('\x1b') == std::string::npos && theWhy.find('\r') == std::string::npos);
        // (counts and sizes past the limits, the bytes there or not)
        std::string theHuge;
        const unsigned char kManyMods[] = {0xff, 0xff, 0xff, 0xff};
        theHuge.assign((const char*)kManyMods, 4);
        CHECK(!EEModSyncDecode(theHuge, theSet, theWhy));
        std::string theBig = std::string("\x01\x00\x00\x00\x01" "a" "\xff\xff\xff\x7f", 10);
        CHECK(!EEModSyncDecode(theBig, theSet, theWhy));
        std::string theLong = std::string("\x01\x00\x00\x00\x01" "a" "\x01\x00\x00\x00" "\x05\x00" "a.txt"
                                          "\xff\xff\xff\xff" "\x00\x00\x00\x00\x00\x00\x00\x00" "\x00", 30);
        CHECK(!EEModSyncDecode(theLong, theSet, theWhy));
        std::string theMany(kLongestSyncedStream + 1, '\0');
        CHECK(!EEModSyncDecode(theMany, theSet, theWhy));
        // (a mod id of no length, or longer than an id may be)
        CHECK(!EEModSyncDecode(std::string("\x01\x00\x00\x00\x00\x00\x00\x00\x00", 9), theSet, theWhy));
        std::string theLongID = std::string("\x01\x00\x00\x00\x50", 5) + std::string(0x50, 'a') +
                                std::string("\x00\x00\x00\x00", 4);
        CHECK(!EEModSyncDecode(theLongID, theSet, theWhy));
        // (a carried byte other than 0 or 1)
        std::string theFlag = std::string("\x01\x00\x00\x00\x01" "a" "\x01\x00\x00\x00" "\x05\x00" "a.txt"
                                          "\x00\x00\x00\x00" "\x00\x00\x00\x00\x00\x00\x00\x00" "\x02", 30);
        CHECK(!EEModSyncDecode(theFlag, theSet, theWhy));
        theFlag[theFlag.size() - 1] = 1;
        CHECK(EEModSyncDecode(theFlag, theSet, theWhy));
    }

    Section("random streams: never a fault, never a path against the rules");
    {
        // (the whole stream and the sparing one, each byte changed at random, bytes cut out and put in; and streams of
        // random bytes made up whole. What decode takes must hold valid paths, and what resolve takes must be the
        // host's files, as the digests check)
        const std::string theSources[2] = {theWhole, theStream};
        unsigned long theTaken = 0, theResolved = 0;
        for (int i = 0; i < 200000; i++) {
            std::string theBytes = theSources[i & 1];
            const int theEdits = 1 + (int)(Random() % 8);
            for (int e = 0; e < theEdits; e++) {
                const uint32_t r = Random();
                const size_t theAt = theBytes.empty() ? 0 : Random() % theBytes.size();
                switch (r % 5) {
                case 0:
                case 1:
                    if (!theBytes.empty())
                        theBytes[theAt] = (char)Random();
                    break;
                case 2:
                    if (!theBytes.empty())
                        theBytes[theAt] = (char)(theBytes[theAt] ^ (1 << (Random() % 8)));
                    break;
                case 3:
                    theBytes.erase(theAt, Random() % 16);
                    break;
                default:
                    theBytes.insert(theAt, std::string(Random() % 8, (char)Random()));
                    break;
                }
            }
            if (i % 10 == 9) {
                theBytes.resize(Random() % 256);
                for (size_t k = 0; k < theBytes.size(); k++)
                    theBytes[k] = (char)Random();
            }
            std::vector<EEModSyncedMod> theSet;
            if (!EEModSyncDecode(theBytes, theSet, theWhy))
                continue;
            theTaken++;
            bool theValid = true;
            for (size_t m = 0; m < theSet.size(); m++)
                for (size_t f = 0; f < theSet[m].mFiles.size(); f++)
                    theValid = theValid && EEModSyncIsValidPath(theSet[m].mFiles[f].mPath, theWhy);
            CHECK(theValid);
            if (!EEModSyncResolve(theSet, thePlayerMods, thePlayer, theWhy))
                continue;
            theResolved++;
            // (taken whole: then every file is one of the host's or the player's own, byte for byte)
            bool theKnown = true;
            for (size_t f = 0; f < theSet[0].mFiles.size(); f++) {
                const EEModSyncedFile& theFile = theSet[0].mFiles[f];
                const EEModSyncedFile* theHosts = FindFile(theHost, theFile.mPath);
                const EEModSyncedFile* theOwn = FindFile(thePlayer, theFile.mPath);
                bool theIsOne = false;
                for (size_t k = 0; k < theHost[0].mFiles.size(); k++)
                    theIsOne = theIsOne || theHost[0].mFiles[k].mBytes == theFile.mBytes;
                for (size_t k = 0; k < thePlayer[0].mFiles.size(); k++)
                    theIsOne = theIsOne || thePlayer[0].mFiles[k].mBytes == theFile.mBytes;
                theKnown = theKnown && (theIsOne || theHosts != NULL || theOwn != NULL);
            }
            CHECK(theKnown);
        }
        printf("   %lu of 200000 changed streams read whole, %lu of them put together\n", theTaken, theResolved);
    }
}

static void TestLimits()
{
    Section("limits");
    // (more files than a game takes: the first kMostSyncedFiles in path order, the rest left out alike everywhere)
    const std::string theDir = sRoot + "many\\";
    MakeFolder(theDir);
    MakeFolder(theDir + "d");
    for (size_t i = 0; i < kMostSyncedFiles + 3; i++) {
        char theName[32];
        snprintf(theName, sizeof(theName), "d\\f%04u.txt", (unsigned)i);
        WriteFile(theDir + theName, "x");
    }
    std::vector<EEModSyncDeclaration> theMods(1);
    theMods[0].mID = "many";
    theMods[0].mDirectory = theDir;
    Entries("d/*.txt", &theMods[0].mEntries);
    std::vector<EEModSyncedMod> theSet;
    std::vector<std::string> theNotes;
    EEModSyncReadOwn(theMods, theSet, theNotes);
    CHECK(theSet.size() == 1 && theSet[0].mFiles.size() == kMostSyncedFiles);
    CHECK(theNotes.size() == 3);
    CHECK(theSet[0].mFiles.back().mPath == "d/f0255.txt");
    std::string theWhy;
    std::vector<EEModSyncedMod> theBack;
    CHECK(EEModSyncDecode(EEModSyncEncode(theSet, NULL), theBack, theWhy));
    // (a stream of one file more than the limit is refused)
    std::vector<EEModSyncedMod> theOver = theSet;
    EEModSyncedFile theMore;
    theMore.mPath = "d/zzz.txt";
    theOver[0].mFiles.push_back(theMore);
    CHECK(!EEModSyncDecode(EEModSyncEncode(theOver, NULL), theBack, theWhy));
    // (bytes over the limit in all: two files each under a file's limit)
    std::vector<EEModSyncedMod> theHeavy(1);
    theHeavy[0].mID = "heavy";
    for (int i = 0; i < 3; i++) {
        EEModSyncedFile theFile;
        theFile.mPath = std::string("d/") + (char)('a' + i) + ".txt";
        theFile.mBytes.assign(kLongestSyncedFile, 'x');
        theFile.mDigest = EEModSyncDigest(theFile.mBytes.data(), theFile.mBytes.size());
        theHeavy[0].mFiles.push_back(theFile);
    }
    CHECK(!EEModSyncDecode(EEModSyncEncode(theHeavy, NULL), theBack, theWhy));
    theHeavy[0].mFiles.pop_back();
    CHECK(EEModSyncDecode(EEModSyncEncode(theHeavy, NULL), theBack, theWhy));
}

int main(int argc, char** argv)
{
    char theTemp[PLAT_MAX_PATH];
    if (PlatGetTempDirectory(theTemp, sizeof(theTemp)) == 0) {
        printf("no folder for temporary files\n");
        return 100;
    }
    char theName[64];
    snprintf(theName, sizeof(theName), "mod_sync_test_%08x\\", (unsigned)(EEModSyncDigest(theTemp, strlen(theTemp)) ^
                                                                           (uint64_t)(size_t)&theName));
    sRoot = std::string(theTemp) + theName;
    MakeFolder(sRoot);
    printf("folder %s\n", sRoot.c_str());
    TestEntries();
    TestOwnAndStream();
    TestLimits();
    printf("%d checks, %d failed\n", sChecks, sFailures);
    return sFailures > 100 ? 100 : sFailures;
}
