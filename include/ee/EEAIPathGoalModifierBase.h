// C:\EEX\Empire Earth\AI Thread\EEAIPathGoalModifierBase.h (RECONSTRUCTION, STUB; file name inferred). RTTI
// EEAIPathGoalModifierBase > UReferenceCounter; vtable 0x439c14 (3 slots: ??_G 0x10b24, 0x10b12, 0x10b18).
// A path goal's modifier: EEAIAStarPathfindingGoalBase::SetModifier 0x19bf3 references it and stores itself at +0x08;
// the goals ask it for a step's cost (+0x04: EEAIAStarPathfindingGoal::GetCost 0x19528) and whether a tile may be
// entered (+0x08: AcceptTile 0x19a3f). The slots' bodies sit in EEAIAStarBoundedPathGoalModifiers.cpp. Requires
// lle/UReferenceCounter.h.
#ifndef EE_EEAIPATHGOALMODIFIERBASE_H
#define EE_EEAIPATHGOALMODIFIERBASE_H

class EEAIAStarPathfindingGoalBase;
class EEAIAStarBoundedPathGoal;
class EETile;

class EEComplexUnit;

class EEAIPathGoalModifierBase : public UReferenceCounter {
public:
    // the bounded modifier base's ctors store +0x08 before their vptr (the base's init list: 0xfb57 the goal,
    // 0xfbe4/0xfdab zero); EEPathManager's sea/space modifiers assign it in their body
    EEAIPathGoalModifierBase() {}
    EEAIPathGoalModifierBase(EEAIAStarPathfindingGoalBase* inGoal) : mGoal(inGoal) {}
    // inline: EEAIBoundedPathGoalModifierBase::SetGoal 0xfb80 converts its goal with a test/jmp (an argument) where
    // its ctor's init list uses neg/sbb (provisional name)
    void SetGoal(EEAIAStarPathfindingGoalBase* inGoal) { this->mGoal = inGoal; }
    // ??_G 0x10b24 stores its own vptr first: a user-declared empty dtor
    virtual ~EEAIPathGoalModifierBase() {}
    // DEVIATION (AoC as a mod): both games have both: the base game's, and Art of Conquest's wider one beside it (the
    // base game's body of it calls the one above). Each takes a slot, so from here on this build's slot offsets are not
    // the retail ones these comments give. Both goals (EEAIAStarPathfindingGoal, EEAIAStarBoundedPathGoal) ask the
    // wider one; a modifier that overrides only the narrower one is reached through the wider one's base body
    // +0x04 0x414b77: the cost of the step (inFromX, inFromY) -> (inX, inY)
    virtual long GetCost(long inFromX, long inFromY, long inX, long inY) { return 1; }
    // +0x04 0x10b12: the cost of the step (inFromX, inFromY) -> (inX, inY); the parent tile (-10000 when none)
    virtual long GetCost(long inFromX, long inFromY, long inX, long inY, long inParentX, long inParentY);
    // +0x08 0x10b18: whether tile inTile (inX, inY) may be entered
    virtual bool CanEnter(EETile* inTile, long inX, long inY, bool inGoal) { return inTile != NULL; }

    // 0xf53b / 0xf9bb: the land/sea/space modifiers' shared tests (called on this; provisional name)
    // DEVIATION (AoC as a mod): Art of Conquest's function, declared in both games (the base game has no body)
    long GetStepCost(bool inSea, long inFromX, long inFromY, long inX, long inY, long inParentX, long inParentY);
    // (the walker: inGoal's unit, else inBoundedGoal's)
    // DEVIATION (AoC as a mod): Art of Conquest's function, in both games (the sea walkers' CanEnter ask it)
    bool IsPassable(EEAIAStarPathfindingGoalBase* inGoal, EEAIAStarBoundedPathGoal* inBoundedGoal, EETile* inTile,
                    long inX, long inY, bool inAtGoal);
    // 0xfa75 / 0xfb08 (thiscall, ret 4): whether inUnit blocks the walker (mGoal's unit) at sea / on land: an idle
    // (+0x238 0) other unit whose class has flag 4 / 8 and +0x303, not in the walker's group
    // DEVIATION (AoC as a mod): Art of Conquest's function, declared in both games (the base game has no body)
    bool IsSeaBlocker(EEComplexUnit* inUnit);
    // DEVIATION (AoC as a mod): Art of Conquest's function, declared in both games (the base game has no body)
    bool IsLandBlocker(EEComplexUnit* inUnit);

    EEAIAStarPathfindingGoalBase* mGoal;    // +0x08 (the goal using it)
};

// The path goal's sea modifier (vtable 0x43c458; sizeof 0xc; the ctor is inline: refcount 1, the goal, the vptr;
// EEPathManager.cpp creates it): the sea walker's step cost and whether it may enter a tile
class EEAIPathGoalModifierSea : public EEAIPathGoalModifierBase {
public:
    EEAIPathGoalModifierSea(EEAIAStarPathfindingGoalBase* inGoal) { this->mGoal = inGoal; }
    // DEVIATION (AoC as a mod): the wider slot in both games (Empire Earth.exe 0x412fe7 was the narrower one's)
    virtual long GetCost(long inFromX, long inFromY, long inX, long inY, long inParentX, long inParentY);   // 0xaa63b
    // DEVIATION (AoC as a mod): the parent's other GetCost stays visible beside this one
    using EEAIPathGoalModifierBase::GetCost;
    virtual bool CanEnter(EETile* inTile, long inX, long inY, bool inGoal);     // 0xaa65b
};

// RTTI EEAIGraphPathGoalModifierBase > UReferenceCounter; vtable 0x439c4c (3 slots: ??_G 0x10b5a, 0x10b48, 0x10b4e).
// The sub sector graph goal's modifier (EEAIAStarPathGraphGoal::SetModifier 0x1a91e stores the goal at +0x08); its
// route planners (EEAIBoundedPathGoalModifierBase.h) weigh the steps by the influence table. Slot types inferred.
class EEAIAStarPathGraphGoal;
class EEAIPathSubSector;
struct EEAIAStarGraphNode;

class EEAIGraphPathGoalModifierBase : public UReferenceCounter {
public:
    // +0x08 zeroed before the vptr (0xfe55 / 0xfe8f)
    EEAIGraphPathGoalModifierBase() : mGoal(NULL) {}
    virtual ~EEAIGraphPathGoalModifierBase() {}
    // +0x04 0x10b48: the cost of the step from inFrom's sub sector to inTo
    virtual long GetCost(EEAIAStarGraphNode* inFrom, EEAIPathSubSector* inTo) { return 1; }
    // +0x08 0x10b4e: whether inSector may be entered
    virtual bool CanEnter(EEAIPathSubSector* inSector, EEAIPathSubSector* inFrom) { return inSector != NULL; }

    EEAIAStarPathGraphGoal* mGoal;          // +0x08
};

#endif
