// Art of Conquest's functions of Empire Earth/AI Thread/EECPASGLand.cpp (tools/game_switch.py): the land sub group's
// functions that know space: sectors, transports, unload points and route costs
#include <windows.h>
#include <vector>
#include <set>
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
#include "lle/FSRestorable.h"
#include "lle/USingleton.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EECalamity.h"
#include "ee/EECalamityClass.h"
#include "ee/EECalamityManager.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EECPILocation.h"
#include "ee/EECPASTargetUnit.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackSubGroupUnit.h"
#include "ee/EEAIContinentManager.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "ee/AStarGraphableObjectBase.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIPathSubSector.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EEAutoPathRequest.h"
#include "ee/EECPASGTransport.h"
#include "ee/EECPASGLand.h"
#include "ee/EECPASGAirTransport.h"
#include "ee/EEUCTransport.h"
#include "ee/EEUGLoadTransport.h"
#include "ee/EEUGLocation.h"
#include "ee/EECPCombatManager.h"
#include "ee/EEPathManager.h"
#include "ee/EEAIPathGoalModifierBase.h"
#include "ee/EEAIBoundedPathGoalModifierBase.h"
#include "ee/EEAIPathGoalModifiers.h"
#include "ee/EECPAAirTargetFilters.h"
#include "ee/EECPAreaTargetCollector.h"






#include "ee/EEAIRandom.h"
#include "ee/EECPIntelligence.h"
#include "ee/EEMapDimensions.h"

// The land paths' tile order: the FARTHER tile first, so tiles.back() is the nearest (this unit's sort COMDATs
// 0x44d1a5..0x44dbe3 compare `cmp eax, esi; jg` (_Insertion_sort_1 0x44d6a8), `jle` (_Unguarded_insert 0x44d939,
// _Adjust_heap 0x44da86); the volcano's EETileDistanceLess twin 0x4b55fd has `jl`). A type of its own: its sort
// COMDATs are a second copy beside the volcano's (provisional name).
struct EECPASGLandTileFarther {
    EECPASGLandTileFarther(const EETileCoordinate& inCenter) : mCenter(inCenter) {}
    EECPASGLandTileFarther(const EECPASGLandTileFarther& inOther) : mCenter(inOther.mCenter) {}
    ~EECPASGLandTileFarther() {}
    long DistanceSquared(const EETileCoordinate& inTile) const;   // ICF-folded into 0x408a3f
    bool operator()(const EETileCoordinate& inFirst, const EETileCoordinate& inSecond) const
        { return this->DistanceSquared(inFirst) > this->DistanceSquared(inSecond); }

    EETileCoordinate mCenter;
};

static const float kASGLWeightMin = 0.02f;   // 0x43ad6c (unit-local consts, not the pooled literals)
static const float kASGLWeightMax = 0.15f;   // 0x43ad70
static const float kASGLMixedChance = 0.8f;  // 0x43ad74

