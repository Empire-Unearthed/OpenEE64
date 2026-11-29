// Art of Conquest's functions of Empire Earth/AI Thread/EECPASGSeaTransport.cpp (the switch between the two games:
// tools/game_switch.py): the spaceship sub group, a class only Art of Conquest has, whole: with its IsAtLocation (once
// in its EECPASGSea.cpp) and its target filter (once in its EECPASGAirTransport.cpp), so that its mod's native module
// compiles the class from this unit alone (DEVIATION (AoC as a mod): moved, the texts unchanged)
#include <windows.h>
#include <vector>
#include <set>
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
#include "lle/FSRestorable.h"
#include "lle/USingleton.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EECalamity.h"
#include "ee/EECalamityClass.h"
#include "ee/EECalamityManager.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EECPILocation.h"
#include "ee/EECPASTargetUnit.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackSubGroupUnit.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPASGSea.h"
#include "ee/EECPASGLand.h"
#include "ee/EECPASGTransport.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EECPASGSeaTransport.h"
#include "ee/EECPASGSpaceship.h"
#include "ee/EECPAttackFormation.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EEUGLocation.h"

#include "ee/EECPAAirTargetFilters.h"
#include "ee/EECPASpaceshipTargetFilter.h"
#include "ee/EECPAreaTargetCollector.h"

#include "ee/EEPathManager.h"
#include "ee/EEAIPathGoalModifierBase.h"
#include "ee/EEAIBoundedPathGoalModifierBase.h"
#include "ee/EEAIPathGoalModifiers.h"
#include "ee/EECPCombatManager.h"
#include "ee/EEUGLoadContainer.h"
#include "ee/EEMathInline.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EEAIPathSubSector.h"
#include "ee/EECPASGAir.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EECPPersonnel.h"
#include "ee/EETown.h"
#include "ee/EEUGUnloadTransport.h"

// ICF-FOLDED: EXE 0x44dfe6
// Tests whether the sub-group is at the location (the result is dropped)
// (no address of its own: the same body as EECPASGSea::IsAtLocation, which ICF kept)
void EECPASGSpaceship::IsAtLocation(const EECPILocation& inLocation)
{
    EECPAttackSubGroup::IsAt(inLocation);
}

// FUNCTION: EXE 0x4457de
// Accepts a live unit of another player that passes the spaceship target filter
bool EECPASpaceshipTargetFilter::operator()(EEComplexUnit* inUnit)
{
    if (inUnit->mPlayer == this->mPlayer || inUnit->mHitPoints <= 0)
        return false;
    return this->Accept(inUnit);
}

// FUNCTION: EXE 0x4457fd
// Accepts targets by the same rules as the sea filter's normal mode
bool EECPASpaceshipTargetFilter::Accept(EEComplexUnit* inUnit)
{
    bool theResult = false;
    EEUnitClass* theClass = inUnit->mUnitClass;
    if (!inUnit->mIsDisabled &&
        (inUnit->mPlayer->mPlayerID == this->mPlayerID ||
         (this->mIncludeEnemies && inUnit->mPlayer != this->mPlayer &&
          this->mPlayer->mEnemies[inUnit->mPlayer->mPlayerID] != 0)) &&
        EEUUGetIsUnitClassTargetable(NULL, theClass)) {
        theResult = true;
        if (theClass->IsLandBuilding()) {
            theResult = !inUnit->IsFoundation();
            if (theResult) {
                if (theClass->mIsWall) {
                    if (!theClass->mIsTower || !this->mAllowShore) {
                        theResult = false;
                        if (this->mAllowShore && this->mGroup->mPlayer2->mDifficulty != kDifficultyEasy) {
                            const EEAIContinent* theContinent = gContinentManager.GetContinentAt(inUnit);
                            if (theContinent != NULL) {
                                U2DPoint<long> theTile(inUnit->mTileX, inUnit->mTileY);
                                theResult = std::binary_search(theContinent->mShoreTiles.begin(),
                                    theContinent->mShoreTiles.end(), theTile);
                            }
                        }
                    }
                } else
                    theResult = theClass->mUnitType != kUnitTypeAirportRunway;
            }
        }
        if (theResult && !(theClass->mIsGaiaPlaceable &&
                (theClass->mAttack == 0 || inUnit->GetGoal() == NULL || inUnit->GetGoal()->mKind != kGoalAttackUnit))) {
            theResult = true;
            if ((inUnit->mIsCloakable ? inUnit->mIsCloaked : false) ||
                this->mPlayer->mComputerPlayer->mDifficulty != kDifficultyHard)
                theResult = EEIsSeenBy(inUnit, this->mPlayer, true);
        } else
            theResult = false;
    }
    return theResult;
}

