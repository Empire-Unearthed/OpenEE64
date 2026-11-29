// Art of Conquest's functions of Empire Earth/Units/EEUCMissile.cpp (tools/game_switch.py): The missile's unit class
// as Art of Conquest has it: the missile base's ICBM, a lifetime, the hit-target action and the switch to attack
// ground
#include <windows.h>
#include <stdio.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GETransformation.h"
#include "lle/SESoundManager.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"

#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackGround.h"
#include "ee/EEUCMissile.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EESoundObject.h"
#include "ee/EEEffectManager.h"
#include "ee/EEGameSound.h"
#include "ee/EEMiniMap.h"
#include "ee/EmpireEarth.h"

// Actual original pooled words 0x447230/0x447234; values verified independently of code references.
static const float kMissileHeightOffset = 0.3f;
static const float kMissileProximitySquared = 2.25f;

// The original first argument reads only the base tile. Its sole ComplexUnit caller does not uniquely
// recover narrower pointer specificity; this declaration records the minimum proven contract.
bool EEIsOnTargetTiles(EEUnit* inUnit, EEUnit* inTarget);

// FUNCTION: EXE 0x617337
// Returns whether the missile hit the ground after its flight time (0.3 higher over its target): sets it down there
// and, for an attack-ground goal, leaves a shell hole and returns true (never for a missile base's missiles)
bool EEUCMissile::CheckGroundImpact(EEComplexUnit* inUnit)
{
    long theX;
    long theY;
    long theType = inUnit->mLauncherClass->mUnitType;
    EEUnitGoal* theGoal = inUnit->mGoalState;
    bool theResult = false;
    if ((theType != kUnitTypeCpMissileBase && theGoal == NULL) || (theType == kUnitTypeCpMissileBase && theGoal != NULL && theGoal->mKind != kGoalAttackGround))
        return false;
    const GETransformation& theLocation = inUnit->mPhysicalModel.GetLocation();
    GE3DPoint thePosition(theLocation.GetX(), theLocation.GetY(), theLocation.GetZ());
    GE3DPoint theTarget(0.0f, 0.0f, 0.0f);
    float theOffset = 0.0f;
    bool theNear = false;
    if (theGoal != NULL) {
        theGoal->GetGoalLocation(theTarget);
        theNear = theGoal->mKind != kGoalAttackGround && !(thePosition.DistanceToSquared(theTarget) > kMissileProximitySquared);
//
    }
    if (inUnit->mFlightTime != 0 || theNear)
        return false;
    // a missile base's missile may get here without a goal: there is no goal kind to test (it used to be read
    // through NULL)
    if (theGoal == NULL)
        return false;
    if ((inUnit->mGoalState->mKind == kGoalAttackUnit && !EEIsOnTargetTiles(inUnit, static_cast<EEUGAttackUnit*>(inUnit->GetGoal())->mTarget))
        || (inUnit->mLauncherClass->mUnitType == kUnitTypeCpMissileBase
            && ::gWorld.mMap->GetTile(UMFloatToLong(theTarget.GetX()), UMFloatToLong(theTarget.GetY())) == inUnit->mTile))
        theOffset = kMissileHeightOffset;
    ::gWorld.mMap->GetGroundPoint(thePosition, theTarget);
    if (thePosition.GetZ() < theTarget.GetZ() + theOffset && theTarget.GetZ() >= 0.0f
        && inUnit->mLauncherClass->mUnitType != kUnitTypeMissileBase) {
        inUnit->PlaceOnGround(thePosition);
        GETransformation theTransformation(false);
        theTransformation = theLocation;
        theTransformation.SetZ(theTransformation.GetZ() + theOffset);
        EEUpdateUnitTile(&theTransformation, inUnit, &theX, &theY);
        theResult = inUnit->mGoalState->mKind == kGoalAttackGround;
        if (theResult && inUnit->mUnitClass->mShellHoleEffect != NULL)
            EEPlaceImpactDecal(inUnit, thePosition);
    }
    return theResult;
}

