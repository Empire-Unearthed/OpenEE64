// Art of Conquest's functions of Empire Earth/AI Thread/EECPResearchManager.cpp (the switch between the two games:
// tools/game_switch.py): the fifteenth epoch queue of old saved games, and the buildings the cheapest research leaves
// out or must find a site for.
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
#include "ee/EEEvent.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPResourceManager.h"
#include "ee/EECPUnitManager.h"
#include "ee/EECPResearchManager.h"
#include "ee/EEAIRandom.h"

// Orders ResearchCheapest's {cost, id} entries by cost (an empty predicate: the sort COMDATs 0x8b582.. compare .first only,
// and pass a dword of garbage for it) (provisional name)
struct EECPRMEntryLess {
    bool operator()(const std::pair<long, long>& inFirst, const std::pair<long, long>& inSecond) const
    {
        return inFirst.first < inSecond.first;
    }
};

// FUNCTION: EXE 0x48a5c5
// Reads the candidates, the per-epoch queues (techs that make units are dropped; 14 epochs before version 0.234),
// the next research time, the epoch and the enabled flag; returns the first read error
long EECPResearchManager::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    this->mTechTree = this->mPlayer->mTechnologies;
    long theID;
    unsigned long theCount;
    unsigned long i;
    long theResult = inFile.Read(theCount);
    if (theResult == kErrorOK) {
        this->mCandidates.clear();
        for (i = 0; i < theCount && theResult == kErrorOK; i++) {
            theResult = inFile.Read(theID);
            if (theResult != kErrorOK)
                continue;
            EETechTreeNode* theNode = this->mTechTree->Get(theID);
            if (theNode != NULL && !theNode->mData->mMakesUnit)
                this->mCandidates.push_back(theID);
        }
    }
    if (theResult == kErrorOK) {
        for (i = 0; i < EETechTree::GetSavedEpochCount() && theResult == kErrorOK; i++) {
            if (inMajorVersion == 0 && inMinorVersion < 0xea && i == 14)
                continue;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                this->mEpochIDs[EETechTree::GetSavedEpochNumber(i)].clear();
                for (unsigned long j = 0; j < theCount && theResult == kErrorOK; j++) {
                    theResult = inFile.Read(theID);
                    if (theResult != kErrorOK)
                        continue;
                    EETechTreeNode* theNode = this->mTechTree->Get(theID);
                    if (theNode != NULL && !theNode->mData->mMakesUnit)
                        this->mEpochIDs[EETechTree::GetSavedEpochNumber(i)].push_back(theID);
                }
            }
        }
    }
    if (theResult == kErrorOK)
        theResult = inFile.Read(this->mNextTime);
    if (theResult == kErrorOK)
        theResult = inFile.Read(this->mEpoch);
    this->mEpoch = EETechTree::GetSavedEpochNumber(this->mEpoch);   // DEVIATION: saved by its stable id
    if (theResult == kErrorOK)
        theResult = inFile.Read(this->mEnabled);
    return theResult;
}

