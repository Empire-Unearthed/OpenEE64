// Art of Conquest's functions of Empire Earth/Random Map/Random Map Generators/Default/Unit10.cpp
// (tools/game_switch.py): Art of Conquest's map script: the names and statements for space maps and moons
#include <windows.h>
#include <stdint.h>
#include "platform/PlatFile.h"
#include <stdio.h>
#include <vector>
#include <map>

#include "lle/LowLevelEngine.h"
#include "lle/U2DGeometry.h"
#include "ee/EERandomMap.h"
#include "Unit10.h"
#include "Unit12.h"
#include "ee/EERandomMapIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

// ---- Unit-local types (provisional names)
enum {                                      // value types of the number parsers (ParseNumber 0xcbea)
    kRMLong = 100,
    kRMFloat = 101
};
const long kRMUnset = (int32_t)0xbaadf00d;   // negative, as the 32-bit original's           // value of a list entry that failed to parse (0xc9fd, 0xd223)

enum {                                      // keyword tokens (InitializeKeywords 0xefd7)
    kRMUnknownKeyword = 0,
    kRMBetween = 100,
    kRMOneOf = 101,
    kRMAnd = 200,
    kRMOr = 203,
    kRMXor = 204,
    kRMNot = 205,
    kRMEqual = 206,
    kRMNotEqual = 207,
    kRMLess = 208,
    kRMLessEqual = 209,
    kRMGreater = 210,
    kRMGreaterEqual = 211,
    kRMPercent = 212,
    kRMDefined = 1000,
    kRMNotDefined = 1001,
    kRMFirstCustomToken = 100000            // handed to gKeywordHandler (0xcccb)
};

// Statement trace: empty in this build, but its arguments are still evaluated (the out-of-line vector
// accessors stay as calls: ReadScript 0xf222, ParseLine 0xf361). (inferred)
inline void RMTrace(const UString& inText) {}
inline void RMTrace(const UString& inText, const long& inA, const long& inB, const long& inC) {}

struct RMDefine {                           // gDefines value: two dwords set by AddDefine 0xe68f
    long mToken;                            // attribute / directive token (InitializeDefines 0xd943)
    long mType;                             // value type: kRMLong, kRMFloat, 0 for directives
};

typedef void (*RMAttributeHandler)(EERandomMap* ioMap, unsigned long inToken, long inType,
                                   std::vector<long>& inLongs, std::vector<float>& inFloats);
typedef void (*RMKeywordHandler)(EERandomMap* ioMap, long inToken, std::vector<UString>& inTokens, long inType,
                                 void* outValue, long inSize);

// Attribute defaults (SetDefaults 0x11668): named constants, loaded from .rdata (0x19294.., in field order),
// unlike the literals stored as immediates. Names after the script keywords (provisional names)
const float kDefaultCoastalToDeeperWaterPercentage = 0.0f;
const float kDefaultConvergentSampleSize = 32.0f;
const float kDefaultConvergentThreshold = 0.1f;
const float kDefaultForestChaosLevel = 0.1f;
const float kDefaultForestFreeRadius = 10.0f;
const float kDefaultInnerNeutralFlatChaos = 0.7f;
const float kDefaultInnerNeutralLandChaos = 0.7f;
const float kDefaultInnerNeutralPercentFlat = 0.9f;
const float kDefaultInnerNeutralPercentLand = 0.25f;
const float kDefaultInnerNeutralTreePercentage = 0.0f;
const float kDefaultMaxAngleBetweenTeamMembers = 360.0f;
const float kDefaultNeutralInnerRadius = 0.1f;
const float kDefaultNeutralOuterRadius = 0.4f;
const float kDefaultOuterNeutralFlatChaos = 0.7f;
const float kDefaultOuterNeutralLandChaos = 0.7f;
const float kDefaultOuterNeutralPercentFlat = 0.9f;
const float kDefaultOuterNeutralPercentLand = 0.25f;
const float kDefaultOuterNeutralTreePercentage = 0.7f;
const float kDefaultPercentLand = 0.6f;
const float kDefaultPlayerFlatChaos = 0.7f;
const float kDefaultPlayerInnerRadius = 0.5f;
const float kDefaultPlayerLandChaos = 0.7f;
const float kDefaultPlayerOuterRadius = 0.8f;
const float kDefaultPlayerPercentFlat = 0.75f;
const float kDefaultPlayerTreePercentage = 0.4f;
const float kDefaultTerrainChaos = 10.0f;
const float kDefaultHeightMapChaos = 1.0f;
const float kDefaultHeightMapSmoothness = 0.2f;
const float kDefaultF2FC = 0.0f;
const float kDefaultResourceSeperation = 3.0f;
extern EE_DATA std::map<UString, RMDefine> gDefines;               // 0x1c7e0
extern EE_DATA std::map<UString, UString> gMapTypes;               // 0x1c7d0
void AddDefine(const UString& inName, long inToken, long inType);
void AddMapType(const UString& inName, const UString& inValue);
extern EE_DATA std::vector<long> gIfStack;                         // 0x1c7f0
extern EE_DATA RMAttributeHandler gAttributeHandler;               // 0x1c894
long GetAttributeToken(const UString& inName);
long GetAttributeType(const UString& inName);
void ExpandMapTypes(const std::vector<UString>& inTokens, std::vector<UString>& outTokens);
void ParseLongList(EERandomMap* ioMap, const UString& inText, std::vector<long>& outValues);
void ParseFloatList(EERandomMap* ioMap, const UString& inText, std::vector<float>& outValues);
long EvaluateCondition(EERandomMap* ioMap, const UString& inText);
void ReadScript(EERandomMap* ioMap, const UString& inName);

