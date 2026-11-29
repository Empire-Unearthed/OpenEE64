// EEAoCEditor: Art of Conquest's option of the scenario editor's game page (new unit, not in the original game). The
// editor is the game's own under the mod; Art of Conquest's game page has one check box more, Use Carbon Resource (a
// scenario's gWorld.mUsingCarbon: its text of EESEGamePage's constructor, destructor, Load and Save, 0x577b83's
// neighbours). The module adds it through the page's hooks (ee/EEModEvents.h): made, loaded, saved, closed.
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
#include "lle/UIControlsTable.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMessage.h"
#include "ee/EECommunications.h"
#include "lle/UResourceFile.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UITextLabel.h"
#include "ee/EmpireEarth.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGraphics.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEAction.h"
#include "ee/EEABuild.h"
#include "ee/EEACalamity.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEUIFMGMainGroup.h"
#include "ee/EEUIFMGUnitHack.h"
#include "ee/EEUIManager.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIEMainGameEvents.h"
#include "ee/EEUICSelectUnits.h"
#include "ee/EEUICCommandUnits.h"
#include "ee/EEButtonObject.h"
#include "ee/EEUnitSetManager.h"
#include "lle/USingleton.h"
#include "ee/EECalamityClass.h"
#include "ee/EECalamityManager.h"
#include "ee/EECameraControl.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEMap.h"
#include "ee/EEGhostUnit.h"
#include "ee/EEMouse.h"
#include "ee/EEPhysics.h"
#include "ee/EEUnitPicker.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUIBUpgrade.h"
#include "ee/EEUIFMGAttribute.h"
#include "ee/EEUICPortrait.h"
#include "lle/UIBitmap.h"
#include "lle/UIStatusBar.h"
#include "ee/EEUIFMGStatusBar.h"
#include "ee/EEUIFMGStatusBox.h"
#include "ee/EEStringIDs.h"
#include "lle/UISlider.h"
#include "lle/UICheckBox.h"
#include "ee/EEModData.h"
#include "ee/EEModEvents.h"
#include "ee/EEModNative.h"

#include "EEAoCMod.h"

extern EE_DATA GEFont* gU531934;   // the editor's check boxes' font (a global of Empire Earth.cpp)

static UICheckBox* sUseCarbonCheckBox;

// editor_game_page_made: the check box, made as the page makes its own (Art of Conquest's text of the constructor)
static void EEAoCGamePageMade(EESEGamePage* inPage, UIForm* inForm, unsigned long& ioIndex, GE2DPoint& ioPlace)
{
    UWideString theText;
    gResource->GetString(IDS_USE_CARBON_RESOURCE, theText);
    sUseCarbonCheckBox = new UICheckBox(0x17c, theText, gU531934, GERectangle(ioPlace, 175.0f, 20.0f), inForm, ioIndex,
                                        0, false);
    sUseCarbonCheckBox->SetBgOpacity(0.4f);
    GEText* theGEText = sUseCarbonCheckBox->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(0.99607843f, 0.96862745f, 0.1254902f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(sUseCarbonCheckBox, 8);
    ++ioIndex;
    ioPlace.SetXY(sUseCarbonCheckBox->GetRectangle().GetLeft(), sUseCarbonCheckBox->GetRectangle().GetBottom() + 5.0f);
}

// editor_game_page_loaded
static void EEAoCGamePageLoaded(EESEGamePage* inPage)
{
    if (sUseCarbonCheckBox != NULL)
        sUseCarbonCheckBox->SetChecked(gWorld.mUsingCarbon);
}

// editor_game_page_saved
static void EEAoCGamePageSaved(EESEGamePage* inPage)
{
    if (sUseCarbonCheckBox != NULL)
        gWorld.mUsingCarbon = sUseCarbonCheckBox->GetIsChecked();
}

// editor_game_page_closed
static void EEAoCGamePageClosed(EESEGamePage* inPage)
{
    delete sUseCarbonCheckBox;
    sUseCarbonCheckBox = NULL;
}

void EEAoCRegisterEditor(const EEModHost* inHost, const EEMod& inMod)
{
    inHost->mOn(inMod, "editor_game_page_made",
                (EEModFunction)static_cast<EEModEditorGamePageMadeFunction>(&EEAoCGamePageMade));
    inHost->mOn(inMod, "editor_game_page_loaded",
                (EEModFunction)static_cast<EEModEditorGamePageFunction>(&EEAoCGamePageLoaded));
    inHost->mOn(inMod, "editor_game_page_saved",
                (EEModFunction)static_cast<EEModEditorGamePageFunction>(&EEAoCGamePageSaved));
    inHost->mOn(inMod, "editor_game_page_closed",
                (EEModFunction)static_cast<EEModEditorGamePageFunction>(&EEAoCGamePageClosed));
}
