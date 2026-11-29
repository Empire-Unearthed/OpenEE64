// Art of Conquest's functions of Empire Earth/AI Thread/EECPUnitSelector.cpp (tools/game_switch.py): Art of Conquest's
// unit selection: a fourth (space) domain
#include <windows.h>
#include <vector>
#include <map>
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
#include "lle/USingleton.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEDebugTrace.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPUnitRequirement.h"
#include "ee/EECPCombatStrategy.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPCombatManager.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPIntelligence.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EECPDefenseCommander.h"
#include "ee/EECPPersonnel.h"
#include "ee/EEUnitSetManager.h"






#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "ee/EEAIRandom.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EETown.h"
#include "ee/EEAIFOUnitsToKillScoringBase.h"
#include "ee/EECPUMGatherUnitsScreenBase.h"
#include <EEAIFunctionObjects.h>
#include "ee/EEArtificialIntelligence.h"
#include "ee/EECivPowersManager.h"
#include "ee/EECPUnitManager.h"
#include "ee/EETeam.h"
#include "ee/EEGlobalConstants.h"

// AllocateCounterUnits's sort predicate over its (family, weight) pairs (COMDATs 0x9ba80/0x9bff6: `cmp [val+4], [first+4]; jl`):
// the lighter family first (provisional name)
struct EECPUSFamilyWeightLess {
    bool operator()(const std::pair<long, long>& inLeft, const std::pair<long, long>& inRight) const
    {
        return inLeft.second < inRight.second;
    }
};

