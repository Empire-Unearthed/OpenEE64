// Art of Conquest's functions of Empire Earth/AI Thread/EECPCivilizationManager.cpp (the switch between the two games:
// tools/game_switch.py): the civilization manager counts space docks, space turrets and priest towers, knows the space
// epoch and planets maps, and tests reachability where Empire Earth compares continents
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
#include "ee/EEAIContinentManager.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGLoadContainer.h"
#include "ee/EEUGLoadGarrison.h"
#include "ee/EEUGBuildRepair.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEWheel.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPResourceManager.h"
#include "ee/EECPWallManager.h"
#include "ee/EECPResourceCenter.h"
#include "ee/EECPUnitManager.h"
#include "ee/EECPResearchManager.h"
#include "ee/EECPBehavior.h"

// RepairBuildings's worker test (16 bytes passed by value to find_if; its operator() 0x71796 closes the unit among the sort
// COMDATs, after its first user find_if 0x7176f) (provisional name; DEVIATION (AoC as a mod): not Empire Earth's
// EECPCMSameContinent, whose 8 bytes and inline test are another struct's: its own name, so that the mod's module takes
// this one with RepairBuildings)
struct EECPCMConnectedContinent {
    EECPCMConnectedContinent(const EETileCoordinate& inTile, long inFlags, bool inConnected);
    bool operator()(EEComplexUnit* inUnit);

    EETileCoordinate mTile;                 // +0x00
    long mFlags;                            // +0x08
    bool mConnected;                        // +0x0c
};

static const float kCMRepairHealthRatio = 0.8f;   // 0x43c060 (a unit-local const: not the pooled 0.8f)