// ICF-FOLDED: EXE 0x441976
// Replaces the sub-group's personnel request with a town request (at the town's centre) or a continent request
// for the given classes; during a wonder race the request expires after 300 s
// (no address of its own: the same body as EECPASGAir::RequestUnits, which ICF kept)
void EECPASGSpaceship::RequestUnits(std::vector<long>& inClasses, std::vector<long>& inUnitIDs, long inContinent, long inTownID)
{
    if (this->mRequest != NULL) {
        this->mGroup->mCommander->mPersonnel->ReleaseRequest(this->mRequest->mID);
        this->mRequest->Dereference();
    }
    EETown* theTown = NULL;
    if (inTownID != 0)
        theTown = this->mPlayer->GetTownByID(inTownID);
    if (theTown == NULL)
        this->mRequest = this->mGroup->mCommander->mPersonnel->NewContinentRequest(inClasses, inUnitIDs, inContinent);
    else {
        EECPPersonnel* thePersonnel = this->mGroup->mCommander->mPersonnel;
        this->mRequest = thePersonnel->NewTownRequest(inClasses, inUnitIDs, inTownID, theTown->mHull.GetCenter());
    }
    if (this->mRequest != NULL && this->mPlayer2->mCombatManager->mIsWonderRace)
        this->mRequest->mDeadline = gPhysics->mGameTime + 300000;
}

// ICF-FOLDED: EXE 0x44dd9f
// Rebuilds the formation with 2-tile spacing and no forced moves and places it at the location, facing the
// heading from the sub-group's position
// (no address of its own: the same body as EECPASGSea::PlaceFormation, which ICF kept; [sib 33])
void EECPASGSpaceship::PlaceFormation(const EECPILocation& inLocation)
{
    EETileLocation theTile;
    this->FindPosition(theTile, true, true);
    float theDistance = EEGetSeaHeading(theTile, inLocation.mTile);
    this->mFormation->Build();
    this->mFormation->mNoForcedMove = true;
    for (long i = this->mFormation->GetNumNodes() - 1; i >= 0; i--)
        this->mFormation->mNodes[i]->mSpacing = 2.0f;
    this->mFormation->Place(inLocation, theDistance);
}

// ICF-FOLDED: EXE 0x44dff2
// Returns true if the sub-group is in the location's path sub-sector or within 8 tiles of it; else, in a neighbour
// sector, once all units settle, or within 30 tiles when the target sector's terrain kind is not allowed
// (no address of its own: the same body as EECPASGSea::IsAt, which ICF kept)
bool EECPASGSpaceship::IsAt(const EECPILocation& inLocation)
{
    EEAIPathSubSector* theTarget = inLocation.GetPathSubSector();
    EETileLocation theTile;
    bool theResult = this->FindPosition(theTile, true, false);
    if (!theResult || theTile.mX == -10000)
        return theResult;
    EEAIPathSubSector* theCurrent = gContinentManager.GetPathSubSectorAt(theTile);
    if (theCurrent == NULL)
        return theResult;
    if (theCurrent != theTarget && (unsigned long)theTile.DistanceToSquared(inLocation.mTile) > 64) {
        theResult = false;
        if (theCurrent->IsNeighbor(theTarget))
            theResult = this->AreAllUnitsSettled();
        else if (theTarget == NULL)
            theResult = true;
        else if (!this->mFlags.mFlags[theTarget->mKind])
            theResult = (unsigned long)theTile.DistanceToSquared(inLocation.mTile) <= 900;
    } else
        theResult = true;
    return theResult;
}

// ICF-FOLDED: EXE 0x44e125
// Loads the sub-group from a saved game (base data only); returns the base's error code
// (no address of its own: the same body as EECPASGSea::Load, which ICF kept; [sib 1])
long EECPASGSpaceship::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    return EECPAttackSubGroup::Load(inMajorVersion, inMinorVersion, inFile);
}

