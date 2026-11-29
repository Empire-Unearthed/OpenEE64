// Art of Conquest's functions of Empire Earth/AI Thread/EECPCombatManager.cpp (tools/game_switch.py):
// the combat manager's update, which fires the computer player's ICBM
#include <windows.h>
#include <vector>
#include <deque>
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
#include "lle/U2DPoint.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "lle/USingleton.h"
#include "ee/EEStringIDs.h"
#include "ee/EmpireEarth.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EETeam.h"
#include "ee/EEVictoryCondition.h"
#include "ee/EEVCWonder.h"
#include "ee/EEAIRandom.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EECPBuildManager.h"
#include "ee/EECPResourceManager.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIRectangleArea.h"
#include "ee/EETown.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPASGLand.h"
#include "ee/EECPASGTransport.h"
#include "ee/EECPASGAirTransport.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPUnitRequirement.h"
#include "ee/EECPCombatStrategy.h"
#include "ee/EECPMilitaryAidPackage.h"
#include "ee/EECPDefenseCommander.h"
#include "ee/EECPIntelligence.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EECPPersonnel.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPUnitManager.h"
#include "ee/EECPPlayerInteractionManager.h"
#include "ee/EECPCombatManager.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
extern EE_DATA long& gDCGameSpeed;                   // 0x530d24 (EECPDefenseCommander.cpp's name; EpochReached: >= 250) (provisional name)

static const float kCMCannonChance[3] = { 0.2f, 0.4f, 0.6f };   // 0x43c080 (Update: by mPlayer->mDifficulty)

// the cannon's targets, strongest first (sort COMDAT 0x76710: _Median 0x76db5 compares +0x3c, mHitPoints; the
// predicate is an empty by-value struct) (provisional name)
struct EECPHitPointsGreater {
    bool operator()(EEUnit* inFirst, EEUnit* inSecond) const { return inFirst->mHitPoints > inSecond->mHitPoints; }
};

