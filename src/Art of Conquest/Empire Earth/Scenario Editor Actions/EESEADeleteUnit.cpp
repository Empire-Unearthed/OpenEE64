// Art of Conquest's functions of Empire Earth/Scenario Editor Actions/EESEADeleteUnit.cpp (tools/game_switch.py): the
// scenario editor's delete that skips off-map units
#include <windows.h>
#include <mbstring.h>
#include <stdio.h>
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
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GETransformation.h"
#include "lle/GETerrainMesh.h"
#include <vector>
#include <deque>

#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEPlayer.h"
#include "ee/EEHumanPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEAction.h"
#include "ee/EEUIManager.h"
#include "ee/EEUserInterface.h"
#include "ee/EEGraphics.h"
#include "ee/RTSGraphics.h"
#include "ee/EEMiniMap.h"
#include "ee/EEUIMiniMap.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEScenarioManager.h"
#include "ee/EEEnvironmentManager.h"
#include "ee/EEGameOptions.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EERandomMapClass.h"
#include "ee/EERandomMapGenerators.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EEUIFSEMainGroup.h"
#include "ee/EESEUnit.h"
#include "ee/EEAirTrafficControl.h"
#include "ee/EESEADeleteUnit.h"

// the unit order of a delete: path points (unit type 0xdf) first (unit-local predicate; provisional name)
struct EESEADeleteUnitOrder {
    bool operator()(EEUnit* inA, EEUnit* inB) const
        { return inA->GetUnitClass()->GetUnitType() == kUnitTypePathPoint && inB->GetUnitClass()->GetUnitType() != kUnitTypePathPoint; }

};

// FUNCTION: EXE 0x5a6c4c
// Deletes the action's unit or the selected units (all or the first), path points first: off-map units are
// skipped, resources emptied; refreshes the unit tab if a selected transport changed
void EESEADeleteUnit::Virtual4()
{
    std::vector<EEUnit*> theUnits;
    EEUIFScenarioEditor* theEditor = gUIManager->mScenarioEditorForm;
    EEPlayer* thePlayer = gWorld.GetPlayer(this->mPlayer);
    unsigned long theCount = theEditor->GetSelectedUnitCount();
    EEUnit* theUnit;
    unsigned long i;

    this->mUpdateSelection = false;
    if (!UIsNone32(this->mUnitId)) {
        theUnit = static_cast<EEUnit*>(thePlayer->GetUnit(this->mUnitId));
        theUnits.push_back(theUnit);
        if (theUnit->mIsEditorSelected)
            theEditor->DeselectUnit(theUnit);
    } else if (theCount > 0) {
        if (this->mIsGroup) {
            for (i = 0; i < theCount; i++) {
                theUnit = theEditor->GetSelectedUnit(i);
                if (theUnit != NULL)
                    theUnits.push_back(theUnit);
            }
            theEditor->ClearSelection();
        } else {
            theUnit = theEditor->GetFirstSelectedUnit();
            if (theUnit != NULL)
                theUnits.push_back(theUnit);
            theEditor->DeselectFirstUnit();
        }
    }
    USort(theUnits.begin(), theUnits.end(), EESEADeleteUnitOrder());
    for (i = 0; i < theUnits.size(); i++) {
        theUnit = theUnits[i];
        if (theUnit->GetTileX() == -10000 && theUnit->GetTileY() == -10000)
            continue;
        if (theUnit->mTileNode != NULL)
            this->DeleteComplexUnit(static_cast<EEComplexUnit*>(theUnit));
        else {
            if (theUnit->GetUnitClass()->GetCategory() == kUnitCategoryResource)
                theUnit->SetResourceAmount(0);
            theUnit->Kill(false, false, false);
            theUnit->GetPlayer()->KillUnit(theUnit, false);
        }
    }
    if (this->mUpdateSelection)
        (static_cast<EESEUnit*>(gUIManager->mScenarioEditorForm->mTabGroups[kEditorTabUnits]))->UpdateSelection();

}
