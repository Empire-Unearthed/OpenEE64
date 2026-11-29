// C:\EEX\Empire Earth\Database\EEDbObject.h (RECONSTRUCTION; file name inferred; provisional names). One
// record of db\dbobjects.dat (RTTI EEDbObject, no base; vtable 0x43e514, one slot: the ??_G 0xd61ce that
// EEDatabase.cpp emits; sizeof 0x7bc from EEDatabase::Load's new). EEDbObject.cpp (0xd61f7..0xd68c7) defines the db
// file name keys (34 init chains) and Load. The ctor and dtor are inline (a UString at +0x7ac, vptr after it).
#ifndef EE_EEDBOBJECT_H
#define EE_EEDBOBJECT_H

#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

class FSFileSpec;

class EEDbObject {
public:
    EEDbObject() {}
    virtual ~EEDbObject() {}

    long Load(FSFileSpec* inFile);          // 0xd689b: the 0x7a8-byte record, read whole

    // DEVIATION (AoC as a mod): Art of Conquest's 0x7a8 bytes in both games (structure); Load reads the game's record
    // into it (sizeof(EEUnitClassRecord): Empire Earth's 0x79c), the bytes after it unread and unused
    char mRecord[0x7a8];                    // +0x004 (ee/EEUnitClassRecord.h)
    UString mName;                          // +0x7ac (not touched by Load)
};

// The db file names (EEDbObject.cpp, in definition order; Empire Earth.cpp reads them). Names are provisional.
extern EE_DATA const UString kDbMusicFile;      // 0x8e7f60
extern EE_DATA const UString kDbObjectsFile;    // 0x8e7f50
extern EE_DATA const UString kDbGraphicsFile;   // 0x8e7f40
extern EE_DATA const UString kDbSoundsFile;     // 0x8e7f30
extern EE_DATA const UString kDbButtonsFile;    // 0x8e7f20
extern EE_DATA const UString kDbTechTreeFile;   // 0x8e7f10
extern EE_DATA const UString kDbEffectsFile;    // 0x8e7f00
extern EE_DATA const UString kDbEventsFile;     // 0x8e7ef0
extern EE_DATA const UString kDbFamilyFile;     // 0x8e7ee0
extern EE_DATA const UString kDbColorTableFile; // 0x8e7ed0
extern EE_DATA const UString kDbAIUnitTargetingFile;   // 0x8e7ec0
extern EE_DATA const UString kDbTerrainFile;    // 0x8e7eb0
extern EE_DATA const UString kDbTerrainColorFile; // 0x8e7ea0
extern EE_DATA const UString kDbTerrainTypeFile; // 0x8e7e90
extern EE_DATA const UString kDbWorldFile;      // 0x8e7e80
extern EE_DATA const UString kDbRandomMapFile;  // 0x8e7e70
extern EE_DATA const UString kDbCivilizationFile; // 0x8e7e60
extern EE_DATA const UString kDbGfxEffectsFile; // 0x8e7e50
extern EE_DATA const UString kDbTerrainGrayTexturesFile; // 0x8e7e40
extern EE_DATA const UString kDbWeaponToHitFile; // 0x8e7e30
extern EE_DATA const UString kDbCalamityFile;   // 0x8e7e20
extern EE_DATA const UString kDbUnitSetFile;    // 0x8e7e10
extern EE_DATA const UString kDbAreaEffectFile; // 0x8e7e00
extern EE_DATA const UString kDbFontsFile;      // 0x8e7df0
extern EE_DATA const UString kDbUpgradeFile;    // 0x8e7de0
extern EE_DATA const UString kDbCPBehaviorFile; // 0x8e7dd0
extern EE_DATA const UString kDbAmbientSoundsFile; // 0x8e7dc0
extern EE_DATA const UString kDbAnimalsFile;    // 0x8e7db0
extern EE_DATA const UString kDbUnitBehaviorFile; // 0x8e7da0
extern EE_DATA const UString kDbStartingResourcesFile; // 0x8e7d90
extern EE_DATA const UString kDbGameVariantFile; // 0x8e7d80
extern EE_DATA const UString kDbPremadeCivsFile; // 0x8e7d70
extern EE_DATA const UString kDbCliffTerrainFile; // 0x8e7d60
extern EE_DATA const UString kDbCivPowersFile;  // 0x8e7d50

#endif
