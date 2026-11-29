// EEAoCCivPowers: the civilization powers whose effect sits at one of the game's hooks where the game's own text of
// the function runs under the mod, each handler Art of Conquest's own text at that place (new unit, not in the
// original game; ee/EEModEvents.h). Art of Conquest's build keeps that text where it was, in its versions of the
// functions, and compiles none of this unit. A power whose function the module overrides with Art of Conquest's
// text has no handler here: that text has the power's line, and the game's text with its hook does not run.
//   - Metallurgy, can_afford: gold and iron pay for each other (EEPlayer::CanAffordSingleResource and
//     CanAffordScaled, not marked; Art of Conquest's EEPlayer::Pay, carried, asks them);
//   - Camouflage, unit_action_changing: a unit's camouflage timers as its action changes (EEComplexUnit::AIStep, not
//     marked, and StartAction, Art of Conquest's UpdateCamouflage before the command changes); StartAction is the
//     module's own (below): Art of Conquest's text while a game is loaded or populated, the game's otherwise;
//   - Just In Time Manufacturing, player_tick: the timer after which the power works in a game of the resources
//     setting 4, and its chat line (EEPhysics::Tick, not marked).
// Adaptation (EEUCBasicPriest::UpdateConversion), Flaming Arrows (EEUCProjectile::ActionChanged) and Metallurgy's
// payment (EEPlayer::Pay) are Art of Conquest's texts, carried. The powers are on offer and given by the module's
// EECivilizationManager::Load and ApplyUpgradeLevel (EEAoCCivilization.cpp).
#include <windows.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/USingleton.h"
#include "lle/UResourceFile.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEResourceType.h"
#include "ee/EECivPowersManager.h"
#include "ee/EEUserInterface.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModEvents.h"
#include "ee/EEModNative.h"

#include "EEAoCMod.h"
#include "ee/EEModOverride.h"   // EE_MOD_DECORATED

// can_afford: Art of Conquest's EEPlayer::CanAffordSingleResource (0x5652a0) and CanAffordScaled (0x56542e), their
// Metallurgy: where gold or iron alone does not pay, both together may pay the two costs. Art of Conquest's texts
// answer yes wherever Empire Earth's do, so a yes is kept, and a no is answered again by Art of Conquest's text for a
// player with the power.
static bool EEAoCMetallurgyCanAfford(EEPlayer* inPlayer, EETechTreeNode* inNode, long inUnitClass, float inScale,
                                     long inCount, bool inOneResource, bool inCanAfford)
{
    if (inCanAfford || !gCivPowersManager.HasPower(inPlayer, kCivPowerMetallurgy))
        return inCanAfford;
    bool theResult;
    long theCost;
    if (inOneResource) {
        theResult = false;
        long theResource = inNode->mData->mCostResource;
        if (theResource != 0 && inNode->mData->mRequiredStatisticValue != 0) {
            if (theResource != 1 &&
                inPlayer->mResourceCaps[theResource] >= inPlayer->ScaleCost(inNode->GetCost(theResource, inUnitClass, 1.0f)) * inCount)
                theResult = true;
            else {
                for (unsigned long i = 2; i < 7 && !theResult; i++) {
                    long theAmount = inPlayer->mResourceCaps[i];
                    theResult = theAmount >= inPlayer->ScaleCost(inNode->GetCost(i, inUnitClass, 1.0f)) * inCount;
                    if (theResult || (i != 6 && i != 5))
                        continue;
                    theCost = inPlayer->ScaleCost((long)(inNode->GetCost(kResourceIron, inUnitClass, 1.0f) + 0.0001f)) * inCount;
                    theCost += inPlayer->ScaleCost((long)(inNode->GetCost(kResourceGold, inUnitClass, 1.0f) + 0.0001f)) * inCount;
                    if (inPlayer->mResourceCaps[kResourceIron] + inPlayer->mResourceCaps[kResourceGold] >= theCost)
                        theResult = true;
                }
            }
            if (theResult == true) {
                if (inPlayer->mSavedGroups.GetLastValue(inNode->mData->mRequiredStatistic) < inNode->mData->mRequiredStatisticValue)
                    theResult = false;
            }
        }
    } else {
        theResult = true;
        for (unsigned long i = 2; i < 7 && theResult; i++) {
            long theAmount = inPlayer->mResourceCaps[i];
            theResult = theAmount >= inPlayer->ScaleCost((long)(inNode->GetCost(i, inUnitClass, 1.0f) * inScale + 0.0001f)) * inCount;
            if (theResult || (i != 6 && i != 5))
                continue;
            theCost = inPlayer->ScaleCost((long)(inNode->GetCost(kResourceIron, inUnitClass, 1.0f) * inScale + 0.0001f)) * inCount;
            theCost += inPlayer->ScaleCost((long)(inNode->GetCost(kResourceGold, inUnitClass, 1.0f) * inScale + 0.0001f)) * inCount;
            if (inPlayer->mResourceCaps[kResourceIron] + inPlayer->mResourceCaps[kResourceGold] >= theCost)
                theResult = true;
        }
    }
    return theResult;
}

