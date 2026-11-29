// Art of Conquest's functions of Empire Earth/AI Thread/EECPUnitManager.cpp (tools/game_switch.py): the builder for a
// site class, the fifteenth epoch's requests of old saved games, requests for upgradable docks and on planet maps, and
// production by units with cargo room.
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

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEAreaUtilities.h"
#include "lle/U2DPoint.h"
#include "lle/U2DRectangle.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGBuildRepair.h"
#include "ee/EEUGGather.h"
#include "ee/EEPPatrolGroup.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEAIArea.h"
#include "ee/EETown.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEArtificialIntelligence.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPUnitRequirement.h"
#include "ee/EECPCombatStrategy.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EECPPersonnel.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPBuildManager.h"
#include "ee/EECPResourceManager.h"
#include "ee/EECPCombatManager.h"
#include "ee/EECPUMGatherUnitsScreenBase.h"
#include "ee/EECPUnitManager.h"
#include "ee/EEAIFOUnitsToKillScoringBase.h"
#include "ee/EEAIFOSubGroupFilter.h"
#include <EEAIFunctionObjects.h>

// The sort predicate of RequestUnits (COMDAT 0x97008, called out of line by the sort COMDATs): the classes by the summed
// costs +0x24..+0x34 of their tech tree nodes, the cheaper first (provisional name)
struct EECPUMCostLess {
    EECPUMCostLess(EETechTree* inTree) : mTree(inTree) {}
    bool operator()(long inFirst, long inSecond) const
    {
        long theFirstCost = 0;
        long theSecondCost = 0;
        EETechTreeNode* theFirst = this->mTree->Get(gUnitClassTable[inFirst] != NULL ? gUnitClassTable[inFirst]->mTechnology : 100000);
        EETechTreeNode* theSecond = this->mTree->Get(gUnitClassTable[inSecond] != NULL ? gUnitClassTable[inSecond]->mTechnology : 100000);
        for (long i = 2; i < 7; i++) {
            theFirstCost += theFirst->mData->mCosts[i];
            theSecondCost += theSecond->mData->mCosts[i];
        }
        return theFirstCost < theSecondCost;
    }
    EETechTree* mTree;
};

// The sort predicate of StartProduction (inlined into the sort COMDATs 0x96bf1..): the units by their queue length
// (provisional name)
struct EECPUMQueueLess {
    bool operator()(EEComplexUnit* inFirst, EEComplexUnit* inSecond) const
        { return inFirst->GetBuildQueueSize() < inSecond->GetBuildQueueSize(); }
};

// FUNCTION: EXE 0x49462f
// Reads the requests per epoch (epoch 14 only from version 0.234 on), waiting counts and flags, dropping invalid
// requests; returns the first read error
long EECPUnitManager::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    long theResult = 0;
    unsigned long theCount;
    unsigned long i;
    unsigned long j;
    EECPUMRequest theRequest;
    unsigned long theClass;
    unsigned long theValue;
    for (i = 0; i < EETechTree::GetSavedEpochCount(); i++) {
        if (theResult != 0)
            return theResult;
        if (inMajorVersion == 0 && inMinorVersion < 0xea && i == 14)
            continue;
        theResult = inFile.Read(theCount);
        if (theResult != 0)
            continue;
        this->mRequests[EETechTree::GetSavedEpochNumber(i)].clear();
        for (j = 0; j < theCount; j++) {
            if (theResult != 0)
                break;
            theResult = inFile.Read(theRequest.mUnitClass);
            if (theResult != 0 || (theResult = inFile.Read(theRequest.mCount)) != 0 ||
                (theResult = inFile.Read(theRequest.mContinent)) != 0 ||
                (theResult = inFile.Read(theRequest.mTownID)) != 0)
                continue;
            EEUnitClass* theUnitClass = gUnitClassTable[theRequest.mUnitClass];
            long theID = theUnitClass != NULL ? theUnitClass->mTechnology : 100000;
            if (theID != kTechNone && theUnitClass != NULL && theRequest.mCount < 300)
                this->mRequests[EETechTree::GetSavedEpochNumber(i)].push_back(theRequest);
        }
    }
    if (theResult != 0 || (theResult = inFile.Read(theCount)) != 0)
        return theResult;
    this->mWaitingCounts.clear();
    for (i = 0; i < theCount; i++) {
        if (theResult != 0)
            return theResult;
        theResult = inFile.Read(theClass);
        if (theResult == 0 && (theResult = inFile.Read(theValue)) == 0)
            this->mWaitingCounts[theClass] = theValue;
    }
    if (theResult == 0 && (theResult = inFile.Read(this->mNumWaiting)) == 0)
        theResult = inFile.Read(this->mProductionEnabled);
    return theResult;
}

