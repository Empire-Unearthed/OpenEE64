// Art of Conquest's functions of Empire Earth/Scenario Editor/EESETSObject.cpp (tools/game_switch.py): the trigger
// screen's object panel numbers the families its game's way (15 epochs, its families to 0x4b, its AI kinds to 0x74),
// laid out for its 1024 x 768 editor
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
#include "ee/EESETSObject.h"

#include "ee/EEUnitAction.h"
#include "ee/EEStringIDs.h"

// FUNCTION: EXE 0x58efb7
// NEAR: inline budget: the original calls _Ptrit::operator+ out of line in the three GetString loops (the
// counter in the dead ioIndex slot; ours strength-reduces them, two frame slots more) and refuses the last control's
// inlines (SetTextBoxBgOpacity, SetListBoxAlwaysDirty, the GEColor ctor/dtor)
// Builds the trigger editor's object page: pick mode radios, count, owner, family, class and parent fields,
// the selected unit list and the area, near, attribute, visible-by, state and selected-by filters
EESETSObject::EESETSObject(GEFont* inFont, UIForm* inForm, unsigned long& ioIndex)
{
    GE2DPoint thePosition;
    UWideString theText;
    std::vector<UWideString> theNames;
    UWideString theFormat;
    unsigned long i;
    long j;

    this->mMouseClick = new EESETSAMouseClick;
    this->mLasso = new EESETSALasso;
    this->mSelectUnits = new EESEUICTriggerSelectUnits(inForm, kSETSObjectSelectUnits, ioIndex, this->mMouseClick, this->mLasso);
    inForm->AddControl(this->mSelectUnits, 0);
    ioIndex++;

    gResource->GetString(IDS_SELECT_ON_MAP, theText);
    thePosition.SetX(329.0f);
    thePosition.SetY(504.0f);
    this->mUnitsRadio = new UIRadioButton(kSETSObjectUnitsRadio, theText, inFont, GERectangle(thePosition, 200.0f, 20.0f), inForm, ioIndex, 0,
                                    false, true, false);
    this->mUnitsRadio->SetBgOpacity(0.4f);
    UIEvent* theEvent = new EESEEObjectDetail;
    this->mUnitsRadio->SetTriggerEvent(kControlTriggerChecked, theEvent);
    theEvent->Dereference();
    GEText* theGEText = this->mUnitsRadio->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mUnitsRadio, 10);
    ioIndex++;

    gResource->GetString(IDS_OBJECT_SPECIFICATION, theText);
    thePosition.SetX(329.0f);
    thePosition.SetY(this->mUnitsRadio->GetRectangle().GetBottom() + 1.0f);
    this->mTypeRadio = new UIRadioButton(0x835, theText, inFont, GERectangle(thePosition, 200.0f, 20.0f), inForm, ioIndex, 0,
                                   false, false, false);
    this->mTypeRadio->SetBgOpacity(0.4f);
    theEvent = new EESEEObjectDetail;
    this->mTypeRadio->SetTriggerEvent(kControlTriggerChecked, theEvent);
    theEvent->Dereference();
    theGEText = this->mTypeRadio->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mTypeRadio, 10);
    ioIndex++;

    thePosition.SetX(329.0f);
    thePosition.SetY(566.0f);
    gResource->GetString(IDS_TRIGGER_EDITOR_MIN, theText);
    this->mMinLabel = new UITextLabel(theText, inFont, 0x839, GERectangle(thePosition, 75.0f, (float)inFont->GetHeight()),
                                inForm, 0, ioIndex, 0);
    this->mMinLabel->SetBgOpacity(0.4f);
    theGEText = this->mMinLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mMinLabel, 10);
    ioIndex++;

    thePosition.SetX(341.0f);
    thePosition.SetY(this->mMinLabel->GetRectangle().GetBottom() + 2.0f);
    this->mMinEditBox = new EESETSAEditBox(0x837, inFont, 5, true, thePosition, 50.0f, inFont->GetHeight() + 6, inForm, ioIndex,
                                     2, false, false);
    this->mMinEditBox->SetBgOpacity(0.4f);
    theGEText = this->mMinEditBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mMinEditBox, 10);
    ioIndex++;

    thePosition.SetX(429.0f);
    thePosition.SetY(566.0f);
    gResource->GetString(IDS_TRIGGER_EDITOR_MAX, theText);
    this->mMaxLabel = new UITextLabel(theText, inFont, 0x83a, GERectangle(thePosition, 75.0f, (float)inFont->GetHeight()),
                                inForm, 0, ioIndex, 0);
    this->mMaxLabel->SetBgOpacity(0.4f);
    theGEText = this->mMaxLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mMaxLabel, 10);
    ioIndex++;

    thePosition.SetX(441.0f);
    thePosition.SetY(this->mMaxLabel->GetRectangle().GetBottom() + 2.0f);
    this->mMaxEditBox = new EESETSAEditBox(0x838, inFont, 5, true, thePosition, 50.0f, inFont->GetHeight() + 6, inForm, ioIndex,
                                     2, false, false);
    this->mMaxEditBox->SetBgOpacity(0.4f);
    theGEText = this->mMaxEditBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mMaxEditBox, 10);
    ioIndex++;

    gResource->GetString(IDS_DYNAMIC, theText);
    thePosition.SetX(379.0f);
    thePosition.SetY(this->mTypeRadio->GetRectangle().GetBottom() + 2.0f);
    this->mDynamicCheckBox = new UICheckBox(0x844, theText, inFont, GERectangle(thePosition, 100.0f, 20.0f), inForm, ioIndex, 0,
                                 false);
    this->mDynamicCheckBox->SetBgOpacity(0.4f);
    theGEText = this->mDynamicCheckBox->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mDynamicCheckBox, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(458.0f);
    gResource->GetString(IDS_TRIGGER_EDITOR_OWNER, theText);
    this->mPlayerLabel = new UITextLabel(theText, inFont, 0x83e, GERectangle(thePosition, 200.0f, (float)inFont->GetHeight()),
                                   inForm, 0, ioIndex, 0);
    this->mPlayerLabel->SetBgOpacity(0.4f);
    theGEText = this->mPlayerLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mPlayerLabel, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(this->mPlayerLabel->GetRectangle().GetBottom() + 1.0f);
    std::vector<UWideString> theTemp1;
    this->mPlayer = new EESETSUICBPlayer(0x841, 1, theTemp1, gU531930, thePosition, 200, 400, inForm, ioIndex,
                                   0, 0);
    this->mPlayer->SetTextBoxBgOpacity(0.4f);
    this->mPlayer->SetListBoxAlwaysDirty(true);
    theGEText = this->mPlayer->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mPlayer->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mPlayer->SetBgOpacity(1.0f);
    inForm->AddControl(this->mPlayer, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(this->mPlayer->GetRectangle().GetBottom() + 3.0f);
    gResource->GetString(IDS_FAMILY, theText);
    this->mGroupLabel = new UITextLabel(theText, inFont, 0x83e, GERectangle(thePosition, 200.0f, (float)inFont->GetHeight()),
                                  inForm, 0, ioIndex, 0);
    this->mGroupLabel->SetBgOpacity(0.4f);
    theGEText = this->mGroupLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mGroupLabel, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(this->mGroupLabel->GetRectangle().GetBottom() + 1.0f);
    theNames.resize(0x75);
    for (i = 0; i < 0x75; i++)
        gResource->GetString(i + IDS_UNIT_FAMILY_FIRST, theNames[i]);
    gResource->GetString(IDS_SET, theFormat);
    j = 0;
    i++;
    for (; j < gUnitSetManager.GetSize(); j++) {
        if (gUnitSetManager.GetSet(j) == NULL || gUnitSetManager.GetSet(j)->mShowInEditor != true)
            continue;
        theNames.push_back(UWideString());
        sprintf(theNames[i - 1], theFormat, (const char*)gUnitSetManager.GetSet(j)->GetName());
        this->mUnitSets.push_back(j);
        i++;
    }
    this->mGroupComboBox = new EESETSAComboBox(0x841, 1, theNames, gU531930, thePosition, 200, 400, inForm, ioIndex, 0, 2);
    this->mGroupComboBox->SetTextBoxBgOpacity(0.4f);
    this->mGroupComboBox->SetListBoxAlwaysDirty(true);
    theGEText = this->mGroupComboBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mGroupComboBox->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mGroupComboBox->SetBgOpacity(1.0f);
    inForm->AddControl(this->mGroupComboBox, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(this->mGroupComboBox->GetRectangle().GetBottom() + 3.0f);
    gResource->GetString(IDS_CLASS, theText);
    this->mTypeLabel = new UITextLabel(theText, inFont, 0x83e, GERectangle(thePosition, 200.0f, (float)inFont->GetHeight()),
                                 inForm, 0, ioIndex, 0);
    this->mTypeLabel->SetBgOpacity(0.4f);
    theGEText = this->mTypeLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mTypeLabel, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(this->mTypeLabel->GetRectangle().GetBottom() + 1.0f);
    this->mTypeComboBox = new EESETSAComboBox(0x841, 1, std::vector<UWideString>(), gU531930, thePosition, 200, 400, inForm,
                                        ioIndex, 0, 2);
    this->mTypeComboBox->SetTextBoxBgOpacity(0.4f);
    this->mTypeComboBox->SetListBoxAlwaysDirty(true);
    theGEText = this->mTypeComboBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mTypeComboBox->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mTypeComboBox->SetBgOpacity(1.0f);
    inForm->AddControl(this->mTypeComboBox, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(this->mTypeComboBox->GetRectangle().GetBottom() + 3.0f);
    gResource->GetString(IDS_TRIGGER_EDITOR_USE_OBJECT, theText);
    this->mParentLabel = new UITextLabel(theText, inFont, 0x83e, GERectangle(thePosition, 200.0f, (float)inFont->GetHeight()),
                                   inForm, 0, ioIndex, 0);
    this->mParentLabel->SetBgOpacity(0.4f);
    theGEText = this->mParentLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mParentLabel, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(this->mParentLabel->GetRectangle().GetBottom() + 1.0f);
    this->mParentComboBox = new EESETSAComboBox(0x859, 1, std::vector<UWideString>(), gU531930, thePosition, 200, 400, inForm,
                                          ioIndex, 0, 2);
    this->mParentComboBox->SetTextBoxBgOpacity(0.4f);
    this->mParentComboBox->SetListBoxAlwaysDirty(true);
    theGEText = this->mParentComboBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mParentComboBox->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mParentComboBox->SetBgOpacity(1.0f);
    inForm->AddControl(this->mParentComboBox, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(458.0f);
    gResource->GetString(IDS_UNIT_SELECTED_LIST, theText);
    this->mUnitListLabel = new UITextLabel(theText, inFont, 0x845, GERectangle(thePosition, 200.0f,
                                     (float)inFont->GetHeight()), inForm, 0, ioIndex, 0);
    this->mUnitListLabel->SetBgOpacity(0.4f);
    theGEText = this->mUnitListLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mUnitListLabel, 10);
    ioIndex++;

    thePosition.SetX(589.0f);
    thePosition.SetY(this->mUnitListLabel->GetRectangle().GetBottom() + 1.0f);
    std::vector<UWideString> theTemp2;
    this->mUnitList = new EESETSOUnitList(0x836, theTemp2, gU531930, false, thePosition, 200.0f,
                                    (unsigned long)(this->mMaxEditBox->GetRectangle().GetBottom() - thePosition.GetY()), inForm,
                                    ioIndex, 3);
    theEvent = new EESEEObjectUnitSelect;
    this->mUnitList->SetTriggerEvent(kControlTriggerSelectionChanged, theEvent);
    theEvent->Dereference();
    this->mUnitList->SetBgOpacity(0.4f);
    this->mUnitList->SetScrollBarBgOpacity(0.4f);
    theGEText = this->mUnitList->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mUnitList->GetSelectedBackground()->SetColor(GEColor(0.0f, 0.0f, 1.0f));
    inForm->AddControl(this->mUnitList, 10);
    ioIndex++;

    gResource->GetString(IDS_IN_AREA, theText);
    thePosition.SetX(4.0f);
    thePosition.SetY(616.0f);
    this->mAreaCheck = new UITriStateCheckBox(kSETSObjectAreaCheck, theText, inFont, GERectangle(thePosition, 100.0f, 20.0f), inForm, ioIndex,
                                        0);
    this->mAreaCheck->SetBgOpacity(0.4f);
    theEvent = new EESEEObjectCheck;
    this->mAreaCheck->SetTriggerEvent(kControlTriggerChecked, theEvent);
    this->mAreaCheck->SetTriggerEvent(kControlTriggerUnchecked, theEvent);
    theEvent->Dereference();
    theGEText = this->mAreaCheck->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mAreaCheck, 10);
    ioIndex++;

    thePosition.SetX(114.0f);
    thePosition.SetY(616.0f);
    this->mAreaComboBox = new EESETSEScenarioComboBox(kSETriggerScreenObject, kSETriggerScreenArea, 0x847, 1, std::vector<UWideString>(), gU531930, thePosition, 270.0f,
                                                400, inForm, ioIndex, 0, 2);
    this->mAreaComboBox->SetTextBoxBgOpacity(0.4f);
    this->mAreaComboBox->SetListBoxAlwaysDirty(true);
    theGEText = this->mAreaComboBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mAreaComboBox->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mAreaComboBox->SetBgOpacity(1.0f);
    inForm->AddControl(this->mAreaComboBox, 10);
    ioIndex++;

    theText = "";
    thePosition.SetX(4.0f);
    thePosition.SetY(652.0f);
    this->mNearCheck = new UITriStateCheckBox(kSETSObjectNearCheck, theText, inFont, GERectangle(thePosition, 22.0f, 20.0f), inForm, ioIndex, 0);
    theEvent = new EESEEObjectCheck;
    this->mNearCheck->SetTriggerEvent(kControlTriggerChecked, theEvent);
    this->mNearCheck->SetTriggerEvent(kControlTriggerUnchecked, theEvent);
    theEvent->Dereference();
    inForm->AddControl(this->mNearCheck, 10);
    ioIndex++;

    thePosition.SetX(this->mNearCheck->GetRectangle().GetRight() + 2.0f);
    theNames.resize(3);
    for (i = 0; i < 3; i++)
        gResource->GetString(i + IDS_TRIGGER_PROXIMITY_FIRST, theNames[i]);
    this->mNearModeComboBox = new UIComboBox(0x849, 1, theNames, gU531930, GERectangle(thePosition, 80.0f, 20.0f), 400, inForm,
                                 ioIndex, 0, 2);
    this->mNearModeComboBox->SetTextBoxBgOpacity(0.4f);
    theGEText = this->mNearModeComboBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mNearModeComboBox->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mNearModeComboBox->SetBgOpacity(1.0f);
    inForm->AddControl(this->mNearModeComboBox, 10);
    ioIndex++;

    thePosition.SetX(114.0f);
    this->mNearObjectComboBox = new UIComboBox(0x849, 1, std::vector<UWideString>(), gU531930, GERectangle(thePosition, 270.0f, 20.0f),
                                 400, inForm, ioIndex, 0, 2);
    this->mNearObjectComboBox->SetTextBoxBgOpacity(0.4f);
    this->mNearObjectComboBox->SetListBoxAlwaysDirty(true);
    theGEText = this->mNearObjectComboBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mNearObjectComboBox->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mNearObjectComboBox->SetBgOpacity(1.0f);
    inForm->AddControl(this->mNearObjectComboBox, 10);
    ioIndex++;

    gResource->GetString(IDS_HAS_ATTRIBUTE, theText);
    thePosition.SetX(4.0f);
    thePosition.SetY(688.0f);
    this->mHasAttributeCheck = new UITriStateCheckBox(0x84a, theText, inFont, GERectangle(thePosition, 110.0f, 20.0f), inForm, ioIndex,
                                      0);
    this->mHasAttributeCheck->SetBgOpacity(0.4f);
    theEvent = new EESEEObjectCheck;
    this->mHasAttributeCheck->SetTriggerEvent(kControlTriggerChecked, theEvent);
    this->mHasAttributeCheck->SetTriggerEvent(kControlTriggerUnchecked, theEvent);
    theEvent->Dereference();
    theGEText = this->mHasAttributeCheck->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mHasAttributeCheck, 10);
    ioIndex++;

    thePosition.SetX(4.0f);
    thePosition.SetY(this->mHasAttributeCheck->GetRectangle().GetBottom() + 1.0f);
    theNames.resize(0x4b);
    for (i = 0; i < 0x4b; i++)
        gResource->GetString(i + IDS_TRIGGER_ATTRIBUTE_FIRST, theNames[i]);
    this->mAttributeComboBox = new UIComboBox(0x84b, 1, theNames, gU531930, GERectangle(thePosition, 225.0f, 20.0f), 400, inForm,
                                 ioIndex, 0, 2);
    this->mAttributeComboBox->SetTextBoxBgOpacity(0.4f);
    this->mAttributeComboBox->SetListBoxAlwaysDirty(true);
    theGEText = this->mAttributeComboBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mAttributeComboBox->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mAttributeComboBox->SetBgOpacity(1.0f);
    inForm->AddControl(this->mAttributeComboBox, 10);
    ioIndex++;

    thePosition.SetX(this->mHasAttributeCheck->GetRectangle().GetRight() + 130.0f);
    thePosition.SetY(this->mHasAttributeCheck->GetRectangle().GetTop());
    gResource->GetString(IDS_TRIGGER_EDITOR_MIN, theText);
    this->mAttributeMinLabel = new UITextLabel(theText, inFont, 0x84b, GERectangle(thePosition, 45.0f, 20.0f), inForm, 0, ioIndex, 0);
    this->mAttributeMinLabel->SetBgOpacity(0.4f);
    theGEText = this->mAttributeMinLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mAttributeMinLabel, 10);
    ioIndex++;

    thePosition.SetY(this->mAttributeMinLabel->GetRectangle().GetBottom() + 1.0f);
    this->mAttributeMinEditBox = new UIEditBox(0x84a, gU531930, 5, true, GERectangle(thePosition, 45.0f, 20.0f), inForm, ioIndex, 2,
                               false, false);
    this->mAttributeMinEditBox->SetBgOpacity(0.4f);
    theGEText = this->mAttributeMinEditBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mAttributeMinEditBox, 10);
    ioIndex++;

    thePosition.SetX(this->mHasAttributeCheck->GetRectangle().GetRight() + 180.0f);
    thePosition.SetY(this->mHasAttributeCheck->GetRectangle().GetTop());
    gResource->GetString(IDS_TRIGGER_EDITOR_MAX, theText);
    this->mAttributeMaxLabel = new UITextLabel(theText, inFont, 0x84d, GERectangle(thePosition, 45.0f, 20.0f), inForm, 0, ioIndex, 0);
    this->mAttributeMaxLabel->SetBgOpacity(0.4f);
    theGEText = this->mAttributeMaxLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mAttributeMaxLabel, 10);
    ioIndex++;

    thePosition.SetY(this->mAttributeMaxLabel->GetRectangle().GetBottom() + 1.0f);
    this->mAttributeMaxEditBox = new UIEditBox(0x84c, gU531930, 5, true, GERectangle(thePosition, 45.0f, 20.0f), inForm, ioIndex, 2,
                               false, false);
    this->mAttributeMaxEditBox->SetBgOpacity(0.4f);
    theGEText = this->mAttributeMaxEditBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mAttributeMaxEditBox, 10);
    ioIndex++;

    thePosition.SetX(this->mHasAttributeCheck->GetRectangle().GetRight() + 230.0f);
    thePosition.SetY(this->mHasAttributeCheck->GetRectangle().GetTop());
    theText = "%";
    this->mPercentLabel = new UITextLabel(theText, inFont, 0x856, GERectangle(thePosition, 20.0f, 20.0f), inForm, 0, ioIndex, 0);
    this->mPercentLabel->SetBgOpacity(0.4f);
    theGEText = this->mPercentLabel->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mPercentLabel, 10);
    ioIndex++;

    thePosition.SetY(this->mPercentLabel->GetRectangle().GetBottom() + 1.0f);
    theText = "";
    this->mAttributePercentCheckBox = new UICheckBox(0x857, theText, inFont, GERectangle(thePosition, 20.0f, 20.0f), inForm, ioIndex, 0,
                                 false);
    this->mAttributePercentCheckBox->SetBgOpacity(0.4f);
    inForm->AddControl(this->mAttributePercentCheckBox, 10);
    ioIndex++;

    gResource->GetString(IDS_VISIBLE_BY, theText);
    thePosition.SetX(404.0f);
    thePosition.SetY(616.0f);
    this->mVisibleByCheck = new UITriStateCheckBox(kSETSObjectVisibleByCheck, theText, inFont, GERectangle(thePosition, 100.0f, 20.0f), inForm, ioIndex,
                                      0);
    theEvent = new EESEEObjectCheck;
    this->mVisibleByCheck->SetTriggerEvent(kControlTriggerChecked, theEvent);
    this->mVisibleByCheck->SetTriggerEvent(kControlTriggerUnchecked, theEvent);
    theEvent->Dereference();
    this->mVisibleByCheck->SetBgOpacity(0.4f);
    theGEText = this->mVisibleByCheck->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mVisibleByCheck, 10);
    ioIndex++;

    thePosition.SetX(508.0f);
    thePosition.SetY(616.0f);
    std::vector<UWideString> theTemp3;
    this->mPlayerBC = new EESETSUICBPlayer(0x84f, 1, theTemp3, gU531930, thePosition, 0x96, 400, inForm,
                                     ioIndex, 0, 2);
    this->mPlayerBC->SetTextBoxBgOpacity(0.4f);
    this->mPlayerBC->SetListBoxAlwaysDirty(true);
    theGEText = this->mPlayerBC->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mPlayerBC->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mPlayerBC->SetBgOpacity(1.0f);
    inForm->AddControl(this->mPlayerBC, 10);
    ioIndex++;

    gResource->GetString(IDS_HAS_STATE, theText);
    thePosition.SetX(404.0f);
    thePosition.SetY(652.0f);
    this->mHasStateCheck = new UITriStateCheckBox(kSETSObjectHasStateCheck, theText, inFont, GERectangle(thePosition, 100.0f, 20.0f), inForm, ioIndex,
                                      0);
    this->mHasStateCheck->SetBgOpacity(0.4f);
    theEvent = new EESEEObjectCheck;
    this->mHasStateCheck->SetTriggerEvent(kControlTriggerChecked, theEvent);
    this->mHasStateCheck->SetTriggerEvent(kControlTriggerUnchecked, theEvent);
    theEvent->Dereference();
    theGEText = this->mHasStateCheck->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mHasStateCheck, 10);
    ioIndex++;

    thePosition.SetX(508.0f);
    thePosition.SetY(652.0f);
    this->mActionComboBox = new UIComboBox(0x851, 1, std::vector<UWideString>(), gU531930,
                                     GERectangle(thePosition, 150.0f, 20.0f), 400, inForm, ioIndex, 0, 2);
    this->mActionComboBox->SetTextBoxBgOpacity(0.4f);
    this->mActionComboBox->SetListBoxAlwaysDirty(true);
    theGEText = this->mActionComboBox->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mActionComboBox->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mActionComboBox->SetBgOpacity(1.0f);
    inForm->AddControl(this->mActionComboBox, 10);
    ioIndex++;

    gResource->GetString(IDS_SELECTED_BY, theText);
    thePosition.SetX(404.0f);
    thePosition.SetY(688.0f);
    this->mSelectedByCheck = new UITriStateCheckBox(kSETSObjectSelectedByCheck, theText, inFont, GERectangle(thePosition, 100.0f, 20.0f), inForm, ioIndex,
                                      0);
    this->mSelectedByCheck->SetBgOpacity(0.4f);
    theEvent = new EESEEObjectCheck;
    this->mSelectedByCheck->SetTriggerEvent(kControlTriggerChecked, theEvent);
    this->mSelectedByCheck->SetTriggerEvent(kControlTriggerUnchecked, theEvent);
    theEvent->Dereference();
    theGEText = this->mSelectedByCheck->GetTextLabel()->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    inForm->AddControl(this->mSelectedByCheck, 10);
    ioIndex++;

    thePosition.SetX(508.0f);
    thePosition.SetY(688.0f);
    std::vector<UWideString> theTemp4;
    this->mPlayerCC = new EESETSUICBPlayer(0x853, 1, theTemp4, gU531930, thePosition, 0x96, 400, inForm,
                                     ioIndex, 0, 2);
    this->mPlayerCC->SetTextBoxBgOpacity(0.4f);
    this->mPlayerCC->SetListBoxAlwaysDirty(true);
    theGEText = this->mPlayerCC->GetGEText();
    theGEText->SetFgColor(GEColor(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f));
    theGEText->SetIsTransparent(true);
    this->mPlayerCC->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
    this->mPlayerCC->SetBgOpacity(1.0f);
    inForm->AddControl(this->mPlayerCC, 10);
    ioIndex++;

    this->SetDetailMode(true);
}

