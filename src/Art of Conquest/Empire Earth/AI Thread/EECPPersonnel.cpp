// Art of Conquest's functions of Empire Earth/AI Thread/EECPPersonnel.cpp (tools/game_switch.py): what
// may be drafted, the population test before killing units, where a new naval or space building or anti-missile
// battery goes, and unloading space transports.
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
#include "lle/USingleton.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "lle/U2DRectangle.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEAIArea.h"
#include "ee/EETown.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPUnitRequirement.h"
#include "ee/EECPCombatStrategy.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EECPPersonnel.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPUMGatherUnitsScreenBase.h"
#include "ee/EECPUnitManager.h"
#include "ee/EEAIFOUnitsToKillScoringBase.h"
#include <EEAIFunctionObjects.h>
#include "ee/EECPCombatManager.h"
#include "ee/EECPBuildManager.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGLocation.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUGUnloadTransport.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EEMathInline.h"

// FUNCTION: EXE 0x486fc1
// Returns whether units of a class may be drafted for attack: no transports, naval or space buildings,
// or anti-missile batteries
// (emitted after its first user DraftUnit)
bool EECPMayDraft(EEUnitClass* inClass)
{
    bool theResult = false;
    if (inClass != NULL) {
        if (inClass->IsTransport() || inClass->mCategory == kUnitCategorySpaceBuilding || inClass->mCategory == kUnitCategoryNavalBuilding || inClass->mUnitType == kUnitType14AntiMissileBattery)
            theResult = false;
        else
            theResult = true;
    }
    return theResult;
}

// FUNCTION: EXE 0x4873f5
// Has the player kill units to free population for the military: the citizen surplus, plus 5 more citizens (or
// the units over the cap) when the population is at its limit and transports are short
void EECPPersonnel::KillUnitsForMilitary()
{
    EEAIFOUnitsToKillForMilitary theScorer(this->mPlayer, 0, 0, 0);
    float theRatio = 0.0f;
    long theCount = 0;
    theScorer.mCitizensToKill = EEAIFOUnitsToKillScoringBase::GetCitizenSurplus(this->mPlayer, theRatio, theCount);
    if (this->mPlayer->GetTotalPopulation(false, false) + 1 >= this->mPlayer->GetPopulationLimit(0)) {
        EECPUGatherTransportUnitsCount theTransports(this->mPlayer, true, true);
        this->mPlayer->mCivilizationManager->mUnitManager->GatherUnits(theTransports);
        if (theTransports.mUnits <= 5 && theTransports.mRequested > theScorer.mCitizensToKill) {
            if (theCount > 6)
                theScorer.mCitizensToKill = max(0L, theScorer.mCitizensToKill) + 5;
            else
                theScorer.mMilitaryToKill = theScorer.mMilitaryToKill - this->mPlayer->GetPopulationLimit(0) + this->mPlayer->GetTotalPopulation(false, false) + 5;
        }
    }
    theScorer.mCount = max(0L, theScorer.mCitizensToKill) + theScorer.mMilitaryToKill;
    if (theScorer.mCount > 0)
        this->mPlayer->ChooseUnitsToKill(theScorer, false);
}

// FUNCTION: EXE 0x4881cc
// Takes in a new unit: offers it to the requests, else keeps it free, then tries to draft it; if not drafted, sends
// a naval or space building next to a dock and an anti-missile battery next to a town centre
void EECPPersonnel::AddNewUnit(EEComplexUnit* inUnit)
{
    if (gWorldClearing || gLoadingSavedGame)
        return;
    if (!this->OfferUnit(inUnit)) {
        inUnit->Reference();
        inUnit->SetFlightTime(inUnit->mStats->mFlightTime);
        this->mUnits.insert(std::multimap<long, EEUnit*>::value_type(inUnit->mUnitClass->mUnitType, inUnit));
    }
    if (this->DraftUnit(inUnit))
        return;
    EEUnitGoal* theGoal;
    long theCategory = inUnit->mUnitClass->mCategory;
    if (theCategory == kUnitCategoryNavalBuilding || theCategory == kUnitCategorySpaceBuilding) {
        EETileCoordinate theTile;
        theTile.mX = 0;
        theTile.mY = 0;
        if (!this->mPlayer->mCivilizationManager->GetBuildManager()->FindSpotNearDock(inUnit, theTile))
            return;
        theGoal = new EEUGLocation((float)theTile.mX, (float)theTile.mY, 0.0f, false, true, false, 0.0f, false, 0);
    } else if (inUnit->mUnitClass->mUnitType == kUnitType14AntiMissileBattery) {
        EETileCoordinate theTile;
        theTile.mX = 0;
        theTile.mY = 0;
        if (!this->mPlayer->mCivilizationManager->GetBuildManager()->FindSpotNearTownCenter(inUnit, theTile))
            return;
        theGoal = new EEUGLocation((float)theTile.mX, (float)theTile.mY, 0.0f, false, true, false, 0.0f, false, 0);
    } else
        return;
    inUnit->SetGoal(theGoal, 0, 0);
    inUnit->StartAction(kActionPrepareToMove);
    inUnit->mUnitClass->ActionChanged(inUnit);
}
