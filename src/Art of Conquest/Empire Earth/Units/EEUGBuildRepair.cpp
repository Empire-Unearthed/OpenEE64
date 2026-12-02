// Art of Conquest's functions of Empire Earth/Units/EEUGBuildRepair.cpp (tools/game_switch.py): the robotic farm, the
// space wall's energy wall, the smart citizen's start without a building
#include <windows.h>
#include <stdint.h>
#include <stdio.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/U2DPoint.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGGather.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGBuildRepair.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEMap.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEUnitUtilities.h"
#include "lle/SESoundManager.h"
#include "lle/GERhombus.h"
#include "lle/UIControl.h"
#include "lle/UIForm.h"
#include "lle/GESurface.h"
#include "lle/GEViewport.h"
#include "lle/GEScreen.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GERasterizer.h"
#include "lle/UIManager.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPWallManager.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EmpireEarth.h"
#include "ee/EEDataPreLoading.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUCBasicCitizen.h"
#include "ee/EEPhysics.h"
#include "ee/EEAIRandom.h"
#include "lle/UResourceFile.h"
#include <algorithm>
#include "ee/EEStringIDs.h"

// FUNCTION: EXE 0x61e410
// At full hit points completes an unbuilt building (technology, built flag, space energy wall, AI gates, local sound,
// panel refresh); if this is the unit's goal, also fills other parts, starts mines, uncounts the builder; returns that
bool EEUGBuildRepair::FinishBuilding(EEComplexUnit* inUnit)
{
    EEComplexUnit* theUnit = dynamic_cast<EEComplexUnit*>(this->mTarget);
    EEPlayer* thePlayer = inUnit->mPlayer;
    bool theResult = false;
    EEComplexUnit* theTarget = theUnit;
    while (theTarget->mPreviousPart != NULL)
        theTarget = theTarget->mPreviousPart;
    if (theTarget != NULL && theTarget->mHitPoints >= theTarget->mStats->mMaxHitPoints) {
        if (!theTarget->mIsBuilt) {
            if (thePlayer != NULL && thePlayer->mTechnologies != NULL)
                thePlayer->mTechnologies->Research(theTarget->mUnitClass->GetTechnology(), NULL);
            thePlayer->CheckButtonsPreloaded(this->mTarget->mUnitClass->GetUnitType());
            theTarget->SetBuilt(1, 1, 1);
            if (theTarget->mUnitClass->GetUnitType() == kUnitTypeWallSpace
                && thePlayer->mTechnologies->Get(kTechWallSpace)->GetIsAvailable())
                EECreateSpaceWallEnergyWall(theTarget);
            if (thePlayer->mComputerPlayer != NULL)
                thePlayer->mComputerPlayer->mCivilizationManager->mWallManager->AddGates(theTarget);
            if (thePlayer == ::gWorld.GetCurrentPlayer()) {
                EESoundObject* theSound = theTarget->mStats->mCreationSound;
                if (theSound != NULL)
                    gSoundManager->Play(theSound->mSampleID, theSound->mVolume, 0.0f, 1.0f, false, NULL);
            }
            if (gUIManager->GetMainGameForm() != NULL)
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
        }
        inUnit->PlayEffect(100000);
        inUnit->SetProductionTime(0);
        if (inUnit->mGoalState == this) {
            for (EEComplexUnit* theUnit = theTarget->mNextPart; theUnit != NULL; theUnit = theUnit->mNextPart)
                theUnit->SetHitPoints(theUnit->mStats->mMaxHitPoints);
            if (theTarget->mUnitClass->mCategory == kUnitCategoryMiningBuilding) {
                theTarget->StartAction(kActionGatherResource);
                theTarget->mUnitClass->ActionChanged(theTarget);
            }
            if (this->mWorkerCountIncremented) {
                if (theTarget->mNumBuilders > 0)
                    --theTarget->mNumBuilders;
                this->mWorkerCountIncremented = false;
            }
            theResult = true;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x61f451
// Starts moving to the site, or looking for next work when there is no building
void EEUGBuildRepair::Start(EEComplexUnit* inUnit)
{
    if (this->mTarget == NULL)
        inUnit->StartAction(kActionTaskSmartCitizen);
    else
        inUnit->StartAction(kActionMoveToRepairSite);
    inUnit->mUnitClass->ActionChanged(inUnit);
}

// FUNCTION: EXE 0x61f5fc
// Returns whether no blocking or movable units stand on the building's footprint (the building, a runway under type
// 0x42 and a gate's own parts excepted); farms always pass
bool EEUGBuildRepair::IsFootprintClear()
{
    std::vector<U2DPoint<long> > theTiles;
    std::vector<EEUnit*> theUnits;
    std::vector<EEUnit*> theLinked;
    bool theResult = true;
    if (this->mTargetType != 0x2a && this->mTargetType != 0x33a) {
        if (this->mTarget->GetUnitClass()->GetCategory() == kUnitCategoryGate) {
            EEComplexUnit* theUnit = this->mTarget->GetComplexUnit();
            while (theUnit->mPreviousPart != NULL)
                theUnit = theUnit->mPreviousPart;
            theLinked.push_back(theUnit);
            for (theUnit = theUnit->mNextPart; theUnit != NULL; theUnit = theUnit->mNextPart)
                theLinked.push_back(theUnit);
        }
        EEGetFootprintTiles(this->mTarget, theTiles);
        for (unsigned long i = 0; i < theTiles.size() && theResult; ++i) {
            EEMapTile* theTile = ::gWorld.GetMap()->GetTile(theTiles[i].GetX(), theTiles[i].GetY());
            if (theTile == NULL)   // a footprint tile off the map: nothing stands there
                continue;
            EEGetBlockingUnits(this->mPlayer, this->mTargetType, theTile, 0, theUnits);
            if (theUnits.empty() || (theUnits.size() == 1 && theUnits[0] == this->mTarget)
                || (theUnits.size() == 1 && theUnits[0]->GetUnitClass()->GetUnitType() == kUnitTypeAirportRunway && this->mTargetType == 0x42))
                theResult = !EEGetMovableTileUnits(this->mPlayer, this->mTargetType, theTile, 0, theUnits);
            else
                theResult = false;
            if (!theResult && theLinked.size() > 0) {
                for (unsigned long j = 0; j < theUnits.size() && !theResult; ++j)
                    theResult = std::find(theLinked.begin(), theLinked.end(), theUnits[j]) != theLinked.end();
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x61fc4b
// Answers the build/repair triggers (destroyed, finished: completes it, not paid for, repair unaffordable, site in
// range, clear: clears it, visible: within sight squared plus size, valid ...); others go to the common goal
bool EEUGBuildRepair::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    GE3DPoint thePosition;
    EEComplexUnit* theUnit = dynamic_cast<EEComplexUnit*>(this->mTarget);
    bool theResult = false;
    switch (inEvent) {
    case kTriggerBuildingDestroyed:
        if (this->mTarget == NULL || this->mTarget->mHitPoints == 0)
            theResult = true;
        else
            theResult = false;
        break;
    case kTriggerBuildingNotPaidFor:
        if (!theUnit->mIsPaidFor && this->mTarget != NULL) {
            EEComplexUnit* theOuter = theUnit;
            while (theOuter->mPreviousPart != NULL)
                theOuter = theOuter->mPreviousPart;
            if (!this->mTarget->mPlayer->CanProduce(theOuter->mUnitClass->GetTechnology(), 0x20, 1, true, 3, NULL)) {
                theResult = true;
                break;
            }
        }
        theResult = false;
        break;
    case kTriggerGoalIsBuild:
        if (!this->mIsRepair)
            theResult = true;
        else if (this->mTarget != NULL) {
            long theType = this->mTarget->mUnitClass->GetUnitType();
            if (theType == kUnitTypeGranaryImproved || theType == kUnitTypeGranary)
                theResult = true;
            else
                theResult = false;
        }
        break;
    case kTriggerCannotAffordRepair:
        if (this->mIsRepair) {
            EEComplexUnit* theOuter = theUnit;
            while (theOuter->mPreviousPart != NULL)
                theOuter = theOuter->mPreviousPart;
            long theAmount = this->ComputeBuildAmount(inUnit, true);
            theResult = !inUnit->mPlayer->CanAffordRepair(theOuter, inUnit, theAmount);
        }
        break;
    case kTriggerRepairIsSpecialUnit:
        theResult = this->IsGateClosed(inUnit);
        break;
    default:
        theResult = EEUnitGoal::EvaluateCondition(inUnit, inEvent);
        break;
    case kTriggerBuildingRepaired:
        if (this->mTarget == NULL || this->FinishBuilding(inUnit))
            theResult = true;
        break;
    case kTriggerRepairSiteInRange:
        theResult = this->IsAtBuildSite(inUnit);
        break;
    case kTriggerBuildSiteClear:
        theResult = this->IsFootprintClear();
        if (!theResult && this->mTarget != NULL) {
            if (!this->mTarget->mUnitClass->HasRole(kUnitRoleFarm))   // DEVIATION (AoC as a mod): the role farm (the original named the unit types)
                this->ClearBuildSite(this->mTarget->mComplexUnit);
        }
        break;
    case kTriggerBuildSiteVisible:
        if (this->mTarget != NULL) {
            const GETransformation& theTransformation = inUnit->mPhysicalModel.GetLocation();
            thePosition.SetX(theTransformation.GetX());
            thePosition.SetY(theTransformation.GetY());
            thePosition.SetZ(theTransformation.GetZ());
            long theScale = this->mTarget->mUnitClass->mTileSize;
            // port: one store, after the scale is added (the first line of sight is spilled as a float across the
            // second call)
            float theRange = (float)inUnit->GetLineOfSight() * inUnit->GetLineOfSight() + theScale;
            if (thePosition.DistanceToSquared(this->mTargetCenter) <= theRange)
                theResult = true;
            else
                theResult = false;
        }
        break;
    case kTriggerBuildSiteValid:
        theResult = this->IsSiteFreeOfUnits();
        break;
    }
    return theResult;
}
