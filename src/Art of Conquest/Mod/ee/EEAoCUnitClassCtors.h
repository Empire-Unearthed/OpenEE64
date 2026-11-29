// ee/EEAoCUnitClassCtors.h: the ctors of Art of Conquest's own unit classes that its class factory makes (EXE
// 0x6358b1), and of the game's two classes they derive from (new header, not in the original game). They are inline,
// as Art of Conquest's EEUnitClass.cpp defined them: that unit includes this header where it defined them, and its
// mod's native module includes it where it makes the classes (Mod/EEAoCClasses.cpp), so both compile one text of
// each. Requires ee/EEUnit.h (gPhysicsModels), ee/EEUCBuilding.h, ee/EEUCTransport.h and the classes' own headers.
#ifndef EE_EEAOCUNITCLASSCTORS_H
#define EE_EEAOCUNITCLASSCTORS_H

inline EEUCBuilding::EEUCBuilding(EEUnitClassRecord* inRecord, EEPhysicsModel* inModel) : EEUnitClass(1, inRecord, inModel) {}
inline EEUCBuildingPriest::EEUCBuildingPriest(EEUnitClassRecord* inRecord) : EEUCBuilding(inRecord, gPhysicsModels[8]) {}
inline EEUCSpaceBuilding::EEUCSpaceBuilding(EEUnitClassRecord* inRecord) : EEUCBuilding(inRecord, gPhysicsModels[11]) {}
inline EEUCSpaceTransport::EEUCSpaceTransport(EEUnitClassRecord* inRecord) : EEUCTransport(inRecord, 0xb) {}
inline EEUCSpaceship::EEUCSpaceship(EEUnitClassRecord* inRecord) : EEUnitClass(1, inRecord, gPhysicsModels[11]) {}
inline EEUCTransport::EEUCTransport(EEUnitClassRecord* inRecord, int inIndex) : EEUnitClass(1, inRecord, gPhysicsModels[inIndex]) {}

#endif
