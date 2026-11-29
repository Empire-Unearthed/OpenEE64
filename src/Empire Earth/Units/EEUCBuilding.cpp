// C:\EEX\Empire Earth\Units\EEUCBuilding.cpp (__FILE__ 0x4c8f28: the volcano assert, line 261). The buildings' unit
// class: 0x20e58d..0x21005e (after EEUCBomb.cpp; EEUCBuildingPriest.cpp follows). Unit flags: the exe's module set.
// Its ctor is inline (EEUnitClass.cpp's factory). Order: Virtual04, VirtualE0, EruptVolcano (the volcano erupts),
// CreateUnitAt, CreateUnit, the wall/tower helpers (0x20ea01..0x20ed72: Fn20EBDA = the map quarter a tile faces),
// Virtual44, Virtual74, Virtual78, Virtual84, ReleaseUnit, VirtualA8, Virtual98, VirtualA0, VirtualB4, VirtualBC,
// VirtualB8, UpdateArmed, then EECalamityManager::GetCalamityClass<EECCVolcano>.
#include <windows.h>
#include <stdio.h>
#include <typeinfo>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/USingleton.h"
#include "lle/U2DPoint.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEAIContinentManager.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAirTrafficControl.h"
#include "ee/EECalamityManager.h"
#include "ee/EECalamityClass.h"
#include "ee/EELocationCalamityClass.h"
#include "ee/EECCVolcano.h"
#include "ee/EEUnitVectorItem.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUGAttackGround.h"
#include "ee/EEUGExplore.h"
#include "ee/EEGhostUnit.h"
#include "ee/EECPIntelligence.h"
#include "ee/EEGameVariant.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEGraphicObject.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGUnloadTransport.h"
#include "ee/EEUCFortress.h"
#include "ee/EEModOverride.h"   // DEVIATION (AoC as a mod): the mark EE_OVERRIDABLE

// 0x446ff0/0x446ff4: the unit's named constants (one .rdata copy per unit)
static const float kBuildingLift = 0.001f;      // 0x446ff0 (a building sits just above the ground)
static const float kBuildingSunk = -2.0f;       // 0x446ff4 (VirtualA0 6000: below it the building is gone)

// FUNCTION: EXE 0x60e58d
// Puts docks and navy yards on the water plane and lifts other buildings just above the ground
void EEUCBuilding::GroundLocation(GE3DPoint& ioLocation)
{
    if (this->mUnitType == kUnitTypeDock || this->mUnitType == kUnitTypeNavyYard)
        ioLocation.SetZ(0.0f);
    else
        ioLocation.SetZ(ioLocation.GetZ() + kBuildingLift);
}

// FUNCTION: EXE 0x60e5b8
// Picks the first fully healed garrisoned unit that should leave (a human's unit whose rally queue has a goal, a unit
// with a goal, or one with an explore order) as the exiting unit; returns whether one was picked
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x600a5c)
bool EEUCBuilding::SelectUnitToRelease(EEComplexUnit* inUnit)
{
    bool theResult = false;
    unsigned long theCount = inUnit->mCargo.size();
    for (unsigned long i = 0; i < theCount; i++) {
        EEComplexUnit* theCargo = inUnit->mCargo[i];
        if (theCargo->GetHitPoints() == theCargo->GetStats()->mMaxHitPoints) {
            bool theLeave = false;
            if (theCargo->GetPlayer()->IsHuman()) {
                long theKind = theCargo->GetUnitClass()->mFamily;
                if (theKind == kUnitFamilyAircraft || theKind == kUnitFamilySpaceFighter) {
                    if (!inUnit->mGoalQueues[1].IsShiftMode() && inUnit->GetQueuedGoal(1) != NULL)
                        theLeave = true;
                } else if (theKind == kUnitFamilyBomber) {
                    if (!theCargo->GetUnitClass()->mIsParatrooperBomber) {
                        if (!inUnit->mGoalQueues[2].IsShiftMode() && inUnit->GetQueuedGoal(2) != NULL)
                            theLeave = true;
                    } else {
                        if (!inUnit->mGoalQueues[4].IsShiftMode() && inUnit->GetQueuedGoal(4) != NULL)
                            theLeave = true;
                    }
                } else {
                    if (!inUnit->mGoalQueues[3].IsShiftMode() && inUnit->GetQueuedGoal(3) != NULL)
                        theLeave = true;
                }
            }
            if (theLeave || theCargo->mGoalState != NULL) {
                inUnit->SetExitingUnitID(theCargo->mUnitID);
                theResult = true;
                if (theCargo->mGoalState != NULL && theCargo->GetPlayer()->IsHuman() && !theCargo->mIsDetachedFromAI) {
                    theCargo->mGoalQueues[0].Clear();
                    theCargo->RefreshGoals();
                    theCargo->RefreshActiveGoal();
                }
            }
            if (theCargo->GetQueueGoals(1).size() > 0) {
                EEUnitGoal* theGoal = theCargo->mGoalQueues[1].GetFront();
                EEUGExplore* theExplore = dynamic_cast<EEUGExplore*>(theGoal);
                if (theGoal != NULL) {
                    theCargo->mGoalQueues[0].Clear();
                    inUnit->SetExitingUnitID(theCargo->mUnitID);
                    if (theExplore != NULL) {
                        theCargo->StartAction(kActionFindUnexploredArea);
                        theCargo->GetUnitClass()->ActionChanged(theCargo);
                    }
                    theResult = true;
                }
            }
        }
        if (theResult)
            break;
    }
    return theResult;
}