// FUNCTION: EXE 0x47219a
// When an attack is due, picks an enemy (biggest front overlap, nearest, weakest gatherer of a needed resource or
// most damage done) for a new attack group; after being attacked, targets the leading wonder racer's nearest wonder
// NEAR: the original calls GetRandom, begin()+i and the U2DPoint copy out of line
// port: theRoll is a double: the original keeps it on the x87 stack, unrounded
void EECPCombatManager::Update(unsigned long inTime)
{
    std::vector<EEComplexUnit*> theUnits;
    std::vector<EEPlayer*> theHumans;
    std::vector<EEPlayer*> theComputers;
    std::vector<EECPIntelligencePlayerFile*> theFiles;
    EEAIAStarBounds theOverlap;
    EEAIAStarBounds theBounds;
    EECPILocation theLocation;
    EECPIntelligencePlayerFile* theLargest = NULL;
    EECPIntelligencePlayerFile* theWeakest = NULL;
    EEPlayer* theTarget = NULL;
    EECPAGTask theTask;
    float theChance = this->mPlayer->mComputerAggression * 0.01f;
    long theLargestArea = 0;
    long theDistance = 0;
    long theWeakCount = 0;
    long theAmountUsed = 0;
    unsigned long theMostAid = 0;
    bool theUseHumans = false;
    EETileLocation theHome(this->mPlayer->mCivilizationManager->mBuildManager->mTownCenterTile.mX,
        this->mPlayer->mCivilizationManager->mBuildManager->mTownCenterTile.mY);
    if (theHome.mX == -10000 || theHome.mY == -10000 || (!this->mPlayer->IsAttackDue(inTime) && !this->mWasAttacked))
        return;
    for (unsigned long i = 1; i < gWorld.mNumPlayers; i++) {
        EEPlayer* thePlayer = gWorld.mPlayers[i];
        if (!thePlayer || thePlayer == this->mPlayer || !this->mPlayer->mEnemies[thePlayer->mPlayerID] || thePlayer->mObserverMode)
            continue;
        if (thePlayer->IsHuman())
            theHumans.push_back(thePlayer);
        else
            theComputers.push_back(thePlayer);
    }
    unsigned long theCount;
    if (theHumans.size() > 0 && theComputers.size() > 0 && gPhysics->GetRandom() < theChance) {
        theCount = theComputers.size();
    } else if (theHumans.size() > 0) {
        theUseHumans = true;
        theCount = theHumans.size();
    } else {
        theCount = theComputers.size();
    }
    for (unsigned long j = 0; j < theCount; j++) {
        EEPlayer* thePlayer = *((theUseHumans ? theHumans : theComputers).begin() + j);
        EECPIntelligencePlayerFile* theFile = this->mIntelligence->GetFile(thePlayer);
        theFile->Update(this->mPlayer, true, false);
        theFiles.push_back(theFile);
    }
    if (theFiles.size() > 0) {
        if (this->mWasAttacked) {
            this->mIntelligence->UpdateFile(this->mPlayer, this->mPlayer);
            EECPIntelligencePlayerFile* theBest = NULL;
            for (unsigned long k1 = 0; k1 < theFiles.size(); k1++) {
                EECPIntelligencePlayerFile* theFile = *(theFiles.begin() + k1);
                if (!theBest || theFile->mVictoryPercent > theBest->mVictoryPercent)
                    theBest = theFile;
            }
            EEComplexUnit* theWonder = NULL;
            if (theBest && theBest->mVictoryPercent > 0) {
                theTask.mPlayer = theBest->mPlayer;
                unsigned long theTeam = theBest->mPlayer->GetTeamIndex();
                for (unsigned long m = 1; m < gWorld.mNumPlayers; m++) {
                    EEPlayer* thePlayer = gWorld.mPlayers[m];
                    if (thePlayer->mObserverMode || thePlayer->GetTeamIndex() != theTeam)
                        continue;
                    for (EEUnit* theUnit = thePlayer->mFirstUnit; theUnit; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
                        EEComplexUnit* theComplex = theUnit->mComplexUnit;
                        if (!theComplex || !this->mPlayer->mTechnologies->Get(theUnit->GetUnitClass()->mTechnology)
                            || this->mPlayer->mTechnologies->Get(theUnit->GetUnitClass()->mTechnology)->mData->mKind != 4)
                            continue;
                        // port: the candidate's distance is a float: the original (0x47256c) computes it first and
                        // spills it across the wonder's call
                        if (!theWonder || theWonder->DistanceSquaredToTileXY(theHome.mX, theHome.mY)
                            > (float)theComplex->DistanceSquaredToTileXY(theHome.mX, theHome.mY))
                            theWonder = theComplex;
                    }
                }
                theTask.SetUnit(theWonder);
                theLocation.mTile.mX = theWonder->mTileX;
                theLocation.mTile.mY = theWonder->mTileY;
                theTask.mLocation = theLocation;
                theTask.mType = kAGTaskUnit;
                theTask.mMode = kAGModeWonder;
                theTask.mIsActive = true;
                this->mAttackCommander->CreateGroup(theTask, 0);
            }
            this->mWasAttacked = false;
            if (theWonder) {
                std::vector<EEUnit*> theCannons;
                EEGetPlayerUnitsOfType(kUnitTypeCpICBM, this->mPlayer->mPlayerID, theCannons);
                if (theCannons.size() > 0) {
                    EEComplexUnit* theCannon = (*(theCannons.begin() + 0))->mComplexUnit;
                    if (theCannon->mContainer) {
                        theCannon->mContainer->SetGoal(new EEUGAttackUnit(theCannon->mContainer, theWonder, true, false),
                            0, 0);
                        theCannon->mContainer->StartAction(kActionInitialAttackState);
                        theCannon->mContainer->GetUnitClass()->ActionChanged(theCannon->mContainer);
                    }
                }
            }
        } else {
            this->mIntelligence->UpdateFile(this->mPlayer, this->mPlayer);
            EECPIntelligencePlayerFile* theOwn = this->mIntelligence->GetFile(this->mPlayer);
            for (unsigned long k2 = 0; k2 < theFiles.size(); k2++) {
                EECPIntelligencePlayerFile* theFile = *(theFiles.begin() + k2);
                theBounds = theFile->mBounds;
                if (!theOwn->mBounds.Intersect(theBounds, theOverlap))
                    continue;
                theUnits.clear();
                std::less<EEComplexUnit*> theLess;
                gWorld.mMap->mUnitRegions->CollectValues(theOverlap, theUnits, theLess);
                unsigned long theOurs = 0;
                unsigned long theTheirs = 0;
                for (unsigned long n = 0; n < theUnits.size(); n++) {
                    EEPlayer* theOwner = (*(theUnits.begin() + n))->mPlayer;
                    if (theOwner == theFile->mPlayer)
                        theTheirs++;
                    else if (theOwner == this->mPlayer)
                        theOurs++;
                }
                if (theTheirs <= 0 || theOurs <= 0)
                    continue;
                long theArea = (theBounds.mRight - theBounds.mLeft) * (theBounds.mBottom - theBounds.mTop);
                if (!theLargest || theArea > theLargestArea) {
                    theLargest = theFile;
                    theLargestArea = theArea;
                }
            }
            if (!theLargest) {
                for (unsigned long k3 = 0; k3 < theFiles.size(); k3++) {
                    EECPIntelligencePlayerFile* theFile = theFiles[k3];
                    EETileLocation theOwnCenter;
                    theOwn->mBounds.GetCenter(theOwnCenter);
                    EETileLocation theCenter;
                    theFile->mBounds.GetCenter(theCenter);
                    long theSquared = theOwnCenter.DistanceToSquared(theCenter);
                    if (!theLargest || theSquared < theDistance) {
                        theLargest = theFile;
                        theDistance = theSquared;
                    }
                }
            }
            for (long r = 2; r < 7; r++) {
                long theAmount = this->mPlayer->mCivilizationManager->mResourceManager->mNeeds[r];
                if (theAmount <= 0 || theOwn->mResources[r] != 0)
                    continue;
                for (unsigned long k4 = 0; k4 < theFiles.size(); k4++) {
                    EECPIntelligencePlayerFile* theFile = theFiles[k4];
                    long theGatherers = theFile->mResources[r];
                    if (theGatherers <= 0
                        || (theWeakest && (theGatherers >= theWeakCount || theAmount <= theAmountUsed)))
                        continue;
                    theAmountUsed = theAmount;
                    theWeakCount = theGatherers;
                    theWeakest = theFile;
                }
            }
            EECPIntelligencePlayerFile* theAided = NULL;
            for (unsigned long k5 = 0; k5 < theFiles.size(); k5++) {
                EECPIntelligencePlayerFile* theFile = theFiles[k5];
                unsigned long theAid = this->mPlayer->mDamageFrom[theFile->mPlayer->mPlayerID];
                if (theAid > 0 && (!theAided || theAid > theMostAid)) {
                    theAided = theFile;
                    theMostAid = theAid;
                }
            }
            long theFirst = this->mPlayer->mAttackEnemyChance;
            long theSecond = this->mPlayer->mAttackToClaimResourceChance + theFirst;
            double theRoll = gPhysics->mRandom.Generate();
            EECPIntelligencePlayerFile* theChoice = NULL;
            if (theWeakest) {
                if (!theLargest)
                    theChoice = theWeakest;
                else if (!theAided)
                    theChoice = theRoll > theFirst ? theWeakest : theLargest;
                else if (theRoll > theFirst)
                    theChoice = theRoll > theSecond ? theAided : theWeakest;
                else
                    theChoice = theLargest;
            } else if (theLargest) {
                theChoice = theAided && theRoll > theSecond ? theAided : theLargest;
            } else {
                theChoice = theAided;
            }
            if (theChoice)
                theTarget = theChoice->mPlayer;
            theTask.mPlayer = theTarget;
            this->mAttackCommander->CreateGroup(theTask, 0);
            if (gPhysics->mRandom.Generate() <= kCMCannonChance[this->mPlayer->mDifficulty]) {
                std::vector<EEUnit*> theCannons;
                EEGetPlayerUnitsOfType(kUnitTypeCpICBM, this->mPlayer->mPlayerID, theCannons);
                if (theCannons.size() > 0 && theCannons[0]->mComplexUnit->mContainer) {
                    EEComplexUnit* theCannon = theCannons[0]->mComplexUnit->mContainer;
                    std::vector<EEUnit*> theTargets;
                    for (EEUnit* theUnit = theTarget->mFirstUnit; theUnit; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
                        if (theUnit->mStats->mMaxHitPoints >= 1500 && theUnit->mTile
                            && static_cast<EETile*>(theUnit->mTile)->IsSeenBy(this->mPlayer))
                            theTargets.push_back(theUnit);
                    }
                    if (theTargets.size() > 0) {
                        USort(theTargets.begin(), theTargets.end(), EECPHitPointsGreater());
                        EEUnit* theVictim = theTargets[0];
                        theCannon->SetGoal(new EEUGAttackUnit(theCannon, theVictim, true, false), 0, 0);
                        theCannon->StartAction(kActionInitialAttackState);
                        theCannon->GetUnitClass()->ActionChanged(theCannon);
                    }
                }
            }
        }
    }
    this->mPlayer->SetNextAttackTime(inTime);
}

