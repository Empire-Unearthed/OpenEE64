// Art of Conquest's functions of Empire Earth/Scenario Manager/EESMObject.cpp (tools/game_switch.py): Art of
// Conquest's scenario objects: the line of sight with the unit's bonus
#include <windows.h>
#include "lle/LowLevelEngine.h"
#include "lle/UResourceFile.h"
#include "lle/FSFile.h"
#include "ee/EmpireEarth.h"
#include "ee/EESMObject.h"
#include "ee/EESMTConditionWrapper.h"
#include "ee/EESMTEffectWrapper.h"
#include <algorithm>
#include "ee/EESMTrigger.h"
#include "ee/EESMCondition.h"
#include "ee/EEScenarioManager.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitSetManager.h"

#include "ee/EEUnit.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEPhysics.h"
#include "ee/EEAIRandom.h"
#include "ee/EEPlayer.h"
#include "ee/EESMArea.h"
#include "ee/EEStringIDs.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEMap.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EESMEffect.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "ee/EEAIArea.h"
#include "ee/EEHerd.h"
#include "ee/EEUnitAction.h"
#include "ee/EEUGLoadGarrison.h"

// FUNCTION: EXE 0x5c6148
// Returns whether one of the object's units is near the unit (mode 0: within the sight range of either side's unit,
// 1: within reach, 2: adjacent); refreshes the object's units first
// (provisional name)
// port: theRange is a double: the original keeps it on the x87 stack, unrounded
bool EESMObject::IsNearUnit(EEUnit* inUnit, long inMode, bool inFromUnit)
{
    bool theResult = false;
    long theX = inUnit->mTileX;
    long theY = inUnit->mTileY;
    if (theX != -10000) {
        this->Evaluate(0);
        long theCount = this->mUnits.size();
        for (long i = 0; i < theCount && !theResult; i++) {
            EEComplexUnit* theUnit = static_cast<EEComplexUnit*>(gWorld.GetUnit(this->mUnits[i]));
            if (theUnit != NULL && theUnit != inUnit && theUnit->mTileX != -10000) {
                long theUnitX;
                long theUnitY;
                inUnit->GetNearestFootprintTile(theUnit, &theUnitX, &theUnitY);
                theUnit->GetNearestFootprintTile(inUnit, &theX, &theY);
                long theDY = theUnitY - theY;
                long theDX = theUnitX - theX;
                float theDistance = (float)(theDX * theDX + theDY * theDY);
                switch (inMode) {
                case 0: {
                    double theRange = (inFromUnit ? inUnit->mComplexUnit : theUnit->mComplexUnit)->GetLineOfSight();
                    theResult = theDistance <= theRange * theRange;
                    break;
                }
                case 1:
                    if (inFromUnit)
                        theResult = inUnit->mComplexUnit != NULL ? inUnit->mComplexUnit->IsInReach(theUnit) : false;
                    else
                        theResult = theUnit->mComplexUnit != NULL ? theUnit->mComplexUnit->IsInReach(inUnit) : false;
                    break;
                case 2:
                    theResult = theDistance <= 2.0f;
                    break;
                }
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x5c629f
// Returns whether one of the object's units is near a tile (mode 0: within its sight range, 1: can reach it,
// 2: adjacent); optionally refreshes the units first, after reading their count
// (provisional name)
// port: theRange is a double: the original keeps it on the x87 stack, unrounded
bool EESMObject::IsNearTile(long inX, long inY, long inMode, bool inEvaluate)
{
    long theTileX = 0;
    long theTileY = 0;
    long theCount = this->mUnits.size();
    if (inEvaluate)
        this->Evaluate(0);
    bool theResult = false;
    for (long i = 0; i < theCount && !theResult; i++) {
        EEComplexUnit* theUnit = static_cast<EEComplexUnit*>(gWorld.GetUnit(this->mUnits[i]));
        if (theUnit == NULL)
            continue;
        float theDistance = EEGetFootprintDistance(theUnit, inX, inY, &theTileX, &theTileY);
        switch (inMode) {
        case 0: {
            double theRange = theUnit->mComplexUnit->GetLineOfSight();
            theResult = theDistance <= theRange * theRange;
            break;
        }
        case 1:
            theResult = theUnit->mComplexUnit != NULL ? theUnit->mComplexUnit->CanReachTile(inX, inY) : false;
            break;
        case 2:
            theResult = theDistance <= 2.0f;
            break;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x5c6d4f
// Finds a free spot for a new unit of the type that meets the object's area and nearness filters (random tries for
// 'not in/near' filters, then one retry without them); returns whether one was found
bool EESMObject::FindPlacement(unsigned long inUnitType, GE2DPoint& outLocation, bool inTryRandom)
{
    std::vector<U2DPoint<long> > theCandidates;
    std::vector<U2DPoint<long> > theAreaTiles;
    std::vector<U2DPoint<long> > theObjectTiles;
    std::vector<U2DPoint<long> > theTiles;
    std::vector<U2DPoint<long> > theOtherTiles;
    EESMObject* theObject = gWorld.mScenarioManager->GetScenarioObject(this->mNearObject);
    EESMArea* theArea = gWorld.mScenarioManager->GetArea(this->mArea);
    unsigned long theHeight = gWorld.mMap->mL195610;
    unsigned long theWidth = gWorld.mMap->mL195614;
    bool theFound = false;
    bool theNoArea = false;
    bool theTriedRandom = false;
    if ((inTryRandom && this->mInAreaCheck == 2 && theArea != NULL) || (this->mNearCheck == 2 && theObject != NULL)) {
        theTriedRandom = true;
        if (this->mNearCheck == 2 && theObject != NULL)
            theObject->Evaluate(false);
        for (long i = 0; i < 25; ++i) {
            long theA = gPhysics->GetRandom(0L,theWidth - 1);
            long theB = gPhysics->GetRandom(0L,theHeight - 1);
            long theX = theB + theA;
            long theY = theHeight + theB - theA;
            bool theAllowed = true;
            if (this->mInAreaCheck == 2 && theArea != NULL) {
                U2DPoint<long> theTile((long)(float)theX,(long)(float)theY);
                if (theArea->ContainsTile(theTile))
                    theAllowed = false;
            }
            if (this->mNearCheck == 2 && theObject != NULL && theObject->IsNearTile(theX,theY,this->mNearMode,false))
                theAllowed = false;
            if (theAllowed) {
                U2DPoint<long> theTile(theX,theY);
                theCandidates.push_back(theTile);
            }
        }
    } else {
        if (this->mInAreaCheck == 1 && theArea != NULL) {
            if (theArea->IsUnset()) {
                theNoArea = true;
                outLocation.mX = -10000.0f;
                theFound = true;
                outLocation.mY = -10000.0f;
            } else {
                if (!theArea->IsOffMap())
                    theArea->GetTiles(theAreaTiles);
            }
        } else if (this->mInAreaCheck == 2 && theArea != NULL) {
            if (!theArea->IsUnset() && theArea->mSelectMode != 0)
                theArea->GetTiles(theAreaTiles);
            for (long row = 0; row < theWidth; ++row) {
                long x = row;
                long y = row + theHeight;
                for (long count = theHeight; count != 0; --count, ++x, --y) {
                    U2DPoint<long> theTile(x,y);
                    if (theArea->IsUnset())
                        theAreaTiles.push_back(theTile);
                    else if (theArea->mSelectMode == 0) {
                        if ((float)x < theArea->mRect.GetLeft() && theArea->mRect.GetRight() < (float)x
                            && (float)y < theArea->mRect.GetTop() && theArea->mRect.GetBottom() < (float)y)
                            theAreaTiles.push_back(theTile);
                    } else if (std::find(theTiles.begin(),theTiles.end(),theTile) == theTiles.end())
                        theAreaTiles.push_back(theTile);
                    U2DPoint<long> theNextTile(x + 1,y);
                    if (theArea->IsUnset())
                        theAreaTiles.push_back(theNextTile);
                    else if (theArea->mSelectMode == 0) {
                        if ((float)(x + 1) < theArea->mRect.GetLeft() && theArea->mRect.GetRight() < (float)(x + 1)
                            && (float)y < theArea->mRect.GetTop() && theArea->mRect.GetBottom() < (float)y)
                            theAreaTiles.push_back(theNextTile);
                    } else if (std::find(theTiles.begin(),theTiles.end(),theNextTile) == theTiles.end())
                        theAreaTiles.push_back(theNextTile);
                }
            }
        }
        if (this->mNearCheck != 0 && theObject != NULL
            && ((theObject->mSelectedByCheck != 0 && theObject->mUnits.size() > 0) || theObject->Evaluate(false))) {
            for (unsigned long i = 0; i < theObject->mUnits.size(); ++i) {
                EEUnit* theUnit = gWorld.GetUnit(theObject->mUnits[i]);
                if (theUnit != NULL && theUnit->mHitPoints > 0) {
                    theTiles.clear();
                    theOtherTiles.clear();
                    switch (this->mNearMode) {
                    case 0:
                        if (theUnit->mComplexUnit->GetLineOfSight() > 0.0f) {
                            GE3DPoint thePoint((float)theUnit->GetTileX(),(float)theUnit->GetTileY(),0.0f);
                            EEGetTilesNearPoint(thePoint,theUnit->mComplexUnit->GetLineOfSight(),theTiles);
                        }
                        break;
                    case 1:
                        if (theUnit->mStats->mRange > 0.0f) {
                            GE3DPoint thePoint((float)theUnit->GetTileX(),(float)theUnit->GetTileY(),0.0f);
                            EEGetTilesNearPoint(thePoint,theUnit->mStats->mRange,theTiles);
                        }
                        break;
                    case 2:
                        EEGetSideTiles(theUnit->GetTileX(),theUnit->GetTileY(),theUnit->mUnitClass->mTileSize,theTiles);
                        EEGetCornerTiles(0,theUnit->GetTileX(),theUnit->GetTileY(),theUnit->mUnitClass->mTileSize,theOtherTiles);
                        break;
                    }
                }
                for (unsigned long j = 0; j < theTiles.size(); ++j)
                    theObjectTiles.push_back(theTiles[j]);
                for (unsigned long k = 0; k < theOtherTiles.size(); ++k)
                    theObjectTiles.push_back(theOtherTiles[k]);
            }
            if (this->mNearCheck == 2) {
                theTiles = theObjectTiles;
                theObjectTiles.clear();
                for (long row = 0; row < theWidth; ++row) {
                    long x = row;
                    long y = row + theHeight;
                    for (long count = theHeight; count != 0; --count, ++x, --y) {
                        U2DPoint<long> theTile(x,y);
                        if (std::find(theTiles.begin(),theTiles.end(),theTile) == theTiles.end())
                            theObjectTiles.push_back(theTile);
                    }
                }
            }
        }
        if (this->mInAreaCheck == 0) {
            if (this->mNearCheck != 0)
                theCandidates = theObjectTiles;
        } else if (this->mNearCheck == 0)
            theCandidates = theAreaTiles;
        else {
            for (unsigned long i = 0; i < theAreaTiles.size(); ++i) {
                if (std::find(theObjectTiles.begin(),theObjectTiles.end(),theAreaTiles[i]) != theObjectTiles.end())
                    theCandidates.push_back(theAreaTiles[i]);
            }
        }
        if (theNoArea)
            return theFound;
    }
    long theSize = gUnitClassTable[inUnitType]->mTileSize;
    EEAIRandomShuffle(theCandidates.begin(),theCandidates.end());
    for (std::vector<U2DPoint<long> >::iterator i = theCandidates.begin(); !theFound && i != theCandidates.end(); ++i) {
        long theX = i->mX;
        long theY = i->mY;
        if (EEPlayerBlockTakes(NULL,inUnitType,theX,theY,theSize,theSize,0)) {
            if (theSize == 1) {
                theFound = true;
                outLocation.mX = (float)theX;
                outLocation.mY = (float)theY;
            } else {
                for (unsigned long j = 0; j < theCandidates.size(); ++j) {
                    if (theCandidates[j].mX == theSize - 1 + theX && theCandidates[j].mY == theSize - 1 + theY) {
                        theFound = true;
                        outLocation.mX = (float)theX;
                        outLocation.mY = (float)theY;
                        break;
                    }
                }
                // The original type 0x41 test is independent of whether the far footprint corner was found.
                if ((theFound && inUnitType == 0x24) || inUnitType == 0x41) {
                    theFound = false;
                    for (long x = theX - 1; !theFound && x <= theX + theSize; ++x) {
                        for (long y = theY - 1; !theFound && y <= theY + theSize; ++y) {
                            EEMapTile* theMapTile = gWorld.mMap->GetTile(x,y);
                            if (theMapTile != NULL && theMapTile->mTerrainType != kTerrainDeepWater && theMapTile->mTerrainType != kTerrainShallowWater)
                                theFound = true;
                        }
                    }
                }
            }
        }
    }
    if (!theFound && inTryRandom && theTriedRandom)
        theFound = this->FindPlacement(inUnitType,outLocation,false);
    return theFound;
}

// FUNCTION: EXE 0x5c8871
// Raises or lowers a player's unit type stat by an amount or percent of the class value (armor keeps only bonus +
// change), clamped, and queues the change as a pending effect
// Original cdecl helper. Parameter types follow the dispatcher's pushes and the actual player/upgrade readers.
// Every case is written out in full (the original reads inUpgrade->mUnitClass per case; the int cases' shared
// add/clamp/store tail is VC6 tail merging); theAdd is the original's sete (negate when it is false).
// port: theFloat is a double: the original keeps it on the x87 stack, unrounded
void EEModifyUnitAttribute(unsigned long inAttribute, bool inPercentage, EEPlayer* inPlayer,
                EEUnitClassUpgrade* inUpgrade, long inAmount, long inMode)
{
    std::vector<EEUnit*> theUnits;
    std::vector<EEHerd*> theHerds;
    EESMEffect theEffect;
    bool theAdd = inMode == 0;
    long theAmount = inAmount;
    double theFloat;
    EEUnit* theNode;
    long theArmor = 0;
    theEffect.mAttributeUnit = (unsigned long)-1;
    theEffect.mType = kSMEffectObject;
    theEffect.mObjectAction = kSMObjectActionUnitAttribute;
    theEffect.mAttributeUnitType = inUpgrade != NULL ? inUpgrade->mUnitClass->GetUnitType() : 0;
    theEffect.mAttributePlayer = inPlayer != NULL ? inPlayer->GetPlayerID() : -1;
    theEffect.mObject = 0;
    theEffect.mAttribute = inAttribute;
    theEffect.mUsesPercent = inPercentage;
    theEffect.mAttributeAmount = inAmount;
    theEffect.mAttributeMode = inMode;
    if (inUpgrade == NULL)
        return;
    switch (inAttribute) {
    case kSMUnitAttributeShockArmorPlus: case kSMUnitAttributeArrowArmorPlus: case kSMUnitAttributePierceArmorPlus: case kSMUnitAttributeGunArmorPlus: case kSMUnitAttributeLaserArmorPlus: case kSMUnitAttributeMissileArmorPlus: {
        switch (inAttribute) {
        case kSMUnitAttributeShockArmorPlus: theArmor = 0; break;
        case kSMUnitAttributeArrowArmorPlus: theArmor = 1; break;
        case kSMUnitAttributePierceArmorPlus: theArmor = 2; break;
        case kSMUnitAttributeGunArmorPlus: theArmor = 3; break;
        case kSMUnitAttributeLaserArmorPlus: theArmor = 4; break;
        case kSMUnitAttributeMissileArmorPlus: theArmor = 5; break;
        }
        if (inPercentage)
            theAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mArmor[theArmor] * inAmount * 0.01f);
        theFloat = (float)theAmount;
        if (!theAdd)
            theFloat = -theFloat;
        theFloat = (inUpgrade->mArmor[theArmor] - (float)inUpgrade->mUnitClass->mArmor[theArmor]) + theFloat;
        if (theFloat < 0.0f)
            theFloat = 0.0f;
        inUpgrade->mArmor[theArmor] = theFloat;
        break;
    }
    case kSMUnitAttributeReloadTimePlus:
        if (inPercentage)
            inAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mReloadTime * inAmount * 0.01f);
        if (!theAdd)
            inAmount = -inAmount;
        inAmount += inUpgrade->mReloadTime;
        if (inAmount < 0)
            inAmount = 0;
        inUpgrade->mReloadTime = inAmount;
        break;
    case kSMUnitAttributeAttackPlus:
        if (inPercentage)
            theAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mAttack * inAmount * 0.01f);
        theFloat = (float)theAmount;
        if (!theAdd)
            theFloat = -theFloat;
        theFloat = inUpgrade->GetAttack() + theFloat;
        if (theFloat < 0.0f)
            theFloat = 0.0f;
        inUpgrade->mAttack = theFloat;
        break;
    case kSMUnitAttributeWorkRatePlus:
        if (inPercentage)
            inAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mWorkRate * inAmount * 0.01f);
        if (!theAdd)
            inAmount = -inAmount;
        inAmount += inUpgrade->mWorkRate;
        if (inAmount < 0)
            inAmount = 0;
        inUpgrade->mWorkRate = inAmount;
        break;
    case kSMUnitAttributeFlightTimePlus: {
        long theChange;
        if (inPercentage)
            theChange = UMFloatToLong((float)inUpgrade->mUnitClass->mFlightTime * inAmount * 0.01f);
        else
            theChange = (long)(inAmount * 999.99994f + 0.5f);   // port: the original's reciprocal of 0.001f, as a float
        if (!theAdd)
            theChange = -theChange;
        theChange += inUpgrade->mFlightTime;
        if (theChange < 0)
            theChange = 0;
        inUpgrade->mFlightTime = theChange;
        break;
    }
    case kSMUnitAttributeLeadershipPlus:
        if (inPercentage)
            theAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mLeadership * inAmount * 0.01f);
        theFloat = (float)theAmount;
        if (!theAdd)
            theFloat = -theFloat;
        theFloat = inUpgrade->GetLeadership() + theFloat;
        if (theFloat < 0.0f)
            theFloat = 0.0f;
        inUpgrade->mLeadership = theFloat;
        break;
    case kSMUnitAttributeMaxObjectsCarriedPlus:
        if (inPercentage)
            inAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mMaxObjectCarry * inAmount * 0.01f);
        if (!theAdd)
            inAmount = -inAmount;
        inAmount += inUpgrade->mMaxObjectCarry;
        if (inAmount < 0)
            inAmount = 0;
        inUpgrade->mMaxObjectCarry = inAmount;
        break;
    case kSMUnitAttributeRepairPlus:
        if (inPercentage)
            inAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mRepairRate * inAmount * 0.01f);
        if (!theAdd)
            inAmount = -inAmount;
        inAmount += inUpgrade->mRepairRate;
        if (inAmount < 0)
            inAmount = 0;
        inUpgrade->mRepairRate = inAmount;
        break;
    case kSMUnitAttributeHitPointsPlus:
        if (inPercentage)
            inAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mHitPoints * inAmount * 0.01f);
        if (!theAdd)
            inAmount = -inAmount;
        inAmount += inUpgrade->mMaxHitPoints;
        if (inAmount < 0)
            inAmount = 0;
        if (inAmount <= 1)
            inAmount = 1;
        inUpgrade->mMaxHitPoints = inAmount;
        break;
    case kSMUnitAttributeCarryAmountPlus:
        if (inPercentage)
            inAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mCarryAmount * inAmount * 0.01f);
        if (!theAdd)
            inAmount = -inAmount;
        inAmount += inUpgrade->mCarryAmount;
        if (inAmount < 0)
            inAmount = 0;
        inUpgrade->mCarryAmount = inAmount;
        break;
    case kSMUnitAttributeContainerHealingHPPerSecPlus:
        if (inPercentage)
            inAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mHealingPoints * inAmount * 0.01f);
        if (!theAdd)
            inAmount = -inAmount;
        inAmount += inUpgrade->mHealingPoints;
        if (inAmount < 0)
            inAmount = 0;
        inUpgrade->mHealingPoints = inAmount;
        break;
    case kSMUnitAttributeRangePlus:
        if (inPercentage)
            theAmount = UMFloatToLong(inUpgrade->mUnitClass->GetRange() * inAmount * 0.01f);
        theFloat = (float)theAmount;
        if (!theAdd)
            theFloat = -theFloat;
        theFloat = inUpgrade->GetRange() + theFloat;
        if (theFloat < 0.0f)
            theFloat = 0.0f;
        inUpgrade->SetRange(theFloat);
        break;
    case kSMUnitAttributeLineOfSightPlus: {
        if (inPercentage)
            theAmount = UMFloatToLong(inUpgrade->mUnitClass->GetLineOfSight() * inAmount * 0.01f);
        theFloat = (float)theAmount;
        if (!theAdd)
            theFloat = -theFloat;
        float theSpeed = inUpgrade->GetLineOfSight() + theFloat;
        if (theSpeed < 0.0f)
            theSpeed = 0.0f;
        for (theNode = inPlayer->mFirstUnit; theNode != NULL;
             theNode = static_cast<EEUnit*>(theNode->mNext)) {
            if (theNode->mComplexUnit != NULL && theNode->mUnitClass == inUpgrade->mUnitClass) {
                theNode->mComplexUnit->SightOffHere();
                theUnits.push_back(theNode);
            }
        }
        inUpgrade->mLineOfSight = theSpeed;
        for (unsigned long i = 0; i < theUnits.size(); i++)
            theUnits[i]->SightOnHere();
        break;
    }
    case kSMUnitAttributeMaxVelocityPlus:
        if (inPercentage)
            theFloat = inUpgrade->mUnitClass->GetMaxVelocity() * inAmount * 0.01f;
        else
            theFloat = (float)inAmount * 0.05f;   // port: the original's reciprocal of 20.0f, as a float
        if (!theAdd)
            theFloat = -theFloat;
        theFloat = inUpgrade->GetMaxVelocity() + theFloat;
        if (theFloat < 0.0001f)
            theFloat = 0.0001f;
        inUpgrade->SetMaxVelocity(theFloat);
        break;
    case kSMUnitAttributePowerPlus:
        if (inPercentage)
            inAmount = UMFloatToLong((float)inUpgrade->mUnitClass->mPower * inAmount * 0.01f);
        if (!theAdd)
            inAmount = -inAmount;
        inAmount += inUpgrade->mPower;
        if (inAmount < 0)
            inAmount = 0;
        inUpgrade->mPower = inAmount;
        break;
    case kSMUnitAttributeAnimalAIActivePlus: {
        if (inPercentage)
            inAmount = inAmount > 0;
        if (!theAdd)
            inAmount = -inAmount;
        inAmount += inUpgrade->mIsInitialized != false;
        if (inAmount < 0)
            inAmount = 0;
        inUpgrade->mIsInitialized = inAmount > 0;
        inPlayer->GetHerdsOfType(theHerds, inUpgrade->mUnitClass->mUnitType);
        for (long j = (long)theHerds.size() - 1; j >= 0; --j)
            theHerds[j]->mIsActive = inUpgrade->mIsInitialized;
        break;
    }
    case kSMUnitAttributeCameraFocusPlus:
        if (!theAdd)
            inAmount = -inAmount;
        theAmount = inAmount + (long)(inUpgrade->mCameraFocus * 100.0f);
        if (theAmount < 0)
            theAmount = 0;
        inUpgrade->mCameraFocus = (float)theAmount * 0.01f;
        break;
    }
    gWorld.mScenarioManager->AddV134Effect(theEffect);
}