// FUNCTION: EXE 0x4948e6
// Files a request for units of a class under its epoch (or adds to an existing one) and adds their cost to the
// needs; a new request first needs a producing building, else it requests the cheapest available one
void EECPUnitManager::RequestUnits(long inUnitClass, long inCount, long inTownID, unsigned short inContinent)
{
    long theClass;
    EEUnitClass* theUnitClass;
    bool theFront;
    std::vector<long> theClasses;
    bool theDone = false;
    EECPUMRequest theRequest;
    EEMap* theMap = gWorld.mMap;
    theRequest.mUnitClass = inUnitClass;
    theRequest.mCount = inCount;
    theRequest.mContinent = inContinent;
    theRequest.mTownID = inTownID;
    EETechTree* theTree = this->mPlayer->mTechnologies;
    long theID = gUnitClassTable[inUnitClass] != NULL ? gUnitClassTable[inUnitClass]->mTechnology : 100000;
    long theIndex;
    if (theID >= kTechEpochPrehistoric && theID < gEpochCount)
        theIndex = theID;
    else
        theIndex = gTechTree.GetEpochOf(theID);   // DEVIATION: the epoch it is listed under
    EETechTreeNode* theNode = theTree->Get(theID);
    unsigned long i;
    bool theFound = false;
    std::deque<EECPUMRequest>& theRequests = this->mRequests[theIndex];
    unsigned long theSize = theRequests.size();
    for (i = 0; i < theSize; i++) {
        if (theFound)
            return;
        if (theRequests[i].mUnitClass == inUnitClass) {
            this->mManager->GetResourceManager()->AddCosts(theNode, inCount);
            theRequests[i].mCount += inCount;
            this->mWaitingCounts[inUnitClass] += inCount;
            this->mNumWaiting += inCount;
            theFound = true;
        }
    }
    if (theFound)
        return;
    for (i = 0; i < theNode->GetNumUnitClasses(); i++) {
        theClass = theNode->GetUnitClass(i);
        if (this->GetCount(theClass)) {
            theUnitClass = gUnitClassTable[theClass];
            if (theUnitClass == NULL || (theUnitClass->mCategory != kUnitCategoryNavalBuilding && theUnitClass->mCategory != kUnitCategorySpaceBuilding) ||
                theUnitClass->mAirTrafficType == 0)
                theDone = true;
            else
                theDone = EEAIFindUpgradableUnit(theClass, this->mPlayer) != NULL;
            if (theDone)
                goto add;
            break;
        }
        if (theClass != 0x23 && theClass != 0x29) {
            if (theTree->Get(gUnitClassTable[theClass] != NULL ? gUnitClassTable[theClass]->mTechnology : 100000))
                theClasses.push_back(theClass);
        }
    }
    if (theClasses.size() > 0) {
        USort(theClasses.begin(), theClasses.end(), EECPUMCostLess(theTree));
        for (i = 0; i < theClasses.size(); i++) {
            theClass = *(theClasses.begin() + i);
            EETechTreeNode* theOther =
                theTree->Get(gUnitClassTable[theClass] != NULL ? gUnitClassTable[theClass]->mTechnology : 100000);
            if (theOther && theOther->GetIsAvailable()) {
                if (theMap != NULL && ((theMap->mMapCharacteristics & kRMMapIslandMap) == kRMMapIslandMap || (theMap->mMapCharacteristics & kRMMapPlanetsMap) == kRMMapPlanetsMap) &&
                    theClass == this->mManager->ChooseTransportClass())
                    theFront = true;
                else
                    theFront = false;
                if (gUnitClassTable[theClass]->IsLandBuilding())
                    this->mManager->GetBuildManager()->QueueBuilding(theClass, 0, theFront);
                else
                    this->RequestUnits(theClass, 1, 0, 0);
                theDone = true;
            }
        }
        if (theDone) {
        add:
            this->mManager->GetResourceManager()->AddCosts(theNode, inCount);
            theRequests.push_back(theRequest);
            this->mWaitingCounts[inUnitClass] += inCount;
            this->mNumWaiting += inCount;
        }
    }
}

