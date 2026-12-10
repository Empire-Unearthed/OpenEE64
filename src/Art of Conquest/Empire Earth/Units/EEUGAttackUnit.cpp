// Art of Conquest's functions of Empire Earth/Units/EEUGAttackUnit.cpp (tools/game_switch.py): the attack goal's
// convert flag (a crusader converts at hitting range), the undetectable target, the special attack's frame set
#include <windows.h>
#include <stdint.h>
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

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEGraphicObject.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackGround.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEAreaUtilities.h"

// FUNCTION: EXE 0x61d5de
// Writes the location, attacker, target, last target tile and convert flag to the out-of-synch dump, then the
// base goal's
void EEUGAttackUnit::DumpOutOfSynch(FILE* inFile)
{
    fprintf(inFile, "EEUGAttackUnit::DumpOOSInformation - The Actual Destination is (%6.6f, %6.6f, %6.6f)\n",
            this->mLocation.GetX(), this->mLocation.GetY(), this->mLocation.GetZ());
    fprintf(inFile, "EEUGAttackUnit::DumpOOSInformation - The attacking unit #%08lx is a %s\n", this->mAttacker->mUnitID,
            (const char*)this->mAttacker->mUnitClass->mName);
    fprintf(inFile, "EEUGAttackUnit::DumpOOSInformation - The target unit #%08lx is a %s\n",
            this->mTarget ? this->mTarget->mUnitID : -1, this->mTarget ? (const char*)this->mTarget->mUnitClass->mName : "???");
    fprintf(inFile, "EEUGAttackUnit::DumpOOSInformation - The last known target X,Y(%ld, %ld)\n", this->mTargetTileX,
            this->mTargetTileY);
    fprintf(inFile, "EEUGAttackUnit::DumpOOSInformation - Is this a convert goal? %2d\n", this->mIsConvert != 0);
    EEUnitGoal::DumpOutOfSynch(inFile);
}

// FUNCTION: EXE 0x61d8dc
// Retargets gate parts, faces the target (turning animation 0xd), or fires: attack animation, a shot on its
// frame else a randomised reload timer; drops the path and resets the path attempts
void EEUGAttackUnit::Step(EEComplexUnit* inUnit)
{
    unsigned long theCommand = inUnit->mCommand ? inUnit->mCommand->mType : 0;
    switch (theCommand) {
    case kActionChangeTargetForSpecialEnemy:
        this->RetargetGatePart(inUnit);
        break;
    case kActionFaceEnemyUnit:
        inUnit->SetCurrentPhysicsAction(1);
        if (!inUnit->mUnitClass->FacesTarget(inUnit, this->mTarget, false) && inUnit->mAnimation != 0xd)
            inUnit->SetAnimation(0xd, -1, 0);
        inUnit->DropPath();
        break;
    case kActionAttackEnemyUnit: {
            inUnit->SetCurrentPhysicsAction(1);
            long theSet = EEGetAttackFrameSet(inUnit);
            unsigned long theFrame = inUnit->GetModel()->mSound1Frames[theSet];
            inUnit->SetAnimation(theSet, -1, 0);
            if (theFrame == inUnit->mPhysicalModel.GetFrame())
                inUnit->mUnitClass->FireShot(inUnit);
            else
                inUnit->StartReloadTimer(inUnit->mStats->mReloadTime);
            inUnit->SetTargetSearchTimer(0);
            inUnit->DropPath();
            this->SetPathAttempts(0);
        }
        break;
    }
}

