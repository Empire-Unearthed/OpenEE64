// Art of Conquest's functions of Empire Earth/Tech Tree/EETechTreeEpoch.cpp (the switch between the two games:
// tools/game_switch.py): the epoch owns its tech nodes one by one and deletes them, and its events get the researching
// unit.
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
#include "ee/EETechTreeTechID.h"
#include "ee/EEModCivilizations.h"   // DEVIATION: the looks of a player's civilization

void EETestFixtureLogEpochResearched(EETechTree& inTree, long inEpoch);   // EETestFixture.cpp (TEST ONLY)

// FUNCTION: EXE 0x5cdfcf
// Destroys the epoch and the tech nodes it owns
EETechTreeEpoch::~EETechTreeEpoch()
{
    this->DeleteNodes();
}

// FUNCTION: EXE 0x5cdff6
// Deletes every tech node of the epoch
void EETechTreeEpoch::DeleteNodes()
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        EETechTreeNode* theTreeNode = theNode->second;
        if (theTreeNode != NULL)
            delete theTreeNode;
        ++theNode;
    }
    this->mNodesByID.clear();
}

// FUNCTION: EXE 0x5ce10e
// Reads the epoch's record and its tech nodes from the tech tree file (nodes with epoch ids are dropped)
long EETechTreeEpoch::Load(FSFile& inFile, EETechTree* inTree)
{
    // DEVIATION (AoC as a mod): the record by LoadRecord, one text of both games
    unsigned long theNodeCount = 0;
    long theResult = this->LoadRecord(inFile, inTree, theNodeCount);
    if (theResult == kErrorOK) {
        for (unsigned long k = 0; k < theNodeCount; k++) {
            if (theResult != kErrorOK)
                break;
            EETechTreeNode* theNode = new EETechTreeNode;
            theResult = theNode->Load(inFile, this->mTree);
            if (theResult == kErrorOK && theNode->mData->mID > gEpochCount) {
                this->mNodesByID.insert(std::map<long, EETechTreeNode*>::value_type(theNode->mData->mID, theNode));
            } else {
                theNode->Unload();
                delete theNode;
            }
        }
    }
    return theResult;
}

// DEVIATION (new): the epoch's techs get the epoch as theirs; the ones their id would not find (another epoch's
// thousand) are given to the tree
void EETechTreeEpoch::IndexPlacedNodes()
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    for (theNode = this->mNodesByID.begin(); theNode != this->mNodesByID.end(); ++theNode) {
        theNode->second->mEpoch = this->mData->mID;
        if (theNode->first / 1000 - 1 != this->mData->mID)
            this->mTree->mPlacedNodes[theNode->first] = theNode->second;
    }
}

// FUNCTION: EXE 0x5ce3c9
// Unloads and deletes every tech node and the epoch's data
long EETechTreeEpoch::Unload()
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        EETechTreeNode* theTreeNode = theNode->second;
        theTreeNode->Unload();
        if (theTreeNode != NULL)
            delete theTreeNode;
        ++theNode;
    }
    this->mNodesByID.clear();
    if (this->mData != NULL) {
        delete this->mData;
        this->mData = NULL;
    }
    return 0;
}

// FUNCTION: EXE 0x5ce439
// Appends the ids of the epoch's tech nodes
void EETechTreeEpoch::GetNodeIDs(std::vector<long>& outIDs)
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        outIDs.push_back(theNode->first);
        ++theNode;
    }
}

// FUNCTION: EXE 0x5ce5b5
// Loads the media of every unit class the epoch's buildings make and the epoch's own media
void EETechTreeEpoch::LoadMedia(EEPlayer* inPlayer)
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        EETechTreeNode* theTreeNode = theNode->second;
        if (theTreeNode->NeedsUnitMedia() == true) {
            inPlayer->SetUnitClassMedia(theTreeNode->mData->mUnitClass, 0x7f);
            long theUnitClass = theTreeNode->mData->mUnitClass;
            this->mLoadedUnitClasses.push_back(theUnitClass);
        }
        ++theNode;
    }
    EETechTreeNode::LoadMedia(inPlayer);
}

// FUNCTION: EXE 0x5ce624
// Loads the media of the epoch's nodes of one kind
void EETechTreeEpoch::LoadMediaOfKind(long inKind)
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        EETechTreeNode* theTreeNode = theNode->second;
        if (theTreeNode->mData->mKind == inKind)
            theTreeNode->LoadMedia(this->mTree->GetPlayer());
        ++theNode;
    }
}

