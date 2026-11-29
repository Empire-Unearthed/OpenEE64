// EEClassRegistry: the classes the game makes by a kind number, the function that makes each kind, and the running
// mods' own (new unit, not in the original game; Mods/EEClassRegistry.cpp).
//
// Where the game makes an object by a kind number (an effect by its graphic effect's kind, an attack sub group by
// its kind, ...) it asks that place's registry for the kind's function, and makes nothing for a kind none is
// registered for, as its switch made nothing in its default. Each registry is declared beside the class that asks
// it, with the form of its function; a registry asked by name gives each kind a name as well (the unit triggers').
//
// The game registers its own kinds as it starts (EERegisterGameClasses, from EEModDatabase::Start, before any mod's
// native module loads), each unit those of the place it asks. A running mod's native module registers its own
// through EEModHost::mRegisterClass (ee/EEModNative.h), naming its mod: a mod's function for a kind takes the place
// of the game's own and of an earlier mod's. A mod left out of this start (EEModManager::LeaveOut, a failed script:
// EEModDropRegistrations, ee/EEModManager.h) takes its registrations with it, and the kind is the game's own again (or
// an earlier mod's).
//
// Three registries hold the mods' functions only: gUnitCategoryClasses (ee/EEUnit.h), the unit classes by category;
// gPhysicsModelClasses (ee/EEUnit.h), the physics models by their slot of gPhysicsModels; gCalamityClasses
// (ee/EECalamityManager.h), the calamity classes by class enum. The game registers nothing in them; the place that
// asks makes the game's own (its switch, its eleven models) where no mod registered, so GetFirst there lists the
// mods' kinds alone.
//
// A registry is a list made with nothing in it before any of the program's code runs, so that a registration from a
// static initialiser finds it ready (a build whose own units register their kinds from static initialisers).
// Registrations are made on the main thread as the game starts; from then on a registry is only read. Beside the list
// it keeps the answer for each kind from 0 to kQuickKinds - 1, made again from the list as a registration is added or
// dropped: Find gives those kinds with one read, as the original's switch was a jump table, and looks for any other
// kind in the list. The answers are the list's either way.
//
// The mods' checksum counts the registrations of the running simulation mods (EEModManager::GetModsChecksum, by
// AddModToChecksum): which registry and which kind, not the function, whose address is one machine's. A native
// module counts by its mod's id and version (its file is not read); this counts what it registered in this start,
// which the same module may do otherwise on another machine (by a setting, by what it found).
#ifndef EE_CLASSREGISTRY_H
#define EE_CLASSREGISTRY_H

#include <stddef.h>

#include <string>

class EEClassRegistry {
public:
    // A registered function, whatever its form (the registry of a place gives it back in that place's form)
    typedef void (*Function)();

    struct Entry {
        long mKind;
        const char* mName;                  // the kind's name where the place asks by name, else NULL
        Function mFunction;
        std::string mModID;                 // the registering mod's id; empty for the game's own
        Entry* mNext;
    };

    // The kinds Find answers from its array, 0 to kQuickKinds - 1
    enum { kQuickKinds = 256 };

    constexpr EEClassRegistry() : mFirst(NULL), mQuick(), mNextUsed(NULL), mIsUsed(false) {}

    // The game's own function for a kind (inName where the place asks by name, else NULL): under every mod's, after
    // the game's own kinds registered before it
    void RegisterOwn(long inKind, Function inFunction, const char* inName = NULL);
    // A running mod's function for a kind (inModID: the mod's id): over the game's own and every earlier one
    void Register(const std::string& inModID, long inKind, Function inFunction, const char* inName = NULL);
    // The function for a kind -> NULL when none is registered for it
    Function Find(long inKind) const;
    // Every registration: the latest mod's first, the game's own last, in the order they were registered
    const Entry* GetFirst() const { return this->mFirst; }

    // Every registration of the mod of that id dropped, in every registry
    static void DropMod(const std::string& inModID);
    // The registrations of the mod of that id counted into the mods' checksum: for each, its registry (by the order in
    // which the mods first registered in the registries) and its kind; nothing when it registered none
    static void AddModToChecksum(const std::string& inModID, unsigned long& ioSum);

private:
    // The kind inKind's answer in mQuick made again from the list (nothing for a kind outside it)
    void Refind(long inKind);

    Entry* mFirst;
    Function mQuick[kQuickKinds];           // by kind: the function the list gives the kind first, NULL for none
    EEClassRegistry* mNextUsed;             // the next registry a mod registered in (sFirstUsed's list)
    bool mIsUsed;
};

// A registry whose functions all have the form F
template <class F> class EEClassRegistryOf : public EEClassRegistry {
public:
    constexpr EEClassRegistryOf() {}

    void RegisterOwn(long inKind, F inFunction, const char* inName = NULL)
    {
        EEClassRegistry::RegisterOwn(inKind, reinterpret_cast<Function>(inFunction), inName);
    }
    void Register(const std::string& inModID, long inKind, F inFunction, const char* inName = NULL)
    {
        EEClassRegistry::Register(inModID, inKind, reinterpret_cast<Function>(inFunction), inName);
    }
    F Find(long inKind) const { return reinterpret_cast<F>(EEClassRegistry::Find(inKind)); }
};

// The game's own kinds registered, every unit's (once, as the game starts: EEModDatabase::Start)
void EERegisterGameClasses();
// Each unit's own: the effects (Graphics Thread/EEEffectManager.cpp), the attack sub groups and their entries
// (AI Thread/EECPAttackGroup.cpp), the mod layer's message kind (Mods/EEModJoin.cpp)
void EERegisterEffectClasses();
void EERegisterAttackSubGroupClasses();
void EERegisterMessageClasses();

#endif
