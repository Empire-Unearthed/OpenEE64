// Art of Conquest's functions of Empire Earth/UI Events/EEUIEGameSettingsEvents.cpp (tools/game_switch.py): the game
// settings' battlefield ambients
#include <windows.h>
#include <mbstring.h>
#include <stdlib.h>
#include <algorithm>
#include <vector>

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
#include "lle/PIMModule.h"
#include "lle/SEConductor.h"
#include "lle/SEMixer.h"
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
#include "lle/UICheckBox.h"
#include "lle/UIRadioButton.h"
#include "lle/UISlider.h"
#include "lle/UIAnchor.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UITextLabel.h"
#include "lle/UIListBox.h"
#include "lle/UILBString.h"
#include "lle/UIEditBox.h"
#include "lle/UIComboBox.h"
#include "lle/UIESliderChange.h"
#include "lle/NEMessage.h"
#include "lle/NEProtocol.h"
#include "lle/NESynchronousCommunications.h"
#include "lle/UIFormManager.h"
#include "lle/UResourceFile.h"

#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EECameraControl.h"
#include "ee/EEWorld.h"
#include "ee/EEMouse.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/RTSGraphics.h"
#include "ee/EEMusicManager.h"
#include "ee/EEAmbientSoundManager.h"
#include "ee/EECommunications.h"
#include "ee/EEGameOptions.h"
#include "ee/EEGamePreferences.h"
#include "ee/EEDisplayDevices.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIEGameSettingsEvents.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
void FillModes(unsigned long inRasterizer, unsigned long inScreen, std::vector<GEVideoMode>& outModes);
void ApplyScaleTest();
static const float kGameViewBottom = 1085.0f;
static const float kGameViewLeft = 0.0f;
static const float kGameViewRight = 1600.0f;
static const float kGameViewTop = 35.0f;
static const float kMinimumMouseSensitivity = 0.01f;
static const long kQualityRadios1[5] = { 0, 1, 1, 2, 2 };
static const long kQualityRadios2[5] = { 0, 1, 1, 2, 2 };
static const bool kQualityCheck82[5] = { false, false, false, false, true };
static const bool kQualityCheck83[5] = { false, false, false, true, true };
static const bool kQualityCheck84[5] = { false, false, false, true, true };
static const bool kQualityCheck85[5] = { true, true, true, true, true };
static const bool kQualityCheck86[5] = { false, false, true, true, true };
static const bool kQualityCheck87[5] = { false, false, true, true, true };
static const bool kQualityCheck88[5] = { false, false, false, false, false };
static const bool kQualityCheck105[5] = { false, false, false, false, false };
extern EE_DATA unsigned long& gGameWindowWidth;     // Empire Earth.cpp: the game's size now
extern EE_DATA unsigned long& gGameWindowHeight;

static const bool kQualityCheck110[5] = { false, false, true, true, true };

// FUNCTION: EXE 0x5d7af6
// Returns the graphics quality preset (0..4) the advanced check boxes and detail radios match, else 5 (custom)
unsigned long GetGraphicsQuality(UIForm* inForm)
{
    long theQuality;
    UICheckBox* theCheck82 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResFilterCheckbox));
    UICheckBox* theCheck83 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResLightingCheckbox));
    UICheckBox* theCheck84 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResTexturesCheckbox));
    UICheckBox* theCheck85 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsVsyncCheckbox));
    UICheckBox* theCheck86 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsShadowsCheckbox));
    UICheckBox* theCheck87 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsCloudsCheckbox));
    UICheckBox* theCheck110 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsBattlefieldAmbientsCheckBox));
    UICheckBox* theCheck88 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsWeatherEffectsCheckbox));
    UICheckBox* theCheck105 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsFullscreenAntialiasCheckbox));
    UIRadioButton* theRadio75 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioHigh));
    UIRadioButton* theRadio76 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioMed));
    UIRadioButton* theRadio77 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioLow));
    UIRadioButton* theRadio79 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailHigh));
    UIRadioButton* theRadio80 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailMed));
    UIRadioButton* theRadio81 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailLow));
    for (theQuality = 0; 5 > theQuality; theQuality++) {
        if (theCheck82->GetIsChecked() == kQualityCheck82[theQuality]
            && theCheck83->GetIsChecked() == kQualityCheck83[theQuality]
            && theCheck84->GetIsChecked() == kQualityCheck84[theQuality]
            && theCheck85->GetIsChecked() == kQualityCheck85[theQuality]
            && theCheck86->GetIsChecked() == kQualityCheck86[theQuality]
            && theCheck87->GetIsChecked() == kQualityCheck87[theQuality]
            && theCheck110->GetIsChecked() == kQualityCheck110[theQuality]
            && theCheck88->GetIsChecked() == kQualityCheck88[theQuality]
            && theCheck105->GetIsChecked() == kQualityCheck105[theQuality]
            && (!theRadio75->GetIsChecked() || kQualityRadios1[theQuality] == 2)
            && (!theRadio76->GetIsChecked() || kQualityRadios1[theQuality] == 1)
            && (!theRadio77->GetIsChecked() || kQualityRadios1[theQuality] == 0)
            && (!theRadio79->GetIsChecked() || kQualityRadios2[theQuality] == 2)
            && (!theRadio80->GetIsChecked() || kQualityRadios2[theQuality] == 1)
            && (!theRadio81->GetIsChecked() || kQualityRadios2[theQuality] == 0))
            return theQuality;
    }
    return 5;
}

