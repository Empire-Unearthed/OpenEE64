// Art of Conquest's functions of Empire Earth/Units/EEUGCastCalamity.cpp (tools/game_switch.py): the calamity cast
// from the source for type 0x1b6c, the range of calamity 0x17, the contact range, the undetectable target
#include <windows.h>
#include <stdio.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/USingleton.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGCastCalamity.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EECalamityManager.h"
#include "ee/EECalamityClass.h"
#include "ee/EEAreaUtilities.h"

// FUNCTION: EXE 0x620cda
// Returns where the calamity lands: the target unit, the source itself for calamity types 0x77c/0x1b6c, else the
// tile; raised to the source's height when it flies
void EEUGCastCalamity::GetTargetLocation(GE3DPoint& outLocation)
{
    if (this->mTarget != NULL)
        this->mTarget->GetPosition(outLocation);
    else if (this->mCalamityType == 0x77c || this->mCalamityType == 0x1b6c)
        this->mSource->GetPosition(outLocation);
    else
        ::gWorld.mMap->GetTileLocation(this->mTileX, this->mTileY, outLocation);
    if (this->mSource->mHeight > 0.0f)
        outLocation.SetZ(this->mSource->mHeight);
}

// FUNCTION: EXE 0x621133
// Answers the casting triggers (target still valid, facing, within the calamity's range, destroyed, undetectable,
// facing not required); a living destroyed-test falls through to the undetectable test; others go to the common goal
bool EEUGCastCalamity::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    GE3DPoint theUnitPosition;
    GE3DPoint theTargetPosition;
    unsigned long theRange = 1000;
    switch (inEvent) {
    case kTriggerCalamityTargetStillValid:
        return this->CanCast(inUnit);
    case kTriggerFacingEnemyUnit:
        if (this->mTarget != NULL)
            return inUnit->GetUnitClass()->FacesTarget(inUnit, this->mTarget, false);
        this->GetGoalLocation(theTargetPosition);
        return inUnit->GetUnitClass()->FacesPoint(inUnit, theTargetPosition, false);
    case kTriggerUnitInWeaponRange: {
            EETechTreeNode* theNode = inUnit->mPlayer->mTechnologies->Get(this->mCalamityType);
            if (theNode != NULL) {
                EECalamityClass* theClass =
                    EECalamityManager::GetInstance()->GetCalamityClass((EECalamityEnum)theNode->mData->mCalamity);
                if (theClass != NULL) {
                    EEUnitSet* theSet = gUnitSetManager.GetSet(0x91);
                    if (theSet != NULL && theSet->Contains(inUnit->mUnitClass->mUnitType))
                        theRange = theClass->mRange + UMFloatToLong(inUnit->mStats->mRange);
                    else if (theNode->mData->mCalamity == 0x17)
                        theRange = UMFloatToLong(inUnit->mStats->mRange);
                    else
                        theRange = theClass->mRange;
                }
            }
            if (this->mTarget != NULL) {
                if (theRange < 1) {
                    GE3DPoint theTarget;
                    GE3DPoint thePosition;
                    this->mTarget->GetPosition(theTarget);
                    inUnit->GetPosition(thePosition);
                    return EEIsInContactRange(inUnit, this->mTarget, thePosition.DistanceToSquared(theTarget));
                }
                return inUnit->DistanceSquaredToUnit(this->mTarget) <= theRange * theRange;
            } else {
                inUnit->GetPosition(theUnitPosition);
                this->GetTargetLocation(theTargetPosition);
                return theUnitPosition.DistanceToSquared(theTargetPosition) <= theRange * theRange;
            }
        }
    case kTriggerEnemyUnitDestroyed:
        if (this->mTarget != NULL) {
            if (this->mTarget->mHitPoints == 0)
                return true;
            if (this->mTarget->mTileX == -10000)
                return true;
        }
    case kTriggerEnemyUnitUndetectable:
        if (this->mTarget != NULL && this->mTarget->mComplexUnit->mIsCloakable && this->mTarget->mComplexUnit->GetIsCloaked()
            && this->mTarget->mPlayer != inUnit->mPlayer && inUnit->mPlayer->mEnemies[this->mTarget->mPlayer->mPlayerID] != 0
            && this->mTarget->mUnitClass->mCloakRadius == 0)
            return true;
        return false;
    case kTriggerUnitFacingNotRequired:
        return true;
    }
    return EEUnitGoal::EvaluateCondition(inUnit, inEvent);
}
