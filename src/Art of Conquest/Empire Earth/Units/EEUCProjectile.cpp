// Art of Conquest's functions of Empire Earth/Units/EEUCProjectile.cpp (tools/game_switch.py): The projectile's unit
// class as Art of Conquest has it: the hit-target action, the parachute bomb, the flaming arrows, remains, shell holes
// and space
#include <windows.h>
#include <stdio.h>
#include <typeinfo>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/SESoundManager.h"
#include "lle/USingleton.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackGround.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEPhysics.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEEffectManager.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EECalamityManager.h"
#include "ee/EECalamityClass.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EECivPowersManager.h"
#include "ee/EEUCProjectile.h"

// 0x447338: the height below which a projectile has landed (one .rdata copy per unit: a named const)
static const float kProjectileLowHeight = 3.0f;

// FUNCTION: EXE 0x619143
// Returns whether a projectile hit the ground (bombs, low launches, after 1 s of flight): attacks the ground there
// unless it came down on its target building or wall, and leaves a shell hole on land
bool EEUCProjectile::CheckGroundImpact(EEComplexUnit* inUnit)
{
    GE3DPoint thePosition(0.0f, 0.0f, 0.0f);
    GE3DPoint theGround(0.0f, 0.0f, 0.0f);
    bool theResult = false;
    EEUnitGoal* theGoal = inUnit->mGoalState;
    if (this->mCategory != kUnitCategoryBomb && !(inUnit->mProjectileStart.GetZ() < kProjectileLowHeight) && !(inUnit->mFlightTime > 1000))
        return theResult;
    inUnit->GetPosition(thePosition);
    if (::gWorld.mMap->GetTile(UMFloor(thePosition.GetX()), UMFloor(thePosition.GetY())) != NULL) {
        ::gWorld.mMap->GetGroundPoint(thePosition, theGround);
    } else {
        theGround = thePosition;
        theGround.SetZ(inUnit->mTile->GetHeight());
    }
    if (!(thePosition.GetZ() <= theGround.GetZ()))
        return theResult;
    bool theOnTarget = false;
    if (theGoal != NULL && theGoal->mKind == kGoalAttackUnit) {
        EEUnit* theTarget = static_cast<EEUGAttackUnit*>(theGoal)->mTarget;
        EEUnitClass* theClass = theTarget->GetUnitClass();
        if (theClass->IsLandBuilding() || theClass->mIsWall) {
            unsigned long theX = theTarget->GetTileX();
            unsigned long theY = theTarget->GetTileY();
            if ((unsigned long)inUnit->GetTileX() >= theX && (unsigned long)inUnit->GetTileX() < theX + theClass->mTileSize
                && (unsigned long)inUnit->GetTileY() >= theY && (unsigned long)inUnit->GetTileY() < theY + theClass->mTileSize)
                theOnTarget = true;
        }
    }
    if (!theOnTarget)
        inUnit->SetGoal(new EEUGAttackGround(theGround, false), 0, 0);
    if (theGround.GetZ() >= 0.0f && inUnit->GetUnitClass()->mShellHoleEffect != NULL)
        EEPlaceImpactDecal(inUnit, theGround);
    theResult = true;
    return theResult;
}

