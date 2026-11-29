// Art of Conquest's functions of Empire Earth/AI Thread/EECPAttackGroup.cpp (tools/game_switch.py):
// the space sub groups, their units and tasks, and the transports through space
#include <windows.h>
#include <vector>
#include <deque>
#include <map>
#include <set>
#include <algorithm>
#include <typeinfo>
#include <functional>

#include "lle/LowLevelEngine.h"
#include "ee/EmpireEarth.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFile.h"
#include "lle/FSRestorable.h"
#include "lle/USingleton.h"
#include "lle/U2DPoint.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/UMemoryPool.h"

#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGlobalConstants.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIChokePoint.h"
#include "ee/EETown.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPAGOrder.h"
#include "ee/EECPASTargetUnit.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackSubGroupUnit.h"
#include "ee/EECPASGLand.h"
#include "ee/EECPASGSea.h"
#include "ee/EECPASGAir.h"
#include "ee/EECPASGHelicopter.h"
#include "ee/EECPASGSubmarine.h"
#include "ee/EECPASGSpaceship.h"
#include "ee/EECPASGSpaceFighter.h"
#include "ee/EECPASGTransport.h"
#include "ee/EECPASGSeaTransport.h"
#include "ee/EECPASGAirTransport.h"
#include "ee/EECPASGSpaceTransport.h"
#include "ee/EECPASGUAirBomber.h"
#include "ee/EECPASGUAircraftCarrier.h"
#include "ee/EECPASGUAirFighter.h"
#include "ee/EECPASGUTransport.h"
#include "ee/EECPASGUSea.h"
#include "ee/EECPASGUPriest.h"
#include "ee/EECPASGUMechPriest.h"
#include "ee/EECPASGUProphetCalamityAnalyzerBase.h"
#include "ee/EECPASGUProphet.h"
#include "ee/EECPASGUHero.h"
#include "ee/EECPASGUMechProphet.h"
#include "ee/EECPASGUHelicopter.h"
#include "ee/EECPASGUSpace.h"
#include "ee/EECPASGUSpaceCarrier.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPUnitRequirement.h"
#include "ee/EECPCombatStrategy.h"
#include "ee/EECPCombatManager.h"
#include "ee/EECPDefenseCommander.h"
#include "ee/EECPIntelligence.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EEAIRandom.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPUnitManager.h"
#include "ee/EEAIFOUnitsToKillScoringBase.h"
#include "ee/EECPUMGatherUnitsScreenBase.h"
#include <EEAIFunctionObjects.h>
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA long& gDCGameSpeed;   // 0x530d24 (EECPDefenseCommander.cpp's name; FindLandTransport: > 0 for a sea transport) (provisional name)

// 0x564f6 / 0x5661e (cdecl): a new sub group unit for inUnit (of its kind), or the load path's empty one (inUnit 0)
// (provisional names)
EECPAttackSubGroupUnit* EECPCreateSubGroupUnit(EEComplexUnit* inUnit, EECPAttackSubGroup* inSubGroup, bool inGeneric);
EECPAttackSubGroupUnit* EECPCreateSubGroupUnitOfKind(EEComplexUnit* inUnit, EECPAttackSubGroup* inSubGroup, long inKind);

// the towns by continent id, then by mL78 (PlaceInSubGroup's sort; COMDAT 0x5a8ad) (provisional name)
struct EECPAGTownLess {
    bool operator()(EETown* inA, EETown* inB) const;
};

