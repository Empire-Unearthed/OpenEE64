// Art of Conquest's functions of Empire Earth/Units/EEActiveGroup.cpp (tools/game_switch.py): Art of
// Conquest's versions of the active group's functions that differ from Empire Earth's
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <set>
#include <vector>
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
#include "lle/U2DPoint.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitGoal.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EETileCoordinate.h"
#include "ee/EEGroupCluster.h"
#include "ee/EEActiveGroup.h"
#include "ee/EEUGLocation.h"
#include "ee/EEMap.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEPathManager.h"
#include "ee/EEAutoPathRequest.h"
#include "ee/EEGroupPathRequest.h"
#include "ee/EEPhysics.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousClient.h"
#include "ee/EEClient.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EECalamityClass.h"
#include "ee/EEUGAttackGround.h"
#include "ee/EEUGGather.h"
#include "ee/EEUGPatrol.h"
#include "ee/EEPPatrolGroup.h"
#include "lle/U2DSparseArray.h"
#include "ee/EEUGExplore.h"
#include "ee/EEUGHealUnit.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEUnitVectorItem.h"
#include "lle/U2DRectangle.h"
#include "ee/EEFormation.h"
#include "ee/EEUGUnloadTransport.h"
#include "ee/EEUnitUtilities.h"

// LayOutFormation's order for the units it places on the nearest free slots (a 1-byte predicate holding a bool,
// built as `theNear >= size / 2`; its operator() is the out-of-line 0x1f109a among the sort COMDATs): the slower
// class first, then the larger inner collision sphere, then the index (ascending or descending) (provisional names)
struct EEAGSlotUnitLess {
    EEAGSlotUnitLess(bool inAscending) : mAscending(inAscending) {}
    bool operator()(const std::pair<unsigned long, EEComplexUnit*>& inFirst,
                    const std::pair<unsigned long, EEComplexUnit*>& inSecond) const
    {
        EEUnitClass* theFirst = inFirst.second->mUnitClass;
        EEUnitClass* theSecond = inSecond.second->mUnitClass;
        bool theResult;
        if (theFirst->mMaxVelocity < theSecond->mMaxVelocity)
            theResult = true;
        else if (theFirst->mMaxVelocity != theSecond->mMaxVelocity)
            theResult = false;
        else if (theFirst->GetInnerCollisionSphere() == theSecond->GetInnerCollisionSphere()) {
            if (this->mAscending == true)
                theResult = inFirst.first < inSecond.first;
            else
                theResult = inFirst.first > inSecond.first;
        } else if (theFirst->GetInnerCollisionSphere() > theSecond->GetInnerCollisionSphere())
            theResult = true;
        else
            theResult = false;
        return theResult;
    }
    bool mAscending;
};

// LayOutFormation's order for the slots and units it matches along the move direction: the smaller weight first (an
// empty predicate, its operator() expanded inline by _Unguarded_insert 0x1f1527) (provisional name)
struct EEAGSecondLess {
    bool operator()(const std::pair<long, float>& inFirst, const std::pair<long, float>& inSecond) const
        { return inFirst.second < inSecond.second; }
};

static const float kFullSlotSize = 1.0f;          // 0x446ce8 (LayOutFormation only; provisional name)
static const float kSlowSpeed = 0.5f;             // 0x446cec (LayOutFormation only; provisional name)
static const float kQuarterTurn = 1.5707964f;     // 0x446cf0 (LayOutFormation only; provisional name)

