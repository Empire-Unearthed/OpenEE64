// Art of Conquest's functions of Empire Earth/Random Map/Random Map Generators/Default/CMU Map Generator.cpp
// (tools/game_switch.py): the CMU generator's moons and inner and outer neutrals
#include <windows.h>
#include <float.h>
#include <math.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/U2DGeometry.h"
#include "ee/EERandomMap.h"
#include "CMU Map Generator.h"
#include "EEClumps.h"
#include "EEFlatClumps.h"
#include "EETreeClumps.h"
#include "Unit09.h"
#include "Unit11.h"
#include "Unit12.h"
#include "ee/EERandomMapIDs.h"
void CMUAdjustPositions(EERandomMap* ioMap);
void CMUAssignTeamPositions(EERandomMap* ioMap, std::vector<EERMTeam>& ioTeams, std::vector<GE2DPoint>& inPositions);
void CMUSpreadTeams(std::vector<EERMTeam>& ioTeams, EERMRing* inRing, float inSpread);
const float kNeutralScale = 1.0f;    // loaded from memory (a named constant), 0x1912c (provisional name)

// FUNCTION: DEFAULT 0x1000115e
// Grows the flat area of every player, neutral and moon from the script's flat shares and clump
// settings, one flat-area grower per owner
long CMUCreateFlatMap(EERandomMap* ioMap)
{
    std::vector<unsigned long> theSizes;
    std::vector<std::vector<unsigned long> > theDistances;
    std::vector<EEClumps*> theClumps;
    unsigned long theStart = TMGetTime();
    unsigned long thePlayerCount = ioMap->mPlayers.size();
    float theWaterShare = ioMap->mOuterNeutralPercentLand;
    float theLandShare = ioMap->mInnerNeutralPercentLand;
    float theRest = 1.0f - ioMap->mOuterNeutralPercentLand - ioMap->mInnerNeutralPercentLand;
    unsigned long theTiles = UMFloatToLong(ioMap->mTileCount * ioMap->mPercentLand);
    float theTileCount = theTiles;
    unsigned long thePlayerTiles = UMFloatToLong(theTileCount * theRest * ioMap->mPlayerPercentFlat /
        (long)(thePlayerCount - ioMap->mNumMoons - ioMap->mNumOuterNeutrals - ioMap->mNumInnerNeutrals));
    unsigned long theLandTiles = UMFloatToLong(theTileCount * theLandShare * ioMap->mInnerNeutralPercentFlat / ioMap->mNumInnerNeutrals);
    unsigned long theWaterTiles = UMFloatToLong(theTileCount * theWaterShare * ioMap->mOuterNeutralPercentFlat / ioMap->mNumOuterNeutrals);
    unsigned long theNeutralTiles = ioMap->mMoonSize * ioMap->mMoonSize;
    unsigned long i, j;
    theClumps.resize(thePlayerCount);
    theDistances.resize(thePlayerCount);
    theSizes.resize(thePlayerCount);
    for (i = 0; i < thePlayerCount; i++) {
        long theX = UMFloatToLong(ioMap->mPlayers[i].mPosition.GetX());
        long theY = UMFloatToLong(ioMap->mPlayers[i].mPosition.GetY());
        unsigned long theCount;
        float theSpread;
        unsigned long theTotal;
        if (ioMap->mPlayers[i].mIsNeutral) {
            if (ioMap->mPlayers[i].mIsMoon) {
                theCount = 1;
                theSpread = 0.8f;
                theTotal = theNeutralTiles;
            } else if (ioMap->mPlayers[i].mIsOuter) {
                theCount = ioMap->mOuterNeutralFlatClumps;
                theSpread = ioMap->mOuterNeutralFlatChaos;
                theTotal = theWaterTiles;
            } else {
                theCount = ioMap->mInnerNeutralFlatClumps;
                theSpread = ioMap->mInnerNeutralFlatChaos;
                theTotal = theLandTiles;
            }
        } else {
            theCount = ioMap->mPlayerFlatClumps;
            theSpread = ioMap->mPlayerFlatChaos;
            theTotal = thePlayerTiles;
        }
        unsigned long theTarget = theTotal / theCount;
        unsigned long theDistance = UMFloatToLong((float)sqrt(theTarget));
        for (j = 0; j < theCount; j++)
            theDistances[i].push_back(theDistance);
        EEClumps* theClump = new EEFlatClumps(ioMap, &theDistances[i], theCount, theSpread, theTarget,
                                              ioMap->mPlayers[i].mIndex, ioMap->mPlayers[i].mIsNeutral);
        theClumps[i] = theClump;
        theClumps[i]->Begin(ioMap->mPlayers[i].mPosition);
        theClump->Generate();
        theSizes[i] = theClump->GetTotalSize();
        delete theClump;
    }
    ESDebugOut("CMUCreateFlatMap: time:     %6.2f s\n", (float)(TMGetTime() - theStart) * 0.001f);
    for (i = 0; i < theSizes.size(); i++)
        theSizes[i];
    theSizes.clear();
    theDistances.clear();
    return 0;
}

