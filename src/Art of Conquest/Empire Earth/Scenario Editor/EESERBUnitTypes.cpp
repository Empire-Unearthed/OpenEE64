// Art of Conquest's functions of Empire Earth/Scenario Editor/EESERBUnitTypes.cpp (tools/game_switch.py): the game
// options page's carbon resource check box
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
#include "lle/GELine.h"
#include "lle/UITextLabel.h"
#include "lle/UIEditBox.h"
#include "lle/UIListBox.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UILBString.h"
#include "lle/UIComboBox.h"
#include "lle/UIFileComboBox.h"
#include "lle/UIFormManager.h"
#include "lle/UResourceFile.h"
#include "lle/UISlider.h"
#include "lle/UICheckBox.h"

#include "lle/UIRadioButton.h"
#include "lle/UITriStateCheckBox.h"
#include <vector>
#include <deque>

#include "ee/EmpireEarth.h"
#include "ee/EEAction.h"
#include "ee/EEUIManager.h"
#include "ee/EEUserInterface.h"
#include "ee/EECivilization.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EEUIFSEMainGroup.h"
#include "ee/EESMEffect.h"
#include "ee/EESETSBaseObject.h"
#include "ee/EESETriggerScreen.h"
#include "ee/EESEEChangeEffectAction.h"
#include "ee/EESEEGCPlace.h"
#include "ee/EESEEPlace.h"
#include "ee/EESEEvents.h"
#include "lle/USingleton.h"
#include "ee/EECalamityClass.h"
#include "ee/EECalamityManager.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEScenarioManager.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EESETSEScenarioComboBox.h"
#include "ee/EESETSUICBPlayer.h"
#include "ee/EESETSEffectControls.h"
#include "ee/EESETSEffectType.h"
#include "lle/GE3DPoint.h"
#include "lle/GE3DLine.h"
#include "lle/GETransformation.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEMap.h"
#include "ee/EEMouse.h"
#include "ee/EEGraphics.h"
#include "ee/EEAScroll.h"
#include "ee/EEUIFSEBrushGroup.h"
#include "ee/EESMArea.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EESMObject.h"
#include "ee/EESEPlayerScreen.h"
#include "ee/EEMessage.h"
#include "ee/EESETSConditionControls.h"
#include "ee/EESETSEffectControls.h"
#include "ee/EEALasso.h"
#include "ee/EEAMouseClick.h"
#include "ee/EESEALasso.h"
#include "ee/EESEAMouseClick.h"
#include "ee/EESETSAMouseClick.h"
#include "ee/EESETSALasso.h"
#include "ee/EEUICSelectUnits.h"
#include "ee/EESEUICTriggerSelectUnits.h"
#include "ee/EESETSOUnitList.h"
#include "ee/EESETSAComboBox.h"
#include "ee/EESETSAEditBox.h"
#include "ee/EESEEDisplayEpoch.h"
#include "ee/EESERBUnitTypes.h"
#include "ee/EESEEGameUnitLimit.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EESEPlayerControls.h"
#include "ee/EEUIFSEMainButton.h"
#include "ee/EEUIBColor.h"
#include "ee/EESEBSelect.h"
#include "ee/EESEPSSetPlayers.h"
#include "ee/EESEUITechListBox.h"
#include "ee/EEPlayer.h"
#include "ee/EEMiniMap.h"
#include "ee/EESEAChangeLoadText.h"
#include "ee/EESELoadThread.h"


#include "ee/EECivilizationManager.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEAResetAllPlayerInfo.h"
#include "ee/EEGlobalConstants.h"
#include "ee/EEStringIDs.h"
extern FSPath* gCivilizationDataPath;
extern UString gSECivilizationExtension;

