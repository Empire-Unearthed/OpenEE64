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
    if (theHandle != NULL)
        return (PlatLibrary*)theHandle;
    SetError(inPath, dlerror());   // (the first attempt's reason, which a failed retry below keeps)
#ifdef __ANDROID__
    // An app may not load code from its data folder, so a mod's module there is refused. The APK carries each mod's
    // module in its lib folder as libmod_<name>.so (installer/android_apk.py), which the loader finds by that name
    size_t theSlash = theNative.find_last_of('/');   // (npos + 1: the whole path is the name)
    theHandle = dlopen(("libmod_" + theNative.substr(theSlash + 1)).c_str(), RTLD_NOW | RTLD_LOCAL);
    if (theHandle != NULL)
        tLibraryError[0] = 0;
#endif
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
