// EEAoCMod: the Art of Conquest mod's native module, its start (new unit, not in the original game; mod.ini beside
// it, ee/EEModNative.h). tools/build.py builds this folder's units for Empire Earth's exe, into <the build>/mods/Art
// of Conquest/aoc.dll. Art of Conquest's own build compiles of this folder only EECivPowersManager.cpp, the one text
// of the powers table that both compile (its unit list names it): it has everything else in its own text.
//
// What the module registers so far:
//   - Art of Conquest's save layout, first, when the module's build brought the functions that read and write it
//     (EEAoCSaveLayout.cpp); a layout the game refuses (another mod's stands) leaves the mod out, as its saves could
//     not be read back;
//   - the civilization powers table, db\dbcivpowers.dat, read with the game's own tables (ee/EEModTables.h) where
//     Art of Conquest's EEInitializeDatabase reads it, into its manager (ee/EECivPowersManager.h, this folder: the
//     exe knows neither);
//   - the handlers of the powers whose effect sits at one of the game's hooks (EEAoCCivPowers.cpp);
//   - its own classes, each where the game makes its kind: unit classes, a physics model, calamities, graphic
//     effects, attack sub groups and their entries, and its unit triggers' names (EEAoCClasses.cpp, their texts
//     compiled whole from where they are: Classes/).
// Besides this folder's units the module compiles Art of Conquest's text of the game's marked functions (module.build
// beside this unit: the build takes each from src/Art of Conquest, with what it needs, and leaves out, with the
// reason, every one that cannot come yet), which override the game's when the mod runs. The powers' other places are
// in Art of Conquest's versions of the game's functions, and come with them.
#include <windows.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/FSFileSpec.h"

#include "ee/EECivPowersManager.h"
#include "ee/EEModNative.h"
#include "ee/EEModTables.h"

#include "EEAoCMod.h"

// The civilization powers table and its manager (Art of Conquest's own build has it in its Empire Earth.cpp)
EECivPowersManager gCivPowersManager;

// (the variables of the game that only Art of Conquest's build defines are its units': its campaigns' names and
// checksums EEAoCCampaigns.cpp's, the space transports' unload sound its Units/EEUGUnloadTransport.cpp's, which
// Classes/EEUGUnloadTransport.cpp compiles whole)

// db\dbcivpowers.dat read into the powers table (Art of Conquest's EEInitializeDatabase, between the cliff terrain
// table and the civilizations)
static long EEAoCReadCivPowers(FSFileSpec* inFile)
{
    return gCivPowersManager.Load(inFile);
}

// The game's function that gives the unit class table a larger store (ee/EEUnit.h)
void EEGrowUnitClassTable(unsigned long inSize);

// Art of Conquest's unit class table: 871 entries. Its texts' loops over the table run to that number as written
// (EERandomMap::InitializeValues, 0x686d8d, and nine more), while the game's table is as long as the unit table's
// rows and largest unit type ask (848 rows of Art of Conquest's data): shorter, so those loops read past it. And "no
// unit class" is the table's size, in a player's cheat class and in the message that places a cheat unit: a retail Art
// of Conquest player's game sends and expects 871.
static const unsigned long kAoCUnitClassTableSize = 0x367;

// The mod's setting "terrain_as_empire_earth" (config.ini), read once as the mod starts: the ground's textures lie
// as Empire Earth lays them, not mirrored as Art of Conquest lays them (GETerrainMesh::UpdateVisibleTerrain)
bool gAoCTerrainAsEmpireEarth = false;

EE_MOD_EXPORT long EEModMain(const EEModHost* inHost, const EEMod& inMod)
{
    char theSetting[8];
    gAoCTerrainAsEmpireEarth = inHost->mGetSetting(inMod, "terrain_as_empire_earth", theSetting, sizeof(theSetting)) != 0 &&
                               theSetting[0] == '1';
    EEGrowUnitClassTable(kAoCUnitClassTableSize);
    if (!EEAoCRegisterSaveLayout(inHost, inMod))
        return 1;
    EEModRegisterClass(inHost, inMod, gModTableReaders, 0, &EEAoCReadCivPowers, "db\\dbcivpowers.dat");
    EEAoCRegisterCivPowers(inHost, inMod);
    EEAoCRegisterPowersCategory(inHost, inMod);
    EEAoCRegisterClasses(inHost, inMod);
    EEAoCRegisterAirplaneClasses(inHost, inMod);
    EEAoCRegisterEditor(inHost, inMod);
    return 0;
}
