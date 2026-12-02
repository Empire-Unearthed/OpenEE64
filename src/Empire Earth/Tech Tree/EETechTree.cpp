// C:\EEX\Empire Earth\Tech Tree\EETechTree.cpp (__FILE__ 0x4c5c08; RTTI EETechTree > RTSTechTree, vtables 0x446114 /
// 0x446120). A player's tech tree: 0x1cba2f..0x1cdf25 (the eight key chains and sUnitClassInfo's chain, the ctor ..
// EEEvent::GetEffect's COMDAT; EETechTreeEpoch.cpp's key chain 0x1cdf25 opens the next unit). Classes in
// ee/EEPlayer.h. Unit flags: the exe's module set.

#include <windows.h>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/GERasterizer.h"
#include "lle/GERhombus.h"
#include "lle/GEBitmap.h"
#include "lle/UIControl.h"
#include "lle/UIEvent.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEEvent.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EmpireEarth.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModManager.h"
#include "ee/EEModEvents.h"
#include "lle/UResourceFile.h"
#include "ee/EEModOverride.h"   // DEVIATION (AoC as a mod): the mark EE_OVERRIDABLE
#include "ee/EESaveGameFiles.h"   // DEVIATION (AoC as a mod): gSaveGameMinorVersion
#include "ee/EEModSaveLayout.h"   // DEVIATION (AoC as a mod): EEModSavedEpochCount

void EETestFixtureLogStartState(EETechTree& inTree, long inEpoch);   // EETestFixture.cpp (TEST ONLY)
void EETestFixtureLogTold(EETechTree& inTree, long inTech, long inPrerequisite);   // EETestFixture.cpp (TEST ONLY)

// DEVIATION: the number of epochs (ee/EETechTreeTechID.h): the original's until the table is read
long gEpochCount = EE_AOC_VALUE(14, 15);
const UString EETechTree::sNumEpochs("EETechTree-NumEpochs");
const UString EETechTree::sNumTechIDs("EETechTree-NumTechIDs");
const UString EETechTree::sTechNodeID("EETechTree-TechNodeID");
const UString EETechTree::sNodeIsResearched("EETechTree-NodeIsResearched");
const UString EETechTree::sNodeIsObsolete("EETechTree-NodeIsObsolete");
const UString EETechTree::sCurrentEpoch("EETechTree-CurrentEpoch");
const UString EETechTree::sStartEpoch("EETechTree-StartEpoch");
const UString EETechTree::sEndEpoch("EETechTree-EndEpoch");

// gTechTree's event effects by unit class (BuildUnitClassInfo 0x1cbe4a fills it; GetUnitClassMediaMask/IsLatestEffect read it). The
// ctor, copy ctor and dtor are user-declared inline (COMDATs 0x1cd48d/0x1cd503/0x1cd5cf after map::operator[]): the
// copy ctor default-constructs the vectors and assigns them, the dtor clears them before their own dtors.
// One vector per effect kind (provisional names).
struct EETechTreeUnitClassInfo {
    EETechTreeUnitClassInfo()
    {
        this->mTechnology = kTechNone;
    }
    EETechTreeUnitClassInfo(const EETechTreeUnitClassInfo& inOther)
    {
        this->mModelTechs = inOther.mModelTechs;
        this->mAcknowledgeSound1Techs = inOther.mAcknowledgeSound1Techs;
        this->mAcknowledgeSound2Techs = inOther.mAcknowledgeSound2Techs;
        this->mCreationSoundTechs = inOther.mCreationSoundTechs;
        this->mDeathSoundTechs = inOther.mDeathSoundTechs;
        this->mSelectionSound1Techs = inOther.mSelectionSound1Techs;
        this->mSelectionSound2Techs = inOther.mSelectionSound2Techs;
        this->mTechnology = inOther.mTechnology;
    }
    ~EETechTreeUnitClassInfo()
    {
        this->mModelTechs.clear();
        this->mAcknowledgeSound1Techs.clear();
        this->mAcknowledgeSound2Techs.clear();
        this->mCreationSoundTechs.clear();
        this->mDeathSoundTechs.clear();
        this->mSelectionSound1Techs.clear();
        this->mSelectionSound2Techs.clear();
    }

    std::vector<long> mModelTechs;          // +0x00
    std::vector<long> mAcknowledgeSound1Techs;  // +0x10
    std::vector<long> mAcknowledgeSound2Techs;  // +0x20
    std::vector<long> mCreationSoundTechs;  // +0x30
    std::vector<long> mDeathSoundTechs;     // +0x40
    std::vector<long> mSelectionSound1Techs;  // +0x50
    std::vector<long> mSelectionSound2Techs;  // +0x60
    long mTechnology;                       // +0x70 the kind-9 effect's technology (100000: none)
};

static std::map<long, EETechTreeUnitClassInfo> sUnitClassInfo;    // 0x562d40 (unguarded atexit dtor: not a class static)

// FUNCTION: EXE 0x5cbc87
// Reads a tech's researched, obsolete and editor-obsoleted flags; false for an unknown tech id
bool EETechTree::GetTechIDState(long inTechID, bool& outIsResearched, bool& outIsObsolete,
    bool& outScenEditorObsoleted)
{
    bool theResult = false;
    EETechTreeNode* theNode = this->Get(inTechID);
    if (theNode != NULL) {
        outIsResearched = theNode->mIsResearched;
        outIsObsolete = theNode->GetIsObsolete();
        outScenEditorObsoleted = theNode->mScenEditorObsoleted;
        theResult = true;
    }
    return theResult;
}

// FUNCTION: EXE 0x5cbcc2
// Creates an empty tech tree spanning every epoch
EETechTree::EETechTree()
    : mPlayer(NULL), mCurrentEpoch(kTechEpochPrehistoric), mStartEpoch(kTechEpochPrehistoric), mEndEpoch((gEpochCount - 1)), mMediaID(0), mEpochNameID(IDS_PREHISTORIC_AGE), mIsLoaded(false)
{
    this->mEpochsBeforeWonders = 1;
    this->mEpochs.resize(gEpochCount);   // DEVIATION: the original's array
    this->mReachableEpochs = gEpochCount;
    for (long i = 0; i < gEpochCount; i++)
        this->mEpochStableIDs.push_back(i);
}

// SYNTHETIC: EXE 0x5cbd7d
// (the scalar deleting destructor, emitted with the vtable; slot EETechTree+0x0)

// FUNCTION: EXE 0x5cbd99
// Destroys the tech tree and its epochs
EETechTree::~EETechTree()
{
}

// FUNCTION: EXE 0x5cbdf0
// Reads every epoch's nodes from the tech tree file and resets the epoch range to all epochs
long EETechTree::Load(FSFile& inFile)
{
    long theResult;
    inFile.Open(kFileAccessRead);
    for (long i = 0; i < gEpochCount; i++)
        theResult = this->mEpochs[i].Load(inFile, this);
    // DEVIATION: the epochs the table holds past the original's number, to the file's end (an epoch's id is its
    // place); the number of epochs is what was read
    for (;;) {
        this->mEpochs.push_back(EETechTreeEpoch());
        EETechTreeEpoch& theEpoch = this->mEpochs.back();
        long theMore = theEpoch.Load(inFile, this);
        if (theMore != kErrorOK || theEpoch.mData == NULL || theEpoch.mData->mID != (long)this->mEpochs.size() - 1) {
            theEpoch.Unload();
            this->mEpochs.pop_back();
            break;
        }
    }
    gEpochCount = (long)this->mEpochs.size();
    this->OrderEpochs(inFile);   // DEVIATION (new): the chain's order
    this->mStartEpoch = kTechEpochPrehistoric;
    this->mIsLoaded = false;
    this->mEndEpoch = this->mReachableEpochs - 1;   // DEVIATION: the last epoch the chain reaches (the original: the last)
    inFile.Close();
    this->IndexPlacedNodes();        // DEVIATION (new)
    this->NumberEpochReferences();   // DEVIATION (new)
    this->FindTechsOutsideEpochs();   // DEVIATION (new)
    return theResult;
}

