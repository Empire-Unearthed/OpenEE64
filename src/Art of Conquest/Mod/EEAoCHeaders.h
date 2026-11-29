// EEAoCHeaders: Art of Conquest's own headers, for the module's units that compile its own classes (new header, not
// in the original game). The module compiles against the exe's headers (the mod's folder first, then the exe's
// include folder); Art of Conquest's headers of the classes only it has are in src/Art of Conquest/include, which
// the module's view has not. Each is named here by the path its units include it by, before they include it, so
// that it is found there: a header of the game's (ee/EEUnit.h ...) is still the exe's, and so is ee/EEUCAirplane.h,
// which Art of Conquest's build replaces whole: only the units of its airplane family take Art of Conquest's, in a
// view of their own (EEAoCAirplaneHeaders.h, which includes this header first).
#ifndef EE_EEAOCHEADERS_H
#define EE_EEAOCHEADERS_H

// The mod's setting "terrain_as_empire_earth" (EEAoCMod.cpp), which the tree's terrain mesh reads
extern bool gAoCTerrainAsEmpireEarth;

#pragma include_alias("ee/EEAEMindControlFunctor.h", "../include/ee/EEAEMindControlFunctor.h")
#pragma include_alias("ee/EECCAEMindControl.h", "../include/ee/EECCAEMindControl.h")
#pragma include_alias("ee/EECCCloaking.h", "../include/ee/EECCCloaking.h")
#pragma include_alias("ee/EECCConscription.h", "../include/ee/EECCConscription.h")
#pragma include_alias("ee/EECCDropObject.h", "../include/ee/EECCDropObject.h")
#pragma include_alias("ee/EECCLineOfSight.h", "../include/ee/EECCLineOfSight.h")
#pragma include_alias("ee/EECCLogicBomb.h", "../include/ee/EECCLogicBomb.h")
#pragma include_alias("ee/EECCMeteorStorm.h", "../include/ee/EECCMeteorStorm.h")
#pragma include_alias("ee/EECCSpecialAttack.h", "../include/ee/EECCSpecialAttack.h")
#pragma include_alias("ee/EECCSpecialLocation.h", "../include/ee/EECCSpecialLocation.h")
#pragma include_alias("ee/EECPASGSpaceFighter.h", "../include/ee/EECPASGSpaceFighter.h")
#pragma include_alias("ee/EECPASGSpaceTransport.h", "../include/ee/EECPASGSpaceTransport.h")
#pragma include_alias("ee/EECPASGSpaceship.h", "../include/ee/EECPASGSpaceship.h")
#pragma include_alias("ee/EECPASpaceshipTargetFilter.h", "../include/ee/EECPASpaceshipTargetFilter.h")
#pragma include_alias("ee/EECPASGUSpace.h", "../include/ee/EECPASGUSpace.h")
#pragma include_alias("ee/EECPASGUSpaceCarrier.h", "../include/ee/EECPASGUSpaceCarrier.h")
#pragma include_alias("ee/EEE2DBattlefieldAmbient.h", "../include/ee/EEE2DBattlefieldAmbient.h")
#pragma include_alias("ee/EEE3DCitizenBeam.h", "../include/ee/EEE3DCitizenBeam.h")
#pragma include_alias("ee/EEE3DDamageVent.h", "../include/ee/EEE3DDamageVent.h")
#pragma include_alias("ee/EEE3DEnergyWall.h", "../include/ee/EEE3DEnergyWall.h")
#pragma include_alias("ee/EEE3DEnergyWave.h", "../include/ee/EEE3DEnergyWave.h")
#pragma include_alias("ee/EEE3DScreenFlash.h", "../include/ee/EEE3DScreenFlash.h")
#pragma include_alias("ee/EEMessageAoC.h", "../include/ee/EEMessageAoC.h")
#pragma include_alias("ee/EEPMSpaceship.h", "../include/ee/EEPMSpaceship.h")
#pragma include_alias("ee/EEUCBuildingPriest.h", "../include/ee/EEUCBuildingPriest.h")
#pragma include_alias("ee/EEUCSpaceBuilding.h", "../include/ee/EEUCSpaceBuilding.h")
#pragma include_alias("ee/EEUCSpaceTransport.h", "../include/ee/EEUCSpaceTransport.h")
#pragma include_alias("ee/EEUCSpaceship.h", "../include/ee/EEUCSpaceship.h")

#endif
