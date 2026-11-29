// Art of Conquest's functions of Empire Earth/AI Thread/EECPAttackSubGroupUnit.cpp (the switch between the two games:
// tools/game_switch.py): the calamities a unit may cast before it picks a target
#include <windows.h>
#include <vector>
#include <deque>
#include <map>
#include <set>
#include <string.h>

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

#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUGCastCalamity.h"
#include "ee/EECalamityClass.h"
#include "ee/EEUnitCalamityClass.h"
#include "ee/EEUnitVectorItem.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEMapDimensions.h"
#include "ee/EEMap.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGlobalConstants.h"
#include "ee/EEAEManager.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEAIContinentManager.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEAIPathSubSector.h"
#include "ee/EECalamityManager.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPASGLand.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPUnitManager.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPAttackSubGroupUnit.h"
#include "ee/EECPASTargetUnit.h"
#include "ee/EEAIUnitTargetingTable.h"

#include "ee/EEFleeFromLocationScreenBase.h"
#include "ee/EEFOLocationScreenBase.h"
#include "ee/EEAIKindIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA EEToHitTable gToHitTable;           // 0x5318e8
extern long& gNumPlayers;                    // 0x530e0c (provisional name)

static const float kASGURange0 = 256.0f;    // 0x43bf38
static const float kASGURange1 = 400.0f;    // 0x43bf3c
static const float kASGURange2 = 576.0f;    // 0x43bf40

