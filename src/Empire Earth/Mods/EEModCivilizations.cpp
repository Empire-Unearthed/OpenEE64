// EEModCivilizations: what a civilization is to the mods, its tags, and the traits they give it (new unit, not in the
// original game; ee/EEModCivilizations.h).
#include <windows.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/UResourceFile.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GETextureLayers.h"
#include "platform/PlatString.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEEvent.h"
#include "ee/EEButtonObject.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicObject.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEUnitUtilities.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EmpireEarth.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModEvents.h"
#include "ee/EEModManager.h"
#include "ee/EEModPlayers.h"
#include "ee/EEModData.h"
#include "ee/EETechTreeTechID.h"

#include "EEModBlockData.h"
#include "EEModDatabase.h"

// (Scenario Manager/EEEvent.cpp: the effects of kind 19 and 2)
long ConvertEventUnits(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEComplexUnit* inUnit);
long ApplyEventAttribute(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer);
// (Data Pre-Loading Thread/EEGraphicObject.cpp: a graphic's textures' depth and the mip levels dropped)
extern unsigned long& gTexturePixelDepth;
extern EE_DATA unsigned long& gTextureMipLevelsToDrop;

// A trait a mod declared
struct EEModTrait {
    std::string mModID;
    std::string mName;
    std::vector<std::pair<long, long> > mReplacements;     // the unit classes: the old, the new
    std::vector<EEModLook> mLooks;
    std::vector<EEModTextureLayer> mLayers;
    std::vector<EEModRetexture> mRetextures;
    std::vector<std::string> mTags;                         // the tags that give it (EEModTagKey)
    bool mIsTagOwn;                                         // a tag's own trait (ee.civilization_tag)
};

// A tag a mod gives a premade civilization
struct EEModPremadeTag {
    std::string mModID;
    std::string mPremade;                                   // the premade's file name (EEModTagKey)
    std::string mTag;
};

// A unit the player has replaced, and the data its technology has for the player
struct EEModReplacedUnit {
    long mFrom;
    long mTo;
    RTSTechTreeNodeData* mData;                             // this unit's; NULL where the technology was not found
    std::vector<RTSTechTreeNodeData*> mUpgrades;            // the upgrades' that make the old unit, named for the new
};

// A player's civilization as the mods have it
struct EEModPlayerCivilization {
    std::vector<std::string> mFileTags;                     // a made civilization's file's (its message)
    std::vector<std::string> mOwnTags;                      // a handler's (p:add_tag)
    std::vector<std::string> mGivenTraits;                  // a handler's (p:give_trait)
    std::vector<std::pair<long, long> > mGivenReplacements; // a handler's (p:replace_unit)
    std::vector<EEModReplacedUnit> mReplaced;
    std::vector<std::pair<long, EEModTextureLayer> > mLayerChoices;   // a handler's (p:texture_layer): kLayerLaid / Hidden
};

// A texture layer, a retexture, every player has (ee.texture_layer, ee.retexture), with the mod that declared it
struct EEModEveryoneLayer {
    std::string mModID;
    EEModTextureLayer mLayer;
};
struct EEModEveryoneRetexture {
    std::string mModID;
    EEModRetexture mRetexture;
};
static std::vector<EEModEveryoneLayer> sLayers;
static std::vector<EEModEveryoneRetexture> sRetextures;

static std::vector<EEModTrait> sTraits;
static std::vector<EEModPremadeTag> sPremadeTags;
static std::map<long, EEModPlayerCivilization> sPlayers;
// The buttons of the replacing units, each the new unit's picture at the old one's place (by the two buttons); they
// stay for the session, as the button table's do
static std::map<std::pair<EEButtonObject*, EEButtonObject*>, EEButtonObject*> sButtons;
// The game's players' state a saved game's took the place of as it loaded, until the load is done: the technologies
// of the game that ends with it may hold its data until then (EEModKeepSavedCivilizations)
static std::map<long, EEModPlayerCivilization> sEnded;

std::string EEModTagKey(const std::string& inTag)
{
    std::string theKey;
    for (size_t i = 0; i < inTag.size(); i++) {
        char theChar = inTag[i];
        if (theChar == ' ')
            theChar = '_';
        else if (theChar >= 'A' && theChar <= 'Z')
            theChar = (char)(theChar - 'A' + 'a');
        theKey += theChar;
    }
    return theKey;
}

static bool EEModHasText(const std::vector<std::string>& inList, const std::string& inText)
{
    for (size_t i = 0; i < inList.size(); i++) {
        if (inList[i] == inText)
            return true;
    }
    return false;
}

// The tag added to the list when it has no tag of that key
static void EEModAddTag(std::vector<std::string>& ioTags, const std::string& inTag)
{
    std::string theKey = EEModTagKey(inTag);
    for (size_t i = 0; i < ioTags.size(); i++) {
        if (EEModTagKey(ioTags[i]) == theKey)
            return;
    }
    ioTags.push_back(inTag);
}

// A trait's key, as a player's given traits name it (saved with the game): its mod's id and its name, two mods' traits
// of the same name two traits
static std::string EEModTraitKey(const EEModTrait& inTrait)
{
    return inTrait.mModID + "/" + EEModTagKey(inTrait.mName);
}

// The trait of that name the mod inModID declared -> NULL when it has none
static EEModTrait* EEModFindTrait(const std::string& inModID, const std::string& inName)
{
    for (size_t i = 0; i < sTraits.size(); i++) {
        if (sTraits[i].mModID == inModID && EEModTagKey(sTraits[i].mName) == EEModTagKey(inName))
            return &sTraits[i];
    }
    return NULL;
}

// The trait of that name a handler of the mod inModID names: the mod's own, else the one another mod declared -> NULL
// and why when there is none, or several other mods declared one
static EEModTrait* EEModFindNamedTrait(const std::string& inModID, const std::string& inName, std::string& outWhy)
{
    EEModTrait* theTrait = EEModFindTrait(inModID, inName);
    for (size_t i = 0; i < sTraits.size() && theTrait == NULL; i++) {
        if (EEModTagKey(sTraits[i].mName) != EEModTagKey(inName))
            continue;
        for (size_t k = i + 1; k < sTraits.size(); k++) {
            if (EEModTagKey(sTraits[k].mName) == EEModTagKey(inName)) {
                outWhy = "mods " + sTraits[i].mModID + " and " + sTraits[k].mModID + " each declare a trait of that name";
                return NULL;
            }
        }
        theTrait = &sTraits[i];
    }
    if (theTrait == NULL)
        outWhy = "no trait of that name";
    return theTrait;
}

// ---- what the scripts declare

void EEModAddPremadeTag(const std::string& inModID, const std::string& inPremade, const std::string& inTag)
{
    EEModPremadeTag theTag = {inModID, EEModTagKey(inPremade), inTag};
    sPremadeTags.push_back(theTag);
}

// Why the trait cannot replace that unit -> empty when it can
static std::string EEModWhyNoReplacement(const std::vector<std::pair<long, long> >& inReplacements, long inFrom,
                                         long inTo)
{
    if (inFrom == inTo)
        return "a unit replaced by itself";
    for (size_t i = 0; i < inReplacements.size(); i++) {
        if (inReplacements[i].first == inFrom)
            return "a unit the trait replaces already";
    }
    return std::string();
}

// Why the trait cannot give that look -> empty when it can
static std::string EEModWhyNoLook(const EEModLook& inLook)
{
    if (inLook.mGraphic < 0 && inLook.mUnit == inLook.mLook)
        return "a unit drawn as itself";
    if (inLook.mFrom >= 0 && inLook.mTo >= 0 && EEEpochFrom(inLook.mTo) < EEEpochFrom(inLook.mFrom))
        return "a look's to is an age before its from";
    return std::string();
}

bool EEModDeclareTrait(const std::string& inModID, const std::string& inName,
                       const std::vector<std::pair<long, long> >& inReplacements, const std::vector<EEModLook>& inLooks,
                       const std::vector<std::string>& inTags, std::string& outWhy)
{
    if (EEModFindTrait(inModID, inName) != NULL) {
        outWhy = "the mod declares a trait of that name already";
        return false;
    }
    EEModTrait theTrait;
    theTrait.mModID = inModID;
    theTrait.mName = inName;
    theTrait.mIsTagOwn = false;
    for (size_t i = 0; i < inReplacements.size(); i++) {
        outWhy = EEModWhyNoReplacement(theTrait.mReplacements, inReplacements[i].first, inReplacements[i].second);
        if (!outWhy.empty())
            return false;
        theTrait.mReplacements.push_back(inReplacements[i]);
    }
    for (size_t i = 0; i < inLooks.size(); i++) {
        outWhy = EEModWhyNoLook(inLooks[i]);
        if (!outWhy.empty())
            return false;
    }
    theTrait.mLooks = inLooks;
    for (size_t i = 0; i < inTags.size(); i++)
        theTrait.mTags.push_back(EEModTagKey(inTags[i]));
    sTraits.push_back(theTrait);
    return true;
}

