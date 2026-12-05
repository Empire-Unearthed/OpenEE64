// TEST ONLY: the state probe, a mod's native module (mod.ini beside it; built by
// python -I build.py --game ee --test-profile windowed-software --native-mod tests/state_probe; the game run with the
// mod on, no switch). A simulation mod, as only one keeps a saved state (the native probe is cosmetic, and checks
// that it is refused one). Its EEModMain registers a writer and a reader of its own saved state
// (ee/EEModSavedState.h, EEModHost::mKeepSavedState). Its lines in Mods\mods.log:
//   (a) from EEModMain: the host refuses a registration with no writer, takes the module's two, and refuses a second;
//   (b) the writer, each time the game is saved: it gives 16 bytes, a tag of 8 and the count of its writes in this
//       process (8 bytes, low byte first);
//   (c) the reader, once for each game begun from a file: "none" when the file holds no state of the mod, "read
//       back" with the count the writer gave when it holds the 16 bytes; FAIL for anything else.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <vector>

#include "ee/EEModManager.h"
#include "ee/EEModNative.h"

static const unsigned char kTag[8] = {'E', 'E', 'S', 'T', 'P', 'R', 'O', 'B'};
static const unsigned long kStateSize = 16;

static const EEModHost* sHost;
static const EEMod* sMod;
static unsigned long long sWrites;

static void Say(bool inPassed, const char* inFormat, ...)
{
    char theText[1024];
    va_list theArguments;
    va_start(theArguments, inFormat);
    vsnprintf(theText, sizeof(theText), inFormat, theArguments);
    va_end(theArguments);
    char theLine[1100];
    snprintf(theLine, sizeof(theLine), "TEST ONLY probe %s %s", inPassed ? "PASS" : "FAIL", theText);
    sHost->mLog(*sMod, theLine);
}

// (b) the module's writer
static void ProbeWriteState(std::vector<unsigned char>& outState)
{
    bool theWasEmpty = outState.empty();
    sWrites++;
    outState.assign(kTag, kTag + sizeof(kTag));
    for (unsigned long i = 0; i < 8; i++)
        outState.push_back((unsigned char)(sWrites >> (8 * i)));
    Say(theWasEmpty && outState.size() == kStateSize, "saved state written (%lu bytes, write %llu)",
        (unsigned long)outState.size(), sWrites);
}

// (c) the module's reader
static void ProbeReadState(const unsigned char* inState, unsigned long inSize)
{
    if (inState == NULL && inSize == 0) {
        Say(true, "saved state read: none (a game with no state of the mod)");
        return;
    }
    if (inState == NULL || inSize != kStateSize || memcmp(inState, kTag, sizeof(kTag)) != 0) {
        Say(false, "saved state read: %lu bytes at %p, not the 16 the writer gives under its tag", inSize,
            (const void*)inState);
        return;
    }
    unsigned long long theWrite = 0;
    for (unsigned long i = 0; i < 8; i++)
        theWrite |= (unsigned long long)inState[sizeof(kTag) + i] << (8 * i);
    Say(theWrite > 0, "saved state read back (%lu bytes, write %llu)", inSize, theWrite);
}

EE_MOD_EXPORT long EEModMain(const EEModHost* inHost, const EEMod& inMod)
{
    sHost = inHost;
    sMod = &inMod;
    bool theRefusedNone = !inHost->mKeepSavedState(inMod, NULL, &ProbeReadState);
    bool theTaken = inHost->mKeepSavedState(inMod, &ProbeWriteState, &ProbeReadState);
    bool theRefusedSecond = !inHost->mKeepSavedState(inMod, &ProbeWriteState, &ProbeReadState);
    Say(theRefusedNone && theTaken && theRefusedSecond, "(a) the host's mKeepSavedState: with no writer %s, the "
        "module's writer and reader %s, a second registration %s", theRefusedNone ? "refused" : "taken",
        theTaken ? "taken" : "refused", theRefusedSecond ? "refused" : "taken");
    return 0;
}
