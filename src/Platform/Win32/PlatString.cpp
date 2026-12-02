// Platform layer, Win32: the MSVC runtime's string functions (include/platform/PlatString.h), called as before, and
// the game's code page on the system's own tables (MultiByteToWideChar, WideCharToMultiByte; _setmbcp for the
// multibyte functions).
#include <windows.h>
#include <mbctype.h>
#include <mbstring.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>

#include "platform/PlatString.h"

namespace {

std::atomic<uint32_t> sCodePage(1252);

// the code pages the platform layer has elsewhere too (tools/codepages.py): another is not taken, so that the game
// reads its text the same on every system
bool IsGameCodePage(uint32_t inCodePage)
{
    switch (inCodePage) {
    case 1250: case 1251: case 1252: case 936: case 949: case 950:
        return true;
    default:
        return false;
    }
}

}   // namespace

extern "C" int PlatStrICmp(const char* inLeft, const char* inRight)
{
    return _stricmp(inLeft, inRight);
}

extern "C" int PlatStrNICmp(const char* inLeft, const char* inRight, size_t inCount)
{
    return _strnicmp(inLeft, inRight, inCount);
}

extern "C" char* PlatIToA(int inValue, char* outBuffer, int inRadix)
{
    return _itoa(inValue, outBuffer, inRadix);
}

extern "C" char* PlatStrDup(const char* inString)
{
    return _strdup(inString);
}

extern "C" size_t PlatMbsLen(const unsigned char* inString)
{
    return _mbslen(inString);
}

extern "C" size_t PlatMbsNBCnt(const unsigned char* inString, size_t inCharacters)
{
    return _mbsnbcnt(inString, inCharacters);
}

extern "C" size_t PlatMbsNCCnt(const unsigned char* inString, size_t inBytes)
{
    return _mbsnccnt(inString, inBytes);
}

extern "C" unsigned char* PlatMbsInc(const unsigned char* inCurrent)
{
    return _mbsinc(inCurrent);
}

extern "C" unsigned char* PlatMbsNInc(const unsigned char* inCurrent, size_t inCharacters)
{
    return _mbsninc(inCurrent, inCharacters);
}

extern "C" unsigned char* PlatMbsDec(const unsigned char* inStart, const unsigned char* inCurrent)
{
    return _mbsdec(inStart, inCurrent);
}

extern "C" int PlatMbsCmp(const unsigned char* inLeft, const unsigned char* inRight)
{
    return _mbscmp(inLeft, inRight);
}

extern "C" int PlatMbsICmp(const unsigned char* inLeft, const unsigned char* inRight)
{
    return _mbsicmp(inLeft, inRight);
}

extern "C" int PlatMbsNCmp(const unsigned char* inLeft, const unsigned char* inRight, size_t inCharacters)
{
    return _mbsncmp(inLeft, inRight, inCharacters);
}

extern "C" int PlatMbsNBCmp(const unsigned char* inLeft, const unsigned char* inRight, size_t inBytes)
{
    return _mbsnbcmp(inLeft, inRight, inBytes);
}

extern "C" int PlatMbsNBICmp(const unsigned char* inLeft, const unsigned char* inRight, size_t inBytes)
{
    return _mbsnbicmp(inLeft, inRight, inBytes);
}

extern "C" unsigned char* PlatMbsNCpy(unsigned char* outDest, const unsigned char* inSource, size_t inCharacters)
{
    return _mbsncpy(outDest, inSource, inCharacters);
}

extern "C" unsigned char* PlatMbsNBCat(unsigned char* ioDest, const unsigned char* inSource, size_t inBytes)
{
    return _mbsnbcat(ioDest, inSource, inBytes);
}

extern "C" unsigned char* PlatMbsChr(const unsigned char* inString, unsigned int inCharacter)
{
    return const_cast<unsigned char*>(_mbschr(inString, inCharacter));
}

extern "C" unsigned char* PlatMbsLwr(unsigned char* ioString)
{
    return _mbslwr(ioString);
}

extern "C" unsigned char* PlatMbsUpr(unsigned char* ioString)
{
    return _mbsupr(ioString);
}

