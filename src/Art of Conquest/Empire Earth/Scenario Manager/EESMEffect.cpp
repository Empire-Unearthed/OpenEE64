// Art of Conquest's functions of Empire Earth/Scenario Manager/EESMEffect.cpp (tools/game_switch.py): Art of
// Conquest's scenario effects
#include <windows.h>
#include "lle/LowLevelEngine.h"
#include "lle/UWideString.h"
#include "ee/EESMDialogMessage.h"
#include "lle/FSFile.h"
#include <vector>
#include "ee/EEAreaUtilities.h"
#include "ee/EEScenarioManager.h"
#include "ee/EESMCondition.h"
#include <algorithm>
#include <mbstring.h>
#include <stdlib.h>
#include "ee/EESMEffect.h"
#include "ee/EESMObject.h"
#include "ee/EESMArea.h"
#include "ee/EESMTrigger.h"
#include "lle/USingleton.h"
#include "ee/EECalamityManager.h"   // (also defines DeleteVectorContents: ee/EEDeleteVectorContents.h)
#include "lle/UResourceFile.h"
#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUCAirplane.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEPhysics.h"
#include "ee/EEAIRandom.h"
#include "ee/EEDebugTrace.h"
#include "lle/SESoundManager.h"
#include "lle/FSFileSpec.h"
#include "GEWindow.h"
#include "ee/EECameraControl.h"
#include "ee/EEGraphics.h"
#include "ee/EEMouse.h"
#include "ee/EEUserInterface.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GEBitmap.h"
#include "lle/GEVertexArray.h"
#include "lle/GERhombus.h"
#include "lle/ISEntity.h"
#include "lle/UIEntity.h"
#include "lle/UIControl.h"
#include "lle/UIEvent.h"
#include "lle/UIEntityGroup.h"
#include "lle/UIBackground.h"
#include "lle/UIFontTable.h"
#include "lle/Input System.h"
#include "lle/ISKeyboard.h"
#include "lle/UIHotKey.h"
#include "lle/UIIMECandidate.h"
#include "lle/UIForm.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GERasterizer.h"
#include "lle/UIManager.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEGameSound.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "ee/EECommunications.h"
#include "ee/EECPBehavior.h"
#include "ee/EEEffectKindIDs.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "ee/EEAIArea.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEAIContinent.h"
#include "ee/EEAIRectangleArea.h"
#include "ee/EECPCombatManager.h"
#include "ee/EETown.h"
#include "ee/EECPUnitRequirement.h"
#include "ee/EECPCombatStrategy.h"
#include "ee/EECPAttackCommander.h"
#include "ee/EECPIntelligence.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEMap.h"
#include "ee/EEUUUnitFunctor.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EERandomMapClass.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEEffectManager.h"
#include "ee/EEEnvironmentManager.h"
#include "ee/EEMiniMap.h"
#include "lle/UIFormManager.h"
#include "ee/EEUISCIFormManager.h"
#include "ee/EECalamityClass.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EEUnitBehavior.h"
#include "ee/EEUGPatrol.h"
#include "ee/EEUGExplore.h"
#include "ee/EEPPatrolGroup.h"
#include "ee/EELocationCalamityClass.h"
#include "ee/EEUGCastCalamity.h"
#include "ee/EEUGUnloadTransport.h"
#include "ee/EEAirTrafficControl.h"
#include "ee/EEWUnitsOffMapInfo.h"
#include "ee/EEUnitCalamityClass.h"
#include "ee/EEUCTransport.h"
#include "ee/EEUGGather.h"
#include "ee/EEUGHealUnit.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUGLoadGarrison.h"
#include "ee/EEUGLoadTransport.h"
#include "ee/EEUnitVectorItem.h"
#include "ee/EEActiveGroup.h"             // EEActiveGroup::ClearGoal (inline)
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

void EEChangeUnit(unsigned long, bool, EEUnit*, long, unsigned long, bool, long);
void EEModifyUnitAttribute(unsigned long inAttribute, bool inPercentage, EEPlayer* inPlayer,
                EEUnitClassUpgrade* inUpgrade, long inAmount, long inMode);   // EESMObject.cpp 0x1c8871

extern EE_DATA bool& gInCinematic;                   // 0x5318e0 (EECameraControl.cpp's free-camera flag; provisional name)
extern EE_DATA char gEmptyString[];         // 0x4e5b98 (pooled "")

// Plain (non-folded) .rdata floats of this unit in the original (0x44608c, 0x446090, 0x446098), each read by one
// function; the pooled __real copies of the same values are separate (provisional names)
static const float kSMEHourFraction = 1.0f / 24.0f;

// EEComputerPlayer's scenario tuning setters (declared in ee/EEComputerPlayer.h): store the value, then mirror it
// into the civilization manager's map under the unit type. The local manager pointer makes all 34 exact (the
// original reloads ecx from +0xbc4 after the store). Emitted after SetAIVariable (0x1c1ca9..0x1c24c8).
inline void EEComputerPlayer::SetAntiAirMax(long inValue)
{
    this->mAntiAirMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeAA10Gun88mm] = inValue;
}

inline void EEComputerPlayer::SetAirportMax(long inValue)
{
    this->mAirportMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeAirport] = inValue;
}

inline void EEComputerPlayer::SetArcheryRangeMax(long inValue)
{
    this->mArcheryRangeMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeArcheryRange] = inValue;
}

inline void EEComputerPlayer::SetBarracksMax(long inValue)
{
    this->mBarracksMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeBarracks] = inValue;
}

inline void EEComputerPlayer::SetDockMax(long inValue)
{
    this->mDockMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeDock] = inValue;
}

inline void EEComputerPlayer::SetGranaryMax(long inValue)
{
    this->mGranaryMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeFarm] = inValue;
}

inline void EEComputerPlayer::SetHospitalMax(long inValue)
{
    this->mHospitalMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeHospital] = inValue;
}

inline void EEComputerPlayer::SetCyberFactoryMax(long inValue)
{
    this->mCyberFactoryMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeCyberFactory] = inValue;
}

inline void EEComputerPlayer::SetCyberLabMax(long inValue)
{
    this->mCyberLabMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeCyberLaboratory] = inValue;
}

inline void EEComputerPlayer::SetNavalYardMax(long inValue)
{
    this->mNavalYardMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeNavyYard] = inValue;
}

inline void EEComputerPlayer::SetSiegeFactoryMax(long inValue)
{
    this->mSiegeFactoryMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeSiegeFactory] = inValue;
}

inline void EEComputerPlayer::SetStableMax(long inValue)
{
    this->mStableMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeStable] = inValue;
}

inline void EEComputerPlayer::SetTankFactoryMax(long inValue)
{
    this->mTankFactoryMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeTankFactory] = inValue;
}

inline void EEComputerPlayer::SetTempleMax(long inValue)
{
    this->mTempleMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeTemple] = inValue;
}

inline void EEComputerPlayer::SetTowerMax(long inValue)
{
    this->mTowerMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeGuardTowerPaleo] = inValue;
}

inline void EEComputerPlayer::SetUniversityMax(long inValue)
{
    this->mUniversityMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeUniversity] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerAntiAirBuilding(long inValue)
{
    this->mUnitsPerAntiAirBuilding = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeAA10Gun88mm] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerAirport(long inValue)
{
    this->mUnitsPerAirport = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeAirport] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerArcheryRange(long inValue)
{
    this->mUnitsPerArcheryRange = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeArcheryRange] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerBarracks(long inValue)
{
    this->mUnitsPerBarracks = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeBarracks] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerDock(long inValue)
{
    this->mUnitsPerDock = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeDock] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerGranary(long inValue)
{
    this->mUnitsPerGranary = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeFarm] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerHospital(long inValue)
{
    this->mUnitsPerHospital = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeHospital] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerCyberFactory(long inValue)
{
    this->mUnitsPerCyberFactory = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeCyberFactory] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerCyberLab(long inValue)
{
    this->mUnitsPerCyberLab = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeCyberLaboratory] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerNavalYard(long inValue)
{
    this->mUnitsPerNavalYard = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeNavyYard] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerSiegeFactory(long inValue)
{
    this->mUnitsPerSiegeFactory = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeSiegeFactory] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerStable(long inValue)
{
    this->mUnitsPerStable = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeStable] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerTankFactory(long inValue)
{
    this->mUnitsPerTankFactory = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeTankFactory] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerTemple(long inValue)
{
    this->mUnitsPerTemple = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeTemple] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerTower(long inValue)
{
    this->mUnitsPerTower = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeGuardTowerPaleo] = inValue;
}

inline void EEComputerPlayer::SetUnitsPerUniversity(long inValue)
{
    this->mUnitsPerUniversity = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeUniversity] = inValue;
}

