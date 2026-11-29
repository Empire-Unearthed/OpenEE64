// Art of Conquest's part of Empire Earth/Graphics Thread/EEEffectManager.cpp (tools/game_switch.py): its own effects
// (the battlefield ambient, citizen beam, energy wall, damage vent, screen flash and energy wave), registered beside
// the game's own kinds (ee/EEEffectManager.h)
#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GE3DLine.h"
#include "lle/GEOrientation.h"
#include "lle/GETransformation.h"
#include "lle/GETerrainMesh.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/GERasterizer.h"
#include "lle/GEMaterial.h"
#include "lle/GEModel.h"
#include "lle/SESoundManager.h"

#include "ee/EmpireEarth.h"
#include "ee/EEMap.h"
#include "ee/EEUnit.h"
#include "ee/EEPlayer.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/RTSGraphics.h"
#include "ee/EEGraphics.h"
#include "ee/EEMedia.h"
#include "ee/EEGameSound.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEGraphicObject.h"
#include "ee/EERenderObject.h"
#include "ee/EEEffect.h"
#include "ee/EEEffect2D.h"
#include "ee/EEEffect3D.h"
#include <vector>
#include "lle/GE3DLine.h"
#include "ee/EETileCoordinate.h"
#include "ee/EEWorld.h"
#include "ee/EEEffectManager.h"
#include "ee/EEE2DExplosion.h"
#include "ee/EEE2DFire.h"
#include "ee/EEE2DMuzzleFlash.h"
#include "ee/EEE2DImpact.h"
#include "ee/EEE2DImpactBlood.h"
#include "ee/EEE2DShockwave.h"
#include "ee/EEE2DExhaustTrail.h"
#include "ee/EEE2DFireTrail.h"
#include "ee/EEE2DPlasmaPulse.h"
#include "ee/EEE2DLightGlow.h"
#include "ee/EEE2DLightning.h"
#include "ee/EEE2DMarchingIcons.h"
#include "ee/EEE2DCircularMarchingIcons.h"
#include "ee/EEE2DSquareMarchingIcons.h"
#include "ee/EEE2DParticle.h"
#include "ee/EEE2DPulseWave.h"
#include "ee/EEE2DSmokePlume.h"
#include "ee/EEE2DSmokeMuzzleBlast.h"
#include "ee/EEE2DWinterBreath.h"
#include "ee/EEE2DLinearProjectile.h"
#include "ee/EEE2DWaterRipple.h"
#include "ee/EEE2DVortex.h"
#include "ee/EEE2DBattlefieldAmbient.h"
#include "ee/EEE2DVelocityParticle.h"
#include "ee/EEE3DIcon.h"
#include "ee/EEE3DBlastWave.h"
#include "ee/EEE3DNuclearExplosion.h"
#include "ee/EEE3DAdditivePass.h"
#include "ee/EEE3DHurricane.h"
#include "ee/EEE3DDisease.h"
#include "ee/EEE3DSmokeGenerator.h"
#include "ee/EEE3DDestructionSmoke.h"
#include "ee/EEE3DFarm.h"
#include "ee/EEE3DDamageSmoke.h"
#include "ee/EEE3DEnergyWall.h"
#include "ee/EEE3DDamageVent.h"
#include "ee/EEE3DParticleEmitter.h"
#include "ee/EEE3DMultiEffect.h"
#include "ee/EEEDamagedEffect.h"
#include "ee/EEE3DTeleport.h"
#include "ee/EEE3DCommandConfirmation.h"
#include "ee/EEE3DVirus.h"
#include "ee/EEE3DTimeWarp.h"
#include "ee/EEE3DShield.h"
#include "ee/EEE3DScreenFlash.h"
#include "ee/EEE3DEnergyWave.h"
#include "ee/EEE3DTracerBeam.h"
#include "ee/EEE3DTracers.h"
#include "ee/EEE3DCitizenBeam.h"
#include "ee/EEE3DLinearProjectile.h"
#include "ee/EEE3DEarthquake.h"
#include "ee/EEE3DMarchingLine.h"
#include "ee/EEE3DVolcano.h"
#include "ee/EEE3DWaterSplash.h"
#include "ee/EEE3DGoal.h"
#include "ee/EEE3DStorm.h"
#include "ee/EEE3DSnow.h"
#include "ee/EEE3DRain.h"
#include "ee/EEE3DPulseCannonBall.h"
#include "ee/EEE3DParticle.h"

// Art of Conquest's cases of CreateUnitEffect (EXE 0x50562c), CreateEffect (0x506038), CreatePlacedEffect (0x5061e9),
// CreateTransformationEffect (0x5064e6) and Load (0x506978)
static EEEffect* EEMakeUnit3DEnergyWall(EEUnit* inUnit, EEGraphicEffect* inEffect, bool inKeepsUnit, long inTagPoint,
                                        long inGoalIndex, long& ioResult)
{
    if (inUnit && inUnit->mComplexUnit)
        return new EEE3DEnergyWall(inUnit, inEffect, 0x34);
    ioResult = 10;
    return NULL;
}