// FUNCTION: EXE 0x454948
// Adds a combat unit to a sub-group of its kind with under 10 units, else to a new one sent to an own town, a
// near choke point or a random continent point against a random enemy; false for transports, ports, AM batteries
bool EECPAttackGroup::PlaceInSubGroup(EEComplexUnit* inUnit)
{
    std::multimap<long, EEAIChokePoint*>::iterator theIt;
    std::multimap<long, EEAIChokePoint*> theByDistance;
    std::vector<EETown*> theTowns;
    EECPAGTask theTask;
    EECPILocation theLocation;
    EETileLocation theUnitTile(inUnit->mTileX, inUnit->mTileY);
    EETileLocation theClosest;
    std::vector<EEAIChokePoint*> theChokePoints;
    EETown* theTown = NULL;
    unsigned short theContinentID =
        gContinentManager.GetContinentID(inUnit->mContainer ? static_cast<EEUnit*>(inUnit->mContainer) : static_cast<EEUnit*>(inUnit));
    EECPAttackSubGroup* theSubGroup = NULL;
    long theKind = this->GetSubGroupKind(inUnit->mUnitClass);
    bool theResult = false;
    if (inUnit->mUnitClass->IsTransport() && !(inUnit->mUnitClass->mDomains & kMovementLand))
        return theResult;
    if (inUnit->mUnitClass->mCategory == kUnitCategorySpaceBuilding || inUnit->mUnitClass->mCategory == kUnitCategoryNavalBuilding ||
        inUnit->mUnitClass->GetUnitType() == kUnitType14AntiMissileBattery)
        return theResult;
    for (long i = this->mSubGroups.size() - 1; i >= 0; i--) {
        if (!(this->mSubGroups[i]->GetNumUnits() < 10) || this->mSubGroups[i]->mKind != theKind)
            continue;
        this->mSubGroups[i]->AddUnit(inUnit);
        theResult = true;
        return theResult;
    }
    EEPlayer* thePlayer = this->mCommander->GetCombatManager()->GetIntelligence()->GetRandomEnemy(this->mCommander->mPlayer);
    if (!thePlayer)
        thePlayer = inUnit->mPlayer;
    // the new sub group's task carries the target player too (original 0x454ab0: [ebp-0x90] = theTask+0x20 before
    // [esi+0x48]); without it Virtual14 keeps a null player and Virtual08 reads gWorld.mPlayers[-1] (a crash)
    theTask.mPlayer = thePlayer;
    this->mTask.mPlayer = thePlayer;
    switch (theKind) {
    case kASGKindLand:
        theSubGroup = new EECPASGLand(this, 0);
        break;
    case kASGKindSea:
    case 7:
        theSubGroup = new EECPASGSea(this, theKind);
        break;
    case kASGKindAir:
        theSubGroup = new EECPASGAir(this, kASGKindAir);
        break;
    case kASGKindHelicopter:
        theSubGroup = new EECPASGHelicopter(this, kASGKindHelicopter);
        break;
    case kASGKindSubmarine:
        theSubGroup = new EECPASGSubmarine(this, kASGKindSubmarine);
        break;
    case 8:
        theSubGroup = new EECPASGHelicopter(this, 8);
        break;
    case kASGKindSpaceship:
        theSubGroup = new EECPASGSpaceship(this, kASGKindSpaceship);
        break;
    case kASGKindSpaceFighter:
        theSubGroup = new EECPASGSpaceFighter(this, kASGKindSpaceFighter);
        break;
    }
    if (theSubGroup) {
        theSubGroup->AddUnit(inUnit);
        this->mSubGroups.push_back(theSubGroup);
        bool theNeedTarget;
        long theSubKind = theSubGroup->mKind;
        if (theSubKind != kASGKindLand && theSubKind != kASGKindHelicopter && theSubKind != 8)
            theNeedTarget = true;
        else {
            bool theUseTowns;
            if (gPhysics->GetRandom() < 0.65f)
                theUseTowns = this->mCommander->mPlayer->mTowns.size() > 0;
            else {
                gContinentManager.GetChokePoints(theChokePoints, theContinentID, true);
                theUseTowns = theChokePoints.size() == 0;
            }
            if (theUseTowns) {
                theTowns = this->mCommander->mPlayer->mTowns;
                USort(theTowns.begin(), theTowns.end(), EECPAGTownLess());
                if (theTowns.size() == 0)
                    theNeedTarget = true;
                else {
                    for (long j = theTowns.size() - 1; j >= 0; j--) {
                        if (theTowns[j]->mContinent == theContinentID) {
                            theTown = theTowns[j];
                            break;
                        }
                    }
                    theNeedTarget = theTown == NULL;
                    if (theTown) {
                        theLocation.mSerial = theTown->mSerial;
                        theLocation.mType = kAIAreaTown;
                        theLocation.mTile = theTown->GetRandomPoint();
                        theTask.mLocation = theLocation;
                        theTask.mType = kAGTaskLocation;
                        theTask.mIsActive = true;
                    }
                }
            } else if (theChokePoints.size() == 0)
                theNeedTarget = true;
            else {
                theNeedTarget = false;
                long theCount;
                while (theCount = 0, theChokePoints.size() != 0) {
                    theClosest = theChokePoints.back()->GetClosestPoint(theUnitTile);
                    long theDistance = theClosest.DistanceToSquared(theUnitTile);
                    theByDistance.insert(std::make_pair(theDistance,
                        theChokePoints.back()));
                    theChokePoints.pop_back();
                }
                for (theIt = theByDistance.begin();
                     theIt != theByDistance.end() && theCount < 4; theIt++, theCount++)
                    theChokePoints.push_back(theIt->second);
                EEAIRandomShuffle(theChokePoints.begin(), theChokePoints.end());
                theLocation.mSerial = theChokePoints.front()->mSerial;
                theLocation.mType = kAIAreaChokePoint;
                theLocation.mTile = theChokePoints.front()->GetRandomPoint();
                theTask.mLocation = theLocation;
                theTask.mType = kAGTaskLocation;
                theTask.mIsActive = true;
            }
        }
        theResult = true;
        if (theNeedTarget) {
            EEAIContinent* theContinent = gContinentManager.mContinents[theContinentID];
            if (theContinent) {
                theLocation.mSerial = theContinent->mSerial;
                theLocation.mType = kAIAreaContinent;
                theLocation.mTile = theContinent->GetRandomPoint();
                theTask.mLocation = theLocation;
                theTask.mType = kAGTaskLocation;
                theTask.mIsActive = true;
            } else
                theResult = false;
        }
        if (theTask.mIsActive)
            theSubGroup->SetTask(theTask);
    }
    return theResult;
}

