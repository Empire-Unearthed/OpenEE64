// Art of Conquest's functions of Empire Earth/Units/EEUnitAction.cpp (tools/game_switch.py): the registration of its
// own triggers and actions (ammunition, undetectable targets, space, special locations, silent kills)
#include <windows.h>
#include <string.h>
#include <stdlib.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFileSpec.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"

#include <map>

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitTrigger.h"
#include "ee/EEUnitAction.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA FSPath* gDataPath;           // 0x531908

// FUNCTION: EXE 0x62bd05
// Registers the name of every AI-script action
void EEUnitAction::RegisterAll()
{
    EEUnitAction::Register("Accelerate", kActionAccelerate);
    EEUnitAction::Register("AddResourceToStorage", kActionAddResourceToStorage);
    EEUnitAction::Register("Advance", kActionAdvance);
    EEUnitAction::Register("AirportOpen", kActionAirportOpen);
    EEUnitAction::Register("AnimalRetaliation", kActionAnimalRetaliation);
    EEUnitAction::Register("AnimalParentalVengance", kActionAnimalParentalVengance);
    EEUnitAction::Register("AttackEnemyBuilding", kActionAttackEnemyBuilding);
    EEUnitAction::Register("AttackEnemyUnit", kActionAttackEnemyUnit);
    EEUnitAction::Register("AttackLocation", kActionAttackLocation);
    EEUnitAction::Register("BoardTransport", kActionBoardTransport);
    EEUnitAction::Register("Brake", kActionBrake);
    EEUnitAction::Register("BuildBuilding", kActionBuildBuilding);
    EEUnitAction::Register("BuildListOfBuildings", kActionBuildListOfBuildings);
    EEUnitAction::Register("BuildWall", kActionBuildWall);
    EEUnitAction::Register("BumpExtraLoadableUnits", kActionBumpExtraLoadableUnits);
    EEUnitAction::Register("CalamityPreCast", kActionCalamityPreCast);
    EEUnitAction::Register("CannotReachContainer", kActionCannotReachContainer);
    EEUnitAction::Register("CastCalamity", kActionCastCalamity);
    EEUnitAction::Register("ChangeTargetForSpecialEnemy", kActionChangeTargetForSpecialEnemy);
    EEUnitAction::Register("ChangeTargetForSpecialRepair", kActionChangeTargetForSpecialRepair);
    EEUnitAction::Register("CheckBuildSiteValidity", kActionCheckBuildSiteValidity);
    EEUnitAction::Register("CheckBuildSiteVisibility", kActionCheckBuildSiteVisibility);
    EEUnitAction::Register("CheckForMoreWallSections", kActionCheckForMoreWallSections);
    EEUnitAction::Register("CheckForOpenPosition", kActionCheckForOpenPosition);
    EEUnitAction::Register("CheckOwner", kActionCheckOwner);
    EEUnitAction::Register("CheckPreviousResource", kActionCheckPreviousResource);
    EEUnitAction::Register("CheckRange", kActionCheckRange);
    EEUnitAction::Register("CheckRepairSiteAccessibility", kActionCheckRepairSiteAccessibility);
    EEUnitAction::Register("CheckResourceAccessibility", kActionCheckResourceAccessibility);
    EEUnitAction::Register("CheckResourceCapacity", kActionCheckResourceCapacity);
    EEUnitAction::Register("CheckSafety", kActionCheckSafety);
    EEUnitAction::Register("CheckStorageAccessibility", kActionCheckStorageAccessibility);
    EEUnitAction::Register("Circle", kActionCircle);
    EEUnitAction::Register("CircleAirtrafficController", kActionCircleAirtrafficController);
    EEUnitAction::Register("Climb", kActionClimb);
    EEUnitAction::Register("Closed", kActionClosed);
    EEUnitAction::Register("Closing", kActionClosing);
    EEUnitAction::Register("ContinueToBrake", kActionContinueToBrake);
    EEUnitAction::Register("ContinueToClimb", kActionContinueToClimb);
    EEUnitAction::Register("ContinueToDescend", kActionContinueToDescend);
    EEUnitAction::Register("ContinueToFly", kActionContinueToFly);
    EEUnitAction::Register("ContinueToTaxi", kActionContinueToTaxi);
    EEUnitAction::Register("ContinueToWaitForLandingClearance", kActionContinueToWaitForLandingClearance);
    EEUnitAction::Register("ConvertEnemyBuilding", kActionConvertEnemyBuilding);
    EEUnitAction::Register("ConvertEnemyUnit", kActionConvertEnemyUnit);
    EEUnitAction::Register("ConvertToLocationGoal", kActionConvertToLocationGoal);
    EEUnitAction::Register("Dead", kActionDead);
    EEUnitAction::Register("Decelerate", kActionDecelerate);
    EEUnitAction::Register("DefendBuilding", kActionDefendBuilding);
    EEUnitAction::Register("DefendLocation", kActionDefendLocation);
    EEUnitAction::Register("DefendUnit", kActionDefendUnit);
    EEUnitAction::Register("Descend", kActionDescend);
    EEUnitAction::Register("Disband", kActionDisband);
    EEUnitAction::Register("DropoffResource", kActionDropoffResource);
    EEUnitAction::Register("Dying", kActionDying);
    EEUnitAction::Register("EmergencyTakeoff", kActionEmergencyTakeoff);
    EEUnitAction::Register("Engage", kActionEngage);
    EEUnitAction::Register("FaceEnemyUnit", kActionFaceEnemyUnit);
    EEUnitAction::Register("FaceLocation", kActionFaceLocation);
    EEUnitAction::Register("FadingOutInSpace", kActionFadingOutInSpace);
    EEUnitAction::Register("FindFarm", kActionFindFarm);
    EEUnitAction::Register("FindNewResource", kActionFindNewResource);
    EEUnitAction::Register("FindNewStorage", kActionFindNewStorage);
    EEUnitAction::Register("FindSafeLocation", kActionFindSafeLocation);
    EEUnitAction::Register("FindStorage", kActionFindStorage);
    EEUnitAction::Register("FindUnexploredArea", kActionFindUnexploredArea);
    EEUnitAction::Register("FleeDanger", kActionFleeDanger);
    EEUnitAction::Register("Fly", kActionFly);
    EEUnitAction::Register("GarrisonAtBuilding", kActionGarrisonAtBuilding);
    EEUnitAction::Register("GarrisonUpgrade", kActionGarrisonUpgrade);
    EEUnitAction::Register("GatherResource", kActionGatherResource);
    EEUnitAction::Register("GetNextAutoWaypoint", kActionGetNextAutoWaypoint);
    EEUnitAction::Register("GetNextPatrolPoint", kActionGetNextPatrolPoint);
    EEUnitAction::Register("GetNextMoveWaypoint", kActionGetNextMoveWaypoint);
    EEUnitAction::Register("GetNextTransportWaypoint", kActionGetNextTransportWaypoint);
    EEUnitAction::Register("GetContainerProgress", kActionGetContainerProgress);
    EEUnitAction::Register("GuardBuilding", kActionGuardBuilding);
    EEUnitAction::Register("GuardUnit", kActionGuardUnit);
    EEUnitAction::Register("HealUnit", kActionHealUnit);
    EEUnitAction::Register("HitTarget", kActionHitTarget);
    EEUnitAction::Register("HoldingPattern", kActionHoldingPattern);
    EEUnitAction::Register("HasResourceGoal", kActionHasResourceGoal);
    EEUnitAction::Register("Idle", kActionIdle);
    EEUnitAction::Register("InitialAttackState", kActionInitialAttackState);
    EEUnitAction::Register("InitialCollision", kActionInitialCollision);
    EEUnitAction::Register("InitialCollisionResolution", kActionInitialCollisionResolution);
    EEUnitAction::Register("InsufficientResources", kActionInsufficientResources);
    EEUnitAction::Register("Invalid", kActionInvalid);
    EEUnitAction::Register("Kill", kActionKill);
    EEUnitAction::Register("KillSilently", kActionKillSilently);
    EEUnitAction::Register("Land", kActionLand);
    EEUnitAction::Register("LaunchNextAirplane", kActionLaunchNextAirplane);
    EEUnitAction::Register("LoadIntoContainer", kActionLoadIntoContainer);
    EEUnitAction::Register("LookForEnemies", kActionLookForEnemies);
    EEUnitAction::Register("LookForHealee", kActionLookForHealee);
    EEUnitAction::Register("MoveToBuildSite", kActionMoveToBuildSite);
    EEUnitAction::Register("MoveToBuilding", kActionMoveToBuilding);
    EEUnitAction::Register("MoveToConversionRange", kActionMoveToConversionRange);
    EEUnitAction::Register("MoveToDefendedBuilding", kActionMoveToDefendedBuilding);
    EEUnitAction::Register("MoveToDefendedLocation", kActionMoveToDefendedLocation);
    EEUnitAction::Register("MoveToDefendedUnit", kActionMoveToDefendedUnit);
    EEUnitAction::Register("MoveToGuardedBuilding", kActionMoveToGuardedBuilding);
    EEUnitAction::Register("MoveToGuardedUnit", kActionMoveToGuardedUnit);
    EEUnitAction::Register("MoveToLocation", kActionMoveToLocation);
    EEUnitAction::Register("MoveToNextBuildSite", kActionMoveToNextBuildSite);
    EEUnitAction::Register("MoveToNextPatrolPoint", kActionMoveToNextPatrolPoint);
    EEUnitAction::Register("MoveToRendezvous", kActionMoveToRendezvous);
    EEUnitAction::Register("MoveToRepairSite", kActionMoveToRepairSite);
    EEUnitAction::Register("MoveToResource", kActionMoveToResource);
    EEUnitAction::Register("MoveToSafeLocation", kActionMoveToSafeLocation);
    EEUnitAction::Register("MoveToStorage", kActionMoveToStorage);
    EEUnitAction::Register("MoveToTownCenter", kActionMoveToTownCenter);
    EEUnitAction::Register("MoveToUnexploredArea", kActionMoveToUnexploredArea);
    EEUnitAction::Register("MoveToUnit", kActionMoveToUnit);
    EEUnitAction::Register("MoveToValidMapLocation", kActionMoveToValidMapLocation);
    EEUnitAction::Register("MoveToWaitingArea", kActionMoveToWaitingArea);
    EEUnitAction::Register("MoveToWallSection", kActionMoveToWallSection);
    EEUnitAction::Register("NotifyWaitingCitizen", kActionNotifyWaitingCitizen);
    EEUnitAction::Register("Open", kActionOpen);
    EEUnitAction::Register("Opening", kActionOpening);
    EEUnitAction::Register("PickedUpLoadableUnits", kActionPickedUpLoadableUnits);
    EEUnitAction::Register("PostCollisionNextWaypoint", kActionPostCollisionNextWaypoint);
    EEUnitAction::Register("PostCalamityFlee", kActionPostCalamityFlee);
    EEUnitAction::Register("PrepareToCastCalamity", kActionPrepareToCastCalamity);
    EEUnitAction::Register("PrepareToMove", kActionPrepareToMove);
    EEUnitAction::Register("PrepareToStop", kActionPrepareToStop);
    EEUnitAction::Register("PrepareToTurn", kActionPrepareToTurn);
    EEUnitAction::Register("QueueNewBuilding", kActionQueueNewBuilding);
    EEUnitAction::Register("ReacquireEnemyUnit", kActionReacquireEnemyUnit);
    EEUnitAction::Register("ReacquireGoal", kActionReacquireGoal);
    EEUnitAction::Register("ReacquireLoadContainer", kActionReacquireLoadContainer);
    EEUnitAction::Register("RecalculateLanding", kActionRecalculateLanding);
    EEUnitAction::Register("RepairBuilding", kActionRepairBuilding);
    EEUnitAction::Register("RepairUnit", kActionRepairUnit);
    EEUnitAction::Register("RepathAroundObstacle", kActionRepathAroundObstacle);
    EEUnitAction::Register("RequestLanding", kActionRequestLanding);
    EEUnitAction::Register("ResourcesDepleting", kActionResourcesDepleting);
    EEUnitAction::Register("ResourcesRotting", kActionResourcesRotting);
    EEUnitAction::Register("RetaliateAgainstAttacker", kActionRetaliateAgainstAttacker);
    EEUnitAction::Register("ReturnToInitialContactLocation", kActionReturnToInitialContactLocation);
    EEUnitAction::Register("RunFromAttacker", kActionRunFromAttacker);
    EEUnitAction::Register("SearchForSecondaryTarget", kActionSearchForSecondaryTarget);
    EEUnitAction::Register("SelectNewTarget", kActionSelectNewTarget);
    EEUnitAction::Register("SendParatrooperPlaneOffMap", kActionSendParatrooperPlaneOffMap);
    EEUnitAction::Register("ShouldIFollowEnemyUnit", kActionShouldIFollowEnemyUnit);
    EEUnitAction::Register("ShouldIReturnToInitialContactLocation", kActionShouldIReturnToInitialContactLocation);
    EEUnitAction::Register("SpecialLocation", kActionSpecialLocation);
    EEUnitAction::Register("SwitchToAttackGround", kActionSwitchToAttackGround);
    EEUnitAction::Register("TaskSmartCitizen", kActionTaskSmartCitizen);
    EEUnitAction::Register("Takeoff", kActionTakeoff);
    EEUnitAction::Register("Taxi", kActionTaxi);
    EEUnitAction::Register("TrackEnemyUnit", kActionTrackEnemyUnit);
    EEUnitAction::Register("Turn", kActionTurn);
    EEUnitAction::Register("TurnToFaceHealee", kActionTurnToFaceHealee);
    EEUnitAction::Register("TurnToUnitFacing", kActionTurnToUnitFacing);
    EEUnitAction::Register("UnderAttack", kActionUnderAttack);
    EEUnitAction::Register("UnitRotting", kActionUnitRotting);
    EEUnitAction::Register("UnloadTransport", kActionUnloadTransport);
    EEUnitAction::Register("WaitForBuildSiteToClear", kActionWaitForBuildSiteToClear);
    EEUnitAction::Register("WaitForGarrisonCost", kActionWaitForGarrisonCost);
    EEUnitAction::Register("WaitForLandingClearance", kActionWaitForLandingClearance);
    EEUnitAction::Register("WaitForObstacleToClear", kActionWaitForObstacleToClear);
    EEUnitAction::Register("WaitForOpenPosition", kActionWaitForOpenPosition);
    EEUnitAction::Register("WaitForPassengers", kActionWaitForPassengers);
    EEUnitAction::Register("WaitForTransport", kActionWaitForTransport);
    EEUnitAction::Register("WaitForReload", kActionWaitForReload);
    EEUnitAction::Register("WaitForTakeoffClearance", kActionWaitForTakeoffClearance);
}

