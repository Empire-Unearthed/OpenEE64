// EEUnitRoles: Art of Conquest's rules of the unit roles (new unit, not in the original game; ee/EEUnitRoles.h).
// Its own tests where they name more unit types than Empire Earth's; on Empire Earth's units each gives Empire
// Earth's answer (tools/unit_roles.py). As a mod, these are the roles its data sets on its units.
#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "ee/EEUnitClassIDs.h"
#include "ee/EEUnitRoles.h"

// The test the original code had for each role, written once (tools/unit_roles.json lists where it stood)
bool EEUnitRoleRule(long inRole, long inUnitType, long inCategory)
{
    switch (inRole) {
    case kUnitRoleFarm:
        return inUnitType == kUnitTypeFarm || inUnitType == kUnitTypeRoboticFarm;
    case kUnitRoleAirplane:
        return inCategory == kUnitCategoryAirplane || inCategory == kUnitCategoryPlanetSpaceship;
    case kUnitRolePriest:
        return inCategory == kUnitCategoryLandPriest || inCategory == kUnitCategoryNavalPriest || inCategory == kUnitCategoryHelicopterPriest
            || inCategory == kUnitCategoryBuildingPriest;
    case kUnitRolePlayerMissile:
        return inUnitType == kUnitTypeCpICBM;
    case kUnitRoleStoresMissiles:
        return inUnitType == kUnitTypeCpMissileBase;
    case kUnitRoleUnloadsAnywhere:
        return inUnitType == kUnitTypeTeleporter;
    case kUnitRoleActsAtHealRange:
        return inUnitType == kUnitTypeX04RomanLegionnaire;
    case kUnitRoleShoreSite:
        return inUnitType == kUnitTypeDock || inUnitType == kUnitTypeNavyYard || inUnitType == kUnitTypeSpaceDock
            || inUnitType == kUnitTypeSpaceTurret || inUnitType == kUnitTypeOrbitalSpaceStation;
    case kUnitRoleFoodDropSite:
        return inUnitType == kUnitTypeGranaryImproved || inUnitType == kUnitTypeGranary || inUnitType == kUnitTypeRoboticFarm;
    case kUnitRoleNotLandFavorite:
        return inCategory == kUnitCategoryAmbient || inCategory == kUnitCategoryResource || inCategory == kUnitCategoryBuilding
            || inCategory == kUnitCategoryAirplane || inCategory == kUnitCategoryNaval || inCategory == kUnitCategoryProjectile
            || inCategory == kUnitCategorySubmergedNaval || inCategory == kUnitCategoryBomb || inCategory == kUnitCategoryMissile
            || inCategory == kUnitCategoryNavalPriest || inCategory == kUnitCategoryHelicopterTransport
            || inCategory == kUnitCategoryNavalTransport || inCategory == kUnitCategoryBuilding19 || inCategory == kUnitCategoryTorpedo
            || inCategory == kUnitCategoryNavalBuilding || inCategory == kUnitCategoryNavalCitizen
            || inCategory == kUnitCategoryMiningBuilding || inCategory == kUnitCategoryGate
            || inCategory == kUnitCategorySpaceship || inCategory == kUnitCategorySpaceBuilding
            || inCategory == kUnitCategorySpaceTransport || inCategory == kUnitCategoryPlanetSpaceship;
    case kUnitRoleFliesStraight:
        return inUnitType == kUnitTypeMeteor;
    case kUnitRoleNotPushedAside:
        return inCategory == kUnitCategoryAmbient || inCategory == kUnitCategoryBuilding || inCategory == kUnitCategoryAirplane
            || inCategory == kUnitCategoryProjectile || inCategory == kUnitCategorySubmergedNaval || inCategory == kUnitCategoryBomb
            || inCategory == kUnitCategoryMissile || inCategory == kUnitCategoryBuilding19 || inCategory == kUnitCategoryTorpedo
            || inCategory == kUnitCategoryMiningBuilding || inCategory == kUnitCategoryGate || inCategory == kUnitCategoryFortress
            || inCategory == kUnitCategoryBuildingPriest || inCategory == kUnitCategoryPlanetSpaceship;
    case kUnitRoleTravelsBetweenPlanets:
        return inCategory == kUnitCategoryPlanetSpaceship;
    case kUnitRoleSpacedFromOwnKind:
        return inUnitType == kUnitTypePriestTower;
    case kUnitRoleEntersNavyYards:
        return inUnitType == kUnitTypeCatalina;
    case kUnitRoleStartsFullPower:
        return inUnitType == kUnitTypeInf10RadioMan;
    case kUnitRoleSinksOnDeath:
        return !(inUnitType == kUnitTypeSpaceTurret || inUnitType == kUnitTypeOrbitalSpaceStation || inUnitType == kUnitTypeSpaceDock);
    case kUnitRoleRegrows:
        // the original: not EEUnit::IsCarbonRock (EXE 0x62a4c3), the carbon rocks' unit types
        return !(inUnitType == 0x2fb || inUnitType == 0x306 || inUnitType == 0x307
            || (inUnitType >= 0x340 && inUnitType <= 0x345) || inUnitType == 0x348 || inUnitType == 0x24b
            || inUnitType == 0x24c);
    case kUnitRoleTintsTarget:
        return inUnitType == kUnitTypeBombForSASExplosiveExpert;
    case kUnitRoleCountsAsAttacker:
        return inUnitType == kUnitTypeHurricane || inUnitType == kUnitTypeAntiMatterStorm || inUnitType == kUnitTypeBalloon09HotAirBalloon
            || inUnitType == kUnitTypeBalloon10ObservationBalloon || inUnitType == kUnitTypeCpMissileBase;
    case kUnitRoleShowsRangeCircle:
        return inUnitType == kUnitTypePriestTower;
    case kUnitRoleConvertsByAttack:
        return inUnitType == kUnitTypeInf04ShortSwordCrusader || inUnitType == kUnitTypeInf06LongSwordCrusader
            || inUnitType == kUnitTypeCav04BronzeSpearCavalryCrusader || inUnitType == kUnitTypeCav06KnightCrusader;
    case kUnitRoleDiesWithoutEffects:
        return inUnitType == kUnitTypeCpICBM;
    case kUnitRoleLeavesUnitsInFootprint:
        return inUnitType == kUnitTypeRoboticFarm;
    case kUnitRoleSpecialAttackMainGun:
        return inUnitType == kUnitTypeSp15CapitalShip || inUnitType == kUnitTypeCapitalShipYamato;
    case kUnitRoleOrbitsPlanet:
        return inUnitType == kUnitTypeSpaceDock || inUnitType == kUnitTypeSpaceTurret || inUnitType == kUnitTypeOrbitalSpaceStation;
    case kUnitRoleEnablesSpaceTravel:
        return inUnitType == kUnitTypeSpaceDock;
    case kUnitRoleHidesIconUntilBuilt:
        return inUnitType == kUnitTypeMarketCP;
    case kUnitRoleExploresAnyContinent:
        return inUnitType == kUnitTypeSp15SpaceFighter;
    case kUnitRoleChosenInThrees:
        return inUnitType == kUnitTypeSp15SpaceFighter;
    }
    return false;
}