// FUNCTION: EXE 0x5cbe4a
// Indexes, per unit type, the techs whose research event changes its model or sounds or upgrades it into
// another class (the shared table the media-mask queries read)
void EETechTree::BuildUnitClassInfo()
{
    std::vector<long> theIDs;
    for (long theEpoch = 0; theEpoch < gEpochCount; theEpoch++) {
        theIDs.clear();
        gTechTree.GetEpochNodeIDs(theEpoch, theIDs);
        theIDs.push_back(theEpoch);
        for (unsigned long i = 0; i < theIDs.size(); i++) {
            EETechTreeNode* theNode = gTechTree.Get(theIDs[i]);
            if (theNode == NULL || !(theNode->mData->mResearchedEvent > 0))
                continue;
            EEEvent* theEvent = EEEvent::Get(theNode->mData->mResearchedEvent);
            if (theEvent == NULL)
                continue;
            for (unsigned long j = 0; j < theEvent->GetNumEffects(); j++) {
                long theUnitClass = EEEvent::GetEventEffect(theEvent->GetEffect(j))->mUnitClass;
                // DEVIATION (AoC as a mod): the class table's size (the original: 0x300; Art of Conquest's 0x367)
                EEUnitClass* theClass = (theUnitClass > 0 && theUnitClass < (long)gUnitClassTableSize) ? gUnitClassTable[theUnitClass] : NULL;
                if (theClass != NULL) {
                    switch (EEEvent::GetEventEffect(theEvent->GetEffect(j))->mKind) {
                    case 6:
                        sUnitClassInfo[theClass->mUnitType].mModelTechs.push_back(theIDs[i]);
                        break;
                    case 9: {
                        EETechTreeNode* theTechnology =
                            gTechTree.Get(EEEvent::GetEventEffect(theEvent->GetEffect(j))->mTechnology);
                        if (theTechnology != NULL && gUnitClassTable[theTechnology->mData->mUnitClass] != NULL)
                            sUnitClassInfo[gUnitClassTable[theTechnology->mData->mUnitClass]->mUnitType].mTechnology =
                                theIDs[i];
                        break;
                    }
                    case 0xf:
                        sUnitClassInfo[theClass->mUnitType].mAcknowledgeSound1Techs.push_back(theIDs[i]);
                        break;
                    case 0x10:
                        sUnitClassInfo[theClass->mUnitType].mCreationSoundTechs.push_back(theIDs[i]);
                        break;
                    case 0x11:
                        sUnitClassInfo[theClass->mUnitType].mDeathSoundTechs.push_back(theIDs[i]);
                        break;
                    case 0x12:
                        sUnitClassInfo[theClass->mUnitType].mSelectionSound1Techs.push_back(theIDs[i]);
                        break;
                    case 0x14:
                        sUnitClassInfo[theClass->mUnitType].mAcknowledgeSound2Techs.push_back(theIDs[i]);
                        break;
                    case 0x15:
                        sUnitClassInfo[theClass->mUnitType].mSelectionSound2Techs.push_back(theIDs[i]);
                        break;
                    }
                } else if (EEEvent::GetEventEffect(theEvent->GetEffect(j))->mKind == 9) {
                    EETechTreeNode* theTechnology =
                        gTechTree.Get(EEEvent::GetEventEffect(theEvent->GetEffect(j))->mTechnology);
                    if (theTechnology != NULL && gUnitClassTable[theTechnology->mData->mUnitClass] != NULL)
                        sUnitClassInfo[gUnitClassTable[theTechnology->mData->mUnitClass]->mUnitType].mTechnology =
                            theIDs[i];
                }
            }
        }
    }
}

// FUNCTION: EXE 0x5cc282
// Unloads every epoch's media
void EETechTree::UnloadAll()
{
    for (long i = 0; i < gEpochCount; i++) {
        this->mEpochs[i].Unload();
    }
}

// FUNCTION: EXE 0x5cc29a
// Reapplies the saved obsolete techs, then researches the saved researched techs
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5bb8c5): the wider ResearchNode,
// for no unit (in the base game it researches as the narrower one)
void EETechTree::ApplySavedResearch()
{
    std::vector<long> theUnused1;
    std::vector<long> theUnused2;
    std::vector<long>::iterator theID;
    for (theID = this->mObsoleteIDs.begin(); theID != this->mObsoleteIDs.end(); theID++) {
        EETechTreeNode* theNode = this->Get(*theID);
        if (theNode != NULL)
            theNode->SetObsolete(true, true);
    }
    for (theID = this->mResearchedIDs.begin(); theID != this->mResearchedIDs.end(); theID++) {
        EETechTreeNode* theNode = this->Get(*theID);
        if (theNode != NULL) {
            theNode->mIsAvailable = true;
            theNode->ResearchNode(NULL);
        }
    }
}

// FUNCTION: EXE 0x5cc330
// Reapplies the scenario editor's obsoleted techs and clears that flag from default-obsoleted techs not in the list
void EETechTree::ApplySavedScenEditorObsoleted()
{
    std::vector<long> theIDs;
    std::vector<long> theCleared;
    this->GetNodeIDs(theIDs);
    for (long i = theIDs.size() - 1; i >= 0; i--) {
        EETechTreeNode* theNode = this->Get(theIDs[i]);
        if (theNode == NULL || theNode->mData->mObsoletedByDefault != true)
            continue;
        long theID = theNode->mData->mID;
        std::vector<long>::iterator theFound;
        theFound = std::find(this->mScenEditorObsoletedIDs.begin(), this->mScenEditorObsoletedIDs.end(), theID);
        if (theFound == this->mScenEditorObsoletedIDs.end())
            theCleared.push_back(theIDs[i]);
    }
    for (std::vector<long>::iterator theObsoleted = this->mScenEditorObsoletedIDs.begin(); theObsoleted != this->mScenEditorObsoletedIDs.end(); theObsoleted++) {
        EETechTreeNode* theNode = this->Get(*theObsoleted);
        if (theNode != NULL)
            theNode->SetScenEditorObsoleted(true, true);
    }
    for (long j = theCleared.size() - 1; j >= 0; j--) {
        EETechTreeNode* theNode = this->Get(theCleared[j]);
        if (theNode != NULL)
            theNode->SetScenEditorObsoleted(false, true);
    }
}

// FUNCTION: EXE 0x5cc4af
// Collects the ids of every node of every epoch
void EETechTree::GetNodeIDs(std::vector<long>& outIDs)
{
    for (long i = 0; i < gEpochCount; i++) {
        this->GetEpochNodeIDs(i, outIDs);
    }
}

// FUNCTION: EXE 0x5cc4cc
// Collects the node ids of one epoch
void EETechTree::GetEpochNodeIDs(long inEpoch, std::vector<long>& outIDs)
{
    if (inEpoch >= kTechEpochPrehistoric && inEpoch < gEpochCount) {
        this->mEpochs[inEpoch].GetNodeIDs(outIDs);
    }
}

// FUNCTION: EXE 0x5cc4ec
// Adds a sync checksum of every tech's and epoch's researched/obsolete state, weighted by position
void EETechTree::GetChecksum(ESChecksum& ioChecksum)
{
    std::vector<long> theIDs;
    unsigned long theChecksum = 0;
    bool theCurrentNodeIsObsolete = false;
    bool theCurrentNodeIsResearched = false;
    bool theScenEditorObsoleted = false;
    this->GetNodeIDs(theIDs);
    long theWeight = gEpochCount;
    for (long i = 0; i < gEpochCount; i++) {
        long theID = this->mEpochs[i].mData->mID;
        theIDs.push_back(theID);
    }
    for (std::vector<long>::iterator theIterator = theIDs.begin(); theIterator != theIDs.end(); theIterator++, theWeight++) {
        ESVERIFY_AT(this->GetTechIDState(*theIterator, theCurrentNodeIsResearched, theCurrentNodeIsObsolete, theScenEditorObsoleted), 512);
        long theState = 0;
        if (theCurrentNodeIsResearched)
            theState = 1;
        if (theCurrentNodeIsObsolete)
            theState += 2;
        theChecksum += *theIterator * theState * theWeight;
    }
    ioChecksum.AddChecksum("EETechTree", theChecksum);
}

