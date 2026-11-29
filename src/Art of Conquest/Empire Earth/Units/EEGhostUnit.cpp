// Art of Conquest's functions of Empire Earth/Units/EEGhostUnit.cpp (tools/game_switch.py): space
// buildings' placement, the land test of a dock's rim, the robotic farm's ghosts
#include <windows.h>
#include <stdio.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/ESChecksum.h"
#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEGraphicObject.h"
#include "ee/EEDataPreLoading.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEWheel.h"
#include "ee/EEGhostUnit.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "lle/GEViewport.h"
#include "ee/EEUnitPicker.h"
#include "ee/EEAEManager.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEUnitUtilities.h"

bool EEIsLandTerrain(long);
bool EEIsSpaceDockSiteOpen(long, long, EEPlayer*);
extern GEViewport gViewport;

// .rdata 0x446dc0: the four facing yaws (docks, robotic farm pieces) (provisional name)
static const float kWallRotations[4] = {0.0f, 3.1415927f, -1.5707964f, 1.5707964f};

// FUNCTION: EXE 0x60370a
// Fills a space building's footprint and heights: placeable when its space dock site is open or every
// inner cell is, with 2+ land rim tiles; then turns it to the space dock yaw or the dock facing
// port: theOffset is a double: the original keeps it on the x87 stack, unrounded
void EEGhostUnit::FillDockSquare()
{
    GE3DPoint thePosition(this->mTransformation);
    EEMap* theMap = gWorld.GetMap();
    long theType = this->mUnitClass->GetUnitType();
    double theOffset = this->GetFootprintOffset();
    float theYaw = 0.0f;
    long theBorder = 0;
    long theInterior = 0;
    long theWater = 0;
    bool theValid = true;
    long theLeft = (long)((float)this->mTileX - theOffset);
    long theBottom = (long)((float)this->mTileY - theOffset);
    long theRight = (long)((float)this->mTileX + theOffset);
    long theTop = (long)((float)this->mTileY + theOffset);
    if (this->mUnitClass->GetUnitType() == kUnitTypeSpaceDock) {
        theValid = EEIsSpaceDockSiteOpen(this->mTileX, this->mTileY, this->mPlayer);
        if (!theValid)
            theBorder = 0;
        else {
            theBorder = 2;
            for (long i = theLeft + 1; i < theRight; i++)
                for (long j = theBottom + 1; j < theTop; j++)
                    this->mFootprint[i - theLeft - 1][j - theBottom - 1] = true;
        }
    } else {
        for (long x = theLeft; x <= theRight; x++) {
            for (long y = theBottom; y <= theTop; y++) {
                EETile* theTile = theMap->GetTile(x, y);
                if (theTile == NULL || theTile->mTerrainType == kTerrainDeepWater || theTile->mTerrainType == kTerrainShallowWater || theTile->mTerrainType == kTerrainSpace)
                    this->mHeights[(x - theLeft) * 12 + y - theBottom] = 0.0f;
                else
                    this->mHeights[(x - theLeft) * 12 + y - theBottom] = theMap->mTerrainMesh.GetZ(x, y);
                if (x == theLeft || y == theBottom || x == theRight || y == theTop) {
                    if (theTile != NULL) {
                        if (EEIsLandTerrain(theTile->mTerrainType))
                            theBorder++;
                        else if (theTile->mTerrainType == kTerrainSpace)
                            theWater++;
                    }
                } else {
                    bool theCell = false;
                    if (theTile != NULL) {
                        theCell = EECanPlace(this->mPlayer, theType, &thePosition, x, y, 0, 0);
                        if (EEIsLandTerrain(theTile->mTerrainType))
                            theInterior++;
                    }
                    this->mFootprint[x - theLeft - 1][y - theBottom - 1] = theCell;
                    if (!theCell)
                        theValid = false;
                }
            }
        }
    }
    if (theValid) {
        if (this->mUnitClass->GetUnitType() != kUnitTypeSpaceDock)
            theYaw = kWallRotations[EEGetDockFacing(this->mTileX, this->mTileY)];
        else
            theYaw = EEGetSpaceDockYaw(this->mTileX, this->mTileY, this->mUnitClass->GetTileSize());
    }
    if (theBorder < 2) {
        for (long a = theLeft + 1; a < theRight; a++)
            for (long b = theBottom + 1; b < theTop; b++)
                this->mFootprint[a - theLeft - 1][b - theBottom - 1] = false;
    }
    this->mCanPlace = theValid && theBorder >= 2;
    if (this->mCanPlace)
        this->mTransformation.SetOrientationYPR(theYaw, 0.0f, 0.0f);
}

