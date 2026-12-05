// Art of Conquest's functions of Empire Earth/User Interface Thread/EEUserInterface.cpp (tools/game_switch.py): the
// land continents refreshed before a scenario test
#include <windows.h>
#include <mbstring.h>
#include <algorithm>
#include <string>
#include <list>
#include "lle/LowLevelEngine.h"
#include "platform/PlatWindow.h"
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
#include "ee/EEUIManager.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEUIFMGMainGroup.h"
#include "ee/EEAreaUtilities.h"
#include "lle/UResourceFile.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UIScrollBar.h"
#include "lle/UITextLabel.h"
#include "lle/UITLScrolling.h"
#include "lle/UIEditBox.h"
#include "lle/UIListBox.h"
#include "lle/UILBString.h"
#include "ee/EmpireEarth.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEMap.h"
#include "ee/EEGameSound.h"
#include "ee/EEGraphics.h"
#include "ee/EETileCoordinate.h"
#include "lle/NESynchronousServer.h"
#include "ee/EEServer.h"
#include "ee/EEUserInterface.h"
#include "ee/EEPhysics.h"
#include "ee/EEMouse.h"
#include "ee/EEAction.h"
#include "ee/EEUIBSavedGroup.h"
#include "ee/EESMMediaStrings.h"
#include "ee/EEUIFMGMainGroup.h"
#include <locale.h>
#include "lle/UICheckBox.h"
#include "lle/UIStatusBar.h"
#include "lle/UIBlinkingButton.h"
#include "lle/SECD.h"
#include "lle/SEMixer.h"
#include "lle/NESynchronousClient.h"
#include "ee/EEClient.h"
#include "ee/EEWonNet.h"
#include "ee/EERenderObject.h"
#include "ee/EEROUserInterface.h"
#include "ee/EEGameOptions.h"
#include "ee/EEGamePreferences.h"
#include "ee/EEGameState.h"
#include "ee/EEDataPreLoading.h"
#include "ee/EEMusicManager.h"
#include "ee/EEAmbientSoundManager.h"
#include "ee/EEPathManager.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEArtificialIntelligence.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EEMiniMap.h"
#include "ee/EEEnvironmentManager.h"
#include "ee/EEPSaveGameHeader.h"
#include "ee/EESaveGameFiles.h"
#include "ee/EESaveLoad.h"
#include "ee/EESMDialogMessage.h"
#include "lle/UIFormManager.h"
#include "ee/EEUIEChatLogEvents.h"
#include "ee/EECBUIListBox.h"
#include "ee/EECivilizationManager.h"
#include "ee/EECivilizationBuilder.h"
#include "ee/EEUIEPDCSEvents.h"
#include "ee/EEUIEWonNetServerSelectEvents.h"
#include "ee/EEUIFError.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EEABootClientFromCanceledGame.h"
#include "ee/EEDatabase.h"
#include "ee/EEDatabaseTables.h"
#include "ee/RTSMousePointer.h"
#include "ee/EEStatisticsRecord.h"
#include "ee/EESETSEffectControls.h"
#include "lle/FSMemoryFile.h"
#include "ee/EEAQuickSaveLoad.h"
extern EE_DATA bool gSightUpdatesEnabled;           // 0x4c76ec (set before the tested scenario starts) (provisional name)
extern EE_DATA UString gUserInterfaceThreadName;   // 0x52a220 (Empire Earth.cpp)
#include "ee/EEStringIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
#include "ee/EEModCivilizations.h"   // DEVIATION (AoC as a mod): the mods' traits at a test
#include "ee/EEModEvents.h"   // DEVIATION (Age of AI, 2026-12-05): the mods' events

void EEUpdateLandContinents();              // 0x23d76c
static const float kGameViewLeft = 0.0f, kGameViewRight = 1600.0f;  // the game view below the top bar (.rdata
static const float kGameViewTop = 35.0f, kGameViewBottom = 1085.0f; // 0x44ba2c..0x44ba38: separate words)

