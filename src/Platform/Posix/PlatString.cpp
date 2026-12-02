// Platform layer, POSIX: the MSVC runtime's string functions (include/platform/PlatString.h).
//
// The text is in the game's code page (PlatSetCodePage): Windows' ANSI code pages from tables made at build time
// (tools/codepages.py -> PlatCodePageTables.h). The multibyte functions step over a double-byte code page's
// characters (a lead byte 0x81..0xFE and its trail byte) as MSVC's do once _setmbcp has chosen that code page; in a
// single-byte one every byte is a character. Case mapping is ASCII only, as MSVC's in the "C" locale, and never
// touches a trail byte (which can be an ASCII letter's value).
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <mutex>
#include <unordered_map>

#include "PlatCodePageTables.h"
#include "platform/PlatString.h"

namespace {

inline int Lower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

inline int Upper(unsigned char c)
{
    return c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c;
}

const PlatCodePageTable* FindTable(uint32_t inCodePage)
{
    for (const PlatCodePageTable& theTable : kCodePageTables)
        if (theTable.mCodePage == inCodePage)
            return &theTable;
    return NULL;
}

std::atomic<const PlatCodePageTable*> sTable(FindTable(1252));

inline const PlatCodePageTable* Table()
{
    return sTable.load(std::memory_order_acquire);
}

inline bool IsLead(const PlatCodePageTable* inTable, unsigned char inByte)
{
    return inTable->mDouble != NULL && inByte >= PLAT_CODE_PAGE_FIRST_LEAD && inByte <= 0xFE;
}

// the bytes of the character at p: 2 for a lead byte with a trail byte after it, else 1 (0 at the terminator)
inline size_t CharacterBytes(const PlatCodePageTable* inTable, const unsigned char* p)
{
    if (*p == 0)
        return 0;
    return IsLead(inTable, *p) && p[1] != 0 ? 2 : 1;
}

// the character at p as _mbsnextc gives it: a lead and trail byte as (lead << 8) | trail
inline unsigned int CharacterAt(const PlatCodePageTable* inTable, const unsigned char* p, size_t* outBytes)
{
    size_t n = CharacterBytes(inTable, p);
    *outBytes = n;
    return n == 2 ? (static_cast<unsigned int>(p[0]) << 8) | p[1] : *p;
}

// the wide character of one character's bytes in a table, '?' for none
uint32_t WideOf(const PlatCodePageTable* inTable, const unsigned char* p, size_t inBytes)
{
    if (inBytes == 2) {
        uint16_t c = inTable->mDouble[(p[0] - PLAT_CODE_PAGE_FIRST_LEAD) * 256 + p[1]];
        return c ? c : '?';
    }
    if (*p == 0)
        return 0;
    uint16_t c = inTable->mSingle[*p];
    return c ? c : '?';
}

// a table's characters -> their bytes (one byte, or (lead << 8) | trail), made at its first use
const std::unordered_map<uint32_t, uint16_t>& BytesOf(const PlatCodePageTable* inTable)
{
    static std::mutex sLock;
    static std::unordered_map<const PlatCodePageTable*, std::unordered_map<uint32_t, uint16_t>> sMaps;
    std::lock_guard<std::mutex> theLock(sLock);
    auto theFound = sMaps.find(inTable);
    if (theFound != sMaps.end())
        return theFound->second;
    std::unordered_map<uint32_t, uint16_t>& theMap = sMaps[inTable];
    if (inTable->mDouble != NULL)
        for (unsigned int theLead = PLAT_CODE_PAGE_FIRST_LEAD; theLead <= 0xFE; theLead++)
            for (unsigned int theTrail = 0; theTrail < 256; theTrail++) {
                uint16_t c = inTable->mDouble[(theLead - PLAT_CODE_PAGE_FIRST_LEAD) * 256 + theTrail];
                if (c && theMap.find(c) == theMap.end())
                    theMap[c] = static_cast<uint16_t>((theLead << 8) | theTrail);
            }
    for (unsigned int b = 0; b < 256; b++)   // (a single byte over a pair of the same character)
        if (inTable->mSingle[b] || b == 0)
            theMap[inTable->mSingle[b]] = static_cast<uint16_t>(b);
    return theMap;
}

}   // namespace

// ---- byte strings

extern "C" int PlatStrICmp(const char* inLeft, const char* inRight)
{
    // MSVC: both sides lower-cased, compared as unsigned bytes
    const unsigned char* a = reinterpret_cast<const unsigned char*>(inLeft);
    const unsigned char* b = reinterpret_cast<const unsigned char*>(inRight);
    for (;; a++, b++) {
        int x = Lower(*a), y = Lower(*b);
        if (x != y || x == 0)
            return x - y;
    }
}