// FUNCTION: EXE 0x46e917
// Creates the civilization manager with its resource, build, unit, research and wall managers; building counts
// start at zero, units-per-building and maximum counts come from the player's AI settings
EECPCivilizationManager::EECPCivilizationManager(EEComputerPlayer* inPlayer)
    : mNextSpaceDockSiteTime(0)
{
    this->mPlayer = inPlayer;
    this->mResourceManager = new EECPResourceManager(this);
    this->mBuildManager = new EECPBuildManager(this);
    this->mUnitManager = new EECPUnitManager(this);
    this->mResearchManager = new EECPResearchManager(this);
    this->mWallManager = new EECPWallManager(this);
    this->mUnitCounts[kUnitTypeBarracks] = 0;
    this->mUnitCounts[kUnitTypeArcheryRange] = 0;
    this->mUnitCounts[kUnitTypeStable] = 0;
    this->mUnitCounts[kUnitTypeDock] = 0;
    this->mUnitCounts[kUnitTypeSiegeFactory] = 0;
    this->mUnitCounts[kUnitTypeNavyYard] = 0;
    this->mUnitCounts[kUnitTypeAirport] = 0;
    this->mUnitCounts[kUnitTypeCyberFactory] = 0;
    this->mUnitCounts[kUnitTypeUniversity] = 0;
    this->mUnitCounts[kUnitTypeTemple] = 0;
    this->mUnitCounts[kUnitTypeHospital] = 0;
    this->mUnitCounts[kUnitTypeFarm] = 0;
    this->mUnitCounts[kUnitTypeCyberLaboratory] = 0;
    this->mUnitCounts[kUnitTypeGuardTowerPaleo] = 0;
    this->mUnitCounts[kUnitTypeTankFactory] = 0;
    this->mUnitCounts[kUnitTypeAA10Gun88mm] = 0;
    this->mUnitCounts[kUnitTypeSpaceDock] = 0;
    this->mUnitCounts[kUnitTypeSpaceTurret] = 0;
    this->mUnitCounts[kUnitTypePriestTower] = 0;
    this->mUnitsPer[kUnitTypeBarracks] = this->GetPlayer()->GetUnitsPerBarracks();
    this->mUnitsPer[kUnitTypeArcheryRange] = this->GetPlayer()->GetUnitsPerArcheryRange();
    this->mUnitsPer[kUnitTypeStable] = this->GetPlayer()->GetUnitsPerStable();
    this->mUnitsPer[kUnitTypeDock] = this->GetPlayer()->GetUnitsPerDock();
    this->mUnitsPer[kUnitTypeSiegeFactory] = this->GetPlayer()->GetUnitsPerSiegeFactory();
    this->mUnitsPer[kUnitTypeNavyYard] = this->GetPlayer()->GetUnitsPerNavalYard();
    this->mUnitsPer[kUnitTypeAirport] = this->GetPlayer()->GetUnitsPerAirport();
    this->mUnitsPer[kUnitTypeCyberFactory] = this->GetPlayer()->GetUnitsPerCyberFactory();
    this->mUnitsPer[kUnitTypeUniversity] = this->GetPlayer()->GetUnitsPerUniversity();
    this->mUnitsPer[kUnitTypeTemple] = this->GetPlayer()->GetUnitsPerTemple();
    this->mUnitsPer[kUnitTypeHospital] = this->GetPlayer()->GetUnitsPerHospital();
    this->mUnitsPer[kUnitTypeFarm] = this->GetPlayer()->GetUnitsPerGranary();
    this->mUnitsPer[kUnitTypeCyberLaboratory] = this->GetPlayer()->GetUnitsPerCyberLab();
    this->mUnitsPer[kUnitTypeGuardTowerPaleo] = this->GetPlayer()->GetUnitsPerTower();
    this->mUnitsPer[kUnitTypeTankFactory] = this->GetPlayer()->GetUnitsPerTankFactory();
    this->mUnitsPer[kUnitTypeAA10Gun88mm] = this->GetPlayer()->GetUnitsPerAntiAirBuilding();
    this->mUnitsPer[kUnitTypeSpaceDock] = this->GetPlayer()->GetUnitsPerSpaceDock();
    this->mUnitsPer[kUnitTypeSpaceTurret] = this->GetPlayer()->GetUnitsPerTower();
    this->mUnitsPer[kUnitTypePriestTower] = 0xc;
    this->mMaxCounts[kUnitTypeBarracks] = this->GetPlayer()->GetBarracksMax();
    this->mMaxCounts[kUnitTypeArcheryRange] = this->GetPlayer()->GetArcheryRangeMax();
    this->mMaxCounts[kUnitTypeStable] = this->GetPlayer()->GetStableMax();
    this->mMaxCounts[kUnitTypeDock] = this->GetPlayer()->GetDockMax();
    this->mMaxCounts[kUnitTypeSiegeFactory] = this->GetPlayer()->GetSiegeFactoryMax();
    this->mMaxCounts[kUnitTypeNavyYard] = this->GetPlayer()->GetNavalYardMax();
    this->mMaxCounts[kUnitTypeAirport] = this->GetPlayer()->GetAirportMax();
    this->mMaxCounts[kUnitTypeCyberFactory] = this->GetPlayer()->GetCyberFactoryMax();
    this->mMaxCounts[kUnitTypeUniversity] = this->GetPlayer()->GetUniversityMax();
    this->mMaxCounts[kUnitTypeTemple] = this->GetPlayer()->GetTempleMax();
    this->mMaxCounts[kUnitTypeHospital] = this->GetPlayer()->GetHospitalMax();
    this->mMaxCounts[kUnitTypeFarm] = this->GetPlayer()->GetGranaryMax();
    this->mMaxCounts[kUnitTypeCyberLaboratory] = this->GetPlayer()->GetCyberLabMax();
    this->mMaxCounts[kUnitTypeGuardTowerPaleo] = this->GetPlayer()->GetTowerMax();
    this->mMaxCounts[kUnitTypeTankFactory] = this->GetPlayer()->GetTankFactoryMax();
    this->mMaxCounts[kUnitTypeAA10Gun88mm] = this->GetPlayer()->GetAntiAirMax();
    this->mMaxCounts[kUnitTypeSpaceDock] = this->GetPlayer()->GetSpaceDockMax();
    this->mMaxCounts[kUnitTypeSpaceTurret] = this->GetPlayer()->GetTowerMax();
    this->mMaxCounts[kUnitTypePriestTower] = 0x10;
    this->mFirstUpdateDone = false;
    this->mEpochResearchRequested = false;
    this->mB7B = false;
    this->mAdvancingEpoch = false;
    this->mNextEpochAdvanceTime = 0;
    this->mBuildingCountsChecked = false;
    this->mLastCountCheck = 0;
    this->mNextRepairTime = 0;
    this->mBuildingCountsEnabled = false;
    this->mEpochAdvanceEnabled = false;
    this->mGarrison = NULL;
    this->mFortress = NULL;
    this->mNextGarrisonTime = 0;
    this->mNextFortressTime = 0;
    this->mNextMoraleBuildingTime = 0;
    this->mNextAirportSiteTime = 0;
    this->mScheduleEpochAdvance = true;
}

