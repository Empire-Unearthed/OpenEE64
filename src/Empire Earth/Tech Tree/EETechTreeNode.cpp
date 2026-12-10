// C:\EEX\Empire Earth\Tech Tree\EETechTreeNode.cpp (file name inferred: no __FILE__; RTTI EETechTreeNode >
// RTSTechTreeNode, vtables 0x446150 / 0x446174). One node of a player's tech tree: 0x1cedce..0x1cfeef (the ctor to the
// inline RTSTechTreeNode members that close the unit; the next unit, EEUIECampaignEditorEvents.cpp, opens with its
// globals chain 0x1cfeef). Classes in ee/EEPlayer.h. Unit flags: the exe's module set.

#include <windows.h>
#include <stdlib.h>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/UResourceFile.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEGameVariant.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEEvent.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEButtonObject.h"
#include "ee/EEAEManager.h"
#include "ee/EmpireEarth.h"
#include "ee/EETechTreeRecord.h"
#include "ee/EEModManager.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModEvents.h"
#include "ee/EEModOverride.h"   // DEVIATION (AoC as a mod): the mark EE_OVERRIDABLE
#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeNode.cpp
// FUNCTION: EE 0x5be782
// Creates an empty tech node, allowed and obsolete only after the nano epoch
// DEVIATION (AoC as a mod): mResearchDelay is AoC's member, unused by the base game (0, as Art of Conquest's ctor)
// DEVIATION (AoC as a mod): opened for override: an expansion's tech nodes start their own way (Art of Conquest: no
// default obsolete epoch, its research delay)
EE_OVERRIDABLE(simulation)
EETechTreeNode::EETechTreeNode()
    : mTree(NULL), mButton(NULL), mEpoch(0), mObsoleteEpoch(kTechEpochNano), mResearchDelay(0), mIsAllowed(true), mScenEditorObsoleted(false), mIsUnitMediaLoaded(false)
{
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5cee02
// Returns the node's research time
long EETechTreeNode::GetBuildTime()
{
    return this->mData->mBuildTime;
}

// SYNTHETIC: EXE 0x5cee09
// (the scalar deleting destructor, emitted with the vtable; slot EETechTreeNode+0x0)

// FUNCTION: EXE 0x5cee25
// Destroys the node, unloading its unit media and giving its unit classes their default buttons back
EETechTreeNode::~EETechTreeNode()
{
    if (this->mIsUnitMediaLoaded == true) {
        if (this->mTree->GetPlayer() != NULL)
            this->mTree->GetPlayer()->UnloadUnitClassMedia(this->mData->mUnitClass);
    }
    if (this->mData != NULL) {
        for (unsigned long i = 0; i < this->mData->mUnitClasses.size(); i++) {
            if (this->mTree->GetPlayer() != NULL)
                this->mTree->GetPlayer()->SwapClassButtonMedia(this->mData->mUnitClasses[i], this->mButton, NULL);
        }
    }
    this->ClearClassCosts();
}

// FUNCTION: EXE 0x5ceeb3
// Frees the node's per-unit-class cost tables
void EETechTreeNode::ClearClassCosts()
{
    std::map<long, long*>::iterator theCosts;
    if (this->mData == NULL)
        return;
    theCosts = this->mData->mClassCosts.begin();
    while (theCosts != this->mData->mClassCosts.end()) {
        delete [] (*theCosts).second;
        ++theCosts;
    }
    this->mData->mClassCosts.clear();
}

// FUNCTION: EXE 0x5ceefc
// Deletes the node's data
long EETechTreeNode::Unload()
{
    if (this->mData != NULL) {
        delete this->mData;
        this->mData = NULL;
    }
    return 0;
}

// FUNCTION: EXE 0x5cef26
// Returns a node's cost in a resource for a unit class: per-class cost, scaled for unit-making nodes by wonder
// epoch, cost set and upgrade cost scale, and by the just-in-time manufacturing factor for rally-point classes
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5be8b4), with the hook
// tech_cost
// port: theFactor is a double: the original keeps it on the x87 stack, unrounded
long EETechTreeNode::GetCost(long inResource, long inUnitClass, float inScale)
{
    EEPlayer* thePlayer = this->mTree->GetPlayer();
    std::map<long, long*>::iterator theCosts = this->mData->mClassCosts.find(inUnitClass);
    long theCost;
    if (theCosts != this->mData->mClassCosts.end())
        theCost = theCosts->second[inResource];
    else
        theCost = this->mData->mCosts[inResource];
    if (this->mData->mMakesUnit) {
        EEUnitStats* theStats = thePlayer->mUnitClassUpgrades[this->mData->mUnitClass];
        if (this->mData->mKind == 4 && this->mEpoch != 0) {
            double theFactor = gWorldTable.GetFloatValue(80);
            inScale = ((this->mTree->mCurrentEpoch - this->mEpoch) * theFactor + 1.0f) * inScale;
        }
        if (gUnitSetManager.GetSet(EEGameVariant::GetGameVariant(gWorld.mGameOptions.mVariant)->mCostSet) != NULL
            && gUnitSetManager.GetSet(EEGameVariant::GetGameVariant(gWorld.mGameOptions.mVariant)->mCostSet)
                   ->Contains(this->mData->mUnitClass))
            inScale = EEGameVariant::GetGameVariant(gWorld.mGameOptions.mVariant)->GetCostSetFactor() * inScale;
        if (theStats != NULL)
            theCost = (long)(theStats->GetCostScale() * theCost * inScale + 0.0001f);
        if (thePlayer->mJITManufacturing && gUnitClassTable[inUnitClass] != NULL && gUnitClassTable[inUnitClass]->HasRallyPoint()) {
            if (gWorld.mGameOptions.mResources == 4)
                theCost = (long)(gWorldTable.GetFloatValue(93) * theCost);
            else
                theCost = (long)(gWorldTable.GetFloatValue(90) * theCost);
        }
    } else {
        theCost = (long)(theCost * inScale + 0.0001f);
    }
    // DEVIATION (AoC as a mod): the hook tech_cost (ee/EEModEvents.h): a mod may change the cost
    if (gModHandlers[kModEventTechCost] != NULL)
        theCost = EEModAskTechCost(this, inResource, inUnitClass, theCost);
    return theCost;
}

