// Art of Conquest's functions of Empire Earth/Random Map/EERandomMap.cpp (tools/game_switch.py): the random maps'
// space maps, planets and Mars maps
#include <windows.h>
#include <mbstring.h>
#include <string.h>
#include <stdio.h>
#include <algorithm>
#include "lle/LowLevelEngine.h"
#include "lle/GEColor.h"
#include "lle/GESurface.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "GEWindow.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/GERasterizer.h"
#include "lle/GERhombus.h"
#include "lle/GEBitmap.h"
#include "lle/FSFileSpec.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"
#include "lle/TMPoll.h"
#include "lle/TSCriticalSection.h"
#include "lle/TSScheduler.h"
#include "lle/SESample.h"
#include "lle/SESMInstanceNode.h"
#include "lle/SESoundManager.h"
#include "lle/Input System.h"
#include "lle/ISKeyboard.h"
#include "lle/ISMouse.h"
#include "lle/UIControl.h"
#include "lle/UIEvent.h"
#include "lle/UIEntityGroup.h"
#include "lle/UIBackground.h"
#include "lle/UIFontTable.h"
#include "lle/UIHotKey.h"
#include "lle/UIIMECandidate.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UIButton.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "lle/GELine.h"
#include "lle/UITextLabel.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GETransformation.h"
#include "lle/GETerrainMesh.h"
#include "lle/GE3DLine.h"
#include "lle/GEPhysicalModel.h"
#include "lle/PIMModule.h"
#include "lle/U2DPoint.h"
#include "lle/U2DFractal.h"
#include "lle/UResourceFile.h"

#include "ee/EmpireEarth.h"
#include "ee/EEMap.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUCLandCitizen.h"
#include "ee/EEUserInterface.h"
#include "ee/EEGameOptions.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EERandomMapClass.h"
#include "ee/EEGlobalConstants.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
// the space map's terrain (0x5655f0; provisional name): defined in Empire Earth's unit, whose Fn288839 reads it
extern EE_DATA unsigned long gSpaceTerrain;
static const float kRMMinimumPlayerDistance = 6.0f;
bool EERMIsCellSet(const std::vector<std::vector<unsigned char> >& inGrid, unsigned long inX, unsigned long inY);
static const float kRMRingScale = 0.35355338f;
static const float kRMElevationOffset = -10.0f;
static bool EERMIsCliff(const std::vector<std::vector<unsigned long> >& inTiles, unsigned long inX, unsigned long inY);

// the grid helpers (their COMDATs follow the unit's code at 0x28bccb..0x28be87: inline, refused at every call)
inline unsigned long EERMGetElevation(float inHeight)
{
    unsigned long theIndex = UMFloorUnsigned(UMFloor(inHeight) - kRMElevationOffset);
    if (theIndex > 30)
        theIndex = 30;
    return theIndex;
}

inline EECliffTerrainTable* EEGetCliffTerrainTable(unsigned long inIndex)
{
    return EETerrainTable::sCliffTable[inIndex];
}

inline bool EERMIsNearEdge(const std::vector<std::vector<unsigned char> >& inValid, unsigned long inX, unsigned long inY,
                           unsigned long inRadius)
{
    unsigned long theSize = inValid.size();
    unsigned long theLeft = inX - inRadius;
    unsigned long theRight = inX + 1 + inRadius;
    unsigned long theBottom = inY - inRadius;
    unsigned long theTop = inY + 1 + inRadius;
    return !(theLeft < theSize && theRight < theSize && theBottom < theSize && theTop < theSize &&
             inValid[theLeft][theBottom] && inValid[theLeft][theTop] && inValid[theRight][theBottom] &&
             inValid[theRight][theTop]);
}


