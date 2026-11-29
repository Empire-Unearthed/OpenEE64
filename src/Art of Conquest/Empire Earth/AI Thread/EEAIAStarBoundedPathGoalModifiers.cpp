// Art of Conquest's functions of Empire Earth/AI Thread/EEAIAStarBoundedPathGoalModifiers.cpp (tools/game_switch.py):
// the sea and space walkers' shared step cost and passability tests, the space modifiers, and the step costs that know
// the parent tile
#include <windows.h>
#include <string.h>
#include <vector>
#include <map>
#include <deque>
#include <math.h>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GE3DLine.h"
#include "lle/GEViewport.h"
#include "lle/GETransformation.h"
#include "lle/GEPhysicalModel.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFile.h"
#include "lle/U2DPoint.h"
#include "lle/U2DRectangle.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/USingleton.h"
#include "lle/UReferenceCounter.h"
#include "lle/LowLevelEngineCore.h"

#include "ee/EmpireEarth.h"
#include "ee/EEMathInline.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EETileCoordinate.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEAIAStarFastStorage.h"
#include "ee/EEAIAStarBoundedStorage.h"
#include "ee/EEAIAStarGraphStorage.h"
#include "ee/EEAIAStarGoalBase.h"
#include "ee/EEAIAStarGraphGoalBase.h"
#include "ee/EEAIPathGoalModifierBase.h"
#include "ee/EEAIBoundedPathGoalModifierBase.h"
#include "ee/EEAIAStarPathfindingGoalBase.h"
#include "ee/EEAIAStarBoundedPathGoal.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EEAIAStarPathGraphGoal.h"
#include "ee/EEAIPathSector.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEAIPathSubSector.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIPathGoalModifiers.h"
#include "ee/EEUnitUtilities.h"

// Whether the step (inFromX, inFromY) -> (inX, inY) is not diagonal (inline; the wall modifiers' GetCost 0x10814
// materialises it as an int: push 1; pop eax) (provisional name)
inline BOOL EEIsStraightStep(long inFromX, long inFromY, long inX, long inY)
{
    return inFromX == inX || inFromY == inY;
}

