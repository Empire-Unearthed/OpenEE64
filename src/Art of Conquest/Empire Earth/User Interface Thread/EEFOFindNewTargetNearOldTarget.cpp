// Art of Conquest's functions of Empire Earth/User Interface Thread/EEFOFindNewTargetNearOldTarget.cpp
// (tools/game_switch.py): space, the robotic farm, the building priest, the units' own line of sight and terrain
// rules, conversion with its upgrades, the docks' ship placement
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <typeinfo>
#include <vector>
#include <map>
#include <deque>
#include <algorithm>
#include <functional>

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
#include "lle/GEBoundingBox.h"
#include "lle/GEModel.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFile.h"
#include "lle/SESoundManager.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "lle/U2DPoint.h"
#include "lle/U2DRectangle.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/UResourceFile.h"
#include "lle/USingleton.h"
#include "lle/UReferenceCounter.h"
#include "lle/LowLevelEngineCore.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "GEWindow.h"
#include "lle/GEScreen.h"
#include "lle/GEVertexArray.h"
#include "lle/GERasterizer.h"
#include "lle/GERhombus.h"
#include "lle/UIControl.h"
#include "lle/UIEvent.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"

#include "ee/EmpireEarth.h"
#include "ee/EEMathInline.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EETileCoordinate.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/EEPhysics.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicObject.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEAirTrafficControl.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEAIAStarFastStorage.h"
#include "ee/EEAIAStarBoundedStorage.h"
#include "ee/EEAIAStarGraphStorage.h"
#include "ee/EEAIAStarGoalBase.h"
#include "ee/EEAIAStarGraphGoalBase.h"
#include "ee/EEAIPathGoalModifierBase.h"
#include "ee/EEAIBoundedPathGoalModifierBase.h"
#include "ee/EEAIAStarPathfindingGoalBase.h"
#include "ee/EEAIAStarBoundedPathGoal.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EEAIAStarPathGraphGoal.h"
#include "ee/EEAIPathSector.h"
#include "ee/EEAIPathSubSector.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIPathArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIPathGoalModifiers.h"
#include "ee/EEPathManager.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUGGather.h"
#include "ee/EEUGBuildRepair.h"
#include "ee/EEUGCastCalamity.h"
#include "ee/EECalamityManager.h"
#include "ee/EECalamityClass.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEUCAmbient.h"
#include "ee/EEUCTransport.h"
#include "ee/EEUCLandable.h"
#include "ee/EEUCSpaceship.h"
#include "ee/EEUCAirplane.h"
#include "ee/EEDebugTrace.h"
#include "ee/EEGameVariant.h"
#include "ee/EERandomMapClass.h"
#include "ee/EEGhostUnit.h"
#include "ee/EECivilizationManager.h"
#include "ee/EEUnitSetManager.h"
#include "ee/UReferenceContainer.h"
#include "ee/EEAreaEffectTemplate.h"
#include "ee/EEAreaEffect.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEDoppelgangerManager.h"
#include "ee/EEEffectManager.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEMessage.h"
#include "ee/EECommunications.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEFOFindNewTargetNearOldTarget.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EEUIFSEMainGroup.h"
#include "ee/EESEUnit.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EEFOLocationScreenBase.h"
#include "ee/EEAIUnitTargetingTable.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEAutoPathRequest.h"
#include "ee/EEMapDimensions.h"
#include "ee/EECivPowersManager.h"
#include "ee/EEAIRandom.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUnitCollector.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA GEViewport gViewport;        // 0x5308f0 (Empire Earth.cpp)
extern EE_DATA EEToHitTable gToHitTable;           // 0x5318e8 (as EECPAttackSubGroupUnit.cpp declares it)

extern EE_DATA GEViewport gViewport;        // 0x5308f0 (Empire Earth.cpp)
extern EE_DATA EEToHitTable gToHitTable;           // 0x5318e8 (as EECPAttackSubGroupUnit.cpp declares it)

// The unit's named float constants (.rdata 0x449b54..0x449ba0, around the vtable 0x449ba8) (provisional names)
static const float kUUPanDeadZone = 0.25f;       // 0x449b54
static const float kUUEdgeFalloff = 0.25f;       // 0x449b58 (the off-screen falloff distance) (provisional name)
static const float kUUNearSquared = 25.0f;       // 0x449b60
static const float kUUBehindLimit = 4.0f;        // 0x449b5c
static const float kUUFarStart = 27.0f;          // 0x449b98
static const float kUUFarEnd = 35.0f;            // 0x449b9c
static const float kUUFarScale = 0.125f;         // 0x449ba0
static const float kUUSectorLow = -0.39269909f;  // 0x449bb8 (-pi/8)
static const float kUUSectorScale = 1.2732395f;  // 0x449bbc (4/pi)
static const float kUUSectorHigh = 0.39269909f;  // 0x449bc0 (pi/8)
static const float kUUDropDistance = 20.0f;      // 0x449b50
static const float kUUContactMargin = 1.42f;     // 0x449b7c
static const float kUUWorkReach = 1.5f;          // 0x449b80
static const float kUUGatherReach = 1.42f;       // 0x449b84
static const float kUUMinimumFacing = 0.1f;      // 0x449b64
static const float kUUTwoOverPi = 0.63661975f;   // 0x449bc4
static const float kUUNoPath = 10000.0f;         // 0x449b4c
static const float kUUWallYaw10 = 5.4977875f;    // 0x449bc8
static const float kUUWallYaw9 = 3.926991f;      // 0x449bcc
static const float kUUWallYaw8 = 4.712389f;      // 0x449bd0
static const float kUUClearance = 0.1f;          // 0x449b78
static const float kUUYawNudge = 0.0174f;        // 0x449b68 (0x24286a: about one degree)
static const float kUUSearchTurns = 5.0f;        // 0x449b6c
static const float kUUCheckReach = 2.5f;         // 0x449b70
static const float kUUWidthFactor = 0.5f;        // 0x449b74
static const float kUUFacingStep = 0.2617994f;   // 0x449bb4 (pi/12)

// The original calls RTSTile::GetVisibility out of line through a helper level (0x2035cf at both sites) (provisional name)
inline unsigned long EEPieceVisibility(EEUnit* inUnit, EEPlayer* inPlayer) { return inUnit->mTile->GetVisibility(inPlayer->GetPlayerID()); }
// 0x250806 (an inline COMDAT after the range): the units in inArea's unit regions that inScreen passes (+0x08), sorted
// and made unique when a unit of a class bigger than one region was among them and inUnique; their number (inferred)
// name (the screen twin of ee/EEUnitCollector.h's EEGetUnitsInRectangle)
inline long EEUUGetUnitsInArea(const U2DRectangle<long>& inArea, std::vector<EEUnit*>& outUnits,
                               EEFOFindNewTargetScreenBase* inScreen, bool inUnique)
{
    U2DRectangle<long> theRegions = gWorld.mMap->mUnitRegions->GetRegions(inArea);
    RTSRegionTable<EEComplexUnit*>* theTable = gWorld.mMap->mUnitRegions;
    U2DPoint<long> theEndX = theRegions.GetBottomRight();
    U2DPoint<long> theEndY = theRegions.GetBottomRight();
    bool theMultiple = false;
    U2DPoint<long> theStart = theRegions.GetTopLeft();
    for (long x = theStart.mX; x <= theEndX.mX; x++) {
        U2DPoint<long> theRowStart = theRegions.GetTopLeft();
        for (long y = theRowStart.mY; y <= theEndY.mY; y++) {
            std::vector<EEComplexUnit*>* theRegion = theTable->GetRegion(x, y);
            if (!theRegion)
                continue;
            for (long i = theRegion->size() - 1; i >= 0; i--) {
                EEComplexUnit* theUnit = (*theRegion)[i];
                if (!inArea.Contains(theUnit->GetTileX(), theUnit->GetTileY()) ||
                    !inScreen->Virtual08(theUnit))
                    continue;
                if (theUnit->mUnitClass->mTileSize > 1)
                    theMultiple = true;
                outUnits.push_back(theUnit);
            }
        }
    }
    if (inUnique && theMultiple)
        EESortUnique(outUnits, EEUUUnitIDLess(), EEUUUnitIDEqual());
    return outUnits.size();
}

// The target search of 0x243d43 (ctor 0x243e0a out of line right after its first user; the tile searches 0x24fcd1 /
// 0x2503d7 call its filter 0x24ffca and its scoring 0x25000c, both inline COMDATs; sizeof >= 0x70; the implicit dtor
// frees mScratch) (provisional names; moved here from ee/EEUnitUtilities.h: only this unit uses it)
struct EEUUTargetSearch {
    EEUUTargetSearch(EEComplexUnit* inUnit, long inX, long inY, float inScale);
    bool IsCandidate(EEComplexUnit* inTarget);  // 0x24ffca: an enemy's live unit (and not an unprotected +0x347 one)
    bool Score(EEComplexUnit* inTarget);    // 0x25000c (inline below; always false)
    std::vector<EEComplexUnit*> mScratch;   // +0x00 (the large units already scored)
    float mCenterX;                         // +0x10 (inX + 0.5)
    float mCenterY;                         // +0x14
    EEUnit* mBest;                          // +0x18 the result
    EEComplexUnit* mUnit;                   // +0x1c
    EEPlayer* mPlayer;                      // +0x20
    EEUnitClassUpgrade* mStats;             // +0x24
    float mReach;                           // +0x28 (GetLineOfSight)
    float mMaxVelocity;                     // +0x2c
    float mRange;                           // +0x30 (mStats->mF9C)
    float mScaledRange;                     // +0x34
    float mScaledRangeSquared;              // +0x38
    float mMinRangeSquared;                 // +0x3c (the class's mMinRange squared)
    float mOuterSquared;                    // +0x40
    float mReachSquared;                    // +0x44
    long mCategory;                         // +0x48
    long mAmmoType;                         // +0x4c (the class's mPreviousPart)
    long mMode;                             // +0x50 (0: +0x318 class, 1, 2: range beyond reach)
    unsigned long mPlayerID;                // +0x54
    long mAttack;                           // +0x58 (mStats->mFD8 rounded)
    long mX;                                // +0x5c
    long mY;                                // +0x60
    long mRoundedReach;                     // +0x64 (mScaledRange rounded)
    long mBestScore;                        // +0x68 (-100000)
    bool mIsImmobile;                       // +0x6c (mFAC == 0)
    bool mIsDone;                           // +0x6d (done)
    bool mIsDisabled;                       // +0x6e (the unit's mIsDisabled)
};

void EEGetSubTileSteps(float inSize, long inLength, long inDX, long inDY, bool inSquare, float* outStartX,
                float* outStartY, float* outStepX, float* outStepY, long* outCount);

// This TU's own sort-and-unique keys (its family 0x24fc86..0x2543ad expands both): highest unit id first, then the
// repeats of one id dropped (the original's _Unguarded_insert 0x2533e5 stops on `jbe`) (provisional names)
struct EEUUUnitIDGreater {
    bool operator()(EEUnit* inFirst, EEUnit* inSecond) const { return inFirst->mUnitID > inSecond->mUnitID; }
};
struct EEUUUnitIDSame {
    bool operator()(EEUnit* inFirst, EEUnit* inSecond) const { return inFirst->mUnitID == inSecond->mUnitID; }
};

// The tiles of a vector that are among mTiles (0x24286a's remove_if: find_if 0x25125c, operator() 0x251282 out of
// line) (provisional name)
struct EEUUTileAmong {
    EEUUTileAmong(std::vector<U2DPoint<long> >& inTiles) : mTiles(inTiles) {}
    bool operator()(const U2DPoint<long>& inTile) const
        { return std::find(this->mTiles.begin(), this->mTiles.end(), inTile) != this->mTiles.end(); }
    std::vector<U2DPoint<long> >& mTiles;
};

