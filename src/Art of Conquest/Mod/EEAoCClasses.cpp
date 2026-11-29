// EEAoCClasses: Art of Conquest's own classes, registered by its mod's native module where the game makes each kind
// (new unit, not in the original game; ee/EEClassRegistry.h). The classes are Art of Conquest's texts, compiled whole
// from where they are (Classes/, one unit of the module for each of Art of Conquest's units); what the game asks of
// each kind is made here, as Art of Conquest's build makes it:
//   - its unit classes of the categories only it has (gUnitCategoryClasses; its class factory, EXE 0x6358b1): the
//     building priest, the spaceship, the space building and the space transport, their ctors its own
//     (ee/EEAoCUnitClassCtors.h, the header its EEUnitClass.cpp includes);
//   - its spaceship physics model, the twelfth (gPhysicsModelClasses; its EEInitPhysicsModels, EXE 0x5543b7);
//   - its calamity classes (gCalamityClasses; its LoadCalamityClasses, EXE 0x4ae070): the nine only it has;
//   - its graphic effects (gUnitEffectClasses and the manager's other registries: Art of Conquest's part of
//     EEEffectManager.cpp, whose make functions this unit compiles; its build registers them as it starts);
//   - its spaceship, space transport and space fighter sub groups (gAttackSubGroupClasses; its MakeSubGroups, EXE
//     0x455dbd: kinds 9 to 11; the spaceship's texts are its EECPASGSeaTransport.cpp, which holds only them) and
//     their space entries (gAttackSubGroupUnitClasses; its EECPCreateSubGroupUnitOfKind, EXE 0x45661e);
//   - its unit triggers' names (gUnitTriggerNames, which EEUnitTrigger::RegisterAll adds after the game's own; its
//     build registers them as it starts, from its EEUnitAction.cpp). Its unit actions' names are its text of the
//     marked EEUnitAction::RegisterAll, which the module overrides (module.build);
//   - its four message kinds, exchange resources, go fanatic, just-in-time manufacturing, pack and unpack
//     (gMessageClasses; BuildEEMessage makes the game's own): its EEMessageAoC.cpp, whose make functions and classes
//     this unit compiles; its build registers them as it starts.
// Its airplane, its flying animal, the landable they derive from and the planet spaceship are EEAoCAirplaneClasses.cpp's
// (Art of Conquest's ee/EEUCAirplane.h replaces the exe's class of that name whole: those units have a view of their
// own, EEAoCAirplaneHeaders.h).
#include <windows.h>
#include <vector>

#include "EEAoCHeaders.h"
#include "../Empire Earth/Graphics Thread/EEEffectManager.cpp"
#include "../Empire Earth/Communications/EEMessageAoC.cpp"

#include "lle/U2DPoint.h"
#include "lle/GEViewport.h"
#include "lle/GEPhysicalModel.h"
#include "lle/FSRestorable.h"
#include "lle/USingleton.h"

#include "ee/EEPhysicsModel.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCTransport.h"
#include "ee/EEUCBuildingPriest.h"
#include "ee/EEUCSpaceBuilding.h"
#include "ee/EEUCSpaceTransport.h"
#include "ee/EEUCSpaceship.h"
#include "ee/EEAoCUnitClassCtors.h"
#include "ee/EEPMSpaceship.h"
#include "ee/EECalamity.h"
#include "ee/EECalamityClass.h"
#include "ee/EECalamityManager.h"
#include "ee/EEGlobalCalamityClass.h"
#include "ee/EELocationCalamityClass.h"
#include "ee/EEUnitCalamityClass.h"
#include "ee/EECCAreaEffect.h"
#include "ee/EECCAEMindControl.h"
#include "ee/EECCCloaking.h"
#include "ee/EECCConscription.h"
#include "ee/EECCDropObject.h"
#include "ee/EECCLineOfSight.h"
#include "ee/EECCLogicBomb.h"
#include "ee/EECCMeteorStorm.h"
#include "ee/EECCSpecialAttack.h"
#include "ee/EECCSpecialLocation.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EECPILocation.h"
#include "ee/EECPASTargetUnit.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackSubGroupUnit.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPASGSpaceship.h"
#include "ee/EECPASGSpaceTransport.h"
#include "ee/EECPASGSpaceFighter.h"
#include "ee/EECPASGUSpace.h"
#include "ee/EECPASGUSpaceCarrier.h"
#include "ee/EEUnitTrigger.h"
#include "ee/EEUnitAction.h"
#include "ee/EEModNative.h"

#include "EEAoCMod.h"

// The class of each category of Art of Conquest's class factory that only it has (EXE 0x6358b1)
static EEUnitClass* EEMakeBuildingPriest(EEUnitClassRecord* inRecord)
{
    return new EEUCBuildingPriest(inRecord);
}

static EEUnitClass* EEMakeSpaceship(EEUnitClassRecord* inRecord)
{
    return new EEUCSpaceship(inRecord);
}

