// EEModSync: the files of a mod every player of a game reads alike (new unit, not in the original game;
// ee/EEModSync.h): the rules of a Sync entry and a path, the digest, this PC's own files, the stream a host sends and
// its reading. Nothing here knows the game: the game's side is Mods/EEModSyncGame.cpp, and a test builds this unit
// with the platform layer alone (tests/mods/mod_sync_test.cpp).
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "platform/PlatFile.h"

#include "ee/EEModSync.h"

// The longest mod Id a stream carries (EEModManager::kLongestName: a longer one keeps its mod from running)
static const size_t kLongestSyncedID = 64;

static std::string EEModSyncTrim(const std::string& inText)
{
    size_t theFirst = inText.find_first_not_of(" \t\r\n");
    if (theFirst == std::string::npos)
        return std::string();
    return inText.substr(theFirst, inText.find_last_not_of(" \t\r\n") - theFirst + 1);
}

static char EEModSyncLower(char inChar)
{
    return inChar >= 'A' && inChar <= 'Z' ? (char)(inChar - 'A' + 'a') : inChar;
}

static bool EEModSyncSameIgnoringCase(const std::string& inLeft, const std::string& inRight)
{
    if (inLeft.size() != inRight.size())
        return false;
    for (size_t i = 0; i < inLeft.size(); i++) {
        if (EEModSyncLower(inLeft[i]) != EEModSyncLower(inRight[i]))
            return false;
    }
    return true;
}

bool EEModSyncIsCodeExtension(const std::string& inName)
{
    // (what a program, a system's loader or a script's interpreter runs or loads: a synced file is never one, so that
    // no mod's code is ever tempted to hand one to them. The game itself runs none of the synced files whatever
    // their name: ee/EEModSync.h)
    static const char* const kCode[] = {
        "dll",  "so",   "dylib", "exe", "com",  "bat",  "cmd",  "ps1", "psm1", "psd1", "vbs",  "vbe",  "js",   "jse",
        "mjs",  "wsf",  "wsh",   "msi", "msp",  "mst",  "scr",  "cpl", "lnk",  "url",  "reg",  "sh",   "bash", "zsh",
        "csh",  "ksh",  "fish",  "command", "app", "jar", "class", "py", "pyc", "pyo", "pyw",  "pl",   "rb",   "php",
        "lua",  "luac", "sys",   "drv", "ocx",  "ax",   "efi",  "hta", "inf",  "scf",  "chm",  "ws",   "gadget",
        "application", "xbap", "appimage", "run", "bin", "elf", "o", "a", "lib", "obj", "wasm", "swf", "vb", "vba",
        "applescript", "scpt", "workflow", "action", "pkg", "dmg", "deb", "rpm", "apk", "ipa", "xpi", "crx", "nexe",
        "node", "jsx", "ts", "html", "htm", "xhtml", "svg", "mht", "mhtml", "desktop", "service", "plist"};
    const size_t theDot = inName.find_last_of('.');
    if (theDot == std::string::npos)
        return false;
    const std::string theExtension = inName.substr(theDot + 1);
    for (size_t i = 0; i < sizeof(kCode) / sizeof(kCode[0]); i++) {
        if (EEModSyncSameIgnoringCase(theExtension, kCode[i]))
            return true;
    }
    return false;
}

