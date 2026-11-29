// Art of Conquest's functions of Empire Earth/AI Thread/EECPASGAirTransport.cpp (the switch between the two games:
// tools/game_switch.py): the target filters, which ask whether a unit class is targetable for an attacker
#include <windows.h>
#include <vector>
#include <set>
#include <math.h>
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
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EECPILocation.h"
#include "ee/EECPASTargetUnit.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EECPAttackSubGroupUnit.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EECPAttackGroup.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPASGAir.h"
#include "ee/EECPASGLand.h"
#include "ee/EECPASGHelicopter.h"
#include "ee/EECPASGSpaceship.h"
#include "ee/EECPASGTransport.h"
#include "ee/EECPASGAirTransport.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "ee/EEAIAStarStorage.h"
#include "ee/EEAIContinent.h"
#include "ee/EECPASGSea.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGUnloadTransport.h"
#include "ee/EECPAAirTargetFilters.h"
#include "ee/EECPASpaceshipTargetFilter.h"










#include "ee/EEAIArea.h"
#include "ee/EETown.h"

// FUNCTION: EXE 0x4453c3
// Accepts enabled, targetable units of the player or its enemies except foundations, runways, harmless Gaia units and
// walls (towers and, above easy, shore walls only with shore attacks); visibility as for air; or the alternate rule
bool EECPASeaTargetFilter::Accept(EEComplexUnit* inUnit)
{
    bool theResult = false;
    EEUnitClass* theClass = inUnit->mUnitClass;
    if (!this->mAlternate) {
        if (!inUnit->mIsDisabled &&
            (inUnit->mPlayer->mPlayerID == this->mPlayerID ||
             (this->mIncludeEnemies && inUnit->mPlayer != this->mPlayer &&
              this->mPlayer->mEnemies[inUnit->mPlayer->mPlayerID] != 0)) &&
            EEUUGetIsUnitClassTargetable(NULL, theClass)) {
            theResult = true;
            if (theClass->IsLandBuilding()) {
                theResult = !inUnit->IsFoundation();
                if (theResult) {
                    if (theClass->mIsWall) {
                        if (!theClass->mIsTower || !this->mAllowShore) {
                            theResult = false;
                            if (this->mAllowShore && this->mGroup->mPlayer2->mDifficulty != kDifficultyEasy) {
                                const EEAIContinent* theContinent = gContinentManager.GetContinentAt(inUnit);
                                if (theContinent != NULL) {
                                    U2DPoint<long> theTile(inUnit->mTileX, inUnit->mTileY);
                                    theResult = std::binary_search(theContinent->mShoreTiles.begin(),
                                        theContinent->mShoreTiles.end(), theTile);
                                }
                            }
                        }
                    } else
                        theResult = theClass->mUnitType != kUnitTypeAirportRunway;
                }
            }
            if (theResult && !(theClass->mIsGaiaPlaceable &&
                    (theClass->mAttack == 0 || inUnit->GetGoal() == NULL || inUnit->GetGoal()->mKind != kGoalAttackUnit))) {
                theResult = true;
                if ((inUnit->mIsCloakable ? inUnit->mIsCloaked : false) ||
                    this->mPlayer->mComputerPlayer->mDifficulty != kDifficultyHard)
                    theResult = EEIsSeenBy(inUnit, this->mPlayer, true);
            } else
                theResult = false;
        }
    } else
        theResult = this->AcceptAlternate(inUnit);
    return theResult;
}