static EEUnitClass* EEMakeSpaceBuilding(EEUnitClassRecord* inRecord)
{
    return new EEUCSpaceBuilding(inRecord);
}

static EEUnitClass* EEMakeSpaceTransport(EEUnitClassRecord* inRecord)
{
    return new EEUCSpaceTransport(inRecord);
}

// Its twelfth physics model (EXE 0x5543b7)
static EEPhysicsModel* EEMakeSpaceshipModel()
{
    return new EEPMSpaceship;
}

// The classes of its calamity enums (EXE 0x4ae070), each initialised by the game's LoadCalamityClasses
static EECalamityClass* EEMakeSpecialAttack()
{
    return new EECCSpecialAttack;
}

static EECalamityClass* EEMakeAEMindControl()
{
    return new EECCAEMindControl;
}

static EECalamityClass* EEMakeConscription()
{
    return new EECCConscription;
}

static EECalamityClass* EEMakeLogicBomb()
{
    return new EECCLogicBomb;
}

static EECalamityClass* EEMakeDropObject()
{
    return new EECCDropObject;
}

static EECalamityClass* EEMakeCloaking()
{
    return new EECCCloaking;
}

static EECalamityClass* EEMakeMeteorStorm()
{
    return new EECCMeteorStorm;
}

static EECalamityClass* EEMakeLineOfSight()
{
    return new EECCLineOfSight;
}

static EECalamityClass* EEMakeSpecialLocation()
{
    return new EECCSpecialLocation;
}

// Its space sub groups (EECPAttackGroup::MakeSubGroups 0x455dbd, Load 0x456cc8: kinds 9 to 11)
static EECPAttackSubGroup* EEMakeASGSpaceship(EECPAttackGroup* inGroup, long inKind)
{
    return new EECPASGSpaceship(inGroup, inKind);
}

static EECPAttackSubGroup* EEMakeASGSpaceTransport(EECPAttackGroup* inGroup, long inKind)
{
    return new EECPASGSpaceTransport(inGroup, inKind);
}

static EECPAttackSubGroup* EEMakeASGSpaceFighter(EECPAttackGroup* inGroup, long inKind)
{
    return new EECPASGSpaceFighter(inGroup, inKind);
}

// Its sub groups' space entries (EECPCreateSubGroupUnitOfKind 0x45661e), an empty one to be loaded with no unit
static EECPAttackSubGroupUnit* EEMakeASGUSpace(EEComplexUnit* inUnit, EECPAttackSubGroup* inSubGroup)
{
    if (inUnit)
        return new EECPASGUSpace(inUnit, inSubGroup);
    return new EECPASGUSpace(inSubGroup);
}

static EECPAttackSubGroupUnit* EEMakeASGUSpaceCarrier(EEComplexUnit* inUnit, EECPAttackSubGroup* inSubGroup)
{
    if (inUnit)
        return new EECPASGUSpaceCarrier(inUnit, inSubGroup);
    return new EECPASGUSpaceCarrier(inSubGroup);
}

// Its unit triggers' names (Art of Conquest's EEUnitTrigger::RegisterAll, EXE 0x62a8e5, beside the game's own)
static const struct {
    long mTrigger;
    const char* mName;
} kTriggerNames[] = {
    {kTriggerAmmoExhausted, "AmmoExhausted"},
    {kTriggerAttackerInWeaponRange, "AttackerInWeaponRange"},
    {kTriggerCargoIsEmpty, "CargoIsEmpty"},
    {kTriggerEnemyUnitUndetectable, "EnemyUnitUndetectable"},
    {kTriggerFlyOffMapAfterAttack, "FlyOffMapAfterAttack"},
    {kTriggerGoalIsNotCalamity, "GoalIsNotCalamity"},
    {kTriggerLocationInSpace, "LocationInSpace"},
    {kTriggerReachedBottomOfSpace, "ReachedBottomOfSpace"},
    {kTriggerUnitHitSpace, "UnitHitSpace"},
};

