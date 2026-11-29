// EEUnitRoles: the roles of the unit classes, their rules and what the mods set (new unit, not in the original
// game; ee/EEUnitRoles.h).
#include <windows.h>
#include <string.h>

#include <map>
#include <utility>

#include "lle/LowLevelEngine.h"
#include "ee/EEUnitClassIDs.h"
#include "ee/EEUnitRoles.h"

// Every role's name, in the order of EEUnitRole. A new role also needs its rule below (and in Art of Conquest's
// unit of this path) and its tests in tools/unit_roles.json (tools/unit_roles.py refuses the build otherwise).
const char* const kUnitRoleNames[kUnitRoleCount] = {
    "farm",
    "airplane",
    "priest",
    "player_missile",
    "stores_missiles",
    "unloads_anywhere",
    "acts_at_heal_range",
    "shore_site",
    "food_drop_site",
    "not_land_favorite",
    "flies_straight",
    "not_pushed_aside",
    "travels_between_planets",
    "spaced_from_own_kind",
    "enters_navy_yards",
    "starts_full_power",
    "sinks_on_death",
    "regrows",
    "tints_target",
    "counts_as_attacker",
    "shows_range_circle",
    "converts_by_attack",
    "dies_without_effects",
    "leaves_units_in_footprint",
    "special_attack_main_gun",
    "orbits_planet",
    "enables_space_travel",
    "hides_icon_until_built",
    "explores_any_continent",
    "chosen_in_threes",
};

// What the running mods set, by unit type: the roles set and the roles taken
static std::map<long, std::pair<unsigned long long, unsigned long long> > sModRoles;

long EEUnitRoleFind(const char* inName)
{
    for (long i = 0; i < kUnitRoleCount; i++) {
        if (strcmp(kUnitRoleNames[i], inName) == 0)
            return i;
    }
    return -1;
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUnitRoles.cpp
// NO MARK (AoC as a mod): the mod's data: these are the roles' base rules; Art of Conquest's roles come from its
//   mod's data, unit by unit
// The test the original code had for each role, written once (tools/unit_roles.json lists where it stood)
bool EEUnitRoleRule(long inRole, long inUnitType, long inCategory)
{
    switch (inRole) {
    case kUnitRoleFarm:
        return inUnitType == kUnitTypeFarm;
    case kUnitRoleAirplane:
        return inCategory == kUnitCategoryAirplane;
    case kUnitRolePriest:
        return inCategory == kUnitCategoryLandPriest || inCategory == kUnitCategoryNavalPriest || inCategory == kUnitCategoryHelicopterPriest;
    case kUnitRolePlayerMissile:
        return false;
    case kUnitRoleStoresMissiles:
        return false;
    case kUnitRoleUnloadsAnywhere:
        return false;
    case kUnitRoleActsAtHealRange:
        return false;
    case kUnitRoleShoreSite:
        return inUnitType == kUnitTypeDock || inUnitType == kUnitTypeNavyYard;
    case kUnitRoleFoodDropSite:
        return inUnitType == kUnitTypeGranaryImproved || inUnitType == kUnitTypeGranary;
    case kUnitRoleNotLandFavorite:
        return inCategory == kUnitCategoryAmbient || inCategory == kUnitCategoryResource || inCategory == kUnitCategoryBuilding
            || inCategory == kUnitCategoryAirplane || inCategory == kUnitCategoryNaval || inCategory == kUnitCategoryProjectile
            || inCategory == kUnitCategorySubmergedNaval || inCategory == kUnitCategoryBomb || inCategory == kUnitCategoryMissile
            || inCategory == kUnitCategoryNavalPriest || inCategory == kUnitCategoryHelicopterTransport
            || inCategory == kUnitCategoryNavalTransport || inCategory == kUnitCategoryBuilding19 || inCategory == kUnitCategoryTorpedo
            || inCategory == kUnitCategoryNavalBuilding || inCategory == kUnitCategoryNavalCitizen
            || inCategory == kUnitCategoryMiningBuilding || inCategory == kUnitCategoryGate;
    case kUnitRoleFliesStraight:
        return false;
    case kUnitRoleNotPushedAside:
        return inCategory == kUnitCategoryAmbient || inCategory == kUnitCategoryBuilding || inCategory == kUnitCategoryAirplane
            || inCategory == kUnitCategoryProjectile || inCategory == kUnitCategorySubmergedNaval || inCategory == kUnitCategoryBomb
            || inCategory == kUnitCategoryMissile || inCategory == kUnitCategoryBuilding19 || inCategory == kUnitCategoryTorpedo
            || inCategory == kUnitCategoryMiningBuilding || inCategory == kUnitCategoryGate || inCategory == kUnitCategoryFortress;
    case kUnitRoleTravelsBetweenPlanets:
        return false;
    case kUnitRoleSpacedFromOwnKind:
        return false;
    case kUnitRoleEntersNavyYards:
        return false;
    case kUnitRoleStartsFullPower:
        return false;
    case kUnitRoleSinksOnDeath:
        return true;
    case kUnitRoleRegrows:
        return true;
    case kUnitRoleTintsTarget:
        return false;
    case kUnitRoleCountsAsAttacker:
        return inUnitType == kUnitTypeHurricane || inUnitType == kUnitTypeAntiMatterStorm || inUnitType == kUnitTypeBalloon09HotAirBalloon
            || inUnitType == kUnitTypeBalloon10ObservationBalloon;
    case kUnitRoleShowsRangeCircle:
        return false;
    case kUnitRoleConvertsByAttack:
        return false;
    case kUnitRoleDiesWithoutEffects:
        return false;
    case kUnitRoleLeavesUnitsInFootprint:
        return false;
    case kUnitRoleSpecialAttackMainGun:
        return false;
    case kUnitRoleOrbitsPlanet:
        return false;
    case kUnitRoleEnablesSpaceTravel:
        return false;
    case kUnitRoleHidesIconUntilBuilt:
        return false;
    case kUnitRoleExploresAnyContinent:
        return false;
    case kUnitRoleChosenInThrees:
        return false;
    }
    return false;
}
#endif   // EE_AOC

unsigned long long EEUnitRolesOf(long inUnitType, long inCategory)
{
    unsigned long long theRoles = 0;
    for (long i = 0; i < kUnitRoleCount; i++) {
        if (EEUnitRoleRule(i, inUnitType, inCategory))
            theRoles |= 1ULL << i;
    }
    std::map<long, std::pair<unsigned long long, unsigned long long> >::iterator theSet = sModRoles.find(inUnitType);
    if (theSet != sModRoles.end())
        theRoles = (theRoles | theSet->second.first) & ~theSet->second.second;
    return theRoles;
}

bool EEModSetUnitRole(long inUnitType, const char* inName, bool inOn)
{
    long theRole = EEUnitRoleFind(inName);
    if (theRole < 0)
        return false;
    std::pair<unsigned long long, unsigned long long>& theSet = sModRoles[inUnitType];
    if (inOn) {
        theSet.first |= 1ULL << theRole;
        theSet.second &= ~(1ULL << theRole);
    } else {
        theSet.second |= 1ULL << theRole;
        theSet.first &= ~(1ULL << theRole);
    }
    return true;
}

void EEModClearUnitRoles()
{
    sModRoles.clear();
}
