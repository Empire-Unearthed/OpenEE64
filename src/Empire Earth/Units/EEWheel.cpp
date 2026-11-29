// C:\EEX\Empire Earth\Units\EEWheel.cpp (file name inferred: no __FILE__; the class name, as the codebase names its files).
// A unit model's wheels and some cdecl unit helpers: 0x23c83a..0x23ceca. Unit flags: the exe's module set.
// Data: the name key "wheel" 0x564488 (a plain global: its dtor is unguarded); vtable 0x449af0; the unit's named
// floats 0x449ae8.. (.rdata).
#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/GEModel.h"
#include "lle/GELOD.h"

#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEWheel.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEMapDimensions.h"
#include "ee/EEGlobalConstants.h"
#include "ee/EEAIKindIDs.h"
#include "ee/RTSWorld.h"   // DEVIATION (AoC as a mod): EEGetLandContinentOf reads the world's map
#include "ee/EEWorld.h"   // DEVIATION (AoC as a mod)
#include "ee/EEMap.h"   // DEVIATION (AoC as a mod)


const UString kWheelName("wheel");
const float kMinimumWheelDistance = 0.1f;   // 0x449ae8
// SYNTHETIC: EXE 0x63c83a   (wrapper)
// SYNTHETIC: EXE 0x63c844   (ctor)
// SYNTHETIC: EXE 0x63c855   (registrar)
// SYNTHETIC: EXE 0x63c861   (dtor)

// FUNCTION: EXE 0x63c86c
// Creates a wheel for a model part, its radius half the part's bounding-box height, unturned
EEWheel::EEWheel(GEModel* inModel)
{
    this->mModel = inModel;
    this->mRadius = inModel->GetBoundingBox(0).GetHeight() * 0.5f;
    this->mAngle = 0.0f;
}

// SYNTHETIC: EXE 0x63c895
// (the scalar deleting destructor, emitted with the vtable)

// FUNCTION: EXE 0x63c8b1
// Creates a copy of a wheel (model part, radius and angle)
EEWheel::EEWheel(const EEWheel& inWheel)
{
    this->mModel = inWheel.mModel;
    this->mRadius = inWheel.mRadius;
    this->mAngle = inWheel.mAngle;
}

// FUNCTION: EXE 0x63c8d2
// Destroys the wheel (nothing to release)
EEWheel::~EEWheel()
{
}

// FUNCTION: EXE 0x63c8d9
// Returns whether a model part is a wheel (its name starts with "wheel", any case)
bool EEIsWheelModel(GEModel* inModel)
{
    return inModel->GetName().EqualsIgnoreCase(kWheelName, kWheelName.GetLength());
}

// FUNCTION: EXE 0x63c8ff
// Rolls the wheel back by the unit's travel this tick (speed or turn rate, whichever is the larger share of its top)
// over its scaled radius, in physics actions 0, 4 and 5 above a tenth of the top; wraps the angle by a full turn
// port: theCircumference, theTurn are doubles: the original keeps them on the x87 stack, unrounded
void EEWheel::Update(EEComplexUnit* inUnit)
{
    double theCircumference = inUnit->mPhysicalModel.GetScale() * this->mRadius;
    EEUnitStats* theStats = inUnit->mStats;
    if (!(theCircumference < -0.0001f) && !(theCircumference > 0.0001f))
        return;
    unsigned long theMode = inUnit->mCurrentPhysicsAction;
    if (theMode != 0 && theMode != 4 && theMode != 5)
        return;
    float theSpeed = inUnit->mVelocity;
    float theDistance = theStats->GetInverseMaxVelocity() * (theSpeed < 0.0f ? -theSpeed : theSpeed);
    float theYaw = inUnit->mAngularVelocity.mYaw;
    double theTurn = theStats->GetInverseMaxAngularVelocity() * (theYaw < 0.0f ? -theYaw : theYaw);
    if (theDistance > theTurn)
        theTurn = theDistance;
    if (!(theTurn >= kMinimumWheelDistance))
        return;
    this->mAngle -= gPhysics->GetTickSeconds() * theStats->GetMaxVelocity() * theTurn / theCircumference;
    // wrap by a full turn (adding pi made the wheel jump half a turn at each wrap)
    while (this->mAngle < -3.1415927f)
        this->mAngle += 2.0f * 3.1415927f;
}

