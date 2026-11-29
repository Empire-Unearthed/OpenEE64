// Art of Conquest's functions of Empire Earth/Player/EEPlayer.cpp (tools/game_switch.py): the player's functions that
// differ in Art of Conquest
#include <windows.h>
#include <vector>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GEColor.h"
#include "lle/GESurface.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/GERasterizer.h"
#include "lle/GETerrainMesh.h"
#include "ee/EETileLocation.h"
#include "lle/FSFile.h"
#include "lle/FSFileSpec.h"

#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/EEMiniMap.h"
#include "ee/EEWUnitsOffMapInfo.h"
#include "ee/EEButtonObject.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEDoppelgangerManager.h"
#include "ee/EEPPatrolGroup.h"
#include "ee/UReferenceContainer.h"
#include "ee/EEUserInterface.h"
#include "ee/EEPhysics.h"
#include "ee/EEAreaUtilities.h"
#include "lle/U2DPoint.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/UResourceFile.h"
#include "ee/EEAIArea.h"
#include "ee/EETown.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EECivPowersManager.h"
#include "ee/EEUnitClassImprovement.h"
#include "lle/NEMessage.h"
#include "ee/EESavedGroup.h"
#include "ee/EEAirTrafficControl.h"
#include "ee/EEHerd.h"
#include "ee/EEVectorIO.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EETeam.h"
#include "ee/EEUUUnitFunctor.h"
#include "lle/UIEvent.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEUIEHotKeyEvents.h"
#include "lle/U2DRectangle.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/EEAnimal.h"
#include "ee/EEStringIDs.h"
#include "lle/ISKeyCode.h"
#include "ee/EEGameVariant.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "lle/SESoundManager.h"
#include "lle/FSMemoryFile.h"
#include "ee/EESaveGameFiles.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUnitVectorItem.h"
#include "ee/EEUGPatrol.h"
#include "ee/EEActiveGroup.h"             // EEActiveGroup::ClearGoal (inline)

// the default tribute fee (0x4429bc, the unit's .rdata just before sPlayerEffects; ResetTechTree loads it as a dword)
// (provisional name)
static const float kTributeFee = 0.4f;

// the effects every player loads (0x4429c0) (provisional name)
static const unsigned long sPlayerEffects[3] = {271, 274, 275};

// Deletes each element of a vector of pointers, then clears it; returns the count (`mov eax, ebx` before ret)
// (cdecl template COMDATs 0x16d269.. after the template tail, first used by the dtor) (provisional name)
template <class V> long EEDeletePointers(V& ioVector)
{
    long i = 0;
    for (V::iterator theIterator = ioVector.begin(); theIterator != ioVector.end(); i++, theIterator++)
        delete *theIterator;
    ioVector.clear();
    return i;
}

// std::for_each's functor in the dtor: dereferences each patrol group of mPatrolGroups (0x16d2f9) (provisional name)
struct EEPDereferencer {
    void operator()(EEPPatrolGroup* inGroup) { inGroup->Dereference(); }
};

// FUNCTION: EXE 0x562297
// Destroys the player: clears and releases every unit group, its media, tech tree, air traffic, upgrades,
// towns, herds, off-map records, patrol groups and wonder/construction-site lists
EEPlayer::~EEPlayer()
{
    unsigned long theCount = this->mRunningGroups.size();
    unsigned long i;
    for (i = 0; i < theCount; i++) {
        this->mRunningGroups[i]->Clear();
        this->mRunningGroups[i]->Dereference();
    }
    this->mEvents.Clear(NULL);
    theCount = this->mFinishedGroups.size();
    for (i = 0; i < theCount; i++) {
        this->mFinishedGroups[i]->Clear();
        this->mFinishedGroups[i]->Dereference();
    }
    this->mActiveGroup->Clear();
    this->mActiveGroup->Dereference();
    this->mSelectedGroup->Clear();
    this->mSelectedGroup->Dereference();
    this->mL9B4->Clear();
    this->mL9B4->Dereference();
    for (long theGroup = 0; theGroup < 20; theGroup++) {
        this->mGroups[theGroup]->Clear();
        this->mGroups[theGroup]->Dereference();
    }
    UReferenceContainer<EEComplexUnit*>* theContainer = this->mConstructionSites;
    theContainer->Clear();
    theContainer->mItems.clear();
    if (this->mViewedUnit != NULL) {
        this->mViewedUnit->Dereference();
        this->mViewedUnit = NULL;
    }
    if (this->mSelectedViewedUnit != NULL) {
        this->mSelectedViewedUnit->Dereference();
        this->mSelectedViewedUnit = NULL;
    }
    gDoppelgangerManager.UnregisterPlayer(this);
    this->UnloadAllMedia();
    delete this->mTechnologies;
    this->mTechnologies = NULL;
    for (long theAirport = 0; theAirport < 4; theAirport++) {
        delete mAirTraffic[theAirport];
        mAirTraffic[theAirport] = NULL;
    }
    // DEVIATION (AoC as a mod): the upgrades Reset made, by the vector's size (the original: 0x367)
    for (unsigned long theClass = 0; theClass < this->mUnitClassUpgrades.size(); theClass++)
        delete this->mUnitClassUpgrades.begin()[theClass];
    this->mUnitClassUpgrades.clear();
    EEDeletePointers(this->mTowns);
    this->mTownsByID.clear();
    this->ClearUnitsToRepatrol();
    EEDeletePointers(this->mHerds);
    EEDeletePointers(this->mUnitsOffMap);
    std::for_each(this->mPatrolGroups.begin(), this->mPatrolGroups.end(), EEPDereferencer());
    this->mPatrolGroups.clear();
    delete this->mWonders;
    delete this->mConstructionSites;
    this->UnloadPlayerEffects();
}

// FUNCTION: EXE 0x562740
// Records a media item as loaded by the player (ignores NULL)
void EEPlayer::AddLoadedMedia(EEMedia* inMedia)
{
    if (inMedia != NULL)
        this->mLoadedMedia.push_back(inMedia);
}

// FUNCTION: EXE 0x562ba8
// Adds a unit to the player: counts its population, activates it in the world, marks its tech node (researched when
// built), counts vital units, unlocks the capitol technologies on the first capitol and records statistics
void EEPlayer::AddUnit(RTSUnit* inUnit, bool inKeepID)
{
    EEComplexUnit* theUnit = static_cast<EEComplexUnit*>(inUnit);
    EEComplexUnit* theComplexUnit = theUnit->GetComplexUnit();
    this->mPopulationCount += theUnit->mUnitClass->GetPopulationCost();
    RTSPlayer::AddUnit(inUnit, inKeepID);
    if (theComplexUnit != NULL && (!theComplexUnit->mUnitClass->mIsInactive || theComplexUnit->mHitPoints <= 0)
        && theComplexUnit->mPreviousPart == NULL && theComplexUnit->mTileX != -10000)
        gWorld.ActivateUnit(theComplexUnit);
    EETechTreeNode* theNode = this->mTechnologies->Get(theUnit->mUnitClass->mTechnology);
    bool theWasUnavailable = theNode != NULL && !theNode->mIsAvailable;
    this->mTechnologies->SetNodeAvailable(theUnit->mUnitClass->mTechnology, true);
    if (theUnit->GetComplexUnit() != NULL && theUnit->GetComplexUnit()->mIsBuilt && gWorld.mNumPlayers > 0)
        this->mTechnologies->Research(theUnit->mUnitClass->mTechnology, NULL);
    if (theWasUnavailable)
        this->mTechnologies->SetNodeAvailable(theUnit->mUnitClass->mTechnology, false);
    this->UnitPlaced(theUnit);
    if (!theUnit->mUnitClass->IsLandBuilding() && theUnit->mUnitClass->mIsVital
        && (theUnit->GetComplexUnit() == NULL || theUnit->GetComplexUnit()->mPreviousPart == NULL))
        this->mEndOfGameCount++;
    if (this->GetTechTree()->Get(kTechCitizen)->Contains(theUnit->mUnitClass->GetUnitType())) {
        this->mNumCapitols++;
        if (this->mNumCapitols == 1 && !UShutdownInProgress()) {
            gUserInterface->UpdateJITManufacturing();
            if (this->GetTechTree()->Get(kTechSettlement)->GetIsObsolete()) {
                this->GetTechTree()->Get(kTechTownCenter)->mIsAllowed = true;
            } else {
                this->GetTechTree()->Get(kTechSettlement)->mIsAllowed = true;
                this->GetTechTree()->Get(kTechTownCenter)->mIsAllowed = false;
            }
            this->GetTechTree()->Get(kTechCapitol)->mIsAllowed = false;
        }
    }
    if (theUnit->GetComplexUnit() == NULL || gPhysics->GetUnitSwapKind(theUnit->GetComplexUnit()) == 3)
        return;
    long theSeries = EEAddDeadUnitStatistic(theUnit);
    if (theSeries != 0)
        this->mSavedGroups.Reset(theSeries, 1);
}