// FUNCTION: EXE 0x61765d
// Handles the missile's new action: on a hit plays the splash or death effect and sound, fires its shot and dies
// (attack-unit goals, ICBM ground strikes); switches to attack ground; on retarget follows the target's container
void EEUCMissile::ActionChanged(EEComplexUnit* inUnit)
{
    float theVolume;
    float thePan;
    float thePitch;
    GE3DPoint thePosition(0.0f, 0.0f, 0.0f);
    GE3DPoint theGround(0.0f, 0.0f, 0.0f);
    EEUnitGoal* theGoal = inUnit->mGoalState;
    switch (inUnit->mCommand ? inUnit->mCommand->mType : 0) {
    case kActionSwitchToAttackGround: {
        GE3DPoint theTarget(0.0f, 0.0f, 0.0f);
        theGoal->GetGoalLocation(theTarget);
        inUnit->SetGoal(new EEUGAttackGround(theTarget, theGoal->GetB1C()), 0, 0);
        inUnit->StartAction(kActionAdvance);
        this->ActionChanged(inUnit);
        break;
    }
    case kActionHitTarget: {
        thePosition.SetX(inUnit->mPhysicalModel.GetLocation().GetX());
        thePosition.SetY(inUnit->mPhysicalModel.GetLocation().GetY());
        thePosition.SetZ(inUnit->mPhysicalModel.GetLocation().GetZ());
        if (thePosition.GetZ() < 0.0f && inUnit->mTile->GetHeight() < 0.0f && theGoal->mKind != kGoalAttackUnit && this->mSplashEffect != NULL) {
            thePosition.SetZ(0.0f);
            gEffectManager->CreatePlacedEffect(thePosition, this->mSplashEffect, NULL);
        } else if (this->mDeathEffect != NULL) {
            if (thePosition.GetZ() < inUnit->mTile->GetHeight())
                ::gWorld.mMap->GetGroundPoint(thePosition, theGround);
            else
                theGround = thePosition;
            const_cast<GETransformation&>(inUnit->mPhysicalModel.GetLocation()).SetX(theGround.GetX());
            const_cast<GETransformation&>(inUnit->mPhysicalModel.GetLocation()).SetY(theGround.GetY());
            const_cast<GETransformation&>(inUnit->mPhysicalModel.GetLocation()).SetZ(theGround.GetZ());
            gEffectManager->CreateUnitEffect(inUnit, this->mDeathEffect, NULL, 0, 0, 0);
        }
        EESoundObject* theSound = inUnit->mStats->mDeathSound;
        if (theSound != NULL) {
            this->GetSoundParameters(inUnit, theSound, &theVolume, &thePan, &thePitch);
            gSoundManager->Play(theSound->mSampleID, theVolume, thePan, thePitch, theSound->mLooping, NULL);
        }
        inUnit->SetCurrentPhysicsAction(2);
        inUnit->SetAnimation(4, -1, 0);
        inUnit->DropPath();
        if (inUnit->mHitPoints > 0)
            this->FireShot(inUnit);
        if (inUnit->mGoalState->mKind == kGoalAttackUnit
            || (inUnit->mUnitClass->mUnitType == kUnitTypeCpICBM && inUnit->mGoalState->mKind == kGoalAttackGround)) {
            inUnit->StartAction(kActionDead);
            this->ActionChanged(inUnit);
            if (inUnit->mUnitClass->GetPopulationCost() > 0)
                inUnit->mPlayer->mPopulationCount -= inUnit->mUnitClass->GetPopulationCost();
            gMiniMap->MoveUnit(inUnit, inUnit->mTileX, inUnit->mTileY, -10000, -10000);
        }
        break;
    }
    case kActionSelectNewTarget: {
        EEUGAttackUnit* theAttack = static_cast<EEUGAttackUnit*>(theGoal);
        if (theAttack->mTarget->mHitPoints < 1) {
            inUnit->StartAction(kActionDying);
            this->ActionChanged(inUnit);
        } else
            theAttack->SetTarget(theAttack->mTarget->mComplexUnit->mContainer);
        break;
    }
    default:
        this->HandleActionChanged(inUnit);
        break;
    }
}