// FUNCTION: EXE 0x576be4
// Creates the game options page: the diplomacy grid and its labels, unit limit and wonders-for-victory sliders
// with counts, and the victory, teams locked, cheat codes, unit improvements and carbon check boxes
EESEGamePage::EESEGamePage(unsigned long& ioIndex, unsigned long& ioID, UIForm* inForm)
{
    UWideString theText;
    GEText* theGEText;
    this->CreateLabels(ioIndex, ioID, inForm);
    EESEUIBDiplomacy::LoadBitmaps(static_cast<EEUIFScenarioEditor*>(inForm));
    this->mDiplomacy = new EESEUIBDiplomacy*[120];
    for (unsigned long i = 0; i < 16; ++i) this->CreateDiplomacyRow(i + 1, ioIndex, ioID, inForm);
    GE2DPoint theLocation;
    gResource->GetString(IDS_MUTUAL_DIPLOMACY_SETTINGS, theText);
    theLocation.SetXY(7.0f, 50.0f);
    this->mTitle = new UITextLabel(theText, gFontArial18, 0x17a,
        GERectangle(theLocation, 555.0f, 25.0f), inForm, 0, ioIndex, 0);
    this->mTitle->SetBgOpacity(0.4f);
    this->mTitle->SetAlignment(kTextAlignCenter);
    theGEText = this->mTitle->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mTitle, 8);
    ++ioIndex;
    gResource->GetString(IDS_GAME_OPTIONS, theText);
    theLocation.SetXY(600.0f, 50.0f);
    this->mPlayerTitle = new UITextLabel(theText, gFontArial18, 0x17b,
        GERectangle(theLocation, 175.0f, 25.0f), inForm, 0, ioIndex, 0);
    this->mPlayerTitle->SetBgOpacity(0.4f);
    this->mPlayerTitle->SetAlignment(kTextAlignCenter);
    theGEText = this->mPlayerTitle->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mPlayerTitle, 8);
    ++ioIndex;
    gResource->GetString(IDS_GAME_GAME_UNIT_LIMIT, theText);
    theLocation.SetXY(600.0f, 100.0f);
    this->mUnitLimitLabel = new UITextLabel(theText, gU531934, 0x15f,
        GERectangle(theLocation, 175.0f, (float)gU531934->GetHeight()), inForm, 0, ioIndex, 0);
    this->mUnitLimitLabel->SetBgOpacity(0.4f);
    theGEText = this->mUnitLimitLabel->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mUnitLimitLabel, 8);
    ++ioIndex;
    theLocation.SetXY(600.0f, this->mUnitLimitLabel->GetRectangle().GetBottom() + 1.0f);
    this->mUnitLimit = new UISlider(0x160, GERectangle(theLocation, 125.0f, 20.0f), 0, inForm, ioIndex, 2);
    this->mUnitLimit->SetBgOpacity(0.4f);
    this->mUnitLimit->SetPageSize(1);
    this->mUnitLimit->SetRange(gWorldTable.GetLongValue(26), gWorldTable.GetLongValue2(26));
    this->mUnitLimit->SetCurrentRangeValue(gWorldTable.GetLongValue(27));
    inForm->AddControl(this->mUnitLimit, 8);
    ++ioIndex;
    theLocation.SetXY(this->mUnitLimit->GetRectangle().GetRight() + 1.0f, this->mUnitLimit->GetRectangle().GetTop());
    this->mUnitLimitCountLabel = new UITextLabel(UWideString("0"), gU531934, 0x16a,
        GERectangle(theLocation, 50.0f, (float)gU531934->GetHeight()), inForm, 0, ioIndex, 0);
    this->mUnitLimitCountLabel->SetBgOpacity(0.4f);
    theGEText = this->mUnitLimitCountLabel->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mUnitLimitCountLabel, 8);
    ++ioIndex;
    this->mUnitLimitCountLabel->SetText(gWorldTable.GetLongValue(27));
    UIEvent* theEvent = new EESEEGameUnitLimit(this->mUnitLimitCountLabel, 1.0f, 0);
    this->mUnitLimit->SetTriggerEvent(kControlTriggerRangeChanged, theEvent);
    theEvent->Dereference();
    theLocation.SetXY(this->mUnitLimit->GetRectangle().GetLeft(), this->mUnitLimit->GetRectangle().GetBottom() + 1.0f);
    gResource->GetString(IDS_PER_PLAYER, theText);
    this->mPerPlayerLabel = new UITextLabel(theText, gU531934, 0x161,
        GERectangle(theLocation, 125.0f, (float)gU531934->GetHeight()), inForm, 0, ioIndex, 0);
    this->mPerPlayerLabel->SetBgOpacity(0.4f);
    theGEText = this->mPerPlayerLabel->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mPerPlayerLabel, 8);
    ++ioIndex;
    theLocation.SetXY(this->mPerPlayerLabel->GetRectangle().GetRight() + 1.0f, this->mPerPlayerLabel->GetRectangle().GetTop());
    this->mPerPlayerCountLabel = new UITextLabel(UWideString("0"), gU531934, kSERBUnitTypesPerPlayerCountLabel,
        GERectangle(theLocation, 50.0f, (float)gU531934->GetHeight()), inForm, 0, ioIndex, 0);
    this->mPerPlayerCountLabel->SetBgOpacity(0.4f);
    theGEText = this->mPerPlayerCountLabel->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mPerPlayerCountLabel, 8);
    ++ioIndex;
    this->mPerPlayerCountLabel->SetText((long)gWorldTable.GetLongValue(27) / 2);
    theLocation.SetXY(this->mPerPlayerLabel->GetRectangle().GetLeft(), this->mPerPlayerLabel->GetRectangle().GetBottom() + 5.0f);
    gResource->GetString(IDS_WONDERS_FOR_VICTORY, theText);
    this->mWondersForVictoryLabel = new UITextLabel(theText, gU531934, 0x163,
        GERectangle(theLocation, 175.0f, (float)gU531934->GetHeight()), inForm, 0, ioIndex, 0);
    this->mWondersForVictoryLabel->SetBgOpacity(0.4f);
    theGEText = this->mWondersForVictoryLabel->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mWondersForVictoryLabel, 8);
    ++ioIndex;
    theLocation.SetXY(this->mPerPlayerLabel->GetRectangle().GetLeft(), this->mWondersForVictoryLabel->GetRectangle().GetBottom() + 1.0f);
    this->mWondersForVictory = new UISlider(0x164, GERectangle(theLocation, 125.0f, 20.0f), 0, inForm, ioIndex, 2);
    this->mWondersForVictory->SetBgOpacity(0.4f);
    this->mWondersForVictory->SetPageSize(1);
    this->mWondersForVictory->SetRange(0, 6);
    this->mWondersForVictory->SetCurrentRangeValue(3);
    inForm->AddControl(this->mWondersForVictory, 8);
    ++ioIndex;
    theLocation.SetXY(this->mWondersForVictory->GetRectangle().GetRight() + 1.0f, this->mWondersForVictory->GetRectangle().GetTop());
    this->mWondersForVictoryCountLabel = new UITextLabel(UWideString("0"), gU531934, 0x165,
        GERectangle(theLocation, 50.0f, (float)gU531934->GetHeight()), inForm, 0, ioIndex, 0);
    this->mWondersForVictoryCountLabel->SetBgOpacity(0.4f);
    theGEText = this->mWondersForVictoryCountLabel->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mWondersForVictoryCountLabel, 8);
    ++ioIndex;
    this->mWondersForVictoryCountLabel->SetText(3);
    theEvent = new UIESliderChange(this->mWondersForVictoryCountLabel, 1.0f, 0);
    this->mWondersForVictory->SetTriggerEvent(kControlTriggerRangeChanged, theEvent);
    theEvent->Dereference();
    theLocation.SetXY(this->mWondersForVictory->GetRectangle().GetLeft(), this->mWondersForVictory->GetRectangle().GetBottom() + 5.0f);
    gResource->GetString(IDS_GAME_VICTORY_ALLOWED, theText);
    this->mVictoryCheckBox = new UICheckBox(0x166, theText, gU531934,
        GERectangle(theLocation, 175.0f, 20.0f), inForm, ioIndex, 0, false);
    this->mVictoryCheckBox->SetBgOpacity(0.4f);
    theGEText = this->mVictoryCheckBox->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mVictoryCheckBox, 8);
    ++ioIndex;
    theLocation.SetXY(this->mVictoryCheckBox->GetRectangle().GetLeft(), this->mVictoryCheckBox->GetRectangle().GetBottom() + 5.0f);
    gResource->GetString(IDS_TEAMS_LOCKED, theText);
    this->mTeamsLockedCheckBox = new UICheckBox(0x167, theText, gU531934,
        GERectangle(theLocation, 175.0f, 20.0f), inForm, ioIndex, 0, false);
    this->mTeamsLockedCheckBox->SetBgOpacity(0.4f);
    theGEText = this->mTeamsLockedCheckBox->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mTeamsLockedCheckBox, 8);
    ++ioIndex;
    theLocation.SetXY(this->mTeamsLockedCheckBox->GetRectangle().GetLeft(), this->mTeamsLockedCheckBox->GetRectangle().GetBottom() + 5.0f);
    gResource->GetString(IDS_GAME_CHEAT_CODES, theText);
    this->mCheatCodesCheckBox = new UICheckBox(0x168, theText, gU531934,
        GERectangle(theLocation, 175.0f, 20.0f), inForm, ioIndex, 0, false);
    this->mCheatCodesCheckBox->SetBgOpacity(0.4f);
    theGEText = this->mCheatCodesCheckBox->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mCheatCodesCheckBox, 8);
    ++ioIndex;
    theLocation.SetXY(this->mCheatCodesCheckBox->GetRectangle().GetLeft(), this->mCheatCodesCheckBox->GetRectangle().GetBottom() + 5.0f);
    gResource->GetString(IDS_UNIT_IMPROVEMENTS, theText);
    this->mUnitImprovementsCheckBox = new UICheckBox(0x169, theText, gU531934,
        GERectangle(theLocation, 175.0f, 20.0f), inForm, ioIndex, 0, false);
    this->mUnitImprovementsCheckBox->SetBgOpacity(0.4f);
    theGEText = this->mUnitImprovementsCheckBox->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mUnitImprovementsCheckBox, 8);
    ++ioIndex;
    theLocation.SetXY(this->mUnitImprovementsCheckBox->GetRectangle().GetLeft(), this->mUnitImprovementsCheckBox->GetRectangle().GetBottom() + 5.0f);
    gResource->GetString(IDS_USE_CARBON_RESOURCE, theText);
    this->mUseCarbonCheckBox = new UICheckBox(0x17c, theText, gU531934,
        GERectangle(theLocation, 175.0f, 20.0f), inForm, ioIndex, 0, false);
    this->mUseCarbonCheckBox->SetBgOpacity(0.4f);
    theGEText = this->mUseCarbonCheckBox->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mUseCarbonCheckBox, 8);
    ++ioIndex;
    theLocation.SetXY(this->mUseCarbonCheckBox->GetRectangle().GetLeft(), this->mUseCarbonCheckBox->GetRectangle().GetBottom() + 5.0f);
}