// Whether the class is a submerged naval unit or a sea animal (inline; IsSeaBlocker computes both as ints:
// push 1; pop) (provisional name)
inline bool EEIsCategory10Or1B(EEUnitClass* inClass)
{
    return inClass->mCategory == kUnitCategorySubmergedNaval || inClass->mCategory == kUnitCategorySeaAnimal;
}
/// NEAR: the original calls RTSMap::GetTile 0x2f85 out of line for the first tile (ours expands it) and keeps this in ebx
// FUNCTION: EXE 0x40f53b
// Returns a sea (inSea) or space walker's step cost: 10/14, x5 onto a blocker, +6 for a turn, x2 per blocked tile
// within 1 (2 from epoch 9; x3 at far corners) when avoiding units, plus the slope or x2 in a narrow passage
long EEAIPathGoalModifierBase::GetStepCost(bool inSea, long inFromX, long inFromY, long inX, long inY, long inParentX,
                                       long inParentY)
{
    EEMap* theMap = gWorld.mMap;
    EETile* theTile = theMap->GetTile(inX, inY);
    long theCost = inFromX == inX || inFromY == inY ? 10 : 14;
    long theSlope = theTile->mAIValue;
    bool theBlocked = false;
    RTSTileUnitNode* theNode = theTile->mUnits;
    long theRange = this->mGoal->mUnit->mFormationRank;
    long theMargin = 1;

    for (; theNode != NULL; theNode = theNode->mNext) {
        EEComplexUnit* theUnit = theNode->mUnit->mComplexUnit;
        if (theUnit != NULL && (inSea ? this->IsSeaBlocker(theUnit) : this->IsLandBlocker(theUnit))) {
            theCost *= 5;
            break;
        }
    }
    if (inX - inFromX != inFromX - inParentX || inY - inFromY != inFromY - inParentY)
        theCost += 6;

    if (this->mGoal->mAvoidUnits) {
        if (this->mGoal->mUnit->mPlayer->mTechnologies->mCurrentEpoch >= EEEpochFrom(kTechEpochAtomicWW1) && !this->mGoal->mIsBounded)
            theMargin = 2;
        bool theEmpty = false;
        std::vector<EEComplexUnit*>* theRegion = theMap->mUnitRegions->GetRegion(
            U2DPoint<long>(inX / theMap->mUnitRegions->mRegionSize, inY / theMap->mUnitRegions->mRegionSize));
        if (theRegion != NULL && theRegion->size() == 0) {
            theRegion = theMap->mUnitRegions->GetRegion(U2DPoint<long>((inX - theMargin) / theMap->mUnitRegions->mRegionSize,
                                                                       (inY - theMargin) / theMap->mUnitRegions->mRegionSize));
            if (theRegion != NULL && theRegion->size() == 0) {
                theRegion = theMap->mUnitRegions->GetRegion(U2DPoint<long>((inX + theMargin) / theMap->mUnitRegions->mRegionSize,
                                                                           (inY + theMargin) / theMap->mUnitRegions->mRegionSize));
                if (theRegion != NULL && theRegion->size() == 0) {
                    theRegion = theMap->mUnitRegions->GetRegion(U2DPoint<long>((inX + theMargin) / theMap->mUnitRegions->mRegionSize,
                                                                               (inY - theMargin) / theMap->mUnitRegions->mRegionSize));
                    if (theRegion != NULL && theRegion->size() == 0) {
                        theRegion = theMap->mUnitRegions->GetRegion(U2DPoint<long>((inX - theMargin) / theMap->mUnitRegions->mRegionSize,
                                                                                   (inY + theMargin) / theMap->mUnitRegions->mRegionSize));
                        if (theRegion != NULL && theRegion->size() == 0)
                            theEmpty = true;
                    }
                }
            }
        }
        if (!theEmpty) {
            for (long i = inX - theMargin; i <= inX + theMargin; i++) {
                for (long j = inY - theMargin; j <= inY + theMargin; j++) {
                    if (i == inFromX && j == inFromY)
                        continue;
                    EETile* theOther = theMap->GetTile(i, j);
                    if (theOther == NULL)
                        continue;
                    for (theNode = theOther->mUnits; theNode != NULL; theNode = theNode->mNext) {
                        EEComplexUnit* theUnit = theNode->mUnit->mComplexUnit;
                        if (theUnit == NULL || (!(inSea ? this->IsSeaBlocker(theUnit) : this->IsLandBlocker(theUnit))))
                            continue;
                        if (!this->mGoal->mIsBounded) {
                            if (UMAbs(inX - i) > 1 && UMAbs(inY - j) > 1)
                                theCost *= 3;
                            else
                                theCost *= 2;
                        }
                        break;
                    }
                }
            }
        }
    }

    EEComplexUnit* theWalker = this->mGoal->mUnit;
    if (theWalker->mFormationRank != 0 && !this->mGoal->mIsBounded) {
        long theX = 0;
        long theY = 0;
        if (theSlope != 0) {
            theBlocked = true;
            theCost += UMAbs(theSlope);
        }
        long theDirections[4] = { 4, 3, 1, 6 };
        for (long k = 0; k < 4 && !theBlocked; k++) {
            EEGetTileInDirection(inX, inY, &theX, &theY, theDirections[k], theRange);
            EETile* theOther = theMap->GetTile(theX, theY);
            if (theOther == NULL)
                continue;
            if (!theOther->mAIValue &&
                (inSea ? theOther->mTerrainType == kTerrainDeepWater || theOther->mTerrainType == kTerrainShallowWater : theOther->mTerrainType == kTerrainSpace))
                theBlocked = false;
            else
                theBlocked = true;
        }
        if (theBlocked)
            theCost *= 2;
    } else if (theSlope != 0) {
        EEActiveGroup* theGroup = theWalker->mActiveGroup;
        if ((theGroup == NULL || theGroup->GetNumUnits() <= 1) && !this->mGoal->mGoalBounds.Contains(inX, inY))
            theCost += UMAbs(theSlope);
    }
    return theCost;
}

// FUNCTION: EXE 0x40fa75
// Returns whether a unit blocks the sea walker: stopped, collidable, sea-going, not the walker, outside its group
// (a naval building with air traffic always counts), and submerged or not just like the walker
bool EEAIPathGoalModifierBase::IsSeaBlocker(EEComplexUnit* inUnit)
{
    if (inUnit->mVelocity != 0.0f || inUnit == this->mGoal->mUnit)
        return false;
    EEUnitClass* theClass = inUnit->GetUnitClass();
    if ((!(theClass->mDomains & kMovementSea)) || !theClass->mIsCollidable)
        return false;
    if (inUnit->mActiveGroup == NULL || inUnit->mActiveGroup != this->mGoal->mUnit->mActiveGroup ||
        (theClass->mCategory == kUnitCategoryNavalBuilding && theClass->mAirTrafficType != 0)) {
        if (EEIsCategory10Or1B(theClass) == EEIsCategory10Or1B(this->mGoal->mUnit->GetUnitClass()))
            return true;
    }
    return false;
}

