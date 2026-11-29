// Platform layer, Win32: libraries loaded while the game runs (include/platform/PlatLibrary.h): LoadLibraryExA and
// GetProcAddress, the last failure's text from FormatMessageA.
#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "platform/PlatLibrary.h"

static __declspec(thread) char tLibraryError[512];

// The text of a Win32 error code into tLibraryError, after inWhat
static void PlatLibrarySetError(const char* inWhat, DWORD inError)
{
    char theText[384];
    DWORD theLength = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, inError, 0,
                                     theText, sizeof(theText), NULL);
    while (theLength > 0 && (theText[theLength - 1] == '\r' || theText[theLength - 1] == '\n' || theText[theLength - 1] == ' '))
        theLength--;
    theText[theLength] = 0;
    snprintf(tLibraryError, sizeof(tLibraryError), "%s: %s (error %lu)", inWhat, theLength ? theText : "no text",
             (unsigned long)inError);
}

extern "C" PlatLibrary* PlatLibraryOpen(const char* inPath)
{
    tLibraryError[0] = 0;
    // (LOAD_WITH_ALTERED_SEARCH_PATH needs a full path: with a relative one what it searches is undefined)
    char theFull[MAX_PATH];
    DWORD theLength = GetFullPathNameA(inPath, sizeof(theFull), theFull, NULL);
    if (theLength == 0 || theLength >= sizeof(theFull)) {
        PlatLibrarySetError(inPath, theLength == 0 ? GetLastError() : ERROR_FILENAME_EXCED_RANGE);
        return NULL;
    }
    HMODULE theModule = LoadLibraryExA(theFull, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (theModule == NULL)
        PlatLibrarySetError(theFull, GetLastError());
    return (PlatLibrary*)theModule;
}

extern "C" void* PlatLibrarySymbol(PlatLibrary* inLibrary, const char* inName)
{
    tLibraryError[0] = 0;
    FARPROC theAddress = GetProcAddress((HMODULE)inLibrary, inName);
    if (theAddress == NULL)
        PlatLibrarySetError(inName, GetLastError());
    return (void*)theAddress;
}

extern "C" const char* PlatLibraryError(void)
{
    return tLibraryError;
}
