// Art of Conquest's functions of Empire Earth/Random Map/Random Map Generators/Default/EETreeClumps.cpp
// (tools/game_switch.py): Art of Conquest's forest grower, which picks a tree type per tile on planet maps
#include <windows.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/U2DGeometry.h"
#include "ee/EERandomMap.h"
#include "EEClumps.h"
#include "EETreeClumps.h"
#include "CMU Map Generator.h"
#include "Unit12.h"
#include "ee/EERandomMapIDs.h"

// FUNCTION: DEFAULT 0x1000a798
// Plants a tree object of the forest's type (or the tile's band type) on a tile and claims the tile
void EETreeClumps::Claim(long inX, long inY, bool inMark)
{
    EERMObject theObject;
    long theType = this->mTreeType;
    if (theType == -1)
        theType = this->GetMap()->mTreeTypes[((*this->mTiles)[inX][inY] + this->GetMap()->mTerrainBandOffset) % this->GetMap()->mNumTerrainBands];
    theObject.mLocation.SetX((float)inX);
    theObject.mLocation.SetY((float)inY);
    theObject.mKind = kRMObjectTree;
    theObject.mType = theType;
    this->mObjects->push_back(theObject);
    EEClumps::Claim(inX, inY, inMark);
}