// FUNCTION: EXE 0x455754
// Gives a space sub-group a task: 25% of the time hunts a known enemy unit in its or a connected space area, else
// a defence task or a random point in its (or a connected) space area, else its rally point
void EECPAttackGroup::AssignSpaceTask(EECPAttackSubGroup* inSubGroup)
{
    std::vector<EETileCoordinate> theUnused;
    std::vector<EEComplexUnit*> theUnits;
    std::vector<unsigned short> theIDs;
    EECPILocation theFrom;
    EECPILocation theTarget;
    EECPAGTask theTask;
    EECPIntelligencePlayerFile* theFile = this->GetCommander()->GetIntelligence()->GetFile(this->mTask.GetPlayer());
    theTask.mPlayer = this->mTask.GetPlayer();
    inSubGroup->GetLocation(theFrom);
    bool theFound = this->FindSpaceTarget(inSubGroup, theFrom, theTarget);
    if (theFound) {
        theTask.mType = kAGTaskTerritory;
        theTask.mLocation = theTarget;
        theTask.mIsActive = true;
    }
    if (!theTask.GetIsActive()) {
        if (gPhysics->GetRandom() <= 0.25f) {
            unsigned short theID = inSubGroup->GetMainContinent();
            theFile->GetUnits(theUnits, theID, false);
            if (theUnits.size() != 0) {
                unsigned long theIndex = gPhysics->GetRandom(0L, theUnits.size() - 1);
                if (theIndex < theUnits.size()) {
                    theTarget.mTile.mX = theUnits[theIndex]->mTileX;
                    theTarget.mTile.mY = theUnits[theIndex]->mTileY;
                    theTask.mType = kAGTaskUnit;
                    theTask.SetUnit(theUnits[theIndex]);
                    theTask.mLocation = theTarget;
                    theTask.mIsActive = true;
                }
            } else {
                gContinentManager.GetConnectedIDs(theIDs, theID);
                EEAIContinent* theContinent;
                long i = theIDs.size();
                do {
                    if (--i < 0)
                        goto ranged;
                    theContinent = gContinentManager.mContinents[theIDs[i]];
                } while (!theContinent || theContinent->GetCategory() != kContinentCategorySpace);
                theFile->GetUnits(theUnits, theContinent->GetID(), false);
                if (theUnits.size() > 0) {
                    unsigned long theIndex = gPhysics->GetRandom(0L, theUnits.size() - 1);
                    if (theIndex < theUnits.size()) {
                        theTarget.mTile.mX = theUnits[theIndex]->mTileX;
                        theTarget.mTile.mY = theUnits[theIndex]->mTileY;
                        theTask.mType = kAGTaskUnit;
                        theTask.SetUnit(theUnits[theIndex]);
                        theTask.mLocation = theTarget;
                        theTask.mIsActive = true;
                    }
                }
            }
        }
    }
ranged:
    if (!theTask.GetIsActive() && gPhysics->GetRandom() <= 1.0f) {
        unsigned short theID = inSubGroup->GetMainContinent();
        if (this->GetCommander()->GetCombatManager()->mDefendTasks.size() > 0) {
            float theChance = 0.9f;
            if (0.9f <= this->GetCommander()->GetCombatManager()->mDefendTasks.size() * 0.05f + 0.5f)
                theChance = this->GetCommander()->GetCombatManager()->mDefendTasks.size() * 0.05f + 0.5f;
            if (gPhysics->mRandom.Generate() < theChance)
                theFound = theTask.mIsActive = this->GetCommander()->GetCombatManager()->ChooseTask(theTask, false, true, false, theID);
        }
        if (!theFound) {
            EEAIContinent* theContinent = gContinentManager.GetContinentByID(theID);
            if (theContinent) {
                if (theContinent->GetCategory() == kContinentCategorySpace) {
                    theTarget.mSerial = theContinent->GetSerial();
                    theTarget.mType = kAIAreaContinent;
                    theTarget.mTile = theContinent->GetRandomPoint();
                    theTask.mType = kAGTaskLocation;
                    theTask.mLocation = theTarget;
                    theTask.mIsActive = true;
                } else {
                    gContinentManager.GetConnectedIDs(theIDs, theID);
                    for (long i = theIDs.size() - 1; i >= 0; i--) {
                        EEAIContinent* theOther = gContinentManager.GetContinentByID(theIDs[i]);
                        if (theOther && theOther->GetCategory() == kContinentCategorySpace) {
                            theTarget.mSerial = theOther->GetSerial();
                            theTarget.mType = kAIAreaContinent;
                            theTarget.mTile = theOther->GetRandomPoint();
                            theTask.mType = kAGTaskLocation;
                            theTask.mLocation = theTarget;
                            theTask.mIsActive = true;
                        }
                    }
                }
            }
        }
    }
    if (!theTask.GetIsActive()) {
        theTask.mType = kAGTaskReturn;
        theTask.mLocation = inSubGroup->mRallyPoint;
        theTask.mIsActive = true;
    }
    if (!theTask.GetIsActive()) {
        theTask.mType = kAGTaskReturn;
        theTask.mLocation = EECPILocation(inSubGroup->GetPosition());
        theTask.mIsActive = true;
    }
    inSubGroup->SetTask(theTask);
}

