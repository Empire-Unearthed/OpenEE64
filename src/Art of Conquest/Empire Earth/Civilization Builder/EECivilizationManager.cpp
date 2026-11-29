// Art of Conquest's functions of Empire Earth/Civilization Builder/EECivilizationManager.cpp (tools/game_switch.py):
// the civilization manager's civilization powers category (its loading, its upgrade ids and its levels)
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
#include "ee/EECivilization.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UIScrollBar.h"
#include "lle/UIListBox.h"
#include "lle/UILBString.h"
#include "ee/EECBUIListBox.h"
#include "ee/EECivilizationManager.h"
#include "ee/EEGameVariant.h"
#include "ee/EEStringIDs.h"

// The upgrade enumeration functors (RTTI EECMUpgradeFunctor, vtable 0x44bfec; EECMGetUpgrades, vtable 0x44bfe4; both
// local to this file; no virtual dtor: GetUpgrades' frame object is destroyed without a vptr store)
class EECMUpgradeFunctor {
public:
    virtual bool operator()(unsigned short inUpgrade, unsigned long inCategory, unsigned long inIndex) = 0;
};

class EECMGetUpgrades : public EECMUpgradeFunctor {
public:
    virtual bool operator()(unsigned short inUpgrade, unsigned long inCategory, unsigned long inIndex)
    {
        this->mUpgrades.push_back(inUpgrade);
        return true;
    }

    std::vector<unsigned short> mUpgrades;  // +0x04
};

// 0x28239e: one armor kind of inUpgrade raised by inValue of its class's base (at least 1) (provisional name)
void EECBUpgradeArmor(EEUnitClassUpgrade* inUpgrade, long inKind, float inValue);

// 0x24f0e9 (EEFOFindNewTargetNearOldTarget.cpp; as ee/EEUnitUtilities.h and EEWorld.cpp declare it)
void EEUpgradeHitPoints(EEUnitClassUpgrade* inUpgrade, long inType, float inFactor, EEPlayer* inPlayer);

// the civilization powers' category index (0x965568; set by Load, read by MakePowerUpgrade)
static unsigned long sPowersCategory;
// the civilization powers' level value (0x44bfcc; Load) (provisional name)
static const float kPowerLevelValue = 0.01f;

// FUNCTION: EXE 0x681514
// Reads the upgrade categories from the civilization file, then appends the civ powers category (one level per
// power 0x26..0x3c, cost from world table entry 0x56)
long EECivilizationManager::Load(FSFile* inFile)
{
    long theLastU00 = 0;
    long theLastU04 = 0;
    unsigned long theCount = 0;
    inFile->Open(kFileAccessRead);
    long theResult = inFile->Read(theCount);
    if (theResult == kErrorOK) {
        for (unsigned long i = 0; i < theCount; i++) {
            EECivilizationCategoryEntry theEntry;
            unsigned long theRead;
            memset(&theEntry, 0, sizeof(EECivilizationCategoryEntry));
            theResult = inFile->Read(reinterpret_cast<unsigned char*>(&theEntry), sizeof(EECivilizationCategoryEntry), theRead);
            if (!(theEntry.mIndex > 0))
                continue;
            this->AddCategory(theEntry);
            theLastU00 = theEntry.mDatabaseID;
            theLastU04 = theEntry.mIndex;
        }
        // the civilization powers' category: one level per power 0x26..0x3c
        EECivilizationCategoryEntry thePowers;
        memset(&thePowers, 0, sizeof(EECivilizationCategoryEntry));
        thePowers.mDatabaseID = theLastU00 + 1;
        thePowers.mIndex = theLastU04 + 1;
        thePowers.mNameID = IDS_SPECIAL_POWERS;
        thePowers.mUnitSet = 0x66;
        thePowers.mCost = gWorldTable.GetLongValue(0x56);
        EECivilizationUpgradeValue* theLevel = &thePowers.mLevels[0x25];
        unsigned long j = 0;
        while (j < 0x17) {
            EECivPower thePower = *gCivPowersManager.GetPowerRecord(j + 0x26);
            j++;
            theLevel->mBonus = thePower.mBonus;
            theLevel->mValue = kPowerLevelValue;
            theLevel++;
        }
        sPowersCategory = this->mCategoryCount;
        this->AddCategory(thePowers);
    }
    inFile->Close();
    return theResult;
}

// FUNCTION: EXE 0x681db1
// Builds the upgrade id of a civ power from its index
unsigned long EECivilizationManager::MakePowerUpgrade(unsigned char inIndex)
{
    return (inIndex & 0x3f) + (sPowersCategory << 6);
}