// FUNCTION: EXE 0x683c18
// Creates a random map for a generator PIM, the game options and the players, binding the generator's entry points
EERandomMap::EERandomMap(PIMModule* inModule, EEGameOptions* inOptions, std::vector<EEPlayer*>* inPlayers)
    : mGamePlayers(inPlayers), mOptions(inOptions)
{
    this->mModule = inModule;
    this->mCreateFlatMap = (EERMPIMFunction)inModule->GetEntry("EERMPIMCreateFlatMap");
    this->mCreateHeightMap = (EERMPIMFunction)inModule->GetEntry("EERMPIMCreateHeightMap");
    this->mCreateNeutralLandWaterMap = (EERMPIMFunction)inModule->GetEntry("EERMPIMCreateNeutralLandWaterMap");
    this->mCreatePlayerLandWaterMap = (EERMPIMFunction)inModule->GetEntry("EERMPIMCreatePlayerLandWaterMap");
    this->mCreateTrees = (EERMPIMFunction)inModule->GetEntry("EERMPIMCreateTrees");
    this->mFilterHeightMapPIM = (EERMPIMFunction)inModule->GetEntry("EERMPIMFilterHeightMap");
    this->mGenerateNeutralPositions = (EERMPIMFunction)inModule->GetEntry("EERMPIMGenerateNeutralPositions");
    this->mGeneratePlayerPositions = (EERMPIMFunction)inModule->GetEntry("EERMPIMGeneratePlayerPositions");
    this->mGenerateResources = (EERMPIMFunction)inModule->GetEntry("EERMPIMGenerateResources");
    this->mGenerateShallows = (EERMPIMFunction)inModule->GetEntry("EERMPIMGenerateShallows");
    this->mSetRandomMapValues = (EERMPIMSetValuesFunction)inModule->GetEntry("EERMPIMSetRandomMapValues");
}

// FUNCTION: EXE 0x68449e
// Runs the generator's steps in order (positions, land and water, heights, terrain, resources, trees, features) with
// load progress; returns the first step error, or 9 when the players end up cut off
long EERandomMap::Generate()
{
    long theResult;
    if ((this->mData.mMapCharacteristics & kRMMapPlanetsMap) == kRMMapPlanetsMap) {
        this->mData.mNumTerrainBands = (unsigned long)(this->mData.mTerrainRegions[this->mData.mTerrainRegions.size() - 1].mToPercent + 1) / 100;
        this->mData.mTerrainBandOffset = this->mData.mRandomIntegers.Generate(0, this->mData.mNumTerrainBands);
    }
    gUsingCarbon = (this->mData.mMapCharacteristics & kRMMapMarsMap) == kRMMapMarsMap;
    theResult = this->mGeneratePlayerPositions(&this->mData);
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.1f);
    theResult = this->mGenerateNeutralPositions(&this->mData);
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.14f);
    theResult = this->mCreatePlayerLandWaterMap(&this->mData);
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.18f);
    theResult = this->mCreateNeutralLandWaterMap(&this->mData);
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.22f);
    this->Fn284149();
    theResult = this->mCreateFlatMap(&this->mData);
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.26f);
    theResult = this->mCreateHeightMap(&this->mData);
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.3f);
    theResult = this->mGenerateShallows(&this->mData);
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.34f);
    theResult = this->FilterHeightMap();
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.38f);
    this->SmoothHeights();
    this->mMap->SetCliffTexture(this->mData.mCliffTexture);
    this->Fn288839();
    if (!EERMArePlayersConnected(this->mData, this->mMap))
        return 9;
    this->PaintTiles();
    this->mMap->UpdateCliffs(0, this->mMap->mSize, 0, this->mMap->mSize);
    this->MarkFeatures();
    theResult = this->mGenerateResources(&this->mData);
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.4f + 0.02f);
    theResult = this->mCreateTrees(&this->mData);
    if (theResult != 0)
        return theResult;
    gUserInterface->SetLoadProgress(0.46f);
    this->PlaceFeatures();
    this->Fn288426();
    this->mMap->mMapCharacteristics = this->mData.mMapCharacteristics;
    return 0;
}