// Whether inPart is a valid part of a path: its characters, its first and last, no device name of Windows; '*' only
// when inMayMatch (an entry's file name) -> false with outWhy
static bool EEModSyncIsValidPart(const std::string& inPart, bool inMayMatch, std::string& outWhy)
{
    if (inPart.empty()) {
        outWhy = "an empty part (two '/' in a row, or one at its start or end)";
        return false;
    }
    for (size_t i = 0; i < inPart.size(); i++) {
        const char c = inPart[i];
        // (punctuation a file name may hold on every system, with no meaning in a path or a formatted text: a copy
        // Windows names "x - Copy (2).txt" is taken)
        const bool theIsPlain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                                (c != 0 && strchr(" ._-()[]+&',!#@=~", c) != NULL) || (inMayMatch && c == '*');
        if (!theIsPlain) {
            outWhy = "a part holds a character other than a letter, a digit or one of  ._-()[]+&',!#@=~";
            return false;
        }
    }
    if (inPart[0] == '.') {
        outWhy = "a part starts with '.'";
        return false;
    }
    if (inPart[inPart.size() - 1] == '.' || inPart[inPart.size() - 1] == ' ' || inPart[0] == ' ') {
        outWhy = "a part starts with a space or ends with '.' or a space";
        return false;
    }
    // (Windows's device names, with any extension: a name that is a device there opens the device)
    const std::string theStem = inPart.substr(0, inPart.find('.'));
    static const char* const kDevices[] = {"con", "prn", "aux", "nul", "conin$", "conout$"};
    bool theIsDevice = false;
    for (size_t i = 0; i < sizeof(kDevices) / sizeof(kDevices[0]); i++)
        theIsDevice = theIsDevice || EEModSyncSameIgnoringCase(theStem, kDevices[i]);
    if (theStem.size() == 4 && (EEModSyncSameIgnoringCase(theStem.substr(0, 3), "com") ||
                                EEModSyncSameIgnoringCase(theStem.substr(0, 3), "lpt")) &&
        theStem[3] >= '0' && theStem[3] <= '9')
        theIsDevice = true;
    if (theIsDevice) {
        outWhy = "a part is a device's name on Windows";
        return false;
    }
    return true;
}

// inPath's parts between '/' -> false with outWhy when it is too long or a part is not valid (the last may match
// when inIsEntry)
static bool EEModSyncSplit(const std::string& inPath, bool inIsEntry, std::vector<std::string>& outParts,
                           std::string& outWhy)
{
    outParts.clear();
    if (inPath.size() > kLongestSyncedPath) {
        outWhy = "is longer than " + std::to_string(kLongestSyncedPath) + " bytes";
        return false;
    }
    size_t theStart = 0;
    for (;;) {
        size_t theSlash = inPath.find('/', theStart);
        const bool theIsLast = theSlash == std::string::npos;
        if (theIsLast)
            theSlash = inPath.size();
        outParts.push_back(inPath.substr(theStart, theSlash - theStart));
        if (!EEModSyncIsValidPart(outParts.back(), inIsEntry && theIsLast, outWhy)) {
            outWhy = "breaks a rule: " + outWhy;
            return false;
        }
        if (theIsLast)
            break;
        theStart = theSlash + 1;
    }
    return true;
}

bool EEModSyncIsValidPath(const std::string& inPath, std::string& outWhy)
{
    std::vector<std::string> theParts;
    // (outWhy never holds the path: a received one is a stranger's bytes until it is found valid)
    if (!EEModSyncSplit(inPath, false, theParts, outWhy)) {
        outWhy = "a path " + outWhy;
        return false;
    }
    if (EEModSyncIsCodeExtension(theParts.back())) {
        outWhy = "a path is of a kind of code";
        return false;
    }
    return true;
}

bool EEModSyncParseEntries(const std::string& inText, std::vector<std::string>& outEntries, std::string& outWhy)
{
    outEntries.clear();
    size_t theStart = 0;
    while (theStart <= inText.size()) {
        size_t theComma = inText.find(',', theStart);
        if (theComma == std::string::npos)
            theComma = inText.size();
        std::string theEntry = EEModSyncTrim(inText.substr(theStart, theComma - theStart));
        theStart = theComma + 1;
        if (theEntry.empty())
            continue;
        std::replace(theEntry.begin(), theEntry.end(), '\\', '/');
        std::vector<std::string> theParts;
        std::string theWhy;
        if (!EEModSyncSplit(theEntry, true, theParts, theWhy)) {
            outWhy = "the entry \"" + theEntry + "\": " + theWhy;
            return false;
        }
        // (its file name ends in an extension of its own, '*' before it only: what it matches is of that kind)
        const std::string& theName = theParts.back();
        const size_t theDot = theName.find_last_of('.');
        if (theDot == std::string::npos || theDot + 1 == theName.size() ||
            theName.find('*', theDot) != std::string::npos) {
            outWhy = "the entry \"" + theEntry + "\" does not end in an extension of its own (\"*.txt\", \"a.txt\")";
            return false;
        }
        if (EEModSyncIsCodeExtension(theName)) {
            outWhy = "the entry \"" + theEntry + "\" names a kind of code (" + theName.substr(theDot) +
                     "): synced files are data only";
            return false;
        }
        outEntries.push_back(theEntry);
    }
    return true;
}

