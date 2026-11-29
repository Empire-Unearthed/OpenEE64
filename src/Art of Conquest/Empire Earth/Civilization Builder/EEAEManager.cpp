// Art of Conquest's functions of Empire Earth/Civilization Builder/EEAEManager.cpp (tools/game_switch.py): the area
// effect manager's lookups, which skip a protected unit's effects, and by tile
#include <windows.h>
#include <string.h>
#include <vector>
#include <functional>
#include <algorithm>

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
#include "lle/GETerrainMesh.h"
#include "lle/FSFile.h"
#include "lle/U2DPoint.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/USingleton.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEUnitCollector.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EEAreaEffect.h"
#include "ee/EEAreaEffectTemplate.h"
#include "ee/EEAEMorale.h"
#include "ee/EEAEImmunity.h"
#include "ee/EEAEEconomy.h"
#include "ee/EEAEHealing.h"
#include "ee/EEAECloaking.h"
#include "ee/EEAEManager.h"
#include "ee/EEAreaEffectKindIDs.h"

// FUNCTION: EXE 0x67b3d2
// Finds an active effect of a kind covering a point that affects the player (immunities only, by the
// reversed player test, in immunity mode), skipping protected units' effects and those in the exclusion list
EEAreaEffect* EEAEManager::FindEffect(long inKind, float inX, float inY, unsigned long inPlayer, bool inMode,
                                    EEUnitAreaEffectList* inExclude)
{
    GE2DPoint thePoint(inX, inY);
    for (std::vector<EEAreaEffect*>::iterator theIterator = this->mEffects.mItems.begin(); ; ++theIterator) {
        if (theIterator == this->mEffects.mItems.end())
            break;
        EEAreaEffect* theEffect = *theIterator;
        if (theEffect->mUnit != NULL && theEffect->mUnit->IsProtected())
            continue;
        if (inExclude != NULL) {
            std::vector<EEAreaEffect*>::iterator theOther = inExclude->mItems.begin();
            for (; theOther != inExclude->mItems.end(); ++theOther) {
                if (*theOther == theEffect)
                    break;
            }
            if (theOther != inExclude->mItems.end())
                continue;
        }
        if (inMode && !theEffect->IsImmunity())
            continue;
        if (theEffect->mTemplate->mKind != inKind)
            continue;
        if (!(!inMode ? theEffect->mTemplate->AffectsPlayer(theEffect->mPlayer, inPlayer) :
                        theEffect->mTemplate->AffectsPlayerReversed(theEffect->mPlayer, inPlayer)))
            continue;
        if (theEffect->IsInRange(thePoint))
            return theEffect;
    }
    return NULL;
}

// FUNCTION: EXE 0x67b480
// Tells whether a point lies in the effect's scaled area around its location
bool EEAreaEffect::IsInRange(const GE2DPoint& inPoint)
{
    return this->mTemplate->IsWithin(inPoint, this->mLocation, this->GetScale(), NULL);
}

// FUNCTION: EXE 0x67b4a2
// Tells whether any active effect of the kind covers the point for the player
bool EEAEManager::HasEffect(long inKind, float inX, float inY, unsigned long inPlayer, bool inMode,
                           EEUnitAreaEffectList* inList)
{
    return this->FindEffect(inKind, inX, inY, inPlayer, inMode, inList) != NULL;
}

// FUNCTION: EXE 0x67b527
// Returns the effect of the kind that covers a tile and affects the player, or NULL
EEAreaEffect* EEAEManager::FindEffectAtTile(long inKind, long inX, long inY, unsigned long inPlayer)
{
    return this->FindEffect(inKind, (float)inX, (float)inY, inPlayer, false, NULL);
}
