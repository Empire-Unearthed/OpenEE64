// Art of Conquest's functions of Empire Earth/Units/EEUGGather.cpp (tools/game_switch.py): the nano age's mining beam,
// the gatherer's line of sight with its bonuses, the disabled storage
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGGather.h"
#include "ee/EEUGHealUnit.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUCBasicCitizen.h"
#include "ee/EEUGBuildRepair.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEGameVariant.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEPhysics.h"
#include "ee/EEUCNavalCitizen.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPResourceManager.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIPathSector.h"
#include "lle/U2DSparseArray.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIPathSubSector.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAttackSubGroup.h"
#include "lle/U2DPolygon.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIForest.h"

// the path distance EEGetPathLengthTo reports for no path (0x447598, loaded through memory; EvaluateCondition)
// (provisional name)
static const float kNoPathDistance = 10000.0f;
// the squared distance from the resource's centre within which a gatherer stops waiting (0x4475a0; provisional name)
static const float kWaitRangeSquared = 36.0f;

// The order FindGatherSpot sorts the tiles around the resource in: the farther from the gatherer first (0x18 bytes: the
// gatherer's position, the resource's tile, its path sector's id, the gatherer; the ctor 0x222a5f and the implicit
// copy ctor 0x222ab5 are inline COMDATs after FindGatherSpot) (provisional name)
struct EEGatherTileFarther {
    EEGatherTileFarther(EEComplexUnit* inUnit, const EETileCoordinate& inTile) : mTile(inTile), mUnit(inUnit)
    {
        EEAIPathSector* theSector = gContinentManager.GetPathSector(inTile);
        this->mSector = theSector ? theSector->mID : (unsigned short)0;
        this->mPosition.SetX(inUnit->mPhysicalModel.GetLocation().GetX());
        this->mPosition.SetY(inUnit->mPhysicalModel.GetLocation().GetY());
    }
    bool operator()(const U2DPoint<long>& inFirst, const U2DPoint<long>& inSecond) const;

    U2DPoint<float> mPosition;              // +0x00
    EETileCoordinate mTile;                 // +0x08
    unsigned short mSector;                 // +0x10
    EEComplexUnit* mUnit;                   // +0x14
};

// EEAIContinentManager's inline forest id (ee/EEAIContinentManager.h declares it; EEAIForest is complete here). Its
// out-of-line COMDAT is 0x625272 (GatherNextTree's first call; the second is expanded)
inline unsigned short EEAIContinentManager::GetForestIDAt(const EETileLocation& inTile)
{
    EEAIForest* theForest = this->GetForestAt(inTile);
    return theForest != NULL ? theForest->mID : 0;
}

// FUNCTION: EXE 0x622612
// Picks the storage building to deliver to (a new one on find-new-storage); an AI player that orders a settlement
// for the gatherer instead stops there
// NEAR: the original keeps theFree in inUnit's argument slot and this in the frame (ebp frame)
void EEUGGather::FindStorage(EEComplexUnit* inUnit)
{
    unsigned long theCommand = inUnit->mCommand ? inUnit->mCommand->mType : 0;
    inUnit->ReleaseFireEffect();
    if ((theCommand == kActionFindStorage || theCommand == kActionFindNewStorage) && !inUnit->mPlayer->IsHuman()) {
        bool theFree = !inUnit->mPlayer->mComputerPlayer->mCivilizationManager->mResourceManager->BuildSettlementFor(inUnit);
        if (!theFree)
            return;
    }
    EEUCBasicCitizen* theClass = dynamic_cast<EEUCBasicCitizen*>(inUnit->GetUnitClass());
    EEUnit* theStorage = theClass->FindStorage(inUnit, (inUnit->mCommand ? inUnit->mCommand->mType : 0) == kActionFindNewStorage);
    this->SetStorage(NULL);
    if (theStorage != NULL)
        this->SetStorage(theStorage);
}

