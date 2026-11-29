// Art of Conquest's functions of Empire Earth/Calamities/EEFireFunctor.cpp (tools/game_switch.py): the
// burning effect is created once for a unit, its handle kept in the unit, and removed when the fire is put out.
#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSRestorable.h"

#include "ee/EEEffectManager.h"
#include "ee/EEEffect2D.h"
#include "ee/EEEDamagedEffect.h"
#include "ee/EECalamity.h"
#include "ee/EEContagionFunctor.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEEffectKindIDs.h"

// FUNCTION: EXE 0x4b6d2c
// Sets the unit alight: burning effect once, then burn percent of its maximum hit points as damage unless carried
void EEFireFunctor::Infect(EEUnit* inUnit, EECalamity* inCalamity)
{
    EEUnit* theCasterUnit = inCalamity->mCasterUnit;
    EEComplexUnit* theComplexUnit = inUnit->mComplexUnit;
    long theDamage = UMFloatToLong((this->mBurn * 0.01f) * inUnit->mStats->mMaxHitPoints);
    if (theComplexUnit != NULL)
        theComplexUnit->SetIsDeletable(false);
    if (theComplexUnit->mFireEffect == kNoEffectHandle) {
        EEEffectHandle theEffectHandle;
        gEffectManager->CreateUnitEffect(theComplexUnit, this->mEffect, &theEffectHandle, 0, 0, 0);
        theComplexUnit->mFireEffect = theEffectHandle;
    }
    if (theComplexUnit == NULL || theComplexUnit->GetOutermostCarrier() == theComplexUnit)
        inUnit->TakeHit(theCasterUnit, theDamage, inCalamity->mPlayerNumber, this->mMode);
}

// FUNCTION: EXE 0x4b6dec
// Puts out the fire: restores the unit's deletable flag and finishes or removes its burning effect
void EEFireFunctor::Cure(EEUnit* inUnit, EECalamity* inCalamity)
{
    EEComplexUnit* theComplexUnit = inUnit->mComplexUnit;
    if (theComplexUnit == NULL)
        return;
    theComplexUnit->SetIsDeletable(inUnit->mUnitClass->mIsDeletable);
    EEEffectHandle theEffectHandle = theComplexUnit->mFireEffect;
    if (theEffectHandle == kNoEffectHandle)
        return;
    EEEffect* theEffect = gEffectManager->GetEffect(theEffectHandle);
    if (theEffect != NULL) {
        if (theEffect->mKind == kEffectDamaged)
            (static_cast<EEEDamagedEffect*>(theEffect))->mIsFinished = true;
        else
            gEffectManager->DestroyEffect(theEffectHandle);
    }
    theComplexUnit->mFireEffect = kNoEffectHandle;
}