std::string EEModTagTrait(const std::string& inModID, const std::string& inTag)
{
    std::string theKey = EEModTagKey(inTag);
    for (size_t i = 0; i < sTraits.size(); i++) {
        if (sTraits[i].mIsTagOwn && sTraits[i].mModID == inModID && sTraits[i].mTags[0] == theKey)
            return sTraits[i].mName;
    }
    EEModTrait theTrait;
    theTrait.mModID = inModID;
    theTrait.mName = "tag " + theKey + " of " + inModID;
    theTrait.mTags.push_back(theKey);
    theTrait.mIsTagOwn = true;
    sTraits.push_back(theTrait);
    return theTrait.mName;
}

bool EEModAddTraitReplacement(const std::string& inModID, const std::string& inName, long inFrom, long inTo,
                              std::string& outWhy)
{
    EEModTrait* theTrait = EEModFindTrait(inModID, inName);
    if (theTrait == NULL) {
        outWhy = "no trait of that name";
        return false;
    }
    outWhy = EEModWhyNoReplacement(theTrait->mReplacements, inFrom, inTo);
    if (!outWhy.empty())
        return false;
    theTrait->mReplacements.push_back(std::make_pair(inFrom, inTo));
    return true;
}

bool EEModAddTraitLook(const std::string& inModID, const std::string& inName, const EEModLook& inLook,
                       std::string& outWhy)
{
    EEModTrait* theTrait = EEModFindTrait(inModID, inName);
    if (theTrait == NULL) {
        outWhy = "no trait of that name";
        return false;
    }
    outWhy = EEModWhyNoLook(inLook);
    if (!outWhy.empty())
        return false;
    theTrait->mLooks.push_back(inLook);
    return true;
}

// Why the texture layer cannot be -> empty when it can
static std::string EEModWhyNoTextureLayer(const EEModTextureLayer& inLayer)
{
    if (inLayer.mLayer.empty() || inLayer.mLayer.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                                                    "0123456789_-") != std::string::npos)
        return "a layer is named by its folder (Data\\Layers\\<name>): letters, digits, '_' and '-'";
    if (inLayer.mMode != kTextureLayerRecolor && inLayer.mMode != kTextureLayerMultiply &&
        inLayer.mMode != kTextureLayerPaint && inLayer.mMode != kTextureLayerScale &&
        inLayer.mMode != kTextureLayerTone)
        return "a layer is laid by recolor, multiply, paint, scale or tone";
    if ((inLayer.mMode == kTextureLayerRecolor || inLayer.mMode == kTextureLayerScale ||
         inLayer.mMode == kTextureLayerTone) && !inLayer.mHasColor)
        return "a layer laid by recolor, scale or tone has a colour";
    if (inLayer.mFrom >= 0 && inLayer.mTo >= 0 && EEEpochFrom(inLayer.mTo) < EEEpochFrom(inLayer.mFrom))
        return "a layer's to is an age before its from";
    return std::string();
}

// Why the retexture cannot be -> empty when it can
static std::string EEModWhyNoRetexture(const EEModRetexture& inRetexture)
{
    if (inRetexture.mTexture.empty() || inRetexture.mTexture.find('|') != std::string::npos)
        return "a retexture names a texture (\"textures\\\\name\"), without a '|'";
    if (inRetexture.mFrom >= 0 && inRetexture.mTo >= 0 && EEEpochFrom(inRetexture.mTo) < EEEpochFrom(inRetexture.mFrom))
        return "a retexture's to is an age before its from";
    return std::string();
}

bool EEModAddTraitTextureLayer(const std::string& inModID, const std::string& inName, const EEModTextureLayer& inLayer,
                               std::string& outWhy)
{
    EEModTrait* theTrait = EEModFindTrait(inModID, inName);
    outWhy = theTrait == NULL ? "no trait of that name" : EEModWhyNoTextureLayer(inLayer);
    if (!outWhy.empty())
        return false;
    theTrait->mLayers.push_back(inLayer);
    return true;
}

bool EEModAddTraitRetexture(const std::string& inModID, const std::string& inName, const EEModRetexture& inRetexture,
                            std::string& outWhy)
{
    EEModTrait* theTrait = EEModFindTrait(inModID, inName);
    outWhy = theTrait == NULL ? "no trait of that name" : EEModWhyNoRetexture(inRetexture);
    if (!outWhy.empty())
        return false;
    theTrait->mRetextures.push_back(inRetexture);
    return true;
}

bool EEModAddTextureLayer(const std::string& inModID, const EEModTextureLayer& inLayer, std::string& outWhy)
{
    outWhy = EEModWhyNoTextureLayer(inLayer);
    if (!outWhy.empty())
        return false;
    EEModEveryoneLayer theLayer = {inModID, inLayer};
    sLayers.push_back(theLayer);
    return true;
}

bool EEModAddRetexture(const std::string& inModID, const EEModRetexture& inRetexture, std::string& outWhy)
{
    outWhy = EEModWhyNoRetexture(inRetexture);
    if (!outWhy.empty())
        return false;
    EEModEveryoneRetexture theRetexture = {inModID, inRetexture};
    sRetextures.push_back(theRetexture);
    return true;
}

// Whether a mod gives a texture layer or a retexture to anyone (the players' textures are then looked at)
static bool EEModHasTextureLooks()
{
    if (!sLayers.empty() || !sRetextures.empty())
        return true;
    for (size_t i = 0; i < sTraits.size(); i++) {
        if (!sTraits[i].mLayers.empty() || !sTraits[i].mRetextures.empty())
            return true;
    }
    return false;
}

static void EEModForgetLayeredTextures();

bool EEModUsesCivilizationTags()
{
    return !sTraits.empty() || !sPremadeTags.empty();
}

// What the mod declared dropped (every mod's when inModID is NULL)
static void EEModDropCivilizationsOf(const std::string* inModID)
{
    size_t theKept = 0;
    for (size_t i = 0; i < sTraits.size(); i++) {
        if (inModID == NULL || sTraits[i].mModID == *inModID)
            continue;
        sTraits[theKept++] = sTraits[i];
    }
    sTraits.resize(theKept);
    theKept = 0;
    for (size_t i = 0; i < sPremadeTags.size(); i++) {
        if (inModID == NULL || sPremadeTags[i].mModID == *inModID)
            continue;
        sPremadeTags[theKept++] = sPremadeTags[i];
    }
    sPremadeTags.resize(theKept);
    theKept = 0;
    for (size_t i = 0; i < sLayers.size(); i++) {
        if (inModID == NULL || sLayers[i].mModID == *inModID)
            continue;
        sLayers[theKept++] = sLayers[i];
    }
    sLayers.resize(theKept);
    theKept = 0;
    for (size_t i = 0; i < sRetextures.size(); i++) {
        if (inModID == NULL || sRetextures[i].mModID == *inModID)
            continue;
        sRetextures[theKept++] = sRetextures[i];
    }
    sRetextures.resize(theKept);
    // (the textures laid with the mods' layers go with them: the next mods' files may differ)
    EEModForgetLayeredTextures();
}

void EEModDropCivilizations(const std::string& inModID)
{
    EEModDropCivilizationsOf(&inModID);
    EEModDropCivilizationCategories(inModID);
    EEModDropCivilizationDeclarations(inModID);
}

void EEModDropScriptCivilizations()
{
    EEModDropCivilizationsOf(NULL);
    EEModDropScriptCivilizationCategories();
    EEModDropScriptCivilizationDeclarations();
}

// ---- a game's players

void EEModGetPremadeTags(const std::string& inPremade, std::vector<std::string>& outTags)
{
    outTags.clear();
    EEModAddTag(outTags, inPremade);
    std::string theKey = EEModTagKey(inPremade);
    for (size_t i = 0; i < sPremadeTags.size(); i++) {
        if (sPremadeTags[i].mPremade == theKey)
            EEModAddTag(outTags, sPremadeTags[i].mTag);
    }
}

bool EEModGetPlayerTags(long inPlayer, std::vector<std::string>& outTags)
{
    outTags.clear();
    if (EEModFindPlayer(inPlayer) == NULL)
        return false;
    std::string thePremade;
    if (EEModGetPremadeCivilization(inPlayer, thePremade))
        EEModGetPremadeTags(thePremade, outTags);
    std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.find(inPlayer);
    if (it != sPlayers.end()) {
        for (size_t i = 0; i < it->second.mFileTags.size(); i++)
            EEModAddTag(outTags, it->second.mFileTags[i]);
        for (size_t i = 0; i < it->second.mOwnTags.size(); i++)
            EEModAddTag(outTags, it->second.mOwnTags[i]);
    }
    return true;
}

bool EEModPlayerHasTag(long inPlayer, const std::string& inTag)
{
    std::vector<std::string> theTags;
    EEModGetPlayerTags(inPlayer, theTags);
    std::string theKey = EEModTagKey(inTag);
    for (size_t i = 0; i < theTags.size(); i++) {
        if (EEModTagKey(theTags[i]) == theKey)
            return true;
    }
    return false;
}

