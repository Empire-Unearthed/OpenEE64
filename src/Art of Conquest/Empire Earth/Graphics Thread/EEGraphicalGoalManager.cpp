// Art of Conquest's functions of Empire Earth/Graphics Thread/EEGraphicalGoalManager.cpp (tools/game_switch.py): The
// goal markers as Art of Conquest has them: the paratrooper rally flag, planet spaceships and carriers by category
#include <windows.h>
#include <map>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GE3DLine.h"
#include "lle/GEOrientation.h"
#include "lle/GETransformation.h"
#include "lle/GETerrainMesh.h"
#include "lle/U2DPoint.h"

#include "ee/EmpireEarth.h"
#include "ee/EEMap.h"
#include "ee/EEUnit.h"
#include "ee/EEPlayer.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEGraphicObject.h"
#include "ee/EEEffect.h"
#include "ee/EEEffect3D.h"
#include "ee/EEEffectManager.h"
#include "ee/EEE3DIcon.h"
#include "ee/EEE3DMarchingLine.h"
#include "ee/EEGraphicalGoal.h"
#include "ee/EEGraphicalGoalManager.h"
#include "ee/EEUnitVectorItem.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGLoadContainer.h"
#include "ee/EEUGLoadGarrison.h"
#include "ee/EEUGAttackUnit.h"

// the icons' spacing across the queues (0x441294) and the markers' height (0x441298) (provisional names)
const float kGoalSpacing = 0.4f;
const float kGoalHeight = 0.02f;

