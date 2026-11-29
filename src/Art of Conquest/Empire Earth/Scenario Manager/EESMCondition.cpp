// Art of Conquest's functions of Empire Earth/Scenario Manager/EESMCondition.cpp (tools/game_switch.py): Art of
// Conquest's scenario conditions: the mining limit as a player value
#include <windows.h>
#include "lle/LowLevelEngine.h"
#include "lle/UWideString.h"
#include "ee/EESMCondition.h"
#include <vector>
#include <mbstring.h>
#include "lle/UResourceFile.h"
#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEScenarioManager.h"
#include "ee/EESMObject.h"
#include "ee/EESMTrigger.h"
#include "ee/EEPhysics.h"
#include "ee/EEComputerPlayer.h"

// FUNCTION: EXE 0x5baf78
// Returns a player's value for a condition: a resource (any: a random one), population, units, difficulty, scenario
// variable, tribute sent/received, statistic or mining limit; 0 without a player
unsigned long EESMCondition::GetPlayerValue(long inPlayer, unsigned long inType)
{
    EEPlayer* thePlayer = gWorld.mPlayers[inPlayer];
    unsigned long theValue = 0;
    if (thePlayer == NULL)
        return theValue;
    switch (inType) {
    case kSMPlayerValueAnyResource:
        theValue = this->GetPlayerValue(inPlayer, gPhysics->GetRandom(2L, 6L));
        break;
    case kSMPlayerValueAllResources:
        theValue = thePlayer->mResourceCaps[kResourceIron] + thePlayer->mResourceCaps[kResourceGold] + thePlayer->mResourceCaps[kResourceStone]
                   + thePlayer->mResourceCaps[kResourceWood] + thePlayer->mResourceCaps[kResourceFood];
        break;
    case kSMPlayerValueStone:
        theValue = thePlayer->mResourceCaps[kResourceStone];
        break;
    case kSMPlayerValueGold:
        theValue = thePlayer->mResourceCaps[kResourceGold];
        break;
    case kSMPlayerValueWood:
        theValue = thePlayer->mResourceCaps[kResourceWood];
        break;
    case kSMPlayerValueFood:
        theValue = thePlayer->mResourceCaps[kResourceFood];
        break;
    case kSMPlayerValueIron:
        theValue = thePlayer->mResourceCaps[kResourceIron];
        break;
    case kSMPlayerValueCurrentPop:
        theValue = thePlayer->GetTotalPopulation(false, false);
        break;
    case kSMPlayerValuePopCap:
        theValue = thePlayer->GetPopulationLimit(0);
        break;
    case kSMPlayerValueUnitCount:
        theValue = thePlayer->mUnitCount;
        break;
    case kSMPlayerValueDifficultyLevel:
        if (thePlayer->mComputerPlayer != NULL)
            theValue = thePlayer->mComputerPlayer->mDifficulty;
        break;
    case kSMPlayerValueVariable0:
    case kSMPlayerValueVariable1:
    case kSMPlayerValueVariable2:
    case kSMPlayerValueVariable3:
    case kSMPlayerValueVariable4:
    case kSMPlayerValueVariable5:
    case kSMPlayerValueVariable6:
    case kSMPlayerValueVariable7:
    case kSMPlayerValueVariable8:
    case kSMPlayerValueVariable9:
        theValue = thePlayer->mScenarioVariables[inType - 11];
        break;
    case kSMPlayerValueStoneSent:
        theValue = thePlayer->mTributes[2];
        break;
    case kSMPlayerValueStoneReceived:
        theValue = thePlayer->mTributes[7];
        break;
    case kSMPlayerValueGoldSent:
        theValue = thePlayer->mTributes[3];
        break;
    case kSMPlayerValueGoldReceived:
        theValue = thePlayer->mTributes[8];
        break;
    case kSMPlayerValueWoodSent:
        theValue = thePlayer->mTributes[1];
        break;
    case kSMPlayerValueWoodReceived:
        theValue = thePlayer->mTributes[6];
        break;
    case kSMPlayerValueFoodSent:
        theValue = thePlayer->mTributes[0];
        break;
    case kSMPlayerValueFoodReceived:
        theValue = thePlayer->mTributes[5];
        break;
    case kSMPlayerValueIronSent:
        theValue = thePlayer->mTributes[4];
        break;
    case kSMPlayerValueIronReceived:
        theValue = thePlayer->mTributes[9];
        break;
    default:
        if (inType - 30 < 31)
            theValue = thePlayer->mSavedGroups.GetLastValue(inType - 30);
        else if (inType == kSMPlayerValueMiningLimit)
            theValue = thePlayer->mMiningLimit;
        break;
    }
    return theValue;
}
