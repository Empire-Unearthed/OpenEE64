// Platform layer, POSIX: libraries loaded while the game runs (include/platform/PlatLibrary.h): dlopen and dlsym on
// the native path (PlatPosix::ResolvePath), the last failure's text from dlerror.
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "platform/PlatLibrary.h"
#include "PlatPosix.h"

namespace {
thread_local char tLibraryError[512];

void SetError(const char* inWhat, const char* inText)
{
    snprintf(tLibraryError, sizeof(tLibraryError), "%s: %s", inWhat, inText ? inText : "unknown error");
}
}

extern "C" PlatLibrary* PlatLibraryOpen(const char* inPath)
{
    tLibraryError[0] = 0;
    std::string theNative;
    if (!PlatPosix::ResolvePath(inPath, theNative)) {
        SetError(inPath, "not a valid path");
        return NULL;
    }
    void* theHandle = dlopen(theNative.c_str(), RTLD_NOW | RTLD_LOCAL);
#ifdef __ANDROID__
    std::string theFirstError;
    if (theHandle == NULL) {
        const char* theMessage = dlerror();
        theFirstError = theMessage != NULL ? theMessage : "";
        // an app may not load code from its data folder (a mod's module there is refused); the APK
        // carries each mod's module in its own lib folder as libmod_<name>.so (tools/android_apk.py), which the
        // loader finds by that name
        size_t theSlash = theNative.find_last_of('/');
        std::string theName = theSlash == std::string::npos ? theNative : theNative.substr(theSlash + 1);
        theHandle = dlopen(("libmod_" + theName).c_str(), RTLD_NOW | RTLD_LOCAL);
    }
#endif
    if (theHandle == NULL) {
#ifdef __ANDROID__
        SetError(inPath, theFirstError.empty() ? dlerror() : theFirstError.c_str());   // the real error, not the retry's
#else
        SetError(inPath, dlerror());
#endif
    }
    return (PlatLibrary*)theHandle;
}

extern "C" void* PlatLibrarySymbol(PlatLibrary* inLibrary, const char* inName)
{
    tLibraryError[0] = 0;
    dlerror();
    void* theAddress = dlsym((void*)inLibrary, inName);
    if (theAddress == NULL)
        SetError(inName, dlerror());
    return theAddress;
}

extern "C" const char* PlatLibraryError(void)
{
    return tLibraryError;
}
