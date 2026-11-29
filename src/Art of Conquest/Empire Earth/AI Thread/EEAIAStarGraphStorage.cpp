// Art of Conquest's functions of Empire Earth/AI Thread/EEAIAStarGraphStorage.cpp (the switch between the two games:
// tools/game_switch.py): the unsorted open list of the continental chain search
#include <windows.h>
#include <string.h>
#include <vector>

#include "lle/LowLevelEngine.h"

#include "ee/EETileCoordinate.h"
#include "ee/EEAIAStarGraphStorage.h"
#include "ee/EEMathInline.h"

// FUNCTION: EXE 0x416bb5
// Pushes a node onto the unsorted open list, flags its index open and records it in the node array
void EEAIAStarGraphStorage::Push(EEAIAStarGraphNode* inNode)
{
    unsigned char* theFlags = this->mFlags + inNode->mIndex;
    *theFlags |= kAStarTileOpen;
    if (this->mOpenList)
        this->mOpenList->mPrev = inNode;
    inNode->mNext = this->mOpenList;
    this->mOpenList = inNode;
    this->mNodes[inNode->mIndex] = inNode;
}

// FUNCTION: EXE 0x416be1
// Pops the head of the unsorted open list (NULL when empty), clearing its open flag and node array entry; the
// new head keeps its stale back link
EEAIAStarGraphNode* EEAIAStarGraphStorage::Pop()
{
    EEAIAStarGraphNode* theNode = NULL;
    if (this->mOpenList) {
        theNode = this->mOpenList;
        this->mOpenList = theNode->mNext;
        theNode->mNext = NULL;
        theNode->mPrev = NULL;
        unsigned char* theFlags = this->mFlags + theNode->mIndex;
        *theFlags &= ~kAStarTileOpen;
        this->mNodes[theNode->mIndex] = NULL;
    }
    return theNode;
}
