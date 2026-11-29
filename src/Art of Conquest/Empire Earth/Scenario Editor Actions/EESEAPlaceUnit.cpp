// Art of Conquest's functions of Empire Earth/Scenario Editor Actions/EESEAPlaceUnit.cpp (tools/game_switch.py): the
// scenario editor's placement with cloaking chains and the three-argument cargo load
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
#include "lle/UIButton.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EERandomMapClass.h"
#include "ee/EERandomMapGenerators.h"
#include "lle/GEOrientation.h"
#include "ee/EETileCoordinate.h"
#include "ee/EEGhostUnit.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EEUIFSEMainGroup.h"
#include "ee/EESEUnit.h"
#include "ee/EESEAPlaceUnit.h"

// FUNCTION: EXE 0x5a9650
// Creates each queued unit at its location (camera objects cloaked, on the nearest tile), finishes buildings
// with their animation, gives power, and loads the unit into its picked transport
void EESEAPlaceUnit::Virtual4()
{
    GEOrientation theOrientation;
    EESEAPlacedUnit theEntry;
    float thePitch = 0.0f;
    EEUnitClass* theClass;
    EEPlayer* thePlayer;
    EEUnit* theUnit;

    while (this->mUnits.size() != 0) {
        theEntry = this->mUnits.back();
        theClass = gUnitClassTable[theEntry.mUnitType];
        thePlayer = gWorld.mPlayers[theEntry.mPlayer];
        if (theClass->mPitchesWithTerrain)
            thePitch = gWorld.mMap->GetTerrainPitch(theEntry.mTransformation);
        theEntry.mTransformation.ConvertToOrientation(theOrientation);
        theEntry.mTransformation.SetOrientationYPR(theOrientation.mYaw, thePitch, 0.0f);
        if (theClass->mUnitType != kUnitTypeCameraObject) {
            if (theEntry.mContainer != NULL)
                theEntry.mTransformation.mMatrix[0][3] = theEntry.mTransformation.mMatrix[1][3] = -10000.0f;
            theUnit = theClass->CreateUnitAt(theEntry.mTransformation, theEntry.mPlayer, false, NULL);
        } else {
            theUnit = theClass->CreateUnitAt(gWorld.mTransformation, theEntry.mPlayer, false, NULL);
            theUnit->GetComplexUnit()->SetCloakableChain(true);
            theUnit->GetComplexUnit()->SetCloakedChain(true);
            GE3DPoint thePoint(theEntry.mTransformation);
            long theX;
            long theY;
            gWorld.mMap->GetClosestTile(&thePoint, &theX, &theY);
            theUnit->mTileX = theX;
            theUnit->mTileY = theY;
            theUnit->UpdateTile(gWorld.mMap);
        }
        thePlayer->UnloadUnitClassMedia(theClass->mUnitType);
        if (theUnit->mTileNode != NULL) {
            if (theClass->IsLandBuilding()) {
                theUnit->GetComplexUnit()->SetBuilt(1, 0, 1);
                theUnit->GetComplexUnit()->SetAnimation(theEntry.mAnimation, -1, 0);
            }
            if (theUnit->mTileNode != NULL && theUnit->mStats->mPower > 0)
                theUnit->GetComplexUnit()->SetPower(theUnit->mStats->mPower);
        }
        if (theEntry.mContainer != NULL) {
            theEntry.mContainer->LoadCargo(theUnit->GetComplexUnit(), false, 0);
            if (!theEntry.mContainer->mIsEditorSelected)
                gUIManager->mScenarioEditorForm->SelectUnit(theEntry.mContainer);
            static_cast<EESEUnit*>(gUIManager->mScenarioEditorForm->mTabGroups[kEditorTabUnits])->UpdateSelection();
            theEntry.mContainer->Dereference();
        }
        this->mUnits.pop_back();
    }
}

// FUNCTION: EXE 0x5a984e
// Creates an empty placement entry (the default animation, no transport)
EESEAPlacedUnit::EESEAPlacedUnit()
    : mContainer(NULL), mPlayer(0), mUnitType(0), mAnimation(7)
{
}
