// Art of Conquest's functions of Empire Earth/Map/EEMap.cpp (tools/game_switch.py): the map's tile terrain types at
// creation
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include <vector>
#include <utility>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/GETextureSet.h"
#include "lle/GE3DLine.h"
#include "lle/GEViewport.h"
#include "lle/GEPhysicalModel.h"
#include "lle/U2DPoint.h"
#include "lle/U2DRectangle.h"
#include "lle/URandom.h"
#include "lle/FSFile.h"

#include "ee/EETileLocation.h"
#include "ee/EETileCoordinate.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEEffectsTable.h"
#include "ee/EEMiniMap.h"
#include "ee/EEGraphics.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EETerrainColorTable.h"
#include "ee/EEPersistentTag.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
const float kCliffNormalTolerance = 0.075f; // 0x441cfc (UpdateCliffs)

extern EE_DATA long gDefaultTerrain;        // 0x4e86d0 (EETerrainTable.cpp)
extern long gFirstCliffTerrain;             // 0x4e86e8 (EETerrainTable.cpp)
extern EE_DATA bool gSightUpdatesEnabled;           // 0x4c76ec (EEUserInterface.cpp; provisional name)

// FUNCTION: EXE 0x51bf4a
// Builds a new map of the given size: fresh unit and effect region tables, every tile on the base terrain
// (the terrain mesh is assigned to itself, as in the original)
void EEMap::CreateMap(long inWidth, long inHeight, unsigned long inPlayerCount)
{
    GETerrainMesh& theMesh = this->mTerrainMesh;
    this->Create(inWidth, inHeight, inPlayerCount, true);
    delete this->mUnitRegions;
    delete this->mEffectRegions;
    this->mUnitRegions = new RTSRegionTable<EEComplexUnit*>(this, 3);
    this->mEffectRegions = new EEEffectsTable(this, 10);
    theMesh = theMesh;
    unsigned long theCount = this->mSize + 1;
    long theTextureSet = EETerrainTable::Get(this->mU195650)->mTextureSetID;
    long theTerrainType = EETerrainTable::Get(this->mU195650)->mTerrainType;
    unsigned long theColorSet = EETerrainTypeTable::Get(EETerrainTable::Get(this->mU195650)->mColorType)->mColorSetID;
    for (unsigned long x = 0; x < theCount; x++) {
        for (unsigned long y = 0; y < theCount; y++) {
            if (this->mTerrainMesh.GetIsValidPoint(x, y))
                this->mTerrainMesh.SetColorSet(x, y, theColorSet);
            if (!this->mTerrainMesh.GetIsValidTile(x, y))
                continue;
            this->SetTileTerrain(x, y, theTextureSet, false);
            EETileLocation theLocation(x, y);
            this->GetTile(x, y)->SetTerrainType(theTerrainType, theLocation, this);
        }
    }
}
