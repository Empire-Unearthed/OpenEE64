// TEST ONLY: the override probe, a mod's native module (mod.ini beside it; built by
// python -I build.py --game ee --test-profile windowed-software --native-mod tests/override_probe; the game run with
// EE_TEST_OVERRIDE_PROBE=1 and the mod on). It overrides the four marked probe functions of the game's test fixture
// (EETestFixture.cpp: a free function, a constructor, a member function, a virtual method) by defining them
// (ee/EEModOverride.h: no registration, its build lists them), and each override calls the game's own text through
// its F$base. Its lines in Mods\mods.log:
//   (a) each override, when the game calls it: PASS when the game's text it called gave what the fixture's text
//       computes;
//   (b) the fixture's lines (EETestFixtureOverrideProbe, once the modules started): PASS when each function gave
//       what the override gives (the game's text, changed by the amount below), its slot holding the module's
//       function.
// The decorated names are Microsoft's (the Windows build): the probe is for Windows, as the native probe.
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

// The game's own texts of the four (F$base, exported by the game)
extern "C" long EETestOverrideProbeFreeBase(long inValue) __asm__("?EETestOverrideProbeFree@@YAJJ@Z$base");
extern "C" EETestOverrideProbe* EETestOverrideProbeMadeBase(EETestOverrideProbe* inThis, long inValue)
    __asm__("??0EETestOverrideProbe@@QEAA@J@Z$base");
extern "C" long EETestOverrideProbeGetBase(const EETestOverrideProbe* inThis)
    __asm__("?Get@EETestOverrideProbe@@QEBAJXZ$base");
extern "C" long EETestOverrideProbeAddBase(EETestOverrideProbe* inThis, long inValue)
    __asm__("?Add@EETestOverrideProbe@@UEAAJJ@Z$base");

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

// (a) the free function: the game's text gives inValue * 2 + 1; the override 1000 more
long EETestOverrideProbeFree(long inValue)
{
    long theOwn = EETestOverrideProbeFreeBase(inValue);
    Say(theOwn == inValue * 2 + 1, "(a) the override of the free function (%ld): its $base gave %ld", inValue, theOwn);
    return theOwn + 1000;
}

// (a) the constructor, defined by its decorated name (nothing is constructed twice: ee/EEModOverride.h): the game's
// text sets mValue; the override adds 100
extern "C" EETestOverrideProbe* EETestOverrideProbeMade(EETestOverrideProbe* inThis, long inValue)
    __asm__("??0EETestOverrideProbe@@QEAA@J@Z");

EETestOverrideProbe* EETestOverrideProbeMade(EETestOverrideProbe* inThis, long inValue)
{
    EETestOverrideProbe* theMade = EETestOverrideProbeMadeBase(inThis, inValue);
    Say(theMade == inThis && inThis->mValue == inValue, "(a) the override of the constructor (%ld): its $base gave "
        "the object %s, mValue %ld", inValue, theMade == inThis ? "back" : "NOT back", inThis->mValue);
    inThis->mValue += 100;
    return inThis;
}

// (a) the member function: the game's text gives mValue; the override 1000 more
long EETestOverrideProbe::Get() const
{
    long theOwn = EETestOverrideProbeGetBase(this);
    Say(theOwn == this->mValue, "(a) the override of the member function: its $base gave %ld", theOwn);
    return theOwn + 1000;
}

// (a) the virtual method, called through the game's virtual table: the game's text gives mValue + inValue; the
// override 1000 more
long EETestOverrideProbe::Add(long inValue)
{
    long theOwn = EETestOverrideProbeAddBase(this, inValue);
    Say(theOwn == this->mValue + inValue, "(a) the override of the virtual method (%ld): its $base gave %ld", inValue,
        theOwn);
    return theOwn + 1000;
}

EE_MOD_EXPORT long EEModMain(const EEModHost* inHost, const EEMod& inMod)
{
    sHost = inHost;
    sMod = &inMod;
    Say(true, "EEModMain ran: the game sets the module's overrides when it returns");
    return 0;
}