// TEMPLATE: EXE 0x476710

// Template COMDATs named by their mangled names
// TEMPLATE: EXE 0x4769ec
// ?_Insertion_sort@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@0UEECPHitPointsGreater@@@Z
// TEMPLATE: EXE 0x476a15
// ?_Sort@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@0HUEECPHitPointsGreater@@@Z
// TEMPLATE: EXE 0x476ae8
// ?_Unguarded_insertion_sort@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@0UEECPHitPointsGreater@@PAPAVEEUnit@@@Z
// TEMPLATE: EXE 0x476ca9
// ?_Insertion_sort_1@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@0UEECPHitPointsGreater@@PAPAVEEUnit@@@Z
// TEMPLATE: EXE 0x476d3a
// ?make_heap@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@0UEECPHitPointsGreater@@@Z
// TEMPLATE: EXE 0x476d74
// ?sort_heap@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@0UEECPHitPointsGreater@@@Z
// TEMPLATE: EXE 0x476db5
// ?_Unguarded_partition@std@@YA?AV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@V21@0UEECPHitPointsGreater@@PAPAVEEUnit@@@Z
// TEMPLATE: EXE 0x476eb3
// ?_Unguarded_insert@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@PAVEEUnit@@UEECPHitPointsGreater@@@Z
// TEMPLATE: EXE 0x476edc
// ?_Make_heap@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@0UEECPHitPointsGreater@@PAHPAPAVEEUnit@@@Z
// TEMPLATE: EXE 0x476f20
// ?pop_heap@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@0UEECPHitPointsGreater@@@Z
// TEMPLATE: EXE 0x476f49
// ?_Adjust_heap@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@HHPAVEEUnit@@UEECPHitPointsGreater@@@Z
// TEMPLATE: EXE 0x476fae
// ?_Pop_heap_0@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@0UEECPHitPointsGreater@@PAPAVEEUnit@@@Z
// TEMPLATE: EXE 0x477001
// ?_Push_heap@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@HHPAVEEUnit@@UEECPHitPointsGreater@@@Z
// TEMPLATE: EXE 0x477040
// ?_Pop_heap@std@@YAXV?$_Ptrit@PAVEEUnit@@HPAPAV1@AAPAV1@PAPAV1@AAPAV1@@1@00PAVEEUnit@@UEECPHitPointsGreater@@PAH@Z