// FUNCTION: EXE 0x494f42
// Queues a request's units round-robin at the least busy built producers in its town, on its continent or else on
// the continent with the most; returns true and the count started
bool EECPUnitManager::StartProduction(EECPUMRequest& inRequest, long& outMade)
{
    std::vector<EEComplexUnit*> theUnits;
    std::vector<EEComplexUnit*> theCandidates;
    std::map<unsigned short, unsigned long> theCounts;
    std::deque<EEComplexUnit*>::iterator it;
    long theClass = inRequest.mUnitClass;
    long theID = gUnitClassTable[theClass] != NULL ? gUnitClassTable[theClass]->mTechnology : 100000;
    unsigned long theCount = inRequest.mCount;
    bool theResult = false;
    unsigned long theMade = 0;
    EETechTreeNode* theNode = this->mPlayer->mTechnologies->Get(theID);
    unsigned long i;
    for (i = 0; i < theNode->mData->mUnitClasses.size(); i++) {
        long theUnitClass = theNode->GetUnitClass(i);
        std::deque<EEComplexUnit*>* theClassUnits;
        if (!gUnitClassTable[theUnitClass]->IsBuilding() || (theClassUnits = this->GetUnits(theUnitClass)) == NULL)
            continue;
        for (it = theClassUnits->begin(); !(it == theClassUnits->end()); ++it) {
            EEComplexUnit* theUnit = *it;
            if (theUnit->mIsBuilt)
                theUnits.push_back(theUnit);
        }
    }
    if (inRequest.mTownID == 0) {
        if (inRequest.mContinent != 0) {
            for (i = 0; i < theUnits.size(); i++) {
                EEAIContinent* theContinent = gContinentManager.GetContinentAt(theUnits[i]);
                if (theContinent && theContinent->mID == inRequest.mContinent)
                    theCandidates.push_back(theUnits[i]);
            }
        }
    } else {
        for (i = 0; i < theUnits.size(); i++) {
            EETown* theSite = (theUnits[i])->FindNearestTown();
            if (theSite && theSite->mTownID == inRequest.mTownID)
                theCandidates.push_back(theUnits[i]);
        }
    }
    if (theCandidates.size() == 0) {
        for (i = 0; i < theUnits.size(); i++) {
            EEAIContinent* theContinent = gContinentManager.GetContinentAt(theUnits[i]);
            if (theContinent)
                theCounts[theContinent->mID] = theCounts[theContinent->mID] + 1;
        }
        unsigned short theBest = 0;
        unsigned long theMost = 0;
        for (std::map<unsigned short, unsigned long>::iterator theEntry = theCounts.begin(); theEntry != theCounts.end();
             ++theEntry) {
            if (theBest == 0 || theMost < theEntry->second) {
                theBest = theEntry->first;
                theMost = theEntry->second;
            }
        }
        for (i = 0; i < theUnits.size(); i++) {
            EEAIContinent* theContinent = gContinentManager.GetContinentAt(theUnits[i]);
            if (theContinent && theContinent->mID == theBest)
                theCandidates.push_back(theUnits[i]);
        }
    }
    if (theCandidates.size() > 0) {
        if (!(*theCandidates.begin())->GetUnitClass()->IsLandBuilding()) {
            std::vector<EEComplexUnit*> theFree;
            std::vector<EEComplexUnit*>::iterator p;
            for (p = theCandidates.begin(); p != theCandidates.end(); p++)
                if ((*p)->mCargoRoom != 0)
                    theFree.push_back(*p);
            theCandidates.clear();
            for (p = theFree.begin(); p != theFree.end(); p++)
                theCandidates.push_back(*p);
        }
        USort(theCandidates.begin(), theCandidates.end(), EECPUMQueueLess());
        long j = 0;
        theMade = theCount;
        for (; theCount != 0; theCount--) {
            theCandidates[j]->QueueResearch(theID, false);
            j++;
            if (j == (long)theCandidates.size())
                j = 0;
        }
        theResult = true;
        if (theMade <= this->mWaitingCounts[theClass])
            this->mWaitingCounts[theClass] -= theMade;
        if ((long)theMade <= this->mNumWaiting)
            this->mNumWaiting -= theMade;
        this->mNumInProduction += theMade;
    }
    outMade = theMade;
    return theResult;
}