// FUNCTION: EXE 0x446776
// Fills the route cost weights: across continents water and space are cheap (cliffs free from the Atomic age
// with air-borne units); on one continent they are cheapened at random by epoch, boarding abilities and aggression
// NEAR: the cost rules and the order of the random calls follow the original; the weight slot meanings
// are inferred
void EECPASGLand::GetPathCosts(void* inFrom, void* inTo, EECPASGWeights& outWeights)
{
    EETileLocation* theFrom = static_cast<EETileLocation*>(inFrom);
    EETileLocation* theTo = static_cast<EETileLocation*>(inTo);
    unsigned short theFromContinent = gContinentManager.GetContinentID(theFrom->GetX(), theFrom->GetY());
    unsigned short theToContinent = gContinentManager.GetContinentID(theTo->GetX(), theTo->GetY());
    float theReadiness = 0.0f;
    bool theHasWall = false;
    bool theHasLand = false;
    bool theHasSpace = false;
    bool theMixedSectors = false;
    long theSpecial = 0;
    long theLand = 0;
    long theAir = 0;
    long theSpace = 0;
    outWeights.Fill(1.0f);
    outWeights.mValues[6] = 0.0f;
    outWeights.mValues[3] = this->GetWallWeight();
    outWeights.mValues[2] = this->GetGateWeight();
    if (outWeights.mValues[3] == 1.0f) {
        EEAIPathSubSector* theSector = gContinentManager.GetPathSubSectorAt(theFrom->GetX(), theFrom->GetY());
        if (theSector != NULL) {
            for (long i = theSector->mNeighbors.size() - 1; i >= 0; --i) {
                EEAIPathSubSector* theNeighbor = theSector->mNeighbors[i];
                if (theNeighbor == NULL)
                    continue;
                if (!theHasWall && theNeighbor->GetKind() == kAITileWall)
                    theHasWall = true;
                else if (!theHasLand) {
                    if (theNeighbor->GetKind() == kAITileWater || (theNeighbor->GetKind() > kAITileMapEdge && theNeighbor->GetKind() <= kAITileNearShore))
                        theHasLand = true;
                } else if (!theHasSpace && theNeighbor->GetKind() == kAITileSpace)
                    theHasSpace = true;
            }
            if (theHasWall && (theHasLand || theHasSpace)) {
                outWeights.mValues[3] = gPhysics->GetRandom(kASGLWeightMin, kASGLWeightMax);
                outWeights.mValues[2] = gPhysics->GetRandom(kASGLWeightMin, kASGLWeightMax);
                theMixedSectors = true;
            }
        }
    }
    for (long j = this->mUnits.size() - 1; j >= 0; --j) {
        EEUnitClass* theClass = this->GetUnitAt(j)->GetUnit()->GetUnitClass();
        if (theClass->GetCanEnterAirTransports() && !this->GetNoTransport())
            ++theLand;
        if (theClass->GetCanEnterSeaTransports())
            ++theAir;
        if (theClass->GetCanEnterSpaceTransports())
            ++theSpace;
        if ((this->GetUnitAt(j)->GetUnit()->GetStats()->GetTerrainMask() >> 14) & 1)
            ++theSpecial;
        theReadiness += this->GetUnitAt(j)->GetAggression() * 1.23f;
    }
    if (theToContinent != theFromContinent) {
        outWeights.mValues[1] = 0.02f;
        outWeights.mValues[10] = 0.03f;
        if (this->GetPlayer()->GetTechnologies()->GetCurrentEpoch() >= EEEpochFrom(kTechEpochAtomicModern) && theLand != 0)
            outWeights.mValues[5] = 0.0f;
    } else {
        if (this->GetPlayer()->GetTechnologies()->GetCurrentEpoch() > kTechEpochPrehistoric && theAir != 0 && (this->GetMission() == 2 || this->GetMission() == 0) &&
            gPhysics->mRandom.Generate() > 0.15f && (!theMixedSectors || gPhysics->mRandom.Generate() > kASGLMixedChance) &&
            theReadiness != 0.0f) {
            theReadiness /= (float)this->mUnits.size();
            outWeights.mValues[1] = max(0.0f, 1.0f - theReadiness);
        }
        if (this->GetPlayer()->GetTechnologies()->GetCurrentEpoch() >= EEEpochFrom(kTechEpochSpace) && theSpace != 0 && (this->GetMission() == 2 || this->GetMission() == 0) &&
            theReadiness != 0.0f) {
            // port: here the original stores the quotient (fst) and subtracts its unrounded stack copy
            double theQuotient = theReadiness / (float)this->mUnits.size();
            theReadiness = theQuotient;
            outWeights.mValues[10] = max(0.0f, 1.0f - theQuotient);
        }
        if (this->GetPlayer()->GetTechnologies()->GetCurrentEpoch() >= EEEpochFrom(kTechEpochAtomicModern) && theLand != 0 &&
            gPhysics->mRandom.Generate() > 0.15f && theReadiness != 0.0f)
            outWeights.mValues[5] = max(0.0f, 1.0f - theReadiness / (float)this->mUnits.size());
    }
    if (outWeights.mValues[1] != 1.0f) {
        if (this->mFlags.mFlags[kAITileWater])
            outWeights.mValues[1] = 0.0f;
        else if (outWeights.mValues[1] == 0.0f)
            outWeights.mValues[1] = 0.02f;
    }
    if (outWeights.mValues[10] != 1.0f) {
        if (this->mFlags.mFlags[kAITileSpace])
            outWeights.mValues[10] = 0.0f;
        else if (outWeights.mValues[10] == 0.0f)
            outWeights.mValues[10] = 0.02f;
    }
    if (theSpecial == (long)this->mUnits.size())
        outWeights.mValues[0] = 0.0f;
}

