// Art of Conquest's functions of Empire Earth/AI Thread/EECPDefenseCommander.cpp (the switch between the two games:
// tools/game_switch.py): the robotic farm, the space and carrier fighter maintenance, the specials, the map edge and
// the space tasks of the defense commander.
#include <windows.h>
#include <vector>
#include <deque>
#include <map>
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
#include "lle/FSFile.h"
#include "lle/U2DPoint.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/USingleton.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGCastCalamity.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIChokePoint.h"
#include "ee/EEAIForest.h"
#include "ee/EEAIHill.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EETown.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEAIRandom.h"
#include "ee/EECivPowersManager.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPUnitRequirement.h"
#include "ee/EECPCombatStrategy.h"
#include "ee/EECPMilitaryAidPackage.h"
#include "ee/EECPDefenseCommander.h"
#include "ee/EEMathInline.h"
#include "ee/EECPIArmy.h"
#include "ee/EECPIntelligence.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPUnitManager.h"
#include "ee/EECPPersonnel.h"
#include "ee/EECalamityManager.h"
#include "ee/EECalamityClass.h"
#include "ee/EECPCombatManager.h"
#include "ee/EECPUMGatherUnitsScreenBase.h"
#include "ee/EEAIFOUnitsToKillScoringBase.h"
#include "ee/EEAIFOSubGroupFilter.h"
#include "ee/EECPBehavior.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
// The gatherers of the base unit that these functions use, and the ones only Art of Conquest has. Class names from
// RTTI.
// RTTI EECPUGatherBuildingUnitsCount (vtable 0x43c0d0): the buildings
class EECPUGatherBuildingUnitsCount : public EECPUMGatherUnitsScreenBase {
public:
    EECPUGatherBuildingUnitsCount(EEComputerPlayer* inPlayer) : EECPUMGatherUnitsScreenBase(true, false, true)
    {
        this->mPlayer = inPlayer;
    }
    virtual bool CountRequest(EEUnitClass* inClass, EECPUMRequest* inRequest);   // +0x04 0x77718
    virtual bool CountUnit(EEComplexUnit* inUnit);   // +0x08 0x7774e
    virtual bool CountUnits(EEUnitClass* inClass, std::deque<EEComplexUnit*>* inUnits);   // +0x0c 0x77799

    EEComputerPlayer* mPlayer;              // +0x10
};

// RTTI EECPUGatherCitizenUnits (vtable 0x43c0e4): the citizens themselves (into mCitizens)
class EECPUGatherCitizenUnits : public EECPUMGatherUnitsScreenBase {
public:
    EECPUGatherCitizenUnits(EEComputerPlayer* inPlayer) : EECPUMGatherUnitsScreenBase(true, false, false)
    {
        this->mPlayer = inPlayer;
    }
    virtual ~EECPUGatherCitizenUnits() {}   // ??_G 0x792c1 (stores its own vptr first: user-declared)
    virtual bool CountRequest(EEUnitClass* inClass, EECPUMRequest* inRequest) { return false; }   // +0x04 0x792bc
    virtual bool CountUnit(EEComplexUnit* inUnit);   // +0x08 0x777dc
    virtual bool CountUnits(EEUnitClass* inClass, std::deque<EEComplexUnit*>* inUnits);   // +0x0c 0x77812

    EEComputerPlayer* mPlayer;              // +0x10
    std::deque<EEComplexUnit*> mCitizens;   // +0x14 (??_G 0x792c1)
};

// RTTI EECPUGatherNavalUnitsCount (vtable 0x43c130): the ships (class flag 4) that are not transports or citizens
class EECPUGatherNavalUnitsCount : public EECPUMGatherUnitsScreenBase {
public:
    long GetUnits() const { return this->mUnits; }
    long GetRequested() const { return this->mRequested; }
    EECPUGatherNavalUnitsCount(EEComputerPlayer* inPlayer) : EECPUMGatherUnitsScreenBase(true, true, false)
    {
        this->mPlayer = inPlayer;
    }
    virtual bool CountRequest(EEUnitClass* inClass, EECPUMRequest* inRequest);   // +0x04 0x77864
    virtual bool CountUnit(EEComplexUnit* inUnit);   // +0x08 0x778ab
    virtual bool CountUnits(EEUnitClass* inClass, std::deque<EEComplexUnit*>* inUnits);   // +0x0c 0x778e4

    EEComputerPlayer* mPlayer;              // +0x10
};

// RTTI EEAIFOGatherAllDeathMatchDefenseBuildUpUnits (vtable 0x43c0bc): the screener of BuildUp
class EEAIFOGatherAllDeathMatchDefenseBuildUpUnits : public EEAIFOCurrentlyBuildableUnitScreener {
public:
    EEAIFOGatherAllDeathMatchDefenseBuildUpUnits(EEComputerPlayer* inPlayer)
        : EEAIFOCurrentlyBuildableUnitScreener(inPlayer)
    {
    }
    virtual bool Screen(EEUnitClass* inClass);   // +0x04 0x77937
};