// FUNCTION: EXE 0x5cf0a2
// Tells whether the unit class has a rally point
// (EEUnitClass::HasRallyPoint, inline in ee/EEUnit.h)

// FUNCTION: EXE 0x5cf0e2
// Builds the "Food: n Gold: n ..." cost text of the node for a unit class (wood shown as carbon when used)
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5be9f9): wood named carbon
// when carbon is used (Empire Earth never sets mUsingCarbon)
void EETechTreeNode::GetCostString(UWideString& outString, long inUnitClass, float inScale)
{
    UWideString theName;
    char theNumber[32];
    outString = "";
    if (this->GetCost(kResourceFood, inUnitClass, 1.0f) > 0) {
        gResource->GetString(IDS_RESOURCE_NAME_FOOD, theName);
        outString = theName;
        outString += ": ";
        PlatIToA(this->GetCost(kResourceFood, inUnitClass, inScale), theNumber, 10);
        outString += theNumber;
        outString += " ";
    }
    if (this->GetCost(kResourceGold, inUnitClass, 1.0f) > 0) {
        gResource->GetString(IDS_RESOURCE_NAME_GOLD, theName);
        outString += theName;
        outString += ": ";
        PlatIToA(this->GetCost(kResourceGold, inUnitClass, inScale), theNumber, 10);
        outString += theNumber;
        outString += " ";
    }
    if (this->GetCost(kResourceIron, inUnitClass, 1.0f) > 0) {
        gResource->GetString(IDS_RESOURCE_NAME_IRON, theName);
        outString += theName;
        outString += ": ";
        PlatIToA(this->GetCost(kResourceIron, inUnitClass, inScale), theNumber, 10);
        outString += theNumber;
        outString += " ";
    }
    if (this->GetCost(kResourceStone, inUnitClass, 1.0f) > 0) {
        gResource->GetString(IDS_RESOURCE_NAME_STONE, theName);
        outString += theName;
        outString += ": ";
        PlatIToA(this->GetCost(kResourceStone, inUnitClass, inScale), theNumber, 10);
        outString += theNumber;
        outString += " ";
    }
    if (!(this->GetCost(kResourceWood, inUnitClass, 1.0f) > 0))
        return;
    if (gWorld.mUsingCarbon)
        gResource->GetString(IDS_CARBON, theName);
    else
        gResource->GetString(IDS_RESOURCE_NAME_WOOD, theName);
    outString += theName;
    outString += ": ";
    PlatIToA(this->GetCost(kResourceWood, inUnitClass, inScale), theNumber, 10);
    outString += theNumber;
    outString += " ";
}

