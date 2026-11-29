// C:\EEX\Empire Earth\Civilization Builder\EECivPowersManager.cpp (file name from the class; no __FILE__). The
// civilization powers table (RTTI EECivPowersManager, vtable 0x44c004): 0x2830d0..0x283b2e, then the
// std::vector<EECivPower> COMDATs. Unit flags: the exe module set.
// Here: ApplyPower, all of the original unit but the table (src/Art of Conquest/Mod/EECivPowersManager.cpp).
// DEVIATION (AoC as a mod): the original's one unit is two, so that the mod's native module has the table without
// this function, which uses members of the player and the tech tree only Art of Conquest's build has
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
// the graphic effects the 0x28 power loads (0x44bff8)
static const long sEffects[] = { 247, 256 };

// FUNCTION: EXE 0x6832a3
// Applies a bought civ power to a player: researches its technology, then the power's own effects
// (flaming/crusader upgrades, media loads, exploration sight pulse, mining limit, camouflage, expansionism settlements)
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