// ICF-FOLDED: EXE 0x44e139
// Sets the destination the base way
// (no address of its own: the same body as EECPASGSea::SetDestination, which ICF kept; [sib 62])
void EECPASGSpaceship::SetDestination(const EECPILocation& inLocation)
{
    EECPAttackSubGroup::SetDestination(inLocation);
}

// ICF-FOLDED: EXE 0x44e203
// Tests a condition: has-location-task is true for an active location, type-10 or wonder-defence task; others go
// to the base
// (no address of its own: the same body as EECPASGSea::TestCondition, which ICF kept; [sib 3])
bool EECPASGSpaceship::TestCondition(long inState, long inTime)
{
    bool theResult = false;
    if (inState != kASGConditionHasLocationTask)
        return EECPAttackSubGroup::TestCondition(inState, inTime);
    if (this->mTask.mIsActive) {
        long theKind = this->mTask.mType;
        if (theKind == kAGTaskLocation || (theKind > 9 && theKind <= kAGTaskDefendWonder))
            theResult = true;
    }
    return theResult;
}

// ICF-FOLDED: EXE 0x44e240
// Returns true while the task location still has influence for the task's player
// (no address of its own: the same body as EECPASGSea::IsTerritoryTaskValid, which ICF kept; [sib 41])
bool EECPASGSpaceship::IsTerritoryTaskValid(long inTime)
{
    EEInfluenceTable* theTable = gWorld.mInfluenceTable;
    return theTable->GetTileValue(this->mTask.GetPlayerID(), this->mTask.mLocation.mTile) ? true : false;
}

// ICF-FOLDED: EXE 0x44e26a
// Re-checks the task at random 5-35 s intervals: a location attack stays valid while enemies have influence within
// 2 regions, a wonder defence while the wonder lives; defence or modeless tasks lapse with a 65% chance
// (no address of its own: the same body as EECPASGSea::IsLocationTaskValid, which ICF kept; [sib 42])
bool EECPASGSpaceship::IsLocationTaskValid(long inTime)
{
    U2DRectangle<long> theBounds;
    bool theResult = true;
    if (this->mNextTaskCheckTime < (unsigned long)inTime) {
        switch (this->mTask.mType) {
        case kAGTaskAttackLocation:
            theResult = false;
            if (gWorld.mMap->GetTileAtLocation(this->mTask.mLocation.mTile) != NULL) {
                long theRegionSize = gWorld.mInfluenceTable->mRegionSize;
                U2DPoint<long> theRegion(this->mTask.mLocation.mTile.mX / theRegionSize,
                                         this->mTask.mLocation.mTile.GetY() / theRegionSize);
                theBounds.mLeft = theRegion.mX;
                theBounds.mTop = theRegion.GetY();
                U2DPoint<long> theBottomRight(theBounds.mLeft, theBounds.mTop);
                theBounds.mRight = theBottomRight.mX;
                theBounds.mBottom = theBottomRight.GetY();
                U2DPoint<long> theTopLeft(theBounds.mLeft, theBounds.mTop);
                theBounds.mLeft = theTopLeft.mX - 2;
                theBounds.mTop = theTopLeft.GetY() - 2;
                U2DPoint<long> theEnd(theBounds.mRight, theBounds.mBottom);
                theBounds.mRight = theEnd.mX + 2;
                theBounds.mBottom = theEnd.GetY() + 2;
                theResult = gWorld.mInfluenceTable->SumEnemyValue(this->mPlayer->GetPlayerID(), theBounds, false) != 0;
                if (theResult)
                    this->mNextTaskCheckTime = gPhysics->GetRandom(5000L, 35000L) + inTime;
            }
            break;
        case kAGTaskDefendWonder:
            this->mNextTaskCheckTime = gPhysics->GetRandom(5000L, 35000L) + inTime;
            if (this->mTask.mUnit == NULL || this->mTask.mUnit->mHitPoints <= 0)
                theResult = false;
            break;
        default:
            if (gPhysics->mRandom.Generate() > 0.35f && (this->mTask.mMode == kAGModeDefense || this->mTask.mMode == kAGModeNone))
                theResult = false;
            else
                this->mNextTaskCheckTime = gPhysics->GetRandom(5000L, 35000L) + inTime;
            break;
        }
    }
    return theResult;
}

