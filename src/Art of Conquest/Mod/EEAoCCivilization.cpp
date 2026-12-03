// EEAoCCivilization: the civilization powers on offer and given (new unit, not in the original game). Art of
// Conquest's build has these texts in its own units and compiles none of this one; the module adds the powers'
// category to the game's (ee/EEModCivilizations.h), which Art of Conquest's EECivilizationManager::Load makes after the
// file's categories and its ApplyUpgradeLevel applies:
//   - the category: one level per power, 0x26..0x3c, its cost world value 0x56 (the game gives every category all 60
//     levels while a mod adds one, the number Art of Conquest's record has);
//   - its levels 0x26..0x3c apply their power (ApplyPower, below), every other level the game's;
//   - MakePowerUpgrade: the powers' category's upgrade of a power (Art of Conquest's text, with the category's number
//     recorded as it is made);
//   - EECivPowersManager::ApplyPower: Art of Conquest's text, but the research of the power's technology, which is the
//     one exe's EETechTree::Research (Art of Conquest's takes a researching unit too, here none).
#include <windows.h>
#include <mbstring.h>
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
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMessage.h"
#include "ee/EECommunications.h"
#include "lle/UITextLabel.h"
#include "lle/UResourceFile.h"
#include "ee/EmpireEarth.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEUIFMGMainGroup.h"
#include "ee/EEUIManager.h"
#include "ee/EEButtonObject.h"
#include "ee/EEUnitBehavior.h"
#include "ee/EEFormation.h"
#include "ee/EECivPowersManager.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEUnitVectorItem.h"
#include "ee/EEPhysics.h"
#include "ee/EEUICUnitIconBar.h"
#include "ee/EEUIFMGStatusBox.h"
#include "ee/EEUIFMGStatusButton.h"
#include "ee/EEUIEMGHotKeyStatusButton.h"

#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EECivilizationManager.h"
#include "ee/EEStringIDs.h"
#include "ee/EETechTreeTechID.h"
#include "ee/EEModNative.h"
#include "EEAoCMod.h"

// the civilization powers' category index (0x965568; set as the category is made, read by MakePowerUpgrade)
static unsigned long sPowersCategory;
// the civilization powers' level value (0x44bfcc) (provisional name)
static const float kPowerLevelValue = 0.01f;

// The civilization powers' category, as Art of Conquest's EECivilizationManager::Load (0x681514) makes it after the
// file's categories: one level per power 0x26..0x3c, its cost world table entry 0x56
static void EEAoCMakePowersCategory(unsigned long inCategory, EECivilizationCategoryEntry& ioEntry)
{
    ioEntry.mNameID = IDS_SPECIAL_POWERS;
    ioEntry.mUnitSet = 0x66;
    ioEntry.mCost = gWorldTable.GetLongValue(0x56);
    EECivilizationUpgradeValue* theLevel = &ioEntry.mLevels[kCivilizationFirstPowerLevel - 1];
    unsigned long j = 0;
    while (j < 0x17) {
        EECivPower thePower = *gCivPowersManager.GetPowerRecord(j + kCivilizationFirstPowerLevel);
        j++;
        theLevel->mBonus = thePower.mBonus;
        theLevel->mValue = kPowerLevelValue;
        theLevel++;
    }
    sPowersCategory = inCategory;
}

// The powers' category's level bought, as Art of Conquest's EECivilizationManager::ApplyUpgradeLevel (0x681ed3)
// applies it: levels 0x26..0x3c the civ power, every other level the game's
static bool EEAoCApplyPowersLevel(unsigned long inCategory, EEUnitClassUpgrade* inUpgrade, unsigned long inIndex,
                                  long inUnitType, float inValue, EEPlayer* inPlayer)
{
    if (inIndex >= kCivilizationFirstPowerLevel && inIndex <= 0x3c) {
        gCivPowersManager.ApplyPower(inPlayer, inIndex);
        return true;
    }
    return false;
}

void EEAoCRegisterPowersCategory(const EEModHost* inHost, const EEMod& inMod)
{
    EEModCivilizationCategory theCategory;
    theCategory.mName = "Special Powers";
    theCategory.mNumber = 27;   // (Art of Conquest's: after its file's 27 categories, as its upgrades' ids have it)
    theCategory.mMake = EEAoCMakePowersCategory;
    theCategory.mApplyLevel = EEAoCApplyPowersLevel;
    theCategory.mLevelNameID = NULL;   // (the game names a power: IDS_CIV_POWER_BASE and on)
    inHost->mAddCivilizationCategory(inMod, theCategory);
}

// Art of Conquest's EECivilizationManager::MakePowerUpgrade (0x681db1): the upgrade id of a civ power from its index
unsigned long EECivilizationManager::MakePowerUpgrade(unsigned char inIndex)
{
    return (inIndex & 0x3f) + (sPowersCategory << 6);
}

// the graphic effects the 0x28 power loads (0x44bff8)
static const long sEffects[] = { 247, 256 };