// FUNCTION: EXE 0x563a25
// Returns whether a technology or unit can be produced: population, teleporter and wonder limits, cost
// (optional) and a researched producer class; sets the reason text when not
bool EEPlayer::CanProduce(long inTechnology, long inUnitClass, long inCount, bool inCheckCost, long inWonderMode, UWideString* outReason)
{
    EETechTreeNode* theNode = this->mTechnologies->Get(inTechnology);
    bool theAllowed = false;
    if (theNode != NULL && theNode->GetIsAvailable()) {
        theAllowed = true;
        if (theNode->mData->mMakesUnit) {
            EEUnitClass* theClass = gUnitClassTable[theNode->mData->mUnitClass];
            if (theClass != NULL) {
                if (theClass->mWeight == 0
                    || theClass->GetPopulationCost() + this->mPopulationCount <= this->GetExtraPopulation(theNode->mData->mUnitClass) + this->GetPopulationLimit(0)
                    || (this->mPopulationCount == this->GetPopulationLimit(0) - 1
                        && theClass->GetPopulationCost() + this->mPopulationCount <= this->GetExtraPopulation(theNode->mData->mUnitClass) + this->GetPopulationLimit(0))) {
                    theAllowed = true;
                    if (theClass->mUnitType == kUnitTypeTeleporter) {
                        theAllowed = this->mNumTeleporters < 1;
                        if (!theAllowed && outReason != NULL)
                            gResource->GetString(IDS_YOU_HAVE_ALREADY_BUILT_MAXIMUM, *outReason);
                    }
                    if (theAllowed == true && theClass->mAIKind == kAIKindHero && !gWorld.mGameOptions.mIsScenarioGame && inWonderMode != 0) {
                        if (inWonderMode == 3)
                            theAllowed = this->GetHeroCount(true, true) < this->mHeroLimit;
                        else if (inWonderMode == 1)
                            theAllowed = this->GetHeroCount(false, true) < this->mHeroLimit;
                        else if (inWonderMode == 2)
                            theAllowed = this->GetHeroCount(true, false) < this->mHeroLimit;
                        if (!theAllowed && outReason != NULL)
                            gResource->GetString(IDS_YOU_HAVE_REACHED_YOUR_POP_LIMIT, *outReason);
                    }
                } else {
                    theAllowed = false;
                    if (outReason != NULL)
                        gResource->GetString(IDS_UNIT_EXCEEDS_POP_LIMIT, *outReason);
                }
            }
        }
        if (inCheckCost == true && theAllowed) {
            theAllowed = this->CanAfford(theNode, inUnitClass, inCount);
            if (!theAllowed && outReason != NULL) {
                if (theNode->mData->mMakesUnit)
                    gResource->GetString(IDS_NOT_ENOUGH_RESOURCES_FOR_CONSTRUCTION, *outReason);
                else
                    gResource->GetString(IDS_NOT_ENOUGH_RESOURCES_TO_RESEARCH_THIS_TECHNOLOGY, *outReason);
            }
        }
        if (theAllowed) {
            theAllowed = theNode->GetNumUnitClasses() > 0;
            for (long i = theNode->GetNumUnitClasses() - 1; i >= 0 && !theAllowed; i--) {
                EEUnitClass* theClass = gUnitClassTable[theNode->GetUnitClass(i)];
                long theTechnology = theClass != NULL ? theClass->mTechnology : 100000;
                EETechTreeNode* theClassNode = this->mTechnologies->Get(theTechnology);
                theAllowed = theClassNode != NULL ? theClassNode->mIsResearched : false;
            }
        }
    }
    return theAllowed;
}

// FUNCTION: EXE 0x564003
// Handles a finished unit: registers wonders (telling the others when victory is on), counts vital
// buildings, applies the civ-power sight pulse, and updates area effects, construction sites, towns and walls
void EEPlayer::UnitCompleted(EEComplexUnit* inUnit)
{
    EECivPower thePower;
    EETechTreeNode* theNode = this->mTechnologies->Get(inUnit->GetUnitClass()->mTechnology);
    if (theNode != NULL && theNode->mData->mKind == 4) {
        inUnit->mPlayer->AddWonder(inUnit, false);
        if (gWorld.mVictoryEnabled) {
            for (unsigned long i = 0; i < gWorld.mNumPlayers; i++)
                if (gWorld.mPlayers[i] != this)
                    gWorld.mPlayers[i]->WonderStarted(inUnit);
        }
    }
    if (inUnit->GetUnitClass()->IsLandBuilding() && inUnit->mPreviousPart == NULL && inUnit->GetUnitClass()->mIsVital)
        this->mEndOfGameCount++;
    if (inUnit->GetUnitClass()->IsLandBuilding() && inUnit->GetUnitClass()->mIsVital) {
        this->mNumVitalBuildings++;
        if (this->mNumVitalBuildings == 1)
            this->EnableCamouflagePower();
    }
    if (gCivPowersManager.HasPower(this, kCivPowerExploration) &&
        (inUnit->GetUnitClass()->mUnitType == kUnitTypeTownCenter || inUnit->GetUnitClass()->mUnitType == kUnitTypeCapitol)) {
        gCivPowersManager.GetPower(kCivPowerExploration, thePower);
        this->PulseSight(true, thePower.mAmount, inUnit->mUnitID);
    }
    this->ClearFootprint(inUnit);
    if (inUnit->GetUnitClass()->mUnitType == kUnitTypeHouse)
        this->SuggestRecomputeAllAreaEffects();
    if (inUnit->GetUnitClass()->mIsWall)
        this->RemoveConstructionSite(inUnit);
    if (gLoadingSavedGame || !gGameScreenActive)
        return;
    this->AddUnitToTown(inUnit);
    if (inUnit->GetUnitClass()->mBlocksTile || inUnit->GetUnitClass()->mCategory == kUnitCategoryGate)
        gContinentManager.UpdateWallUnit(inUnit, inUnit->GetUnitClass()->mCategory == kUnitCategoryGate);
}

// FUNCTION: EXE 0x5650a3
// Returns the terrain kinds the player's citizens can cross, as passability flags 1/2/4/8
long EEPlayer::GetCitizenPassability()
{
    EEUnitStats* theStats = this->mUnitClassUpgrades[kUnitTypeCitizen];
    long theResult = 0;
    if (theStats != NULL) {
        long theFlags = theStats->mTerrainMask;
        if (theFlags & 1)
            theResult = 4;
        if (theFlags & 0x200)
            theResult |= 1;
        if (theFlags & 2)
            theResult |= 2;
        if (theFlags & 0x1000)
            theResult |= 8;
    }
    return theResult;
}

