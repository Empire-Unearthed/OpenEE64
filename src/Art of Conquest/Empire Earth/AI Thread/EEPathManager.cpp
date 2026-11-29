// Art of Conquest's functions of Empire Earth/AI Thread/EEPathManager.cpp (tools/game_switch.py):
// paths through space, a unit's own terrain mask, and a path request that may skip the short search
#include <windows.h>
#include <stdio.h>
#include <typeinfo>
#include <math.h>
#include <vector>
#include <map>
#include <deque>
#include <algorithm>
#include <string.h>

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
#include "lle/UMemoryPool.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUnitVectorItem.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEAIAStarFastStorage.h"
#include "ee/EEAIAStarBoundedStorage.h"
#include "ee/EEAIAStarGraphStorage.h"
#include "ee/EEAIAStarGoalBase.h"
#include "ee/EEAIAStarGraphGoalBase.h"
#include "ee/EEAIPathGoalModifierBase.h"
#include "ee/EEAIBoundedPathGoalModifierBase.h"
#include "ee/EEAIAStarPathfindingGoalBase.h"
#include "ee/EEAIAStarPathfindingGoal.h"
#include "ee/EEAIAStarBoundedPathGoal.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EEAutoPathRequest.h"
#include "ee/EEAIAStarPathGraphGoal.h"
#include "ee/EEAIAStarMachine.h"
#include "ee/EEAIAStarMachineSteps.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIPathSector.h"
#include "ee/EEAIPathSubSector.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEMathInline.h"

#include "ee/EEPathManager.h"

// A path search in progress (pooled: UMemoryPool<EEPathManagerNode>, chunks of 0x32; sizeof 0x38; vtable 0x43c570, one
// slot: the deleting dtor 0xaa82d). Its members are out-of-line COMDATs that ICF folded into twins elsewhere:
// ReleaseUnit = EECPAGTask::ReleaseUnit 0x417f5, SetUnit = 0x41912, ReleaseRequest = 0xa5ce0, SetRequest = 0xa5cf6
// (provisional member names)
class EEPathManagerNode {
public:
    // out of line (COMDAT 0xab32c, after Clear's twin; the pool's New 0xaa2f0 and chunk ctor 0xaa74d call it with
    // all four arguments 0)
    EEPathManagerNode(EEComplexUnit* inUnit = NULL, EEAIAStarMachineBase* inPathMachine = NULL,
                      EEGraphPathMachine* inGraphMachine = NULL, EEAutoPathRequest* inRequest = NULL)
        : mPathMachine(inPathMachine), mGraphMachine(inGraphMachine), mL20(0), mL24(0), mL28(0), mL2C(0), mPasses(0)
    {
        this->mRequest = NULL;
        this->mUnit = NULL;
        this->SetUnit(inUnit);
        this->SetRequest(inRequest);
    }
    virtual ~EEPathManagerNode() { this->ReleaseUnit(); this->ReleaseRequest(); }
    void ReleaseUnit();
    void SetUnit(EEComplexUnit* inUnit);
    void ReleaseRequest();
    void SetRequest(EEAutoPathRequest* inRequest);
    void Clear();                           // 0xab37c

    long mL04;                              // +0x04
    EETileCoordinate mTile;                 // +0x08 (the goal)
    EEAIAStarMachineBase* mPathMachine;     // +0x10 (an EEPathMachine, or the bounded one when its mType is 4)
    EEGraphPathMachine* mGraphMachine;      // +0x14
    EEAutoPathRequest* mRequest;            // +0x18 (referenced)
    EEComplexUnit* mUnit;                   // +0x1c (referenced)
    long mL20;                              // +0x20
    long mL24;                              // +0x24
    long mL28;                              // +0x28
    long mL2C;                              // +0x2c
    long mPasses;                           // +0x30 (the passes run so far)
    long mL34;                              // +0x34
};

