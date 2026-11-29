// Art of Conquest's functions of Empire Earth/Random Map/Random Map Generators/Default/Default.cpp
// (tools/game_switch.py): Art of Conquest's choice of land grower: moons never grow as islands
#include <windows.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/U2DGeometry.h"
#include "lle/U2DFractal.h"
#include "ee/EERandomMap.h"
#include "CMU Map Generator.h"
#include "HMUFractal.h"
#include "Unit10.h"
#include "EEClumps.h"
#include "EELandClumps.h"
#include "EEIslandClumps.h"

EEClumps* CreatePlayerClumps(EERandomMap* ioMap, std::vector<unsigned long>& inSizes, unsigned long inPlayer,
                             unsigned long inCount, float inSpread, unsigned long inTotal);

// FUNCTION: DEFAULT 0x100078c5
// Creates the land grower for one player: island clumps (kept a river apart from other players)
// when the map has a river width and the player is not a moon, else plain land clumps
EEClumps* CreatePlayerClumps(EERandomMap* ioMap, std::vector<unsigned long>& inSizes, unsigned long inPlayer,
                             unsigned long inCount, float inSpread, unsigned long inTotal)
{
    unsigned long theTargetSize = inTotal / inCount;
    if (!ioMap->mPlayers[inPlayer].mIsMoon && ioMap->mRiverWidth != 0)
        return new EEIslandClumps(ioMap, &ioMap->mClaimedTiles, &inSizes, inCount, inSpread, theTargetSize, inPlayer,
                                  ioMap->mPlayers[inPlayer].mIsNeutral);
    return new EELandClumps(ioMap, &ioMap->mClaimedTiles, &inSizes, inCount, inSpread, theTargetSize, inPlayer,
                            ioMap->mPlayers[inPlayer].mIsNeutral);
}