// FUNCTION: EXE 0x5652a0
// Returns whether one resource alone (the node's cost resource or any of the five) covers
// the cost, and the required statistic is reached
// NEAR: the original keeps the result in the arg-1 slot byte (+0xb) and loads mResourceCaps[k] before the call
bool EEPlayer::CanAffordSingleResource(EETechTreeNode* inNode, long inUnitClass, long inCount)
{
    bool theResult = false;
    long theResource = inNode->mData->mCostResource;
    if (theResource != 0 && inNode->mData->mRequiredStatisticValue != 0) {
        if (theResource != 1 && this->mResourceCaps[theResource] >= this->ScaleCost(inNode->GetCost(theResource, inUnitClass, 1.0f)) * inCount)
            theResult = true;
        else {
            for (unsigned long i = 2; i < 7 && !theResult; i++) {
                long theAmount = this->mResourceCaps[i];
                theResult = theAmount >= this->ScaleCost(inNode->GetCost(i, inUnitClass, 1.0f)) * inCount;
                if (theResult || (i != 6 && i != 5) || !gCivPowersManager.HasPower(this, kCivPowerMetallurgy))
                    continue;
                long theCost = this->ScaleCost((long)(inNode->GetCost(kResourceIron, inUnitClass, 1.0f) + 0.0001f)) * inCount;
                theCost += this->ScaleCost((long)(inNode->GetCost(kResourceGold, inUnitClass, 1.0f) + 0.0001f)) * inCount;
                if (this->mResourceCaps[kResourceIron] + this->mResourceCaps[kResourceGold] >= theCost)
                    theResult = true;
            }
        }
        if (theResult == true) {
            if (this->mSavedGroups.GetLastValue(inNode->mData->mRequiredStatistic) < inNode->mData->mRequiredStatisticValue)
                theResult = false;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x56542e
// Returns whether the player has every resource for a scaled cost (civ power 0x2e pools resources 5 and 6)
bool EEPlayer::CanAffordScaled(EETechTreeNode* inNode, long inUnitClass, float inScale, long inCount)
{
    bool theResult = true;
    for (unsigned long i = 2; i < 7 && theResult; i++) {
        long theAmount = this->mResourceCaps[i];
        theResult = theAmount >= this->ScaleCost((long)(inNode->GetCost(i, inUnitClass, 1.0f) * inScale + 0.0001f)) * inCount;
        if (theResult || (i != 6 && i != 5) || !gCivPowersManager.HasPower(this, kCivPowerMetallurgy))
            continue;
        long theCost = this->ScaleCost((long)(inNode->GetCost(kResourceIron, inUnitClass, 1.0f) * inScale + 0.0001f)) * inCount;
        theCost += this->ScaleCost((long)(inNode->GetCost(kResourceGold, inUnitClass, 1.0f) * inScale + 0.0001f)) * inCount;
        if (this->mResourceCaps[kResourceIron] + this->mResourceCaps[kResourceGold] >= theCost)
            theResult = true;
    }
    return theResult;
}

// FUNCTION: EXE 0x5656d7
// Under civ power 0x27, periodically makes a free unit (class 0x20 or 0x1e0) at a town center or capitol,
// playing a sound for the local player and lengthening the interval each time
void EEPlayer::UpdateFreeUnitPower()
{
    bool theCreated = false;
    if (!gCivPowersManager.HasPower(this, kCivPowerSlavery) || !(++this->mFreeUnitCounter >= this->mFreeUnitInterval))
        return;
    EEUnit* theUnit = this->mFirstUnit;
    while (theUnit != NULL && !theCreated) {
        if (theUnit->GetUnitClass()->mUnitType == kUnitTypeCapitol) {
            EEUnitClass* theClass = gPhysics->mRandom.Generate() >= 0.5f ? gUnitClassTable[kUnitTypeCitizen] : gUnitClassTable[kUnitTypeFemaleCitizen];
            theCreated = theUnit->GetUnitClass()->ProduceUnit(theUnit->GetComplexUnit(), theClass, false);
        }
        theUnit = static_cast<EEUnit*>(theUnit->mNext);
    }
    theUnit = this->mFirstUnit;
    while (theUnit != NULL && !theCreated) {
        if (theUnit->GetUnitClass()->mUnitType == kUnitTypeTownCenter) {
            EEUnitClass* theClass = gPhysics->mRandom.Generate() >= 0.5f ? gUnitClassTable[kUnitTypeCitizen] : gUnitClassTable[kUnitTypeFemaleCitizen];
            theCreated = theUnit->GetUnitClass()->ProduceUnit(theUnit->GetComplexUnit(), theClass, false);
        }
        theUnit = static_cast<EEUnit*>(theUnit->mNext);
    }
    if (theCreated != true)
        return;
    this->mFreeUnitCounter = 0;
    if (::gWorld.GetCurrentPlayer() == this) {
        EESoundObject* theSound = EESoundObject::Get(kSoundSlavery);
        gSoundManager->Play(theSound->GetSampleID(), 1.0f, 0.0f, 1.0f, false, NULL);
    }
    this->mFreeUnitInterval++;
}

// FUNCTION: EXE 0x565813
// Resets the player to its starting state: new selection and control groups, upgrades, tech tree and
// air traffic, zeroed counters and default settings, then loads the player effects
void EEPlayer::Reset()
{
    this->mActiveGroup = new EESelectedGroup(this);
    this->mSelectedGroup = new EESelectedGroup(this);
    this->mL9B4 = new EESelectedGroup(this);
    for (unsigned long i = 0; i < 20; i++)
        this->mGroups[i] = new EESavedGroup(this, i + 1);
    unsigned long theCount = this->mRunningGroups.size();
    for (unsigned long j = 0; j < theCount; j++) {
        this->mRunningGroups[j]->Clear();
        this->mRunningGroups[j]->Dereference();
    }
    this->mRunningGroups.clear();
    this->mActiveGroup->Clear();
    for (unsigned long k = 0; k < 20; k++)
        this->mGroups[k]->Clear();
    if (this->mViewedUnit != NULL) {
        this->mViewedUnit->Dereference();
        this->mViewedUnit = NULL;
    }
    for (long theResource = 2; theResource < 7; theResource++)
        this->mResourceCaps[theResource] = 0;
    this->mSavedGroups.Clear();
    this->mSavedGroups.SetName(this->GetName());
    for (unsigned long thePlayer = 0; thePlayer <= 16; thePlayer++)
        this->mEnemies[thePlayer] = this->mPlayerID != thePlayer;
    // DEVIATION (AoC as a mod): an upgrade per entry of the class table, by its size (the original: 0x367)
    this->mUnitClassUpgrades.resize(gUnitClassTableSize);
    for (long theClass = 0; theClass < (long)gUnitClassTableSize; theClass++) {
        if (gUnitClassTable[theClass] != NULL)
            this->mUnitClassUpgrades[theClass] = new EEUnitClassUpgrade(gUnitClassTable[theClass]);
        else
            this->mUnitClassUpgrades[theClass] = NULL;
    }
    this->mTechnologies = new EETechTree;
    *this->mTechnologies = gTechTree;
    for (long theAirport = 0; theAirport < 4; theAirport++)
        mAirTraffic[theAirport] = new EEAirTrafficControl(this);
    this->mConversionFactor = 1.0f;
    this->mHighGroundBonus = 0.0f;
    this->mPopulationCount = 0;
    this->mEndOfGameCount = 0;
    this->mNumHeroes = 0;
    this->mHeroLimit = 1;
    this->mNumHeroesInProduction = 0;
    this->mPopLimit = 0;
    this->mNumCapitols = 0;
    this->mSharedLOS = true;
    this->mChatType = 1;
    this->mTributeFee = kTributeFee;
    this->mShareBonus = 0;
    this->mPopulationLimitBonus = 0;
    this->mBB44 = false;
    this->mInstantBuild = false;
    this->mJITManufacturing = false;
    this->mLAF0 = 0;
    this->mHealsUnits = false;
    this->mHealedUnitSet = NULL;
    this->mGameResult = 0;
    this->mMaxStartingCitizens = gWorldTable.GetLongValue(48);
    this->mMiningLimit = gWorldTable.GetLongValue(22);
    this->mHealTimer = 0.0f;
    this->mAreaConversion = false;
    this->mBehindFirewall = false;
    this->mDisconnected = false;
    this->mBB42 = false;
    this->mCivilizationLocked = false;
    this->mCivilizationChosen = false;
    this->mCivUpgradesPurchased = false;
    this->mShiftMode = false;
    this->mLastAcknowledgementTime = 0;
    this->mLastAcknowledgedGroup = 0;
    this->mEarthquakeShaken = false;
    this->mFreeUnitCounter = 0;
    this->mFreeUnitInterval = 1;
    this->mNumTeleporters = 0;
    for (long theStat = 0; theStat < 10; theStat++)
        this->mTributes[theStat] = 0;
    for (unsigned long theOther = 0; theOther <= 16; theOther++) {
        this->mDamageFrom[theOther] = 0;
        this->mSendChatMessage[theOther] = true;
    }
    this->mNumAttacks = 0;
    this->mCombatState = 0;
    // DEVIATION (AoC as a mod): "no cheat unit class" is the class table's size, gUnitClassTableSize, in both games
    // (the original: 0x300, Art of Conquest's 0x367; under a mod the table may be larger)
    this->mHackUnitClass = gUnitClassTableSize;
    for (long theValue = 0; theValue < 10; theValue++)
        this->mScenarioVariables[theValue] = 0;
    this->mEvents.Clear(this);
    memset(this->mResourceTrade, 0, sizeof(this->mResourceTrade));
    memset(this->mInsuranceRefunds, 0, sizeof(this->mInsuranceRefunds));
    this->mNumVitalBuildings = 0;
    this->LoadPlayerEffects();
}

// FUNCTION: EXE 0x565cfa
// Loads the player's state from a saved game (the mirror of Save); returns the read status, some reads' errors ignored
// One reader per saved-game era (minor version < 0xd7, < 0xe1, < 0xe8, later), each with its own assertion
// sites, as in the original
long EEPlayer::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    std::vector<long> theUnused;
    long theRows = 0;
    long theColumns = 0;
    unsigned long theCount = 0;
    unsigned long theGoalCounter = 0;
    unsigned long theFormatVersion;
    unsigned long theID;
    long theResult = kErrorOK;
    unsigned long i;
    if (inMajorVersion == 0 && inMinorVersion < 0xd7) {
        for (i = 0; i < 10 && theResult == kErrorOK; i++)
            theResult = inFile.Read(this->mScenarioVariables[i]);
        inFile.Read(theCount);
        long theUpgradeResult = inFile.Read(theFormatVersion);
        EEUnitClassUpgrade* theDummyUpgrade = NULL;
        for (i = 0; i < 0x367; i++) {
            if (gUnitClassTable[i] != NULL) {
                theDummyUpgrade = new EEUnitClassUpgrade(gUnitClassTable[i]);
                break;
            }
        }

        ESVERIFY_AT(theDummyUpgrade != NULL, 4282);
        for (i = 0; theUpgradeResult == kErrorOK && i < theCount; i++) {
            theUpgradeResult = inFile.Read(theID);
            if (theUpgradeResult != kErrorOK)
                continue;
            if (theID < 0x367 && this->mUnitClassUpgrades[theID] != NULL)
                this->mUnitClassUpgrades[theID]->Load(inMajorVersion, inMinorVersion, inFile);
            else
                theUpgradeResult = theDummyUpgrade->Load(inMajorVersion, inMinorVersion, inFile);
        }
        delete theDummyUpgrade;
        RTSPlayer::Load(inMajorVersion, inMinorVersion, inFile);
        theResult = inFile.Read(theGoalCounter);
        if (theResult == kErrorOK)
            sGoalCounter = theGoalCounter;
        delete this->mTechnologies;
        this->mTechnologies = NULL;
        bool theHaveTechTree;
        theResult = inFile.Read(theHaveTechTree);
        if (theResult == kErrorOK) {
            theResult = kErrorOK;
            if (theHaveTechTree) {
                this->mTechnologies = new EETechTree;
                *this->mTechnologies = gTechTree;
                this->mTechnologies->SetPlayerIndex(this->mPlayerID);
                this->mTechnologies->SetPlayer(this);
                theResult = this->mTechnologies->Load(inMajorVersion, inMinorVersion, inFile);
            }
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mPopLimit);
            if (theResult == kErrorOK)
                theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                for (i = 0; i < theCount && theResult == kErrorOK; i++)
                    theResult = inFile.Read(this->mResourceCaps[i]);
                if (theResult == kErrorOK) {
                    long thePatrolResult = inFile.Read(theCount);
                    if (thePatrolResult == kErrorOK && theCount > 0) {
                        this->mPatrolGroups.clear();
                        for (i = 0; i < theCount && thePatrolResult == kErrorOK; i++) {
                            EEPPatrolGroup* theGroup = new EEPPatrolGroup;
                            thePatrolResult = theGroup->Load(inMajorVersion, inMinorVersion, &inFile);
                            if (thePatrolResult == kErrorOK)
                                this->AddPatrolGroup(theGroup);
                            theGroup->Dereference();
                        }
                    }
                }
            }
        }
        // These calls intentionally discard their results in the original, even after a prior record failed.
        this->mSavedGroups.Load(inMajorVersion, inMinorVersion, inFile);
        inFile.Read(this->mPopulationCount);
        theResult = inFile.Read(this->mEndOfGameCount);
        for (i = 0; i < 17 && theResult == kErrorOK; i++) {
            theResult = inFile.Read(this->mEnemies[i]);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mSendChatMessage[i]);
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount && theResult == kErrorOK; i++)
                theResult = mAirTraffic[i]->Load(inMajorVersion, inMinorVersion, &inFile);
            if (theResult == kErrorOK)
                theResult = this->mActiveGroup->Load(inMajorVersion, inMinorVersion, inFile);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mCombatState);
            if (theResult == kErrorOK)
                theResult = inFile.Read(theFormatVersion); // Original reads/discards the saved mNumCapitols word.
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mSharedLOS);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mChatType);
            if (theResult == kErrorOK)
                theResult = this->mCivilization.Load(inMajorVersion, inMinorVersion, inFile);
        }
        for (i = 0; i < 20; i++)
            if (theResult == kErrorOK)
                theResult = this->mGroups[i]->Load(inMajorVersion, inMinorVersion, inFile);
        if (theResult == kErrorOK)
            theResult = this->mCivilizationFile.Load(inFile);
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount; i++) {
                theResult = inFile.Read(theID);
                if (theResult != kErrorOK)
                    continue;
                theResult = inFile.Read(this->mQueuedImprovements[theID].first);
                if (theResult == kErrorOK)
                    theResult = FSLoadVector(inFile, this->mQueuedImprovements[theID].second, UString("Queued Improvements"));
            }
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                long theUnitID;
                theResult = inFile.Read(theUnitID);
                if (theResult == kErrorOK)
                    this->mConstructionSiteIDs.push_back(theUnitID);
            }
        }
        if (theResult == kErrorOK) {
            theCount = 0;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                this->mHerds.resize(theCount, NULL);
                for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                    this->mHerds[i] = new EEHerd;
                    theResult = this->mHerds[i]->Load(inMajorVersion, inMinorVersion, inFile);
                }
            }
        }
        if (theResult == kErrorOK) {
            theResult = inFile.Read(theRows);
            if (theResult == kErrorOK) {
                theResult = inFile.Read(theColumns);
                for (unsigned long r = 0; r < theRows; r++)
                    for (unsigned long c = 0; c < theColumns && theResult == kErrorOK; c++)
                        theResult = inFile.Read(this->mTributes[r * 5 + c]);
            }
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mGameResult);
        if (theResult == kErrorOK)
            theResult = this->mEvents.Load(inMajorVersion, inMinorVersion, inFile);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mHighGroundBonus);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mHealTimer);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mDisconnected);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivilizationLocked);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivilizationChosen);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivUpgradesPurchased);
        return theResult;
    }
    else if (inMajorVersion == 0 && inMinorVersion < 0xe1) {
        for (i = 0; i < 10 && theResult == kErrorOK; i++)
            theResult = inFile.Read(this->mScenarioVariables[i]);
        inFile.Read(theCount);
        long theUpgradeResult = inFile.Read(theFormatVersion);
        EEUnitClassUpgrade* theDummyUpgrade = NULL;
        for (i = 0; i < 0x367; i++) {
            if (gUnitClassTable[i] != NULL) {
                theDummyUpgrade = new EEUnitClassUpgrade(gUnitClassTable[i]);
                break;
            }
        }

        ESVERIFY_AT(theDummyUpgrade != NULL, 4610);
        for (i = 0; theUpgradeResult == kErrorOK && i < theCount; i++) {
            theUpgradeResult = inFile.Read(theID);
            if (theUpgradeResult != kErrorOK)
                continue;
            if (theID < 0x367 && this->mUnitClassUpgrades[theID] != NULL)
                this->mUnitClassUpgrades[theID]->Load(inMajorVersion, inMinorVersion, inFile);
            else
                theUpgradeResult = theDummyUpgrade->Load(inMajorVersion, inMinorVersion, inFile);
        }
        delete theDummyUpgrade;
        RTSPlayer::Load(inMajorVersion, inMinorVersion, inFile);
        theResult = inFile.Read(theGoalCounter);
        if (theResult == kErrorOK)
            sGoalCounter = theGoalCounter;
        delete this->mTechnologies;
        this->mTechnologies = NULL;
        bool theHaveTechTree;
        theResult = inFile.Read(theHaveTechTree);
        if (theResult == kErrorOK) {
            theResult = kErrorOK;
            if (theHaveTechTree) {
                this->mTechnologies = new EETechTree;
                *this->mTechnologies = gTechTree;
                this->mTechnologies->SetPlayerIndex(this->mPlayerID);
                this->mTechnologies->SetPlayer(this);
                theResult = this->mTechnologies->Load(inMajorVersion, inMinorVersion, inFile);
            }
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mPopLimit);
            if (theResult == kErrorOK)
                theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                for (i = 0; i < theCount && theResult == kErrorOK; i++)
                    theResult = inFile.Read(this->mResourceCaps[i]);
                if (theResult == kErrorOK) {
                    long thePatrolResult = inFile.Read(theCount);
                    if (thePatrolResult == kErrorOK && theCount > 0) {
                        this->mPatrolGroups.clear();
                        for (i = 0; i < theCount && thePatrolResult == kErrorOK; i++) {
                            EEPPatrolGroup* theGroup = new EEPPatrolGroup;
                            thePatrolResult = theGroup->Load(inMajorVersion, inMinorVersion, &inFile);
                            if (thePatrolResult == kErrorOK)
                                this->AddPatrolGroup(theGroup);
                            theGroup->Dereference();
                        }
                    }
                }
            }
        }
        // These calls intentionally discard their results in the original, even after a prior record failed.
        this->mSavedGroups.Load(inMajorVersion, inMinorVersion, inFile);
        inFile.Read(this->mPopulationCount);
        theResult = inFile.Read(this->mEndOfGameCount);
        for (i = 0; i < 17 && theResult == kErrorOK; i++) {
            theResult = inFile.Read(this->mEnemies[i]);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mSendChatMessage[i]);
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount && theResult == kErrorOK; i++)
                theResult = mAirTraffic[i]->Load(inMajorVersion, inMinorVersion, &inFile);
            if (theResult == kErrorOK)
                theResult = this->mActiveGroup->Load(inMajorVersion, inMinorVersion, inFile);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mCombatState);
            if (theResult == kErrorOK)
                theResult = inFile.Read(theFormatVersion); // Original reads/discards the saved mNumCapitols word.
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mSharedLOS);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mChatType);
            if (theResult == kErrorOK)
                theResult = this->mCivilization.Load(inMajorVersion, inMinorVersion, inFile);
        }
        for (i = 0; i < 20; i++)
            if (theResult == kErrorOK)
                theResult = this->mGroups[i]->Load(inMajorVersion, inMinorVersion, inFile);
        if (theResult == kErrorOK)
            theResult = this->mCivilizationFile.Load(inFile);
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount; i++) {
                theResult = inFile.Read(theID);
                if (theResult != kErrorOK)
                    continue;
                theResult = inFile.Read(this->mQueuedImprovements[theID].first);
                if (theResult == kErrorOK)
                    theResult = FSLoadVector(inFile, this->mQueuedImprovements[theID].second, UString("Queued Improvements"));
            }
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                long theUnitID;
                theResult = inFile.Read(theUnitID);
                if (theResult == kErrorOK)
                    this->mConstructionSiteIDs.push_back(theUnitID);
            }
        }
        if (theResult == kErrorOK) {
            theCount = 0;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                this->mHerds.resize(theCount, NULL);
                for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                    this->mHerds[i] = new EEHerd;
                    theResult = this->mHerds[i]->Load(inMajorVersion, inMinorVersion, inFile);
                }
            }
        }
        if (theResult == kErrorOK) {
            theResult = inFile.Read(theRows);
            if (theResult == kErrorOK) {
                theResult = inFile.Read(theColumns);
                for (unsigned long r = 0; r < theRows; r++)
                    for (unsigned long c = 0; c < theColumns && theResult == kErrorOK; c++)
                        theResult = inFile.Read(this->mTributes[r * 5 + c]);
            }
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mGameResult);
        if (theResult == kErrorOK)
            theResult = this->mEvents.Load(inMajorVersion, inMinorVersion, inFile);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mHighGroundBonus);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mHealTimer);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mDisconnected);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivilizationLocked);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivilizationChosen);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivUpgradesPurchased);
        if (theResult == kErrorOK) {
            theCount = 0;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                this->mUnitsOffMap.resize(theCount, NULL);
                for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                    this->mUnitsOffMap[i] = new EEWUnitsOffMapInfo;
                    theResult = this->mUnitsOffMap[i]->Load(inMajorVersion, inMinorVersion, inFile);
                }
            }
        }
        return theResult;
    }
    else if (inMajorVersion == 0 && inMinorVersion < 0xe8) {
        for (i = 0; i < 10 && theResult == kErrorOK; i++)
            theResult = inFile.Read(this->mScenarioVariables[i]);
        inFile.Read(theCount);
        long theUpgradeResult = inFile.Read(theFormatVersion);
        EEUnitClassUpgrade* theDummyUpgrade = NULL;
        for (i = 0; i < 0x367; i++) {
            if (gUnitClassTable[i] != NULL) {
                theDummyUpgrade = new EEUnitClassUpgrade(gUnitClassTable[i]);
                break;
            }
        }

        ESVERIFY_AT(theDummyUpgrade != NULL, 4960);
        for (i = 0; theUpgradeResult == kErrorOK && i < theCount; i++) {
            theUpgradeResult = inFile.Read(theID);
            if (theUpgradeResult != kErrorOK)
                continue;
            if (theID < 0x367 && this->mUnitClassUpgrades[theID] != NULL)
                this->mUnitClassUpgrades[theID]->Load(inMajorVersion, inMinorVersion, inFile);
            else
                theUpgradeResult = theDummyUpgrade->Load(inMajorVersion, inMinorVersion, inFile);
        }
        delete theDummyUpgrade;
        RTSPlayer::Load(inMajorVersion, inMinorVersion, inFile);
        theResult = inFile.Read(theGoalCounter);
        if (theResult == kErrorOK)
            sGoalCounter = theGoalCounter;
        delete this->mTechnologies;
        this->mTechnologies = NULL;
        bool theHaveTechTree;
        theResult = inFile.Read(theHaveTechTree);
        if (theResult == kErrorOK) {
            theResult = kErrorOK;
            if (theHaveTechTree) {
                this->mTechnologies = new EETechTree;
                *this->mTechnologies = gTechTree;
                this->mTechnologies->SetPlayerIndex(this->mPlayerID);
                this->mTechnologies->SetPlayer(this);
                theResult = this->mTechnologies->Load(inMajorVersion, inMinorVersion, inFile);
            }
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mPopLimit);
            if (theResult == kErrorOK)
                theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                for (i = 0; i < theCount && theResult == kErrorOK; i++)
                    theResult = inFile.Read(this->mResourceCaps[i]);
                if (theResult == kErrorOK) {
                    long thePatrolResult = inFile.Read(theCount);
                    if (thePatrolResult == kErrorOK && theCount > 0) {
                        this->mPatrolGroups.clear();
                        for (i = 0; i < theCount && thePatrolResult == kErrorOK; i++) {
                            EEPPatrolGroup* theGroup = new EEPPatrolGroup;
                            thePatrolResult = theGroup->Load(inMajorVersion, inMinorVersion, &inFile);
                            if (thePatrolResult == kErrorOK)
                                this->AddPatrolGroup(theGroup);
                            theGroup->Dereference();
                        }
                    }
                }
            }
        }
        // These calls intentionally discard their results in the original, even after a prior record failed.
        this->mSavedGroups.Load(inMajorVersion, inMinorVersion, inFile);
        inFile.Read(this->mPopulationCount);
        theResult = inFile.Read(this->mEndOfGameCount);
        for (i = 0; i < 17 && theResult == kErrorOK; i++) {
            theResult = inFile.Read(this->mEnemies[i]);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mSendChatMessage[i]);
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount && theResult == kErrorOK; i++)
                theResult = mAirTraffic[i]->Load(inMajorVersion, inMinorVersion, &inFile);
            if (theResult == kErrorOK)
                theResult = this->mActiveGroup->Load(inMajorVersion, inMinorVersion, inFile);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mCombatState);
            if (theResult == kErrorOK)
                theResult = inFile.Read(theFormatVersion); // Original reads/discards the saved mNumCapitols word.
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mSharedLOS);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mChatType);
            if (theResult == kErrorOK)
                theResult = this->mCivilization.Load(inMajorVersion, inMinorVersion, inFile);
        }
        for (i = 0; i < 20; i++)
            if (theResult == kErrorOK)
                theResult = this->mGroups[i]->Load(inMajorVersion, inMinorVersion, inFile);
        if (theResult == kErrorOK)
            theResult = this->mCivilizationFile.Load(inFile);
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount; i++) {
                theResult = inFile.Read(theID);
                if (theResult != kErrorOK)
                    continue;
                theResult = inFile.Read(this->mQueuedImprovements[theID].first);
                if (theResult == kErrorOK)
                    theResult = FSLoadVector(inFile, this->mQueuedImprovements[theID].second, UString("Queued Improvements"));
            }
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                long theUnitID;
                theResult = inFile.Read(theUnitID);
                if (theResult == kErrorOK)
                    this->mConstructionSiteIDs.push_back(theUnitID);
            }
        }
        if (theResult == kErrorOK) {
            theCount = 0;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                this->mHerds.resize(theCount, NULL);
                for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                    this->mHerds[i] = new EEHerd;
                    theResult = this->mHerds[i]->Load(inMajorVersion, inMinorVersion, inFile);
                }
            }
        }
        if (theResult == kErrorOK) {
            theResult = inFile.Read(theRows);
            if (theResult == kErrorOK) {
                theResult = inFile.Read(theColumns);
                for (unsigned long r = 0; r < theRows; r++)
                    for (unsigned long c = 0; c < theColumns && theResult == kErrorOK; c++)
                        theResult = inFile.Read(this->mTributes[r * 5 + c]);
            }
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mGameResult);
        if (theResult == kErrorOK)
            theResult = this->mEvents.Load(inMajorVersion, inMinorVersion, inFile);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mHighGroundBonus);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mHealTimer);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mDisconnected);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivilizationLocked);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivilizationChosen);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivUpgradesPurchased);
        if (theResult == kErrorOK) {
            theCount = 0;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                this->mUnitsOffMap.resize(theCount, NULL);
                for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                    this->mUnitsOffMap[i] = new EEWUnitsOffMapInfo;
                    theResult = this->mUnitsOffMap[i]->Load(inMajorVersion, inMinorVersion, inFile);
                }
            }
        }
        if (theResult == kErrorOK) {
            theCount = 0;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                    long theUnitID;
                    theResult = inFile.Read(theUnitID);
                    if (theResult == kErrorOK)
                        this->mWonderIDs.push_back(theUnitID);
                }
            }
        }
        if (inMajorVersion == 0 && inMinorVersion < 0xe2) {
            this->mWonders->Clear();
            this->mWonders->mItems.clear();
        }
        return theResult;
    }
    else {
        for (i = 0; i < 10 && theResult == kErrorOK; i++)
            theResult = inFile.Read(this->mScenarioVariables[i]);
        inFile.Read(theCount);
        long theUpgradeResult = inFile.Read(theFormatVersion);
        EEUnitClassUpgrade* theDummyUpgrade = NULL;
        for (i = 0; i < 0x367; i++) {
            if (gUnitClassTable[i] != NULL) {
                theDummyUpgrade = new EEUnitClassUpgrade(gUnitClassTable[i]);
                break;
            }
        }

        ESVERIFY_AT(theDummyUpgrade != NULL, 5331);
        for (i = 0; theUpgradeResult == kErrorOK && i < theCount; i++) {
            theUpgradeResult = inFile.Read(theID);
            if (theUpgradeResult != kErrorOK)
                continue;
            if (theID < 0x367 && this->mUnitClassUpgrades[theID] != NULL)
                this->mUnitClassUpgrades[theID]->Load(inMajorVersion, inMinorVersion, inFile);
            else
                theUpgradeResult = theDummyUpgrade->Load(inMajorVersion, inMinorVersion, inFile);
        }
        delete theDummyUpgrade;
        RTSPlayer::Load(inMajorVersion, inMinorVersion, inFile);
        theResult = inFile.Read(theGoalCounter);
        if (theResult == kErrorOK)
            sGoalCounter = theGoalCounter;
        delete this->mTechnologies;
        this->mTechnologies = NULL;
        bool theHaveTechTree;
        theResult = inFile.Read(theHaveTechTree);
        if (theResult == kErrorOK) {
            theResult = kErrorOK;
            if (theHaveTechTree) {
                this->mTechnologies = new EETechTree;
                *this->mTechnologies = gTechTree;
                this->mTechnologies->SetPlayerIndex(this->mPlayerID);
                this->mTechnologies->SetPlayer(this);
                theResult = this->mTechnologies->Load(inMajorVersion, inMinorVersion, inFile);
            }
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mPopLimit);
            if (theResult == kErrorOK)
                theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                for (i = 0; i < theCount && theResult == kErrorOK; i++)
                    theResult = inFile.Read(this->mResourceCaps[i]);
                if (theResult == kErrorOK) {
                    long thePatrolResult = inFile.Read(theCount);
                    if (thePatrolResult == kErrorOK && theCount > 0) {
                        this->mPatrolGroups.clear();
                        for (i = 0; i < theCount && thePatrolResult == kErrorOK; i++) {
                            EEPPatrolGroup* theGroup = new EEPPatrolGroup;
                            thePatrolResult = theGroup->Load(inMajorVersion, inMinorVersion, &inFile);
                            if (thePatrolResult == kErrorOK)
                                this->AddPatrolGroup(theGroup);
                            theGroup->Dereference();
                        }
                    }
                }
            }
        }
        // These calls intentionally discard their results in the original, even after a prior record failed.
        this->mSavedGroups.Load(inMajorVersion, inMinorVersion, inFile);
        inFile.Read(this->mPopulationCount);
        theResult = inFile.Read(this->mEndOfGameCount);
        for (i = 0; i < 17 && theResult == kErrorOK; i++) {
            theResult = inFile.Read(this->mEnemies[i]);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mSendChatMessage[i]);
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount && theResult == kErrorOK; i++)
                theResult = mAirTraffic[i]->Load(inMajorVersion, inMinorVersion, &inFile);
            if (theResult == kErrorOK)
                theResult = this->mActiveGroup->Load(inMajorVersion, inMinorVersion, inFile);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mCombatState);
            if (theResult == kErrorOK)
                theResult = inFile.Read(theFormatVersion); // Original reads/discards the saved mNumCapitols word.
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mSharedLOS);
            if (theResult == kErrorOK)
                theResult = inFile.Read(this->mChatType);
            if (theResult == kErrorOK)
                theResult = this->mCivilization.Load(inMajorVersion, inMinorVersion, inFile);
        }
        for (i = 0; i < 20; i++)
            if (theResult == kErrorOK)
                theResult = this->mGroups[i]->Load(inMajorVersion, inMinorVersion, inFile);
        if (theResult == kErrorOK)
            theResult = this->mCivilizationFile.Load(inFile);
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount; i++) {
                theResult = inFile.Read(theID);
                if (theResult != kErrorOK)
                    continue;
                theResult = inFile.Read(this->mQueuedImprovements[theID].first);
                if (theResult == kErrorOK)
                    theResult = FSLoadVector(inFile, this->mQueuedImprovements[theID].second, UString("Queued Improvements"));
            }
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(theCount);
        if (theResult == kErrorOK) {
            for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                long theUnitID;
                theResult = inFile.Read(theUnitID);
                if (theResult == kErrorOK)
                    this->mConstructionSiteIDs.push_back(theUnitID);
            }
        }
        if (theResult == kErrorOK) {
            theCount = 0;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                this->mHerds.resize(theCount, NULL);
                for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                    this->mHerds[i] = new EEHerd;
                    theResult = this->mHerds[i]->Load(inMajorVersion, inMinorVersion, inFile);
                }
            }
        }
        if (theResult == kErrorOK) {
            theResult = inFile.Read(theRows);
            if (theResult == kErrorOK) {
                theResult = inFile.Read(theColumns);
                for (unsigned long r = 0; r < theRows; r++)
                    for (unsigned long c = 0; c < theColumns && theResult == kErrorOK; c++)
                        theResult = inFile.Read(this->mTributes[r * 5 + c]);
            }
        }
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mGameResult);
        if (theResult == kErrorOK)
            theResult = this->mEvents.Load(inMajorVersion, inMinorVersion, inFile);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mHighGroundBonus);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mHealTimer);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mDisconnected);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivilizationLocked);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivilizationChosen);
        if (theResult == kErrorOK)
            theResult = inFile.Read(this->mCivUpgradesPurchased);
        if (theResult == kErrorOK) {
            theCount = 0;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                this->mUnitsOffMap.resize(theCount, NULL);
                for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                    this->mUnitsOffMap[i] = new EEWUnitsOffMapInfo;
                    theResult = this->mUnitsOffMap[i]->Load(inMajorVersion, inMinorVersion, inFile);
                }
            }
        }
        if (theResult == kErrorOK) {
            theCount = 0;
            theResult = inFile.Read(theCount);
            if (theResult == kErrorOK) {
                for (i = 0; i < theCount && theResult == kErrorOK; i++) {
                    long theUnitID;
                    theResult = inFile.Read(theUnitID);
                    if (theResult == kErrorOK)
                        this->mWonderIDs.push_back(theUnitID);
                }
            }
        }
        if (inMajorVersion == 0 && inMinorVersion < 0xe2) {
            this->mWonders->Clear();
            this->mWonders->mItems.clear();
        }
        if (inMajorVersion == 0 && inMinorVersion < 0xe9)
            this->mFreeUnitCounter = 0;
        else
            theResult = inFile.Read(this->mFreeUnitCounter);
        if (theResult == kErrorOK) {
            if (inMajorVersion != 0 || inMinorVersion > 0xf0)
                for (i = 0; i < theColumns && theResult == kErrorOK; i++)
                    theResult = inFile.Read(this->mResourceTrade[i]);
            if (inMajorVersion != 0 || inMinorVersion > 0xf1)
                for (i = 0; i < theColumns && theResult == kErrorOK; i++)
                    theResult = inFile.Read(this->mInsuranceRefunds[i]);
            if (theResult == kErrorOK && (inMajorVersion != 0 || inMinorVersion >= 0xf5))
                theResult = inFile.Read(this->mNumVitalBuildings);
            if (theResult == kErrorOK && (inMajorVersion != 0 || inMinorVersion > 0xf5))
                theResult = inFile.Read(this->mFreeUnitInterval);
        }
        return theResult;
    }
}