// ICF-FOLDED: EXE 0x44e42f
// Returns true while the task unit lives and either the task is a wonder task or the next follow time has passed
// (no address of its own: the same body as EECPASGSea::IsUnitTaskValid, which ICF kept; [sib 43])
bool EECPASGSpaceship::IsUnitTaskValid(long inTime)
{
    bool theResult = false;
    EEComplexUnit* theUnit = this->mTask.mUnit;
    if (theUnit != NULL && theUnit->mHitPoints > 0) {
        if (this->mTask.mMode != kAGModeWonder)
            theResult = this->mNextFollowTime < inTime;
        else
            theResult = true;
    }
    return theResult;
}

// FUNCTION: EXE 0x44f0d1
// Creates a spaceship attack sub-group belonging to the given attack group
EECPASGSpaceship::EECPASGSpaceship(EECPAttackGroup* inGroup, long inKind) : EECPAttackSubGroup(inGroup, inKind)
{
}

// SYNTHETIC: EXE 0x44f0ed
// (the scalar deleting destructor)

// FUNCTION: EXE 0x44f109
// Destroys the spaceship sub-group (base members only)
EECPASGSpaceship::~EECPASGSpaceship()
{
}

// ICF-FOLDED: EXE 0x44f114
// (no address of its own: the same body as EECPASGSeaTransport::FindPosition, which ICF kept; [sib 50])
bool EECPASGSpaceship::FindPosition(EETileLocation& outTile, bool inArg2, bool inForce)
{
    return EECPAttackSubGroup::FindPosition(outTile, inArg2, inForce);
}

// ICF-FOLDED: EXE 0x44f128
// (no address of its own: the same body as EECPASGSeaTransport::GetNumTargets, which ICF kept; [sib 55])
long EECPASGSpaceship::GetNumTargets()
{
    return this->mTargets.size() + this->mSiegeTargets.size();
}

// FUNCTION: EXE 0x44f153
// Takes the requested units as the base does; if they sit in more than one space region, orders the attack group
// to split the sub-group; then refreshes the units and returns the base's result
bool EECPASGSpaceship::TakeRequestedUnits()
{
    std::map<unsigned short, std::vector<EECPAttackSubGroupUnit*>*> theUnits;
    std::map<unsigned short, std::vector<EECPAttackSubGroupUnit*>*>::iterator theIter;
    EECPAGOrder theOrder;
    bool theResult = EECPAttackSubGroup::TakeRequestedUnits();
    if (theResult && this->mUnits.size() > 1) {
        this->GroupUnitsByWaterArea(theUnits, 3, true);
        if (theUnits.size() > 1) {
            theOrder.mType = kAGOrderSplitSubGroup;
            theOrder.SetSubGroup(this);
            theOrder.mIsActive = true;
            this->mGroup->mOrders.push_back(theOrder);
        }
        for (theIter = theUnits.begin(); theIter != theUnits.end(); theIter++)
            delete theIter->second;
    }
    this->RefreshUnits();
    return theResult;
}

// FUNCTION: EXE 0x44f236
// Picks units to split off: the largest group when units sit in several space regions, else the first half
void EECPASGSpaceship::PickSplitUnits(std::vector<EEComplexUnit*>& outUnits)
{
    typedef std::map<unsigned short, std::vector<EECPAttackSubGroupUnit*>*> ContinentMap;
    ContinentMap theContinents;
    ContinentMap::iterator theIter;
    unsigned long theHalf = this->GetNumUnits() >> 1;
    if (this->mUnits.size() > 1) {
        this->GroupUnitsByWaterArea(theContinents, 3, true);
        if (theContinents.size() > 1) {
            std::vector<EECPAttackSubGroupUnit*>* theLargest = NULL;
            for (theIter = theContinents.begin(); theIter != theContinents.end(); theIter++) {
                if (theLargest == NULL || theLargest->size() < theIter->second->size())
                    theLargest = theIter->second;
            }
            if (theLargest != NULL) {
                for (long i = theLargest->size() - 1; i >= 0; i--) {
                    EEComplexUnit* theUnit = ((*theLargest)[i])->GetUnit();
                    outUnits.push_back(theUnit);
                }
                goto DeleteContinents;
            }
        }
    }
    if (this->GetNumUnits() > 1) {
        // (the units used to be ranked by AI kind here into a map that was never read)
        if (outUnits.size() == 0 && this->GetNumUnits() > theHalf) {
            for (long i = theHalf - 1; i >= 0; i--) {
                EEComplexUnit* theUnit = this->GetUnitUnit(i);
                if (theUnit != NULL)
                    outUnits.push_back(theUnit);
            }
        }
    }
DeleteContinents:
    for (theIter = theContinents.begin(); theIter != theContinents.end(); theIter++)
        delete theIter->second;
}