// FUNCTION: EXE 0x5cf370
// Reads the node's record from the tech tree file, with a cost table per unit class scaled by its factor
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5bec77): the record's word
// "researched with the epoch" by its accessor, whose Empire Earth line is a running mod's epoch word, else yes, so a
// base tech has an epoch as Empire Earth's text had it; the research delay is the constructor's 0 already
long EETechTreeNode::Load(FSFile& inFile, EETechTree* inTree)
{
    unsigned long theRead = 0;
    unsigned long theCount = 0;
    EETechTreeRecord theRecord;
    this->mData = new RTSTechTreeNodeData;
    for (long i = 0; i < 7; i++)
        this->mData->mCosts[i] = 0;
    this->mTree = inTree;
    inFile.Read(reinterpret_cast<char*>(&theRecord), sizeof(theRecord), theRead);
    long theResult = inFile.Read(theCount);
    this->mData->mUnitClasses.resize(theCount, 0);
    for (unsigned long j = 0; j < theCount; j++)
        inFile.Read(this->mData->mUnitClasses[j]);
    this->mData->mCosts[kResourceStone] = theRecord.mCost4;
    this->mData->mCosts[kResourceGold] = theRecord.mCost5;
    this->mData->mCosts[kResourceWood] = theRecord.mCost3;
    this->mData->mCosts[kResourceFood] = theRecord.mCost2;
    this->mData->mCosts[kResourceIron] = theRecord.mCost6;
    this->mData->mID = theRecord.mID;
    this->mObsoleteEpoch = theRecord.mObsoleteEpoch;
    this->mData->mResearchedEvent = theRecord.mResearchedEvent;
    this->mData->mObsoleteEvent = theRecord.mObsoleteEvent;
    this->mData->mBuildTime = theRecord.mBuildTime;
    // DEVIATION: the record's four prerequisite fields become the one list (a field of 0 is none)
    this->mData->AddPrerequisite(theRecord.mPrerequisite1);
    this->mData->AddPrerequisite(theRecord.mPrerequisite2);
    this->mData->AddPrerequisite(theRecord.mPrerequisite3);
    this->mData->AddPrerequisite(theRecord.mPrerequisite4);
    // DEVIATION: the record's two fields, available / researched with the epoch, become the epoch field's word: the
    // tech has no epoch when the record says it is not researched with its epoch and names no prerequisite (the
    // rule that turns the game's data into ours; the techs that need such a tech are found once the tree is
    // read). The record's "available with the epoch" is not asked: it is off for the same techs.
    // DEVIATION (AoC as a mod): the record's word by its accessor (ee/EETechTreeRecord.h)
    this->mData->mHasNoEpoch = !theRecord.IsResearchedWithEpoch() && this->mData->mPrerequisites.empty();
    this->mData->mNeedsTechWithoutEpoch = false;
    EEModGetPrerequisites(this->mData->mID, this->mData->mPrerequisites);   // DEVIATION: a mod's list for this tech
    EEModGetHasNoEpoch(this->mData->mID, this->mData->mHasNoEpoch);   // DEVIATION: a mod's word for this tech
    this->mData->mUnitClass = theRecord.mUnitClass;
    this->mData->mMakesUnit = theRecord.mMakesUnit;
    this->mData->mDefaultUnitClass = theRecord.mDefaultUnitClass;
    this->mData->mCountsTowardEpoch = theRecord.mCountsTowardEpoch;
    this->mData->mNameID = theRecord.mNameID;
    this->mData->mKind = theRecord.mKind;
    this->mData->mCostResource = theRecord.mCostResource;
    this->mData->mRequiredStatistic = theRecord.mRequiredStatistic;
    this->mData->mRequiredStatisticValue = theRecord.mRequiredStatisticValue;
    this->mData->mCalamity = theRecord.mCalamity;
    this->mData->mHotKey = theRecord.mHotKey;
    this->mData->mObsoletedByDefault = theRecord.mObsoletedByDefault;
    this->mData->mShowInEditor = theRecord.mShowInEditor;
    for (unsigned long k = 0; k < this->mData->mUnitClasses.size(); k++) {
        long* theCosts = new long[7];
        float theFactor;
        switch (k) {
        case 1:
            theFactor = theRecord.mFactor1;
            break;
        case 2:
            theFactor = theRecord.mFactor2;
            break;
        case 3:
            theFactor = theRecord.mFactor3;
            break;
        case 4:
            theFactor = theRecord.mFactor4;
            break;
        default:
            theFactor = 1.0f;
            break;
        }
        theCosts[0] = (long)(this->mData->mCosts[0] * theFactor);
        theCosts[1] = (long)(this->mData->mCosts[1] * theFactor);
        theCosts[4] = (long)(this->mData->mCosts[kResourceStone] * theFactor);
        theCosts[5] = (long)(this->mData->mCosts[kResourceGold] * theFactor);
        theCosts[3] = (long)(this->mData->mCosts[kResourceWood] * theFactor);
        theCosts[2] = (long)(this->mData->mCosts[kResourceFood] * theFactor);
        theCosts[6] = (long)(this->mData->mCosts[kResourceIron] * theFactor);
        this->mData->mClassCosts.insert(std::map<long, long*>::value_type(this->mData->mUnitClasses[k], theCosts));
    }
    if (this->mData->mObsoletedByDefault == true)
        this->mScenEditorObsoleted = true;
    this->mEpoch = (this->mData->mID >= kTechEpochPrehistoric && this->mData->mID < gEpochCount) ? this->mData->mID : this->mData->mID / 1000 - 1;
    this->mButton = EEButtonObject::Get(theRecord.mButton);
    // DEVIATION: none met yet (the original: the bits of the empty fields set, which the list does not hold)
    this->mPrerequisiteFlags.assign(kPrerequisiteFirst + this->mData->mPrerequisites.size(), false);
    this->mResearchDelay = 0;
    return theResult;
}