// FUNCTION: EXE 0x56843f
// Removes a media item from the player's loaded-media list; returns whether it was there
bool EEPlayer::RemoveLoadedMedia(EEMedia* inMedia)
{
    std::vector<EEMedia*>::iterator theIterator = std::find(this->mLoadedMedia.begin(), this->mLoadedMedia.end(), inMedia);
    bool theResult = false;
    if (theIterator != this->mLoadedMedia.end()) {
        this->mLoadedMedia.erase(theIterator);
        theResult = true;
    }
    return theResult;
}

// FUNCTION: EXE 0x5690ca
// Relinks the player after a load: towns, construction sites, wonders, groups, herds, events, queued improvements
// and off-map units are rebuilt from saved IDs; returns the status of the last step
// NEAR: inline budget (the original calls begin() out of line for mPatrolGroups[i] and mConstructionSiteIDs[j]), register allocation
// (the GetAvailablePoints test is != 0 here; the original compares unsigned, jbe)
long EEPlayer::RepairPointers(unsigned long inFirst, unsigned long inSecond)
{
    std::map<unsigned long, std::pair<float, std::vector<unsigned long> > >::iterator theIterator;
    std::vector<unsigned long> theImprovements;
    std::vector<long> theUnused;
    long theResult;
    unsigned long i;
    this->mCivilization.Reapply(this, inFirst, inSecond);
    RTSPlayer::RepairPointers(inFirst, inSecond);
    for (i = 0; i < this->mPatrolGroups.size(); i++)
        this->mPatrolGroups[i]->RepairPointers(inFirst, inSecond);
    for (long theAirport = 0; theAirport < 4; theAirport++)
        theResult = mAirTraffic[theAirport]->RepairPointers(inFirst, inSecond);
    this->mLoadedUnitIDs.clear();
    if (this->GetPlayerID() >= 1) {
        for (EEUnit* theUnit = this->mFirstUnit; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext))
            if (theUnit->GetComplexUnit() != NULL)
                this->AddUnitToTown(theUnit->GetComplexUnit());
    }
    if (!this->mCivilization.GetNoPointsAdded() && this->mCivilization.GetAvailablePoints() != 0)
        theResult = EESetCivBuilderButtonBlinking(true);
    unsigned long j;
    for (j = 0; j < this->mConstructionSiteIDs.size(); j++) {
        RTSUnit* theUnit = gWorld.GetUnit(this->mConstructionSiteIDs[j]);
        if (theUnit != NULL && theUnit->mTileNode != NULL)
            this->mConstructionSites->Add(static_cast<EEUnit*>(theUnit)->mComplexUnit);
    }
    this->mConstructionSiteIDs.clear();
    for (j = 0; j < this->mWonderIDs.size(); j++) {
        RTSUnit* theUnit = gWorld.GetUnit(this->mWonderIDs[j]);
        if (theUnit != NULL && theUnit->mTileNode != NULL)
            this->mWonders->Add(static_cast<EEUnit*>(theUnit)->mComplexUnit);
    }
    this->mWonderIDs.clear();
    this->RecountPopulation();
    if (theResult == kErrorOK)
        this->mActiveGroup->RepairPointers(inFirst, inSecond);
    for (long theGroup = 0; theGroup < 20; theGroup++)
        this->mGroups[theGroup]->RepairPointers(inFirst, inSecond);
    for (unsigned long theHerd = 0; theHerd < this->mHerds.size(); theHerd++)
        this->mHerds[theHerd]->RepairPointers(inFirst, inSecond);
    this->RegisterHerds();
    theResult = this->mEvents.RepairEvents(this, inFirst, inSecond);
    theIterator = this->mQueuedImprovements.begin();
    while (theIterator != this->mQueuedImprovements.end()) {
        theImprovements.clear();
        theImprovements = (*theIterator).second.second;
        (*theIterator).second.second.clear();
        for (unsigned long k = 0; k < theImprovements.size(); k++)
            this->QueueImprovement((*theIterator).first, theImprovements[k], false, true);
        if ((*theIterator).second.second.size() > 0)
            theIterator++;
        else
            theIterator = this->mQueuedImprovements.erase(theIterator);
    }
    this->mSelectedGroup->CopySelection(this->mActiveGroup);
    this->GetTechTree()->Get(kTechCapitol)->mIsAllowed = this->mNumCapitols == 0;
    if (this->GetTechTree()->Get(kTechSettlement)->GetIsObsolete())
        this->GetTechTree()->Get(kTechTownCenter)->mIsAllowed = this->mNumCapitols > 0;
    else {
        this->GetTechTree()->Get(kTechSettlement)->mIsAllowed = this->mNumCapitols > 0;
        this->GetTechTree()->Get(kTechTownCenter)->mIsAllowed = false;
    }
    for (long theTown = this->mTowns.size() - 1; theTown >= 0; theTown--)
        if (this->mTowns[theTown] != NULL && this->mTowns[theTown]->mPatrolGroup == NULL)
            this->mTowns[theTown]->RefreshPatrolGroup();
    if (inFirst == 0 && inSecond < 0xd7) {
        for (EEUnit* theUnit = this->mFirstUnit; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext))
            if (theUnit->GetTileX() == -10000)
                this->AddOffMapUnit(theUnit);
    } else {
        for (long theInfo = this->mUnitsOffMap.size() - 1; theInfo >= 0; theInfo--) {
            this->mUnitsOffMap[theInfo]->RepairPointers(inFirst, inSecond);
            EEWUnitsOffMapInfo* theOffMap = this->mUnitsOffMap[theInfo];
            if (theOffMap->mUnit == NULL) {
                this->mUnitsOffMap.erase(this->mUnitsOffMap.begin() + theInfo);
                delete theOffMap;
            }
        }
    }
    this->RecountHeroesAndTeleporters();
    return theResult;
}