// FUNCTION: EXE 0x577b83
// Destroys the game options page's controls and releases the diplomacy bitmaps and the 120-entry button array
EESEGamePage::~EESEGamePage()
{
    for (unsigned long theLabel = 0; theLabel < 15; ++theLabel) {
        delete this->mColumnLabels[theLabel];
        delete this->mRowLabels[theLabel];
        delete this->mPlayerNames[theLabel];
    }
    for (unsigned long i = 0; i < 120; ++i) delete this->mDiplomacy[i];
    delete[] this->mDiplomacy;  // the pointer array itself (it leaked)
    EESEUIBDiplomacy::ReleaseBitmaps();
    delete this->mUnitLimitLabel;
    delete this->mUnitLimitCountLabel;
    delete this->mPerPlayerLabel;
    delete this->mPerPlayerCountLabel;
    delete this->mWondersForVictoryLabel;
    delete this->mWondersForVictoryCountLabel;
    delete this->mUnitLimit;
    delete this->mWondersForVictory;
    delete this->mVictoryCheckBox;
    delete this->mTeamsLockedCheckBox;
    delete this->mCheatCodesCheckBox;
    delete this->mUnitImprovementsCheckBox;
    delete this->mPlayerTitle;
    delete this->mTitle;
    delete this->mUseCarbonCheckBox;
}