// unit_action_changing: Art of Conquest's EEComplexUnit::StartAction (0x5fdfa5) and AIStep update the camouflage
// (EEComplexUnit::UpdateCamouflage, 0x5ff6b4, Art of Conquest's text) before the unit's command changes; its other
// caller, EEComplexUnit::CopyFrom, is a marked function
static void EEAoCCamouflageActionChanging(EEComplexUnit* inUnit, long inAction, long inNewAction)
{
    inUnit->UpdateCamouflage(inNewAction);
}

// The game's own text of StartAction (ee/EEModOverride.h: F$base)
extern "C" void EEAoCStartActionBase(EEComplexUnit* inThis, long inAction) __asm__(EE_MOD_DECORATED("?StartAction@EEComplexUnit@@QEAAXJ@Z$base", "_ZN13EEComplexUnit11StartActionEl$base"));

// The game's marked EEComplexUnit::StartAction, two texts by the time it runs in:
//   - while a saved game, a scenario or a campaign is loaded and its world populated (gLoadingSavedGame), Art of
//     Conquest's text (0x5fdfa5), whole: there the game's text announces no hook (no hook is announced during a
//     load), but Art of Conquest's updates the camouflage of each unit made idle (EEUnitClass::UnitCreated), and no
//     save holds those timers, so a loaded unit would otherwise keep the wrong ones;
//   - at any other time the game's own text (F$base), with its hooks unit_action_changing and unit_action_changed
//     for every mod: the handler above answers unit_action_changing as Art of Conquest's text does.
// Overriding with Art of Conquest's text at all times would silence both hooks for every other mod.
// (AIStep, the hook's other site, has no such gap: only the physics thread's tick runs it, never during a load.)
void EEComplexUnit::StartAction(long inAction)
{
    if (!gLoadingSavedGame) {
        EEAoCStartActionBase(this, inAction);
        return;
    }
    if (this->mCommand != NULL && !this->GetUnitClass()->IsLandBuilding()) {
        unsigned long theAction = this->GetCommandType();
        if (theAction >= kActionDying && theAction <= kActionKill &&
            ((unsigned long)inAction < kActionDying || (unsigned long)inAction > kActionKill)) {
            return;
        }
    }
    this->UpdateCamouflage(inAction);
    this->mCommand = this->GetUnitClass()->FindAction(inAction);
}

// player_tick: Art of Conquest's EEPhysics::Tick (0x55e6a6) runs the Just In Time Manufacturing timer where Empire
// Earth's text announces the tick: once the game clock passes world value 0x5e (seconds) the timer is over (the saved
// flag EEPhysics::mResourceTimerPending, which the game's Reset sets), and the player at this machine is told when
// the game's resources setting is 4 and they have the power. The tick is announced for each player in turn: the
// first call of a tick does the work, as Art of Conquest's text does it once, and the others find the timer over.
static void EEAoCJustInTimeTick(EEPlayer* inPlayer)
{
    if (!gPhysics->mResourceTimerPending)
        return;
    long theResourceTime = gWorldTable.GetLongValue(0x5e) * 1000;
    if (theResourceTime <= gPhysics->mGameClock) {
        gPhysics->mResourceTimerPending = false;
        if (gWorld.mGameOptions.mResources == 4
            && gCivPowersManager.HasPower(gWorld.GetCurrentPlayer(), kCivPowerJustInTimeManufacturing)) {
            UWideString theText;
            gResource->GetString(IDS_JUST_IN_TIME_MANUFANUFACTURING_IS_NOW, theText);
            gUserInterface->AddChatLogEntry(theText, 0);
        }
    }
}

void EEAoCRegisterCivPowers(const EEModHost* inHost, const EEMod& inMod)
{
    inHost->mOn(inMod, "can_afford",
                (EEModFunction)static_cast<EEModCanAffordFunction>(&EEAoCMetallurgyCanAfford));
    inHost->mOn(inMod, "unit_action_changing",
                (EEModFunction)static_cast<EEModUnitActionChangingFunction>(&EEAoCCamouflageActionChanging));
    inHost->mOn(inMod, "player_tick", (EEModFunction)static_cast<EEModPlayerTickFunction>(&EEAoCJustInTimeTick));
}
