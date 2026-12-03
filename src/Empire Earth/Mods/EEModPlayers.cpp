// EEModPlayers: a player's civilization and technologies as a mod asks them (new unit, not in the original game;
// ee/EEModPlayers.h).
#include <windows.h>
#include <string.h>

#include <string>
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

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEEvent.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EECivilization.h"
#include "ee/EECivilizationManager.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EmpireEarth.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModEvents.h"
#include "ee/EEModPlayers.h"

#include "EEModDatabase.h"

// (Scenario Manager/EEEvent.cpp: an upgrade's effect that converts units, opened for override)
long ConvertEventUnits(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEComplexUnit* inUnit);

// The effect of an upgrade's event that turns every unit of inFrom into inTo: no unit set, no unit that researched it,
// which is all ConvertEventUnits reads of it then (the game's text and an override's alike)
static EEEventEffect EEModConversionEffect(long inFrom, long inTo)
{
    EEEventEffect theEffect;
    memset(&theEffect, 0, sizeof(theEffect));
    theEffect.mKind = kEffectKindConvertUnits;
    theEffect.mUnitClass = inFrom;
    theEffect.mNewUnitClass = inTo;
    theEffect.mUnitSet = -1;
    theEffect.mTechnology = gUnitClassTable[inTo]->mTechnology;
    return theEffect;
}

EEPlayer* EEModFindPlayer(long inPlayer)
{
    if (inPlayer < 0 || (unsigned long)inPlayer >= gWorld.GetNumPlayers())
        return NULL;
    return gWorld.GetPlayer((unsigned long)inPlayer);
}

// The player's technology of that id -> NULL when it has none (an epoch is no technology here: the editor's switch
// is not an epoch's)
static EETechTreeNode* EEModFindTechnology(EEPlayer* inPlayer, long inID)
{
    if (inPlayer == NULL || inPlayer->GetTechTree() == NULL || (inID >= kTechEpochPrehistoric && inID < gEpochCount))
        return NULL;
    EETechTreeNode* theNode = inPlayer->GetTechTree()->Get(inID);
    return theNode != NULL && theNode->mData != NULL && theNode->mData->mID == inID ? theNode : NULL;
}

// Why the game's state is not a mod's to change now -> empty when it is
static std::string EEModWhyNoChange()
{
    if (EEModIsOutsideSimulation())
        return "a player's technologies or units changed from a handler that is not the simulation's (a presentation "
               "handler, tech_cost's, can_afford's or can_convert's, which the interface asks too, or "
               "lobby_key_needed's): the players' games would differ";
    if (EEModIsInScenarioEditor())
        return "a player's technologies or units changed in the scenario editor: they are the scenario's";
    return std::string();
}

bool EEModHasPlayer(long inPlayer)
{
    return EEModFindPlayer(inPlayer) != NULL;
}

bool EEModGetCivilization(long inPlayer, std::string& outName)
{
    EEPlayer* thePlayer = EEModFindPlayer(inPlayer);
    if (thePlayer == NULL)
        return false;
    outName = EEModScriptText(thePlayer->mCivilization.GetName());
    return true;
}

// A premade civilization's name is the string of its entry in the player's language (EEApplyCivilizationFile,
// EEMCivUpgradesPurchased), or its file's name where the game took the civilization as the player sent it (custom
// civilizations allowed); its upgrades are the file's, which the entry's checksum counts with the file's name
bool EEModGetPremadeCivilization(long inPlayer, std::string& outFile)
{
    EEPlayer* thePlayer = EEModFindPlayer(inPlayer);
    if (thePlayer == NULL)
        return false;
    UWideString theName = thePlayer->mCivilization.GetName();
    std::vector<unsigned short> theUpgrades = thePlayer->mCivilization.GetPurchasedUpgrades();
    for (unsigned long i = 0; i < gCivilizationManager.GetNumCivilizations(); i++) {
        const EECivilizationEntry& theEntry = gCivilizationManager.mCivilizations[i];
        UWideString theEntryName;
        if (theEntry.mNameID != 0)
            gResource->GetString(theEntry.mNameID, theEntryName);
        if (!theName.Equals(theEntryName) && !theName.Equals(theEntry.mFileName))
            continue;
        UWideString theFile(theEntry.mFileName);
        long theNameID;
        if (gCivilizationManager.MatchesPremadeCivilization(theFile, theFile, theUpgrades, &theNameID)) {
            outFile = EEModScriptText(theEntry.mFileName);
            return true;
        }
    }
    return false;
}

