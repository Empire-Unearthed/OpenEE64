// Art of Conquest's functions of Empire Earth/AI Thread/EECPAttackSubGroup.cpp (the switch between the two games:
// tools/game_switch.py): a carried planet spaceship is placed like an aircraft, an attack may be a crusader's
// conversion or a special attack, and a unit's line of sight has its bonus.
#include <windows.h>
#include <vector>
#include <deque>
#include <map>
#include <set>
#include <algorithm>
#include <string.h>
#include <typeinfo>

#include "lle/LowLevelEngine.h"
#include "ee/EmpireEarth.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFile.h"
#include "lle/FSRestorable.h"
#include "lle/USingleton.h"
#include "lle/U2DPoint.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/UMemoryPool.h"

#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGAttackUnit.h"
#include "lle/GERectangle.h"
#include "ee/EEMapDimensions.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGlobalConstants.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIPathSubSector.h"
#include "ee/EETown.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPASTargetUnit.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPAttackSubGroupUnit.h"
#include "ee/EECPCombatManager.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EECPIntelligence.h"
#include "ee/EECPPersonnel.h"
#include "ee/EEAutoPathRequest.h"
#include "ee/EEPathManager.h"
#include "ee/EECPAttackFormation.h"
#include "ee/EEFOLocationScreenBase.h"
#include "ee/EECalamityClass.h"
#include "ee/EEUnitCalamityClass.h"
#include "ee/EECCSpecialAttack.h"
#include "ee/EECalamityManager.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EECivPowersManager.h"
#include "ee/EEGroupCluster.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEUnitUtilities.h"

// 0x564f6 (cdecl; EECPAttackGroup.cpp's range): a new sub group unit of inUnit's kind (provisional name)
EECPAttackSubGroupUnit* EECPCreateSubGroupUnit(EEComplexUnit* inUnit, EECPAttackSubGroup* inSubGroup, bool inGeneric);

// FUNCTION: EXE 0x45b5e6
// Orders a unit to attack the target (or its carrier); crusaders may convert, and flaming archers, fanatics and
// capital ships may use their special attack; then queues a move to the given tile unless it is (0,0)
void EECPAttackSubGroup::AttackWith(EECPAttackSubGroupUnit* inUnit, EEComplexUnit* inTarget, EETileCoordinate* inTile)
{
    bool theUnused;
    long theAction;
    if (inTarget->mContainer)
        inTarget = inTarget->mContainer;
    bool theRanged = inUnit->GetUnit()->GetUnitClass()->mConversionRate != 0.0f;
    if (inUnit->IsDone())
        return;
    inUnit->SetTarget(inTarget);
    if (!theRanged) {
        theAction = 2016;
    } else {
        theAction = 2004;
        if (inTarget->mUnitClass->mIsGaiaPlaceable)
            return;
    }
    bool theSpecial = false;
    if (inUnit->GetUnit()->GetUnitClass()->IsCrusader() && EECanConvert(inUnit->GetUnit(), inTarget, theUnused)
        && gPhysics->GetRandom() <= 0.35f)
        theSpecial = true;
    EEUGAttackUnit* theGoal = new EEUGAttackUnit(inUnit->GetUnit(), inTarget, true, theSpecial);
    if (!this->GiveGoal(inUnit->GetUnit(), theGoal, 0, theAction)) {
        if (theGoal)
            delete theGoal;
    } else {
        long theType = inUnit->GetUnit()->GetUnitClass()->mUnitType;
        if ((theType == kUnitTypeArch03SimpleBowmanFlaming || theType == kUnitTypeArch05CompositeBowFlaming || theType == kUnitTypeArch06LongBowFlaming) && inTarget->mUnitClass->IsLandBuilding()) {
            EECCSpecialAttack* theClass = NULL;
            USingleton<EECalamityManager>::GetInstance()->GetCalamityClass(0x17, theClass);
            if (gUnitSetManager.GetSet(theClass->GetUnitSet())->Contains(inTarget->mUnitClass->mUnitType)
                && inUnit->GetUnit()->GetPower() >= theClass->GetCost()
                && gWorldTable.GetFloatValue(0x54) >= gPhysics->GetRandom()) {
                inUnit->GetUnit()->SetPower(inUnit->GetUnit()->GetPower() - theClass->GetCost());
                inUnit->GetUnit()->mIsSpecialAttack = true;
            }
        } else if (gCivPowersManager.HasPower(inUnit->GetUnit()->GetPlayer(), kCivPowerFanaticism)
                   && gUnitSetManager.GetSet(0x2f)->Contains(inUnit->GetUnit()->GetUnitClass()->mUnitType)
                   && !inUnit->GetUnit()->IsCloaked()
                   // port: (float): the original spills the roll as a float across the GetFloatValue2 call
                   && (float)gPhysics->mRandom.Generate() <= gWorldTable.GetFloatValue2(0x54)) {
            inUnit->GetUnit()->GoFanatic();
        } else if (inUnit->GetUnit()->GetUnitClass()->mUnitType == kUnitTypeSp15CapitalShip || inUnit->GetUnit()->GetUnitClass()->mUnitType == kUnitTypeCapitalShipYamato) {
            EECCSpecialAttack* theClass = NULL;
            USingleton<EECalamityManager>::GetInstance()->GetCalamityClass(0x1e, theClass);
            if (inTarget->mHitPoints > inUnit->GetUnit()->GetUnitClass()->mProjectileClass->mAttack
                && inUnit->GetUnit()->GetPower() >= theClass->GetCost()
                && gPhysics->mRandom.Generate() <= 0.25f) {
                inUnit->GetUnit()->SetPower(inUnit->GetUnit()->GetPower() - theClass->GetCost());
                inUnit->GetUnit()->mIsSpecialAttack = true;
            }
        }
    }
    if (inTile->GetX() == 0 && inTile->GetY() == 0)
        return;
    EEUGLocation* theMove = new EEUGLocation(GE2DPoint(inTile->GetX() + 0.5f, inTile->GetY() + 0.5f), true, true, false,
                                             0.0f, false, false);
    if (!this->GiveGoal(inUnit->GetUnit(), theMove, 1, kActionPrepareToMove) && theMove)
        delete theMove;
}