// FUNCTION: EXE 0x5cf686
// Tells whether the node can be researched now (wonders only after enough epochs or in the last epoch)
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5bef72): a tech of the kind 3
// stays available once researched; no epoch or tech of Empire Earth's table is of the kind 3 (tools/adopt_facts.py)
bool EETechTreeNode::GetIsAvailable()
{
    bool theIsReached = this->mIsAvailable && this->mEpoch <= this->mTree->mCurrentEpoch;
    bool theResult = !this->GetIsObsolete() && !this->mScenEditorObsoleted
        && (this->mData->mMakesUnit || this->mData->mKind == 3 || !this->mIsResearched)
        && (this->mData->mKind != 4 || this->mTree->mCurrentEpoch == this->mTree->mEndEpoch
            || this->mTree->mCurrentEpoch - this->mTree->mStartEpoch >= this->mTree->mEpochsBeforeWonders);
    // DEVIATION: the hook age_gate (ee/EEModEvents.h): a mod may make a node of an age not reached available
    if (theResult && !theIsReached && gModHandlers[kModEventAgeGate] != NULL)
        theIsReached = this->IsAgeGateLifted();
    return theResult && theIsReached;
}

// DEVIATION (new, a mod's hook): whether a mod makes the node available in an age before its own: the node's
// age the one thing that keeps it (an age not reached, every prerequisite of its list met; an epoch is never lifted)
// and the mods' handlers' answer false. Never kept: asked again each time (a node's availability is not saved)
bool EETechTreeNode::IsAgeGateLifted()
{
    if (this->mData->mID < gEpochCount || !(this->mEpoch > this->mTree->mCurrentEpoch))
        return false;
    unsigned long theCount = kPrerequisiteFirst + (unsigned long)this->mData->mPrerequisites.size();
    if (this->mPrerequisiteFlags.size() < theCount)
        return false;
    for (unsigned long i = kPrerequisiteFirst; i < theCount; i++) {
        if (!this->mPrerequisiteFlags[i])
            return false;
    }
    return !EEModAskAgeGate(this);
}