// FUNCTION: EXE 0x569b26
// Briefly reveals the area around one unit (by ID) or all units of a type, with the given sight range
// port: theLineOfSight is a double: the original keeps it on the x87 stack, unrounded
void EEPlayer::PulseSight(bool inByID, float inSight, long inID)
{
    std::vector<EEUnit*> theUnits;
    EEUnit* theUnit;
    if (inByID) {
        if (gWorld.GetUnit(inID) != NULL) {
            EEUnit* theUnit = gWorld.GetUnit(inID);
            theUnits.push_back(theUnit);
        }
    } else {
        for (theUnit = this->mFirstUnit; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext))
            if (theUnit->mTileNode != NULL && theUnit->mUnitClass->mUnitType == inID)
                theUnits.push_back(theUnit);
    }
    for (unsigned long i = 0; i < theUnits.size(); i++) {
        theUnit = theUnits[i];
        double theLineOfSight = theUnit->GetStats()->GetLineOfSight();
        float theSight = inSight - theLineOfSight;
        theUnit->GetComplexUnit()->SightOffHere();
        theUnit->GetComplexUnit()->SetSight(theSight);
        theUnit->SightOnHere();
        theUnit->GetComplexUnit()->SightOffHere();
        theUnit->GetComplexUnit()->mSight = 0;
        theUnit->SightOnHere();
    }
}

