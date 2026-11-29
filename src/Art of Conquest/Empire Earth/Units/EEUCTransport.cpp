// Art of Conquest's functions of Empire Earth/Units/EEUCTransport.cpp (tools/game_switch.py): The transport's unit
// class as Art of Conquest has it: the space transport and space tiles
#include <windows.h>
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
#include "lle/U2DRectangle.h"
#include "lle/U2DPolygon.h"
#include "lle/U2DSparseArray.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EETileLocation.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEUCTransport.h"
#include "ee/EEUGLoadTransport.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EmpireEarth.h"

// unit-local constants (provisional names)
static const float kTransportNearSquared = 25.0f; // 0x447370

// the unload tile tests, one text with Empire Earth's (its unit of the same path)
void EETestUnloadTile(EEUnit* inTransport, const U2DPoint<long>& inTile, const U2DPoint<long>& inTarget,
                      bool inRestrictTerrain, U2DPoint<long>* outTile);
void EEUpdateBestUnloadTile(EEUnit* inTransport, const U2DPoint<long>& inTile, const U2DPoint<long>& inTarget,
                            bool inRestrictTerrain, float* ioBest, U2DPoint<long>* outTile);

// FUNCTION: EXE 0x61c92c
// Runs a transport's tick (physics, effects, camouflage, animation, sound), counts down its rotting time and
// regenerates when its stats allow
void EEUCTransport::Update(EEComplexUnit* inUnit)
{
    inUnit->SetLastHitPoints(inUnit->mHitPoints);
    if (this->mPhysicsModel != NULL && inUnit->GetTileX() != -10000)
        this->mPhysicsModel->Step(inUnit);
    this->UpdateEffects(inUnit);
    this->UpdateCamouflageTimer(inUnit);
    this->Animate(inUnit);
    this->RefreshSound(inUnit);
    if ((inUnit->mCommand ? inUnit->mCommand->mType : 0) == kActionUnitRotting) {
        long theTime = inUnit->mRottingAwayTime - gPhysics->mTickTimeMs;
        if (theTime < 0)
            theTime = 0;
        inUnit->SetRottingAwayTime(theTime);
    }
    if (inUnit->mStats != NULL && inUnit->mStats->mRegeneration > 0)
        this->Regenerate(inUnit);
}