// FUNCTION: EXE 0x61d9dd
// Reads the target and attacker ids, last target tile and (from version 0.238) the convert flag; returns the first
// read error
long EEUGAttackUnit::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    unsigned long theUnitID;
    long theResult = EEUnitGoal::Load(inMajorVersion, inMinorVersion, inFile);
    if (theResult == 0) {
        theResult = inFile.Read(theUnitID);
        if (theResult == 0)
            this->mTarget = reinterpret_cast<EEUnit*>(theUnitID);
    }
    // a failed base goal or target id read is reported (the attacker id read used to replace it)
    if (theResult != 0)
        return theResult;
    theResult = inFile.Read(theUnitID);
    if (theResult != 0)
        return theResult;
    this->mAttacker = reinterpret_cast<EEComplexUnit*>(theUnitID);
    theResult = inFile.Read(this->mTargetTileX);
    if (theResult != 0)
        return theResult;
    theResult = inFile.Read(this->mTargetTileY);
    if (theResult != 0)
        return theResult;
    if (inMajorVersion <= 0 && inMinorVersion < 0xee)
        this->mIsConvert = false;
    else
        theResult = inFile.Read(this->mIsConvert);
    return theResult;
}

// FUNCTION: EXE 0x61db0d
// Writes the target id (-1 when dead or none), attacker id, last target tile and convert flag; returns the
// first write error
long EEUGAttackUnit::Save(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& outFile)
{
    long theResult = EEUnitGoal::Save(inMajorVersion, inMinorVersion, outFile);
    if (theResult != 0)
        return theResult;
    theResult = outFile.Write(this->mTarget != NULL && this->mTarget->mHitPoints > 0 ? this->mTarget->GetUnitID() : -1);
    if (theResult != 0)
        return theResult;
    theResult = outFile.Write(this->mAttacker ? this->mAttacker->GetUnitID() : -1);
    if (theResult != 0)
        return theResult;
    theResult = outFile.Write(this->mTargetTileX);
    if (theResult != 0)
        return theResult;
    theResult = outFile.Write(this->mTargetTileY);
    if (theResult == 0)
        theResult = outFile.Write(this->mIsConvert);
    return theResult;
}

// FUNCTION: EXE 0x61dbaa
// Switches the target, moving the reference and remembering its tile (-10000 when none)
void EEUGAttackUnit::SetTarget(EEUnit* inTarget)
{
    if (this->mTarget != NULL)
        this->mTarget->Dereference();
    this->mTarget = inTarget;
    if (inTarget != NULL) {
        ESVERIFY_AT(::EEUUGetIsUnitClassTargetable(this->mAttacker, inTarget->GetClass()) == true, 729);
        ESVERIFY_AT(inTarget->GetClass()->GetWeapon() >= 0 && inTarget->GetClass()->GetWeapon() < keeucwTotal, 730);
        this->mTarget->Reference();
        this->mTargetTileX = inTarget->mTileX;
        this->mTargetTileY = inTarget->mTileY;
    } else {
        this->mTargetTileX = -10000;
        this->mTargetTileY = -10000;
    }
}