// FUNCTION: EXE 0x44f444
// Collects the units in the bounds that pass the spaceship target filter (enemies optional): walls become siege
// targets; towers, gates and kind-4 tech-tree buildings are both normal and siege targets
void EECPASGSpaceship::CollectTargets(EEAIAStarBounds* inBounds, bool inIncludeEnemies)
{
    std::vector<EEComplexUnit*> theUnits;
    EECPASpaceshipTargetFilter theFilter;
    theFilter.mGroup = this;
    theFilter.mPlayer = this->mPlayer2;
    theFilter.mPlayerID = this->mTask.GetPlayerID();
    theFilter.mIncludeEnemies = inIncludeEnemies;
    theFilter.mAllowShore = this->mCanAttackShore;
    if (EECollectASGTargets(*inBounds, theUnits, theFilter, true) != 0) {
        this->mTargets.reserve(theUnits.size());
        for (long i = theUnits.size() - 1; i >= 0; --i) {
            EECPASTargetUnit* theTarget = EECPAttackSubGroup::NewTarget(theUnits[i]);
            EEUnitClass* theClass = theUnits[i]->GetUnitClass();
            if (theClass->mIsWall && !theClass->mIsTower) {
                this->mSiegeTargets.push_back(theTarget);
            } else {
                this->mTargets.push_back(theTarget);
                if (theClass->mIsTower || theClass->GetCategory() == kUnitCategoryGate ||
                    (theTarget->mUnit->GetTechTreeNode() != NULL &&
                     theTarget->mUnit->GetTechTreeNode()->mData->mKind == 4)) {
                    theTarget = EECPAttackSubGroup::NewTarget(theUnits[i]);
                    this->mSiegeTargets.push_back(theTarget);
                }
            }
        }
    }
}

// FUNCTION: EXE 0x44f5b7
// Returns true if the sub-group is empty or the location's water body id equals the first unit's space region id
// (an original bug: the two ids come from different maps)
bool EECPASGSpaceship::CanReach(const EECPILocation* inLocation)
{
    bool theResult = true;
    if (this->mUnits.size() > 0) {
        EEComplexUnit* theUnit = (*this->mUnits.begin())->GetUnit();
        theResult = gContinentManager.GetContinent(inLocation->mTile, kAIPathWaterBody) == gContinentManager.GetContinent(theUnit, kAIPathSpaceRegion);
    }
    return theResult;
}

// FUNCTION: EXE 0x44f603
// Switches state: idle gets a new task, split asks to split, move heads for the task, hold/move-to-task/follow run
// their handlers; other states go to the base class
void EECPASGSpaceship::SetState(long inState, long inTime)
{
    unsigned long theOldState = this->mState;
    this->mState = inState;
    switch (this->mState) {
    case kASGStateIdle:
        if (this->mUnits.size() > 0 && !this->mTask.mIsActive)
            this->mGroup->AssignTask(this);
        break;
    case kASGStateSplit:
        this->RequestSplit(true);
        break;
    case kASGStateMove:
        this->mNextWaypoint = this->mTask.mLocation;
        this->MoveToDestination();
        break;
    case 5000:
        break;
    case 6000:
        this->Virtual1D8(inTime);
        break;
    case kASGStateHoldAtTask:
        this->HoldAtTask(inTime);
        break;
    case 6003:
    case 6004:
        this->MoveToTask(false);
        break;
    case kASGStateFollowTaskUnit:
        this->FollowTaskUnit(inTime);
        break;
    default:
        this->mState = theOldState;
        EECPAttackSubGroup::SetState(inState, inTime);
        break;
    }
}

