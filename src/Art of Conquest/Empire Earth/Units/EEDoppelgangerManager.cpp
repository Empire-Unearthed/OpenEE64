// Art of Conquest's functions of Empire Earth/Units/EEDoppelgangerManager.cpp (tools/game_switch.py):
// a booby trap leaves no doppelganger, and a cloaked unit is not out of sight
#include <windows.h>
#include <stdio.h>
#include <typeinfo>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSRestorable.h"

#include "ee/EEMap.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEDoppelganger.h"
#include "ee/EEComplexDoppelganger.h"
#include "ee/EEDoppelgangerManager.h"
#include "ee/EEGameState.h"
#include "ee/EEMiniMap.h"
#include "ee/EEAreaUtilities.h"

// FUNCTION: EXE 0x60266e
// Returns whether every tile under the unit (all parts of a complex one) is out of the player's sight;
// false for a cloaked unit or one whose tech tree node is of kind 4
bool EEDoppelgangerManager::IsOutOfSight(EEUnit* inUnit, EEPlayer* inPlayer)
{
    EEMap* theMap = ::gWorld.mMap;
    EEComplexUnit* theUnit = inUnit->mComplexUnit;
    bool theResult = true;
    if (theUnit != NULL) {
        while (theUnit->mPreviousPart != NULL)
            theUnit = theUnit->mPreviousPart;
        inUnit = theUnit;
        theResult = theUnit->GetTechTreeNode() != NULL && theUnit->GetTechTreeNode()->mData->mKind == 4 ? false : true;
        theResult &= (theUnit->mIsCloakable ? theUnit->mIsCloaked : false) == false;
    }
    while (inUnit != NULL && theResult) {
        long theSize = inUnit->mUnitClass->mTileSize;
        if (theSize <= 1)
            theSize = 1;
        unsigned long theX = inUnit->mTileX;
        unsigned long theY = inUnit->mTileY;
        unsigned long theXEnd = theX + theSize;
        unsigned long theYEnd = theY + theSize;
        for (unsigned long i = theX; i < theXEnd && theResult; i++) {
            for (unsigned long j = theY; j < theYEnd && theResult; j++) {
                EEMapTile* theTile = theMap->GetTile(i, j);
                if (theTile != NULL && theTile->GetVisibility(inPlayer->mPlayerID) <= 1)
                    theResult = true;
                else
                    theResult = false;
            }
        }
        inUnit = inUnit->mComplexUnit ? inUnit->mComplexUnit->mNextPart : 0;
    }
    return theResult;
}