// The path goal's sea and space modifiers (vtables 0x43c458/0x43c448; sizeof 0xc; the ctor is inline: refcount 1, the
// goal, the vptr). Their slots +0x04 0xaa63b / 0x10b8a and +0x08 0xaa65b forward to the base's shared tests
// (provisional member names)
class EEAIPathGoalModifierSpace : public EEAIPathGoalModifierBase {
public:
    EEAIPathGoalModifierSpace(EEAIAStarPathfindingGoalBase* inGoal) { this->mGoal = inGoal; }
    virtual long GetCost(long inFromX, long inFromY, long inX, long inY, long inParentX, long inParentY)
    {
        return this->GetStepCost(false, inFromX, inFromY, inX, inY, inParentX, inParentY);
    }
    virtual bool CanEnter(EETile* inTile, long inX, long inY, bool inGoal)
    {
        return this->IsPassable(this->mGoal, NULL, inTile, inX, inY, inGoal);
    }
};

// TEMPLATE: EXE 0x4aa63b
// (?Virtual04@EEAIPathGoalModifierSea@@UAEJJJJJJJ@Z; inline in the image; the class: ee/EEAIPathGoalModifierBase.h)
long EEAIPathGoalModifierSea::GetCost(long inFromX, long inFromY, long inX, long inY, long inParentX, long inParentY)
{
    return this->GetStepCost(true, inFromX, inFromY, inX, inY, inParentX, inParentY);
}

// The bounded goal's sea/space modifiers EEAIBPGModifierSea/Space: ee/EEAIBoundedPathGoalModifierBase.h

// TEMPLATE: EXE 0x4ab3aa
// Moves a tile that is off the map onto the map tile closest to its center
inline void EEPathManager::ClampTile(EEMap* inMap, EETileCoordinate& ioTile)
{
    if (inMap->GetTileAtLocation(ioTile) != NULL)
        return;
    float theHalf = 0.5f;
    GE3DPoint thePoint((float)ioTile.GetX() + theHalf, (float)ioTile.GetY() + theHalf, 0.0f);
    long theX = 0;
    long theY = 0;
    inMap->GetClosestTile(&thePoint, &theX, &theY);
    ioTile.mX = theX;
    ioTile.mY = theY;
}

// FUNCTION: EXE 0x4a6724
// Returns a tile path machine for the map (a spare one built for the same map, else a new one), with a sea or
// space modifier for the types 2 and 0x10
EEPathMachine* EEPathManager::NewPathMachine(long inType, EEMap* inMap)
{
    EEPathMachine* theMachine = NULL;
    if (this->mSparePathMachines.size() != 0) {
        theMachine = this->mSparePathMachines.back();
        this->mSparePathMachines.pop_back();
        if (inMap != theMachine->mGoal.mMap) {
            delete theMachine;
            theMachine = new EEPathMachine(1, inMap);
        }
    } else {
        theMachine = new EEPathMachine(1, inMap);
    }
    EEAIPathGoalModifierBase* theModifier;
    if (inType == 2)
        theModifier = new EEAIPathGoalModifierSea(&theMachine->mGoal);
    else if (inType == 0x10)
        theModifier = new EEAIPathGoalModifierSpace(&theMachine->mGoal);
    else
        goto done;
    theMachine->mGoal.SetModifier(theModifier);
    theModifier->Dereference();
done:
    theMachine->mType = inType;
    return theMachine;
}

