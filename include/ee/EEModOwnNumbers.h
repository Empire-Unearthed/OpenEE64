// EEModOwnNumbers: what a running mod's data says of a table's row that the row's record has no place for (new
// header, not in the original game; Mods/EEModTable.cpp, Mods/EEModDatabase.cpp). Narrow, so that a record's header
// can ask it without the mod manager: the numbers a script gives a row (its own numbers) and a tech's epoch word.
#ifndef EE_EEMODOWNNUMBERS_H
#define EE_EEMODOWNNUMBERS_H

// The numbers of a table's row that its record has no place for, where the original had a number in its code or an
// expansion's record has a field Empire Earth's has not: a running mod's script gives them on the row (a unit's
// goal_queues and work_radius, an effect's run_on_load ...), and the game reads them with its own rule where none did
enum EEModOwnNumber {
    kModUnitGoalQueues,     // how many goal queues a unit of the class has (EEUnitClass::GetNumGoalQueues)
    kModUnitWorkRadius,     // the radius a worker reaches a unit of the class at (EEIsInWorkReach)
    kModEffectRunOnLoad,    // whether an event effect runs while a saved game loads, 1 or 0 (EEEventEffect::RunsOnLoad)
    kModUnitInSpace,        // whether a unit of the class moves in space, 1 or 0 (EEUnitClassRecord::CanMoveInSpace)
    kModUnitPackedType,     // the unit type a unit of the class packs into (EEUnitClassRecord::GetPackedType)
    kModUnitRemainsType,    // the unit type a unit of the class leaves as its remains (EEUnitClassRecord::GetRemainsType)
    kModUnitSpecialAttack,  // whether the class has a special attack, 1 or 0 (EEUnitClassRecord::HasSpecialAttack)
    kModTechComputerFirstGoal,   // whether a computer player goes for the technology first, 1 or 0 (by its id:
                                 // EECPCivilizationManager::Update; with none, each game's retail technology)
    kModOwnNumberCount
};
// The number a running mod's script gave the row inKey (a unit: its unit type; a technology: its id; another table's
// row: its place) ->
// false when none did, outValue then as it was
bool EEModGetOwnNumber(EEModOwnNumber inNumber, long inKey, double& outValue);
// The same -> inDefault when none did
inline double EEModGetOwnNumberOr(EEModOwnNumber inNumber, long inKey, double inDefault)
{
    double theValue = inDefault;
    EEModGetOwnNumber(inNumber, inKey, theValue);
    return theValue;
}
// The least key (a unit: its unit type; a technology: its id; another table's row: its place) whose row a running
// mod's script gave inNumber a number that is not 0 -> false when none did, outKey then as it was
bool EEModFirstOwnNumberKey(EEModOwnNumber inNumber, long& outKey);
// The number a running mod's script gave the unit class inUnitType -> 0 when none did (0: the game's own rule)
double EEModGetUnitNumber(long inUnitType, EEModOwnNumber inNumber);
// The field's name a script writes it by
const char* EEModGetOwnNumberName(EEModOwnNumber inNumber);

// The tech tree's question as it loads a tech: ioHasNoEpoch becomes what a running mod's script said of the tech
// inID's epoch (a row's `epoch`: true for none); untouched when no script said
void EEModGetHasNoEpoch(long inID, bool& ioHasNoEpoch);

#endif