// FUNCTION: EXE 0x5ebf85
// Arranges the formation on the goal, gives every unit a move or unload goal at its slot and requests the paths
// The formation's placement: the aircraft held in
// a container get the goal directly; the formation is centred on the goal (yawed by the location goal's yaw, or
// towards the unload destination) and arranged; the units then take the slots, either the nearest free slot in the
// EEAGSlotUnitLess order (the goal is near the units) or by their order across the move direction; every unit gets
// a goal at its slot.
// port: theSquared is a double: the original keeps it on the x87 stack, unrounded
void EEActiveGroup::LayOutFormation()
{
    std::vector<EEFormationSlot> theSlots;
    std::vector<std::pair<long, float> > theSlotOrder;
    std::vector<std::pair<long, float> > theUnitOrder;
    std::vector<EEComplexUnit*> theQueued;
    std::vector<EEComplexUnit*> theReplaced;
    U2DRectangle<float> theBounds;
    EEFormation* theFormation = this->mFormation;
    EEUnitGoal* theGoal = NULL;
    U2DPoint<long> theDestination;
    U2DPoint<long> theFrom;
    GE3DPoint theSlotLocation;
    GE3DPoint theLocation;
    GE3DPoint theUnitLocation;
    U2DPoint<float> theTarget;
    U2DPoint<float> theClosest;
    U2DPoint<float> theCenter;
    float theSlotX = 0.0f;
    float theSlotY = 0.0f;
    float theSize = 0.0f;
    float theYaw = 0.0f;
    long theFree = 0;
    unsigned long theNear = 0;
    bool theHasYaw = false;
    bool theUnloads = false;
    this->mGoal->GetGoalLocation(theLocation);
    EEMapTile* theTile = ::gWorld.mMap->GetTile(UMFloorUnsigned(theLocation.GetX()), UMFloorUnsigned(theLocation.GetY()));
    switch (this->mGoal->mKind) {
    case kGoalLocation: {
        EEUGLocation* theLocationGoal = dynamic_cast<EEUGLocation*>(this->mGoal);
        unsigned long theCount = this->GetNumUnits();
        for (unsigned long i = 0; i < theCount; i++) {
            EEComplexUnit* theUnit = this->GetUnit(i);
            long theCategory = theUnit->GetUnitClass()->GetCategory();
            if ((theCategory != kUnitCategoryAirplane && theCategory != kUnitCategoryPlanetSpaceship) || theUnit->mContainer == NULL)
                continue;
            if (this->mIsQueued && theUnit->GetGoal() != NULL) {
                theUnit->mGoalQueues[0].Add(new EEUGLocation(&theLocation, theLocationGoal->GetB1C(), theLocationGoal->mIsForcedMove,
                                                       false, 0.0f, false, 0));
                theUnit->RefreshGoals();
                theUnit->RefreshActiveGoal();
                theUnit->mGoalQueues[1].Add(new EEUGLocation(&theLocation, theLocationGoal->GetB1C(), theLocationGoal->mIsForcedMove,
                                                       false, 0.0f, false, 0));
                theUnit->RefreshGoals();
                theUnit->RefreshActiveGoal();
            } else {
                theUnit->ClearGoalQueue(0);
                theUnit->ClearGoalQueue(1);
                theUnit->mGoalQueues[0].Add(new EEUGLocation(&theLocation, theLocationGoal->GetB1C(), theLocationGoal->mIsForcedMove,
                                                       false, 0.0f, false, 0));
                theUnit->RefreshGoals();
                theUnit->RefreshActiveGoal();
                theUnit->mGoalQueues[1].Add(new EEUGLocation(&theLocation, theLocationGoal->GetB1C(), theLocationGoal->mIsForcedMove,
                                                       false, 0.0f, false, 0));
                theUnit->RefreshGoals();
                theUnit->RefreshActiveGoal();
            }
            theUnit->mGoalQueues[1].AddTime(1);
            this->RemoveUnit(theUnit);
            theCount = this->GetNumUnits();
            i--;
        }
        break;
    }
    case kGoalUnloadTransport: {
        unsigned long theCount = this->GetNumUnits();
        for (unsigned long i = 0; i < theCount; i++) {
            EEComplexUnit* theUnit = this->GetUnit(i);
            long theCategory = theUnit->GetUnitClass()->GetCategory();
            if ((theCategory != kUnitCategoryAirplane && theCategory != kUnitCategoryPlanetSpaceship) || theUnit->mContainer == NULL)
                continue;
            if (this->mIsQueued && theUnit->GetGoal() != NULL) {
                theUnit->QueueGoal(new EEUGLocation(&theLocation, this->mGoal->GetB1C(), true, false, 0.0f, false, 0), 0);
                theUnit->QueueGoal(new EEUGLocation(&theLocation, this->mGoal->GetB1C(), true, false, 0.0f, false, 0), 1);
            } else {
                theUnit->ClearGoalQueue(0);
                theUnit->ClearGoalQueue(1);
                theUnit->QueueGoal(new EEUGLocation(&theLocation, this->mGoal->GetB1C(), true, false, 0.0f, false, 0), 0);
                theUnit->QueueGoal(new EEUGLocation(&theLocation, this->mGoal->GetB1C(), true, false, 0.0f, false, 0), 1);
            }
            theUnit->mGoalQueues[1].AddTime(1);
            this->RemoveUnit(theUnit);
            theCount = this->GetNumUnits();
            i--;
        }
        break;
    }
    }
    if (this->GetNumUnits() == 0)
        return;
    switch (this->mGoal->mKind) {
    case kGoalLocation:
        theHasYaw = true;
        theYaw = dynamic_cast<EEUGLocation*>(this->mGoal)->mYaw;
        break;
    case kGoalUnloadTransport: {
        EEUGUnloadTransport* theUnload = dynamic_cast<EEUGUnloadTransport*>(this->mGoal);
        if (this->GetNumUnits() > 0) {
            theDestination = theUnload->mDestination;
            theHasYaw = true;
            EEComplexUnit* theFirst = this->GetUnit(0);
            theFrom.mX = theFirst->GetTileX();
            theFrom.mY = theFirst->GetTileY();
            theYaw = theFrom.GetHeadingTo(theDestination);
        }
        break;
    }
    default:
        theHasYaw = false;
        theYaw = 0.0f;
    }
    theFormation->mCenter = theLocation;
    if (theHasYaw) {
        theFormation->mHeading = theYaw;
        theFormation->mOrientation.SetOrientationYPR(theYaw, 0.0f, 0.0f);
    }
    theFormation->Arrange(this, theSlots);
    unsigned long theNumSlots = theSlots.size();
    unsigned long i;
    i = 0;
    while (i < theNumSlots) {
        theSlotX += theSlots[i].mPosition.GetX();
        theSlotY += theSlots[i].mPosition.GetY();
        i++;
    }
    float theSlotCount = (float)theNumSlots;
    theSlotX /= theSlotCount;
    theSlotY /= theSlotCount;
    unsigned long theNumUnits = this->GetNumUnits();
    for (i = 0; i < theNumUnits; i++) {
        EEComplexUnit* theUnit = this->GetUnit(i);
        if (i != 0)
            theBounds.Extend(U2DPoint<float>(theUnit->mPhysicalModel.GetLocation().GetX(),
                                             theUnit->mPhysicalModel.GetLocation().GetY()));
        else {
            theBounds.mTop = theUnit->mPhysicalModel.GetLocation().GetY();
            theBounds.mLeft = theUnit->mPhysicalModel.GetLocation().GetX();
            theBounds.mBottom = theUnit->mPhysicalModel.GetLocation().GetY();
            theBounds.mRight = theUnit->mPhysicalModel.GetLocation().GetX();
        }
        if (theUnit->GetUnitClass()->GetInnerCollisionSphere() >= theSize)
            theSize = theUnit->GetUnitClass()->GetInnerCollisionSphere();
        theCenter.mX += theUnit->mPhysicalModel.GetLocation().GetX();
        theCenter.mY += theUnit->mPhysicalModel.GetLocation().GetY();
    }
    float theSpeed = this->mSpeed;
    theCenter.mX = theCenter.mX / (float)this->GetNumUnits();
    theCenter.mY = theCenter.GetY() / (float)this->GetNumUnits();
    if (!this->mMovesTogether || theSize >= kFullSlotSize || theSpeed <= kSlowSpeed) {
        theTarget.mX = theLocation.mX;
        theTarget.mY = theLocation.GetY();
        theClosest = theBounds.GetClosestPoint(theTarget);
        float theDistance = theClosest.DistanceToSquared(theTarget);
        // port: the original tests the width on the x87 stack against the height stored as a float
        double theWidth = theBounds.mRight - theBounds.mLeft;
        float theHeight = theBounds.mBottom - theBounds.mTop;
        theSize = theWidth > theHeight ? theWidth : theHeight;
        if (!theBounds.Contains(theTarget) && theDistance > theSize * theSize) {
            // far from the units: slots and units both in their order across the move direction
            std::vector<float> theWeights;
            // port: theOffsetY is theDY before it is normalised: the original keeps it on the x87 stack until then
            // port: theRatioX is the normalised theDX before its store (fst): the original keeps that copy on the x87
            // stack and divides theDY by it, unrounded
            float theDX = theSlotX - theCenter.mX;
            double theOffsetY = theCenter.GetY() - theSlotY;
            double theRatioX = theDX / (UMAbs(theDX) + UMAbs(theOffsetY));
            theDX = theRatioX;
            float theDY = theOffsetY / (UMAbs(theOffsetY) + UMAbs(theRatioX));
            float theMin = 3.402823466e+38F;
            float theMax = 1.175494351e-38F;
            // port: VC6 compiles `/ 10.0f` and `/ -10.0f` as multiplications by the floats 0.1 (0x43bf10) and -0.1
            float theAcrossY = theDY * 0.1f;
            float theAcrossX = theDX * -0.1f;
            unsigned long theCount = theSlots.size();
            theSlotOrder.reserve(theCount);
            theWeights.reserve(theCount);
            for (i = 0; i < theCount; i++) {
                float theX = theSlots[i].mPosition.GetX();
                float theAlong = UMAbs(theX * theDY + theSlots[i].mPosition.GetY() * theDX);
                theX = theSlots[i].mPosition.GetX();
                float theAcross = UMAbs(theX * theAcrossX + theSlots[i].mPosition.GetY() * theAcrossY);
                theSlotOrder.push_back(std::pair<long, float>(i, theAcross + theAlong));
                theWeights.push_back(theAcross);
                if (theAcross <= theMin)
                    theMin = theAcross;
                if (theMax <= theAcross)
                    theMax = theAcross;
            }
            USort(theSlotOrder.begin(), theSlotOrder.end(), EEAGSecondLess());
            theMin = 3.402823466e+38F;
            theMax = 1.175494351e-38F;
            theWeights.clear();
            theCount = this->GetNumUnits();
            theUnitOrder.reserve(theCount);
            for (unsigned long j = 0; j < theCount; j++) {
                float theX = this->GetUnit(j)->mPhysicalModel.GetLocation().GetX();
                float theAlong = UMAbs(theX * theDY + this->GetUnit(j)->mPhysicalModel.GetLocation().GetY() * theDX);
                theX = this->GetUnit(j)->mPhysicalModel.GetLocation().GetX();
                float theAcross = UMAbs(theX * theAcrossX
                                        + this->GetUnit(j)->mPhysicalModel.GetLocation().GetY() * theAcrossY);
                theUnitOrder.push_back(std::pair<long, float>(j, theAcross + theAlong));
                theWeights.push_back(theAcross);
                if (theAcross <= theMin)
                    theMin = theAcross;
                if (theMax <= theAcross)
                    theMax = theAcross;
            }
            USort(theUnitOrder.begin(), theUnitOrder.end(), EEAGSecondLess());
            theCount = theSlotOrder.size();
            for (unsigned long k = 0; k < theCount; k++)
                theSlots[theSlotOrder[k].first].mUnit = this->GetUnit(theUnitOrder[k].first);
        } else {
            // near the units: each unit (in EEAGSlotUnitLess order) takes the nearest free slot
            std::deque<long> theFreeSlots;
            std::vector<std::pair<unsigned long, EEComplexUnit*> > theOrder;
            GE3DPoint thePosition;
            U2DPoint<long> theGoalTile(UMFloatToLong(theLocation.GetX()), UMFloatToLong(theLocation.GetY()));
            theOrder.resize(this->mUnits.size(), std::pair<unsigned long, EEComplexUnit*>(0, 0));
            for (long u = this->mUnits.size() - 1; u >= 0; u--) {
                theOrder[u].first = u;
                theOrder[u].second = this->mUnits[u];
                this->mUnits[u]->GetPosition(thePosition);
                if (EEGetAngleFromNorth(&thePosition, &theLocation) <= kQuarterTurn)
                    theNear++;
            }
            USort(theOrder.begin(), theOrder.end(), EEAGSlotUnitLess(theNear >= this->mUnits.size() / 2));
            long theSlotCount = theSlots.size();
            theFreeSlots.resize(theSlotCount, 0);
            for (long s = 0; s < theSlotCount; s++)
                theFreeSlots[s] = s;
            unsigned long theCount = theOrder.size();
            for (unsigned long k = 0; k < theCount; k++) {
                long theBest = -1;
                float theBestDistance = 3.402823466e+38F;
                theOrder[k].second->GetPosition(theUnitLocation);
                for (long f = theFreeSlots.size() - 1; f >= 0; f--) {
                    double theSquared = theUnitLocation.DistanceToSquared(theSlots[theFreeSlots[f]].mPosition);
                    if (theSquared < theBestDistance || theBest == -1) {
                        theBestDistance = theSquared;
                        theBest = f;
                    }
                }
                theSlots[theFreeSlots[theBest]].mUnit = theOrder[k].second;
                std::deque<long>::iterator theIt = theFreeSlots.begin() + theBest;
                theFreeSlots.erase(theIt, theIt + 1);
            }
        }
    }
    if (this->mIsQueued == true)
        theQueued.reserve(theNumSlots);
    for (i = 0; i < theNumSlots; i++) {
        theSlotLocation = theSlots[i].mPosition;
        EEComplexUnit* theUnit = theSlots[i].mUnit;
        if (theUnit == NULL)
            continue;
        if (theUnit->mFormationSlot != i)
            theUnit->mFormationSlot = i;
        theUnit->mFormationRank = (long)((float)i / theSlotCount * 4.0f);
        if (theUnit->GetGoal() == NULL)
            theFree++;
        switch (this->mGoal->mKind) {
        case kGoalLocation: {
            EEUGLocation* theLocationGoal = dynamic_cast<EEUGLocation*>(this->mGoal);
            // DEVIATION (Age of AI, 2026-12-10): the slot's goal is made by MakeSlotGoal (opened for override)
            theGoal = this->MakeSlotGoal(theUnit, theLocationGoal, theSlotLocation, theSlots[i].mHeading);
            break;
        }
        case kGoalUnloadTransport:
            if ((theUnit->GetUnitClass()->IsTransport() || theUnit->GetUnitClass()->mIsParatrooperBomber)
                && theUnit->GetComplexUnit()->GetNumCargoUnits() > 0) {
                theGoal = new EEUGUnloadTransport(theUnit, UMFloor(theSlotLocation.GetX()),
                                                  UMFloor(theSlotLocation.GetY()), true);
                if (dynamic_cast<EEUGUnloadTransport*>(theGoal)->CanUnloadAtDestination())
                    theUnloads = true;
                else {
                    delete theGoal;
                    theGoal = new EEUGLocation(&theSlotLocation, false, true, false, 0.0f, false, 0);
                }
            } else
                theGoal = new EEUGLocation(&theSlotLocation, false, true, false, 0.0f, false, 0);
            break;
        }
        if (!this->mIsQueued || theUnit->GetGoal() == NULL) {
            theGoal->mB1D = true;
            if (this->mIsQueued)
                theQueued.push_back(theUnit);
        } else if (theGoal->mKind == kGoalLocation)
            dynamic_cast<EEUGLocation*>(theGoal)->mGroupPathState = 0;
        long theClassType = theUnit->GetUnitClass()->mAIKind;
        if (theClassType == kAIKindAircraftCarrier || theClassType == kAIKindSpaceCarrier) {
            theGoal->GetGoalLocation(theLocation);
            bool theIdle = false;
            if (this->mIsQueued) {
                if (theTile == NULL || theTile->GetHeight() < 0.0f || theTile->mTerrainType == kTerrainSpace) {
                    if (theUnit->GetQueuedGoal(0) == NULL)
                        theIdle = true;
                    theUnit->QueueGoal(theGoal, 0);
                    if (theIdle) {
                        theUnit->StartAction(kActionPrepareToMove);
                        theUnit->GetUnitClass()->ActionChanged(theUnit);
                    }
                } else {
                    if (theUnit->GetQueuedGoal(1) == NULL)
                        theIdle = true;
                    theUnit->QueueGoal(theGoal, 1);
                    if (theIdle) {
                        theUnit->StartAction(kActionAirportOpen);
                        theUnit->GetUnitClass()->ActionChanged(theUnit);
                    }
                }
            } else if (theTile == NULL || theTile->GetHeight() < 0.0f || theTile->mTerrainType == kTerrainSpace) {
                theUnit->ClearGoals(0);
                theUnit->ClearGoalQueue(0);
                theUnit->SetGoal(theGoal, 0, 0);
                theUnit->StartAction(kActionPrepareToMove);
                theUnit->GetUnitClass()->ActionChanged(theUnit);
            } else {
                theUnit->ClearGoalQueue(1);
                theUnit->SetGoal(theGoal, 0, 1);
                theUnit->StartAction(kActionAirportOpen);
                theUnit->GetUnitClass()->ActionChanged(theUnit);
            }
        } else {
            unsigned long theUnitType = theUnit->GetUnitClass()->GetUnitType();
            if (theUnitType == kUnitTypeAirport) {
                if (this->mIsQueued)
                    theUnit->QueueSquadronGoals(theGoal, false);
                else {
                    theUnit->SetSquadronGoals(theGoal, false);
                    theUnit->StartAction(kActionAirportOpen);
                    theUnit->GetUnitClass()->ActionChanged(theUnit);
                }
                theReplaced.push_back(theUnit);
            } else if (theUnitType == kUnitTypeNavyYard) {
                if (this->mIsQueued) {
                    if (theUnit->GetGoal() != NULL)
                        theUnit->QueueGoal(theGoal, 0);
                    else {
                        theUnit->ClearGoals(0);
                        theUnit->ClearGoalQueue(0);
                        theUnit->SetGoal(theGoal, 0, 0);
                    }
                    if (theUnit->GetQueuedGoal(2) != NULL)
                        theUnit->QueueGoal(theGoal->Clone(), 2);
                    else
                        theUnit->SetGoal(theGoal->Clone(), 0, 2);
                } else {
                    theUnit->ClearGoals(0);
                    theUnit->ClearGoalQueue(0);
                    theUnit->SetGoal(theGoal, 0, 0);
                    theUnit->ClearGoals(2);
                    theUnit->ClearGoalQueue(2);
                    theUnit->SetGoal(theGoal->Clone(), 0, 2);
                    theUnit->StartAction(kActionAirportOpen);
                    theUnit->GetUnitClass()->ActionChanged(theUnit);
                }
                theReplaced.push_back(theUnit);
            } else if (this->mIsQueued && theUnit->GetGoal() != NULL)
                theUnit->QueueGoal(theGoal, 0);
            else {
                theUnit->ClearGoals(0);
                theUnit->ClearGoalQueue(0);
                theUnit->SetGoal(theGoal, 0, 0);
                long theCategory = theUnit->GetUnitClass()->GetCategory();
                if ((theCategory == kUnitCategoryAirplane || theCategory == kUnitCategoryPlanetSpaceship)) {
                    theSlotLocation.SetZ(theUnit->GetUnitClass()->GetCruiseAltitude() + theSlotLocation.GetZ());
                    if (theUnit->GetCommandType() == kActionIdle) {
                        theUnit->StartAction(kActionTakeoff);
                        theUnit->GetUnitClass()->ActionChanged(theUnit);
                        continue;
                    }
                }
                theUnit->StartAction(kActionPrepareToMove);
                theUnit->GetUnitClass()->ActionChanged(theUnit);
            }
        }
    }
    for (i = 0; i < theReplaced.size(); i++)
        this->RemoveUnit(theReplaced[i]);
    if (this->mGoal->mKind == kGoalUnloadTransport)
        EESendGroupCommand(this, NULL, this->mPlayer->GetPlayerID(), theUnloads ? 0xbb : 0xb8, 0);
    if (this->mIsQueued && theFree == 0)
        return;
    if (!this->mIsQueued)
        this->RequestAllPaths();
    else if (theQueued.size() != 0)
        this->RequestPaths(theQueued);
}

