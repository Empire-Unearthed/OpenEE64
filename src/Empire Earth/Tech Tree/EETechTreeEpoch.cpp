// C:\EEX\Empire Earth\Tech Tree\EETechTreeEpoch.cpp (file name inferred: no __FILE__; RTTI EETechTreeEpoch >
// EETechTreeNode > RTSTechTreeNode, vtable 0x44612c). One epoch of a player's tech tree: 0x1cdf25..0x1cedce (its key
// chain to EEWorld::GetGameVariant's COMDAT; EETechTreeNode's ctor 0x1cedce opens the next unit). Classes in
// ee/EEPlayer.h. Unit flags: the exe's module set.


#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEGameVariant.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEEvent.h"
#include "ee/EEButtonObject.h"
#include "ee/EETechTreeRecord.h"
#include "ee/EEModEvents.h"
#include "ee/EETechTreeTechID.h"
#include "ee/EEModCivilizations.h"   // DEVIATION: the looks of a player's civilization
#include "ee/EEModOverride.h"   // DEVIATION (AoC as a mod): the mark EE_OVERRIDABLE

void EETestFixtureLogEpochResearched(EETechTree& inTree, long inEpoch);   // EETestFixture.cpp (TEST ONLY)

const UString EETechTreeEpoch::sEpochsCurrentSOL("EETechTreeEpoch-EpochsCurrentSOL");

// FUNCTION: EXE 0x5cdf68
// Creates an empty epoch node (no techs counted toward it yet)
EETechTreeEpoch::EETechTreeEpoch()
{
    this->mRequiredSOL = 0;
    this->mFirstNodeID = 0;
    this->mCurrentSOL = 0;
    this->mNextEpoch = 0;
    this->mIsCountingSOL = false;
}