// FUNCTION: EXE 0x5cf6e5
// Tells whether the node lists a unit class
bool EETechTreeNode::Contains(long inUnitClass)
{
    std::vector<unsigned long>::iterator theUnitClass;
    theUnitClass = std::find(this->mData->mUnitClasses.begin(), this->mData->mUnitClasses.end(), inUnitClass);
    return theUnitClass != this->mData->mUnitClasses.end();
}

// FUNCTION: EXE 0x5cf742
// Tells whether the node is obsolete, by flag or because its obsolete epoch has passed
bool EETechTreeNode::GetIsObsolete()
{
    return this->mIsObsolete || this->mObsoleteEpoch < this->mTree->mCurrentEpoch;
}

// FUNCTION: EXE 0x5cf75b
// Tells whether the node makes a building or mine whose media this game needs
bool EETechTreeNode::NeedsUnitMedia()
{
    long theUnitClass = this->mData->mUnitClass;
    if (theUnitClass <= 0)
        return false;
    EEUnitClass* theClass = gUnitClassTable[theUnitClass];
    if (theClass == NULL)
        return false;
    long theKind = theClass->mFamily;
    if (theKind == kUnitFamilyBuilding || theKind == kUnitFamilyMines) {
        if (!this->mScenEditorObsoleted && this->mObsoleteEpoch >= this->mTree->mStartEpoch)
            return true;
    }
    return false;
}

// FUNCTION: EXE 0x5cf79a
// Tells whether the node depends on a tech, directly or through its prerequisites
// DEVIATION: walks the list in place of the four fields, in their order and with their ways out: a prerequisite that
// is the node itself or names no tech ends the walk. An empty field was tech 0, the first epoch: see RequiresFirstEpoch.
bool EETechTreeNode::DependsOn(long inID)
{
    bool theResult = inID == this->mData->mID;
    if (theResult)
        return theResult;
    for (unsigned long i = 0; i < this->mData->mPrerequisites.size(); i++) {
        long thePrerequisite = this->mData->mPrerequisites[i];
        if (thePrerequisite == this->mData->mID)
            return false;
        if (inID == thePrerequisite)
            return true;
        EETechTreeNode* theNode = this->mTree->Get(thePrerequisite);
        if (theNode == NULL)
            return false;
        if (theNode->DependsOn(inID))
            return true;
    }
    return inID == kTechEpochPrehistoric;
}

// DEVIATION (new, the prerequisite list): whether the node stands on the first epoch as the original's empty
// prerequisite fields made it: a field of 0 was tech 0, the first epoch, reached when no field before it was the node
// itself or named no tech. The list holds no empty fields, so the rule is said here: every tech does, unless one of
// its prerequisites is itself or names no tech.
bool EETechTreeNode::RequiresFirstEpoch()
{
    for (unsigned long i = 0; i < this->mData->mPrerequisites.size(); i++) {
        long thePrerequisite = this->mData->mPrerequisites[i];
        if (thePrerequisite == this->mData->mID || this->mTree->Get(thePrerequisite) == NULL)
            return false;
    }
    return true;
}

// DEVIATION (new, the prerequisite list): whether the epoch and every prerequisite of the list are met (the original:
// mPrerequisiteFlags == kPrerequisiteAll)
bool EETechTreeNode::HasAllPrerequisites() const
{
    unsigned long theCount = kPrerequisiteFirst + (unsigned long)this->mData->mPrerequisites.size();
    if (this->mPrerequisiteFlags.size() < theCount)
        return false;
    for (unsigned long i = 0; i < theCount; i++) {
        if (!this->mPrerequisiteFlags[i])
            return false;
    }
    return true;
}