// FUNCTION: EXE 0x60e809
// Erupts a volcano: gives it an attack-ground goal at a random spot near it; returns true
bool EEUCBuilding::EruptVolcano(EEComplexUnit* inUnit)
{
    EECCVolcano* theVolcanoClass = NULL;
    GE3DPoint thePosition;
    GE3DPoint theTarget;
    if (!USingleton<EECalamityManager>::GetInstance()->GetCalamityClass(9, theVolcanoClass))
        ESVerify(__FILE__, 261, "EECalamityManager::Instance()->FindCalamityClass(keectVolcano, theVolcanoClass)"); // the original assert text (provisional names here)
    inUnit->GetPosition(thePosition);
    theVolcanoClass->GetRandomLocation(thePosition, theTarget);
    inUnit->SetGoal(new EEUGAttackGround(theTarget, false), 0, 0);
    return true;
}

// FUNCTION: EXE 0x60e8ae
// Creates a building at a placement: docks and navy yards on the water plane, others (not the camera object) lifted
// just above it
EEUnit* EEUCBuilding::CreateUnitAt(GETransformation& inTransformation, long inPlayer, bool inIsFoundation,
                                   EEUnit* inCreator)
{
    GETransformation theTransformation(inTransformation);
    if (this->mUnitType == kUnitTypeDock || this->mUnitType == kUnitTypeNavyYard) {
        theTransformation.SetX(theTransformation.GetX());
        theTransformation.SetZ(0.0f);
    } else if (this->mUnitType != kUnitTypeCameraObject)
        theTransformation.SetZ(theTransformation.GetZ() + kBuildingLift);
    return EEUnitClass::CreateUnitAt(theTransformation, inPlayer, inIsFoundation, inCreator);
}

// FUNCTION: EXE 0x60e909
// Creates a building on a tile's centre (docks and navy yards at water level, off-map tiles at the -10000 sentinel)
EEUnit* EEUCBuilding::CreateUnit(long inX, long inY, long inPlayer, bool inIsFoundation, EEUnit* inCreator)
{
    GE3DPoint theCenter;
    GE3DPoint theGround;
    GETransformation theTransformation;
    if (this->mUnitType == kUnitTypeDock || this->mUnitType == kUnitTypeNavyYard) {
        theTransformation.SetX(inX + 0.5f);
        theTransformation.SetY(inY + 0.5f);
        theTransformation.SetZ(0.0f);
    } else if (::gWorld.mMap->GetTile(inX, inY) != NULL) {
        theCenter.SetX(inX + 0.5f);
        theCenter.SetY(inY + 0.5f);
        ::gWorld.mMap->GetGroundPoint(theCenter, theGround);
        theGround.SetZ(theGround.GetZ() + kBuildingLift);
        theTransformation.SetX(theGround.GetX());
        theTransformation.SetY(theGround.GetY());
        theTransformation.SetZ(theGround.GetZ());
    } else {
        theTransformation.SetX(-10000.0f);
        theTransformation.SetY(-10000.0f);
    }
    return EEUnitClass::CreateUnitAt(theTransformation, inPlayer, inIsFoundation, inCreator);
}