// FUNCTION: EXE 0x44b53d
// Drops land steps from the path (after a friendly gate, or up to 7 in a row for wonder or location attacks);
// at the first impassable continent, requests a transport, sets embark/landing tiles and cuts the path there
void EECPASGLand::PrunePath()
{
    typedef std::pair<EEAIPathSubSector*, EEAIPathSubSector*> SectorLink;
    std::vector<SectorLink> theLinks;
    EETileLocation theTile;
    EEAIPathSubSector* theSector = NULL;
    unsigned short theContinentID = this->GetMainContinent();
    bool thePassedGate = false;
    this->mEmbarkTile = EETileLocation();
    this->mLandingTile = EETileLocation();
    this->mNoTransport = false;
    EEAIContinent* theLastContinent = NULL;
    long theRemoved = 0;
    if (this->mPath.size() != 0)
        theLastContinent = gContinentManager.GetContinentAt(this->mPath.back().mTile.GetX(), this->mPath.back().mTile.GetY());
    for (long i = 0; i < this->mPath.size(); i++) {
        EEAIPathSubSector* thePrevious = theSector;
        theSector = gContinentManager.GetPathSubSectorAt(this->mPath[i].mTile.GetX(), this->mPath[i].mTile.GetY());
        if (theSector == NULL)
            continue;
        EEAIContinent* theContinent = gContinentManager.GetContinentAt(this->mPath[i].mTile.GetX(), this->mPath[i].mTile.GetY());
        long theType = theContinent->GetCategory();
        if (theContinentID == theContinent->mID || theType == kContinentCategoryLand || theType == kContinentCategoryMapEdge) {
            long theKind = theSector->mKind;
            if ((theKind == kAITileLand || (theKind > kAITileMapEdge && theKind <= kAITileShore) || theKind == kAITileGate) &&
                i != 0 && i < this->mPath.size() - 2) {
                bool theCanRemove = false;
                if (theKind == kAITileGate) {
                    EEComplexUnit* theUnit = theSector->GetBlockingUnit();
                    if (theUnit != NULL && (theUnit->mPlayer == this->mPlayer ||
                        this->mPlayer->mEnemies[theUnit->mPlayer->mPlayerID] == 0)) {
                        theCanRemove = true;
                        thePassedGate = true;
                    }
                } else if (this->mTask.mMode == kAGModeWonder || this->mTask.mType == kAGTaskAttackLocation)
                    theCanRemove = theRemoved < 7;
                else if (thePassedGate) {
                    thePassedGate = false;
                    theCanRemove = true;
                }
                if (theCanRemove) {
                    if (thePrevious != NULL) {
                        theLinks.clear();
                        theSector->GetLinks(thePrevious->mID, theLinks);
                        for (long j = theLinks.size() - 1; j >= 0 && theCanRemove == true; j--) {
                            if (this->IsGatePassable(theLinks[j].first) || this->IsGatePassable(theLinks[j].second))
                                theCanRemove = false;
                        }
                    } else {
                        typedef std::multimap<unsigned short, SectorLink> LinkMap;
                        for (LinkMap::iterator it = theSector->mLinks.begin();
                             it != theSector->mLinks.end() && theCanRemove == true; it++) {
                            if (this->IsGatePassable(it->second.first) || this->IsGatePassable(it->second.second))
                                theCanRemove = false;
                        }
                    }
                    if (theCanRemove) {
                        this->mPath.erase(this->mPath.begin() + i, this->mPath.begin() + i + 1);
                        i--;
                        theRemoved++;
                        continue;
                    }
                }
                theRemoved = 0;
            }
        } else if ((theType != kContinentCategoryWater || !this->mFlags.mFlags[kAITileWater]) &&
                   (theType != kContinentCategorySpace || !this->mFlags.mFlags[kAITileSpace]) &&
                   (theType != kContinentCategoryCliff || !this->mFlags.mFlags[kAITileCliff])) {
            theTile = this->mPath[i].mTile;
            this->RequestTransport(theTile);
            if (this->mTransport == NULL)
                this->mTask.mIsActive = false;
            else {
                this->mEmbarkTile = theTile;
                this->mLandingTile = this->mPath.back().mTile;
                if (dynamic_cast<EECPASGAirTransport*>(this->mTransport) == NULL) {
                    for (long j = i; j < this->mPath.size(); j++) {
                        EEAIContinent* theNext = gContinentManager.GetContinentAt(this->mPath[j].mTile.GetX(),
                                                                               this->mPath[j].mTile.GetY());
                        if (theNext != theContinent && theNext->GetCategory() == kContinentCategoryLand &&
                            theNext->mID == theLastContinent->mID) {
                            this->mLandingTile = this->mPath[j].mTile;
                            break;
                        }
                    }
                } else {
                    for (long j = i; j < this->mPath.size(); j++) {
                        if (gContinentManager.GetContinentAt(this->mPath[j].mTile.GetX(), this->mPath[j].mTile.GetY()) == theLastContinent) {
                            this->mLandingTile = this->mPath[j].mTile;
                            break;
                        }
                    }
                }
            }
            this->mPath.erase(this->mPath.begin() + i, this->mPath.end());
            break;
        }
    }
    if (this->mTransport != NULL)
        this->ChooseUnloadPoint();
}