// FUNCTION: EXE 0x5920f1
// NEAR: the original hoists atoi into ebx, calls the vector members out of line (ICF aliases) and
// _Ptrit::operator+ for the group/action lookups
// Writes the page into the selected scenario object: name, units, min/max counts (clamped to each other),
// owner, family, class, parent, the filter check boxes and their values
void EESETSObject::Store()
{
    std::vector<unsigned long> theUnits;
    UString theActionName;
    UWideString theName;
    EESMObject* theObject = gWorld.GetScenarioManager()->GetScenarioObject(this->mSelection + 1);
    theName = gUIManager->mScenarioEditorForm->GetTriggerScreen()->GetName();
    theObject->SetName(theName);
    theObject->mIsSelectOnMap = this->mUnitsRadio->GetIsChecked();
    theObject->SetUnits(this->mUnitIDs);
    if (atoi(this->mMaxEditBox->GetText(0)) < atoi(this->mMinEditBox->GetText(0)))
        this->mMaxEditBox->SetText(atoi(this->mMinEditBox->GetText(0)));
    else if (atoi(this->mMinEditBox->GetText(0)) > atoi(this->mMaxEditBox->GetText(0)))
        this->mMinEditBox->SetText(atoi(this->mMaxEditBox->GetText(0)));
    theObject->mMinCount = atoi(this->mMinEditBox->GetText(0));
    theObject->mMaxCount = atoi(this->mMaxEditBox->GetText(0));
    theObject->mIsDynamic = this->mDynamicCheckBox->GetIsChecked();
    theObject->mOwner = this->mPlayer->GetSelectedPlayer();
    unsigned long theGroup;
    this->mGroupComboBox->GetCurrentSelection(theGroup);
    if (theGroup >= 0x75)
        theGroup = *(this->mUnitSets.begin() + (theGroup - 0x75)) + 0x75;
    theObject->mFamily = theGroup;
    unsigned long theType;
    this->mTypeComboBox->GetCurrentSelection(theType);
    if (UIsNone32(theType))
        theType = 0;
    theObject->mClass = this->mUnitTypes[theType];
    unsigned long theParent;
    this->mParentComboBox->GetCurrentSelection(theParent);
    theObject->SetParent(theParent);
    theObject->mInAreaCheck = this->mAreaCheck->GetCheckState();
    theObject->mNearCheck = this->mNearCheck->GetCheckState();
    theObject->mHasAttributeCheck = this->mHasAttributeCheck->GetCheckState();
    theObject->mVisibleByCheck = this->mVisibleByCheck->GetCheckState();
    theObject->mHasStateCheck = this->mHasStateCheck->GetCheckState();
    theObject->mSelectedByCheck = this->mSelectedByCheck->GetCheckState();
    unsigned long theArea;
    this->mAreaComboBox->GetCurrentSelection(theArea);
    if (!UIsNone32(theArea))
        theObject->mArea = theArea;
    else
        theObject->mInAreaCheck = 0;
    this->mNearModeComboBox->GetCurrentSelection(theObject->mNearMode);
    unsigned long theValue;
    this->mNearObjectComboBox->GetCurrentSelection(theValue);
    if (!UIsNone32(theValue))
        theObject->mNearObject = theValue;
    else
        theObject->mNearCheck = 0;
    this->mAttributeComboBox->GetCurrentSelection(theObject->mAttribute);
    if (this->mAttributeMaxEditBox->GetTextAsInt(0) < this->mAttributeMinEditBox->GetTextAsInt(0))
        this->mAttributeMaxEditBox->SetText(this->mAttributeMinEditBox->GetTextAsInt(0));
    else if (this->mAttributeMinEditBox->GetTextAsInt(0) > this->mAttributeMaxEditBox->GetTextAsInt(0))
        this->mAttributeMinEditBox->SetText(this->mAttributeMaxEditBox->GetTextAsInt(0));
    theObject->mAttributeMin = this->mAttributeMinEditBox->GetTextAsInt(0);
    theObject->mAttributeMax = this->mAttributeMaxEditBox->GetTextAsInt(0);
    theObject->mIsAttributePercent = this->mAttributePercentCheckBox->GetIsChecked();
    theObject->mVisibleByPlayer = this->mPlayerBC->GetSelectedPlayer();
    unsigned long theAction;
    this->mActionComboBox->GetCurrentSelection(theAction);
    theActionName = *(this->mActionComboBox->GetListBox()->GetDataArray().begin() + theAction);
    theObject->mState = EEUnitAction::sActionIDs.find(theActionName)->second;
    theObject->mSelectedByPlayer = this->mPlayerCC->GetSelectedPlayer();
}