// FUNCTION: EXE 0x577ea6
// Loads the game options page from the world: player names, each pair's stance (enemies if either side is), unit
// limit, wonders for victory and the five option check boxes
void EESEGamePage::Load()
{
    for (unsigned long i = 1; i < gWorld.mNumPlayers; i++) {
        EEPlayer* thePlayer = gWorld.mPlayers[i];
        unsigned long theStart = this->PairIndex(i);
        if (i < gWorld.mNumPlayers - 1)
            this->mPlayerNames[i - 1]->SetText(thePlayer->mName);
        for (unsigned long j = i + 1; j < gWorld.mNumPlayers; j++) {
            EESEUIBDiplomacy* theButton = this->mDiplomacy[theStart + j - i - 1];
            theButton->mState = max(thePlayer->mEnemies[j], gWorld.mPlayers[j]->mEnemies[i]);
            theButton->UpdateBitmaps();
        }
    }
    this->mUnitLimit->SetCurrentRangeValue(gWorld.mPopulationLimit);
    this->mWondersForVictory->SetCurrentRangeValue(gWorld.mNumberOfWondersToWin);
    this->mVictoryCheckBox->SetChecked(gWorld.mVictoryEnabled);
    this->mTeamsLockedCheckBox->SetChecked(gWorld.mTeamsLocked);
    this->mCheatCodesCheckBox->SetChecked(gWorld.mCheatsEnabled);
    this->mUnitImprovementsCheckBox->SetChecked(gWorld.mUnitImprovementsAllowed);
    this->mUseCarbonCheckBox->SetChecked(gWorld.mUsingCarbon);
}