// The button of the new unit's picture at the old one's place on the panel, under its hot key (one for the two)
static EEButtonObject* EEModReplacingButton(EEButtonObject* inNew, EEButtonObject* inOld)
{
    std::pair<EEButtonObject*, EEButtonObject*> theKey(inNew, inOld);
    std::map<std::pair<EEButtonObject*, EEButtonObject*>, EEButtonObject*>::iterator it = sButtons.find(theKey);
    if (it != sButtons.end())
        return it->second;
    EEButtonObject* theButton = new EEButtonObject;
    theButton->mName = inNew->mName;
    theButton->mColumn = inNew->mColumn;
    theButton->mRow = inNew->mRow;
    theButton->mID = inNew->mID;
    theButton->mPosition = inOld->mPosition;
    theButton->mHotKeyIndex = inOld->mHotKeyIndex;
    sButtons[theKey] = theButton;
    return theButton;
}

// A technology's data copied for one player, with per-class cost tables of its own (as EETechTreeNode::operator=
// copies them; the node that has the copy frees them, EETechTreeNode::ClearClassCosts), those of inCosts
static RTSTechTreeNodeData* EEModCopyTechnologyData(const RTSTechTreeNodeData& inData, const RTSTechTreeNodeData& inCosts)
{
    RTSTechTreeNodeData* theCopy = new RTSTechTreeNodeData(inData);
    theCopy->mClassCosts.clear();
    for (std::map<long, long*>::const_iterator it = inCosts.mClassCosts.begin(); it != inCosts.mClassCosts.end(); ++it) {
        long* theCosts = new long[7];
        memcpy(theCosts, it->second, 7 * sizeof(long));
        theCopy->mClassCosts.insert(std::make_pair(it->first, theCosts));
    }
    return theCopy;
}

// A copy freed, its cost tables with it (none left once its node freed them)
static void EEModFreeTechnologyData(RTSTechTreeNodeData* inData)
{
    if (inData == NULL)
        return;
    for (std::map<long, long*>::iterator it = inData->mClassCosts.begin(); it != inData->mClassCosts.end(); ++it)
        delete[] it->second;
    delete inData;
}

// The player's technology that makes the unit inFrom made to make inTo: its data a copy of the player's own, with
// the new unit's name and costs (its own technology's), and its button the new unit's picture at the old one's place;
// the new unit's own technology hidden from the player -> the copy, NULL when the player has no technology that makes
// inFrom
static RTSTechTreeNodeData* EEModReplaceTechnology(EEPlayer* inPlayer, long inFrom, long inTo)
{
    EETechTree* theTree = inPlayer->GetTechTree();
    EETechTreeNode* theNode = theTree->Get(gUnitClassTable[inFrom]->mTechnology);
    if (theNode == NULL || theNode->mData == NULL || !theNode->mData->mMakesUnit ||
        theNode->mData->mUnitClass != inFrom)
        return NULL;
    EETechTreeNode* theOwn = theTree->Get(gUnitClassTable[inTo]->mTechnology);
    if (theOwn == theNode)
        theOwn = NULL;
    const bool theHasOwn = theOwn != NULL && theOwn->mData != NULL;
    RTSTechTreeNodeData* theData = EEModCopyTechnologyData(*theNode->mData, theHasOwn ? *theOwn->mData : *theNode->mData);
    theData->mUnitClass = inTo;
    if (theHasOwn) {
        memcpy(theData->mCosts, theOwn->mData->mCosts, sizeof(theData->mCosts));
        theData->mCostResource = theOwn->mData->mCostResource;
        theData->mBuildTime = theOwn->mData->mBuildTime;
        theData->mNameID = theOwn->mData->mNameID;
    }
    theNode->mData = theData;
    if (theOwn != NULL && theOwn->mButton != NULL && theNode->mButton != NULL) {
        EEButtonObject* theButton = EEModReplacingButton(theOwn->mButton, theNode->mButton);
        // (the buttons' media as EETechTreeNode::SetButton swaps them)
        for (unsigned long i = 0; i < theData->mUnitClasses.size(); i++)
            inPlayer->SwapClassButtonMedia(theData->mUnitClasses[i], theNode->mButton, theButton);
        theNode->mButton = theButton;
    }
    if (theOwn != NULL && !theOwn->GetScenEditorObsoleted())
        theOwn->SetScenEditorObsoleted(true, false);
    return theData;
}

// The string id of the name of an upgrade into the unit class inTo: the string "<the unit's name's key>_upgrade" a
// running mod gives, else one made of the game's "Upgrade to %s" (mod_upgrade_to, in the install's language) and the
// unit's name -> -1 when the unit has no name (a name only: a cosmetic string, no part of what a game's players share)
static long EEModUpgradeNameID(long inTo)
{
    const long theUnitNameID = gUnitClassTable[inTo]->mNameStringID;
    if (theUnitNameID <= 0)
        return -1;
    std::string theKey = EEModGetStringKey(theUnitNameID);
    if (theKey.empty()) {
        char theNumbered[32];
        sprintf(theNumbered, "unit_%ld", inTo);
        theKey = theNumbered;
    }
    theKey += "_upgrade";
    long theNameID = EEModFindString(theKey);
    if (theNameID >= 0)
        return theNameID;
    UWideString theUnitName;
    gResource->GetString(theUnitNameID, theUnitName);
    std::string theName = EEModScriptText(UWideString(EEModGameString("mod_upgrade_to").c_str()));
    size_t theAt = theName.find("%s");
    if (theAt != std::string::npos)
        theName.replace(theAt, 2, EEModScriptText(theUnitName));
    return EEModSetInterfaceText(theKey, theName);
}

// Whether the technology's research turns units into inClass alone (an upgrade into it: each of its event's effects
// that converts units makes inClass)
static bool EEModIsUpgradeInto(const EETechTreeNode* inNode, long inClass)
{
    EEEvent* theEvent = inNode != NULL && inNode->mData != NULL ? EEEvent::Get(inNode->mData->mResearchedEvent) : NULL;
    bool theIsUpgrade = false;
    for (unsigned long k = 0; theEvent != NULL && k < theEvent->GetNumEffects(); k++) {
        EEEventEffect* theEffect = EEEvent::GetEventEffect(theEvent->GetEffect(k));
        if (theEffect == NULL || theEffect->mKind != kEffectKindConvertUnits)
            continue;
        if (theEffect->mNewUnitClass != inClass)
            return false;
        theIsUpgrade = true;
    }
    return theIsUpgrade;
}

// The player's upgrades into inFrom named for inTo (EEModUpgradeNameID) -> the data of the upgrades renamed, each a
// copy
static std::vector<RTSTechTreeNodeData*> EEModRenameUpgrades(EEPlayer* inPlayer, long inFrom, long inTo)
{
    std::vector<RTSTechTreeNodeData*> theRenamed;
    EETechTree* theTree = inPlayer->GetTechTree();
    std::vector<long> theIDs;
    theTree->GetNodeIDs(theIDs);
    for (size_t i = 0; i < theIDs.size(); i++) {
        EETechTreeNode* theNode = theTree->Get(theIDs[i]);
        if (!EEModIsUpgradeInto(theNode, inFrom))
            continue;
        long theNameID = EEModUpgradeNameID(inTo);
        if (theNameID < 0)
            return theRenamed;
        RTSTechTreeNodeData* theData = EEModCopyTechnologyData(*theNode->mData, *theNode->mData);
        theData->mNameID = theNameID;
        theNode->mData = theData;
        theRenamed.push_back(theData);
    }
    return theRenamed;
}

// The player's unit inFrom replaced by inTo (inConvert: the player's units of inFrom converted)
static void EEModReplaceUnit(EEPlayer* inPlayer, EEModPlayerCivilization& ioCivilization, long inFrom, long inTo,
                             bool inConvert)
{
    EEModReplacedUnit theReplaced = {inFrom, inTo, EEModReplaceTechnology(inPlayer, inFrom, inTo)};
    theReplaced.mUpgrades = EEModRenameUpgrades(inPlayer, inFrom, inTo);
    ioCivilization.mReplaced.push_back(theReplaced);
    gModManager.Log("player %ld (%s) has unit %ld in place of unit %ld%s", inPlayer->mPlayerID,
                    (const char*)UString(inPlayer->mCivilization.GetName()), inTo, inFrom,
                    theReplaced.mData != NULL ? "" : " (no technology of the player makes it)");
    std::string theWhy;
    if (inConvert)
        EEModConvertUnits(inPlayer->mPlayerID, inFrom, inTo, theWhy);
}

static bool EEModIsUnitClass(long inClass)
{
    return inClass >= 0 && (unsigned long)inClass < gUnitClassTableSize && gUnitClassTable[inClass] != NULL;
}

