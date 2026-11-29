// Art of Conquest's functions of Empire Earth/Civilization Builder/EEAreaEffectTemplate.cpp (tools/game_switch.py):
// the area effect template's zero-radius areas and continent test for space docks and turrets
#include <windows.h>
#include <math.h>
#include <vector>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEColor.h"

#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAreaEffect.h"
#include "ee/EEAreaEffectTemplate.h"
#include "ee/EEAIKindIDs.h"
#include "ee/EEAreaEffectKindIDs.h"

// FUNCTION: EXE 0x67c334
// Tells whether a point lies in the square or circular area around a center on the same continent; a space
// dock or turret carried by another unit also passes when the point is on its owner's planet
// port: theDY is a double, without its (float) cast: the original keeps it on the x87 stack, unrounded
bool EEAreaEffectTemplate::IsWithin(const GE2DPoint& inCenter, const GE2DPoint& inPoint, float inScale,
                                    EEComplexUnit* inUnit)
{
    bool theResult = false;
    float theRange = inScale * this->mRadius;
    if (this->mRadius <= 0.0f)
        return true;
    if (this->mShape == 1) {
        float theDX = (float)fabs(inCenter.GetX() - inPoint.GetX());
        double theDY = fabs(inCenter.GetY() - inPoint.GetY());
        if (theDX > theRange || theDY > theRange)
            return theResult;
    } else if (this->mShape != 2) {
        return theResult;
    } else {
        if (inPoint.DistanceTo(inCenter) > theRange)
            return theResult;
    }
    theResult = true;
    if (this->mUnitSet != 4) {
        EETileCoordinate theTile;
        theTile.mX = (long)inPoint.GetX();
        theTile.mY = (long)inPoint.GetY();
        unsigned short theContinent = gContinentManager.GetContinent(theTile, kAIPathNonSpace);
        if (theContinent != 0) {
            theTile.mX = (long)inCenter.GetX();
            theTile.mY = (long)inCenter.GetY();
            if (theContinent != gContinentManager.GetContinent(theTile, kAIPathNonSpace)) {
                theResult = false;
                if (inUnit != NULL) {
                    EEComplexUnit* theOwner = inUnit->mComplexUnit;
                    if (theOwner != NULL) {
                        unsigned long theType = inUnit->mUnitClass->GetUnitType();
                        if ((theType == kUnitTypeSpaceDock || theType == kUnitTypeSpaceTurret || theType == kUnitTypeOrbitalSpaceStation) && theType != kUnitTypeOrbitalSpaceStation)
                            theResult = theContinent == theOwner->mPlanetID;
                    }
                }
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x67c6f3
// Removes the first effect of the given kind; returns whether one was found
bool EEUnitAreaEffectList::Remove(long inKind)
{
    for (std::vector<EEAreaEffect*>::iterator theIterator = this->mItems.begin(); theIterator != this->mItems.end(); ++theIterator) {
        if ((*theIterator)->mTemplate->mKind == inKind) {
            UReferenceContainer<EEAreaEffect*>::Remove(*theIterator);
            return true;
        }
    }
    return false;
}
