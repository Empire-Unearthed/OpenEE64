// Art of Conquest's functions of Empire Earth/Units/EEUCBomb.cpp (tools/game_switch.py): the
// carrier's stored missile
#include <windows.h>
#include <stdio.h>
#include <typeinfo>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUCProjectile.h"
#include "ee/EEUCLandable.h"
#include "ee/EEUCBomb.h"

// FUNCTION: EXE 0x60e50c
// Has a carrier drop its first cargo unit (a bomb) at its target and set it moving
void EEUnitClass::LaunchStoredMissile(EEComplexUnit* inUnit)
{
    if (!(inUnit->GetNumCargoUnits() > 0))
        return;
    GE3DPoint theLocation;
    EEUnit* theTarget;
    EEFindDropLocation(inUnit, &theTarget, &theLocation, NULL);
    EEComplexUnit* theCargo = inUnit->mCargo[0];
    inUnit->UnloadCargoNow(theCargo);
    this->LaunchShot(inUnit, theTarget, theLocation, theCargo);
    theCargo->SetAnimation(0xd, -1, 0);
    theCargo->StartAction(kActionAdvance);
    theCargo->mUnitClass->ActionChanged(theCargo);
}
