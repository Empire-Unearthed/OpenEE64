// Art of Conquest's functions of Empire Earth/AI Thread/EECPResourceManager.cpp (tools/game_switch.py): the robotic
// farm among the farms.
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
#include "lle/USingleton.h"
#include "lle/U2DPoint.h"
#include "lle/U2DRectangle.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EECPUnitTileDistanceLess.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIForest.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGGather.h"
#include "ee/EEUGBuildRepair.h"
#include "ee/EEUGLoadContainer.h"
#include "ee/EEUGLoadGarrison.h"
#include "ee/EEUGLoadTransport.h"
#include "ee/EEUGUnloadTransport.h"
#include "ee/UReferenceContainer.h"
#include "ee/EEUCBasicCitizen.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPBuildManager.h"
#include "ee/EECPResourceManager.h"
#include "ee/EECPResourceCenter.h"
#include "ee/EECPUnitManager.h"
#include "ee/EECPCombatManager.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EECPPersonnel.h"
#include "ee/EEWheel.h"
#include "ee/EEUGAttackUnit.h"

// The units within a distance of a tile (FindFish's find_if: COMDATs 0x921d0/0x921f7) (provisional name)
struct EECPRMUnitWithin : public EETileDistanceLess {
    EECPRMUnitWithin(const EETileCoordinate& inCenter, float inDistance) : EETileDistanceLess(inCenter), mDistance(inDistance) {}
    bool operator()(EEUnit* inUnit) const
    {
        EETileDistanceLess theTile(inUnit->mTileX, inUnit->mTileY);
        return (float)theTile.DistanceSquared(this->mCenter) <= this->mDistance;
    }
    float mDistance;
};