// FUNCTION: DEFAULT 0x10001d93
// Plants each owner's forests: for each forest a centre on a ring around one of its clump centres,
// then a forest grower sized from the script's tree share
long CMUCreateTrees(EERandomMap* ioMap)
{
    GE2DPoint theCenter;
    GE2DPoint thePoint;
    EERMRing theRing;
    std::vector<unsigned long> theDistances;
    std::vector<unsigned long> theTreeCounts;
    unsigned long thePlayerCount = ioMap->mPlayers.size();
    unsigned long theX = 0;
    unsigned long theY = 0;
    unsigned long theTreeTotal = 0;
    unsigned long theStart = TMGetTime();
    unsigned long i, j, n;
    ESDebugOut("CMUCreateTrees start of function\n");
    if (ioMap->mTreeTypes.size() != 0 && ioMap->mMaxClumpsPerForest * ioMap->mForestsPerPlayer > 0) {
        theTreeCounts.resize(ioMap->mPlayers.size());
        float theWaterShare = ioMap->mOuterNeutralPercentLand;
        float theLandShare = ioMap->mInnerNeutralPercentLand;
        float theRest = 1.0f - ioMap->mOuterNeutralPercentLand - ioMap->mInnerNeutralPercentLand;
        unsigned long theTiles = UMFloatToLong(ioMap->mTileCount * ioMap->mPercentLand);
        float theTileCount = theTiles;
        unsigned long thePlayerTrees = UMFloatToLong(theRest * theTileCount * ioMap->mPlayerTreePercentage /
            (thePlayerCount - ioMap->mNumMoons - ioMap->mNumOuterNeutrals - ioMap->mNumInnerNeutrals));
        unsigned long theLandTrees = UMFloatToLong(theLandShare * theTileCount * ioMap->mInnerNeutralTreePercentage / ioMap->mNumInnerNeutrals);
        unsigned long theWaterTrees = UMFloatToLong(theWaterShare * theTileCount * ioMap->mOuterNeutralTreePercentage / ioMap->mNumOuterNeutrals);
        float theSpread = ioMap->mForestChaosLevel;
        for (i = 0; i < ioMap->mPlayers.size(); i++) {
            unsigned long theClumpCount = ioMap->mMaxClumpsPerForest;
            unsigned long thePerClump = ioMap->mForestsPerPlayer;
            unsigned long theTotal;
            if (ioMap->mPlayers[i].mIsNeutral) {
                if (ioMap->mPlayers[i].mIsMoon)
                    continue;
                theTotal = ioMap->mPlayers[i].mIsOuter ? theWaterTrees : theLandTrees;
            } else
                theTotal = thePlayerTrees;
            unsigned long theSize = theTotal / (thePerClump * theClumpCount);
            if (theSize == 0)
                theSize = 1;
            unsigned long theDistance = UMFloatToLong((float)sqrt(theSize));
            unsigned long thePoints = ioMap->mPlayers[i].mClumpCenters.size();
            if (thePoints == 0)
                continue;
            unsigned long theStep;
            if (thePoints > thePerClump)
                theStep = thePoints / thePerClump + 1;
            else if (thePoints < thePerClump)
                theStep = thePerClump / thePoints + 1;
            else
                theStep = 1;
            unsigned long theIndex = 0;
            for (j = 0; j < thePerClump; j++) {
                theDistances.clear();
                for (n = 0; n < theClumpCount; n++)
                    theDistances.push_back(theDistance);
                EEClumps* theClumps = new EETreeClumps(ioMap, &ioMap->mClaimedTiles, theSpread, theClumpCount, theSize,
                                                       &theDistances, ioMap->mPlayers[i].mIndex,
                                                       ioMap->mPlayers[i].mIsNeutral);
                theRing.mMinRadius = ioMap->mForestFreeRadius;
                theRing.mMaxRadius = theRing.mMinRadius + theRing.mMinRadius;
                theRing.mCenter = ioMap->mPlayers[i].mClumpCenters[theIndex];
                unsigned long theNext = (theStep + theIndex) % thePoints;
                bool theFound = false;
                float theAngle = ioMap->mRandom.Generate() * 6.2831855f;
                for (n = 0; n < ioMap->mMaxTreeLoopCount && !theFound; n++) {
                    PlacePointOnRing(ioMap->mRandom, theRing, thePoint, theAngle);
                    theX = UMFloatToLong(thePoint.GetX());
                    theY = UMFloatToLong(thePoint.GetY());
                    if (CMUIsCellSet(ioMap->mValidTiles, theX, theY) && CanPlaceResource(ioMap, kRMObjectTree, theX, theY)) {
                        theFound = true;
                        theCenter.SetXY((float)theX, (float)theY);
                    }
                }
                if (theFound) {
                    theClumps->Begin(theCenter);
                    theClumps->Generate();
                    theClumps->GetTotalSize();
                    theTreeTotal += theClumps->GetTotalSize();
                    theTreeCounts[i] += theClumps->GetTotalSize();
                } else {
                    ESDebugOut("CMUCreateTrees could not locate a center for");
                    ESDebugOut(" [CMU] the tree clumps in %ld iterations for treeClump %ld\n", n, j);
                    ESDebugOut("CMUCreateTrees center(%ld,%ld) point (%ld,%ld) innerR = %6.2f outerR = %6.2f\n",
                               UMFloatToLong(theRing.mCenter.GetX()), UMFloatToLong(theRing.mCenter.GetY()),
                               theX, theY, theRing.mMinRadius, theRing.mMaxRadius);
                }
                delete theClumps;
                theIndex = theNext;
            }
        }
        ESDebugOut("CMUCreateTrees: %ld trees in time:     %6.2f s\n", theTreeTotal,
                   (float)(TMGetTime() - theStart) * 0.001f);
        for (i = 0; i < theTreeCounts.size(); i++)
            ESDebugOut("CMUCreateTrees: P%ld trees:   %ld\n", i, theTreeCounts[i]);
    }
    return 0;
}

