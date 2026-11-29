// C:\EEX\Empire Earth\Units\EEUCMissile.cpp (file name inferred: no __FILE__; the class name). The missile's unit
// class: 0x217337..0x217c6d (after EEUCMiningBuilding.cpp; EEUCNaval.cpp follows). Unit flags: the exe's module set.
// Its ctor is inline (vtable 0x448cf8); +0x74/+0x78/+0xac are also EEUCTorpedo's (ICF).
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
#include "ee/EEModOverride.h"   // DEVIATION (AoC as a mod): the mark EE_OVERRIDABLE

// Actual original pooled words 0x447230/0x447234; values verified independently of code references.
static const float kMissileHeightOffset = 0.3f;
static const float kMissileProximitySquared = 2.25f;

// The original first argument reads only the base tile. Its sole ComplexUnit caller does not uniquely
// recover narrower pointer specificity; this declaration records the minimum proven contract.
bool EEIsOnTargetTiles(EEUnit* inUnit, EEUnit* inTarget);

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCMissile.cpp
// FUNCTION: EE 0x605c01
// Returns whether the missile hit the ground after its flight time (0.3 higher over its target): sets it down there
// and returns true for an attack-ground goal (never for a missile base's missiles)
// DEVIATION (AoC as a mod): opened for override: an expansion lands its missiles its own way (Art of Conquest: the
// missile base's missiles, shell holes)
EE_OVERRIDABLE(simulation)
bool EEUCMissile::CheckGroundImpact(EEComplexUnit* inUnit)
{
    long theX;
    long theY;
    EEUnitGoal* theGoal = inUnit->mGoalState;
    bool theResult = false;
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
    // a missile may get here without a goal: there is no goal kind to test (it used to be read through NULL)
    if (theGoal == NULL)
        return false;
    if (inUnit->mGoalState->mKind == kGoalAttackUnit && !EEIsOnTargetTiles(inUnit, static_cast<EEUGAttackUnit*>(inUnit->GetGoal())->mTarget))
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
    }
    return theResult;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x6174fb
// Returns whether a unit stands on one of the target's tiles (every part of a multi-part target, its whole footprint)
bool EEIsOnTargetTiles(EEUnit* inUnit, EEUnit* inTarget)
{
    EEComplexUnit* theUnit = inTarget->mComplexUnit;
    RTSTile* theTile = inUnit->mTile;
    bool theResult = false;
    if (theUnit != NULL) {
        while (theUnit->mPreviousPart != NULL)
            theUnit = theUnit->mPreviousPart;
        while (theUnit != NULL && !theResult) {
            long theSize = theUnit->mUnitClass->mTileSize;
            if (theSize == 1)
                theResult = theTile == theUnit->mTile;
            else {
                unsigned long theX = theUnit->mTileX;
                unsigned long theEndX = theX + theSize;
                while (theX < theEndX && !theResult) {
                    unsigned long theY = theUnit->mTileY;
                    unsigned long theEndY = theY + theSize;
                    while (true) {
                        if (!(theY < theEndY && !theResult))
                            break;
                        theResult = theTile == ::gWorld.mMap->GetTile(theX, theY);
                        ++theY;
                    }
                    ++theX;
                }
            }
            theUnit = theUnit->mNextPart;
        }
    } else
        theResult = theTile == inTarget->mTile;
    return theResult;
}