// RTTI EECPUGatherSpaceUnitsCount (vtable 0x43c174): the space units (class flag 8)
class EECPUGatherSpaceUnitsCount : public EECPUMGatherUnitsScreenBase {
public:
    long GetUnits() const { return this->mUnits; }
    long GetRequested() const { return this->mRequested; }
    EECPUGatherSpaceUnitsCount(EEComputerPlayer* inPlayer) : EECPUMGatherUnitsScreenBase(true, true, false)
    {
        this->mPlayer = inPlayer;
    }
    virtual bool CountRequest(EEUnitClass* inClass, EECPUMRequest* inRequest);   // +0x04 0x77ae5
    virtual bool CountUnit(EEComplexUnit* inUnit);   // +0x08 0x77b31
    virtual bool CountUnits(EEUnitClass* inClass, std::deque<EEComplexUnit*>* inUnits);   // +0x0c 0x77b76

    EEComputerPlayer* mPlayer;              // +0x10
};

// RTTI EECPUGatherCarrierFightersCount (vtable 0x43c100): the carrier fighters (unit types 0x55, 0x50, 0x2a8, 0x30c,
// 0x30d)
class EECPUGatherCarrierFightersCount : public EECPUMGatherUnitsScreenBase {
public:
    long GetUnits() const { return this->mUnits; }
    long GetRequested() const { return this->mRequested; }
    // the extra parameter: CheckNaval 0x47b502 keeps this ctor and its base inline where the naval one is called (/Os post-check limit grows with argc)
    EECPUGatherCarrierFightersCount(EEComputerPlayer* inPlayer, long inUnused = 0) : EECPUMGatherUnitsScreenBase(true, true, false), mPlayer(inPlayer)
    {
    }
    virtual bool CountRequest(EEUnitClass* inClass, EECPUMRequest* inRequest);   // +0x04 0x7b7fc
    virtual bool CountUnit(EEComplexUnit* inUnit);   // +0x08 0x7b828
    virtual bool CountUnits(EEUnitClass* inClass, std::deque<EEComplexUnit*>* inUnits);   // +0x0c 0x7b84e
    bool IsFighter(EEUnitClass* inClass);   // 0x7b880 (ret 4)

    EEComputerPlayer* mPlayer;              // +0x10
};

// RTTI EEAIFOUnitsToKillForNavalMaintenance (vtable 0x43c114): the ships to delete
class EEAIFOUnitsToKillForNavalMaintenance : public EEAIFOUnitsToKillScoringBase {
public:
    EEAIFOUnitsToKillForNavalMaintenance(EEComputerPlayer* inPlayer, long inCount)
    {
        this->mPlayer = inPlayer;
        this->mCitizensToKill = EEAIFOUnitsToKillScoringBase::GetCitizensToKill(inPlayer);
        this->mCount = inCount;
    }
    virtual bool CanKill(EEComplexUnit* inUnit);     // +0x10 0x7b8b7
    // +0x14 0x7bc40 (shared with the space twin by ICF)
    virtual long GetKillScore(EEComplexUnit* inUnit)
    {
        if (inUnit->mIsCitizen)
            return this->ScoreCitizen(inUnit);
        else
            return this->ScoreMilitary(inUnit);
    }

    EEComputerPlayer* mPlayer;              // +0x14
};

// RTTI EEAIFOUnitsToKillForSpaceMaintenance (vtable 0x43c158): the space units to delete
class EEAIFOUnitsToKillForSpaceMaintenance : public EEAIFOUnitsToKillScoringBase {
public:
    EEAIFOUnitsToKillForSpaceMaintenance(EEComputerPlayer* inPlayer, long inCount)
    {
        this->mPlayer = inPlayer;
        this->mCitizensToKill = EEAIFOUnitsToKillScoringBase::GetCitizensToKill(inPlayer);
        this->mCount = inCount;
    }
    virtual bool CanKill(EEComplexUnit* inUnit);     // +0x10 0x7bbf1
    virtual long GetKillScore(EEComplexUnit* inUnit)  // +0x14 (ICF-folded into 0x7bc40)
    {
        if (inUnit->mIsCitizen)
            return this->ScoreCitizen(inUnit);
        else
            return this->ScoreMilitary(inUnit);
    }

    EEComputerPlayer* mPlayer;              // +0x14
};

// RTTI EEAIFOAMBToKill (vtable 0x43c188): the anti-missile batteries (unit type 0x2e5) to delete
class EEAIFOAMBToKill : public EEAIFOUnitsToKillScoringBase {
public:
    EEAIFOAMBToKill() {}
    virtual bool CanKill(EEComplexUnit* inUnit)      // +0x10 0x7c023
    {
        return inUnit->mHitPoints > 0 && inUnit->mUnitClass->mUnitType == kUnitType14AntiMissileBattery && inUnit->mContainer == NULL;
    }
    virtual long GetKillScore(EEComplexUnit* inUnit);  // +0x14 0x7c04f
    // +0x14: CheckSpecials 0x47bc5b's frame has the object 0x18 bytes wide (siblings' mPlayer); this one never sets it
    EEComputerPlayer* mPlayer;
};