// FUNCTION: EXE 0x44f70e
// Runs the state machine each tick: scans or drops targets, updates units, then moves between the idle, wait,
// gather, split, attack, hold, follow, return and hold-territory states as their conditions change
void EECPASGSpaceship::Update(long inTime)
{
    if (this->mNextScanTime <= inTime && this->mUnits.size() > 0)
        this->ScanTargets(1);
    else
        this->DropLostTargets(inTime);
    this->UpdateUnits(inTime);
    bool theFailed = false;
    switch (this->mState) {
    case kASGStateIdle:
        theFailed = !this->TestCondition(kASGConditionHasUnits, inTime);
        if (theFailed)
            this->SetState(kASGStateWaitForUnits, inTime);
        if (!theFailed) {
        if (this->TestCondition(kASGConditionShouldSplit, inTime))
            this->SetState(kASGStateSplit, inTime);
        else if (!this->CheckTaskArrival(inTime)) {
            bool theHandled = false;
            if (this->mTask.mIsActive) {
                theHandled = true;
                switch (this->mTask.mType) {
                case kAGTaskLocation:
                case kAGTaskAttackLocation:
                case kAGTaskDefendWonder:
                    this->SetState(kASGStateHoldAtTask, inTime);
                    break;
                case kAGTaskTerritory:
                    this->SetState(kASGStateHoldTerritory, inTime);
                    break;
                case 4:
                    this->SetState(6003, inTime);
                    break;
                case 5:
                    this->SetState(6005, inTime);
                    break;
                case kAGTaskUnit:
                case kAGTaskAttackWonder:
                    this->SetState(kASGStateFollowTaskUnit, inTime);
                    break;
                case kAGTaskReturn:
                    this->SetState(kASGStateReturnToRallyPoint, inTime);
                    break;
                default:
                    theHandled = false;
                    break;
                }
            }
            if (!theHandled) {
                if (this->TestCondition(kASGConditionHasTargets, inTime))
                    this->SetState(kASGStateAttack, inTime);
                else if (this->TestCondition(kASGConditionShouldReturn, inTime))
                    this->SetState(kASGStateReturnToRallyPoint, inTime);
                else if (!this->TestCondition(kASGConditionTaskValid, inTime))
                    this->SetState(kASGStateIdle, inTime);
            }
        }
        }
        break;
    case kASGStateWaitForUnits:
        if (this->TestCondition(kASGConditionRequestEmpty, inTime))
            this->SetState(kASGStateRemove, inTime);
        else if (this->TestCondition(kASGConditionRequestFilled, inTime))
            this->SetState(kASGStateGather, inTime);
        break;
    case kASGStateGather:
        theFailed = !this->TestCondition(kASGConditionHasUnits, inTime);
        if (theFailed)
            this->SetState(kASGStateReturnToRallyPoint, inTime);
        if (!theFailed && this->TestCondition(kASGConditionGathered, inTime))
            this->SetState(kASGStateIdle, inTime);
        break;
    case kASGStateSplit:
        if (this->TestCondition(kASGConditionAlways, inTime))
            this->SetState(kASGStateIdle, inTime);
        break;
    case kASGStateMove:  // NEAR: the original's compare chain keeps 2001 (0x44f789: -> the end); an empty case drops it
        break;
    case kASGStateAttack:
        theFailed = !this->TestCondition(kASGConditionHasTargets, inTime);
        if (theFailed)
            this->SetState(kASGStateIdle, inTime);
        if (!theFailed)
            this->CheckTaskArrival(inTime);
        break;
    case kASGStateHoldAtTask:
        if (this->TestCondition(kASGConditionHasTargets, inTime))
            this->SetState(kASGStateAttack, inTime);
        else {
            theFailed = !this->TestCondition(kASGConditionTaskValid, inTime);
            if (theFailed)
                this->SetState(kASGStateIdle, inTime);
            if (!theFailed && this->TestCondition(kASGConditionShouldRefreshTask, inTime))
                this->SetState(kASGStateRepositionAtTask, inTime);
        }
        break;
    case kASGStateFollowTaskUnit:
        if (this->TestCondition(kASGConditionHasTargets, inTime))
            this->SetState(kASGStateAttack, inTime);
        else if (this->TestCondition(3004, inTime))
            this->SetState(kASGStateFollowTaskUnit, inTime);
        else if (!this->TestCondition(kASGConditionTaskValid, inTime))
            this->SetState(kASGStateIdle, inTime);
        break;
    case kASGStateReturnToRallyPoint:
        if (this->TestCondition(kASGConditionAtRallyPoint, inTime))
            this->SetState(kASGStateRemove, inTime);
        else if (this->TestCondition(kASGConditionHasTargets, inTime))
            this->SetState(kASGStateAttack, inTime);
        break;
    case kASGStateHoldTerritory:
        if (this->TestCondition(kASGConditionHasTargets, inTime))
            this->SetState(kASGStateAttack, inTime);
        else if (this->TestCondition(kASGConditionHasLocationTask, inTime))
            this->SetState(kASGStateHoldAtTask, inTime);
        else if (this->TestCondition(kASGConditionHasUnitTask, inTime))
            this->SetState(kASGStateFollowTaskUnit, inTime);
        else if (this->TestCondition(kASGConditionTerritoryTaskInvalid, inTime))
            this->SetState(kASGStateIdle, inTime);
        break;
    default:
        this->SetState(kASGStateIdle, inTime);
        break;
    }
    this->mNextUpdateTime = inTime;
}