// FUNCTION: DEFAULT 0x1000d943
// Fills the table of script attribute and directive names with tokens and value types
void InitializeDefines()
{
    gDefines.clear();
    AddDefine("#define", kRMTokenDefine, 0);
    AddDefine("#if", kRMTokenIf, 0);
    AddDefine("#elif", kRMTokenElif, 0);
    AddDefine("#else", kRMTokenElse, 0);
    AddDefine("#endif", kRMTokenEndif, 0);
    AddDefine("#include", kRMTokenInclude, 0);
    AddDefine("MaxIntElevation", kRMTokenMaxIntElevation, kRMLong);
    AddDefine("MinIntElevation", kRMTokenMinIntElevation, kRMLong);
    AddDefine("InitialElevation", kRMTokenInitialElevation, kRMLong);
    AddDefine("FlatElevation", kRMTokenFlatElevation, kRMLong);
    AddDefine("ElevationScale", kRMTokenElevationScale, kRMFloat);
    AddDefine("HeightMapChaos", kRMTokenHeightMapChaos, kRMFloat);
    AddDefine("HeightMapSmoothness", kRMTokenHeightMapSmoothness, kRMFloat);
    AddDefine("PercentLand", kRMTokenPercentLand, kRMFloat);
    AddDefine("LandElevationThreshold", kRMTokenLandElevationThreshold, kRMLong);
    AddDefine("WaterBorder", kRMTokenWaterBorder, kRMLong);
    AddDefine("RiverWidth", kRMTokenRiverWidth, kRMLong);
    AddDefine("CoastalToDeeperWaterPercentage", kRMTokenCoastalToDeeperWaterPercentage, kRMFloat);
    AddDefine("TeamGrowth", kRMTokenTeamGrowth, kRMLong);
    AddDefine("LandfillPercentage", kRMTokenLandfillPercentage, kRMFloat);
    AddDefine("PlayerInnerRadius", kRMTokenPlayerInnerRadius, kRMFloat);
    AddDefine("PlayerOuterRadius", kRMTokenPlayerOuterRadius, kRMFloat);
    AddDefine("PlayerPercentFlat", kRMTokenPlayerPercentFlat, kRMFloat);
    AddDefine("PlayerTreePercentage", kRMTokenPlayerTreePercentage, kRMFloat);
    AddDefine("PlayerFlatChaos", kRMTokenPlayerFlatChaos, kRMFloat);
    AddDefine("PlayerFlatClumps", kRMTokenPlayerFlatClumps, kRMLong);
    AddDefine("PlayerLandChaos", kRMTokenPlayerLandChaos, kRMFloat);
    AddDefine("PlayerLandClumps", kRMTokenPlayerLandClumps, kRMLong);
    AddDefine("MaxAngleBetweenTeamMembers", kRMTokenMaxAngleBetweenTeamMembers, kRMFloat);
    AddDefine("NeutralInnerRadius", kRMTokenNeutralInnerRadius, kRMFloat);
    AddDefine("NeutralOuterRadius", kRMTokenNeutralOuterRadius, kRMFloat);
    AddDefine("NumOuterNeutrals", kRMTokenNumOuterNeutrals, kRMLong);
    AddDefine("OuterNeutralPercentLand", kRMTokenOuterNeutralPercentLand, kRMFloat);
    AddDefine("OuterNeutralPercentFlat", kRMTokenOuterNeutralPercentFlat, kRMFloat);
    AddDefine("OuterNeutralTreePercentage", kRMTokenOuterNeutralTreePercentage, kRMFloat);
    AddDefine("OuterNeutralLandChaos", kRMTokenOuterNeutralLandChaos, kRMFloat);
    AddDefine("OuterNeutralLandClumps", kRMTokenOuterNeutralLandClumps, kRMLong);
    AddDefine("OuterNeutralFlatChaos", kRMTokenOuterNeutralFlatChaos, kRMFloat);
    AddDefine("OuterNeutralFlatClumps", kRMTokenOuterNeutralFlatClumps, kRMLong);
    AddDefine("NumInnerNeutrals", kRMTokenNumInnerNeutrals, kRMLong);
    AddDefine("InnerNeutralPercentLand", kRMTokenInnerNeutralPercentLand, kRMFloat);
    AddDefine("InnerNeutralPercentFlat", kRMTokenInnerNeutralPercentFlat, kRMFloat);
    AddDefine("InnerNeutralTreePercentage", kRMTokenInnerNeutralTreePercentage, kRMFloat);
    AddDefine("InnerNeutralLandChaos", kRMTokenInnerNeutralLandChaos, kRMFloat);
    AddDefine("InnerNeutralLandClumps", kRMTokenInnerNeutralLandClumps, kRMLong);
    AddDefine("InnerNeutralFlatChaos", kRMTokenInnerNeutralFlatChaos, kRMFloat);
    AddDefine("InnerNeutralFlatClumps", kRMTokenInnerNeutralFlatClumps, kRMLong);
    AddDefine("NumMoons", kRMTokenNumMoons, kRMLong);
    AddDefine("MoonSize", kRMTokenMoonSize, kRMLong);
    AddDefine("MoonResources", kRMTokenMoonResources, kRMLong);
    AddDefine("ForestFreeRadius", kRMTokenForestFreeRadius, kRMFloat);
    AddDefine("ForestsPerPlayer", kRMTokenForestsPerPlayer, kRMLong);
    AddDefine("ForestChaosLevel", kRMTokenForestChaosLevel, kRMFloat);
    AddDefine("MaxClumpsPerForest", kRMTokenMaxClumpsPerForest, kRMLong);
    AddDefine("ResourceToEdgeDistance", kRMTokenResourceToEdgeDistance, kRMLong);
    AddDefine("ResourceToWaterDistance", kRMTokenResourceToWaterDistance, kRMLong);
    AddDefine("MaxTreeLoopCount", kRMTokenMaxTreeLoopCount, kRMLong);
    AddDefine("MaximumTreesPerClump", kRMTokenMaximumTreesPerClump, kRMLong);
    AddDefine("DefineForest", kRMTokenDefineForest, kRMLong);
    AddDefine("AvailableForests", kRMTokenAvailableForests, kRMLong);
    AddDefine("ResourcePerPlayer", kRMTokenResourcePerPlayer, kRMLong);
    AddDefine("ResourcePerNeutralLand", kRMTokenResourcePerNeutralLand, kRMLong);
    AddDefine("MaxResourceElevation", kRMTokenMaxResourceElevation, kRMLong);
    AddDefine("MaxTreeElevation", kRMTokenMaxTreeElevation, kRMLong);
    AddDefine("ResourcePlacementLimit", kRMTokenResourcePlacementLimit, kRMLong);
    AddDefine("ResourceSeperation", kRMTokenResourceSeperation, kRMFloat);
    AddDefine("ResourceTerrainTexture", kRMTokenResourceTerrainTexture, kRMLong);
    AddDefine("PlaceResourceInRing", kRMTokenPlaceResourceInRing, kRMLong);
    AddDefine("DefineHerd", kRMTokenDefineHerd, kRMLong);
    AddDefine("DefineRandomHerdSet", kRMTokenDefineRandomHerdSet, kRMLong);
    AddDefine("HerdPerPlayer", kRMTokenHerdPerPlayer, kRMLong);
    AddDefine("HerdPerNeutral", kRMTokenHerdPerNeutral, kRMLong);
    AddDefine("RandomHerdPerPlayer", kRMTokenRandomHerdPerPlayer, kRMLong);
    AddDefine("RandomHerdPerNeutral", kRMTokenRandomHerdPerNeutral, kRMLong);
    AddDefine("ConvergentSampleSize", kRMTokenConvergentSampleSize, kRMFloat);
    AddDefine("ConvergentThreshold", kRMTokenConvergentThreshold, kRMFloat);
    AddDefine("MaxLoopCount", kRMTokenMaxLoopCount, kRMLong);
    AddDefine("MaxIterationsClumpGrowth", kRMTokenMaxIterationsClumpGrowth, kRMLong);
    AddDefine("FilterHeightMap", kRMTokenFilterHeightMap, kRMLong);
    AddDefine("TestingLandDistribution", kRMTokenTestingLandDistribution, kRMLong);
    AddDefine("TerrainRegion", kRMTokenTerrainRegion, kRMLong);
    AddDefine("TerrainChaos", kRMTokenTerrainChaos, kRMFloat);
    AddDefine("CliffTexture", kRMTokenCliffTexture, kRMLong);
    AddDefine("DeclareRandomMapTerrain", kRMTokenDeclareRandomMapTerrain, kRMLong);
    AddDefine("RandomMapTerrainRange", kRMTokenRandomMapTerrainRange, kRMLong);
    AddDefine("PlaceUnit", kRMTokenPlaceUnit, kRMFloat);
    AddDefine("PlaceWall", kRMTokenPlaceWall, kRMLong);
    AddDefine("PlaceWorldUnit", kRMTokenPlaceWorldUnit, kRMFloat);
    AddDefine("PlaceUnitInRing", kRMTokenPlaceUnitInRing, kRMFloat);
    AddDefine("PlaceWorldUnitInRing", kRMTokenPlaceWorldUnitInRing, kRMFloat);
    AddDefine("UseMapGenerator", kRMTokenUseMapGenerator, 0);
    AddDefine("StringTableID", kRMTokenStringTableID, 0);
    AddDefine("ShallowsElevation", kRMTokenShallowsElevation, kRMLong);
    AddDefine("ShallowsWidth", kRMTokenShallowsWidth, kRMLong);
    AddDefine("MaxShallowConnectionsPerPlayer", kRMTokenMaxShallowConnectionsPerPlayer, kRMLong);
    AddDefine("GenerateShallows", kRMTokenGenerateShallows, kRMLong);
    AddDefine("IsSpaceMap", kRMTokenIsSpaceMap, kRMLong);
    AddDefine("AvailableAnimals", kRMTokenAvailableAnimals, kRMLong);
    AddDefine("OuterPushFromMapCenter", kRMTokenOuterPushFromMapCenter, kRMLong);
    AddDefine("InnerPushFromMapCenter", kRMTokenInnerPushFromMapCenter, kRMLong);
    AddDefine("MinimumStartPositionToMapEdge", kRMTokenMinimumStartPositionToMapEdge, kRMLong);
    AddDefine("MapCharacteristics", kRMTokenMapCharacteristics, kRMLong);
}

