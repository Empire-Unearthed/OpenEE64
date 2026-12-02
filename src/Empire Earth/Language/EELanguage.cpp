// EELanguage: the install's language (new unit, not in the original game; ee/EELanguage.h).
#include <windows.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "platform/PlatFile.h"
#include "platform/PlatFont.h"
#include "platform/PlatPath.h"
#include "platform/PlatString.h"

#include "lle/LowLevelEngine.h"
#include "lle/UResourceFile.h"
#include "ee/EELanguage.h"

#include "../Mods/EEModDatabase.h"

static const unsigned int kEnglish = 0x0409;

// The language of the data root's one Language\<4 hex digits>.txt and the file's path -> 0 when there is none
static unsigned int EEFindInstallLanguage(const std::string& inRoot, std::string& outPath)
{
    PlatFindData theData;
    PlatFind* theFind = PlatFindFirst((inRoot + "Language\\*.txt").c_str(), &theData);
    unsigned int theLanguage = 0;
    if (theFind == NULL)
        return 0;
    do {
        const char* theName = theData.mName;
        if ((theData.mAttributes & PLAT_ATTR_DIRECTORY) != 0 || strlen(theName) != 8 || PlatStrICmp(theName + 4, ".txt") != 0)
            continue;
        char theDigits[5] = {theName[0], theName[1], theName[2], theName[3], 0};
        char* theEnd = NULL;
        unsigned long theValue = strtoul(theDigits, &theEnd, 16);
        if (theEnd == theDigits + 4 && theValue != 0 && theValue <= 0xffff) {
            theLanguage = (unsigned int)theValue;
            outPath = inRoot + "Language\\" + theName;
            break;
        }
    } while (PlatFindNext(theFind, &theData) == PLAT_FILE_OK);
    PlatFindClose(theFind);
    return theLanguage;
}

// The faces the original's translation names in its code page (the Language.dll's font table): Korean Gulim,
// Simplified Chinese SimSun, Traditional Chinese MingLiU, with the other faces of those systems' font sets
static const char* const* EEOriginalFaces(unsigned int inCodePage)
{
    static const char* const kKorean[] = {"Gulim", "GulimChe", "Dotum", "DotumChe", "Batang", "BatangChe", NULL};
    static const char* const kSimplified[] = {"SimSun", "NSimSun", "SimHei", NULL};
    static const char* const kTraditional[] = {"MingLiU", "PMingLiU", NULL};
    static const char* const kNone[] = {NULL};
    switch (inCodePage) {
    case 949:
        return kKorean;
    case 936:
        return kSimplified;
    case 950:
        return kTraditional;
    default:
        return kNone;
    }
}

// The data root's Fonts\*.otf and *.ttf (each mapped for the session): the fallback faces, a file whose name has
// "Bold" in it the bold one, and the faces of the original's translation
static void EERegisterLanguageFonts(const std::string& inRoot)
{
    const char* const kPatterns[] = {"Fonts\\*.otf", "Fonts\\*.ttf"};
    for (size_t p = 0; p < sizeof(kPatterns) / sizeof(kPatterns[0]); p++) {
        PlatFindData theData;
        PlatFind* theFind = PlatFindFirst((inRoot + kPatterns[p]).c_str(), &theData);
        if (theFind == NULL)
            continue;
        do {
            if ((theData.mAttributes & PLAT_ATTR_DIRECTORY) != 0)
                continue;
            PlatFile* theFile = PlatFileOpen((inRoot + "Fonts\\" + theData.mName).c_str(), PLAT_FILE_READ);
            if (theFile == NULL)
                continue;
            const void* theView = NULL;
            const uint32_t theSize = PlatFileGetSize(theFile);
            PlatFileMapping* theMapping = theSize != 0xFFFFFFFF ? PlatFileMap(theFile, &theView) : NULL;
            PlatFileClose(theFile);   // (the view stays: the faces use it for the session)
            if (theMapping == NULL)
                continue;
            const int theBold = strstr(theData.mName, "Bold") != NULL ? 1 : 0;
            PlatFontRegisterFallback(theBold, theView, theSize);
            for (const char* const* theFace = EEOriginalFaces(PlatGetCodePage()); *theFace != NULL; theFace++)
                PlatFontRegister(*theFace, theBold, 0, theView, theSize);
        } while (PlatFindNext(theFind, &theData) == PLAT_FILE_OK);
        PlatFindClose(theFind);
    }
}

void EEStartLanguage()
{
    char theRoot[PLAT_MAX_PATH];
    const std::string theRootPath = PlatPathGetDataRoot(theRoot, sizeof(theRoot)) != 0 ? theRoot : "";
    std::string theStrings;
    unsigned int theLanguage = EEFindInstallLanguage(theRootPath, theStrings);
    if (theLanguage == 0)
        theLanguage = kEnglish;
    PlatSetCodePage(PlatCodePageOfLanguage((uint16_t)theLanguage));   // (first: the texts below are made in it)
    UResourceFile::sLanguage = (unsigned short)theLanguage;
    EEModReadGameLanguage(theLanguage, theStrings);
    EERegisterLanguageFonts(theRootPath);
}