// FUNCTION: EE 0x600e64
// Returns the map quarter (0..3) a tile faces from the middle of the map
// DEVIATION (AoC as a mod): Empire Earth's, in both games (Art of Conquest's text has none: its callers ask
// EEGetFacingQuarter, which with no space map is this text); the FUNCTION mark is Empire Earth.exe's only
// port: theAngle is a double: the original keeps it on the x87 stack, unrounded
long EEUCBuilding::GetFacingQuarter(long inX, long inY)
{
    GEVector theDirection;
    EEMap* theMap = ::gWorld.mMap;
    long theResult = 2;
    float theX = (float)inX;
    float theY = (float)inY;
    float theMiddleY = (float)theMap->mSize * 0.5f;
    float theMiddleX = theMiddleY;
    long theCenterX = theMap->mSize / 2;
    long theCenterY = theCenterX;
    if (inX != theCenterX || inY != theCenterY) {
        theDirection.SetX(theMiddleX - theX);
        theDirection.SetY(theMiddleY - theY);
        theDirection.SetZ(0.0f);
        theDirection.Normalize();
        double theAngle = UMArcTan2(-theDirection.GetX(), theDirection.GetY());
        if (theAngle <= 0.78539819f && theAngle >= -0.78539819f)
            theResult = 0;
        else if (theAngle <= -0.78539819f && theAngle >= -2.3561945f)
            theResult = 2;
        else if (theAngle <= 2.3561945f && theAngle >= 0.78539819f)
            theResult = 3;
        else
            theResult = 1;
    }
    return theResult;
}

// FUNCTION: EXE 0x60ebda
// Returns the map quarter (0..3) a tile faces from the middle of its continent (space maps) or of the map
// DEVIATION (AoC as a mod): Art of Conquest's function, now in both games (EEPreviewPlacement asks it; with no space
// map, the case of the base game, it is EEUCBuilding::GetFacingQuarter's text)
// port: theAngle is a double: the original keeps it on the x87 stack, unrounded
long EEGetFacingQuarter(long inX, long inY)
{
    GEVector theDirection;
    EEMap* theMap = ::gWorld.mMap;
    long theResult = 2;
    float theX = (float)inX;
    float theY = (float)inY;
    long theCenterX;
    long theCenterY;
    float theMiddleX;
    float theMiddleY;
    EEAIContinent* theContinent = NULL;
    if (theMap->mTerrainMesh.GetIsSpaceMap())
        theContinent = gContinentManager.GetContinentAt(inX, inY);
    if (theContinent != NULL) {
        theCenterX = theContinent->mHull.GetCenter().mX;
        theCenterY = theContinent->mHull.GetCenter().mY;
        theMiddleX = (float)theCenterX;
        theMiddleY = (float)theCenterY;
    } else {
        theMiddleY = (float)theMap->mSize * 0.5f;
        theMiddleX = theMiddleY;
        theCenterX = theMap->mSize / 2;
        theCenterY = theCenterX;
    }
    if (inX != theCenterX || inY != theCenterY) {
        theDirection.SetX(theMiddleX - theX);
        theDirection.SetY(theMiddleY - theY);
        theDirection.SetZ(0.0f);
        theDirection.Normalize();
        double theAngle = UMArcTan2(-theDirection.GetX(), theDirection.GetY());
        if (theAngle <= 0.78539819f && theAngle >= -0.78539819f)
            theResult = 0;
        else if (theAngle <= -0.78539819f && theAngle >= -2.3561945f)
            theResult = 2;
        else if (theAngle <= 2.3561945f && theAngle >= 0.78539819f)
            theResult = 3;
        else
            theResult = 1;
    }
    return theResult;
}

// FUNCTION: EXE 0x60ed11
// Returns the map quarter the unit's tile faces
// DEVIATION (AoC as a mod): Art of Conquest's function, now in both games (the scenario editor's move asks it)
long EEGetUnitFacingQuarter(EEComplexUnit* inUnit)
{
    return EEGetFacingQuarter(inUnit->GetTileX(), inUnit->GetTileY());
}

// FUNCTION: EE 0x600f4c
// Returns the map quarter the unit's tile faces
// DEVIATION (AoC as a mod): Empire Earth's, in both games (Art of Conquest's text has none: its callers ask
// EEGetUnitFacingQuarter); the FUNCTION mark is Empire Earth.exe's only
long EEUCBuilding::GetUnitFacingQuarter(EEComplexUnit* inUnit)
{
    return this->GetFacingQuarter(inUnit->GetTileX(), inUnit->GetTileY());
}