// FUNCTION: EXE 0x44fabf
// Returns true if the task is active; a location task must also lie in a space continent
bool EECPASGSpaceship::IsTaskActive(const EECPAGTask& inTask)
{
    bool theResult = inTask.mIsActive;
    if (theResult == true && inTask.mType == kAGTaskLocation) {
        long theY = inTask.mLocation.mTile.mY;
        long theX = inTask.mLocation.mTile.mX;
        theResult = false;
        EEAIContinent* theContinent = gContinentManager.GetContinentAt(theX, theY);
        if (theContinent != NULL)
            theResult = theContinent->mCategory == kContinentCategorySpace;
    }
    return theResult;
}

// FUNCTION: EXE 0x44fafa
// Requests a route between two tiles from the path manager, walls and gates allowed, with the space route planner
void EECPASGSpaceship::RequestPath(void* inFrom, void* inTo)
{
    EECPASGWeights theWeights;
    theWeights.Fill(0.0f);
    this->GetPathCosts(inFrom, inTo, theWeights);
    this->mFlags.mFlags[kAITileWall] = true;
    this->mFlags.mFlags[kAITileGate] = true;
    this->mPath.clear();
    this->CancelPath();
    EEAIGPGModifierSpaceRoutePlanner* theModifier = new EEAIGPGModifierSpaceRoutePlanner(this->mPlayer->GetPlayerID(), this, theWeights);
    // The arguments point at tile coordinates; the graph modifier is passed as an opaque handle
    this->mPathRequest = gPathManager.RequestPath(this->mPlayer->GetPlayerID(),
        *static_cast<EETileCoordinate*>(inFrom), *static_cast<EETileCoordinate*>(inTo),
        &this->mFlags, 2, -1, theModifier, 0);
    ++this->mPlayer->mCombatManager->mAttackCommander->mUpdatesThisTick;
    theModifier->Dereference();
}

// FUNCTION: EXE 0x44fbb8
// Collects the units in the bounds that pass the spaceship target filter, dropping duplicates when a
// multi-tile unit was accepted and uniqueness was asked for; returns the count
// EECollectASGTargets<EECPASpaceshipTargetFilter>, emitted by EECPASGSpaceship::CollectTargets above.

// ICF-FOLDED: EXE 0x4e123d
// Does nothing for spaceship sub-groups
// (no address of its own: folded into the shared `ret` body the vtable slot points at)
void EECPASGSpaceship::MoveToNearestTown()
{
}

// ICF-FOLDED: EXE 0x67c0b4
// Returns false
// (no address of its own: folded into the shared `xor al, al; ret` body the vtable slot points at)
bool EECPASGSpaceship::IsAwayFromTowns()
{
    return false;
}

// ICF-FOLDED: EXE 0x67c0b4
// (no address of its own: folded into the shared `xor al, al; ret` body the vtable slot points at)
bool EECPASGSpaceship::DecideSplit()
{
    return false;
}