// FUNCTION: EXE 0x676ab0
// Starts a test of the edited scenario: rebuilds continents, herds, towns and AI centres, restarts units and
// switches to the main game form
void EEUserInterface::TestScenario()
{
    GERectangle theRectangle;
    unsigned long i;
    this->PauseGraphics();
    theRectangle.SetLeft(kGameViewLeft);
    theRectangle.SetBottom(kGameViewBottom);
    theRectangle.SetTop(kGameViewTop);
    theRectangle.SetRight(kGameViewRight);
    gWorld.mLock->WriteLock();
    gGameScreenActive = true;
    gContinentManager.Clear(gWorld.mMap);
    gContinentManager.BuildRegions(gWorld.mMap);
    if (gWorld.mPlayers[0] != NULL) {
        gWorld.mPlayers[0]->RegisterHerds();
        gWorld.mPlayers[0]->AssignHerds();
    }
    for (i = 1; i < gWorld.mNumPlayers; i++) {
        if (gWorld.mPlayers[i] != NULL) {
            gWorld.mPlayers[i]->RegisterTowns();
            gWorld.mPlayers[i]->AssignTowns();
        }
    }
    gPathManager.Reset();
    for (unsigned long j = 1; j < gWorld.mNumPlayers; j++) {
        if (gWorld.mPlayers[j] == NULL)
            continue;
        if (gWorld.mPlayers[j]->mComputerPlayer != NULL)
            gWorld.mPlayers[j]->mComputerPlayer->RefreshResourceCenters();
        else
            gWorld.mPlayers[j]->RefreshTownGroups();
    }
    if (gWorld.mEnvironmentManager != NULL)
        gWorld.mEnvironmentManager->FnE123D();
    gSightUpdatesEnabled = true;
    // DEVIATION (AoC as a mod): the mods' traits of the players' civilizations, their units left as placed (a test
    // plays the editor's world, whose civilizations were set while it was edited: EEModApplyStandingTraits)
    EEModApplyStandingTraits();
    gWorld.RestartUnits();
    EEUpdateLandContinents();
    // DEVIATION (Age of AI, 2026-12-05): the test's start announced to the mods where Empire Earth's text of this
    // function announces it (ee/EEModEvents.h), after this text's own last step
    EEModAnnounceGameStarted(true);
    gWorld.mLock->WriteUnlock();
    this->ResizeGameScreen(gGameWindowWidth, gGameWindowHeight, true, true);
    gUIManager->SwapForm(gUIManager->mMainGameForm);
    gWorld.mLock->WriteLock();
    gMiniMap->Redraw();
    gMiniMap->Refresh();
    gWorld.mLock->WriteUnlock();
    EESetGameViewRectangle(theRectangle);
    gAmbientSoundManager.SetEnabled(gGamePreferences.mSettings.mAmbientSounds);
    gAmbientSoundManager.Restart();
    this->ResumeGraphics();
    gPhysics->mThread->Post(0x404, NULL, NULL, true);
    gMusicManager->Start();
}

// FUNCTION: EXE 0x676cbc
// Saves the edited scenario as ScenDefault and starts testing it like a game (reporting a save error)
void EEUserInterface::SaveAndTestScenario()
{
    FSFileSpec theSpec;
    GERectangle theRectangle;
    UString theFileName;
    long theResult;
    this->PauseGraphics();
    theRectangle.SetLeft(kGameViewLeft);
    theRectangle.SetBottom(kGameViewBottom);
    theRectangle.SetTop(kGameViewTop);
    theRectangle.SetRight(kGameViewRight);
    gWorld.mLock->WriteLock();
    gGameScreenActive = true;
    gWorld.mMap->PrepareSave();
    gContinentManager.Clear(gWorld.mMap);
    gContinentManager.BuildRegions(gWorld.mMap);
    if (gUIManager->mScenarioEditorForm != NULL)
        gUIManager->mScenarioEditorForm->FnE123D();
    theFileName = UString("ScenDefault") + gScenarioExtension;
    theResult = SaveGame(theFileName, TMGetTime(), true, UString("data\\") + UString("Scenarios\\"));
    if (theResult != kErrorOK)
        gUIManager->DisplayMessage(gLoadSaveErrorMessage, true, NULL, NULL, true);
    gWorld.mGameOptions.mLoadType = 1;
    {
        UWideString theName(theFileName);
        gWorld.mGameOptions.mMapType = theName;
    }
    gWorld.SetNumPlayers(gWorld.mMaxPlayers);
    gArtificialIntelligence->CollectComputerPlayers();
    if (gWorld.mPlayers[0] != NULL) {
        gWorld.mPlayers[0]->RegisterHerds();
        gWorld.mPlayers[0]->AssignHerds();
    }
    for (unsigned long i = 1; i < gWorld.mNumPlayers; i++) {
        if (gWorld.mPlayers[i] != NULL) {
            gWorld.mPlayers[i]->RegisterTowns();
            gWorld.mPlayers[i]->AssignTowns();
        }
    }
    gPathManager.Reset();
    for (unsigned long j = 1; j < gWorld.mNumPlayers; j++) {
        if (gWorld.mPlayers[j] == NULL)
            continue;
        if (gWorld.mPlayers[j]->mComputerPlayer != NULL)
            gWorld.mPlayers[j]->mComputerPlayer->RefreshResourceCenters();
        else
            gWorld.mPlayers[j]->RefreshTownGroups();
    }
    if (gWorld.mEnvironmentManager != NULL)
        gWorld.mEnvironmentManager->FnE123D();
    gSightUpdatesEnabled = true;
    // DEVIATION (AoC as a mod): the mods' traits of the players' civilizations, their units left as placed (a test
    // plays the editor's world, whose civilizations were set while it was edited: EEModApplyStandingTraits)
    EEModApplyStandingTraits();
    gWorld.RestartUnits();
    EEUpdateLandContinents();
    // DEVIATION (Age of AI, 2026-12-05): the test's start announced to the mods where Empire Earth's text of this
    // function announces it (ee/EEModEvents.h), after this text's own last step
    EEModAnnounceGameStarted(true);
    gWorld.mLock->WriteUnlock();
    this->ResizeGameScreen(gGameWindowWidth, gGameWindowHeight, false, true);
    gWorld.mLock->WriteLock();
    gUIManager->SwapForm(gUIManager->mMainGameForm);
    EESetGameViewRectangle(theRectangle);
    gMiniMap->Redraw();
    gMiniMap->Refresh();
    gWorld.mLock->WriteUnlock();
    gAmbientSoundManager.SetEnabled(gGamePreferences.mSettings.mAmbientSounds);
    gAmbientSoundManager.Restart();
    this->ResumeGraphics();
    gPhysics->mThread->Post(0x404, NULL, NULL, true);
    gMusicManager->Start();
}
