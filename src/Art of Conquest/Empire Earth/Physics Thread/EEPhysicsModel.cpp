// Art of Conquest's functions of Empire Earth/Physics Thread/EEPhysicsModel.cpp (tools/game_switch.py): the physics
// model's functions that know of the spaceship model, swimming units and the roll
#include <windows.h>
#include <vector>
#include <math.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/U2DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFileSpec.h"

#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEPhysics.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGraphicObject.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEUGGather.h"
#include "ee/EEUGBuildRepair.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEPMSpaceship.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUnitBehavior.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA EEToHitTable gToHitTable;           // 0x5318e8 (Empire Earth.cpp; as EECPAttackSubGroupUnit.cpp declares it)

extern EEPhysicsModel* gPhysicsModels[12];     // 0x531d58: one `new` of each EEPM* class (EEUnitClass +0x110 points at one)
extern float gPhysicsModelsF;       // 0x4c2368: world table entry 79's float, set with the singletons (provisional name)
static const float kPMTurnEpsilon = 0.001f;   // 0x442384 (unit-local const; provisional name)
extern EE_DATA unsigned long gCollisionPeriod;      // 0x4c237c (EEPhysics.cpp's collision period; provisional name)
static const float kPMEdgeOffset = 0.001f;    // 0x44237c (unit-local const: Virtual58 reloads it per use; provisional name)
static const float kPMMinimumStep = 0.005f;   // 0x44238c (unit-local const; provisional name)
static const float kPMStopDistance = 0.02f;   // 0x442380 (unit-local const; provisional name)
static const float kPMMoveDistance = 0.03f;   // 0x442388 (unit-local const; provisional name)
static const float kPMMinimumSpeed = 1.0f;   // 0x442390 (a unit-local const: Virtual3C reloads it per use; provisional name)

// FUNCTION: EXE 0x5543b7
// Creates the twelve physics model singletons (land to spaceship) and reads world table entry 79's float
void EEInitPhysicsModels()
{
    gPhysicsModels[0] = new EEPMLand;
    gPhysicsModels[1] = new EEPMAirplane;
    gPhysicsModels[2] = new EEPMHelicopter;
    gPhysicsModels[3] = new EEPMHovercraft;
    gPhysicsModels[4] = new EEPMNaval;
    gPhysicsModels[5] = new EEPMSubmergedNaval;
    gPhysicsModels[6] = new EEPMProjectile;
    gPhysicsModels[7] = new EEPMMissile;
    gPhysicsModels[8] = new EEPMBuilding;
    gPhysicsModels[9] = new EEPMSeaAnimal;
    gPhysicsModels[10] = new EEPMAirAnimal;
    gPhysicsModels[11] = new EEPMSpaceship;
    gPhysicsModelsF = gWorldTable.GetFloatValue(79);
}