// Art of Conquest's EECivPowersManager::ApplyPower (0x6832a3): researches the power's technology (the one exe's
// EETechTree::Research), then the power's own effects (flaming/crusader upgrades, media loads, exploration sight
// pulse, mining limit, camouflage, expansionism settlements)
void EECivPowersManager::ApplyPower(EEPlayer* inPlayer, unsigned long inID)
{
    EECivPower thePower;
    if (this->GetPower(inID, thePower) == false)
        return;
    inPlayer->GetTechTree()->Research(thePower.mTechnology, NULL);
    EETechTreeNode* theNode;
    EESoundObject* theSound;
    EEGraphicEffect* theEffect;
    switch (inID) {
    case kCivPowerFlamingArrows:
        theNode = inPlayer->GetTechTree()->Get(kTechSimpleBowmanResearch);
        if (theNode && theNode->mIsResearched) {
            theNode = inPlayer->GetTechTree()->Get(kTechSimpleBowmanFlamingResearch);
            if (theNode)
                theNode->ResearchNode(NULL);
        }
        theNode = inPlayer->GetTechTree()->Get(kTechCompositeBowUpgrade);
        if (theNode && theNode->mIsResearched) {
            theNode = inPlayer->GetTechTree()->Get(kTechCompositeBowFlamingUpgrade);
            if (theNode)
                theNode->ResearchNode(NULL);
        }
        theNode = inPlayer->GetTechTree()->Get(kTechLongBowUpgrade);
        if (theNode && theNode->mIsResearched) {
            theNode = inPlayer->GetTechTree()->Get(kTechLongBowFlamingUpgrade);
            if (theNode)
                theNode->ResearchNode(NULL);
        }
        break;
    case kCivPowerSlavery:
        theSound = EESoundObject::Get(kSoundSlavery);
        if (theSound) {
            theSound->LoadMedia();
            inPlayer->AddLoadedMedia(theSound);
        }
        break;
    case kCivPowerPriestTower: {
        theSound = EESoundObject::Get(kSoundPriestTowerConvert);
        if (theSound) {
            theSound->LoadMedia();
            inPlayer->AddLoadedMedia(theSound);
        }
        for (long i = 0; i < 2; i++) {
            theEffect = EEGraphicEffect::Get(sEffects[i]);
            if (theEffect) {
                theEffect->LoadMedia();
                inPlayer->AddLoadedMedia(theEffect);
            }
        }
        break;
    }
    case kCivPowerCrusaders:
        theNode = inPlayer->GetTechTree()->Get(kTechShortSwordUpgrade);
        if (theNode && theNode->mIsResearched) {
            theNode = inPlayer->GetTechTree()->Get(kTechShortSwordUpgradeCrusaders);
            if (theNode)
                theNode->ResearchNode(NULL);
        }
        theNode = inPlayer->GetTechTree()->Get(kTechLongSwordUpgrade);
        if (theNode && theNode->mIsResearched) {
            theNode = inPlayer->GetTechTree()->Get(kTechLongSwordUpgradeCrusaders);
            if (theNode)
                theNode->ResearchNode(NULL);
        }
        theNode = inPlayer->GetTechTree()->Get(kTechKnightUpgrade);
        if (theNode && theNode->mIsResearched) {
            theNode = inPlayer->GetTechTree()->Get(kTechKnightUpgradeCrusaders);
            if (theNode)
                theNode->ResearchNode(NULL);
        }
        break;
    case kCivPowerExploration:
        inPlayer->PulseSight(false, thePower.mAmount, kUnitTypeTownCenter);
        inPlayer->PulseSight(false, thePower.mAmount, kUnitTypeCapitol);
        break;
    case kCivPowerAdvancedMining:
        inPlayer->mMiningLimit = thePower.mMiningLimit;
        break;
    case kCivPowerCamouflage:
        inPlayer->EnableCamouflagePower();
        break;
    case kCivPowerBundeswehr:
        theSound = EESoundObject::Get(kSoundLightning);
        if (theSound) {
            theSound->LoadMedia();
            inPlayer->AddLoadedMedia(theSound);
        }
        theSound = EESoundObject::Get(kSoundThunder2);
        if (theSound) {
            theSound->LoadMedia();
            inPlayer->AddLoadedMedia(theSound);
        }
        theEffect = EEGraphicEffect::Get(kGraphicEffectLightningUnit);
        if (theEffect) {
            theEffect->LoadMedia();
            inPlayer->AddLoadedMedia(theEffect);
        }
        theEffect = EEGraphicEffect::Get(kGraphicEffectDustEffect);
        if (theEffect) {
            theEffect->LoadMedia();
            inPlayer->AddLoadedMedia(theEffect);
        }
        theEffect = EEGraphicEffect::Get(kGraphicEffectDisintegrationAreaEffectIntermediate);
        if (theEffect) {
            theEffect->LoadMedia();
            inPlayer->AddLoadedMedia(theEffect);
        }
        break;
    case kCivPowerExpansionism:
        inPlayer->GetTechTree()->Get(kTechSettlement)->mIsAllowed = false;
        inPlayer->GetTechTree()->Get(kTechSettlement)->SetObsolete(true, false);
        inPlayer->GetTechTree()->Get(kTechTownCenter)->mIsAllowed = true;
        break;
    }
}