// FUNCTION: EXE 0x63cd32
// Picks a point 4..12 tiles from the unit along its goal-to-unit heading (+-20 degrees) on its land continent, up to
// 13 tries; returns whether found, else writes its position ((0, 0) when it has no goal)
// cdecl with a real GE2DPoint output: EEComplexUnit::FleeAfterCalamity and 0xbaab pass one (provisional name)
// DEVIATION (AoC as a mod): Art of Conquest's function, now in both games (EECPASGUProphet::MoveAwayFromCast asks it)
bool EEGetRandomPointAhead(EEComplexUnit* inUnit, GE2DPoint* outPoint)
{
    EETileCoordinate theCandidate(0, 0);
    GE3DPoint theGoal;
    GE3DPoint thePosition;
    bool theFound = false;
    if (inUnit->mGoalState != NULL) {
        inUnit->mGoalState->GetGoalLocation(theGoal);
        inUnit->GetPosition(thePosition);
        float theAngle = EEJitterHeading(EEGetHeadingBetween(&theGoal, &thePosition), -20.0f, 20.0f);
        EETileCoordinate theTile(inUnit->mTileX, inUnit->mTileY);
        unsigned short theContinent = gContinentManager.GetContinent(theTile, kAIPathLandMass);
        for (long i = 12; i >= 0; i--) {
            if (theFound)
                break;
            float theRadius = gPhysics->GetRandom(4.0f, 12.0f);
            outPoint->SetX(UMCos(theAngle) * theRadius + thePosition.GetX());
            outPoint->SetY(UMCos(1.57079637f - theAngle) * theRadius + thePosition.GetY());
            theCandidate.mX = (long)outPoint->GetX();
            theCandidate.mY = (long)outPoint->GetY();
            if ((unsigned long)theCandidate.GetX() < gMapWidth && (unsigned long)theCandidate.mY < gMapHeight)
                theFound = gContinentManager.GetContinent(theCandidate, kAIPathLandMass) == theContinent;
        }
    }
    if (!theFound) {
        outPoint->SetX(thePosition.GetX());
        outPoint->SetY(thePosition.GetY());
    }
    return theFound;
}

// FUNCTION: EXE 0x63d5fb
// Returns the planet (land continent) under a unit or nearest it within 6 tiles; 1 on a non-space map, 0 when none
// DEVIATION (AoC as a mod): Art of Conquest's function, now in both games (EEUnitClass::CreateUnitAt and CreateUnit
// ask it), here at the end of the unit before it: Art of Conquest's EECloakingUtilities.cpp, which Empire Earth has not
unsigned short EEGetLandContinentOf(EEComplexUnit* inUnit)
{
    if (!gWorld.mMap->mTerrainMesh.GetIsSpaceMap())
        return 1;
    long theX = inUnit->mTileX;
    long theY = inUnit->mTileY;
    bool theFound = false;
    EETile* theTile = gWorld.mMap->GetTile(theX, theY);
    EEMap* theMap = gWorld.mMap;
    if (theTile != NULL && theTile->mTerrainType != kTerrainSpace && !theMap->IsEdgeTile(theX, theY))
        theFound = true;
    for (long theStep = 1; theStep <= 6 && !theFound; theStep++) {
        for (long i = -1; i <= 1 && !theFound; i++) {
            for (long j = -1; j <= 1 && !theFound; j++) {
                if (i == 0 && j == 0)
                    continue;
                theX = i * theStep + inUnit->GetTileX();
                theY = j * theStep + inUnit->GetTileY();
                theTile = theMap->GetTile(theX, theY);
                if (theTile != NULL && theTile->mTerrainType != kTerrainSpace && !theMap->IsEdgeTile(theX, theY))
                    theFound = true;
            }
        }
    }
    unsigned short theResult = 0;
    if (theFound) {
        EETileCoordinate theTileCoordinate;
        theTileCoordinate.mX = theX;
        theTileCoordinate.mY = theY;
        theResult = gContinentManager.GetContinent(theTileCoordinate, kAIPathNonSpace);
    }
    return theResult;
}
