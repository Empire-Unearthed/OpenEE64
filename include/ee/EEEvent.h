// ee/EEEvent.h: layout only as far as the verifier-exact
// functions that include it prove it (member names by offset are placeholders).
#ifndef EE_EVENT_H
#define EE_EVENT_H

#include <stdint.h>   // int32_t/uint32_t: the on-disk fields' fixed widths
#include <vector>
#include "ee/EEModOwnNumbers.h"   // DEVIATION (AoC as a mod): an effect's run-on-load, a mod's data
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

class EEPlayer;
class EEComplexUnit;

// One effect of an event (from the tech tree's readers; provisional names): a 0x58-byte record of
// the table at 0x531ff8 (2000 of them: 0x531ff8 + 2000 * 0x58 is EEEvent's guard byte 0x55cf78). An EEEvent holds
// indices into it. No arrays: an array member costs every includer a VC6 `$E` number.
// The kinds of an event's effect, and the attributes of the player's own an attribute effect sets, that the mods' code
// names (EEEvent::RunEffect, ApplyEventAttribute; provisional names)
enum EEEventEffectKind {
    kEffectKindAttribute = 2,
    kEffectKindSetPrerequisite = 8,   // a prerequisite of a technology met (SetEventPrerequisite)
    kEffectKindMakeObsolete = 9,      // a technology made obsolete (MakeEventTechnologyObsolete)
    kEffectKindConvertUnits = 19
};
enum EEEventPlayerAttribute {
    kEffectAttributePopulationLimit = 23,   // the player's population limit bonus
    kEffectAttributeTributeFee = 38,        // the player's tribute fee
    kEffectAttributePlayerFlag = 39         // a flag of the player's (EEPlayer::mBB44)
};

struct EEEventEffect {
    int32_t mUnused1;
    int32_t mUnusedID;
    float mValue;                           // +0x08 the absolute value (0x1ca591/0x1ca5df: used when +0x0c/+0x10 are 0)
    float mOffset;                          // +0x0c the offset added to the base
    float mFactor;                          // +0x10 the factor of the value
    int32_t mUnitClass;                     // +0x14 a gUnitClassTable index (< 0x367)
    int32_t mNewUnitClass;                  // +0x18 a unit class (kind 0x13: its media)
    int32_t mUnitSet;
    int32_t mKind;                          // +0x20
    int32_t mMediaIndex;                    // +0x24 an EEMedia index (kind 6)
    int32_t mTechnology;                    // +0x28 a tech tree id (kind 9)
    int32_t mAttribute;                     // +0x2c (kind 2: 0x28 = an area effect)
    int32_t mSoundID;                       // +0x30 an EESoundObject index (kinds 0xf..0x12, 0x14, 0x15)
    int32_t mButton;                        // +0x34 an EEButtonObject index (kind 1)
    int32_t mAreaEffect;                    // +0x38 an EEAEManager index (kind 2)
    int32_t mTerrainType;
    int32_t mUnused2;
    EE_AOC_ONLY(unsigned char mRunOnLoad;)  // +0x44 (RunEffect 0x1ca7cf: while loading (gLoadingSavedGame) only effects with 1 run)
    EE_AOC_ONLY(unsigned char mUnused3;)
    EE_AOC_ONLY(unsigned short mUnused4;)
    EE_AOC_ONLY(int32_t mUnused5;)
    EE_AOC_ONLY(int32_t mUnused6;)
    EE_AOC_ONLY(int32_t mUnused7;)
    EE_AOC_ONLY(int32_t mUnused8;)          // (sizeof 0x58)

    // DEVIATION (AoC as a mod): whether the effect, the table's inEffect, runs while a saved game loads: Art of
    // Conquest's field; Empire Earth's record has none, and a running mod's data says it (the effect's run_on_load;
    // with none every effect does, as the original's)
    EE_AOC_ONLY(bool RunsOnLoad(unsigned long inEffect) const { return this->mRunOnLoad == 1; })
    EE_BASE_ONLY(bool RunsOnLoad(unsigned long inEffect) const { return EEModGetOwnNumberOr(kModEffectRunOnLoad, inEffect, 1.0) == 1.0; })
};
static_assert(sizeof(EEEventEffect) == EE_AOC_VALUE(68, 88), "on-disk record: 68 | 88 bytes on every target");
// DEVIATION: the table grows to what the data holds (the original: gEventEffects[2000]; DEVIATIONS.md, "The event
// and effect tables grow")
extern EE_DATA std::vector<EEEventEffect> gEventEffects;   // 0x531ff8 (provisional name)
extern bool gEventsEnabled;                 // 0x4c5a84 (= true; EETechTree 0x1ccf5d clears it while it changes the
                                            // epoch; 0x1ca7cf reads it; provisional name)