extern "C" int PlatStrNICmp(const char* inLeft, const char* inRight, size_t inCount)
{
    const unsigned char* a = reinterpret_cast<const unsigned char*>(inLeft);
    const unsigned char* b = reinterpret_cast<const unsigned char*>(inRight);
    for (; inCount > 0; inCount--, a++, b++) {
        int x = Lower(*a), y = Lower(*b);
        if (x != y || x == 0)
            return x - y;
    }
    return 0;
}

extern "C" char* PlatIToA(int inValue, char* outBuffer, int inRadix)
{
    // MSVC _itoa: a minus sign only in radix 10; other radices format the value's 32-bit two's complement
    char theDigits[34];
    int n = 0;
    bool theNegative = inRadix == 10 && inValue < 0;
    unsigned int theValue = theNegative ? 0u - static_cast<unsigned int>(inValue) : static_cast<unsigned int>(inValue);
    if (inRadix < 2 || inRadix > 36) {
        outBuffer[0] = 0;
        return outBuffer;
    }
    do {
        unsigned int d = theValue % static_cast<unsigned int>(inRadix);
        theDigits[n++] = static_cast<char>(d < 10 ? '0' + d : 'a' + d - 10);
        theValue /= static_cast<unsigned int>(inRadix);
    } while (theValue);
    char* p = outBuffer;
    if (theNegative)
        *p++ = '-';
    while (n > 0)
        *p++ = theDigits[--n];
    *p = 0;
    return outBuffer;
}

extern "C" char* PlatStrDup(const char* inString)
{
    return inString ? strdup(inString) : NULL;
}

// ---- multibyte strings (in the game's code page)

extern "C" size_t PlatMbsLen(const unsigned char* inString)
{
    const PlatCodePageTable* theTable = Table();
    size_t n = 0;
    for (size_t theBytes; (theBytes = CharacterBytes(theTable, inString)) != 0; inString += theBytes)
        n++;
    return n;
}

extern "C" size_t PlatMbsNBCnt(const unsigned char* inString, size_t inCharacters)
{
    const PlatCodePageTable* theTable = Table();
    const unsigned char* p = inString;
    for (size_t theBytes; inCharacters > 0 && (theBytes = CharacterBytes(theTable, p)) != 0; inCharacters--)
        p += theBytes;
    return static_cast<size_t>(p - inString);
}

extern "C" size_t PlatMbsNCCnt(const unsigned char* inString, size_t inBytes)
{
    const PlatCodePageTable* theTable = Table();
    size_t n = 0, i = 0;
    for (size_t theBytes; i < inBytes && (theBytes = CharacterBytes(theTable, inString + i)) != 0; i += theBytes)
        n++;
    return n;
}

extern "C" unsigned char* PlatMbsInc(const unsigned char* inCurrent)
{
    size_t theBytes = CharacterBytes(Table(), inCurrent);
    return const_cast<unsigned char*>(inCurrent + (theBytes ? theBytes : 1));
}

extern "C" unsigned char* PlatMbsNInc(const unsigned char* inCurrent, size_t inCharacters)
{
    if (!inCurrent)
        return NULL;
    return const_cast<unsigned char*>(inCurrent + PlatMbsNBCnt(inCurrent, inCharacters));
}

extern "C" unsigned char* PlatMbsDec(const unsigned char* inStart, const unsigned char* inCurrent)
{
    if (inCurrent <= inStart)
        return NULL;
    const PlatCodePageTable* theTable = Table();
    const unsigned char* p = inStart;   // (the characters from the start: a trail byte can look like a lead byte)
    for (;;) {
        const unsigned char* theNext = p + (IsLead(theTable, *p) && p + 1 < inCurrent ? 2 : 1);
        if (theNext >= inCurrent)
            return const_cast<unsigned char*>(p);
        p = theNext;
    }
}

extern "C" int PlatMbsCmp(const unsigned char* inLeft, const unsigned char* inRight)
{
    // (bytes compare as the characters do: a lead byte is above every single byte it can meet)
    int c = strcmp(reinterpret_cast<const char*>(inLeft), reinterpret_cast<const char*>(inRight));
    return c < 0 ? -1 : c > 0 ? 1 : 0;
}