// FUNCTION: EXE 0x686d8d
// Fills the generator state from the game: seeds, map dimensions and size class, players, start epoch, and the unit,
// terrain and cliff names (spaces removed) the scripts refer to
void EERandomMap::InitializeValues(unsigned long inSeed)
{
    std::vector<UString> theTokens;
    UString theSeparator(" ");
    UString theUnitName;
    UString theName;
    EERMNamedValue theCliff;
    EERMNamedValue theTerrain;
    EERMNamedEntry theUnit;
    unsigned long i;
    unsigned long j;
    this->mData.mSeed = inSeed;
    this->mData.mRandom.mSeed = inSeed;
    this->mData.mRandomIntegers.mSeed = inSeed;
    this->mData.mMaximumY = this->mMap->mL195610 << 1;
    this->mData.mMaximumX = this->mMap->mL195614 << 1;
    FSFileSpec& theDirectory = this->mData.mScriptDirectory;
    theDirectory.SetVolume(gStartupVolume);
    theDirectory.SetDirectory(gStartupDirectory + "Data\\Random Map Scripts\\");
    this->mData.mTileCount = this->mMap->GetTileCount();
    this->mData.mClumpCircles.resize(0);
    this->mData.mPlayerCount = this->mGamePlayers->size() - 1;
    this->mData.mStartEpoch = this->mOptions->mEpochStart;
    unsigned long theHeight = this->mMap->mL195610;
    if (theHeight <= 42)
        this->mData.mMapSize = 0;
    else if (theHeight <= 58)
        this->mData.mMapSize = 1;
    else if (theHeight <= 75)
        this->mData.mMapSize = 2;
    else if (theHeight <= 105)
        this->mData.mMapSize = 3;
    else if (theHeight <= 160)
        this->mData.mMapSize = 4;
    else if (theHeight <= 220)
        this->mData.mMapSize = 5;
    // DEVIATION: a side past 220, a mod's map size (ee/EEModMapSizes.h), is in Gigantic's class (the original's
    // verification failure left the class as it was)
    else
        this->mData.mMapSize = 5;
    for (i = 0; i < 0x367; i++) {
        EEUnitClass* theClass = gUnitClassTable[i];
        if (theClass == NULL || !theClass->mIsEnabled)
            continue;
        theClass->mName.Tokenize(theSeparator, theTokens);
        if (theTokens.size() <= 0)
            continue;
        theUnitName = theTokens[0];
        for (j = 1; j < theTokens.size(); j++)
            theUnitName += theTokens[j];
        theUnit.mName = theUnitName;
        theUnit.mUnitClass = i;
        theUnit.mSize = theClass->mTileSize <= 1 ? 1 : theClass->mTileSize;
        this->mData.mUnitNames.push_back(theUnit);
    }
    this->mData.mFeatures.clear();
    this->mData.mTerrainNames.clear();
    for (i = 0; i < EETerrainTable::GetNumTables(); i++) {
        EETerrainTable* theTable = EETerrainTable::Get(i);
        if (theTable == NULL)
            continue;
        theTable->mName.Tokenize(theSeparator, theTokens);
        if (theTokens.size() <= 0)
            continue;
        theName = theTokens[0];
        for (j = 1; j < theTokens.size(); j++)
            theName += theTokens[j];
        theTerrain.mName = theName;
        theTerrain.mValue = i;
        this->mData.mTerrainNames.push_back(theTerrain);
        if (PlatStrICmp(theName, "Space") == 0)
            gSpaceTerrain = i;
    }
    std::vector<EERMNamedValue>& theCliffs = this->mData.mCliffNames;
    theCliffs.clear();
    for (i = 0; i < EETerrainTable::GetNumCliffTerrains(); i++) {
        EECliffTerrainTable* theTable = EEGetCliffTerrainTable(i);
        if (theTable == NULL)
            continue;
        theTable->mName.Tokenize(theSeparator, theTokens);
        if (theTokens.size() <= 0)
            continue;
        theName = theTokens[0];
        for (j = 1; j < theTokens.size(); j++)
            theName += theTokens[j];
        theCliff.mName = theName;
        theCliff.mValue = i;
        theCliffs.push_back(theCliff);
    }
}

