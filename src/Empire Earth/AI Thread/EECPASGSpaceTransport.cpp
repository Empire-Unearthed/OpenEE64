// C:\EEX\Empire Earth\AI Thread\EECPASGSpaceTransport.cpp (file name inferred: no __FILE__). 0x5096f..0x513b7 (unit map
// edges, not verified yet).
#include <windows.h>
#include <vector>
#include <set>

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
#include "lle/FSRestorable.h"
#include "lle/USingleton.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EECalamity.h"
#include "ee/EECalamityClass.h"
#include "ee/EECalamityManager.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EECPILocation.h"
#include "ee/EECPASTargetUnit.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackSubGroupUnit.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPASGSea.h"
#include "ee/EECPASGLand.h"
#include "ee/EECPASGTransport.h"
#include "ee/EECPASGStats.h"

#include "ee/EEComputerPlayer.h"
#include "ee/EEUnitUtilities.h"

#include "ee/EEAIAStarStorage.h"
#include "ee/EEUGLoadContainer.h"
#include "ee/EEMathInline.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EECPASGAir.h"
#include "ee/EECPAttackFormation.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGUnloadTransport.h"
#include "ee/EEModOverride.h"   // DEVIATION (Age of AI, 2026-12-05): the mark EE_OVERRIDABLE

// FUNCTION: EXE 0x450e0d
// Moves the sub-group to a random tile within 5 tiles of its current position
void EECPAttackSubGroup::ScatterDestination()
{
    EEAIAStarBounds theBounds;
    EETileLocation theCenter(0, 0);
    this->FindPosition(theCenter, true, true);
    theBounds.Set(theCenter);
    theBounds.Grow(5, true);
    long theY = gPhysics->GetRandom(theBounds.mTop, theBounds.mBottom);
    long theX = gPhysics->GetRandom(theBounds.mLeft, theBounds.mRight);
    this->mNextWaypoint.mTile = EETileLocation(theX, theY);
    this->MoveToDestination();
}

// SYNTHETIC: EXE 0x451189
// (the scalar deleting destructor)

// FUNCTION: EXE 0x4511a6
// Resets every total and count to zero
void EECPASGStats::Clear()
{
    this->mTotalAttack = 0.0f;
    this->mNumAttacking = 0;
    this->mTotalHitPoints = 0;
    this->mTotalRange = 0.0f;
    this->mTotalMaxHitPoints = 0;
    this->mNumCitizens = 0;
    this->mNumPriests = 0;
    this->mTotalSpeed = 0.0f;
    this->mNumProphets = 0;
    this->mUnitCount = 0;
    this->mTotalInfluence = 0;
    this->mL24 = 0;
    this->mL34 = 0;
    this->mL38 = 0;
    this->mNumCalamityUnits = 0;
    this->mL40 = 0;
    this->mL44 = 0;
}

// FUNCTION: EXE 0x4511e2
// Recomputes the statistics from the given sub-group units
void EECPASGStats::Compute(std::vector<EECPAttackSubGroupUnit*>& inUnits)
{
    this->Clear();
    this->mUnitCount = inUnits.size();
    for (long i = inUnits.size() - 1; i >= 0; i--)
        this->Add(inUnits[i]->GetUnit());
}

// FUNCTION: EXE 0x451239
// Adds one unit: attackers, influence, attack, hit points, range and speed totals, calamity casters, priests
// (the family priest), citizens and prophets
// DEVIATION (AoC as a mod): one text, in both games (Empire Earth.exe 0x450554)
// DEVIATION (Age of AI, 2026-12-05): opened for override: a mod decides which members count in a sub group's
// statistics
// (Age of AI: leaves a member record without a unit out of the sums, which this text reads unchecked)
EE_OVERRIDABLE(ai)
void EECPASGStats::Add(EEComplexUnit* inUnit)
{
    EEUnitClassUpgrade* theStats = inUnit->mStats;
    EEUnitGoal* theGoal = inUnit->GetGoal();
    if (theGoal != NULL && (theGoal->mKind == kGoalAttackUnit || theGoal->mKind == kGoalAttackGround || theGoal->mKind == kGoalCastCalamity))
        this->mNumAttacking++;
    this->mTotalInfluence += inUnit->GetUnitClass()->mInfluence;
    this->mTotalAttack += theStats->mAttack;
    this->mTotalHitPoints += inUnit->mHitPoints;
    this->mTotalMaxHitPoints += theStats->mMaxHitPoints;
    this->mTotalRange += theStats->mRange;
    this->mTotalSpeed += theStats->mMaxVelocity;
    if (inUnit->GetUnitClass()->mHasCalamityPowers)
        this->mNumCalamityUnits++;
    // DEVIATION (AoC as a mod): a priest is of the family priest (the original named the unit types: Empire Earth's
    // priest, Art of Conquest's also its emissary)
    if (inUnit->GetUnitClass()->mFamily == kUnitFamilyPriest)
        this->mNumPriests++;
    else
        switch (inUnit->GetUnitClass()->mUnitType) {
        case kUnitTypeCitizen:
        case kUnitTypeFemaleCitizen:
            this->mNumCitizens++;
            break;
        case kUnitTypeProphet:
            this->mNumProphets++;
            break;
        }
}

// FUNCTION: EXE 0x4512e9
// Destroys a map<long, long> (std::_Tree destructor)

// FUNCTION: EXE 0x451314
// Erases a range of a map<long, long>, clearing the whole tree at once for begin..end (std::_Tree erase)

// FUNCTION: EXE 0x451385
// Frees a subtree of a map<long, long> (std::_Tree _Erase)