// FUNCTION: DEFAULT 0x1000e703
// Fills the script constants: map types, booleans, map sizes, resource kinds, epochs, the game's
// start epoch, player count and map size, and every unit, terrain and cliff name
void InitializeMapTypes(EERandomMap* ioMap)
{
    UString theValue;
    unsigned long i;
    gMapTypes.clear();
    AddMapType("IslandMap", "1");
    AddMapType("WaterlessMap", "2");
    AddMapType("PlanetsMap", "4");
    AddMapType("EarthMap", "8");
    AddMapType("MarsMap", "16");
    AddMapType("true", "1");
    AddMapType("false", "0");
    AddMapType("Infinity", "0xFFFFFFFF");
    sprintf(theValue, "%ld", ioMap->mStartEpoch);
    AddMapType("$StartEpoch", theValue);
    sprintf(theValue, "%ld", ioMap->mPlayerCount);
    AddMapType("$PlayerCount", theValue);
    sprintf(theValue, "%ld", ioMap->mMapSize);
    AddMapType("$MapSize", theValue);
    sprintf(theValue, "%d", 0);
    AddMapType("TinyMap", theValue);
    sprintf(theValue, "%d", 1);
    AddMapType("SmallMap", theValue);
    sprintf(theValue, "%d", 2);
    AddMapType("MediumMap", theValue);
    sprintf(theValue, "%d", 3);
    AddMapType("LargeMap", theValue);
    sprintf(theValue, "%d", 4);
    AddMapType("HugeMap", theValue);
    sprintf(theValue, "%d", 5);
    AddMapType("GiganticMap", theValue);
    sprintf(theValue, "%d", 0);
    AddMapType("Stone", theValue);
    sprintf(theValue, "%d", 1);
    AddMapType("Gold", theValue);
    sprintf(theValue, "%d", 2);
    AddMapType("Tree", theValue);
    sprintf(theValue, "%d", 3);
    AddMapType("Berry", theValue);
    sprintf(theValue, "%d", 4);
    AddMapType("Animal", theValue);
    sprintf(theValue, "%d", 5);
    AddMapType("Fish", theValue);
    sprintf(theValue, "%d", 6);
    AddMapType("Steel", theValue);
    AddMapType("Iron", theValue);
    AddMapType("PaleoEpoch", "0");
    AddMapType("StoneEpoch", "1");
    AddMapType("CopperEpoch", "2");
    AddMapType("BronzeEpoch", "3");
    AddMapType("DarkEpoch", "4");
    AddMapType("MiddleEpoch", "5");
    AddMapType("RenaissanceEpoch", "6");
    AddMapType("ImperialEpoch", "7");
    AddMapType("IndustrialEpoch", "8");
    AddMapType("WW1Epoch", "9");
    AddMapType("WW2Epoch", "10");
    AddMapType("ModernEpoch", "11");
    AddMapType("InformationEpoch", "12");
    AddMapType("NanoEpoch", "13");
    AddMapType("SpaceEpoch", "14");
    for (i = 0; i < ioMap->mUnitNames.size(); i++) {
        sprintf(theValue, "%ld", i);
        AddMapType(ioMap->mUnitNames[i].mName, theValue);
    }
    for (i = 0; i < ioMap->mTerrainNames.size(); i++) {
        sprintf(theValue, "%ld", ioMap->mTerrainNames[i].mValue);
        AddMapType(ioMap->mTerrainNames[i].mName, theValue);
    }
    for (i = 0; i < ioMap->mCliffNames.size(); i++) {
        sprintf(theValue, "%ld", ioMap->mCliffNames[i].mValue);
        AddMapType(ioMap->mCliffNames[i].mName, theValue);
    }
}