// FUNCTION: EXE 0x619388
// Handles the projectile's new action: on a hit plays its effects and sound, drops a parachute's cargo or fires, may
// set a target on fire (flaming arrows), dies and leaves remains; retargets a dead target's tile or its container
// port: theZ, theRoll are doubles: the original keeps them on the x87 stack, unrounded
void EEUCProjectile::ActionChanged(EEComplexUnit* inUnit)
{
    float theVolume;
    float thePan;
    float thePitch;
    bool theAlive;
    GE3DPoint thePosition(0.0f, 0.0f, 0.0f);
    GE3DPoint theGround(0.0f, 0.0f, 0.0f);
    EEUnitGoal* theGoal = inUnit->mGoalState;
    switch (inUnit->mCommand ? inUnit->mCommand->mType : 0) {
    case kActionUnitRotting:
        inUnit->SetAnimation(5, -1, 0);
        inUnit->SetRottingAwayTime(this->mRottingTime);
        break;
    case kActionHitTarget: {
        thePosition.SetX(inUnit->mPhysicalModel.GetLocation().GetX());
        thePosition.SetY(inUnit->mPhysicalModel.GetLocation().GetY());
        double theZ = inUnit->mPhysicalModel.GetLocation().GetZ();
        thePosition.SetZ(theZ);
        if (thePosition.GetZ() < 0.0f && inUnit->mTile->GetHeight() < 0.0f && theGoal->mKind != kGoalAttackUnit && this->mSplashEffect != NULL) {
            thePosition.SetZ(0.0f);
            gEffectManager->CreatePlacedEffect(thePosition, this->mSplashEffect, NULL);
        } else if (this->mDeathEffect != NULL) {
            // the original keeps the z in st(0) (theZ) and compares z < height (EEUCMissile's twin shape)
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
        if (inUnit->mUnitClass->mUnitType == kUnitTypeParachuteBomb) {
            inUnit->UnloadCargoAtTile((long)thePosition.GetX(), (long)thePosition.GetY(), false);
            if (inUnit->GetNumCargoUnits() != 0)
                inUnit->KillCargo();
        } else {
            this->FireShot(inUnit);
        }
        if (inUnit->mUnitClass->mUnitType == kUnitTypeBombForSASExplosiveExpert && inUnit->mGoalState != NULL && inUnit->mGoalState->mKind == kGoalAttackUnit) {
            EEUnit* theUnit = static_cast<EEUGAttackUnit*>(inUnit->mGoalState)->mTarget;
            EEComplexUnit* theTarget = dynamic_cast<EEComplexUnit*>(theUnit);
            if (theTarget != NULL)
                theTarget->SetIsTinted(false);
        }
        if (inUnit->GetLineOfSight() > 0.0f) {
            inUnit->SightOffHere();
            theAlive = true;
        } else {
            theAlive = false;
        }
        inUnit->SetHitPoints(0);
        if (theAlive)
            inUnit->SightOnHere();
        if (inUnit->mUnitClass->mUnitType == kUnitTypeFlamingArrow && inUnit->mComplexUnit->mGoalState->mKind == kGoalAttackUnit) {
            EECalamityClass* theClass = NULL;
            USingleton<EECalamityManager>::GetInstance()->GetCalamityClass(0x17, theClass);
            EEUnit* theTarget = static_cast<EEUGAttackUnit*>(inUnit->mComplexUnit->mGoalState)->mTarget;
            if (gUnitSetManager.GetSet(theClass->GetUnitSet())->Contains(theTarget->mUnitClass->mUnitType)) {
                EECivPower* thePower = gCivPowersManager.GetPowerRecord(kCivPowerFlamingArrows);
                double theRoll = gPhysics->mRandom.Generate() * 100.0f;
                if (theRoll <= thePower->mChance)
                    USingleton<EECalamityManager>::GetInstance()->CreateUnitCalamity(
                        0x18, -1, static_cast<EEUGAttackUnit*>(inUnit->mComplexUnit->mGoalState)->mTarget->GetUnitID(),
                        inUnit->mPlayer->GetPlayerID());
            }
        }
        if (inUnit->mGoalState->mKind == kGoalAttackUnit)
            inUnit->StartAction(kActionDead);
        else
            inUnit->StartAction(kActionDying);
        this->ActionChanged(inUnit);
        if (this->mRemainsClass != NULL && this->mIsProjectile && !gWorldClearing && !gFreeCamera)
            this->CreateRemainsUnit(inUnit);
        break;
    }
    case kActionSelectNewTarget: {
        EEUnit* theTarget = static_cast<EEUGAttackUnit*>(theGoal)->mTarget;
        if (theTarget->mHitPoints < 1) {
            thePosition.SetX((float)(static_cast<EEUGAttackUnit*>(theGoal))->mTarget->mTileX);
            thePosition.SetY((float)(static_cast<EEUGAttackUnit*>(theGoal))->mTarget->mTileY);
            EEMapTile* theTile = ::gWorld.mMap->GetTile(static_cast<EEUGAttackUnit*>(theGoal)->mTarget->mTileX,
                                                        static_cast<EEUGAttackUnit*>(theGoal)->mTarget->mTileY);
            if (theTile != NULL)
                thePosition.SetZ(theTile->GetHeight());
            inUnit->SetGoal(new EEUGAttackGround(thePosition, false), 0, 0);
        } else {
            static_cast<EEUGAttackUnit*>(theGoal)->SetTarget(theTarget->mComplexUnit->mContainer);
        }
        break;
    }
    default:
        this->HandleActionChanged(inUnit);
        break;
    }
}

// FUNCTION: EXE 0x6199a5
// Answers the projectile triggers: hit unit (attacks it if targetable), flight time over, ground and water impact,
// rotted or dying done (always with an attack-unit goal), target dead or in a container, new target
long EEUCProjectile::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    long theResult = 0;
    bool theFlag = false;
    switch (inEvent) {
    case kTriggerProjectileHitUnit: {
        EEUnit* theTarget = this->FindImpactUnit(inUnit);
        if (theTarget != NULL) {
            if (EEUUGetIsUnitClassTargetable(inUnit, theTarget->GetUnitClass()))
                inUnit->SetGoal(new EEUGAttackUnit(inUnit, theTarget, false, false), 0, 0);
            theFlag = true;
        }
        break;
    }
    case kTriggerDyingAnimationFinished:
    case kTriggerResourcesRottedAway:
    case kTriggerUnitRottedAway:
        if (inUnit->mGoalState != NULL && inUnit->mGoalState->mKind == kGoalAttackUnit)
            theFlag = true;
        else if (EEUnitClass::EvaluateCondition(inUnit, inEvent))
            theFlag = true;
        break;
    case kTriggerFlightTimeAlarm:
        theFlag = inUnit->mFlightTime >= inUnit->mStats->mFlightTime;
        break;
    case kTriggerProjectileHitGround:
        theFlag = this->CheckGroundImpact(inUnit);
        break;
    default:
        theResult = EEUnitClass::EvaluateCondition(inUnit, inEvent);
        break;
    case kTriggerUnitTargetNoLongerValid: {
        EEUnitGoal* theGoal = inUnit->mGoalState;
        if (theGoal != NULL && theGoal->mKind == kGoalAttackUnit) {
            EEUnit* theTarget = static_cast<EEUGAttackUnit*>(theGoal)->mTarget;
            if (theTarget->mHitPoints < 1)
                theFlag = true;
            else if (theTarget->mComplexUnit != NULL && theTarget->mComplexUnit->mContainer != NULL)
                theFlag = true;
            else
                theFlag = false;
        }
        break;
    }
    case kTriggerProjectileHitWater:
        theFlag = this->CheckWaterImpact(inUnit);
        break;
    case kTriggerNewTargetSelected:
        theFlag = true;
        break;
    }
    if (theFlag)
        theResult = 1;
    return theResult;
}