// FUNCTION: DEFAULT 0x100041ca
// Moves every unplaced owner from its point along the line from the map centre (one tile per try)
// until a valid spot with a usable square around it, then marks it placed
void CMUAdjustPositions(EERandomMap* ioMap)
{
    GEVector theDirection;
    unsigned long theBorder = ioMap->mMinimumStartPositionToMapEdge + ioMap->mWaterBorder;
    if (ioMap->mMapCharacteristics & kRMMapEarthOrMarsMap)
        theBorder -= ioMap->mWaterBorder;
    GE2DPoint theCenter(ioMap->mMaximumX * 0.5f, ioMap->mMaximumY * 0.5f);
    unsigned long theSize;
    if (UMAbs(ioMap->mFlatArea.GetWidth()) > UMAbs(ioMap->mFlatArea.GetHeight()))
        theSize = UMFloatToLong(UMAbs(ioMap->mFlatArea.GetWidth()));
    else
        theSize = UMFloatToLong(UMAbs(ioMap->mFlatArea.GetHeight()));
    unsigned long i, j;
    for (i = 0; i < ioMap->mPlayers.size(); i++) {
        if (ioMap->mPlayers[i].mIsPlaced)
            continue;
        GE2DPoint thePosition = ioMap->mPlayers[i].mPosition;
        theDirection.SetX(thePosition.GetX() - theCenter.GetX());
        theDirection.SetY(thePosition.GetY() - theCenter.GetY());
        theDirection.Normalize();
        float theStep;
        if (ioMap->mPlayers[i].mIsMoon)
            theStep = 1.0f;
        else if (ioMap->mPlayers[i].mIsOuter)
            theStep = ioMap->mOuterPushFromMapCenter;
        else
            theStep = ioMap->mInnerPushFromMapCenter;
        unsigned long theRadius;
        if (!ioMap->mPlayers[i].mIsNeutral)
            theRadius = theSize + theBorder;
        else
            theRadius = ioMap->mPlayers[i].mIsMoon ? 0 : theBorder;
        bool theSearching = true;
        for (j = 0; j < ioMap->mMaxLoopCount && theSearching; j++) {
            GEVector theOffset;
            theDirection.Scale(theStep, theOffset);
            // port: the original never stores the offset's X: the scaled X is added from the x87 stack, unrounded
            double theOffsetX = theStep * theDirection.GetX();
            unsigned long theX = UMFloatToLong(theOffsetX + thePosition.GetX());
            unsigned long theY = UMFloatToLong(thePosition.GetY() + theOffset.GetY());
            if (theX < ioMap->mGridSize && theY < ioMap->mGridSize && ioMap->mValidTiles[theX][theY] &&
                !IsSquareOpen(ioMap->mValidTiles, theX, theY, theRadius)) {
                theSearching = false;
                ioMap->mPlayers[i].mPosition = GE2DPoint((float)theX, (float)theY);
            } else {
                theSearching = true;
                theStep -= 1.0f;
            }
        }
        ioMap->mPlayers[i].mIsPlaced = true;
    }
}
