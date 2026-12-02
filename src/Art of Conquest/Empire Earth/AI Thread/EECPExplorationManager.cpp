// Art of Conquest's functions of Empire Earth/AI Thread/EECPExplorationManager.cpp (the switch between the two games:
// tools/game_switch.py): the explorers of space.
#include <windows.h>
#include <vector>
#include <deque>
#include <map>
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
#include "lle/FSFile.h"
#include "lle/U2DPoint.h"
#include "lle/U2DSparseArray.h"

#include "ee/EmpireEarth.h"
#include "ee/EEUnitBehavior.h"
#include "ee/EEPhysics.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMap.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEUnitGoal.h"
#include "ee/EEUGExplore.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAGTask.h"
#include "ee/EECPUnitRequirement.h"
#include "ee/EECPCombatStrategy.h"
#include "ee/EECPUnitSelector.h"
#include "ee/EECPPersonnel.h"
#include "ee/EECPCombatManager.h"
#include "ee/EEVectorIO.h"
#include "ee/EECPExplorationManager.h"
#include "ee/EEAIKindIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA long& gDCGameSpeed;                   // 0x530d24 (> 0: sea explorers; EECPDefenseCommander.cpp's name) (provisional name)
extern EE_DATA long& gNumSpaceTiles;                 // 0x530d2c (> 0: space explorers) (provisional name)