// FUNCTION: EXE 0x578342
// Writes each existing pair's stance both ways and, when player 0 exists, the unit limit, wonders for victory and
// option flags to the world (most also to its game options)
void EESEGamePage::Save()
{
    for (unsigned long i = 1; i <= 16; i++) {
        if (!gWorld.GetPlayer(i))
            continue;
        unsigned long theStart = this->PairIndex(i);
        for (unsigned long j = i + 1; j <= 16; j++) {
            if (!gWorld.GetPlayer(j))
                continue;
            unsigned long theState = this->mDiplomacy[theStart + j - i - 1]->mState;
            gWorld.SetDiplomaticStance(i, j, theState);
            gWorld.SetDiplomaticStance(j, i, theState);
        }
    }
    if (!gWorld.GetPlayer(0))
        return;
    gWorld.SetPopulationLimit(this->mUnitLimit->GetCurrentRangeValue());
    gWorld.mGameOptions.mUnitLimit = this->mUnitLimit->GetCurrentRangeValue();
    gWorld.mNumberOfWondersToWin = this->mWondersForVictory->GetCurrentRangeValue();
    gWorld.mGameOptions.mWondersForVictory = this->mWondersForVictory->GetCurrentRangeValue();
    gWorld.mVictoryEnabled = this->mVictoryCheckBox->GetIsChecked();
    gWorld.mGameOptions.mVictory = this->mVictoryCheckBox->GetIsChecked();
    gWorld.mTeamsLocked = this->mTeamsLockedCheckBox->GetIsChecked();
    gWorld.mGameOptions.mLockTeams = this->mTeamsLockedCheckBox->GetIsChecked();
    gWorld.mCheatsEnabled = this->mCheatCodesCheckBox->GetIsChecked();
    gWorld.mGameOptions.mCheatCodes = this->mCheatCodesCheckBox->GetIsChecked();
    gWorld.mUnitImprovementsAllowed = this->mUnitImprovementsCheckBox->GetIsChecked();
    gWorld.mUsingCarbon = this->mUseCarbonCheckBox->GetIsChecked();
}
