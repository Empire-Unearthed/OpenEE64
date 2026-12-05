// TEST ONLY: the second override probe, a mod's native module (mod.ini beside it; built as tests/override_probe is;
// the game run with EE_TEST_OVERRIDE_PROBE=2 and both probes on, this one later in the load order). It overrides the
// same four marked probe functions of the game's test fixture (EETestFixture.cpp) as the first probe does, so its
// overrides are laid over the first probe's, and each calls the function underneath through its F$next
// (ee/EEModOverride.h). Its lines in Mods\mods.log:
//   (b) each override, when the game calls it: PASS when what was underneath gave what the first probe's override
//       gives (the game's text, 1000 more; the constructor's value, 100 more), which shows that F$next is the first
//       probe's override and not the game's own text.
// The fixture's lines (EETestFixtureOverrideProbe) then PASS when each function gave what both overrides give.
// The decorated names are Microsoft's (the Windows build): the probe is for Windows, as the first.
#include <stdarg.h>
#include <stdio.h>

#include "ee/EEModManager.h"
#include "ee/EEModNative.h"
#include "ee/EEModOverride.h"

// The fixture's class, as EETestFixture.cpp declares it
class EETestOverrideProbe {
public:
    EETestOverrideProbe(long inValue);
    virtual ~EETestOverrideProbe() {}
    long Get() const;
    virtual long Add(long inValue);

    long mValue;
};

// The functions underneath the four overrides (F$next: the module's variables, which the game fills in)
extern "C" long (*EETestOverrideProbeFreeNext)(long inValue) __asm__("?EETestOverrideProbeFree@@YAJJ@Z$next");
extern "C" EETestOverrideProbe* (*EETestOverrideProbeMadeNext)(EETestOverrideProbe* inThis, long inValue)
    __asm__("??0EETestOverrideProbe@@QEAA@J@Z$next");
extern "C" long (*EETestOverrideProbeGetNext)(const EETestOverrideProbe* inThis)
    __asm__("?Get@EETestOverrideProbe@@QEBAJXZ$next");
extern "C" long (*EETestOverrideProbeAddNext)(EETestOverrideProbe* inThis, long inValue)
    __asm__("?Add@EETestOverrideProbe@@UEAAJJ@Z$next");

static const EEModHost* sHost;
static const EEMod* sMod;

static void Say(bool inPassed, const char* inFormat, ...)
{
    char theText[1024];
    va_list theArguments;
    va_start(theArguments, inFormat);
    vsnprintf(theText, sizeof(theText), inFormat, theArguments);
    va_end(theArguments);
    char theLine[1100];
    snprintf(theLine, sizeof(theLine), "TEST ONLY override probe %s %s", inPassed ? "PASS" : "FAIL", theText);
    if (sHost != NULL)
        sHost->mLog(*sMod, theLine);
}

// (b) the free function: underneath, the first probe's gives inValue * 2 + 1 and 1000 more; this one 20000 more
long EETestOverrideProbeFree(long inValue)
{
    long theUnderneath = EETestOverrideProbeFreeNext(inValue);
    Say(theUnderneath == inValue * 2 + 1 + 1000, "(b) the override laid over the free function (%ld): its $next gave "
        "%ld", inValue, theUnderneath);
    return theUnderneath + 20000;
}

// (b) the constructor, defined by its decorated name: underneath, the first probe's sets mValue and adds 100; this
// one 200 more
extern "C" EETestOverrideProbe* EETestOverrideProbeMade(EETestOverrideProbe* inThis, long inValue)
    __asm__("??0EETestOverrideProbe@@QEAA@J@Z");

EETestOverrideProbe* EETestOverrideProbeMade(EETestOverrideProbe* inThis, long inValue)
{
    EETestOverrideProbe* theMade = EETestOverrideProbeMadeNext(inThis, inValue);
    Say(theMade == inThis && inThis->mValue == inValue + 100, "(b) the override laid over the constructor (%ld): its "
        "$next gave the object %s, mValue %ld", inValue, theMade == inThis ? "back" : "NOT back", inThis->mValue);
    inThis->mValue += 200;
    return inThis;
}

// (b) the member function: underneath, the first probe's gives mValue and 1000 more; this one 20000 more
long EETestOverrideProbe::Get() const
{
    long theUnderneath = EETestOverrideProbeGetNext(this);
    Say(theUnderneath == this->mValue + 1000, "(b) the override laid over the member function: its $next gave %ld",
        theUnderneath);
    return theUnderneath + 20000;
}

// (b) the virtual method, called through the game's virtual table: underneath, the first probe's gives mValue +
// inValue and 1000 more; this one 20000 more
long EETestOverrideProbe::Add(long inValue)
{
    long theUnderneath = EETestOverrideProbeAddNext(this, inValue);
    Say(theUnderneath == this->mValue + inValue + 1000, "(b) the override laid over the virtual method (%ld): its "
        "$next gave %ld", inValue, theUnderneath);
    return theUnderneath + 20000;
}

EE_MOD_EXPORT long EEModMain(const EEModHost* inHost, const EEMod& inMod)
{
    sHost = inHost;
    sMod = &inMod;
    Say(true, "EEModMain ran: the game lays the module's overrides over the first probe's when it returns");
    return 0;
}