extern "C" int PlatIsMbcSpace(unsigned int inCharacter)
{
    return _ismbcspace(inCharacter);
}

extern "C" int PlatIsMbcDigit(unsigned int inCharacter)
{
    return _ismbcdigit(inCharacter);
}

extern "C" int PlatIsMbbLead(unsigned int inByte)
{
    return _ismbblead(inByte);
}

// ---- the game's code page

extern "C" void PlatSetCodePage(uint32_t inCodePage)
{
    if (!IsGameCodePage(inCodePage) || !IsValidCodePage(inCodePage))
        inCodePage = 1252;
    sCodePage.store(inCodePage);
    _setmbcp(static_cast<int>(inCodePage));   // (the _mbs* functions step over its double-byte characters)
}

extern "C" uint32_t PlatGetCodePage(void)
{
    return sCodePage.load();
}

extern "C" uint32_t PlatCodePageOfLanguage(uint16_t inLanguage)
{
    DWORD theCodePage = 0;
    if (GetLocaleInfoW(MAKELCID(inLanguage, SORT_DEFAULT), LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
                       reinterpret_cast<LPWSTR>(&theCodePage), sizeof(theCodePage) / sizeof(WCHAR)) == 0)
        return 1252;
    return IsGameCodePage(theCodePage) ? theCodePage : 1252;
}

// ---- the game's text <-> wide characters, a character at a time (a text that does not fit is cut between two)

extern "C" uint32_t PlatTextToWide(const char* inText, uint32_t inLength, wchar_t* outText, uint32_t inCapacity)
{
    if (!inText)
        inText = "";
    const UINT theCodePage = sCodePage.load();
    uint32_t theLength = inLength == PLAT_TEXT_TERMINATED ? static_cast<uint32_t>(strlen(inText)) : inLength;
    uint32_t n = 0;
    for (uint32_t i = 0; i < theLength;) {
        const bool theLead = IsDBCSLeadByteEx(theCodePage, static_cast<BYTE>(inText[i])) != 0;
        const int theBytes = theLead && i + 1 < theLength ? 2 : 1;
        wchar_t theWide[2] = {L'?', 0};
        int theUnits = 1;
        if (!(theLead && theBytes == 1)) {
            theUnits = MultiByteToWideChar(theCodePage, 0, inText + i, theBytes, theWide, 2);
            if (theUnits <= 0) {
                theWide[0] = L'?';
                theUnits = 1;
            }
        }
        if (outText) {
            if (n + static_cast<uint32_t>(theUnits) > inCapacity)
                break;
            for (int k = 0; k < theUnits; k++)
                outText[n + k] = theWide[k];
        }
        n += static_cast<uint32_t>(theUnits);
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
    const UINT theCodePage = sCodePage.load();
    uint32_t theLength = inLength;
    if (inLength == PLAT_TEXT_TERMINATED)
        for (theLength = 0; inText[theLength]; theLength++) {
        }
    uint32_t n = 0;
    for (uint32_t i = 0; i < theLength; i++) {
        int theUnits = 1;
        // a surrogate pair is one character: one '?' (no code page here has a character outside the BMP)
        if (inText[i] >= 0xD800 && inText[i] < 0xDC00 && i + 1 < theLength && inText[i + 1] >= 0xDC00
            && inText[i + 1] < 0xE000)
            theUnits = 2;
        char theBytes[4] = {'?', 0, 0, 0};
        int theCount = 1;
        if (theUnits == 1) {
            BOOL theDefaulted = FALSE;
            theCount = WideCharToMultiByte(theCodePage, WC_NO_BEST_FIT_CHARS, inText + i, 1, theBytes,
                                           sizeof(theBytes), "?", &theDefaulted);
            if (theCount <= 0) {
                theBytes[0] = '?';
                theCount = 1;
            }
        }
        if (outText) {
            if (n + static_cast<uint32_t>(theCount) > inCapacity)
                break;
            for (int k = 0; k < theCount; k++)
                outText[n + k] = theBytes[k];
        }
        n += static_cast<uint32_t>(theCount);
        i += static_cast<uint32_t>(theUnits - 1);
    }
    if (outText && n < inCapacity)
        outText[n] = 0;
    return n;
}