// FUNCTION: EXE 0x5bcb1f
// Sets, raises or lowers a player value: a resource, the population cap (also queued as a pending effect), difficulty,
// a scenario variable, a tribute or other statistic or the mining limit; any/all resources recurse per resource
void EESMEffect::SetPlayerAttribute(long inPlayer, unsigned long inAttribute, long inMode, long inAmount)
{
    EESMEffect theEffect;
    long theAmount = inAmount;
    if (inMode == kSMValueModeToDecreaseBy)
        theAmount = -theAmount;
    EEPlayer* thePlayer = gWorld.mPlayers[inPlayer];
    if (thePlayer == NULL)
        return;
    switch (inAttribute) {
    case kSMPlayerValueAnyResource:
        this->SetPlayerAttribute(inPlayer, gPhysics->GetRandom(2L, 6L), inMode, inAmount);
        break;
    case kSMPlayerValueAllResources: {
        for (unsigned long i = 2; i < 7; i++)
            this->SetPlayerAttribute(inPlayer, i, inMode, inAmount);
        break;
    }
    case kSMPlayerValueStone:
        if (inMode == kSMValueModeToExactly) thePlayer->mResourceCaps[kResourceStone] = theAmount;
        else thePlayer->mResourceCaps[kResourceStone] += theAmount;
        break;
    case kSMPlayerValueGold:
        if (inMode == kSMValueModeToExactly) thePlayer->mResourceCaps[kResourceGold] = theAmount;
        else thePlayer->mResourceCaps[kResourceGold] += theAmount;
        break;
    case kSMPlayerValueWood:
        if (inMode == kSMValueModeToExactly) thePlayer->mResourceCaps[kResourceWood] = theAmount;
        else thePlayer->mResourceCaps[kResourceWood] += theAmount;
        break;
    case kSMPlayerValueFood:
        if (inMode == kSMValueModeToExactly) thePlayer->mResourceCaps[kResourceFood] = theAmount;
        else thePlayer->mResourceCaps[kResourceFood] += theAmount;
        break;
    case kSMPlayerValueIron:
        if (inMode == kSMValueModeToExactly) thePlayer->mResourceCaps[kResourceIron] = theAmount;
        else thePlayer->mResourceCaps[kResourceIron] += theAmount;
        break;
    case kSMPlayerValueCurrentPop:
    case kSMPlayerValueUnitCount:
        break;
    case kSMPlayerValuePopCap: {
        long theLimit;
        if (inMode == kSMValueModeToExactly)
            theLimit = theAmount - gWorld.mPlayerPopulationLimit;
        else
            theLimit = thePlayer->mShareBonus + theAmount;
        thePlayer->mShareBonus = theLimit;
        theEffect.Copy(*this);
        theEffect.mPlayer = thePlayer->mPlayerID + 6;
        theEffect.mPlayerAttributeMode = 0;
        theEffect.mPlayerAttributeAmount = gWorld.mPlayerPopulationLimit + theLimit;
        gWorld.mScenarioManager->AddV134Effect(theEffect);
        break;
    }
    case kSMPlayerValueDifficultyLevel:
        if (thePlayer->mComputerPlayer != NULL) {
            if (inMode == kSMValueModeToExactly) {
                if (theAmount >= 3) theAmount = 2;
                thePlayer->mComputerPlayer->mDifficulty = theAmount;
            } else {
                theAmount += thePlayer->mComputerPlayer->mDifficulty;
                if (theAmount >= 3) theAmount = 2;
                if (theAmount < 0) theAmount = 0;
                thePlayer->mComputerPlayer->mDifficulty = theAmount;
            }
        }
        break;
    case kSMPlayerValueVariable0: case kSMPlayerValueVariable1: case kSMPlayerValueVariable2: case kSMPlayerValueVariable3: case kSMPlayerValueVariable4:
    case kSMPlayerValueVariable5: case kSMPlayerValueVariable6: case kSMPlayerValueVariable7: case kSMPlayerValueVariable8: case kSMPlayerValueVariable9:
        if (inMode == kSMValueModeToExactly)
            thePlayer->mScenarioVariables[inAttribute - 11] = theAmount;
        else
            thePlayer->mScenarioVariables[inAttribute - 11] += theAmount;
        break;
    case kSMPlayerValueStoneSent:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[2] = theAmount; thePlayer->mSavedGroups.Set(0x11, theAmount); }
        else thePlayer->AddTribute(0, 4, theAmount);
        break;
    case kSMPlayerValueStoneReceived:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[7] = theAmount; thePlayer->mSavedGroups.Set(0x12, theAmount); }
        else thePlayer->AddTribute(1, 4, theAmount);
        break;
    case kSMPlayerValueGoldSent:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[3] = theAmount; thePlayer->mSavedGroups.Set(0x11, theAmount); }
        else thePlayer->AddTribute(0, 5, theAmount);
        break;
    case kSMPlayerValueGoldReceived:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[8] = theAmount; thePlayer->mSavedGroups.Set(0x12, theAmount); }
        else thePlayer->AddTribute(1, 5, theAmount);
        break;
    case kSMPlayerValueWoodSent:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[1] = theAmount; thePlayer->mSavedGroups.Set(0x11, theAmount); }
        else thePlayer->AddTribute(0, 3, theAmount);
        break;
    case kSMPlayerValueWoodReceived:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[6] = theAmount; thePlayer->mSavedGroups.Set(0x12, theAmount); }
        else thePlayer->AddTribute(1, 3, theAmount);
        break;
    case kSMPlayerValueFoodSent:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[0] = theAmount; thePlayer->mSavedGroups.Set(0x11, theAmount); }
        else thePlayer->AddTribute(0, 2, theAmount);
        break;
    case kSMPlayerValueFoodReceived:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[5] = theAmount; thePlayer->mSavedGroups.Set(0x12, theAmount); }
        else thePlayer->AddTribute(1, 2, theAmount);
        break;
    case kSMPlayerValueIronSent:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[4] = theAmount; thePlayer->mSavedGroups.Set(0x11, theAmount); }
        else thePlayer->AddTribute(0, 6, theAmount);
        break;
    case kSMPlayerValueIronReceived:
        if (inMode == kSMValueModeToExactly) { thePlayer->mTributes[9] = theAmount; thePlayer->mSavedGroups.Set(0x12, theAmount); }
        else thePlayer->AddTribute(1, 6, theAmount);
        break;
    default:
        if (inAttribute - 30 < 31) {
            if (inMode == kSMValueModeToExactly)
                thePlayer->mSavedGroups.Set(inAttribute - 30, theAmount);
            else
                thePlayer->mSavedGroups.Reset(inAttribute - 29, theAmount);
        } else if (inAttribute - 61 == 0) {
            if (inMode == kSMValueModeToExactly) thePlayer->mMiningLimit = theAmount;
            else thePlayer->mMiningLimit += theAmount;
        }
        break;
    }
}