// FUNCTION: EXE 0x5d7cd0
// Sets the advanced check boxes and detail radios to a graphics quality preset (0..4)
void SetGraphicsQuality(UIForm* inForm, unsigned long inQuality)
{
    UICheckBox* theCheck82 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResFilterCheckbox));
    UICheckBox* theCheck85 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsVsyncCheckbox));
    UICheckBox* theCheck86 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsShadowsCheckbox));
    UICheckBox* theCheck87 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsCloudsCheckbox));
    UICheckBox* theCheck110 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsBattlefieldAmbientsCheckBox));
    UICheckBox* theCheck88 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsWeatherEffectsCheckbox));
    UICheckBox* theCheck105 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsFullscreenAntialiasCheckbox));
    UIRadioButton* theRadio75 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioHigh));
    UIRadioButton* theRadio76 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioMed));
    UIRadioButton* theRadio77 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioLow));
    UICheckBox* theCheck84 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResTexturesCheckbox));
    UIRadioButton* theRadio79 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailHigh));
    UICheckBox* theCheck83 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResLightingCheckbox));
    UIRadioButton* theRadio80 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailMed));
    UIRadioButton* theRadio81 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailLow));
    if (inQuality >= 5)
        return;
    if (kQualityCheck82[inQuality])
        theCheck82->SetChecked(true);
    else
        theCheck82->SetChecked(false);
    if (kQualityCheck83[inQuality])
        theCheck83->SetChecked(true);
    else
        theCheck83->SetChecked(false);
    if (kQualityCheck84[inQuality])
        theCheck84->SetChecked(true);
    else
        theCheck84->SetChecked(false);
    if (kQualityCheck85[inQuality])
        theCheck85->SetChecked(true);
    else
        theCheck85->SetChecked(false);
    if (kQualityCheck86[inQuality])
        theCheck86->SetChecked(true);
    else
        theCheck86->SetChecked(false);
    if (kQualityCheck87[inQuality])
        theCheck87->SetChecked(true);
    else
        theCheck87->SetChecked(false);
    if (kQualityCheck110[inQuality])
        theCheck110->SetChecked(true);
    else
        theCheck110->SetChecked(false);
    if (kQualityCheck88[inQuality])
        theCheck88->SetChecked(true);
    else
        theCheck88->SetChecked(false);
    if (kQualityCheck105[inQuality])
        theCheck105->SetChecked(true);
    else
        theCheck105->SetChecked(false);
    if (kQualityRadios1[inQuality] == 2)
        theRadio75->Check();
    else if (kQualityRadios1[inQuality] == 1)
        theRadio76->Check();
    else if (kQualityRadios1[inQuality] == 0)
        theRadio77->Check();
    if (kQualityRadios2[inQuality] == 2)
        theRadio79->Check();
    else if (kQualityRadios2[inQuality] == 1)
        theRadio80->Check();
    else if (kQualityRadios2[inQuality] == 0)
        theRadio81->Check();
}