// FUNCTION: EXE 0x5edcc0
// Hands the group's goal to its units by the group's action (drop off, gather, attack, heal, move, explore,
// patrol, disband); aircraft held in a container queue it on both goal queues
void EEActiveGroup::Plan()
{
    GE3DPoint theLocation;
    unsigned long theCount = this->GetNumUnits();
    bool theFlag = false;
    if (theCount == 0)
        return;
    switch ((unsigned long)this->mAction) {
    case kActionDisband:
        this->Finish();
        break;
    case kActionDropoffResource: {
        EEUGGather* theGoal = dynamic_cast<EEUGGather*>(this->mGoal);
        EEComplexUnit* theStorage = static_cast<EEComplexUnit*>(theGoal->mStorage);
        for (unsigned long i = 0; i < theCount; i++) {
            EEComplexUnit* theUnit = this->GetUnit(i);
            if (!theUnit->mIsCommandable)
                continue;
            if (this->mIsQueued && theUnit->mGoalState)
                theUnit->QueueGoal(theGoal->Clone(), 0);
            else {
                if (theUnit->mResourceAmount > 0 && theStorage->CanTake(theUnit, theUnit->mResourceType)) {
                    EEUGGather* theCurrent = dynamic_cast<EEUGGather*>(theUnit->mGoalState);
                    theUnit->SetGatheredResource(NULL);
                    if (theCurrent == NULL)
                        theUnit->SetGoal(theGoal->Clone(), 0, 0);
                    else
                        theCurrent->SetStorage(theStorage);
                    theUnit->StartAction(kActionMoveToStorage);
                } else {
                    long theX = theStorage->GetTileX();
                    long theY = theStorage->GetTileY();
                    if (theStorage->mUnitClass->mTileSize > 1)
                        theUnit->GetNearestFootprintTile(theStorage, &theX, &theY);
                    if (gWorld.mMap->GetTile(theX, theY) == NULL) {
                        theX = theStorage->GetTileX();
                        theY = theStorage->GetTileY();
                    }
                    theUnit->SetGoal(new EEUGLocation(GE2DPoint((float)theX, (float)theY), true, true,
                                                      false, 0.0f, false, false), 0, 0);
                    theUnit->StartAction(kActionPrepareToMove);
                }
                theUnit->mUnitClass->ActionChanged(theUnit);
            }
        }
        break;
    }
    case kActionGatherResource: {
        EEUGGather* theGoal = dynamic_cast<EEUGGather*>(this->mGoal);
        EEUnit* theResource = theGoal->mResource;
        for (unsigned long i = 0; i < theCount; i++) {
            EEComplexUnit* theUnit = this->GetUnit(i);
            if (!theUnit->mIsCommandable)
                continue;
            if (gContinentManager.CanGetTo(theUnit, theResource->GetTileX(), theResource->GetTileY())) {
                EEUGGather* theCurrent = dynamic_cast<EEUGGather*>(theUnit->mGoalState);
                if (theCurrent == NULL || theCurrent->mResource != theResource) {
                    if (this->mIsQueued && theUnit->mGoalState)
                        theUnit->QueueGoal(theGoal->Clone(), 0);
                    else {
                        if (theCurrent && theCurrent->mResource && theCurrent->mResource->mResourceType != kResourceWood
                            && theCurrent->mResource->mUnitClass->mFamily != kUnitFamilyAnimal)
                            theUnit->SetGatheredResource(NULL);
                        theUnit->SetGoal(theGoal->Clone(), 0, 0);
                        theUnit->StartAction(kActionMoveToWaitingArea);
                        theUnit->mUnitClass->ActionChanged(theUnit);
                    }
                }
            } else if (this->mIsQueued && theUnit->mGoalState)
                theUnit->QueueGoal(new EEUGLocation(GE2DPoint((float)theResource->GetTileX(),
                                                            (float)theResource->GetTileY()),
                                                  true, true, false, 0.0f, false, false), 0);
            else {
                theUnit->SetGoal(new EEUGLocation(GE2DPoint((float)theResource->GetTileX(), (float)theResource->GetTileY()),
                                                  true, true, false, 0.0f, false, false), 0, 0);
                theUnit->StartAction(kActionPrepareToMove);
                theUnit->mUnitClass->ActionChanged(theUnit);
            }
        }
        break;
    }
    case kActionAttackLocation: {
        EEUGAttackGround* theGoal = dynamic_cast<EEUGAttackGround*>(this->mGoal);
        for (unsigned long i = 0; i < theCount; i++) {
            EEComplexUnit* theUnit = this->GetUnit(i);
            bool theTransport = theUnit->mUnitClass->mCategory == kUnitCategoryAirplane || theUnit->mUnitClass->mCategory == kUnitCategoryPlanetSpaceship;
            if (!theUnit->mIsCommandable || !theUnit->mUnitClass->mCanAttackGround)
                continue;
            if (theTransport && theUnit->mContainer) {
                if (this->mIsQueued && theUnit->mGoalState) {
                    theUnit->QueueGoal(theGoal->Clone(), 0);
                    theUnit->QueueGoal(theGoal->Clone(), 1);
                    theUnit->mGoalQueues[1].AddTime(1);
                } else {
                    theUnit->ClearGoalQueue(0);
                    theUnit->ClearGoalQueue(1);
                    theUnit->QueueGoal(theGoal->Clone(), 0);
                    theUnit->QueueGoal(theGoal->Clone(), 1);
                    theUnit->mGoalQueues[1].AddTime(1);
                }
            } else if (this->mIsQueued && theUnit->mGoalState)
                theUnit->QueueGoal(theGoal->Clone(), 0);
            else {
                theUnit->mIsSpecialAttack = this->mIsSpecialAttack;
                theUnit->ClearGoalQueue(0);
                theUnit->SetGoal(theGoal->Clone(), 0, 0);
                theUnit->StartAction(kActionPrepareToMove);
                theUnit->mUnitClass->ActionChanged(theUnit);
            }
        }
        break;
    }
    case kActionAttackEnemyUnit: {
        EEUGAttackUnit* theGoal = dynamic_cast<EEUGAttackUnit*>(this->mGoal);
        EEUnit* theTarget = theGoal->mTarget;
        for (unsigned long i = 0; i < theCount; i++) {
            EEComplexUnit* theUnit = this->GetUnit(i);
            if (!theUnit->mIsCommandable)
                continue;
            bool theHero = theUnit->mUnitClass->mUnitType == kUnitTypeAirport;
            bool theTransport = theUnit->mUnitClass->mCategory == kUnitCategoryAirplane || theUnit->mUnitClass->mCategory == kUnitCategoryPlanetSpaceship;
            bool theLanded = theUnit->mVelocity == 0.0f
                || theUnit->mTile->GetHeight() == theUnit->mPhysicalModel.GetLocation().GetZ();
            bool theRanged = theUnit->mUnitClass->IsPriest();
            bool theSiege = theUnit->mUnitClass->mAIKind == kAIKindAircraftCarrier || theUnit->mUnitClass->mAIKind == kAIKindSpaceCarrier;
            bool theContained = theUnit->mContainer != NULL;
            if (theHero) {
                if (this->mIsQueued)
                    theUnit->QueueSquadronGoals(theGoal, true);
                else {
                    theUnit->SetSquadronGoals(theGoal, true);
                    theUnit->StartAction(kActionAirportOpen);
                    theUnit->mUnitClass->ActionChanged(theUnit);
                }
                continue;
            }
            if (theTransport && theContained) {
                if (this->mIsQueued && theUnit->mGoalState) {
                    theUnit->QueueGoal(theGoal->Clone(), 0);
                    theUnit->QueueGoal(theGoal->Clone(), 1);
                    theUnit->mGoalQueues[1].AddTime(1);
                } else {
                    theUnit->ClearGoalQueue(0);
                    theUnit->ClearGoalQueue(1);
                    theUnit->QueueGoal(theGoal->Clone(), 0);
                    theUnit->QueueGoal(theGoal->Clone(), 1);
                    theUnit->mGoalQueues[1].AddTime(1);
                }
                continue;
            }
            if (theTransport && theLanded) {
                if (this->mIsQueued && theUnit->mGoalState)
                    theUnit->QueueGoal(theGoal->Clone(), 0);
                else {
                    theUnit->ClearGoalQueue(0);
                    theUnit->SetGoal(theGoal->Clone(), 0, 0);
                    theUnit->StartAction(kActionTakeoff);
                    theUnit->mUnitClass->ActionChanged(theUnit);
                }
                continue;
            }
            if (!theRanged) {
                if (theSiege) {
                    if (!this->mIsQueued || theUnit->GetQueuedGoal(1) == NULL) {
                        theUnit->ClearGoalQueue(1);
                        theUnit->SetGoal(theGoal->Clone(), 0, 1);
                        theUnit->StartAction(kActionAirportOpen);
                        theUnit->mUnitClass->ActionChanged(theUnit);
                    } else
                        theUnit->QueueGoal(theGoal->Clone(), 1);
                } else if (this->mIsQueued && theUnit->mGoalState)
                    theUnit->QueueGoal(theGoal->Clone(), 0);
                else {
                    theUnit->ClearGoalQueue(0);
                    theUnit->SetGoal(theGoal->Clone(), 0, 0);
                    theUnit->StartAction(kActionInitialAttackState);
                    theUnit->mUnitClass->ActionChanged(theUnit);
                    theUnit->mIsSpecialAttack = this->mIsSpecialAttack;
                }
            } else if (theTarget->mComplexUnit == NULL || !EECanConvert(theUnit, theTarget->mComplexUnit, theFlag)
                       || (theUnit->mUnitClass->IsCrusader() && !theGoal->mIsConvert)) {
                if (theUnit->CanAttackClass(theTarget->mUnitClass)) {
                    if (this->mIsQueued && theUnit->mGoalState)
                        theUnit->QueueGoal(theGoal->Clone(), 0);
                    else {
                        theUnit->ClearGoalQueue(0);
                        theUnit->SetGoal(theGoal->Clone(), 0, 0);
                        theUnit->StartAction(kActionInitialAttackState);
                        theUnit->mUnitClass->ActionChanged(theUnit);
                    }
                }
            } else if (this->mIsQueued && theUnit->mGoalState)
                theUnit->QueueGoal(theGoal->Clone(), 0);
            else {
                theUnit->ClearGoalQueue(0);
                theUnit->SetGoal(theGoal->Clone(), 0, 0);
                theUnit->StartAction(kActionConvertEnemyUnit);
                theUnit->mUnitClass->ActionChanged(theUnit);
            }
        }
        theGoal->mAttacker = NULL;
        break;
    }
    case kActionHealUnit: {
        EEUGHealUnit* theGoal = dynamic_cast<EEUGHealUnit*>(this->mGoal);
        theGoal->GetTarget()->mPhysicalModel.GetLocation().GetPosition(theLocation);
        for (unsigned long i = 0; i < theCount; i++) {
            EEComplexUnit* theUnit = this->GetUnit(i);
            if ((theUnit->mUnitClass->mCategory == kUnitCategoryAirplane || theUnit->mUnitClass->mCategory == kUnitCategoryPlanetSpaceship)
                && theUnit->mContainer) {
                theUnit->ClearGoalQueue(0);
                theUnit->ClearGoalQueue(1);
                theUnit->QueueGoal(new EEUGLocation(&theLocation, false, true, false, 0.0f, false, false), 0);
                theUnit->QueueGoal(new EEUGLocation(&theLocation, false, true, false, 0.0f, false, false), 1);
                theUnit->mGoalQueues[1].AddTime(1);
            } else if (theUnit->mIsCommandable && theGoal->Suits(theUnit)) {
                theUnit->SetGoal(theGoal->Clone(), 0, 0);
                theUnit->StartAction(kActionTurnToFaceHealee);
                theUnit->mUnitClass->ActionChanged(theUnit);
                theFlag = true;
            } else if (theUnit->mStats->GetMaxVelocity() > 0.0f) {
                theUnit->SetGoal(new EEUGLocation(&theLocation, false, true, false, 0.0f, false, false), 0, 0);
                theUnit->StartAction(kActionPrepareToMove);
                theUnit->mUnitClass->ActionChanged(theUnit);
            }
//
//
        }
        if (theFlag)
            EESendGroupCommand(this, theGoal->GetTarget(), this->mPlayer->mPlayerID, 0xba, 0);
        else
            EESendGroupCommand(this, theGoal->GetTarget(), this->mPlayer->GetPlayerID(), 0xb8, 0);
        break;
    }
    case kActionUnloadTransport:
        this->mMovesTogether = true;
    case kActionPrepareToMove:
        this->LayOutFormation();
        break;
    case kActionFindUnexploredArea: {
        EEUGExplore* theGoal = dynamic_cast<EEUGExplore*>(this->mGoal);
        for (unsigned long i = 0; i < theCount; i++) {
            EEComplexUnit* theUnit = this->GetUnit(i);
            if (!theUnit->mIsCommandable)
                continue;
            bool theHero = theUnit->mUnitClass->mUnitType == kUnitTypeAirport;
            bool theTransport = theUnit->mUnitClass->mCategory == kUnitCategoryAirplane || theUnit->mUnitClass->mCategory == kUnitCategoryPlanetSpaceship;
            bool theLanded = theUnit->mVelocity == 0.0f
                || theUnit->mTile->GetHeight() == theUnit->mPhysicalModel.GetLocation().GetZ();
            if (theTransport && theUnit->mContainer) {
                theUnit->ClearGoalQueue(0);
                theUnit->ClearGoalQueue(1);
                theUnit->QueueGoal(theGoal->Clone(), 0);
                theUnit->QueueGoal(theGoal->Clone(), 1);
                theUnit->mGoalQueues[1].AddTime(1);
            } else {
                if (theHero) {
                    long theX = theUnit->GetTileX();
                    long theY = theUnit->GetTileY();
                    EEUGExplore* theCopy = dynamic_cast<EEUGExplore*>(theGoal->Clone());
                    theCopy->mTile.mY = theY;
                    theCopy->mTile.mX = theX;
                    theUnit->SetSquadronGoals(theCopy, false);
                } else {
                    theUnit->ClearGoals(0);
                    theUnit->SetGoal(theGoal->Clone(), 0, 0);
                }
                theUnit->StartAction(kActionFindUnexploredArea);
                theUnit->mUnitClass->ActionChanged(theUnit);
                if (theHero) {
                    theUnit->StartAction(kActionAirportOpen);
                    theUnit->mUnitClass->ActionChanged(theUnit);
                } else if (theTransport && theLanded) {
                    theUnit->StartAction(kActionTakeoff);
                    theUnit->mUnitClass->ActionChanged(theUnit);
                }
            }
        }
        break;
    }
    case kActionMoveToNextPatrolPoint: {
        EEUGPatrol* theGoal = dynamic_cast<EEUGPatrol*>(this->mGoal);
        for (unsigned long i = 0; i < theCount; i++) {
            EEComplexUnit* theUnit = this->GetUnit(i);
            bool theTransport = theUnit->mUnitClass->mCategory == kUnitCategoryAirplane || theUnit->mUnitClass->mCategory == kUnitCategoryPlanetSpaceship;
            if (!theUnit->mIsCommandable)
                continue;
            if (theTransport && theUnit->mContainer) {
                EEComplexUnit* thePoint = theGoal->mTarget ? theGoal->mTarget : theGoal->mPatrolGroup->GetLast();
                thePoint->mPhysicalModel.GetLocation().GetPosition(theLocation);
                theUnit->ClearGoalQueue(0);
                theUnit->ClearGoalQueue(1);
                theUnit->QueueGoal(new EEUGLocation(&theLocation, true, true, false, 0.0f, false, false), 0);
                theUnit->QueueGoal(new EEUGLocation(&theLocation, true, true, false, 0.0f, false, false), 1);
                theUnit->mGoalQueues[1].AddTime(1);
            } else {
                if (!theUnit->mUnitClass->mCanPatrol
                    && (!theUnit->mIsDetachedFromAI || theUnit->mUnitClass->FindAction(kActionGetNextPatrolPoint) == NULL)) {
                    EEComplexUnit* thePoint = theGoal->mTarget ? theGoal->mTarget : theGoal->mPatrolGroup->GetLast();
                    thePoint->mPhysicalModel.GetLocation().GetPosition(theLocation);
                    theUnit->SetGoal(new EEUGLocation(&theLocation, true, true, false, 0.0f, false, false), 0, 0);
                    theUnit->StartAction(kActionPrepareToMove);
                } else {
                    theUnit->SetGoal(theGoal->Clone(), 0, 0);
                    theUnit->StartAction(kActionGetNextPatrolPoint);
                }
                theUnit->mUnitClass->ActionChanged(theUnit);
            }
        }
        break;
    }
    }
}

