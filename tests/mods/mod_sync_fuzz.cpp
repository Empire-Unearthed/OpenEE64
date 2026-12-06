// The synced files' stream reader under libFuzzer (include/ee/EEModSync.h): any bytes a host could send, read as a
// joining player reads them. A fault, a read or write out of bounds (AddressSanitizer) or a taken stream with a path
// against the rules stops the run. Built and run by `python -I tools/xbuild.py synctest --fuzz SECONDS`.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include <string>
#include <vector>

#include "ee/EEModSync.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* inData, size_t inSize)
{
    const std::string theStream((const char*)inData, inSize);
    std::vector<EEModSyncedMod> theSet;
    std::string theWhy;
    if (!EEModSyncDecode(theStream, theSet, theWhy))
        return 0;
    for (size_t m = 0; m < theSet.size(); m++) {
        for (size_t f = 0; f < theSet[m].mFiles.size(); f++) {
            if (!EEModSyncIsValidPath(theSet[m].mFiles[f].mPath, theWhy))
                abort();
        }
    }
    // (put together against a player's Sync: every file then is one his entries name, with its digest's bytes)
    std::vector<EEModSyncDeclaration> theMods(theSet.size());
    for (size_t m = 0; m < theSet.size(); m++) {
        theMods[m].mID = theSet[m].mID;
        theMods[m].mEntries.push_back("d/*.txt");
    }
    if (EEModSyncResolve(theSet, theMods, std::vector<EEModSyncedMod>(), theWhy)) {
        for (size_t m = 0; m < theSet.size(); m++) {
            for (size_t f = 0; f < theSet[m].mFiles.size(); f++) {
                const EEModSyncedFile& theFile = theSet[m].mFiles[f];
                if (!EEModSyncMatches("d/*.txt", theFile.mPath) ||
                    EEModSyncDigest(theFile.mBytes.data(), theFile.mBytes.size()) != theFile.mDigest)
                    abort();
            }
        }
    }
    return 0;
}