// Art of Conquest's classes registered for inMod (EEModMain: EEAoCMod.cpp)
void EEAoCRegisterClasses(const EEModHost* inHost, const EEMod& inMod)
{
    EEModRegisterClass(inHost, inMod, gUnitCategoryClasses, kUnitCategoryBuildingPriest, &EEMakeBuildingPriest);
    EEModRegisterClass(inHost, inMod, gUnitCategoryClasses, kUnitCategorySpaceship, &EEMakeSpaceship);
    EEModRegisterClass(inHost, inMod, gUnitCategoryClasses, kUnitCategorySpaceBuilding, &EEMakeSpaceBuilding);
    EEModRegisterClass(inHost, inMod, gUnitCategoryClasses, kUnitCategorySpaceTransport, &EEMakeSpaceTransport);
    EEModRegisterClass(inHost, inMod, gPhysicsModelClasses, 11, &EEMakeSpaceshipModel);
    EEModRegisterClass(inHost, inMod, gCalamityClasses, kCalamitySpecialAttack, &EEMakeSpecialAttack);
    EEModRegisterClass(inHost, inMod, gCalamityClasses, kCalamityAEMindControl, &EEMakeAEMindControl);
    EEModRegisterClass(inHost, inMod, gCalamityClasses, kCalamityLogicBomb, &EEMakeLogicBomb);
    EEModRegisterClass(inHost, inMod, gCalamityClasses, kCalamityConscription, &EEMakeConscription);
    EEModRegisterClass(inHost, inMod, gCalamityClasses, kCalamityDropObject, &EEMakeDropObject);
    EEModRegisterClass(inHost, inMod, gCalamityClasses, kCalamityCloaking, &EEMakeCloaking);
    EEModRegisterClass(inHost, inMod, gCalamityClasses, kCalamityMeteorStorm, &EEMakeMeteorStorm);
    EEModRegisterClass(inHost, inMod, gCalamityClasses, kCalamityLineOfSight, &EEMakeLineOfSight);
    EEModRegisterClass(inHost, inMod, gCalamityClasses, kCalamitySpecialLocation, &EEMakeSpecialLocation);
    // its effects (Art of Conquest's part of EEEffectManager.cpp, the kinds its build registers)
    EEModRegisterClass(inHost, inMod, gUnitEffectClasses, 0x34, &EEMakeUnit3DEnergyWall);
    EEModRegisterClass(inHost, inMod, gUnitEffectClasses, 0x35, &EEMakeUnit3DDamageVent);
    EEModRegisterClass(inHost, inMod, gUnitEffectClasses, 0x47, &EEMakeUnit3DEnergyWave);
    EEModRegisterClass(inHost, inMod, gUnitEffectClasses, 0x46, &EEMakeUnit3DScreenFlash);
    EEModRegisterClass(inHost, inMod, gPointEffectClasses, kEffect3DCitizenBeam, &EEMakePoint3DCitizenBeam);
    EEModRegisterClass(inHost, inMod, gPlacedEffectClasses, 0x32, &EEMakePlaced2DBattlefieldAmbient);
    EEModRegisterClass(inHost, inMod, gTransformationEffectClasses, kEffect2DBattlefieldAmbient,
                       &EEMakeTransformation2DBattlefieldAmbient);
    EEModRegisterClass(inHost, inMod, gSavedEffectClasses, kEffect2DBattlefieldAmbient, &EEMakeSaved2DBattlefieldAmbient);
    EEModRegisterClass(inHost, inMod, gSavedEffectClasses, kEffect3DCitizenBeam, &EEMakeSaved3DCitizenBeam);
    EEModRegisterClass(inHost, inMod, gSavedEffectClasses, kEffect3DEnergyWall, &EEMakeSaved3DEnergyWall);
    EEModRegisterClass(inHost, inMod, gSavedEffectClasses, kEffect3DDamageVent, &EEMakeSaved3DDamageVent);
    EEModRegisterClass(inHost, inMod, gSavedEffectClasses, kEffect3DScreenFlash, &EEMakeSaved3DScreenFlash);
    EEModRegisterClass(inHost, inMod, gSavedEffectClasses, kEffect3DEnergyWave, &EEMakeSaved3DEnergyWave);
    EEModRegisterClass(inHost, inMod, gAttackSubGroupClasses, kASGKindSpaceship, &EEMakeASGSpaceship);
    EEModRegisterClass(inHost, inMod, gAttackSubGroupClasses, kASGKindSpaceTransport, &EEMakeASGSpaceTransport);
    EEModRegisterClass(inHost, inMod, gAttackSubGroupClasses, kASGKindSpaceFighter, &EEMakeASGSpaceFighter);
    EEModRegisterClass(inHost, inMod, gAttackSubGroupUnitClasses, kASGUKindSpace, &EEMakeASGUSpace);
    EEModRegisterClass(inHost, inMod, gAttackSubGroupUnitClasses, kASGUKindSpaceCarrier, &EEMakeASGUSpaceCarrier);
    // its message kinds (its EEMessageAoC.cpp, the kinds its build registers)
    EEModRegisterClass(inHost, inMod, gMessageClasses, kMessageGoFanatic, &EEMakeGoFanatic);
    EEModRegisterClass(inHost, inMod, gMessageClasses, kMessageJITManufacturing, &EEMakeJITManufacturing);
    EEModRegisterClass(inHost, inMod, gMessageClasses, kMessagePackUnpack, &EEMakePackUnpack);
    EEModRegisterClass(inHost, inMod, gMessageClasses, kMessageExchangeResources, &EEMakeExchangeResources);
    for (unsigned long i = 0; i < sizeof(kTriggerNames) / sizeof(kTriggerNames[0]); i++)
        inHost->mRegisterClass(inMod, gUnitTriggerNames, kTriggerNames[i].mTrigger, NULL, kTriggerNames[i].mName);
}
