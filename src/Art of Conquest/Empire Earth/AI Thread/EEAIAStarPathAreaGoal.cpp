// Art of Conquest's functions of Empire Earth/AI Thread/EEAIAStarPathAreaGoal.cpp (the switch between the two games:
// tools/game_switch.py): the path area fill knows space tiles, space regions and surface regions
#include <windows.h>
#include <string.h>
#include <vector>
#include <set>
#include <map>
#include <math.h>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GE3DLine.h"
#include "lle/GEViewport.h"
#include "lle/GETransformation.h"
#include "lle/GEPhysicalModel.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFile.h"
#include "lle/U2DPoint.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEAreaUtilities.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEAIAStarFastStorage.h"
#include "ee/EEAIAStarTerrainStorage.h"
#include "ee/EEAIAStarPathAreaStorage.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIForest.h"
#include "ee/EEAIPathArea.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIAStarGoalBase.h"
#include "ee/EEAIAStarPathAreaGoal.h"
#include "ee/EEAIAStarMachine.h"

// EEAIContinentManager.cpp's inline (out of line here: 0x29ced)
long EEAIHasResourceUnit(EETile* inTile);

// the manager's per-tile value (its grid, or GetTileFlag while the grid is not built) (provisional name)
inline long EEAIGetTileValue(long inX, long inY)
{
    if (gContinentManager.mTileValues)
        return gContinentManager.mTileValues[gContinentManager.mWidth * inX + inY];
    return gContinentManager.GetTileFlag(inX, inY);
}

// EEAIContinent's inline kind-id adders (COMDATs 0x1887f..0x189a2 after AssignKindIDs)
inline void EEAIContinent::AddIDBC(unsigned short inID)
{
    if (std::find(this->mIDsBC.begin(), this->mIDsBC.end(), inID) == this->mIDsBC.end())
        this->mIDsBC.push_back(inID);
}

inline void EEAIContinent::AddIDCC(unsigned short inID)
{
    if (std::find(this->mIDsCC.begin(), this->mIDsCC.end(), inID) == this->mIDsCC.end())
        this->mIDsCC.push_back(inID);
}

// NEAR: the original keeps the result in bl; ours spills it to the frame.
// FUNCTION: EXE 0x4176c7
// Tests whether a tile belongs to the current kind (land, water, cliff, space, map edge); kind 0 picks the kind
// from the first tile. Water and space tiles under units pass only for working docks/navy yards or space docks
bool EEAIAStarPathAreaGoal::ClassifyTile(EETile* inTile, EEMap* inMap, long inX, long inY, unsigned char* ioKind,
                                         bool inShallowsAreWater)
{
    bool theResult = false;
    if (inTile) {
        switch (*ioKind) {
        case 0:
            switch (inTile->mTerrainType) {
            case kTerrainDeepWater:
                *ioKind = this->mMode != kAIPathNonSpace ? 2 : 1;
                break;
            case kTerrainCliff:
                *ioKind = 3;
                break;
            case kTerrainShallowWater:
                if (this->mMode != kAIPathNonSpace)
                    *ioKind = inShallowsAreWater ? 2 : 1;
                else
                    *ioKind = 1;
                break;
            case kTerrainSpace:
                *ioKind = 4;
                break;
            default:
                *ioKind = 1;
                break;
            }
            if (inMap->IsEdgeTile(inX, inY))
                *ioKind = 5;
            theResult = true;
            break;
        case 1:
            if (this->mMode == kAIPathNonSpace) {
                if (inTile->mTerrainType != kTerrainSpace && !inMap->IsEdgeTile(inX, inY))
                    theResult = true;
                else
                    theResult = false;
            } else if (inTile->mTerrainType != kTerrainDeepWater && inTile->mTerrainType != kTerrainCliff && inTile->mTerrainType != kTerrainSpace &&
                       !inMap->IsEdgeTile(inX, inY))
                theResult = !EEAIHasResourceUnit(inTile);
            else
                theResult = false;
            break;
        case 2:
            if ((inTile->mTerrainType == kTerrainDeepWater || inTile->mTerrainType == kTerrainShallowWater) && !inMap->IsEdgeTile(inX, inY)) {
                theResult = true;
                if (inTile->mTerrainType == kTerrainShallowWater && inTile->mUnits) {
                    EETileLocation theTile(inX, inY);
                    EEAIPathArea* theArea = gContinentManager.GetPathAreaAt(theTile);
                    if (theArea && theArea->mKind != kAITileWater) {
                        if (theArea->mKind <= kAITileMapEdge)
                            theResult = false;
                        else if (theArea->mKind > kAITileNearShore) {
                            if (theArea->mKind == kAITileUnitObstacle) {
                                theResult = false;
                                for (RTSTileUnitNode* theNode = inTile->mUnits; theNode && !theResult;
                                     theNode = theNode->mNext) {
                                    EEUnit* theUnit = theNode->mUnit;
                                    theResult = (theUnit->mUnitClass->mUnitType == kUnitTypeDock ||
                                                 theUnit->mUnitClass->mUnitType == kUnitTypeNavyYard) &&
                                                theUnit->mHitPoints > 0 && !theUnit->IsFoundation();
                                }
                            } else
                                theResult = false;
                        }
                    }
                }
            } else
                theResult = false;
            break;
        case 3:
            theResult = inTile->mTerrainType == kTerrainCliff && !inMap->IsEdgeTile(inX, inY);
            break;
        case 4:
            if (inTile->mTerrainType == kTerrainSpace && !inMap->IsEdgeTile(inX, inY)) {
                theResult = true;
                if (inTile->mUnits) {
                    EETileLocation theTile(inX, inY);
                    EEAIPathArea* theArea = gContinentManager.GetPathAreaAt(theTile);
                    if (theArea) {
                        if (theArea->mKind != kAITileUnitObstacle) {
                            if (theArea->mKind != kAITileSpace)
                                theResult = false;
                        } else {
                            theResult = false;
                            for (RTSTileUnitNode* theNode = inTile->mUnits; theNode && !theResult;
                                 theNode = theNode->mNext) {
                                EEUnit* theUnit = theNode->mUnit;
                                unsigned long theType = theUnit->mUnitClass->mUnitType;
                                theResult = (theType == kUnitTypeSpaceDock || theType == kUnitTypeSpaceTurret || theType == kUnitTypeOrbitalSpaceStation) &&
                                            theUnit->mHitPoints > 0 && !theUnit->IsFoundation();
                            }
                        }
                    }
                }
            } else
                theResult = false;
            break;
        case 5:
            if (inMap->IsEdgeTile(inX, inY))
                theResult = true;
            else
                theResult = false;
            break;
        }
    }
    return theResult;
}