// FUNCTION: EXE 0x6175cb
// Returns whether the missile hit water (z 0 or below on terrain it cannot cross); if so, it attacks the ground there
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x605e0c)
bool EEUCMissile::CheckWaterImpact(EEComplexUnit* inUnit)
{
    GE3DPoint thePosition(inUnit->mPhysicalModel.GetLocation());
    GE3DPoint theTarget;
    bool theResult = false;
    long theTerrain = inUnit->mTile->mTerrainType;
    // DEVIATION (AoC as a mod): the unit's own terrain (EEUnitClass::CanMoveOnTerrain)
    if (thePosition.GetZ() <= 0.0f && !this->CanMoveOnTerrain(inUnit, theTerrain)) {
        theTarget.SetY(thePosition.GetY());
        theTarget.SetZ(0.0f);
        theTarget.SetX(thePosition.GetX());
        inUnit->SetGoal(new EEUGAttackGround(theTarget, false), 0, 0);
        theResult = true;
    }
    return theResult;
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCMissile.cpp
// FUNCTION: EE 0x605e9b
// Handles the missile's new action: when dying plays the splash or death effect and sound, fires its shot and, with
// an attack-unit goal, is dead; on retarget follows the target's container
// DEVIATION (AoC as a mod): opened for override: an expansion's missiles hit on their own action, strike ground and
// switch to attacking ground, rules no data carries
EE_OVERRIDABLE(simulation)
void EEUCMissile::ActionChanged(EEComplexUnit* inUnit)
{
    float theVolume;
    float thePan;
    float thePitch;
    GE3DPoint thePosition(0.0f, 0.0f, 0.0f);
    GE3DPoint theGround(0.0f, 0.0f, 0.0f);
    EEUnitGoal* theGoal = inUnit->mGoalState;
    switch (inUnit->mCommand ? inUnit->mCommand->mType : 0) {
    case kActionDying: {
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
        this->FireShot(inUnit);
        if (inUnit->mGoalState->mKind == kGoalAttackUnit) {
            inUnit->StartAction(kActionDead);
            this->ActionChanged(inUnit);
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
#endif   // EE_AOC

// FUNCTION: EXE 0x617916
// Sets up a new missile: records its start point and stops it; all but the ICBM start the flight animation and advance
void EEUCMissile::UnitCreated(EEComplexUnit* inUnit)
{
    EEUnitClass::UnitCreated(inUnit);
    const GETransformation& theLocation = inUnit->mPhysicalModel.GetLocation();
    inUnit->mInitialContactLocation = GE3DPoint(theLocation.GetX(), theLocation.GetY(), theLocation.GetZ());
    inUnit->SetVelocity(0.0f);
    if (inUnit->mUnitClass->HasRole(kUnitRolePlayerMissile))   // DEVIATION (AoC as a mod): the role player_missile (Art of Conquest named its unit type)
        return;
    inUnit->SetAnimation(0xd, -1, 0);
    inUnit->StartAction(kActionAdvance);
    this->ActionChanged(inUnit);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCMissile.cpp
// FUNCTION: EE 0x606109
// Launches the missile: tilts it to its launcher's launch pitch and starts the launch delay; true
// DEVIATION (AoC as a mod): opened for override: an expansion launches a missile by its own rule (Art of Conquest: a
// lifetime of 300 s)
EE_OVERRIDABLE(simulation)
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
    inUnit->SetVelocity(0.0f);
    return true;
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCMissile.cpp
// FUNCTION: EE 0x60619b
// Answers the missile triggers: hit unit (attacks it), ground and water impact,
// rotted or dying done (always with an attack-unit goal), target dead or in a container, new target
// DEVIATION (AoC as a mod): opened for override: an expansion answers a missile's triggers by its own rule (Art of
// Conquest: a missile whose lifetime ran out has hit)
EE_OVERRIDABLE(simulation)
long EEUCMissile::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    long theResult = 0;
    bool theFlag = false;
    switch (inEvent) {
    case kTriggerProjectileHitUnit: {
        EEUnit* theTarget = this->FindImpactUnit(inUnit);
        if (theTarget != NULL) {
            inUnit->SetGoal(new EEUGAttackUnit(inUnit, theTarget, false), 0, 0);
            theFlag = true;
        }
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
    }
    if (theFlag)
        theResult = 1;
    return theResult;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x617b77
// Updates the trail of a living, moving missile when the effect detail allows it
void EEUCMissile::UpdateEffects(EEComplexUnit* inUnit)
{
    if (inUnit->mHitPoints > 0 && this->mTrailEffect != NULL && inUnit->mVelocity != 0.0f && this->mTrailEffect->mDetailLevel <= gEffectDetail)
        this->UpdateTrail(inUnit);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCMissile.cpp
// FUNCTION: EE 0x606302
// Steps the missile's physics, effects and sound, and counts down its rotting time and launch delay
// DEVIATION (AoC as a mod): opened for override: an expansion updates a missile by its own rule (Art of Conquest: its
// lifetime counts down)
EE_OVERRIDABLE(simulation)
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
    if (inUnit->mFlightTime != 0) {
        long theElapsed = gPhysics->mTickTimeMs;
        if (theElapsed == 0)
            theElapsed = 1;
        long theTime = inUnit->mFlightTime - theElapsed;
        if (theTime < 0)
            theTime = 0;
        inUnit->SetFlightTime(theTime);
    }
}
#endif   // EE_AOC

// ICF-FOLDED: EXE 0x556dd8
// (no address of its own: folded into the shared `ret` body the vtable slot points at)
void EEUCMissile::AddToRegion(class EEUnit *)
{
}

// ICF-FOLDED: EXE 0x556dd8
// (no address of its own: folded into the shared `ret` body the vtable slot points at)
void EEUCMissile::RemoveFromRegion(class EEUnit *)
{
}
