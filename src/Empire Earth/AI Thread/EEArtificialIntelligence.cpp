// C:\EEX\Empire Earth\AI Thread\EEArtificialIntelligence.cpp (file name inferred: no __FILE__; RTTI class
// EEArtificialIntelligence, vtable 0x44218c). The computer players' scheduler: 0x2cc87..0x2ce2e (EEAIRectangleArea's
// ??_G ends at 0x2cc87, EEComputerPlayer.cpp's key chain starts at 0x2ce2e). Two free helpers, the members, then
// vector<EEComputerPlayer*>::push_back (first used here).
#include <windows.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSRestorable.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEAreaUtilities.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEArtificialIntelligence.h"

// FUNCTION: EXE 0x42cc87
// Returns a unit type's weight: 3 for a unit of the role chosen_in_threes, 1 otherwise
// DEVIATION (AoC as a mod): Art of Conquest's function, in both games: asked only for a class of the movement domain
// space (EECPUnitSelector::AllocateCounterUnits), which no class of the base game has
long EEAIGetUnitTypeWeight(long inUnitType)
{
    // DEVIATION (AoC as a mod): the role chosen_in_threes (Art of Conquest named its unit type)
    return gUnitClassTable[inUnitType]->HasRole(kUnitRoleChosenInThrees) ? 3 : 1;
}

// FUNCTION: EXE 0x42cd0e
// Lists every player's computer player and spreads their updates over a second (1000 ms / count), starting
// with the first at time 0
void EEArtificialIntelligence::CollectComputerPlayers()
{
    this->mComputerPlayers.clear();
    for (unsigned long i = 0; i < ::gWorld.mNumPlayers; i++) {
        EEComputerPlayer* theComputerPlayer = ::gWorld.mPlayers[i]->mComputerPlayer;
        if (theComputerPlayer)
            this->mComputerPlayers.push_back(theComputerPlayer);
    }
    if (this->mComputerPlayers.size() > 0)
        this->mUpdateInterval = 1000 / this->mComputerPlayers.size();
    this->mNextPlayer = 0;
    this->mNextUpdateTime = 0;
}

// FUNCTION: EXE 0x42cd99
// When the next update time is reached, updates the next active computer player in turn and schedules the
// following one an interval later
void EEArtificialIntelligence::Update()
{
    unsigned long theTime = gPhysics->mGameTime;
    if (!(theTime >= this->mNextUpdateTime) || this->mComputerPlayers.size() <= 0)
        return;
    if (this->mComputerPlayers[this->mNextPlayer]->mActive)
        this->mComputerPlayers[this->mNextPlayer]->Update(theTime);
    this->mNextPlayer++;
    if (this->mNextPlayer == this->mComputerPlayers.size())
        this->mNextPlayer = 0;
    this->mNextUpdateTime = this->mUpdateInterval + theTime;
}

// TEMPLATE: EXE 0x42ce02
// std::vector<EEComputerPlayer*>::push_back (first used by CollectComputerPlayers)