// FUNCTION: EXE 0x48a91e
// Builds inCount unit-making techs that can be sited, cheapest affordable first (repeating the list if short);
// with none, adds inCount to the next epoch's SOL count (a null epoch at the last epoch)
void EECPResearchManager::ResearchCheapest(unsigned long inCount)
{
    std::vector<long> theIDs;
    std::vector<long> theChosen;
    std::vector<std::pair<long, long> > theEntries;
    bool theB = false;
    EETileCoordinate theArg;
    theArg.mX = 0;
    theArg.mY = 0;
    long theTotal;
    for (long i = this->mEpoch; i >= 0; i--)
        this->mTechTree->GetEpochNodeIDs(i, theIDs);
    unsigned long theCount;
    unsigned long j;
    for (j = 0, theCount = theIDs.size(); j < theCount; j++) {
        EETechTreeNode* theNode = this->mTechTree->Get(theIDs[j]);
        long theClass = theNode->mData->mUnitClass;
        switch (theClass) {
        case kUnitTypeTownCenter:
        case kUnitTypeCapitol:
        case kUnitTypeFarm:
        case kUnitTypeSettlement:
        case kUnitTypeGranary:
        case kUnitTypeRoboticFarm:
            continue;
        case kUnitTypeDock:
        case kUnitTypeNavyYard:
            if ((gWorld.GetMap()->mMapCharacteristics & kRMMapWaterlessMap) == kRMMapWaterlessMap)
                continue;
            break;
        }
        if (theClass != -1 && theNode->mData->mCountsTowardEpoch && theNode->mData->mMakesUnit && theNode->mData->mKind != 4
            && theNode->mData->mKind != 6 && this->CanAfford(theNode, theTotal)
            && this->mManager->GetBuildManager()->FindSite(theNode->mData->mUnitClass, theArg))
            theEntries.push_back(std::make_pair(theTotal, theIDs[j]));
    }
    if (theEntries.empty()) {
        unsigned long theSize;
        unsigned long k;
        for (k = 0, theSize = theIDs.size(); k < theSize; k++) {
            EETechTreeNode* theNode = this->mTechTree->Get(theIDs[k]);
            long theClass = theNode->mData->mUnitClass;
            switch (theClass) {
            case kUnitTypeTownCenter:
            case kUnitTypeCapitol:
            case kUnitTypeFarm:
            case kUnitTypeSettlement:
            case kUnitTypeGranary:
            case kUnitTypeRoboticFarm:
                continue;
            case kUnitTypeDock:
            case kUnitTypeNavyYard:
                if ((gWorld.GetMap()->mMapCharacteristics & kRMMapWaterlessMap) == kRMMapWaterlessMap)
                    continue;
                break;
            }
            if (theClass != -1 && theNode->mData->mCountsTowardEpoch && theNode->mData->mMakesUnit && theNode->mData->mKind != 4
                && theNode->mData->mKind != 6 && this->mManager->GetBuildManager()->FindSite(theClass, theArg))
                theEntries.push_back(std::make_pair(0L, theIDs[k]));
        }
    }
    if (theEntries.empty()) {
        EETechTreeEpoch* theEpoch = NULL;
        long theNext = this->mTechTree->mCurrentEpoch + 1;
        if (theNext >= 0 && theNext < gEpochCount)
            theEpoch = &this->mTechTree->mEpochs[theNext];
        // in the last epoch there is no next one to credit
        for (unsigned long n = 0; theEpoch != NULL && n < inCount; n++)
            theEpoch->AddSOL();
    } else {
        USort(theEntries.begin(), theEntries.end(), EECPRMEntryLess());
        theTotal = theEntries[0].first;
        unsigned long theNumEntries;
        unsigned long m;
        for (m = 0, theNumEntries = theEntries.size(); m < theNumEntries && theChosen.size() < inCount; m++) {
            EETechTreeNode* theNode = this->mTechTree->Get(theEntries[m].second);
            if (!theNode->mIsResearched && gUnitClassTable[theNode->mData->mUnitClass] != NULL)
                theChosen.push_back(theEntries[m].second);
        }
        for (m = 0; theChosen.size() < inCount; ) {
            theChosen.push_back(theEntries[m++].second);
            theB = true;
            if (m >= theEntries.size())
                m = 0;
        }
        for (j = 0, theCount = theChosen.size(); j < theCount; j++) {
            EETechTreeNode* theNode = this->mTechTree->Get(theChosen[j]);
            if (theNode->mData->mMakesUnit) {
                long theClass = theNode->mData->mUnitClass;
                if (gUnitClassTable[theClass]->IsLandBuilding())
                    this->mManager->GetBuildManager()->QueueBuilding(theClass, theB, 0);
                else
                    this->mManager->GetUnitManager()->RequestUnits(theClass, 1, 0, 0);
            } else
                this->Research(theChosen[j]);
        }
    }
}