// FUNCTION: EXE 0x5925a2
// NEAR: inline budget (begin()/operator+ out of line in the original) and the local vectors' frame slots
// Fills the page from the selected scenario object: object lists, units selected on the map, counts, owner,
// family, class, filters and state (a parent past the list resets the near-object combo instead)
void EESETSObject::Load()
{
    std::vector<UWideString> theNames;
    std::vector<UWideString> theActions;
    std::vector<unsigned long> theUnits;
    unsigned long i;
    this->mNearObjectComboBox->DeleteAllEntries();
    this->mParentComboBox->DeleteAllEntries();
    gWorld.mScenarioManager->GetObjectNames(theNames);
    for (i = 0; i < theNames.size(); i++) {
        this->mNearObjectComboBox->AppendLine(theNames[i]);
        this->mParentComboBox->AppendLine(theNames[i]);
    }
    EESMObject* theObject = gWorld.mScenarioManager->GetScenarioObject(this->mSelection + 1);
    gUIManager->mScenarioEditorForm->GetTriggerScreen()->GetNameEditBox()->SetText(theObject->mName);
    if (theObject->mIsSelectOnMap)
        this->mUnitsRadio->Check();
    else
        this->mTypeRadio->Check();
    theObject->GetUnits(theUnits);
    static_cast<EEUIFScenarioEditor*>(this->mAreaCheck->GetForm())->ClearSelection();
    this->mUnitIDs.clear();
    for (i = 0; i < theUnits.size(); i++) {
        RTSUnit* theUnit = gWorld.GetUnit(theUnits[i]);
        if (theUnit != NULL)
            (static_cast<EEUIFScenarioEditor*>(this->mAreaCheck->GetForm()))->SelectUnit(static_cast<EEUnit*>(theUnit));
    }
    this->mMinEditBox->SetText(theObject->mMinCount);
    this->mMaxEditBox->SetText(theObject->mMaxCount);
    this->mDynamicCheckBox->SetChecked(theObject->mIsDynamic);
    this->mPlayer->SetSelectedPlayer(theObject->mOwner);
    unsigned long theGroup = theObject->mFamily;
    if (theGroup >= 0x75) {
        if (std::find(this->mUnitSets.begin(), this->mUnitSets.end(), theObject->mFamily - 0x75) != this->mUnitSets.end())
            theGroup = (std::find(this->mUnitSets.begin(), this->mUnitSets.end(), theObject->mFamily - 0x75) - this->mUnitSets.begin()) +
                       0x75;
        else
            theGroup = 0;
    }
    if (theGroup < this->mGroupComboBox->GetListBox()->GetLineCount())
        this->mGroupComboBox->SetCurrentSelection(theGroup);
    else
        this->mGroupComboBox->SetCurrentSelection(0);
    this->mTypeComboBox->SetCurrentSelection(0);
    for (unsigned long t = 0; t < this->mUnitTypes.size(); t++) {
        if (this->mUnitTypes[t] == theObject->mClass) {
            this->mTypeComboBox->SetCurrentSelection(t);
            break;
        }
    }
    this->mAreaCheck->SetCheckState(theObject->mInAreaCheck);
    this->mNearCheck->SetCheckState(theObject->mNearCheck);
    this->mHasAttributeCheck->SetCheckState(theObject->mHasAttributeCheck);
    this->mVisibleByCheck->SetCheckState(theObject->mVisibleByCheck);
    this->mHasStateCheck->SetCheckState(theObject->mHasStateCheck);
    this->mSelectedByCheck->SetCheckState(theObject->mSelectedByCheck);
    if (theObject->GetArea() < this->mAreaComboBox->GetListBox()->GetLineCount())
        this->mAreaComboBox->SetCurrentSelection(theObject->mArea);
    else if (this->mAreaComboBox->GetListBox()->GetLineCount() > 0)
        this->mAreaComboBox->SetCurrentSelection(0);
    this->mNearModeComboBox->SetCurrentSelection(theObject->mNearMode);
    if (theObject->GetNearObject() < this->mNearObjectComboBox->GetListBox()->GetLineCount())
        this->mNearObjectComboBox->SetCurrentSelection(theObject->mNearObject);
    else if (this->mNearObjectComboBox->GetListBox()->GetLineCount() > 0)
        this->mNearObjectComboBox->SetCurrentSelection(0);
    if (theObject->GetParent() < this->mParentComboBox->GetListBox()->GetLineCount())
        this->mParentComboBox->SetCurrentSelection(theObject->mParent);
    else if (this->mParentComboBox->GetListBox()->GetLineCount() > 0)
        this->mNearObjectComboBox->SetCurrentSelection(0);
    this->mAttributeComboBox->SetCurrentSelection(theObject->mAttribute);
    this->mAttributeMinEditBox->SetText(theObject->mAttributeMin);
    this->mAttributeMaxEditBox->SetText(theObject->mAttributeMax);
    this->mAttributePercentCheckBox->SetChecked(theObject->mIsAttributePercent);
    this->mPlayerBC->SetSelectedPlayer(theObject->mVisibleByPlayer);
    theActions = this->mActionComboBox->GetListBox()->GetDataArray();
    for (i = 0; i < theActions.size(); i++) {
        unsigned long theAction = theObject->mState;
        std::map<unsigned long, UString>::iterator it = EEUnitAction::sActionNames.find(theAction);
        if (it != EEUnitAction::sActionNames.end() && theActions[i] == it->second)
            break;
    }
    this->mActionComboBox->SetCurrentSelection(i < theActions.size() ? i : 0);
    this->mPlayerCC->SetSelectedPlayer(theObject->mSelectedByPlayer);
    this->UpdateSelection();
}
