// Art of Conquest's functions of Empire Earth/Units/EEUCLand.cpp (tools/game_switch.py): The land unit's class as Art
// of Conquest has it: the radio man and his paratroop plane, power and the time-warp colour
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

// 0x20b6ff (EEUCAirplane.cpp): the plane's flight for inPlayer (provisional name)
void EECreateCarrierAircraft(EEComplexUnit* inUnit, long inPlayer);
// 0xde4a9 (EEE2DBattlefieldAmbient.cpp's range): the unit's battlefield ambience (provisional name)
void EEPlaceTrackDecal(EEComplexUnit* inUnit);

// FUNCTION: EXE 0x6138c0
// Handles a land unit's new action: a radio man's special order calls the paratroop plane, a rotting body leaves
// its blood stain; then the common handling
void EEUCLand::ActionChanged(EEComplexUnit* inUnit)
{
    switch (inUnit->mCommand ? inUnit->mCommand->mType : 0) {
    case kActionSpecialLocation:
        if (this->mUnitType == kUnitTypeInf10RadioMan) {
            inUnit->SetCurrentPhysicsAction(1);
            inUnit->SetAnimation(0xb, -1, 0);
            this->CallParatroopPlane(inUnit);
        }
        break;
    case kActionResourcesRotting:
        if (inUnit->mUnitClass->mBloodStainEffect != NULL)
            EEPlaceTrackDecal(inUnit);
        break;
    }
    this->HandleActionChanged(inUnit);
}

// FUNCTION: EXE 0x61393c
// Calls a paratroop plane (class 0x2e1): it appears over the last map tile beyond the unit in +y and flies to the
// unit's goal location to unload its cargo
void EEUCLand::CallParatroopPlane(EEComplexUnit* inUnit)
{
    EEUnitClass* thePlaneClass = gUnitClassTable[kUnitTypeParatrooperPlane];
    GETransformation theTransformation;
    long theX = inUnit->mTileX;
    long theY = inUnit->mTileY;
    while (::gWorld.GetMap()->GetTile(theX, theY) != NULL)
        theY++;
    theTransformation.SetX((float)theX);
    theTransformation.SetY((float)(theY - 1));
    theTransformation.SetZ(thePlaneClass->mCruiseAltitude);
    theTransformation.SetOrientationYPR(3.1415927f, 0.0f, 0.0f);
    EEComplexUnit* thePlane = thePlaneClass->CreateUnitAt(theTransformation, 0, 0, inUnit)->mComplexUnit;
    EECreateCarrierAircraft(thePlane, inUnit->mPlayer->mPlayerID);
    thePlane->mOrientation = GEOrientation(3.1415927f, 0.0f, 0.0f);
    GE3DPoint theTarget;
    inUnit->mGoalState->GetGoalLocation(theTarget);
    thePlane->QueueGoal(new EEUGUnloadTransport(thePlane, (long)theTarget.GetX(), (long)theTarget.GetY(), false), 0);
    thePlane->SetFlightTime(1000000);
    GE3DPoint theStart(theTransformation);
    thePlane->mUnitClass->PathToward(thePlane, theStart, theTarget, true);
    thePlane->StartAction(kActionFly);
    thePlane->mUnitClass->ActionChanged(thePlane);
}

// FUNCTION: EXE 0x613abf
// Advances a land unit each tick (physics, turrets, wheels, timers, animation, power, attack frames, rotting, medic
// healing, regeneration); herd members, nature's units and map animals update as animals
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
        this->RegeneratePower(inUnit);
        inUnit->Fn1FA98C();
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
        if (inUnit->mStats->mRegeneration > 0)
            this->Regenerate(inUnit);
        this->Fn157269(inUnit);
        return;
    }
    this->UpdateAnimal(inUnit);
}