// FUNCTION: EXE 0x5cf882
// Loads the node's media: the unit class and its buttons, and the media its research event uses
void EETechTreeNode::LoadMedia(EEPlayer* inPlayer)
{
    if (this->mData->mMakesUnit) {
        inPlayer->SetUnitClassMedia(this->mData->mUnitClass, 0x7f);
        inPlayer->LoadUnitClassButtons(this->mData->mUnitClass);
    }
    EEEvent* theEvent = EEEvent::Get(this->mData->mResearchedEvent);
    if (theEvent != NULL) {
        for (unsigned long i = 0; i < theEvent->GetNumEffects(); i++) {
            EEEventEffect* theEffect = EEEvent::GetEventEffect(theEvent->GetEffect(i));
            switch (theEffect->mKind) {
            case 1:
                EEButtonObject::Get(theEffect->mButton)->Acquire();
                break;
            case 2:
                if (theEffect->mAttribute == 0x28)
                    gAEManager.LoadTemplateMedia(theEffect->mAreaEffect);
                break;
            case 6:
                EEMedia::Get(theEffect->mMediaIndex)->LoadMedia();
                break;
            case 0xf:
            case 0x10:
            case 0x11:
            case 0x12:
            case 0x14:
            case 0x15:
                EESoundObject::Get(theEffect->mSoundID)->LoadMedia();
                break;
            case 0x13:
                inPlayer->SetUnitClassMedia(theEffect->mNewUnitClass, 0x7f);
                break;
            }
            PlatSleep(1);
        }
    }
    inPlayer->EpochMediaLoaded(this->mData->mID);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeNode.cpp
// FUNCTION: EE 0x5bf283
// Satisfies one prerequisite (an epoch or one of the techs of the list); with all met the node becomes available
// (event 0x7d1, statistics series 0x16)
// DEVIATION (AoC as a mod): opened for override: an expansion decides by its own rule when a met prerequisite makes a
// technology available (Art of Conquest: never an obsolete one)
EE_OVERRIDABLE(simulation)
void EETechTreeNode::SetPrerequisite(long inID)
{
    if (this->mIsAvailable)
        return;
    // DEVIATION: the list in place of the four fields; as there, only the first entry that names inID is met
    if (inID >= kTechEpochPrehistoric && inID < gEpochCount) {
        this->SetPrerequisiteMet(kPrerequisiteEpoch);
    } else {
        std::vector<long>::iterator thePrerequisite = std::find(this->mData->mPrerequisites.begin(), this->mData->mPrerequisites.end(), inID);
        if (thePrerequisite != this->mData->mPrerequisites.end())
            this->SetPrerequisiteMet(kPrerequisiteFirst + (unsigned long)(thePrerequisite - this->mData->mPrerequisites.begin()));
    }
    if (!this->HasAllPrerequisites())
        return;
    this->mIsAvailable = true;
    EEEvent::Trigger(EEEvent::kEventTechAvailable, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, NULL);
    EEPlayer* thePlayer = this->mTree->GetPlayer();
    thePlayer->mSavedGroups.Reset(0x16, 1);
    this->mTree->UpdateInterface(false);
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5cfa3c
// Makes the node available with every prerequisite met
void EETechTreeNode::MakeAvailable()
{
    this->mIsObsolete = false;
    this->mPrerequisiteFlags.assign(kPrerequisiteFirst + this->mData->mPrerequisites.size(), true);   // DEVIATION: the list's flags
    this->mIsAvailable = true;
    this->mTree->UpdateInterface(false);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeNode.cpp
// DEVIATION (new, the start of a game): ResearchNode's test, and the start's: every tech of an epoch before the start
// epoch, the start epoch's of kind 7 (EETechTree::ResearchToEpoch)
// DEVIATION (AoC as a mod): opened for override: an expansion decides which technologies a game starts with by its own
// rule (Art of Conquest: kind 3 too, none still delayed)
EE_OVERRIDABLE(simulation)
bool EETechTreeNode::IsResearchedAtStart(bool inIsStartEpoch) const
{
    if (this->mData->mKind == 5 || this->mData->mKind == 3 || this->mData->mID <= gEpochCount || this->mScenEditorObsoleted)
        return false;
    if (this->mData->IsOutsideEpochs())
        return false;
    return !inIsStartEpoch || this->mData->mKind == 7;
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeNode.cpp
// FUNCTION: EE 0x5bf335
// Researches the node if available: fires its event; returns 2 when already researched, 9 when not possible
// DEVIATION (AoC as a mod): opened for override: an expansion researches a technology by its own rule (Art of Conquest:
// through its wider ResearchNode, with no unit)
EE_OVERRIDABLE(simulation)
long EETechTreeNode::ResearchNode()
{
    long theResult;
    // DEVIATION: any tech's id (the original: 1000 .. 14999, which the game's own techs all are)
    if (this->mData->mKind != 5 && this->mData->mKind != 3 && this->mData->mID > gEpochCount && !this->mScenEditorObsoleted) {
        if (this->mIsResearched) {
            theResult = 2;
        } else if (this->mIsAvailable
                   // DEVIATION: the hook age_gate (ee/EEModEvents.h): a node of an age not reached, made available
                   || (gModHandlers[kModEventAgeGate] != NULL && this->IsAgeGateLifted())) {
            this->mIsResearched = true;
            EEEvent::Trigger(this->mData->mResearchedEvent, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, NULL);
            this->mTree->TellModDependents(this->mData->mID);   // DEVIATION: the techs a mod's script made need this one
            theResult = 0;
            this->mTree->UpdateInterface(false);
            this->mTree->OnResearched(this->mData->mID, NULL);   // DEVIATION (AoC as a mod): Art of Conquest's arguments
        } else {
            theResult = 9;
        }
    } else {
        theResult = 9;
    }
    return theResult;
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeNode.cpp
// DEVIATION (AoC as a mod): not in the original. Art of Conquest's wider slot, so that both games' tech nodes have
// one table; only the text both games take from Art of Conquest calls it, and it does what the base game's own does
// DEVIATION (AoC as a mod): opened for override: an expansion researches a technology by its own rule (Art of Conquest:
// kind 3 again and again, a research delay, the unit)
EE_OVERRIDABLE(simulation)
long EETechTreeNode::ResearchNode(EEComplexUnit* inUnit)
{
    return this->ResearchNode();
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5cfae9
// Sets the scenario editor's obsoleted flag; recursively obsoletes the nodes depending on it, or un-obsoletes
// its prerequisites
void EETechTreeNode::SetScenEditorObsoleted(bool inValue, bool inRecurse)
{
    std::vector<long> theIDs;
    if (inValue != this->mScenEditorObsoleted) {
        if (inRecurse == true && this->mData->mID != kTechEpochPrehistoric) {
            this->mTree->GetNodeIDs(theIDs);
            if (inValue == true) {
                for (unsigned long i = 0; i < theIDs.size(); i++) {
                    EETechTreeNode* theNode = this->mTree->Get(theIDs[i]);
                    if (theNode == NULL)
                        continue;
                    RTSTechTreeNodeData* theData = theNode->mData;
                    long theID = this->mData->mID;
                    if (theData->mID != theID && theData->HasPrerequisite(theID)) {   // DEVIATION: the list
                        theNode->SetScenEditorObsoleted(true, true);
                    }
                }
            } else {
                for (unsigned long i = 0; i < theIDs.size(); i++) {
                    EETechTreeNode* theNode = this->mTree->Get(theIDs[i]);
                    if (theNode == NULL)
                        continue;
                    RTSTechTreeNodeData* theData = this->mData;
                    long theID = theNode->mData->mID;
                    // DEVIATION: the list; the first epoch stood in every empty field (RequiresFirstEpoch)
                    if (theID != theData->mID
                        && (theData->HasPrerequisite(theID) || (theID == kTechEpochPrehistoric && this->RequiresFirstEpoch()))) {
                        theNode->SetScenEditorObsoleted(inValue, true);
                    }
                }
            }
        }
        this->mScenEditorObsoleted = inValue;
    }
}

// FUNCTION: EXE 0x5cfbfe
// Makes the node obsolete (obsolete event, unloading its unit media unless kept) or clears the flag
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5bf4c8): a pure rewrite: its event
// is triggered with no unit (NULL) in both games, now that the event takes one
void EETechTreeNode::SetObsolete(bool inValue, bool inKeepMedia)
{
    if (inValue) {
        if (this->mIsObsolete == false) {
            this->mIsObsolete = true;
            EEEvent::Trigger(this->mData->mObsoleteEvent, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, NULL);
            this->mTree->UpdateInterface(false);
            if (!inKeepMedia) {
                if (this->NeedsUnitMedia() == true && this->mIsUnitMediaLoaded == true) {
                    this->mTree->GetPlayer()->UnloadUnitClassMedia(this->mData->mUnitClass);
                    this->mIsUnitMediaLoaded = false;
                }
            }
        }
    } else {
        this->mIsObsolete = false;
    }
}

// FUNCTION: EXE 0x5cfc72
// Gives the node a new button and swaps it into its unit classes
void EETechTreeNode::SetButton(unsigned long inButton)
{
    for (unsigned long i = 0; i < this->mData->mUnitClasses.size(); i++) {
        this->mTree->GetPlayer()->SwapClassButtonMedia(this->mData->mUnitClasses[i], this->mButton, EEButtonObject::Get(inButton));
    }
    this->mButton = EEButtonObject::Get(inButton);
}

// FUNCTION: EXE 0x5cfcc9
// Unloads the node's media: the unit class and its buttons, and the media its research event uses
void EETechTreeNode::UnloadMedia(EEPlayer* inPlayer)
{
    if (this->mData->mMakesUnit) {
        inPlayer->UnloadUnitClassMedia(this->mData->mUnitClass);
        inPlayer->UnloadUnitClassButtons(this->mData->mUnitClass);
    }
    EEEvent* theEvent = EEEvent::Get(this->mData->mResearchedEvent);
    if (theEvent != NULL) {
        for (unsigned long i = 0; i < theEvent->GetNumEffects(); i++) {
            EEEventEffect* theEffect = EEEvent::GetEventEffect(theEvent->GetEffect(i));
            switch (theEffect->mKind) {
            case 1:
                EEButtonObject::Get(theEffect->mButton)->Release();
                break;
            case 2:
                // Release the area-effect template media LoadMedia loaded (this called LoadTemplateMedia again).
                if (theEffect->mAttribute == 0x28)
                    gAEManager.UnloadTemplateMedia(theEffect->mAreaEffect);
                break;
            case 6:
                EEMedia::Get(theEffect->mMediaIndex)->UnloadMedia();
                break;
            case 0xf:
            case 0x10:
            case 0x11:
            case 0x12:
            case 0x14:
            case 0x15:
                EESoundObject::Get(theEffect->mSoundID)->UnloadMedia();
                break;
            case 0x13:
                inPlayer->UnloadUnitClassMedia(theEffect->mNewUnitClass);
                break;
            }
        }
    }
    inPlayer->EpochMediaUnloaded(this->mData->mID);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeNode.cpp
// FUNCTION: EE 0x5bf6b3
// Copies another node's state and shares its data; the class cost tables are cleared and copied from the
// shared (just emptied) data
// DEVIATION (AoC as a mod): opened for override: an expansion copies a tech its own way (Art of Conquest: its own
// members and cost tables)
EE_OVERRIDABLE(simulation)
EETechTreeNode& EETechTreeNode::operator=(const EETechTreeNode& inOther)
{
    std::map<long, long*>::const_iterator theCosts;
    if (&inOther != this) {
        this->mData = inOther.mData;
        this->mEpoch = inOther.mEpoch;
        this->mObsoleteEpoch = inOther.mObsoleteEpoch;
        this->mPrerequisiteFlags = inOther.mPrerequisiteFlags;
        this->mData->mMakesUnit = inOther.mData->mMakesUnit;
        this->mIsResearched = inOther.mIsResearched;
        this->mIsObsolete = inOther.mIsObsolete;
        this->mIsAvailable = inOther.mIsAvailable;
        this->mIsAllowed = inOther.mIsAllowed;
        this->mIsUnitMediaLoaded = inOther.mIsUnitMediaLoaded;
        this->mScenEditorObsoleted = inOther.mScenEditorObsoleted;
        this->ClearClassCosts();
        theCosts = inOther.mData->mClassCosts.begin();
        while (true) {
            if (theCosts == inOther.mData->mClassCosts.end())
                break;
            long* theCopy = new long[7];
            memcpy(theCopy, theCosts->second, 0x1c);
            this->mData->mClassCosts.insert(std::map<long, long*>::value_type(theCosts->first, theCopy));
            ++theCosts;
        }
        this->mButton = inOther.mButton;
    }
    return *this;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5cfeb6
// Empties a class-cost map
// (std::map<long, long*>::clear, Dinkum <xtree>)

// FUNCTION: EXE 0x5cfeca
// Tells whether the base node is available
// (RTSTechTreeNode::GetIsAvailable, inline in ee/EEPlayer.h)

// FUNCTION: EXE 0x5cfece
// Tells whether the base node is obsolete
// (RTSTechTreeNode::GetIsObsolete, inline in ee/EEPlayer.h)

// SYNTHETIC: EXE 0x5cfed2
// (RTSTechTreeNode's scalar deleting destructor: its inline empty dtor)
