// Art of Conquest's functions of Empire Earth/AI Thread/EEAIContinentManager.cpp (the switch between the two games:
// tools/game_switch.py): the manager numbers continental chains and knows space: space continents, space regions and
// surface regions
#include <windows.h>
#include <string.h>
#include <vector>
#include <set>
#include <map>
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
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/USingleton.h"
#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMapDimensions.h"
#include "ee/EEAreaUtilities.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIPathSubSector.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIFOUnitsToKillScoringBase.h"
#include "ee/EECPUMGatherUnitsScreenBase.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPUnitSelector.h"
#include <EEAIFunctionObjects.h>

#include "ee/EEAIPathArea.h"
#include "ee/EEAIPathSector.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EEAIRectangleArea.h"
#include "ee/EEAIForest.h"
#include "ee/EEAIHill.h"
#include "ee/EEAIChokePoint.h"
#include "ee/EEDeleteVectorContents.h"
#include "ee/EEAIAStarFastStorage.h"
#include "ee/EEAIAStarTerrainStorage.h"
#include "ee/EEAIAStarContinentStorage.h"
#include "ee/EEAIAStarGoalBase.h"
#include "ee/EEAIAStarContinentGoal.h"
#include "ee/EEAIAStarHillStorage.h"
#include "ee/EEAIAStarHillGoal.h"
#include "ee/EEAIAStarPathAreaStorage.h"
#include "ee/EEAIAStarPathAreaGoal.h"
#include "ee/EEAIAStarPathSectorStorage.h"
#include "ee/EEAIAStarPathSectorGoal.h"
#include "ee/EEAIAStarGraphStorage.h"
#include "ee/EEAIAStarGraphTerrainStorage.h"
#include "ee/EEAIAStarGraphGoalBase.h"
#include "ee/EEAIAStarGraphContinentalChainGoal.h"
#include "ee/EEPathManager.h"
#include "ee/EEScenarioManager.h"
#include "ee/EESMArea.h"
#include "ee/EECPIntelligence.h"
#include "ee/EEAIAStarMachine.h"
#include "ee/EEAIAStarMachineSteps.h"
#include "ee/EEDebugTrace.h"


// 0x29ced: the resource kind of the first unit of class kind 3 on inTile (not on terrain 1), 0 if none
long EEAIHasResourceUnit(EETile* inTile);

// The AI's continent flood fill (the EEAIAStarMachine instantiations whose COMDATs close this unit) (provisional names)
typedef EEAIAStarMachine<EEAIAStarContinentStorage, EEAIAStarContinentGoal, EEMap> EEAIContinentMachine;
typedef EEAIAStarMachine<EEAIAStarHillStorage, EEAIAStarHillGoal, EEMap> EEAIHillMachine;
typedef EEAIAStarMachine<EEAIAStarPathAreaStorage, EEAIAStarPathAreaGoal, EEMap> EEAIPathAreaMachine;

// 0x273b9 (COMDAT; declared in ee/EEAIContinentManager.h)
inline EEAIPathSector* EEAIContinentManager::GetPathSectorByID(unsigned short inID) const
{
    return this->mPathSectors[inID];
}

inline void EEAIContinent::AddHillID(unsigned short inID)
{
    this->mHillIDs.push_back(inID);
    USort(this->mHillIDs.begin(), this->mHillIDs.end());
}

