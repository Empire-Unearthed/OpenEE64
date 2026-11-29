// Art of Conquest's functions of Empire Earth/AI Thread/EEArtificialIntelligence.cpp (the switch between the two games:
// tools/game_switch.py): the two free helpers of the unit selector and the unit manager: a unit type's weight and a
// carrier with room
#include <windows.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSRestorable.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEAreaUtilities.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEArtificialIntelligence.h"

// FUNCTION: EXE 0x42cc9a
// Returns the player's first unit of the type whose class transport capacity over its complex unit's, plus
// its cargo room, is nonzero; NULL when none
EEUnit* EEAIFindUpgradableUnit(long inUnitType, EEPlayer* inPlayer)
{
    std::vector<EEUnit*> theUnits;
    EEGetPlayerUnitsOfType(inUnitType, inPlayer->GetPlayerID(), theUnits);
    for (std::vector<EEUnit*>::iterator it = theUnits.begin(); it != theUnits.end(); ++it) {
        EEUnit* theUnit = *it;
        if (theUnit->mUnitClass->mTransportCapacity - theUnit->mComplexUnit->mUnitClass->mTransportCapacity + theUnit->mComplexUnit->mCargoRoom != 0)
            return theUnit;
    }
    return NULL;
}