// FUNCTION: EXE 0x5ce675
// Makes a node of the epoch obsolete, or the epoch itself when it is still ahead (its obsolete event fires)
void EETechTreeEpoch::MakeObsolete(long inID)
{
    if (inID != this->mData->mID) {
        std::map<long, EETechTreeNode*>::iterator theNode = this->mNodesByID.find(inID);
        if (theNode != this->mNodesByID.end())
            theNode->second->SetObsolete(true, false);
    } else {
        if (this->mIsObsolete == false && this->mTree->mCurrentEpoch < inID) {
            this->mIsObsolete = true;
            EEEvent::Trigger(this->mData->mObsoleteEvent, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, NULL);
            this->mTree->UpdateInterface(false);
        }
    }
}

// FUNCTION: EXE 0x5ce6e9
// Makes the nodes whose obsolete epoch has passed obsolete
void EETechTreeEpoch::ObsoleteOutdatedNodes()
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    long theEpoch = this->mTree->mCurrentEpoch;
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        EETechTreeNode* theTreeNode = theNode->second;
        if (theTreeNode->mIsObsolete == false && theTreeNode->mObsoleteEpoch < theEpoch)
            theTreeNode->SetObsolete(true, false);
        ++theNode;
    }
}

// FUNCTION: EXE 0x5ce738
// Satisfies one prerequisite of a node of the epoch
void EETechTreeEpoch::SetPrerequisite(long inID, long inPrerequisite)
{
    std::map<long, EETechTreeNode*>::iterator theNode = this->mNodesByID.find(inID);
    if (theNode != this->mNodesByID.end())
        theNode->second->SetPrerequisite(inPrerequisite);
}

// FUNCTION: EXE 0x5ce766
// Unlocks the epoch: available with its count complete; its nodes become available or get the epoch prerequisite
void EETechTreeEpoch::Unlock()
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    this->mIsObsolete = false;
    this->mCurrentSOL = this->mRequiredSOL;
    this->mIsAvailable = true;
    this->mTree->UpdateInterface(false);
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        if (!theNode->second->GetIsObsolete()) {
            // DEVIATION: the original made every one marked available with its epoch available (the record's field:
            // every tech that is in the epochs); here the ones of them whose prerequisites the start's research will
            // have met (EETechTree::DecideStartResearch)
            bool theIsAvailable = this->mTree->IsAvailableAtStart(theNode->second);
            if (!theNode->second->mData->IsOutsideEpochs() && theIsAvailable) {
                theNode->second->MakeAvailable();
            } else {
                if (!theIsAvailable)
                    this->mTree->WaiveStartPrerequisites(theNode->second);
                theNode->second->SetPrerequisite(this->mData->mID);
            }
        }
        ++theNode;
    }
}

// FUNCTION: EXE 0x5ce7db
// Makes the epoch available once enough techs count toward it, and gives its nodes the epoch prerequisite
void EETechTreeEpoch::UpdateAvailability()
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    if (this->mTree == NULL || !(this->mData->mID <= this->mTree->mEndEpoch) || !(this->mCurrentSOL >= this->mRequiredSOL))
        return;
    if (this->mIsAvailable == false) {
        this->mIsAvailable = true;
        EEEvent::Trigger(EEEvent::kEventEpochAvailable, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, NULL);
        this->mTree->UpdateInterface(false);
    }
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        theNode->second->SetPrerequisite(this->mData->mID);
        ++theNode;
    }
}

// DEVIATION (AoC as a mod): not in the original. The base game's slot, so that both games' epochs have one table; it
// researches the epoch for no unit (the node's body of the slot, which the epoch had before, asked the wider one
// with NULL too)
long EETechTreeEpoch::ResearchNode()
{
    return this->ResearchNode(NULL);
}

// FUNCTION: EXE 0x5ce862
// Researches the epoch itself
long EETechTreeEpoch::ResearchNode(EEComplexUnit* inUnit)
{
    long theID = this->mData->mID;
    return this->Research(theID, inUnit);
}

// FUNCTION: EXE 0x5ce875
// Researches the epoch and its nodes researched with it (every node when asked)
void EETechTreeEpoch::ResearchAll(bool inAllNodes)
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    this->ResearchSelf();
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        EETechTreeNode* theTreeNode = theNode->second;
        if (!theTreeNode->mData->IsOutsideEpochs() || inAllNodes == true)   // DEVIATION: the record's field said the same
            theTreeNode->ResearchNode(NULL);
        ++theNode;
    }
}