// Whether the name inName matches inPattern ('*' any run, ASCII case ignored)
static bool EEModSyncNameMatches(const std::string& inPattern, const std::string& inName)
{
    size_t p = 0, n = 0, theStar = std::string::npos, theStarName = 0;
    while (n < inName.size()) {
        if (p < inPattern.size() && inPattern[p] == '*') {
            theStar = p++;
            theStarName = n;
        } else if (p < inPattern.size() && EEModSyncLower(inPattern[p]) == EEModSyncLower(inName[n])) {
            p++;
            n++;
        } else if (theStar != std::string::npos) {
            p = theStar + 1;
            n = ++theStarName;
        } else
            return false;
    }
    while (p < inPattern.size() && inPattern[p] == '*')
        p++;
    return p == inPattern.size();
}

bool EEModSyncMatches(const std::string& inEntry, const std::string& inPath)
{
    const size_t theEntrySlash = inEntry.find_last_of('/');
    const size_t thePathSlash = inPath.find_last_of('/');
    const std::string theEntryFolder = theEntrySlash == std::string::npos ? "" : inEntry.substr(0, theEntrySlash);
    const std::string thePathFolder = thePathSlash == std::string::npos ? "" : inPath.substr(0, thePathSlash);
    if (theEntryFolder != thePathFolder)
        return false;
    return EEModSyncNameMatches(theEntrySlash == std::string::npos ? inEntry : inEntry.substr(theEntrySlash + 1),
                                thePathSlash == std::string::npos ? inPath : inPath.substr(thePathSlash + 1));
}

uint64_t EEModSyncDigest(const void* inBytes, size_t inSize)
{
    uint64_t theDigest = 0xcbf29ce484222325ull;
    const unsigned char* theBytes = (const unsigned char*)inBytes;
    for (size_t i = 0; i < inSize; i++)
        theDigest = (theDigest ^ theBytes[i]) * 0x100000001b3ull;
    const uint64_t theSize = (uint64_t)inSize;
    for (int i = 0; i < 8; i++)
        theDigest = (theDigest ^ (unsigned char)(theSize >> (8 * i))) * 0x100000001b3ull;
    return theDigest;
}

// A file of this PC's whole: false when it cannot be read, or is longer than kLongestSyncedFile (outWhy)
static bool EEModSyncReadFile(const std::string& inPath, std::string& outBytes, std::string& outWhy)
{
    PlatFile* theFile = PlatFileOpen(inPath.c_str(), PLAT_FILE_READ);
    if (theFile == NULL) {
        outWhy = "it cannot be read";
        return false;
    }
    const uint32_t theSize = PlatFileGetSize(theFile);
    bool theOK = theSize != 0xFFFFFFFFu && theSize <= kLongestSyncedFile;
    outWhy = theOK ? "" : (theSize == 0xFFFFFFFFu ? "its size cannot be read"
                                                  : "it is longer than " + std::to_string(kLongestSyncedFile) + " bytes");
    if (theOK) {
        outBytes.assign(theSize, '\0');
        uint32_t theRead = 0;
        theOK = theSize == 0 || (PlatFileRead(theFile, &outBytes[0], theSize, &theRead) && theRead == theSize);
        if (!theOK)
            outWhy = "it cannot be read";
        // (a file of 4 GiB or more has its size cut to 32 bits: it goes on after the bytes that size counts)
        char theMore = 0;
        uint32_t theMoreRead = 0;
        if (theOK && PlatFileRead(theFile, &theMore, 1, &theMoreRead) && theMoreRead != 0) {
            theOK = false;
            outWhy = "it is longer than " + std::to_string(kLongestSyncedFile) + " bytes";
        }
    }
    PlatFileClose(theFile);
    return theOK;
}