// FUNCTION: EXE 0x5bd5eb
// Runs the effect: an object action, a player action (victory, diplomacy, tech tree, camera, flare...), trigger state,
// media (sound, text, dialogue, chat), a game action (time of day, calamity, graphic effect, cinematic) or an AI action
// port: theSpeed is a double: the original keeps it on the x87 stack, unrounded
void EESMEffect::Execute(bool inIsCinematic)
{
    unsigned long theSample;
    std::vector<EEUnit*> theUnits;
    EESMDialogMessage theMessage;
    GE3DPoint thePoint;
    U2DPoint<long> theTile;
    GEColor theColor;
    FSFileSpec theSpec;
    UString theString1;
    UString theString2;
    UString thePath;
    UWideString theMediaText;
    UWideString theName;
    UWideString theText;
    std::vector<U2DPoint<long> > theTiles;
    EEScenarioManager* theManager = gWorld.mScenarioManager;
    EESMObject* theUnitObject = theManager->GetScenarioObject(this->mPlaceObject);
    EESMObject* theObject = theManager->GetScenarioObject(this->mObject);
    long theType = 0;
    EESMArea* theArea = theManager->GetArea(this->mPlaceArea);
    std::vector<long> thePlayers;
    std::vector<long> theOthers;
    unsigned long i;
    switch (this->mType) {
    case kSMEffectObject:
        switch (this->mObjectAction) {
        case kSMObjectActionCreate:
            this->CreateUnits();
            break;
        case kSMObjectActionFreeze:
            this->FreezeUnits(true);
            break;
        case kSMObjectActionUnfreeze:
            this->FreezeUnits(false);
            break;
        case kSMObjectActionKill:
            this->KillUnits(true);
            break;
        case kSMObjectActionRemove:
            this->KillUnits(false);
            break;
        case kSMObjectActionTaskObject:
            this->TaskUnitsToObject();
            break;
        case kSMObjectActionTaskArea:
            this->TaskUnitsToArea();
            break;
        case kSMObjectActionStance:
            this->SetUnitsStance();
            break;
        case kSMObjectActionOwner:
            this->SetUnitsOwner();
            break;
        case kSMObjectActionUnitAttribute:
        case kSMObjectActionClassAttribute:
            this->ChangeAttribute();
            break;
        case kSMObjectActionClassName:
            this->SetClassName();
            break;
        case kSMObjectActionFaceObject:
            this->FaceObject();
            break;
        }
        break;
    case kSMEffectPlayer:
        theManager->ChoosePlayer(this->mPlayer, &thePlayers, true);
        for (i = 0; i < thePlayers.size(); i++) {
            switch (this->mPlayerAction) {
            case kSMPlayerActionScriptCamera:
                if (gWorld.mCurrentPlayer == thePlayers[i])
                    this->ScriptCamera();
                break;
            case kSMPlayerActionVictory:
            case kSMPlayerActionDefeat:
                if (thePlayers[i] != 0 && gWorld.GetPlayer(thePlayers[i]) != NULL) {
                    if (!gWorld.GetPlayer(thePlayers[i])->mObserverMode) {
                        gWorld.GetPlayer(thePlayers[i])->SetGameResult(this->GetPlayerAction() == kSMPlayerActionVictory ? 1 : 2);
                        gWorld.RemovePlayerFromGame(this->mPlayerAction == kSMPlayerActionVictory, thePlayers[i]);
                    }
                    if (gWorld.GetPlayer(thePlayers[i])->mComputerPlayer != NULL)
                        gWorld.GetPlayer(thePlayers[i])->mComputerPlayer->SetActive(false);
                }
                break;
            case kSMPlayerActionDiplomacy: {
                EEPlayer* thePlayer = gWorld.GetPlayer(thePlayers[i]);
                if (thePlayer != NULL) {
                    theManager->ChoosePlayer(this->mDiplomacyPlayer, &theOthers, true);
                    for (unsigned long j = 0; j < theOthers.size(); j++) {
                        if (theOthers[j] == thePlayers[i])
                            continue;
                        gWorld.SetDiplomaticStance(thePlayer->mPlayerID, theOthers[j], this->mDiplomacy);
                        if (this->mDiplomacy != 1)
                            thePlayer->NoticeTargetPlayer(gWorld.GetPlayer(theOthers[j]), false);
                    }
                }
                break;
            }
            case kSMPlayerActionFadeIn:
                if (thePlayers[i] == gWorld.mCurrentPlayer)
                    gGraphics->PostFadeIn(3000);
                break;
            case kSMPlayerActionFadeOut:
                if (gInCinematic && thePlayers[i] == gWorld.mCurrentPlayer)
                    gGraphics->PostFadeOut(3000);
                break;
            case kSMPlayerActionSetAttributeLevel:
                this->SetPlayerAttribute(thePlayers[i], this->mPlayerAttribute, this->mPlayerAttributeMode, this->mPlayerAttributeAmount);
                break;
            case kSMPlayerActionModifyTechTree: {
                EEPlayer* thePlayer = gWorld.GetPlayer(thePlayers[i]);
                if (thePlayer != NULL) {
                    if (this->mIsAddTechnology) {
                        if (this->mTechnology < gEpochCount) {
                            long theEpoch = EEEpochNumber(this->mTechnology);   // DEVIATION: the file names it by stable id
                            if (thePlayer->GetTechTree()->mEndEpoch < theEpoch)
                                thePlayer->GetTechTree()->ResetEpochRange(thePlayer->GetTechTree()->mStartEpoch, theEpoch);
                            thePlayer->GetTechTree()->Get(theEpoch)->MakeAvailable();
                        } else {
                            EETechTreeNode* theNode = thePlayer->GetTechTree()->Get(this->mTechnology);
                            theNode->MakeAvailable();
                            theNode->mEpoch = 0;
                            theNode->mObsoleteEpoch = gEpochCount;
                            theNode->SetScenEditorObsoleted(false, false);
                            theNode->SetObsolete(false, false);
                            if (theNode->NeedsUnitMedia() == true && !theNode->mIsUnitMediaLoaded) {
                                thePlayer->SetUnitClassMedia(theNode->mData->mUnitClass, 0x7f);
                                theNode->mIsUnitMediaLoaded = true;
                            }
                            if (theNode->mData->mKind == 4)
                                thePlayer->GetTechTree()->mEpochsBeforeWonders = 0;
                            thePlayer->GetTechTree()->Research(this->mTechnology, NULL);
                        }
                    } else {
                        if (thePlayer->GetTechTree()->Get(this->mTechnology)->mData->mMakesUnit) {
                            EEUnitClass* theClass = gUnitClassTable[thePlayer->GetTechTree()->Get(this->mTechnology)->mData->mUnitClass];
                            if (theClass != NULL)
                                EEReplaceQueuedTechnology(thePlayer, theClass, 100000);
                        }
                        thePlayer->GetTechTree()->MakeObsolete(this->mTechnology);
                    }
                    theManager->AddV134Effect(*this);
                }
                break;
            }
            case kSMPlayerActionVisibilityOn: {
                EEPlayer* thePlayer = gWorld.GetPlayer(thePlayers[i]);
                if (thePlayer != NULL) {
                    thePlayer->mSeesAll = true;
                    if (thePlayer == gWorld.GetPlayer(gWorld.mCurrentPlayer))
                        gMiniMap->Redraw();
                }
                break;
            }
            case kSMPlayerActionVisibilityOff: {
                EEPlayer* thePlayer = gWorld.GetPlayer(thePlayers[i]);
                if (thePlayer != NULL) {
                    thePlayer->mSeesAll = false;
                    if (thePlayer == gWorld.GetPlayer(gWorld.mCurrentPlayer))
                        gMiniMap->Redraw();
                }
                break;
            }
            case kSMPlayerActionAwardCivPoints: {
                EEPlayer* thePlayer = gWorld.GetPlayer(thePlayers[i]);
                if (thePlayer != NULL) {
                    thePlayer->mCivilization.AddPoints(this->mCivPoints);
                    EESetCivBuilderButtonBlinking(true);
                    EESoundObject* theSound = EESoundObject::Get(kSoundTrumpets);
                    if (theSound != NULL)
                        theSound->Play();
                }
                break;
            }
            case kSMPlayerActionMiniMapFlare: {
                EEPlayer* thePlayer = gWorld.GetPlayer(thePlayers[i]);
                if (thePlayer != NULL) {
                    RTSTile* theMapTile;
                    if (this->mUsesLocationArea) {
                        EESMArea* theEventArea = theManager->GetArea(this->mLocationArea);
                        if (theEventArea->IsOffMap() || theEventArea->IsUnset())
                            break;
                        theTile = theEventArea->GetCenterTile();
                        theMapTile = gWorld.mMap->GetTile(theTile.GetX(), theTile.GetY());
                    } else {
                        EESMObject* theEventObject = theManager->GetScenarioObject(this->mLocationObject);
                        theEventObject->Evaluate(false);
                        EEUnit* theUnit = NULL;
                        for (i = 0; theUnit == NULL && i < theEventObject->GetUnitCount(); i++)
                            theUnit = gWorld.GetUnit(theEventObject->mUnits[i]);
                        if (theUnit == NULL)
                            break;
                        if (theUnit->mComplexUnit != NULL && theUnit->mComplexUnit->mContainer == NULL) {
                            theTile.mX = theUnit->mTileX;
                            theTile.mY = theUnit->mTileY;
                            theMapTile = theUnit->mTile;
                        } else {
                            theTile.mX = theUnit->mComplexUnit->mContainer->mTileX;
                            theTile.mY = theUnit->mComplexUnit->mContainer->mTileY;
                            theMapTile = theUnit->mComplexUnit->mContainer->mTile;
                        }
                    }
                    if (theMapTile != NULL)
                        thePlayer->mEvents.AddEvent(theTile, 3, thePlayer, -1, true);
                }
                break;
            }
            }
        }
        break;
    case kSMEffectTrigger: {
        EESMTrigger* theTrigger = theManager->GetTrigger(this->mTrigger);
        switch (this->mTriggerState) {
        case kSMTriggerStateOn:
            theTrigger->mConditionStartTime = 0;
            theTrigger->mIsOn = true;
            break;
        case kSMTriggerStateOff:
            theTrigger->mIsOn = false;
            break;
        case kSMTriggerStateFired:
            theTrigger->mHasFired = true;
            break;
        case kSMTriggerStateNotFired:
            theTrigger->mHasFired = false;
            break;
        }
        break;
    }
    case kSMEffectMedia:
        switch (this->mMediaAction) {
        case kSMMediaActionPlaySound: {
            if (gWorld.mGameOptions.mCampaignName.GetLength() > 0 && gWorld.mGameOptions.mCampaignChecksum > 0)
                thePath = gU52A280;
            else
                thePath = gEmptyString;
            unsigned long theInstance;
            EELoadSound("Sounds\\" + thePath + UString(this->mFileName), 0x31, theSample, theInstance, 0);
            if (!UIsNone32(theInstance))
                gSoundManager->RegisterOneShotSound(theSample, theInstance);
            break;
        }
        case kSMMediaActionChangeText: {
            EEUISCIFormManager* theForm = EEUISCIFormManager::Get();
            theMediaText = "\n";
            theMediaText += this->mDescription;
            switch (this->mTextObject) {
            case kSMMediaTextHints:
                if (this->mIsClearText == true)
                    theManager->mMediaStrings.mHints = UWideString(gEmptyString);
                else
                    theManager->mMediaStrings.mHints = theManager->mMediaStrings.mHints + theMediaText;
                break;
            case kSMMediaTextInstructions:
                if (this->mIsClearText == true)
                    theManager->mMediaStrings.mInstructions = UWideString(gEmptyString);
                else
                    theManager->mMediaStrings.mInstructions = theManager->mMediaStrings.mInstructions + theMediaText;
                break;
            case kSMMediaTextHistory:
                if (this->mIsClearText == true)
                    theManager->mMediaStrings.mHistory = UWideString(gEmptyString);
                else
                    theManager->mMediaStrings.mHistory = theManager->mMediaStrings.mHistory + theMediaText;
                break;
            }
            EESoundObject* theSound = EESoundObject::Get(kSoundTrumpets);
            if (theSound != NULL)
                theSound->Play();
            theForm->SetBlinking(true);
            break;
        }
        case kSMMediaActionSendDialogue:
            this->ExpandTokens(this->mMessage, theText);
            theManager->ChoosePlayer(this->mMessagePlayer, &thePlayers, true);
            for (i = 0; i < thePlayers.size(); i++) {
                if (thePlayers[i] == gWorld.mCurrentPlayer) {
                    theMessage.mText = theName;
                    theMessage.mText += theText;
                    theMessage.mDuration = this->mDuration * 1000;
                    theMessage.mIsCinematic = inIsCinematic;
                    theObject->Evaluate(false);
                    if (theObject->mUnits.size() > 0 && gWorld.GetUnit(theObject->mUnits[0]) != NULL) {
                        EEUnit* theUnit = gWorld.GetUnit(theObject->mUnits[0]);
                        if (theUnit != NULL) {
                            theMessage.mUnitType = theUnit->mUnitClass->mUnitType;
                            theMessage.mScrollSpeed = this->mIntValue1;
                            theMessage.mUnitID = theUnit->mUnitID;
                        }
                    } else
                        theMessage.mUnitType = 0;
                    if (gWorld.mGameOptions.mCampaignName.GetLength() > 0 && gWorld.mGameOptions.mCampaignChecksum > 0)
                        thePath = gU52A280;
                    else
                        thePath = gEmptyString;
                    theMessage.mSound = (const char*)(thePath + (const char*)this->mFileName);
                    gWorld.mScenarioManager->AddMessage(theMessage);
                } else
                    gUIManager->DisplayMessage(theMediaText, 1, NULL, NULL, true);
            }
            break;
        case kSMMediaActionSendChatMessage:
            this->ExpandTokens(this->mMessage, theText);
            theManager->ChoosePlayer(this->mMessagePlayer, &thePlayers, true);
            for (i = 0; i < thePlayers.size(); i++) {
                if (thePlayers[i] != gWorld.mCurrentPlayer)
                    continue;
                if (this->mDuration > 0)
                    gUserInterface->AddChatLogEntry(theColor, theName, theText, this->mDuration * 1000, 1);
                else {
                    // A chat message without a duration is shown in a message box: with its text (the box showed
                    // theMediaText, which only the Change Text action fills, so it was empty).
                    UWideString theChat = theName;
                    theChat += theText;
                    gUIManager->DisplayMessage(theChat, 1, NULL, NULL, true);
                }
            }
            break;
        }
        break;
    case kSMEffectGame:
        switch (this->mGameAction) {
        case kSMGameActionDaylightHour:
            gWorld.SetTimeOfDay((float)((this->mDaylightHour + 18) % 24) * kSMEHourFraction);
            break;
        case kSMGameActionDayPerNightCycleTime:
            if (this->mCycleTime > 0)
                gPhysics->mTimeOfDayRuns = true;
            else
                gPhysics->mTimeOfDayRuns = false;
            break;
        case kSMGameActionCalamity: {
            unsigned long theClassEnum = this->mPlacedEffect;
            if (theClassEnum == 0)
                theClassEnum = gPhysics->GetRandom(1L, 0x21L);
            EECalamityClass* theClass = USingleton<EECalamityManager>::GetInstance()->GetCalamityClass(
                (EECalamityEnum)theClassEnum);
            if (theClass == NULL)
                break;
            if (!USingleton<EECalamityManager>::GetInstance()->GetCalamityType((EECalamityEnum)theClassEnum, theType))
                break;
            switch (theType) {
            case 1:
                if (theClass->CanCastAt(NULL, thePoint, 0, 0, true, NULL) == 0)
                    USingleton<EECalamityManager>::GetInstance()->CreateGlobalCalamity(theClassEnum, 0, 0);
                break;
            case 2:
                if (this->mUsesPlaceArea && theArea != NULL) {
                    if (!theArea->IsUnset() && !theArea->IsOffMap()) {
                        theArea->GetTiles(theTiles);
                        EEAIRandomShuffle(theTiles.begin(), theTiles.end());
                        if (theTiles.size() > 0
                            && theClass->CanCastAt(NULL, thePoint, theTiles[0].GetX(), theTiles[0].GetY(), true, NULL) == 0)
                            USingleton<EECalamityManager>::GetInstance()->CreateLocationCalamity(theClassEnum, -1,
                                theTiles[0].GetX(), theTiles[0].GetY(), 0);
                    }
                } else if (!this->mUsesPlaceArea && theUnitObject != NULL && theUnitObject->Evaluate(false)) {
                    for (i = 0; i < theUnitObject->mUnits.size(); i++) {
                        EEUnit* theUnit = gWorld.GetUnit(theUnitObject->GetUnitAt(i));
                        if (theUnit != NULL
                            && theClass->CanCastAt(NULL, thePoint, theUnit->mTileX, theUnit->mTileY, true, theUnit) == 0)
                            USingleton<EECalamityManager>::GetInstance()->CreateLocationCalamity(theClassEnum, -1,
                                theUnit->mTileX, theUnit->mTileY, 0);
                    }
                }
                break;
            case 3:
                if (theUnitObject != NULL && !this->mUsesPlaceArea && theUnitObject->Evaluate(false)) {
                    for (i = 0; i < theUnitObject->mUnits.size(); i++) {
                        EEUnit* theUnit = gWorld.GetUnit(theUnitObject->mUnits[i]);
                        if (theUnit != NULL
                            && theClass->CanCastAt(NULL, thePoint, theUnit->mTileX, theUnit->mTileY, true, theUnit) == 0)
                            USingleton<EECalamityManager>::GetInstance()->CreateUnitCalamity(theClassEnum, -1,
                                theUnitObject->mUnits[i], 0);
                    }
                }
                if (this->mUsesPlaceArea && theArea != NULL && !theArea->IsUnset() && !theArea->IsOffMap()) {
                    theUnits.clear();
                    theArea->GetTiles(theTiles);
                    for (i = 0; i < theTiles.size(); i++) {
                        EEMapTile* theMapTile = gWorld.mMap->GetTile(theTiles[i].GetX(), theTiles[i].GetY());
                        if (theMapTile == NULL)
                            continue;
                        for (RTSTileUnitNode* theNode = theMapTile->mUnits; theNode != NULL; theNode = theNode->mNext) {
                            EEUnit* theUnit = theNode->mUnit;
                            if (theUnit == NULL || std::find(theUnits.begin(), theUnits.end(), theUnit) != theUnits.end()
                                || theClass->CanCastAt(NULL, thePoint, theTiles[0].GetX(), theTiles[0].GetY(), true, theUnit) != 0)
                                continue;
                            USingleton<EECalamityManager>::GetInstance()->CreateUnitCalamity(theClassEnum, -1,
                                theUnit->GetUnitID(), 0);
                            theUnits.push_back(theUnit);
                        }
                    }
                }
                break;
            }
            break;
        }
        case kSMGameActionGraphicEffect: {
            EEGraphicEffect* theEffect = EEGraphicEffect::Get(this->mPlacedEffect);
            theType = this->mUsesPlaceArea ? 2 : 3;
            if (theEffect == NULL)
                break;
            theEffect->Load(false);
            switch (theType) {
            case 2:
                if (this->mUsesPlaceArea && theArea != NULL && !theArea->IsUnset() && !theArea->IsOffMap()) {
                    theArea->GetTiles(theTiles);
                    if (theEffect->mKind == kEffect3DRain || theEffect->mKind == kEffect3DSnow)
                        gEffectManager->CreateWeatherEffect(theTiles, theEffect, NULL);
                    else {
                        EEAIRandomShuffle(theTiles.begin(), theTiles.end());
                        if (theTiles.size() > 0 && gWorld.mMap->GetTile(theTiles[0].GetX(), theTiles[0].GetY()) != NULL) {
                            thePoint.mX = (float)theTiles[0].GetX() + 0.5f;
                            thePoint.mY = (float)theTiles[0].GetY() + 0.5f;
                            thePoint.mZ = gWorld.mMap->GetTile(theTiles[0].GetX(), theTiles[0].GetY())->GetHeight();
                            long theTerrain = gWorld.mMap->GetTile(theTiles[0].GetX(), theTiles[0].GetY())->mTerrainType;
                            if (theTerrain == kTerrainDeepWater || theTerrain == kTerrainShallowWater)
                                thePoint.mZ = 0.0f;
                            gEffectManager->CreatePlacedEffect(thePoint, theEffect, NULL);
                        }
                    }
                }
                break;
            case 3:
                if (theUnitObject != NULL && !this->mUsesPlaceArea && theUnitObject->Evaluate(false)) {
                    for (i = 0; i < theUnitObject->mUnits.size(); i++) {
                        EEUnit* theUnit = gWorld.GetUnit(theUnitObject->mUnits[i]);
                        if (theUnit == NULL)
                            continue;
                        if ((theEffect->mKind == kEffect3DTracers || theEffect->mKind == kEffect3DShells || theEffect->mKind == kEffect2DWinterBreath
                             || theEffect->mKind == kEffect2DSmokeMuzzleBlast)
                            && theUnit->mComplexUnit != NULL && i + 1 < theUnitObject->mUnits.size()
                            && gWorld.GetUnit(theUnitObject->mUnits[i + 1]) != NULL)
                            gEffectManager->CreateEffectBetweenUnits(theUnit, gWorld.GetUnit(theUnitObject->mUnits[i + 1]),
                                                                     theEffect, NULL);
                        else if (theEffect->mKind == kEffect3DMarchingLine && i + 1 < theUnitObject->mUnits.size()
                                 && gWorld.GetUnit(theUnitObject->mUnits[i + 1]) != NULL)
                            gEffectManager->CreateEffectBetweenUnits(theUnit, gWorld.GetUnit(theUnitObject->mUnits[i + 1]),
                                                                     theEffect, NULL);
                        else
                            gEffectManager->CreateUnitEffect(theUnit, theEffect, NULL, false, 0, 0);
                    }
                }
                break;
            }
            theEffect->Unload();
            break;
        }
        case kSMGameActionStartCinematicMode: {
            theManager->StartCinematic();
            // the original rounds x * 0.1f and then adds 0.1f (fmul; fadd); the one-expression form is
            // refactored by VC6 into (x + 1.0f) * 0.1f, one rounding fewer
            double theSpeed = (float)this->mDaylightHour * 0.1f;
            theSpeed += 0.1f;
            gWorld.SetGameSpeed(theSpeed);
            break;
        }
        case kSMGameActionEndCinematicMode:
            if (!theManager->mIsShowingDialog && theManager->GetNumMessages() == 0)
                theManager->EndCinematic();
            else
                theManager->SetTimedEffectHasRun(this, false);
            break;
        case kSMGameActionAmbientWeather:
            if (gWorld.mEnvironmentManager != NULL)
                gWorld.mEnvironmentManager->SetEnabled(this->mIsOn);
            break;
        }
        break;
    case kSMEffectAI:
        switch (this->mAIAction) {
        case kSMAIActionModifyAIMilitaryTarget:
            this->ModifyAIMilitaryTarget();
            break;
        case kSMAIActionCreateAIMilitaryGroup:
            this->CreateAIMilitaryGroup();
            break;
        case kSMAIActionBuildObject:
            this->BuildObject();
            break;
        case kSMAIActionMaintainObject:
            this->MaintainObject();
            break;
        case kSMAIActionSetAIToggle:
            this->SetAIToggle();
            break;
        case kSMAIActionSetAIVariable:
            this->SetAIVariable();
            break;
        case kSMAIActionSetFavoriteUnits:
            this->SetFavoriteUnits();
            break;
        }
        break;
    }
}

