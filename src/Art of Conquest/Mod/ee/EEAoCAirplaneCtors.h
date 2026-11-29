// ee/EEAoCAirplaneCtors.h: the ctors of Art of Conquest's airplane family that its class factory makes (EXE
// 0x6358b1): the landable, its airplane, the flying animal and the planet spaceship (new header, not in the original
// game). They are inline, as Art of Conquest's EEUnitClass.cpp defined them: that unit includes this header where it
// defined them, and its mod's native module includes it where it makes the classes (Mod/EEAoCAirplaneClasses.cpp),
// so both compile one text of each. Requires ee/EEUnit.h (gPhysicsModels) and the classes' own headers, Art of
// Conquest's ee/EEUCAirplane.h among them.
#ifndef EE_EEAOCAIRPLANECTORS_H
#define EE_EEAOCAIRPLANECTORS_H

inline EEUCAirAnimal::EEUCAirAnimal(EEUnitClassRecord* inRecord) : EEUCAirplane(inRecord, gPhysicsModels[10]) {}
inline EEUCAirplane::EEUCAirplane(EEUnitClassRecord* inRecord) : EEUCLandable(inRecord, 1) {}
inline EEUCAirplane::EEUCAirplane(EEUnitClassRecord* inRecord, EEPhysicsModel* inModel) : EEUCLandable(inRecord, inModel) {}
inline EEUCLandable::EEUCLandable(EEUnitClassRecord* inRecord, int inIndex) : EEUnitClass(1, inRecord, gPhysicsModels[inIndex]) {}
inline EEUCLandable::EEUCLandable(EEUnitClassRecord* inRecord, EEPhysicsModel* inModel) : EEUnitClass(1, inRecord, inModel) {}
inline EEUCPlanetSpaceship::EEUCPlanetSpaceship(EEUnitClassRecord* inRecord) : EEUCLandable(inRecord, 1) {}

#endif
