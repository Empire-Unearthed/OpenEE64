// Art of Conquest's functions of Empire Earth/Random Map/Random Map Generators/Default/Unit11.cpp
// (tools/game_switch.py): Art of Conquest's tile queries, which read the land owner from the low 15 bits of a tile
#include <windows.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/U2DGeometry.h"
#include "Unit11.h"

// FUNCTION: DEFAULT 0x1001581c
// Meant to tell whether a land tile borders an empty one; tests the centre again instead, so it
// always returns false (original bug)
bool Unit11_1581c(const std::vector<std::vector<unsigned long> >& inTiles, unsigned long inX, unsigned long inY)
{
    long theLast = inX + 1;
    unsigned long theSize = inTiles.size();
    bool theResult = false;
    if (inX < theSize && inY < theSize && (inTiles[inX][inY] & 0x7fff) != 0)
        for (long i = inX - 1; !theResult && i <= theLast; i++)
            for (long j = inY - 1; !theResult && j <= (long)(inY + 1); j++)
                if ((unsigned long)i < theSize && (unsigned long)j < theSize)
                    theResult = (inTiles[inX][inY] & 0x7fff) == 0;   // sic: tests the centre, not (i, j)
    return theResult;
}
