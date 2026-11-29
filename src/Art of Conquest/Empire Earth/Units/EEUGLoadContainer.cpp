// Art of Conquest's functions of Empire Earth/Units/EEUGLoadContainer.cpp (tools/game_switch.py): the disabled
// container
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <algorithm>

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
#include "ee/EEMap.h"
#include "ee/EEPhysics.h"
#include "ee/EEUCTransport.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGLoadContainer.h"
#include "ee/EEAreaUtilities.h"

// FUNCTION: EXE 0x6263b1
// Answers the load triggers (dropped by the container's goal, container dead, full, idle or out of waypoints, units
// left to pick up, rendezvous reached); others go to the common goal
bool EEUGLoadContainer::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    U2DPoint<long> theTile;
    switch (inEvent) {
    case kTriggerContainerHasLostGoal: {
            EEUGLoadContainer* theGoal = dynamic_cast<EEUGLoadContainer*>(this->mContainer->GetLoadGoal());
            std::vector<EEComplexUnit*>::iterator theIterator;
            if (theGoal != NULL) {
                EEComplexUnit* theUnit = inUnit;
                if (theGoal->mUnits.Contains(theUnit, theIterator))
                    return false;
            }
            return true;
        }
    case kTriggerContainerHasNoMoreWaypoints: {
            EEComplexUnit* theContainer = this->mContainer;
            return !(theContainer->mHitPoints <= 0 || !theContainer->mWaypoints.empty());
        }
    case kTriggerContainerIsDead: {
            EEComplexUnit* theContainer = this->mContainer;
            return theContainer == NULL || theContainer->mHitPoints <= 0 || theContainer->mIsDisabled;
        }
    case kTriggerContainerIsFull:
        return this->GetFreeCapacity() <= 0 ? true : false;
    case kTriggerContainerIsIdle: {
            EEComplexUnit* theContainer = this->mContainer;
            return !(theContainer->mHitPoints <= 0 || theContainer->GetCommandType() != kActionIdle);
        }
    case kTriggerExtraLoadableUnitsBumped:
        return this->GetRemainingLoad() == 0 ? true : false;
    case kTriggerMoreLoadableUnitsToPickUp:
        return this->GetFreeCapacity() > 0 && this->mUnits.GetSize() > 0 ? true : false;
    case kTriggerNoMoreLoadableUnitsToPickUp:
        return this->GetFreeCapacity() == 0 || this->mUnits.GetSize() == 0 ? true : false;
    case kTriggerHaveReachedRendezvousPoint:
        if (inUnit == this->mContainer)
            theTile = this->mContainerTile;
        else
            theTile = this->mUnitTile;
        return inUnit->DistanceSquaredToTile(theTile) <= 1.0f ? true : false;
    case kTriggerHaveNotReachedRendezvousPoint:
        if (inUnit == this->mContainer)
            theTile = this->mContainerTile;
        else
            theTile = this->mUnitTile;
        return inUnit->DistanceSquaredToTile(theTile) > 1.0f ? true : false;
    }
    return EEUnitGoal::EvaluateCondition(inUnit, inEvent);
}