static bool EEModSyncByPath(const EEModSyncedFile& inLeft, const EEModSyncedFile& inRight)
{
    return inLeft.mPath < inRight.mPath;   // (std::string's order: the bytes', unsigned)
}

void EEModSyncReadOwn(const std::vector<EEModSyncDeclaration>& inMods, std::vector<EEModSyncedMod>& outSet,
                      std::vector<std::string>& outNotes)
{
    outSet.clear();
    size_t theFiles = 0, theBytes = 0;
    for (size_t m = 0; m < inMods.size(); m++) {
        const EEModSyncDeclaration& theMod = inMods[m];
        // (the names every entry matches in its folder, each once)
        std::set<std::string> thePaths;
        for (size_t e = 0; e < theMod.mEntries.size(); e++) {
            const std::string& theEntry = theMod.mEntries[e];
            const size_t theSlash = theEntry.find_last_of('/');
            const std::string theFolder = theSlash == std::string::npos ? "" : theEntry.substr(0, theSlash + 1);
            std::string theGameFolder = theFolder;
            std::replace(theGameFolder.begin(), theGameFolder.end(), '/', '\\');
            PlatFindData theFound;
            PlatFind* theFind = PlatFindFirst((theMod.mDirectory + theGameFolder + "*").c_str(), &theFound);
            if (theFind == NULL)
                continue;
            do {
                if ((theFound.mAttributes & PLAT_ATTR_DIRECTORY) != 0)
                    continue;
                const std::string thePath = theFolder + theFound.mName;
                if (!EEModSyncMatches(theEntry, thePath))
                    continue;
                std::string theWhy;
                if (!EEModSyncIsValidPath(thePath, theWhy))
                    outNotes.push_back(theMod.mID + ": " + thePath + ": " + theWhy + ": left out");
                else
                    thePaths.insert(thePath);
            } while (PlatFindNext(theFind, &theFound) == PLAT_FILE_OK);
            PlatFindClose(theFind);
        }
        EEModSyncedMod theSynced;
        theSynced.mID = theMod.mID;
        for (std::set<std::string>::const_iterator it = thePaths.begin(); it != thePaths.end(); ++it) {
            // (two names alike but for their letters' case are one file on some systems: the first is taken)
            bool theIsTwin = false;
            for (size_t i = 0; i < theSynced.mFiles.size() && !theIsTwin; i++)
                theIsTwin = EEModSyncSameIgnoringCase(theSynced.mFiles[i].mPath, *it);
            if (theIsTwin) {
                outNotes.push_back(theMod.mID + ": " + *it + " differs from another file only by its letters' case: left out");
                continue;
            }
            EEModSyncedFile theFile;
            theFile.mPath = *it;
            std::string theGamePath = *it;
            std::replace(theGamePath.begin(), theGamePath.end(), '/', '\\');
            std::string theWhy;
            if (!EEModSyncReadFile(theMod.mDirectory + theGamePath, theFile.mBytes, theWhy)) {
                outNotes.push_back(theMod.mID + ": " + *it + ": " + theWhy + ": left out");
                continue;
            }
            if (theFiles + 1 > kMostSyncedFiles || theBytes + theFile.mBytes.size() > kMostSyncedBytes) {
                outNotes.push_back(theMod.mID + ": " + *it + ": over the limits of a game's synced files (" +
                                   std::to_string(kMostSyncedFiles) + " files, " + std::to_string(kMostSyncedBytes) +
                                   " bytes): left out");
                continue;
            }
            theFile.mSize = (uint32_t)theFile.mBytes.size();
            theFile.mDigest = EEModSyncDigest(theFile.mBytes.data(), theFile.mBytes.size());
            theFiles++;
            theBytes += theFile.mBytes.size();
            theSynced.mFiles.push_back(theFile);
        }
        outSet.push_back(theSynced);
    }
}

// ---- the stream: each number little-endian

static void EEModSyncPut(std::string& ioStream, uint64_t inValue, int inBytes)
{
    for (int i = 0; i < inBytes; i++)
        ioStream += (char)(unsigned char)(inValue >> (8 * i));
}