// FUNCTION: EXE 0x60ed72
// Returns the first living targetable building found in rings 1..19 around a unit's tile
// DEVIATION (AoC as a mod): Empire Earth's text, in both games (Empire Earth.exe 0x600f60)
EEUnit* EEUCBuilding::FindNearestTargetBuilding(EEUnit* inUnit)
{
    std::vector<EETileCoordinate> theTiles;
    EEUnit* theResult = NULL;
    EEMap* theMap = ::gWorld.mMap;
    for (unsigned long theRing = 1; theResult == NULL && theRing < 0x14; theRing++) {
        EEGetSquareRingTiles(inUnit->GetTileX(), inUnit->GetTileY(), theRing, theTiles);
        for (std::vector<EETileCoordinate>::iterator theTile = theTiles.begin();
             theResult == NULL && theTile != theTiles.end(); theTile++) {
            EEMapTile* theMapTile = theMap->GetTile(theTile->mX, theTile->mY);
            if (theMapTile == NULL)
                continue;
            for (RTSTileUnitNode* theNode = theMapTile->mUnits; theNode != NULL; theNode = theNode->mNext) {
                EEUnit* theUnit = theNode->mUnit;
                if (theUnit != NULL && theUnit->mUnitClass->IsLandBuilding() && theUnit->mHitPoints > 0 &&
                    EEUUGetIsUnitClassTargetable(theUnit->GetUnitClass())) {
                    theResult = theUnit;
                    break;
                }
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x60ee56
// Lists the tiles around a building; an airport's include its runway (four times its size toward its facing)
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x601041): the quarter is
// EEGetFacingQuarter's, which with no space map is EEUCBuilding::GetFacingQuarter's
void EEUCBuilding::GetSurroundingTiles(EEComplexUnit* inUnit, std::vector<EETileCoordinate>& outTiles, long inCorners,
                             bool inAppend)
{
    float theTop = 0.0f;
    float theLeft = 0.0f;
    float theBottom = 0.0f;
    float theRight = 0.0f;
    if (!inAppend)
        outTiles.clear();
    if (this->mUnitType == kUnitTypeAirport) {
        EEComplexUnit* theUnit = inUnit->mComplexUnit;
        while (theUnit->mPreviousPart != NULL)
            theUnit = theUnit->mPreviousPart;
        long theSize = theUnit->mUnitClass->GetTileSize();
        long theY = theUnit->GetTileY();
        long theX = theUnit->GetTileX();
        switch (EEGetFacingQuarter(theX, theY)) {
        case 0:
            theLeft = (float)theX;
            theRight = (float)(theX + theSize);
            theBottom = (float)theY;
            theTop = (float)(theY + theSize * 4);
            break;
        case 1:
            theLeft = (float)theX;
            theRight = (float)(theX + theSize);
            theBottom = (float)(theY + theSize * -3);
            theTop = (float)(theY + theSize);
            break;
        case 2:
            theLeft = (float)theX;
            theRight = (float)(theX + theSize * 4);
            theBottom = (float)theY;
            theTop = (float)(theY + theSize);
            break;
        case 3:
            theLeft = (float)(theX + theSize * -3);
            theRight = (float)(theX + theSize);
            theBottom = (float)theY;
            theTop = (float)(theY + theSize);
            break;
        }
        EEGetBlockRing(inCorners, UMFloor(theLeft), UMFloor(theBottom), UMFloor(theRight - theLeft),
                   -UMFloor(theBottom - theTop), outTiles, inAppend);
    } else
        EEUnitClass::GetSurroundingTiles(inUnit, outTiles, inCorners, inAppend);
}

// FUNCTION: EXE 0x60f015
// Handles a building's new action: retargets to the nearest building, dies with its linked part, opens the airport,
// asks takeoff clearance or launches the next plane; other actions use the common handling
void EEUCBuilding::ActionChanged(EEComplexUnit* inUnit)
{
    switch (inUnit->mCommand ? inUnit->mCommand->mType : 0) {
    case kActionSearchForSecondaryTarget: {
        EEUGAttackUnit* theGoal = dynamic_cast<EEUGAttackUnit*>(inUnit->GetGoal());
        if (theGoal != NULL && theGoal->mTarget != NULL) {
            EEUnit* theTarget = this->FindNearestTargetBuilding(theGoal->mTarget);
            if (theTarget != NULL)
                theGoal->SetTarget(theTarget);
        }
        return;
    }
    case kActionTrackEnemyUnit:
        return;
    case kActionDying:
        inUnit->SetResourceAmount(0);
        if (inUnit->mNextPart != NULL) {
            inUnit->mNextPart->StartAction(kActionDying);
            inUnit->mNextPart->mUnitClass->ActionChanged(inUnit->mNextPart);
        }
        this->HandleActionChanged(inUnit);
        return;
    case kActionResourcesRotting:
        inUnit->SetResourceAmount(0);
        break;
    case kActionPrepareToMove:
        if (inUnit->mUnitClass->mAIKind == kAIKindAircraftCarrier || inUnit->mUnitClass->mAIKind == kAIKindSpaceCarrier)   // DEVIATION (AoC as a mod): also a space carrier, by its AI kind (Art of Conquest named the unit)
            break;
        return;
    case kActionAirportOpen:
        inUnit->SetExitingUnitID(-1);
        return;
    case kActionWaitForTakeoffClearance:
        if (inUnit->mExitingUnitID != -1) {
            EEComplexUnit* theCargo = inUnit->FindPassenger(inUnit->mExitingUnitID);
            if (theCargo != NULL)
                theCargo->mPlayer->mAirTraffic[theCargo->mUnitClass->mAirTrafficType - 1]->QueueRequest(inUnit, theCargo, 0);
        }
        return;
    case kActionLaunchNextAirplane:
        this->ReleaseUnit(inUnit);
        return;
    }
    this->HandleActionChanged(inUnit);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBuilding.cpp
// FUNCTION: EE 0x60135e
// Sets up a new building (built, its resource stock, regeneration); an airport turns to its map quarter
// DEVIATION (AoC as a mod): opened for override: an expansion sets up a new building by its own rule (Art of Conquest:
// a navy yard's facing)
EE_OVERRIDABLE(simulation)
void EEUCBuilding::UnitCreated(EEComplexUnit* inUnit)
{
    inUnit->SetBuilt(0, 1, 1);
    EEUnitClass::UnitCreated(inUnit);
    inUnit->SetResourceType(this->mResourceType);
    if (inUnit->mResourceType != kResourceNone)
        inUnit->SetResourceAmount(this->mResourceAmount);
    inUnit->SetRegenerationTimer(1000);
    if (this->mUnitType == kUnitTypeAirport) {
        GETransformation theTransformation(inUnit->mPhysicalModel.GetLocation());
        long theQuarter = this->GetUnitFacingQuarter(inUnit);
        inUnit->SetFacing(theQuarter);
        switch (theQuarter) {
        case 0: theTransformation.SetOrientationYPR(0.0f, 0.0f, 0.0f); break;
        case 1: theTransformation.SetOrientationYPR(3.1415927f, 0.0f, 0.0f); break;
        case 2: theTransformation.SetOrientationYPR(-1.5707964f, 0.0f, 0.0f); break;
        case 3: theTransformation.SetOrientationYPR(1.5707964f, 0.0f, 0.0f); break;
        }
        inUnit->mPhysicalModel.SetLocation(theTransformation);
    }
}
#endif   // EE_AOC

// FUNCTION: EXE 0x60f2ae
// Adds the building to every tile of its footprint
void EEUCBuilding::AddToTile(EEUnit* inUnit)
{
    EEAddToFootprintTiles(inUnit);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBuilding.cpp
// FUNCTION: EE 0x60147b
// Launches the exiting unit: places it at the exit (runway or tag point), gives it the building's rally goals or
// its own (else loads it back) and starts its takeoff from this home base
// DEVIATION (AoC as a mod): opened for override: an expansion releases a building's units by its own rules
// (Art of Conquest: the navy yard's queue, rally unloads, carriers)
EE_OVERRIDABLE(simulation)
void EEUCBuilding::ReleaseUnit(EEComplexUnit* inUnit)
{
    GEOrientation theOrientation;
    GE3DPoint thePosition(0.0f, 0.0f, 0.0f);
    GETransformation theTransformation(inUnit->mPhysicalModel.GetLocation());
    std::deque<EEUnitGoal*>::iterator theIterator;
    long theQueue = 0;
    unsigned long theCargoID = inUnit->mExitingUnitID;
    if (UIsNone32(theCargoID))
        return;
    thePosition.SetX((float)inUnit->GetTileX() + (float)this->mTileSize * 0.5f);
    thePosition.SetY((float)inUnit->GetTileY() + (float)this->mTileSize * 0.5f);
    thePosition.SetZ(inUnit->mTile->mHeight);
    float theYaw;
    if (inUnit->mUnitClass->mAirTrafficType == 1) {
        switch (inUnit->mFacing) {
        case 0: theYaw = 0.0f; break;
        case 1: theYaw = 3.1415927f; break;
        case 2: theYaw = -1.5707964f; break;
        default: theYaw = 1.5707964f; break;
        }
    } else {
        inUnit->mPhysicalModel.GetLocation().ConvertToOrientation(theOrientation);
        theYaw = theOrientation.GetYaw();
        EETagPointList* thePoints = inUnit->GetModel()->mTagPoints[inUnit->GetAnimation()];
        EEComplexUnit* theCargo = inUnit->FindPassenger(theCargoID);
        if (theCargo != NULL) {
            if (thePoints != NULL && !thePoints->mPoints.empty()) {
                thePoints->Scale(theTransformation, inUnit->mStats->GetScale());
                thePoints->mPoints[0]->GetPoint(theCargo->mPhysicalModel.GetFrame(), theTransformation, thePosition);
            }
            theCargo->mPhysicalModel.SetScale(theCargo->mStats->GetScale()
                * ((thePosition.GetZ() * 0.5f) / theCargo->mUnitClass->GetCruiseAltitude() + 0.5f));
        }
    }
    theTransformation.SetPosition(thePosition.GetX(), thePosition.GetY(), thePosition.GetZ());
    theTransformation.SetOrientationYPR(theYaw, 0.0f, 0.0f);
    EEComplexUnit* theCargo = inUnit->UnloadCargoByID(theCargoID, theTransformation);
    theCargo->mOrientation = GEOrientation(theYaw, 0.0f, 0.0f);
    bool theCarrier = inUnit->mUnitClass->mUnitType == kUnitTypeS11EnterpriseAircraftCarrier;
    EEUnitGoal* theGoal = NULL;
    if (!theCargo->mGoalQueues[1].mGoals.empty()) {
        theIterator = theCargo->GetQueueGoals(1).begin();
        for (; theIterator != theCargo->GetQueueGoals(1).end(); ++theIterator) {
            EEUGAttackUnit* theAttack = dynamic_cast<EEUGAttackUnit*>(*theIterator);
            EEUnitGoal* theCopy;
            if (theAttack != NULL) {
                if (theAttack->Suits(theCargo) && theAttack->mTarget != NULL && theAttack->mTarget->mHitPoints > 0)
                    theCopy = theAttack->Clone();
                else {
                    GE2DPoint theTarget((float)theAttack->mTarget->GetTileX(), (float)theAttack->mTarget->GetTileY());
                    theCopy = new EEUGLocation(theTarget, false, true, false, 0.0f, false, false);
                }
            } else if ((*theIterator)->Suits(theCargo))
                theCopy = (*theIterator)->Clone();
            else {
                (*theIterator)->GetGoalLocation(thePosition);
                theCopy = new EEUGLocation(&thePosition, false, true, false, 0.0f, false, false);
            }
            theCargo->QueueGoal(theCopy, 0);
        }
    } else {
        if (theCarrier)
            theQueue = 1;
        else if (theCargo->mUnitClass->mCategory == kUnitCategoryAirplane) {
            unsigned long theKind = theCargo->mUnitClass->mFamily;
            if (theKind == kUnitFamilyAircraft)
                theQueue = 1;
            else if (theKind == kUnitFamilyBomber)
                theQueue = 2;
            else
                theQueue = 3;
        }
        if (theQueue != 0)
            theGoal = inUnit->GetQueuedGoal(theQueue);
        if (!theCargo->mPlayer->IsHuman() || theGoal == NULL) {
            if (theCargo->GetGoal() != NULL)
                theGoal = theCargo->GetGoal();
            if (theGoal == NULL) {
                // DEVIATION (AoC as a mod): LoadCargo's wider argument list (its third argument false: Empire Earth's load)
                inUnit->LoadCargo(theCargo, false, 0);
                if (theCargo == NULL)
                    return;
                theCargo->mPlayer->mAirTraffic[theCargo->mUnitClass->mAirTrafficType - 1]->RemoveFromTakeoffQueues(theCargo);
                inUnit->SetExitingUnitID(-1);
                return;
            }
        }
        if (!theCargo->mIsDetachedFromAI && (theCargo->mPlayer->IsHuman() || theCargo->GetGoal() == NULL)) {
            theCargo->ClearGoalQueue(0);
            theIterator = inUnit->mGoalQueues[theQueue].mGoals.begin();
            for (; theIterator != inUnit->mGoalQueues[theQueue].mGoals.end(); ++theIterator) {
                EEUGAttackUnit* theAttack = dynamic_cast<EEUGAttackUnit*>(*theIterator);
                if (theAttack != NULL) {
                    if (theAttack->Suits(theCargo) && theAttack->mTarget != NULL && theAttack->mTarget->mHitPoints > 0)
                        theGoal = theAttack->Clone();
                    else {
                        GE2DPoint theTarget((float)theAttack->mTarget->GetTileX(), (float)theAttack->mTarget->GetTileY());
                        theGoal = new EEUGLocation(theTarget, false, true, false, 0.0f, false, false);
                    }
                } else if (theGoal->Suits(theCargo))
                    theGoal = (*theIterator)->Clone();
                else {
                    theGoal->GetGoalLocation(thePosition);
                    theGoal = new EEUGLocation(&thePosition, false, true, false, 0.0f, false, false);
                }
                theCargo->QueueGoal(theGoal, 0);
            }
        }
    }
    theCargo->SetHomeBase(inUnit);
    theCargo->StartAction(kActionTakeoff);
    theCargo->mUnitClass->ActionChanged(theCargo);
    inUnit->SetExitingUnitID(-1);
}
#endif   // EE_AOC

// FUNCTION: EXE 0x60fb6c
// Loads the building class's media
void EEUCBuilding::LoadMedia(EEPlayer* inPlayer)
{
    EEUnitClass::LoadMedia(inPlayer);
}

// FUNCTION: EXE 0x60fb78
// Removes the building from every tile of its footprint
void EEUCBuilding::RemoveFromTile(EEUnit* inUnit)
{
    EERemoveFromFootprintTiles(inUnit);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBuilding.cpp
// FUNCTION: EE 0x601a4b
// Answers the building triggers (fall finished, enemy spotted when built, plane to launch, volcano target, secondary
// target, launch requests, takeoff clearance); others go to the common unit class
// DEVIATION (AoC as a mod): opened for override: an expansion answers a building's triggers by its own rules (Art of
// Conquest: only the Capitol stays a calamity's target)
EE_OVERRIDABLE(simulation)
long EEUCBuilding::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    long theResult = 0;
    bool theFlag = false;
    switch (inEvent) {
    case kTriggerDyingAnimationFinished:
        // DEVIATION (AoC as a mod): the role sinks_on_death (Art of Conquest named the unit types without it)
        if (!inUnit->mUnitClass->HasRole(kUnitRoleSinksOnDeath) || inUnit->mPhysicalModel.GetLocation().GetZ() < kBuildingSunk)
            theResult = 1;
        break;
    case kTriggerEnemyUnitSpotted:
        if (inUnit->mIsBuilt)
            theResult = EEUnitClass::EvaluateCondition(inUnit, inEvent);
        break;
    case kTriggerAirplaneAvailableToLaunch:
        theFlag = this->SelectUnitToRelease(inUnit);
        break;
    case kTriggerChooseRandomVolcanoTarget:
        theFlag = this->EruptVolcano(inUnit);
        break;
    case kTriggerSecondaryTargetFound: {
        EEUGAttackUnit* theGoal = dynamic_cast<EEUGAttackUnit*>(inUnit->GetGoal());
        theFlag = theGoal != NULL && theGoal->mTarget->mHitPoints > 0;
        break;
    }
    default:
        theResult = EEUnitClass::EvaluateCondition(inUnit, inEvent);
        break;
    case kTriggerNoLaunchRequests:
        if (inUnit->mPlayer->mAirTraffic[inUnit->mUnitClass->mAirTrafficType - 1]->GetQueueLength(inUnit) == 0 ||
            inUnit->mExitingUnitID == -1)
            theResult = 1;
        break;
    case kTriggerTakeoffClearanceGranted: {
        long theID = inUnit->mExitingUnitID;
        if (theID != -1) {
            EEComplexUnit* theCargo = inUnit->FindPassenger(theID);
            if (theCargo != NULL)
                theFlag = theCargo->mIsClearanceGranted;
            else {
                inUnit->SetExitingUnitID(-1);
                EEUnit* theUnit = ::gWorld.GetUnit(theID);
                if (theUnit != NULL && theUnit->mComplexUnit != NULL)
                    inUnit->mPlayer->mAirTraffic[inUnit->mUnitClass->mAirTrafficType - 1]->RemovePlane(inUnit,
                                                                                         theUnit->mComplexUnit);
            }
        }
        break;
    }
    case kTriggerLaunchedAirplane:
        theResult = 1;
        break;
    }
    if (theFlag)
        theResult = 1;
    return theResult;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x60fd56
// Unloads the building class's media
void EEUCBuilding::UnloadMedia(EEPlayer* inPlayer)
{
    EEUnitClass::UnloadMedia(inPlayer);
}

// FUNCTION: EXE 0x60fd62
// Updates the water ripples of a living dock or navy yard when the effect detail allows them
void EEUCBuilding::UpdateEffects(EEComplexUnit* inUnit)
{
    if ((this->mUnitType == kUnitTypeDock || this->mUnitType == kUnitTypeNavyYard) && this->mRippleEffect != NULL && inUnit->mHitPoints != 0 &&
        this->mRippleEffect->mDetailLevel <= gEffectDetail)
        this->UpdateRipples(inUnit);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBuilding.cpp
// FUNCTION: EE 0x601c1f
// Runs a building's tick: unarmed ones update as buildings, armed ones fight
// DEVIATION (AoC as a mod): opened for override: an expansion's building tick is its own (Art of Conquest: walls and
// houses, priests, the Capitol's power, the Robotic Farm's food)
EE_OVERRIDABLE(simulation)
void EEUCBuilding::Update(EEComplexUnit* inUnit)
{
    if (this->mAttack == 0.0f) {
        if (inUnit->mCurrentPhysicsAction == 2 && this->mPhysicsModel != NULL && inUnit->GetTileX() != -10000)
            this->mPhysicsModel->Step(inUnit);
        this->UpdateBuilding(inUnit);
    } else
        this->UpdateArmed(inUnit);
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBuilding.cpp
// FUNCTION: EE 0x601c74
// Runs an armed building's tick (physics, turrets, timers, animation, sound) and fires on its attack frame; skips
// standing foundations
// DEVIATION (AoC as a mod): opened for override: an expansion's armed building tick is its own (Art of Conquest: a
// disabled one waits, the camouflage timer runs)
EE_OVERRIDABLE(simulation)
void EEUCBuilding::UpdateArmed(EEComplexUnit* inUnit)
{
    long theFrame = inUnit->mPhysicalModel.GetFrame();
    if (inUnit->IsFoundation() && inUnit->mHitPoints > 0 && inUnit->mCurrentPhysicsAction != 2)
        return;
    if (this->mPhysicsModel != NULL && inUnit->GetTileX() != -10000) {
        this->mPhysicsModel->Step(inUnit);
        inUnit->UpdateTurrets();
    }
    inUnit->UpdateOrbitals();
    inUnit->UpdateReloadTimer();
    inUnit->UpdateTargetSearchTimer();
    long theAttack = this->Animate(inUnit);
    this->RefreshSound(inUnit);
    switch (inUnit->mCommand ? inUnit->mCommand->mType : 0) {
    case kActionAttackEnemyUnit:
    case kActionAttackLocation:
    case kActionTrackEnemyUnit:
    case kActionWaitForReload:
        this->FireOnAttackFrame(inUnit, theAttack, theFrame);
        break;
    case kActionUnitRotting: {
        long theTime = inUnit->mRottingAwayTime - gPhysics->mTickTimeMs;
        if (theTime < 0)
            theTime = 0;
        inUnit->SetRottingAwayTime(theTime);
        break;
    }
    }
}
#endif   // EE_AOC

// TEMPLATE: EXE 0x60fff7
// EECalamityManager::GetCalamityClass<EECCVolcano> (inline in ee/EECalamityManager.h)

// ICF-FOLDED: EXE 0x61033d
// Adds the fortress to the map regions as a building
// (no address of its own: the same body as EEUCFortress::AddToRegion, which ICF kept)
void EEUCBuilding::AddToRegion(EEUnit* inUnit)
{
    EEAddBuildingRegion(inUnit);
}

// ICF-FOLDED: EXE 0x418aa9
// (no address of its own: folded into the shared `mov al, 1; ret` body the vtable slot points at)
bool EEUCBuilding::IsBuilding()
{
    return true;
}

// ICF-FOLDED: EXE 0x418aa9
// (no address of its own: folded into the shared `mov al, 1; ret` body the vtable slot points at)
bool EEUCBuilding::IsLandBuilding()
{
    return true;
}

// ICF-FOLDED: EXE 0x61034a
// Removes the fortress from the map regions as a building
// (no address of its own: the same body as EEUCFortress::RemoveFromRegion, which ICF kept)
void EEUCBuilding::RemoveFromRegion(EEUnit* inUnit)
{
    EERemoveBuildingRegion(inUnit);
}
