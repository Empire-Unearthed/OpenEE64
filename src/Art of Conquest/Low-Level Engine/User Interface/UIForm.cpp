// Art of Conquest's functions of Low-Level Engine/User Interface/UIForm.cpp (tools/game_switch.py): Art of Conquest's
// forms: hot keys removed by key and modifiers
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
#include "lle/U2DRectangle.h"
#include "lle/GERasterizer.h"
#include "lle/GERhombus.h"
#include "lle/GEBitmap.h"
#include "lle/GEText.h"
#include "lle/FSFileSpec.h"
#include "lle/TMPoll.h"
#include "lle/TSCriticalSection.h"
#include "lle/TSScheduler.h"
#include "lle/Input System.h"
#include "lle/ISKeyboard.h"
#include "lle/ISMouse.h"
#include "lle/UILayoutUtility.h"
#include "lle/UIAnchor.h"
#include "lle/UIControl.h"
#include "lle/UIButton.h"
#include "lle/UIRadioButton.h"
#include "lle/UITextLabel.h"
#include "lle/UIEvent.h"
#include "lle/UIEMouseWheelScroll.h"
#include "lle/UIEntityGroup.h"
#include "lle/UIBackground.h"
#include "lle/UIHotKey.h"
#include "lle/UIIMECandidate.h"
#include "lle/UIFormManager.h"
#include "lle/UIForm.h"
#include "lle/UIControlsTable.h"
#include "lle/UIManager.h"

// FUNCTION: LLE 0x10072c82
// Deletes the first hot key of a group that matches the key and the three modifiers
void UIForm::RemoveHotKey(unsigned long inKey, unsigned long inModifier1, unsigned long inModifier2,
                          unsigned long inModifier3, unsigned long inGroup)
{
    ISEntity* theKey;
    ISEntity* theModifiers[3];
    gISKeyboard->GetEntity(inKey, theKey);
    gISKeyboard->GetEntity(inModifier1, theModifiers[0]);
    gISKeyboard->GetEntity(inModifier2, theModifiers[1]);
    gISKeyboard->GetEntity(inModifier3, theModifiers[2]);
    if (inGroup >= this->mHotKeys.size())
        return;
    std::vector<UIHotKey*>::iterator theIterator;
    for (theIterator = this->mHotKeys[inGroup].begin(); theIterator != this->mHotKeys[inGroup].end(); theIterator++) {
        UIHotKey* theHotKey = *theIterator;
        if (theHotKey->mKey != theKey || theHotKey->mModifiers[0] != theModifiers[0] ||
            theHotKey->mModifiers[1] != theModifiers[1] || theHotKey->mModifiers[2] != theModifiers[2])
            continue;
        std::vector<UIHotKey*>::iterator theListIterator = this->mHotKeyList.begin();
        while (theListIterator != this->mHotKeyList.end())
            if (*theIterator == *theListIterator)
                this->mHotKeyList.erase(theListIterator);
            else
                theListIterator++;
        delete *theIterator;
        this->mHotKeys[inGroup].erase(theIterator);
        return;
    }
}