// SYNTHETIC: EXE 0x5cdfb3
// (the scalar deleting destructor, emitted with the vtable; slot EETechTreeEpoch+0x0)

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bd5b0
// Destroys the epoch and its tech nodes
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
EETechTreeEpoch::~EETechTreeEpoch()
{
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5ce038
// Returns an epoch's cost in a resource scaled by the game variant's epoch cost factors (first, second or
// later epoch advanced in this game)
// port: theFactor is a double: the original keeps it on the x87 stack, unrounded
long EETechTreeEpoch::GetCost(long inResource, long inUnitClass, float inScale)
{
    double theFactor;
    long theResult;
    unsigned long theEpochs = this->mTree->mCurrentEpoch - this->mTree->mStartEpoch;
    if (theEpochs > 1) {
        theResult = EETechTreeNode::GetCost(inResource, inUnitClass,
            EEGameVariant::GetGameVariant(gWorld.mGameOptions.mVariant)->GetEpochCostFactor() * inScale);
    } else if (theEpochs > 0) {
        theFactor = EEGameVariant::GetGameVariant(gWorld.mGameOptions.mVariant)->mEpochCostFactor;
        theResult = EETechTreeNode::GetCost(inResource, inUnitClass,
            gWorld.GetGameVariant()->GetSecondEpochCostFactor() * (theFactor * inScale));
    } else {
        theFactor = gWorld.GetGameVariant()->mEpochCostFactor;
        theResult = EETechTreeNode::GetCost(inResource, inUnitClass,
            gWorld.GetGameVariant()->GetFirstEpochCostFactor() * (theFactor * inScale));
    }
    return theResult;
}

// FUNCTION: EXE 0x5ce0e7
// Returns how many techs counting toward this epoch were researched
long EETechTreeEpoch::GetCurrentSOL()
{
    return this->mCurrentSOL;
}

// FUNCTION: EXE 0x5ce0eb
// Returns the epoch's research time; computer players need half of it
long EETechTreeEpoch::GetBuildTime()
{
    long theResult;
    if (this->mTree->GetPlayer()->IsHuman() == 1)
        theResult = this->mData->mBuildTime;
    else
        theResult = this->mData->mBuildTime / 2;
    return theResult;
}

// DEVIATION (AoC as a mod): the epoch's record and the unit classes after it, read as both games' Load texts read
// them (Empire Earth.exe 0x5bd6a8, Art of Conquest 0x5ce10e: the same lines), one text of both games out of their two
// Loads, which differ only in how they keep the epoch's nodes: each game reads its own record (ee/EETechTreeRecord.h),
// and an expansion's Load asks the exe's, so it never reads the record by its own layout. -> the file's result
long EETechTreeEpoch::LoadRecord(FSFile& inFile, EETechTree* inTree, unsigned long& outNodeCount)
{
    unsigned long theRead = 0;
    unsigned long theCount = 0;
    EETechTreeRecord theRecord;
    this->mTree = inTree;
    this->mData = new RTSTechTreeNodeData;
    for (long i = 0; i < 7; i++)
        this->mData->mCosts[i] = 0;
    inFile.Read(outNodeCount);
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
    this->mName = EEEpochNameFromLabel(std::string(theRecord.mLabel, sizeof(theRecord.mLabel)).c_str());   // DEVIATION (new)
    this->mEpoch = theRecord.mEpoch;
    this->mObsoleteEpoch = theRecord.mObsoleteEpoch;
    this->mData->mResearchedEvent = theRecord.mResearchedEvent;
    this->mData->mObsoleteEvent = theRecord.mObsoleteEvent;
    this->mData->mBuildTime = theRecord.mBuildTime;
    // DEVIATION: the record's four prerequisite fields become the one list (a field of 0 is none)
    this->mData->AddPrerequisite(theRecord.mPrerequisite1);
    this->mData->AddPrerequisite(theRecord.mPrerequisite2);
    this->mData->AddPrerequisite(theRecord.mPrerequisite3);
    this->mData->AddPrerequisite(theRecord.mPrerequisite4);
    this->mData->mUnitClass = theRecord.mUnitClass;
    this->mData->mMakesUnit = theRecord.mMakesUnit;
    this->mRequiredSOL = theRecord.mRequiredSOL;
    this->mFirstNodeID = theRecord.mFirstNodeID;
    this->mData->mDefaultUnitClass = theRecord.mDefaultUnitClass;
    this->mNextEpoch = theRecord.mNextEpoch;
    this->mData->mNameID = theRecord.mNameID;
    this->mData->mCountsTowardEpoch = theRecord.mCountsTowardEpoch;
    this->mCurrentSOL = 0;
    this->mData->mKind = theRecord.mKind;
    this->mData->mCalamity = theRecord.mCalamity;
    this->mData->mHotKey = theRecord.mHotKey;
    this->mData->mCostResource = theRecord.mCostResource;
    this->mData->mRequiredStatistic = theRecord.mRequiredStatistic;
    this->mData->mRequiredStatisticValue = theRecord.mRequiredStatisticValue;
    this->mIsCountingSOL = false;
    this->mData->mObsoletedByDefault = theRecord.mObsoletedByDefault;
    this->mData->mShowInEditor = theRecord.mShowInEditor;
    this->mData->mHasNoEpoch = false;          // DEVIATION (new): what a tech can be (RTSTechTreeNodeData)
    this->mData->mNeedsTechWithoutEpoch = false;
    this->mButton = EEButtonObject::Get(theRecord.mButton);
    return theResult;
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bd6a8
// Reads the epoch's record and its tech nodes from the tech tree file
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
long EETechTreeEpoch::Load(FSFile& inFile, EETechTree* inTree)
{
    // DEVIATION (AoC as a mod): the record by LoadRecord, one text of both games
    unsigned long theNodeCount = 0;
    long theResult = this->LoadRecord(inFile, inTree, theNodeCount);
    this->mNodes.resize(theNodeCount);
    if (theResult == kErrorOK) {
        for (unsigned long k = 0; k < theNodeCount; k++)
            theResult = this->mNodes[k].Load(inFile, this->mTree);
    }
    return theResult;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5ce39e
// Creates empty tech node data
// (RTSTechTreeNodeData's implicit ctor, ee/EEPlayer.h: its first user is Load)

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bd8fa
// Unloads every tech node and deletes the epoch's data
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
long EETechTreeEpoch::Unload()
{
    for (unsigned long i = 0; i < this->mNodes.size(); i++)
        this->mNodes[i].Unload();
    if (this->mData != NULL) {
        delete this->mData;
        this->mData = NULL;
    }
    return 0;
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// NO MARK (AoC as a mod): nothing to carry: Empire Earth's alone (Art of Conquest has no such function); only Empire
//   Earth's texts of the epoch call it, and under the Art of Conquest mod the module carries all of them
//   (Together.epoch), so nothing calls it there
// DEVIATION (new): a tech of the epoch by id: the one at its place (id - the first id) when that is the tech; else
// one the tree holds as placed under this epoch; else what is at the place (an empty one), as the original. Empire
// Earth's alone, not opened for override: only Empire Earth's texts of the epoch call it, and under the Art of
// Conquest mod the module's texts of all of them run (Together.epoch), so nothing calls it there
EETechTreeNode* EETechTreeEpoch::FindNode(long inID)
{
    unsigned long theIndex = inID - this->mFirstNodeID;
    EETechTreeNode* thePlace = theIndex < this->mNodes.size() ? &this->mNodes[theIndex] : NULL;
    if (thePlace != NULL && thePlace->mData->mID == inID)
        return thePlace;
    std::map<long, EETechTreeNode*>::iterator thePlaced = this->mTree->mPlacedNodes.find(inID);
    if (thePlaced != this->mTree->mPlacedNodes.end() && thePlaced->second->mEpoch == this->mData->mID)
        return thePlaced->second;
    return thePlace;
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// DEVIATION (new): the epoch's techs get the epoch as theirs; the ones their id would not find (another epoch's
// thousand, or not at id - the first id) are given to the tree
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::IndexPlacedNodes()
{
    for (unsigned long i = 0; i < this->mNodes.size(); i++) {
        long theID = this->mNodes[i].mData->mID;
        if (theID <= gEpochCount)
            continue;
        this->mNodes[i].mEpoch = this->mData->mID;
        if (theID / 1000 - 1 != this->mData->mID || theID - this->mFirstNodeID != (long)i)
            this->mTree->mPlacedNodes[theID] = &this->mNodes[i];
    }
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bd94c
// Appends the ids of the epoch's tech nodes
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::GetNodeIDs(std::vector<long>& outIDs)
{
    for (unsigned long i = 0; i < this->mNodes.size(); i++) {
        long theID = this->mNodes[i].mData->mID;
        if (theID > gEpochCount)
            outIDs.push_back(theID);
    }
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5ce474
// Tells whether the epoch can be researched: available, not obsolete, not researched
bool EETechTreeEpoch::GetIsAvailable()
{
    return this->mIsAvailable && !this->GetIsObsolete() && !this->mIsResearched;
}

// FUNCTION: EXE 0x5ce494
// Tells whether the epoch is obsolete
bool EETechTreeEpoch::GetIsObsolete()
{
    return this->mIsObsolete;
}

// FUNCTION: EXE 0x5ce498
// Counts one more tech toward the epoch; when enough are researched the epoch becomes available (event 0x7d2)
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5bd9b8): a pure rewrite: its event
// is triggered with no unit (NULL) in both games, now that the event takes one
void EETechTreeEpoch::AddSOL()
{
    if (this->mTree == NULL || !(this->mData->mID <= this->mTree->mEndEpoch) || !this->mIsCountingSOL)
        return;
    ++this->mCurrentSOL;
    if (!(this->mCurrentSOL >= this->mRequiredSOL) || this->mIsAvailable != false)
        return;
    this->mIsAvailable = true;
    EEEvent::Trigger(EEEvent::kEventEpochAvailable, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, NULL);
    this->mTree->UpdateInterface(false);
}

// FUNCTION: EXE 0x5ce4f2
// Reads the epoch's researched-tech count from the saved game, to be applied later
long EETechTreeEpoch::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    EETileCoordinate theEntry(0, 0);
    long theResult = inFile.Read(this->mCurrentSOL);
    theEntry.mX = this->mData->mID;
    theEntry.mY = this->mCurrentSOL;
    this->mTree->mSavedSOLs.push_back(theEntry);
    this->mIsCountingSOL = false;
    return theResult;
}

// FUNCTION: EXE 0x5ce53f
// Does nothing: the original walked the nodes needing unit media and computed each one's media mask, then dropped
// it (the check was never finished); the unused computation is removed
void EETechTreeEpoch::CheckUnitMedia(EEPlayer* inPlayer)
{
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdae1
// Loads the media of every unit class the epoch's buildings make and the epoch's own media
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::LoadMedia(EEPlayer* inPlayer)
{
    for (unsigned long i = 0; i < this->mNodes.size(); i++) {
        if (this->mNodes[i].mData->mID > gEpochCount && this->mNodes[i].NeedsUnitMedia() == true) {
            inPlayer->SetUnitClassMedia(this->mNodes[i].mData->mUnitClass, 0x7f);
            long theUnitClass = this->mNodes[i].mData->mUnitClass;
            this->mLoadedUnitClasses.push_back(theUnitClass);
        }
    }
    EETechTreeNode::LoadMedia(inPlayer);
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdb5a
// Loads the media of the epoch's nodes of one kind
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::LoadMediaOfKind(long inKind)
{
    for (unsigned long i = 0; i < this->mNodes.size(); i++) {
        if (this->mNodes[i].mData->mKind == inKind)
            this->mNodes[i].LoadMedia(this->mTree->GetPlayer());
    }
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdbac
// Makes a node of the epoch obsolete, or the epoch itself when it is still ahead (its obsolete event fires)
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::MakeObsolete(long inID)
{
    if (inID != this->mData->mID) {
        EETechTreeNode* theNode = this->FindNode(inID);   // DEVIATION: by id (the original: the place id - first)
        if (theNode != NULL)
            theNode->SetObsolete(true, false);
    } else {
        if (this->mIsObsolete == false && this->mTree->mCurrentEpoch < inID) {
            this->mIsObsolete = true;
            EEEvent::Trigger(this->mData->mObsoleteEvent, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, NULL);
            this->mTree->UpdateInterface(false);
        }
    }
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdc1d
// Makes the nodes whose obsolete epoch has passed obsolete
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::ObsoleteOutdatedNodes()
{
    long theEpoch = this->mTree->mCurrentEpoch;
    for (long i = (long)this->mNodes.size() - 1; i >= 0; i--) {
        if (this->mNodes[i].mIsObsolete == false && this->mNodes[i].mObsoleteEpoch < theEpoch)
            this->mNodes[i].SetObsolete(true, false);
    }
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdc72
// Satisfies one prerequisite of a node of the epoch
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::SetPrerequisite(long inID, long inPrerequisite)
{
    EETechTreeNode* theNode = inID >= 0 ? this->FindNode(inID) : NULL;   // DEVIATION: by id (the original: the place id - first)
    if (theNode != NULL)
        theNode->SetPrerequisite(inPrerequisite);
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdcaa
// Unlocks the epoch: available with its count complete; its nodes that are not obsolete become available
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::Unlock()
{
    this->mIsObsolete = false;
    this->mCurrentSOL = this->mRequiredSOL;
    this->mIsAvailable = true;
    this->mTree->UpdateInterface(false);
    for (unsigned long i = 0; i < this->mNodes.size(); i++) {
        if (!this->mNodes[i].GetIsObsolete()) {
            // DEVIATION: the original made every one available; here the ones whose prerequisites the start's research
            // will have met (EETechTree::DecideStartResearch) and that are in the epochs. The others get the epoch as
            // met and wait for the rest.
            bool theIsAvailable = this->mTree->IsAvailableAtStart(&this->mNodes[i]);
            if (!this->mNodes[i].mData->IsOutsideEpochs() && theIsAvailable) {
                this->mNodes[i].MakeAvailable();
            } else {
                if (!theIsAvailable)
                    this->mTree->WaiveStartPrerequisites(&this->mNodes[i]);
                this->mNodes[i].SetPrerequisite(this->mData->mID);
            }
        }
    }
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdcfe
// Makes the epoch available once enough techs count toward it, and gives its nodes the epoch prerequisite
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::UpdateAvailability()
{
    if (this->mTree == NULL || !(this->mData->mID <= this->mTree->mEndEpoch) || !(this->mCurrentSOL >= this->mRequiredSOL))
        return;
    if (this->mIsAvailable == false) {
        this->mIsAvailable = true;
        EEEvent::Trigger(EEEvent::kEventEpochAvailable, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, NULL);
        this->mTree->UpdateInterface(false);
    }
    for (unsigned long i = 0; i < this->mNodes.size(); i++)
        this->mNodes[i].SetPrerequisite(this->mData->mID);
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdd7e
// Researches the epoch itself
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
long EETechTreeEpoch::ResearchNode()
{
    long theID = this->mData->mID;
    return this->Research(theID, NULL);   // DEVIATION (AoC as a mod): the researching unit, none
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// DEVIATION (AoC as a mod): not in the original. Art of Conquest's wider slot, so that both games' epochs have one
// table; it researches the epoch as the narrower one does (the node's body of the slot, which the epoch had before,
// asked the narrower one too)
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
long EETechTreeEpoch::ResearchNode(EEComplexUnit* inUnit)
{
    return this->ResearchNode();
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdd8a
// Researches the epoch and its nodes
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
// DEVIATION (AoC as a mod): Art of Conquest's argument list in both games; this text does not read inAllNodes
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::ResearchAll(bool inAllNodes)
{
    this->ResearchSelf();
    for (unsigned long i = 0; i < this->mNodes.size(); i++) {
        if (!this->mNodes[i].mData->IsOutsideEpochs())   // DEVIATION: a tech without an epoch is no epoch's to research
            this->mNodes[i].ResearchNode();
    }
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bddbd
// Researches the epoch's nodes of one kind
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
// DEVIATION (AoC as a mod): Art of Conquest's argument list in both games; this text does not read inEpochOnly
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::ResearchKind(long inKind, bool inEpochOnly)
{
    for (unsigned long i = 0; i < this->mNodes.size(); i++) {
        if (this->mNodes[i].mData->mKind == inKind && !this->mNodes[i].mData->IsOutsideEpochs())   // DEVIATION: not a tech without an epoch
            this->mNodes[i].ResearchNode();
    }
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bddf9
// Makes the epoch available and researches it
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::ResearchSelf()
{
    if (this->mIsAvailable == false)
        this->mIsAvailable = true;
    this->Research(this->mData->mID, NULL);   // DEVIATION (AoC as a mod): the researching unit, none
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bde0f
// Researches a node of the epoch, or the epoch itself: fires its event, makes it current, obsoletes outdated nodes;
// returns 2 when already researched, 9 when not possible
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
// DEVIATION (AoC as a mod): Art of Conquest's argument list in both games; this text does not read inUnit
EE_OVERRIDABLE(simulation)
long EETechTreeEpoch::Research(long inID, EEComplexUnit* inUnit)
{
    long theResult;
    if (inID != this->mData->mID) {
        EETechTreeNode* theNode = this->FindNode(inID);   // DEVIATION: by id (the original: the place id - first)
        if (theNode != NULL)
            theResult = theNode->ResearchNode();
        else
            theResult = 9;
    } else if (this->mIsResearched) {
        theResult = 2;
    } else if (this->mIsAvailable && this->mData->mID <= this->mTree->mEndEpoch) {
        this->mIsResearched = true;
        for (unsigned long i = 0; i < this->mNodes.size(); i++)
            this->mNodes[i].SetPrerequisite(this->mData->mID);
        EEEvent::Trigger(this->mData->mResearchedEvent, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, NULL);
        this->mTree->mCurrentEpoch = this->mData->mID;
        EETestFixtureLogEpochResearched(*this->mTree, this->mData->mID);   // TEST ONLY: nothing unless EE_TEST_START_DUMP is set (EETestFixture.cpp)
        this->mTree->ObsoleteOutdatedNodes();
        this->mTree->UpdateInterface(true);
        theResult = 0;
        this->mTree->OnResearched(this->mData->mID, NULL);   // DEVIATION (AoC as a mod): Art of Conquest's arguments
        this->CheckUnitMedia(this->mTree->GetPlayer());
        // DEVIATION: the looks the player's civilization gives in the epoch, of the classes its event does not re-skin
        // too (ee/EEModCivilizations.h; the epoch's stable id: its id here is its number in the chain)
        EEModApplyEpochLooks(this->mTree->GetPlayer(), EEEpochStableID(this->mData->mID));
        // DEVIATION (AoC as a mod): the hook epoch_advanced (ee/EEModEvents.h)
        if (gModHandlers[kModEventEpochAdvanced] != NULL)
            EEModAnnounceEpochAdvanced(this->mTree->GetPlayer(), this->mData->mID);
    } else {
        theResult = 9;
    }
    return theResult;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5cea3e
// Writes the epoch's researched-tech count to the saved game
long EETechTreeEpoch::Save(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& outFile)
{
    return outFile.Write(this->mCurrentSOL);
}

// FUNCTION: EXE 0x5cea53
// Unloads the unit class media the epoch loaded and the epoch's own media
void EETechTreeEpoch::UnloadMedia(EEPlayer* inPlayer)
{
    unsigned long theIndex;
    for (theIndex = 0; theIndex < this->mLoadedUnitClasses.size(); ++theIndex) {
        inPlayer->UnloadUnitClassMedia(this->mLoadedUnitClasses[theIndex]);
    }
    this->mLoadedUnitClasses.clear();
    EETechTreeNode::UnloadMedia(inPlayer);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdf6f
// Unloads the media of the epoch's nodes of one kind
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
void EETechTreeEpoch::UnloadMediaOfKind(long inKind)
{
    for (unsigned long i = 0; i < this->mNodes.size(); i++) {
        if (this->mNodes[i].mData->mKind == inKind)
            this->mNodes[i].UnloadMedia(this->mTree->GetPlayer());
    }
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdfc1
// Returns the epoch (for its own id) or one of its nodes, or NULL
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
EETechTreeNode* EETechTreeEpoch::Get(long inID)
{
    EETechTreeNode* theResult = NULL;
    if (inID == this->mData->mID) {
        theResult = this;
    } else {
        unsigned long theIndex = inID - this->mFirstNodeID;
        if (theIndex < this->mNodes.size())
            theResult = &this->mNodes[theIndex];
    }
    return theResult;
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTreeEpoch.cpp
// FUNCTION: EE 0x5bdff7
// Copies another epoch's state and its nodes for this tree (the node data stays shared)
// DEVIATION (AoC as a mod): opened for override: an expansion keeps an epoch's techs its own way (Art of Conquest: a
// map by id, where Empire Earth keeps a vector with placeholder rows); the class is opened whole
EE_OVERRIDABLE(simulation)
EETechTreeEpoch& EETechTreeEpoch::operator=(const EETechTreeEpoch& inOther)
{
    this->mData = inOther.mData;
    this->mEpoch = inOther.mEpoch;
    this->mObsoleteEpoch = inOther.mObsoleteEpoch;
    this->mIsResearched = inOther.mIsResearched;
    this->mIsObsolete = inOther.mIsObsolete;
    this->mIsAvailable = inOther.mIsAvailable;
    this->mFirstNodeID = inOther.mFirstNodeID;
    this->mRequiredSOL = inOther.mRequiredSOL;
    this->mIsAllowed = inOther.mIsAllowed;
    this->mButton = inOther.mButton;
    this->mCurrentSOL = inOther.mCurrentSOL;
    this->mNextEpoch = inOther.mNextEpoch;
    this->mName = inOther.mName;
    this->mPrerequisiteFlags = inOther.mPrerequisiteFlags;
    this->mIsResearched = inOther.mIsResearched;
    this->mIsObsolete = inOther.mIsObsolete;
    this->mIsAvailable = inOther.mIsAvailable;
    this->mIsCountingSOL = false;
    this->mNodes.resize(inOther.mNodes.size());
    for (unsigned long i = 0; i < inOther.mNodes.size(); i++) {
        this->mNodes[i] = inOther.mNodes[i];
        this->mNodes[i].mTree = this->mTree;
    }
    return *this;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5cec0e
// Destroys a class-cost map
// (std::map<long, long*>'s dtor: _Tree::~_Tree, Dinkum <xtree>)

// FUNCTION: EXE 0x5cec39
// Destroys a node map
// (std::map<long, EETechTreeNode*>'s dtor: _Tree::~_Tree, Dinkum <xtree>)

// FUNCTION: EXE 0x5cec64
// Empties a node map
// (std::map<long, EETechTreeNode*>::clear, Dinkum <xtree>)

// FUNCTION: EXE 0x5cec78
// Erases a range of a class-cost map
// (std::map<long, long*>'s _Tree::erase(first, last), Dinkum <xtree>)

// FUNCTION: EXE 0x5cece9
// Erases a range of a node map
// (std::map<long, EETechTreeNode*>'s _Tree::erase(first, last), Dinkum <xtree>)

// FUNCTION: EXE 0x5ced5a
// Erases a subtree of a class-cost map
// (std::map<long, long*>'s _Tree::_Erase, Dinkum <xtree>)

// FUNCTION: EXE 0x5ced8c
// Erases a subtree of a node map
// (std::map<long, EETechTreeNode*>'s _Tree::_Erase, Dinkum <xtree>)

// FUNCTION: EXE 0x5cedbe
// Returns the game variant of the current game options
// (EEWorld::GetGameVariant, inline in ee/EEWorld.h)

// SYNTHETIC: EXE 0x5cdf25
// SYNTHETIC: EXE 0x5cdf2f
// SYNTHETIC: EXE 0x5cdf40
// SYNTHETIC: EXE 0x5cdf4c