// FUNCTION: EXE 0x5cc5db
// Adds up the resource costs (kinds 2..6) of a tech and every unresearched prerequisite and upgrade path to it
void EETechTree::SumCosts(long inID, long inUnitClass, long* ioCosts)
{
    while (inID >= kTechEpochPrehistoric && inID < kTechNone) {
        EETechTreeNode* theNode = this->Get(inID);
        if (!theNode->GetIsAvailable() || theNode->mIsResearched)
            break;
        for (unsigned long i = 2; i < 7; i++)
            ioCosts[i] += theNode->GetCost(i, inUnitClass, 1.0f);
        EEUnitClass* theClass = gUnitClassTable[theNode->GetUnitClass(0)];
        EETechTreeNode* theUpgrade = this->Get(theClass != NULL ? theClass->mTechnology : 100000);
        if (theUpgrade != NULL && theUpgrade->GetUnitClass(0) != 0) {
            theClass = gUnitClassTable[theUpgrade->GetUnitClass(0)];
            if ((theClass != NULL ? theClass->mTechnology : 100000) != inID)
                this->SumCosts(theUpgrade->mData->mID, inUnitClass, ioCosts);
        }
        // DEVIATION: the list in place of the four fields (the fourth was followed in this loop, an empty one was
        // tech 0, the first epoch, which is researched from the start of a game and adds nothing)
        for (unsigned long i = 0; i < theNode->mData->mPrerequisites.size(); i++)
            this->SumCosts(theNode->mData->mPrerequisites[i], inUnitClass, ioCosts);
        break;
    }
}