// compares up to inCharacters characters (SIZE_MAX: all), up to inBytes bytes, single bytes folded to upper case
// when inFold (_mbsicmp folds to upper case: it differs from _stricmp for the bytes between 'Z' and 'a')
static int CompareCharacters(const unsigned char* inLeft, const unsigned char* inRight, size_t inCharacters,
                             size_t inBytes, bool inFold)
{
    const PlatCodePageTable* theTable = Table();
    size_t theDone = 0;
    for (; inCharacters > 0 && theDone < inBytes; inCharacters--) {
        size_t a, b;
        unsigned int x = CharacterAt(theTable, inLeft, &a), y = CharacterAt(theTable, inRight, &b);
        if (inFold) {
            x = a == 1 ? static_cast<unsigned int>(Upper(static_cast<unsigned char>(x))) : x;
            y = b == 1 ? static_cast<unsigned int>(Upper(static_cast<unsigned char>(y))) : y;
        }
        if (theDone + a > inBytes || theDone + b > inBytes) {   // (a pair cut by the count: its lead byte alone)
            x = *inLeft;
            y = *inRight;
            if (inFold) {
                x = static_cast<unsigned int>(Upper(static_cast<unsigned char>(x)));
                y = static_cast<unsigned int>(Upper(static_cast<unsigned char>(y)));
            }
            return x == y ? 0 : x < y ? -1 : 1;
        }
        if (x != y)
            return x < y ? -1 : 1;
        if (x == 0)
            return 0;
        inLeft += a;
        inRight += b;
        theDone += a;
    }
    return 0;
}

extern "C" int PlatMbsICmp(const unsigned char* inLeft, const unsigned char* inRight)
{
    return CompareCharacters(inLeft, inRight, SIZE_MAX, SIZE_MAX, true);
}

extern "C" int PlatMbsNCmp(const unsigned char* inLeft, const unsigned char* inRight, size_t inCharacters)
{
    return CompareCharacters(inLeft, inRight, inCharacters, SIZE_MAX, false);
}

extern "C" int PlatMbsNBCmp(const unsigned char* inLeft, const unsigned char* inRight, size_t inBytes)
{
    int c = strncmp(reinterpret_cast<const char*>(inLeft), reinterpret_cast<const char*>(inRight), inBytes);
    return c < 0 ? -1 : c > 0 ? 1 : 0;
}

extern "C" int PlatMbsNBICmp(const unsigned char* inLeft, const unsigned char* inRight, size_t inBytes)
{
    return CompareCharacters(inLeft, inRight, SIZE_MAX, inBytes, true);
}

extern "C" unsigned char* PlatMbsNCpy(unsigned char* outDest, const unsigned char* inSource, size_t inCharacters)
{
    // the first n characters; as strncpy, padded with zeros when the source has fewer (one per missing character),
    // no terminator when it has n or more
    const PlatCodePageTable* theTable = Table();
    size_t i = 0;
    for (size_t theBytes; inCharacters > 0 && (theBytes = CharacterBytes(theTable, inSource + i)) != 0; inCharacters--)
        for (size_t k = 0; k < theBytes; k++, i++)
            outDest[i] = inSource[i];
    for (; inCharacters > 0; inCharacters--)
        outDest[i++] = 0;
    return outDest;
}

extern "C" unsigned char* PlatMbsNBCat(unsigned char* ioDest, const unsigned char* inSource, size_t inBytes)
{
    // at most n bytes of the source, never half a character: a lead byte whose trail byte is not copied is not
    const PlatCodePageTable* theTable = Table();
    unsigned char* p = ioDest + strlen(reinterpret_cast<char*>(ioDest));
    size_t i = 0;
    for (size_t theBytes; (theBytes = CharacterBytes(theTable, inSource + i)) != 0 && i + theBytes <= inBytes;
         i += theBytes)
        for (size_t k = 0; k < theBytes; k++)
            *p++ = inSource[i + k];
    *p = 0;
    return ioDest;
}

extern "C" unsigned char* PlatMbsChr(const unsigned char* inString, unsigned int inCharacter)
{
    const PlatCodePageTable* theTable = Table();
    for (const unsigned char* p = inString;;) {
        size_t theBytes;
        unsigned int c = CharacterAt(theTable, p, &theBytes);
        if (c == inCharacter)
            return const_cast<unsigned char*>(p);
        if (theBytes == 0)
            return NULL;
        p += theBytes;
    }
}

extern "C" unsigned char* PlatMbsLwr(unsigned char* ioString)
{
    const PlatCodePageTable* theTable = Table();
    for (unsigned char* p = ioString; *p;) {
        size_t theBytes = CharacterBytes(theTable, p);
        if (theBytes == 1)
            *p = static_cast<unsigned char>(Lower(*p));
        p += theBytes;
    }
    return ioString;
}

extern "C" unsigned char* PlatMbsUpr(unsigned char* ioString)
{
    const PlatCodePageTable* theTable = Table();
    for (unsigned char* p = ioString; *p;) {
        size_t theBytes = CharacterBytes(theTable, p);
        if (theBytes == 1)
            *p = static_cast<unsigned char>(Upper(*p));
        p += theBytes;
    }
    return ioString;
}

extern "C" int PlatIsMbcSpace(unsigned int inCharacter)
{
    return inCharacter == ' ' || (inCharacter >= 0x09 && inCharacter <= 0x0D);
}

extern "C" int PlatIsMbcDigit(unsigned int inCharacter)
{
    return inCharacter >= '0' && inCharacter <= '9';
}