// FUNCTION: EXE 0x4995ea
// Fills a special requirement: maybe a paratrooper plane, then priests, prophets, heroes and carriers by the
// player's chances and population caps, taking the group's own units first, then gathered classes
// Requirement kind 2. Unit 0x2e1 needs civ power 0x34 and comes half the time; each special kind is counted with an
// EECPUGatherSpecialUnitsCount against a ceiling of the player's maximum.
// NEAR: the original expands GetRandom() in the last two blocks
void EECPUnitSelector::AllocateSpecialUnits(EECPUnitSelectionGroup* inGroup, EECPUnitRequirement* inRequirement)
{
    EECPUGatherSpecialUnitsCount theGatherer(inGroup->GetPlayer(), 0, 0);
    std::map<long, std::vector<long>*>::iterator it;
    EECPCombatStrategy* theStrategy = inGroup->GetStrategy();
    long theMaxUnits = this->GetPlayer()->GetPopulationLimit(0);
    long theClassID = 0;
    long theWanted;
    long theLimit;
    bool theAvailable;
    long i;
    long j;
    long k;
    if (theStrategy->GetNumLand() >= 4 && theStrategy->GetNumAir() > 0 && (gWorld.GetMap()->GetMapCharacteristics() & kRMMapPlanetsMap) != kRMMapPlanetsMap &&
        gCivPowersManager.HasPower(this->GetPlayer(), kCivPowerParatroopers) &&
        this->GetPlayer()->GetTechnologies()->Get(gUnitClassTable[kUnitTypeParatrooperPlane]->GetTechnology())->GetIsAvailable() && gPhysics->GetRandom() <= 0.5f) {
        inGroup->mSelected.push_back(0x2e1);
        theStrategy->mNumLand -= 4;
        theStrategy->mNumAir = max(theStrategy->GetNumAir() - 1, 0);
    }
    if (theStrategy->GetNumLand() > 0) {
        // unit type 1
        if (gPhysics->GetRandom() <= this->GetPlayer()->GetPriestChance() &&
            (theStrategy->GetKind() == 4 || theStrategy->GetKind() == 5 || (gUnitClassTable[kUnitTypePriest]->GetIsAttackUnit() && theStrategy->GetKind() == 0) ||
             (gUnitClassTable[kUnitTypePriest]->GetIsDefenseUnit() && theStrategy->GetKind() == 1))) {
            theWanted = gPhysics->GetRandom(1L, max(min(this->GetPlayer()->GetPriestMaxPerGroup(), theStrategy->GetNumLand() - 1), 1L));
            theGatherer.mUnits = 0;
            theGatherer.mRequested = 0;
            theGatherer.mCategory = kAIKindNone;
            theGatherer.mUnitType = kUnitTypePriest;
            this->GetPlayer()->GetCivilizationManager()->GetUnitManager()->GatherUnits(theGatherer);
            theLimit = UMCeil(this->GetPlayer()->GetPriestPopPercentage() * theMaxUnits);
            if (theGatherer.GetUnits() + theGatherer.GetRequested() < theLimit) {
                theWanted = min(theWanted, theLimit - theGatherer.GetRequested() - theGatherer.GetUnits());
                if (theWanted > 0) {
                    theAvailable = inGroup->mGatherer.TakeUnitClass(kUnitTypePriest) == kUnitTypePriest;
                    if (!theAvailable) {
                        for (i = inGroup->mUnits.size() - 1; i >= 0; i--) {
                            if (theWanted <= 0)
                                break;
                            if ((*(inGroup->mUnits.begin() + i))->GetClass()->GetUnitType() != kUnitTypePriest)
                                continue;
                            inGroup->mUnitIDs.push_back((*(inGroup->mUnits.begin() + i))->GetUnitID());
                            theStrategy->mNumLand = max(theStrategy->GetNumLand() - 1, 0);
                            inGroup->mUnits[i]->Dereference();
                            inGroup->mUnits.erase(inGroup->mUnits.begin() + i);
                            theWanted--;
                        }
                        if (theWanted > 0) {
                            for (it = inGroup->mClassesByKind.begin(); it != inGroup->mClassesByKind.end() && !theAvailable;
                                 ++it) {
                                for (j = it->second->size() - 1; j >= 0 && !theAvailable; j--)
                                    theAvailable = (*it->second)[j] == 1;
                            }
                        }
                    }
                    if (theAvailable) {
                        for (k = theWanted - 1; k >= 0; k--) {
                            inGroup->mSelected.push_back(1);
                            inGroup->GetStrategy()->mNumLand = max(inGroup->GetStrategy()->GetNumLand() - 1, 0);
                        }
                    }
                }
            }
        }
        theGatherer.mUnits = 0;
        theGatherer.mRequested = 0;
        theGatherer.mUnitType = 0;
        theGatherer.mCategory = kAIKindNone;

        // unit type 0xd8
        if (theStrategy->GetNumUnits() > 1 && gPhysics->GetRandom() <= this->GetPlayer()->GetProphetChance() &&
            (theStrategy->GetKind() == 4 || theStrategy->GetKind() == 5 ||
             (gUnitClassTable[kUnitTypeProphet]->GetIsAttackUnit() && theStrategy->GetKind() == 0) ||
             (gUnitClassTable[kUnitTypeProphet]->GetIsDefenseUnit() && theStrategy->GetKind() == 1))) {
            theWanted = gPhysics->GetRandom(1L, max(min(this->GetPlayer()->GetProphetMaxPerGroup(), theStrategy->GetNumLand() - 1), 1L));
            theGatherer.mUnits = 0;
            theGatherer.mRequested = 0;
            theGatherer.mCategory = kAIKindNone;
            theGatherer.mUnitType = kUnitTypeProphet;
            this->GetPlayer()->GetCivilizationManager()->GetUnitManager()->GatherUnits(theGatherer);
            theLimit = UMCeil(this->GetPlayer()->GetProphetPopPercentage() * theMaxUnits);
            if (theGatherer.GetUnits() + theGatherer.GetRequested() < theLimit) {
                theWanted = min(theWanted, theLimit - theGatherer.GetRequested() - theGatherer.GetUnits());
                if (theWanted > 0) {
                    theAvailable = inGroup->mGatherer.TakeUnitClass(kUnitTypeProphet) == kUnitTypeProphet;
                    if (!theAvailable) {
                        for (i = inGroup->mUnits.size() - 1; i >= 0; i--) {
                            if (theWanted <= 0)
                                break;
                            if (inGroup->mUnits[i]->GetClass()->GetUnitType() != kUnitTypeProphet)
                                continue;
                            inGroup->mUnitIDs.push_back(inGroup->mUnits[i]->GetUnitID());
                            theStrategy->mNumLand = max(theStrategy->GetNumLand() - 1, 0);
                            inGroup->mUnits[i]->Dereference();
                            inGroup->mUnits.erase(inGroup->mUnits.begin() + i);
                            theWanted--;
                        }
                        if (theWanted > 0) {
                            for (it = inGroup->mClassesByKind.begin(); it != inGroup->mClassesByKind.end() && !theAvailable;
                                 ++it) {
                                for (j = it->second->size() - 1; j >= 0 && !theAvailable; j--)
                                    theAvailable = (*it->second)[j] == 0xd8;
                            }
                        }
                    }
                    if (theAvailable) {
                        for (k = theWanted - 1; k >= 0; k--) {
                            inGroup->GetStrategy()->mNumLand = max(inGroup->GetStrategy()->GetNumLand() - 1, 0);
                            inGroup->mSelected.push_back(0xd8);
                        }
                    }
                }
            }
        }
        theGatherer.mUnits = 0;
        theGatherer.mRequested = 0;
        theGatherer.mUnitType = 0;
        theGatherer.mCategory = kAIKindNone;

        // category 0x1b
        if (theStrategy->GetNumUnits() > 1 && gPhysics->mRandom.Generate() <= this->GetPlayer()->GetHeroChance() && gUnitClassTable[kUnitTypeH24HannibalMorale] != NULL &&
            (theStrategy->GetKind() == 4 || theStrategy->GetKind() == 5 ||
             (gUnitClassTable[kUnitTypeH24HannibalMorale]->GetIsAttackUnit() && theStrategy->GetKind() == 0) ||
             (gUnitClassTable[kUnitTypeH24HannibalMorale]->GetIsDefenseUnit() && theStrategy->GetKind() == 1))) {
            theWanted = gPhysics->GetRandom(1L, max(min(this->GetPlayer()->GetHeroMaxPerGroup(), theStrategy->GetNumLand() - 1), 1L));
            theGatherer.mUnits = 0;
            theGatherer.mRequested = 0;
            theGatherer.mUnitType = 0;
            theGatherer.mCategory = kAIKindHero;
            this->GetPlayer()->GetCivilizationManager()->GetUnitManager()->GatherUnits(theGatherer);
            theLimit = UMCeil(this->GetPlayer()->GetHeroPopPercentage() * theMaxUnits);
            if (theGatherer.GetUnits() + theGatherer.GetRequested() < theLimit &&
                (gWorld.GetGameOptions().GetIsScenarioGame() || this->GetPlayer()->GetHeroCount(true, true) < this->GetPlayer()->GetHeroLimit())) {
                theWanted = min(theWanted, theLimit - theGatherer.GetRequested() - theGatherer.GetUnits());
                if (theWanted > 0) {
                    theClassID = inGroup->mGatherer.TakeByKind(0x1b);
                    if (theClassID != 0) {
                        inGroup->mSelected.push_back(theClassID);
                        theWanted--;
                    }
                    if (theWanted > 0) {
                        for (i = inGroup->mUnits.size() - 1; i >= 0; i--) {
                            if (theWanted <= 0)
                                break;
                            if (inGroup->mUnits[i]->GetClass()->GetAIKind() != kAIKindHero)
                                continue;
                            inGroup->mUnitIDs.push_back(inGroup->mUnits[i]->GetUnitID());
                            theStrategy->mNumLand = max(theStrategy->GetNumLand() - 1, 0);
                            inGroup->mUnits[i]->Dereference();
                            inGroup->mUnits.erase(inGroup->mUnits.begin() + i);
                            theWanted--;
                        }
                        if (theWanted > 0 && inGroup->mClassesByKind.find(0x1b) != inGroup->mClassesByKind.end()) {
                            theClassID = this->GetRandomOfKind(kAIKindHero, inGroup->mClassesByKind);
                            if (theClassID != 0) {
                                for (k = theWanted - 1; k >= 0; k--) {
                                    inGroup->GetStrategy()->mNumLand = max(inGroup->GetStrategy()->GetNumLand() - 1, 0);
                                    inGroup->mSelected.push_back(theClassID);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    theGatherer.mUnits = 0;
    theGatherer.mRequested = 0;
    theGatherer.mUnitType = 0;
    theGatherer.mCategory = kAIKindNone;

    // category 0xf
    if (!(theStrategy->GetNumSea() > 0) || !(theStrategy->GetNumUnits() > 1) || !(gPhysics->mRandom.Generate() <= this->GetPlayer()->GetCarrierChance()) ||
        gUnitClassTable[kUnitTypeS11EnterpriseAircraftCarrier] == NULL ||
        (theStrategy->GetKind() != 4 && theStrategy->GetKind() != 5 && (!gUnitClassTable[kUnitTypeS11EnterpriseAircraftCarrier]->GetIsAttackUnit() || theStrategy->GetKind() != 0) &&
         (!gUnitClassTable[kUnitTypeS11EnterpriseAircraftCarrier]->GetIsDefenseUnit() || theStrategy->GetKind() != 1)))
        return;
    theWanted = gPhysics->GetRandom(1L, max(min(this->GetPlayer()->GetCarrierMaxPerGroup(), theStrategy->GetNumSea() - 1), 1L));
    theGatherer.mUnits = 0;
    theGatherer.mRequested = 0;
    theGatherer.mUnitType = 0;
    theGatherer.mCategory = kAIKindAircraftCarrier;
    this->GetPlayer()->GetCivilizationManager()->GetUnitManager()->GatherUnits(theGatherer);
    theLimit = UMCeil(this->GetPlayer()->GetCarrierPopPercentage() * theMaxUnits);
    if (!(theGatherer.GetUnits() + theGatherer.GetRequested() < theLimit))
        return;
    theWanted = min(theWanted, theLimit - theGatherer.GetRequested() - theGatherer.GetUnits());
    if (theWanted <= 0)
        return;
    theClassID = inGroup->mGatherer.TakeByKind(0xf);
    if (theClassID != 0) {
        inGroup->mSelected.push_back(theClassID);
        theWanted--;
    }
    if (theWanted <= 0)
        return;
    for (i = inGroup->mUnits.size() - 1; i >= 0; i--) {
        if (theWanted <= 0)
            break;
        if (inGroup->mUnits[i]->GetClass()->GetAIKind() != kAIKindAircraftCarrier)
            continue;
        inGroup->mUnitIDs.push_back(inGroup->mUnits[i]->GetUnitID());
        theStrategy->mNumSea = max(theStrategy->GetNumSea() - 1, 0);
        inGroup->mUnits[i]->Dereference();
        inGroup->mUnits.erase(inGroup->mUnits.begin() + i);
        theWanted--;
    }
    if (theWanted <= 0 || inGroup->mClassesByKind.find(0xf) == inGroup->mClassesByKind.end())
        return;
    theClassID = this->GetRandomOfKind(kAIKindAircraftCarrier, inGroup->mClassesByKind);
    if (theClassID == 0)
        return;
    for (k = theWanted - 1; k >= 0; k--) {
        inGroup->GetStrategy()->mNumSea = max(inGroup->GetStrategy()->GetNumSea() - 1, 0);
        inGroup->mSelected.push_back(theClassID);
    }
}

// FUNCTION: EXE 0x49a695
// Sets the strategy's space, air, sea and land shares (unless they sum to exactly 100) from the epoch, map,
// towns and both players' strengths, then lets the strategy compute its counts
// port: share, second are doubles: the original keeps them on the x87 stack, unrounded
// port: so are result (rounded when it becomes mAirShare) and third (rounded when it becomes mLandShare)
void EECPUnitSelector::ComputeDomainShares(EECPUnitSelectionGroup* inGroup)
{
    EECPCombatStrategy* s=inGroup->mStrategy;
    float remaining=1.0f;
    if(s->mSpaceShare+(s->mAirShare+(s->mSeaShare+s->mLandShare))!=100.0f) {
        if(inGroup->mPlayer->GetTechTree()->mCurrentEpoch>=EEEpochFrom(kTechEpochSpace)) {
            inGroup->mStrategy->mSpaceShare=!gWorld.GetMap()->GetTerrainMesh().GetIsSpaceMap()?0.0f:this->GetDomainShare(inGroup,false);
            remaining=1.0f-inGroup->mStrategy->mSpaceShare;
        }
        EEComputerPlayer* player=inGroup->mPlayer;
        double result=0.0f;
        if(player->GetTechTree()->mCurrentEpoch>=EEEpochFrom(kTechEpochAtomicWW1)) {
            bool calculate=true;
            if((gWorld.mMap->mMapCharacteristics&kRMMapPlanetsMap)==kRMMapPlanetsMap && inGroup->mTask.mIsActive) {
                calculate=false;
                if(!player->GetTownList().empty()) {
                    EEAIContinent* continent=gContinentManager.GetContinentAt(inGroup->mTask.mLocation.mTile.GetX(),inGroup->mTask.mLocation.mTile.mY);
                    if(continent->mID==player->mTowns.back()->mContinent && continent->mCategory!=kContinentCategorySpace) calculate=true;
                }
            }
            if(calculate) {
                EEPlayer* target=inGroup->mTarget;
                float weight=0.0f;
                if(!target->GetTownList().empty() && player->GetNumTowns()!=0) {
                    if(target->GetTownList().back()->mContinent!=player->GetTownList().back()->mContinent && !gWorld.GetMap()->GetTerrainMesh().GetIsSpaceMap())
                        weight=gPhysics->GetRandom(0.1f,0.3f);
                    if(target->GetTownList().size()<=player->GetTownList().size() &&
                       (float)player->mTowns.back()->mValue*1.5f<(float)target->mTowns.back()->mValue)
                        weight+=gPhysics->GetRandom(0.2f,0.4f);
                }
                long targetCount=inGroup->mTargetFile->GetFamilyCount(kAIKindAntiAir);
                long ownCount=inGroup->mPlayerFile->GetFamilyCount(kAIKindAntiAir);
                if(ownCount<targetCount) weight+=gPhysics->GetRandom(0.05f,0.2f);
                if(weight<=0.0f) {
                    if((gWorld.GetMap()->mMapCharacteristics&kRMMapPlanetsMap)==kRMMapPlanetsMap) weight=gPhysics->GetRandom(0.0f,0.1f);
                    else weight=gPhysics->GetRandom(0.2f,0.35f);
                }
                result=gPhysics->GetRandom(0.9f,1.35f)*weight;
                if(result>1.0f) result=0.95f;
                else if(result<0.001f) result=0.0f;
                EECPIntelligencePlayerFile* file=inGroup->mTargetFile;
                long total=file->mSpaceStrength+file->mAirStrength+file->mLandStrength+file->mSeaStrength;
                if(total!=0) {
                    double share=(float)file->mAirStrength/(float)total;
                    if(share>0.0f && result>0.0f) {
                        result=(share-result)*this->mPlayer->mNavalUnitWeight+result;
                        if(result>=1.0f) result=1.0f;
                        if(0.0f>result) result=0.0f;
                    }
                }
                if(result>remaining) result=remaining;
            }
            inGroup->mStrategy->mAirShare=result;
            remaining-=inGroup->mStrategy->mAirShare;
        }
        double second=this->GetDomainShare(inGroup,true);
        if(second>remaining) second=remaining;
        inGroup->mStrategy->mSeaShare=second;
        double third=remaining-second;
        if(third<0.0001f) third=0.0f;
        inGroup->mStrategy->mLandShare=third;
    }
    inGroup->mStrategy->Calculate(inGroup->mPlayerFile,inGroup->mTargetFile);
}

// FUNCTION: EXE 0x49ab2f
// Returns the share of the group for the sea (inSea) or space, from the domain's tile share, own vs target
// strength and a random factor; with no target strength there it always divides by the own sea-unit count
// port: theTargetStrength, theOwnStrength are doubles: the original keeps them on the x87 stack, unrounded
// port: so is theResult, which it returns from there; only the product with Generate() reads its stored float.
// theQuotient is theFraction's unrounded stack copy, the one compared with the epsilon
double EECPUnitSelector::GetDomainShare(EECPUnitSelectionGroup* inGroup, bool inSea)
{
    double theResult = 0.0f;
    if (gContinentManager.GetContinentByID(gContinentManager.GetLargestContinent(inSea == false ? 4 : 2)) != NULL) {
        float theShare = 0.0f;
        long theLand = gContinentManager.GetNumWaterTiles();
        long theSea = gContinentManager.GetNumSpaceTiles();
        long theTotal = theLand + theSea + gContinentManager.GetNumLandTiles();
        if (theTotal > 0) {
            EECPIntelligencePlayerFile* theTarget = inGroup->GetTargetFile();
            EECPIntelligencePlayerFile* theOwn = inGroup->GetPlayerFile();
            double theTargetStrength = inSea ? (float)theTarget->GetSeaStrength() : (float)theTarget->GetSpaceStrength();
            double theOwnStrength = inSea ? (float)theOwn->GetSeaStrength() : (float)theOwn->GetSpaceStrength();
            if (theTarget->GetSpaceStrength() + theTarget->GetAirStrength() + theTarget->GetLandStrength() + theTarget->GetSeaStrength() != 0)
                theShare = theTargetStrength
                    / (float)(theTarget->GetSpaceStrength() + theTarget->GetAirStrength() + theTarget->GetLandStrength() + theTarget->GetSeaStrength());
            float theRatio;
            if (theTargetStrength > 0.0f) {
                if (theOwnStrength != 0.0f)
                    theRatio = theOwnStrength / theTargetStrength;
                else
                    theRatio = 1.0f - theShare;
            } else
                theRatio = ((float)inSea + 2.0f != 0.0f) ? (float)theOwn->GetNumSeaUnits() : (float)theOwn->GetNumSpaceUnits();
            double theQuotient = (inSea ? (float)theLand : (float)theSea) / theTotal;
            float theFraction = theQuotient;
            if (theQuotient > kHeightEpsilon) {
                theResult = gPhysics->GetRandom(0.85f, 1.15f) * theFraction;
                if (theResult > 1.0f)
                    theResult = theFraction;
                if (theResult > kHeightEpsilon) {
                    if (theRatio >= 1.0f)
                        theResult = theResult / theRatio;
                    else if (theRatio > kHeightEpsilon)
                        theResult = (1.0f - theRatio) * theResult;
                    else
                        theResult = gPhysics->mRandom.Generate() * (float)theResult;
                }
            }
            if (theShare > 0.0f && theResult > 0.0f) {
                theResult = this->GetPlayer()->GetAirUnitWeight() * (theShare - theResult) + theResult;
                if (theResult >= 1.0f)
                    theResult = 1.0f;
                if (0.0f > theResult)
                    theResult = 0.0f;
            }
        }
    }
    return theResult;
}