// FUNCTION: EXE 0x554738
// Accelerates or brakes the unit's yaw rate toward a target heading; returns the angle left, the new rate and
// heading (inFlag: aim the class's facing offset, or either side for a broadside ship)
// port: theAbsOther, theAbsDelta are doubles: the original keeps them on the x87 stack, unrounded
void EEPhysicsModel::TurnTowardAngle(EEComplexUnit* inUnit, float inCurrent, float inTarget, float* outA, float* outB, float* outC, bool inFlag)
{
    float theStep = gPhysics->mTickSeconds;
    EEUnitClass* theClass = inUnit->mUnitClass;
    float theAccel = inUnit->GetAngularAcceleration();
    float theMax = inUnit->GetMaxAngularVelocity();
    float theRate = inUnit->mAngularVelocity.mYaw;
    // port: the original wraps these angles on the x87 stack. A difference is compared and wrapped unrounded and
    // rounds when it is stored (theTurn, theOther); the facing sum is compared unrounded once and is its stored float
    // from then on (theSum, theStored), its wrapped value staying on the stack (theFacing)
    float theDelta;
    if (!inFlag) {
        double theTurn = inTarget - inCurrent;
        if (theTurn < -3.1415927f)
            theTurn = theTurn + 6.2831855f;
        else if (theTurn > 3.1415927f)
            theTurn = theTurn - 6.2831855f;
        theDelta = theTurn;
    } else {
        double theSum = inCurrent + theClass->GetFacingOffset();
        float theStored = theSum;
        double theFacing = theStored;
        if (theSum > 3.1415927f)
            theFacing = theStored - 6.2831855f;
        else if (theStored < -3.1415927f)
            theFacing = theStored + 6.2831855f;
        double theTurn = inTarget - theFacing;
        if (theTurn < -3.1415927f)
            theTurn = theTurn + 6.2831855f;
        else if (theTurn > 3.1415927f)
            theTurn = theTurn - 6.2831855f;
        theDelta = theTurn;
        if (theClass->mFiresBroadside) {
            theFacing = theFacing + 3.1415927f;
            if (theFacing > 3.1415927f)
                theFacing = theFacing - 6.2831855f;
            else if (theFacing < -3.1415927f)
                theFacing = theFacing + 6.2831855f;
            double theOther = inTarget - theFacing;
            inTarget = theOther;
            if (theOther < -3.1415927f)
                inTarget = inTarget + 6.2831855f;
            else if (inTarget > 3.1415927f)
                inTarget = inTarget - 6.2831855f;
            double theAbsOther = UMAbs(inTarget);
            double theAbsDelta = UMAbs(theDelta);
            if (theAbsOther < theAbsDelta)
                theDelta = inTarget;
        }
    }
    double theNew;   // port: on the x87 stack in the original, unrounded until it is stored to *outB
    switch (this->YawMode(inUnit, theRate, theDelta)) {
    case 2:
        theNew = theRate;
        break;
    case 3:
        theNew = theAccel * theStep;
        if (theDelta < 0.0f) {
            theNew = theRate - theNew;
            if (theNew < -theMax)
                theNew = -theMax;
        } else {
            theNew = theNew + theRate;
            if (theMax < theNew)
                theNew = theMax;
        }
        break;
    case 4: {
        // port: the product is stored as a float (theChange) and added to or taken from the rate from the stack,
        // unrounded
        double theProduct = theAccel * theStep;
        float theChange = theProduct;
        if (theRate < 0.0f) {
            theNew = theProduct + theRate;
            if (theDelta < 0.0f && theNew > -theChange)
                theNew = -theChange;
            else if (theDelta == 0.0f && theNew > -kPMEdgeOffset)
                theNew = 0.0f;
        } else {
            theNew = theRate - theProduct;
            if (theDelta > 0.0f && theNew < theChange)
                theNew = theChange;
            else if (theDelta == 0.0f && theNew < kPMEdgeOffset)
                theNew = 0.0f;
        }
        break;
    }
    default:
        theNew = 0.0f;
        break;
    }
    float theMove = theNew * theStep;
    if ((theDelta < 0.0f && theMove < theDelta) || (theDelta > 0.0f && theDelta < theMove))
        theMove = theDelta;
    *outA = theDelta;
    *outB = theNew;
    *outC = theMove + inCurrent;
}

// FUNCTION: EXE 0x554f56
// Returns the yaw rate's mode: 4 brake (turning away, or too close to stop otherwise), 2 hold (on target
// and still), else 3 accelerate
// port: theStep, theStep1, theStep2 are doubles: the original keeps them on the x87 stack, unrounded
long EEPhysicsModel::YawMode(EEComplexUnit* inUnit, float inRate, float inAngle)
{
    if ((!(inRate >= 0.0f) && !(inAngle <= 0.0f)) || (!(inRate <= 0.0f) && !(inAngle >= 0.0f)))
        return 4;
    if (inAngle == 0.0f) {
        if (inRate == 0.0f)
            return 2;
    } else {
        if (inAngle < 0.0f)
            inAngle = -inAngle;
        inRate = UMAbs(inRate);
        double theStep = gPhysics->GetTickSeconds();
        float theSpeed = inUnit->GetAngularAcceleration() * theStep + inRate;
        inAngle = inAngle - gPhysics->GetTickSeconds() * theSpeed;
        if (inAngle >= 0.0f) {
            float theTime = gPhysics->mTicksPerGameSecond;
            float theTicks = inUnit->GetInverseAngularAcceleration() * theTime * theSpeed;
            long theCount = UMFloatToLong(theTicks);
            if ((float) theCount < theTicks)
                theCount = theCount + 1;
            double theStep1 = gPhysics->GetTickSeconds();
            double theStep2 = gPhysics->GetTickSeconds();
            // port: the first product rounds to float: the original stores it across the call that follows; the
            // second is multiplied in the order the original does (0x555097: the acceleration times the count, times
            // the squared step)
            if ((float) ((float) (theCount - 1) * theStep1 * theSpeed) - inUnit->GetAngularAcceleration() * (float) ((theCount * (theCount - 1)) / 2 + 1) * (theStep2 * theStep2) < inAngle)
                return 3;
        }
    }
    return 4;
}