// FUNCTION: EXE 0x61799b
// Launches the missile: tilts it to its launcher's launch pitch and starts the launch delay and a 300 s lifetime; true
bool EEUCMissile::LaunchProjectile(EEComplexUnit* inUnit, const GE3DPoint& inLocation)
{
    GETransformation theRotation;
    EEUnitClass* theClass = inUnit->mLauncherClass;
    theRotation.SetOrientationYPR(0.0f, theClass->mLaunchPitch, 0.0f);
    GETransformation theTransformation(false);
    inUnit->mPhysicalModel.GetLocation().Apply(theRotation, theTransformation);
    long theX;
    long theY;
    EEUpdateUnitTile(&theTransformation, inUnit, &theX, &theY);
    inUnit->SetFlightTime(theClass->mMissileDelayTime);
    inUnit->mCloaked = 300000;
    inUnit->SetVelocity(0.0f);
    return true;
}

// FUNCTION: EXE 0x617a37
// Answers the missile triggers: hit unit (attacks it; also true when its lifetime ran out), ground and water impact,
// rotted or dying done (always with an attack-unit goal), target dead or in a container, new target
long EEUCMissile::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    long theResult = 0;
    bool theFlag = false;
    switch (inEvent) {
    case kTriggerProjectileHitUnit: {
        EEUnit* theTarget = this->FindImpactUnit(inUnit);
        if (theTarget != NULL) {
            inUnit->SetGoal(new EEUGAttackUnit(inUnit, theTarget, false, false), 0, 0);
            theFlag = true;
        } else if (inUnit->mCloaked == 0)
            theFlag = true;
        break;
    }
    case kTriggerResourcesRottedAway:
    case kTriggerUnitRottedAway:
        if (inUnit->mGoalState != NULL && inUnit->mGoalState->mKind == kGoalAttackUnit)
            theFlag = true;
        else if (EEUnitClass::EvaluateCondition(inUnit, inEvent))
            theFlag = true;
        break;
    case kTriggerDyingAnimationFinished:
        if (inUnit->mGoalState != NULL && inUnit->mGoalState->mKind == kGoalAttackUnit)
            theFlag = true;
        else if (EEUnitClass::EvaluateCondition(inUnit, inEvent))
            theFlag = true;
        break;
    case kTriggerProjectileHitGround:
        theFlag = this->CheckGroundImpact(inUnit);
        break;
    default:
        theResult = EEUnitClass::EvaluateCondition(inUnit, inEvent);
        break;
    case kTriggerUnitTargetNoLongerValid:
        if (inUnit->mGoalState != NULL && inUnit->mGoalState->mKind == kGoalAttackUnit) {
            EEUnit* theTarget = static_cast<EEUGAttackUnit*>(inUnit->GetGoal())->mTarget;
            if (theTarget->mHitPoints < 1)
                theFlag = true;
            else if (theTarget->mComplexUnit != NULL && theTarget->mComplexUnit->mContainer != NULL)
                theFlag = true;
            else
                theFlag = false;
        }
        break;
    case kTriggerProjectileHitWater:
        theFlag = this->CheckWaterImpact(inUnit);
        break;
    case kTriggerNewTargetSelected:
        theFlag = true;
        break;
    case kTriggerUnitHitSpace:
        break;
    }
    if (theFlag)
        theResult = 1;
    return theResult;
}

// FUNCTION: EXE 0x617bb2
// Steps the missile's physics, effects and sound, and counts down its rotting time, launch delay and lifetime
void EEUCMissile::Update(EEComplexUnit* inUnit)
{
    if (this->mPhysicsModel != NULL && inUnit->mTileX != -10000)
        this->mPhysicsModel->Step(inUnit);
    this->UpdateEffects(inUnit);
    this->RefreshSound(inUnit);
    if ((inUnit->mCommand ? inUnit->mCommand->mType : 0) == kActionUnitRotting) {
        long theTime = inUnit->mRottingAwayTime - gPhysics->mTickTimeMs;
        if (theTime < 0)
            theTime = 0;
        inUnit->SetRottingAwayTime(theTime);
    }
    long theElapsed = gPhysics->mTickTimeMs;
    if (theElapsed == 0)
        theElapsed = 1;
    if (inUnit->mFlightTime != 0) {
        long theTime = inUnit->mFlightTime - theElapsed;
        if (theTime < 0)
            theTime = 0;
        inUnit->SetFlightTime(theTime);
    }
    if ((long)inUnit->mCloaked <= 0)
        return;
    long theTime = inUnit->mCloaked - theElapsed;
    if (theTime < 0)
        theTime = 0;
    inUnit->mCloaked = theTime;
}
