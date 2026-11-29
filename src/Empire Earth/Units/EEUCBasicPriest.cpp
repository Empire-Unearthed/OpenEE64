// C:\EEX\Empire Earth\Units\EEUCBasicPriest.cpp (file name inferred: no __FILE__; the class name). The priests' common
// unit class (conversion): 0x20d571..0x20e2cb (after EEUCBasicCitizen.cpp; EEUCBomb.cpp follows). Unit flags: the
// exe's module set. Order: the conversion cost (static), UpdateConversion (command 0x7d4), ConvertTarget (the convert), Virtual74,
// Virtual78, the can-convert test (static), VirtualA8, VirtualA0, VirtualB4, VirtualB8, then EEComplexUnit's
// helpers that VirtualB8 calls (COMDATs after their first user: inline in the real header? written out of line
// here), ShowConversionEffects, HideConversionEffects.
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
#include "lle/SESoundManager.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicObject.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEEffectManager.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUCAirplane.h"
#include "ee/EEUCBasicPriest.h"
#include "ee/EEModEvents.h"
#include "ee/EEModOverride.h"   // DEVIATION (AoC as a mod): the mark EE_OVERRIDABLE

static const float kBasicPriestNoHeight = -10000.0f;   // 0x446fe0 (provisional name)


// FUNCTION: EE 0x5ffeea
// Returns the faith a conversion by a unit costs: the world table's entry 46, at most the unit's own power (0 if none)
// DEVIATION (AoC as a mod): Empire Earth's function, in both games: Art of Conquest's text has the same body as a
// free function (EEGetConversionCost), which its own texts call; nothing of Art of Conquest's build calls this one
long EEUCBasicPriest::GetConversionCost(EEComplexUnit* inUnit)
{
    long theCost = gWorldTable.GetLongValue(46);
    if (min(theCost, inUnit->mStats->mPower) > 0)
        return min(theCost, inUnit->mStats->mPower);
    return 0;
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBasicPriest.cpp
// FUNCTION: EE 0x5fff1b
// Works a conversion with enough faith: stops at an ally or own unit, shows the indicator on the target, then
// after the minimum time tries once a second (resistance, owner factor, rate) and converts on success
// DEVIATION (AoC as a mod): opened for override: an expansion converts by its own rule (a civ power, protected targets)
// and shows its own effects and warning, which no data carries
EE_OVERRIDABLE(simulation)
void EEUCBasicPriest::UpdateConversion(EEComplexUnit* inUnit)
{
    if (inUnit->GetPower() < this->GetConversionCost(inUnit))
        return;
    EEComplexUnit* theTarget = static_cast<EEComplexUnit*>(dynamic_cast<EEUGAttackUnit*>(inUnit->GetGoal())->mTarget);
    if (theTarget->mPlayer == inUnit->mPlayer || inUnit->mPlayer->mEnemies[theTarget->mPlayer->GetPlayerID()] == 0) {
        inUnit->ReleaseConversionEffect();
        inUnit->ClearGoals(0);
        if (inUnit->mGoalState == NULL)
            inUnit->StartAction(kActionIdle);
        this->ActionChanged(inUnit);
        return;
    }
    if (UIsNone32(inUnit->mConversionEffect.mValue)) {
        EEEffectManager* theManager = gWorld.GetEffectManager();
        EEEffectHandle theHandle;
        if (theManager->CreateUnitEffect(theTarget, EEGraphicEffect::Get(kGraphicEffectPriestConversionIndiator), &theHandle, 0, 0, 0) == 0 &&
            inUnit->mConversionEffect != theHandle)
            inUnit->mConversionEffect = theHandle;
    }
    if (::gWorld.mInCinematic)
        return;
    if (gPhysics->mGameTime - inUnit->mConversionStartTime < (unsigned long)this->mMinConversionTime)
        return;
    long theTime = inUnit->mWorkTimer - (long)(gPhysics->mTickSeconds * -1000.0f);
    if ((unsigned long)theTime >= 1000) {
        float theResistance = theTarget->mStats->mConversionResistance;
        float theChance = inUnit->mStats->mConversionRate;
        float theFactor = theTarget->mPlayer->mConversionFactor;
        // DEVIATION (AoC as a mod): the hook conversion_chance (ee/EEModEvents.h): the chance in a local, which a mod
        // may change
        // port: theProbability is a double: the original keeps the product on the x87 stack, unrounded
        double theProbability = (1.0f - theResistance) * theFactor * theChance;
        if (gModHandlers[kModEventConversionChance] != NULL)
            theProbability = EEModAskConversionChance(inUnit, theTarget, theProbability);
        if (gPhysics->mRandom.Generate() <= theProbability &&
            (theTarget->mTileNode == NULL || !theTarget->GetComplexUnit()->mIsDisabled))
            this->ConvertTarget(inUnit, theTarget);
        else
            inUnit->SetWorkTimer(theTime - 1000);
    } else
        inUnit->SetWorkTimer(theTime);
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBasicPriest.cpp
// FUNCTION: EE 0x6000c6
// Converts the target to the priest's player (with area conversion, also every convertible visible unit nearby),
// spends the faith and plays the converted unit's creation sound for the two players involved
// DEVIATION (AoC as a mod): opened for override: an expansion converts by its own rule (Art of Conquest: its conversion
// effects hidden, its own conversion test and cost)
EE_OVERRIDABLE(simulation)
void EEUCBasicPriest::ConvertTarget(EEComplexUnit* inUnit, EEComplexUnit* inTarget)
{
    bool theFlag;
    std::vector<EEUnit*> theUnits;
    GE3DPoint theLocation;
    EEPlayer* theOldPlayer = inTarget->mPlayer;
    inUnit->ReleaseConversionEffect();
    EEComplexUnit* theConverted = EEConvertUnit(inTarget, inUnit->mPlayer->GetPlayerID(), 1);
    EEUnitClassUpgrade* theStats = theConverted->mStats;
    if (inUnit->mPlayer->mAreaConversion == true) {
        const GETransformation& theConvertedLocation = theConverted->mPhysicalModel.GetLocation();
        theLocation.SetX(theConvertedLocation.GetX());
        theLocation.SetY(theConvertedLocation.GetY());
        theLocation.SetZ(theConvertedLocation.GetZ());
        EEGetUnitsNear(theLocation, gWorldTable.mEntries[0x23].mFloatValue, theUnits);
        for (long i = theUnits.size() - 1; i >= 0; i--) {
            EEUnit* theUnit = theUnits[i];
            if (theUnit->GetComplexUnit() != NULL && ((EEMapTile*)theUnit->mTile)->IsSeenBy(inUnit->GetPlayer()) == true) {
                if (this->CanConvert(inUnit, theUnit->GetComplexUnit(), theFlag))
                    EEConvertUnit(static_cast<EEComplexUnit*>(theUnit), inUnit->mPlayer->GetPlayerID(), 1);
            }
        }
    }
    inUnit->SetPower(inUnit->mPower - this->GetConversionCost(inUnit));
    if (inUnit->mConversionStartTime != 0)
        inUnit->mConversionStartTime = 0;
    EESoundObject* theSound = theStats->mCreationSound;
    if (theSound == NULL)
        return;
    EEPlayer* theCurrent = ::gWorld.mPlayers[::gWorld.mCurrentPlayer];
    if (inUnit->mPlayer == theCurrent || theOldPlayer == theCurrent)
        gSoundManager->Play(theSound->mSampleID, 1.0f, 0.0f, 1.0f, false, NULL);
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBasicPriest.cpp
// FUNCTION: EE 0x600267
// Drops the conversion and heal effects, then starts a conversion (stands; the clock is started once and the
// target's owner warned), waits for reload, or uses the common handling
// DEVIATION (AoC as a mod): opened for override: an expansion warns the target's owner elsewhere and hides its own
// conversion effects here, which no data carries
EE_OVERRIDABLE(simulation)
void EEUCBasicPriest::ActionChanged(EEComplexUnit* inUnit)
{
    inUnit->ReleaseConversionEffect();
    inUnit->ReleaseHealEffect();
    switch (inUnit->mCommand ? inUnit->mCommand->mType : 0) {
    case kActionConvertEnemyUnit:
        inUnit->SetCurrentPhysicsAction(1);
        inUnit->SetTargetSearchTimer(0);
        inUnit->SetAnimation(9, -1, 0);
        if (inUnit->mConversionStartTime == 0) {
            if (inUnit->mConversionStartTime != gPhysics->mGameTime)
                inUnit->mConversionStartTime = gPhysics->mGameTime;
            inUnit->SetWorkTimer(0);
            EEComplexUnit* theTarget = static_cast<EEComplexUnit*>(dynamic_cast<EEUGAttackUnit*>(inUnit->GetGoal())->mTarget);
            EETileLocation theFrom(inUnit->mTileX, inUnit->mTileY);
            EETileLocation theTile(theTarget->mTileX, theTarget->mTileY);
            theTarget->mPlayer->mEvents.AddPlayerEvent(theTile, theFrom, 1, theTarget->GetPlayer(), -1, false);
        }
        inUnit->DropPath();
        break;
    case kActionWaitForReload:
        inUnit->SetCurrentPhysicsAction(3);
        break;
    default:
        this->HandleActionChanged(inUnit);
        break;
    }
}
#endif   // EE_AOC

// FUNCTION: EXE 0x60da7a
// Sets up a new priest like any unit
void EEUCBasicPriest::UnitCreated(EEComplexUnit* inUnit)
{
    EEUnitClass::UnitCreated(inUnit);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBasicPriest.cpp
// FUNCTION: EE 0x600381
// Returns whether a priest can convert a target now (enemy, resistance, faith, priests and buildings rules); outFlag
// is set when the target is shielded
// DEVIATION (AoC as a mod): opened for override: an expansion converts by its own rules (Art of Conquest: a disabled
// but protected target, the priest building's range, a civilization power), before the first tests too
EE_OVERRIDABLE(simulation)
bool EEUCBasicPriest::CanConvert(EEComplexUnit* inPriest, EEComplexUnit* inTarget, bool& outFlag)
{
    long theCost = this->GetConversionCost(inPriest);
    bool theResult = false;
    EEUnitClass* theClass = inTarget->mUnitClass;
    EEUnitClassUpgrade* theTargetStats = inTarget->mStats;
    EEUnitClassUpgrade* theStats = inPriest->mStats;
    if (inTarget->mPlayer == inPriest->mPlayer || inPriest->mPlayer->mEnemies[inTarget->mPlayer->GetPlayerID()] == 0 ||
        theStats->mConversionRate <= 0.0f || inTarget->mIsDisabled)
        return theResult;
    if (theTargetStats->mConversionResistance < 1.0f && inTarget->mHitPoints > 0 && theClass->CanBeAttacked() &&
        gU4E8708[theClass->mFamily][this->mAmmoType] != 0.0f &&
        (theClass->mCategory != this->mCategory || theStats->mConvertsPriests) && inPriest->GetPower() >= theCost &&
        (!theClass->IsLandBuilding() || theStats->mConvertsBuildings)) {
        theResult = true;
        if (!inPriest->mUnitClass->mIsCyber && !theClass->mIsCyber) {
            bool theShielded = inTarget->HasEffect(4);
            outFlag = theShielded;
            theResult = !theShielded;
        }
    }
    // DEVIATION (AoC as a mod): the hook can_convert (ee/EEModEvents.h): a mod may answer otherwise
    if (gModHandlers[kModEventCanConvert] != NULL)
        theResult = EEModAskCanConvert(inPriest, inTarget, outFlag, theResult);
    return theResult;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x60dd0a
// Loads the conversion indicator effect and the class's media
void EEUCBasicPriest::LoadMedia(EEPlayer* inPlayer)
{
    EEGraphicEffect::Get(kGraphicEffectPriestConversionIndiator)->Load(false);
    EEUnitClass::LoadMedia(inPlayer);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBasicPriest.cpp
// FUNCTION: EE 0x6004f4
// Answers the conversion triggers (attacker convertible, enough faith, goal still valid, goal is a conversion,
// target converted); the faith check uses the attacker's conversion cost
// DEVIATION (AoC as a mod): opened for override: an expansion answers a priest's triggers by its own rules (Art of
// Conquest: a protected target, the crusader's convert flag, a trigger of its own)
EE_OVERRIDABLE(simulation)
long EEUCBasicPriest::EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent)
{
    long theResult = 0;
    switch (inEvent) {
    default:
        theResult = EEUnitClass::EvaluateCondition(inUnit, inEvent);
        break;
    case kTriggerAttackerIsLegalConversionTarget: {
        bool theFlag;
        theResult = inUnit->mLastAttacker != NULL && this->CanConvert(inUnit, static_cast<EEComplexUnit*>(inUnit->mLastAttacker), theFlag) ? 1 : 0;
        break;
    }
    case kTriggerHasEnoughManaForConversion:
        theResult = inUnit->mLastAttacker != NULL && inUnit->GetPower() >= this->GetConversionCost(static_cast<EEComplexUnit*>(inUnit->mLastAttacker)) ? 1 : 0;
        break;
    case kTriggerConvertGoalStillValid:
        if (inUnit->mGoalState != NULL) {
            EEUGAttackUnit* theGoal = dynamic_cast<EEUGAttackUnit*>(inUnit->GetGoal());
            if (theGoal != NULL && theGoal->mTarget != NULL &&
                (theGoal->mTarget->mTileNode == NULL || !theGoal->mTarget->GetComplexUnit()->mIsDisabled))
                theResult = 1;
            else
                theResult = 0;
        }
        break;
    case kTriggerGoalIsConversion:
        if (inUnit->mGoalState != NULL) {
            EEUGAttackUnit* theGoal = dynamic_cast<EEUGAttackUnit*>(inUnit->GetGoal());
            if (theGoal != NULL)
                theResult = 1;
        }
        break;
    case kTriggerEnemyUnitConverted:
        if (inUnit->mGoalState != NULL) {
            EEUGAttackUnit* theGoal = dynamic_cast<EEUGAttackUnit*>(inUnit->GetGoal());
            if (theGoal != NULL) {
                EEPlayer* thePlayer = theGoal->mTarget->GetPlayer();
                if (thePlayer == inUnit->GetPlayer() || inUnit->GetPlayer()->mEnemies[thePlayer->GetPlayerID()] == 0)
                    theResult = 1;
            }
        }
        break;
    }
    return theResult;
}
#endif   // EE_AOC

// FUNCTION: EXE 0x60dee4
// Unloads the conversion indicator effect and the class's media
void EEUCBasicPriest::UnloadMedia(EEPlayer* inPlayer)
{
    EEGraphicEffect::Get(kGraphicEffectPriestConversionIndiator)->Unload();
    EEUnitClass::UnloadMedia(inPlayer);
}

#ifndef EE_AOC   // Art of Conquest: Empire Earth/Units/EEUCBasicPriest.cpp
// FUNCTION: EE 0x600664
// Runs the priest's tick (physics, timers, animation, healing, regeneration, faith every 5 seconds outside
// cinematics), then attacks or converts; when not converting, ends any conversion
// DEVIATION (AoC as a mod): opened for override: an expansion regenerates hit points and power by the upgraded stats, a
// rule no data carries
EE_OVERRIDABLE(simulation)
void EEUCBasicPriest::Update(EEComplexUnit* inUnit)
{
    long theFrame = inUnit->mPhysicalModel.GetFrame();
    inUnit->SetLastHitPoints(inUnit->mHitPoints);
    if (this->mPhysicsModel != NULL && inUnit->mTileX != -10000) {
        this->mPhysicsModel->Step(inUnit);
        inUnit->UpdateTurrets();
        inUnit->UpdateOrbitals();
    }
    this->UpdateEffects(inUnit);
    inUnit->UpdateReloadTimer();
    inUnit->UpdateTargetSearchTimer();
    this->UpdateCamouflageTimer(inUnit);
    long theAttack = this->Animate(inUnit);
    this->RefreshSound(inUnit);
    if (this->mIsMedic) {
        inUnit->UpdateHealSearchTimer();
        if (inUnit->mGoalState != NULL && inUnit->mGoalState->mKind == kGoalHealUnit)
            inUnit->mGoalState->Work(inUnit);
    }
    if (this->mRegeneration != 0)
        this->Regenerate(inUnit);
    this->Fn157269(inUnit);
    if (this->mPowerRegeneration > 0 && !::gWorld.mInCinematic) {
        long theRemaining = inUnit->mPowerRegenTimer - gPhysics->mTickTimeMs;
        if (theRemaining <= 0) {
            long theValue = inUnit->mStats->mPowerRegeneration + inUnit->mPower;
            if (theValue > inUnit->mStats->mPower)
                theValue = inUnit->mStats->mPower;
            inUnit->SetPower(theValue);
            theRemaining = 5000;
        }
        inUnit->SetPowerRegenTimer(theRemaining);
    }
    switch (inUnit->mCommand ? inUnit->mCommand->mType : 0) {
    case kActionAttackEnemyUnit:
    case kActionAttackLocation:
    case kActionWaitForReload:
        this->FireOnAttackFrame(inUnit, theAttack, theFrame);
        break;
    case kActionConvertEnemyUnit:
        this->UpdateConversion(inUnit);
        return;
    case kActionResourcesRotting:
        return;
    case kActionUnitRotting: {
        long theTime = inUnit->mRottingAwayTime - gPhysics->mTickTimeMs;
        if (theTime < 0)
            theTime = 0;
        inUnit->SetRottingAwayTime(theTime);
        break;
    }
    }
    if (inUnit->mConversionStartTime != 0)
        inUnit->mConversionStartTime = 0;
    inUnit->ReleaseConversionEffect();
}
#endif   // EE_AOC

// FUNCTION: EXE 0x60e086
// Updates each of the unit's orbitals
void EEComplexUnit::UpdateOrbitals()
{
    unsigned long theCount = this->mNumOrbitals;
    if (theCount != 0) {
        for (unsigned long i = 0; i < theCount; i++)
            this->mOrbitals[i]->Update();
    }
}

// FUNCTION: EXE 0x60e0b2
// Counts the reload timer down by the tick, not below 0
void EEComplexUnit::UpdateReloadTimer()
{
    if (!(this->mReloadTimer > 0))
        return;
    long theTime = this->mReloadTimer - gPhysics->mTickTimeMs;
    if (theTime < 0)
        theTime = 0;
    this->SetReloadTimer(theTime);
}

// FUNCTION: EXE 0x60e0db
// Counts the target search timer down by the tick, not below 0
void EEComplexUnit::UpdateTargetSearchTimer()
{
    if (!(this->mTargetSearchTimer > 0))
        return;
    long theTime = this->mTargetSearchTimer - gPhysics->mTickTimeMs;
    if (theTime < 0)
        theTime = 0;
    this->SetTargetSearchTimer(theTime);
}

// FUNCTION: EXE 0x60e104
// Counts the heal search timer (seconds) down by the tick, not below 0
// port: theValue is a double: the original keeps it on the x87 stack, unrounded
void EEComplexUnit::UpdateHealSearchTimer()
{
    double theValue = this->mHealSearchTimer;
    if (!(theValue > 0.0f))
        return;
    theValue -= gPhysics->mTickTime * 0.001f;   // port: VC6 compiles `/ 1000.0f` as a multiplication by the float 0.001
    if (theValue < 0.0f)
        theValue = 0.0f;
    this->SetHealSearchTimer(theValue);
}

// FUNCTION: EXE 0x60e14c
// Turns the unit's turrets when its model has parts
void EEComplexUnit::UpdateTurrets()
{
    if (this->GetModel()->GetNumParts() != 0)
        this->mUnitClass->TurnTurrets(this);
}

// ICF-FOLDED: EXE 0x418aa9
// (no address of its own: folded into the shared `mov al, 1; ret` body the vtable slot points at)
bool EEUCBasicPriest::CanAttackMove()
{
    return true;
}

// ICF-FOLDED: EXE 0x60d336
// Updates a living citizen's water ripples when the effect detail allows them
// (no address of its own: the same body as EEUCBasicCitizen::UpdateEffects, which ICF kept)
void EEUCBasicPriest::UpdateEffects(EEComplexUnit* inUnit)
{
    if (this->mRippleEffect != NULL && inUnit->mHitPoints != 0 && (unsigned long)this->mRippleEffect->mDetailLevel <= gEffectDetail)
        this->UpdateRipples(inUnit);
}
