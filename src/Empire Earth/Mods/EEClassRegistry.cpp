// EEClassRegistry: the classes the game makes by a kind number, and the running mods' own (new unit, not in the
// original game; ee/EEClassRegistry.h).
#include "platform/PlatString.h"

#include "ee/EEClassRegistry.h"

// The registries a mod registered in, the latest first (what DropMod looks through)
static EEClassRegistry* sFirstUsed = NULL;

void EEClassRegistry::RegisterOwn(long inKind, Function inFunction, const char* inName)
{
    Entry* theEntry = new Entry;
    theEntry->mKind = inKind;
    theEntry->mName = inName;
    theEntry->mFunction = inFunction;
    theEntry->mNext = NULL;
    Entry** theLast = &this->mFirst;
    while (*theLast != NULL)
        theLast = &(*theLast)->mNext;
    *theLast = theEntry;
    this->Refind(inKind);
}

void EEClassRegistry::Register(const std::string& inModID, long inKind, Function inFunction, const char* inName)
{
    Entry* theEntry = new Entry;
    theEntry->mKind = inKind;
    theEntry->mName = inName;
    theEntry->mFunction = inFunction;
    theEntry->mModID = inModID;
    theEntry->mNext = this->mFirst;
    this->mFirst = theEntry;
    this->Refind(inKind);
    if (!inModID.empty() && !this->mIsUsed) {
        this->mIsUsed = true;
        this->mNextUsed = sFirstUsed;
        sFirstUsed = this;
    }
}

void EEClassRegistry::Refind(long inKind)
{
    if (inKind < 0 || inKind >= kQuickKinds)
        return;
    this->mQuick[inKind] = NULL;
    for (const Entry* theEntry = this->mFirst; theEntry != NULL; theEntry = theEntry->mNext) {
        if (theEntry->mKind == inKind) {
            this->mQuick[inKind] = theEntry->mFunction;
            return;
        }
    }
}

EEClassRegistry::Function EEClassRegistry::Find(long inKind) const
{
    if (inKind >= 0 && inKind < kQuickKinds)
        return this->mQuick[inKind];
    for (const Entry* theEntry = this->mFirst; theEntry != NULL; theEntry = theEntry->mNext) {
        if (theEntry->mKind == inKind)
            return theEntry->mFunction;
    }
    return NULL;
}

void EEClassRegistry::DropMod(const std::string& inModID)
{
    if (inModID.empty())
        return;
    for (EEClassRegistry* theRegistry = sFirstUsed; theRegistry != NULL; theRegistry = theRegistry->mNextUsed) {
        Entry** theLink = &theRegistry->mFirst;
        while (*theLink != NULL) {
            Entry* theEntry = *theLink;
            if (PlatStrICmp(theEntry->mModID.c_str(), inModID.c_str()) == 0) {
                const long theKind = theEntry->mKind;
                *theLink = theEntry->mNext;
                delete theEntry;
                theRegistry->Refind(theKind);   // (the game's own again, or an earlier mod's)
            } else
                theLink = &theEntry->mNext;
        }
    }
}

void EEClassRegistry::AddModToChecksum(const std::string& inModID, unsigned long& ioSum)
{
    unsigned long theRegistryIndex = 0;
    for (const EEClassRegistry* theRegistry = sFirstUsed; theRegistry != NULL; theRegistry = theRegistry->mNextUsed)
        theRegistryIndex++;
    for (const EEClassRegistry* theRegistry = sFirstUsed; theRegistry != NULL; theRegistry = theRegistry->mNextUsed) {
        theRegistryIndex--;
        for (const Entry* theEntry = theRegistry->mFirst; theEntry != NULL; theEntry = theEntry->mNext) {
            if (PlatStrICmp(theEntry->mModID.c_str(), inModID.c_str()) != 0)
                continue;
            ioSum = (ioSum * 31 + theRegistryIndex) & 0xfffffffful;
            ioSum = (ioSum * 31 + (unsigned long)theEntry->mKind) & 0xfffffffful;
        }
    }
}

void EERegisterGameClasses()
{
    EERegisterEffectClasses();
    EERegisterAttackSubGroupClasses();
    EERegisterMessageClasses();
}
