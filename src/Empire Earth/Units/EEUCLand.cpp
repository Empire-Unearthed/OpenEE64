// C:\EEX\Empire Earth\Units\EEUCLand.cpp (file name inferred: no __FILE__; the class name).
// The land unit class:
// 0x213866..0x213c60 (after EEUCHelicopterTransport.cpp; EEUCLandable.cpp follows). One unit per EEUC* class in
// alphabetical order. Unit flags: the exe's module set. Its ctor is inline (EEUnitClass.cpp's factory); slots +0x78,
// +0x74, +0xe0 (the paratroopers), +0xbc, +0xb8 in address order, then EEComplexUnit::UpdateWheels's COMDAT after its
// first user VirtualB8.
#include <windows.h>
#include <stdio.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/U2DPoint.h"
#include "lle/U2DRectangle.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIArea.h"
#include "ee/EEHerd.h"
#include "ee/EEWheel.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGUnloadTransport.h"
#include "ee/EEUCLand.h"
#include "ee/EEModOverride.h"   // DEVIATION (AoC as a mod): the mark EE_OVERRIDABLE


// FUNCTION: EXE 0x613866
// Sets up a new land unit: its class's resource (and amount when it has one) and, for a unit that starts with full
// power, its power
void EEUCLand::UnitCreated(EEComplexUnit* inUnit)
{
    EEUnitClass::UnitCreated(inUnit);
    inUnit->SetResourceType(this->mResourceType);
    if (inUnit->mResourceType != kResourceNone)
        inUnit->SetResourceAmount(this->mResourceAmount);
    if (inUnit->mUnitClass->HasRole(kUnitRoleStartsFullPower))   // DEVIATION (AoC as a mod): the role starts_full_power (Art of Conquest named its unit type)
        inUnit->SetPower(inUnit->mUnitClass->mPower);
}

// FUNCTION: EXE 0x613a94
// Updates the unit's ripples while it is alive and the effect's detail level is shown
void EEUCLand::UpdateEffects(EEComplexUnit* inUnit)
{
    if (this->mRippleEffect != NULL && inUnit->mHitPoints > 0 && this->mRippleEffect->mDetailLevel <= gEffectDetail)
        this->UpdateRipples(inUnit);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCLand.cpp
// FUNCTION: EE 0x605347
// Advances a land unit each tick (physics, turrets, wheels, timers, animation, attack frames, rotting, medic
// healing, regeneration); herd members, nature's units and map animals update as animals
// DEVIATION (AoC as a mod): opened for override: an expansion's land units do more each tick (Art of Conquest: power
// regeneration and the fanaticism colour)
EE_OVERRIDABLE(simulation)
void EEUCLand::Update(EEComplexUnit* inUnit)
{
    long theFrame = inUnit->mPhysicalModel.GetFrame();
    if (inUnit->mHerd == NULL && inUnit->mPlayer->mPlayerID != 0 && !EEHerd::IsAnimalOnMap(inUnit)) {
        inUnit->SetLastHitPoints(inUnit->mHitPoints);
        if (this->mPhysicsModel != NULL && inUnit->mTileX != -10000) {
            this->mPhysicsModel->Step(inUnit);
            inUnit->UpdateTurrets();
        }
        inUnit->UpdateWheels();
        this->UpdateEffects(inUnit);
        inUnit->UpdateReloadTimer();
        inUnit->UpdateTargetSearchTimer();
        this->UpdateCamouflageTimer(inUnit);
        long theAttack = this->Animate(inUnit);
        this->RefreshSound(inUnit);
        unsigned long theCommand = inUnit->mCommand ? inUnit->mCommand->mType : 0;
        switch (theCommand) {
        case kActionAttackEnemyUnit:
        case kActionAttackLocation:
        case kActionWaitForReload:
        case kActionFaceLocation:
            this->FireOnAttackFrame(inUnit, theAttack, theFrame);
            break;
        case kActionUnitRotting: {
            long theTime = inUnit->mRottingAwayTime - gPhysics->mTickTimeMs;
            if (theTime < 0)
                theTime = 0;
            inUnit->SetRottingAwayTime(theTime);
            break;
        }
        }
        if (this->mIsMedic) {
            inUnit->UpdateHealSearchTimer();
            if (inUnit->mGoalState != NULL && inUnit->mGoalState->mKind == kGoalHealUnit)
                inUnit->mGoalState->Work(inUnit);
        }
        if (this->mRegeneration != 0)
            this->Regenerate(inUnit);
        this->Fn157269(inUnit);
        return;
    }
    this->UpdateAnimal(inUnit);
}
#endif   // EE_AOC

// FUNCTION: EXE 0x613c37
// Updates each of the unit's wheels
void EEComplexUnit::UpdateWheels()
{
    unsigned long theCount = this->mNumWheels;
    for (unsigned long i = 0; i < theCount; i++)
        this->mWheels[i]->Update(this);
}

// ICF-FOLDED: EXE 0x418aa9
// (no address of its own: folded into the shared `mov al, 1; ret` body the vtable slot points at)
bool EEUCLand::CanAttackMove()
{
    return true;
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCLand.cpp
// DEVIATION (AoC as a mod): not in the original. Art of Conquest's land classes handle a new action themselves (the
// class's slot +0x74 there); the base game's does what the class did without the override, the common handling
// DEVIATION (AoC as a mod): opened for override: an expansion's land units handle a new action their own way (Art of
// Conquest: the radio man's order calls the paratroop plane, a rotting body leaves its blood stain)
EE_OVERRIDABLE(simulation)
void EEUCLand::ActionChanged(EEComplexUnit* inUnit)
{
    EEUnitClass::ActionChanged(inUnit);
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCLand.cpp
// DEVIATION (AoC as a mod): not in the original. Art of Conquest's slot (+0xe0 there), so that both games' land
// unit classes have one table; the base game never calls it and does nothing in it
// DEVIATION (AoC as a mod): opened for override: an expansion's land unit calls for its own transport (Art of Conquest:
// the paratroop plane flies in for the radio man)
EE_OVERRIDABLE(simulation)
void EEUCLand::CallParatroopPlane(EEComplexUnit* inUnit)
{
}
#endif   // EE_AOC