// FUNCTION: EXE 0x61dc35
// Answers the attack-unit triggers (target destroyed, hidden, out of sight or range, moving, reachable, cease
// fire ...); a living destroyed-test falls through to the hidden test; others go to the common goal
bool EEUGAttackUnit::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    bool theResult = false;
    EEUnit* theArg3 = NULL;
    long theArg4;
    long theArg5;
    switch (inEvent) {
    case kTriggerEnemyUnitDestroyed:
        if (this->mTarget->mHitPoints <= 0 || this->mTarget->mTileX == -10000) {
            theResult = true;
            break;
        }
    case kTriggerEnemyUnitUndetectable:
        if (this->mTarget != NULL && this->mTarget->mComplexUnit->mIsCloakable && this->mTarget->mComplexUnit->GetIsCloaked()
            && this->mTarget->mPlayer != inUnit->mPlayer && inUnit->mPlayer->mEnemies[this->mTarget->mPlayer->mPlayerID] != 0
            && this->mTarget->mUnitClass->mCloakRadius == 0)
            theResult = true;
        else
            theResult = false;
        break;
    case kTriggerUnitNotOnMap:
        theResult = this->mTarget->mTileX == -10000;
        break;
    case kTriggerUnitInWeaponRange:
        if (this->mIsConvert && inUnit->mUnitClass->IsCrusader())
            theResult = EEIsInRangeToHit(inUnit, this->mTarget);
        else
            theResult = inUnit->IsInReach(this->mTarget);
        break;
    case kTriggerEnemyUnitNoLongerVisible:
        if ((inUnit->mPlayer->IsHuman() || inUnit->mStats->GetRange() > inUnit->GetLineOfSight())
            && !EEIsSeenBy(this->mTarget, inUnit->mPlayer, false))
            theResult = true;
        else
            theResult = false;
        break;
    case kTriggerEnemyUnitInsideFiringArch:
        theResult = inUnit->GetUnitClass()->FacesTarget(inUnit, this->mTarget, true);
        break;
    case kTriggerEnemyUnitLeftLOS: {
            float theRange = inUnit->mStats->mRange;
            float theMinimum = inUnit->GetLineOfSight();
            if (theRange > theMinimum)
                theResult = !EEIsSeenBy(this->mTarget, inUnit->GetPlayer(), false);
            else if (inUnit->DistanceSquaredToUnit(this->mTarget) > theMinimum * theMinimum)
                theResult = true;
            else
                theResult = false;
        }
        break;
    case kTriggerEnemyUnitMoving: {
            EEComplexUnit* theComplexUnit = this->mTarget->mComplexUnit;
            if (theComplexUnit != NULL && theComplexUnit->mVelocity > 0.0f
                && !inUnit->GetUnitClass()->FacesTarget(inUnit, theComplexUnit, true))
                theResult = true;
            else
                theResult = false;
        }
        break;
    case kTriggerFacingEnemyUnit:
        theResult = inUnit->GetUnitClass()->FacesTarget(inUnit, this->mTarget, false);
        break;
    case kTriggerReadyToFireAgain:
        theResult = inUnit->mReloadTimer >= inUnit->mStats->mReloadTime;
        break;
    case kTriggerUnitOnTileBorderingTarget:
        theResult = inUnit->IsOnTileBorderingTarget(this->mTarget);
        break;
    case kTriggerAttackerIsRangedUnit:
        if (inUnit->mStats->mRange > 1.0f)
            theResult = true;
        else
            theResult = false;
        break;
    case kTriggerTargetIsNotDefensiveBuilding:
        if (this->mTarget != NULL && this->mTarget->mUnitClass->IsLandBuilding() && this->mTarget->mStats->mAttack == 0.0f)
            theResult = true;
        else
            theResult = false;
        break;
    case kTriggerBlockedByWall:
        if (!inUnit->mStats->mCanFireOverWalls)
            theResult = EEIsLineToUnitBlocked(inUnit, this->mTarget, &theArg3, &theArg4, &theArg5);
        break;
    case kTriggerEnemyIsBuilding:
        theResult = this->mTarget->mUnitClass->mFamily == kUnitFamilyBuilding;
        break;
    case kTriggerCeaseFire:
        if (this->mTarget->mPlayer != inUnit->mPlayer && inUnit->mPlayer->mEnemies[this->mTarget->mPlayer->mPlayerID] != 0)
            theResult = false;
        else if (inUnit->mHerd == NULL)
            theResult = true;
        else
            theResult = false;
        break;
    case kTriggerEnemyUnitMoved:
        if (this->mTarget->mTileX != this->mTargetTileX || this->mTarget->mTileY != this->mTargetTileY)
            theResult = true;
        else
            theResult = false;
        break;
    case kTriggerTargetIsSpecialEnemy:
        theResult = this->IsGateClosed(inUnit);
        break;
    case kTriggerEnemyUnitHasNotMovedOneTile:
        if (this->mTarget->mTileX == this->mTargetTileX && this->mTarget->mTileY == this->mTargetTileY)
            theResult = true;
        else
            theResult = false;
        break;
    case kTriggerEnemyUnitReachable:
        theResult = this->IsStillReachable(inUnit);
        break;
    case kTriggerEnemyUnitInLOS:
        theResult = EEIsEnemyWithinRange(inUnit);
        break;
    default:
        theResult = EEUnitGoal::EvaluateCondition(inUnit, inEvent);
        break;
    }
    return theResult;
}