std::string EEModSyncEncode(const std::vector<EEModSyncedMod>& inSet, const std::set<uint64_t>* inHas)
{
    std::string theStream;
    EEModSyncPut(theStream, inSet.size(), 4);
    for (size_t m = 0; m < inSet.size(); m++) {
        const EEModSyncedMod& theMod = inSet[m];
        EEModSyncPut(theStream, theMod.mID.size(), 1);
        theStream += theMod.mID;
        EEModSyncPut(theStream, theMod.mFiles.size(), 4);
        for (size_t f = 0; f < theMod.mFiles.size(); f++) {
            const EEModSyncedFile& theFile = theMod.mFiles[f];
            EEModSyncPut(theStream, theFile.mPath.size(), 2);
            theStream += theFile.mPath;
            EEModSyncPut(theStream, theFile.mBytes.size(), 4);
            EEModSyncPut(theStream, theFile.mDigest, 8);
            const bool theIsCarried = inHas == NULL || inHas->count(theFile.mDigest) == 0;
            EEModSyncPut(theStream, theIsCarried ? 1 : 0, 1);
            if (theIsCarried)
                theStream += theFile.mBytes;
        }
    }
    return theStream;
}

// A received stream read with every count checked against what is left (EEModSyncDecode)
class EEModSyncReader {
public:
    EEModSyncReader(const std::string& inStream) : mStream(inStream), mAt(0) {}
    bool Take(size_t inBytes, uint64_t& outValue)
    {
        if (inBytes > mStream.size() - mAt)
            return false;
        outValue = 0;
        for (size_t i = 0; i < inBytes; i++)
            outValue |= (uint64_t)(unsigned char)mStream[mAt + i] << (8 * i);
        mAt += inBytes;
        return true;
    }
    bool TakeBytes(uint64_t inBytes, std::string& outBytes)
    {
        if (inBytes > mStream.size() - mAt)
            return false;
        outBytes.assign(mStream, mAt, (size_t)inBytes);
        mAt += (size_t)inBytes;
        return true;
    }
    bool IsAtEnd() const { return mAt == mStream.size(); }

private:
    const std::string& mStream;
    size_t mAt;
};

bool EEModSyncDecode(const std::string& inStream, std::vector<EEModSyncedMod>& outSet, std::string& outWhy)
{
    outSet.clear();
    if (inStream.size() > kLongestSyncedStream) {
        outWhy = "the host's files are longer than a game's limits";
        return false;
    }
    EEModSyncReader theReader(inStream);
    uint64_t theModCount = 0, theFiles = 0, theBytes = 0;
    if (!theReader.Take(4, theModCount) || theModCount > kMostSyncedFiles) {
        outWhy = "the host's files are not whole";
        return false;
    }
    for (uint64_t m = 0; m < theModCount; m++) {
        EEModSyncedMod theMod;
        uint64_t theLength = 0, theFileCount = 0;
        if (!theReader.Take(1, theLength) || theLength == 0 || theLength > kLongestSyncedID ||
            !theReader.TakeBytes(theLength, theMod.mID) || !theReader.Take(4, theFileCount) ||
            theFileCount > kMostSyncedFiles - theFiles) {
            outWhy = "the host's files are not whole";
            return false;
        }
        theFiles += theFileCount;
        for (uint64_t f = 0; f < theFileCount; f++) {
            EEModSyncedFile theFile;
            uint64_t theSize = 0, theCarried = 0;
            if (!theReader.Take(2, theLength) || !theReader.TakeBytes(theLength, theFile.mPath) ||
                !theReader.Take(4, theSize) || !theReader.Take(8, theFile.mDigest) || !theReader.Take(1, theCarried) ||
                theCarried > 1) {
                outWhy = "the host's files are not whole";
                return false;
            }
            if (!EEModSyncIsValidPath(theFile.mPath, outWhy)) {
                outWhy = "the host's files: " + outWhy;
                return false;
            }
            // (a mod's files in the order of their paths' bytes, each once: the order a host puts them in)
            if (!theMod.mFiles.empty() && !(theMod.mFiles.back().mPath < theFile.mPath)) {
                outWhy = "the host's files are not in order";
                return false;
            }
            if (theSize > kLongestSyncedFile || theSize > kMostSyncedBytes - theBytes) {
                outWhy = "the host's files are over the limits of a game's synced files";
                return false;
            }
            theBytes += theSize;
            theFile.mSize = (uint32_t)theSize;
            theFile.mIsCarried = theCarried != 0;
            if (theFile.mIsCarried && !theReader.TakeBytes(theSize, theFile.mBytes)) {
                outWhy = "the host's files are not whole";
                return false;
            }
            theMod.mFiles.push_back(theFile);
        }
        outSet.push_back(theMod);
    }
    if (!theReader.IsAtEnd()) {
        outWhy = "the host's files have bytes after their end";
        return false;
    }
    return true;
}

