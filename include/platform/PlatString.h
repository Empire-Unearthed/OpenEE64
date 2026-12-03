// Platform layer: string functions the MSVC runtime has and standard C does not (see platform/Platform.h).
//
// Two groups:
//  - byte strings: case-insensitive compares (ASCII letters; MSVC _stricmp/_strnicmp in the "C" locale), integer
//    formatting (_itoa), a malloc'ed copy (_strdup, free it with free());
//  - multibyte strings (MSVC <mbstring.h>, _mbs*): text in the game's code page (PlatSetCodePage below), where a
//    character is one byte or a lead byte plus a trail byte (double-byte in the Chinese and Korean code pages).
//    "Characters" below are such characters, "bytes" are bytes. The game's UString/UWideString and the UI's text
//    editing are written on these; the fonts and the text input read the same code page.
// Same arguments and results as the MSVC functions they are named after.
#ifndef PLATFORM_PLATSTRING_H
#define PLATFORM_PLATSTRING_H

#include <stddef.h>
#include <stdint.h>

// printf-style argument checking for the engine's variadic formatters (format string argument f, first value a);
// a varargs value of the wrong class (an integer for %f, a pointer for %d) reads another register or slot on x64
#ifndef PLAT_PRINTF_FORMAT
#if defined(__clang__) || defined(__GNUC__)
#define PLAT_PRINTF_FORMAT(f, a) __attribute__((format(printf, f, a)))
#else
#define PLAT_PRINTF_FORMAT(f, a)
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

// ---- byte strings
int PlatStrICmp(const char* inLeft, const char* inRight);                       // _stricmp
int PlatStrNICmp(const char* inLeft, const char* inRight, size_t inCount);      // _strnicmp
char* PlatIToA(int inValue, char* outBuffer, int inRadix);                      // _itoa (buffer of 33 bytes covers radix 2)
char* PlatStrDup(const char* inString);                                         // _strdup (NULL when out of memory)

// ---- multibyte strings
size_t PlatMbsLen(const unsigned char* inString);                                         // _mbslen: characters
size_t PlatMbsNBCnt(const unsigned char* inString, size_t inCharacters);                  // _mbsnbcnt: bytes of the first n characters
size_t PlatMbsNCCnt(const unsigned char* inString, size_t inBytes);                       // _mbsnccnt: characters in the first n bytes
unsigned char* PlatMbsInc(const unsigned char* inCurrent);                                // _mbsinc: the next character
unsigned char* PlatMbsNInc(const unsigned char* inCurrent, size_t inCharacters);          // _mbsninc: n characters on
unsigned char* PlatMbsDec(const unsigned char* inStart, const unsigned char* inCurrent);   // _mbsdec: the previous character
int PlatMbsCmp(const unsigned char* inLeft, const unsigned char* inRight);                // _mbscmp
int PlatMbsICmp(const unsigned char* inLeft, const unsigned char* inRight);               // _mbsicmp
int PlatMbsNCmp(const unsigned char* inLeft, const unsigned char* inRight, size_t inCharacters);    // _mbsncmp
int PlatMbsNBCmp(const unsigned char* inLeft, const unsigned char* inRight, size_t inBytes);       // _mbsnbcmp
int PlatMbsNBICmp(const unsigned char* inLeft, const unsigned char* inRight, size_t inBytes);      // _mbsnbicmp
unsigned char* PlatMbsNCpy(unsigned char* outDest, const unsigned char* inSource, size_t inCharacters);  // _mbsncpy
unsigned char* PlatMbsNBCat(unsigned char* ioDest, const unsigned char* inSource, size_t inBytes);       // _mbsnbcat
unsigned char* PlatMbsChr(const unsigned char* inString, unsigned int inCharacter);       // _mbschr
unsigned char* PlatMbsLwr(unsigned char* ioString);                                       // _mbslwr (in place)
unsigned char* PlatMbsUpr(unsigned char* ioString);                                       // _mbsupr (in place)
int PlatIsMbcSpace(unsigned int inCharacter);                                             // _ismbcspace
int PlatIsMbcDigit(unsigned int inCharacter);                                             // _ismbcdigit
int PlatIsMbbLead(unsigned int inByte);                                                   // _ismbblead: a lead byte