// EEUUAngleLess::operator() (ee/EEUnitUtilities.h): inline, expanded into the std::sort COMDATs (_Insertion_sort_1
// 0x25201f, _Unguarded_insert 0x2522ba call EEGetUnitAngle twice; there is no out-of-line operator())
inline bool EEUUAngleLess::operator()(EEUnit* inFirst, EEUnit* inSecond) const
{
    // port: the first angle is spilled as a float across the second call; the second is compared unrounded
    return (float)EEGetUnitAngle(this->mUnit, inFirst) < EEGetUnitAngle(this->mUnit, inSecond);
}

// FUNCTION: EXE 0x63ebb2
// Builds a wall line for a player: a new piece (paid foundation or finished) on every free tile, existing
// pieces reshaped and joined
// The wall of class inClass from inStart to inEnd for inPlayer: a new piece on every free tile of the line (paid for
// and started as a foundation when inArg5), the existing pieces re-joined; the new pieces go to outPieces
void EEPlanWall(GE2DPoint inStart, GE2DPoint inEnd, EEUnitClass* inClass, EEPlayer* inPlayer, bool inAsFoundation, bool inSkipPlayerChecks,
                std::vector<EEUnit*>& outPieces)
{
    unsigned long i;
    long theX;
    long theY;
    EEUnit* thePiece;
    EEComplexUnit* theComplex;
    long theRaised;
    std::vector<EETileCoordinate> theTiles;
    std::vector<EETileCoordinate> theLine;
    std::vector<long> theCorners;
    std::vector<EEComplexUnit*> theExisting;
    std::vector<EETileCoordinate> thePlaced;
    std::vector<long> theUnused;
    EEGetWallLineXY(inStart, inEnd, theLine);

    EEExtendWallLine(theLine, inPlayer, inClass, theTiles);
    EEPickWallPieces(theTiles, theCorners, ::gWorld.GetMap());
    for (i = 0; i < theTiles.size(); i++) {
        theX = theTiles[i].GetX();
        theY = theTiles[i].GetY();
        if ((!inAsFoundation || inPlayer->CanProduce(inClass->GetTechnology(), 0x20, 1, true, 3, NULL))
            && EECanPlaceOnTile(inPlayer, inClass->GetUnitType(), theX, theY, inSkipPlayerChecks, 0)) {
            thePiece = inClass->CreateUnit(theX, theY, inPlayer->GetPlayerID(), inAsFoundation, NULL);
            theComplex = thePiece->GetComplexUnit();
            ::gWorld.GetMap()->GetTile(theX, theY);
            EETileCoordinate theTile;
            theTile.mX = theX;
            theTile.mY = theY;
            thePlaced.push_back(theTile);
            theRaised = ::gWorld.GetMap()->GetNumRaisedCorners(theX, theY);
            EEShapeWall(theComplex, theCorners[i], theRaised);
            if (inAsFoundation) {
                thePiece->SetHitPoints(1);
                if (EEPieceVisibility(thePiece, inPlayer) > 0
                    && EEPieceVisibility(thePiece, inPlayer) <= 1)
                    gDoppelgangerManager.AddForUnseenUnit(static_cast<EEComplexUnit*>(thePiece));
                inPlayer->Pay(inPlayer->GetTechTree()->Get(inClass->GetTechnology()), 0x20, 1.0f);
                if (theComplex->mUnitClass->mIsWall && !theComplex->mUnitClass->mIsTower)
                    theComplex->GetPlayer()->AddConstructionSite(theComplex);
            } else {
                thePiece->SetHitPoints(thePiece->GetStats()->mMaxHitPoints);
                theComplex->SetBuilt(1, 0, 1);
                if (theComplex->mUnitClass->GetUnitType() == kUnitTypeWallSpace && inPlayer->GetTechTree()->Get(kTechWallSpace)->GetIsAvailable())
                    EECreateSpaceWallEnergyWall(theComplex);
            }
            if (theComplex->mIsPaidFor != true)
                theComplex->mIsPaidFor = true;
            outPieces.push_back(thePiece);
        } else if (::gWorld.GetMap()->GetTile(theX, theY) != NULL) {
            theRaised = ::gWorld.GetMap()->GetNumRaisedCorners(theX, theY);
            thePiece = EEGetWallAt(theTiles[i], inPlayer, inClass->GetUnitType());
            if (thePiece != NULL) {
                theComplex = thePiece->GetComplexUnit();
                EEShapeWall(theComplex, theCorners[i], theRaised);
                if (thePiece->GetHitPoints() > 0 && thePiece->GetPlayer() == inPlayer && thePiece->mUnitClass->mIsWall
                    && thePiece->mUnitClass->GetCategory() != kUnitCategoryGate && theComplex != NULL && theComplex->GetAnimation() != 0xb)
                    theExisting.push_back(theComplex);
            }
        }
    }
    EEMakeWallJunctions(theExisting, thePlaced, inPlayer, ::gWorld.GetMap());
}

// FUNCTION: EXE 0x640ddb
// Finds a free spot for a unit on a tile, stepping in from a neighbour; false when every step collides
// A free location for a unit of inClass on tile (inToX, inToY), stepping in from (inX, inY) (the steps of 0x23f697);
// false when every step collides with a unit on the tile (or with the unit's active group's spots)
// port: theDistance, theReach are doubles: the original keeps them on the x87 stack, unrounded
bool EEFindPlaceOnTile(EEComplexUnit* inUnit, EEUnitClass* inClass, long inX, long inY, long inSize, long inToX, long inToY,
                long inSquare, GE3DPoint* outLocation)
{
    GE3DPoint thePosition;
    std::vector<EEUnit*> theUnits;
    float theStepX = 0.0f;
    bool theFound = false;
    long theCount = 0;
    float theStepY = 0.0f;
    float theStartX = 0.0f;
    float theStartY = 0.0f;
    if (inClass == NULL)
        inClass = inUnit->mUnitClass;
    float theSize = inClass->mInnerCollisionSphere;
    float theClamped = theSize;
    if (1.0f < theClamped)
        theClamped = 1.0f;
    EEGetUnitsOnTile(inToX, inToY, theUnits);
    long theNumUnits = theUnits.size();
    EEGetSubTileSteps(theClamped, inSize, inToX - inX, inToY - inY, inSquare != 0, &theStartX, &theStartY, &theStepX,
               &theStepY, &theCount);
    float theX = theStartX;
    float theY = theStartY;
    for (long i = 0; theCount > i && !theFound; i++) {
        theFound = true;
        outLocation->SetX((float)(unsigned long)inToX + theX);
        outLocation->SetY((float)(unsigned long)inToY + theY);
        for (long j = 0; j < theNumUnits && theFound; j++) {
            EEUnit* theUnit = theUnits[j];
            EEUnitClass* theClass = theUnit->mUnitClass;
            if (theClass->HasRole(kUnitRoleFarm))   // DEVIATION (AoC as a mod): the role farm (the original named the unit types)
                continue;
            if (theUnit->mHitPoints > 0 && !theClass->IsLandBuilding() && theUnit->mUnitClass->mInnerCollisionSphere < 1.5f
                && inUnit != theUnit && (theUnit->mUnitClass->mBlocksTile || theUnit->mUnitClass->mIsCollidable)) {
                theUnit->GetPosition(thePosition);
                float theOtherSize = theUnit->mUnitClass->mInnerCollisionSphere;
                if (theUnit->mUnitClass->mIsTree) {
                    if ((inUnit != NULL && inUnit->mUnitClass->CanMoveOnTerrain(inUnit, 0xe))
                        || (inClass != NULL && inClass->mTerrainTypes[0xe]))
                        theOtherSize = 0.0f;
                    else
                        theOtherSize = 1.0f;
                }
                GE2DPoint theOther(thePosition.GetX(), thePosition.GetY());
                GE2DPoint theLocation(outLocation->GetX(), outLocation->GetY());
                double theDistance = theLocation.DistanceToSquared(theOther);
                double theReach = (theOtherSize + theSize) * 0.5f;
                theFound = !(theReach * theReach > kUUClearance * theSize + theDistance);
            } else {
                theFound = !theUnit->mUnitClass->mIsTree
                           && (inUnit == theUnit
                               || (theUnit->IsPassableBy(inUnit)
                                   && (theUnit->mTileNode == NULL || !theUnit->mComplexUnit->IsFoundation())
                                   && theUnit->mUnitClass->mUnitType != kUnitTypeAirportRunway));
            }
        }
        if (theFound && inUnit != NULL && inUnit->mActiveGroup != NULL && inUnit->mActiveGroup->IsReserved(*outLocation))
            theFound = false;
        if (theFound)
            continue;
        if (theStepY + theY > 1.0f) {
            theY = theStartY;
            theX = theStepY + theX;
        } else if (theStepX + theX > 1.0f) {
            theX = theStartX;
            theY = theStepX + theY;
        } else {
            theX = theStepX + theX;
            theY = theStepY + theY;
        }
        while (theX > 1.0f)
            theX -= 1.0f;
        while (theX < 0.0f)
            theX += 1.0f;
        while (theY > 1.0f)
            theY -= 1.0f;
        while (theY < 0.0f)
            theY += 1.0f;
    }
    return theFound;
}

// FUNCTION: EXE 0x641419
// Returns the foundation model a player uses for a building class of its size
EEModel* EEGetPlayerClassGraphic(EEPlayer* inPlayer, EEUnitClass* inClass)
{
    if (inClass->mUnitType == kUnitTypeRoboticFarm)
        return gUnitClassTable[kUnitTypeSpaceFallowFarm]->mModel;
    if (inClass->mUnitType != kUnitTypeAirport) {
        switch (inClass->mTileSize) {
        case 1:
            return inPlayer->mUnitClassUpgrades[0x136]->mModel;
        case 2:
            return inPlayer->mUnitClassUpgrades[0x132]->mModel;
        case 3:
        case 4:
            return inPlayer->mUnitClassUpgrades[0x133]->mModel;
        default:
            return inPlayer->mUnitClassUpgrades[kUnitTypeFoundation6x6]->mModel;
        }
    }
    return inPlayer->mUnitClassUpgrades[kUnitTypeFoundationAirport]->mModel;
}

// FUNCTION: EXE 0x641504
// Picks a free spot next to a container among candidate tiles that the unit can stand on and reach
// A free location next to inContainer among inTiles for inUnit (its unit can stand there, the continents connect,
// 0x240ddb finds room, and unless inArg4 the tile path to the container is clear)
bool EEPickTileNear(std::vector<EETileCoordinate>& inTiles, EEComplexUnit* inUnit, EEComplexUnit* inContainer, bool inIgnoreBlockedLine,
                GE3DPoint& outLocation)
{
    EEAIContinent* theContinent = NULL;
    bool theFound = false;
    EEUnit* theArg5;
    long theX;
    long theY;
    if (inContainer->GetTileNode() != NULL)
        theContinent = inContainer->GetClass()->GetContainerContinent(inContainer->GetComplexUnit(), inUnit->GetComplexUnit());
    for (std::vector<EETileCoordinate>::iterator it = inTiles.begin(); it != inTiles.end() && !theFound; it++) {
        bool theStands = inUnit->GetComplexUnit() == NULL || EECanStandOn(*it, inUnit->GetComplexUnit());
        EEAIContinent* theTileContinent = gContinentManager.GetContinentAt(it->GetX(), it->GetY());
        if (theStands
            && (theTileContinent == NULL || theContinent == NULL || theContinent == theTileContinent
                || gContinentManager.AreConnectedForUnit(inUnit, theTileContinent, theContinent)
                || ((inUnit->mUnitClass->GetDomains() & kMovementSea)
                    && gContinentManager.mTileFlags[theTileContinent->mID * gContinentManager.mFlagsWidth
                                                    + theContinent->mID]))
            && EEFindPlaceOnTile(inUnit->GetComplexUnit(), NULL, inContainer->GetTileX(), inContainer->GetTileY(),
                          inContainer->GetClass()->GetTileSize(), it->GetX(), it->GetY(), 0, &outLocation)
            && (inIgnoreBlockedLine || !EEIsLineBlocked(it->GetX(), it->GetY(), inContainer->GetTileX(), inContainer->GetTileY(), &theArg5, &theX, &theY)))
            theFound = true;
        else
            theFound = false;
    }
    return theFound;
}

