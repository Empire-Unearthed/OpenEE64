// Art of Conquest's functions of Empire Earth/UI Events/EEUIESinglePlayerEvents.cpp (tools/game_switch.py): the
// single-player screen's player name
#include <windows.h>
#include <mbstring.h>
#include <algorithm>
#include <string>
#include <list>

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
#include "lle/UIListBox.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UILBString.h"
#include "lle/UIFormManager.h"
#include "lle/UResourceFile.h"
#include "lle/UIEditBox.h"
#include "lle/UICheckBox.h"
#include "lle/UIRadioButton.h"

#include "lle/NESynchronousServer.h"

#include "ee/EmpireEarth.h"
#include "ee/EECommunications.h"
#include "ee/EEGameOptions.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEGamePreferences.h"
#include "ee/EEServer.h"
#include "ee/EEWonNet.h"
#include "ee/EEUIELobbyEvents.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIEPlayCampaignEvents.h"
#include "ee/EEUIESinglePlayerEvents.h"
#include "ee/EEStringIDs.h"
void SPESavePlayerName(UIForm* inForm);

// FUNCTION: EXE 0x5e8a41
// Saves the typed player name and switches to the play-campaign screen, hooking up its open event
long EEUIESPECampaign::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    SPESavePlayerName(inForm);
    UIForm* theForm = gUIManager->GetFormByID(kFormPlayCampaign);
    UIEvent* theEvent = new EEUIEPCEFormOpen;
    theForm->SetFormOpenEvent(theEvent);
    theEvent->Dereference();
    gUserInterface->SwitchToForm(theForm);
    return kErrorOK;
}

// FUNCTION: EXE 0x5e8acc
// Stores the name typed on the single-player screen as the player name, unless the box is empty
void SPESavePlayerName(UIForm* inForm)
{
    UWideString theName(static_cast<UIEditBox*>(inForm->GetControl(kSinglePlayerPlayerNameEditBox))->GetText(0));
    if (theName.GetLength() > 0)
        gPlayerName = theName;
}

// FUNCTION: EXE 0x5e8b10
// Saves the typed player name and opens the scenario load screen (forgetting the saved main game form)
long EEUIESPECivCampaign::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    gSavedMainGameForm = NULL;
    SPESavePlayerName(inForm);
    gUIManager->Push(inForm->GetManager()->GetFormByID(kFormScenarioLoad));
    return kErrorOK;
}

// FUNCTION: EXE 0x5e8b68
// Saves the typed player name and returns to the previous screen
long EEUIESPEMainMenu::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    SPESavePlayerName(inForm);
    inForm->GetManager()->Pop();
    return kErrorOK;
}