// FUNCTION: EXE 0x622ae2
// Starts gathering: the animation for the resource (hunt, farm, chop, mine; a mining beam from the nano age), faces
// it, sets the work timer from the gather time (variant-scaled except stone) and stops the gatherer
// NEAR: register choice (this in ebx), the original loads gEffectManager before EEGraphicEffect::Get
void EEUGGather::BeginGathering(EEComplexUnit* inUnit)
{
    if (this->mResource == NULL)
        return;
    if (inUnit->mUnitClass->mCategory == kUnitCategoryNavalCitizen)
        inUnit->SetAnimation(0xb, -1, 0);
    else {
        long theCategory = this->mResource->mUnitClass->mCategory;
        if (theCategory == kUnitCategoryLandCitizen || theCategory == kUnitCategoryLand)
            inUnit->SetAnimation(this->mResource->mHitPoints > 0 ? 0xb : 0xa, -1, 0);
        else
            switch (this->mResource->mResourceType) {
            case kResourceFood:
                inUnit->SetAnimation(this->mResource->mUnitClass->mUnitType == kUnitTypeFarm ? 6 : 0xa, -1, 0);
                break;
            case kResourceWood:
                inUnit->SetAnimation(3, -1, 0);
                if (inUnit->mPlayer->mTechnologies->mCurrentEpoch >= EEEpochFrom(kTechEpochNano))
                    inUnit->ReleaseFireEffect();
                break;
            case kResourceStone:
            case kResourceGold:
            case kResourceIron:
                inUnit->SetAnimation(9, -1, 0);
                if (inUnit->mPlayer->mTechnologies->mCurrentEpoch >= EEEpochFrom(kTechEpochNano)) {
                    inUnit->ReleaseFireEffect();
                    if (this->mResource != NULL) {
                        GE3DPoint thePosition;
                        this->mResource->GetPosition(thePosition);
                        EEEffectHandle theHandle;
                        ::gWorld.GetEffectManager()->CreateEffect(inUnit, thePosition, EEGraphicEffect::Get(kGraphicEffectSpaceCitizenMiningBeam), &theHandle, 0);
                        inUnit->mFireEffect = theHandle;
                    }
                }
                break;
            }
    }
    inUnit->SetResourceType(this->mResource->mResourceType);
    if (inUnit->mUnitClass->mCategory != kUnitCategoryNavalCitizen)
        inUnit->FaceTarget(this->mResource);
    long theRate = inUnit->mStats->mGatherTimes[EEGetResourceIndex(this->mResource)];
    if (this->mResource->mResourceType != kResourceStone)
        inUnit->SetWorkTimer(UMFloatToLong(
            EEGameVariant::GetGameVariant(::gWorld.mGameOptions.mVariant)->mWorkTimeFactor * theRate));
    else
        inUnit->SetWorkTimer(theRate);
    inUnit->DropPath();
    inUnit->mActiveGoal->SetPathAttempts(0);
    inUnit->SetCurrentPhysicsAction(6);
    inUnit->SetVelocity(0.0f);
    inUnit->mAngularVelocity.mYaw = 0.0f;
    inUnit->mAngularVelocity.mPitch = 0.0f;
    inUnit->mAngularVelocity.mRoll = 0.0f;
}

