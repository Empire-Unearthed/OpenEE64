// Art of Conquest's functions of Empire Earth/Tech Tree/EETechTreeNode.cpp (tools/game_switch.py): a
// node has a research delay, two more record flags and a repeatable kind, its events get the researching unit, units
// with a rally point cost less under just-in-time manufacturing.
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

// FUNCTION: EXE 0x5cedce
// Creates an empty tech node, allowed and obsolete only after the space epoch
EETechTreeNode::EETechTreeNode()
    : mTree(NULL), mButton(NULL), mEpoch(0), mObsoleteEpoch(EEEpochFrom(kTechEpochSpace)), mResearchDelay(0), mIsAllowed(true), mScenEditorObsoleted(false), mIsUnitMediaLoaded(false)
{
}

// FUNCTION: EXE 0x5cf995
// Satisfies one prerequisite (an epoch or one of the techs of the list); with all met the node becomes available
// (event 0x7d1, statistics series 0x16)
void EETechTreeNode::SetPrerequisite(long inID)
{
    if (this->mIsAvailable || this->mIsObsolete)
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

// DEVIATION (new, the start of a game): ResearchNode's test, and the start's: the techs researched with their epoch,
// of an epoch before the start epoch, or the start epoch's of kind 7 (EETechTree::ResearchToEpoch)
bool EETechTreeNode::IsResearchedAtStart(bool inIsStartEpoch) const
{
    if (this->mData->mKind == 5 || this->mData->mID <= gEpochCount || this->mScenEditorObsoleted || this->mResearchDelay != 0)
        return false;
    if (this->mData->IsOutsideEpochs())
        return false;
    return !inIsStartEpoch || this->mData->mKind == 7;
}

// DEVIATION (AoC as a mod): not in the original. The base game's slot, so that both games' tech nodes have one
// table; nothing of Art of Conquest calls it, and it researches the node for no unit (the callers' NULL)
long EETechTreeNode::ResearchNode()
{
    return this->ResearchNode(NULL);
}

// FUNCTION: EXE 0x5cfa53
// Researches the node if available: fires its event; returns 2 when already researched (repeatable kind 3 excepted),
// 9 when not possible; counts down a research delay
long EETechTreeNode::ResearchNode(EEComplexUnit* inUnit)
{
    long theResult;
    // DEVIATION: any tech's id (the original: 1000 .. 15999, which the game's own techs all are)
    if (this->mData->mKind != 5 && this->mData->mID > gEpochCount && !this->mScenEditorObsoleted && this->mResearchDelay == 0) {
        if (this->mIsResearched && this->mData->mKind != 3) {
            theResult = 2;
        } else if (this->mIsAvailable) {
            this->mIsResearched = true;
            EEEvent::Trigger(this->mData->mResearchedEvent, this->mTree->mPlayerIndex, this->mData->mID, this->mTree->mPlayer, inUnit);
            this->mTree->TellModDependents(this->mData->mID);   // DEVIATION: the techs a mod's script made need this one
            theResult = 0;
            this->mTree->UpdateInterface(false);
            this->mTree->OnResearched(this->mData->mID, NULL);
        } else {
            theResult = 9;
        }
    } else {
        theResult = 9;
    }
    if (this->mResearchDelay > 0)
        this->mResearchDelay--;
    return theResult;
}

// FUNCTION: EXE 0x5cfde2
// Copies another node's state and shares its data; the class cost tables are cleared and copied from the
// shared (just emptied) data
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
        this->mResearchDelay = inOther.mResearchDelay;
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