class EEEvent {
public:
    EEEvent();
    virtual ~EEEvent();
    // 0x1ca76c (cdecl): runs the effects of event inEvent (the tech tree passes the node's event id, the tree's
    // player index, the node id, the tree's player and the research's player) (provisional names)
    // DEVIATION (AoC as a mod): Art of Conquest's argument list, in both games (Empire Earth.exe 0x5ba072 took no
    // unit: the researching unit, which only the effect that converts units may read; Empire Earth's callers pass NULL)
    static long Trigger(long inEvent, long inPlayerIndex, long inID, EEPlayer* inPlayer, EEComplexUnit* inUnit);
    // inline accessors: EETechTree::BuildUnitClassInfo expands them once, then calls the
    // out-of-line GetEffect copy 0x1cdf0c (EETechTree.cpp's last function)
    unsigned long GetNumEffects() const { return this->mNumEffects; }
    long GetEffect(unsigned long inIndex) const { return inIndex < this->mNumEffects ? this->mEffects[inIndex] : 100000; }
    static EEEventEffect* GetEventEffect(unsigned long inIndex)
    {
        return inIndex < gEventEffects.size() ? &gEventEffects[inIndex] : NULL;
    }
    // the events by id (0x55cf80, 1500 of them: the `$E` chain 0x1ca4ee's loop; guarded dtor = a class static).
    // the tech tree units define it (unguarded)
    // events 0..1499 (1500 used to be accepted, one past the table)
    // DEVIATION: the table grows to what the data holds (the original: sEvents[1500]). The two events the tech tree
    // fires by number, past the original's table, stay no event of the table: kEventTechAvailable, kEventEpochAvailable
    enum { kOriginalEvents = 1500, kOriginalEffects = 2000, kEventTechAvailable = 0x7d1, kEventEpochAvailable = 0x7d2 };
    static bool IsTableEvent(long inID)
    {
        return inID >= 0 && inID < (long)EEEvent::sEvents.size() && inID != kEventTechAvailable && inID != kEventEpochAvailable;
    }
    static EEEvent* Get(long inID) { return EEEvent::IsTableEvent(inID) ? &EEEvent::sEvents[inID] : NULL; }
    static EE_DATA std::vector<EEEvent> sEvents;
    // the other event's list becomes this one's (LoadEvents, as the table grows)
    void TakeFrom(EEEvent& ioOther)
    {
        this->mEffects = ioOther.mEffects;
        this->mNumEffects = ioOther.mNumEffects;
        this->mID = ioOther.mID;
        ioOther.mEffects = NULL;
        ioOther.mNumEffects = 0;
    }
    // 0x1ca63b (cdecl, 0x141937): the effect table from inEffects, then every event's 100-byte name, +0x0c, count and
    // indices from inEvents (both opened first; provisional names)
    static long LoadEvents(FSFile& inEvents, FSFile& inEffects);
private:
    // 0x1ca7cf (cdecl; Trigger's per-effect call: the effect index, then Trigger's player index, id and players;
    // provisional name)
    // DEVIATION (AoC as a mod): Art of Conquest's argument list, in both games (Empire Earth.exe 0x5ba0d2 took no unit)
    static long RunEffect(unsigned long inEffect, long inPlayerIndex, long inID, EEPlayer* inPlayer, EEComplexUnit* inUnit);
    int32_t* mEffects;                      // +0x04 the effect indices, 4 bytes each in the file (the dtor 0x1ca57c delete[]s it)
    unsigned long mNumEffects;              // +0x08 their count (LoadEvents: unsigned long)
    unsigned long mID;                      // +0x0c (LoadEvents: unsigned long)
};

#endif