// The traits the player's civilization has now, in the order they were declared: the ones a handler gave, and the
// ones its tags give
static void EEModPlayerTraits(long inPlayer, const EEModPlayerCivilization& inCivilization,
                              std::vector<const EEModTrait*>& outTraits)
{
    outTraits.clear();
    std::vector<std::string> theTags;
    EEModGetPlayerTags(inPlayer, theTags);
    for (size_t i = 0; i < theTags.size(); i++)
        theTags[i] = EEModTagKey(theTags[i]);
    for (size_t i = 0; i < sTraits.size(); i++) {
        const EEModTrait& theTrait = sTraits[i];
        bool theHas = EEModHasText(inCivilization.mGivenTraits, EEModTraitKey(theTrait));
        for (size_t k = 0; k < theTrait.mTags.size() && !theHas; k++)
            theHas = EEModHasText(theTags, theTrait.mTags[k]);
        if (theHas)
            outTraits.push_back(&theTrait);
    }
}

// The units the player's civilization replaces now, each the first that replaces it: a handler's, then its traits'
static void EEModWantedReplacements(long inPlayer, const EEModPlayerCivilization& inCivilization,
                                    std::vector<std::pair<long, long> >& outWanted)
{
    outWanted = inCivilization.mGivenReplacements;
    std::vector<const EEModTrait*> theTraits;
    EEModPlayerTraits(inPlayer, inCivilization, theTraits);
    for (size_t i = 0; i < theTraits.size(); i++)
        outWanted.insert(outWanted.end(), theTraits[i]->mReplacements.begin(), theTraits[i]->mReplacements.end());
}

// The look's model: its class's (a look of a unit), else its graphic (a look of a graphic) -> NULL when it has none
static EEGraphicObject* EEModLookGraphic(const EEModLook& inLook)
{
    if (inLook.mGraphic < 0)
        return EEModIsUnitClass(inLook.mLook) ? gUnitClassTable[inLook.mLook]->mModel : NULL;
    return static_cast<EEGraphicObject*>(EEMedia::Get((unsigned long)inLook.mGraphic));
}

// Whether the look is the class's at the epoch inEpoch (a stable id): one of its ages, else between its bounds in the
// chain of ages
static bool EEModAgesAt(long inFrom, long inTo, const std::vector<long>& inAges, long inEpoch)
{
    const long theNumber = EEEpochNumber(inEpoch);
    if (!inAges.empty()) {
        for (size_t i = 0; i < inAges.size(); i++) {
            if (EEEpochNumber(inAges[i]) == theNumber)
                return true;
        }
        return false;
    }
    return (inFrom < 0 || theNumber >= EEEpochFrom(inFrom)) && (inTo < 0 || theNumber <= EEEpochFrom(inTo));
}

static bool EEModLookAt(const EEModLook& inLook, long inEpoch)
{
    return EEModAgesAt(inLook.mFrom, inLook.mTo, inLook.mAges, inEpoch);
}

// The look the player's traits give the unit class at the epoch inEpoch, the first trait's -> NULL when none does
static const EEModLook* EEModFindPlayerLook(long inPlayer, long inUnitClass, long inEpoch)
{
    if (sTraits.empty())
        return NULL;
    static const EEModPlayerCivilization kNone = EEModPlayerCivilization();
    std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.find(inPlayer);
    std::vector<const EEModTrait*> theTraits;
    EEModPlayerTraits(inPlayer, it != sPlayers.end() ? it->second : kNone, theTraits);
    for (size_t i = 0; i < theTraits.size(); i++) {
        for (size_t k = 0; k < theTraits[i]->mLooks.size(); k++) {
            const EEModLook& theLook = theTraits[i]->mLooks[k];
            if (theLook.mUnit == inUnitClass && EEModLookGraphic(theLook) != NULL && EEModLookAt(theLook, inEpoch))
                return &theLook;
        }
    }
    return NULL;
}

// The look's model, logged as the player's
static EEGraphicObject* EEModLookModel(EEPlayer* inPlayer, const EEModLook& inLook, long inEpoch)
{
    if (inLook.mGraphic < 0)
        gModManager.Log("player %ld (%s) draws unit %ld as unit %ld in age %ld", inPlayer->mPlayerID,
                        (const char*)UString(inPlayer->mCivilization.GetName()), inLook.mUnit, inLook.mLook, inEpoch);
    else
        gModManager.Log("player %ld (%s) draws unit %ld with graphic %ld in age %ld", inPlayer->mPlayerID,
                        (const char*)UString(inPlayer->mCivilization.GetName()), inLook.mUnit, inLook.mGraphic,
                        inEpoch);
    return EEModLookGraphic(inLook);
}

EEGraphicObject* EEModGetPlayerLook(EEPlayer* inPlayer, long inUnitClass, long inEpoch)
{
    const EEModLook* theLook = EEModFindPlayerLook(inPlayer->mPlayerID, inUnitClass, inEpoch);
    return theLook != NULL ? EEModLookModel(inPlayer, *theLook, inEpoch) : NULL;
}

// The look class the player's traits give inUnitClass whose model is inModel, in any epoch -> -1 when there is none
static long EEModLookClassOf(long inPlayer, long inUnitClass, EEGraphicObject* inModel)
{
    std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.find(inPlayer);
    static const EEModPlayerCivilization kNone = EEModPlayerCivilization();
    std::vector<const EEModTrait*> theTraits;
    EEModPlayerTraits(inPlayer, it != sPlayers.end() ? it->second : kNone, theTraits);
    for (size_t i = 0; i < theTraits.size(); i++) {
        for (size_t k = 0; k < theTraits[i]->mLooks.size(); k++) {
            const EEModLook& theLook = theTraits[i]->mLooks[k];
            if (theLook.mUnit == inUnitClass && theLook.mGraphic < 0 && EEModIsUnitClass(theLook.mLook) &&
                gUnitClassTable[theLook.mLook]->mModel == inModel)
                return theLook.mLook;
        }
    }
    return -1;
}

void EEModSetLookScale(EEPlayer* inPlayer, long inUnitClass, EEGraphicObject* inOldModel, EEGraphicObject* inModel)
{
    if (sTraits.empty() || !EEModIsUnitClass(inUnitClass) || (unsigned long)inUnitClass >= inPlayer->mUnitClassUpgrades.size())
        return;
    EEUnitClassUpgrade* theUpgrade = inPlayer->mUnitClassUpgrades[inUnitClass];
    if (theUpgrade == NULL)
        return;
    long theLookClass = EEModLookClassOf(inPlayer->mPlayerID, inUnitClass, inModel);
    float theScale;
    if (theLookClass >= 0)
        theScale = gUnitClassTable[theLookClass]->GetScale();
    else if (inOldModel != inModel && EEModLookClassOf(inPlayer->mPlayerID, inUnitClass, inOldModel) >= 0)
        theScale = gUnitClassTable[inUnitClass]->GetScale();
    else
        return;
    theUpgrade->mScale = theScale;
    // (each unit's model as EEComplexUnit::SetGrowth scales it; the units a file holds may have the class's own)
    for (EEUnit* theUnit = inPlayer->mFirstUnit; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
        EEComplexUnit* theComplex = theUnit->GetComplexUnit();
        if (theComplex != NULL && theComplex->GetUnitClass() == gUnitClassTable[inUnitClass])
            theComplex->mPhysicalModel.SetScale(theComplex->GetGrowth() < 1.0f ? theScale * theComplex->GetGrowth() : theScale);
    }
}

// Whether inButton is a picture of inPicture's at another button's place (EEModReplacingButton)
static bool EEModIsReplacingButton(EEButtonObject* inButton, EEButtonObject* inPicture)
{
    for (std::map<std::pair<EEButtonObject*, EEButtonObject*>, EEButtonObject*>::const_iterator it = sButtons.begin();
         it != sButtons.end(); ++it) {
        if (it->second == inButton && it->first.first == inPicture)
            return true;
    }
    return false;
}

// The player's button of the technology that makes inUnitClass made the look class's picture at its place and under
// its hot key (as EETechTreeNode::SetButton sets a button), the class's portrait with it
static void EEModSetLookButton(EEPlayer* inPlayer, long inUnitClass, long inLookClass)
{
    EETechTreeNode* theNode = inPlayer->GetTechTree()->Get(gUnitClassTable[inUnitClass]->mTechnology);
    EEButtonObject* thePicture = gUnitClassTable[inLookClass]->mButton;
    if (theNode == NULL || theNode->mData == NULL || theNode->mButton == NULL || thePicture == NULL ||
        EEModIsReplacingButton(theNode->mButton, thePicture))
        return;
    EEButtonObject* theButton = EEModReplacingButton(thePicture, theNode->mButton);
    for (unsigned long i = 0; i < theNode->mData->mUnitClasses.size(); i++)
        inPlayer->SwapClassButtonMedia(theNode->mData->mUnitClasses[i], theNode->mButton, theButton);
    theNode->mButton = theButton;
    inPlayer->SetClassButton(inUnitClass, theButton);
}

