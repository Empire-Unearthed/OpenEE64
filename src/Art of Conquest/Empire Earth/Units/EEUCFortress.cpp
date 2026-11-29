// Art of Conquest's functions of Empire Earth/Units/EEUCFortress.cpp (tools/game_switch.py): The fortress's unit class
// as Art of Conquest has it: the teleporter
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
#include "lle/U2DPoint.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUCTransport.h"
#include "ee/EEUCLandTransport.h"
#include "ee/EEUCFortress.h"
#include "ee/EEUCBuilding.h"

// FUNCTION: EXE 0x610391
// Unloads at a tile; a teleporter needs 100 faith and spends it in proportion to the cargo unloaded, else warns
// its owner (event 0x274e)
// port: theFraction is a double: the original keeps it on the x87 stack, unrounded
void EEUCFortress::UnloadAt(EEComplexUnit* inTransport, long inX, long inY)
{
    if (inTransport->mUnitClass->mUnitType == kUnitTypeTeleporter) {
        if (inTransport->GetPower() >= gFortressUnloadCost) {
            unsigned long theBefore = inTransport->mUnitClass->mTransportCapacity - inTransport->mCargoRoom;
            EEUCLandTransport::UnloadAt(inTransport, inX, inY);
            long theCapacity = inTransport->mUnitClass->mTransportCapacity;
            unsigned long theAfter = theCapacity - inTransport->mCargoRoom;
            if (theBefore != theAfter)
            {
                double theFraction = (float)(theBefore - theAfter) / theCapacity;
                inTransport->SetPower(inTransport->GetPower() - UMFloatToLong(theFraction * gFortressUnloadCost));
            }
        } else {
            U2DPoint<long> theTile(inX, inY);
            inTransport->mPlayer->mEvents.AddEvent(theTile, 2, inTransport->GetPlayer(), 0x274e, false);
        }
    } else
        EEUCLandTransport::UnloadAt(inTransport, inX, inY);
}