// FUNCTION: EXE 0x45738c
// Finds no space target (always false)
bool EECPAttackGroup::FindSpaceTarget(EECPAttackSubGroup* inSubGroup, EECPILocation& inFrom, EECPILocation& outTo)
{
    return false;
}

// FUNCTION: EXE 0x457962
// Gives a sub-group a new task by its kind: land, sea, air or space
void EECPAttackGroup::AssignTask(EECPAttackSubGroup* inSubGroup)
{
    if (dynamic_cast<EECPASGLand*>(inSubGroup))
        this->AssignLandTask(inSubGroup);
    else if (dynamic_cast<EECPASGSea*>(inSubGroup))
        this->AssignSeaTask(inSubGroup);
    else if (dynamic_cast<EECPASGAir*>(inSubGroup))
        this->AssignAirTask(inSubGroup);
    else if (dynamic_cast<EECPASGSpaceship*>(inSubGroup))
        this->AssignSpaceTask(inSubGroup);
}

// The selected transport classes and the land units already in the selection go to the new sub group, which takes
// inLand
// FUNCTION: EXE 0x4579f4
// Creates a transport sub-group for a land sub-group's cargo: space (space epoch and map), else air (atomic
// epoch, with a carrier), else sea, sized by the cargo; returns it, or NULL
EECPASGTransport* EECPAttackGroup::FindLandTransport(EECPASGLand* inLand)
{
    std::vector<long> theUnitIDs;
    std::vector<unsigned short> theAdjacent;
    EECPCombatStrategy theStrategy;
    EECPUnitRequirement theRequirement;
    EECPUnitSelectionGroup theGroup;
    EECPAttackSubGroup* theSubGroup = NULL;
    EECPASGTransport* theTransport = NULL;
    EECPASGLand* theLand = dynamic_cast<EECPASGLand*>(inLand);
    long theNeedA = 0;
    long theSeaNeed = 0;
    long theAirNeed = 0;
    long theSpaceNeed = 0;
    theGroup.mPlayer = this->mCommander->mPlayer;
    theGroup.mTarget = this->mTask.GetPlayer();
    unsigned short theContinentID = 0;
    long theCapacity = 0;
    if (theLand) {
        EEAIContinent* theContinent =
            gContinentManager.GetContinentAt(theLand->mPickupLocation.mTile.mX, theLand->mPickupLocation.mTile.mY);
        theLand->GetTransportNeeds(theNeedA, theSeaNeed, theAirNeed, theSpaceNeed);
        EEMap* theMap = gWorld.GetMap();
        if (theMap->mTerrainMesh.GetIsSpaceMap() && this->mCommander->mPlayer->GetTechTree()->mCurrentEpoch >= EEEpochFrom(kTechEpochSpace) &&
            theSpaceNeed > 0 && (theContinent == NULL || theContinent->GetCategory() != kContinentCategoryCliff)) {
            theStrategy.Reset();
            long theClass = this->mCommander->mPlayer->mCivilizationManager->GetTransportClass(false, false, true);
            if (theClass && gUnitClassTable[theClass] && (theCapacity = gUnitClassTable[theClass]->mTransportCapacity) > 0) {
                theStrategy.Reset();
                float theCount = UMCeil((float)theSpaceNeed / theCapacity);
                theStrategy.mNumUnits = theStrategy.mNumRemaining = (long)theCount;
                theStrategy.mAddFavorites = false;
                theStrategy.mKind = 0;
                theRequirement.Clear();
                theRequirement.mCategory = 0x21;
                theRequirement.mKind = kRequirementAlreadyDefined;
                theStrategy.mRequirements.push_back(theRequirement);
                theGroup.mStrategy = theStrategy.Clone();
                this->mCommander->mPlayer->mCombatManager->mUnitSelector->Select(&theGroup);
                if (theGroup.mSelected.size() > 0) {
                    theSubGroup = new EECPASGSpaceTransport(this, kASGKindSpaceTransport);
                    theSubGroup->Reference();
                    theSubGroup->Dereference();
                    theTransport = dynamic_cast<EECPASGTransport*>(theSubGroup);
                    long theTotal = 0;
                    long i;
                    for (i = theGroup.mSelected.size() - 1; i >= 0; i--) {
                        EEUnitClass* theSelected = gUnitClassTable[theGroup.mSelected[i]];
                        if (theSelected)
                            theTotal += theSelected->mTransportCapacity;
                    }
                    if (theTotal > 0 && theSpaceNeed > 0 && theTotal < theSpaceNeed &&
                        (float)theTotal / theSpaceNeed < 1.0f)
                        theGroup.mSelected.push_back(*theGroup.mSelected.begin());
                    if ((theLand->mEmbarkTile.GetX() || theLand->mEmbarkTile.GetY()) && (theLand->mLandingTile.GetX() || theLand->mLandingTile.GetY())) {
                        unsigned short theFirst = gContinentManager.GetContinentID(theLand->mEmbarkTile.GetX(), theLand->mEmbarkTile.GetY());
                        unsigned short theSecond = gContinentManager.GetContinentID(theLand->mLandingTile.GetX(), theLand->mLandingTile.GetY());
                        EEAIFOContinentScreenContinentsShareAdjacentOceanContinentID theScreen(theFirst, theSecond, true);
                        gContinentManager.GetAdjacentContinents(theFirst, theSecond, theAdjacent, &theScreen);
                        if (theAdjacent.size() > 0)
                            theContinentID = theAdjacent[0];
                    }
                    for (i = theGroup.mUnitIDs.size() - 1; i >= 0; i--) {
                        EEUnit* theUnit = static_cast<EEUnit*>(gWorld.GetUnit(theGroup.mUnitIDs[i]));
                        if (theUnit && (theUnit->GetClass()->GetDomains() & kMovementLand)) {
                            theUnitIDs.push_back(theUnit->GetUnitID());
                            theGroup.mUnitIDs.erase(theGroup.mUnitIDs.begin() + i);
                        }
                    }
                    theSubGroup->RequestUnits(theGroup.mSelected, theUnitIDs, theContinentID, 0);
                    theTransport->SetLand(dynamic_cast<EECPASGLand*>(inLand));
                    this->mSubGroups.push_back(theSubGroup);
                }
            }
        }
        if (theSubGroup == NULL && this->mCommander->mPlayer->GetTechTree()->mCurrentEpoch >= EEEpochFrom(kTechEpochAtomicModern) && theAirNeed > 0 &&
            (theMap->mMapCharacteristics & kRMMapPlanetsMap) != kRMMapPlanetsMap) {
            std::deque<EEComplexUnit*>* theCarriers = this->mCommander->mPlayer->mCivilizationManager->mUnitManager->GetUnits(0x42);
            bool theCarrier = true;
            if (theCarriers == NULL || theCarriers->size() == 0) {
                long theCarrierClass = this->mCommander->mPlayer->mCivilizationManager->ChooseTransportClass();
                theCarrier = theCarrierClass && gUnitClassTable[theCarrierClass] &&
                             (gUnitClassTable[theCarrierClass]->GetDomains() & kMovementAir);
            }
            if (theCarrier) {
                theStrategy.Reset();
                long theClass = this->mCommander->mPlayer->mCivilizationManager->GetTransportClass(false, true, false);
                if (theClass && gUnitClassTable[theClass] && (theCapacity = gUnitClassTable[theClass]->mTransportCapacity) > 0) {
                    float theCount = UMCeil((float)theAirNeed / theCapacity);
                    theStrategy.mNumUnits = theStrategy.mNumRemaining = (long)theCount;
                    theStrategy.mAddFavorites = false;
                    theStrategy.mKind = 0;
                    theRequirement.Clear();
                    theRequirement.mCategory = kAIKindNavalTransport;
                    theRequirement.mKind = kRequirementAlreadyDefined;
                    theStrategy.mRequirements.push_back(theRequirement);
                    theGroup.mStrategy = theStrategy.Clone();
                    this->mCommander->mPlayer->mCombatManager->mUnitSelector->Select(&theGroup);
                    if (theGroup.mSelected.size() > 0) {
                        theSubGroup = new EECPASGAirTransport(this, kASGKindAirTransport);
                        theTransport = dynamic_cast<EECPASGTransport*>(theSubGroup);
                        long theTotal = 0;
                        long i;
                        for (i = theGroup.mSelected.size() - 1; i >= 0; i--) {
                            EEUnitClass* theSelected = gUnitClassTable[theGroup.mSelected[i]];
                            if (theSelected)
                                theTotal += theSelected->mTransportCapacity;
                        }
                        if (theTotal > 0 && theAirNeed > 0 && theTotal < theAirNeed && (float)theTotal / theAirNeed < 1.0f)
                            theGroup.mSelected.push_back(*theGroup.mSelected.begin());
                        for (i = theGroup.mUnitIDs.size() - 1; i >= 0; i--) {
                            EEUnit* theUnit = static_cast<EEUnit*>(gWorld.GetUnit(theGroup.mUnitIDs[i]));
                            if (theUnit && (theUnit->GetClass()->GetDomains() & kMovementLand)) {
                                theUnitIDs.push_back(theUnit->GetUnitID());
                                theGroup.mUnitIDs.erase(theGroup.mUnitIDs.begin() + i);
                            }
                        }
                        theSubGroup->RequestUnits(theGroup.mSelected, theUnitIDs, 0, 0);
                        theTransport->SetLand(dynamic_cast<EECPASGLand*>(inLand));
                        this->mSubGroups.push_back(theSubGroup);
                    } else
                        theLand->mNoTransport = true;
                }
            }
        }
        if (theSeaNeed > 0 && gDCGameSpeed > 0 && theSubGroup == NULL && (theContinent == NULL || theContinent->GetCategory() != kContinentCategoryCliff)) {
            theStrategy.Reset();
            long theClass = this->mCommander->mPlayer->mCivilizationManager->GetTransportClass(true, false, false);
            if (theClass && gUnitClassTable[theClass] && (theCapacity = gUnitClassTable[theClass]->mTransportCapacity) > 0) {
                theStrategy.Reset();
                float theCount = UMCeil((float)theSeaNeed / theCapacity);
                theStrategy.mNumUnits = theStrategy.mNumRemaining = (long)theCount;
                theStrategy.mAddFavorites = false;
                theStrategy.mKind = 0;
                theRequirement.Clear();
                theRequirement.mCategory = 0x12;
                theRequirement.mKind = kRequirementAlreadyDefined;
                theStrategy.mRequirements.push_back(theRequirement);
                theGroup.mStrategy = theStrategy.Clone();
                this->mCommander->mPlayer->mCombatManager->mUnitSelector->Select(&theGroup);
                if (theGroup.mSelected.size() != 0) {
                    theSubGroup = new EECPASGSeaTransport(this, kASGKindSeaTransport);
                    theSubGroup->Reference();
                    theSubGroup->Dereference();
                    theTransport = dynamic_cast<EECPASGTransport*>(theSubGroup);
                    long theTotal = 0;
                    long i;
                    for (i = theGroup.mSelected.size() - 1; i >= 0; i--) {
                        EEUnitClass* theSelected = gUnitClassTable[theGroup.mSelected[i]];
                        if (theSelected)
                            theTotal += theSelected->mTransportCapacity;
                    }
                    if (theTotal > 0 && theSeaNeed > 0 && theTotal < theSeaNeed && (float)theTotal / theSeaNeed < 1.0f)
                        theGroup.mSelected.push_back(*theGroup.mSelected.begin());
                    if ((theLand->mEmbarkTile.GetX() || theLand->mEmbarkTile.GetY()) && (theLand->mLandingTile.GetX() || theLand->mLandingTile.GetY())) {
                        unsigned short theFirst = gContinentManager.GetContinentID(theLand->mEmbarkTile.GetX(), theLand->mEmbarkTile.GetY());
                        unsigned short theSecond = gContinentManager.GetContinentID(theLand->mLandingTile.GetX(), theLand->mLandingTile.GetY());
                        EEAIFOContinentScreenContinentsShareAdjacentOceanContinentID theScreen(theFirst, theSecond, false);
                        gContinentManager.GetAdjacentContinents(theFirst, theSecond, theAdjacent, &theScreen);
                        if (theAdjacent.size() != 0)
                            theContinentID = theAdjacent[0];
                    }
                    for (i = theGroup.mUnitIDs.size() - 1; i >= 0; i--) {
                        EEUnit* theUnit = static_cast<EEUnit*>(gWorld.GetUnit(theGroup.mUnitIDs[i]));
                        if (theUnit && (theUnit->GetClass()->GetDomains() & kMovementLand)) {
                            theUnitIDs.push_back(theUnit->GetUnitID());
                            theGroup.mUnitIDs.erase(theGroup.mUnitIDs.begin() + i);
                        }
                    }
                    theSubGroup->RequestUnits(theGroup.mSelected, theUnitIDs, theContinentID, 0);
                    theTransport->SetLand(dynamic_cast<EECPASGLand*>(inLand));
                    this->mSubGroups.push_back(theSubGroup);
                }
            }
        }
    }
    return theTransport;
}