bool EEModGetTechnologyState(long inPlayer, long inID, bool& outIsResearched, bool& outIsShown)
{
    EETechTreeNode* theNode = EEModFindTechnology(EEModFindPlayer(inPlayer), inID);
    if (theNode == NULL)
        return false;
    outIsResearched = theNode->mIsResearched;
    outIsShown = !theNode->GetScenEditorObsoleted();
    return true;
}

bool EEModShowTechnology(long inPlayer, long inID, bool inIsShown, std::string& outWhy)
{
    outWhy = EEModWhyNoChange();
    if (!outWhy.empty())
        return false;
    EEPlayer* thePlayer = EEModFindPlayer(inPlayer);
    EETechTreeNode* theNode = EEModFindTechnology(thePlayer, inID);
    if (theNode == NULL) {
        outWhy = thePlayer == NULL ? "the game has no such player" : "the player has no technology of that id";
        return false;
    }
    if (inIsShown && EEModIsReplacingUnitTechnology(inPlayer, inID)) {
        outWhy = "the technology of a unit the player has in place of another, which that one's technology makes";
        return false;
    }
    // the cascade's nodes: the ones whose switch it turns
    EETechTree* theTree = thePlayer->GetTechTree();
    std::vector<long> theIDs;
    theTree->GetNodeIDs(theIDs);
    std::vector<EETechTreeNode*> theTurned;
    for (unsigned long i = 0; i < theIDs.size(); i++) {
        EETechTreeNode* theOther = theTree->Get(theIDs[i]);
        if (theOther != NULL && theOther->GetScenEditorObsoleted() == inIsShown)
            theTurned.push_back(theOther);
    }
    theNode->SetScenEditorObsoleted(!inIsShown, true);
    for (unsigned long i = 0; i < theTurned.size(); i++) {
        EETechTreeNode* theOther = theTurned[i];
        if (theOther->GetScenEditorObsoleted() == inIsShown)
            continue;
        // (a replacing unit's own technology shown by the cascade hidden again, as above)
        if (inIsShown && EEModIsReplacingUnitTechnology(inPlayer, theOther->mData->mID)) {
            theOther->SetScenEditorObsoleted(true, false);
            continue;
        }
        if (!inIsShown) {
            EEUnitClass* theClass = theOther->mData->mMakesUnit ? gUnitClassTable[theOther->mData->mUnitClass] : NULL;
            if (theClass != NULL)
                EEReplaceQueuedTechnology(thePlayer, theClass, kTechNone);
            continue;
        }
        for (unsigned long k = 0; k < theOther->mData->mPrerequisites.size(); k++) {
            EETechTreeNode* thePrerequisite = theTree->Get(theOther->mData->mPrerequisites[k]);
            if (thePrerequisite != NULL && thePrerequisite->mIsResearched)
                theTree->SetPrerequisite(theOther->mData->mID, theOther->mData->mPrerequisites[k]);
        }
        if (theOther->NeedsUnitMedia() && !theOther->mIsUnitMediaLoaded) {
            thePlayer->SetUnitClassMedia(theOther->mData->mUnitClass, 0x7f);
            theOther->mIsUnitMediaLoaded = true;
        }
    }
    theTree->UpdateInterface(false);
    return true;
}

bool EEModConvertUnits(long inPlayer, long inFrom, long inTo, std::string& outWhy)
{
    outWhy = EEModWhyNoChange();
    if (!outWhy.empty())
        return false;
    EEPlayer* thePlayer = EEModFindPlayer(inPlayer);
    if (thePlayer == NULL) {
        outWhy = "the game has no such player";
        return false;
    }
    const long theClasses[] = {inFrom, inTo};
    for (unsigned long i = 0; i < 2; i++) {
        long theClass = theClasses[i];
        if (theClass < 0 || (unsigned long)theClass >= gUnitClassTableSize || gUnitClassTable[theClass] == NULL ||
            (unsigned long)theClass >= thePlayer->mUnitClassUpgrades.size() ||
            thePlayer->mUnitClassUpgrades[theClass] == NULL) {
            outWhy = "no unit class of that number";
            return false;
        }
    }
    if (inFrom == inTo)
        return true;
    EEEventEffect theEffect = EEModConversionEffect(inFrom, inTo);
    ConvertEventUnits(&theEffect, inPlayer, 0, NULL);
    return true;
}