void EEModApplyLookButton(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEPlayer* inPlayer)
{
    if (sTraits.empty())
        return;
    if (inPlayer == NULL)
        inPlayer = gWorld.mPlayers[inPlayerIndex];
    EETechTreeNode* theNode = inPlayer != NULL ? inPlayer->GetTechTree()->Get(inEffect->mTechnology) : NULL;
    if (theNode == NULL || theNode->mData == NULL || !EEModIsUnitClass(theNode->mData->mUnitClass))
        return;
    const long theClass = theNode->mData->mUnitClass;
    const EEModLook* theLook = EEModFindPlayerLook(inPlayer->mPlayerID, theClass,
                                                   EEEpochStableID(inPlayer->GetTechTree()->GetEpochOf(inID)));
    if (theLook != NULL && theLook->mGraphic < 0)
        EEModSetLookButton(inPlayer, theClass, theLook->mLook);
}

// The looks of the player's traits in the epoch inEpoch set, as the epoch's event would have set them
// (SetEventUnitModel): the class's model for the player at the look's size, its units redrawn
static void EEModPublishTextureLooks(EEPlayer* inPlayer, const EEModPlayerCivilization& inCivilization, long inEpoch);

static void EEModApplyLooks(EEPlayer* inPlayer, const EEModPlayerCivilization& inCivilization, long inEpoch)
{
    std::vector<const EEModTrait*> theTraits;
    EEModPlayerTraits(inPlayer->mPlayerID, inCivilization, theTraits);
    const long theEpoch = inEpoch;
    for (size_t i = 0; i < theTraits.size(); i++) {
        for (size_t k = 0; k < theTraits[i]->mLooks.size(); k++) {
            const long theClass = theTraits[i]->mLooks[k].mUnit;
            if (!EEModIsUnitClass(theClass) || (unsigned long)theClass >= inPlayer->mUnitClassUpgrades.size())
                continue;
            EEUnitClassUpgrade* theUpgrade = inPlayer->mUnitClassUpgrades[theClass];
            const EEModLook* theLook = EEModFindPlayerLook(inPlayer->mPlayerID, theClass, theEpoch);
            if (theUpgrade == NULL || theLook == NULL)
                continue;
            if (theLook->mGraphic < 0)
                EEModSetLookButton(inPlayer, theClass, theLook->mLook);
            if (theUpgrade->mModel == EEModLookGraphic(*theLook))
                continue;
            EEGraphicObject* theOldModel = theUpgrade->mModel;
            EEGraphicObject* theModel = EEModLookModel(inPlayer, *theLook, theEpoch);
            inPlayer->SetClassModel(theClass, theModel);
            for (EEUnit* theUnit = inPlayer->mFirstUnit; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
                EEComplexUnit* theUnitOf = theUnit->GetComplexUnit();
                if (theUnitOf != NULL && theUnitOf->GetUnitClass() == gUnitClassTable[theClass] &&
                    theUpgrade->GetMediaCount() > 0)
                    theUnitOf->SwapGraphic(theOldModel, theModel);
            }
            EEModSetLookScale(inPlayer, theClass, theOldModel, theModel);
        }
    }
    EEModPublishTextureLooks(inPlayer, inCivilization, theEpoch);
}

// The player's traits applied: each unit replaced that is not yet (inConvert: its units converted)
static void EEModApplyTraits(EEPlayer* inPlayer, bool inConvert)
{
    long theIndex = inPlayer->mPlayerID;
    EEModPlayerCivilization& theCivilization = sPlayers[theIndex];
    std::vector<std::pair<long, long> > theWanted;
    EEModWantedReplacements(theIndex, theCivilization, theWanted);
    for (size_t i = 0; i < theWanted.size(); i++) {
        long theFrom = theWanted[i].first;
        long theTo = theWanted[i].second;
        if (!EEModIsUnitClass(theFrom) || !EEModIsUnitClass(theTo))
            continue;
        bool theIsDone = false;
        for (size_t k = 0; k < theCivilization.mReplaced.size() && !theIsDone; k++)
            theIsDone = theCivilization.mReplaced[k].mFrom == theFrom;
        if (!theIsDone)
            EEModReplaceUnit(inPlayer, theCivilization, theFrom, theTo, inConvert);
    }
    EEModApplyLooks(inPlayer, theCivilization, EEEpochStableID(inPlayer->GetTechTree()->GetCurrentEpoch()));
}

void EEModApplyEpochLooks(EEPlayer* inPlayer, long inEpoch)
{
    if ((sTraits.empty() && !EEModHasTextureLooks()) || inPlayer == NULL)
        return;
    static const EEModPlayerCivilization kNone = EEModPlayerCivilization();
    std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.find(inPlayer->mPlayerID);
    EEModApplyLooks(inPlayer, it != sPlayers.end() ? it->second : kNone, inEpoch);
}

void EEModApplyCivilizationTraits(EEPlayer* inPlayer)
{
    if (sTraits.empty() && sPlayers.find(inPlayer->mPlayerID) == sPlayers.end()) {
        // (no trait, no state: the texture looks alone, which change nothing of the game)
        static const EEModPlayerCivilization kNone = EEModPlayerCivilization();
        EEModPublishTextureLooks(inPlayer, kNone, EEEpochStableID(inPlayer->GetTechTree()->GetCurrentEpoch()));
        return;
    }
    std::vector<std::string> theTags;
    EEModGetPlayerTags(inPlayer->mPlayerID, theTags);
    std::string theList;
    for (size_t i = 0; i < theTags.size(); i++)
        theList += (i == 0 ? "" : ", ") + theTags[i];
    gModManager.Log("player %ld has the civilization %s, its tags: %s", inPlayer->mPlayerID,
                    (const char*)UString(inPlayer->mCivilization.GetName()), theTags.empty() ? "none" : theList.c_str());
    EEModApplyTraits(inPlayer, true);
}

void EEModApplyStandingTraits()
{
    if (sTraits.empty() && sPlayers.empty()) {
        EEModPublishAllTextureLooks();
        return;
    }
    for (unsigned long i = 1; i < gWorld.GetNumPlayers(); i++) {
        EEPlayer* thePlayer = gWorld.GetPlayer(i);
        if (thePlayer != NULL)
            EEModApplyTraits(thePlayer, false);
    }
}

// Why the player's civilization is not a handler's to change now -> empty when it is
static std::string EEModWhyNoCivilizationChange(long inPlayer)
{
    if (EEModIsOutsideSimulation())
        return "a player's civilization changed from a handler that is not the simulation's: the players' games would "
               "differ";
    if (EEModIsInScenarioEditor())
        return "a player's civilization changed in the scenario editor: its players are the scenario's";
    if (EEModFindPlayer(inPlayer) == NULL)
        return "the game has no such player";
    return std::string();
}

bool EEModAddPlayerTag(long inPlayer, const std::string& inTag, std::string& outWhy)
{
    outWhy = EEModWhyNoCivilizationChange(inPlayer);
    if (!outWhy.empty())
        return false;
    EEModAddTag(sPlayers[inPlayer].mOwnTags, inTag);
    EEModApplyTraits(EEModFindPlayer(inPlayer), true);
    return true;
}

bool EEModGivePlayerTrait(long inPlayer, const std::string& inModID, const std::string& inName, std::string& outWhy)
{
    outWhy = EEModWhyNoCivilizationChange(inPlayer);
    if (!outWhy.empty())
        return false;
    EEModTrait* theTrait = EEModFindNamedTrait(inModID, inName, outWhy);
    if (theTrait == NULL)
        return false;
    EEModPlayerCivilization& theCivilization = sPlayers[inPlayer];
    if (!EEModHasText(theCivilization.mGivenTraits, EEModTraitKey(*theTrait)))
        theCivilization.mGivenTraits.push_back(EEModTraitKey(*theTrait));
    EEModApplyTraits(EEModFindPlayer(inPlayer), true);
    return true;
}

bool EEModReplacePlayerUnit(long inPlayer, long inFrom, long inTo, std::string& outWhy)
{
    outWhy = EEModWhyNoCivilizationChange(inPlayer);
    if (!outWhy.empty())
        return false;
    if (!EEModIsUnitClass(inFrom) || !EEModIsUnitClass(inTo)) {
        outWhy = "no unit class of that number";
        return false;
    }
    EEModPlayerCivilization& theCivilization = sPlayers[inPlayer];
    outWhy = EEModWhyNoReplacement(theCivilization.mGivenReplacements, inFrom, inTo);
    if (!outWhy.empty())
        return false;
    theCivilization.mGivenReplacements.push_back(std::make_pair(inFrom, inTo));
    EEModApplyTraits(EEModFindPlayer(inPlayer), true);
    return true;
}

void EEModGrantPlayerTrait(EEPlayer* inPlayer, const std::string& inModID, const std::string& inName)
{
    const EEModTrait* theTrait = EEModFindTrait(inModID, inName);
    if (theTrait == NULL)
        return;
    EEModPlayerCivilization& theCivilization = sPlayers[inPlayer->mPlayerID];
    if (EEModHasText(theCivilization.mGivenTraits, EEModTraitKey(*theTrait)))
        return;
    theCivilization.mGivenTraits.push_back(EEModTraitKey(*theTrait));
    // (a saved game's load buys its upgrades again, EECivilization::Reapply: its units are the save's, and its
    // replaced units' technologies are made again once it loaded, EEModKeepSavedCivilizations; the scenario editor's
    // players are the scenario's, as for civilization_applied)
    if (!gLoadingSavedGame && !EEModIsInScenarioEditor())
        EEModApplyTraits(inPlayer, true);
}

