// Art of Conquest's functions of Empire Earth/UI Events/EEUIEPlayCampaignEvents.cpp (tools/game_switch.py): Art of
// Conquest's three campaigns on the play campaign form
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

#include "ee/EmpireEarth.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIManager.h"
#include "ee/EECampaignFormManager.h"
#include "ee/EEUIECampaignSelectScreenEvents.h"
#include "ee/EEUIEChooseCustomCampaignEvents.h"
#include "ee/EEUIEPlayCampaignEvents.h"
#include "ee/EEStringIDs.h"
static UWideString sRomanDescription;        // 0x5630c8
static UWideString sPacificDescription;      // 0x5630b0
static UWideString sAsianDescription;        // 0x563098
static UWideString sRomanFirstScenario;      // 0x563050
static UWideString sPacificFirstScenario;    // 0x563038
static UWideString sAsianFirstScenario;      // 0x563020
void StartCampaign(const UWideString& inName, const UWideString& inDescription,
                   const UWideString& inFirstScenario, bool inLearning);
void LoadCampaignInfo(const UWideString& inName, UWideString& outDescription, UWideString& outFirstScenario);

// FUNCTION: EXE 0x5e2464
// Starts the Roman campaign
long EEUIEPCECampaign1::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    StartCampaign(gCampaignAOCRoman, sRomanDescription, sRomanFirstScenario, false);
    return kErrorOK;
}

// FUNCTION: EXE 0x5e2599
// Starts the Pacific campaign
long EEUIEPCECampaign2::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    StartCampaign(gCampaignAOCPacific, sPacificDescription, sPacificFirstScenario, false);
    return kErrorOK;
}

// FUNCTION: EXE 0x5e25b7
// Starts the Asian campaign
long EEUIEPCECampaign3::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    StartCampaign(gCampaignAOCAsian, sAsianDescription, sAsianFirstScenario, false);
    return kErrorOK;
}

// FUNCTION: EXE 0x5e25d5
// Shows the description of the campaign whose button the mouse is over
long EEUIEPCEMouseOver::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    UWideString theDescription;
    UITextLabel* theLabel = static_cast<UITextLabel*>(gUIManager->GetFormByID(kFormPlayCampaign)->GetControl(kPlayCampaignCampaignIntroMultiLineText));
    switch (static_cast<UIControl*>(inEntity)->GetIndex()) {
    case 3:
        theDescription = sRomanDescription;
        break;
    case 4:
        theDescription = sPacificDescription;
        break;
    case 5:
        theDescription = sAsianDescription;
        break;
    }
    theLabel->DeleteArray();
    theLabel->AppendText(theDescription);
    return kErrorOK;
}

// FUNCTION: EXE 0x5e264f
// Sets up the campaign choice form: loads the three campaigns' descriptions and hooks up the mouse-over descriptions
long EEUIEPCEFormOpen::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    LoadCampaignInfo(gCampaignAOCRoman, sRomanDescription, sRomanFirstScenario);
    LoadCampaignInfo(gCampaignAOCPacific, sPacificDescription, sPacificFirstScenario);
    LoadCampaignInfo(gCampaignAOCAsian, sAsianDescription, sAsianFirstScenario);
    UIForm* theForm = gUIManager->GetFormByID(kFormPlayCampaign);
    UIEvent* theEvent = new EEUIEPCEMouseOver;
    theForm->GetControl(kPlayCampaignGreekCampaignIButton)->SetTriggerEvent(kControlTriggerMouseOver, theEvent);
    theEvent->Dereference();
    theEvent = new EEUIEPCEMouseOver;
    theForm->GetControl(kPlayCampaignBritishCampaignIIButton)->SetTriggerEvent(kControlTriggerMouseOver, theEvent);
    theEvent->Dereference();
    theEvent = new EEUIEPCEMouseOver;
    theForm->GetControl(kPlayCampaignGermanCampaignIIIButton)->SetTriggerEvent(kControlTriggerMouseOver, theEvent);
    theEvent->Dereference();
    return kErrorOK;
}
