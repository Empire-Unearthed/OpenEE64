// Art of Conquest's functions of Empire Earth/AI Thread/EECPBuildManager.cpp (tools/game_switch.py):
// the build manager knows space: space dock sites, the robotic farm and the priest tower
#include <windows.h>
#include <vector>
#include <deque>
#include <map>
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
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/USingleton.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIContinent.h"
#include "ee/EETown.h"
#include "ee/EEAIChokePoint.h"
#include "ee/EEAIRandom.h"
#include "ee/EECivPowersManager.h"
#include "ee/EEAEManager.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EECPUnitTileDistanceLess.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGBuildRepair.h"
#include "ee/EEUGLocation.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPResourceManager.h"
#include "ee/EECPWallManager.h"
#include "ee/EECPResourceCenter.h"
#include "ee/EECPUnitManager.h"
#include "ee/EECPIntelligence.h"
#include "ee/EEUnitCollector.h"

// The queue a class goes to: its tech tree id (+0x1e4) when it is an epoch (0..14), else id / 1000 - 1 (every user
// expands it) (provisional name)
static inline long EECPBMQueueIndex(long inTechTreeID)
{
    if (inTechTreeID < 0 || inTechTreeID >= gEpochCount)
        return gTechTree.GetEpochOf(inTechTreeID);   // DEVIATION: the epoch it is listed under
    return inTechTreeID;
}

// Tells whether a unit class cannot stand on a tile (EECPBuildManager.cpp, 0x46b0c8)
bool EECPBMCannotStandOn(const EETileLocation& inTile, EEUnitClass* inClass);

// CanBuildAt: the test of a site class's tiles (find_if 0x6c4bb, its operator() expanded): the tile's kind-2 continent
// is mContinent (provisional name)
struct EECPBMOnContinent {
    EECPBMOnContinent(unsigned short inContinent) : mContinent(inContinent) {}
    bool operator()(const U2DPoint<long>& inTile) const
        { return gContinentManager.GetContinent(inTile, kAIPathLandMass) == this->mContinent; }

    unsigned short mContinent;              // +0x00
};