// FUNCTION: EXE 0x5cc710
// Tells which media of a unit class a tree starting at a later epoch still needs: false when the class is
// upgraded away before the start epoch, else a mask without models and sounds replaced before it
bool EETechTree::GetUnitClassMediaMask(EETechTree* inTree, long inUnitClass, unsigned long* outMask)
{
    bool theResult = true;
    *outMask = kMediaAll;
    if (sUnitClassInfo.find(inUnitClass) != sUnitClassInfo.end()) {
        if (sUnitClassInfo[inUnitClass].mTechnology != kTechNone) {
            EETechTreeNode* theNode = inTree->Get(sUnitClassInfo[inUnitClass].mTechnology);
            if (theNode != NULL && theNode->mEpoch < inTree->mStartEpoch && !theNode->mScenEditorObsoleted)
                theResult = false;
        } else {
            if (sUnitClassInfo[inUnitClass].mModelTechs.size() > 0
                && inTree->Get(sUnitClassInfo[inUnitClass].mModelTechs[0])->mEpoch < inTree->mStartEpoch)
                *outMask &= ~kMediaModel;
            if (sUnitClassInfo[inUnitClass].mAcknowledgeSound1Techs.size() > 0
                && inTree->Get(sUnitClassInfo[inUnitClass].mAcknowledgeSound1Techs[0])->mEpoch < inTree->mStartEpoch)
                *outMask &= ~kMediaAcknowledgeSound1;
            if (sUnitClassInfo[inUnitClass].mAcknowledgeSound2Techs.size() > 0
                && inTree->Get(sUnitClassInfo[inUnitClass].mAcknowledgeSound2Techs[0])->mEpoch < inTree->mStartEpoch)
                *outMask &= ~kMediaAcknowledgeSound2;
            if (sUnitClassInfo[inUnitClass].mCreationSoundTechs.size() > 0
                && inTree->Get(sUnitClassInfo[inUnitClass].mCreationSoundTechs[0])->mEpoch < inTree->mStartEpoch)
                *outMask &= ~kMediaCreationSound;
            if (sUnitClassInfo[inUnitClass].mDeathSoundTechs.size() > 0
                && inTree->Get(sUnitClassInfo[inUnitClass].mDeathSoundTechs[0])->mEpoch < inTree->mStartEpoch)
                *outMask &= ~kMediaDeathSound;
            if (sUnitClassInfo[inUnitClass].mSelectionSound1Techs.size() > 0
                && inTree->Get(sUnitClassInfo[inUnitClass].mSelectionSound1Techs[0])->mEpoch < inTree->mStartEpoch)
                *outMask &= ~kMediaSelectionSound1;
            if (sUnitClassInfo[inUnitClass].mSelectionSound2Techs.size() > 0
                && inTree->Get(sUnitClassInfo[inUnitClass].mSelectionSound2Techs[0])->mEpoch < inTree->mStartEpoch)
                *outMask &= ~kMediaSelectionSound2;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x5cc9e8
// Tells whether a tech's model or sound effect for a unit class is the latest one the tree still uses
bool EETechTree::IsLatestEffect(EETechTree* inTree, long inID, long inUnitClass, long inKind)
{
    std::vector<long>* theIDs = NULL;
    bool theResult = true;
    std::vector<long>::iterator theID;
    switch (inKind) {
    case 6:
        theIDs = &sUnitClassInfo[inUnitClass].mModelTechs;
        break;
    case 0xf:
        theIDs = &sUnitClassInfo[inUnitClass].mAcknowledgeSound1Techs;
        break;
    case 0x10:
        theIDs = &sUnitClassInfo[inUnitClass].mCreationSoundTechs;
        break;
    case 0x11:
        theIDs = &sUnitClassInfo[inUnitClass].mDeathSoundTechs;
        break;
    case 0x12:
        theIDs = &sUnitClassInfo[inUnitClass].mSelectionSound1Techs;
        break;
    case 0x14:
        theIDs = &sUnitClassInfo[inUnitClass].mAcknowledgeSound2Techs;
        break;
    case 0x15:
        theIDs = &sUnitClassInfo[inUnitClass].mSelectionSound2Techs;
        break;
    }
    theID = std::find(theIDs->begin(), theIDs->end(), inID);
    for (theID++; theID != theIDs->end(); theID++) {
        EETechTreeNode* theNode = inTree->Get(*theID);
        if (theNode->mEpoch < inTree->mStartEpoch && !theNode->mScenEditorObsoleted) {
            theResult = false;
            break;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x5ccb1f
// Returns the tree's player (by index when no player pointer is set)
EEPlayer* EETechTree::GetPlayer()
{
    if (this->mPlayer != NULL)
        return this->mPlayer;
    return gWorld.mPlayers[this->mPlayerIndex];
}

// FUNCTION: EXE 0x5ccb34
// Advances to the next epoch unless the end epoch is reached
void EETechTree::AdvanceEpoch()
{
    long theEpoch = this->mCurrentEpoch + 1;
    if (theEpoch <= this->mEndEpoch) {
        this->SetEpoch(theEpoch);
    }
}

// FUNCTION: EXE 0x5ccb4a
// Reapplies a loaded tree's state: editor-obsoleted techs, the epoch range, research, each epoch's counters,
// then refreshes the interface
void EETechTree::ApplySavedState(bool inApplyObsoleted, bool inApplyResearch)
{
    if (inApplyObsoleted == true)
        this->ApplySavedScenEditorObsoleted();
    this->SetEpochRange(this->mStartEpoch, this->mEndEpoch);
    if (inApplyResearch)
        this->ApplySavedResearch();
    for (std::vector<EETileCoordinate>::iterator theEntry = this->mSavedSOLs.begin(); theEntry != this->mSavedSOLs.end(); theEntry++) {
        if (theEntry->mX >= 0 && theEntry->mX < gEpochCount)
            this->mEpochs[theEntry->mX].mCurrentSOL = theEntry->mY;
    }
    for (long i = 0; i < gEpochCount; i++) {
        this->mEpochs[i].UpdateAvailability();
        this->mEpochs[i].mIsCountingSOL = true;
    }
    this->UpdateInterface(true);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Tech Tree/EETechTree.cpp
// FUNCTION: EE 0x5bc1f2
// Reads the saved research, obsolete and editor-obsoleted tech ids, the current/start/end epochs and each epoch's
// state; marks every epoch up to the current one researched
// DEVIATION (AoC as a mod): opened for override: a mod's save layout says how many epochs an older save holds (Art of Conquest:
// fourteen before 0.234)
EE_OVERRIDABLE(simulation)
long EETechTree::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    long theNumEpochs = 0;
    long theNumTechIDs = 0;
    long theTechID;
    long theEpoch;
    bool theIsResearched;
    bool theIsObsolete;
    bool theScenEditorObsoleted;
    this->mObsoleteIDs.clear();
    this->mResearchedIDs.clear();
    this->mScenEditorObsoletedIDs.clear();
    this->mSavedSOLs.clear();
    long theResult = inFile.Read(theNumEpochs);
    if (theResult == kErrorOK) {
        theResult = inFile.Read(this->mEpochsBeforeWonders);
        if (theResult == kErrorOK) {
            this->mIsLoaded = true;
            // DEVIATION: the saved game's epochs (the original: it had to have no more than the game)
            this->ReadSavedEpochs(inFile, theNumEpochs, inMinorVersion);
            theResult = inFile.Read(theNumTechIDs);
            if (theResult == kErrorOK) {
                for (long i = 0; i < theNumTechIDs; i++) {
                    if (inFile.Read(theTechID) != kErrorOK || inFile.Read(theIsResearched) != kErrorOK
                        || inFile.Read(theIsObsolete) != kErrorOK)
                        continue;
                    if (theTechID >= 0 && theTechID < EETechTree::GetSavedEpochCount())   // DEVIATION: an epoch is saved by its stable id
                        theTechID = EETechTree::GetSavedEpochNumber(theTechID);
                    if (theIsResearched)
                        this->AddResearchedID(theTechID);
                    if (theIsObsolete)
                        this->AddObsoleteID(theTechID);
                    if (inFile.Read(theScenEditorObsoleted) == kErrorOK && theScenEditorObsoleted == true)
                        this->AddScenEditorObsoletedID(theTechID);
                }
                theResult = inFile.Read(this->mCurrentEpoch);
                if (theResult == kErrorOK) {
                    theResult = inFile.Read(this->mStartEpoch);
                    if (theResult == kErrorOK)
                        theResult = inFile.Read(this->mEndEpoch);
                }
                // DEVIATION: the three epochs and the epochs' own states are saved by stable id
                this->mCurrentEpoch = EETechTree::GetSavedEpochNumber(this->mCurrentEpoch);
                this->mStartEpoch = EETechTree::GetSavedEpochNumber(this->mStartEpoch);
                this->mEndEpoch = EETechTree::GetSavedEpochNumber(this->mEndEpoch);
                for (theEpoch = 0; theEpoch < theNumEpochs; theEpoch++)
                    this->mEpochs[EETechTree::GetSavedEpochNumber(theEpoch)].Load(inMajorVersion, inMinorVersion, inFile);
                for (theEpoch = this->mCurrentEpoch; theEpoch >= 0; theEpoch--)
                    this->mResearchedIDs.insert(this->mResearchedIDs.begin(), theEpoch);
            }
        }
    }
    return theResult;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x5ccdac
// Reports a researched tech or epoch to the player (epoch hook, statistics series 0x13) and to the researching
// unit
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5bc3b1)
void EETechTree::OnResearched(long inID, EEComplexUnit* inUnit)
{
    EEPlayer* thePlayer = this->GetPlayer();
    if (thePlayer == NULL)
        return;
    thePlayer->EpochReached(inID);
    thePlayer->mSavedGroups.Reset(0x13, 1);
    if (inUnit != NULL)
        inUnit->ResearchCompleted(inID);
    // DEVIATION (AoC as a mod): the hook research_completed (ee/EEModEvents.h)
    if (gModHandlers[kModEventResearchCompleted] != NULL)
        EEModAnnounceResearchCompleted(thePlayer, inID);
}

// FUNCTION: EXE 0x5ccdea
// Makes a tech or epoch obsolete in its epoch
void EETechTree::MakeObsolete(long inID)
{
    long theEpoch = this->GetEpochOf(inID);   // DEVIATION: the epoch it is listed under
    if (theEpoch >= kTechEpochPrehistoric && theEpoch < gEpochCount) {
        this->mEpochs[theEpoch].MakeObsolete(inID);
    }
}

// FUNCTION: EXE 0x5cce23
// Makes the outdated nodes of every epoch up to the current one obsolete
void EETechTree::ObsoleteOutdatedNodes()
{
    for (long i = 0; i <= this->mCurrentEpoch; i++) {
        this->mEpochs[i].ObsoleteOutdatedNodes();
    }
}

// DEVIATION (new, the epochs are a chain): the order of the epochs is the chain their records make, each naming the
// next (the record's next-epoch field, which the original loads and never asks: it counted on from an epoch's
// number). The chain starts at the table's first epoch; an epoch's number in the game is its place in the chain, so
// that the game's counting on and its comparisons hold whatever the chain is; an epoch the chain does not reach
// comes after the reached ones, where no game gets. An epoch's stable id is its place in the table. The game's
// own tables chain their epochs in the table's order: nothing moves.
void EETechTree::OrderEpochs(FSFile& inFile)
{
    long theCount = (long)this->mEpochs.size();
    std::vector<long> theOrder;
    std::vector<bool> theIsReached(theCount, false);
    long theEpoch = EEModGetFirstEpoch();   // (a mod may put an epoch before the table's first)
    if (theEpoch < 0 || theEpoch >= theCount)
        theEpoch = 0;
    while (theEpoch >= 0 && theEpoch < theCount && !theIsReached[theEpoch]) {
        theOrder.push_back(theEpoch);
        theIsReached[theEpoch] = true;
        theEpoch = this->mEpochs[theEpoch].mNextEpoch;
    }
    this->mReachableEpochs = (long)theOrder.size();
    long theOldChoices = gEpochChoiceCount;
    gEpochChoiceCount = this->mReachableEpochs;
    if (gEpochChoiceCount != theOldChoices)
        EEEpochChoicesChanged(theOldChoices);
    for (long i = 0; i < theCount; i++) {
        if (!theIsReached[i])
            theOrder.push_back(i);
    }
    this->mEpochStableIDs = theOrder;
    bool theIsInOrder = true;
    for (long i = 0; i < theCount; i++) {
        if (theOrder[i] != i)
            theIsInOrder = false;
    }
    if (theIsInOrder)
        return;
    // the table is read again, each epoch into its place of the chain (an epoch owns its techs: it is not moved)
    std::vector<long> theNumbers(theCount, 0);
    for (long i = 0; i < theCount; i++)
        theNumbers[theOrder[i]] = i;
    this->UnloadAll();
    this->mEpochs.clear();
    this->mEpochs.resize(theCount);
    inFile.Close();
    inFile.Open(kFileAccessRead);
    for (long i = 0; i < theCount; i++)
        this->mEpochs[theNumbers[i]].Load(inFile, this);
    std::string theText;
    for (long i = 0; i < theCount; i++) {
        EETechTreeEpoch& theOrdered = this->mEpochs[i];
        theOrdered.mData->mID = i;
        theOrdered.mEpoch = i;
        theOrdered.mNextEpoch = i + 1;
        char theNumber[16];
        sprintf(theNumber, i == this->mReachableEpochs ? " | %ld" : " %ld", theOrder[i]);
        theText += theNumber;
    }
    gModManager.Log("the epochs' chain (stable ids in the game's order; after | the ones it does not reach):%s", theText.c_str());
}

// DEVIATION (new, the epochs are a chain): an epoch's stable id for its number in the game -> the number itself
// when it is no epoch's
long EETechTree::GetEpochStableID(long inEpoch) const
{
    if (inEpoch >= 0 && inEpoch < (long)this->mEpochStableIDs.size())
        return this->mEpochStableIDs[inEpoch];
    return inEpoch;
}

// DEVIATION (new, the epochs are a chain): an epoch's number in the game for its stable id -> the id itself when it
// is no epoch's
long EETechTree::GetEpochNumber(long inStableID) const
{
    for (unsigned long i = 0; i < this->mEpochStableIDs.size(); i++) {
        if (this->mEpochStableIDs[i] == inStableID)
            return (long)i;
    }
    return inStableID;
}

std::string EEEpochNameFromLabel(const char* inLabel)
{
    std::string theLabel(inLabel != NULL ? inLabel : "");
    if (theLabel.size() > 6 && PlatStrNICmp(theLabel.c_str(), "Epoch ", 6) == 0)
        theLabel.erase(0, 6);
    std::string theName;
    for (size_t i = 0; i < theLabel.size(); i++) {
        char theChar = theLabel[i];
        if (theChar >= 'A' && theChar <= 'Z')
            theChar = (char)(theChar - 'A' + 'a');
        bool theIsPlain = (theChar >= 'a' && theChar <= 'z') || (theChar >= '0' && theChar <= '9');
        if (theIsPlain)
            theName += theChar;
        else if (!theName.empty() && theName[theName.size() - 1] != '_')
            theName += '_';
    }
    while (!theName.empty() && theName[theName.size() - 1] == '_')
        theName.erase(theName.size() - 1);
    return theName;
}

// DEVIATION (the epochs are a chain): a saved game's epochs. The original's epochs are saved by their numbers, as
// the original saves them. The epochs a mod added (the ones past the original's number) are named too: their
// internal names follow the count, so a game finds each by its name whatever number it has this time. A saved
// game without an added epoch has nothing more than the original's.
std::vector<long> EETechTree::sSavedEpochs;

long EETechTree::GetSavedEpochCount()
{
    return sSavedEpochs.empty() ? gEpochCount : (long)sSavedEpochs.size();
}

long EETechTree::GetSavedEpochNumber(long inSavedID)
{
    if (sSavedEpochs.empty() || inSavedID < 0 || inSavedID >= (long)sSavedEpochs.size())
        return EEEpochNumber(inSavedID);
    for (long i = inSavedID; i >= 0; i--) {
        if (sSavedEpochs[i] >= 0)
            return sSavedEpochs[i];
    }
    return 0;
}

// DEVIATION (AoC as a mod): the epochs past the file layout's original game's count are the ones a mod added (Empire
// Earth's 14; Art of Conquest's 15 under its layout, whose own saves name none): its saves read and write as its game's
long EETechTree::WriteSavedEpochs(FSFile& outFile)
{
    long theResult = 0;
    for (long i = EEModSavedEpochCount(gSaveGameMinorVersion); i < gEpochCount && theResult == 0; i++) {
        const std::string& theName = this->mEpochs[EEEpochNumber(i)].mName;
        unsigned long theLength = (unsigned long)theName.size();
        unsigned long theWritten = 0;
        theResult = outFile.Write(theLength);
        if (theResult == 0 && theLength != 0)
            theResult = outFile.Write(theName.c_str(), theLength, theWritten);
    }
    return theResult;
}

long EETechTree::ReadSavedEpochs(FSFile& inFile, long inSavedCount, unsigned long inMinorVersion)
{
    long theResult = 0;
    long theOriginal = EEModSavedEpochCount(inMinorVersion);
    sSavedEpochs.clear();
    for (long i = 0; i < inSavedCount && i < theOriginal; i++)
        sSavedEpochs.push_back(i < gEpochCount ? EEEpochNumber(i) : -1);
    for (long i = theOriginal; i < inSavedCount && theResult == 0; i++) {
        unsigned long theLength = 0;
        unsigned long theRead = 0;
        theResult = inFile.Read(theLength);
        std::string theName;
        if (theResult == 0 && theLength != 0 && theLength < 256) {
            char theText[256];
            theResult = inFile.Read(theText, theLength, theRead);
            theName.assign(theText, theLength);
        }
        long theNumber = -1;
        for (long k = 0; k < gEpochCount; k++) {
            if (!theName.empty() && this->mEpochs[k].mName == theName)
                theNumber = k;
        }
        sSavedEpochs.push_back(theNumber);
    }
    return theResult;
}

// DEVIATION (the epochs are a chain): the number of epochs a game can be in (ee/EETechTreeTechID.h)
long gEpochChoiceCount = EE_AOC_VALUE(14, 15);

// DEVIATION (AoC as a mod): the random value is the file layout's original epoch count (Empire Earth's 14 with no
// mod's layout standing; Art of Conquest's 15 with its layout), so that its saves read and write as its game's
long EEEpochToSaved(long inNumber, long inRandom)
{
    if (inNumber < 0 || inNumber >= gEpochChoiceCount)
        return inRandom;
    long theID = EEEpochStableID(inNumber);
    return theID < inRandom ? theID : theID + 1;
}

long EEEpochFromSaved(long inValue, long inRandom)
{
    if (inValue == inRandom || inValue < 0)
        return gEpochChoiceCount;
    return EEEpochNumber(inValue < inRandom ? inValue : inValue - 1);
}

// DEVIATION (the epochs are a chain): an epoch's name on screen. The original: the string of id 30145 + the
// epoch, the string after the last epoch's being "random epoch".
void EETechTree::GetEpochName(long inEpoch, UWideString& outName)
{
    if (inEpoch < 0 || inEpoch >= gEpochCount || inEpoch == gEpochChoiceCount) {
        gResource->GetString(IDS_RANDOM_EPOCH, outName);   // (the game's string table's "random epoch", by its id)
        return;
    }
    long theID = EEEpochStableID(inEpoch);
    std::string theName;
    if (EEModGetEpochName(theID, theName))
        outName = theName.c_str();
    else
        gResource->GetString(IDS_EPOCH_NAME_FIRST + theID, outName);
}

// DEVIATION (new, the epochs are a chain): the id of an epoch's name, for what names it by an id. The original's
// tables gave the id 30145 + the epoch's place (the post-game summary's epoch columns)
long EETechTree::GetEpochNameID(long inEpoch)
{
    if (inEpoch < 0 || inEpoch >= gEpochCount)
        return 0;
    long theID = EEEpochStableID(inEpoch);
    long theNameID = EEModGetEpochNameID(theID);
    if (theNameID >= 0)
        return theNameID;
    return theID < kOriginalEpochCount ? IDS_EPOCH_NAME_FIRST + theID : 0;
}

// DEVIATION (new, the epochs are a chain): the three questions of ee/EETechTreeTechID.h, asked of the database's tree
long EEEpochNumber(long inStableID)
{
    return gTechTree.GetEpochNumber(inStableID);
}

long EEEpochStableID(long inNumber)
{
    return gTechTree.GetEpochStableID(inNumber);
}

// DEVIATION (AoC as a mod): an epoch is the game's own below EEModOwnEpochCount (Art of Conquest's Space, under its
// mod, is its game's own, not one a mod made from Nano): the code's choices by epoch are its original's
long EEEpochAsOriginal(long inNumber)
{
    long theID = gTechTree.GetEpochStableID(inNumber);
    for (long i = 0; i < 16 && theID >= EEModOwnEpochCount(); i++) {
        long theSource = EEModGetEpochSource(theID);
        if (theSource < 0)
            break;
        theID = theSource;
    }
    return theID;
}

long EEEpochFrom(long inStableID)
{
    long theNumber = gTechTree.GetEpochNumber(inStableID);
    if (theNumber < gTechTree.GetReachableEpochCount())
        return theNumber;
    long theBest = gTechTree.GetReachableEpochCount();
    for (long i = 0; i < gTechTree.GetReachableEpochCount(); i++) {
        if (gTechTree.GetEpochStableID(i) > inStableID && i < theBest)
            theBest = i;
    }
    return theBest;
}

// DEVIATION (new, the epochs are a chain): what the tech tree's own table says of epochs by their stable ids, turned
// into the game's numbers once the chain is known: every tech's obsolete epoch and the prerequisites that name an
// epoch. Nothing to turn with the original's chain.
void EETechTree::NumberEpochReferences()
{
    bool theIsInOrder = true;
    for (unsigned long i = 0; i < this->mEpochStableIDs.size(); i++) {
        if (this->mEpochStableIDs[i] != (long)i)
            theIsInOrder = false;
    }
    if (theIsInOrder)
        return;
    std::vector<long> theIDs;
    this->GetNodeIDs(theIDs);
    for (long i = 0; i < gEpochCount; i++)
        theIDs.push_back(i);
    for (unsigned long i = 0; i < theIDs.size(); i++) {
        EETechTreeNode* theNode = this->Get(theIDs[i]);
        if (theNode == NULL)
            continue;
        if (theNode->mObsoleteEpoch >= 0 && theNode->mObsoleteEpoch < gEpochCount)
            theNode->mObsoleteEpoch = this->GetEpochNumber(theNode->mObsoleteEpoch);
        for (unsigned long k = 0; k < theNode->mData->mPrerequisites.size(); k++) {
            long thePrerequisite = theNode->mData->mPrerequisites[k];
            if (thePrerequisite >= 0 && thePrerequisite < gEpochCount)
                theNode->mData->mPrerequisites[k] = this->GetEpochNumber(thePrerequisite);
        }
    }
}

// DEVIATION (new): the epoch a tech belongs to is the epoch it is listed under. The original computed it from the
// id (id / 1000 - 1); every tech of the game's own tables is listed under that epoch, so only a mod's tech can
// differ, and those are the placed ones.
long EETechTree::GetEpochOf(long inID)
{
    if (inID >= kTechEpochPrehistoric && inID < gEpochCount)
        return inID;
    if (!this->mPlacedNodes.empty()) {
        std::map<long, EETechTreeNode*>::iterator thePlaced = this->mPlacedNodes.find(inID);
        if (thePlaced != this->mPlacedNodes.end())
            return thePlaced->second->mEpoch;
    }
    return inID / 1000 - 1;
}

// DEVIATION (new): every tech gets its epoch, and the tree the techs its Get would not find by their id
void EETechTree::IndexPlacedNodes()
{
    this->mPlacedNodes.clear();
    for (long i = 0; i < gEpochCount; i++)
        this->mEpochs[i].IndexPlacedNodes();
}

// DEVIATION (new): marks the techs that need a tech without an epoch, directly or through their prerequisites
// (RTSTechTreeNodeData::mNeedsTechWithoutEpoch), to the end of every chain
void EETechTree::FindTechsOutsideEpochs()
{
    std::vector<long> theIDs;
    this->GetNodeIDs(theIDs);
    bool theChanged = true;
    while (theChanged) {
        theChanged = false;
        for (unsigned long i = 0; i < theIDs.size(); i++) {
            EETechTreeNode* theNode = this->Get(theIDs[i]);
            if (theNode == NULL || theNode->mData->IsOutsideEpochs())
                continue;
            for (unsigned long k = 0; k < theNode->mData->mPrerequisites.size(); k++) {
                long thePrerequisite = theNode->mData->mPrerequisites[k];
                EETechTreeNode* theNeeded = this->Get(thePrerequisite);
                if (theNeeded != NULL && theNeeded->mData->mID == thePrerequisite && theNeeded->mData->IsOutsideEpochs()) {
                    theNode->mData->mNeedsTechWithoutEpoch = true;
                    theChanged = true;
                    break;
                }
            }
        }
    }
}

// DEVIATION (new, the start of a game): decides what the start's research will have researched once it is through,
// before it researches anything: the techs already researched, and the techs it takes (IsResearchedAtStart) whose
// prerequisites are all among them or cannot block (BlocksAtStart), to the end of every chain. The epochs' Unlock asks
// IsAvailableAtStart by it. The original asked nothing: every tech of an unlocked epoch was made available.
void EETechTree::DecideStartResearch(long inEpoch)
{
    this->mStartResearch.clear();
    std::vector<EETechTreeNode*> theCandidates;
    for (long i = 0; i <= inEpoch && i < gEpochCount; i++) {
        std::vector<long> theIDs;
        this->mEpochs[i].GetNodeIDs(theIDs);
        for (unsigned long k = 0; k < theIDs.size(); k++) {
            EETechTreeNode* theNode = this->Get(theIDs[k]);
            if (theNode == NULL)
                continue;
            if (theNode->mIsResearched)
                this->mStartResearch.insert(theIDs[k]);
            else if (theNode->IsResearchedAtStart(i == inEpoch))
                theCandidates.push_back(theNode);
        }
    }
    bool theChanged = true;
    while (theChanged) {
        theChanged = false;
        for (unsigned long i = 0; i < theCandidates.size(); i++) {
            EETechTreeNode* theNode = theCandidates[i];
            if (this->mStartResearch.count(theNode->mData->mID) != 0 || !this->IsAvailableAtStart(theNode))
                continue;
            this->mStartResearch.insert(theNode->mData->mID);
            theChanged = true;
        }
    }
}

// DEVIATION (new, the start of a game): whether a prerequisite keeps a tech from being available at the start: it is
// a tech, the scenario has not switched it off (a tech that cannot be researched is not asked for), and the start's
// research will not have researched it
bool EETechTree::BlocksAtStart(long inPrerequisite)
{
    if (inPrerequisite >= kTechEpochPrehistoric && inPrerequisite < gEpochCount)
        return false;
    EETechTreeNode* theNode = this->Get(inPrerequisite);
    // (the base game's epochs hold their techs by id with empty places between: an empty place is no tech)
    if (theNode == NULL || theNode->mData == NULL || theNode->mData->mID != inPrerequisite || theNode->GetScenEditorObsoleted())
        return false;
    return this->mStartResearch.count(inPrerequisite) == 0;
}

// DEVIATION (new, the start of a game): whether a tech of an unlocked epoch is available from the start: none of its
// prerequisites blocks
bool EETechTree::IsAvailableAtStart(EETechTreeNode* inNode)
{
    for (unsigned long i = 0; i < inNode->mData->mPrerequisites.size(); i++) {
        if (this->BlocksAtStart(inNode->mData->mPrerequisites[i]))
            return false;
    }
    return true;
}

// DEVIATION (new, the start of a game): a tech that is not available at the start has its prerequisites that cannot
// block ticked, so that only the ones that can are waited for
void EETechTree::WaiveStartPrerequisites(EETechTreeNode* inNode)
{
    for (unsigned long i = 0; i < inNode->mData->mPrerequisites.size(); i++) {
        long thePrerequisite = inNode->mData->mPrerequisites[i];
        if (!this->BlocksAtStart(thePrerequisite) && this->mStartResearch.count(thePrerequisite) == 0)
            inNode->SetPrerequisiteMet(kPrerequisiteFirst + i);
    }
}

// DEVIATION (new, the prerequisite list): a researched tech is told to the techs that a running mod's script gave
// it as a prerequisite. The original's own are told by the tech's researched event (its effects name them); a
// script's list has no such effects. With no such script there is none to tell.
void EETechTree::TellModDependents(long inID)
{
    std::vector<long> theDependents;
    EEModGetDependents(inID, theDependents);
    for (unsigned long i = 0; i < theDependents.size(); i++) {
        this->SetPrerequisite(theDependents[i], inID);
        EETestFixtureLogTold(*this, theDependents[i], inID);   // TEST ONLY: nothing unless EE_TEST_PREREQUISITES is set
    }
}

// FUNCTION: EXE 0x5cce4c
// Sets a prerequisite of a tech in its epoch
void EETechTree::SetPrerequisite(long inID, long inPrerequisite)
{
    long theEpoch = this->GetEpochOf(inID);   // DEVIATION: the epoch it is listed under
    if (theEpoch >= kTechEpochPrehistoric && theEpoch < gEpochCount) {
        this->mEpochs[theEpoch].SetPrerequisite(inID, inPrerequisite);
    }
}

// FUNCTION: EXE 0x5cce89
// Remembers a tech id to make obsolete when the saved state is applied
void EETechTree::AddObsoleteID(long inID)
{
    this->mObsoleteIDs.push_back(inID);
}

// FUNCTION: EXE 0x5cce9c
// Remembers a tech id to research when the saved state is applied
void EETechTree::AddResearchedID(long inID)
{
    this->mResearchedIDs.push_back(inID);
}

// FUNCTION: EXE 0x5cceaf
// Remembers a tech id the scenario editor obsoleted
void EETechTree::AddScenEditorObsoletedID(long inID)
{
    this->mScenEditorObsoletedIDs.push_back(inID);
}

// FUNCTION: EXE 0x5ccec2
// Researches a tech or epoch; a researched tech that counts toward the next epoch adds to its count, an epoch
// updates statistics series 0xc
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5bc4b6): the researching unit
// passed down to the epoch, whose Empire Earth text does not read it
void EETechTree::Research(long inID, EEComplexUnit* inUnit)
{
    long theEpoch = this->GetEpochOf(inID);   // DEVIATION: the epoch it is listed under
    long theNextEpoch = this->mCurrentEpoch + 1;
    if (!(theEpoch >= kTechEpochPrehistoric) || !(theEpoch < gEpochCount))
        return;
    long theResult = this->mEpochs[theEpoch].Research(inID, inUnit);
    if (theResult != 2 && theResult != 0)
        return;
    if (inID >= kTechEpochPrehistoric && inID < gEpochCount) {
        this->mPlayer->mSavedGroups.Reset(0xc, 1);
    } else {
        EETechTreeNode* theNode = this->Get(inID);
        if (theNode != NULL && theNode->mData->mCountsTowardEpoch && theNextEpoch >= 0 && theNextEpoch < gEpochCount)
            this->mEpochs[theNextEpoch].AddSOL();
    }
}

// FUNCTION: EXE 0x5ccf5d
// Researches every epoch up to the given one (events disabled) and its kind-7 nodes; shows the epoch name to
// the local player
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5bc54d): the epoch's ResearchAll
// and ResearchKind take its argument lists in both games, and its text asks what Empire Earth's asked
void EETechTree::ResearchToEpoch(long inEpoch)
{
    gEventsEnabled = false;
    this->DecideStartResearch(inEpoch);   // DEVIATION: what Unlock makes available
    if (inEpoch >= kTechEpochPrehistoric && inEpoch < gEpochCount) {
        if (inEpoch != kTechEpochPrehistoric) {
            if (inEpoch > kTechEpochPrehistoric) {
                for (long i = 0; i < inEpoch; i++) {
                    this->mEpochs[i].Unlock();
                    this->mEpochs[i].ResearchAll(false);   // DEVIATION (AoC as a mod): the nodes researched with the epoch
                    if (i + 1 == inEpoch && i + 1 < gEpochCount) {
                        this->mEpochs[i + 1].Unlock();
                        this->mEpochs[i + 1].ResearchSelf();
                    }
                }
            }
        } else {
            this->mEpochs[0].Unlock();
            this->mEpochs[0].ResearchSelf();
        }
        this->mEpochs[inEpoch].ResearchKind(7, true);   // DEVIATION (AoC as a mod): the nodes researched with the epoch
        if (gWorld.mPlayers[this->mPlayerIndex] == gWorld.GetCurrentPlayer()) {
            this->mEpochNameID = EEEpochStableID(this->mEpochs[inEpoch].mData->mID) + 30145;
            gUserInterface->PostShowEpochName();
            if (gUIManager->mMainGameForm != NULL)
                gUIManager->mMainGameForm->mRefreshGroup = true;
        }
    }
    this->mStartResearch.clear();
    EETestFixtureLogStartState(*this, inEpoch);   // TEST ONLY: nothing unless EE_TEST_START_DUMP is set (EETestFixture.cpp)
    gEventsEnabled = true;
}

// FUNCTION: EXE 0x5cd046
// Writes the tree to the saved game: the ids of researched, obsolete or editor-obsoleted techs with their flags,
// the epochs, then each epoch's state; returns the last epoch's write result
long EETechTree::Save(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& outFile)
{
    std::vector<long> theIDs;

    bool theCurrentNodeIsResearched = false;
    bool theCurrentNodeIsObsolete = false;
    bool theScenEditorObsoleted = false;
    long theCurrentTechID = 0;
    long theNumEpochs = gEpochCount;
    std::vector<long>::iterator theIterator;
    long theResult = outFile.Write(theNumEpochs);
    if (theResult == 0) {
        theResult = outFile.Write(this->mEpochsBeforeWonders);
        if (theResult == 0)
            theResult = this->WriteSavedEpochs(outFile);   // DEVIATION: the names of the epochs a mod added
        if (theResult == 0) {
            this->GetNodeIDs(theIDs);
            for (long i = 0; i < gEpochCount; i++) {
                theCurrentTechID = this->mEpochs[i].mData->mID;
                theIDs.push_back(theCurrentTechID);
            }
            theIterator = theIDs.begin();
            while (theIterator != theIDs.end()) {
                ESVERIFY_AT(this->GetTechIDState(*theIterator, theCurrentNodeIsResearched, theCurrentNodeIsObsolete,theScenEditorObsoleted), 1319);
                if ((!theCurrentNodeIsResearched
                        || this->GetEpochOf(*theIterator)
                            < this->mStartEpoch)
                    && !theCurrentNodeIsObsolete && !theScenEditorObsoleted)
                    theIterator = theIDs.erase(theIterator);
                else
                    theIterator++;
            }

            theResult = outFile.Write((long)theIDs.size());
            if (theResult == 0) {
                for (theIterator = theIDs.begin(); theIterator != theIDs.end(); theIterator++) {
                    if (theResult != 0)
                        break;
                    theCurrentTechID = *theIterator;
                    ESVERIFY_AT(this->GetTechIDState(theCurrentTechID, theCurrentNodeIsResearched, theCurrentNodeIsObsolete, theScenEditorObsoleted), 1342);
                    // DEVIATION: an epoch by its stable id
                    theResult = outFile.Write(theCurrentTechID < gEpochCount ? EEEpochStableID(theCurrentTechID) : theCurrentTechID);
                    if (theResult != 0)
                        continue;
                    theResult = outFile.Write(theCurrentNodeIsResearched);
                    if (theResult != 0)
                        continue;
                    theResult = outFile.Write(theCurrentNodeIsObsolete);
                    if (theResult == 0)
                        theResult = outFile.Write(theScenEditorObsoleted);
                }
                if (theResult == 0) {
                    // DEVIATION: the three epochs by their stable ids
                    theResult = outFile.Write(EEEpochStableID(this->mCurrentEpoch));
                    if (theResult == 0) {
                        theResult = outFile.Write(EEEpochStableID(this->mStartEpoch));
                        if (theResult == 0)
                            theResult = outFile.Write(EEEpochStableID(this->mEndEpoch));
                    }
                }
            }
        }
    }

    for (theCurrentTechID = 0; theCurrentTechID < gEpochCount; theCurrentTechID++) {
        // DEVIATION: in the order of the stable ids
        theResult = this->mEpochs[EEEpochNumber(theCurrentTechID)].Save(inMajorVersion, inMinorVersion, outFile);
        ESVERIFY_AT(theResult == keseOK, 1381);
    }
    return theResult;
}

// FUNCTION: EXE 0x5cd2a7
// Moves the tree forward to an epoch (never back), recording it in statistics series 0xc and researching up to it
void EETechTree::SetEpoch(long inEpoch)
{
    if (!(inEpoch >= kTechEpochPrehistoric) || !(inEpoch < gEpochCount) || !(inEpoch >= this->mCurrentEpoch))
        return;
    this->mCurrentEpoch = inEpoch;
    if (inEpoch != kTechEpochPrehistoric)
        this->mPlayer->mSavedGroups.Set(0xc, inEpoch);
    this->ResearchToEpoch(inEpoch);
}

// FUNCTION: EXE 0x5cd2ed
// Sets the start and end epochs and researches up to the start
void EETechTree::SetEpochRange(long inStart, long inEnd)
{
    this->mStartEpoch = inStart;
    this->mEndEpoch = inEnd;
    this->ResearchToEpoch(inStart);
}

// FUNCTION: EXE 0x5cd30a
// Sets the epoch range and the current epoch to its start, without researching
void EETechTree::ResetEpochRange(long inStart, long inEnd)
{
    this->mStartEpoch = inStart;
    this->mEndEpoch = inEnd;
    this->mCurrentEpoch = inStart;
    this->mPlayer->mSavedGroups.Set(0xc, inStart);
}

// FUNCTION: EXE 0x5cd33b
// Makes a node available or unavailable unless it has a research delay
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x5bc927): the research delay; only
// Art of Conquest's code sets one
void EETechTree::SetNodeAvailable(long inID, bool inValue)
{
    EETechTreeNode* theNode = this->Get(inID);
    if (theNode != NULL && theNode->mResearchDelay == 0) {
        theNode->mIsAvailable = inValue;
    }
}

// FUNCTION: EXE 0x5cd358
// Sets the tree's player and player index
void EETechTree::SetPlayer(EEPlayer* inPlayer)
{
    this->mPlayer = inPlayer;
    if (inPlayer != NULL)
        this->SetPlayerIndex(inPlayer->mPlayerID);
}

// FUNCTION: EXE 0x5cd374
// For the local player's tree, shows the new epoch's name and refreshes the main game form's group panel
void EETechTree::UpdateInterface(bool inEpochChanged)
{
    EEPlayer* theCurrentPlayer = gWorld.GetCurrentPlayer();
    if (theCurrentPlayer == NULL || this->mPlayerIndex != theCurrentPlayer->mPlayerID)
        return;
    if (inEpochChanged) {
        this->mEpochNameID = EEEpochStableID(this->mCurrentEpoch) + 30145;
        gUserInterface->PostShowEpochName();
    }
    if (gUIManager->mMainGameForm != NULL)
        gUIManager->mMainGameForm->mRefreshGroup = true;
}

// FUNCTION: EXE 0x5cd3cb
// Copies another tree's epochs, epoch range and player; the copy is not marked loaded
EETechTree& EETechTree::operator=(const EETechTree& inOther)
{
    this->mCurrentEpoch = inOther.mCurrentEpoch;
    this->mStartEpoch = inOther.mStartEpoch;
    this->mEndEpoch = inOther.mEndEpoch;
    this->mPlayerIndex = inOther.mPlayerIndex;
    this->mPlayer = inOther.mPlayer;
    this->mEpochs.resize(inOther.mEpochs.size());   // DEVIATION: as many as the other tree has
    this->mEpochStableIDs = inOther.mEpochStableIDs;
    this->mReachableEpochs = inOther.mReachableEpochs;
    for (long i = 0; i < gEpochCount; i++) {
        this->mEpochs[i].mTree = this;
        this->mEpochs[i] = inOther.mEpochs[i];
    }
    this->IndexPlacedNodes();   // DEVIATION (new): this tree's own nodes
    this->mIsLoaded = false;
    return *this;
}

// FUNCTION: EXE 0x5cd439
// Looks up or inserts a unit type's entry in the media table (std::map::operator[])
// (std::map<long, EETechTreeUnitClassInfo>::operator[], Dinkum <map>)

// FUNCTION: EXE 0x5cd48d
// Creates an empty media table entry (no upgrade tech)
// (EETechTreeUnitClassInfo's inline ctor, above)

// FUNCTION: EXE 0x5cd503
// Copies a media table entry
// (EETechTreeUnitClassInfo's inline copy ctor, above)

// FUNCTION: EXE 0x5cd5cf
// Destroys a media table entry
// (EETechTreeUnitClassInfo's inline dtor, above)

// FUNCTION: EXE 0x5cd649
// Destroys the media table's tree
// (sUnitClassInfo's _Tree::~_Tree, Dinkum <xtree>)

// FUNCTION: EXE 0x5cd674
// Finds a unit type in the media table
// (sUnitClassInfo's _Tree::find, Dinkum <xtree>)

// FUNCTION: EXE 0x5cd6ae
// Inserts an entry into the media table
// (sUnitClassInfo's _Tree::insert, Dinkum <xtree>)

// FUNCTION: EXE 0x5cd76a
// Erases a range of media table entries
// (sUnitClassInfo's _Tree::erase(first, last), Dinkum <xtree>)

// FUNCTION: EXE 0x5cd7db
// Erases one media table entry
// (sUnitClassInfo's _Tree::erase(iterator), Dinkum <xtree>)

// FUNCTION: EXE 0x5cdb33
// Erases a subtree of the media table
// (sUnitClassInfo's _Tree::_Erase, Dinkum <xtree>)

// FUNCTION: EXE 0x5cdb73
// Initializes the media table's shared nil node
// (sUnitClassInfo's _Tree::_Init, Dinkum <xtree>)

// FUNCTION: EXE 0x5cdbb7
// Inserts a node into the media table's red-black tree
// (sUnitClassInfo's _Tree::_Insert, Dinkum <xtree>)

// FUNCTION: EXE 0x5cdd79
// Finds the first media table node not before a key
// (sUnitClassInfo's _Tree::_Lbound, Dinkum <xtree>)

// FUNCTION: EXE 0x5cdda8
// Rotates a media table node left
// (sUnitClassInfo's _Tree::_Lrotate, Dinkum <xtree>)

// FUNCTION: EXE 0x5cdded
// Rotates a media table node right
// (sUnitClassInfo's _Tree::_Rrotate, Dinkum <xtree>)

// FUNCTION: EXE 0x5cde34
// Steps a media table iterator back
// (sUnitClassInfo's _Tree::iterator::_Dec, Dinkum <xtree>)

// FUNCTION: EXE 0x5cde84
// Steps a media table iterator forward
// (sUnitClassInfo's _Tree::iterator::_Inc, Dinkum <xtree>)

// FUNCTION: EXE 0x5cdec8
// Constructs a media table value in place
// (std::_Construct of sUnitClassInfo's value_type, Dinkum <xmemory>)

// FUNCTION: EXE 0x5cdee5
// Sets the tree's player index
// (RTSTechTree::SetPlayerIndex, inline in ee/EEPlayer.h)

// SYNTHETIC: EXE 0x5cdeef
// (RTSTechTree's scalar deleting destructor: its inline empty dtor)

// FUNCTION: EXE 0x5cdf0c
// Returns an event's effect id at an index
// (EEEvent::GetEffect, inline in ee/EEEvent.h: the copy BuildUnitClassInfo calls)

// SYNTHETIC: EXE 0x5cba2f
// SYNTHETIC: EXE 0x5cba39
// SYNTHETIC: EXE 0x5cba4a
// SYNTHETIC: EXE 0x5cba56
// SYNTHETIC: EXE 0x5cba72
// SYNTHETIC: EXE 0x5cba7c
// SYNTHETIC: EXE 0x5cba8d
// SYNTHETIC: EXE 0x5cba99
// SYNTHETIC: EXE 0x5cbab5
// SYNTHETIC: EXE 0x5cbabf
// SYNTHETIC: EXE 0x5cbad0
// SYNTHETIC: EXE 0x5cbadc
// SYNTHETIC: EXE 0x5cbaf8
// SYNTHETIC: EXE 0x5cbb02
// SYNTHETIC: EXE 0x5cbb13
// SYNTHETIC: EXE 0x5cbb1f
// SYNTHETIC: EXE 0x5cbb3b
// SYNTHETIC: EXE 0x5cbb45
// SYNTHETIC: EXE 0x5cbb56
// SYNTHETIC: EXE 0x5cbb62
// SYNTHETIC: EXE 0x5cbb7e
// SYNTHETIC: EXE 0x5cbb88
// SYNTHETIC: EXE 0x5cbb99
// SYNTHETIC: EXE 0x5cbba5
// SYNTHETIC: EXE 0x5cbbc1
// SYNTHETIC: EXE 0x5cbbcb
// SYNTHETIC: EXE 0x5cbbdc
// SYNTHETIC: EXE 0x5cbbe8
// SYNTHETIC: EXE 0x5cbc04
// SYNTHETIC: EXE 0x5cbc0e
// SYNTHETIC: EXE 0x5cbc1f
// SYNTHETIC: EXE 0x5cbc2b
// SYNTHETIC: EXE 0x5cbc47
// SYNTHETIC: EXE 0x5cbc51
// SYNTHETIC: EXE 0x5cbc71
// SYNTHETIC: EXE 0x5cbc7d