void EEModSetPlayerFileTags(long inPlayer, const std::vector<std::string>& inTags)
{
    EEPlayer* thePlayer = EEModFindPlayer(inPlayer);
    if (thePlayer == NULL)
        return;
    EEModPlayerCivilization& theCivilization = sPlayers[inPlayer];
    theCivilization.mFileTags.clear();
    for (size_t i = 0; i < inTags.size(); i++)
        EEModAddTag(theCivilization.mFileTags, inTags[i]);
}

// ---- the game's events

bool EEModSetPlayerTextureLayer(long inPlayer, const EEModTextureLayer& inLayer, long inChoice, std::string& outWhy)
{
    outWhy = EEModWhyNoCivilizationChange(inPlayer);
    if (outWhy.empty() && inChoice == kLayerLaid)
        outWhy = EEModWhyNoTextureLayer(inLayer);
    if (!outWhy.empty())
        return false;
    std::vector<std::pair<long, EEModTextureLayer> >& theChoices = sPlayers[inPlayer].mLayerChoices;
    for (size_t i = 0; i < theChoices.size(); i++) {
        if (theChoices[i].second.mLayer == inLayer.mLayer) {
            theChoices.erase(theChoices.begin() + i);
            break;
        }
    }
    if (inChoice != kLayerTraits)
        theChoices.push_back(std::make_pair(inChoice, inLayer));
    EEPlayer* thePlayer = EEModFindPlayer(inPlayer);
    if (thePlayer != NULL)
        EEModPublishTextureLooks(thePlayer, sPlayers[inPlayer],
                                 EEEpochStableID(thePlayer->GetTechTree()->GetCurrentEpoch()));
    return true;
}

// ---- the players' textures as they are drawn (the graphics thread asks, EEModUnitTexture)

// A player's texture layers and retextures in its age, as the mods give them, and the textures drawn with them
struct EEModPlayerTextures {
    std::vector<EEModTextureLayer> mLayers;                 // in order: a handler's, the traits', every player's
    std::map<long, std::string> mRetextures;                // by unit class
    std::map<std::pair<std::pair<EEGraphicObject*, unsigned long>, long>, GETexture*> mDrawn;   // graphic, part, class
};

static std::mutex sTexturesLock;                            // the simulation publishes, the graphics thread draws
static std::map<long, EEModPlayerTextures> sPlayerTextures;
static std::atomic<bool> sAnyPlayerTextures(false);
static std::map<std::string, GETexture*> sLayeredTextures;  // by name (GELayeredTextureName), for the session
static std::map<std::string, bool> sLayerFiles;             // whether a layer has a file of a texture

static void EEModForgetLayeredTextures()
{
    std::lock_guard<std::mutex> theLock(sTexturesLock);
    sPlayerTextures.clear();
    sAnyPlayerTextures = false;
    for (std::map<std::string, GETexture*>::iterator it = sLayeredTextures.begin(); it != sLayeredTextures.end(); ++it) {
        if (it->second != NULL)
            it->second->Dereference();
    }
    sLayeredTextures.clear();
    sLayerFiles.clear();
}

// The player's texture layers and retextures in the epoch inEpoch (a stable id) worked out and handed to the drawing:
// a handler's choice of a layer first (standing for every other of its name), then the player's traits' in their
// order, then every player's (for a unit, the first of a name that covers it: EEModLookTexture); one retexture of
// each class
static void EEModPublishTextureLooks(EEPlayer* inPlayer, const EEModPlayerCivilization& inCivilization, long inEpoch)
{
    if (inPlayer == NULL)
        return;
    EEModPlayerTextures theTextures;
    std::vector<std::string> theNamed;
    for (size_t i = 0; i < inCivilization.mLayerChoices.size(); i++) {
        const EEModTextureLayer& theLayer = inCivilization.mLayerChoices[i].second;
        theNamed.push_back(theLayer.mLayer);
        if (inCivilization.mLayerChoices[i].first == kLayerLaid &&
            EEModAgesAt(theLayer.mFrom, theLayer.mTo, theLayer.mAges, inEpoch))
            theTextures.mLayers.push_back(theLayer);
    }
    std::vector<const EEModTrait*> theTraits;
    EEModPlayerTraits(inPlayer->mPlayerID, inCivilization, theTraits);
    std::vector<const EEModTextureLayer*> theLayers;
    std::vector<const EEModRetexture*> theRetextures;
    for (size_t i = 0; i < theTraits.size(); i++) {
        for (size_t k = 0; k < theTraits[i]->mLayers.size(); k++)
            theLayers.push_back(&theTraits[i]->mLayers[k]);
        for (size_t k = 0; k < theTraits[i]->mRetextures.size(); k++)
            theRetextures.push_back(&theTraits[i]->mRetextures[k]);
    }
    for (size_t i = 0; i < sLayers.size(); i++)
        theLayers.push_back(&sLayers[i].mLayer);
    for (size_t i = 0; i < sRetextures.size(); i++)
        theRetextures.push_back(&sRetextures[i].mRetexture);
    for (size_t i = 0; i < theLayers.size(); i++) {
        if (EEModHasText(theNamed, theLayers[i]->mLayer) ||
            !EEModAgesAt(theLayers[i]->mFrom, theLayers[i]->mTo, theLayers[i]->mAges, inEpoch))
            continue;
        theTextures.mLayers.push_back(*theLayers[i]);
    }
    for (size_t i = 0; i < theRetextures.size(); i++) {
        const EEModRetexture& theRetexture = *theRetextures[i];
        if (theTextures.mRetextures.find(theRetexture.mUnit) == theTextures.mRetextures.end() &&
            EEModAgesAt(theRetexture.mFrom, theRetexture.mTo, theRetexture.mAges, inEpoch))
            theTextures.mRetextures[theRetexture.mUnit] = theRetexture.mTexture;
    }
    std::lock_guard<std::mutex> theLock(sTexturesLock);
    if (theTextures.mLayers.empty() && theTextures.mRetextures.empty())
        sPlayerTextures.erase(inPlayer->mPlayerID);
    else
        sPlayerTextures[inPlayer->mPlayerID] = theTextures;
    sAnyPlayerTextures = !sPlayerTextures.empty();
}

// The players' textures handed to the drawing forgotten (a game ends, a saved one loads: its players publish again)
static void EEModForgetPlayerTextures()
{
    std::lock_guard<std::mutex> theLock(sTexturesLock);
    sPlayerTextures.clear();
    sAnyPlayerTextures = false;
}

// "textures\x.sst" -> "textures\x"
static std::string EEModTextureBase(const std::string& inName)
{
    if (inName.size() > 4 && (PlatStrICmp(inName.c_str() + inName.size() - 4, ".sst") == 0 ||
                              PlatStrICmp(inName.c_str() + inName.size() - 4, ".tga") == 0))
        return inName.substr(0, inName.size() - 4);
    return inName;
}

void EEModPublishAllTextureLooks()
{
    EEModForgetPlayerTextures();
    if (!EEModHasTextureLooks())
        return;
    static const EEModPlayerCivilization kNone = EEModPlayerCivilization();
    for (unsigned long i = 1; i < gWorld.GetNumPlayers(); i++) {
        EEPlayer* thePlayer = gWorld.GetPlayer(i);
        if (thePlayer == NULL || thePlayer->GetTechTree() == NULL)
            continue;
        std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.find(thePlayer->mPlayerID);
        EEModPublishTextureLooks(thePlayer, it != sPlayers.end() ? it->second : kNone,
                                 EEEpochStableID(thePlayer->GetTechTree()->GetCurrentEpoch()));
    }
}

// Whether the layer has a file of the texture (asked of the data path once)
static bool EEModHasLayerFile(const std::string& inLayer, const std::string& inTexture)
{
    std::string theKey = inLayer + "|" + inTexture;
    for (size_t i = 0; i < theKey.size(); i++)
        theKey[i] = (char)tolower((unsigned char)theKey[i]);
    std::map<std::string, bool>::iterator it = sLayerFiles.find(theKey);
    if (it != sLayerFiles.end())
        return it->second;
    bool theHas = gTextureManager != NULL && GEHasTextureLayer(gTextureManager->GetTexturePath(), inLayer, inTexture);
    sLayerFiles[theKey] = theHas;
    return theHas;
}

