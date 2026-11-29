// Platform layer: libraries loaded while the game runs (see platform/Platform.h): a mod's native module
// (ee/EEModNative.h). A library opened here is never closed: what it brings stays for the whole run.
#ifndef PLATFORM_PLATLIBRARY_H
#define PLATFORM_PLATLIBRARY_H

#ifdef __cplusplus
extern "C" {
#endif

// A library's file name ends with the system's own suffix
#if defined(_WIN32)
#define PLAT_LIBRARY_SUFFIX ".dll"
#elif defined(__APPLE__)
#define PLAT_LIBRARY_SUFFIX ".dylib"
#else
#define PLAT_LIBRARY_SUFFIX ".so"
#endif

// Loads the library at inPath (a game path, platform/PlatPath.h) and runs its start-up (its static constructors)
// -> NULL when it cannot be loaded (PlatLibraryError says why). Win32: LoadLibraryExA of the full path with
// LOAD_WITH_ALTERED_SEARCH_PATH (the libraries it needs are looked for in its own folder first); POSIX:
// dlopen(RTLD_NOW | RTLD_LOCAL), every name it needs bound at once, to the program's own where the program has it.
// Opening the same library again gives the same handle.
typedef struct PlatLibrary PlatLibrary;
PlatLibrary* PlatLibraryOpen(const char* inPath);
// The address of what the library exports under inName (a function or a variable) -> NULL when it has none.
void* PlatLibrarySymbol(PlatLibrary* inLibrary, const char* inName);
// Why the calling thread's last PlatLibraryOpen or PlatLibrarySymbol failed, as text ("" when it did not).
const char* PlatLibraryError(void);

#ifdef __cplusplus
}
#endif

#endif
