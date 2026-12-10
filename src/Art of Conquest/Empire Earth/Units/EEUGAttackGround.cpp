// Art of Conquest's functions of Empire Earth/Units/EEUGAttackGround.cpp (tools/game_switch.py): The attack-ground
// goal as Art of Conquest has it: a randomised reload and the paratrooper bomber's fly-off
#include <windows.h>
#include <stdint.h>
#include <stdio.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEGraphicObject.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackGround.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEAreaUtilities.h"

// FUNCTION: EXE 0x61d0cc
// Faces the location, or fires: attack animation (set 8 when firing high over walls), a shot on its frame else
// a randomised reload timer; drops the path and resets the path attempts
void EEUGAttackGround::Step(EEComplexUnit* inUnit)
{
    unsigned long theCommand = inUnit->mCommand ? inUnit->mCommand->mType : 0;
    switch (theCommand) {
    case kActionFaceLocation:
        inUnit->SetCurrentPhysicsAction(1);
        inUnit->DropPath();
        break;
    case kActionAttackEnemyUnit:
    case kActionAttackLocation: {
            inUnit->SetCurrentPhysicsAction(1);
            long theSet = inUnit->mStats->mCanFireOverWalls && inUnit->mIsFiringHigh ? 8 : 0;
            unsigned long theFrame = inUnit->GetModel()->mSound1Frames[theSet];
            inUnit->SetAnimation(theSet, -1, 0);
            if (theFrame == inUnit->mPhysicalModel.GetFrame())
                inUnit->mUnitClass->FireShot(inUnit);
            else
                inUnit->StartReloadTimer(inUnit->mStats->mReloadTime);
            inUnit->SetTargetSearchTimer(0);
            inUnit->DropPath();
            this->SetPathAttempts(0);
        }
        break;
    }
}