// ---- the game's code page: the encoding of its text, which Windows' ANSI code page (CP_ACP) was to the original
// (1252 on a Western Windows, 1251 on a Russian one, 949 on a Korean one ...). The game sets it once at its start,
// before any text is made, from the install's language (PlatCodePageOfLanguage); until then, and for a code page
// this layer has no table of, it is 1252. The multibyte functions above step over its double-byte characters (a
// lead byte and a trail byte: 936, 949, 950), and the conversions below and the fonts (platform/PlatFont.h) read it.
// Windows: the system's own tables (MultiByteToWideChar, _setmbcp); elsewhere the same tables made from Python's
// codecs at build time (tools/codepages.py).
void PlatSetCodePage(uint32_t inCodePage);
uint32_t PlatGetCodePage(void);
// The ANSI code page of a Windows language (LANGID) -> 1250, 1251, 1252, 936, 949 or 950 (1252 for one of none
// of those: GetLocaleInfo's LOCALE_IDEFAULTANSICODEPAGE among the code pages this layer has)
uint32_t PlatCodePageOfLanguage(uint16_t inLanguage);

// ---- the game's text <-> wide characters (UTF-16 code units on Windows, UTF-32 elsewhere), in the game's code page
// (MultiByteToWideChar / WideCharToMultiByte with it; a single byte a code page leaves undefined maps to the C1
// control of its value, as Windows maps them, so every byte of a single-byte code page round-trips). A wide
// character outside the code page becomes '?' (a UTF-16 surrogate pair one '?'); a lead byte with no valid trail
// byte becomes '?'. Converts inLength units of inText (PLAT_TEXT_TERMINATED: up to its terminating zero; zeros
// inside a counted text are converted as characters) into outText, at most inCapacity units, and terminates it
// when room is left -> the units written (not counting the terminator). outText NULL -> the units the whole text
// needs (no terminator).
#define PLAT_TEXT_TERMINATED 0xFFFFFFFFu
uint32_t PlatTextToWide(const char* inText, uint32_t inLength, wchar_t* outText, uint32_t inCapacity);
uint32_t PlatWideToText(const wchar_t* inText, uint32_t inLength, char* outText, uint32_t inCapacity);

#ifdef __cplusplus
}

#include <string>
#include <vector>

// A character (a Unicode code point) appended to a UTF-8 text
inline void PlatAppendUTF8(std::string& ioText, unsigned long inCharacter)
{
    if (inCharacter < 0x80) {
        ioText += (char)inCharacter;
    } else if (inCharacter < 0x800) {
        ioText += (char)(0xc0 | inCharacter >> 6);
        ioText += (char)(0x80 | (inCharacter & 0x3f));
    } else if (inCharacter < 0x10000) {
        ioText += (char)(0xe0 | inCharacter >> 12);
        ioText += (char)(0x80 | (inCharacter >> 6 & 0x3f));
        ioText += (char)(0x80 | (inCharacter & 0x3f));
    } else {
        ioText += (char)(0xf0 | inCharacter >> 18);
        ioText += (char)(0x80 | (inCharacter >> 12 & 0x3f));
        ioText += (char)(0x80 | (inCharacter >> 6 & 0x3f));
        ioText += (char)(0x80 | (inCharacter & 0x3f));
    }
}

// The game's text (its code page) -> UTF-8: a UTF-16 surrogate pair one character, a lone surrogate '?'
inline std::string PlatTextToUTF8(const char* inText)
{
    std::vector<wchar_t> theWide(PlatTextToWide(inText, PLAT_TEXT_TERMINATED, NULL, 0) + 1);
    theWide.resize(PlatTextToWide(inText, PLAT_TEXT_TERMINATED, &theWide[0], (uint32_t)theWide.size()));
    std::string theText;
    for (size_t i = 0; i < theWide.size(); i++) {
        unsigned long theCharacter = (unsigned long)theWide[i];
        if (theCharacter >= 0xd800 && theCharacter < 0xdc00 && i + 1 < theWide.size() &&
            (unsigned long)theWide[i + 1] >= 0xdc00 && (unsigned long)theWide[i + 1] < 0xe000)
            theCharacter = 0x10000 + ((theCharacter - 0xd800) << 10) + ((unsigned long)theWide[++i] - 0xdc00);
        else if (theCharacter >= 0xd800 && theCharacter < 0xe000)
            theCharacter = '?';
        PlatAppendUTF8(theText, theCharacter);
    }
    return theText;
}
#endif

#endif