// FUNCTION: EXE 0x569c46
// Writes the player's state to a saved game; returns the write status (some writes' errors are ignored)
// mQueuedImprovements value is pair<float, vector<unsigned long> > (Write slot 0x7c, FSSaveVector<unsigned long>); +0xb64 is a long[5]
long EEPlayer::Save(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& outFile)
{
    std::map<unsigned long, std::pair<float, std::vector<unsigned long> > >::iterator theIterator;
    std::vector<long> theUnused;
    bool theHaveTechTree;
    long theResult = kErrorOK;
    unsigned long i;
    for (i = 0; i < 10 && theResult == kErrorOK; i++)
        theResult = outFile.Write(this->mScenarioVariables[i]);
    unsigned long theCount = 0;
    for (unsigned long j = 0; j < this->mUnitClassUpgrades.size(); j++)
        if (this->mUnitClassUpgrades[j] != NULL)
            theCount++;
    outFile.Write(theCount);
    unsigned long theVersion = 0x10;
    theResult = outFile.Write(theVersion);
    if (theResult == kErrorOK) {
        for (theCount = 0; theCount < this->mUnitClassUpgrades.size() && theResult == kErrorOK; theCount++) {
            if (this->mUnitClassUpgrades[theCount] == NULL)
                continue;
            theResult = outFile.Write(theCount);
            if (theResult == kErrorOK)
                theResult = this->mUnitClassUpgrades[theCount]->Save(inMajorVersion, inMinorVersion, outFile);
        }
    }
    RTSPlayer::Save(inMajorVersion, inMinorVersion, outFile);
    {
        unsigned long theGoalCounter = sGoalCounter;
        theResult = outFile.Write(theGoalCounter);
    }
    if (theResult == kErrorOK) {
        theHaveTechTree = this->mTechnologies != NULL;
        theResult = outFile.Write(theHaveTechTree);
    }
    if (theResult == kErrorOK) {
        if (this->mTechnologies != NULL)
            theResult = this->mTechnologies->Save(inMajorVersion, inMinorVersion, outFile);
        if (theResult == kErrorOK)
            theResult = outFile.Write(this->mPopLimit);
        if (theResult == kErrorOK) {
            theCount = 7;
            theResult = outFile.Write(theCount);
            if (theResult == kErrorOK && theCount > 0) {
                for (unsigned long r = 0; r < theCount && theResult == kErrorOK; r++)
                    theResult = outFile.Write(this->mResourceCaps[r]);
            }
            if (theResult == kErrorOK) {
                theCount = 0;
                long p;
                for (p = this->mPatrolGroups.size() - 1; p >= 0; p--)
                    if (this->mPatrolGroups[p] != NULL && !this->mPatrolGroups[p]->mIsTownPatrol)
                        theCount++;
                theResult = outFile.Write(theCount);
                if (theResult == kErrorOK && theCount > 0) {
                    for (p = this->mPatrolGroups.size() - 1; p >= 0 && theResult == kErrorOK; p--) {
                        EEPPatrolGroup*& theGroup = this->mPatrolGroups[p];
                        if (this->mPatrolGroups[p] != NULL && !this->mPatrolGroups[p]->mIsTownPatrol)
                            theResult = theGroup->Save(inMajorVersion, inMinorVersion, &outFile);
                    }
                }
            }
        }
    }
    this->mSavedGroups.Save(inMajorVersion, inMinorVersion, outFile);
    outFile.Write(this->mPopulationCount);
    outFile.Write(this->mEndOfGameCount);
    for (theCount = 0; theCount < 17; theCount++) {
        outFile.Write(this->mEnemies[theCount]);
        outFile.Write(this->mSendChatMessage[theCount]);
    }
    theCount = 4;
    theResult = outFile.Write(theCount);
    if (theResult != kErrorOK)
        return theResult;
    for (i = 0; i < 4 && theResult == kErrorOK; i++)
        theResult = mAirTraffic[i]->Save(inMajorVersion, inMinorVersion, &outFile);
    if (theResult == kErrorOK)
        theResult = this->mActiveGroup->Save(inMajorVersion, inMinorVersion, outFile);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mCombatState);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mNumCapitols);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mSharedLOS);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mChatType);
    if (theResult == kErrorOK)
        theResult = this->mCivilization.Save(outFile);
    if (theResult == kErrorOK) {
        for (i = 0; i < 20; i++)
            if (theResult == kErrorOK)
                theResult = this->mGroups[i]->Save(inMajorVersion, inMinorVersion, outFile);
    }
    if (theResult == kErrorOK)
        theResult = this->mCivilizationFile.Save(outFile);
    if (theResult == kErrorOK) {
        unsigned long theSize = this->mQueuedImprovements.size();
        theResult = outFile.Write(theSize);
    }
    if (theResult == kErrorOK) {
        for (theIterator = this->mQueuedImprovements.begin(); theIterator != this->mQueuedImprovements.end(); ++theIterator) {
            theResult = outFile.Write((*theIterator).first);
            if (theResult != kErrorOK)
                continue;
            theResult = outFile.Write((*theIterator).second.first);
            if (theResult == kErrorOK)
                theResult = FSSaveVector(outFile, (*theIterator).second.second, UString("Queued Improvements"));
        }
    }
    if (theResult == kErrorOK) {
        unsigned long theSize = this->mConstructionSites->GetSize();
        theResult = outFile.Write(theSize);
    }
    if (theResult == kErrorOK) {
        std::vector<EEComplexUnit*>::iterator theUnit;
        for (theUnit = this->mConstructionSites->mItems.begin(); theUnit != this->mConstructionSites->mItems.end(); theUnit++) {
            unsigned long theID = (*theUnit)->mUnitID;
            theResult = outFile.Write(theID);
        }
    }
    if (theResult == kErrorOK) {
        theCount = this->mHerds.size();
        theResult = outFile.Write(theCount);
    }
    if (theResult == kErrorOK) {
        for (i = 0; i < theCount && theResult == kErrorOK; i++)
            theResult = this->mHerds[i]->Save(inMajorVersion, inMinorVersion, outFile);
    }
    if (theResult == kErrorOK)
        theResult = outFile.Write((unsigned long)2);
    if (theResult == kErrorOK) {
        theResult = outFile.Write((unsigned long)5);
        for (long theDirection = 0; theDirection < 2; theDirection++)
            for (theCount = 0; theCount < 5 && theResult == kErrorOK; theCount++)
                theResult = outFile.Write(this->mTributes[theDirection * 5 + theCount]);
    }
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mGameResult);
    if (theResult == kErrorOK)
        theResult = this->mEvents.Save(inMajorVersion, inMinorVersion, outFile);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mHighGroundBonus);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mHealTimer);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mDisconnected);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mCivilizationLocked);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mCivilizationChosen);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mCivUpgradesPurchased);
    if (theResult == kErrorOK) {
        theCount = this->mUnitsOffMap.size();
        theResult = outFile.Write(theCount);
    }
    if (theResult == kErrorOK) {
        for (i = 0; i < theCount && theResult == kErrorOK; i++)
            theResult = this->mUnitsOffMap[i]->Save(inMajorVersion, inMinorVersion, outFile);
    }
    if (theResult == kErrorOK) {
        theCount = this->mWonders->GetSize();
        theResult = outFile.Write(theCount);
    }
    if (theResult == kErrorOK) {
        std::vector<EEComplexUnit*>::iterator theCloaked;
        theCloaked = this->mWonders->mItems.begin();
        while (true) {
            if (theCloaked == this->mWonders->mItems.end() || theResult != kErrorOK)
                break;
            unsigned long theID = (*theCloaked)->mUnitID;
            theResult = outFile.Write(theID);
            theCloaked++;
        }
    }
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mFreeUnitCounter);
    if (theResult == kErrorOK) {
        for (theCount = 0; theCount < 5 && theResult == kErrorOK; theCount++)
            theResult = outFile.Write(this->mResourceTrade[theCount]);
    }
    if (theResult == kErrorOK) {
        for (theCount = 0; theCount < 5 && theResult == kErrorOK; theCount++)
            theResult = outFile.Write(this->mInsuranceRefunds[theCount]);
    }
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mNumVitalBuildings);
    if (theResult == kErrorOK)
        theResult = outFile.Write(this->mFreeUnitInterval);
    return theResult;
}

