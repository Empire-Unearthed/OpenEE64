// Art of Conquest's functions of Empire Earth/Scenario Manager/EEScenarioManager.cpp (tools/game_switch.py): Art of
// Conquest's scenario manager: object lookup by id for text tokens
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
#include "ee/EEDeleteVectorContents.h"
#include "lle/UResourceFile.h"
#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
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
#include "ee/EEStringIDs.h"
#include "ee/EEPersistentTag.h"

extern float gF4BE374;                       // 0x4be374 (= 1.0f; Update ends the cinematic when it is 1; provisional name)
extern float& gSideScrollSpeed;               // 0x530828 (MoveCameraToStart's camera step scale; provisional name)

// FUNCTION: EXE 0x5b0d37
// Swaps a user object with the next one, moves its Exists condition down one place too and renumbers references
void EEScenarioManager::MoveObjectDown(unsigned long inIndex)
{
    EESMObject* theObject = this->mObjects[inIndex];
    if (inIndex <= 0 || inIndex == this->mObjects.size() - 1)
        return;
    this->mObjects[inIndex] = this->mObjects[inIndex + 1];
    this->mObjects[inIndex + 1] = theObject;
    for (unsigned long i = 1; i < this->mConditions.size() - 1; i++) {
        EESMCondition* theCondition = this->mConditions[i];
        if (theCondition->GetType() != kSMConditionObject || theCondition->GetObjectIndex() != inIndex)
            continue;
        this->mConditions[i] = this->mConditions[i + 1];
        this->mConditions[i + 1] = theCondition;
        this->RenumberConditions(i, i + 1);
        break;
    }
    this->RenumberObjects(inIndex, inIndex + 1);
}