extern "C" int PlatIsMbbLead(unsigned int inByte)
{
    return inByte < 256 && IsLead(Table(), static_cast<unsigned char>(inByte)) ? 1 : 0;
}

// ---- the game's code page

extern "C" void PlatSetCodePage(uint32_t inCodePage)
{
    const PlatCodePageTable* theTable = FindTable(inCodePage);
    sTable.store(theTable ? theTable : FindTable(1252), std::memory_order_release);
}

extern "C" uint32_t PlatGetCodePage(void)
{
    return Table()->mCodePage;
}

extern "C" uint32_t PlatCodePageOfLanguage(uint16_t inLanguage)
{
    // (Windows' LOCALE_IDEFAULTANSICODEPAGE of each language, by its primary language and, for Chinese, its
    // sublanguage)
    const unsigned int thePrimary = inLanguage & 0x3FF, theSub = inLanguage >> 10;
    switch (thePrimary) {
    case 0x04:   // Chinese: Taiwan, Hong Kong and Macao traditional (950), the PRC and Singapore simplified (936)
        return theSub == 2 || theSub == 4 ? 936 : 950;
    case 0x12:   // Korean
        return 949;
    case 0x02: case 0x19: case 0x22: case 0x23: case 0x2F: case 0x3F: case 0x40: case 0x44: case 0x50:
        return 1251;   // Bulgarian, Russian, Ukrainian, Belarusian, Macedonian, Kazakh, Kyrgyz, Tatar, Mongolian
    case 0x05: case 0x0E: case 0x15: case 0x18: case 0x1B: case 0x1C: case 0x24:
        return 1250;   // Czech, Hungarian, Polish, Romanian, Slovak, Albanian, Slovenian
    case 0x1A:   // Croatian (Latin, 1250); Serbian and Bosnian in Cyrillic (1251)
        return theSub == 3 || theSub == 7 || theSub == 8 ? 1251 : 1250;
    default:
        return 1252;
    }
}

// ---- the game's text <-> wide characters

extern "C" uint32_t PlatTextToWide(const char* inText, uint32_t inLength, wchar_t* outText, uint32_t inCapacity)
{
    if (!inText)
        inText = "";
    const PlatCodePageTable* theTable = Table();
    const unsigned char* p = reinterpret_cast<const unsigned char*>(inText);
    uint32_t theLength = inLength == PLAT_TEXT_TERMINATED ? static_cast<uint32_t>(strlen(inText)) : inLength;
    uint32_t n = 0;
    for (uint32_t i = 0; i < theLength;) {
        size_t theBytes = IsLead(theTable, p[i]) && i + 1 < theLength ? 2 : 1;
        if (outText) {
            if (n >= inCapacity)
                break;
            outText[n] = static_cast<wchar_t>(IsLead(theTable, p[i]) && theBytes == 1 ? '?'
                                                                                    : WideOf(theTable, p + i, theBytes));
        }
        n++;
        i += static_cast<uint32_t>(theBytes);
    }
    if (outText && n < inCapacity)
        outText[n] = 0;
    return n;
}

extern "C" uint32_t PlatWideToText(const wchar_t* inText, uint32_t inLength, char* outText, uint32_t inCapacity)
{
    if (!inText)
        inText = L"";
    const PlatCodePageTable* theTable = Table();
    uint32_t theLength = inLength;
    if (inLength == PLAT_TEXT_TERMINATED)
        for (theLength = 0; inText[theLength]; theLength++) {
        }
    const std::unordered_map<uint32_t, uint16_t>* theBytesOf = NULL;
    uint32_t n = 0;
    for (uint32_t i = 0; i < theLength; i++) {
        uint32_t c = static_cast<uint32_t>(inText[i]);
        // a UTF-16 surrogate pair (wchar_t is 16 bits on Windows) is one character: one '?'
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < theLength && static_cast<uint32_t>(inText[i + 1]) >= 0xDC00
            && static_cast<uint32_t>(inText[i + 1]) < 0xE000)
            i++;
        uint16_t theBytes = '?';
        if (c < 0x80) {
            theBytes = static_cast<uint16_t>(c);
        } else {
            if (theBytesOf == NULL)
                theBytesOf = &BytesOf(theTable);
            auto theFound = theBytesOf->find(c);
            if (theFound != theBytesOf->end())
                theBytes = theFound->second;
        }
        uint32_t theCount = theBytes > 0xFF ? 2 : 1;
        if (outText) {
            if (n + theCount > inCapacity)
                break;
            if (theCount == 2)
                outText[n] = static_cast<char>(theBytes >> 8);
            outText[n + theCount - 1] = static_cast<char>(theBytes & 0xFF);
        }
        n += theCount;
    }
    if (outText && n < inCapacity)
        outText[n] = 0;
    return n;
}