// NEAR: inline budget again (the requests' size()/begin()/operator+ out of line in the original); slots.
// FUNCTION: EXE 0x47f590
// Every 30 s: counts explorers and requests per domain and requests more where short (space uses the sea quota);
// takes filled requests' units, retiring an outdated explorer each, and sends idle explorers out to explore
void EECPExplorationManager::Update(unsigned long inTime)
{
    bool theResearched = false;
    bool theObsolete = false;
    bool theScenarioObsolete = false;
    unsigned long theLandCount = 0;
    unsigned long theSeaCount = 0;
    unsigned long theAirCount = 0;
    unsigned long theSpaceCount = 0;
    unsigned long theLandWanted;
    unsigned long theSeaWanted;
    unsigned long theSpaceWanted;
    unsigned long theAirWanted;
    long i;
    long j;
    EECPPersonnelRequest* theRequest;

    if (!this->GetPlayer()->GetCanExplore() || this->GetNextTime() > inTime || !this->GetEnabled() || this->GetPlayer()->GetSeesAll())
        return;

    // the land explorers
    theLandWanted = this->GetPlayer()->GetNumLandExplorers();
    if (theLandWanted > 0) {
        for (i = this->mUnitIDs.size() - 1; i >= 0; i--) {
            EEUnit* theUnit = static_cast<EEUnit*>(gWorld.GetUnit(this->mUnitIDs[i]));
            if (theUnit != NULL) {
                EEUnitClass* theClass = theUnit->GetUnitClass();
                if ((theClass->GetDomains() & kMovementAirOrSea) == 0
                    && theClass->GetEpoch() >= this->GetPlayer()->GetTechTree()->GetCurrentEpoch() - 1)
                    theLandCount++;
            } else
                this->mUnitIDs.erase(this->mUnitIDs.begin() + i);
        }
        for (j = this->mRequests.size() - 1; j >= 0; j--) {
            theRequest = this->mRequests[j];
            if (theRequest != NULL) {
                if (theRequest->mUnits.size() != 0) {
                    if ((gUnitClassTable[theRequest->mUnits[0].mClass]->mDomains & kMovementSea) == 0
                        && (gUnitClassTable[theRequest->mUnits[0].mClass]->mDomains & kMovementAir) == 0)
                        theLandCount++;
                    continue;
                }
                theRequest->Dereference();
            }
            this->mRequests.erase(this->mRequests.begin() + j);
        }
        if (theLandCount < theLandWanted)
            this->RequestExplorer(kExplorerLand);
    }

    // the sea explorers
    theSeaWanted = this->GetPlayer()->GetNumSeaExplorers();
    this->GetPlayer()->GetTechTree()->GetTechIDState(kTechDock, theResearched, theObsolete, theScenarioObsolete);
    if (theSeaWanted > 0 && theResearched && !theObsolete && gDCGameSpeed > 0) {
        for (i = this->mUnitIDs.size() - 1; i >= 0; i--) {
            EEUnit* theUnit = static_cast<EEUnit*>(gWorld.GetUnit(this->mUnitIDs[i]));
            if (theUnit != NULL) {
                EEUnitClass* theClass = theUnit->GetUnitClass();
                if ((theClass->GetDomains() & kMovementSea) != 0
                    && theClass->GetEpoch() >= this->GetPlayer()->GetTechTree()->GetCurrentEpoch() - 1)
                    theSeaCount++;
            } else
                this->mUnitIDs.erase(this->mUnitIDs.begin() + i);
        }
        for (j = this->mRequests.size() - 1; j >= 0; j--) {
            theRequest = this->mRequests[j];
            if (theRequest != NULL) {
                if (!theRequest->IsEmpty()) {
                    if ((gUnitClassTable[theRequest->mUnits[0].mClass]->mDomains & kMovementSea) != 0)
                        theSeaCount++;
                    continue;
                }
                theRequest->Dereference();
            }
            this->mRequests.erase(this->mRequests.begin() + j);
        }
        if (theSeaCount < theSeaWanted)
            this->RequestExplorer(kExplorerSea);
    }

    // the space explorers
    theSpaceWanted = this->GetPlayer()->GetNumSeaExplorers();
    this->GetPlayer()->GetTechTree()->GetTechIDState(kTechSpaceDock, theResearched, theObsolete, theScenarioObsolete);
    if (theSpaceWanted > 0 && theResearched && !theObsolete && gNumSpaceTiles > 0) {
        for (i = this->mUnitIDs.size() - 1; i >= 0; i--) {
            EEUnit* theUnit = static_cast<EEUnit*>(gWorld.GetUnit(this->mUnitIDs[i]));
            if (theUnit != NULL) {
                EEUnitClass* theClass = theUnit->GetUnitClass();
                if ((theClass->GetDomains() & kMovementSpace) != 0
                    && theClass->GetEpoch() >= this->GetPlayer()->GetTechTree()->GetCurrentEpoch() - 1)
                    theSpaceCount++;
            } else
                this->mUnitIDs.erase(this->mUnitIDs.begin() + i);
        }
        for (j = this->mRequests.size() - 1; j >= 0; j--) {
            theRequest = this->mRequests[j];
            if (theRequest != NULL) {
                if (!theRequest->IsEmpty()) {
                    if ((gUnitClassTable[theRequest->mUnits[0].mClass]->mDomains & kMovementSpace) != 0)
                        theSpaceCount++;
                    continue;
                }
                theRequest->Dereference();
            }
            this->mRequests.erase(this->mRequests.begin() + j);
        }
        if (theSpaceCount < theSpaceWanted)
            this->RequestExplorer(kExplorerSpace);
    }

    // the air explorers
    theAirWanted = this->GetPlayer()->GetAttackStarted() ? this->GetPlayer()->GetNumAirExplorers() : 0;
    this->GetPlayer()->GetTechTree()->GetTechIDState(kTechAirport, theResearched, theObsolete, theScenarioObsolete);
    if (theAirWanted > 0 && theResearched && !theObsolete) {
        for (i = this->mUnitIDs.size() - 1; i >= 0; i--) {
            EEUnit* theUnit = static_cast<EEUnit*>(gWorld.GetUnit(this->mUnitIDs[i]));
            if (theUnit == NULL)
                continue;
            EEUnitClass* theClass = theUnit->GetUnitClass();
            if ((theClass->GetDomains() & kMovementAir) != 0
                && theClass->GetEpoch() >= this->GetPlayer()->GetTechTree()->GetCurrentEpoch() - 1)
                theAirCount++;
        }
        for (j = this->mRequests.size() - 1; j >= 0; j--) {
            theRequest = this->mRequests[j];
            if (theRequest != NULL) {
                if (!theRequest->IsEmpty()) {
                    if ((gUnitClassTable[theRequest->mUnits[0].mClass]->mDomains & kMovementAir) != 0)
                        theAirCount++;
                    continue;
                }
                theRequest->Dereference();
            }
            this->mRequests.erase(this->mRequests.begin() + j);
        }
        if (theAirCount < theAirWanted)
            this->RequestExplorer(kExplorerAir);
    }

    // the filled requests: the new unit becomes an explorer, an outdated one goes back to the personnel
    for (j = this->mRequests.size() - 1; j >= 0; j--) {
        theRequest = this->mRequests[j];
        if (theRequest != NULL) {
            if (!theRequest->IsEmpty()) {
                if (theRequest->mFill == 1.0f) {
                    EEComplexUnit* theNew = theRequest->mUnits.back().mUnit;
                    if (theNew != NULL) {
                        for (unsigned long k = 0; k < this->mUnitIDs.size(); k++) {
                            EEComplexUnit* theOld = static_cast<EEComplexUnit*>(gWorld.GetUnit(this->mUnitIDs[k]));
                            if (theOld == NULL
                                || !(theOld->GetUnitClass()->GetEpoch() < this->GetPlayer()->GetTechTree()->GetCurrentEpoch() - 1))
                                continue;
                            theOld->ClearGoals(0);
                            if (theOld->GetUnitClass()->GetCategory() == kUnitCategoryAirplane || theOld->GetUnitClass()->GetCategory() == kUnitCategoryPlanetSpaceship)
                                theOld->StartAction(kActionCircle);
                            else
                                theOld->StartAction(kActionIdle);
                            theOld->GetUnitClass()->ActionChanged(theOld);
                            theOld->SetBehavior(theOld->GetUnitClass()->GetBehavior());
                            this->GetPlayer()->GetCombatManager()->GetPersonnel()->ReturnUnit(theOld);
                            this->mUnitIDs.erase(this->mUnitIDs.begin() + k);
                            break;
                        }
                    }
                    this->mUnitIDs.push_back(theNew->GetUnitID());
                    // Held across PopSlot, which may release a dead unit's last reference before SetAIState.
                    theNew->Reference();
                    theRequest->PopSlot();
                    theNew->SetAIState(0x46cd1);
                    theNew->Dereference();
                    this->mPlayer->mCombatManager->mPersonnel->ReleaseRequest(theRequest->mID);
                    theRequest->Dereference();
                    this->mRequests.erase(this->mRequests.begin() + j);
                }
                continue;
            }
            theRequest->Dereference();
        }
        this->mRequests.erase(this->mRequests.begin() + j);
    }

    // send the idle explorers out
    for (j = this->mUnitIDs.size() - 1; j >= 0; j--) {
        if (this->mUnitIDs[j] != 0 && gWorld.GetUnit(this->mUnitIDs[j]) != NULL) {
            EEComplexUnit* theUnit = static_cast<EEComplexUnit*>(gWorld.GetUnit(this->mUnitIDs[j]));
            if (theUnit->GetHitPoints() > 0 && theUnit->GetGoal() == NULL
                && (theUnit->GetContainer() == NULL || theUnit->GetUnitClass()->GetAirTrafficType() != 0)) {
                if (this->GetPlayer()->GetDifficulty() == kDifficultyEasy)
                    theUnit->SetBehavior(EEUnitBehavior::sTable[0]);
                else if (this->GetPlayer()->GetDifficulty() == kDifficultyHard)
                    theUnit->SetBehavior(EEUnitBehavior::sTable[3]);
                theUnit->ClearGoals(0);
                theUnit->SetGoal(new EEUGExplore(false), 0, 0);
                theUnit->StartAction(kActionFindUnexploredArea);
                theUnit->GetUnitClass()->ActionChanged(theUnit);
            }
        } else
            this->mUnitIDs.erase(this->mUnitIDs.begin() + j);
    }
    this->mNextTime = inTime + 30000;
}