// FUNCTION: EXE 0x4a6bfd
// Runs a bounded tile search (at most 200 steps; a window around inFrom when inBounds is empty) and returns its
// path (and the visited tiles when asked)
void EEPathManager::FindPath(EEComplexUnit* inUnit, EEMap* inMap, const U2DPoint<long>& inFrom, const U2DPoint<long>& inTo,
                             const EEAIAStarBounds& inBounds, std::vector<U2DPoint<long> >& outPath, long inType,
                             long inRevs, EEAIPathGoalModifierBase* inModifier, std::vector<U2DPoint<long> >* outVisited)
{
    EEAIAStarBounds theBounds = inBounds;
    EETileCoordinate theFrom;
    theFrom = inFrom;
    EETileCoordinate theTo;
    theTo = inTo;
    long theRevs = inRevs;
    outPath.clear();
    this->ClampTile(inMap, theFrom);
    this->ClampTile(inMap, theTo);
    this->PrepareBoundedMachine(inMap);
    EEBoundedPathMachine* theMachine = this->mBoundedMachine;
    if (inModifier != NULL) {
        theMachine->mGoal.SetModifier(inModifier);
    } else {
        EEAIPathGoalModifierBase* theModifier = NULL;
        if (inType == 2)
            theModifier = new EEAIBPGModifierSea(&this->mBoundedMachine->mGoal);
        else if (inType == 0x10)
            theModifier = new EEAIBPGModifierSpace(&this->mBoundedMachine->mGoal);
        else
            goto set;
        theMachine->mGoal.SetModifier(theModifier);
        theModifier->Dereference();
    }
set:
    theMachine->mGoal.SetUnit(inUnit);
    this->mBoundedMachine->SetStart(theFrom);
    this->mBoundedMachine->SetGoal(theTo);
    this->mBoundedMachine->mTile = theTo;
    if (inRevs <= 0) {
        if (inUnit != NULL)
            this->SetPathRevs((EEPathMachine*)this->mBoundedMachine, inUnit, theFrom, theTo);
        else
            this->mBoundedMachine->SetMaxRevs(200);
        theRevs = this->mBoundedMachine->GetMaxRevs();
        if (theRevs > 200) {
            theRevs = 200;
            this->mBoundedMachine->SetMaxRevs(theRevs);
        }
    } else {
        if (inRevs > 200)
            theRevs = 200;
        this->mBoundedMachine->SetMaxRevs(theRevs);
    }
    if (theBounds.mLeft == theBounds.mRight || theBounds.mBottom == theBounds.mTop) {
        theBounds.mTop = inFrom.GetY() - theRevs - 1;
        if (theBounds.mTop <= 0)
            theBounds.mTop = 0;
        theBounds.mLeft = inFrom.GetX() - theRevs - 1;
        if (theBounds.mLeft <= 0)
            theBounds.mLeft = 0;
        long theLast = inMap->mSize - 1;
        theBounds.mRight = inFrom.GetX() + 1 + theRevs;
        if (theBounds.mRight >= theLast)
            theBounds.mRight = theLast;
        theBounds.mBottom = inFrom.GetY() + 1 + theRevs;
        if (theBounds.mBottom >= theLast)
            theBounds.mBottom = theLast;
    }
    this->mBoundedMachine->mGoal.mBounds = theBounds;
    this->mBoundedMachine->mSearchBounds = theBounds;
    this->mBoundedMachine->Run();
    if (outVisited == NULL)
        this->mBoundedMachine->GetPath(outPath);
    else
        this->mBoundedMachine->GetPath(outPath, *outVisited);
    bool theReached;
    if (inTo.GetX() == this->mBoundedMachine->mTile.GetX() && inTo.GetY() == this->mBoundedMachine->mTile.GetY())
        theReached = true;
    else
        theReached = false;
    this->mBoundedMachine->Reset();
}