// FUNCTION: EXE 0x56a53b
// Selects the unit with the given ID (optionally clearing the selection), playing its sound for own units
void EEPlayer::SelectUnit(unsigned long inUnitID, bool inArg1, bool inNewGroup)
{
    EEUnit* theUnit = static_cast<EEUnit*>(::gWorld.GetUnit(inUnitID));
    this->UpdateSelection(NULL, true);
    if (inNewGroup)
        this->mActiveGroup->Clear();
    if (theUnit == NULL || !theUnit->mUnitClass->IsSelectable(theUnit))
        return;
    unsigned long theType = theUnit->mUnitClass->mUnitType;
    if (theType == kUnitTypePathPoint)
        this->TrySelectUnit(theUnit, inArg1);
    else if (theType != kUnitTypeVolcano) {
        if (theUnit->mHitPoints > 0
            && (!inArg1 || this->mSeesAll || theUnit->mPlayer == this
                || !gDoppelgangerManager.HasDoppelganger(static_cast<EETile*>(theUnit->mTile), theUnit, this->GetPlayerID()))
            && this->TrySelectUnit(theUnit, inArg1)) {
            EEPlayer* thePlayer = theUnit->mPlayer;
            if (thePlayer == this || thePlayer->mPlayerID == 0) {
                if (gWorld.mExecutingLocalSelection && thePlayer == this)
                    EEPlayForLocalPlayer(this, theUnit->mStats->GetSelectionSound(-1));
                return;
            }
        }
        if (theUnit->mResourceAmount > 0 && theUnit->mUnitClass->mUnitType != kUnitTypeFarm
            && !gDoppelgangerManager.HasDoppelganger(static_cast<EETile*>(theUnit->mTile), theUnit, this->GetPlayerID()))
            this->TrySelectUnit(theUnit, inArg1);
    }
}

// FUNCTION: EXE 0x56b09e
// Pays a technology's cost (scaled by inFraction); with civ power 0x2e resources 5 and 6 can cover each other
void EEPlayer::Pay(EETechnology* inTechnology, long inUnitType, float inFraction)
{
    unsigned long i; bool theInsufficient = false;
    if (this->CanAffordSingleResource(inTechnology, inUnitType, 1) == true) {
        if (inTechnology->mData->mCostResource == 1) {
            for (i = 2; i < 7; i++) {
                long theCost = this->ScaleCost((long)(inTechnology->GetCost(i, inUnitType, 1.0f) * inFraction));
                if (this->mResourceCaps[i] <= theCost) {
                    this->TakeResource(i, theCost);
                    break;
                }
            }
        } else {
            long theCost = this->ScaleCost((long)(inTechnology->GetCost(inTechnology->mData->mCostResource, inUnitType, 1.0f) * inFraction));
            unsigned long theResource = inTechnology->mData->mCostResource;
            if (theCost > this->mResourceCaps[theResource]) {
                if ((theResource == 5 || theResource == 6) && this->mResourceCaps[kResourceGold] + this->mResourceCaps[kResourceIron] >= theCost
                    && gCivPowersManager.HasPower(this, kCivPowerMetallurgy)) {
                    if (this->mResourceCaps[kResourceGold] >= this->mResourceCaps[kResourceIron]) {
                        this->TakeResource(kResourceGold, theCost - this->mResourceCaps[kResourceIron]);
                        this->TakeResource(kResourceIron, this->mResourceCaps[kResourceIron]);
                    } else {
                        this->TakeResource(kResourceIron, theCost - this->mResourceCaps[kResourceGold]);
                        this->TakeResource(kResourceGold, this->mResourceCaps[kResourceGold]);
                    }
                }
            } else
                this->TakeResource(theResource, theCost);
        }
        this->mSavedGroups.Lower(inTechnology->mData->mRequiredStatistic, inTechnology->mData->mRequiredStatisticValue);
    } else {
        bool theOnlyInterchangeable = true;
        for (i = 2; i < 7; i++) {
            long theCost = this->ScaleCost((long)(inTechnology->GetCost(i, inUnitType, 1.0f) * inFraction));
            if (!(theCost > this->mResourceCaps[i]))
                continue;
            theInsufficient = true;
            if (i != 6 && i != 5) {
                theOnlyInterchangeable = false;
                break;
            }
        }
        if (theInsufficient) {
            if (theOnlyInterchangeable && gCivPowersManager.HasPower(this, kCivPowerMetallurgy)) {
                long theFood = this->ScaleCost((long)(inTechnology->GetCost(kResourceGold, inUnitType, 1.0f) * inFraction));
                long theWood = this->ScaleCost((long)(inTechnology->GetCost(kResourceIron, inUnitType, 1.0f) * inFraction));
                long theCost = theFood + theWood;
                if (this->mResourceCaps[kResourceGold] + this->mResourceCaps[kResourceIron] >= theCost) {
                    if (this->mResourceCaps[kResourceGold] >= this->mResourceCaps[kResourceIron]) {
                        this->TakeResource(kResourceGold, theCost - this->mResourceCaps[kResourceIron]);
                        this->TakeResource(kResourceIron, this->mResourceCaps[kResourceIron]);
                    } else {
                        this->TakeResource(kResourceIron, theCost - this->mResourceCaps[kResourceGold]);
                        this->TakeResource(kResourceGold, this->mResourceCaps[kResourceGold]);
                    }
                    for (i = 2; i < 7; i++) {
                        if (i != 5 && i != 6) {
                            long theOtherCost = this->ScaleCost((long)(inTechnology->GetCost(i, inUnitType, 1.0f) * inFraction));
                            this->TakeResource(i, theOtherCost);
                        }
                    }
                }
            }
        } else {
            for (i = 2; i < 7; i++) {
                long theCost = this->ScaleCost((long)(inTechnology->GetCost(i, inUnitType, 1.0f) * inFraction));
                if (theCost > this->mResourceCaps[i])
                    return;
                this->TakeResource(i, theCost);
            }
        }
    }
}

// FUNCTION: EXE 0x56b572
// Unloads every media item the player loaded and empties the list
void EEPlayer::UnloadAllMedia()
{
    for (long i = this->mLoadedMedia.size() - 1; i >= 0; i--)
        this->mLoadedMedia[i]->UnloadMedia();
    this->mLoadedMedia.clear();
}