// Art of Conquest's triggers of EEUnitTrigger::RegisterAll (EXE 0x62a8e5), registered as its build starts (a static
// initialiser: the registry is ready before any code runs, ee/EEClassRegistry.h). As a mod, its module registers them
// from its EEModMain.
static struct EEUnitTriggerNames {
    EEUnitTriggerNames()
    {
        gUnitTriggerNames.RegisterOwn(kTriggerAmmoExhausted, NULL, "AmmoExhausted");
        gUnitTriggerNames.RegisterOwn(kTriggerAttackerInWeaponRange, NULL, "AttackerInWeaponRange");
        gUnitTriggerNames.RegisterOwn(kTriggerCargoIsEmpty, NULL, "CargoIsEmpty");
        gUnitTriggerNames.RegisterOwn(kTriggerEnemyUnitUndetectable, NULL, "EnemyUnitUndetectable");
        gUnitTriggerNames.RegisterOwn(kTriggerFlyOffMapAfterAttack, NULL, "FlyOffMapAfterAttack");
        gUnitTriggerNames.RegisterOwn(kTriggerGoalIsNotCalamity, NULL, "GoalIsNotCalamity");
        gUnitTriggerNames.RegisterOwn(kTriggerLocationInSpace, NULL, "LocationInSpace");
        gUnitTriggerNames.RegisterOwn(kTriggerReachedBottomOfSpace, NULL, "ReachedBottomOfSpace");
        gUnitTriggerNames.RegisterOwn(kTriggerUnitHitSpace, NULL, "UnitHitSpace");
    }
} sUnitTriggerNames;