// FUNCTION: EXE 0x5ef86c
// Keeps the units able to cast the calamity (special attack, enough power, in the tech node); the other
// living attackers split off into a group attacking the target
void EEActiveGroup::SplitCalamityCasters(EECalamityClass* inCalamity, EETechTreeNode* inNode, EEUnit* inTarget)
{
    EEActiveGroup* theGroup = NULL;
    unsigned long i = 0;
    while (i < this->GetNumUnits()) {
        EEComplexUnit* theUnit = this->GetUnit(i);
        if (theUnit->mIsCommandable && theUnit->mHitPoints > 0 && theUnit->mUnitClass->mHasSpecialAttack
            && theUnit->GetPower() >= inCalamity->GetCost() && inNode->Contains(theUnit->mUnitClass->mUnitType))
            i++;
        else {
            this->RemoveUnit(theUnit);
            if (theUnit->mHitPoints > 0 && theUnit->mStats->mAttack > 0.0f) {
                if (theGroup == NULL)
                    theGroup = new EEActiveGroup(this->mPlayer);
                theGroup->Add(theUnit);
            }
        }
    }
    if (!theGroup)
        return;
    theGroup->SetFormation(this->mFormation);
    theGroup->SetGoal(new EEUGAttackUnit(theGroup->GetFirstUnit(), inTarget, true, false), this->mIsQueued);
    theGroup->mAction = kActionAttackEnemyUnit;
    this->mPlayer->mPendingGroups.push_back(theGroup);
    theGroup->Plan();
    EESendGroupCommand(theGroup, NULL, this->mPlayer->GetPlayerID(), 0xb8, 0);
    if (theGroup->GetNumUnits() > 0)
        this->mPlayer->PlayAcknowledgement(theGroup->GetUnit(gPhysics->GetRandom(0L, (long)theGroup->GetNumUnits() - 1)));
}