// NEAR: the location goal's tile goes through __ftol here.
// FUNCTION: EXE 0x4a6e88
// Requests a unit's path: a graph search when asked; otherwise records the request, tries a short bounded search
// and, unless that settles it, starts a tile search (queued while it runs); nothing for a -10000 start
void EEPathManager::RequestUnitPath(EEComplexUnit* inUnit, const EETileCoordinate& inFrom, const EETileCoordinate& inTo,
                                    bool inUnlimitedRevs, long inRevs, bool inUseGraph, EEAIGraphPathGoalModifierBase* inModifier, bool inArg8)
{
    EETileCoordinate theShort;
    theShort.mX = 0;
    theShort.mY = 0;
    bool theStarted = false;
    bool theNoPath = true;
    EETileCoordinate theTo = inTo;
    EETileCoordinate theFrom = inFrom;
    EEMap* theMap = gWorld.mMap;
    if (theFrom.GetX() == -10000 || theFrom.GetY() == -10000)
        return;
    this->ClampTile(theMap, theFrom);
    this->ClampTile(theMap, theTo);
    if (inUseGraph) {
        theStarted = this->RequestGroupPath(inUnit, inFrom, theTo, inUnit->GetPlayer()->GetPlayerID(), 1, -1, inModifier, inUnlimitedRevs);
        if (!theStarted) {
            EEUGLocation* theGoal = dynamic_cast<EEUGLocation*>(inUnit->GetGoal());
            if (theGoal && theGoal->mIsAutoWaypoint) {
                theTo.mX = (long)theGoal->mLocation.GetX();
                theTo.mY = (long)theGoal->mLocation.GetY();
            }
        }
        theNoPath = inUnit->mWaypoints.size() == 0;
    }
    if (inUnit != NULL && !theNoPath)
        return;
    long theType;
    if (!(inUnit->mUnitClass->CanMoveOnTerrain(inUnit, 1)))
        theType = inUnit->mUnitClass->CanMoveOnTerrain(inUnit, 0xc) ? 0x10 : 1;
    else
        theType = 2;
    if (inUnit->mNumPathRequests != inUnit->mNumPathRequests + 1)
        inUnit->mNumPathRequests = inUnit->mNumPathRequests + 1;
    if ((!inUnit->GetPlayer()->IsHuman() || inUnit->GetPlayer()->GetPlayerID() == 0) && !inUnit->mIsDetachedFromAI && inUnit->mPreviousPart == NULL)
        this->AddHistory(inUnit, inTo);
    this->CancelPaths(inUnit, false);
    if (!inUnlimitedRevs && (!inArg8 || inUnit == NULL || (long)inUnit->mWaypoints.size() < 7)) {
        theShort = theTo;
        bool theDone = this->TryShortPath(inUnit, theMap, theType, theFrom, theShort);
        theFrom = theShort;
        if (theDone)
            return;
    }
    if (!theStarted || !inUseGraph) {
        EEPathManagerNode* theNode = this->NewNode();
        EEPathMachine* theMachine = this->NewPathMachine(theType, theMap);
        EEAIAStarPathfindingGoalBase* theGoal = &theMachine->mGoal;
        theMachine->CancelSearch();
        theMachine->SetRevLimit(inUnlimitedRevs ? -1 : 0xf);
        if (inRevs <= 0)
            this->SetPathRevs(theMachine, inUnit, theFrom, theTo);
        else
            theMachine->SetMaxRevs(inRevs);
        theNode->SetUnit(inUnit);
        theNode->mPathMachine = theMachine;
        theNode->mTile = theTo;
        theMachine->SetStart(theFrom);
        theMachine->SetGoal(theTo.GetX(), theTo.GetY());
        theMachine->mTile = theTo;
        theGoal->mDestination = theTo;
        theGoal->SetUnit(inUnit);
        theMachine->mCheckCorners = true;
        theMachine->Run();
        if (theMachine->mFound) {
            theNode->mPasses = 1;
            this->mPaths.push_back(theNode);
        } else {
            this->FinishPath(theNode);
            theMachine->Reset();
            this->ReleasePathMachine(theMachine);
            this->ReleaseNode(theNode);
        }
    }
}