// FUNCTION: EXE 0x4201f7
// Numbers the continent chains of kind inKind (which of water, cliff and space a chain may cross): one search from
// every land continent without a chain id of that kind yet (inMap is not read)
void EEAIContinentManager::NumberContinentChains(EEMap* inMap, unsigned long inKind)
{
    // The continent chain search (the EEAIAStarGraphMachine instantiation whose COMDATs close the unit) (provisional
    // name; DEVIATION (AoC as a mod): declared in its one user, so that the mod's module takes it with the function)
    typedef EEAIAStarGraphMachine<EEAIAStarGraphTerrainStorage, EEAIAStarGraphContinentalChainGoal, EEAIContinent>
        EEAIContinentChainMachine;
    EEAIContinentChainMachine theMachine(7, this->mContinents.size());
    EEAIAStarGraphStorage* theStorage = &theMachine;
    theStorage->Init(this->mContinents.size());
    if (inKind == kAIChainLandCliff || inKind == kAIChainLandWaterCliff || inKind == kAIChainLandCliffSpace)
        theMachine.mGoal.mKinds[3] = true;
    if (inKind == kAIChainLandWater || inKind == kAIChainLandWaterCliff || inKind == kAIChainLandWaterSpace)
        theMachine.mGoal.mKinds[2] = true;
    if (inKind == kAIChainLandSpace || inKind == kAIChainLandWaterSpace || inKind == kAIChainLandCliffSpace)
        theMachine.mGoal.mKinds[4] = true;
    theMachine.mGoal.mKinds[1] = true;
    for (long i = this->mContinents.size() - 1; i >= 0; i--) {
        EEAIContinent* theContinent = this->mContinents[i];
        if (!theContinent || theContinent->GetCategory() != kContinentCategoryLand)
            continue;
        unsigned short theCount = inKind < 7 ? theContinent->mCounts[inKind] : 0;
        if (theCount != 0)
            continue;
        unsigned short theID = theContinent->GetID();
        theMachine.mGoal.mStartTile = theContinent->mHull.GetCenter();
        theMachine.mGoal.mGoalSector = theID;
        theMachine.mGoal.mStartContinent = theContinent;
        theMachine.mGoal.mStartCategory = theContinent->GetCategory();
        theMachine.mGoal.mKind = inKind;
        theMachine.Run();
        theMachine.mGoal.NumberChain();
    }
}