// FUNCTION: EXE 0x46f18d
// Adds inDelta to the building counts a unit feeds: a non-building raises the population-based buildings and the
// building that trains it, a building (not a farm or anti-air) the anti-air count; returns true if any changed
bool EECPCivilizationManager::AdjustUnitCount(long inUnitType, long inDelta)
{
    bool theResult = false;
    EETechTree* theTree = this->mPlayer->mTechnologies;
    EETechTreeNode* theNode = theTree->Get(gUnitClassTable[inUnitType] ? gUnitClassTable[inUnitType]->mTechnology : 100000);
    if (theNode != NULL) {
        EEUnitClass* theClass = gUnitClassTable[inUnitType];
        if (!theClass->IsLandBuilding()) {
            this->mUnitCounts[kUnitTypeFarm] += inDelta;
            this->mUnitCounts[kUnitTypeUniversity] += inDelta;
            this->mUnitCounts[kUnitTypeTemple] += inDelta;
            this->mUnitCounts[kUnitTypeHospital] += inDelta;
            this->mUnitCounts[kUnitTypeGuardTowerPaleo] += inDelta;
            this->mUnitCounts[kUnitTypeSpaceTurret] += inDelta;
            this->mUnitCounts[kUnitTypePriestTower] += inDelta;
            theResult = true;
        }
        if (inUnitType != 0x20 && inUnitType != 0x1e0) {
            if (!theClass->IsLandBuilding()) {
                for (unsigned long i = 0, n = theNode->mData->mUnitClasses.size(); i < n; i++) {
                    long theType = theNode->GetUnitClass(i);
                    EEUnitClass* theOther = gUnitClassTable[theType];
                    EETechTreeNode* theOtherNode = theTree->Get(theOther ? theOther->mTechnology : 100000);
                    if (theOtherNode == NULL || !theOtherNode->mData->mMakesUnit || theOther == NULL || !theOther->IsLandBuilding())
                        continue;
                    std::map<long, long>::iterator theEntry = this->mUnitCounts.find(theType);
                    if (theEntry != this->mUnitCounts.end()) {
                        theEntry->second += inDelta;
                        theResult = true;
                    }
                }
            } else {
                if (inUnitType != 0x2a && inUnitType != 0x33a && inUnitType != 0x91 && inUnitType != 0x93
                    && inUnitType != 0x300) {
                    this->mUnitCounts[kUnitTypeAA10Gun88mm] += inDelta;
                    theResult = true;
                }
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x46f4d4
// Fills a centre's garrison: on island/planet maps a town centre hires citizens for the free slots, otherwise idle
// connected citizens are sent in and any slots still free are added to the garrison count outright
void EECPCivilizationManager::FillGarrison(EEComplexUnit* inUnit)
{
    std::vector<EEComplexUnit*> theGarrison;
    std::vector<EEComplexUnit*> theUnits;
    EETechTree* theTree = this->mPlayer->mTechnologies;
    EEMap* theMap = gWorld.mMap;
    unsigned short theContinent = gContinentManager.GetContinentID(inUnit);
    bool theFlag;
    if (theMap != NULL && ((theMap->mMapCharacteristics & kRMMapIslandMap) == kRMMapIslandMap || (theMap->mMapCharacteristics & kRMMapPlanetsMap) == kRMMapPlanetsMap))
        theFlag = true;
    else
        theFlag = false;
    long theRoom = inUnit->GetUnitClass()->mGarrisonCapacity - inUnit->mGarrisonCount;
    if (inUnit->GetUnitClass()->mUnitType == kUnitTypeTownCenter && theFlag) {
        if (theRoom > 0) {
            EETechTreeNode* theNode;
            if (theTree != NULL)
                theNode = theTree->Get(gUnitClassTable[kUnitTypeCitizen] ? gUnitClassTable[kUnitTypeCitizen]->mTechnology : 100000);
            else
                theNode = NULL;
            long theType = 0x20;
            if (theNode != NULL && this->mPlayer->CanAfford(theNode, 0x23, theRoom)) {
                long theMade;
                EECPUMRequest theRequest;
                theRequest.mTownID = 0;
                theRequest.mContinent = theContinent;
                theRequest.mUnitClass = theType;
                theRequest.mCount = theRoom;
                this->mUnitManager->StartProduction(theRequest, theMade);
                theRoom -= theMade;
            }
            if (theRoom > 0)
                this->mUnitManager->RequestUnits(theType, theRoom, 0, theContinent);
        }
    } else {
        this->mUnitManager->GetCitizens(theUnits);
        for (std::vector<EEComplexUnit*>::iterator it = theUnits.begin(); it != theUnits.end(); it++) {
            if (theRoom <= 0)
                break;
            EEComplexUnit* theUnit = *it;
            if ((theUnit->mCommand ? theUnit->mCommand->mType : 0) != kActionIdle
                && (theUnit->mCommand ? theUnit->mCommand->mType : 0) != kActionWaitForOpenPosition
                && (!theFlag || !this->mUnitManager->IsCitizenAvailable(theUnit)))
                continue;
            long theFlags = this->mPlayer->GetCitizenPassability();
            unsigned short theID = gContinentManager.GetContinentID(theUnit);
            if (!gContinentManager.AreConnected(gContinentManager.GetContinentByID(theID),
                    gContinentManager.mContinents[theContinent], theFlags)
                || theUnit->mContainer != NULL)
                continue;
            EEUGLoadGarrison* theGoal = dynamic_cast<EEUGLoadGarrison*>(inUnit->GetLoadGoal());
            if (theGoal == NULL) {
                theGarrison.clear();
                theGarrison.push_back(theUnit);
                theGoal = new EEUGLoadGarrison(inUnit, theGarrison, true);
                inUnit->SetGoal(theGoal, 0, 0);
                inUnit->StartAction(kActionWaitForGarrisonCost);
                inUnit->GetUnitClass()->ActionChanged(inUnit);
            } else
                theGoal->AddUnit(theUnit);
            theUnit->ClearGoalQueue(0);
            theUnit->SetGoal(theGoal->Clone(), 0, 0);
            theUnit->StartAction(kActionPrepareToMove);
            theUnit->GetUnitClass()->ActionChanged(theUnit);
            theRoom--;
        }
        if (theRoom > 0)
            inUnit->AddGarrison(inUnit->mGarrisonCount + theRoom, inUnit->mGarrisonPopulation);
    }
}

// FUNCTION: EXE 0x46f7b8
// Queues the buildings the unit counts call for (one per units-per share up to the maximum; military buildings
// by the difficulty's minimum), skipping docks on waterless maps, space docks off space maps and early airports
// NEAR (99.3): the deque end() in the unit loop adds _Myoff + _Mysize in the other order (Dinkum deque::end)
void EECPCivilizationManager::CheckBuildingCounts()
{
    std::deque<EEComplexUnit*>::iterator theUnit;
    std::map<long, long>::iterator theEntry;
    EETechTree* theTree = this->mPlayer->mTechnologies;
    EEMap* theMap = gWorld.GetMap();
    long theHave = 0;
    long theOther = 0;
    bool theFlag2;
    if (theMap != NULL && (theMap->mMapCharacteristics & kRMMapWaterlessMap) == kRMMapWaterlessMap)
        theFlag2 = true;
    else
        theFlag2 = false;
    bool theFlag1;
    if (theMap != NULL && theMap->mTerrainMesh.GetIsSpaceMap())
        theFlag1 = true;
    else
        theFlag1 = false;
    if (!this->mPlayer->mCanBuild || !this->mBuildingCountsEnabled)
        return;
    for (theEntry = this->mUnitCounts.begin(); theEntry != this->mUnitCounts.end(); theEntry++) {
        long theKey = theEntry->first;
        long theCount = theEntry->second;
        unsigned long theType;
        if (theKey == 0x2f)
            theType = this->GetTowerClass();
        else if (theKey == 0x91)
            theType = this->GetAntiAirClass();
        else if (theKey == 0x2a)
            theType = EEGetFarmType(this->mPlayer);
        else
            theType = theKey;
        EETechTreeNode* theNode = theTree->Get(gUnitClassTable[theType] ? gUnitClassTable[theType]->mTechnology : 100000);
        if (theNode == NULL || theNode->GetIsObsolete() || !(theTree->mCurrentEpoch >= theNode->mEpoch) || !theNode->GetIsAvailable())
            continue;
        long thePer = this->mUnitsPer[theKey];
        long theMax = this->mMaxCounts[theKey];
        long theWanted = theCount / thePer;
        if (theCount % thePer != 0)
            theWanted++;
        if (theMax > 0 && theWanted > theMax)
            theWanted = theMax;
        if (theKey == 0x2a) {
            if (this->mPlayer->mUsesFishing)
                theHave = theWanted;
            else {
                std::deque<EEComplexUnit*>* theUnits = this->mUnitManager->GetUnits(theType);
                if (theUnits != NULL) {
                    theHave = 0;
                    theOther = 0;
                    for (theUnit = theUnits->begin(); theUnit != theUnits->end(); theUnit++) {
                        if ((*theUnit)->mComplexUnit->mIsBuilt)
                            theHave++;
                        else
                            theOther++;
                    }
                }
            }
        } else
            theHave = this->mUnitManager->GetCount(theType);
        unsigned long theBuild = 0;
        switch (theType) {
        case kUnitTypeBarracks:
        case kUnitTypeDock:
        case kUnitTypeArcheryRange:
        case kUnitTypeSiegeFactory:
        case kUnitTypeStable:
        case kUnitTypeNavyYard:
        case kUnitTypeAirport:
        case kUnitTypeTankFactory:
        case kUnitTypeCyberFactory:
        case kUnitTypeCyberLaboratory:
        case kUnitTypeSpaceDock: {
            unsigned long theFirst;
            if (this->mPlayer->IsDeathmatch()) {
                if (this->mPlayer->mDifficulty == kDifficultyEasy)
                    theFirst = this->mPlayer->mMinMilitaryBuildingsEasyDM;
                else if (this->mPlayer->mDifficulty == kDifficultyHard)
                    theFirst = this->mPlayer->mMinMilitaryBuildingsHardDM;
                else
                    theFirst = this->mPlayer->mMinMilitaryBuildingsMediumDM;
            } else {
                if (this->mPlayer->mDifficulty == kDifficultyEasy)
                    theFirst = this->mPlayer->mMinMilitaryBuildingsEasy;
                else if (this->mPlayer->mDifficulty == kDifficultyHard)
                    theFirst = this->mPlayer->mMinMilitaryBuildingsHard;
                else
                    theFirst = this->mPlayer->mMinMilitaryBuildingsMedium;
            }
            if (theHave == 0)
                theBuild = theFirst;
            else if (theHave < theWanted) {
                if (this->mPlayer->IsDeathmatch())
                    theBuild = theWanted - theHave;
                else
                    theBuild = 1;
            }
            if (theFlag2 && (theType == kUnitTypeDock || theType == kUnitTypeNavyYard))
                theBuild = 0;
            if (!theFlag1 && theType == kUnitTypeSpaceDock)
                theBuild = 0;
            if (theType == kUnitTypeAirport && !this->mPlayer->mAttackStarted)
                theBuild = 0;
            break;
        }
        default:
            if (theWanted > 0 && theHave < theWanted)
                theBuild = 1;
            if (!theFlag1 && theType == kUnitTypeSpaceTurret)
                theBuild = 0;
            break;
        }
        if (theBuild <= 0)
            continue;
        if (this->mBuildManager->IsQueued(theType))
            continue;
        if (theKey == 0x2a && theOther == 0) {
            if (!this->mBuildManager->IsQueued(0x34))
                this->mBuildManager->QueueBuilding(0x34, 1, 0);
        } else {
            for (unsigned long i = 0; i < theBuild; i++)
                this->mBuildManager->QueueBuilding(theType, 1, 0);
        }
    }
    this->mBuildingCountsChecked = true;
}

// FUNCTION: EXE 0x46ff07
// Returns the transport class for the current epoch, preferring space, then air, then sea as available; 0 if none
long EECPCivilizationManager::GetTransportClass(bool inSea, bool inAir, bool inSpace)
{
    long theResult = 0;
    long theLate;
    switch (EEEpochAsOriginal(this->mPlayer->mTechnologies->mCurrentEpoch)) {   // DEVIATION: by the original's epoch (a mod's: the one it was made from)
    case kTechEpochPrehistoric:
    case kTechEpochStone:
        if (inSea)
            theResult = 0x139;
        return theResult;
    case kTechEpochCopper:
        if (inSea)
            theResult = 0x6e;
        return theResult;
    case kTechEpochBronze:
    case kTechEpochDark:
    case kTechEpochMiddle:
    case kTechEpochRenaissance:
        if (inSea)
            theResult = 0x6f;
        return theResult;
    case kTechEpochImperial:
    case kTechEpochIndustrial:
        if (inSea)
            theResult = 0x70;
        return theResult;
    case kTechEpochAtomicWW1:
    case kTechEpochAtomicWW2:
        if (inSea)
            theResult = 0x71;
        return theResult;
    case kTechEpochAtomicModern:
        if (inSea)
            theResult = 0x71;
        else if (inAir)
            theResult = 0x178;
        return theResult;
    case kTechEpochDigital:
        theLate = 0x71;
        break;
    case kTechEpochNano:
        theLate = 0x72;
        break;
    case kTechEpochSpace:
        if (inSpace)
            theResult = 0x2f4;
        else if (inAir)
            theResult = 3;
        else if (inSea)
            theResult = 0x72;
        return theResult;
    default:
        return theResult;
    }
    if (inAir)
        theResult = 3;
    else if (inSea)
        theResult = theLate;
    return theResult;
}

// FUNCTION: EXE 0x4703b4
// Sends idle citizens to repair buildings below 80% hit points (not farms or volcanoes), nearest connected worker
// first; a gate chain is repaired from its nearer end
void EECPCivilizationManager::RepairBuildings()
{
    std::vector<EEComplexUnit*> theWorkers;
    std::vector<EEComplexUnit*> theDamaged;
    EEUnit* theUnit = this->mPlayer->mFirstUnit;
    theDamaged = this->mRepairing;
    for (; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
        EEUnitClass* theClass = theUnit->GetUnitClass();
        if (!theClass->IsLandBuilding() || theUnit->mTileNode == NULL)
            continue;
        EEComplexUnit* theComplex = theUnit->mComplexUnit;
        if ((theComplex->mIsBuilt || theComplex->mNumBuilders == 0)
            && (float)theUnit->mHitPoints / theUnit->mStats->mMaxHitPoints < kCMRepairHealthRatio && theComplex->mPreviousPart == NULL
            && theClass->mUnitType != kUnitTypeVolcano && !theClass->HasRole(kUnitRoleFarm)   // DEVIATION (AoC as a mod): the role farm (the original named the unit types)
            && (!theClass->mIsWall || theUnit->mHitPoints > 1)
            && std::find(theDamaged.begin(), theDamaged.end(), theComplex) == theDamaged.end())
            theDamaged.push_back(theComplex);
    }
    unsigned long theCount = theDamaged.size();
    if (theCount == 0)
        return;
    this->mUnitManager->GetIdleCitizens(theWorkers);
    if (theWorkers.size() <= 0)
        return;
    for (unsigned long i = 0; i < theCount; i++) {
        if (theWorkers.size() <= 0)
            break;
        EEComplexUnit* theTarget = theDamaged[i];
        USort(theWorkers.begin(), theWorkers.end(), EECPUnitDistanceLess(theTarget->mTileX, theTarget->GetTileY()));
        std::vector<EEComplexUnit*>::iterator theWorker = theWorkers.begin();
        if (theTarget->GetUnitClass()->mUnitType != kUnitTypeDock && theTarget->GetUnitClass()->mUnitType != kUnitTypeNavyYard)
            theWorker = std::find_if(theWorkers.begin(), theWorkers.end(),
                EECPCMConnectedContinent(theTarget->GetTile(), this->mPlayer->GetCitizenPassability(), true));
        if (theWorker == theWorkers.end())
            continue;
        EEComplexUnit* theRepairer = *theWorker;
        theWorkers.erase(theWorker);
        EEUCGate* theGate = dynamic_cast<EEUCGate*>(theTarget->GetUnitClass());
        if (theGate != NULL && theTarget->mPreviousPart == NULL && theTarget->mNextPart != NULL) {
            float theDistance = theRepairer->DistanceSquaredTo(theGate->GetLastLinkedCarrier(theTarget));
            if (theRepairer->DistanceSquaredTo(theGate->GetLastLinked(theTarget)) > theDistance)
                theTarget = theGate->GetLastLinkedCarrier(theTarget);
            else
                theTarget = theGate->GetLastLinked(theTarget);
        }
        theRepairer->SetGoal(new EEUGBuildRepair(this->mPlayer, theTarget, true), 1, 0);
        theRepairer->GetUnitClass()->ActionChanged(theRepairer);
        std::vector<EEComplexUnit*>::iterator theFound = std::find(this->mRepairing.begin(), this->mRepairing.end(), theTarget);
        if (theFound != this->mRepairing.end())
            this->mRepairing.erase(theFound);
    }
}

// FUNCTION: EXE 0x470b04
// Sets the next epoch advance time: inTime itself when inActual, else a random delay from the player's epoch
// frequency, lengthened when ahead of the humans and shortened when behind (a quarter when 3+ epochs behind)
// port: theMinimum, theMaximum are doubles: the original keeps them on the x87 stack, unrounded
void EECPCivilizationManager::SetNextEpochAdvanceTime(unsigned long inTime, bool inActual)
{
    // behaviour record 94 (0x4e6118 + 94 * 0x38 + 0x30 = 0x4e75d8: dbcpbehavior.dat's epoch advance scale; the
    // same absolute-address read as WorkOutPopulation's records 92/93 at 0x4e7568/0x4e75a0)
    float theScale = gCPBehaviors[kCPBehaviorEpochAdvanceTimeScale].mFloatValue;
    long theEpoch = this->mPlayer->mTechnologies->mCurrentEpoch;
    if (inActual) {
        this->mNextEpochAdvanceTime = inTime;
        ESDebugOut("EECPCivilizationManager::SetNextEpochAdvanceTime  setting actual next epoch advance time to %ld\n",
            inTime);
    } else {
        double theMinimum = this->mPlayer->GetEpochFrequencyMin();
        double theMaximum = this->mPlayer->GetEpochFrequencyMax();
        float theMinutes = gPhysics->GetRandom(theMinimum, theMaximum);
        theMinutes = this->mPlayer->GetEpochFrequencyModifier() * theMinutes;
        if (!this->mPlayer->mIgnoreOthers) {
            long theMax = this->GetMaxEpoch();
            if (theEpoch > theMax)
                theMinutes = theMinutes * theScale;
            else if (theEpoch < theMax)
                theMinutes = theMinutes / theScale;
            if (theMax - theEpoch >= 3)
                theMinutes = theMinutes * 0.25f;
        }
        long theDelay = UMFloatToLong(theMinutes * 60000.0f);
        this->mNextEpochAdvanceTime = inTime + theDelay;
        ESDebugOut("EECPCivilizationManager::SetNextEpochAdvanceTime  setting next epoch advance time to %ld (%f)\n",
            this->mNextEpochAdvanceTime, (double)theMinutes);
    }
}

// FUNCTION: EXE 0x4711ac
// Picks a random connected settlement to garrison (on island maps one with enough available citizens) when none is
// held and no citizen is requested, then fills it if there are enough workers or it can afford the citizens
void EECPCivilizationManager::ChooseGarrison()
{
    std::vector<EEComplexUnit*> theUnits;
    std::vector<EEComplexUnit*> theCandidates;
    EETechTree* theTree = this->mPlayer->mTechnologies;
    U2DPoint<long> theTile = this->mBuildManager->mTownCenterTile;
    EEMap* theMap = gWorld.mMap;
    if (theTile.mX == -10000 || theTile.mY == -10000)
        return;
    EEAIContinent* theContinent = gContinentManager.GetContinentAt(theTile.mX, theTile.mY);
    EETechTreeNode* theNode = theTree->Get(gUnitClassTable[kUnitTypeCitizen] ? gUnitClassTable[kUnitTypeCitizen]->mTechnology : 100000);
    if (this->mGarrison != NULL && this->mGarrison->mHitPoints <= 0)
        this->ReleaseGarrison();
    if (this->mGarrison != NULL || this->mUnitManager->IsRequested(0x20) || this->mUnitManager->IsRequested(0x1e0))
        return;
    if (theMap != NULL && ((theMap->mMapCharacteristics & kRMMapIslandMap) == kRMMapIslandMap || (theMap->mMapCharacteristics & kRMMapPlanetsMap) == kRMMapPlanetsMap)) {
        for (unsigned long i = 0; i < this->mPlayer->GetNumResourceCenters() && this->mGarrison == NULL; i++) {
            EEComplexUnit* theCenter = this->mPlayer->GetResourceCenter(i)->mUnit;
            if (theCenter == NULL || theCenter->mUnitClass->mUnitType != kUnitTypeSettlement || theCenter->HasEffect(7))
                continue;
            this->mUnitManager->GetCitizens(theUnits);
            std::vector<EEComplexUnit*>::iterator it = theUnits.begin();
            while (it != theUnits.end()) {
                if (this->mUnitManager->IsCitizenAvailable(*it)
                    && gContinentManager.AreConnected(gContinentManager.GetContinentAt(*it),
                        gContinentManager.GetContinentAt(theCenter), this->mPlayer->GetCitizenPassability()))
                    it++;
                else
                    it = theUnits.erase(it);
            }
            if (theUnits.size() >= (unsigned long)(theCenter->mUnitClass->mGarrisonCapacity - theCenter->mGarrisonCount))
                theCandidates.push_back(theCenter);
        }
    } else {
        for (unsigned long j = 0; j < this->mPlayer->GetNumResourceCenters() && this->mGarrison == NULL; j++) {
            EEComplexUnit* theCenter = this->mPlayer->GetResourceCenter(j)->mUnit;
            if (theCenter != NULL && theCenter->mUnitClass->mUnitType == kUnitTypeSettlement && !theCenter->HasEffect(7)
                && gContinentManager.AreConnected(gContinentManager.GetContinentAt(theCenter), theContinent,
                    this->mPlayer->GetCitizenPassability()))
                theCandidates.push_back(theCenter);
        }
    }
    if (theCandidates.size() <= 0)
        return;
    EEComplexUnit* theCenter = theCandidates[gPhysics->Fn82D66(theCandidates)];
    if (theCenter == NULL)
        return;
    unsigned long theRoom = theCenter->mUnitClass->mGarrisonCapacity - theCenter->mGarrisonCount;
    unsigned long theNeeded = UMFloatToLong(theRoom * 2.5f);
    if (!(this->mUnitManager->GetNumWorkers() >= theNeeded) && !this->mPlayer->CanAfford(theNode, 0x29, theRoom))
        return;
    this->mGarrison = theCenter;
    theCenter->Reference();
    this->FillGarrison(this->mGarrison);
}

EECPCMConnectedContinent::EECPCMConnectedContinent(const EETileCoordinate& inTile, long inFlags, bool inConnected)
    : mTile(inTile), mFlags(inFlags), mConnected(inConnected)
{
}

// TEMPLATE: EXE 0x471796
bool EECPCMConnectedContinent::operator()(EEComplexUnit* inUnit)
{
    if (this->mConnected)
        return gContinentManager.AreConnected(gContinentManager.GetContinentAt(inUnit),
            gContinentManager.GetContinentAt(this->mTile), this->mFlags);
    EEAIContinent* theContinent = gContinentManager.GetContinentAt(this->mTile);
    return gContinentManager.GetContinentAt(inUnit) == theContinent;
}