// FUNCTION: EXE 0x5d7e9b
// Stores the form's choices (rasterizer, mode, graphics, sound, mouse, autosave) in the preferences and saves them;
// always turns full-screen anti-aliasing off (its check box is never read); returns the save result
long ApplySettings(UIForm* inForm, unsigned long& outModeIndex)
{
    UString theName;
    GERectangle theViewRectangle;
    std::vector<GEVideoMode> theModes;
    UILBString* theResolutionList = static_cast<UILBString*>(inForm->GetControl(kGameSettingsScreenResListBox));
    UICheckBox* theCheck82 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResFilterCheckbox));
    UIRadioButton* theRadio75 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioHigh));
    UIRadioButton* theRadio76 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioMed));
    UIRadioButton* theRadio77 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioLow));
    UIRadioButton* theRadio79 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailHigh));
    UIRadioButton* theRadio80 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailMed));
    UICheckBox* theCheck83 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResLightingCheckbox));
    UIRadioButton* theRadio81 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailLow));
    UIComboBox* theScreenBox = static_cast<UIComboBox*>(inForm->GetControl(kGameSettingsVideoCardComboBox));
    UIComboBox* theAdapterBox = static_cast<UIComboBox*>(inForm->GetControl(kGameSettingsAdaptorSeletionComboBox));
    UICheckBox* theCheck84 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResTexturesCheckbox));
    UIRadioButton* theReverbOn = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsMusicQualHighRadio));
    UICheckBox* theCheck86 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsShadowsCheckbox));
    UIRadioButton* theReverbOff = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsMusicQualLowRadio));
    UICheckBox* theCheck87 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsCloudsCheckbox));
    UIRadioButton* theMusicOff = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsMusicOffRadioButton));
    UICheckBox* theCheck110 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsBattlefieldAmbientsCheckBox));
    UIRadioButton* theRightHanded = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsRightHandMouseRadio));
    UICheckBox* theCheck88 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsWeatherEffectsCheckbox));
    UISlider* theVoiceVolume = static_cast<UISlider*>(inForm->GetControl(kGameSettingsMaxNumSoundsSlider));
    UICheckBox* theAmbientSounds = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsAmbientSoundsCheckBox));
    UISlider* theMouseSensitivity = static_cast<UISlider*>(inForm->GetControl(kGameSettingsMouseSensitivitySlider));
    UICheckBox* theCheck13 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsShowBloodCheckBox));
    UISlider* theSideScrollSpeed = static_cast<UISlider*>(inForm->GetControl(kGameSettingsSideScrollSpeedSlider));
    UICheckBox* theWaitForVSync = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsVsyncCheckbox));
    UISlider* theGrabScrollSpeed = static_cast<UISlider*>(inForm->GetControl(kGameSettingsGrabScrollSpeedSlider));
    UILBString* theRasterizerList = static_cast<UILBString*>(inForm->GetControl(kGameSettingsRenderingSysListBox));
    UISlider* theAutoSaveTime = static_cast<UISlider*>(inForm->GetControl(kGameSettingsAutosaveFreqSlider));
    UISlider* theAutoSaveCount = static_cast<UISlider*>(inForm->GetControl(kGameSettingsAutosavesToKeepSlider));
    unsigned long theRasterizer = 0;
    gGamePreferences.GetSettings().mAntiAliasing = false;
    if (theRasterizerList->GetCurrentSelection(theRasterizer) == kErrorNotSupported)
        theRasterizer = 0;
    unsigned long theScreen;
    if (theScreenBox->GetCurrentSelection(theScreen) != kErrorOK)
        theScreen = 0;
    unsigned long theAdapter;
    theAdapterBox->GetCurrentSelection(theAdapter);
    gGamePreferences.GetSettings().mNetworkAdapter = theAdapter;
    if (gGamePreferences.GetSettings().mRasterizerName != GERasterizer::GetRasterizer(theRasterizer)->GetName()
        || gGamePreferences.GetSettings().mScreenID != theScreen) {
        gUserInterface->PostChangeRasterizer(theRasterizer, theScreen);
        theName = GERasterizer::GetRasterizer(theRasterizer)->GetName();
        gGamePreferences.GetSettings().mRasterizerName = theName;
        gGamePreferences.GetSettings().mScreenID = theScreen;
    }
    theResolutionList->GetCurrentSelection(outModeIndex);
    FillModes(theRasterizer, theScreen, theModes);
    GEVideoMode theMode = theModes[outModeIndex];
    gGamePreferences.GetSettings().mGameWindowWidth = theMode.mWidth;
    gGamePreferences.GetSettings().mGameWindowHeight = theMode.mHeight;
    gGamePreferences.GetSettings().mGameBitDepth = theMode.mBitCount;
    gGamePreferences.GetSettings().mTextureBitDepth = theMode.mBitCount;
    theViewRectangle.SetBottom(kGameViewBottom);
    theViewRectangle.SetLeft(kGameViewLeft);
    theViewRectangle.SetRight(kGameViewRight);
    theViewRectangle.SetTop(kGameViewTop);
    EESetGameViewRectangle(theViewRectangle);
    gGamePreferences.GetSettings().mShowBlood = theCheck13->GetIsChecked();
    gGamePreferences.GetSettings().mZoomEnabled = true;
    gGamePreferences.GetSettings().mTrilinearFilter = theCheck82->GetIsChecked();
    if (theCheck82->GetIsChecked())
        gTextureManager->UpdateMIPFilterMode(kMipFilterLinear);
    else
        gTextureManager->UpdateMIPFilterMode(kMipFilterPoint);
    gGamePreferences.GetSettings().mUnitLighting = theCheck83->GetIsChecked();
    if (theCheck84->GetIsChecked()) {
        gGamePreferences.GetSettings().mMIPLevelsToDrop = 0;
        gGamePreferences.GetSettings().mTerrainMIPLevelsToDrop = 0;
    } else {
        gGamePreferences.GetSettings().mMIPLevelsToDrop = 1;
        gGamePreferences.GetSettings().mTerrainMIPLevelsToDrop = 1;
    }
    // DEVIATION: the shadows box sets the shadow quality: off 0, on 1, a quality already on (2 or 3) is kept
    if (!theCheck86->GetIsChecked())
        gGamePreferences.GetSettings().mShadowQuality = 0;
    else if (gGamePreferences.GetSettings().mShadowQuality == 0)
        gGamePreferences.GetSettings().mShadowQuality = 1;
    gGamePreferences.GetSettings().mDisplayClouds = theCheck87->GetIsChecked();
    gGamePreferences.GetSettings().mDisplayBattlefieldAmbients = theCheck110->GetIsChecked();
    gGamePreferences.GetSettings().mDisplayWeatherEffects = theCheck88->GetIsChecked();
    if (theRadio77->GetIsChecked())
        gGamePreferences.GetSettings().mModelDetail = 0;
    else if (theRadio76->GetIsChecked())
        gGamePreferences.GetSettings().mModelDetail = 1;
    else if (theRadio75->GetIsChecked())
        gGamePreferences.GetSettings().mModelDetail = 2;
    if (theRadio81->GetIsChecked())
        gGamePreferences.GetSettings().mEffectDetail = 0;
    else if (theRadio80->GetIsChecked())
        gGamePreferences.GetSettings().mEffectDetail = 1;
    else if (theRadio79->GetIsChecked())
        gGamePreferences.GetSettings().mEffectDetail = 2;
    gGamePreferences.GetSettings().mAmbientSounds = theAmbientSounds->GetIsChecked();
    gAmbientSoundManager.SetEnabled(theAmbientSounds->GetIsChecked());
    gGamePreferences.GetSettings().mSoundVolume = gSoundManager->GetMasterVolume();
    float theVoiceFactor = gGamePreferences.GetSettings().mMaxNumberOfSounds = theVoiceVolume->GetCurrentRangeValue() * 0.01f;
    unsigned long theChannels = (unsigned long)(gSoundManager->GetMaxChannels() * theVoiceFactor);
    if (theChannels < 8)
        theChannels = 8;
    gSoundManager->SetMaxChannels(theChannels);
    gGamePreferences.GetSettings().mMusicEnabled = theMusicOff->GetIsChecked() == false;
    if (theReverbOn->GetIsChecked())
        gGamePreferences.GetSettings().mReverbEnabled = true;
    else if (theReverbOff->GetIsChecked())
        gGamePreferences.GetSettings().mReverbEnabled = false;
    gGamePreferences.GetSettings().mMusicVolume = gConductor->GetConductor().GetVolume();
    float theSensitivity = theMouseSensitivity->GetCurrentRangeValue() * 0.01f;
    if (theSensitivity < kMinimumMouseSensitivity)
        theSensitivity = kMinimumMouseSensitivity;
    gMouse->SetSensitivity(theSensitivity);
    gGamePreferences.GetSettings().mMouseSensitivity = theSensitivity;
    gGamePreferences.GetSettings().mSideScrollSpeed = theSideScrollSpeed->GetCurrentRangeValue() * 0.01f;
    gGamePreferences.GetSettings().mGrabScrollSpeed = theGrabScrollSpeed->GetCurrentRangeValue() * 0.01f;
    bool theRight = theRightHanded->GetIsChecked();
    UIManager::SetMouseLeftHanded(theRight == false);
    gGamePreferences.GetSettings().mRightHandMouseOrientation = theRight;
    gGamePreferences.GetSettings().mAutoSaveInMilliseconds = theAutoSaveTime->GetCurrentRangeValue() * 60000;
    gGamePreferences.GetSettings().mNumberOfAutoSaves = theAutoSaveCount->GetCurrentRangeValue();
    gGamePreferences.GetSettings().mWaitForVSync = theWaitForVSync->GetIsChecked();
    ApplyScaleTest();   // TEMPORARY: the UI scale's test sliders
    long theResult = gGamePreferences.Save();
    return theResult;
}