// NEAR: block order and register choice (the resource loop: the original tests 2, 3, then >3 and lays the bodies out in reverse)
// FUNCTION: EXE 0x48eecf
// Sends idle citizens and boats to food, wood, stone, gold and iron up to each resource's wanted gatherer
// count, requesting fishing boats and ferries as needed; the rest go to AssignIdleGatherers/AssignIdleBoats
void EECPResourceManager::AssignGatherers()
{
    std::vector<EEComplexUnit*> theFound;
    std::vector<EEComplexUnit*> theMoved;
    std::vector<EEComplexUnit*> theStranded;
    std::deque<EEComplexUnit*> theIdle;
    std::deque<EEComplexUnit*> theBoats;
    std::deque<EEComplexUnit*>::iterator it;
    EEComplexUnit* theUnit;
    EEComputerPlayer* thePlayer = this->mManager->mPlayer;
    unsigned long theLimit = thePlayer->mMiningLimit;
    unsigned short theTownContinent = 0;
    bool theAcross;
    EEMap* theMap = gWorld.GetMap();
    if (theMap != NULL && ((theMap->mMapCharacteristics & kRMMapIslandMap) == kRMMapIslandMap || (theMap->mMapCharacteristics & kRMMapPlanetsMap) == kRMMapPlanetsMap)) {
        U2DPoint<long> theTown = this->mManager->mBuildManager->mTownCenterTile;
        theAcross = true;
        if (theTown.GetX() != -10000)
            theTownContinent = gContinentManager.GetContinentID(theTown.GetX(), theTown.GetY());
    } else
        theAcross = false;

    for (it = this->mGatherers[0].begin(); it != this->mGatherers[0].end(); ++it) {
        theUnit = *it;
        EEUGAttackUnit* theAttack = dynamic_cast<EEUGAttackUnit*>(theUnit->GetLoadGoal());
        EEUGGather* theGather = dynamic_cast<EEUGGather*>(theUnit->GetLoadGoal());
        if ((theGather != NULL && theGather->mResource != NULL)
            || (theAttack != NULL && theAttack->mTarget->GetUnitClass()->GetFamily() == kUnitFamilyAnimal))
            theMoved.push_back(theUnit);
    }
    unsigned long i;
    for (i = 0; i < theMoved.size(); i++) {
        this->RemoveGatherer(theMoved[i]);
        this->AddGatherer(theMoved[i], theMoved[i]->GetResourceType());
    }

    unsigned long j;
    for (j = 0; j < 7; j++) {
        for (it = this->mGatherers[j].begin(); it != this->mGatherers[j].end(); ++it) {
            theUnit = *it;
            EEUnitGoal* theGoal = theUnit->GetLoadGoal();
            EEUGGather* theGather = dynamic_cast<EEUGGather*>(theGoal);
            if (theUnit->GetIsDisabled() || theUnit->mIsDetachedFromAI)
                continue;
            if (theUnit->GetUnitClass()->GetCategory() == kUnitCategoryNavalCitizen) {
                if (j == 0)
                    theBoats.push_back(theUnit);
            } else if (theUnit->mCitizenBuildQueue.size() == 0 && theUnit->GetHitPoints() > 0 && theUnit->GetTileX() != -10000
                       && theUnit->GetTileY() != -10000
                       && (theGoal == NULL || (theGather != NULL && theGather->mWaiting && theUnit->mCurrentPhysicsAction != 0)))
                theIdle.push_back(theUnit);
        }
    }

    if (theIdle.size() > 0) {
        unsigned long theResource;
        for (theResource = 2; theResource < 7; theResource++) {
            if (this->mWantedGatherers[theResource] <= this->mGatherers[theResource].size())
                continue;
            unsigned long theWanted = this->mWantedGatherers[theResource] - this->mGatherers[theResource].size();
            if (theResource == 2 && theWanted > 0 && thePlayer->mUsesFishing && theBoats.size() < 8
                && gPhysics->mGameTime >= this->mNextFishingBoatTime) {
                this->mManager->mUnitManager->RequestFishingBoats(1);
                this->mNextFishingBoatTime = gPhysics->mGameTime + 30000;
            }
            if (theWanted >= theIdle.size() + theBoats.size())
                theWanted = theIdle.size() + theBoats.size();
            if (theWanted > 0 || (thePlayer->IsIslandExpansionDue() && (theResource == 4 || theResource == 5 || theResource == 6))) {
                switch (theResource) {
                case 2: {
                    EEUnit* theTarget = this->FindFarm(true, true, theIdle.size() > 0 ? theIdle.front() : NULL);
                    if (theTarget != NULL) {
                        unsigned long theCount = theWanted < theIdle.size() ? theWanted : theIdle.size();
                        while (theCount > 0) {
                            if (gWorld.GetResourceUsers(theTarget) < theLimit) {
                                theUnit = theIdle.front();
                                theIdle.pop_front();
                                this->SendToGather(theUnit, theTarget, NULL);
                                theWanted--;
                                theCount--;
                            } else {
                                theTarget = this->FindFarm(true, true, theIdle.size() > 0 ? theIdle.front() : NULL);
                                if (theTarget == NULL)
                                    break;
                            }
                        }
                    }
                    if (theWanted > 0) {
                        this->GetIdleFarms(theWanted < theIdle.size() ? theWanted : theIdle.size(), theFound);
                        unsigned long k;
                        for (k = 0; k < theFound.size(); k++) {
                            theUnit = theIdle.front();
                            theIdle.pop_front();
                            this->SendToGather(theUnit, theFound[k], NULL);
                            theWanted--;
                        }
                        if (theWanted > 0) {
                            this->FindMines(theWanted < theIdle.size() ? theWanted : theIdle.size(), true, theFound);
                            unsigned long theFoundCount;
                            for (k = 0, theFoundCount = theFound.size(); k < theFoundCount; k++) {
                                theUnit = theIdle.front();
                                EETileCoordinate theUnitTile;
                                theUnitTile.mX = theUnit->GetTileX();
                                theUnitTile.mY = theUnit->GetTileY();
                                EETileCoordinate theFoundTile;
                                theFoundTile.mX = theFound[k]->GetTileX();
                                theFoundTile.mY = theFound[k]->GetTileY();
                                unsigned short theFoundContinent = gContinentManager.GetContinent(theFoundTile, kAIPathLandMass);
                                if (gContinentManager.GetContinent(theUnitTile, kAIPathLandMass) != theFoundContinent)
                                    continue;
                                theIdle.pop_front();
                                this->SendToGather(theUnit, theFound[k], NULL);
                                theWanted--;
                            }
                            if (theWanted > 0) {
                                theTarget = this->FindFarm(false, true, theIdle.size() > 0 ? theIdle.front() : NULL);
                                if (theTarget != NULL) {
                                    unsigned long theCount = theWanted < theIdle.size() ? theWanted : theIdle.size();
                                    while (theCount > 0) {
                                        if (gWorld.GetResourceUsers(theTarget) < theLimit) {
                                            theUnit = theIdle.front();
                                            theIdle.pop_front();
                                            this->SendToGather(theUnit, theTarget, NULL);
                                            theWanted--;
                                            theCount--;
                                        } else {
                                            theTarget = this->FindFarm(false, true, theIdle.size() > 0 ? theIdle.front() : NULL);
                                            if (theTarget == NULL)
                                                break;
                                        }
                                    }
                                }
                                if (theWanted > 0) {
                                    theTarget = this->FindFarm(false, false, theIdle.size() > 0 ? theIdle.front() : NULL);
                                    if (theTarget != NULL) {
                                        unsigned long theCount = theWanted < theIdle.size() ? theWanted : theIdle.size();
                                        while (theCount > 0) {
                                            if (gWorld.GetResourceUsers(theTarget) < theLimit) {
                                                theUnit = theIdle.front();
                                                theIdle.pop_front();
                                                this->SendToGather(theUnit, theTarget, NULL);
                                                theWanted--;
                                                theCount--;
                                            } else {
                                                theTarget = this->FindFarm(false, false, theIdle.size() > 0 ? theIdle.front() : NULL);
                                                if (theTarget == NULL)
                                                    break;
                                            }
                                        }
                                    }
                                    if (theWanted > 0) {
                                        this->FindMines(theWanted < theIdle.size() ? theWanted : theIdle.size(), false, theFound);
                                        for (k = 0, theFoundCount = theFound.size(); k < theFoundCount; k++) {
                                            theUnit = theIdle.front();
                                            EETileCoordinate theUnitTile;
                                            theUnitTile.mX = theUnit->GetTileX();
                                            theUnitTile.mY = theUnit->GetTileY();
                                            EETileCoordinate theFoundTile;
                                            theFoundTile.mX = theFound[k]->GetTileX();
                                            theFoundTile.mY = theFound[k]->GetTileY();
                                            unsigned short theFoundContinent = gContinentManager.GetContinent(theFoundTile, kAIPathLandMass);
                                            if (gContinentManager.GetContinent(theUnitTile, kAIPathLandMass) == theFoundContinent) {
                                                theIdle.pop_front();
                                                this->SendToGather(theUnit, theFound[k], NULL);
                                                theWanted--;
                                            }
                                        }
                                        if (theWanted > 0) {
                                            if (!thePlayer->mUsesFishing && thePlayer->CanProduceUnitType(kUnitTypeFarm, 0x20, NULL)) {
                                                this->GetUnfinishedFarms(theWanted < theIdle.size() ? theWanted : theIdle.size(), theFound);
                                                for (k = 0; k < theFound.size(); k++) {
                                                    theUnit = theIdle.front();
                                                    theIdle.pop_front();
                                                    theUnit->SetGoal(new EEUGBuildRepair(thePlayer, theFound[k], true), 0, 0);
                                                    theUnit->StartAction(kActionMoveToRepairSite);
                                                    theUnit->GetUnitClass()->ActionChanged(theUnit);
                                                    theWanted--;
                                                }
                                            }
                                            if (theWanted > 0 && thePlayer->mUsesFishing) {
                                                if (this->mWantedGatherers[theResource] - this->mGatherers[theResource].size() > theBoats.size()
                                                    && theBoats.size() < 8 && gPhysics->mGameTime >= this->mNextFishingBoatTime) {
                                                    this->mManager->mUnitManager->RequestFishingBoats(1);
                                                    this->mNextFishingBoatTime = gPhysics->mGameTime + 30000;
                                                }
                                                unsigned long theBoatCount = theBoats.size();
                                                for (k = 0; k < theBoatCount; k++) {
                                                    theUnit = theBoats.front();
                                                    EEUnit* theShore = this->FindNearestDock(theUnit);
                                                    if (theShore == NULL)
                                                        break;
                                                    EEUnit* theFish = this->FindFish(theShore);
                                                    if (theFish == NULL)
                                                        break;
                                                    theBoats.pop_front();
                                                    this->SendToGather(theUnit, theFish, NULL);
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
                case 3: {
                    EEUnit* theTarget = this->FindForestTarget(theWanted, theIdle.size() > 0 ? theIdle.front() : NULL);
                    if (theTarget != NULL) {
                        unsigned long theCount = theWanted < theIdle.size() ? theWanted : theIdle.size();
                        while (theCount > 0 && theIdle.size() > 0) {
                            theUnit = theIdle.front();
                            theIdle.pop_front();
                            this->SendToGather(theUnit, theTarget, NULL);
                            theCount--;
                        }
                    }
                    break;
                }
                default:
                    if (theResource > 3 && theResource < 7) {
                        EEUnit* theTarget = this->FindResourceTarget(theResource, theIdle.size() > 0 ? theIdle.front() : NULL, true);
                        if (theTarget != NULL) {
                            unsigned long theCount = theWanted < theIdle.size() ? theWanted : theIdle.size();
                            while (theCount > 0) {
                                if (gWorld.GetResourceUsers(theTarget) < theLimit) {
                                    theUnit = theIdle.front();
                                    theIdle.pop_front();
                                    this->SendToGather(theUnit, theTarget, NULL);
                                    theWanted--;
                                    theCount--;
                                } else {
                                    theTarget = this->FindResourceTarget(theResource, theIdle.size() > 0 ? theIdle.front() : NULL, true);
                                    if (theTarget == NULL)
                                        break;
                                }
                            }
                        }
                        if ((theWanted > 0 || thePlayer->IsIslandExpansionDue()) && theAcross) {
                            EEUnit* theFar = this->FindResourceTarget(theResource, NULL, true);
                            if (theFar != NULL) {
                                while (theIdle.size() > 0) {
                                    theUnit = theIdle.front();
                                    theIdle.pop_front();
                                    if (gContinentManager.AreConnectedFromIDs(theTownContinent, gContinentManager.GetContinentID(theUnit),
                                            this->mManager->mPlayer->GetCitizenPassability())
                                        && !gContinentManager.AreConnected(gContinentManager.GetContinentAt(theFar),
                                            gContinentManager.GetContinentAt(theUnit), this->mManager->mPlayer->GetCitizenPassability()))
                                        theStranded.push_back(theUnit);
                                }
                                if (theStranded.size() != 0)
                                    this->RequestFerry(theStranded, theFar);
                            }
                        }
                    }
                    break;
                }
            }
        }
        if (theIdle.size() > 0)
            this->AssignIdleGatherers(theIdle);
    }
    if (theBoats.size() > 0)
        this->AssignIdleBoats(theBoats);
}

// FUNCTION: EXE 0x48fd38
// Orders a gatherer far from its drop site to build a settlement near its resource when allowed and no other
// settlement or town center is queued or near; returns true if it did
bool EECPResourceManager::BuildSettlementFor(EEComplexUnit* inUnit)
{
    U2DPoint<float> theSpot(0.0f, 0.0f);
    EETileDistanceLess theSite(0, 0);
    EEUGGather* theGoal = dynamic_cast<EEUGGather*>(inUnit->GetLoadGoal());
    EEUCBasicCitizen* theClass = dynamic_cast<EEUCBasicCitizen*>(inUnit->GetUnitClass());
    EEComputerPlayer* thePlayer = this->mManager->mPlayer;
    long theRadius = thePlayer->mDropOffDistance;
    long theRange = theRadius * theRadius;
    bool theResult = false;
    EESelectedGroup* theGroup = thePlayer->mActiveGroup;
    if (theGroup != NULL && theGroup->GetNumUnits() > 0)
        theGroup->Clear();
    if (thePlayer->mCanBuild && this->mSettlementsEnabled && thePlayer->CanProduceUnitType(kUnitTypeSettlement, 0x20, NULL)) {
        EEUnit* theResource = theGoal->mResource;
        EEUnit* theStorage = theGoal->mStorage;
        if (theResource != NULL
            && (theStorage == NULL || static_cast<EEComplexUnit*>(theStorage)->DistanceSquaredToUnit(theResource) > (float)theRange)) {
            theResult = theGoal->FindUnfinishedFarm(inUnit) == NULL;
            if (theResult) {
                EEUnit* theNearest = theClass->FindStorage(inUnit, true);
                if (theNearest != NULL
                    && static_cast<EEComplexUnit*>(theNearest)->DistanceSquaredToUnit(theResource) <= (float)theRange) {
                    if (inUnit->GetUnitClass()->mCategory != kUnitCategoryLandCitizen)
                        return false;
                    long theFlags = this->mManager->mPlayer->GetCitizenPassability();
                    unsigned short theFirst = gContinentManager.GetContinentID(theNearest);
                    unsigned short theSecond = gContinentManager.GetContinentID(inUnit);
                    if (gContinentManager.AreConnected(gContinentManager.GetContinentByID(theSecond),
                                                  gContinentManager.mContinents[theFirst], theFlags))
                        return false;
                }
                theResult = !this->IsSettlementQueued(theResource->mResourceType);
                if (theResult) {
                    if (theResource->mResourceType == kResourceWood) {
                        EEAIForest* theForest = gContinentManager.GetForestAt(theResource);
                        if (theForest == NULL || theForest->mTiles.Size() < 5)
                            theResult = false;
                    }
                    if (theResult) {
                        long theKind = theResource->GetUnitClass()->mFamily;
                        theResult = theKind != kUnitFamilyAnimal;
                        if (theResult) {
                            if (theResource->mResourceType != kResourceWood && theKind != kUnitFamilyAnimal) {
                                EECPResourceCenter* theCenter = thePlayer->GetResourceCenterOf(theResource);
                                if (theCenter == NULL || !theCenter->FindBuildSite(kUnitTypeSettlement, theSite.mCenter))
                                    return false;
                                EETileCoordinate theTile;
                                theTile.mX = theResource->mTileX;
                                theTile.mY = theResource->mTileY;
                                theResult = theSite.DistanceSquared(theTile) <= theRange;
                            } else {
                                theResult = theClass->FindWoodSite(inUnit, 0x2b, theSpot);
                                if (!theResult)
                                    return theResult;
                                long theY = UMFloor(theSpot.GetY());
                                long theX = UMFloor(theSpot.mX);
                                theSite.mCenter.mX = theX;
                                theSite.mCenter.mY = theY;
                                EETileCoordinate theTile;
                                theTile.mX = theResource->mTileX;
                                theTile.mY = theResource->mTileY;
                                theResult = theSite.DistanceSquared(theTile) <= theRange;
                            }
                            if (theResult) {
                                theResult = !this->mManager->mBuildManager->HasTownCenterNear(theSite.mCenter.mX, theSite.mCenter.GetY(),
                                                                               (float)theRadius * 0.75f);
                                if (theResult) {
                                    EEUnit* theTarget = EEMakeBuilding(thePlayer, 0x2b, theSite.mCenter.mX, theSite.mCenter.GetY());
                                    inUnit->SetGoal(new EEUGBuildRepair(thePlayer, theTarget, false), 1, 0);
                                    inUnit->StartAction(kActionMoveToRepairSite);
                                    inUnit->GetUnitClass()->ActionChanged(inUnit);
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

// FUNCTION: EXE 0x490458
// Collects up to a count of live, unthreatened animals on the town's continent within near or far range of a
// town center
void EECPResourceManager::FindMines(unsigned long inCount, bool inNear, std::vector<EEComplexUnit*>& outUnits)
{
    long theRadius = this->GetManager()->GetPlayer()->GetDropOffDistance();
    outUnits.clear();
    long theRange = inNear ? theRadius * theRadius * 4 : theRadius * theRadius * 36;
    EETileCoordinate theCenter;
    theCenter.SetX(this->GetManager()->GetBuildManager()->mTownCenterTile.GetX());
    theCenter.SetY(this->GetManager()->GetBuildManager()->mTownCenterTile.GetY());
    bool theHaveCenter;
    if (theCenter.GetX() != -10000 && theCenter.GetY() != -10000)
        theHaveCenter = true;
    else
        theHaveCenter = false;
    unsigned long theFound = 0;
    for (unsigned long i = 0; theFound < inCount && i < this->mMines.size(); i++) {
        EEComplexUnit* theMine = this->GetMinesAt(i);
        bool theSame;
        if (theHaveCenter) {
            EEComputerPlayer* thePlayer = this->GetManager()->GetPlayer();
            long theY = theMine->GetTileY();
            long theX = theMine->GetTileX();
            unsigned short theCenterID = gContinentManager.GetContinentID(theCenter.GetX(), theCenter.GetY());
            long theFlags = thePlayer->GetCitizenPassability();
            theSame = gContinentManager.AreConnectedFromIDs(theCenterID, gContinentManager.GetContinentID(theX, theY), theFlags);
        } else
            theSame = true;
        if (!theSame || !theMine->GetIsValid() || !(theMine->GetResourceAmount() > 0) || !(theMine->GetHitPoints() > 0))
            continue;
        bool theFree = !this->GetManager()->GetBuildManager()->HasEnemyNear(theMine->GetTileX(), theMine->GetTileY());
        if (!theFree)
            continue;
        EEComplexUnit* theCenterUnit = this->FindNearestTownCenter(theMine);
        if (theCenterUnit != NULL && theCenterUnit->DistanceSquaredTo(theMine) < (float)theRange) {
            outUnits.push_back(this->GetMinesAt(i));
            theFound++;
        }
    }
}

// FUNCTION: EXE 0x490602
// Returns the first forage bush of a resource center that is reachable, not crowded, unthreatened and in range
// of the town center; stops at the first bush that is not visible
EEUnit* EECPResourceManager::FindFarm(bool inNeedsDropSite, bool inNear, EEComplexUnit* inUnit)
{
    EETileDistanceLess theTile(0, 0);
    EEComputerPlayer* thePlayer = this->mManager->mPlayer;
    long theRadius = thePlayer->mDropOffDistance;
    unsigned long theLimit = thePlayer->mMiningLimit;
    EETileDistanceLess theCenter(this->mManager->mBuildManager->mTownCenterTile);
    EEUnit* theResult = NULL;
    long theRange = inNear ? theRadius * theRadius * 4 : theRadius * theRadius * 36;
    if (inNear && (theCenter.mCenter.mX == -10000 || theCenter.mCenter.mY == -10000))
        return theResult;
    for (unsigned long i = 0; i < thePlayer->GetNumResourceCenters(); i++) {
        EECPResourceCenter* theCenterObject = thePlayer->GetResourceCenter(i);
        EEUnit* theUnit = theCenterObject->FindResourceUnit(2);
        if (theUnit == NULL || theUnit->GetUnitClass()->GetUnitType() != kUnitTypeResForageBush)
            continue;
        if (inUnit != NULL) {
            EETileCoordinate theUnitTile;
            theUnitTile.mX = theUnit->GetTileX();
            theUnitTile.mY = theUnit->GetTileY();
            EETileCoordinate theOtherTile;
            theOtherTile.mX = inUnit->GetTileX();
            theOtherTile.mY = inUnit->GetTileY();
            if (gContinentManager.GetContinent(theOtherTile, kAIPathLandMass) != gContinentManager.GetContinent(theUnitTile, kAIPathLandMass))
                continue;
        } else {
            EEComputerPlayer* theOwner = this->mManager->mPlayer;
            long theY = theUnit->GetTileY();
            long theX = theUnit->GetTileX();
            unsigned short theCenterID = gContinentManager.GetContinentID(theCenter.mCenter.mX, theCenter.mCenter.mY);
            long theFlags = theOwner->GetCitizenPassability();
            if (!gContinentManager.AreConnectedFromIDs(theCenterID, gContinentManager.GetContinentID(theX, theY), theFlags))
                continue;
        }
        if (!static_cast<EETile*>(theUnit->GetRTSTile())->IsVisibleTo(thePlayer))
            break;
        if (gWorld.GetResourceUsers(theUnit) >= theLimit)
            continue;
        theTile.mCenter.mX = theUnit->GetTileX();
        theTile.mCenter.mY = theUnit->GetTileY();
        if (theUnit->GetResourceAmount() <= 0 || theUnit->GetRTSTile()->GetTerrainType() == kTerrainDeepWater)
            continue;
        if (inNeedsDropSite && theCenterObject->mUnit == NULL)
            continue;
        if (this->mManager->mBuildManager->HasEnemyNear(theUnit->GetTileX(), theUnit->GetTileY()))
            continue;
        if (theTile.DistanceSquared(theCenter.mCenter) < theRange) {
            theResult = theUnit;
            break;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x4909d7
// Collects up to a count of the player's farms that are not yet built
void EECPResourceManager::GetUnfinishedFarms(long inMax, std::vector<EEComplexUnit*>& outUnits)
{
    std::deque<EEComplexUnit*>::iterator it;
    long theCount = 0;
    outUnits.clear();
    EEComputerPlayer* thePlayer = this->mManager->mPlayer;
    EECPUnitManager* theUnitManager = this->mManager->mUnitManager;
    std::deque<EEComplexUnit*>* theUnits = theUnitManager->GetUnits(EEGetFarmType(thePlayer));
    if (theUnits == NULL)
        return;
    for (it = theUnits->begin(); it != theUnits->end() && theCount < inMax; ++it) {
        EEComplexUnit* theUnit = *it;
        if (!theUnit->mComplexUnit->mIsBuilt) {
            outUnits.push_back(theUnit);
            theCount++;
        }
    }
}

// FUNCTION: EXE 0x490af3
// Returns a tree in the nearest reachable forest to the town center (single-tree forests only for fewer than 8
// gatherers); NULL without a town center
EEUnit* EECPResourceManager::FindForestTarget(long inCount, EEComplexUnit* inUnit)
{
    EETileCoordinate theTile;
    theTile.mX = 0;
    theTile.mY = 0;
    U2DPoint<long> theCenter;
    theCenter = U2DPoint<long>(this->mManager->mBuildManager->mTownCenterTile.mX, this->mManager->mBuildManager->mTownCenterTile.mY);
    EEUnit* theResult = NULL;
    if (theCenter.mX == -10000 || theCenter.mY == -10000)
        return theResult;
    for (unsigned long i = 0; i < this->mForests.size() && theResult == NULL; i++) {
        EEAIForest* theForest = gContinentManager.mForests[this->mForests[i]];
        if (theForest == NULL)
            continue;
        if (inUnit != NULL) {
            unsigned short theContinent = theForest->mContinentID;
            if (!gContinentManager.AreConnectedByID(gContinentManager.GetContinentID(inUnit), theContinent,
                                           this->mManager->mPlayer->GetCitizenPassability()))
                continue;
        }
        if (theForest->mTiles.Size() == 1) {
            if (inCount < 8) {
                U2DPoint<long> thePoint = theForest->GetClosestPoint(theCenter);
                theTile.mX = thePoint.mX;
                theTile.mY = thePoint.mY;
                EEMapTile* theMapTile = gWorld.mMap->GetTile(theTile.mX, theTile.mY);
                if (theMapTile != NULL) {
                    for (RTSTileUnitNode* theNode = theMapTile->mUnits; theNode != NULL && theResult == NULL; theNode = theNode->mNext) {
                        EEUnit* theUnit = theNode->mUnit;
                        if (theUnit != NULL && theUnit->GetUnitClass()->mResourceType == kResourceWood)
                            theResult = theUnit;
                    }
                    if (theResult != NULL)
                        continue;
                }
            }
        }
        if (!(theForest->mTiles.Size() > 1))
            continue;
        U2DPoint<long> thePoint = theForest->GetClosestPoint(theCenter);
        theTile.mX = thePoint.mX;
        theTile.mY = thePoint.mY;
        EETile* theMapTile = gWorld.mMap->GetTileAtLocation(*(EETileLocation*)&theTile);
        if (theMapTile == NULL)
            continue;
        for (RTSTileUnitNode* theNode = theMapTile->mUnits; theNode != NULL && theResult == NULL; theNode = theNode->mNext) {
            EEUnit* theUnit = theNode->mUnit;
            if (theUnit != NULL && theUnit->GetUnitClass()->mResourceType == kResourceWood)
                theResult = theUnit;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x490cb5
// Returns a resource unit of a type from the resource centers (forwards or backwards) that is visible, not
// crowded, unthreatened, away from other players' areas and reachable from the unit
EEUnit* EECPResourceManager::FindResourceTarget(long inResource, EEComplexUnit* inUnit, bool inBackwards)
{
    EETileDistanceLess theTile(0, 0);
    EEComputerPlayer* thePlayer = this->mManager->mPlayer;
    EECPBuildManager* theBuildManager = this->mManager->mBuildManager;
    unsigned long theLimit = thePlayer->mMiningLimit;
    EEUnit* theResult = NULL;
    unsigned long theCount = thePlayer->GetNumResourceCenters();
    if (theCount <= 0)
        return theResult;
    unsigned long i = inBackwards ? theCount - 1 : 0;
    while (true) {
        EECPResourceCenter* theCenter = thePlayer->GetResourceCenter(i);
        bool theOK = false;
        if (theCenter != NULL && theCenter->mIsActive) {
            EEUnit* theUnit = theCenter->FindResourceUnit(inResource);
            if (theUnit != NULL && static_cast<EETile*>(theUnit->mTile)->IsVisibleTo(thePlayer) && gWorld.GetResourceUsers(theUnit) < theLimit
                && theUnit->mResourceAmount > 0 && theUnit->mTile->mTerrainType != kTerrainDeepWater) {
                theOK = !theBuildManager->HasEnemyNear(theUnit->GetTileX(), theUnit->GetTileY());
                if (theOK) {
                    EEPlayer** thePlayers = gWorld.mPlayers;
                    for (unsigned long j = 0; j < gWorld.mNumPlayers && theOK; j++, thePlayers++) {
                        EEPlayer* theOther = *thePlayers;
                        if (theOther == thePlayer || theOther->mEnemies[thePlayer->mPlayerID] != 0)
                            continue;
                        EETileCoordinate theUnitTile;
                        theUnitTile.mX = theUnit->GetTileX();
                        theUnitTile.mY = theUnit->GetTileY();
                        EEAIArea* theArea = theOther->GetNearestArea(theUnitTile, true);
                        if (theArea == NULL)
                            continue;
                        U2DPoint<long> theFrom(theUnit->GetTileX(), theUnit->GetTileY());
                        U2DPoint<long> theClosest = theArea->GetClosestHullPoint(theFrom);
                        theTile.mCenter.mX = theClosest.mX;
                        theTile.mCenter.mY = theClosest.mY;
                        EETileCoordinate theTo;
                        theTo.mX = theUnit->GetTileX();
                        theTo.mY = theUnit->GetTileY();
                        long theDistance = theTile.DistanceSquared(theTo);
                        if ((float)theDistance > 100.0f)
                            theOK = true;
                        else
                            theOK = false;
                    }
                    if (theOK) {
                        if (inUnit == NULL)
                            return theUnit;
                        if (gContinentManager.AreConnected(gContinentManager.GetContinentAt(theUnit),
                                                      gContinentManager.GetContinentAt(inUnit),
                                                      this->mManager->mPlayer->GetCitizenPassability()))
                            return theUnit;
                    }
                }
            }
        }
        if (inBackwards) {
            if (i == 0)
                break;
            i--;
        } else {
            i++;
            if (i == theCount)
                break;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x4912be
// Sends a unit on the same land mass to gather a resource (new or retargeted gather goal) and files it under
// that resource
void EECPResourceManager::SendToGather(EEComplexUnit* inUnit, EEUnit* inResource, EEUnit* inStorage)
{
    long theFlags = this->mManager->mPlayer->GetCitizenPassability();
    unsigned short theResourceContinent = gContinentManager.GetContinentID(inResource);
    unsigned short theUnitContinent = gContinentManager.GetContinentID(inUnit);
    bool theOK = gContinentManager.AreConnectedFromIDs(theUnitContinent, theResourceContinent, theFlags);
    if (!theOK)
        return;
    EEUnitAction* theCommand = inUnit->mCommand;
    if (theCommand != NULL && theCommand->mType == kActionIdle) {
        if (inResource->GetResourceType() != inUnit->GetResourceType())
            inUnit->SetResourceAmount(0);
        EEUnitGoal* theGoal = new EEUGGather(inResource, inStorage, true);
        inUnit->ClearGoalQueue(0);
        inUnit->SetGoal(theGoal, 0, 0);
    } else if (inUnit->IsGathering()) {
        EEUGGather* theGoal = static_cast<EEUGGather*>(inUnit->GetLoadGoal());
        inUnit->SetResourceAmount(0);
        inUnit->SetGatheredResource(NULL);
        theGoal->SetResource(inResource);
        theGoal->SetStorage(inStorage);
    } else {
        EEUGGather* theGoal = dynamic_cast<EEUGGather*>(inUnit->GetLoadGoal());
        if (theGoal != NULL) {
            if (inResource->GetResourceType() != inUnit->GetResourceType())
                inUnit->SetResourceAmount(0);
            inUnit->SetGatheredResource(NULL);
            theGoal->SetResource(inResource);
            theGoal->SetStorage(inStorage);
        } else
            theOK = false;
    }
    if (!theOK)
        return;
    inUnit->SetResourceType(inResource->GetResourceType());
    inUnit->StartAction(kActionMoveToWaitingArea);
    inUnit->GetUnitClass()->ActionChanged(inUnit);
    this->RemoveGatherer(inUnit);
    this->AddGatherer(inUnit, inResource->GetResourceType());
}
