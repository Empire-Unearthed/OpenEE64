// Art of Conquest's functions of Empire Earth/AI Thread/EEAIFunctionObjects.cpp (the switch between the two games:
// tools/game_switch.py): the screens, counters and scorers that know space units and their own tests of an aircraft
// carrier
#include <windows.h>
#include <vector>
#include <deque>
#include <set>
#include <map>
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

#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGGather.h"
#include "ee/EEMap.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIPathArea.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EECPILocation.h"
#include "ee/EECPIntelligence.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPUnitRequirement.h"
#include "ee/EECPCombatStrategy.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPCombatManager.h"
#include "ee/EECPUMGatherUnitsScreenBase.h"
#include "ee/EECPUnitManager.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EEAIFOUnitsToKillScoringBase.h"
#include "ee/EECPMilitaryAidPackage.h"
#include "ee/EEAIFOSubGroupFilter.h"
#include <EEAIFunctionObjects.h>
#include "ee/EEUnitSetManager.h"

#include "ee/EECPExplorationManager.h"

// FUNCTION: EXE 0x429fcc
// Returns true when the continent id is one of the two screened continents or is adjacent to both of them
// the two id tests as one bool (`bool theResult = a || b; if (!theResult) {..}`), the original's shape
bool EEAIFOContinentScreenContinentsShareAdjacentID::Test(unsigned short inID)
{
    bool theResult = inID == this->mContinent1 || inID == this->mContinent2;
    if (!theResult) {
        theResult = gContinentManager.mTileFlags[this->mContinent1 * gContinentManager.mFlagsWidth + inID];
        if (theResult)
            theResult = gContinentManager.mTileFlags[this->mContinent2 * gContinentManager.mFlagsWidth + inID];
    }
    return theResult;
}

// FUNCTION: EXE 0x42b239
// Adds a military request (not unit type 0x2e5 or a space/naval building) to the requested total, in units or
// population (the type tests run only after the null and military tests pass)
bool EECPUGatherMilitaryUnitsCount::CountRequest(EEUnitClass* inClass, EECPUMRequest* inRequest)
{
    bool theResult = inClass != NULL && this->mPlayer->mCombatManager->IsMilitaryClass(inClass) ? true : false;
    theResult = theResult && inClass->mUnitType != 0x2e5 && inClass->mCategory != kUnitCategorySpaceBuilding
        && inClass->mCategory != kUnitCategoryNavalBuilding;
    if (theResult == true)
        this->mRequested += this->mCountPopulation ? inClass->GetPopulationCost() * inRequest->mCount : inRequest->mCount;
    return theResult;
}

// FUNCTION: EXE 0x42b2b2
// Counts a military unit (not unit type 0x2e5 or a space/naval building) as 1 or its population cost;
// the type tests run only after the null and military tests pass
bool EECPUGatherMilitaryUnitsCount::CountUnit(EEComplexUnit* inUnit)
{
    EEUnitClass* theClass;
    EECPCombatManager* theManager;
    bool theResult = inUnit != NULL && (theClass = inUnit->mUnitClass, theManager = this->mPlayer->mCombatManager,
        theManager->IsMilitaryClass(theClass)) ? true : false;
    theResult = theResult && inUnit->mUnitClass->mUnitType != 0x2e5 && inUnit->mUnitClass->mCategory != kUnitCategorySpaceBuilding
        && inUnit->mUnitClass->mCategory != kUnitCategoryNavalBuilding;
    if (theResult != true)
        return theResult;
    if (this->mCountPopulation)
        this->mUnits += inUnit->mUnitClass->GetPopulationCost();
    else
        this->mUnits++;
    return theResult;
}

// FUNCTION: EXE 0x42b323
// Adds a military class's unit list size (or that times its population cost) to the unit total (the type tests
// run only after the null and military tests pass)
bool EECPUGatherMilitaryUnitsCount::CountUnits(EEUnitClass* inClass, std::deque<EEComplexUnit*>* inUnits)
{
    bool theResult = inClass != NULL && inUnits != NULL && this->mPlayer->mCombatManager->IsMilitaryClass(inClass) ? true : false;
    theResult = theResult && inClass->mUnitType != 0x2e5 && inClass->mCategory != kUnitCategorySpaceBuilding
        && inClass->mCategory != kUnitCategoryNavalBuilding;
    if (theResult == true)
        this->mUnits += this->mCountPopulation ? inClass->GetPopulationCost() * inUnits->size() : inUnits->size();
    return theResult;
}