// FUNCTION: EXE 0x5d8d07
// Fills the graphics check boxes and detail radios from the settings and checks the matching quality preset (or Custom)
void ShowGraphics(UIForm* inForm, EEGameSettings inSettings)
{
    UICheckBox* theCheck82 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResFilterCheckbox));
    UICheckBox* theCheck86 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsShadowsCheckbox));
    UICheckBox* theCheck87 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsCloudsCheckbox));
    UICheckBox* theCheck110 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsBattlefieldAmbientsCheckBox));
    UICheckBox* theCheck88 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsWeatherEffectsCheckbox));
    UICheckBox* theWaitForVSync = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsVsyncCheckbox));
    UICheckBox* theCheck105 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsFullscreenAntialiasCheckbox));
    UIRadioButton* theQuality0 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsGQRadio1Lowest));
    UIRadioButton* theQuality1 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsGQRadio2));
    UIRadioButton* theQuality2 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsGQRadio3Middle));
    UIRadioButton* theQuality3 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsGQRadio4));
    UIRadioButton* theQuality4 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsGQRadio5Highest));
    UIRadioButton* theCustom = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsGQRadio6Custom));
    UIRadioButton* theRadio75 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioHigh));
    UIRadioButton* theRadio76 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioMed));
    UIRadioButton* theRadio77 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsModelDetailRadioLow));
    UICheckBox* theCheck84 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResTexturesCheckbox));
    UIRadioButton* theRadio79 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailHigh));
    UICheckBox* theCheck83 = static_cast<UICheckBox*>(inForm->GetControl(kGameSettingsHiResLightingCheckbox));
    UIRadioButton* theRadio80 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailMed));
    UIRadioButton* theRadio81 = static_cast<UIRadioButton*>(inForm->GetControl(kGameSettingsEffectsDetailLow));
    if (inSettings.mTrilinearFilter)
        theCheck82->SetChecked(true);
    else
        theCheck82->SetChecked(false);
    if (inSettings.mUnitLighting)
        theCheck83->SetChecked(true);
    else
        theCheck83->SetChecked(false);
    if (inSettings.mMIPLevelsToDrop == 0 && inSettings.mTerrainMIPLevelsToDrop == 0)
        theCheck84->SetChecked(true);
    else
        theCheck84->SetChecked(false);
    if (inSettings.mShadowQuality != 0)   // DEVIATION: mShadowQuality (was mDisplayShadows)
        theCheck86->SetChecked(true);
    else
        theCheck86->SetChecked(false);
    if (inSettings.mDisplayClouds)
        theCheck87->SetChecked(true);
    else
        theCheck87->SetChecked(false);
    if (inSettings.mDisplayBattlefieldAmbients)
        theCheck110->SetChecked(true);
    else
        theCheck110->SetChecked(false);
    if (inSettings.mDisplayWeatherEffects)
        theCheck88->SetChecked(true);
    else
        theCheck88->SetChecked(false);
    if (inSettings.mAntiAliasing)
        theCheck105->SetChecked(true);
    else
        theCheck105->SetChecked(false);
    switch (inSettings.mModelDetail) {
    default:
        theRadio75->Check();
        break;
    case 1:
        theRadio76->Check();
        break;
    case 0:
        theRadio77->Check();
        break;
    }
    switch (inSettings.mEffectDetail) {
    default:
        theRadio79->Check();
        break;
    case 1:
        theRadio80->Check();
        break;
    case 0:
        theRadio81->Check();
        break;
    }
    theWaitForVSync->SetChecked(inSettings.mWaitForVSync);
    unsigned long theQuality = GetGraphicsQuality(inForm);
    theCustom->SetDisplayMode(kDisplayModeHidden);
    switch (theQuality) {
    default:
        theCustom->Check();
        theCustom->SetDisplayMode(kDisplayModeShown);
        break;
    case 4:
        theQuality4->Check();
        break;
    case 3:
        theQuality3->Check();
        break;
    case 2:
        theQuality2->Check();
        break;
    case 1:
        theQuality1->Check();
        break;
    case 0:
        theQuality0->Check();
        break;
    }
}