// The window grows from the unclamped inFrom; inArg8 is not read; *outReached is the result; the machine is prepared twice.
// FUNCTION: EXE 0x4a71c9
// Runs a bounded search within inMargin tiles of inFrom and, when it reaches inTo, appends the path (start first);
// returns whether it reached inTo
bool EEPathManager::FindBoundedPath(EEComplexUnit* inUnit, EEMap* inMap, long inType, const EETileCoordinate& inFrom,
                                    const EETileCoordinate& inTo, std::vector<GE3DPoint>& outPath, long inMargin,
                                    bool inArg8, bool* outReached)
{
    std::vector<GE3DPoint> thePath;
    EEAIAStarBounds theBounds;
    EETileCoordinate theFrom = inFrom;
    EETileCoordinate theTo = inTo;
    bool theReached;
    *outReached = false;
    this->ClampTile(inMap, theFrom);
    this->ClampTile(inMap, theTo);
    this->PrepareBoundedMachine(inMap);
    this->PrepareBoundedMachine(inMap);
    theBounds.mTop = inFrom.GetY() - inMargin > 0 ? inFrom.GetY() - inMargin : 0;
    theBounds.mLeft = inFrom.GetX() - inMargin > 0 ? inFrom.GetX() - inMargin : 0;
    theBounds.mRight = inFrom.GetX() + inMargin < inMap->mSize - 1 ? inFrom.GetX() + inMargin : inMap->mSize - 1;
    theBounds.mBottom = inFrom.GetY() + inMargin < inMap->mSize - 1 ? inFrom.GetY() + inMargin : inMap->mSize - 1;
    this->mBoundedMachine->mGoal.mBounds = theBounds;
    this->mBoundedMachine->mSearchBounds = theBounds;
    EEAIPathGoalModifierBase* theModifier;
    if (inType == 2)
        theModifier = new EEAIBPGModifierSea(&this->mBoundedMachine->mGoal);
    else if (inType == 0x10)
        theModifier = new EEAIBPGModifierSpace(&this->mBoundedMachine->mGoal);
    else
        goto start;
    this->mBoundedMachine->mGoal.SetModifier(theModifier);
    theModifier->Dereference();
start:
    this->mBoundedMachine->CancelSearch();
    EEAIAStarBoundedPathGoal& theGoal = this->mBoundedMachine->mGoal;
    theGoal.mMaxRevs = inMargin;
    this->mBoundedMachine->SetStart(theFrom);
    this->mBoundedMachine->SetGoal(theTo);
    theGoal.mDestination = theTo;
    theGoal.mRevLimit = -1;
    theGoal.SetUnit(inUnit);
    this->mBoundedMachine->mGoal.mIsBounded = true;
    this->mBoundedMachine->Run();
    this->mBoundedMachine->GetPoints(thePath);
    theReached = this->mBoundedMachine->mTile.GetX() == theTo.GetX() && this->mBoundedMachine->mTile.GetY() == theTo.GetY();
    *outReached = theReached;
    if (theReached) {
        for (long i = thePath.size() - 1; i >= 0; i--)
            outPath.push_back(thePath[i]);
    }
    theGoal.ReleaseModifier();
    this->mBoundedMachine->Reset();
    return theReached;
}

// FUNCTION: EXE 0x4a78c1
// Runs a short bounded search toward ioTo (a few steps, more with the queue length and distance), gives the unit
// its result and sets ioTo to the tile reached; returns the goal's took-nearest flag
bool EEPathManager::TryShortPath(EEComplexUnit* inUnit, EEMap* inMap, long inType, const EETileCoordinate& inFrom,
                                 EETileCoordinate& ioTo)
{
    EEPathManagerNode* theNode = this->NewNode();
    this->PrepareBoundedMachine(inMap);
    EEAIAStarPathfindingGoalBase* theGoal = &this->mBoundedMachine->mGoal;
    if (inType == 2) {
        EEAIPathGoalModifierBase* theModifier = new EEAIBPGModifierSea(&this->mBoundedMachine->mGoal);
        theGoal->SetModifier(theModifier);
        theModifier->Dereference();
    } else if (inType == 0x10) {
        EEAIPathGoalModifierBase* theModifier = new EEAIBPGModifierSpace(&this->mBoundedMachine->mGoal);
        theGoal->SetModifier(theModifier);
        theModifier->Dereference();
    }
    theGoal->SetUnit(inUnit);
    theNode->SetUnit(inUnit);
    theNode->mPathMachine = this->mBoundedMachine;
    theNode->mTile = ioTo;
    this->mBoundedMachine->SetStart(inFrom);
    this->mBoundedMachine->SetGoal(ioTo);
    this->mBoundedMachine->mTile = ioTo;
    unsigned long theDistance = UMAbs(inFrom.GetX() - ioTo.GetX()) + UMAbs(inFrom.GetY() - ioTo.GetY());
    if (theDistance > 20)
        theDistance /= 20;
    long theQueued = this->mPaths.size();
    long theRevs = (theQueued > 10 ? 11 : theQueued + 4) + theDistance;
    this->mBoundedMachine->SetMaxRevs(theRevs);
    EEAIAStarBounds theBounds;
    theBounds.mTop = inFrom.GetY() - theRevs - 1 > 0 ? inFrom.GetY() - theRevs - 1 : 0;
    theBounds.mLeft = inFrom.GetX() - theRevs - 1 > 0 ? inFrom.GetX() - theRevs - 1 : 0;
    theBounds.mRight = inFrom.GetX() + theRevs + 1 < inMap->mSize - 1 ? inFrom.GetX() + theRevs + 1 : inMap->mSize - 1;
    theBounds.mBottom = inFrom.GetY() + theRevs + 1 < inMap->mSize - 1 ? inFrom.GetY() + theRevs + 1 : inMap->mSize - 1;
    this->mBoundedMachine->mGoal.mBounds = theBounds;
    this->mBoundedMachine->mSearchBounds = theBounds;
    this->mBoundedMachine->Run();
    this->FinishPath(theNode);
    bool theResult = this->mBoundedMachine->mGoal.mTookNearest;
    ioTo = this->mBoundedMachine->mTile;
    if (inUnit->mIsPathDone != true)
        inUnit->mIsPathDone = true;
    inUnit->mBoundedPathTiles.clear();
    this->mBoundedMachine->Reset();
    this->ReleaseNode(theNode);
    return theResult;
}