// NEAR: frame layout differs (original keeps theLong spilled at [ebp-0x30], 0x1a0 frame, DefineForest temp between theQuote and theUnused); control flow and every case body verified against the dispatch emulation
// FUNCTION: DEFAULT 0x1000f361
// Parses one script line: applies an attribute to the map settings (inside an active #if branch) or
// handles #define, #if/#elif/#else/#endif and #include; comment lines are skipped
void ParseLine(EERandomMap* ioMap, const UString& inLine)
{
    std::vector<float> theFloats;
    std::vector<long> theLongs;
    std::vector<UString> theTokens;
    std::vector<UString> theExpanded;
    UString theSeparators(" \t\n,");
    UString theQuote("\"");
    UString theBrackets("()");
    UString theUnused;
    float theFloat = 0.0f;
    long theLong = 0;
    long theSecond = 0;
    float theSecondFloat;
    unsigned long theToken;
    long theType;
    unsigned long i;
    unsigned long j;
    unsigned long theLow;
    unsigned long theHigh;
    EERMResourceKind theKind;
    EERMResourceSlot theSlot;
    EERMSpacingRule theRule;
    EERMFeature theFeature;
    EERMWall theWall;
    EERMTerrainRegion theRegion;
    EERMTerrain theTerrain;
    inLine.NestedTokenize(theSeparators, theBrackets, theTokens);
    if (theTokens.size() < 1 || theTokens[0].Find("//", 0) != theTokens[0].GetLength())
        return;
    ExpandMapTypes(theTokens, theExpanded);
    theToken = GetAttributeToken(theExpanded[0]);
    theType = GetAttributeType(theExpanded[0]);
    if (theToken >= kRMTokenMaxIntElevation && theToken != kRMTokenUseMapGenerator && theToken != kRMTokenStringTableID
        && (gIfStack.size() == 0 || gIfStack.back() == 1)) {
        if (theType == kRMLong) {
            ParseLongList(ioMap, theExpanded[1], theLongs);
            if (theLongs.size() >= 1) {
                theLong = theLongs[0];
                if (theLongs.size() >= 2)
                    theSecond = theLongs[1];
            }
        } else {
            ParseFloatList(ioMap, theExpanded[1], theFloats);
            if (theFloats.size() >= 1) {
                theFloat = theFloats[0];
                if (theFloats.size() >= 2)
                    theSecondFloat = theFloats[1];
            }
        }
        if (theToken > kRMFirstCustomToken) {
            if (gAttributeHandler)
                gAttributeHandler(ioMap, theToken, theType, theLongs, theFloats);
        } else switch (theToken) {
    case kRMTokenMaxIntElevation:  // MaxIntElevation
        ioMap->mMaxIntElevation = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMinIntElevation:  // MinIntElevation
        ioMap->mMinIntElevation = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenInitialElevation:  // InitialElevation
        ioMap->mInitialElevation = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenFlatElevation:  // FlatElevation
        ioMap->mFlatElevation = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenElevationScale:  // ElevationScale
        ioMap->mElevationScale = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenHeightMapChaos:  // HeightMapChaos
        ioMap->mHeightMapChaos = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenHeightMapSmoothness:  // HeightMapSmoothness
        ioMap->mHeightMapSmoothness = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPercentLand:  // PercentLand
        ioMap->mPercentLand = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenLandElevationThreshold:  // LandElevationThreshold
        ioMap->mLandElevationThreshold = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenWaterBorder:  // WaterBorder
        ioMap->mWaterBorder = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenRiverWidth:  // RiverWidth
        ioMap->mRiverWidth = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenCoastalToDeeperWaterPercentage:  // CoastalToDeeperWaterPercentage
        ioMap->mCoastalToDeeperWaterPercentage = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenTeamGrowth:  // TeamGrowth
        ioMap->mTeamGrowth = theLong > 0;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenShallowsWidth:  // ShallowsWidth
        ioMap->mShallowsWidth = theLong;
        break;
    case kRMTokenMaxShallowConnectionsPerPlayer:  // MaxShallowConnectionsPerPlayer
        ioMap->mMaxShallowConnectionsPerPlayer = theLong;
        break;
    case kRMTokenGenerateShallows:  // GenerateShallows
        ioMap->mGenerateShallows = theLong == 1;
        break;
    case kRMTokenLandfillPercentage:  // LandfillPercentage
        ioMap->mLandfillPercentage = theFloat;
        break;
    case kRMTokenIsSpaceMap:  // IsSpaceMap
        ioMap->mIsSpaceMap = theLong == 1;
        break;
    case kRMTokenNumMoons:  // NumMoons
        ioMap->mNumMoons = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMoonSize:  // MoonSize
        ioMap->mMoonSize = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMoonResources:  // MoonResources
        ioMap->mMoonResources = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlayerInnerRadius:  // PlayerInnerRadius
        ioMap->mPlayerInnerRadius = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlayerOuterRadius:  // PlayerOuterRadius
        ioMap->mPlayerOuterRadius = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlayerPercentFlat:  // PlayerPercentFlat
        ioMap->mPlayerPercentFlat = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlayerTreePercentage:  // PlayerTreePercentage
        ioMap->mPlayerTreePercentage = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlayerFlatChaos:  // PlayerFlatChaos
        ioMap->mPlayerFlatChaos = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlayerFlatClumps:  // PlayerFlatClumps
        ioMap->mPlayerFlatClumps = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlayerLandChaos:  // PlayerLandChaos
        ioMap->mPlayerLandChaos = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlayerLandClumps:  // PlayerLandClumps
        ioMap->mPlayerLandClumps = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMaxAngleBetweenTeamMembers:  // MaxAngleBetweenTeamMembers
        ioMap->mMaxAngleBetweenTeamMembers = theFloat * 0.017453292f;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenOuterPushFromMapCenter:  // OuterPushFromMapCenter
        ioMap->mOuterPushFromMapCenter = theLong;
        break;
    case kRMTokenInnerPushFromMapCenter:  // InnerPushFromMapCenter
        ioMap->mInnerPushFromMapCenter = theLong;
        break;
    case kRMTokenMinimumStartPositionToMapEdge:  // MinimumStartPositionToMapEdge
        ioMap->mMinimumStartPositionToMapEdge = theLong;
        break;
    case kRMTokenNeutralInnerRadius:  // NeutralInnerRadius
        ioMap->mNeutralInnerRadius = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenNeutralOuterRadius:  // NeutralOuterRadius
        ioMap->mNeutralOuterRadius = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenNumOuterNeutrals:  // NumOuterNeutrals
        ioMap->mNumOuterNeutrals = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenOuterNeutralPercentLand:  // OuterNeutralPercentLand
        ioMap->mOuterNeutralPercentLand = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenOuterNeutralPercentFlat:  // OuterNeutralPercentFlat
        ioMap->mOuterNeutralPercentFlat = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenOuterNeutralTreePercentage:  // OuterNeutralTreePercentage
        ioMap->mOuterNeutralTreePercentage = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenOuterNeutralLandChaos:  // OuterNeutralLandChaos
        ioMap->mOuterNeutralLandChaos = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenOuterNeutralLandClumps:  // OuterNeutralLandClumps
        ioMap->mOuterNeutralLandClumps = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenOuterNeutralFlatChaos:  // OuterNeutralFlatChaos
        ioMap->mOuterNeutralFlatChaos = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenOuterNeutralFlatClumps:  // OuterNeutralFlatClumps
        ioMap->mOuterNeutralFlatClumps = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenNumInnerNeutrals:  // NumInnerNeutrals
        ioMap->mNumInnerNeutrals = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenInnerNeutralPercentLand:  // InnerNeutralPercentLand
        ioMap->mInnerNeutralPercentLand = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenInnerNeutralPercentFlat:  // InnerNeutralPercentFlat
        ioMap->mInnerNeutralPercentFlat = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenInnerNeutralTreePercentage:  // InnerNeutralTreePercentage
        ioMap->mInnerNeutralTreePercentage = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenInnerNeutralLandChaos:  // InnerNeutralLandChaos
        ioMap->mInnerNeutralLandChaos = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenInnerNeutralLandClumps:  // InnerNeutralLandClumps
        ioMap->mInnerNeutralLandClumps = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenInnerNeutralFlatChaos:  // InnerNeutralFlatChaos
        ioMap->mInnerNeutralFlatChaos = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenInnerNeutralFlatClumps:  // InnerNeutralFlatClumps
        ioMap->mInnerNeutralFlatClumps = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenForestFreeRadius:  // ForestFreeRadius
        ioMap->mForestFreeRadius = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenForestsPerPlayer:  // ForestsPerPlayer
        ioMap->mForestsPerPlayer = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenForestChaosLevel:  // ForestChaosLevel
        ioMap->mForestChaosLevel = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMaxClumpsPerForest:  // MaxClumpsPerForest
        ioMap->mMaxClumpsPerForest = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMaxTreeLoopCount:  // MaxTreeLoopCount
        ioMap->mMaxTreeLoopCount = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMaximumTreesPerClump:  // MaximumTreesPerClump
        ioMap->mMaximumTreesPerClump = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenDefineForest:  // DefineForest
        if (theLongs.size() > 2) {
            ioMap->mForests.push_back(EERMForest());
            ioMap->mForests.back().mId = theLongs[0];
            ioMap->mForests.back().mTerrainTexture = theLongs[1];
            for (i = 2; i < theLongs.size(); i++)
                ioMap->mForests.back().mTreeTypes.push_back(theLongs[i]);
        }
        break;
    case kRMTokenAvailableForests:  // AvailableForests
        ioMap->mTreeTypes.clear();
        for (i = 0; i < theLongs.size(); i++)
            ioMap->mTreeTypes.push_back(theLongs[i]);
        break;
    case kRMTokenResourcePerPlayer:  // ResourcePerPlayer
        if (theLong < 7 && theSecond >= 0)
            ioMap->mResourcePerPlayer[theLong] = theSecond;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenResourcePerNeutralLand:  // ResourcePerNeutralLand
        if (theLong < 7 && theSecond >= 0)
            ioMap->mResourcePerNeutralLand[theLong] = theSecond;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMaxResourceElevation:  // MaxResourceElevation
        ioMap->mMaxResourceElevation = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenResourceToEdgeDistance:  // ResourceToEdgeDistance
        ioMap->mResourceToEdgeDistance = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenResourceToWaterDistance:  // ResourceToWaterDistance
        ioMap->mResourceToWaterDistance = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenAvailableAnimals:  // AvailableAnimals
        ioMap->mAvailableAnimals.clear();
        for (i = 0; i < theLongs.size(); i++)
            ioMap->mAvailableAnimals.push_back(theLongs[i]);
        break;
    case kRMTokenResourcePlacementLimit:  // ResourcePlacementLimit
        if (theLongs.size() == 3) {
            ioMap->mKindSpacing[theLongs[0]][0] = theLongs[1] * theLongs[1];
            ioMap->mKindSpacing[theLongs[0]][1] = theLongs[2] * theLongs[2];
        }
        break;
    case kRMTokenDefineHerd:  // DefineHerd
        if (theLongs.size() == 5) {
            theKind.mId = theLongs[0];
            theKind.mUnitType = theLongs[1];
            theKind.mArea = theLongs[2];
            theKind.mMinimum = theLongs[3];
            theKind.mMaximum = theLongs[4];
            ioMap->mResourceKinds.push_back(theKind);
        }
        break;
    case kRMTokenDefineRandomHerdSet:  // DefineRandomHerdSet
        ioMap->mResourceKindIds.clear();
        for (i = 0; i < theLongs.size(); i++)
            ioMap->mResourceKindIds.push_back(theLongs[i]);
        break;
    case kRMTokenHerdPerPlayer:  // HerdPerPlayer
        if (theLongs.size() == 2) {
            theSlot.mId = theLongs[0];
            theSlot.mPerPlayer = true;
            theSlot.mRandomKind = false;
            for (i = 0; i < theLongs[1] && theLongs[1] > 0; i++)
                ioMap->mResourceSlots.push_back(theSlot);
        }
        break;
    case kRMTokenHerdPerNeutral:  // HerdPerNeutral
        if (theLongs.size() == 2) {
            theSlot.mId = theLongs[0];
            theSlot.mPerPlayer = false;
            theSlot.mRandomKind = false;
            for (i = 0; i < theLongs[1] && theLongs[1] > 0; i++)
                ioMap->mResourceSlots.push_back(theSlot);
        }
        break;
    case kRMTokenRandomHerdPerPlayer:  // RandomHerdPerPlayer
        if (theLongs.size() == 1) {
            theSlot.mId = 0;
            theSlot.mPerPlayer = true;
            theSlot.mRandomKind = true;
            for (i = 0; i < theLongs[0] && theLongs[0] > 0; i++)
                ioMap->mResourceSlots.push_back(theSlot);
        }
        break;
    case kRMTokenRandomHerdPerNeutral:  // RandomHerdPerNeutral
        if (theLongs.size() == 1) {
            theSlot.mId = 0;
            theSlot.mPerPlayer = false;
            theSlot.mRandomKind = true;
            for (i = 0; i < theLongs[0] && theLongs[0] > 0; i++)
                ioMap->mResourceSlots.push_back(theSlot);
        }
        break;
    case kRMTokenMaxTreeElevation:  // MaxTreeElevation
        ioMap->mMaxTreeElevation = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenResourceSeperation:  // ResourceSeperation
        ioMap->mResourceSeperation = theFloat;
        break;
    case kRMTokenResourceTerrainTexture:  // ResourceTerrainTexture
        if (theLongs.size() == 2 && theLongs[0] < 7)
            ioMap->mResourceTerrainTexture[theLongs[0]] = theLongs[1];
        break;
    case kRMTokenPlaceResourceInRing:  // PlaceResourceInRing
        if (theLongs.size() == 3) {
            theRule.mKind = theLongs[0];
            if ((unsigned long)theRule.mKind < kRMObjectCount) {
                theRule.mMinimum = theLongs[1];
                theRule.mMaximum = theLongs[2];
                ioMap->mSpacingRules.push_back(theRule);
            }
        }
        break;
    case kRMTokenPlaceUnit:  // PlaceUnit
        if (theFloats.size() >= 3) {
            theFeature.mUnitType = (long)theFloats[0];
            theFeature.mPosition.mX = theFloats[1];
            theFeature.mPosition.mY = theFloats[2];
            theFeature.mIsWorldUnit = false;
            theFeature.mInRing = false;
            theFeature.mIsHerd = false;
            if (theFloats.size() == 4)
                theFeature.mAngle = theFloats[3] * 0.017453292f;
            else
                theFeature.mAngle = 3.1415927f;
            ioMap->mFeatures.push_back(theFeature);
        }
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlaceWall:  // PlaceWall
        if (theLongs.size() == 5) {
            theWall.mUnitType = theLongs[0];
            theWall.mStartX = theLongs[1];
            theWall.mStartY = theLongs[2];
            theWall.mEndX = theLongs[3];
            theWall.mEndY = theLongs[4];
            ioMap->mWalls.push_back(theWall);
        }
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlaceWorldUnit:  // PlaceWorldUnit
        if (theFloats.size() >= 3) {
            theFeature.mUnitType = (long)theFloats[0];
            theFeature.mPosition.mX = theFloats[1];
            theFeature.mPosition.mY = theFloats[2];
            theFeature.mIsWorldUnit = true;
            theFeature.mInRing = false;
            theFeature.mIsHerd = false;
            if (theFloats.size() == 4)
                theFeature.mAngle = theFloats[3] * 0.017453292f;
            else
                theFeature.mAngle = 3.1415927f;
            ioMap->mFeatures.push_back(theFeature);
        }
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlaceUnitInRing:  // PlaceUnitInRing
        if (theFloats.size() >= 3) {
            theFeature.mUnitType = (long)theFloats[0];
            theFeature.mPosition.mX = theFloats[1];
            theFeature.mPosition.mY = theFloats[2];
            theFeature.mIsWorldUnit = false;
            theFeature.mInRing = true;
            theFeature.mIsHerd = false;
            if (theFloats.size() == 4)
                theFeature.mAngle = theFloats[3] * 0.017453292f;
            else
                theFeature.mAngle = 3.1415927f;
            ioMap->mFeatures.push_back(theFeature);
        }
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenPlaceWorldUnitInRing:  // PlaceWorldUnitInRing
        if (theFloats.size() >= 3) {
            theFeature.mUnitType = (long)theFloats[0];
            theFeature.mPosition.mX = theFloats[1];
            theFeature.mPosition.mY = theFloats[2];
            theFeature.mIsWorldUnit = true;
            theFeature.mInRing = true;
            theFeature.mIsHerd = false;
            if (theFloats.size() == 4)
                theFeature.mAngle = theFloats[3] * 0.017453292f;
            else
                theFeature.mAngle = 3.1415927f;
            ioMap->mFeatures.push_back(theFeature);
        }
        RMTrace(theExpanded[0]);
        // no break: falls into ShallowsElevation
    case kRMTokenShallowsElevation:  // ShallowsElevation
        ioMap->mShallowsElevation = theLong;
        break;
    case kRMTokenTerrainRegion:  // TerrainRegion
        if (theLongs.size() == 3) {
            theRegion.mFromPercent = theLongs[0];
            theRegion.mToPercent = theLongs[1];
        }
        RMTrace(theExpanded[0], theLongs[0], theLongs[1], theLongs[2]);
        for (i = 0; i < ioMap->mTerrains.size(); i++)
            if (theLongs[2] == ioMap->mTerrains[i].mId) {
                theRegion.mTerrain = i;
                ioMap->mTerrainRegions.push_back(theRegion);
                break;
            }
        if (i >= ioMap->mTerrains.size())
            RMTrace(theExpanded[0]);
        break;
    case kRMTokenTerrainChaos:  // TerrainChaos
        ioMap->mTerrainChaos = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenCliffTexture:  // CliffTexture
        ioMap->mCliffTexture = theLong;
        break;
    case kRMTokenDeclareRandomMapTerrain:  // DeclareRandomMapTerrain
        if (theLongs.size() == 2) {
            for (i = 0; i < ioMap->mTerrains.size(); i++)
                if (ioMap->mTerrains[i].mId == theLong)
                    break;
            if (i == ioMap->mTerrains.size()) {
                theTerrain.mId = theLong;
                for (j = 0; j < 31; j++)
                    theTerrain.mTextures[j] = theSecond;
                ioMap->mTerrains.push_back(theTerrain);
            }
        }
        break;
    case kRMTokenRandomMapTerrainRange:  // RandomMapTerrainRange
        if (theLongs.size() == 4) {
            for (i = 0; i < ioMap->mTerrains.size(); i++)
                if (ioMap->mTerrains[i].mId == theLongs[0]) {
                    theLow = theLongs[1] + 10;
                    theHigh = theLongs[2] + 10;
                    if (theLow <= 30 && theHigh <= 30 && theLow <= theHigh)
                        for (j = theLow; j <= theHigh; j++)
                            ioMap->mTerrains[i].mTextures[j] = theLongs[3];
                    break;
                }
        }
        break;
    case kRMTokenConvergentSampleSize:  // ConvergentSampleSize
        ioMap->mConvergentSampleSize = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenConvergentThreshold:  // ConvergentThreshold
        ioMap->mConvergentThreshold = theFloat;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMaxLoopCount:  // MaxLoopCount
        ioMap->mMaxLoopCount = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMaxIterationsClumpGrowth:  // MaxIterationsClumpGrowth
        ioMap->mMaxIterationsClumpGrowth = theLong;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenMapCharacteristics:  // MapCharacteristics
        ioMap->mMapCharacteristics = 0;
        for (i = 0; i < theLongs.size(); i++)
            ioMap->mMapCharacteristics |= theLongs[i];
        break;
    case kRMTokenFilterHeightMap:  // FilterHeightMap
        ioMap->mFilterHeightMap = theLong > 0;
        RMTrace(theExpanded[0]);
        break;
    case kRMTokenTestingLandDistribution:  // TestingLandDistribution
        ioMap->mTestingLandDistribution = theLong > 0;
        RMTrace(theExpanded[0]);
        break;
    default:
        RMTrace(theExpanded[0]);
        break;
    }
    } else {
        switch (theToken) {
        case kRMTokenDefine:  // #define
            if (gIfStack.size() == 0 || gIfStack.back() == 1) {
                theExpanded[1].NestedTokenize(theSeparators, theBrackets, theTokens);
                ExpandMapTypes(theTokens, theExpanded);
                // Fixed: a one-token #define (a flag) left theExpanded[1] past the end (the original read a destroyed
                // element; libc++ frees it): its value is empty
                AddMapType(theTokens[0], theExpanded.size() > 1 ? theExpanded[1] : UString(""));
            }
            break;
        case kRMTokenIf:  // #if
            if (gIfStack.size() != 0 && gIfStack.back() == 2)
                gIfStack.push_back(2);
            else if (gIfStack.size() != 0 && gIfStack.back() == 0)
                gIfStack.push_back(2);
            else if (theExpanded.size() > 1 && EvaluateCondition(ioMap, theExpanded[1]))   // Fixed: a bare #if read past the end
                gIfStack.push_back(1);
            else
                gIfStack.push_back(0);
            break;
        case kRMTokenElif:  // #elif
            if (gIfStack.size() != 0 && gIfStack.back() != 2) {   // Fixed: an unmatched #elif/#else/#endif used an empty stack
                if (gIfStack.back() == 0) {
                    if (theExpanded.size() > 1 && EvaluateCondition(ioMap, theExpanded[1]))
                        gIfStack[gIfStack.size() - 1] = 1;
                } else
                    gIfStack[gIfStack.size() - 1] = 2;
            }
            break;
        case kRMTokenElse:  // #else
            if (gIfStack.size() != 0 && gIfStack.back() != 2) {
                if (gIfStack.back() == 0)
                    gIfStack[gIfStack.size() - 1] = 1;
                else
                    gIfStack[gIfStack.size() - 1] = 2;
            }
            break;
        case kRMTokenEndif:  // #endif
            if (gIfStack.size() != 0)
                gIfStack.pop_back();
            break;
        case kRMTokenInclude:  // #include
            if (gIfStack.size() == 0 || gIfStack.back() == 1) {
                inLine.Tokenize(theQuote, theTokens);
                if (theTokens.size() > 1)   // Fixed: an #include without a quoted name read past the end
                    ReadScript(ioMap, theTokens[1]);
            }
            break;
        }
    }
}