// FUNCTION: EXE 0x5c0cc9
// Sets one AI tuning value (mAIAttribute) on each chosen computer player from mIntValue1/2 and mFloatValue; most
// building-count settings are also queued as pending effects
// Calls the 34 EEComputerPlayer inline setters (COMDATs 0x1c1ca9..0x1c24c8, emitted after it)
void EESMEffect::SetAIVariable()
{
    std::vector<long> thePlayers;
    EESMEffect theEffect;
    bool theDeferred = false;
    gWorld.mScenarioManager->ChoosePlayer(this->mPlayer, &thePlayers, true);
    for (unsigned long i = 0; i < thePlayers.size(); ++i) {
        EEPlayer* theBasePlayer = gWorld.GetPlayer(thePlayers[i]);
        if (theBasePlayer == NULL || theBasePlayer->IsHuman())
            continue;
        // Original dispatch uses the computer-player-only tuning and manager members after its player-kind test.
        EEComputerPlayer* thePlayer = static_cast<EEComputerPlayer*>(theBasePlayer);
        long theValue;
        switch(this->mAIAttribute) {
        case kCPBehaviorInitialAttackDelay:
            thePlayer->mInitialAttackDelayMax = max(this->mIntValue1, this->mIntValue2);
            thePlayer->mInitialAttackDelayMin = min(this->mIntValue1, this->mIntValue2);
            break;
        case kCPBehaviorAttackDelayModifier:
            thePlayer->mDifficulty = this->mIntValue1;
            break;
        case kCPBehaviorTroopsToAssistAllies:
            thePlayer->mAssistAlliesDelayEasy = this->mIntValue1 * 60000;
            thePlayer->mAssistAlliesDelayMedium = this->mIntValue1 * 60000;
            theValue = (long)(this->mFloatValue * 60000.0f);
            thePlayer->mAssistAlliesDelayHard = theValue;
            break;
        case kCPBehaviorAttackFrequency:
            thePlayer->mAttackFrequencyMin = min(this->mIntValue1, this->mIntValue2);
            thePlayer->mAttackFrequencyMax = max(this->mIntValue1, this->mIntValue2);
            thePlayer->SetNextAttackTime(gPhysics->mGameTime);
            break;
        case kCPBehaviorAttackFrequencyModifier:
            thePlayer->mAttackFrequencyModifierEasy = this->mIntValue1;
            thePlayer->mAttackFrequencyModifierHard = this->mIntValue2;
            break;
        case kCPBehaviorNumberOfLandExplorers:
            thePlayer->mNumLandExplorers = this->mIntValue1;
            break;
        case kCPBehaviorNumberOfSeaExplorers:
            thePlayer->mNumSeaExplorers = this->mIntValue1;
            break;
        case kCPBehaviorNumberOfAirExplorers:
            thePlayer->mNumAirExplorers = this->mIntValue1;
            break;
        case kCPBehaviorAttackGroupModifier:
            thePlayer->mAttackGroupModifierEasy = this->mIntValue1;
            thePlayer->mAttackGroupModifierMedium = this->mIntValue1;
            theValue = (long)this->mFloatValue;
            thePlayer->mAttackGroupModifierHard = theValue;
            break;
        case kCPBehaviorCountWeights:
            thePlayer->mMilitaryCountWeight = (float)this->mIntValue1 * 0.01f;
            thePlayer->mMilitaryCountWeight = (float)this->mIntValue2 * 0.01f;
            break;
        case kCPBehaviorAttackGroupSize:
            thePlayer->mAttackGroupSizeMin = min(this->mIntValue1, this->mIntValue2);
            thePlayer->mAttackGroupSizeMax = max(this->mIntValue1, this->mIntValue2);
            break;
        case kCPBehaviorResourceDropOffDistance:
            thePlayer->mDropOffDistance = this->mIntValue1;
            break;
        case kCPBehaviorResearchFrequency:
            thePlayer->mResearchFrequency = this->mIntValue1;
            break;
        case kCPBehaviorUnitSelectedForImprovements:
            thePlayer->mNumImprovedUnitTypes = this->mIntValue1;
            break;
        case kCPBehaviorUnitAttributesSelectedForImprovements:
            thePlayer->mNumImprovedAttributes = this->mIntValue1;
            break;
        case 0x10:
            thePlayer->mLD7C = min(this->mIntValue1, this->mIntValue2);
            thePlayer->mLD78 = max(this->mIntValue1, this->mIntValue2);
            break;
        case kCPBehaviorInitialAttackDelayPerEpoch:
            thePlayer->mInitialAttackDelayPerEpoch = this->mIntValue1;
            break;
        case kCPBehaviorAttackFrequencyBoundaries:
            thePlayer->mAttackDelayFloor = min(this->mIntValue1, this->mIntValue2);
            thePlayer->mAttackDelayCeiling = max(this->mIntValue1, this->mIntValue2);
            break;
        case kCPBehaviorDefensiveUnitCap:
            thePlayer->mDefensiveUnitCap = this->mFloatValue;
            break;
        case kCPBehaviorAttackFrequencyBoundary:
            thePlayer->mAttackFrequencyFloor = min(this->mIntValue1, this->mIntValue2);
            thePlayer->mAttackFrequencyCeiling = max(this->mIntValue1, this->mIntValue2);
            break;
        case kCPBehaviorAttackFrequencyPerEpoch:
            thePlayer->mAttackFrequencyPerEpoch = this->mFloatValue;
            break;
        case kCPBehaviorResearchFrequencyModifier:
            thePlayer->mResearchFrequencyModifierEasy = this->mIntValue1;
            thePlayer->mResearchFrequencyModifierHard = this->mIntValue2;
            break;
        case kCPBehaviorAttackEnemy:
            thePlayer->mAttackEnemyChance = this->mIntValue1;
            break;
        case kCPBehaviorAttackToClaimResource:
            thePlayer->mAttackToClaimResourceChance = this->mIntValue1;
            break;
        case kCPBehaviorAttackForRevenge:
            thePlayer->mAttackForRevengeChance = this->mIntValue1;
            break;
        case kCPBehaviorEpochFrequency:
            thePlayer->mEpochFrequencyMin = min(this->mIntValue1, this->mIntValue2);
            thePlayer->mEpochFrequencyMax = max(this->mIntValue1, this->mIntValue2);
            break;
        case kCPBehaviorDesiredNumberOfBarracks:
        {
            thePlayer->SetUnitsPerBarracks(this->mIntValue1);
            thePlayer->SetBarracksMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfArcheryRanges:
        {
            thePlayer->SetUnitsPerArcheryRange(this->mIntValue1);
            thePlayer->SetArcheryRangeMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfStables:
        {
            thePlayer->SetUnitsPerStable(this->mIntValue1);
            thePlayer->SetStableMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfDocks:
        {
            thePlayer->SetUnitsPerDock(this->mIntValue1);
            thePlayer->SetDockMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfSiegeFactories:
        {
            thePlayer->SetUnitsPerSiegeFactory(this->mIntValue1);
            thePlayer->SetSiegeFactoryMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfNavalYards:
        {
            thePlayer->SetUnitsPerNavalYard(this->mIntValue1);
            thePlayer->SetNavalYardMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfAirports:
        {
            thePlayer->SetUnitsPerAirport(this->mIntValue1);
            thePlayer->SetAirportMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfCyberFactories:
        {
            thePlayer->SetUnitsPerCyberFactory(this->mIntValue1);
            thePlayer->SetCyberFactoryMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfUniversities:
        {
            thePlayer->SetUnitsPerUniversity(this->mIntValue1);
            thePlayer->SetUniversityMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfTemples:
        {
            thePlayer->SetUnitsPerTemple(this->mIntValue1);
            thePlayer->SetTempleMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfHospitals:
        {
            thePlayer->SetUnitsPerHospital(this->mIntValue1);
            thePlayer->SetHospitalMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfGranaries:
        {
            thePlayer->SetUnitsPerGranary(this->mIntValue1);
            thePlayer->SetGranaryMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfCyberLaboratories:
        {
            thePlayer->SetUnitsPerCyberLab(this->mIntValue1);
            thePlayer->SetCyberLabMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorDesiredNumberOfSpaceDocks:
        {
            thePlayer->SetUnitsPerSpaceDock(this->mIntValue1);
            thePlayer->SetSpaceDockMax(UMFloatToLong(this->mFloatValue));
            theDeferred = true;
            break;
        }
        case kCPBehaviorNumberOfMilitaryUnitsToTrain:
            thePlayer->mMilitaryPopPercentage = this->mFloatValue;
            break;
        case kCPBehaviorSpecializedUnitPercentage:
            thePlayer->mSpecializedUnitPercentage = this->mFloatValue;
            break;
        case kCPBehaviorMaximumAttackResponseRange:
            thePlayer->mMaxAttackResponseRange = this->mFloatValue;
            break;
        case kCPBehaviorPriestUsage:
            thePlayer->mPriestMaxPerGroup = this->mIntValue1;
            thePlayer->mPriestChance = (float)this->mIntValue2 * 0.01f;
            thePlayer->mPriestPopPercentage = this->mFloatValue;
            break;
        case kCPBehaviorProphetUsage:
            thePlayer->mProphetMaxPerGroup = this->mIntValue1;
            thePlayer->mProphetChance = (float)this->mIntValue2 * 0.01f;
            thePlayer->mProphetPopPercentage = this->mFloatValue;
            break;
        case kCPBehaviorHeroUsage:
            thePlayer->mHeroMaxPerGroup = this->mIntValue1;
            thePlayer->mHeroChance = (float)this->mIntValue2 * 0.01f;
            thePlayer->mHeroPopPercentage = this->mFloatValue;
            break;
        case kCPBehaviorCarrierUsage:
            thePlayer->mCarrierMaxPerGroup = this->mIntValue1;
            thePlayer->mCarrierChance = (float)this->mIntValue2 * 0.01f;
            thePlayer->mCarrierPopPercentage = this->mFloatValue;
            break;
        case kCPBehaviorRPSSelectionNonIslands:
            thePlayer->mRPSSelectionNonIslands = this->mFloatValue;
            break;
        case kCPBehaviorEnableStockCivilization:
            thePlayer->mEnableStockCivilization = this->mIntValue1;
            break;
        case kCPBehaviorEnableStockResource:
            thePlayer->mEnableStockResource = this->mIntValue1;
            break;
        case kCPBehaviorEnableStockResearch:
            thePlayer->mEnableStockResearch = this->mIntValue1;
            break;
        case kCPBehaviorEnableStockProduction:
            thePlayer->mEnableStockProduction = this->mIntValue1;
            break;
        case kCPBehaviorEnableStockBuild:
            thePlayer->mEnableStockBuild = this->mIntValue1;
            break;
        case 0x3c:
            thePlayer->mLE80 = this->mIntValue1;
            break;
        case kCPBehaviorEnableStockDefense:
            thePlayer->mEnableStockDefense = this->mIntValue1;
            break;
        case kCPBehaviorEnableStockExploration:
            thePlayer->mEnableStockExploration = this->mIntValue1;
            break;
        case kCPBehaviorEnableStockCombat:
            thePlayer->mEnableStockCombat = this->mIntValue1;
            break;
        case kCPBehaviorManagerEpochAdvanceWait:
            thePlayer->mManagerEpochAdvanceWait = this->mIntValue1;
            break;
        case kCPBehaviorManagerAttackWait:
            thePlayer->mManagerAttackWait = this->mIntValue1;
            break;
        case kCPBehaviorMaxEnabledManagers:
            thePlayer->mMaxEnabledManagers = this->mIntValue1;
            break;
        case kCPBehaviorUnitCostReductionMedium:
            thePlayer->mUnitCostMedium = this->mFloatValue * 0.01f;
            break;
        case kCPBehaviorEnableInterval:
            thePlayer->mEnableInterval = this->mFloatValue;
            break;
        case kCPBehaviorAidThreatThreshold:
            thePlayer->mAidThreatThreshold = this->mFloatValue;
            break;
        case kCPBehaviorGuardChokepointPercentage:
            thePlayer->mGuardChokepointPercentage = this->mFloatValue;
            break;
        case kCPBehaviorGuardContinentPercentage:
            thePlayer->mGuardContinentPercentage = this->mFloatValue;
            break;
        case kCPBehaviorGuardHighGroundPercentage:
            thePlayer->mGuardHighGroundPercentage = this->mFloatValue;
            break;
        case kCPBehaviorGuardTownLandPercentage:
            thePlayer->mGuardTownLandPercentage = this->mFloatValue;
            break;
        case 0x4a:
            thePlayer->mFC44 = this->mFloatValue;
            break;
        case 0x4b:
            thePlayer->mFC50 = this->mFloatValue;
            break;
        case 0x4c:
            thePlayer->mFC58 = this->mFloatValue;
            break;
        case kCPBehaviorGuardChokepointAirPercentage:
            thePlayer->mGuardChokepointAirPercentage = this->mFloatValue;
            break;
        case kCPBehaviorGuardTownPercentage:
            thePlayer->mGuardTownPercentage = this->mFloatValue;
            break;
        case 0x4f:
            thePlayer->mFC38 = this->mFloatValue;
            break;
        case 0x50:
            thePlayer->mFC40 = this->mFloatValue;
            break;
        case 0x51:
            thePlayer->mFC4C = this->mFloatValue;
            break;
        case kCPBehaviorGuardWaterwayPercentage:
            thePlayer->mGuardWaterwayPercentage = this->mFloatValue;
            break;
        case 0x53:
            thePlayer->mFC3C = this->mFloatValue;
            break;
        case 0x54:
            thePlayer->mFC48 = this->mFloatValue;
            break;
        case 0x55:
            thePlayer->mFC54 = this->mFloatValue;
            break;
        case kCPBehaviorNumChokePointsToGuard:
            thePlayer->mNumChokePointsToGuard = this->mIntValue1;
            break;
        case kCPBehaviorDefenseGroupSizeModifierPercentage:
            thePlayer->mDefenseGroupSizeMin = min(this->mIntValue1, this->mIntValue2);
            thePlayer->mDefenseGroupSizeMax = max(this->mIntValue1, this->mIntValue2);
            break;
        case kCPBehaviorDefensiveUnitUpdate:
            thePlayer->mDefensiveUnitUpdateEasy = this->mIntValue1;
            thePlayer->mDefensiveUnitUpdateMedium = this->mIntValue2;
            theValue = (long)this->mFloatValue;
            thePlayer->mDefensiveUnitUpdateHard = theValue;
            break;
        case kCPBehaviorInitialDelayInReplenishmentDefenseUnits:
            thePlayer->mReplenishDelayMin = min(this->mIntValue1, this->mIntValue2);
            thePlayer->mReplenishDelayMax = max(this->mIntValue1, this->mIntValue2);
            break;
        case kCPBehaviorTownGuardPercentage:
            thePlayer->mTownGuardPercentage = this->mFloatValue;
            break;
        case kCPBehaviorComputerVsComputerAggression:
            thePlayer->mComputerAggression = this->mFloatValue;
            break;
        case kCPBehaviorDesiredNumberOfTowers:
        {
            thePlayer->SetUnitsPerTower(this->mIntValue1);
            thePlayer->SetTowerMax(UMFloatToLong(this->mFloatValue));
            break;
        }
        case kCPBehaviorEpochFrequencyModifier:
        case kCPBehaviorUnitCostReductionEasyAndHard:
            thePlayer->mEpochFrequencyModifierEasy = this->mIntValue1;
            thePlayer->mEpochFrequencyModifierHard = this->mIntValue2;
            break;
        case kCPBehaviorExpansionTimer:
        {
            thePlayer->mExpansionTimerEasy = this->mIntValue1;
            thePlayer->mExpansionTimerMedium = this->mIntValue2;
            long theRoundedValue = UMFloatToLong(this->mFloatValue);
            thePlayer->mExpansionTimerHard = theRoundedValue;
            break;
        }
        case kCPBehaviorPopulationLimitAdjustment:
        {
            thePlayer->mPopLimitAdjustmentEasy = this->mIntValue1;
            thePlayer->mPopLimitAdjustmentMedium = this->mIntValue2;
            long theRoundedValue = UMFloatToLong(this->mFloatValue);
            thePlayer->mPopLimitAdjustmentHard = theRoundedValue;
            break;
        }
        case kCPBehaviorTownCenterUpgradeTimer:
            thePlayer->mTownCenterUpgradeTimer = this->mIntValue1;
            break;
        case kCPBehaviorCapitolUpgradeTimer:
            thePlayer->mCapitolUpgradeTimer = this->mIntValue1;
            break;
        case kCPBehaviorEpochCatchUp:
            thePlayer->mEpochCatchUpMin = this->mIntValue1;
            thePlayer->mEpochCatchUpMax = this->mIntValue2;
            break;
        case kCPBehaviorEasyMinNumberMilitaryBuildings:
            thePlayer->mMinMilitaryBuildingsEasy = this->mIntValue1;
            break;
        case kCPBehaviorHardMinNumberMilitaryBuildings:
            thePlayer->mMinMilitaryBuildingsHard = this->mIntValue1;
            break;
        case kCPBehaviorDMEarlyAttack:
            thePlayer->mDMEarlyAttackScale = (float)this->mIntValue1 * 0.01f;
            break;
        case kCPBehaviorMediumMinNumberMilitaryBuildings:
            thePlayer->mMinMilitaryBuildingsMedium = this->mIntValue1;
            break;
        case kCPBehaviorDesiredNumberOfTankFactories:
        {
            thePlayer->SetUnitsPerTankFactory(this->mIntValue1);
            thePlayer->SetTankFactoryMax(UMFloatToLong(this->mFloatValue));
            break;
        }
        case kCPBehaviorDesiredNumberOfAntiAirBuildings:
        {
            thePlayer->SetUnitsPerAntiAirBuilding(this->mIntValue1);
            thePlayer->SetAntiAirMax(UMFloatToLong(this->mFloatValue));
            break;
        }
        case kCPBehaviorSpecializedUnitSelectionChance:
        case kCPBehaviorRPSSelectionIslands:
            thePlayer->mRPSSelectionIslands = this->mFloatValue;
            break;
        case kCPBehaviorNavalUnitWeight:
            thePlayer->mNavalUnitWeight = this->mFloatValue;
            break;
        case kCPBehaviorAirUnitWeight:
            thePlayer->mAirUnitWeight = this->mFloatValue;
            break;
        case kCPBehaviorDesiredNumberOfFlameThrowers:
            thePlayer->mMaxFlameThrowers = this->mIntValue1;
            break;
        case kCPBehaviorTownGuardUpdate:
            thePlayer->mTownGuardUpdateEasy = this->mIntValue1;
            thePlayer->mTownGuardUpdateMedium = this->mIntValue2;
            theValue = (long)this->mFloatValue;
            thePlayer->mTownGuardUpdateHard = theValue;
            break;
        case kCPBehaviorTownGuardUpdateDeathmatch:
            thePlayer->mDMTownGuardUpdateEasy = this->mIntValue1;
            thePlayer->mDMTownGuardUpdateMedium = this->mIntValue2;
            theValue = (long)this->mFloatValue;
            thePlayer->mDMTownGuardUpdateHard = theValue;
            break;
        case kCPBehaviorDefensiveUnitUpdateDeathmatch:
            thePlayer->mDMDefensiveUnitUpdateEasy = this->mIntValue1;
            thePlayer->mDMDefensiveUnitUpdateMedium = this->mIntValue2;
            theValue = (long)this->mFloatValue;
            thePlayer->mDMDefensiveUnitUpdateHard = theValue;
            break;
        case kCPBehaviorMinimumShipMaintenanceTimer:
            thePlayer->mShipMaintenanceTimer = this->mIntValue1;
            break;
        case kCPBehaviorShipsToMaintain:
            thePlayer->mShipsToMaintainEasy = this->mIntValue1;
            thePlayer->mShipsToMaintainMedium = this->mIntValue2;
            theValue = (long)this->mFloatValue;
            thePlayer->mShipsToMaintainHard = theValue;
            break;
        case kCPBehaviorShipsToMaintainDeathmatch:
            thePlayer->mShipsToMaintainDMEasy = this->mIntValue1;
            thePlayer->mShipsToMaintainDMMedium = this->mIntValue2;
            theValue = (long)this->mFloatValue;
            thePlayer->mShipsToMaintainDMHard = theValue;
            break;
        case kCPBehaviorSiegeWeaponPercentage:
            thePlayer->mSiegeWeaponPercentage = this->mFloatValue;
            break;
        case kCPBehaviorBonzaiAttackLevel:
            thePlayer->mBonzaiAttackLevel = this->mIntValue1;
            break;
        case kCPBehaviorIslandExpansionTimer:
            thePlayer->SetIslandExpansionTimer(this->mIntValue1);
            break;
        case kCPBehaviorDMAttackFrequencyModifier:
            thePlayer->SetDMAttackFrequencyModifier(this->mFloatValue);
            break;
        case kCPBehaviorDMInitialAttackModifier:
            thePlayer->SetDMInitialAttackModifier(this->mFloatValue);
        }
        if (!theDeferred)
            continue;
        theEffect.Copy(*this);
        theEffect.mPlayer = thePlayer->mPlayerID + 6;
        gWorld.mScenarioManager->AddV134Effect(theEffect);
    }
}

// FUNCTION: EXE 0x5c1f5e
// Sets the computer player's space dock maximum (and the civilization manager's copy)
// Inline EEComputerPlayer::SetSpaceDockMax(long), emitted by SetAIVariable (ee/EEComputerPlayer.h).
inline void EEComputerPlayer::SetSpaceDockMax(long inValue)
{
    this->mSpaceDockMax = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mMaxCounts[kUnitTypeSpaceDock] = inValue;
}

// FUNCTION: EXE 0x5c238d
// Sets the computer player's units per space dock (and the civilization manager's copy)
// Inline EEComputerPlayer::SetUnitsPerSpaceDock(long), emitted by SetAIVariable (ee/EEComputerPlayer.h).
inline void EEComputerPlayer::SetUnitsPerSpaceDock(long inValue)
{
    this->mUnitsPerSpaceDock = inValue;
    EECPCivilizationManager* theManager = this->mCivilizationManager;
    if (theManager != NULL)
        theManager->mUnitsPer[kUnitTypeSpaceDock] = inValue;
}

// FUNCTION: EXE 0x5c2b3e
// Changes an attribute of the scenario object's units, or a class attribute for each (unit type, player) it covers;
// without an object, of the effect's own unit (never as a percentage) or of the player's class upgrade
void EESMEffect::ChangeAttribute()
{
    std::vector<long> thePlayers;
    std::vector<U2DPoint<long> > theTargets;
    U2DPoint<long> theTarget;
    EESMObject* theObject = gWorld.mScenarioManager->GetScenarioObject(this->mObject);
    if (theObject != NULL && UIsNone32(this->mAttributeUnit) && this->mAttributeUnitType == 0) {
        if (this->mAttribute < kSMUnitAttributeShockArmorPlus) {
            theObject->Evaluate(false);
            unsigned long theCount = theObject->mUnits.size();
            if (theCount == 0)
                return;
            for (unsigned long i = 0; i < theCount; i++) {
                EEUnit* theUnit = gWorld.GetUnit(theObject->mUnits[i]);
                if (theUnit != NULL && (!theObject->GetIsSelectOnMap() || theUnit->GetHitPoints() > 0 || theUnit->GetUnitClass()->GetIsTree())
                    && this->mAttribute < kSMUnitAttributeShockArmorPlus) {
                    EEChangeUnit(this->mAttribute, this->mUsesPercent, theUnit, this->mAttributeAmount, 0, false, this->mAttributeMode);
                }
            }
        } else {
            if (!theObject->GetIsSelectOnMap() && theObject->GetInAreaCheck() == 0 && theObject->GetHasAttributeCheck() == 0 && theObject->GetNearCheck() == 0
                && theObject->GetSelectedByCheck() == 0 && theObject->GetHasStateCheck() == 0 && theObject->GetVisibleByCheck() == 0 && theObject->GetParent() == 0) {
                gWorld.mScenarioManager->ChoosePlayer(theObject->GetOwner(), &thePlayers, true);
                for (unsigned long i = 0; i < thePlayers.size(); i++) {
                    long theType = theObject->PickUnitType();
                    if (theType < 0)
                        continue;
                    theTarget.SetX(theType);
                    theTarget.SetY(thePlayers[i]);
                    if (std::find(theTargets.begin(), theTargets.end(), theTarget) == theTargets.end())
                        theTargets.push_back(theTarget);
                }
            } else {
                theObject->Evaluate(false);
                unsigned long theCount = theObject->mUnits.size();
                for (unsigned long i = 0; i < theCount; i++) {
                    EEUnit* theUnit = gWorld.GetUnit(theObject->mUnits[i]);
                    if (theUnit == NULL || theUnit->GetHitPoints() <= 0)
                        continue;
                    theTarget.SetX(theUnit->GetUnitClass()->GetUnitType());
                    theTarget.SetY(theUnit->GetPlayer()->GetPlayerID());
                    if (std::find(theTargets.begin(), theTargets.end(), theTarget) == theTargets.end())
                        theTargets.push_back(theTarget);
                }
            }
            for (unsigned long j = 0; j < theTargets.size(); j++) {
                EEPlayer* thePlayer = gWorld.GetPlayer(theTargets[j].GetY());
                EEModifyUnitAttribute(this->mAttribute, this->mUsesPercent, thePlayer, thePlayer->GetUpgrade(theTargets[j].GetX()), this->mAttributeAmount, this->mAttributeMode);
            }
        }
    } else if (this->mAttribute >= kSMUnitAttributeShockArmorPlus) {
        EEUnitClassUpgrade* theUpgrade = this->mAttributePlayer >= 0 && this->mAttributeUnitType != 0 ? gWorld.GetPlayer(this->mAttributePlayer)->GetUpgrade(this->mAttributeUnitType) : NULL;
        EEPlayer* thePlayer = this->mAttributePlayer >= 0 ? gWorld.GetPlayer(this->mAttributePlayer) : NULL;
        EEModifyUnitAttribute(this->mAttribute, this->mUsesPercent, thePlayer, theUpgrade, this->mAttributeAmount, this->mAttributeMode);
    } else {
        EEUnit* theUnit = !UIsNone32(this->mAttributeUnit) ? gWorld.GetUnit(this->mAttributeUnit) : NULL;
        EEChangeUnit(this->mAttribute, false, theUnit, this->mAttributeAmount, 0, false, this->mAttributeMode);
    }
}

// FUNCTION: EXE 0x5bb82f
// Has each chosen computer player raise a military group of the target object's unit kind (random min..max count)
// for its first town, else the largest continent, aimed at a random enemy
void EESMEffect::BuildObject()
{
    std::vector<long> theUnitIDs;
    std::vector<long> thePlayers;
    EECPCombatStrategy theStrategy;
    EECPUnitRequirement theRequirement;
    EECPILocation theLocation;
    EECPAGTask theTask;
    EEAIContinent* theContinent = NULL;
    EETown* theTown = NULL;
    bool theAnyCount = false;
    if (gWorld.mScenarioManager != NULL) {
        gWorld.mScenarioManager->ChoosePlayer(this->mPlayer, &thePlayers, true);
        for (long i = (long)thePlayers.size() - 1; i >= 0; --i) {
            EEComputerPlayer* thePlayer = dynamic_cast<EEComputerPlayer*>(gWorld.GetPlayer(*(thePlayers.begin() + i)));
            if (thePlayer == NULL)
                continue;
            if (thePlayer->mTowns.size() != 0)
                theTown = thePlayer->mTowns[0];
            if (theTown == NULL) {
                theContinent = gContinentManager.GetContinentByID((unsigned short)gContinentManager.GetLargestContinent(kContinentCategoryLand));
                if (theContinent == NULL) {
                    theContinent = gContinentManager.GetContinentByID((unsigned short)gContinentManager.GetLargestContinent(kContinentCategoryNone));
                    if (theContinent == NULL)
                        continue;
                }
            }
            EECPCombatManager* theCombat = thePlayer->mCombatManager;
            if (theTown != NULL) {
                theLocation.mSerial = theTown->mSerial;
                theLocation.mType = kAIAreaTown;
            } else {
                theLocation.mSerial = theContinent->mSerial;
                theLocation.mType = kAIAreaContinent;
            }
            theLocation.ResetToArea();
            theTask.mLocation = theLocation;
            EEPlayer* theTarget = theCombat->mIntelligence->GetRandomEnemy(thePlayer);
            theTask.mPlayer = theTarget != NULL ? gWorld.GetPlayer(theTarget->mPlayerID) : gWorld.GetPlayer(0);
            theTask.mType = kAGTaskLocation;
            theTask.mIsActive = true;
            theStrategy.Reset();
            theStrategy.mKind = 1;
            theStrategy.mAddFavorites = false;
            theRequirement.Clear();
            EESMObject* theObject = gWorld.mScenarioManager->GetScenarioObject(this->mTargetObject);
            if (theObject == NULL)
                continue;
            if (theObject->GetMinCount() == 0 && theObject->GetMaxCount() == 0) {
                theAnyCount = true;
                theStrategy.mNumUnits = 0;
                theStrategy.mNumRemaining = 0;
            } else {
                unsigned long theLow = min(theObject->GetMinCount(), theObject->GetMaxCount());
                unsigned long theHigh = max(theObject->GetMinCount(), theObject->GetMaxCount());
                long theCount = gPhysics->GetRandom((long)theLow, (long)theHigh);
                theRequirement.mNumLeft = theCount;
                theRequirement.mNumWanted = theCount;
                if (!theAnyCount) {
                    theStrategy.mNumUnits += theCount;
                    theStrategy.mNumRemaining = theStrategy.mNumUnits + theCount;
                }
            }
            bool theAddRequirement = true;
            if (theObject->mFamily == 0) {
                EEUnitClass* theClass = gUnitClassTable[theObject->mClass];
                if (theClass != NULL && theClass->mIsScenarioSelectable)
                    theRequirement.mUnitClass = theObject->mClass;
                else
                    theAddRequirement = false;
            } else if (theObject->mFamily < 15 + 1)
                theRequirement.mUnitClass = thePlayer->mFavoriteLandType;
            else if (theObject->mFamily < 0x4b)
                theRequirement.mFamily = theObject->mFamily - 15;
            else if (theObject->mFamily <= 0x74)
                theRequirement.mUnitKind = theObject->mFamily - 0x4a;
            else
                theAddRequirement = false;
            if (theAddRequirement) {
                theRequirement.mKind = kRequirementAlreadyDefined;
                theStrategy.mRequirements.push_back(theRequirement);
            }
            if (theCombat->IsValidTask(theTask, theStrategy, theUnitIDs))
                theCombat->mAttackCommander->CreateGroupFromStrategy(theTask, theStrategy, theUnitIDs);
        }
    }
}

// FUNCTION: EXE 0x5bbba1
// Has each chosen computer player form a military group from the listed objects' units (existing ones join, the rest
// are requested), aimed at the target area or the target object's unit; an attack or a defence group per mIsAttack
void EESMEffect::CreateAIMilitaryGroup()
{
    std::vector<long> theUnitIDs;
    std::vector<long> thePlayers;
    EECPCombatStrategy theStrategy;
    EECPUnitRequirement theRequirement;
    EECPILocation theLocation;
    EECPAGTask theTask;
    EEPlayer* theTargetPlayer = NULL;
    unsigned long theAreaSerial = 0;
    unsigned long theUnitID = 0;
    long theTotalUnits = 0;
    bool theAnyCount = false;
    bool theContinentArea = false;
    if (gWorld.mScenarioManager != NULL) {
        gWorld.mScenarioManager->ChoosePlayer(this->mPlayer, &thePlayers, true);
        for (long i = (long)thePlayers.size() - 1; i >= 0; --i) {
            EEComputerPlayer* thePlayer = dynamic_cast<EEComputerPlayer*>(gWorld.GetPlayer(thePlayers[i]));
            if (thePlayer == NULL)
                continue;
            EECPCombatManager* theCombat = thePlayer->mCombatManager;
            theTask.mMode = kAGModeCombat;
            if (this->mUsesTargetArea) {
                EESMArea* theArea = gWorld.mScenarioManager->GetArea(this->mTargetArea);
                if (theArea != NULL && !theArea->IsUnset() && !theArea->IsOffMap()) {
                    for (long j = (long)gContinentManager.mRectangleAreas.size() - 1; j >= 0; --j) {
                        EEAIRectangleArea* theRectangle = gContinentManager.mRectangleAreas[j];
                        if (theRectangle != NULL && theRectangle->mScenarioAreaID == theArea->mID) {
                            theAreaSerial = theRectangle->mSerial;
                            break;
                        }
                    }
                    if (theAreaSerial == 0 && theArea->mAnchor.mX >= 0 && theArea->mAnchor.mY >= 0) {
                        EEAIContinent* theContinent = gContinentManager.GetContinentAt(theArea->mAnchor.mX, theArea->mAnchor.mY);
                        if (theContinent != NULL) {
                            theAreaSerial = theContinent->mSerial;
                            theContinentArea = true;
                        }
                    }
                }
            }
            if (!this->mUsesTargetArea) {
                EESMObject* theObject = gWorld.mScenarioManager->GetScenarioObject(this->mTargetObject);
                if (theObject != NULL && theObject->mUnits.size() != 0) {
                    theUnitID = *theObject->mUnits.begin();
                    for (long k = (long)theObject->mUnits.size() - 1; k >= 0; --k) {
                        EEComplexUnit* theUnit = dynamic_cast<EEComplexUnit*>(gWorld.GetUnit(theObject->mUnits[k]));
                        if (theUnit != NULL && theUnit->GetHitPoints() > 0) {
                            theUnitID = theUnit->GetUnitID();
                            theTask.SetUnit(theUnit);
                        }
                    }
                }
            }
            if (theAreaSerial != 0) {
                theLocation.mSerial = theAreaSerial;
                theLocation.mType = theContinentArea ? 1 : 8;
                theLocation.ResetToArea();
                theTask.mLocation = theLocation;
                theTargetPlayer = theCombat->mIntelligence->GetRandomEnemy(thePlayer);
            } else if (theUnitID != 0) {
                EEComplexUnit* theUnit = dynamic_cast<EEComplexUnit*>(gWorld.GetUnit(theUnitID));
                if (theUnit != NULL) {
                    theTargetPlayer = theUnit->mPlayer;
                    if (theUnit->mContainer != NULL)
                        theLocation.mTile = EETileLocation(theUnit->mContainer->GetTileX(), theUnit->mContainer->GetTileY());
                    else
                        theLocation.mTile = EETileLocation(theUnit->GetTileX(), theUnit->GetTileY());
                    theTask.mLocation = theLocation;
                } else
                    theTargetPlayer = theCombat->mIntelligence->GetRandomEnemy(thePlayer);
            }
            theTask.mPlayer = theTargetPlayer != NULL && theTargetPlayer != thePlayer
                           ? gWorld.GetPlayer(theTargetPlayer->mPlayerID) : gWorld.GetPlayer(0);
            theTask.mIsActive = true;
            theTask.mType = kAGTaskLocation;
            if (this->mIsAttack && theUnitID == 0)
                theTask.mType = kAGTaskTerritory;
            else if (this->mIsAttack && theTask.mUnit != NULL && theTask.mUnit->mPlayer != thePlayer
                     && thePlayer->mEnemies[theTask.mUnit->mPlayer->mPlayerID] != 0)
                theTask.mType = kAGTaskUnit;
            theStrategy.Reset();
            theStrategy.mKind = 5 - (this->mIsAttack != false);
            theStrategy.mAddFavorites = this->mUsesFavorites;
            for (long n = (long)this->mObjects.size() - 1; n >= 0; --n) {
                theRequirement.Clear();
                EESMObject* theObject = gWorld.mScenarioManager->GetScenarioObject(this->mObjects[n]);
                if (theObject == NULL)
                    continue;
                if (theObject->Evaluate(false) && theObject->mUnits.size() != 0) {
                    theTotalUnits += theObject->mUnits.size();
                    for (unsigned long u = 0; u < theObject->mUnits.size(); u++)
                        theUnitIDs.push_back(theObject->mUnits[u]);
                    continue;
                }
                if (theObject->mMinCount == 0 && theObject->mMaxCount == 0) {
                    theAnyCount = true;
                    theStrategy.mNumUnits = 0;
                    theStrategy.mNumRemaining = 0;
                } else {
                    unsigned long theLow = min(theObject->mMinCount, theObject->mMaxCount);
                    unsigned long theHigh = max(theObject->mMinCount, theObject->mMaxCount);
                    long theCount = gPhysics->GetRandom((long)theLow, (long)theHigh);
                    theRequirement.mNumLeft = theCount;
                    theRequirement.mNumWanted = theCount;
                    if (!theAnyCount) {
                        theStrategy.mNumUnits += theCount;
                        theStrategy.mNumRemaining = theStrategy.mNumUnits + theCount;
                    }
                }
                bool theAddRequirement = true;
                if (theObject->mFamily == 0) {
                    EEUnitClass* theClass = gUnitClassTable[theObject->mClass];
                    if (theClass != NULL && theClass->mIsScenarioSelectable)
                        theRequirement.mUnitClass = theObject->mClass;
                    else
                        theAddRequirement = false;
                } else if (theObject->mFamily < 15 + 1)
                    theRequirement.mUnitClass = thePlayer->mFavoriteLandType;
                else if (theObject->mFamily < 0x4b)
                    theRequirement.mFamily = theObject->mFamily - 15;
                else if (theObject->mFamily <= 0x74)
                    theRequirement.mUnitKind = theObject->mFamily - 0x4a;
                else
                    theAddRequirement = false;
                if (theAddRequirement) {
                    theRequirement.mKind = kRequirementAlreadyDefined;
                    theStrategy.mRequirements.push_back(theRequirement);
                }
            }
            for (long v = (long)theUnitIDs.size() - 1; v >= 0; --v) {
                EEUnit* theUnit = gWorld.GetUnit(theUnitIDs[v]);
                if (theUnit == NULL || theUnit->mComplexUnit == NULL || theUnit->mPlayer != thePlayer
                    || theUnit->GetHitPoints() < 1 || !theCombat->IsMilitaryUnit(theUnit->mComplexUnit))
                    theUnitIDs.erase(theUnitIDs.begin() + v);
                else if (theUnit->mComplexUnit->mIsDetachedFromAI)
                    theUnit->mComplexUnit->mIsDetachedFromAI = false;
            }
            if (theCombat->IsValidTask(theTask, theStrategy, theUnitIDs))
                theCombat->mAttackCommander->CreateGroupFromStrategy(theTask, theStrategy, theUnitIDs);
        }
    }
}