// Art of Conquest's sub group kinds of MakeSubGroups (EXE 0x455dbd), Load (0x456cc8) and SplitSubGroup (0x458741),
// each made with its kind
static EECPAttackSubGroup* EEMakeASGSpaceship(EECPAttackGroup* inGroup, long inKind)
{
    return new EECPASGSpaceship(inGroup, inKind);
}

static EECPAttackSubGroup* EEMakeASGSpaceTransport(EECPAttackGroup* inGroup, long inKind)
{
    return new EECPASGSpaceTransport(inGroup, inKind);
}

static EECPAttackSubGroup* EEMakeASGSpaceFighter(EECPAttackGroup* inGroup, long inKind)
{
    return new EECPASGSpaceFighter(inGroup, inKind);
}

// Art of Conquest's sub-group entry kinds of EECPCreateSubGroupUnitOfKind (EXE 0x45661e)
static EECPAttackSubGroupUnit* EEMakeASGUSpace(EEComplexUnit* inUnit, EECPAttackSubGroup* inSubGroup)
{
    if (inUnit)
        return new EECPASGUSpace(inUnit, inSubGroup);
    return new EECPASGUSpace(inSubGroup);
}

static EECPAttackSubGroupUnit* EEMakeASGUSpaceCarrier(EEComplexUnit* inUnit, EECPAttackSubGroup* inSubGroup)
{
    if (inUnit)
        return new EECPASGUSpaceCarrier(inUnit, inSubGroup);
    return new EECPASGUSpaceCarrier(inSubGroup);
}

// Art of Conquest's sub groups and entries registered as its build starts, with the game's own (a static initialiser:
// the registries are ready before any code runs, ee/EEClassRegistry.h). As a mod, its module registers them from its
// EEModMain.
static struct EECPAttackGroupClasses {
    EECPAttackGroupClasses()
    {
        gAttackSubGroupClasses.RegisterOwn(kASGKindSpaceship, EEMakeASGSpaceship);
        gAttackSubGroupClasses.RegisterOwn(kASGKindSpaceTransport, EEMakeASGSpaceTransport);
        gAttackSubGroupClasses.RegisterOwn(kASGKindSpaceFighter, EEMakeASGSpaceFighter);
        gAttackSubGroupUnitClasses.RegisterOwn(kASGUKindSpace, EEMakeASGUSpace);
        gAttackSubGroupUnitClasses.RegisterOwn(kASGUKindSpaceCarrier, EEMakeASGUSpaceCarrier);
    }
} sAttackGroupClasses;