// FUNCTION: EXE 0x4674c4
// Starts a queued building: walls go to the wall manager; else finds a site and builder and orders the
// build; returns whether the request is done (also for classes that may be skipped when no builder exists)
// NEAR (92): the tile local types (P1/P5)
bool EECPBuildManager::StartBuilding(EECPBuildRequest inRequest)
{
    std::vector<EEComplexUnit*> theWorkers;
    std::vector<EEUnit*> theUnused1;
    std::vector<EEUnit*> theUnused2;
    EETileCoordinate theTile(0, 0);
    std::vector<EEUnit*> theUnused3;
    EECPBuildManager* theThis = this;
    EEUnitClass* theClass = gUnitClassTable[inRequest.first];
    EECPUnitManager* theUnitManager = this->mManager->mUnitManager;
    long theClassID = inRequest.first;
    long theID = theClass != NULL ? theClass->mTechnology : 100000;
    long theIndex = EECPBMQueueIndex(theID);
    bool theResult = false;
    theTile.mX = inRequest.second.mX;
    theTile.mY = inRequest.second.mY;
    bool theHasTile = theTile.mX != 0 && theTile.mY != 0;
    if (theClass != NULL && theClass->mIsWall && !theClass->mIsTower) {
        if (theHasTile)
            this->mManager->mWallManager->BuildWall(inRequest.second, inRequest.second, theClassID, false);
        theResult = true;
    } else {
        this->mManager->mUnitManager->GetIdleCitizens(theWorkers);
        if (theWorkers.size() > 0) {
            EEComplexUnit* theWorker = NULL;
            if (theHasTile || this->FindSite(theClassID, theTile)) {
                EECPUnitManager* theManager = theThis->mManager->mUnitManager;
                theWorker = theManager->FindBuilderForTile(theTile, theClassID);
            }
            if (theWorker != NULL) {
                EEUnit* theTarget;
                if (theClassID == kUnitTypeFarm || theClassID == kUnitTypeRoboticFarm) {
                    RTSTileUnitNode* theNode = gWorld.mMap->GetTileAtLocation(theTile)->mUnits;
                    theTarget = NULL;
                    for (; theNode != NULL; theNode = theNode->mNext) {
                        if (theNode->mUnit != NULL && theNode->mUnit->mUnitClass->mUnitType == theClassID)
                            theTarget = theNode->mUnit;
                    }
                    if (theTarget == NULL) {
                        inRequest.second.mX = 0;
                        inRequest.second.mY = 0;
                        theThis->mQueues[theIndex].push_front(inRequest);
                    }
                } else
                    theTarget = EEMakeBuilding(theThis->mPlayer, theClassID, theTile.mX, theTile.mY);
                EEUGBuildRepair* theGoal = new EEUGBuildRepair(theWorker->GetPlayer(), theTarget, false);
                theWorker->ClearGoalQueue(0);
                theWorker->SetGoal(theGoal, 0, 0);
                theWorker->StartAction(kActionMoveToRepairSite);
                theWorker->mUnitClass->ActionChanged(theWorker);
                theResult = true;
            } else {
                bool theSpace = (gWorld.mMap->mMapCharacteristics & kRMMapWaterlessMap) == kRMMapWaterlessMap;
                theResult = theClassID == kUnitTypeTemple || theClassID == kUnitTypeUniversity || theClassID == kUnitTypeHospital || theClassID == kUnitTypeHouse
                    || theClassID == kUnitTypeFarm || theClassID == kUnitTypeRoboticFarm || theClassID == kUnitTypeGranary || theClassID == kUnitTypePriestTower
                    || (theClassID == kUnitTypeDock && theUnitManager->GetCount(0x24) > 0)
                    || (theClassID == kUnitTypeNavyYard && theUnitManager->GetCount(0x41) > 0)
                    || (theClassID == kUnitTypeDock && theSpace) || (theClassID == kUnitTypeNavyYard && theSpace)
                    || (theClassID == kUnitTypeAirport && theUnitManager->GetCount(0x42) > 0)
                    || (theClassID == kUnitTypeSpaceDock && theUnitManager->GetCount(0x2d8) > 0);
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x467f97
// Finds an airport site with room for 4 (else 3) runway pieces facing away from the town centre, rings 5..99
// around it, reachable and with no enemies near
bool EECPBuildManager::FindAirportSite(EETileCoordinate& outTile)
{
    std::vector<U2DPoint<long> > theTiles;
    bool theResult = false;
    U2DPoint<long>& theTownTile = this->mManager->mBuildManager->mTownCenterTile;
    EETileCoordinate theCenter;
    theCenter.mX = theTownTile.mX;
    theCenter.mY = theTownTile.mY;
    if (theCenter.mX != -10000 && theCenter.mY != -10000) {
        long theSize = gUnitClassTable[kUnitTypeAirport]->mTileSize;
        long theWallSize = gUnitClassTable[kUnitTypeAirportRunway]->mTileSize;
        long theLength = theSize + theWallSize * 4 + 2;
        long theOffset = -2 - theSize;
        for (long k = 4; k >= 3 && !theResult; k--) {
            for (long r = 5; r < 100 && !theResult; r++) {
                EEGetSquareRingTiles(theCenter.mX, theCenter.mY, r, theTiles);
                for (std::vector<U2DPoint<long> >::iterator it = theTiles.begin(); it != theTiles.end() && !theResult;
                    it++) {
                    long theX = it->mX;
                    long theY = it->mY;
                    if (gWorld.mMap->GetTileAtLocation(*it) == NULL
                        || !gContinentManager.AreConnected(gContinentManager.GetContinentAt(theCenter.GetX(), theCenter.GetY()),
                            gContinentManager.GetContinentAt(*it), this->mPlayer->GetCitizenPassability()))
                        continue;
                    switch (EEGetFacingQuarter(theX, theY)) {
                    case 0:
                        theResult = EEPlayerBlockTakes(this->mPlayer, 0x42, theX - 1, theY - 1, theSize + 2, theLength, 0);
                        break;
                    case 1:
                        theResult = EEPlayerBlockTakes(this->mPlayer, 0x42, theX - 1, theY - theOffset - theLength - 1, theSize + 2,
                            theLength, 0);
                        break;
                    case 2:
                        theResult = EEPlayerBlockTakes(this->mPlayer, 0x42, theX - 1, theY - 1, theLength, theSize + 2, 0);
                        break;
                    case 3:
                        theResult = EEPlayerBlockTakes(this->mPlayer, 0x42, theX - theOffset - theLength - 1, theY - 1, theLength,
                            theSize + 2, 0);
                        break;
                    }
                    if (!theResult)
                        continue;
                    theResult = !this->HasEnemyNear(theX, theY);
                    if (theResult) {
                        outTile.mX = it->mX;
                        outTile.mY = it->mY;
                    }
                }
            }
            theLength -= theWallSize;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x468c90
// Finds a space dock, turret or station site among space tiles away from units of its class; returns true
// without setting outTile when the site is buildable but no builder is found
// Class 0x302 searches the shore tiles of the town continents (nearest first) on planet maps, else the town continent's
// shore tiles near own units; others use mSpaceSites. 0x2d8 keeps 75 from its kind and uses EEIsSpaceDockSiteOpen
// (its tile moved by -1, -1)
bool EECPBuildManager::FindSpaceSite(long inUnitClass, long inSize, EETileCoordinate& outTile)
{
    bool theResult = false;
    std::vector<U2DPoint<long> >& theWater = this->mSpaceSites;
    if (theWater.size() == 0)
        return false;
    std::vector<U2DPoint<long> > theSites;
    if (inUnitClass == 0x302) {
        std::vector<U2DPoint<long> > theTiles;
        U2DPoint<long> theCenter;
        if ((gWorld.mMap->mMapCharacteristics & kRMMapPlanetsMap) == kRMMapPlanetsMap) {
            std::vector<std::pair<EEAIContinent*, EETown*> > theContinents;
            for (unsigned long i = 0; i < this->mPlayer->mTowns.size(); i++) {
                EETown* theTown = this->mPlayer->mTowns[i];
                if (theTown != NULL && theTown->mContinent != 0) {
                    EEAIContinent* theContinent = gContinentManager.GetContinentFromID(theTown->mContinent);
                    theContinents.push_back(std::pair<EEAIContinent*, EETown*>(theContinent, theTown));
                }
            }
            USort(theContinents.begin(), theContinents.end(),
                EETileDistanceLess(this->mTownCenterTile.mX, this->mTownCenterTile.GetY()));
            for (std::vector<std::pair<EEAIContinent*, EETown*> >::iterator it = theContinents.begin();
                it != theContinents.end(); it++) {
                theTiles = it->first->mShoreTiles;
                theCenter = it->second->mHull.GetCenter();
                USort(theTiles.begin(), theTiles.end(), EETileDistanceLess(theCenter.mX, theCenter.GetY()));
                theSites.insert(theSites.end(), theTiles.begin(), theTiles.end());
            }
        } else {
            theTiles = gContinentManager.GetContinentAt(this->mTownCenterTile.GetX(), this->mTownCenterTile.GetY())->mShoreTiles;
            USort(theTiles.begin(), theTiles.end(), EETileDistanceLess(this->mTownCenterTile.mX, this->mTownCenterTile.GetY()));
            std::vector<U2DPoint<long> > theOwn;
            for (EEUnit* theUnit = this->mPlayer->mFirstUnit; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
                if (theUnit->GetUnitClass()->mUnitType != kUnitTypeSpaceTurret)
                    theOwn.push_back(U2DPoint<long>(theUnit->GetTileX(), theUnit->GetTileY()));
            }
            for (unsigned long i = 0; i < theTiles.size(); i++) {
                theCenter = theTiles[i];
                USort(theOwn.begin(), theOwn.end(), EETileDistanceLess(theCenter.mX, theCenter.GetY()));
                if ((unsigned long)theCenter.DistanceToSquared(theOwn[0]) < 25)
                    theSites.push_back(theCenter);
            }
        }
    } else
        theSites = theWater;
    if (theSites.size() > 0) {
        std::vector<EEUnit*> theUnits;
        unsigned short theContinent = gContinentManager.GetContinent(this->mTownCenterTile, kAIPathLandMass);
        EECPUnitManager* theUnitManager = this->mManager->mUnitManager;
        unsigned long thePlayerID = this->mPlayer->mPlayerID;
        float theDistance;
        if (inUnitClass == 0x2d8)
            theDistance = 75.0f;
        else
            theDistance = (this->mPlayer->mUnitClassUpgrades[inUnitClass])->mRange
                * (this->mPlayer->mUnitClassUpgrades[inUnitClass])->mRange;
        EEGetPlayerUnitsOfType(inUnitClass, thePlayerID, theUnits);
        for (unsigned long i = 0, theCount = theSites.size(); i < theCount && !theResult; i++) {
            if (std::find_if(theUnits.begin(), theUnits.end(), EECPUnitWithinDistance(theSites[i], theDistance))
                != theUnits.end())
                continue;
            if (inUnitClass != 0x2d8)
                theResult = this->CanBuildAt(theContinent, inUnitClass, theSites[i], inSize, false, true,
                    this->mTownCenterTile.mX, this->mTownCenterTile.GetY());
            else
                theResult = EEIsSpaceDockSiteOpen(theSites[i].mX, theSites[i].GetY(), this->mPlayer);
            if (!theResult || theUnitManager->FindBuilderForTile(theSites[i], inUnitClass) == NULL)
                continue;
            outTile.mX = theSites[i].mX;
            outTile.mY = theSites[i].GetY();
            if (inUnitClass == 0x2d8) {
                outTile.mX--;
                outTile.mY--;
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x469ee0
// Finds a spot for another building of a unit's class in rings 3..1 around a random town centre that has
// none of that class within squared distance 16
bool EECPBuildManager::FindSpotNearTownCenter(EEUnit* inUnit, EETileCoordinate& outTile)
{
    bool theResult = false;
    U2DPoint<long> theTile;
    std::vector<EEUnit*> theCenters;
    EEGetPlayerUnitsOfType(kUnitTypeSettlement, this->GetPlayer()->GetPlayerID(), theCenters);
    EEGetPlayerUnitsOfType(kUnitTypeTownCenter, this->GetPlayer()->GetPlayerID(), theCenters);
    EEGetPlayerUnitsOfType(kUnitTypeCapitol, this->GetPlayer()->GetPlayerID(), theCenters);
    EEAIRandomShuffle(theCenters.begin(), theCenters.end());
    std::vector<EEUnit*> theSame;
    EEGetPlayerUnitsOfType(inUnit->GetUnitClass()->GetUnitType(), this->GetPlayer()->GetPlayerID(), theSame);
    theSame.erase(std::find(theSame.begin(), theSame.end(), inUnit));
    for (unsigned long i = 0; i < theCenters.size() && !theResult; i++) {
        theTile = U2DPoint<long>((theCenters[i])->GetTileX(), (theCenters[i])->GetTileY());
        if (std::find_if(theSame.begin(), theSame.end(), EECPUnitWithinDistance(theTile, 16.0f)) != theSame.end())
            continue;
        std::vector<U2DPoint<long> > theRing;
        EEMap* theMap = gWorld.GetMap();
        for (unsigned short r = 3; r > 0 && !theResult; r--) {
            EEGetSquareRingTiles(theTile.GetX(), theTile.GetY(), r, theRing);
            for (unsigned short k = 0; k < theRing.size() && !theResult; k++) {
                EETile* theMapTile = theMap->GetTile((theRing[k]).GetX(), (theRing[k]).GetY());
                if (theMapTile != NULL && inUnit->GetUnitClass()->mTerrainTypes[theMapTile->GetTerrainType()]) {
                    long theSize = inUnit->GetUnitClass()->GetTileSize();
                    if (EEPlayerBlockTakes(this->GetPlayer(), inUnit->GetUnitClass()->GetUnitType(), (theRing[k]).GetX(),
                        (theRing[k]).GetY(), theSize, theSize, 0)) {
                        outTile.mX = theRing[k].GetX();
                        outTile.mY = theRing[k].GetY();
                        theResult = true;
                    } else
                        theResult = false;
                } else
                    theResult = false;
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x46a228
// Finds a building site for a class by its kind (wonder, granary, dock, centre, airport, tower, production,
// anti-air, space) or, for farms, an unbuilt farm foundation; returns whether one was found
// NEAR (55): the switch layout, which depends on the tile parameter: the shared declaration takes a long*
// (EECPCivilizationManager.cpp), this definition a tile reference
bool EECPBuildManager::FindSite(long inUnitClass, EETileCoordinate& theTile)
{
    long theID = gUnitClassTable[inUnitClass] != NULL ? gUnitClassTable[inUnitClass]->GetTechnology() : 100000;
    EETechTreeNode* theNode = this->mPlayer->GetTechTree()->Get(theID);
    EEUnitClass* theClass = gUnitClassTable[inUnitClass];
    bool theResult = false;
    if (theClass == NULL)
        return theResult;
    if (theNode != NULL && theNode->mData->mKind == 4) {
        for (long theSize = 10; theSize != 0 && !theResult; theSize -= 2)
            theResult = this->FindWonderSite(inUnitClass, theSize, theTile);
        return theResult;
    }
    switch (inUnitClass) {
    case kUnitTypeGranary:
        return this->FindGranarySite(theTile);
    case kUnitTypeDock:
    case kUnitTypeNavyYard:
        return this->FindShoreSite(inUnitClass, theClass->GetTileSize(), theTile);
    case kUnitTypeTemple:
    case kUnitTypeSettlement:
    case kUnitTypeUniversity:
    case kUnitTypeHospital:
        return this->FindCenterSite(inUnitClass, theTile);
    case kUnitTypeAirport:
        return this->FindAirportSite(theTile);
    case kUnitTypeGuardTowerPaleo:
    case kUnitTypeTankObstacle:
    case kUnitTypeGuardTowerCopper:
    case kUnitTypeGuardTowerBronze:
    case kUnitTypeGuardTowerMiddle:
    case kUnitTypeGuardTowerImperial:
    case kUnitTypeGuardTowerWW1:
    case kUnitTypeGuardTowerDigital:
    case kUnitTypePriestTower:
    case kUnitTypeGuardTowerSpace:
        return this->FindTowerSite(inUnitClass, theClass->GetTileSize(), theTile);
    case kUnitTypeBarracks:
    case kUnitTypeArcheryRange:
    case kUnitTypeSiegeFactory:
    case kUnitTypeStable:
    case kUnitTypeMissileBase:
    case kUnitTypeTankFactory:
    case kUnitTypeCyberFactory:
    case kUnitTypeCyberLaboratory:
    case kUnitTypeCpMissileBase:
        return this->FindProductionSite(inUnitClass, theTile);
    case kUnitTypeAA10Gun88mm:
    case kUnitTypeAA13MissileTower:
    case kUnitTypeAA15MissileTower:
        return this->FindAntiAirSite(theTile);
    case kUnitTypeSpaceDock:
    case kUnitTypeSpaceTurret:
    case kUnitTypeOrbitalSpaceStation:
        return this->FindSpaceSite(inUnitClass, theClass->GetTileSize(), theTile);
    case kUnitTypeFarm:
    case kUnitTypeRoboticFarm:
        {
            for (EEUnit* theUnit = this->mPlayer->mFirstUnit; theUnit != NULL && !theResult;
                theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
                theResult = false;
                if (theUnit->mUnitClass->GetUnitType() != inUnitClass || theUnit->mComplexUnit->mIsBuilt
                    || theUnit->mComplexUnit->mHitPoints != 1)
                    continue;
                theTile.mX = theUnit->mComplexUnit->mTileX;
                theTile.mY = theUnit->mComplexUnit->mTileY;
                theResult = true;
            }
        }
        return theResult;
    }
    return theResult;
}

// FUNCTION: EXE 0x46a473
// Finds a spot for another building of a unit's class in ring 4 around a random dock (space dock for space
// buildings) that has none of that class within squared distance 25
bool EECPBuildManager::FindSpotNearDock(EEUnit* inUnit, EETileCoordinate& outTile)
{
    U2DPoint<long> theTile;
    bool theResult = false;
    std::vector<EEUnit*> theSame;
    EEGetPlayerUnitsOfType(inUnit->GetUnitClass()->GetUnitType(), this->GetPlayer()->GetPlayerID(), theSame);
    theSame.erase(std::find(theSame.begin(), theSame.end(), inUnit));
    long theCategory = inUnit->GetUnitClass()->GetCategory();
    std::vector<EEUnit*> theBuildings;
    EEGetPlayerUnitsOfType(theCategory == kUnitCategorySpaceBuilding ? 0x2d8 : 0x24, this->GetPlayer()->GetPlayerID(), theBuildings);
    EEAIRandomShuffle(theBuildings.begin(), theBuildings.end());
    for (std::vector<EEUnit*>::iterator it = theBuildings.begin(); it != theBuildings.end() && !theResult; it++) {
        theTile = U2DPoint<long>((*it)->GetTileX(), (*it)->GetTileY());
        if (std::find_if(theSame.begin(), theSame.end(), EECPUnitWithinDistance(theTile, 25.0f)) != theSame.end())
            continue;
        std::vector<U2DPoint<long> > theRing;
        EEMap* theMap = gWorld.GetMap();
        EEGetSquareRingTiles(theTile.GetX(), theTile.GetY(), 4, theRing);
        for (unsigned short k = 0; k < theRing.size() && !theResult; k++) {
            EETile* theMapTile = theMap->GetTile((theRing[k]).GetX(), (theRing[k]).GetY());
            if (theMapTile != NULL && inUnit->GetUnitClass()->mTerrainTypes[theMapTile->GetTerrainType()]) {
                long theSize = inUnit->GetUnitClass()->GetTileSize();
                if (EEPlayerBlockTakes(this->GetPlayer(), inUnit->GetUnitClass()->GetUnitType(), (theRing[k]).GetX(),
                    (theRing[k]).GetY(), theSize, theSize, 0)) {
                    outTile.mX = theRing[k].GetX();
                    outTile.mY = theRing[k].GetY();
                    theResult = true;
                } else
                    theResult = false;
            } else
                theResult = false;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x46a73b
// Reads the build queues, town centre tile and next update time from a saved game (older saves lack
// the last queue or the time); returns the first read error
long EECPBuildManager::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    long theResult = 0;
    U2DPoint<long> theTile;
    for (unsigned long i = 0; i < (unsigned long)EETechTree::GetSavedEpochCount(); i++) {
        if (theResult != 0)
            break;
        this->mQueues[EETechTree::GetSavedEpochNumber(i)].clear();
        if (inMajorVersion == 0 && inMinorVersion < 0xea && i == 14)
            continue;
        unsigned long theCount;
        theResult = inFile.Read(theCount);
        if (theResult != 0)
            continue;
        for (unsigned long j = 0; j < theCount && theResult == 0; j++) {
            unsigned long theClass;
            theResult = inFile.Read(theClass);
            if (theResult != 0)
                continue;
            theResult = theTile.Load(inFile);
            if (theResult == 0)
                this->mQueues[EETechTree::GetSavedEpochNumber(i)].push_back(EECPBuildRequest(theClass, theTile));
        }
    }
    if (theResult == 0)
        theResult = this->mTownCenterTile.Load(inFile);
    if ((inMajorVersion != 0 || inMinorVersion >= 0xdc) && theResult == 0)
        theResult = inFile.Read(this->mNextUpdateTime);
    return theResult;
}

// FUNCTION: EXE 0x46af0d
// Every 3 seconds starts the first buildable request of each epoch up to the current one (rotating ones
// not yet producible, dropping obsolete ones), cancels stalled builds and every 2 minutes reassigns builders
// Explicit zero request and staged tech-node lookup preserve the original 443-byte body.
void EECPBuildManager::Update(unsigned long inTime)
{
    EECPBuildRequest theRequest(0UL, U2DPoint<long>(0, 0));
    EETechTree* theTechTree = this->mPlayer->GetTechTree();
    long theEpoch = theTechTree->mCurrentEpoch;
    if (!this->mPlayer->mCanBuild || !(inTime > this->mNextUpdateTime))
        return;
    if (!this->mSiteTilesCollected) {
        this->CollectSiteTiles(2);
        this->CollectSiteTiles(4);
    }
    this->CancelStalledBuilds();
    for (long i = 0; i <= theEpoch; i++) {
        if (this->mQueues[i].size() <= 0)
            continue;
        theRequest = this->mQueues[i].front();
        long theID = gUnitClassTable[theRequest.first] != NULL ? gUnitClassTable[theRequest.first]->mTechnology
            : 100000;
        EETechTreeNode* theNode = theTechTree->Get(theID);
        if (theNode == NULL || !theNode->GetIsObsolete()) {
            if (this->mPlayer->CanProduceUnitType(theRequest.first, 0x20, NULL)) {
                this->mQueues[i].pop_front();
                if (this->StartBuilding(theRequest)) {
                    long theID2 = gUnitClassTable[theRequest.first] != NULL
                        ? gUnitClassTable[theRequest.first]->mTechnology : 100000;
                    EETechTreeNode* theNode2 = theTechTree->Get(theID2);
                    this->mManager->mResourceManager->RemoveCosts(theNode2, 1);
                } else
                    this->mQueues[i].push_back(theRequest);
                break;
            }
            this->mQueues[i].pop_front();
            this->mQueues[i].push_back(theRequest);
        } else
            this->mQueues[i].pop_front();
    }
    if (inTime > this->mNextBuilderCheckTime) {
        if (this->mNextBuilderCheckTime > 0)
            this->AssignBuilders();
        this->mNextBuilderCheckTime = inTime + 120000;
    }
    this->mNextUpdateTime = inTime + 3000;
}

// FUNCTION: EXE 0x46b0fb
// Tells whether a class can be built at a tile: free ground on the right (or reachable) continent, no enemies;
// strictly also no choke point, hill, bush, runway end, town centre, gate near and walkable ground around it
// inMargin adds a one-tile margin; the reachability test (civ power 0x30) starts at (inX, inY); site classes need
// a side or corner tile on inContinent. The border must be passable except one run (at least 3 tiles for site classes)
bool EECPBuildManager::CanBuildAt(unsigned short inContinent, long inUnitClass, EETileCoordinate& inTile, long inSize,
    bool inMargin, bool inStrict, long inX, long inY)
{
    std::vector<U2DPoint<long> > theTiles;
    U2DPoint<long> theCorner;
    unsigned long theCount = 0;
    long theX = inTile.GetX();
    long theY = inTile.GetY();
    bool theResult = EEPlayerBlockTakes(this->mPlayer, inUnitClass, inMargin ? theX - 1 : theX, inMargin ? theY - 1 : theY,
        inMargin ? inSize + 2 : inSize, inMargin ? inSize + 2 : inSize, 0);
    if (theResult) {
        if (!EECPIsSiteClass(inUnitClass) && inUnitClass != kUnitTypeAA10Gun88mm && inUnitClass != kUnitTypeAA13MissileTower && inUnitClass != kUnitTypeAA15MissileTower) {
            if (gCivPowersManager.HasPower(this->mPlayer, kCivPowerPathfinding) && (inX != -1 || inY != -1)) {
                unsigned short theID = gContinentManager.GetContinentID(inX, inY);
                EEAIContinent* theFrom = theID != 0 ? gContinentManager.GetContinentByID(theID) : NULL;
                if (theFrom != NULL)
                    theResult = gContinentManager.AreConnected(theFrom, gContinentManager.GetContinentAt(inTile.GetX(), inTile.GetY()),
                        this->mPlayer->GetCitizenPassability());
                else
                    theResult = gContinentManager.GetContinent(inTile, kAIPathLandMass) == inContinent;
            } else
                theResult = gContinentManager.GetContinent(inTile, kAIPathLandMass) == inContinent;
        }
    }
    if (theResult) {
        if (EECPIsSiteClass(inUnitClass)) {
            EEGetSideTiles(theX, theY, inSize, theTiles);
            theResult = std::find_if(theTiles.begin(), theTiles.end(), EECPBMOnContinent(inContinent)) != theTiles.end();
            if (!theResult) {
                EEGetCornerTiles(1, theX, theY, inSize, theTiles);
                theResult = std::find_if(theTiles.begin(), theTiles.end(), EECPBMOnContinent(inContinent))
                    != theTiles.end();
            }
        }
    }
    if (theResult) {
        theResult = !this->HasEnemyNear(theX, theY);
        if (theResult && inStrict) {
            bool theOpen;
            if (gWorld.GetMap() != NULL && ((gWorld.GetMap()->mMapCharacteristics & kRMMapIslandMap) == kRMMapIslandMap || (gWorld.GetMap()->mMapCharacteristics & kRMMapPlanetsMap) == kRMMapPlanetsMap))
                theOpen = true;
            else
                theOpen = false;
            if (!theOpen)
                theResult = gContinentManager.GetChokePointAt(inTile) == NULL;
            if (theResult) {
                theResult = gContinentManager.GetHillAt(inTile) == NULL;
                if (theResult) {
                    if (inUnitClass == kUnitTypeFarm || inUnitClass == kUnitTypeRoboticFarm)
                        theResult = EEGetTileUnitOfType(inTile, kUnitTypeResForageBush) == NULL;
                    if (theResult) {
                        if (this->mManager->mUnitManager->GetCount(0x42) > 0)
                            theResult = !this->IsNearAirportEnd(theX, theY, inSize, 2.0f);
                        if (theResult) {
                            if (!EECPIsSiteClass(inUnitClass))
                                theResult = !this->HasTownCenterNear(theX, theY, 3.0f);
                            if (theResult) {
                                if (!theOpen)
                                    theResult = !this->HasGateNear(theX, theY, 4.0f);
                                if (theResult && inUnitClass != kUnitTypeGranary && inUnitClass != kUnitTypeFarm && inUnitClass != kUnitTypeRoboticFarm
                                    && inUnitClass != kUnitTypeAA10Gun88mm && inUnitClass != kUnitTypeAA13MissileTower && inUnitClass != kUnitTypeAA15MissileTower) {
                                    long i;
                                    theTiles.clear();
                                    theCorner.mY = inTile.GetY() - 1;
                                    theCorner.mX = inTile.GetX() - 1;
                                    theTiles.push_back(theCorner);
                                    for (i = 0; i < inSize + 1; i++) {
                                        theCorner.mY++;
                                        theTiles.push_back(theCorner);
                                    }
                                    for (i = 0; i < inSize + 1; i++) {
                                        theCorner.mX++;
                                        theTiles.push_back(theCorner);
                                    }
                                    for (i = 0; i < inSize + 1; i++) {
                                        theCorner.mY--;
                                        theTiles.push_back(theCorner);
                                    }
                                    for (i = 0; i < inSize; i++) {
                                        theCorner.mX--;
                                        theTiles.push_back(theCorner);
                                    }
                                    EEUnitClass* theClass;
                                    if (inUnitClass == kUnitTypeDock || inUnitClass == kUnitTypeNavyYard)
                                        theClass = gUnitClassTable[kUnitTypeS02FishingBoatStone];
                                    else if (inUnitClass == kUnitTypeSpaceDock || inUnitClass == kUnitTypeSpaceTurret || inUnitClass == kUnitTypeOrbitalSpaceStation)
                                        theClass = gUnitClassTable[kUnitTypeSp15SpaceTransport];
                                    else
                                        theClass = gUnitClassTable[kUnitTypeCitizen];
                                    unsigned long j;
                                    for (j = 0; EECPBMCannotStandOn(*theTiles.begin(), theClass) && j < theTiles.size();
                                        j++) {
                                        theCorner.mX = theTiles.begin()->GetX();
                                        theCorner.mY = theTiles.begin()->GetY();
                                        theTiles.erase(theTiles.begin());
                                        theTiles.push_back(theCorner);
                                    }
                                    for (j = 0; !EECPBMCannotStandOn(*theTiles.begin(), theClass) && j < theTiles.size();
                                        j++) {
                                        theCorner.mX = theTiles.begin()->GetX();
                                        theCorner.mY = theTiles.begin()->GetY();
                                        theTiles.erase(theTiles.begin());
                                        theTiles.push_back(theCorner);
                                    }
                                    std::vector<U2DPoint<long> >::iterator it;
                                    for (it = theTiles.begin(); it != theTiles.end();) {
                                        if (!EECPBMCannotStandOn(*it, theClass))
                                            break;
                                        it = theTiles.erase(it);
                                        if (EECPIsSiteClass(inUnitClass))
                                            theCount++;
                                    }
                                    if (EECPIsSiteClass(inUnitClass))
                                        theResult = theCount >= 3;
                                    for (it = theTiles.begin(); it != theTiles.end() && theResult; it++)
                                        theResult = !EECPBMCannotStandOn(*it, theClass);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x46b6b2
// Tells whether a class is built on a shore or space site (dock, navy yard, space dock and two space classes)
bool EECPIsSiteClass(long inUnitClass)
{
    return inUnitClass == 0x24 || inUnitClass == 0x41 || inUnitClass == 0x2d8 || inUnitClass == 0x302
        || inUnitClass == 0x31f;
}