// NEAR: the original builds the unit's tile through the (const long&, const long&) pair ctor 0xaa817 and tests the
// distance through the out-of-line U2DPoint<long>::DistanceToSquared 0x8a3f (its locals are EETileCoordinates here,
// the type RunBoundedPath and the machines take).
// FUNCTION: EXE 0x4a7f4a
// Gives the unit a failed or blocked path: the points found so far, joined through a short bounded detour (50 revs
// inside 26 tiles) onto its waypoints when one of the last ten points is reached, else with the waypoints appended
void EEPathManager::FinishFailedPath(EEPathManagerNode* inNode)
{
    std::vector<GE3DPoint> thePath;
    std::vector<GE3DPoint> theJoined;
    std::vector<GE3DPoint> theDetour;
    EEAIAStarMachineBase* theMachine = inNode->mPathMachine;
    EEComplexUnit* theUnit = inNode->mUnit;
    EEAIAStarBounds theBounds;
    EETileCoordinate theFrom;
    theFrom.mX = 0;
    theFrom.mY = 0;
    EETileCoordinate theTo;
    theTo.mX = 0;
    theTo.mY = 0;
    long theCount;
    theMachine->GetPoints(thePath);
    if (theUnit->mIsPathDone != true)
        theUnit->mIsPathDone = true;
    theUnit->mBoundedPathTiles.clear();
    if (thePath.size() > theUnit->mWaypoints.size() && (long)theUnit->mWaypoints.size() > 0 &&
        (long)(thePath.size() - theUnit->mWaypoints.size()) >= 0) {
        theFrom = theUnit->GetTile();
        long theY = UMFloor(thePath[(thePath.size() - theUnit->mWaypoints.size())].GetY());
        long theX = UMFloor((*(thePath.begin() + (thePath.size() - theUnit->mWaypoints.size()))).GetX());
        theTo.mX = theX;
        theTo.mY = theY;
        if ((theFrom.GetX() - theTo.GetX()) * (theFrom.GetX() - theTo.GetX()) + (theFrom.GetY() - theTo.GetY()) * (theFrom.GetY() - theTo.GetY()) <= 2)
            this->TrimPath(theUnit, thePath);
    }
    if ((long)theUnit->mWaypoints.size() >= 1 &&
        (thePath.size() > 4 ||
         (thePath.size() != 0 &&
          (UMAbs(UMFloor((*theUnit->mWaypoints.begin()).mLocation.GetX()) - theUnit->GetTileX()) > 1 ||
           UMAbs(UMFloor((*theUnit->mWaypoints.begin()).mLocation.GetY()) - theUnit->GetTileY()) > 1)))) {
        this->PrepareBoundedMachine(gWorld.GetMap());
        theCount = thePath.size() < 10 ? thePath.size() : 10;
        long theY = UMFloor((*(thePath.begin() + (thePath.size() - theCount))).GetY());
        long theX = UMFloor(thePath[(thePath.size() - theCount)].GetX());
        theTo.mX = theX;
        theTo.mY = theY;
        theFrom.mX = theUnit->GetTileX();
        theFrom.mY = theUnit->GetTileY();
        theBounds.mTop = theFrom.GetY() - 26 > 0 ? theFrom.GetY() - 26 : 0;
        theBounds.mLeft = theFrom.GetX() - 26 > 0 ? theFrom.GetX() - 26 : 0;
        theBounds.mBottom = theFrom.GetY() + 26 < gWorld.GetMap()->GetSize() - 1 ? theFrom.GetY() + 26 : gWorld.GetMap()->GetSize() - 1;
        theBounds.mRight = theFrom.GetX() + 26 < gWorld.GetMap()->GetSize() - 1 ? theFrom.GetX() + 26 : gWorld.GetMap()->GetSize() - 1;
        this->mBoundedMachine->mSearchBounds = theBounds;
        this->mBoundedMachine->mGoal.mBounds = theBounds;
        this->mBoundedMachine->mGoal.mMaxRevs = 50;
        EEAIPathGoalModifierBase* theModifier;
        if (theMachine->GetType() == kAIMachineWaterPath)
            theModifier = new EEAIBPGModifierSea(&this->mBoundedMachine->mGoal);
        else if (theMachine->GetType() == kAIMachineSpacePath)
            theModifier = new EEAIBPGModifierSpace(&this->mBoundedMachine->mGoal);
        else
            goto run;
        this->mBoundedMachine->mGoal.SetModifier(theModifier);
        theModifier->Dereference();
    run:
        if (this->RunBoundedPath(this->mBoundedMachine, theUnit, theFrom, theTo, 50)) {
            this->mBoundedMachine->mGoal.GetPoints(theDetour);
            if (this->JoinPaths(thePath, theDetour, &theJoined, theCount))
                goto joined;
        }
        if (thePath.size() > 0) {
            this->mBoundedMachine->mGoal.GetPoints(theDetour);
            if (theDetour.size() > 0) {
                long theDetourY = UMFloor(theDetour[0].GetY());
                long theDetourX = UMFloor(theDetour[0].GetX());
                long theIndex = -1;
                for (long i = (thePath.size() < 10 ? thePath.size() : 10) - 1; i >= 0; i--) {
                    if (UMFloor(thePath[i].GetX()) == theDetourX && UMFloor(thePath[i].GetY()) == theDetourY) {
                        theIndex = thePath.size() - i;
                        break;
                    }
                }
                if (theIndex != -1 && this->JoinPaths(thePath, theDetour, &theJoined, theIndex))
                    goto joined;
            }
            this->AppendWaypoints(theUnit, thePath);
            theUnit->TakePath(thePath, true);
        }
        this->mBoundedMachine->Reset();
        goto done;
    joined:
        theUnit->DropPath();
        theUnit->TakePath(theJoined, true);
        this->mBoundedMachine->Reset();
    } else {
        this->AppendWaypoints(theUnit, thePath);
        theUnit->TakePath(thePath, true);
    }
done:
    theUnit->SnapLastWaypoint();
    if (theUnit->GetGoal())
        theUnit->GetGoal()->PathTaken(theUnit);
}

