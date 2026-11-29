// Art of Conquest's functions of Empire Earth/Units/EEUCHelicopterPriest.cpp (tools/game_switch.py): The priest
// helicopter's unit class as Art of Conquest has it: it looks for a landing point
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
#include "lle/SESoundManager.h"
#include "lle/U2DPoint.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUCTransport.h"
#include "ee/EEUCLandable.h"
#include "ee/EEUCHelicopter.h"
#include "ee/EEUCBasicPriest.h"
#include "ee/EEUCHelicopterPriest.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUnitUtilities.h"

// 0x23ca26 (cdecl; EEUCHelicopter.cpp declares it the same way; 0x249560 / 0x2495f5: ee/EEUnitUtilities.h)
// (provisional name)
void EEFindLandingPoint(EEComplexUnit* inUnit, GE3DPoint* ioTarget);

// FUNCTION: EXE 0x613105
// Handles a priest helicopter's new action: death sound and fall when dying; when preparing to move, paths to the
// goal (an attack's aim point, a calamity's cast point, a heal target); others the priest's way
void EEUCHelicopterPriest::ActionChanged(EEComplexUnit* inUnit)
{
    GE3DPoint thePosition(inUnit->mPhysicalModel.GetLocation().GetX(), inUnit->mPhysicalModel.GetLocation().GetY(),
                          inUnit->mPhysicalModel.GetLocation().GetZ());
    EEUnitGoal* theGoal = inUnit->mGoalState;
    GE3DPoint theTarget;
    GE3DPoint theEnemy;
    EEUnit* theUnit;
    switch (inUnit->mCommand ? inUnit->mCommand->mType : 0) {
    case kActionIdle:
        this->HandleActionChanged(inUnit);
        break;
    case kActionDying: {
        EESoundObject* theSound = inUnit->mStats->mDeathSound;
        if (theSound != NULL) {
            float theVolume;
            float thePan;
            float thePitch;
            this->GetSoundParameters(inUnit, theSound, &theVolume, &thePan, &thePitch);
            gSoundManager->Play(theSound->mSampleID, theVolume, thePan, thePitch, theSound->mLooping, NULL);
        }
        inUnit->SetCurrentPhysicsAction(2);
        inUnit->SetAnimation(0xd, -1, 0);
        inUnit->DropPath();
        return;
    }
    case kActionPrepareToMove:
        inUnit->SetCurrentPhysicsAction(6);
        inUnit->DropPath();
        if (theGoal->mKind == kGoalAttackUnit) {
            EEFindDropLocation(inUnit, &theUnit, &theEnemy, NULL);
            EEGetAimPoint(inUnit, &theEnemy, &theTarget);
        } else if (theGoal->mKind == kGoalCastCalamity) {
            theGoal->GetDestination(inUnit, theTarget);
            EEGetHelicopterPriestDestination(inUnit, theTarget);
        } else if (theGoal->mKind == kGoalHealUnit)
            theGoal->GetGoalLocation(theTarget);
        else
            theGoal->GetDestination(inUnit, theTarget);
        if (theGoal->mKind == kGoalExplore)
            theTarget.SetZ(this->mCruiseAltitude);
        EEFindLandingPoint(inUnit, &theTarget);
        this->PathToward(inUnit, thePosition, theTarget, false);
        break;
    case kActionResourcesRotting:
        EEUCBasicPriest::ActionChanged(inUnit);
        return;
    default:
        EEUCBasicPriest::ActionChanged(inUnit);
        return;
    }
    inUnit->SetAnimation(0xd, -1, 0);
}