// FUNCTION: EXE 0x681ed3
// Applies one upgrade level to a player's unit class (attack, hit points, reload, armor, range and sight,
// speed, gathering, build time, cost ...); levels 0x26..0x3c apply the civ power instead
// upgrade index inIndex (1..0x17; 0x26..0x3c are the civilization powers) applied with inValue to inUpgrade, the
// class inUnitType of inPlayer (provisional name)
// port: theOther and the float theAdds are doubles: the original keeps them on the x87 stack, unrounded
void EECivilizationManager::ApplyUpgradeLevel(EEUnitClassUpgrade* inUpgrade, unsigned long inIndex, long inUnitType, float inValue,
                                     EEPlayer* inPlayer)
{
    // the current turn (a volatile read the original performs; its use is gone from the shipping build)
    unsigned long theTurn = gCommunications->GetNumberOfCTsProcessedInPhysics();
    if (inIndex > 0x25 && inIndex <= 0x3c) {
        gCivPowersManager.ApplyPower(inPlayer, inIndex);
        return;
    }
    if (inIndex == 5) {
        for (EEUnit* theUnit = inPlayer->mFirstUnit; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
            if (theUnit->mUnitClass->mUnitType == inUnitType)
                theUnit->SightOffHere();
        }
    }
    switch (inIndex) {
    case 1: {
        long theBase = inUpgrade->mUnitClass->mAttack;
        if (theBase != 0) {
            double theAdd = theBase * inValue;
            if (theAdd < 1.0f)
                theAdd = 1.0f;
            inUpgrade->mAttack += theAdd;
        }
        break;
    }
    case 2:
        EEUpgradeHitPoints(inUpgrade, inUnitType, inValue, inPlayer);
        break;
    case 3:
        inUpgrade->mReloadTime -= (long)(inUpgrade->mUnitClass->mReloadTime * inValue + 0.5f);
        break;
    case 4:
        EECBUpgradeArmor(inUpgrade, 0, inValue);
        EECBUpgradeArmor(inUpgrade, 1, inValue);
        EECBUpgradeArmor(inUpgrade, 2, inValue);
        EECBUpgradeArmor(inUpgrade, 3, inValue);
        EECBUpgradeArmor(inUpgrade, 4, inValue);
        EECBUpgradeArmor(inUpgrade, 5, inValue);
        break;
    case 5: {
        double theAdd = inUpgrade->mUnitClass->mRange * inValue;
        if (theAdd < 1.0f)
            theAdd = 1.0f;
        inUpgrade->SetRange(inUpgrade->mRange + theAdd);
        double theOther = inUpgrade->mUnitClass->mLineOfSight * inValue;
        if (theOther < 1.0f)
            theOther = 1.0f;
        inUpgrade->mLineOfSight += theOther;
        break;
    }
    case 6:
        inUpgrade->SetMaxVelocity(inUpgrade->mUnitClass->GetMaxVelocity() * inValue + inUpgrade->mMaxVelocity);
        break;
    case 7: {
        long theAdd = (long)(inUpgrade->mUnitClass->mFlightTime * inValue + 0.5f);
        if (theAdd < 1)
            theAdd = 1;
        inUpgrade->mFlightTime += theAdd;
        break;
    }
    case 8:
        inUpgrade->mAreaEffect += inUpgrade->mUnitClass->mAreaEffect * inValue;
        break;
    case 9:
        if (inUpgrade->mUnitClass->mCategory != kUnitCategoryNavalCitizen) {
            inUpgrade->mGatherTimes[5] -= (long)(inUpgrade->mUnitClass->mGatherTimes[5] * inValue + 0.5f);
            inUpgrade->mGatherTimes[4] -= (long)(inUpgrade->mUnitClass->mGatherTimes[4] * inValue + 0.5f);
        }
        break;
    case 10:
        inUpgrade->mGatherTimes[0] -= (long)(inUpgrade->mUnitClass->mGatherTimes[0] * inValue + 0.5f);
        break;
    case 11:
        inUpgrade->mGatherTimes[2] -= (long)(inUpgrade->mUnitClass->mGatherTimes[2] * inValue + 0.5f);
        break;
    case 12:
        inUpgrade->mGatherTimes[6] -= (long)(inUpgrade->mUnitClass->mGatherTimes[6] * inValue + 0.5f);
        break;
    case 13:
        inUpgrade->mGatherTimes[1] -= (long)(inUpgrade->mUnitClass->mGatherTimes[1] * inValue + 0.5f);
        break;
    case 14:
        inUpgrade->mGatherTimes[3] -= (long)(inUpgrade->mUnitClass->mGatherTimes[3] * inValue + 0.5f);
        break;
    case 15:
        inUpgrade->mBuildTimeScale *= 1.0f - inValue;
        break;
    case 16:
        inPlayer->mConversionFactor *= inValue;
        break;
    case 17:
        if (inUpgrade->mUnitClass->mCategory == kUnitCategoryNavalCitizen)
            inUpgrade->mGatherTimes[4] -= (long)(inUpgrade->mUnitClass->mGatherTimes[4] * inValue + 0.5f);
        break;
    case 18: {
        long theAdd = (long)(inUpgrade->mUnitClass->mRepairRate * inValue + 0.5f);
        if (theAdd < 1)
            theAdd = 1;
        inUpgrade->mRepairRate += theAdd;
        break;
    }
    case 19: {
        double theAdd = inUpgrade->mUnitClass->mAreaEffectScale * inValue;
        if (theAdd < 1.0f)
            theAdd = 1.0f;
        inUpgrade->mAreaEffectScale += theAdd;
        inPlayer->SuggestRecomputeAllAreaEffects();
        inPlayer->mSelectedGroup->ShowSelectionAreas();
        break;
    }
    case 20:
        inPlayer->mHighGroundBonus += inValue;
        break;
    case 21:
        inPlayer->GetPopulationLimit(0);
        inPlayer->mShareBonus += (long)(inPlayer->GetPopulationLimit(0) * inValue + 0.5f);
        inPlayer->GetPopulationLimit(0);
        break;
    case 23:
        inUpgrade->mCostScale *= 1.0f - inValue;
        break;
    }
    if (inIndex != 5)
        return;
    for (EEUnit* theUnit = inPlayer->mFirstUnit; theUnit != NULL; theUnit = static_cast<EEUnit*>(theUnit->mNext)) {
        if (theUnit->mUnitClass->mUnitType == inUnitType)
            theUnit->SightOnHere();
    }
}