// The texture of the part inPart of inSource for a unit of inUnitClass with the player's textures -> inTexture when
// they change nothing of it (sTexturesLock held)
static GETexture* EEModLookTexture(const EEModPlayerTextures& inTextures, EEGraphicObject* inSource, unsigned long inPart,
                                   long inUnitClass, GETexture* inTexture)
{
    const UString* thePartName = inSource->mTextureNames[inPart];
    const bool theHasPart = thePartName != NULL && thePartName->GetLength() > 0;
    const UString* theOwnName = theHasPart ? thePartName : inSource->mTextureName;
    if (theOwnName == NULL || theOwnName->GetLength() == 0)
        return inTexture;
    std::string theBase = (const char*)*theOwnName;
    bool theIsChanged = false;
    std::map<long, std::string>::const_iterator theRetexture = inTextures.mRetextures.find(inUnitClass);
    if (theRetexture != inTextures.mRetextures.end() &&
        (!theHasPart || (inSource->mTextureName != NULL &&
                         PlatStrICmp((const char*)*thePartName, (const char*)*inSource->mTextureName) == 0))) {
        theBase = theRetexture->second;
        theIsChanged = true;
    }
    theBase = EEModTextureBase(theBase);
    std::vector<GETextureLayerSpec> theSpecs;
    std::vector<std::string> theLaid;       // (the first layer of a name that covers the class is the one)
    for (size_t i = 0; i < inTextures.mLayers.size(); i++) {
        const EEModTextureLayer& theLayer = inTextures.mLayers[i];
        bool theIsFor = theLayer.mUnits.empty();
        for (size_t k = 0; k < theLayer.mUnits.size() && !theIsFor; k++)
            theIsFor = theLayer.mUnits[k] == inUnitClass;
        if (!theIsFor || EEModHasText(theLaid, theLayer.mLayer))
            continue;
        theLaid.push_back(theLayer.mLayer);
        if (!EEModHasLayerFile(theLayer.mLayer, theBase))
            continue;
        GETextureLayerSpec theSpec = {theLayer.mLayer, theLayer.mMode, theLayer.mHasColor, theLayer.mColor};
        theSpecs.push_back(theSpec);
    }
    if (!theIsChanged && theSpecs.empty())
        return inTexture;
    const std::string theName = theSpecs.empty() ? theBase : GELayeredTextureName(theBase, theSpecs);
    std::map<std::string, GETexture*>::iterator it = sLayeredTextures.find(theName);
    if (it == sLayeredTextures.end()) {
        // as the graphic loads its own (EEGraphicObject::LoadMedia)
        GETextureDescription theDescription;
        theDescription.mPixelDepth = gTexturePixelDepth;
        theDescription.mSurfaceVolatility = 1;
        theDescription.mFrameFormat = 0;
        theDescription.mIs3DRenderable = false;
        theDescription.mIsTransparencyEnabled = false;
        theDescription.mHasAlpha = inSource->mHasAlpha;
        theDescription.mCreateMIPMaps = inSource->mCreateMipMaps;
        theDescription.mNumMipLevelsToDrop =
            (unsigned long)(inSource->mNumMipLevelsToDrop + gTextureMipLevelsToDrop) < inSource->mMaxMipLevelsToDrop
                ? inSource->mNumMipLevelsToDrop + gTextureMipLevelsToDrop
                : inSource->mMaxMipLevelsToDrop;
        GETexture* theTexture = NULL;
        inSource->LoadTexture(UString(theName.c_str()), theTexture, theDescription, true);
        if (theTexture == NULL)
            gModManager.Log("the texture %s cannot be loaded: the unit class %ld is drawn with its own", theName.c_str(),
                            inUnitClass);
        it = sLayeredTextures.insert(std::make_pair(theName, theTexture)).first;
    }
    return it->second != NULL ? it->second : inTexture;
}

GETexture* EEModUnitTexture(EEGraphicObject* inSource, unsigned long inPart, long inPlayer, long inUnitClass,
                            GETexture* inTexture)
{
    if (!sAnyPlayerTextures || inSource == NULL || inPart >= 14)
        return inTexture;
    std::lock_guard<std::mutex> theLock(sTexturesLock);
    std::map<long, EEModPlayerTextures>::iterator theTextures = sPlayerTextures.find(inPlayer);
    if (theTextures == sPlayerTextures.end())
        return inTexture;
    std::pair<std::pair<EEGraphicObject*, unsigned long>, long> theKey(std::make_pair(inSource, inPart), inUnitClass);
    std::map<std::pair<std::pair<EEGraphicObject*, unsigned long>, long>, GETexture*>::iterator it =
        theTextures->second.mDrawn.find(theKey);
    if (it != theTextures->second.mDrawn.end())
        return it->second != NULL ? it->second : inTexture;
    GETexture* theTexture = EEModLookTexture(theTextures->second, inSource, inPart, inUnitClass, inTexture);
    // (the graphic's own texture is not kept: it may not be loaded yet when first asked)
    theTextures->second.mDrawn[theKey] = theTexture != inTexture ? theTexture : NULL;
    return theTexture;
}

bool EEModHasUnitReplacements()
{
    for (std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.begin(); it != sPlayers.end(); ++it) {
        if (!it->second.mReplaced.empty())
            return true;
    }
    return false;
}

bool EEModIsReplacingUnitTechnology(long inPlayer, long inID)
{
    std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.find(inPlayer);
    if (it == sPlayers.end())
        return false;
    for (size_t i = 0; i < it->second.mReplaced.size(); i++) {
        const EEModReplacedUnit& theReplaced = it->second.mReplaced[i];
        if (gUnitClassTable[theReplaced.mTo]->mTechnology == inID &&
            gUnitClassTable[theReplaced.mFrom]->mTechnology != inID)
            return true;
    }
    return false;
}

// The unit the player has in place of inClass -> NULL when it has none
static const EEModReplacedUnit* EEModReplacing(long inPlayer, long inClass)
{
    std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.find(inPlayer);
    if (it == sPlayers.end())
        return NULL;
    for (size_t i = 0; i < it->second.mReplaced.size(); i++) {
        if (it->second.mReplaced[i].mFrom == inClass)
            return &it->second.mReplaced[i];
    }
    return NULL;
}

long EEModConvertEventUnits(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEComplexUnit* inUnit)
{
    const EEModReplacedUnit* theTo = EEModReplacing(inPlayerIndex, inEffect->mNewUnitClass);
    const EEModReplacedUnit* theFrom = EEModReplacing(inPlayerIndex, inEffect->mUnitClass);
    if (theTo == NULL && theFrom == NULL)
        return ConvertEventUnits(inEffect, inPlayerIndex, inID, inUnit);
    EEEventEffect theEffect = *inEffect;
    if (theTo != NULL)
        theEffect.mNewUnitClass = theTo->mTo;
    long theResult = ConvertEventUnits(&theEffect, inPlayerIndex, inID, inUnit);
    EEPlayer* thePlayer = gWorld.mPlayers[inPlayerIndex];
    // (the queued ones: the new unit's own technology, which the player does not have, is the one that makes it)
    if (theTo != NULL)
        EEReplaceQueuedTechnology(thePlayer, gUnitClassTable[theTo->mTo], gUnitClassTable[theTo->mFrom]->mTechnology);
    // (the units the player has in place of the effect's: an effect for one unit (inUnit) takes its unit's class)
    if (theFrom != NULL && inUnit == NULL && theFrom->mTo != theEffect.mNewUnitClass) {
        theEffect.mUnitClass = theFrom->mTo;
        if (ConvertEventUnits(&theEffect, inPlayerIndex, inID, inUnit) == 0)
            theResult = 0;
    }
    return theResult;
}

void EEModApplyEventAttributeToo(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer)
{
    // (the player's own attributes, no unit's)
    if (inEffect->mAttribute == kEffectAttributePopulationLimit || inEffect->mAttribute == kEffectAttributeTributeFee ||
        inEffect->mAttribute == kEffectAttributePlayerFlag)
        return;
    long thePlayer = inPlayer != NULL ? inPlayer->mPlayerID : inPlayerIndex;
    std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.find(thePlayer);
    if (it == sPlayers.end())
        return;
    EEUnitSet* theSet = inEffect->mUnitClass == -1 ? gUnitSetManager.GetSet(inEffect->mUnitSet) : NULL;
    for (size_t i = 0; i < it->second.mReplaced.size(); i++) {
        const EEModReplacedUnit& theReplaced = it->second.mReplaced[i];
        bool theHas;
        if (inEffect->mUnitClass != -1)
            theHas = inEffect->mUnitClass == theReplaced.mFrom;
        else
            theHas = theSet != NULL && theSet->Contains(theReplaced.mFrom) && !theSet->Contains(theReplaced.mTo);
        if (!theHas)
            continue;
        EEEventEffect theEffect = *inEffect;
        theEffect.mUnitClass = theReplaced.mTo;
        ApplyEventAttribute(&theEffect, inPlayerIndex, inPlayer);
    }
}

// ---- the saved game's part

bool EEModHasCivilizationState()
{
    return !sPlayers.empty();
}

static void EEModPutTexts(std::vector<unsigned char>& ioData, const std::vector<std::string>& inTexts)
{
    EEModPut32(ioData, (uint32_t)inTexts.size());
    for (size_t i = 0; i < inTexts.size(); i++)
        EEModPutText(ioData, inTexts[i]);
}

