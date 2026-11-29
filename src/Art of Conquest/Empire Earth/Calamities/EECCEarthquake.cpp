// Art of Conquest's functions of Empire Earth/Calamities/EECCEarthquake.cpp (tools/game_switch.py):
// the earthquake keeps to the caster's continent.
#include <windows.h>

#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSRestorable.h"
#include "lle/SESMInstanceNode.h"
#include "lle/SESoundManager.h"

#include "ee/EEEffectManager.h"
#include "ee/EECalamity.h"
#include "ee/EECalamityClass.h"
#include "ee/EELocationCalamityClass.h"
#include "ee/EECCEarthquake.h"
#include "ee/EEAreaEffect.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEGameSound.h"
#include "ee/EEGameVariant.h"
#include "ee/EEMap.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEPlayer.h"
#include "ee/EEPhysics.h"
#include "ee/EESoundObject.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEAIKindIDs.h"
#include "lle/GEViewport.h"

extern GEViewport gViewport;                // 0x5308f0 (Empire Earth.cpp)

// FUNCTION: EXE 0x4b0a60
// Runs the quake: after the source delay draws the cracks, then each tick damages the living land
// buildings on the caster's continent within the growing radius; returns 7 once the quake is over
// port: theTime is a double: the original keeps it on the x87 stack, unrounded
long EECCEarthquake::Update(EECalamity* inCalamity, float inElapsedTime)
{
    std::vector<EEUnit*> theUnits;
    std::vector<EEUnit*> theDamagedCarriers;
    GE3DPoint theLocation;
    EEGraphicEffect* theEffect = NULL;
    EEUnit* theCaster = inCalamity->mCasterUnit;
    unsigned short theContinent = gContinentManager.GetContinent(theCaster, kAIPathNonSpace);
    long theResult = 0;
    float theTimeAlive = inCalamity->GetTimeAlive() + inElapsedTime;
    float theElapsed = inElapsedTime * 0.001f;
    float theDelay = inCalamity->mFloatPlaceHolder2;
    double theTime = inCalamity->GetTimeAlive() * 0.001f;
    float theNewTime = theTime + theElapsed;
    float theRadius = max(0.0f, min((theTime - theDelay) * this->mSpeed, this->mRadius));
    if (theNewTime >= theDelay && !inCalamity->mBoolPlaceHolder1) {
        this->CreateCracks(inCalamity);
        inCalamity->mBoolPlaceHolder1 = true;
    }
    if (inCalamity->mBoolPlaceHolder1) {
        inCalamity->SetIntPlaceHolder1(inCalamity->mIntPlaceHolder1 + UMFloatToLong(inElapsedTime));
        if (inCalamity->GetIntPlaceHolder1() > this->mTickTime) {
            long theTicks = inCalamity->mIntPlaceHolder1 / this->mTickTime;
            long theDamage = (long)(EEGameVariant::GetGameVariant(::gWorld.mGameOptions.mVariant)->GetEarthquakeDamageFactor() * this->mDamage
                                    * theTicks);
            inCalamity->mIntPlaceHolder1 -= this->mTickTime * theTicks;
            theLocation = inCalamity->mTargetLocation;
            if (EEGetUnitsNear(theLocation, theRadius, theUnits) > 0) {
                for (long i = theUnits.size() - 1; i >= 0; i--) {
                    EEComplexUnit* theUnit = static_cast<EEComplexUnit*>(theUnits[i]);
                    if (!theUnit->mUnitClass->IsLandBuilding() || !(theUnit->mHitPoints > 0)
                        || gContinentManager.GetContinent(theUnit, kAIPathNonSpace) != theContinent)
                        continue;
                    bool theProtected = false;
                    if (this->mIsBlockedByImmunity && theUnit->GetEffect(3, theEffect)) {
                        if (theEffect != NULL)
                            gWorld.GetEffectManager()->CreateUnitEffect(theUnit, theEffect, NULL, 0, 0, 0);
                        theProtected = true;
                    }
                    bool theCarried = theUnit->IsCarried();
                    if (theProtected && !theCarried)
                        continue;
                    if (theCarried) {
                        std::vector<EEUnit*>::iterator theFound = std::find(theDamagedCarriers.begin(),
                            theDamagedCarriers.end(), theUnit->GetOutermostCarrier());
                        if (theFound != theDamagedCarriers.end())
                            continue;
                        theDamagedCarriers.push_back(theUnit->GetOutermostCarrier());
                    }
                    theUnit->TakeHit(theCaster, theDamage, inCalamity->GetPlayerNumber(), this->mIsBlockedByImmunity ? 2 : 3);
                }
            }
        }
    }
    this->UpdateEpicenterFactor(inCalamity);
    this->ShakeCamera(inCalamity, theElapsed);
    this->UpdateQuakeSound(inCalamity);
    inCalamity->SetTimeAlive(theTimeAlive);
    if (theDelay + this->mDuration < theNewTime)
        theResult = 7;
    return theResult;
}