// FUNCTION: EXE 0x5078c9
// Places the player's goal markers for the selected units' queued goals (lines and icons per unit kind and
// queue; units only in shift mode, buildings always), then trims the leftovers and every other player's
// For each selected unit with a tile or a holder, each queued goal (but the automatic waypoints) gives a line from
// the previous goal (or the unit) to it and an icon at it, for the goal types its kind of unit shows; the count per
// type is kept in theCounts
void EEGraphicalGoalManager::Rebuild(long inPlayer)
{
    GE3DPoint theOffset;
    GE3DPoint theFromPoint;
    GE3DPoint theToPoint;
    GE3DPoint theFrom;
    GE3DPoint theTo;
    EEUnit* theTarget = NULL;
    EEPlayer* thePlayer = ::gWorld.mPlayers[inPlayer];
    bool theLateEpoch = thePlayer->mTechnologies->mCurrentEpoch >= EEEpochFrom(kTechEpochAtomicWW2);
    std::map<unsigned long, unsigned long> theCounts;
    EESelectedGroup* theGroup = thePlayer->mSelectedGroup;
    theCounts.clear();
    unsigned long theNumUnits = theGroup->GetNumUnits();
    for (unsigned long u = 0; u < theNumUnits; u++) {
        EEComplexUnit* theUnit = theGroup->GetUnit(u);
        bool theOther = false;
        bool theCitizen = false;
        bool theSpecial = false;
        bool theAircraft = false;
        bool theCarrier = false;
        EEUnitClass* theClass = theUnit->mUnitClass;
        if (theClass->HasRole(kUnitRoleAirplane))   // DEVIATION (AoC as a mod): the role airplane (the original named the categories)
            theAircraft = true;
        else if (theClass->mUnitType == kUnitTypeAirport)
            theSpecial = true;
        else if (theClass->IsAirBase() && !theClass->IsLandBuilding())   // DEVIATION (AoC as a mod): a carrier, an air base that is not a land building (the original named the units or categories)
            theCarrier = true;
        else if (theClass->mCategory == kUnitCategoryBuilding)
            theCitizen = true;
        else
            theOther = true;
        bool theOnTile = theUnit->mTile != NULL;
        bool theHeld = theUnit->mContainer != NULL;
        if (!theSpecial && !theCitizen && !theCarrier && !thePlayer->mShiftMode)
            continue;
        if (!theOnTile && !theHeld)
            continue;
        for (unsigned long q = 0; q < theUnit->GetNumGoalQueues(); q++) {
            long thePrevious = -1;
            for (unsigned long g = 0; g < theUnit->mGoalQueues[q].mGoals.size(); g++) {
                EEUnitGoal* theGoal = theUnit->mGoalQueues[q].mGoals[g];
                if (theGoal->mKind == kGoalLocation && dynamic_cast<EEUGLocation*>(theGoal)->mIsAutoWaypoint)
                    continue;
                EEUnitGoal* thePreviousGoal = NULL;
                if (g > 0 && thePrevious != -1)
                    thePreviousGoal = theUnit->mGoalQueues[q].GetGoalAt(thePrevious);
                if (thePreviousGoal != NULL)
                    thePreviousGoal->GetGoalLocation(theFrom);
                else if (theOnTile)
                    theFrom = GE3DPoint(theUnit->mPhysicalModel.GetLocation());
                else if (theHeld)
                    theFrom = GE3DPoint(theUnit->mContainer->mPhysicalModel.GetLocation());
                theGoal->GetGoalLocation(theTo);
                if (theGoal->mKind == kGoalLoadGarrison) {
                    EEUGLoadGarrison* theGarrison = dynamic_cast<EEUGLoadGarrison*>(theGoal);
                    if (theGarrison != NULL)
                        theTarget = theGarrison->mContainer;
                } else if (theGoal->mKind == kGoalAttackUnit) {
                    EEUGAttackUnit* theAttack = dynamic_cast<EEUGAttackUnit*>(theGoal);
                    if (theAttack != NULL)
                        theTarget = theAttack->mTarget;
                } else {
                    theTarget = NULL;
                }
                if (theTarget != NULL) {
                    if (theTarget->mTileNode != NULL) {
                        EEComplexUnit* theOuter = theTarget->mComplexUnit;
                        while (theOuter->mPreviousPart != NULL)
                            theOuter = theOuter->mPreviousPart;
                        theTarget = theOuter;
                    }
                    if (theTarget->mUnitClass->IsLandBuilding()) {
                        if (theTarget != NULL && theTarget->mTileNode != NULL && theTarget->mUnitClass->IsLandBuilding()) {
                            theTo.mX = theTarget->mComplexUnit->mPhysicalModel.GetLocation().GetX();
                            theTo.mY = theTarget->mComplexUnit->mPhysicalModel.GetLocation().GetY();
                        }
                        theTo.mX = theTo.GetX() + theTarget->mUnitClass->mTileSize * 0.5f - 0.25f;
                        theTo.mY = theTo.mY - theTarget->mUnitClass->mTileSize * 0.5f + 0.25f;
                    }
                }
                for (unsigned long t = 0; t < 7; t++) {
                    theOffset = GE3DPoint(0.0f, 0.0f, kGoalHeight);
                    switch (t) {
                    case 0:
                        if (!(theOther && q == 0)
                            && !(theSpecial && q != 0 && ((q != 3 && q != 4) || theLateEpoch))
                            && !(theCitizen && q == 1 && this->GetGoalCount(inPlayer, 2) > q)
                            && !theAircraft && !(theCarrier && thePlayer->mShiftMode))
                            continue;
                        if (theSpecial)
                            theOffset.mX = (float)(long)(q - 2) * kGoalSpacing;
                        break;
                    case 1:
                        if (!(theOther && q == 0) && !(theCarrier && thePlayer->mShiftMode && q == 0) && !theAircraft)
                            continue;
                        break;
                    case 2:
                        if (!theCitizen || q != 1)
                            continue;
                        break;
                    case 3:
                        if (!theSpecial && !theAircraft && !theCarrier)
                            continue;
                        if (q != 1)
                            continue;
                        if (theSpecial)
                            theOffset.mX = kGoalSpacing * -1.0f;
                        break;
                    case 4:
                        if (!theSpecial || q != 2)
                            continue;
                        theOffset.mX = 0.0f;
                        break;
                    case 5:
                        if (!theSpecial || !theLateEpoch || q != 3)
                            continue;
                        theOffset.mX = kGoalSpacing;
                        break;
                    case 6:
                        if (!theSpecial || !theLateEpoch || q != 4)
                            continue;
                        theOffset.mX = kGoalSpacing + kGoalSpacing;
                        break;
                    default:
                        continue;
                    }
                    this->AddGoal(inPlayer, theCounts[t], t);
                    if (::gWorld.mMap->GetTile(UMFloor(theFrom.GetX()), UMFloor(theFrom.mY)) != NULL && g > 0)
                        ::gWorld.mMap->GetGroundPoint(theFrom, theFromPoint);
                    else
                        theFromPoint = theFrom;
                    if (g > 0)
                        theFromPoint += theOffset;
                    if (theFromPoint.mZ < 0.0f)
                        theFromPoint.mZ = 0.0f;
                    if (::gWorld.mMap->GetTile(UMFloor(theTo.GetX()), UMFloor(theTo.mY)) != NULL)
                        ::gWorld.mMap->GetGroundPoint(theTo, theToPoint);
                    else
                        theToPoint = theTo;
                    theToPoint += theOffset;
                    if (theToPoint.mZ < 0.0f)
                        theToPoint.mZ = 0.0f;
                    EEGraphicalGoal& theLine = this->mGoals[inPlayer][t][theCounts[t]];
                    theLine.mFrom = theFromPoint;
                    theLine.mChanged = true;
                    EEGraphicalGoal& theIcon = this->mGoals[inPlayer][t][theCounts[t]];
                    theIcon.mTo = theToPoint;
                    theIcon.mChanged = true;
                    theCounts[t]++;
                }
                thePrevious = g;
            }
        }
    }
    for (unsigned long p = 0; p < ::gWorld.mNumPlayers; p++) {
        for (unsigned long t = 0; t < 7; t++) {
            if (p != (unsigned long)inPlayer)
                this->TrimGoals(p, 0, t);
            else
                this->TrimGoals(inPlayer, theCounts[t], t);
        }
    }
}