// FUNCTION: EXE 0x5ce8c5
// Researches the epoch's nodes of one kind (only those researched with the epoch when asked)
void EETechTreeEpoch::ResearchKind(long inKind, bool inEpochOnly)
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        EETechTreeNode* theTreeNode = theNode->second;
        if (theTreeNode->mData->mKind == inKind && (!inEpochOnly || !theTreeNode->mData->IsOutsideEpochs()))   // DEVIATION: as ResearchAll
            theTreeNode->ResearchNode(NULL);
        ++theNode;
    }
}

// FUNCTION: EXE 0x5ce918
// Makes the epoch available and researches it
void EETechTreeEpoch::ResearchSelf()
{
    if (this->mIsAvailable == false)
        this->mIsAvailable = true;
    this->Research(this->mData->mID, NULL);
}

// FUNCTION: EXE 0x5ce930
// Researches a node of the epoch, or the epoch itself: fires its event, makes it current, obsoletes outdated nodes;
// returns 2 when already researched, 9 when not possible
long EETechTreeEpoch::Research(long inID, EEComplexUnit* inUnit)
{
    std::map<long, EETechTreeNode*>::iterator theNode;
    long theResult;
    if (inID != this->mData->mID) {
        theNode = this->mNodesByID.find(inID);
        if (theNode != this->mNodesByID.end())
            theResult = theNode->second->ResearchNode(inUnit);
        else
            theResult = 9;
    } else if (this->mIsResearched) {
        theResult = 2;
    } else if (this->mIsAvailable && this->mData->mID <= this->mTree->mEndEpoch) {
        this->mIsResearched = true;
        theNode = this->mNodesByID.begin();
        while (theNode != this->mNodesByID.end()) {
            theNode->second->SetPrerequisite(this->mData->mID);
            ++theNode;
        }
        EEEvent::Trigger(this->mData->mResearchedEvent, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, inUnit);
        this->mTree->mCurrentEpoch = this->mData->mID;
        EETestFixtureLogEpochResearched(*this->mTree, this->mData->mID);   // TEST ONLY: nothing unless EE_TEST_START_DUMP is set (EETestFixture.cpp)
        this->mTree->ObsoleteOutdatedNodes();
        this->mTree->UpdateInterface(true);
        theResult = 0;
        this->mTree->OnResearched(this->mData->mID, NULL);
        this->CheckUnitMedia(this->mTree->GetPlayer());
        // DEVIATION: the looks the player's civilization gives in the epoch, of the classes its event does not re-skin
        // too (ee/EEModCivilizations.h; the epoch's stable id: its id here is its number in the chain)
        EEModApplyEpochLooks(this->mTree->GetPlayer(), EEEpochStableID(this->mData->mID));
    } else {
        theResult = 9;
    }
    return theResult;
}

// FUNCTION: EXE 0x5cea9a
// Unloads the media of the epoch's nodes of one kind
void EETechTreeEpoch::UnloadMediaOfKind(long inKind)
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
    theNode = this->mNodesByID.begin();
    while (theNode != this->mNodesByID.end()) {
        EETechTreeNode* theTreeNode = theNode->second;
        if (theTreeNode->mData->mKind == inKind)
            theTreeNode->UnloadMedia(this->mTree->GetPlayer());
        ++theNode;
    }
}

// FUNCTION: EXE 0x5ceaeb
// Returns the epoch (for its own id) or one of its nodes, or NULL
EETechTreeNode* EETechTreeEpoch::Get(long inID)
{
    EETechTreeNode* theResult = NULL;
    if (inID == this->mData->mID) {
        theResult = this;
    } else {
        std::map<long, EETechTreeNode*>::iterator theNode = this->mNodesByID.find(inID);
        if (theNode != this->mNodesByID.end())
            theResult = theNode->second;
    }
    return theResult;
}

// FUNCTION: EXE 0x5ceb26
// Copies another epoch's state and deep-copies its nodes for this tree (the node data stays shared)
EETechTreeEpoch& EETechTreeEpoch::operator=(const EETechTreeEpoch& inOther)
{
    std::map<long, EETechTreeNode*>::const_iterator theNode;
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
    this->DeleteNodes();
    theNode = inOther.mNodesByID.begin();
    while (theNode != inOther.mNodesByID.end()) {
        EETechTreeNode* theCopy = new EETechTreeNode;
        *theCopy = *theNode->second;
        theCopy->mTree = this->mTree;
        this->mNodesByID.insert(std::map<long, EETechTreeNode*>::value_type(theCopy->mData->mID, theCopy));
        ++theNode;
    }
    return *this;
}
