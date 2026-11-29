// Art of Conquest's functions of Empire Earth/Physics Thread/EEAirTrafficControl.cpp (tools/game_switch.py): the air
// traffic control's functions that know of space
#include <windows.h>
#include <stdio.h>
#include <deque>
#include <vector>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFileSpec.h"

#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEPhysics.h"
#include "ee/EEAirTrafficControl.h"

// FUNCTION: EXE 0x54eaf7
// Returns an airport's free room, or -1 when the airport is not registered
long EEAirTrafficControl::GetFreeCargoWeight(EEComplexUnit* inAirport)
{
    std::vector<EEATCAirport>::iterator theSlot = this->mSlots.begin();
    long theResult = -1;
    while (theSlot != this->mSlots.end()) {
        if (theSlot->mAirport == inAirport) {
            theResult = this->GetRoom(theSlot);
            break;
        }
        ++theSlot;
    }
    return theResult;
}

// FUNCTION: EXE 0x54f6d8
// Returns whether the plane is inside its airport
bool EEAirTrafficControl::IsLandingDone(std::vector<EEATCAirport>::iterator& inSlot, EEComplexUnit* inUnit)
{
    return inUnit->mContainer != NULL ? true : false;
}