// NEAR: the original computes mPending.begin() + i three times through the out-of-line _Ptrit::operator+ 0x1ba01a
// (two results unused) and keeps i * 12 in a frame slot
// FUNCTION: EXE 0x4a8582
// Requests the pending unit paths again (the world's StartGame after a map change), last first; then none is pending
void EEPathManager::RequestPendingPaths(EEMap* inMap)
{
    for (long i = this->mPending.size() - 1; i >= 0; i--) {
        EEComplexUnit* theUnit = dynamic_cast<EEComplexUnit*>(static_cast<EEUnit*>(gWorld.GetUnit(this->mPending[i].mUnitID)));
        if (theUnit != NULL) {
            theUnit->DropPath();
            EEUGLocation* theGoal = dynamic_cast<EEUGLocation*>(theUnit->GetGoal());
            bool theGraph;
            if (theUnit->GetGoal() != NULL && (theGoal == NULL || !theGoal->mIsAutoWaypoint))
                theGraph = true;
            else
                theGraph = false;
            EETileCoordinate theFrom;
            theFrom.mX = theUnit->mTileX;
            theFrom.mY = theUnit->mTileY;
            this->RequestUnitPath(theUnit, theFrom, this->mPending[i].mTile, false, -1, theGraph, NULL, false);
        }
    }
    this->mPending.clear();
}