// FUNCTION: EXE 0x421fff
// Returns whether inUnit can reach tile (inX, inY): same continent unless air-blocked, else by its complex unit:
// planet ships always, aircraft by planet on space maps, ships by water body or space region
bool EEAIContinentManager::CanGetTo(EEUnit* inUnit, long inX, long inY)
{
    EEComplexUnit* theComplexUnit = inUnit->mComplexUnit;
    bool theResult = false;
    std::pair<long, int> theTile(inUnit->mTileX, inUnit->mTileY);
    if ((unsigned long)theTile.first < this->mWidth && (unsigned long)theTile.second < this->mHeight &&
        (unsigned long)inX < this->mWidth && (unsigned long)inY < this->mHeight) {
        EEAIContinent* theFrom = this->GetContinentAt(inUnit);
        EEAIContinent* theTo = this->GetContinentAt(inX, inY);
        bool theBlocked;
        if ((inUnit->mUnitClass->mDomains & kMovementAir) == 0 || inUnit->mUnitClass->CanMoveOnTerrain(inUnit, 0xc))
            theBlocked = false;
        else
            theBlocked = true;
        if (theFrom == theTo && !theBlocked) {
            theResult = true;
        } else {
            theResult = false;
            if (theComplexUnit) {
                EEUnitClass* theClass = theComplexUnit->mUnitClass;
                if (theClass->mCategory == kUnitCategoryPlanetSpaceship) {
                    theResult = true;
                } else {
                    unsigned char theFlags = theClass->mDomains;
                    unsigned short theID;
                    if ((theFlags & kMovementSeaOrSpace) == 0) {
                        if ((theFlags & kMovementAir) != 0 || theClass->mUnitType == kUnitTypeAirport) {
                            // a map without space tiles needs no planet check
                            if (!gWorld.mMap->mTerrainMesh.GetIsSpaceMap() || !theBlocked) {
                                theResult = true;
                            } else {
                                if ((theFlags & kMovementAir) != 0) {
                                    theID = theComplexUnit->mPlanetID;
                                    if (theID == 0) {
                                        EEDebugTrace("EEAIContinentManager::GetCanPathToContinent: no planet ID for airplane %d of type %s\n",
                                                     theComplexUnit->GetUnitID(), theComplexUnit->GetUnitClass()->GetName());
                                        theID = EEGetLandContinentOf(theComplexUnit);
                                        theComplexUnit->mPlanetID = theID;
                                    }
                                } else {
                                    theID = this->GetContinent(theComplexUnit, kAIPathNonSpace);
                                }
                                if (theID != 0) {
                                    EETileCoordinate theTarget;
                                    theTarget.mX = inX;
                                    theTarget.mY = inY;
                                    if (theID == this->GetContinent(theTarget, kAIPathNonSpace))
                                        theResult = true;
                                    else
                                        theResult = false;
                                }
                            }
                        }
                    } else {
                        long theKind = (theFlags & kMovementSea) ? 1 : 3;
                        if (inUnit->mComplexUnit)
                            theID = inUnit->mComplexUnit->GetFootprintContinent(theKind);
                        else
                            theID = this->GetContinent(inUnit, theKind);
                        if (theID != 0) {
                            EETileCoordinate theTarget;
                            theTarget.mX = inX;
                            theTarget.mY = inY;
                            if (theID == this->GetContinent(theTarget, theKind))
                                theResult = true;
                            else
                                theResult = false;
                        }
                    }
                }
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x422848
// Returns whether two continents are connected for inUnit's passable terrain (AreConnected; flags 0 without a unit)
bool EEAIContinentManager::AreConnectedForUnit(EEUnit* inUnit, EEAIContinent* inFirst, EEAIContinent* inSecond)
{
    long theFlags = 0;
    if (inUnit)
        theFlags = inUnit->GetUnitClass()->GetPassableFlags(inUnit);
    return this->AreConnected(inFirst, inSecond, theFlags);
}

// (COMDAT 0x4934d6 after its first user EECPResourceManager::FindForestTarget; also 0x64f3a1)
// Returns whether the continents with ids inFirst and inSecond are connected under inFlags
bool EEAIContinentManager::AreConnectedByID(unsigned short inFirst, unsigned short inSecond, long inFlags)
{
    const std::vector<EEAIContinent*>& theContinents = this->mContinents;
    EEAIContinent* theSecond = theContinents[inSecond];
    EEAIContinent* theFirst = theContinents[inFirst];
    return this->AreConnected(theFirst, theSecond, inFlags);
}

// At a low share the second argument's const operator[] is refused and the first accessor undone in the original
// (SendToGather 0x4912be, 0x48f40b, 0x48fea6, 0x49055f, 0x490758, 0x46f5ee)
// Returns whether the continents with ids inFirst and inSecond (NULL when out of range) are connected under inFlags
bool EEAIContinentManager::AreConnectedFromIDs(unsigned short inFirst, unsigned short inSecond, long inFlags)
{
    return this->AreConnected(this->GetContinentFromID(inFirst), this->GetContinentFromID(inSecond), inFlags);
}
// FUNCTION: EXE 0x422872
// Returns whether two continents are the same or share a non-zero chain id of the chain kind the passable-terrain
// flags inFlags select (false for flags 0)
bool EEAIContinentManager::AreConnected(EEAIContinent* inFirst, EEAIContinent* inSecond, long inFlags)
{
    bool theResult = inFirst == inSecond && inFirst;
    if (!theResult) {
        if (inFlags != 0 && inFirst && inSecond) {
            if (inFlags & 1) {
                if (inFlags & 2)
                    theResult = inFirst->mCounts[kAIChainLandWaterCliff] != 0 && inFirst->mCounts[kAIChainLandWaterCliff] == inSecond->mCounts[kAIChainLandWaterCliff];
                else if (inFlags & 8)
                    theResult = inFirst->mCounts[kAIChainLandWaterSpace] != 0 && inFirst->mCounts[kAIChainLandWaterSpace] == inSecond->mCounts[kAIChainLandWaterSpace];
                else
                    theResult = inFirst->mCounts[kAIChainLandCliff] != 0 && inFirst->mCounts[kAIChainLandCliff] == inSecond->mCounts[kAIChainLandCliff];
            } else if (inFlags & 2) {
                if (inFlags & 8)
                    theResult = inFirst->mCounts[kAIChainLandCliffSpace] != 0 && inFirst->mCounts[kAIChainLandCliffSpace] == inSecond->mCounts[kAIChainLandCliffSpace];
                else
                    theResult = inFirst->mCounts[kAIChainLandWater] != 0 && inFirst->mCounts[kAIChainLandWater] == inSecond->mCounts[kAIChainLandWater];
            } else if (inFlags & 8)
                theResult = inFirst->mCounts[kAIChainLandSpace] != 0 && inFirst->mCounts[kAIChainLandSpace] == inSecond->mCounts[kAIChainLandSpace];
        }
    }
    return theResult;
}

// The path-area entries of RepairPathArea: a neighbour tile and its path area. Ordered and made unique by the area's id
// (std::sort 0x26bcc / std::unique 0x26c87 with these predicates: +0x7a word compares) (provisional names)
struct EEAIPathAreaEntryLess {
    bool operator()(const std::pair<U2DPoint<long>, EEAIPathArea*>& inFirst,
        const std::pair<U2DPoint<long>, EEAIPathArea*>& inSecond) const
    {
        return inFirst.second->mID < inSecond.second->mID;
    }
};

struct EEAIPathAreaEntryEqual {
    bool operator()(const std::pair<U2DPoint<long>, EEAIPathArea*>& inFirst,
        const std::pair<U2DPoint<long>, EEAIPathArea*>& inSecond) const
    {
        return inFirst.second->mID == inSecond.second->mID;
    }
};

// FUNCTION: EXE 0x42372b
// Re-files tile inTile after its AI kind changed: it joins the largest same-kind neighbouring area (merging the
// others into it), its single neighbour's area or a new path area; sectors and sub-sectors follow the new id
void EEAIContinentManager::RepairPathArea(const U2DPoint<long>& inTile)
{
    std::vector<std::pair<U2DPoint<long>, EEAIPathArea*> > theNeighbours;
    std::vector<std::pair<U2DPoint<long>, EEAIPathArea*> > theMatches;
    std::vector<EEAIPathArea*> theUnused;
    std::vector<EEAIPathArea*> theMerged;
    std::vector<U2DPoint<long> > theTiles;
    std::vector<U2DPoint<long> > theOtherTiles;
    std::vector<unsigned short> theSectorIDs;
    U2DPoint<long> theNeighbour;
    U2DPoint<long> theStep;
    long i;
    long j;
    long theDirection;
    EEAIPathArea* theNeighbourArea;
    EEAIPathSector* theSector;
    EEAIPathSubSector* theSubSector = this->GetPathSubSectorAt(inTile.GetX(), inTile.GetY());
    EEAIPathArea* theBest = NULL;
    EEAIPathArea* theArea = gContinentManager.GetPathAreaAt(inTile);
    EETile* theTile = gWorld.GetMap()->GetTile(inTile.GetX(), inTile.GetY());
    EEAIPathArea* theSingle = NULL;
    long theKind = EEAIGetTileKind(inTile);
    unsigned short theContinent = gContinentManager.GetContinentID(inTile.GetX(), inTile.GetY());
    unsigned short theNewID = 0;
    bool theOK = true;
    if (theArea && theArea->GetKind() != theKind) {
        if (theSubSector)
            theSubSector->mIsStale = true;
        if (theTile) {
            theNeighbours.reserve(8);
            theNeighbour.mX = inTile.GetX() - 1;
            theNeighbour.mY = inTile.GetY() - 1;
            theNeighbourArea = this->GetPathAreaAt(theNeighbour);
            if (theNeighbourArea)
                theNeighbours.push_back(std::pair<U2DPoint<long>, EEAIPathArea*>(theNeighbour, theNeighbourArea));
            theNeighbour.mX = inTile.GetX() - 1;
            theNeighbour.mY = inTile.GetY();
            theNeighbourArea = this->GetPathAreaAt(theNeighbour);
            if (theNeighbourArea)
                theNeighbours.push_back(std::pair<U2DPoint<long>, EEAIPathArea*>(theNeighbour, theNeighbourArea));
            theNeighbour.mX = inTile.GetX() - 1;
            theNeighbour.mY = inTile.GetY() + 1;
            theNeighbourArea = this->GetPathAreaAt(theNeighbour);
            if (theNeighbourArea)
                theNeighbours.push_back(std::pair<U2DPoint<long>, EEAIPathArea*>(theNeighbour, theNeighbourArea));
            theNeighbour.mX = inTile.GetX();
            theNeighbour.mY = inTile.GetY() - 1;
            theNeighbourArea = this->GetPathAreaAt(theNeighbour);
            if (theNeighbourArea)
                theNeighbours.push_back(std::pair<U2DPoint<long>, EEAIPathArea*>(theNeighbour, theNeighbourArea));
            theNeighbour.mX = inTile.GetX();
            theNeighbour.mY = inTile.GetY() + 1;
            theNeighbourArea = this->GetPathAreaAt(theNeighbour);
            if (theNeighbourArea)
                theNeighbours.push_back(std::pair<U2DPoint<long>, EEAIPathArea*>(theNeighbour, theNeighbourArea));
            theNeighbour.mX = inTile.GetX() + 1;
            theNeighbour.mY = inTile.GetY() - 1;
            theNeighbourArea = this->GetPathAreaAt(theNeighbour);
            if (theNeighbourArea)
                theNeighbours.push_back(std::pair<U2DPoint<long>, EEAIPathArea*>(theNeighbour, theNeighbourArea));
            theNeighbour.mX = inTile.GetX() + 1;
            theNeighbour.mY = inTile.GetY();
            theNeighbourArea = this->GetPathAreaAt(theNeighbour);
            if (theNeighbourArea)
                theNeighbours.push_back(std::pair<U2DPoint<long>, EEAIPathArea*>(theNeighbour, theNeighbourArea));
            theNeighbour.mX = inTile.GetX() + 1;
            theNeighbour.mY = inTile.GetY() + 1;
            theNeighbourArea = this->GetPathAreaAt(theNeighbour);
            if (theNeighbourArea)
                theNeighbours.push_back(std::pair<U2DPoint<long>, EEAIPathArea*>(theNeighbour, theNeighbourArea));
            if (theNeighbours.size() > 1) {
                for (i = theNeighbours.size() - 1; i >= 0; i--) {
                    if (theNeighbours[i].second->GetKind() != theKind ||
                        theNeighbours[i].second->GetContinentID() != theArea->GetContinentID())
                        continue;
                    if (theKind == kAITileUnitObstacle)
                        theOK = theArea->mUnitID == EEAIGetTileWallID(inTile);
                    if (!theOK)
                        continue;
                    // a diagonal neighbour joins only through two same-kind orthogonal steps
                    if (inTile.GetX() != theNeighbours[i].first.GetX() &&
                        inTile.GetY() != theNeighbours[i].first.GetY()) {
                        switch (theKind) {
                        case kAITileCliff:
                        case kAITileGaiaObstacle:
                        case kAITileMapEdge:
                        case kAITileUnitObstacle:
                        case kAITileWall:
                        case kAITileGate:
                            theOK = true;
                            break;
                        default:
                            theDirection = EEGetTileDirection(inTile.GetX(), inTile.GetY(), theNeighbours[i].first.GetX(),
                                theNeighbours[i].first.GetY());
                            EEGetNextTile(inTile, theStep, EETurnDirection(theDirection, 1, true), 1);
                            theNeighbourArea = this->GetPathAreaAt(theStep);
                            if (theNeighbourArea && theNeighbourArea->GetKind() == theKind) {
                                EEGetNextTile(inTile, theStep, EETurnDirection(theDirection, 1, false), 1);
                                theNeighbourArea = this->GetPathAreaAt(theStep);
                                theOK = theNeighbourArea && theNeighbourArea->GetKind() == theKind;
                            } else {
                                theOK = false;
                            }
                            break;
                        }
                    } else {
                        theOK = true;
                    }
                    if (theOK)
                        theMatches.push_back(theNeighbours[i]);
                }
            } else if (theNeighbours.size() == 1) {
                if (theKind == theNeighbours.front().second->GetKind() &&
                    theContinent == theNeighbours.front().second->GetContinentID())
                    theSingle = theNeighbours.front().second;
            }
            USort(theMatches.begin(), theMatches.end(), EEAIPathAreaEntryLess());
            theMatches.erase(std::unique(theMatches.begin(), theMatches.end(), EEAIPathAreaEntryEqual()), theMatches.end());
            if (theMatches.size() > 0) {
                for (i = theMatches.size() - 1; i >= 0; i--) {
                    if (theBest == NULL || theMatches[i].second->mTiles.Size() > theBest->mTiles.Size())
                        theBest = theMatches[i].second;
                }
                if (theBest) {
                    theBest->mTiles.BuildPointList(theTiles, 1);
                    theBest->mTiles.Insert(inTile);
                    theTiles.push_back(inTile);
                    for (i = theMatches.size() - 1; i >= 0; i--) {
                        if (theMatches[i].second == theBest)
                            continue;
                        theMerged.push_back(theMatches[i].second);
                        theMatches[i].second->mTiles.BuildPointList(theOtherTiles, 1);
                        theTiles.insert(theTiles.end(), theOtherTiles.begin(), theOtherTiles.end());
                    }
                    theBest->Create(theTiles);
                    theNewID = theBest->mID;
                }
            } else if (theSingle) {
                theSingle->mTiles.BuildPointList(theTiles, 1);
                theTiles.push_back(inTile);
                theSingle->Create(theTiles);
                theNewID = theSingle->mID;
            } else {
                theSingle = new EEAIPathArea;
                theSingle->mContinentID = gContinentManager.GetContinentID(inTile.GetX(), inTile.GetY());
                theSingle->mKind = theKind;
                theSingle->mID = this->NewPathAreaID();
                theSingle->mSerial = ++this->mLastSerial;
                if (theKind == kAITileUnitObstacle)
                    theSingle->mUnitID = EEAIGetTileWallID(inTile);
                unsigned short theID;
                if (theTile->GetTerrainType() == kTerrainSpace) {
                    theID = this->GetAdjacentAreaID(kAIPathSpaceRegion, inTile, theKind);
                    if (theID == 0)
                        theID = (unsigned short)this->mNextID12C++;
                    theSingle->mSpaceRegionID = theID;
                } else {
                    theID = this->GetAdjacentAreaID(kAIPathNonSpace, inTile, theKind);
                    if (theID == 0)
                        theID = (unsigned short)this->mNextID130++;
                    theSingle->mSurfaceRegionID = theID;
                }
                if (theTile->GetTerrainType() == kTerrainDeepWater) {
                    theID = this->GetAdjacentAreaID(kAIPathWaterBody, inTile, theKind);
                    if (theID == 0)
                        theID = (unsigned short)this->mNextID128++;
                    theSingle->mWaterBodyID = theID;
                } else if (theKind != kAITileForest) {
                    theID = this->GetAdjacentAreaID(kAIPathLandMass, inTile, theKind);
                    if (theID == 0)
                        theID = (unsigned short)this->mNextID124++;
                    theSingle->mLandMassID = theID;
                    if ((theTile->GetTerrainType() == kTerrainDeepWater || theTile->GetTerrainType() == kTerrainShallowWater) &&
                        (theKind == kAITileWater || (theKind > kAITileMapEdge && theKind <= kAITileUnitObstacle))) {
                        theID = this->GetAdjacentAreaID(kAIPathWaterBody, inTile, theKind);
                        if (theID == 0)
                            theID = (unsigned short)this->mNextID128++;
                        theSingle->mWaterBodyID = theID;
                    }
                }
                theTiles.push_back(inTile);
                theSingle->Create(theTiles);
                theID = theSingle->mID;
                if (theID >= this->mPathAreas.size())
                    this->mPathAreas.push_back(theSingle);
                else
                    this->mPathAreas[theID] = theSingle;
                theNewID = theSingle->mID;
                this->AddArea(theSingle);
                EEAIContinent* theContinentArea = gContinentManager.GetContinentAt(inTile.GetX(), inTile.GetY());
                if (theContinentArea)
                    theContinentArea->AddPathAreaID(theSingle->mID);
            }
        }
        // the merged areas hand their sectors and sub-sectors to theNewID
        for (i = theMerged.size() - 1; i >= 0; i--) {
            EEAIPathArea* theOld = theMerged[i];
            EEAIContinent* theOldContinent = gContinentManager.GetContinentByID(theOld->GetContinentID());
            if (theOldContinent)
                theOldContinent->RemovePathAreaID(theOld->mID);
            const std::vector<unsigned short>& theOldIDs = theOld->mSectorIDs;  // const iterators: the original calls insert 0x26cf3
            theSectorIDs.insert(theSectorIDs.end(), theOldIDs.begin(), theOldIDs.end());
            for (j = theOld->mSectorIDs.size() - 1; j >= 0; j--) {
                theSector = this->GetPathSectorByID(theOld->mSectorIDs[j]);
                if (theSector) {
                    theSector->RemovePathAreaID(theOld->mID);
                    theSector->AddPathAreaID(theNewID);
                }
            }
            for (j = this->mPathSubSectors.size() - 1; j >= 0; j--) {
                if (this->mPathSubSectors[j] && this->mPathSubSectors[j]->mPathAreaID == theOld->mID)
                    this->GetPathSubSectorsAt(j)->mPathAreaID = theNewID;
            }
            this->RemoveArea(theOld);
            this->mPathAreas[theOld->mID] = NULL;
            this->mFreePathAreaIDs.push_back(theOld->mID);
            delete theOld;
        }
        // inTile leaves its old area; an emptied area is deleted
        theArea->RemoveTile(inTile);
        if (theArea->mTiles.Size() == 0) {
            EEAIContinent* theAreaContinent = gContinentManager.GetContinentsAt(theArea->GetContinentID());
            if (theAreaContinent)
                theAreaContinent->RemovePathAreaID(theArea->mID);
            for (j = theArea->mSectorIDs.size() - 1; j >= 0; j--) {
                theSector = this->GetPathSectorsAt(theArea->mSectorIDs[j]);
                if (theSector)
                    theSector->RemovePathAreaID(theArea->mID);
            }
            for (j = this->mPathSubSectors.size() - 1; j >= 0; j--) {
                if (this->mPathSubSectors[j] && this->mPathSubSectors[j]->mPathAreaID == theArea->mID)
                    this->GetPathSubSectorsAt(j)->mPathAreaID = theNewID;
            }
            this->RemoveArea(theArea);
            this->mPathAreas[theArea->mID] = NULL;
            this->mFreePathAreaIDs.push_back(theArea->mID);
            delete theArea;
        }
        // the new area joins inTile's sector and the merged areas' sectors
        theArea = this->GetPathArea(theNewID);
        if (theArea) {
            theSector = this->GetPathSector(inTile);
            if (theSector) {
                theSector->AddPathAreaID(theNewID);
                theArea->AddSectorID(theSector->mID);
            }
            USort(theSectorIDs.begin(), theSectorIDs.end());
            std::vector<unsigned short>::iterator theEnd = std::unique(theSectorIDs.begin(), theSectorIDs.end());
            if (theEnd != theSectorIDs.end())
                theSectorIDs.erase(theEnd, theSectorIDs.end());
            for (j = theSectorIDs.size() - 1; j >= 0; j--) {
                theSector = this->GetPathSectorsAt(theSectorIDs[j]);
                if (theSector) {
                    theSector->AddPathAreaID(theNewID);
                    theArea->AddSectorID(theSector->mID);
                }
            }
        }
    }
}

// FUNCTION: EXE 0x424a24
// Builds the AI regions of inMap after Clear: tile values, path areas and sectors, choke points, the region ids,
// scenario areas and the six chain kinds; frees the work grids (continent ids kept in large games)
void EEAIContinentManager::BuildRegions(EEMap* inMap)
{
    this->AllocateTileValues();
    this->UpdateTileValues(true);
    this->CreatePathAreas(inMap);
    this->Build(inMap);
    this->UpdateTileValues(false);
    this->CreatePathAreaKind(inMap, kAIPathWaterBody);
    this->CreatePathAreaKind(inMap, kAIPathLandMass);
    this->CreatePathAreaKind(inMap, kAIPathSpaceRegion);
    this->CreatePathAreaKind(inMap, kAIPathNonSpace);
    this->CreateScenarioAreas(inMap);
    this->NumberContinentChains(inMap, kAIChainLandCliff);
    this->NumberContinentChains(inMap, kAIChainLandWater);
    this->NumberContinentChains(inMap, kAIChainLandWaterCliff);
    this->NumberContinentChains(inMap, kAIChainLandSpace);
    this->NumberContinentChains(inMap, kAIChainLandWaterSpace);
    this->NumberContinentChains(inMap, kAIChainLandCliffSpace);
    delete this->mTileValues;
    this->mTileValues = NULL;
    if (inMap->mL195610 < 0x4b && gWorld.mNumPlayers < 5 && gWorld.mPopulationLimit < 1000) {
        delete[] this->mContinentIDs;
        this->mContinentIDs = NULL;
    }
    delete[] this->mPathSubSectorIDs;
    this->mPathSubSectorIDs = NULL;
    this->ClearChecksum();
    this->mClearing = false;
}