// FUNCTION: EXE 0x46307d
// Rates a unit as a calamity target: 1 for a wonder, 0.9 tower, 0.8 gate, 0.6 hospital, 0.5 university,
// 0.4 temple, 0.7 plus a small hit-point term for a unit-producing building, else 0
// port: returns a double, and theResult is one: the original leaves the hit-point term on the x87 stack, unrounded
static double ASGUWonderValue(EEComplexUnit* inUnit)
{
    double theResult = 0.0f;
    if (inUnit->GetTechTreeNode()->mData->mKind == 4)
        theResult = 1.0f;
    else if (inUnit->mUnitClass->mIsTower)
        theResult = 0.9f;
    else if (dynamic_cast<EEUCGate*>(inUnit->mUnitClass) != NULL)
        theResult = 0.8f;
    else {
        switch (inUnit->mUnitClass->mUnitType) {
        case kUnitTypeHospital:
            theResult = 0.6f;
            break;
        case kUnitTypeTemple:
            theResult = 0.4f;
            break;
        case kUnitTypeUniversity:
            theResult = 0.5f;
            break;
        case kUnitTypeBarracks:
        case kUnitTypeDock:
        case kUnitTypeArcheryRange:
        case kUnitTypeSiegeFactory:
        case kUnitTypeStable:
        case kUnitTypeNavyYard:
        case kUnitTypeAirport:
        case kUnitTypeTankFactory:
        case kUnitTypeCyberFactory:
        case kUnitTypeCyberLaboratory:
        case kUnitTypeSpaceDock:
            theResult = (float)inUnit->mHitPoints / ((float)inUnit->mUnitClass->mHitPoints * 100.0f) + 0.7f;
            break;
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x46315b
// Rates a unit as a calamity target the same way as ASGUWonderValue (a second entry point)
// port: returns a double: it hands on ASGUWonderValue's unrounded value
static double ASGUWonderValue2(EEComplexUnit* inUnit)
{
    return ASGUWonderValue(inUnit);
}

// NEAR (77.7): frame slots (0x1c vs 0x10: the original keeps the clamped terms on the FP stack) and the armour
// ratio's operand order (`fld; fld; fdivp`: an accessor value?).
// FUNCTION: EXE 0x463494
// Scores an enemy target for this unit from to-hit chance, targeting weight, distance, importance, damage,
// attack ratio, counters (added twice: x12 and x9), threat and alliance bonuses, and crowding by other attackers
// port: theToHit, theValue, theMaximum, theTerm, theRatio, theValue68, theValue64, theArmor, theValue60,
// theExperience, theTripled, theShare, theDistance are doubles: the original keeps them on the x87 stack, unrounded
float EECPAttackSubGroupUnit::ScoreTarget(EECPASTargetUnit* inTarget)
{
    EEComplexUnit* theUnit = inTarget->mUnit;
    float theScore = 0.0f;
    double theToHit = this->GetToHit(inTarget);
    if (theToHit > 0.0f) {
        EEUnitClassUpgrade* theStats = this->mUnit->mStats;
        theScore = theToHit * 9.0f;
        double theValue = (float)this->GetTargetWeight(inTarget);
        double theMaximum;
        float theRange;
        if (this->mUnit->mUnitClass->mIsMelee) {
            theMaximum = (float)EEAIUnitTargetingTable::sTable[0][9];
            theRange = kASGURange0;
        } else if (theStats->GetRange() <= theStats->mLineOfSight + 0.5f) {
            theMaximum = (float)EEAIUnitTargetingTable::sTable[1][9];
            theRange = kASGURange1;
        } else {
            theMaximum = (float)EEAIUnitTargetingTable::sTable[2][9];
            theRange = kASGURange2;
        }
        double theTerm = theValue / (theMaximum * 3.0f) * 20.0f;
        if (20.0f < theTerm)
            theTerm = 20.0f;
        theScore += theTerm;
        double theRatio = this->mUnit->DistanceSquaredTo(inTarget->mUnit) / theRange;
        if (theRatio >= 1.0f)
            theRatio = 1.0f;
        theScore += (1.0f - theRatio) * 20.0f;
        double theValue68 = this->GetImportanceRatio(inTarget) * 0.5f;
        theScore += (1.0f < theValue68 ? 1.0f : theValue68) * 8.0f;   // the clamp stays on the FPU (fcomp st(1))
        double theValue64 = this->GetTargetDamage(inTarget);
        theScore += theValue64 * 8.0f;
        if (this->mUnit->mStats->GetAttack() != 0.0f && inTarget->mUnit->mStats->GetAttack() != 0.0f) {
            double theArmor = inTarget->mUnit->mStats->GetAttack() / this->mUnit->mStats->GetAttack();
            if (theArmor > 1.5f)
                theArmor = 1.5f;
            else if (theArmor < kHeightEpsilon)
                theArmor = kHeightEpsilon;
            theScore += theArmor * 9.0f;
        }
        double theValue60 = this->GetCounterFactor(inTarget);
        // port: the two counter terms and the experience are added on the x87 stack: the score is stored once
        double theSum = theScore + theValue60 * 12.0f;
        theSum += theValue60 * 9.0f;
        double theExperience = (float)theUnit->mExperience * 0.083333336f;
        if (theExperience >= 1.0f)
            theExperience = 1.0f;
        theScore = theSum + theExperience;
        if (theUnit->mStats->mAreaEffect > 1.0f)
            theScore += 5.0f;
        if (theStats->mAreaEffect > 1.0f)
            theScore += 10.0f;
        if (theUnit->mUnitClass->mIsWall && this->mSubGroup->mState == kASGStateClearSubSector) {
            EECPASGLand* theLand = dynamic_cast<EECPASGLand*>(this->mSubGroup);
            if (theLand != NULL && theLand->mNextSubSectorTile == theUnit->GetTile()) {
                if (theScore < 0.0f)
                    theScore *= 0.25f;
                else
                    theScore *= 1.75f;
            }
        }
        if (this->mUnit->mUnitClass->mAIKind == kAIKindSiege && theUnit->mUnitClass->mIsTower)
            theScore += 40.0f;
        if (theUnit->GetNumCargoUnits() != 0)
            theScore += (float)theUnit->GetNumCargoUnits() * 5.0f;
        if (theUnit->mUnitClass->mAIKind == kAIKindSpecial)
            theScore += 8.0f;
        EEPlayer* thePlayer = ::gWorld.mPlayers[this->mSubGroup->mTask.GetPlayerID()];
        if (thePlayer == theUnit->mPlayer || theUnit->mPlayer->mEnemies[thePlayer->mPlayerID] == 0)
            theScore += 10.0f;
        if (theUnit->mUnitClass->IsLandBuilding() && theUnit->mUnitClass->mMaxVelocity == 0.0f
            && !theUnit->mUnitClass->IsCounteredBy(this->mUnit->mUnitClass->mUnitType)) {
            if (theScore < 0.0f) {
                if (theUnit->mUnitClass->mIsWall)
                    theScore *= 2.1f;
                else
                    theScore *= 1.4f;
            } else
                theScore *= 0.4f;
        }
        if (this->mUnit->DistanceSquaredTo(theUnit) <= theStats->GetRange() * theStats->GetRange()) {
            EEUnitClass* theClass = this->mUnit->mUnitClass;
            if (!theClass->mIsMelee) {
                if (theScore > 0.0f || (theClass->mDomains & kMovementSea)) {
                    if (theClass->mAIKind != kAIKindFieldWeapon)
                        theScore *= 1.4f;
                    else
                        theScore *= 6.75f;
                }
            } else
                theScore *= 1.1f;
        }
        if (this->mSubGroup->mTask.mIsActive && this->mSubGroup->mTask.mUnit != NULL && this->mSubGroup->mTask.mUnit->GetTechTreeNode() != NULL
            && this->mSubGroup->mTask.mUnit->GetTechTreeNode()->mData->mKind == 4) {
            if (theUnit->GetTechTreeNode() != NULL && theUnit->GetTechTreeNode()->mData->mKind == 4) {
                double theTripled = theScore * 3.0f;
                theScore = theTripled < 0.0f ? -theTripled : theTripled;
            }
            thePlayer = ::gWorld.mPlayers[this->mSubGroup->mTask.GetPlayerID()];
            if (theUnit->mPlayer->IsAlly(thePlayer)) {
                if (theScore > 0.0f)
                    theScore *= 5.0f;
                else
                    theScore *= 0.1f;
            } else {
                if (theScore > 0.0f)
                    theScore *= 0.25f;
                else
                    theScore *= 1.25f;
            }
        }
        if (theScore != 0.0f && theUnit->mNumAttackers > 0) {
            // port: theCrowd is a double: the original stores it (fst) but goes on with the unrounded stack copy,
            // except past the range test below, which reloads the stored float
            double theCrowd;
            if (this->mSubGroup->mTargets.size() > 0) {
                double theShare = (float)(unsigned long)this->mSubGroup->GetNumUnits() / this->mSubGroup->mTargets.size();
                theCrowd = (float)theUnit->mNumAttackers;
                if (theShare < theCrowd)
                    theCrowd = (theCrowd - theShare + theShare) * 0.068f;
                else
                    theCrowd *= 0.068f;
            } else
                theCrowd = (float)theUnit->mNumAttackers * 0.068f;
            if (theCrowd != 0.0f && (this->mUnit->mUnitClass->mAIKind == kAIKindFieldWeapon || this->mUnit->mUnitClass->mAIKind == kAIKindSiege)) {
                theCrowd = (float)theCrowd;
                if (this->mUnit->DistanceSquaredTo(theUnit) <= theStats->GetRange() * theStats->GetRange())
                    theCrowd *= 0.5f;
            }
            if (theCrowd >= 0.98f)
                theCrowd = 0.98f;
            // port: the product is stored (fst) and its unrounded stack copy is the one compared with zero
            double theProduct = theScore * (theScore > 0.0f ? 1.0f - theCrowd : theCrowd + 1.0f);
            theScore = theProduct;
            if (theProduct == 0.0f)
                theScore = 1.0f;
        }
    }
    double theDistance = this->mUnit->DistanceSquaredTo(theUnit);
    return theScore;
}

// FUNCTION: EXE 0x46449e
// Casts a calamity if it can; else chooses a target and orders an attack unless the unit already attacks it;
// returns whether the unit has a target
bool EECPAttackSubGroupUnit::Retarget()
{
    if (this->TryCastCalamity())
        return true;
    EETileCoordinate theTile;
    theTile.mX = 0;
    theTile.mY = 0;
    EECPASTargetUnit* theTarget = this->ChooseTarget(false, theTile);
    if (theTarget != NULL && this->GetUnit()->GetUnitClass()->FindAction(kActionInitialAttackState) != NULL) {
        bool theNew = this->GetTarget() != theTarget->GetUnit();
        if (!theNew) {
            EEUGAttackUnit* theGoal = dynamic_cast<EEUGAttackUnit*>(this->GetUnit()->GetLoadGoal());
            if (theGoal == NULL && this->GetUnit()->mGoalQueues[0].mGoals.size() > 0)
                theGoal = dynamic_cast<EEUGAttackUnit*>(this->GetUnit()->mGoalQueues[0].mGoals.back());
            theNew = theGoal == NULL || theGoal->GetTarget() != theTarget->GetUnit();
        }
        if (theNew) {
            this->SetTarget(theTarget->GetUnit());
            this->GetSubGroup()->AttackWith(this, this->GetTarget()->GetComplexUnit(), &theTile);
        }
    }
    return this->GetTarget() != NULL;
}

// FUNCTION: EXE 0x466066
// Lets an SAS explosive expert or cyber ninja (65% of the time, with enough power) cast its calamity on
// the highest-rated building target; returns whether the order was given
// port: theValue is a double: the original keeps it on the x87 stack, unrounded
bool EECPAttackSubGroupUnit::TryCastCalamity()
{
    long theType = this->GetUnit()->mUnitClass->mUnitType;
    if ((theType != kUnitTypeInf10SASExplosiveExpert && theType != kUnitTypeInf15CyberNinja) || !(gPhysics->mRandom.Generate() <= 0.65))
        return false;
    EEUnitCalamityClass* theClass = NULL;
    unsigned long theCalamity = (this->GetUnit()->mUnitClass->mUnitType != kUnitTypeInf15CyberNinja) + 0x1c;
    USingleton<EECalamityManager>::GetInstance()->GetCalamityClass(theCalamity, theClass);
    if (!(this->GetUnit()->GetPower() >= theClass->GetCost()))
        return false;
    EECPASTargetUnit* theChoice = NULL;
    float theBest = 0.0f;
    std::vector<EECPASTargetUnit*>& theTargets = this->mSubGroup->mTargets;
    for (long i = theTargets.size() - 1; i >= 0; i--) {
        EECPASTargetUnit* theTarget = theTargets[i];
        if (this->GetUnit()->IsTargetIgnored(theTarget->mUnit, true) || !theClass->IsValidTarget(this->GetUnit(), theTarget->mUnit))
            continue;
        double theValue;
        if (theCalamity == 0x1c)
            theValue = ASGUWonderValue(theTarget->mUnit);
        else
            theValue = ASGUWonderValue2(theTarget->mUnit);
        if (theValue > theBest) {
            theBest = theValue;
            theChoice = theTarget;
        }
    }
    if (theChoice == NULL)
        return false;
    EEUGCastCalamity* theGoal = new EEUGCastCalamity(this->GetUnit(), theChoice->mUnit, this->GetUnit()->GetTileX(),
        this->GetUnit()->GetTileY(), theCalamity == 0x1c ? 0x3aa8 : 0x277a, true);
    this->SetTarget(theChoice->mUnit);
    if (this->mSubGroup->GiveGoal(this->GetUnit(), theGoal, 0, kActionPrepareToMove))
        return true;
    if (theGoal != NULL)
        delete theGoal;
    return false;
}