// FUNCTION: EXE 0x619b4a
// Steps the projectile's physics, effects and sound, counts down rotting, fades it below z 0 in space, adds flight time
void EEUCProjectile::Update(EEComplexUnit* inUnit)
{
    if (this->mPhysicsModel != NULL && inUnit->mTileX != -10000)
        this->mPhysicsModel->Step(inUnit);
    inUnit->UpdateOrbitals();
    this->UpdateEffects(inUnit);
    this->RefreshSound(inUnit);
    if ((inUnit->mCommand ? inUnit->mCommand->mType : 0) == kActionUnitRotting) {
        long theTime = inUnit->mRottingAwayTime - gPhysics->mTickTimeMs;
        if (theTime < 0)
            theTime = 0;
        inUnit->SetRottingAwayTime(theTime);
    } else if ((inUnit->mCommand ? inUnit->mCommand->mType : 0) == kActionFadingOutInSpace) {
        GE3DPoint thePosition(0.0f, 0.0f, 0.0f);
        inUnit->GetPosition(thePosition);
        if (thePosition.GetZ() < 0.0f)
            inUnit->SetOpacityChain(1.0f - thePosition.GetZ() * -0.16666667f);
    }
    unsigned long theElapsed = gPhysics->mTickTimeMs;
    if (theElapsed == 0)
        theElapsed = 1;
    inUnit->SetFlightTime(inUnit->mFlightTime + theElapsed);
}
