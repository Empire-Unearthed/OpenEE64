// Art of Conquest's functions of Empire Earth/Scenario Manager/EEEvent.cpp (tools/game_switch.py): Art of Conquest's
// event effects: the triggering unit, effects that run while loading, and the attributes the expansion added
#include <windows.h>
#include <vector>
#include <set>
#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GERectangle.h"
#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUserInterface.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicObject.h"
#include "ee/EESoundObject.h"
#include "ee/EEButtonObject.h"
#include "lle/FSFile.h"
#include "ee/EEEvent.h"
#include "ee/EEGameVariant.h"
#include "lle/UResourceFile.h"
#include "ee/EEUnitSetManager.h"

double EEApplyEventEffect(float inValue, float inBase, EEEventEffect* inEffect);
long EEApplyEventEffect(long inValue, long inBase, EEEventEffect* inEffect);
long SetEventAreaEffect(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer, EEUnitClass* inClass, EEUnitClassUpgrade* inUpgrade);
long SetEventButton(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer);
long ApplyEventAttribute(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer);
void ApplyEventGatherRate(EEEventEffect* inEffect, long inIndex, EEPlayer* inPlayer, EEUnitClass* inClass, EEUnitClassUpgrade* inUpgrade);
long SetEventUnitModel(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEPlayer* inPlayer);
long SetEventUnitSound(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEPlayer* inPlayer);
long ConvertEventUnits(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEComplexUnit* inUnit);
long SetEventTechTreeMedia(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer);
long PlayEventSound(EEEventEffect* inEffect);
long ResearchEventTechnology(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer);
long MakeEventTechnologyObsolete(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer);
long SetEventPrerequisite(EEEventEffect* inEffect, long inPlayerIndex, long inPrerequisite, EEPlayer* inPlayer);
// kind 7: an empty handler (`return 0`, ICF-folded into 0xfca98; provisional name, defined at the end of the unit)
long EEEventKind7(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer);
void EEReplaceQueuedTechnology(EEPlayer* inPlayer, EEUnitClass* inClass, long inNewTechnology);  // 0x244deb (ee/EEUnitUtilities.h)
long EEGetPlayerUnitsOfType(long inUnitType, long inPlayer, std::vector<EEUnit*>& outUnits);   // 0x24c395 (ee/EEAreaUtilities.h)

// FUNCTION: EXE 0x5cacb4
// Replaces the player's units of one class by the effect's new class (kind 0x13), or only inUnit when it is in the
// effect's unit set and inID is a kind-3 tech node; returns 3 when no unit qualifies
long ConvertEventUnits(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEComplexUnit* inUnit)
{
    std::vector<EEUnit*> theUnits;
    EEPlayer* thePlayer = gWorld.mPlayers[inPlayerIndex];
    unsigned long theFrom = inEffect->mUnitClass;
    bool theInSet = false;
    unsigned long theTo = inEffect->mNewUnitClass;
    long theResult = 0;
    if (inUnit != NULL && thePlayer != NULL && thePlayer->GetTechTree()->Get(inID) != NULL
        && thePlayer->GetTechTree()->Get(inID)->mData->mKind == 3) {
        theFrom = inUnit->GetClass()->mUnitType;
        theInSet = gUnitSetManager.GetSet(inEffect->mUnitSet)->Contains(theFrom);
    }
    if (inUnit != NULL && theInSet)
        theUnits.push_back(inUnit);
    else {
        EEUnitClassUpgrade* theToUpgrade = thePlayer->mUnitClassUpgrades[theTo];
        EEUnitClassUpgrade* theFromUpgrade = thePlayer->mUnitClassUpgrades[theFrom];
        theFromUpgrade->CopyUpgradeLevels(theToUpgrade);
        EEReplaceQueuedTechnology(thePlayer, theFromUpgrade->mUnitClass, theToUpgrade->mUnitClass->mTechnology);
        EEGetPlayerUnitsOfType(theFrom, inPlayerIndex, theUnits);
    }
    if (theUnits.size() != 0) {
        EEUnitClass* theClass = gUnitClassTable[theTo];
        if (theClass != NULL && inUnit != NULL && theInSet) {
            EETechTreeNode* theNode = thePlayer->GetTechTree()->Get(theClass->GetTechnology());
            if (theNode != NULL)
                theNode->mResearchDelay++;
        }
        if (inUnit == NULL || !theInSet)
            thePlayer->MoveQueuedImprovements(theFrom, theTo);
        bool theSetBehavior;
        if (inID == 0x413 || inID == 0x138d)
            theSetBehavior = true;
        else
            theSetBehavior = false;
        EEComplexUnit* theNew = NULL;
        for (std::vector<EEUnit*>::iterator it = theUnits.begin(); it != theUnits.end(); it++) {
            EEUnit* theUnit = *it;
            if (!(theUnit->GetHitPoints() > 0))
                continue;
            if (theUnit->mTileNode == NULL || theUnit->GetComplexUnit()->mPreviousPart == NULL)
                theNew = EEReplaceUnit(static_cast<EEComplexUnit*>(theUnit), inPlayerIndex, theClass);
            if (theSetBehavior && theNew != NULL)
                theNew->SetBehavior(theNew->GetClass()->mBehavior);
        }
    } else
        theResult = 3;
    return theResult;
}