// ComputeTownThreat's sort order (by the summed army values). (provisional name)
struct EECPDCEnemyGreater {
    bool operator()(const std::pair<EEPlayer*, unsigned long>& inFirst,
                    const std::pair<EEPlayer*, unsigned long>& inSecond) const
        { return inFirst.second > inSecond.second; }
};

// unit-local .rdata floats (provisional names)
static const float kDCCalamityThreat = 0.5f;   // 0x43c0ac (CheckSpecials)
static const float kDCOwnArmyFactor = 1.0f / 225.0f;   // 0x43c0f4 (ComputeTownThreat)
static const float kDCOwnArmyRange = 225.0f;   // 0x43c0f8 (ComputeTownThreat)

// unit-local globals (provisional names)
extern EE_DATA long& gDCGameSpeed;           // 0x530d24 (> 0x32: the naval maintenance)
#include "ee/EEUnitUtilities.h" // PermuteValues, the shared pointer shuffle (eight callers in the original)
long EEGetPlayerUnitsOfType(long inUnitType, long inPlayerID, std::vector<EEUnit*>& outUnits);   // 0x64c395

// FUNCTION: EXE 0x477ae5
// Adds a pending request's count if it is for a space combat unit (no transports, citizens, space buildings)
bool EECPUGatherSpaceUnitsCount::CountRequest(EEUnitClass* inClass, EECPUMRequest* inRequest)
{
    bool theResult = false;
    if (inClass != NULL && (inClass->mDomains & kMovementSpace) && !inClass->IsTransport()) {
        long theCategory = inClass->mCategory;
        if (theCategory != kUnitCategoryLandCitizen && theCategory != kUnitCategoryNavalCitizen && theCategory != kUnitCategorySpaceBuilding) {
            this->mRequested += inRequest->mCount;
            theResult = true;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x477b31
// Counts a space combat unit (no transports, citizens or space buildings)
bool EECPUGatherSpaceUnitsCount::CountUnit(EEComplexUnit* inUnit)
{
    bool theResult = false;
    if (inUnit != NULL && (inUnit->mUnitClass->mDomains & kMovementSpace) && !inUnit->mUnitClass->IsTransport() &&
        inUnit->mIsCitizen == false && inUnit->mUnitClass->mCategory != kUnitCategorySpaceBuilding) {
        this->mUnits++;
        theResult = true;
    }
    return theResult;
}

// FUNCTION: EXE 0x477b76
// Counts a class's units if it is a space combat class
bool EECPUGatherSpaceUnitsCount::CountUnits(EEUnitClass* inClass, std::deque<EEComplexUnit*>* inUnits)
{
    bool theResult = false;
    if (inClass != NULL && inUnits != NULL && (inClass->mDomains & kMovementSpace) && !inClass->IsTransport()) {
        long theCategory = inClass->mCategory;
        if (theCategory != kUnitCategoryLandCitizen && theCategory != kUnitCategoryNavalCitizen && theCategory != kUnitCategorySpaceBuilding) {
            this->mUnits += inUnits->size();
            theResult = true;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x478dc8
// Attacks the enemy's chosen target unit and sends every citizen at it (fighters attack, others move); with
// the Bundeswehr power citizens first queue its research
void EECPDefenseCommander::Retaliate(EEPlayer* inEnemy)
{
    EECPUGatherCitizenUnits theGatherer(this->mPlayer);
    EETechTreeNode* theTech = NULL;
    if (inEnemy == this->mPlayer || this->mPlayer->mEnemies[inEnemy->mPlayerID] == 0 || inEnemy == NULL ||
        inEnemy->mObserverMode != false || this->mPlayer->mObserverMode != false)
        return;
    EEComplexUnit* theTarget = this->mPlayer->mCombatManager->ChooseTargetUnit(inEnemy);
    if (theTarget == NULL)
        return;
    this->mPlayer->mCombatManager->AttackUnit(theTarget);
    this->mPlayer->mCivilizationManager->mUnitManager->GatherUnits(theGatherer);
    if (theGatherer.mCitizens.size() <= 0)
        return;
    long i;
    if (gCivPowersManager.HasPower(this->mPlayer, kCivPowerBundeswehr)) {
        EETechTree* theTree = this->mPlayer->mTechnologies;
        for (i = theGatherer.mCitizens.size() - 1; i >= 0 && theTech == NULL; i--) {
            EEComplexUnit* theUnit = theGatherer.mCitizens[i];
            for (long j = theUnit->mUnitClass->GetNumResearchTechnologies() - 1; j >= 0; j--) {
                EETechTreeNode* theNode = theTree->Get(theUnit->mUnitClass->mResearchTechnologies[j]);
                if (theNode == NULL || theNode->mData->mKind != 3 || !theNode->GetIsAvailable())
                    continue;
                EECivPower thePower;
                if (gCivPowersManager.GetPower(kCivPowerBundeswehr, thePower) && thePower.mTechnology == theNode->mData->GetFirstPrerequisite())
                    theTech = theNode;
            }
        }
        for (i = theGatherer.mCitizens.size() - 1; i >= 0 && theTech != NULL; i--) {
            if (!(theGatherer.mCitizens[i]->mHitPoints > 0) || theGatherer.mCitizens[i]->GetTileX() == -10000 ||
                theGatherer.mCitizens[i]->mIsDisabled != false)
                continue;
            EEComplexUnit* theUnit = theGatherer.mCitizens[i];
            long theType = theUnit->mUnitClass->mUnitType;
            if (!this->mPlayer->CanProduce(theTech->mData->mID, theType, 1, true, 3, NULL))
                continue;
            theUnit->StartAction(kActionIdle);
            theUnit->mUnitClass->ActionChanged(theUnit);
            theUnit->QueueResearch(theTech->mData->mID, true);
        }
    }
    EEUGLocation* theGoal = new EEUGLocation((float)theTarget->GetTileX() + 0.5f,
                                             (float)theTarget->GetTileY() + 0.5f, 0.0f, true, false, false,
                                             0.0f, false, false);
    for (i = theGatherer.mCitizens.size() - 1; i >= 0; i--) {
        if (!(theGatherer.mCitizens[i]->mHitPoints > 0) ||
            (*(theGatherer.mCitizens.begin() + i))->GetTileX() == -10000 ||
            (*(theGatherer.mCitizens.begin() + i))->mIsDisabled != false)
            continue;
        if ((*(theGatherer.mCitizens.begin() + i))->mStats->GetAttack() > 0.0f) {
            (*(theGatherer.mCitizens.begin() + i))->SetGoal(theGoal->Clone(), 0, 0);
            (*(theGatherer.mCitizens.begin() + i))->StartAction(kActionPrepareToMove);
            EEComplexUnit* theUnit = theGatherer.mCitizens[i];
            theGatherer.mCitizens[i]->mUnitClass->ActionChanged(theUnit);
        } else {
            theGatherer.mCitizens[i]->SetGoal(
                new EEUGLocation((float)theTarget->GetTileX() + 0.5f, (float)theTarget->GetTileY() + 0.5f,
                                 0.0f, false, true, false, 0.0f, false, false), 0, 0);
            theGatherer.mCitizens[i]->StartAction(kActionPrepareToMove);
            EEComplexUnit* theUnit = theGatherer.mCitizens[i];
            theGatherer.mCitizens[i]->mUnitClass->ActionChanged(theUnit);
        }
    }
    delete theGoal;
}

// FUNCTION: EXE 0x479e41
// When enabled: refreshes intelligence, updates packages, aids own and allied towns, plans aid when due and
// checks raids, ships, space units and specials; schedules the next update
void EECPDefenseCommander::Update(unsigned long inTime)
{
    unsigned long theDelay = 8000;
    if (this->mAttackCommander->mPlayer->mCanDefend && this->mEnabled) {
        this->RefreshIntelligence();
        theDelay = this->UpdatePackages(inTime);
        this->AidOwnTowns();
        this->AidAllies();
        if (inTime >= this->mNextAidTime)
            this->PlanAid(inTime);
        this->CheckRaids();
        this->CheckNaval(inTime);
        this->CheckSpace(inTime);
        this->CheckSpecials(inTime);
    }
    this->mNextUpdateTime = theDelay + inTime;
}

// FUNCTION: EXE 0x479eb8
// Reads the timers, the flag, the aid packages and loose sub-group ids from a saved game (by version);
// returns the last read's error
long EECPDefenseCommander::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    long theResult;
    unsigned long theCount;
    unsigned long i;
    bool theValid;
    EECPMilitaryAidPackage* thePackage;
    unsigned long theID;
    this->mLoadedPackages.clear();
    this->FreePackages();
    if (inMajorVersion == 0 && inMinorVersion < 0xd0) {
        theResult = inFile.Read(this->mNextUpdateTime);
        if (theResult == 0)
            theResult = inFile.Read(this->mEnabled);
        theCount = 0;
        theResult = inFile.Read(theCount);
        for (i = 0; i < theCount; i++) {
            theValid = false;
            thePackage = NULL;
            if (theResult != 0)
                continue;
            theResult = inFile.Read(theValid);
            if (!theValid)
                continue;
            thePackage = new EECPMilitaryAidPackage(this->mPlayer);
            thePackage->Load(0, inMinorVersion, inFile);
            this->mLoadedPackages.push_back(thePackage);
        }
        if (theResult == 0)
            theResult = inFile.Read(this->mNextAidTime);
        theCount = 0;
        theResult = inFile.Read(theCount);
        this->mLoadedSubGroupIDs.resize(theCount, 0);
        for (i = 0; i < theCount; i++) {
            theID = 0;
            if (theResult == 0)
                theResult = inFile.Read(theID);
            this->mLoadedSubGroupIDs[i] = theID;
        }
    } else {
        theResult = inFile.Read(this->mNextUpdateTime);
        if (theResult == 0)
            theResult = inFile.Read(this->mEnabled);
        theCount = 0;
        theResult = inFile.Read(theCount);
        for (i = 0; i < theCount; i++) {
            thePackage = NULL;
            theValid = false;
            if (theResult != 0)
                continue;
            theResult = inFile.Read(theValid);
            if (!theValid)
                continue;
            thePackage = new EECPMilitaryAidPackage(this->mPlayer);
            thePackage->Load(inMajorVersion, inMinorVersion, inFile);
            this->mLoadedPackages.push_back(thePackage);
        }
        if (theResult == 0)
            theResult = inFile.Read(this->mNextAidTime);
        theCount = 0;
        theResult = inFile.Read(theCount);
        this->mLoadedSubGroupIDs.resize(theCount, 0);
        for (i = 0; i < theCount; i++) {
            theID = 0;
            if (theResult == 0)
                theResult = inFile.Read(theID);
            this->mLoadedSubGroupIDs[i] = theID;
        }
        if (theResult == 0)
            theResult = inFile.Read(this->mNextNavalTime);
    }
    if ((inMajorVersion > 0 || inMinorVersion >= 0xed) && theResult == 0)
        theResult = inFile.Read(this->mNextSpaceTime);
    if ((inMajorVersion > 0 || inMinorVersion >= 0xf0) && theResult == 0)
        theResult = inFile.Read(this->mNextSpecialTime);
    return theResult;
}

// FUNCTION: EXE 0x47b115
// Writes the timers, the flag and every package (invalid towns' sub-groups saved as loose ids) to the saved
// game; returns the first write error
long EECPDefenseCommander::Save(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& outFile)
{
    std::map<long, EECPMilitaryAidPackage*>::iterator it;
    unsigned long theCount = 0;
    bool theValid = true;
    long theResult = outFile.Write(this->mNextUpdateTime);
    if (theResult == 0)
        theResult = outFile.Write(this->mEnabled);
    this->mLoadedSubGroupIDs.clear();
    theCount = this->mPackages.size();
    if (theResult == 0)
        theResult = outFile.Write(theCount);
    for (it = this->mPackages.begin(); it != this->mPackages.end(); ++it) {
        theValid = false;
        if (it->second->mTarget != NULL) {
            EETown* theTown = it->second->mTarget->GetTownByID(it->second->mTownID);
            if (theTown != NULL)
                theValid = theTown->mTiles.Size() > 0;
        }
        if (theResult == 0)
            theResult = outFile.Write(theValid);
        if (theValid)
            it->second->Save(inMajorVersion, inMinorVersion, outFile);
        else {
            const EECPMilitaryAidPackage* thePackage = it->second;
            this->mLoadedSubGroupIDs.insert(this->mLoadedSubGroupIDs.end(), thePackage->mSubGroupIDs.begin(), thePackage->mSubGroupIDs.end());
        }
    }
    if (theResult == 0)
        theResult = outFile.Write(this->mNextAidTime);
    theCount = this->mLoadedSubGroupIDs.size();
    if (theResult == 0)
        theResult = outFile.Write(theCount);
    for (unsigned long i = 0; i < theCount; i++)
        if (theResult == 0)
            theResult = outFile.Write(this->mLoadedSubGroupIDs[i]);
    if (theResult == 0) {
        theResult = outFile.Write(this->mNextNavalTime);
        if (theResult == 0) {
            theResult = outFile.Write(this->mNextSpaceTime);
            if (theResult == 0)
                theResult = outFile.Write(this->mNextSpecialTime);
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x47b502
// Every ship-maintenance period while gDCGameSpeed > 50: tops ships up to the difficulty's quota (freeing
// population if needed) and, from the WW2 epoch, the carrier fighters; returns the next check time
unsigned long EECPDefenseCommander::CheckNaval(unsigned long inTime)
{
    if (this->mNextNavalTime < inTime) {
        if (gDCGameSpeed > 0x32) {
            EECPUGatherNavalUnitsCount theNaval(this->mPlayer);
            this->mPlayer->mCivilizationManager->mUnitManager->GatherUnits(theNaval);
            long theLimit;
            switch (this->mPlayer->mDifficulty) {
            case kDifficultyEasy:
                theLimit = this->mPlayer->IsDeathmatch() ? this->mPlayer->mShipsToMaintainDMEasy : this->mPlayer->mShipsToMaintainEasy;
                break;
            case kDifficultyMedium:
                theLimit = this->mPlayer->IsDeathmatch() ? this->mPlayer->mShipsToMaintainDMMedium : this->mPlayer->mShipsToMaintainMedium;
                break;
            default:
                theLimit = this->mPlayer->IsDeathmatch() ? this->mPlayer->mShipsToMaintainDMHard : this->mPlayer->mShipsToMaintainHard;
                break;
            }
            if (theNaval.GetUnits() + theNaval.GetRequested() < theLimit) {
                EECPCombatStrategy theStrategy;
                EECPAGTask theTask;
                EECPUnitRequirement theRequirement;
                long theHave = theNaval.GetUnits();
                theLimit -= theHave;
                theHave = theNaval.GetRequested();
                theLimit -= theHave;
                long theAvailable = this->mPlayer->mCombatManager->GetUnitsAvailable();
                if (theAvailable < theLimit) {
                    EEAIFOUnitsToKillForNavalMaintenance theScorer(this->mPlayer, theLimit - theAvailable);
                    this->mPlayer->ChooseUnitsToKill(theScorer, 0);
                }
                theTask.mPlayer = this->mPlayer->mCombatManager->GetIntelligence()->GetRandomEnemy(this->mPlayer);
                theStrategy.Reset();
                theStrategy.mAddFavorites = true;
                theStrategy.mKind = 5;
                theStrategy.mSeaShare = 100.0f;
                theStrategy.mNumUnits = theLimit;
                theStrategy.mNumRemaining = theLimit;
                theRequirement.Clear();
                theRequirement.mKind = kRequirementCounter;
                theStrategy.mRequirements.push_back(theRequirement);
                {
                    std::vector<long> theUnitIDs;
                    this->mAttackCommander->CreateGroupFromStrategy(theTask, theStrategy, theUnitIDs);
                }
            }
            long theEpoch = this->mPlayer->mTechnologies->mCurrentEpoch;
            if (theEpoch >= EEEpochFrom(kTechEpochAtomicWW2)) {
                EECPUGatherCarrierFightersCount theFighters(this->mPlayer);
                this->mPlayer->mCivilizationManager->mUnitManager->GatherUnits(theFighters);
                long theWanted;
                switch (this->mPlayer->mDifficulty) {
                case kDifficultyEasy:
                    theWanted = this->mPlayer->IsDeathmatch() ? gCPBehaviors[kCPBehaviorCarrierFightersToMaintainDM].mIntValue1 : gCPBehaviors[kCPBehaviorCarrierFightersToMaintain].mIntValue1;
                    break;
                case kDifficultyMedium:
                    theWanted = this->mPlayer->IsDeathmatch() ? gCPBehaviors[kCPBehaviorCarrierFightersToMaintainDM].mIntValue2 : gCPBehaviors[kCPBehaviorCarrierFightersToMaintain].mIntValue2;
                    break;
                default:
                    theWanted = this->mPlayer->IsDeathmatch() ? (long)gCPBehaviors[kCPBehaviorCarrierFightersToMaintainDM].mFloatValue : (long)gCPBehaviors[kCPBehaviorCarrierFightersToMaintain].mFloatValue;
                    break;
                }
                long theHave = theFighters.GetRequested();
                theWanted -= theHave;
                theHave = theFighters.GetUnits();
                theWanted -= theHave;
                if (theWanted > 0) {
                    long theType;
                    switch (EEEpochAsOriginal(theEpoch)) {   // DEVIATION: by the original's epoch (a mod's: the one it was made from)
                    case kTechEpochAtomicWW2:
                        theType = 0x55;
                        break;
                    case kTechEpochAtomicModern:
                        theType = 0x50;
                        break;
                    default:
                        theType = 0x2a8;
                        break;
                    }
                    this->mPlayer->mCivilizationManager->mUnitManager->RequestUnits(theType, theWanted, 0, 0);
                }
            }
        }
        this->mNextNavalTime = this->mPlayer->mShipMaintenanceTimer * 60000 + inTime;
    }
    return this->mNextNavalTime;
}

// FUNCTION: EXE 0x47b7fc
// Adds a pending request's count if it is for a carrier fighter
bool EECPUGatherCarrierFightersCount::CountRequest(EEUnitClass* inClass, EECPUMRequest* inRequest)
{
    bool theResult = false;
    if (inClass != NULL && this->IsFighter(inClass)) {
        this->mRequested += inRequest->mCount;
        theResult = true;
    }
    return theResult;
}

// FUNCTION: EXE 0x47b828
// Counts a carrier fighter
bool EECPUGatherCarrierFightersCount::CountUnit(EEComplexUnit* inUnit)
{
    bool theResult = false;
    if (inUnit != NULL && this->IsFighter(inUnit->mUnitClass)) {
        this->mUnits++;
        theResult = true;
    }
    return theResult;
}

// FUNCTION: EXE 0x47b84e
// Counts a carrier-fighter class's units
bool EECPUGatherCarrierFightersCount::CountUnits(EEUnitClass* inClass, std::deque<EEComplexUnit*>* inUnits)
{
    bool theResult = false;
    if (inClass != NULL && inUnits != NULL && this->IsFighter(inClass)) {
        this->mUnits += inUnits->size();
        theResult = true;
    }
    return theResult;
}

// FUNCTION: EXE 0x47b880
// Returns true for the five carrier fighter unit types
bool EECPUGatherCarrierFightersCount::IsFighter(EEUnitClass* inClass)
{
    return inClass != NULL && (inClass->mUnitType == kUnitTypeCarrierFighter11Corsair1 || inClass->mUnitType == kUnitTypeCarrierFighter12F14 ||
                               inClass->mUnitType == kUnitTypeCarrierFighter13Avenger || inClass->mUnitType == kUnitTypeCarrierFighter11Dauntless ||
                               inClass->mUnitType == kUnitTypeCarrierFighter11Zero);
}

// FUNCTION: EXE 0x47b923
// Every ship-maintenance period on space maps: tops space units up to the ship quota (freeing population if
// needed) and requests a space carrier while under 4 and fewer than the space docks
unsigned long EECPDefenseCommander::CheckSpace(unsigned long inTime)
{
    if (this->mNextSpaceTime < inTime) {
        if (gWorld.mMap->mTerrainMesh.GetIsSpaceMap()) {
            EECPUGatherSpaceUnitsCount theSpace(this->mPlayer);
            this->mPlayer->mCivilizationManager->mUnitManager->GatherUnits(theSpace);
            long theLimit;
            switch (this->mPlayer->mDifficulty) {
            case kDifficultyEasy:
                theLimit = this->mPlayer->IsDeathmatch() ? this->mPlayer->mShipsToMaintainDMEasy : this->mPlayer->mShipsToMaintainEasy;
                break;
            case kDifficultyMedium:
                theLimit = this->mPlayer->IsDeathmatch() ? this->mPlayer->mShipsToMaintainDMMedium : this->mPlayer->mShipsToMaintainMedium;
                break;
            default:
                theLimit = this->mPlayer->IsDeathmatch() ? this->mPlayer->mShipsToMaintainDMHard : this->mPlayer->mShipsToMaintainHard;
                break;
            }
            if (theSpace.GetUnits() + theSpace.GetRequested() < theLimit) {
                EECPCombatStrategy theStrategy;
                EECPAGTask theTask;
                EECPUnitRequirement theRequirement;
                long theHave = theSpace.GetUnits();
                theLimit -= theHave;
                theHave = theSpace.GetRequested();
                theLimit -= theHave;
                long theAvailable = this->mPlayer->mCombatManager->GetUnitsAvailable();
                if (theAvailable < theLimit) {
                    EEAIFOUnitsToKillForSpaceMaintenance theScorer(this->mPlayer, theLimit - theAvailable);
                    this->mPlayer->ChooseUnitsToKill(theScorer, 0);
                }
                theTask.mPlayer = this->mPlayer->mCombatManager->GetIntelligence()->GetRandomEnemy(this->mPlayer);
                theStrategy.Reset();
                theStrategy.mAddFavorites = true;
                theStrategy.mKind = 5;
                theStrategy.mSpaceShare = 100.0f;
                theStrategy.mNumUnits = theLimit;
                theStrategy.mNumRemaining = theLimit;
                theRequirement.Clear();
                theRequirement.mKind = kRequirementCounter;
                theStrategy.mRequirements.push_back(theRequirement);
                {
                    std::vector<long> theUnitIDs;
                    this->mAttackCommander->CreateGroupFromStrategy(theTask, theStrategy, theUnitIDs);
                }
            }
            EECPUGatherSpecialUnitsCount theCarriers(this->mPlayer, 0x2f3, 0);
            this->mPlayer->mCivilizationManager->mUnitManager->GatherUnits(theCarriers);
            std::vector<EEUnit*> theUnits;
            EEGetPlayerUnitsOfType(kUnitTypeSpaceDock, this->mPlayer->mPlayerID, theUnits);
            unsigned long theSize = theUnits.size();
            unsigned long theCount = theCarriers.mUnits + theCarriers.mRequested;
            if (theCount < theSize && theCount < 4)
                this->mPlayer->mCivilizationManager->mUnitManager->RequestUnits(0x2f3, 1, 0, 0);
        }
        this->mNextSpaceTime = this->mPlayer->mShipMaintenanceTimer * 60000 + inTime;
    }
    return this->mNextSpaceTime;
}

// FUNCTION: EXE 0x47bbf1
// Accepts living, collidable non-space citizens that cost population, while citizens may be killed
bool EEAIFOUnitsToKillForSpaceMaintenance::CanKill(EEComplexUnit* inUnit)
{
    return inUnit->mHitPoints > 0 && inUnit->mIsCitizen && !(inUnit->mUnitClass->mDomains & kMovementSpace) &&
           inUnit->mUnitClass->GetPopulationCost() > 0 && inUnit->mIsCollidable != 0 && (!inUnit->mIsCitizen || this->mCitizensToKill > 0);
}

// FUNCTION: EXE 0x47bc5b
// Keeps 1..10 anti-missile batteries (one more per town centre), casts cloaking from capitols near threatened
// towns, and keeps one ICBM with the missile power; returns the next check time
// port: theThreat is a double: the original keeps it on the x87 stack, unrounded
unsigned long EECPDefenseCommander::CheckSpecials(unsigned long inTime)
{
    if (this->mNextSpecialTime < inTime) {
    EETechTreeNode* theNode = this->mPlayer->GetTechTree()->Get(gUnitClassTable[kUnitType14AntiMissileBattery]->GetTechnology());
    if (theNode != NULL && !theNode->GetIsObsolete() && this->mPlayer->GetTechTree()->mCurrentEpoch >= theNode->mEpoch &&
        theNode->GetIsAvailable()) {
        std::vector<EEUnit*> theUnits;
        EEGetPlayerUnitsOfType(kUnitTypeSettlement, this->mPlayer->mPlayerID, theUnits);
        EEGetPlayerUnitsOfType(kUnitTypeTownCenter, this->mPlayer->mPlayerID, theUnits);
        EEGetPlayerUnitsOfType(kUnitTypeCapitol, this->mPlayer->mPlayerID, theUnits);
        EECPUGatherSpecialUnitsCount theAMBs(this->mPlayer, 0x2e5, 0);
        this->mPlayer->mCivilizationManager->mUnitManager->GatherUnits(theAMBs);
        unsigned long theCount = theAMBs.GetTotal();
        if (theCount >= 1) {
            if (theCount > 10) {
                EEAIFOAMBToKill theScorer;
                theScorer.mCount = theAMBs.GetTotal() - 10;
                this->mPlayer->ChooseUnitsToKill(theScorer, 0);
            } else if ((unsigned long)theAMBs.GetTotal() < theUnits.size() && theCount + 1 < 10)
                this->mPlayer->mCivilizationManager->GetUnitManager()->RequestUnits(0x2e5, 1, 0, 0);
        } else
            this->mPlayer->mCivilizationManager->GetUnitManager()->RequestUnits(0x2e5, 1, 0, 0);
    }
    if (gCivPowersManager.HasPower(this->mPlayer, kCivPowerCloaking)) {
        std::vector<EEUnit*> theUnits;
        EETileLocation theTile;
        EETileLocation theOther;
        long thePlayerID = 0;
        EEGetPlayerUnitsOfType(kUnitTypeCapitol, this->mPlayer->GetPlayerID(), theUnits);
        EECalamityClass* theCalamity = NULL;
        EECalamityManager::GetInstance()->GetCalamityClass(0x1f, theCalamity);
        for (unsigned long i = 0; i < theUnits.size(); i++) {
            EEComplexUnit* theUnit = (theUnits[i])->GetComplexUnit();
            long thePower = theUnit->GetPower();
            if (!(thePower >= theCalamity->GetCost()))
                continue;
            theTile = theUnit->GetTile();
            EETown* theTown = this->mPlayer->GetNearestTown(theTile, theOther);
            double theThreat = this->GetTownThreat(theTown, thePlayerID);
            GE3DPoint theLocation;
            if (!(theThreat > kDCCalamityThreat) ||
                theCalamity->CanCastAt(theUnit, theLocation, theUnit->GetTileX(), theUnit->GetTileY(), true, NULL) != 0)
                continue;
            theUnit->SetGoal(new EEUGCastCalamity(theUnit, NULL, theUnit->GetTileX(), theUnit->GetTileY(), 0x43d, true),
                             0, 0);
            theUnit->StartAction(kActionCalamityPreCast);
            theUnit->GetUnitClass()->ActionChanged(theUnit);
        }
    }
    if (gCivPowersManager.HasPower(this->mPlayer, kCivPowerMissileBase)) {
        EETechTreeNode* theNode2 = this->mPlayer->GetTechTree()->Get(gUnitClassTable[kUnitTypeCpICBM]->GetTechnology());
        if (theNode2 != NULL && !theNode2->GetIsObsolete() && this->mPlayer->GetTechTree()->mCurrentEpoch >= theNode2->mEpoch &&
            theNode2->GetIsAvailable()) {
            EECPUGatherSpecialUnitsCount theOthers(this->mPlayer, 0x2ee, 0);
            this->mPlayer->mCivilizationManager->GetUnitManager()->GatherUnits(theOthers);
            unsigned long theTotal = theOthers.mUnits + theOthers.mRequested;
            if (theTotal < 1)
                this->mPlayer->mCivilizationManager->GetUnitManager()->RequestUnits(0x2ee, 1, 0, 0);
        }
    }
    this->mNextSpecialTime = this->mPlayer->mShipMaintenanceTimer * 30000 + inTime;
    }
    return this->mNextSpecialTime;
}

// FUNCTION: EXE 0x47c04f
// Scores a battery for deletion: other batteries within 4 tiles minus town centres there
long EEAIFOAMBToKill::GetKillScore(EEComplexUnit* inUnit)
{
    GE3DPoint theCenter;
    std::vector<EEUnit*> theUnits;
    inUnit->GetPosition(theCenter);
    EEGetUnitsNear(theCenter, 4.0f, theUnits);
    unsigned short theAMBs = 0;
    unsigned short theTargets = 0;
    for (std::vector<EEUnit*>::iterator it = theUnits.begin(); it != theUnits.end(); it++) {
        if (*it == inUnit)
            continue;
        unsigned long theType = (*it)->mUnitClass->mUnitType;
        if (theType == kUnitType14AntiMissileBattery)
            theAMBs++;
        else if (theType == kUnitTypeCapitol || theType == kUnitTypeTownCenter || theType == kUnitTypeSettlement)
            theTargets++;
    }
    return theAMBs - theTargets;
}