static void EEModPutPairs(std::vector<unsigned char>& ioData, const std::vector<std::pair<long, long> >& inPairs)
{
    EEModPut32(ioData, (uint32_t)inPairs.size());
    for (size_t i = 0; i < inPairs.size(); i++) {
        EEModPut32(ioData, (uint32_t)inPairs[i].first);
        EEModPut32(ioData, (uint32_t)inPairs[i].second);
    }
}

static void EEModReadTexts(EEModBlockReader& ioReader, std::vector<std::string>& outTexts)
{
    uint32_t theCount = ioReader.Read32();
    for (uint32_t i = 0; i < theCount && ioReader.mIsOK; i++)
        outTexts.push_back(ioReader.ReadText());
}

static void EEModReadPairs(EEModBlockReader& ioReader, std::vector<std::pair<long, long> >& outPairs)
{
    uint32_t theCount = ioReader.Read32();
    for (uint32_t i = 0; i < theCount && ioReader.mIsOK; i++) {
        long theFrom = (long)(int32_t)ioReader.Read32();
        long theTo = (long)(int32_t)ioReader.Read32();
        outPairs.push_back(std::make_pair(theFrom, theTo));
    }
}

void EEModWriteCivilizations(std::vector<unsigned char>& ioData)
{
    std::vector<unsigned char> thePart;
    EEModPut32(thePart, (uint32_t)sPlayers.size());
    for (std::map<long, EEModPlayerCivilization>::const_iterator it = sPlayers.begin(); it != sPlayers.end(); ++it) {
        const EEModPlayerCivilization& theCivilization = it->second;
        EEModPut32(thePart, (uint32_t)it->first);
        EEModPutTexts(thePart, theCivilization.mFileTags);
        EEModPutTexts(thePart, theCivilization.mOwnTags);
        EEModPutTexts(thePart, theCivilization.mGivenTraits);
        EEModPutPairs(thePart, theCivilization.mGivenReplacements);
        std::vector<std::pair<long, long> > theReplaced;
        for (size_t i = 0; i < theCivilization.mReplaced.size(); i++)
            theReplaced.push_back(std::make_pair(theCivilization.mReplaced[i].mFrom, theCivilization.mReplaced[i].mTo));
        EEModPutPairs(thePart, theReplaced);
        EEModPut32(thePart, (uint32_t)theCivilization.mLayerChoices.size());
        for (size_t i = 0; i < theCivilization.mLayerChoices.size(); i++) {
            const EEModTextureLayer& theLayer = theCivilization.mLayerChoices[i].second;
            EEModPut32(thePart, (uint32_t)theCivilization.mLayerChoices[i].first);
            EEModPutText(thePart, theLayer.mLayer);
            EEModPut32(thePart, (uint32_t)(unsigned char)theLayer.mMode);
            EEModPut32(thePart, theLayer.mHasColor ? (uint32_t)(theLayer.mColor & 0xffffff) : 0xffffffffu);
            EEModPut32(thePart, (uint32_t)theLayer.mUnits.size());
            for (size_t k = 0; k < theLayer.mUnits.size(); k++)
                EEModPut32(thePart, (uint32_t)theLayer.mUnits[k]);
            EEModPut32(thePart, (uint32_t)theLayer.mFrom);
            EEModPut32(thePart, (uint32_t)theLayer.mTo);
            EEModPut32(thePart, (uint32_t)theLayer.mAges.size());
            for (size_t k = 0; k < theLayer.mAges.size(); k++)
                EEModPut32(thePart, (uint32_t)theLayer.mAges[k]);
        }
    }
    EEModPut32(ioData, (uint32_t)thePart.size());
    ioData.insert(ioData.end(), thePart.begin(), thePart.end());
}

// The saved state is read before the save's own bytes load, and its units replaced stand from then: the events the
// load runs again (their effects of kind 2: EEEvent::RunEffect) have the replacing units too, as in the game saved
void EEModReadCivilizations(const std::vector<unsigned char>& inData)
{
    EEModForgetPlayerTextures();
    sEnded.swap(sPlayers);
    sPlayers.clear();
    EEModBlockReader theReader(inData);
    uint32_t theCount = theReader.Read32();
    for (uint32_t i = 0; i < theCount && theReader.mIsOK; i++) {
        long thePlayer = (long)(int32_t)theReader.Read32();
        EEModPlayerCivilization theCivilization;
        EEModReadTexts(theReader, theCivilization.mFileTags);
        EEModReadTexts(theReader, theCivilization.mOwnTags);
        EEModReadTexts(theReader, theCivilization.mGivenTraits);
        EEModReadPairs(theReader, theCivilization.mGivenReplacements);
        std::vector<std::pair<long, long> > theReplaced;
        EEModReadPairs(theReader, theReplaced);
        for (size_t k = 0; k < theReplaced.size(); k++) {
            EEModReplacedUnit theUnit = {theReplaced[k].first, theReplaced[k].second, NULL};
            theCivilization.mReplaced.push_back(theUnit);
        }
        uint32_t theChoices = theReader.Read32();
        for (uint32_t k = 0; k < theChoices && theReader.mIsOK; k++) {
            long theChoice = (long)(int32_t)theReader.Read32();
            EEModTextureLayer theLayer;
            theLayer.mLayer = theReader.ReadText();
            theLayer.mMode = (char)theReader.Read32();
            uint32_t theColor = theReader.Read32();
            theLayer.mHasColor = theColor != 0xffffffffu;
            theLayer.mColor = theLayer.mHasColor ? theColor : 0;
            uint32_t theUnits = theReader.Read32();
            for (uint32_t u = 0; u < theUnits && theReader.mIsOK; u++)
                theLayer.mUnits.push_back((long)(int32_t)theReader.Read32());
            theLayer.mFrom = (long)(int32_t)theReader.Read32();
            theLayer.mTo = (long)(int32_t)theReader.Read32();
            uint32_t theAges = theReader.Read32();
            for (uint32_t a = 0; a < theAges && theReader.mIsOK; a++)
                theLayer.mAges.push_back((long)(int32_t)theReader.Read32());
            theCivilization.mLayerChoices.push_back(std::make_pair(theChoice, theLayer));
        }
        if (theReader.mIsOK)
            sPlayers[thePlayer] = theCivilization;
    }
    if (!theReader.mIsOK)
        sPlayers.clear();
}

// The data the replaced units' technologies have in the players' state, freed
static void EEModFreeTechnologies(std::map<long, EEModPlayerCivilization>& ioPlayers)
{
    for (std::map<long, EEModPlayerCivilization>::iterator it = ioPlayers.begin(); it != ioPlayers.end(); ++it) {
        for (size_t i = 0; i < it->second.mReplaced.size(); i++) {
            EEModReplacedUnit& theReplaced = it->second.mReplaced[i];
            EEModFreeTechnologyData(theReplaced.mData);
            theReplaced.mData = NULL;
            for (size_t k = 0; k < theReplaced.mUpgrades.size(); k++)
                EEModFreeTechnologyData(theReplaced.mUpgrades[k]);
            theReplaced.mUpgrades.clear();
        }
    }
}

void EEModKeepSavedCivilizations(bool inLoaded)
{
    EEModFreeTechnologies(sEnded);
    sEnded.clear();
    if (!inLoaded) {
        sPlayers.clear();
        return;
    }
    // (the technologies made again as the replaced units stand in the save; the units are the save's)
    for (std::map<long, EEModPlayerCivilization>::iterator it = sPlayers.begin(); it != sPlayers.end(); ++it) {
        EEPlayer* thePlayer = EEModFindPlayer(it->first);
        std::vector<EEModReplacedUnit>& theReplaced = it->second.mReplaced;
        for (size_t i = 0; i < theReplaced.size(); i++) {
            if (thePlayer == NULL || !EEModIsUnitClass(theReplaced[i].mFrom) || !EEModIsUnitClass(theReplaced[i].mTo))
                continue;
            theReplaced[i].mData = EEModReplaceTechnology(thePlayer, theReplaced[i].mFrom, theReplaced[i].mTo);
            theReplaced[i].mUpgrades = EEModRenameUpgrades(thePlayer, theReplaced[i].mFrom, theReplaced[i].mTo);
        }
    }
    // (and the units the running mods replace that the save did not: a save or a scenario made before they ran. Not
    // in the scenario editor, whose players are the scenario's: its test applies them, EEModApplyStandingTraits)
    if (!EEModIsInScenarioEditor())
        EEModApplyStandingTraits();
}

bool EEModKeepsCivilizations()
{
    for (unsigned long i = 0; i < gModManager.GetActiveCount(); i++) {
        if (gModManager.GetActive(i).mIsSimulation)
            return true;
    }
    return false;
}

void EEModClearCivilizations()
{
    EEModFreeTechnologies(sPlayers);
    sPlayers.clear();
    EEModForgetPlayerTextures();
}