// FUNCTION: EXE 0x687d37
// Paints every land tile, then every water tile, with the terrain its fractal value (plus cliff, Mars or band offset)
// selects by elevation, and may add that terrain's ambient unit
// port: theHeight, theUnit, theHighest are doubles: the original keeps them on the x87 stack, unrounded
void EERandomMap::PaintTiles()
{
    U2DFractal theFractal(this->mData.mGridSize, 0.0f, this->mData.mTerrainChaos, this->mData.mSeed);
    GETerrainMesh* theMesh = &this->mMap->mTerrainMesh;
    unsigned long theStart = TMGetTime();
    ESDebugOut("EERandomMap::PaintTiles begin of function\n");
    unsigned long x;
    unsigned long y;
    unsigned long i;
    unsigned long theTerrain;
    unsigned long theValue;
    for (x = 0; x < this->mData.mGridSize; x++) {
        for (y = 0; y < this->mData.mGridSize; y++) {
            EEMapTile* theTile = this->mMap->GetTile(x, y);
            if (theTile == NULL || theTile->GetHeight() < 0.0f || theTile->mTerrainType == kTerrainSpace)
                continue;
            theTerrain = this->mData.mTerrains.size();
            theValue = min(99, max(0, UMFloatToLong(theFractal.GetValue(x, y) * 100.0f)));
            if (EERMIsCliff(this->mData.mTiles, x, y)) {
                theValue += (((this->mData.mTiles[x][y] + 1) & 3) + 10) * 100;
            } else if ((this->mData.mMapCharacteristics & kRMMapMarsMap) == kRMMapMarsMap) {
                theValue += 100;
            } else if ((this->mData.mMapCharacteristics & kRMMapPlanetsMap) == kRMMapPlanetsMap) {
                theValue += ((this->mData.mTerrainBandOffset + this->mData.mTiles[x][y]) % this->mData.mNumTerrainBands) * 100;
            }
            for (i = 0; i < this->mData.mTerrainRegions.size(); i++) {
                if (theValue >= this->mData.mTerrainRegions[i].mFromPercent && theValue <= this->mData.mTerrainRegions[i].mToPercent) {
                    theTerrain = this->mData.mTerrainRegions[i].mTerrain;
                    break;
                }
            }
            if (theTerrain == this->mData.mTerrains.size() && this->mData.mTerrainRegions.size() != 0)
                theTerrain = this->mData.mTerrainRegions[0].mTerrain;
            if (theTerrain >= this->mData.mTerrains.size())
                continue;
            double theHeight = theTile->GetHeight();
            double theUnit = this->mMap->GetF1955F4();
            long theTexture = this->mData.mTerrains[theTerrain].mTextures[EERMGetElevation(theHeight / theUnit)];
            if (EETerrainTable::Get(theTexture)) {
                this->mMap->PaintTerrain(x, y, theTexture);
                this->PlaceTerrainUnit(x, y, EETerrainTable::Get(theTexture));
            }
        }
    }
    for (x = 0; x < this->mData.mGridSize; x++) {
        for (y = 0; y < this->mData.mGridSize; y++) {
            EEMapTile* theTile = this->mMap->GetTile(x, y);
            if (theTile == NULL || theTile->GetHeight() >= 0.0f)
                continue;
            theTerrain = this->mData.mTerrains.size();
            theValue = min(99, max(0, UMFloatToLong(theFractal.GetValue(x, y) * 100.0f)));
            for (i = 0; i < this->mData.mTerrainRegions.size(); i++) {
                if (theValue >= this->mData.mTerrainRegions[i].mFromPercent && theValue <= this->mData.mTerrainRegions[i].mToPercent) {
                    theTerrain = this->mData.mTerrainRegions[i].mTerrain;
                    break;
                }
            }
            if (theTerrain == this->mData.mTerrains.size() && this->mData.mTerrainRegions.size() != 0)
                theTerrain = this->mData.mTerrainRegions[0].mTerrain;
            if (theTerrain >= this->mData.mTerrains.size())
                continue;
            // the water tile's highest corner; a corner at or above the water line counts as one unit deep
            double theHighest = theMesh->GetZ(x, y);
            if (theMesh->GetZ(x + 1, y) > theHighest)
                theHighest = theMesh->GetZ(x + 1, y);
            if (theMesh->GetZ(x, y + 1) > theHighest)
                theHighest = theMesh->GetZ(x, y + 1);
            if (theMesh->GetZ(x + 1, y + 1) > theHighest)
                theHighest = theMesh->GetZ(x + 1, y + 1);
            if (theHighest >= 0.0f)
                theHighest = -this->mMap->GetF1955F4();
            long theTexture = this->mData.mTerrains[theTerrain].mTextures[EERMGetElevation(theHighest /
                                                                              this->mMap->GetF1955F4())];
            if (EETerrainTable::Get(theTexture)) {
                this->mMap->PaintTerrain(x, y, theTexture);
                this->PlaceTerrainUnit(x, y, EETerrainTable::Get(theTexture));
            }
        }
    }
    ESDebugOut("EERandomMap::PaintTiles Processing completed in %6.2f s\n", (TMGetTime() - theStart) * 0.001f);
}

// FUNCTION: EXE 0x688401
// Returns whether a grid cell is a cliff (value 0x8000 or more)
static bool EERMIsCliff(const std::vector<std::vector<unsigned long> >& inTiles, unsigned long inX, unsigned long inY)
{
    return inTiles[inX][inY] >= 0x8000;
}