// FUNCTION: EXE 0x642542
// Tells whether a priest can convert the target
bool EECanPriestConvert(EEComplexUnit* inUnit, EEComplexUnit* inTarget)
{
    bool theFlag;
    EEUnitClass* theClass = inUnit->mUnitClass;
    bool theResult = false;
    if (inTarget != NULL && theClass->IsPriest())
        theResult = EECanConvert(inUnit, inTarget, theFlag);
    return theResult;
}

// FUNCTION: EXE 0x642575
// Tells whether a unit can attack a target from where it is; else finds the first tile of a path to a place
// it can (outTile)
bool EEIsAttackReachable(EEComplexUnit* inUnit, EEComplexUnit* inTarget, U2DPoint<long>* outTile)
{
    bool theResult = false;
    EEUnitClass* theClass;
    float theRange;
    long theX;
    long theY;
    long theRadius;
    long theMargin;
    long theLimit;
    float theDistance;
    if (inTarget->GetTileX() == -10000 || inUnit->IsOnOtherContinentThan(inTarget)) {
        theResult = false;
    } else {
        std::vector<U2DPoint<long> > thePath;
        U2DPoint<long> theFrom(inUnit->GetTileX(), inUnit->GetTileY());
        U2DPoint<long> theTo(inTarget->GetTileX(), inTarget->GetTileY());
        EEAIAStarBounds theBounds;
        theClass = inUnit->mUnitClass;
        theRange = UMSquare(inUnit->mStats->mRange);
        if (theClass->mUnitType == kUnitTypeX04RomanLegionnaire && inUnit->mIsSpecialAttack)
            theRange = UMSquare(theClass->mHealRange);
        if (inTarget->mUnitClass->mTileSize > 1) {
            theX = theTo.mX;
            theY = theTo.mY;
            inUnit->GetNearestFootprintTile(inTarget, &theX, &theY);
            theTo.mX = theX;
            theTo.mY = theY;
        }
        if (theRange < 2.0f)
            theRange = 2.0f;
        outTile->mX = 0;
        outTile->mY = 0;
        if (theClass->mMaxVelocity == 0.0f || (theClass->mDomains & kMovementLandOrSea) == 0 || inUnit->DistanceSquaredTo(inTarget) <= theRange) {
            theResult = true;
        } else if (inUnit->mContainer == NULL && inTarget->mContainer == NULL) {
            EEAIBPGModifierEnemyIsAttackableByUnit* theModifier =
                new EEAIBPGModifierEnemyIsAttackableByUnit(inUnit, inTarget);
            theBounds.Set(theFrom);
            theBounds.Extend(theTo);
            if (inUnit->GetLineOfSight() > theRange) {
                theDistance = inUnit->GetLineOfSight();
                theRadius = UMCeil(theDistance);
            } else {
                theRadius = UMCeil(theRange);
            }
            theMargin = theRadius * 2;
            theBounds.mTop -= theMargin;
            if (theBounds.mTop <= 0)
                theBounds.mTop = 0;
            theBounds.mLeft -= theMargin;
            if (theBounds.mLeft <= 0)
                theBounds.mLeft = 0;
            theBounds.mBottom = min(theBounds.mBottom + theMargin, ::gWorld.mMap->mSize - 1);
            theBounds.mRight = min(theBounds.mRight + theMargin, ::gWorld.mMap->mSize - 1);
            theLimit = theFrom.DistanceToSquared(theTo);
            if (theMargin > theLimit)
                theLimit = theMargin;
            theLimit *= 2;
            if (theLimit > 0x23)
                theLimit = 0x23;
            gPathManager.FindPath(inUnit, ::gWorld.mMap, theFrom, theTo, theBounds, thePath, 0xb, theLimit,
                                  theModifier, NULL);
            if (thePath.size() != 0) {
                *outTile = thePath[0];
                if ((float)outTile->DistanceToSquared(theTo) <= theRange)
                    theResult = true;
                else
                    theResult = false;
            }
            theModifier->Dereference();
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x64284c
// Finds a launch position and facing for a ship leaving a dock
bool EEFindDockShipPlacement(GE3DPoint* inPoint, EEUnitClass* inClass, EEUnit* inUnit, bool inFacePoint, GETransformation* outTransformation)
{
    return EEGetDockShipPlacement(inPoint, inClass, inUnit, inFacePoint, false, outTransformation);
}

// FUNCTION: EXE 0x64286a
// Finds a launch position and facing for a unit leaving a dock or carrier: a free tile around the exit, then
// a turn until the way out is clear of shore, other areas and blocking units
// A launch facing for inUnit's unit (a unit of inClass leaving it): unless inArg5, first a free space tile within six
// rings around its exit point (fifteen-degree steps both ways off its facing); then, from the facing towards inPoint
// (inArg4) or its yaw, turn until the line out to the class's reach stays on the unit's continent and area, off shore
// tiles, with no blocking unit in the fan or along the unit's width. outTransformation gets the position and yaw;
// the unit's +0x224 the next start yaw (inferred)
// port: theInner, theTargetX, theTargetY, theLength, theNext are doubles: the original keeps them on the x87 stack,
// unrounded
bool EEGetDockShipPlacement(GE3DPoint* inPoint, EEUnitClass* inClass, EEUnit* inUnit, bool inFacePoint, bool inArg5,
                GETransformation* outTransformation)
{
    std::vector<EEUnit*> theUnits;
    std::vector<EEUnit*> theMore;
    std::vector<U2DPoint<long> > theLine;
    std::vector<U2DPoint<long> > theOwnTiles;
    GE2DPoint theCenter;
    bool theFound = false;
    long theCount = 0;
    long theKind = inArg5 ? 1 : 3;
    EEComplexUnit* theUnit = inUnit->mComplexUnit;
    float theX = (float)theUnit->mTileX;
    float theY = (float)theUnit->mTileY;
    theUnit->AddCenterOffset(theX, theY);
    if (!inArg5) {
        const GETransformation& theLocation = theUnit->mPhysicalModel.GetLocation();
        float theFacing = UMArcTan2(theLocation.GetElement(1, 0), theLocation.GetElement(0, 0));
        float theTryX = theX;
        float theTryY = theY;
        bool theFree = false;
        for (long i = 0; i < 6 && !theFree; i++) {
            float theRing = (float)i;
            for (long j = 0; j <= 6; j++) {
                // port: the offset is stored as a float and added to the facing from the x87 stack, unrounded
                double theTurn = j * kUUFacingStep;
                float theOffset = theTurn;
                float theAngle = theTurn + theFacing;
                theTryX = theX - UMSin(theAngle) * theRing;
                theTryY = UMCos(theAngle) * theRing + theY;
                if (::gWorld.mMap->mTerrainMesh.GetIsValidTile(UMFloorUnsigned(theTryX), UMFloorUnsigned(theTryY))
                    && ::gWorld.mMap->mTerrainMesh.GetIsSpaceTile(UMFloorUnsigned(theTryX), UMFloorUnsigned(theTryY))
                    && !gContinentManager.IsShoreTile(UMFloor(theTryX), UMFloor(theTryY))) {
                    theFree = true;
                    break;
                }
                theOffset = theFacing - theOffset;
                theTryX = theX - UMSin(theOffset) * theRing;
                theTryY = UMCos(theOffset) * theRing + theY;
                if (::gWorld.mMap->mTerrainMesh.GetIsValidTile(UMFloorUnsigned(theTryX), UMFloorUnsigned(theTryY))
                    && ::gWorld.mMap->mTerrainMesh.GetIsSpaceTile(UMFloorUnsigned(theTryX), UMFloorUnsigned(theTryY))
                    && !gContinentManager.IsShoreTile(UMFloor(theTryX), UMFloor(theTryY))) {
                    theFree = true;
                    break;
                }
            }
        }
        if (theFree) {
            theX = theTryX;
            theY = theTryY;
        }
    }
    theCenter.mX = theX;
    theCenter.mY = theY;
    float theRadius = inClass->mOuterCollisionSphere;
    float theHalf = theRadius * 0.5f;
    double theInner = theHalf > 1.0f ? theHalf : 1.0f;
    float theDistance = theHalf * kUUWidthFactor + (theHalf > 1.5f ? theHalf : 1.5f) + 0.5f;
    float theStep = theInner / theDistance * 0.5f;
    float theYaw;
    if (inFacePoint) {
        double theTargetX = inPoint->GetX();
        double theTargetY = inPoint->GetY();
        theYaw = UMArcTan2(theTargetY - GE3DPoint(theUnit->mPhysicalModel.GetLocation().GetX(),
                                                  theUnit->mPhysicalModel.GetLocation().GetY(),
                                                  theUnit->mPhysicalModel.GetLocation().GetZ()).GetY(),
                           theTargetX - GE3DPoint(theUnit->mPhysicalModel.GetLocation().GetX(),
                                                  theUnit->mPhysicalModel.GetLocation().GetY(),
                                                  theUnit->mPhysicalModel.GetLocation().GetZ()).GetX());
    } else {
        theYaw = theUnit->mLaunchYaw + theStep;
    }
    float theEnd = theYaw + 6.2831855f;
    unsigned short theContinent;
    theContinent = !inArg5 ? gContinentManager.GetContinent(U2DPoint<long>(UMFloor(theX), UMFloor(theY)), theKind) : theUnit->GetFootprintContinent(theKind);
    while (true) {
        if (!((float)theCount < kUUSearchTurns))
            break;
        for (; theYaw < theEnd; theYaw += theStep * 2.0f) {
            float theCos = UMCos(theYaw);
            float theSin = UMSin(theYaw);
            outTransformation->SetX(theCos * theDistance + theX);
            outTransformation->SetY(theSin * theDistance + theY);
            // port: the reach is stored as a float; the x end is computed from its x87 stack copy, unrounded
            double theSum = theDistance + theHalf;
            float theReach = theSum;
            long theEndX = UMFloatToLong(theSum * theCos + theX);
            long theEndY = UMFloatToLong(theReach * theSin + theY);
            unsigned short theTileContinent = gContinentManager.GetContinent(
                U2DPoint<long>(UMFloor(outTransformation->GetX()), UMFloor(outTransformation->GetY())), theKind);
            EEGetTileLine(UMFloor(theX), UMFloor(theY), theEndX, theEndY, &theLine, 1, 1);
            EEGetFootprintTiles(theUnit, theOwnTiles);
            std::vector<U2DPoint<long> >::iterator theLast =
                std::remove_if(theLine.begin(), theLine.end(), EEUUTileAmong(theOwnTiles));
            if (theLast != theLine.end())
                theLine.erase(theLast, theLine.end());
            if (theTileContinent == theContinent && theContinent != 0
                && gContinentManager.InSameArea(theLine, theKind) && !gContinentManager.HasShoreTile(theLine)) {
                theUnits.clear();
                theMore.clear();
                EEGetUnitsInFan(theCenter, theDistance + kUUCheckReach, theYaw - theStep, theStep + theYaw,
                           UMFloatToLong(theRadius * 3.0f), theUnits);
                EEGetUnitsOnTile(UMFloor(outTransformation->GetX()), UMFloor(outTransformation->GetY()), theMore);
                std::vector<EEUnit*>::iterator it; for (it = theMore.begin(); it != theMore.end(); it++)
                    theUnits.push_back(*it);
                if (theMore.size() > 0 && theUnits.size() > 1)
                    EESortUnique(theUnits, EEUUUnitIDGreater(), EEUUUnitIDSame());
                GE3DPoint theBack;
                GE3DPoint theFront;
                GEVector theDirection;
                GE3DLine theWidth;
                GEVector theForward(0.0f, 1.0f, 0.0f);
                outTransformation->SetOrientationYPR(theYaw - 1.5707964f, 0.0f, 0.0f);
                theLine.clear();
                theMore.clear();
                outTransformation->Apply(theForward, theDirection);
                theDirection.Normalize();
                double theLength = inClass->mInnerCollisionSphere + 1.0f;
                theDirection.mX = theLength * theDirection.mX;
                theDirection.mY = theDirection.mY * theLength;
                theDirection.mZ = theDirection.mZ * theLength;
                theWidth.SetStart(GE3DPoint(outTransformation->GetX(), outTransformation->GetY(),
                                            outTransformation->GetZ()));
                theWidth.SetDirection(theDirection);
                theWidth.GetPointAt(0.5f, theFront);
                theWidth.GetPointAt(-0.5f, theBack);
                EEGetTileLine(UMFloor(theFront.GetX()), UMFloor(theFront.GetY()), UMFloor(theBack.GetX()),
                           UMFloor(theBack.GetY()), &theLine, 1, 0);
                EEGetUnitsOn(theLine, theMore);
                for (it = theMore.begin(); it != theMore.end(); it++)
                    theUnits.push_back(*it);
                if (theMore.size() > 0 && theUnits.size() > 1)
                    EESortUnique(theUnits, EEUUUnitIDGreater(), EEUUUnitIDSame());
                bool theBlocked = false;
                for (it = theUnits.begin(); it != theUnits.end() && !theBlocked; it++) {
                    EEUnit* theOther = *it;
                    EEUnitClass* theClass = theOther->mUnitClass;
                    if (theOther->mHitPoints > 0
                        && (inArg5 ? (theClass->mDomains & kMovementSea) != 0 : (theClass->mDomains & kMovementSpace) != 0)
                        && !theClass->mIsDecoration && theClass->mFamily != kUnitFamilyFish)
                        theBlocked = true;
                    else if (theOther != theUnit && (theClass->mUnitType == kUnitTypeNavyYard || theClass->mUnitType == kUnitTypeDock))
                        theBlocked = true;
                    else
                        theBlocked = false;
                }
                theFound = !theBlocked;
                if (theFound)
                    goto done;
            }
        }
        theCount++;
        theYaw = kUUYawNudge + theYaw - 6.2831855f;
    }
done:
    while (theYaw > 6.2831855f)
        theYaw -= 6.2831855f;
    double theNext;
    if (theFound) {
        outTransformation->SetOrientationYPR(theYaw - 1.5707964f, 0.0f, 0.0f);
        theNext = theStep + theYaw;
    } else {
        theNext = kUUYawNudge + theStep + theYaw;
    }
    if (theNext != theUnit->mLaunchYaw)
        theUnit->mLaunchYaw = theNext;
    return theFound;
}

// FUNCTION: EXE 0x643561
// Finds a free placement around a tile, ring by ring, reachable from the start's continent, with its facing
// A free place for a unit (inUnit, or one of inClass) around (inX, inY), ring by ring up to inRings, reachable from
// the start's continent; outTransformation faces it from inPoint (inArg10) or south, on the ground
bool EEFindPlacement(GE3DPoint* inPoint, EEComplexUnit* inUnit, EEUnitClass* inClass, unsigned long inX,
                     unsigned long inY, long inSize, long inRings, bool inCorners, bool inIncludeCenter, bool inFacePoint,
                     bool inArg11, GETransformation* outTransformation, EEComplexUnit* inTarget)
{
    std::vector<U2DPoint<long> > theUnused1;
    std::vector<U2DPoint<long> > theUnused2;
    std::vector<U2DPoint<long> > theTiles;
    GE3DPoint theLocation;
    GE3DPoint theGround;
    EEMap* theMap = ::gWorld.mMap;
    long theKind = 0;
    float theYaw = 3.1415927f;
    long theToY = 0;
    long theToX = 0;
    bool theSearching = true;
    float thePitch = 0.0f;
    float theRoll = 0.0f;
    EEAIContinent* theContinent;
    unsigned short theID;
    long theRing;
    unsigned long theCount;
    unsigned long i;
    EEUnit* theA;
    long theB;
    long theC;

    if (inClass != NULL || (inClass = inUnit->mUnitClass) != NULL)
        theKind = inClass->GetPassableFlags(inUnit);
    theID = gContinentManager.GetContinentID(inX, inY);
    theContinent = theID != 0 ? gContinentManager.GetContinentByID(theID) : NULL;
    theRing = inIncludeCenter == false;
    do {
        if (theRing > inRings)
            break;
        theTiles.clear();
        if (inFacePoint)
            EEGetSortedRingTiles(*inPoint, inX, inY, inSize, theRing, inCorners, theTiles);
        else
            EEGetRingTiles(inX, inY, inSize, theRing, inCorners, theTiles);
        theCount = theTiles.size();
        for (i = 0; theSearching && i < theCount; i++) {
            unsigned long theX = theTiles[i].mX;
            unsigned long theY = theTiles[i].mY;
            EEMapTile* theTile = theMap->GetTile(theX, theY);
            EEAIContinent* theOther = gContinentManager.GetContinentAt(theTiles[i].mX,
                                                                     theTiles[i].mY);
            if (theTile == NULL || !inClass->CanMoveOnTerrain(inUnit, theTile->mTerrainType) || theMap->IsEdgeTile(theX, theY)
                || theContinent == NULL || theOther == NULL
                || (theContinent != theOther && !gContinentManager.AreConnected(theContinent, theOther, theKind)
                    && (((inClass->mDomains & kMovementSea) == 0 && !inArg11)
                        || !gContinentManager.mTileFlags[theOther->mID
                                                        + theContinent->mID * gContinentManager.mFlagsWidth])))
                continue;
            if (!inCorners && inRings > 1) {
                if (inTarget != NULL) {
                    EEGetFootprintDistance(inTarget, theX, theY, &theToX, &theToY);
                } else {
                    theToX = inX;
                    theToY = inY;
                }
                if (EEIsLineBlocked(theX, theY, theToX, theToY, &theA, &theB, &theC))
                    continue;
            }
            if (EEFindPlaceOnTile(inUnit, inClass, inIncludeCenter ? theX : inX, inIncludeCenter ? theY : inY, inSize, theX, theY,
                           inIncludeCenter, &theLocation))
                theSearching = false;
        }
        theRing++;
    } while (theSearching);
    if (!theSearching) {
        if (inFacePoint)
            theYaw = EEGetHeadingBetween(&theLocation, inPoint);
        outTransformation->SetOrientationYPR(theYaw, 0.0f, 0.0f);
        theMap->GetGroundPoint(theLocation, theGround);
        outTransformation->SetPosition(theGround.GetX(), theGround.GetY(), theGround.GetZ());
        if (inClass->mPitchesWithTerrain)
            thePitch = theMap->GetTerrainPitch(*outTransformation);
        if (inClass->mRollsWithTerrain)
            theRoll = theMap->GetTerrainRoll(*outTransformation);
        outTransformation->SetOrientationYPR(theYaw, thePitch, theRoll);
    }
    return !theSearching;
}

// FUNCTION: EXE 0x643f78
// Returns a target near a unit (along the unit list for anti-air ammunition 0x3c)
EEUnit* EEFindNearbyTarget(EEComplexUnit* inUnit)
{
    if (inUnit->mUnitClass->mAmmoType != 0x3c)
        return EEFindTargetNear(inUnit, inUnit->GetTileX(), inUnit->GetTileY(), 1.0f);
    return EESearchTargetAlongList(inUnit, inUnit->GetTileX(), inUnit->GetTileY(), 1.0f);
}

// FUNCTION: EXE 0x643fa7
// Returns the best target for a unit around a tile along the x-sorted unit list, scored by its targeting table
// The best target for inUnit around (inX, inY) along the x-sorted unit list (both ways), scored by the targeting
// table row of its mode (the unit-list twin of EEUUTargetSearch)
// port: theMaxVelocity, theRange are doubles: the original keeps them on the x87 stack, unrounded
EEUnit* EESearchTargetAlongList(EEComplexUnit* inUnit, long inX, long inY, float inScale)
{
    U2DPoint<long> theTile;
    EEPlayer* thePlayer = inUnit->mPlayer;
    EEUnitClassUpgrade* theStats = inUnit->mStats;
    unsigned long thePlayerID = thePlayer->GetPlayerID();
    long theAttack = UMFloatToLong(theStats->GetAttack());
    float theReach = inUnit->GetLineOfSight();
    double theMaxVelocity = theStats->GetMaxVelocity();
    double theRange = theStats->GetRange();
    EEComplexUnit* theTarget;
    float theToHit;
    // port: the scaled range is stored as a float and squared from the x87 stack, unrounded
    double theScaledRange = theRange * inScale;
    inScale = theScaledRange;
    long theCategory = inUnit->GetUnitClass()->mAmmoType;
    float theScaledRangeSquared = UMSquare(theScaledRange);
    long theWholeReach = UMFloatToLong(theReach);
    float theReachSquared;
    float theOuterSquared;
    if (inScale > theReach) {
        theReachSquared = theScaledRangeSquared;
        theOuterSquared = UMSquare(inScale + 4.0f);
    } else {
        theReachSquared = UMSquare(theReach);
        theOuterSquared = UMSquare(theReach + 4.0f);
    }
    float theMinRangeSquared = UMSquare(inUnit->GetUnitClass()->mMinRange);
    long theMode;
    if (inUnit->GetUnitClass()->mIsMelee) {
        theMode = 0;
    } else {
        theMode = 1;
        if (theRange > theReach)
            theMode = 2;
    }
    bool theIsStationary = theMaxVelocity == 0.0f;
    EEUnit* theForward = static_cast<EEUnit*>(inUnit->mTileNode->mPrev);
    EEUnit* theBackward = static_cast<EEUnit*>(inUnit->mTileNode->mNext);
    bool theDone = false;
    bool theBackDone = false;
    EEUnit* theBest = NULL;
    long theBestScore = -100000;
    EEUnit* theA;
    long theB;
    long theC;
    if (inUnit->mStats->GetAttack() == 0.0f) {
        theDone = true;
        theBackDone = true;
    }
    while ((!theDone || !theBackDone) && theForward != NULL) {
        if (!theDone) {
            if (RTSDummyHead(theForward) != NULL
                || (float)((inX - theForward->mTileX) * (inX - theForward->mTileX)) > theOuterSquared) {
                theDone = true;
            } else {
                EEPlayer* theOwner = theForward->mPlayer;
                EETechTreeNode* theNode = theOwner->mTechnologies->Get(theForward->GetUnitClass()->mTechnology);
                long theKind = theNode != NULL ? theNode->mData->mKind : -1;
                theTarget = theForward->mComplexUnit;
                if (theOwner != thePlayer && thePlayer->mEnemies[theOwner->GetPlayerID()] != 0
                    && (theOwner->GetPlayerID() != 0 || EEIsAttackedBy(inUnit, theForward)) && theKind != 6
                    && EECanTargetClass(inUnit, theForward->GetUnitClass()) && (theTarget == NULL || !theTarget->IsFoundation())
                    && theForward->mHitPoints > 0 && EEIsSeenBy(theTarget, inUnit->GetPlayer(), true)
                    && !theForward->GetUnitClass()->IsPartLeftOut(theTarget)
                    && (!inUnit->GetUnitClass()->IsPriest() || (theTarget != NULL && EECanPriestConvert(inUnit, theTarget))
                        || inUnit->CanAttackClass(theTarget->GetUnitClass()))
                    && (inUnit->mIgnoredTargets.size() == 0 || theTarget == NULL || !inUnit->IsTargetIgnored(theTarget, true))) {
                    float theDistance;
                    if (inUnit->mTileX == inX && inUnit->mTileY == inY)
                        theDistance = EEGetHitDistanceSquared(inUnit, theForward, -10000.0f, -10000.0f);
                    else
                        theDistance = EEGetHitDistanceSquared(inUnit, theForward, (float)inX + 0.5f, (float)inY + 0.5f);
                    theToHit = gToHitTable.GetAttackFactor(theCategory, theForward->GetUnitClass(), thePlayerID,
                                                          theOwner->GetPlayerID());
                    if (theDistance <= theReachSquared
                        && (!theIsStationary || theMode != 1 || theDistance < theScaledRangeSquared)
                        && theDistance >= theMinRangeSquared && theToHit > 0.0f
                        && (inUnit->GetUnitClass()->mShootsHigh || inUnit->mStats->mCanFireOverWalls
                            || !EEIsLineToUnitBlocked(inUnit, theForward, &theA, &theC, &theB))) {
                        float theTargetFAC = theForward->mStats->GetMaxVelocity();
                        long theScore = 0;
                        if (theForward->GetUnitClass()->mUnitType == EEAIUnitTargetingTable::sTable[theMode][5]) {
                            theBest = theForward;
                            theDone = true;
                            theBackDone = true;
                            continue;
                        }
                        EEUGAttackUnit* theGoal;
                        if (theForward->mComplexUnit != NULL
                            && (theGoal = dynamic_cast<EEUGAttackUnit*>(theForward->mComplexUnit->GetGoal())) != NULL
                            && theGoal->mTarget->mComplexUnit == inUnit)
                            theScore = EEAIUnitTargetingTable::sTable[theMode][0];
                        if (theDistance <= theScaledRangeSquared)
                            theScore += EEAIUnitTargetingTable::sTable[theMode][2];
                        if (theForward->mStats->GetAttack() < (float)theAttack)
                            theScore += EEAIUnitTargetingTable::sTable[theMode][4];
                        if (theTargetFAC < theMaxVelocity)
                            theScore += EEAIUnitTargetingTable::sTable[theMode][3];
                        if (theTargetFAC == 0.0f)
                            theScore += EEAIUnitTargetingTable::sTable[theMode][8];
                        long theNear = UMFloatToLong(EEAIUnitTargetingTable::sTable[theMode][7] / theDistance);
                        long theHit = UMFloatToLong(EEAIUnitTargetingTable::sTable[theMode][6] * theToHit);
                        theScore += theHit + theNear;
                        if (theScore > theBestScore) {
                            if (EEIsAttackReachable(inUnit, theTarget, &theTile)) {
                                theBest = theForward;
                                theBestScore = theScore;
                                if (theScore >= EEAIUnitTargetingTable::sTable[theMode][9]) {
                                    theDone = true;
                                    theBackDone = true;
                                }
                            } else {
                                inUnit->IgnoreTarget(theTarget);
                            }
                        }
                    }
                }
                theForward = static_cast<EEUnit*>(theForward->mTileNode->mPrev);
            }
        }
        if (theBackDone)
            continue;
        if (theBackward == NULL
            || (float)((theBackward->mTileX - inX) * (theBackward->mTileX - inX)) > theOuterSquared) {
            theBackDone = true;
        } else {
            EEPlayer* theOwner = theBackward->mPlayer;
            EETechTreeNode* theNode = theOwner->mTechnologies->Get(theBackward->GetUnitClass()->mTechnology);
            long theKind = theNode != NULL ? theNode->mData->mKind : -1;
            theTarget = theBackward->mComplexUnit;
            if (theOwner != thePlayer && thePlayer->mEnemies[theOwner->GetPlayerID()] != 0
                && (theOwner->GetPlayerID() != 0 || EEIsAttackedBy(inUnit, theBackward)) && theKind != 6
                && EECanTargetClass(inUnit, theBackward->GetUnitClass()) && (theTarget == NULL || !theTarget->IsFoundation())
                && theBackward->mHitPoints > 0 && EEIsSeenBy(theTarget, inUnit->GetPlayer(), true)
                && !theBackward->GetUnitClass()->IsPartLeftOut(theTarget)
                && (!inUnit->GetUnitClass()->IsPriest() || (theTarget != NULL && EECanPriestConvert(inUnit, theTarget))
                    || inUnit->CanAttackClass(theTarget->GetUnitClass()))
                && (inUnit->mIgnoredTargets.size() == 0 || theTarget == NULL || !inUnit->IsTargetIgnored(theTarget, true))) {
                float theDistance;
                if (inUnit->mTileX == inX && inUnit->mTileY == inY)
                    theDistance = EEGetHitDistanceSquared(inUnit, theBackward, -10000.0f, -10000.0f);
                else
                    theDistance = EEGetHitDistanceSquared(inUnit, theBackward, (float)inX + 0.5f, (float)inY + 0.5f);
                theToHit = gToHitTable.GetAttackFactor(theCategory, theBackward->GetUnitClass(), thePlayerID,
                                                      theBackward->mPlayer->GetPlayerID());
                // (no mB2E5 test on this side, as in the original)
                if (theDistance <= theReachSquared
                    && (!theIsStationary || theMode != 1 || theDistance < theScaledRangeSquared)
                    && theDistance >= theMinRangeSquared && theToHit > 0.0f
                    && (inUnit->mStats->mCanFireOverWalls || !EEIsLineToUnitBlocked(inUnit, theBackward, &theA, &theC, &theB))) {
                    float theTargetFAC = theBackward->mStats->GetMaxVelocity();
                    long theScore = 0;
                    if (theBackward->GetUnitClass()->mUnitType == EEAIUnitTargetingTable::sTable[theMode][5]) {
                        theBest = theBackward;
                        theDone = true;
                        theBackDone = true;
                        continue;
                    }
                    EEUGAttackUnit* theGoal;
                    if (theBackward->mComplexUnit != NULL
                        && (theGoal = dynamic_cast<EEUGAttackUnit*>(theBackward->mComplexUnit->GetGoal())) != NULL
                        && theGoal->mTarget->mComplexUnit == inUnit)
                        theScore = EEAIUnitTargetingTable::sTable[theMode][0];
                    if (theDistance <= theScaledRangeSquared)
                        theScore += EEAIUnitTargetingTable::sTable[theMode][2];
                    if (theBackward->mStats->GetAttack() < (float)theAttack)
                        theScore += EEAIUnitTargetingTable::sTable[theMode][4];
                    if (theTargetFAC < theMaxVelocity)
                        theScore += EEAIUnitTargetingTable::sTable[theMode][3];
                    if (theTargetFAC == 0.0f)
                        theScore += EEAIUnitTargetingTable::sTable[theMode][8];
                    long theNear = UMFloatToLong(EEAIUnitTargetingTable::sTable[theMode][7] / theDistance);
                    long theHit = UMFloatToLong(EEAIUnitTargetingTable::sTable[theMode][6] * theToHit);
                    theScore += theHit + theNear;
                    if (theScore > theBestScore) {
                        if (EEIsAttackReachable(inUnit, theTarget, &theTile)) {
                            theBest = theBackward;
                            theBestScore = theScore;
                            if (theScore >= EEAIUnitTargetingTable::sTable[theMode][9]) {
                                theDone = true;
                                theBackDone = true;
                            }
                        } else {
                            inUnit->IgnoreTarget(theTarget);
                        }
                    }
                }
            }
            theBackward = static_cast<EEUnit*>(theBackward->mTileNode->mNext);
        }
    }
    return theBest;
}

// FUNCTION: EXE 0x64485b
// Returns the best target for a unit around a tile when the influence table shows enemies within its reach
EEUnit* EEFindTargetNear(EEComplexUnit* inUnit, long inX, long inY, float inScale)
{
    U2DRectangle<long> theArea;
    EEUnit* theResult = NULL;
    EEInfluenceTable* theTable = ::gWorld.mInfluenceTable;
    float theRange = inUnit->mStats->GetRange() * inScale;
    float theReach = inUnit->GetLineOfSight();
    unsigned long thePlayer = inUnit->mPlayer->GetPlayerID();
    long theRadius;

    if (theRange > theReach)
        theRadius = UMCeil(theRange);
    else
        theRadius = UMCeil(theReach);
    theArea.mTop = inY - theRadius;
    theArea.mBottom = theRadius + inY;
    theArea.mLeft = inX - theRadius;
    theArea.mRight = theRadius + inX;
    if ((inUnit->mStats->GetAttack() != 0.0f || inUnit->mUnitClass->mCategory == kUnitCategoryBuildingPriest)
        && (inUnit->mUnitClass->mAmmoType == 0x3c || theTable->SumOthersValueOnTiles(thePlayer, theArea) > 0))
        theResult = EESearchTarget(inUnit, &theArea, inX, inY, inScale);
    return theResult;
}

// FUNCTION: EXE 0x644e95
// Replaces a unit with a new one of another class (pack/unpack): hit points in proportion, goals, groups
// and effects moved over
// inUnit replaced by a new unit of inClass for inPlayer (EEMPackUnpack): hit points in proportion, the goals, groups
// and effects moved over
EEComplexUnit* EEReplaceUnit(EEComplexUnit* inUnit, unsigned long inPlayer, EEUnitClass* inClass)
{
    EEComplexUnit* theNew = EEMakeUnitCopy(inUnit, inPlayer, inClass)->mComplexUnit;
    // port: the fraction is stored as a float; the test's product is computed from its x87 stack copy, unrounded
    double theShare = (float)inUnit->mHitPoints / (float)inUnit->mStats->mMaxHitPoints;
    float theFraction = theShare;
    long theHitPoints;
    if (UMFloatToLong((float)theNew->mStats->mMaxHitPoints * theShare) > 1)
        theHitPoints = UMFloatToLong((float)theNew->mStats->mMaxHitPoints * theFraction);
    else
        theHitPoints = 1;
    theNew->SetHitPoints(theHitPoints);
    EEComplexUnit* theOld = inUnit->mComplexUnit;
    gPhysics->QueueUnitSwap(theOld, theNew);
    if (theOld->mPreviousPart == NULL)
        inUnit->mUnitClass->GateReplaced(inUnit, theNew);
    if (theOld->GetPlayer() == theNew->GetPlayer()) {
        for (long i = 0; i < 20; i++) {
            EEGroup* theGroup = theNew->GetPlayer()->mGroups[i];
            if (theGroup == NULL)
                continue;
            for (unsigned long j = 0; j < theGroup->GetNumUnits(); j++) {
                if (theGroup->GetUnit(j) == theOld) {
                    theGroup->Add(theNew);
                    break;
                }
            }
        }
    }
    inUnit->Kill(false, true, false);
    theNew->DropUnsuitedGoals(0);
    if (inUnit->mUnitClass->mDamageEffect != NULL && theNew->mUnitClass->mDamageEffect != NULL && theOld != NULL
        && theOld->mIsBuilt && inUnit->mUnitClass->mDamageEffect->mParam2 > theFraction)
        ::gWorld.mEffectManager->CreateUnitEffect(theNew, theNew->mUnitClass->mDamageEffect, NULL, 0, 0, 0);
    if (theNew->mUnitClass->mUnitType == kUnitTypeWallSpace && !theNew->IsFoundation() && theNew->GetPlayer()->mTechnologies->Get(kTechWallSpace)->GetIsAvailable())
        EECreateSpaceWallEnergyWall(theNew);
    else if (theNew->mUnitClass->mCategory == kUnitCategoryGate && theNew->mPreviousPart == NULL && theNew->mNextPart != NULL
        && theNew->GetPlayer()->mTechnologies->Get(kTechGateSpace)->GetIsAvailable() && theNew->mUnitClass->mUnitType != kUnitTypeGatePalisades)
        EECreateSpaceGateEnergyWall(theNew);
    return theNew;
}

// FUNCTION: EXE 0x6454eb
// Tells whether an enemy the unit may target is within its reach
bool EEIsEnemyWithinRange(EEComplexUnit* inUnit)
{
    bool theFound = false;
    EEComplexUnit* theForwardUnit = NULL;
    EEComplexUnit* theBackwardUnit = NULL;
    long theX;
    long theY;
    long theTileX;
    long theTileY;

    if (inUnit->mTargetSearchTimer <= 0) {
        theX = inUnit->GetTileX();
        theY = inUnit->GetTileY();
        EEPlayer* thePlayer = inUnit->mPlayer;
        // port: the reach is stored as a float; theOuter is computed from its x87 stack copy, unrounded
        double theSight = inUnit->GetLineOfSight();
        float theReach = theSight;
        float theOuter = (theSight + 4.0f) * (theSight + 4.0f);
        long theReachTiles = UMFloatToLong(theReach);   // unused (the original's fistp at 0x24553d stays: asm helper)
        float theReachSquared = theReach * theReach;
        EEUnit* theForward = static_cast<EEUnit*>(inUnit->mTileNode->mPrev);
        bool theDone = false;
        bool theBackDone = false;
        if (theForward != NULL)
            theForwardUnit = theForward->mComplexUnit;
        EEUnit* theBackward = static_cast<EEUnit*>(inUnit->mTileNode->mNext);
        if (theBackward != NULL)
            theBackwardUnit = theBackward->mComplexUnit;
        while (!theDone || !theBackDone) {
            if (!theDone) {
                if (RTSDummyHead(theForward) == NULL
                    && (float)((theX - theForward->GetTileX()) * (theX - theForward->GetTileX())) <= theOuter) {
                    if (theForward->mPlayer == thePlayer || thePlayer->mEnemies[theForward->mPlayer->GetPlayerID()] == 0
                        || theForward->mPlayer->GetPlayerID() == 0
                        || !EEUUGetIsUnitClassTargetable(inUnit, theForward->mUnitClass) || theForward->mHitPoints <= 1
                        || !EEIsSeenBy(theForwardUnit, inUnit->GetPlayer(), true)
                        || (inUnit->GetNearestFootprintTile(theForward, &theTileX, &theTileY),
                            theReachSquared < (float)((theY - theTileY) * (theY - theTileY)
                                                      + (theX - theTileX) * (theX - theTileX)))) {
                        theForward = static_cast<EEUnit*>(theForward->mTileNode->mPrev);
                    } else {
                        theDone = true;
                        theBackDone = true;
                        theFound = true;
                    }
                } else {
                    theDone = true;
                }
            }
            if (theBackDone)
                continue;
            if (theBackward == NULL
                || theOuter < (float)((theBackward->GetTileX() - theX) * (theBackward->GetTileX() - theX))) {
                theBackDone = true;
            } else if (theBackward->mPlayer == thePlayer
                       || thePlayer->mEnemies[theBackward->mPlayer->GetPlayerID()] == 0
                       || theBackward->mPlayer->GetPlayerID() == 0
                       || !EEUUGetIsUnitClassTargetable(inUnit, theBackward->mUnitClass)
                       || theBackward->mHitPoints <= 1 || !EEIsSeenBy(theBackwardUnit, inUnit->GetPlayer(), true)
                       || (inUnit->GetNearestFootprintTile(theBackward, &theTileX, &theTileY),
                           theReachSquared < (float)((theY - theTileY) * (theY - theTileY)
                                                     + (theX - theTileX) * (theX - theTileX)))) {
                theBackward = static_cast<EEUnit*>(theBackward->mTileNode->mNext);
            } else {
                theDone = true;
                theBackDone = true;
                theFound = true;
            }
        }
    }
    return theFound;
}

// FUNCTION: EXE 0x64722d
// Tells whether a unit can attack a target from where it stands (in range, not blocked)
bool EEIsInRangeToHit(EEComplexUnit* inUnit, EEUnit* inTarget)
{
    float theRange = UMSquare(inUnit->mStats->mRange);
    long theA = 0;
    long theB = 0;
    EEUnit* theC;
    bool theResult;
    if (inUnit->mUnitClass->IsCrusader())
        theRange = UMSquare(inUnit->mUnitClass->mHealRange);
    float theDistance = EEGetHitDistanceSquared(inUnit, inTarget, -10000.0f, -10000.0f);
    if (!inTarget->mUnitClass->IsLandBuilding())
        theResult = theDistance <= theRange;
    else
        theResult = -UMSquare(inTarget->mUnitClass->mInnerCollisionSphere * 0.5f) + theDistance <= theRange;
    if (!theResult)
        return theResult;
    theResult = !inUnit->IsOnOtherContinentThan(static_cast<EEComplexUnit*>(inTarget));
    if (theResult && !inUnit->mUnitClass->mShootsHigh && !inUnit->mStats->mCanFireOverWalls)
        theResult = !EEIsLineToUnitBlocked(inUnit, inTarget, &theC, &theA, &theB);
    return theResult;
}

// FUNCTION: EXE 0x64734c
// Tells whether a unit is close enough to a target to build or repair it
// port: theDistance, theReach are doubles: the original keeps them on the x87 stack, unrounded
bool EEIsInWorkReach(EEComplexUnit* inUnit, EEComplexUnit* inTarget)
{
    EEUnitClass* theClass = inTarget->mUnitClass;
    float theTargetRadius = theClass->mInnerCollisionSphere;
    float theRadius = inUnit->mUnitClass->mInnerCollisionSphere;
    if (theClass->mIsWall) {
        theTargetRadius = 1.0f;
    } else {
        if (theClass->mUnitType == kUnitTypeRoboticFarm)
            theTargetRadius = 2.0f;
        else if (theTargetRadius < 1.0f)
            theTargetRadius = 1.0f;
    }
    double theDistance = inUnit->DistanceSquaredTo(inTarget);
    double theReach = (kUUContactMargin * 0.05f + theRadius + theTargetRadius) * kUUWorkReach;
    if (theDistance * 4.0f < theReach * theReach)
        return true;
    return false;
}

// FUNCTION: EXE 0x6476c5
// Tells whether a unit can hit a target from its attach point (a clear line to the drop location)
bool EECanBallisticHit(EEComplexUnit* inUnit, EEUnit* inTarget)
{
    GE3DPoint theDrop;
    GE3DPoint theTag;
    EEUnit* theTarget;
    long theB;
    long theC;
    float theAngle;
    bool theResult;

    EEApproachAttachPoint(inUnit, theTag);
    theResult = !inUnit->IsOnOtherContinentThan(static_cast<EEComplexUnit*>(inTarget));
    if (theResult) {
        EEFindDropLocation(inUnit, &theTarget, &theDrop, inTarget);
        theResult = EEGetBallisticPitch(inUnit, inUnit->GetStats(), &theTag, &theDrop, &theAngle);
        if (theResult && !inUnit->mUnitClass->mShootsHigh && !inUnit->GetStats()->mCanFireOverWalls)
            theResult = !EEIsLineToUnitBlocked(inUnit, inTarget, &theTarget, &theB, &theC);
    }
    return theResult;
}

// FUNCTION: EXE 0x6477f9
// Tells whether a unit may target a class (walls only by siege units or computer players)
bool EECanTargetClass(EEComplexUnit* inUnit, EEUnitClass* inClass)
{
    bool theResult = EEUUGetIsUnitClassTargetable(inUnit, inClass);
    if (!theResult || inUnit == NULL || (inClass->mUnitType != kUnitTypeBalloon10ObservationBalloon && inClass->mUnitType != kUnitTypeBalloon09HotAirBalloon))
        return theResult;
    if (!inUnit->mUnitClass->IsLandBuilding() && inUnit->mPlayer->mComputerPlayer == NULL)
        theResult = false;
    else
        theResult = true;
    return theResult;
}

// FUNCTION: EXE 0x647848
// Tells whether a class can be targeted at all (by an attacker's ammunition when given)
bool EEUUGetIsUnitClassTargetable(EEUnit* inAttacker, EEUnitClass* inClass)
{
    bool theResult = false;
    if (inClass != NULL) {
        if (inAttacker != NULL && inAttacker->mUnitClass->mAmmoType == 0x3c) {
            unsigned long theKind = inClass->mFamily;
            if (!inClass->CanBeAttacked() || gU4E8708[theKind][0x3c] <= 0.0f)
                return false;
        } else {
            long theCategory = inClass->mCategory;
            if (theCategory == kUnitCategoryProjectile || theCategory == kUnitCategoryBomb || theCategory == kUnitCategoryMissile || theCategory == kUnitCategoryTorpedo)
                return false;
        }
        unsigned long theType = inClass->mUnitType;
        theResult = true;
        if (theType == kUnitTypeHurricane || theType == kUnitTypeWaypoint || theType == kUnitTypeTankObstacle || theType == kUnitTypeVolcano)
            return false;
        if (theType > kUnitTypeX11HauptmannDurerProphet && (theType <= kUnitTypeFlare2 || theType == kUnitTypeAntiMatterStorm))
            return false;
    }
    return theResult;
}

// FUNCTION: EXE 0x648709
// Finds a place for a unit next to a target, preferring its own path area and continent
// A place for inUnit next to inTarget, preferring tiles in inUnit's own path area and continent (inferred)
bool EEFindResourceSpot(EEComplexUnit* inUnit, EEComplexUnit* inTarget, GE3DPoint& outLocation)
{
    std::vector<EETileCoordinate> theTiles;
    std::vector<EETileCoordinate> theOthers;
    bool theResult = false;
    if (inTarget->mStats != NULL && inTarget->mStats->mMaxVelocity > 0.0f) {
        theResult = EEFindOpenSpot(inUnit, inTarget, outLocation);
    } else {
        EEGetTilesAroundUnit(inUnit, inTarget, 1, 0, 1, theTiles);
        EEAIPathArea* theArea = gContinentManager.GetPathAreaAt(U2DPoint<long>(inUnit->mTileX, inUnit->mTileY));
        std::stable_sort(theTiles.begin(), theTiles.end(), EEUUTileInPathArea(theArea ? theArea->mID : 0));
        if (inUnit != NULL && inUnit->mUnitClass->mCategory != kUnitCategoryNavalCitizen) {
            EETileCoordinate theTile;
            theTile.mX = inUnit->mTileX;
            theTile.mY = inUnit->mTileY;
            unsigned short theContinent = gContinentManager.GetContinent(theTile, (inUnit->mUnitClass->mDomains & kMovementSea) ? 1 : 2);
            long i;
            for (i = theTiles.size() - 1; i >= 0; i--) {
                if (theContinent == 0 || theContinent == gContinentManager.GetContinent(theTiles[i],
                        (inUnit->mUnitClass->mDomains & kMovementSea) ? 1 : 2))
                    continue;
                EEAIContinent* theFrom = gContinentManager.GetContinentAt(inUnit->GetTileX(), inUnit->mTileY);
                EEAIContinent* theTo = gContinentManager.GetContinentAt(theTiles[i].GetX(),
                                                                        theTiles[i].GetY());
                if (gContinentManager.AreConnectedForUnit(inUnit, theTo, theFrom))
                    theOthers.push_back(theTiles[i]);
                theTiles.erase(theTiles.begin() + i);
            }
            if (theTiles.empty() && !theOthers.empty())
                theTiles = theOthers;
        }
        if (theTiles.size() != 0)
            theResult = EEPickTileNear(theTiles, inUnit, inTarget, 0, outLocation);
    }
    return theResult;
}

// FUNCTION: EXE 0x64e518
// Moves a unit to a transformation, snapping to the closest tile when off the map
// port: theHeight is a double: the original keeps it on the x87 stack, unrounded
void EEUpdateUnitTile(GETransformation* inTransformation, EEComplexUnit* inUnit, long* outX, long* outY)
{
    GE3DPoint thePoint;
    *outX = UMFloor(inTransformation->GetX());
    *outY = UMFloor(inTransformation->GetY());
    EETile* theTile = ::gWorld.mMap->GetTile(*outX, *outY);
    if (theTile != NULL) {
        inUnit->SetTransformation(*inTransformation, true);
    } else {
        thePoint.SetX(inTransformation->GetX());
        thePoint.SetY(inTransformation->GetY());
        thePoint.SetZ(inTransformation->GetZ());
        ::gWorld.mMap->GetClosestTile(&thePoint, outX, outY);
        inUnit->mPhysicalModel.SetLocation(*inTransformation);
        inUnit->MoveTo(*outX, *outY, true);
        if ((long)inUnit->mWaypoints.size() > 0 && (inUnit->mUnitClass->mDomains & kMovementAir) != 0) {
            GE3DPoint theGoal;
            inUnit->GetNextWaypointPoint(theGoal);
            double theHeight = inUnit->mUnitClass->GetHeightAt(inUnit, theGoal);
            if (theHeight != inUnit->mHeight)
                inUnit->mHeight = theHeight;
        }
    }
}

// FUNCTION: EXE 0x64e68f
// Builds the text of a civilization upgrade ("category: attribute percent%"); false when a string is missing
// The text of civilization upgrade inUpgrade ("<category>: <attribute> <percent>%"); false when a string is missing.
// Its two function-local static strings' atexit dtors follow it (0x24e7c4 / 0x24e7cf).
bool EEFn24E68F(unsigned short inUpgrade, UWideString& outText)
{
    unsigned long theCategory;
    unsigned long theIndex;
    float theValue;
    float theBonus;
    long theStringID;
    bool theResult = false;
    gCivilizationManager.SplitAttribute(inUpgrade, &theCategory, &theIndex);
    gCivilizationManager.LookupLevel(inUpgrade, &theValue, &theBonus);
    if (gCivilizationManager.GetCategoryNameID(theCategory, &theStringID)) {
        static UWideString sCategory;
        if (gResource->GetString(theStringID, sCategory) == 0) {
            static UWideString sAttribute;
            if (theIndex <= 0x25)
                theStringID = theIndex + IDS_CIV_BONUS_BASE;
            else
                theStringID = theIndex + IDS_CIV_POWER_BASE;
            if (gResource->GetString(theStringID, sAttribute) == 0) {
                if (theIndex <= 0x25)
                    sprintf(outText, "%s: %s %ld%%", (const char*)sCategory, (const char*)sAttribute,
                            (long)(theValue * 100.0f + 0.5f));
                else
                    sprintf(outText, "%s", (const char*)sAttribute);
                theResult = true;
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x64e7da
// Converts a unit to another player: a converted priest may hand over a civ power or upgrade, the class
// follows the new owner, the new unit keeps hit points, actions and groups
// inUnit converted to player inPlayer (the priests, the scenario effect): a converted priest or prophet may hand over
// a civilization power (or a random upgrade) the new owner lacks; the class follows the new owner's powers; the new
// unit takes over its hit point share, actions and groups; inArg3 counts it in the statistics
EEComplexUnit* EEConvertUnit(EEComplexUnit* inUnit, long inPlayer, bool inIsConversion)
{
    EEPlayer* thePlayer = ::gWorld.mPlayers[inPlayer];
    EEComplexUnit* theOld = NULL;
    EEUnitClass* theClass = inUnit->GetUnitClass();
    if ((theClass->mUnitType == kUnitTypeSettlement || theClass->mUnitType == kUnitTypeTownCenter) && gCivPowersManager.HasPower(thePlayer, kCivPowerAdaptation)
        && inUnit->GetComplexUnit()->mIsBuilt) {
        bool theGranted = false;
        UWideString theFormat;
        UWideString theMessage;
        UWideString theName;
        unsigned long theUpgrade = 0;
        for (unsigned long i = 0x26; i < gCivPowersManager.mPowers.size() + 0x26; i++) {
            if (gCivPowersManager.HasPower(inUnit->GetPlayer(), i) && !gCivPowersManager.HasPower(thePlayer, i)) {
                theUpgrade = gCivilizationManager.MakePowerUpgrade((unsigned char)i);
                gCivPowersManager.GetName(i, theName);
                goto grant;
            }
        }
        {
            std::vector<unsigned short>& theAll = inUnit->GetPlayer()->mCivilization.GetPurchasedUpgrades();
            std::vector<unsigned short> theList;
            std::vector<unsigned short>::iterator it; for (it = theAll.begin(); it != theAll.end(); it++)
                theList.push_back(*it);
            EEAIRandomShuffle(theList.begin(), theList.end());
            it = theList.begin();
            while (true) {
                if (it == theList.end())
                    break;
                if (!EEHasCivilizationUpgrade(&thePlayer->mCivilization, *it)) {
                    theUpgrade = *it;
                    EEFn24E68F(theUpgrade, theName);
                    theGranted = true;
                    break;
                }
                it++;
            }
        }
        if (theGranted) {
        grant:
            EECivilization& theCivilization = thePlayer->mCivilization;
            long thePoints = theCivilization.GetAvailablePoints();
            unsigned long theCost;
            theCivilization.CanAfford(theUpgrade, &theCost, NULL);
            theCivilization.SetPointsAndMax(theCivilization.GetMaxPoints() + theCost);
            theCivilization.Buy(theUpgrade, thePlayer->GetPlayerID(), true);
            theCivilization.SetPoints(thePoints);
            if (::gWorld.GetCurrentPlayer() == thePlayer) {
                gResource->GetString(IDS_ACQUIRED_THROUGH_ADAPTATION, theFormat);
                sprintf(theMessage, theFormat, (const char*)theName);
                gUserInterface->AddChatLogEntry(inUnit->GetPlayer()->mColor, inUnit->GetPlayer()->mName, theMessage,
                                                gWorldTable.GetLongValue(25) * 2, 0);
            }
        }
        if (theClass->mUnitType == kUnitTypeTownCenter)
            theClass = gUnitClassTable[kUnitTypeSettlement];
    }
    if (!gCivPowersManager.HasPower(thePlayer, kCivPowerFlamingArrows)) {
        long theType = theClass->mUnitType;
        if (theType == kUnitTypeArch03SimpleBowmanFlaming || theType == kUnitTypeArch05CompositeBowFlaming || theType == kUnitTypeArch06LongBowFlaming) {
            switch (theType) {
            case kUnitTypeArch03SimpleBowmanFlaming: theClass = gUnitClassTable[kUnitTypeArch03SimpleBowman]; break;
            case kUnitTypeArch05CompositeBowFlaming: theClass = gUnitClassTable[kUnitTypeArch05CompositeBow]; break;
            case kUnitTypeArch06LongBowFlaming: theClass = gUnitClassTable[kUnitTypeArch06LongBow]; break;
            }
        }
    }
    if (!gCivPowersManager.HasPower(thePlayer, kCivPowerCrusaders) && theClass->IsCrusader()) {
        switch (theClass->mUnitType) {
        case kUnitTypeInf04ShortSwordCrusader: theClass = gUnitClassTable[kUnitTypeInf04ShortSword]; break;
        case kUnitTypeInf06LongSwordCrusader: theClass = gUnitClassTable[kUnitTypeInf06LongSword]; break;
        case kUnitTypeCav04BronzeSpearCavalryCrusader: theClass = gUnitClassTable[kUnitTypeCav04BronzeSpearCavalry]; break;
        case kUnitTypeCav06KnightCrusader: theClass = gUnitClassTable[kUnitTypeCav06Knight]; break;
        }
    }
    if (!gCivPowersManager.HasPower(thePlayer, kCivPowerEmissaries) && theClass->mUnitType == kUnitTypeEmissary)
        theClass = gUnitClassTable[kUnitTypePriest];
    float theFraction = (float)inUnit->GetHitPoints() / (float)inUnit->mStats->mMaxHitPoints;
    inUnit->GetPlayer()->DeselectUnit(inUnit->GetComplexUnit());
    for (long i = 0; i < 20; i++) {
        if (inUnit->GetPlayer()->mGroups[i]->Contains(inUnit->GetComplexUnit()))
            inUnit->GetPlayer()->mGroups[i]->RemoveUnit(inUnit->GetComplexUnit());
    }
    thePlayer->SetUnitClassMedia(inUnit->GetUnitClass()->mUnitType, 0x7f);
    EEUnit* theNewUnit = EEMakeUnitCopy(inUnit, inPlayer, theClass);
    thePlayer->UnloadUnitClassMedia(inUnit->GetUnitClass()->mUnitType);
    if (inUnit->GetUnitClass() != theClass && theClass->mUnitType == kUnitTypeSettlement)
        theNewUnit->GetComplexUnit()->ClearGarrison();
    EEComplexUnit* theNew = theNewUnit->GetComplexUnit();
    if (theNew != NULL) {
        if (theNew->GetUnitClass()->IsLandBuilding() && theNew->mIsBuilt) {
            if (!theNew->GetUnitClass()->mIsWall || theNew->GetUnitClass()->mIsTower)
                theNew->StartAction(kActionIdle);
            if (theNew->GetBuildQueueSize() > 0)
                theNew->mBuildQueue.clear();
            if (theClass->mIsWall && theClass->mCategory != kUnitCategoryGate)
                theNew->SetAnimation(inUnit->GetComplexUnit()->mAnimation, -1, 0);
            else if (theClass->mCategory == kUnitCategoryGate)
                theNew->StartAction(inUnit->GetComplexUnit()->mCommand != NULL ? inUnit->GetComplexUnit()->mCommand->mType : 0);
        } else {
            if (theClass->HasRole(kUnitRoleAirplane))   // DEVIATION (AoC as a mod): the role airplane (the original named the categories)
                theNew->StartAction(kActionCircle);
            else
                theNew->StartAction(kActionIdle);
        }
        theOld = inUnit->GetComplexUnit();
        gPhysics->QueueUnitSwap(theOld, theNew);
        if (theOld->mPreviousPart == NULL)
            inUnit->GetUnitClass()->GateReplaced(inUnit, theNew);
        theNew->ClearAllGoalQueues();
        theNew->mBuildQueue.clear();
        theNew->ClearBuildTargets();
        theNew->PlayEffect(100000);
        if (theNew->mProductionTime != 0)
            theNew->mProductionTime = 0;
        if (!theNew->GetUnitClass()->mIsWall)
            theClass->ActionChanged(theNew);
    }
    inUnit->Kill(false, false, true);
    if (inIsConversion) {
        EEPlayerStatistics& theStatistics = thePlayer->mSavedGroups;
        theStatistics.Reset(5, 1);
        long theSeries = EEAddDeadUnitStatistic(inUnit);
        if (theSeries != 0) {
            inUnit->GetPlayer()->mSavedGroups.Lower(theSeries, 1);
            theStatistics.Reset(theSeries, 1);
        }
        if (inUnit->GetUnitClass()->mUnitType != kUnitTypePathPoint) {
            long theCategory = inUnit->GetUnitClass()->mCategory;
            if (theCategory == kUnitCategoryBuilding || theCategory == kUnitCategoryBuilding19 || theCategory == kUnitCategoryGate || theCategory == kUnitCategoryMiningBuilding
                || theCategory == kUnitCategoryFortress)
                inUnit->GetPlayer()->mSavedGroups.Reset(1, 1);
            else
                inUnit->GetPlayer()->mSavedGroups.Reset(4, 1);
        }
    }
    if (inUnit->GetUnitClass()->mDamageEffect != NULL && theNew->GetUnitClass()->mDamageEffect != NULL && theOld != NULL
        && theOld->mIsBuilt && theFraction < inUnit->GetUnitClass()->mDamageEffect->mParam2)
        gWorld.GetEffectManager()->CreateUnitEffect(theNew, theNew->GetUnitClass()->mDamageEffect, NULL, 0, 0, 0);
    return theNew;
}

// FUNCTION: EXE 0x64edcf
// Tells whether a civilization bought an upgrade
// Whether inValue is in inCivilization's mPurchasedUpgrades (read through the out-of-line GetPurchasedUpgrades 0x12c738, ICF with EECampaign::GetScenarios)
bool EEHasCivilizationUpgrade(EECivilization* inCivilization, unsigned short inValue)
{
    std::vector<unsigned short>& theList = inCivilization->GetPurchasedUpgrades();
    for (std::vector<unsigned short>::iterator it = theList.begin(); it != theList.end(); it++) {
        if (*it == inValue)
            return true;
    }
    return false;
}

// FUNCTION: EXE 0x64f03d
// Moves a container's cargo into the unit's care (also placing it on the map for a conversion)
void EEMovePassengers(EEComplexUnit* inUnit, EEComplexUnit* inContainer, bool inIsConversion)
{
    EEPlayer* thePlayer = inUnit->mPlayer;
    GETransformation theTransformation;
    theTransformation.SetPosition(-10000.0f, -10000.0f, 0.0f);
    if (inContainer == NULL || !(inContainer->GetNumCargoUnits() > 0))
        return;
    while (inContainer->GetNumCargoUnits() != 0) {
        // (EEConvertUnit returns the unit it placed: the original passes its result on)
        EEComplexUnit* theCargo = inContainer->UnloadCargoAt(inContainer->GetNumCargoUnits() - 1, theTransformation);
        if (inIsConversion)
            theCargo = EEConvertUnit(theCargo, thePlayer->GetPlayerID(), 1);
        inUnit->LoadCargo(theCargo, false, inIsConversion);
    }
}

// FUNCTION: EXE 0x64f264
// Tells whether a unit type can be placed on a tile for a player (or a unit's continent)
// Whether a unit of inUnitType may be placed at (inX, inY) (for inUnit's continent, or inPlayer's selection's);
// outFlag: the second unit test (inferred)
bool EECanPlaceUnitOnTile(EEPlayer* inPlayer, EEComplexUnit* inUnit, long inUnitType, long inX, long inY, bool inSkipPlayerChecks,
                long inIgnoreOwner, bool& outFlag)
{
    std::vector<EEUnit*> theUnits;
    EEMap* theMap = ::gWorld.mMap;
    EETile* theTile = theMap->GetTile(inX, inY);
    EEUnitClass* theClass = gUnitClassTable[inUnitType];
    bool theResult = theTile != NULL;
    if (theTile == NULL)
        return theResult;
    unsigned short theContinent = gContinentManager.GetContinentID(inX, inY);
    if (!theClass->mTerrainTypes[kTerrainDeepWater] && !theClass->mTerrainTypes[kTerrainSpace]) {
        if (inUnit != NULL) {
            unsigned short theID = gContinentManager.GetContinentID(inX, inY);
            EEAIContinent* theTo = theID ? gContinentManager.GetContinentByID(theID) : NULL;
            theID = gContinentManager.GetContinentID(inUnit->GetTileX(), inUnit->GetTileY());
            EEAIContinent* theFrom = theID ? gContinentManager.GetContinentByID(theID) : NULL;
            theResult = gContinentManager.AreConnectedForUnit(inUnit, theFrom, theTo);
        } else if (!inSkipPlayerChecks && inPlayer != NULL && inPlayer->mActiveGroup->GetNumUnits() != 0) {
            unsigned short theID = inPlayer->mActiveGroup->GetContinent();
            EEAIContinent* theOther = gContinentManager.GetContinentByID(theID);
            if (theOther != NULL && ((theOther->mCategory != kContinentCategoryWater && !theClass->mTerrainTypes[kTerrainDeepWater])
                                     || (theOther->mCategory != kContinentCategorySpace && !theClass->mTerrainTypes[kTerrainSpace])))
                theResult = gContinentManager.AreConnectedByID(theID, theContinent, inPlayer->GetCitizenPassability());
        }
    }
    if (theResult && !inSkipPlayerChecks && inPlayer != NULL && inPlayer->mSaveVisMap)
        theResult = theTile->IsVisibleTo(inPlayer);
    if (theResult) {
        if (theMap->RTSMap::GetTile(inX + 1, inY) == NULL || theMap->RTSMap::GetTile(inX - 1, inY) == NULL
            || theMap->RTSMap::GetTile(inX, inY - 1) == NULL || theMap->RTSMap::GetTile(inX, inY + 1) == NULL) {
            theResult = false;
        } else {
            theResult = theClass->mTerrainTypes[theTile->mTerrainType];
            if (theResult) {
                if (!theClass->mBuildsOnElevation && !theMap->IsTileFlat(inX, inY)) {
                    theResult = false;
                } else {
                    theResult = !EEGetBlockingUnits(inPlayer, inUnitType, theTile, inIgnoreOwner, theUnits);
                    if (theResult)
                        outFlag = EEGetMovableTileUnits(inPlayer, inUnitType, theTile, inIgnoreOwner, theUnits);
                }
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x64f8c0
// Gives a space wall its energy wall effect
void EECreateSpaceWallEnergyWall(EEComplexUnit* inUnit)
{
    EEEffectHandle theHandle;
    gWorld.GetEffectManager()->CreateUnitEffect(inUnit, EEGraphicEffect::Get(kGraphicEffectSpaceWallEnergyWall), &theHandle, 0, 0, 0);
    inUnit->mFireEffect = theHandle;
}

// FUNCTION: EXE 0x64f8f9
// Gives a space gate its energy wall effect
void EECreateSpaceGateEnergyWall(EEComplexUnit* inUnit)
{
    EEEffectHandle theHandle;
    gWorld.GetEffectManager()->CreateUnitEffect(inUnit, EEGraphicEffect::Get(kGraphicEffectSpaceGateEnergyWall), &theHandle, 0, 0, 0);
    inUnit->mFireEffect = theHandle;
}

// TEMPLATE: EXE 0x64ffca
// Tells whether a unit is an enemy's live unit (and not an unprotected disabled one)
bool EEUUTargetSearch::IsCandidate(EEComplexUnit* inTarget)
{
    return inTarget->mPlayer != this->mPlayer && this->mPlayer->mEnemies[inTarget->mPlayer->GetPlayerID()] != 0
        && inTarget->mHitPoints > 0 && (!inTarget->mIsDisabled || inTarget->IsProtected());
}

// TEMPLATE: EXE 0x65000c
// 0x25000c: scores inTarget against the targeting table row of mMode; the best so far (EEIsAttackReachable finds a tile to
// attack it from) becomes mBest, mSavedLobbyMusic ends the search; a large unit is scored once (mScratch)
bool EEUUTargetSearch::Score(EEComplexUnit* inTarget)
{
    bool theFinal = false;
    EEUnitClass* theClass = inTarget->mUnitClass;
    EEPlayer* theOwner = inTarget->mPlayer;
    EEUnit* theBlocker;
    long theA = -10000;
    long theB = -10000;
    if (theClass->mTileSize > 1) {
        if (std::find(this->mScratch.begin(), this->mScratch.end(), inTarget) != this->mScratch.end())
            return false;
        if (theClass->mTileSize > 1)
            this->mScratch.push_back(inTarget);
    }
    // port: the distance is compared with the reach from the x87 stack, unrounded; the rest uses its stored float
    double theSquared;
    if (this->mUnit->mTileX == this->mX && this->mUnit->mTileY == this->mY)
        theSquared = EEGetHitDistanceSquared(this->mUnit, inTarget, -10000.0f, -10000.0f);
    else
        theSquared = EEGetHitDistanceSquared(this->mUnit, inTarget, this->mCenterX, this->mCenterY);
    float theDistance = theSquared;
    if (theSquared > this->mReachSquared)
        return false;
    if (theOwner->GetPlayerID() == 0 && !EEIsAttackedBy(this->mUnit, inTarget))
        return false;
    if (theClass->mIsWall && !theClass->mIsTower)
        return false;
    if (!EECanTargetClass(this->mUnit, theClass))
        return false;
    if (inTarget->IsFoundation())
        return false;
    if (!EEIsSeenBy(inTarget, this->mUnit->GetPlayer(), true))
        return false;
    if (this->mUnit->IsOnOtherContinentThan(inTarget))
        return false;
    if (theClass->IsPartLeftOut(inTarget))
        return false;
    if (theClass->IsPriest() && !EECanPriestConvert(this->mUnit, inTarget) && !this->mUnit->CanAttackClass(theClass))
        return false;
    if (this->mUnit->mIgnoredTargets.size() != 0 && this->mUnit->IsTargetIgnored(inTarget, true))
        return false;
    float theToHit = gToHitTable.GetAttackFactor(this->mAmmoType, theClass, this->mUnit->mPlayer->GetPlayerID(), theOwner->GetPlayerID());
    if (this->mIsImmobile && this->mMode == 1 && theDistance >= this->mScaledRangeSquared)
        return false;
    if (theDistance < this->mMinRangeSquared)
        return false;
    if (theToHit <= 0.0f)
        return false;
    if (!this->mUnit->mUnitClass->mShootsHigh && !this->mUnit->mStats->mCanFireOverWalls && EEIsLineToUnitBlocked(this->mUnit, inTarget, &theBlocker, &theA, &theB))
        return false;
    float theTargetFAC = inTarget->mStats->mMaxVelocity;
    long theScore = 0;
    if (theClass->mUnitType == EEAIUnitTargetingTable::sTable[this->mMode][5]) {
        theFinal = true;
    } else {
        EEUGAttackUnit* theGoal = dynamic_cast<EEUGAttackUnit*>(inTarget->GetGoal());
        if (theGoal != NULL && theGoal->mTarget->mComplexUnit == this->mUnit)
            theScore = EEAIUnitTargetingTable::sTable[this->mMode][0];
        if (theDistance <= this->mScaledRangeSquared)
            theScore += EEAIUnitTargetingTable::sTable[this->mMode][2];
        if (inTarget->mStats->GetAttack() < (float)this->mAttack)
            theScore += EEAIUnitTargetingTable::sTable[this->mMode][4];
        if (theTargetFAC < this->mMaxVelocity)
            theScore += EEAIUnitTargetingTable::sTable[this->mMode][3];
        if (theTargetFAC == 0.0f || inTarget->mUnitClass->mUnitType == kUnitType14AntiMissileBattery)
            theScore += EEAIUnitTargetingTable::sTable[this->mMode][8];
        long theNear = UMFloatToLong(EEAIUnitTargetingTable::sTable[this->mMode][7] / theDistance);
        long theHit = UMFloatToLong(EEAIUnitTargetingTable::sTable[this->mMode][6] * theToHit);
        theScore += theHit + theNear;
        if (theScore <= this->mBestScore)
            return false;
    }
    U2DPoint<long> theTile;
    theTile.mX = 0;
    theTile.mY = 0;
    if (EEIsAttackReachable(this->mUnit, inTarget, &theTile)) {
        this->mBest = inTarget;
        this->mBestScore = theScore;
        if (theFinal == true || theScore >= EEAIUnitTargetingTable::sTable[this->mMode][9])
            this->mIsDone = true;
    } else {
        this->mUnit->IgnoreTarget(inTarget);
    }
    return false;
}