// FUNCTION: EXE 0x56b88f
// Registers a unit placed in the game: wonder/teleporter counts, town, herd, sight power, walls
void EEPlayer::UnitPlaced(EEComplexUnit* inUnit)
{
    EECivPower thePower;
    if (gLoadingSavedGame || !gGameScreenActive)
        return;
    if (inUnit->GetComplexUnit() != NULL) {
        if (inUnit->mUnitClass->mAIKind == kAIKindHero)
            this->mNumHeroes++;
        if (inUnit->mUnitClass->mUnitType == kUnitTypeTeleporter)
            this->mNumTeleporters++;
        if (!inUnit->IsFoundation())
            this->AddUnitToTown(inUnit->GetComplexUnit());
        this->AddUnitToHerd(inUnit->GetComplexUnit());
        if (gCivPowersManager.HasPower(this, kCivPowerExploration) &&
            (inUnit->mUnitClass->mUnitType == kUnitTypeTownCenter || inUnit->mUnitClass->mUnitType == kUnitTypeCapitol)) {
            gCivPowersManager.GetPower(kCivPowerExploration, thePower);
            this->PulseSight(true, thePower.mAmount, inUnit->mUnitID);
        }
    }
    if (!inUnit->IsFoundation() && (inUnit->mUnitClass->mBlocksTile || inUnit->mUnitClass->mCategory == kUnitCategoryGate))
        gContinentManager.UpdateWallUnit(inUnit, false);
}

// FUNCTION: EXE 0x56b987
// Unregisters a unit leaving the player: counts, wonders, town, herd, construction site, heroes, capitol, walls/forest
// EEUnit::DepleteResource passes (this, 0); inArg is not read. Losing the last capitol re-enables the
// capitol technology and blocks the JIT-manufacturing ones
void EEPlayer::UnitTaken(RTSUnit* inUnit, bool inSwapped)
{
    EEComplexUnit* theUnit = static_cast<EEComplexUnit*>(inUnit);
    this->mPopulationCount -= theUnit->mUnitClass->GetPopulationCost();
    if (!theUnit->mUnitClass->IsLandBuilding() || theUnit->GetComplexUnit()->mIsBuilt) {
        if (theUnit->mUnitClass->mIsVital
            && (theUnit->GetComplexUnit() == NULL
                || theUnit->GetComplexUnit()->mPreviousPart == NULL
                   && (!theUnit->mUnitClass->IsLandBuilding() || theUnit->GetComplexUnit()->mIsBuilt)))
            this->mEndOfGameCount--;
        EETechTreeNode* theNode = theUnit->GetTechTreeNode();
        if (theNode != NULL && theNode->mData->mKind == 4)
            this->RemoveWonder(theUnit->GetComplexUnit());
        if (theUnit->mUnitClass->IsLandBuilding() && theUnit->mUnitClass->mIsVital) {
            if (--this->mNumVitalBuildings == 0)
                this->DisableCamouflagePower();
        }
    }
    if (theUnit->GetComplexUnit() != NULL && !gWorldClearing)
        this->RemoveUnitFromTown(theUnit->GetComplexUnit());
    if (theUnit->GetComplexUnit() != NULL)
        this->RemoveUnitFromHerd(theUnit->GetComplexUnit());
    if (theUnit->GetComplexUnit() != NULL && theUnit->GetComplexUnit()->mUnitClass->mAIKind == kAIKindHero && this->mNumHeroes > 0)
        this->mNumHeroes--;
    if (theUnit->mUnitClass->mUnitType == kUnitTypeTeleporter)
        this->mNumTeleporters--;
    if (theUnit->mUnitClass->mIsWall && theUnit->mTileNode != NULL && !theUnit->GetComplexUnit()->mIsBuilt)
        this->RemoveConstructionSite(theUnit->GetComplexUnit());
    if (this->GetTechTree()->Get(kTechCitizen)->Contains(theUnit->mUnitClass->GetUnitType())) {
        if (--this->mNumCapitols == 0) {
            if (gUserInterface != NULL)
                gUserInterface->UpdateJITManufacturing();
            this->mTechnologies->Get(kTechCapitol)->mIsAllowed = true;
            if (this->GetTechTree()->Get(kTechSettlement)->GetIsObsolete()) this->GetTechTree()->Get(kTechTownCenter)->mIsAllowed = false; else this->GetTechTree()->Get(kTechSettlement)->mIsAllowed = false;
        }
    }
    if (theUnit->mUnitClass->mUnitType == kUnitTypeHouse)
        this->SuggestRecomputeAllAreaEffects();
    if (!(!gWorldClearing && theUnit->mUnitClass->mBlocksTile || theUnit->mUnitClass->mCategory == kUnitCategoryGate))
        return;
    gContinentManager.UpdateWallUnit(theUnit, true);
    if (!theUnit->mUnitClass->mIsTree || !gGameScreenActive)
        return;
    if (theUnit->mResourceAmount != 0)
        theUnit->mResourceAmount = 0;
    gContinentManager.RemoveForestTile(theUnit);
}

// FUNCTION: EXE 0x56c249
// Disallows the technologies a map forbids (by map flag; space units off space maps) and sets the selection hotkey
void EEPlayer::ApplyMapRestrictions()
{
    if (gWorld.mPlayers[gWorld.mCurrentPlayer] == this)
        gUIManager->mMainGameForm->RemoveHotKey(kKeyD, kKeyControl, kKeyNone, kKeyNone, 0);
    if ((gWorld.mMap->mMapCharacteristics & kRMMapWaterlessMap) == kRMMapWaterlessMap) {
        this->GetTechTree()->Get(kTechDock)->mIsAllowed = false;
        this->GetTechTree()->Get(kTechNavyYard)->mIsAllowed = false;
        this->GetTechTree()->Get(kTechLighthouseOfAlexandria)->mIsAllowed = false;
        this->GetTechTree()->Get(kTechHurricane)->mIsAllowed = false;
    } else if (gWorld.mPlayers[gWorld.mCurrentPlayer] == this)
        gUIManager->mMainGameForm->AddHotKey(kKeyD, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeDock, false, false, false),
                                             NULL, NULL, NULL, 0, false);
    if (!gWorld.mMap->mTerrainMesh.GetIsSpaceMap()) {
        this->GetTechTree()->Get(kTechSpaceDock)->mIsAllowed = false;
        this->GetTechTree()->Get(kTechSpaceTurret)->mIsAllowed = false;
        this->GetTechTree()->Get(kTechMeteorStorm)->mIsAllowed = false;
        this->GetTechTree()->Get(kTechOrbitalSpaceStation)->mIsAllowed = false;
    } else if (gWorld.mPlayers[gWorld.mCurrentPlayer] == this)
        gUIManager->mMainGameForm->AddHotKey(kKeyD, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeSpaceDock, false, false, false),
                                             NULL, NULL, NULL, 0, false);
}

// FUNCTION: EXE 0x56c548
// With the Camouflage civ power, sets the cloak timer of each idle unit (command 5000)
void EEPlayer::EnableCamouflagePower()
{
    if (!gCivPowersManager.HasPower(this, kCivPowerCamouflage)
        || gUnitSetManager.GetSet(gCivPowersManager.GetPowerRecord(kCivPowerCamouflage)->mUnitSet) == NULL)
        return;
    EEUnit* theUnit = this->mFirstUnit;
    EEUnitSet* theSet = gUnitSetManager.GetSet(gCivPowersManager.GetPowerRecord(kCivPowerCamouflage)->mUnitSet);
    for (; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
        EEComplexUnit* theComplex = theUnit->GetComplexUnit();
        // The original forwards Contains' bool as a unit-set index, as its paired reset routine does.
        if (theComplex == NULL
            || gUnitSetManager.GetSet(theSet->Contains(theUnit->mUnitClass->mUnitType)) == NULL)
            continue;
        unsigned long theCommand = theComplex->mCommand ? theComplex->mCommand->mType : 0;
        if (theCommand == kActionIdle)
            theComplex->mCamouflageTimer = gWorldTable.GetLongValue(0x55);
    }
}

// FUNCTION: EXE 0x56c5f9
// With the Camouflage civ power, uncloaks every unit and makes it uncloakable, clearing its cloak timers
void EEPlayer::DisableCamouflagePower()
{
    if (!gCivPowersManager.HasPower(this, kCivPowerCamouflage)
        || gUnitSetManager.GetSet(gCivPowersManager.GetPowerRecord(kCivPowerCamouflage)->mUnitSet) == NULL)
        return;
    EEUnit* theUnit = this->mFirstUnit;
    EEUnitSet* theSet = gUnitSetManager.GetSet(gCivPowersManager.GetPowerRecord(kCivPowerCamouflage)->mUnitSet);
    for (; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
        EEComplexUnit* theComplexUnit = theUnit->GetComplexUnit();
        // (the set test's bool is passed on as a set index, as written)
        if (theComplexUnit == NULL
            || gUnitSetManager.GetSet(theSet->Contains(theUnit->mUnitClass->mUnitType)) == NULL)
            continue;
        theComplexUnit->SetCloakableChain(false);
        theComplexUnit->SetCloakedChain(false);
        theComplexUnit->mCamouflageTimer = 0;
        theComplexUnit->mU32C = 0;
    }
}

// FUNCTION: EXE 0x56c6a1
// Sets whether the unit and its following parts can cloak; turning it off also uncloaks them
void EEComplexUnit::SetCloakableChain(bool inValue)
{
    if (this->mIsCloakable != inValue) {
        this->mIsCloakable = inValue;
        if (this->mNextPart != NULL)
            this->mNextPart->SetCloakableChain(inValue);
    }
    if (!inValue)
        this->SetCloakedChain(false);
}

// FUNCTION: EXE 0x56c6db
// Cloaks or uncloaks the unit and its following parts
void EEComplexUnit::SetCloakedChain(bool inValue)
{
    if (this->mIsCloaked == inValue)
        return;
    this->mIsCloaked = inValue;
    if (this->mNextPart != NULL)
        this->mNextPart->SetCloakedChain(inValue);
}

// FUNCTION: EXE 0x56c7f2
// Loads the three player graphic effects and adds them to the loaded media
void EEPlayer::LoadPlayerEffects()
{
    for (unsigned char i = 0; i < 3; i++) {
        EEGraphicEffect* theEffect = EEGraphicEffect::Get(sPlayerEffects[i]);
        if (theEffect == NULL)
            continue;
        EEMedia* theMedia = theEffect;
        theMedia->LoadMedia();
        this->AddLoadedMedia(theMedia);
    }
}

// FUNCTION: EXE 0x56c829
// Unloads the three player graphic effects that are in the loaded media
void EEPlayer::UnloadPlayerEffects()
{
    for (unsigned char i = 0; i < 3; i++) {
        EEGraphicEffect* theEffect = EEGraphicEffect::Get(sPlayerEffects[i]);
        if (theEffect == NULL)
            continue;
        EEMedia* theMedia = theEffect;
        if (this->RemoveLoadedMedia(theMedia))
            theMedia->UnloadMedia();
    }
}