// FUNCTION: EXE 0x603dd6
// Fills the ghost's footprint and heights and whether it can be placed; mining, dock, space, volcano have variants
void EEGhostUnit::FillSquare()
{
    GE3DPoint thePosition(this->mTransformation);
    EEMap* theMap = gWorld.GetMap();
    long theType = this->mUnitClass->GetUnitType();
    bool theValid = true;
    if (this->mUnitClass->mCategory == kUnitCategoryMiningBuilding)
        this->UpdateFootprint();
    else if (theType == kUnitTypeDock || theType == kUnitTypeNavyYard)
        this->FillRimSquare();
    else if (theType == kUnitTypeSpaceDock || theType == kUnitTypeSpaceTurret || theType == kUnitTypeOrbitalSpaceStation)
        this->FillDockSquare();
    else if (theType == kUnitTypeVolcano)
        this->FillVolcanoSquare();
    else {
        long theSize = this->mUnitClass->GetTileSize();
        long theLeft;
        long theBottom;
        if (theSize <= 1) {
            theLeft = this->mTileX;
            theBottom = this->mTileY;
            theSize = 1;
        } else {
            long theHalf = (long)(theSize * 0.5f);
            theLeft = this->mTileX - theHalf;
            theBottom = this->mTileY - theHalf;
        }
        long theTop = theBottom + theSize;
        long theRight = theLeft + theSize;
        for (long x = theLeft; x <= theRight; x++) {
            for (long y = theBottom; y <= theTop; y++) {
                EETile* theTile = theMap->GetTile(x, y);
                bool theCell;
                if (theTile != NULL) {
                    theCell = EECanPlace(this->mPlayer, theType, &thePosition, x, y, 0, 0);
                    if (theTile->mTerrainType == kTerrainDeepWater || theTile->mTerrainType == kTerrainShallowWater)
                        this->mHeights[(x - theLeft) * 12 + y - theBottom] = 0.0f;
                    else
                        this->mHeights[(x - theLeft) * 12 + y - theBottom] = theMap->mTerrainMesh.GetZ(x, y);
                } else {
                    theCell = false;
                    this->mHeights[(x - theLeft) * 12 + y - theBottom] = 0.0f;
                }
                this->mFootprint[x - theLeft][y - theBottom] = theCell;
                if (x < theRight && y < theTop && !theCell)
                    theValid = false;
            }
        }
        this->mCanPlace = theValid;
    }
}

// FUNCTION: EXE 0x604278
// Replaces the placement ghosts with a unit's ghost, plus 3 runway ghosts for an airport (0x42) and the
// farm ghosts around a granary unless it is being moved
void EEGhostUnit::Create(const GE2DPoint& inLocation, long inUnitType, EEPlayer* inPlayer, float inRotation,
                         bool inIsMove)
{
    EEUnitClass* theClass = gUnitClassTable[inUnitType];
    EEUnitClass* theWallClass = gUnitClassTable[kUnitTypeAirportRunway];
    ::gWorld.mGhostUnitsLock->Enter();
    ::gWorld.ClearGhostUnits();
    EEGhostUnit* theGhost = new EEGhostUnit(theClass->GetUnitType(), inPlayer, false);
    theGhost->mTransformation.SetOrientationYPR(theClass->mMaxAngularVelocity == 0.0f ? 0.0f : inRotation, 0.0f, 0.0f);
    ::gWorld.AddGhostUnit(theGhost);
    if (inUnitType == 0x42) {
        for (long i = 0; i < 3; i++) {
            theGhost = new EEGhostUnit(theWallClass->GetUnitType(), inPlayer, false);
            theGhost->mTransformation.SetOrientationYPR(theWallClass->mMaxAngularVelocity == 0.0f ? 0.0f : inRotation, 0.0f, 0.0f);
            ::gWorld.AddGhostUnit(theGhost);
        }
    }
    if ((theClass->GetUnitType() == kUnitTypeGranaryImproved || theClass->GetUnitType() == kUnitTypeGranary) && !inIsMove) {
        EEUnitClass* thePieceClass = gUnitClassTable[EEGetFarmType(inPlayer)];
        long theSize = theClass->GetTileSize();
        long theCount = max(theSize, 3) * max(theSize, 3) - 1;
        for (long i = 0; i < theCount; i++) {
            theGhost = new EEGhostUnit(thePieceClass->GetUnitType(), inPlayer, false);
            theGhost->mTransformation.SetOrientationYPR(thePieceClass->mMaxAngularVelocity == 0.0f ? 0.0f : inRotation, 0.0f, 0.0f);
            if (thePieceClass->GetUnitType() == kUnitTypeRoboticFarm) {
                bool theFlag = false;
                long thePiece = EEGetWallPiecePart(i >= 4 ? i + 1 : i, &theFlag);
                if (theFlag)
                    theGhost->SetAnimation(0xb);
                float theYaw = kWallRotations[thePiece];
                theGhost->mTransformation.SetOrientationYPR(theYaw, 0.0f, 0.0f);
            }
            ::gWorld.AddGhostUnit(theGhost);
        }
    }
    if (theClass->mCategory == kUnitCategoryMiningBuilding)
        theGhost->mUnitSet = theClass->mOverlapUnitSet;
    gGhostUnitsChanged = false;
    ::gWorld.mGhostUnitsLock->Leave();
}

// FUNCTION: EXE 0x604208
// Resets the ghost to an empty, unplaceable one at the origin
void EEGhostUnit::Reset()
{
    this->mTransformation.SetX(0.0f);
    this->mTransformation.SetY(0.0f);
    this->mTransformation.SetZ(0.0f);
    this->mCanPlace = false;
    this->mPlayer = NULL;
    this->mTileX = 0;
    this->mTileY = 0;
    this->mUnitClass = NULL;
    this->mFrame = 0;
    this->mAnimation = 7;
    this->mNoMedia = false;
    memset(this->mFootprint, 0, sizeof(this->mFootprint));
    memset(this->mHeights, 0, sizeof(this->mHeights));
}
