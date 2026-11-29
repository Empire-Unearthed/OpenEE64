// C:\EEX\Empire Earth\Civilization Builder\EEAECloaking.cpp (name from RTTI EEAECloaking; folder inferred: no
// __FILE__). 0x27aa0b..0x27ac2c: the cloaking area effect (vtable 0x44ba94): ctor, Virtual18, ??_G, dtor,
// Virtual04, Virtual08, Virtual30, Virtual38. The economy area effects' slots follow at 0x27ac2c (EEAEEconomy.cpp).
// Unit flags: the exe's module set.
#include <windows.h>
#include <vector>
#include <map>
#include <set>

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

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEMiniMap.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEAreaEffect.h"
#include "ee/EEAreaEffectTemplate.h"
#include "ee/EEAECloaking.h"
#include "ee/EEModOverride.h"   // DEVIATION (AoC as a mod): the mark EE_OVERRIDABLE

// FUNCTION: EXE 0x67aa0b
// Creates a cloaking area effect from its template
EEAECloaking::EEAECloaking(EEAreaEffectTemplate* inTemplate)
    : EEAreaEffect(inTemplate)
{
}

// FUNCTION: EXE 0x67aa23
// Returns the template's maximum level as the cloaking strength
long EEAECloaking::GetStrength()
{
    return this->mTemplate->mMaxLevel;
}

// SYNTHETIC: EXE 0x67aa2a
// (the scalar deleting destructor; 0x1c bytes)

// FUNCTION: EXE 0x67aa46
// Destroys the cloaking area effect
EEAECloaking::~EEAECloaking()
{
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Civilization Builder/EEAECloaking.cpp
// FUNCTION: EE 0x66353e
// Makes the unit cloakable
// DEVIATION (AoC as a mod): opened for override: an expansion cloaks a unit by its own rule (Art of Conquest: every
// part of a wall or gate)
EE_OVERRIDABLE(simulation)
void EEAECloaking::AppliedTo(EEComplexUnit* inUnit)
{
    inUnit->SetCloakable(true);
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Civilization Builder/EEAECloaking.cpp
// FUNCTION: EE 0x6648a8
// Tells whether the template covers a unit at a point, at the effect's scale
// DEVIATION (AoC as a mod): opened for override: an expansion decides which units a cloaking area covers by its own
// rule (Art of Conquest: unbuilt units too, a global area, one continent)
EE_OVERRIDABLE(simulation)
bool EEAECloaking::Covers(unsigned long inPlayer, EEComplexUnit* inUnit, const GE2DPoint& inPoint)
{
    return this->mTemplate->CoversUnit(inPlayer, inUnit, inPoint, this->GetScale());
}
#endif   // EE_AOC

// FUNCTION: EXE 0x67ab3a
// Reports the cloaking strength for modifier kind 3; other kinds are not modified
bool EEAECloaking::Modify(long inKind, long inValue, long& outValue)
{
    bool theResult = false;
    if (inKind == 3) {
        outValue = this->GetStrength();
        theResult = true;
    }
    return theResult;
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Civilization Builder/EEAECloaking.cpp
// FUNCTION: EE 0x663565
// Restores the unit's own cloakability; moves a unit that was a visible cloaked enemy off the mini map
// DEVIATION (AoC as a mod): opened for override: an expansion decides who stays cloaked when a cloaking area ends by
// its own rule (Art of Conquest: a civilization power)
EE_OVERRIDABLE(simulation)
void EEAECloaking::RemovedFrom(EEComplexUnit* inUnit)
{
    bool theVisible = EEIsCloakedEnemyOf(inUnit, gWorld.mPlayers[gWorld.mCurrentPlayer]);
    inUnit->SetCloakable(inUnit->mUnitClass->mIsCloakable);
    if (theVisible)
        gMiniMap->MoveUnit(inUnit, -10000, -10000, inUnit->mTileX, inUnit->mTileY);
}
#endif   // EE_AOC

// FUNCTION: EE 0x6635b6
// Sets whether the unit can cloak; a unit that cannot is no longer cloaked
// DEVIATION (AoC as a mod): in both games (Art of Conquest's build has no caller of it)
void EEComplexUnit::SetCloakable(bool inValue)
{
    if (this->mIsCloakable != inValue)
        this->mIsCloakable = inValue;
    if (!inValue && this->mIsCloaked != inValue)
        this->mIsCloaked = inValue;
}
