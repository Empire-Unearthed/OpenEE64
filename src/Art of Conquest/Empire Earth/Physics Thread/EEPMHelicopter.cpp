// Art of Conquest's functions of Empire Earth/Physics Thread/EEPMHelicopter.cpp (tools/game_switch.py): the helicopter
// model's own ClipStep
#include <windows.h>
#include <vector>
#include <math.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/U2DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFileSpec.h"

#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEPhysics.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGHealUnit.h"
#include "ee/EEUGCastCalamity.h"
#include "ee/EEEffectManager.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEPhysicsModel.h"


extern unsigned long gCollisionPeriod;      // 0x4c237c (EEPhysics.cpp; provisional name)

// NEAR: floor result slots (x in edi, y in memory)
// FUNCTION: EXE 0x559ffa
// Returns false for a move onto a tile it cannot enter or a map edge tile without undoing it (the
// airplane version undoes it), else clips the move to the map edges
bool EEPMHelicopter::ClipStep(EEComplexUnit* inUnit, const GEVector& inMove, GE3DPoint& ioLocation, float* outDistance)
{
    EEMap* theMap = ::gWorld.mMap;
    long theX = UMFloor(ioLocation.GetX());
    long theY = UMFloor(ioLocation.GetY());
    float theDistance = 0.0f;
    EETile* theTile = theMap->GetTile(theX, theY);
    if (theTile && theTile != inUnit->mTile
        && (!inUnit->mUnitClass->CanMoveOnTerrain(inUnit, theTile->mTerrainType) || theMap->IsEdgeTile(theX, theY)))
        return false;
    return EEPhysicsModel::ClipStep(inUnit, inMove, ioLocation, &theDistance);
}