// FUNCTION: EXE 0x5c6051
// Returns whether a unit class passes the object's filter: its class (or any scenario-selectable one), no projectiles
// or set 0x79 members, narrowed by mFamily (epoch 1..0xf, family 0x10..0x4b, AI kind 0x4c..0x74, then a unit set)
// (provisional name)
bool EESMObject::AcceptsClass(unsigned long inClass)
{
    bool theResult;
    if (this->mClass != 0)
        theResult = this->mClass == (long)inClass;
    else
        theResult = gUnitClassTable[inClass]->mIsScenarioSelectable;
    if (theResult) {
        EEUnitClass* theClass = gUnitClassTable[inClass];
        if (theClass != NULL) {
            long theType = theClass->mCategory;
            if (theType == kUnitCategoryProjectile || theType == kUnitCategoryBomb || theType == kUnitCategoryMissile || theType == kUnitCategoryTorpedo
                || gUnitSetManager.Contains(theType, 0x79)) {
                theResult = false;
            } else if (this->mFamily == 0) {
                theResult = true;
            } else if ((unsigned long)this->mFamily <= 15) {
                theResult = this->mFamily == EEEpochStableID(theClass->mEpoch) + 1;   // DEVIATION: by stable id
            } else if ((unsigned long)this->mFamily <= 0x4b) {
                theResult = this->mFamily - (15 + 1) == theClass->mFamily;
            } else if ((unsigned long)this->mFamily <= 0x74) {
                theResult = this->mFamily - 0x4c == theClass->mAIKind;
            } else if ((unsigned long)this->mFamily <= gUnitSetManager.GetSize() + 0x74) {
                EEUnitSet* theSet = gUnitSetManager.GetSet(this->mFamily - 0x75);
                if (theSet != NULL)
                    theResult = theSet->Contains(inClass);
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x5c6b14
// Picks the unit type to create for the object: the parent's first unit's type, the object's class, or a random
// class matching its epoch/family/AI kind/unit set filter; -1 if none
long EESMObject::PickUnitType()
{
    std::vector<long> theClasses;
    std::vector<unsigned long> theUnits;
    EESMObject* theParent = gWorld.GetScenarioManager()->GetScenarioObject(this->GetParent());
    long theResult = -1;
    if (theParent != NULL && this->GetParent() != 0) {
        if (theParent->GetIsSelectOnMap()) {
            theParent->GetUnits(theUnits);
            if (theUnits.size() > 0) {
                EEUnit* theUnit = gWorld.GetUnit(theUnits[0]);
                if (theUnit != NULL)
                    theResult = theUnit->mUnitClass->GetUnitType();
            }
        } else {
            theResult = theParent->PickUnitType();
        }
    } else {
        if (this->GetClass() != 0)
            theResult = this->GetClass();
        else {
            // DEVIATION (AoC as a mod): the class table's size (the original: 0x300; Art of Conquest's 0x367)
            for (long i = 0; i < (long)gUnitClassTableSize; i++) {
                EEUnitClass* theClass = gUnitClassTable[i];
                if (theClass == NULL)
                    continue;
                long theCategory = theClass->mCategory;
                if (theCategory != kUnitCategoryProjectile && theCategory != kUnitCategoryBomb && theCategory != kUnitCategoryMissile && theCategory != kUnitCategoryTorpedo) {
                    if (this->GetFamily() == 0) {
                        long theType = theClass->GetUnitType();
                        theClasses.push_back(theType);
                    } else if (this->GetFamily() <= 15) {
                        if (this->GetFamily() == EEEpochStableID(theClass->mEpoch) + 1) {
                            long theType = theClass->GetUnitType();
                            theClasses.push_back(theType);
                        }
                    } else if (this->GetFamily() <= 0x4b) {
                        if (this->GetFamily() - (15 + 1) == theClass->mFamily) {
                            long theType = theClass->GetUnitType();
                            theClasses.push_back(theType);
                        }
                    } else if (this->GetFamily() <= 0x74) {
                        if (this->GetFamily() - 0x4c == theClass->mAIKind) {
                            long theType = theClass->GetUnitType();
                            theClasses.push_back(theType);
                        }
                    } else if (this->mFamily <= gUnitSetManager.GetSize() + 0x74) {
                        EEUnitSet* theSet = gUnitSetManager.GetSet(this->GetFamily() - 0x75);
                        if (theSet != NULL && theSet->Contains(theClass->GetUnitType())) {
                            long theType = theClass->GetUnitType();
                            theClasses.push_back(theType);
                        }
                    }
                }
            }
            if (theClasses.size() > 0)
                theResult = theClasses[gPhysics->GetRandom(0L, (long)theClasses.size() - 1)];
        }
    }
    return theResult;
}