static EEEffect* EEMakeUnit3DDamageVent(EEUnit* inUnit, EEGraphicEffect* inEffect, bool inKeepsUnit, long inTagPoint,
                                        long inGoalIndex, long& ioResult)
{
    if (inUnit && inUnit->mComplexUnit)
        return new EEE3DDamageVent(inUnit, inEffect);
    ioResult = 10;
    return NULL;
}

static EEEffect* EEMakeUnit3DEnergyWave(EEUnit* inUnit, EEGraphicEffect* inEffect, bool inKeepsUnit, long inTagPoint,
                                        long inGoalIndex, long& ioResult)
{
    if (inUnit && inUnit->mComplexUnit)
        return new EEE3DEnergyWave(inUnit, inEffect);
    ioResult = 10;
    return NULL;
}

static EEEffect* EEMakeUnit3DScreenFlash(EEUnit* inUnit, EEGraphicEffect* inEffect, bool inKeepsUnit, long inTagPoint,
                                         long inGoalIndex, long& ioResult)
{
    if (inUnit && inUnit->mComplexUnit)
        return new EEE3DScreenFlash(inUnit, inEffect);
    ioResult = 10;
    return NULL;
}

static EEEffect* EEMakePoint3DCitizenBeam(EEUnit* inUnit, GE3DPoint& inLocation, EEGraphicEffect* inEffect,
                                          long inUnknown, long& ioResult)
{
    if (inUnit && inUnit->mComplexUnit)
        return new EEE3DCitizenBeam(inUnit, inLocation, inEffect, 0x33);
    ioResult = 10;
    return NULL;
}

static EEEffect* EEMakePlaced2DBattlefieldAmbient(GE3DPoint& inLocation, EEGraphicEffect* inEffect)
{
    return new EEE2DBattlefieldAmbient(inLocation, inEffect);
}

static EEEffect* EEMakeTransformation2DBattlefieldAmbient(const GETransformation& inTransformation,
                                                          EEGraphicEffect* inEffect)
{
    return new EEE2DBattlefieldAmbient(inTransformation, inEffect);
}

static EEEffect* EEMakeSaved2DBattlefieldAmbient()
{
    return new EEE2DBattlefieldAmbient();
}

static EEEffect* EEMakeSaved3DCitizenBeam()
{
    return new EEE3DCitizenBeam(0x33);
}

static EEEffect* EEMakeSaved3DEnergyWall()
{
    return new EEE3DEnergyWall(0x34);
}

static EEEffect* EEMakeSaved3DDamageVent()
{
    return new EEE3DDamageVent();
}

static EEEffect* EEMakeSaved3DScreenFlash()
{
    return new EEE3DScreenFlash();
}

static EEEffect* EEMakeSaved3DEnergyWave()
{
    return new EEE3DEnergyWave();
}

// Art of Conquest's effects registered as its build starts, with the game's own (a static initialiser: the registries
// are ready before any code runs, ee/EEClassRegistry.h). As a mod, its module registers them from its EEModMain
// (Mod/EEAoCClasses.cpp, which compiles this unit's functions and not this: EE_MOD_NATIVE).
#ifndef EE_MOD_NATIVE
static struct EEEffectManagerClasses {
    EEEffectManagerClasses()
    {
        gUnitEffectClasses.RegisterOwn(0x34, EEMakeUnit3DEnergyWall);
        gUnitEffectClasses.RegisterOwn(0x35, EEMakeUnit3DDamageVent);
        gUnitEffectClasses.RegisterOwn(0x47, EEMakeUnit3DEnergyWave);
        gUnitEffectClasses.RegisterOwn(0x46, EEMakeUnit3DScreenFlash);
        gPointEffectClasses.RegisterOwn(kEffect3DCitizenBeam, EEMakePoint3DCitizenBeam);
        gPlacedEffectClasses.RegisterOwn(0x32, EEMakePlaced2DBattlefieldAmbient);
        gTransformationEffectClasses.RegisterOwn(kEffect2DBattlefieldAmbient,
                                                 EEMakeTransformation2DBattlefieldAmbient);
        gSavedEffectClasses.RegisterOwn(kEffect2DBattlefieldAmbient, EEMakeSaved2DBattlefieldAmbient);
        gSavedEffectClasses.RegisterOwn(kEffect3DCitizenBeam, EEMakeSaved3DCitizenBeam);
        gSavedEffectClasses.RegisterOwn(kEffect3DEnergyWall, EEMakeSaved3DEnergyWall);
        gSavedEffectClasses.RegisterOwn(kEffect3DDamageVent, EEMakeSaved3DDamageVent);
        gSavedEffectClasses.RegisterOwn(kEffect3DScreenFlash, EEMakeSaved3DScreenFlash);
        gSavedEffectClasses.RegisterOwn(kEffect3DEnergyWave, EEMakeSaved3DEnergyWave);
    }
} sEffectManagerClasses;
#endif