bool EEModSyncResolve(std::vector<EEModSyncedMod>& ioSet, const std::vector<EEModSyncDeclaration>& inMods,
                      const std::vector<EEModSyncedMod>& inOwn, std::string& outWhy)
{
    if (ioSet.size() != inMods.size()) {
        outWhy = "the host's files are of " + std::to_string(ioSet.size()) + " mods, this game's of " +
                 std::to_string(inMods.size());
        return false;
    }
    // (this PC's own files by their digest: the files the host did not send because the player has them)
    std::map<uint64_t, const EEModSyncedFile*> theOwn;
    for (size_t m = 0; m < inOwn.size(); m++) {
        for (size_t f = 0; f < inOwn[m].mFiles.size(); f++)
            theOwn[inOwn[m].mFiles[f].mDigest] = &inOwn[m].mFiles[f];
    }
    for (size_t m = 0; m < ioSet.size(); m++) {
        EEModSyncedMod& theMod = ioSet[m];
        if (theMod.mID != inMods[m].mID) {
            // (the host's id is not shown: only one equal to this PC's own is, below)
            outWhy = "the host's files are of another mod where this game runs " + inMods[m].mID;
            return false;
        }
        for (size_t f = 0; f < theMod.mFiles.size(); f++) {
            EEModSyncedFile& theFile = theMod.mFiles[f];
            bool theIsDeclared = false;
            for (size_t e = 0; e < inMods[m].mEntries.size() && !theIsDeclared; e++)
                theIsDeclared = EEModSyncMatches(inMods[m].mEntries[e], theFile.mPath);
            if (!theIsDeclared) {
                outWhy = theMod.mID + ": the host sent " + theFile.mPath + ", which the mod's Sync does not name";
                return false;
            }
            for (size_t i = 0; i < f; i++) {
                if (EEModSyncSameIgnoringCase(theMod.mFiles[i].mPath, theFile.mPath)) {
                    outWhy = theMod.mID + ": the host sent " + theFile.mPath + " twice";
                    return false;
                }
            }
            if (!theFile.mIsCarried) {
                std::map<uint64_t, const EEModSyncedFile*>::const_iterator theHad = theOwn.find(theFile.mDigest);
                if (theHad == theOwn.end() || theHad->second->mBytes.size() != theFile.mSize) {
                    outWhy = theMod.mID + ": the host did not send " + theFile.mPath +
                             ", and this PC has no file like it (has one changed since the join?)";
                    return false;
                }
                theFile.mBytes = theHad->second->mBytes;
                theFile.mIsCarried = true;
            }
            if (theFile.mBytes.size() != theFile.mSize ||
                EEModSyncDigest(theFile.mBytes.data(), theFile.mBytes.size()) != theFile.mDigest) {
                outWhy = theMod.mID + ": " + theFile.mPath + " came with other bytes than the host's";
                return false;
            }
        }
    }
    return true;
}

void EEModSyncOwnDigests(const std::vector<EEModSyncedMod>& inSet, std::vector<uint64_t>& outDigests)
{
    outDigests.clear();
    for (size_t m = 0; m < inSet.size(); m++) {
        for (size_t f = 0; f < inSet[m].mFiles.size() && outDigests.size() < kMostSyncedFiles; f++)
            outDigests.push_back(inSet[m].mFiles[f].mDigest);
    }
}