// FUNCTION: EXE 0x40fb08
// Returns whether a unit blocks the space walker: stopped, collidable, space-going, not the walker, outside its group
bool EEAIPathGoalModifierBase::IsLandBlocker(EEComplexUnit* inUnit)
{
    if (inUnit->mVelocity != 0.0f || inUnit == this->mGoal->mUnit)
        return false;
    EEUnitClass* theClass = inUnit->GetUnitClass();
    if ((theClass->mDomains & kMovementSpace) && theClass->mIsCollidable &&
        (inUnit->mActiveGroup == NULL || inUnit->mActiveGroup != this->mGoal->mUnit->mActiveGroup))
        return true;
    return false;
}

// FUNCTION: EXE 0x40fb98
// Creates the space walker's modifier for a bounded path goal
EEAIBPGModifierSpace::EEAIBPGModifierSpace(EEAIAStarBoundedPathGoal* inGoal)
    : EEAIBoundedPathGoalModifierBase(inGoal)
{
}

// FUNCTION: EXE 0x4109ed
// Creates the space route planner for an attack subgroup with the given weights
EEAIGPGModifierSpaceRoutePlanner::EEAIGPGModifierSpaceRoutePlanner(unsigned long inPlayerID,
                                                                   EECPAttackSubGroup* inSubGroup,
                                                                   const EECPASGWeights& inWeights)
    : EEAIGPGModiferUseInfluenceCostsBase(inPlayerID, inSubGroup->mTask.GetPlayerID(), inWeights), mSubGroup(inSubGroup)
{
}

// FUNCTION: EXE 0x410a20
// Returns a sector step cost: 10 straight or 14 diagonal plus the weighted enemy influence; at least 1
long EEAIGPGModifierSpaceRoutePlanner::GetCost(EEAIAStarGraphNode* inFrom, EEAIPathSubSector* inTo)
{
    std::vector<std::pair<EEAIPathSubSector*, EEAIPathSubSector*> > theLinks;
    EEAIPathSubSector* theFrom = static_cast<EEAIPathSubSector*>(inFrom->mObject);
    long theCost = theFrom->mSector->mCenter.mX == inTo->mSector->mCenter.mX || theFrom->mSector->mCenter.mY == inTo->mSector->mCenter.mY ?
        10 : 14;
    unsigned long theInfluence = this->GetInfluenceCost(inFrom, inTo, false);
    if (theInfluence != 0)
        theCost += UMFloatToLong(theInfluence * this->mWeights.mValues[4]);
    if (theCost <= 1)
        theCost = 1;
    return theCost;
}

// FUNCTION: EXE 0x410aa1
// Returns whether the planner may enter a sector: a passable kind or a gate open to the player, then a passable
// link from inFrom
bool EEAIGPGModifierSpaceRoutePlanner::CanEnter(EEAIPathSubSector* inSector, EEAIPathSubSector* inFrom)
{
    bool theResult = this->mGoal->mPathFlags.mFlags[inSector->mKind];
    if (!theResult) {
        if (inSector->mKind != kAITileGate)
            return theResult;
        theResult = inSector->IsPassable(this->mPlayerID);
    }
    if (theResult && inFrom != NULL && inSector->mLinks.size() > 0)
        theResult = this->mGoal->HasPassableLink(inSector, inFrom);
    return theResult;
}

// TEMPLATE: EXE 0x410b12
// Returns a flat step cost of 1: the path goal modifier's own slot +0x04 (inline in the original)
long EEAIPathGoalModifierBase::GetCost(long inFromX, long inFromY, long inX, long inY, long inParentX, long inParentY)
{
    return 1;
}

// TEMPLATE: EXE 0x410b8a
// Returns the bounded space walker's step cost (inline in the original; EEAIBPGModifierSea's is folded into it)
long EEAIBPGModifierSpace::GetCost(long inFromX, long inFromY, long inX, long inY, long inParentX, long inParentY)
{
    return this->GetStepCost(false, inFromX, inFromY, inX, inY, inParentX, inParentY);
}

// TEMPLATE: EXE 0x410baa
// Returns whether the bounded goal's walker may enter a tile (inline in the original; EEAIBPGModifierSea's is
// folded into it)
bool EEAIBPGModifierSpace::CanEnter(EETile* inTile, long inX, long inY, bool inGoal)
{
    return this->IsPassable(NULL, this->mBoundedGoal, inTile, inX, inY, inGoal);
}

// (no address: ICF-folded into EEAIBPGModifierSpace's identical 0x410b8a)
long EEAIBPGModifierSea::GetCost(long inFromX, long inFromY, long inX, long inY, long inParentX, long inParentY)
{
    return this->GetStepCost(false, inFromX, inFromY, inX, inY, inParentX, inParentY);
}
