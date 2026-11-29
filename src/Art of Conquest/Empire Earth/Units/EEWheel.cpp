// Art of Conquest's functions of Empire Earth/Units/EEWheel.cpp (tools/game_switch.py): the free functions that follow
// the wheel: the attack frame set, the landing point, the trade price and the farm type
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
#include "ee/EEAIContinentManager.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGlobalConstants.h"
#include "ee/EEAIKindIDs.h"

// the trade price curve (EEGetTradePrice; provisional names)
static const float kTradeCurve = 0.666666687f;     // 0x449af8
static const float kTradeScale = 5000.0f;          // 0x449afc

// FUNCTION: EXE 0x63c9d9
// Returns the unit's attack animation set: 0xb for the special attack of Roman Legionnaires and capital ships,
// 8 when it fires high over walls, else 0
long EEGetAttackFrameSet(EEComplexUnit* inUnit)
{
    if (inUnit->mIsSpecialAttack) {
        unsigned long theType = inUnit->mUnitClass->mUnitType;
        if (theType == kUnitTypeX04RomanLegionnaire || theType == kUnitTypeSp15CapitalShip || theType == kUnitTypeCapitalShipYamato)
            return 0xb;
    }
    if (inUnit->mStats->mCanFireOverWalls && inUnit->mIsFiringHigh)
        return 8;
    return 0;
}

// FUNCTION: EXE 0x63ca26
// Replaces a target the unit can't reach: with its position when that is reachable, else with a reachable spot up to
// 9 tiles away, halved toward the target to within half a tile (the unit's position when none is found)
void EEFindLandingPoint(EEComplexUnit* inUnit, GE3DPoint* ioTarget)
{
    if (gContinentManager.CanGetTo(inUnit, (long)ioTarget->GetX(), (long)ioTarget->GetY()))
        return;
    float theX = inUnit->mPhysicalModel.GetLocation().GetX();
    bool theFound = false;
    float theY = inUnit->mPhysicalModel.GetLocation().GetY();
    float theTargetX = ioTarget->GetX();
    float theTargetY = ioTarget->GetY();
    if (!gContinentManager.CanGetTo(inUnit, UMFloor(theX), UMFloor(theY))) {
        for (float theRadius = 1.0f; theRadius < 10.0f && !theFound; theRadius += 1.0f) {
            for (long theDX = -1; theDX <= 1 && !theFound; theDX++) {
                for (long theDY = -1; theDY <= 1 && !theFound; theDY++) {
                    if (theDX == 0 && theDY == 0)
                        continue;
                    float theCandidateY = (float)theDY * theRadius + theY;
                    float theCandidateX = (float)theDX * theRadius + theX;
                    if (!gContinentManager.CanGetTo(inUnit, UMFloor(theCandidateX), UMFloor(theCandidateY)))
                        continue;
                    theFound = true;
                    theX = theCandidateX;
                    theY = theCandidateY;
                }
            }
        }
        if (theFound) {
            while (!(UMAbs(theTargetY - theY) < 0.5f && UMAbs(theTargetX - theX) < 0.5f)) {
                float theMidX = (theTargetX + theX) * 0.5f;
                // port: the tile row is cut from the midpoint on the x87 stack, unrounded; theMidY is its stored float
                double theMiddle = (theTargetY + theY) * 0.5f;
                float theMidY = theMiddle;
                if (gContinentManager.CanGetTo(inUnit, (long)theMidX, (long)theMiddle)) {
                    theX = theMidX;
                    theY = theMidY;
                } else {
                    theTargetX = theMidX;
                    theTargetY = theMidY;
                }
            }
        }
    }
    ioTarget->SetX(theX);
    ioTarget->SetY(theY);
}

// FUNCTION: EXE 0x63cc42
// Returns a resource's market price (1..1000) from the world table's rate and the player's trade balance in it;
// 1 lower when inBuy is set, else 1 higher
// port: theRate, theLimit are doubles: the original keeps them on the x87 stack, unrounded
long EEGetTradePrice(EEPlayer* inPlayer, long inResource, unsigned char inBuy)
{
    double theRate = 1.0f;
    long theTrade = inPlayer->mResourceTrade[inResource - 2];
    switch (inResource) {
    case 2: theRate = gWorldTable.GetFloatValue(92); break;
    case 3: theRate = gWorldTable.GetFloatValue2(92); break;
    case 4: theRate = gWorldTable.GetFloatValue(91); break;
    case 6: theRate = gWorldTable.GetFloatValue2(91); break;
    }
    double theLimit = theTrade >= 0 ? kHeightEpsilon : 1000.0f;
    // port: the quote stays on the x87 stack through the +-1 (the balance multiplied as an integer) and is tested
    // there; thePrice is its stored float
    double theQuote = 100.0f / (((theRate - theLimit) * (kTradeCurve * theRate - theLimit) * kTradeScale) /
        ((kTradeCurve * theRate - theLimit) * kTradeScale + (theRate - kTradeCurve * theRate) * theTrade) + theLimit);
    if (inBuy != 0)
        theQuote -= 1.0f;
    else
        theQuote += 1.0f;
    float thePrice = theQuote;
    if (theQuote < 1.0f)
        thePrice = 1.0f;
    if (thePrice > 1000.0f)
        thePrice = 1000.0f;
    return UMFloatToLong(thePrice);
}

// FUNCTION: EXE 0x63cea6
// Returns the unit type of the player's farms: 0x33a once the robotic farm upgrade is researched, else 0x2a
long EEGetFarmType(EEPlayer* inPlayer)
{
    return inPlayer->mTechnologies->Get(kTechRoboticFarmUpgrade)->mIsResearched ? 0x33a : 0x2a;
}