// FUNCTION: EXE 0x623d21
// Answers the gather triggers (wall in the way, load full or empty, resource or storage found, in range or gone,
// accessible, room to gather, farmer, waiting area reached, no path ...); others go to the common goal
// NEAR: the original switch compares unsigned (inEvent is unsigned there; the slot takes a long); frame, registers
bool EEUGGather::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    bool theResult = false;
    EETileCoordinate theTile;
    theTile.mX = 0;
    theTile.mY = 0;
    long theArg4;
    long theArg5;
    EEUnit* theBlocker;
    switch (inEvent) {
    case kTriggerBlockedByWall:
        if (this->mGathering && this->mResource != NULL)
            theResult = EEIsLineToUnitBlocked(inUnit, this->mResource, &theBlocker, &theArg4, &theArg5);
        else if (!this->mGathering && this->mStorage != NULL)
            theResult = EEIsLineToUnitBlocked(inUnit, this->mStorage, &theBlocker, &theArg4, &theArg5);
        break;
    case kTriggerResourceCapacityFilled:
        theResult = inUnit->mResourceAmount >= inUnit->mStats->mCarryAmount;
        break;
    case kTriggerResourceCapacityEmpty:
        theResult = inUnit->mResourceAmount == 0;
        break;
    case kTriggerNewResourceFound:
        theResult = this->mResource != NULL;
        break;
    case kTriggerResourceDepleted:
        if (this->mResource == NULL || !this->mResource->mIsValid || this->mResource->mResourceAmount == 0)
            theResult = true;
        break;
    case kTriggerResourceInRange:
        if (this->mResource != NULL && this->mResource->mIsValid && this->IsAtResource(inUnit))
            theResult = true;
        break;
    case kTriggerStorageInRange:
        if (this->mStorage != NULL && this->mStorage->mIsValid && this->IsAtStorage(inUnit))
            theResult = true;
        break;
    case kTriggerStorageFound:
        theResult = this->mStorage != NULL;
        break;
    case kTriggerStorageDestroyed:
        if (this->mStorage == NULL || !this->mStorage->mIsValid || this->mStorage->mHitPoints == 0 || static_cast<EEComplexUnit*>(this->mStorage)->mIsDisabled)
            theResult = true;
        break;
    case kTriggerResourceAccessible: {
        EEUCBasicCitizen* theClass = dynamic_cast<EEUCBasicCitizen*>(inUnit->GetUnitClass());
        if (inUnit->mUnitClass->mCategory == kUnitCategoryLandCitizen) {
            if (this->mResource != NULL && this->mResource->mTile->mTerrainType != kTerrainDeepWater
                && gContinentManager.InSameContinent(inUnit, this->mResource))
                theResult = theClass->HasGatherPoint(inUnit, this->mResource);
        } else if (inUnit->mUnitClass->mCategory == kUnitCategoryNavalCitizen) {
            if (this->mResource != NULL && this->mResource->mTile->mTerrainType == kTerrainDeepWater
                && gContinentManager.InSameContinent(inUnit, this->mResource))
                theResult = theClass->HasGatherPoint(inUnit, this->mResource);
        }
        break;
    }
    case kTriggerWaitingAreaInRange:
        if (inUnit->GetTileX() == UMFloor(this->mWaitingArea.GetX()) && inUnit->GetTileY() == UMFloor(this->mWaitingArea.GetY()))
            theResult = true;
        break;
    case kTriggerResourceTargetIsTree:
        if (this->mResource != NULL && this->mResource->mResourceType == kResourceWood)
            theResult = true;
        break;
    case kTriggerOpenPositionAvailable:
        theResult = this->HasGatherRoom(inUnit, this->mResource);
        break;
    case kTriggerImAFarmer:
        if (this->mResource != NULL && this->mResource->mUnitClass->mUnitType == kUnitTypeFarm)
            theResult = true;
        break;
    case kTriggerFarmNotFound:
        theResult = true;
        break;
    case kTriggerCanUseThisTileAsWaitingArea:
        theResult = this->IsAtResourceSpot(inUnit);
        break;
    case kTriggerGoalIsResource:
        theResult = this->mGathering;
        break;
    case kTriggerGoalIsStorage:
        if (!this->mGathering && !this->mWaiting)
            theResult = true;
        break;
    case kTriggerGoalIsWaitingArea:
        theResult = this->mWaiting;
        break;
    case kTriggerCannotPathToTarget:
        if (this->mGathering && this->mResource != NULL) {
            theTile.mX = this->mResource->mTileX;
            theTile.mY = this->mResource->GetTileY();
        } else if (!this->mGathering && this->mStorage != NULL) {
            theTile.mX = this->mStorage->mTileX;
            theTile.mY = this->mStorage->GetTileY();
        } else if (this->mWaiting) {
            theTile.mX = UMFloor(this->mWaitingArea.GetX());
            theTile.mY = UMFloor(this->mWaitingArea.GetY());
        } else
            break;
        if (EEGetPathLengthTo(inUnit, theTile, 0x10, false) == kNoPathDistance)
            theResult = true;
        break;
    default:
        theResult = EEUnitGoal::EvaluateCondition(inUnit, inEvent);
        break;
    }
    return theResult;
}