// FUNCTION: EXE 0x556213
// Applies the collision push to the unit (times the collision period, capped at its speed) onto a tile it
// can stand on, puts it on the ground, and starts or stops an idle unit's shuffle animation
// NEAR: x87 scheduling of the sign/abs/limit block (as Helicopter V0C), the frame layout and the flag threading
// port: theSpeed, theTicks are doubles: the original keeps them on the x87 stack, unrounded
void EEPhysicsModel::Move(EEComplexUnit* inUnit)
{
    EETileCoordinate theTile(0, 0);
    float theLimit = kPMMinimumStep / gPhysics->GetTickSeconds();
    bool theStopped = false;
    double theSpeed = max(inUnit->GetMaxVelocity(), theLimit);
    double theTicks = (float) gCollisionPeriod;
    float theDX = inUnit->mPushVelocityX;
    theDX *= theTicks;
    // port: theDY is a double down to the step: the original keeps it on the x87 stack while it tests, negates and
    // scales it, and uses its stored float (theStepY) from the step on
    double theDY = inUnit->mPushVelocityY;
    theDY *= theTicks;
    float theSignX;
    if (theDX > 0.0f)
        theSignX = 1.0f;
    else
        theSignX = -1.0f;
    float theSignY;
    if (theDY > 0.0f)
        theSignY = 1.0f;
    else
        theSignY = -1.0f;
    if (theDX < 0.0f)
        theDX = -theDX;
    if (theDY < 0.0f)
        theDY = -theDY;
    if (theDY + theDX < kPMStopDistance) {
        theDY = 0.0f;
        theDX = 0.0f;
    }
    if (theDX != 0.0f || theDY != 0.0f) {
        if (theDX > theSpeed || theDY > theSpeed) {
            if (theDX > theDY) {
                theDY = theSpeed / theDX * theDY;
                theDX = theSpeed;
            } else {
                theDX = theSpeed / theDY * theDX;
                theDY = theSpeed;
            }
        }
        // port: each step is added to the location on the x87 stack, unrounded, and the sum is stored
        float theStepY = theDY;
        float theX = gPhysics->GetTickSeconds() * theSignX * theDX + inUnit->mPhysicalModel.GetLocation().GetX();
        float theY = gPhysics->GetTickSeconds() * theSignY * theStepY + inUnit->mPhysicalModel.GetLocation().GetY();
        long theTileY = UMFloor(theY);
        long theTileX = UMFloor(theX);
        theTile.mX = theTileX;
        theTile.mY = theTileY;
        bool theFree = EECanStandOn(theTile, inUnit);
        if (theFree) {
            long theOffsetX = inUnit->mTileX - theTile.mX;
            if (theOffsetX < 0)
                theOffsetX = -theOffsetX;
            if (theOffsetX == 1) {
                long theOffsetY = inUnit->mTileY - theTile.mY;
                if (theOffsetY < 0)
                    theOffsetY = -theOffsetY;
                if (theOffsetY == 1) {
                    EETileCoordinate theSideX;
                    theSideX.mX = theTile.mX;
                    theSideX.mY = inUnit->mTileY;
                    if (!EECanStandOn(theSideX, inUnit)) {
                        EETileCoordinate theSideY;
                        theSideY.mX = inUnit->mTileX;
                        theSideY.mY = theTile.mY;
                        if (!EECanStandOn(theSideY, inUnit))
                            theFree = false;
                    }
                }
            }
        }
        if (theFree) {
            float theTime = inUnit->mCollisionResolutionCount;
            if ((theTile.mX != inUnit->mTileX || theTile.mY != inUnit->mTileY) && theTime == 0.0f
                && inUnit->mF24C != 0.0f)
                theTime = gPhysics->GetTickTime() + inUnit->GetF24C();
            inUnit->SetLocationXY(theX, theY, true);
            inUnit->mCollisionResolutionCount = theTime;
            if (inUnit->mCurrentPhysicsAction == 5 && inUnit->mCollisionRadius >= kPMMinimumSpeed) {
                inUnit->mAngularVelocity = GEOrientation(0.0f, 0.0f, 0.0f);
                EEPhysicsTrace("Collision: Turning Unit %08x angular velocity set to %f\n", inUnit->GetUnitID(), GEOrientation(0.0f, 0.0f, 0.0f));
            }
            if (inUnit->mCurrentPhysicsAction != 5 && inUnit->mCurrentPhysicsAction != 0) {
                if (theStepY + theDX > kPMMoveDistance) {
                    if ((inUnit->mCommand ? inUnit->mCommand->mType : 0) == kActionIdle
                        && (inUnit->mAnimation == 0 || inUnit->mAnimation == 7 || inUnit->mAnimation == 8)) {
                        inUnit->SetAnimation(0xd, -1, 1);
                        if (inUnit->mIsAnimationPaused)
                            inUnit->mIsAnimationPaused = false;
                        unsigned long theFrameTime = inUnit->GetModel()->mFrameTimes[13];
                        if (inUnit->mAnimationTime != theFrameTime)
                            inUnit->mAnimationTime = theFrameTime;
                    } else if (inUnit->mAnimation == 0xd && inUnit->mIsAnimationPaused) {
                        inUnit->mIsAnimationPaused = false;
                    }
                } else {
                    theStopped = true;
                }
            }
            inUnit->mCollisionResolutionCount = gPhysics->GetTickTime() + inUnit->mCollisionResolutionCount;
            if (!inUnit->IsSwimming()) {
                const GETransformation& theTransformation = inUnit->mPhysicalModel.GetLocation();
                GE3DPoint theGround(theTransformation.GetX(), theTransformation.GetY(), theTransformation.GetZ());
                inUnit->PlaceOnGround(theGround);
            }
            inUnit->SetTransformation(inUnit->mPhysicalModel.GetLocation(), true);
        } else {
            theStopped = true;
        }
    } else {
        theStopped = true;
    }
    if (theStopped && (inUnit->mCommand ? inUnit->mCommand->mType : 0) == kActionIdle && inUnit->mAnimation == 0xd)
        inUnit->SetAnimation(7, -1, 1);
    if (inUnit->mPushVelocityX != 0.0f)
        inUnit->mPushVelocityX = 0.0f;
    if (inUnit->mPushVelocityY != 0.0f)
        inUnit->mPushVelocityY = 0.0f;
}

// NEAR: register choice only (ecx vs eax for the class pointer)
// FUNCTION: EXE 0x556681
// Returns whether the unit swims: it has a swim animation, stands on deep water and cruises above the ground
bool EEComplexUnit::IsSwimming()
{
    return this->HasSwimAnimation() && this->mTile && this->mTile->mTerrainType == kTerrainDeepWater
        && this->mUnitClass->GetCruiseAltitude()
            > ::gWorld.mMap->mTerrainMesh.GetMeshZ(this->mPhysicalModel.GetLocation().GetX(), this->mPhysicalModel.GetLocation().GetY());
}

// FUNCTION: EXE 0x5566e5
// Returns whether the unit can move on terrain kind 1 and its model has more than one frame of animation 2
bool EEComplexUnit::HasSwimAnimation()
{
    return this->mUnitClass->CanMoveOnTerrain(this, 1) && this->GetModel()->mFrameCounts[2] > 1;
}
