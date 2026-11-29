// Art of Conquest's functions of Empire Earth/Units/EESelectedGroup.cpp (tools/game_switch.py):
// spaceships stay selected inside a carrier, and the area outlines keep to a continent
#include <windows.h>
#include <stdio.h>
#include <algorithm>
#include <map>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUserInterface.h"
#include "ee/EEAIContinentManager.h"
#include "lle/U2DRectangle.h"
#include "ee/EETileCoordinate.h"
#include "ee/EEMap.h"
#include "ee/EEAEManager.h"
#include "ee/EEAreaEffectTemplate.h"
#include "ee/EEAIKindIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA bool sAreasShown;

// FUNCTION: EXE 0x609500
// Outlines on the map the area-effect range and continent of every built building of the type of the first built
// building (not an airport) with an area effect in the current player's selection; else clears the outlines
// The range is the template's radius times the stats' area-effect scale (+0x84)
// port: theX, theY are doubles: the original keeps them on the x87 stack, unrounded
void EESelectedGroup::ShowSelectionAreas()
{
    std::vector<U2DRectangle<long> > theAreas;
    std::vector<unsigned short> theContinents;
    float theRadius = 1.0f;
    bool theFound = false;
    U2DRectangle<long> theArea;
    unsigned long theType = 0;
    EEPlayer* thePlayer = gWorld.GetCurrentPlayer();
    if (thePlayer == NULL || this != thePlayer->mSelectedGroup)
        return;
    unsigned long i;
    for (i = 0; i < this->GetNumUnits(); i++) {
        EEComplexUnit* theUnit = this->GetUnit(i);
        if (theUnit->mUnitClass->mCategory != kUnitCategoryBuilding || !theUnit->mIsBuilt || theUnit->mUnitClass->mUnitType == kUnitTypeAirport)
            continue;
        for (long k = 0; k < 4; k++) {
            unsigned long theTemplate = k < 4 ? theUnit->mStats->mAreaEffectTemplates[k] : 0;
            if (theTemplate <= 0)
                continue;
            theFound = true;
            theType = theUnit->mUnitClass->mUnitType;
            theRadius = theUnit->mStats->mAreaEffectScale * gAEManager.mTemplates[theTemplate]->mRadius;
            break;
        }
        if (theFound)
            break;
    }
    if (!theFound) {
        if (sAreasShown == true) {
            gWorld.mMap->ClearU1955DC();
            sAreasShown = false;
        }
        return;
    }
    for (EEUnit* theOther = gWorld.GetCurrentPlayer()->mFirstUnit; theOther != NULL;
         theOther = static_cast<EEUnit*>(theOther->mNext)) {
        if (theOther->mUnitClass->mUnitType != theType)
            continue;
        EEComplexUnit* theComplex = theOther->mComplexUnit;
        if (!theComplex->mIsBuilt)
            continue;
        double theX = theComplex->mPhysicalModel.GetLocation().GetX();
        double theY = theComplex->mPhysicalModel.GetLocation().GetY();
        theArea.mLeft = UMFloor(theX - theRadius);
        theArea.mRight = UMFloor(theX + theRadius);
        theArea.mTop = UMFloor(theY - theRadius);
        theArea.mBottom = UMFloor(theY + theRadius);
        theAreas.push_back(theArea);
        unsigned short theContinent;
        if (theComplex->mUnitClass->mUnitType == kUnitTypeSpaceDock) {
            theContinent = 0;
        } else {
            EETileCoordinate theTile;
            theTile.mX = UMFloor(theX);
            theTile.mY = UMFloor(theY);
            theContinent = gContinentManager.GetContinent(theTile, kAIPathNonSpace);
        }
        theContinents.push_back(theContinent);
    }
    gWorld.mMap->BuildAreaOutlines(theAreas, theContinents);
    sAreasShown = true;
}
