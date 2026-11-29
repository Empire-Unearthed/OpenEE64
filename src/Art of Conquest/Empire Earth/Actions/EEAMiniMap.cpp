// Art of Conquest's functions of Empire Earth/Actions/EEAMiniMap.cpp (tools/game_switch.py): the minimap's building
// groups by kind bit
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
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GETransformation.h"
#include "lle/GETerrainMesh.h"
#include "lle/GE3DLine.h"
#include "lle/GEPhysicalModel.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"

#include "ee/EmpireEarth.h"
#include "ee/EECommunications.h"
#include "ee/RTSWorld.h"
#include "ee/EECameraControl.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMessage.h"
#include "ee/EEAction.h"
#include "ee/EEAMiniMap.h"

// FUNCTION: EXE 0x402aaa
// Sends the selected group (or sets the rally point) to the clicked mini-map location, queued with Shift
void EEAMiniMap::SendGroup()
{
    GE2DPoint theCenter;
    GE2DPoint theLocation;
    GE3DPoint theTile;
    GERectangle theBounds;
    bool theQueue = this->mModifiers & kModifierShift;
    EESelectedGroup* theGroup = ::gWorld.GetCurrentPlayer()->mSelectedGroup;
    bool theRun = (this->mModifiers >> 1) & 1;
    theGroup->GetBounds(theBounds);
    theBounds.GetCenter(theCenter);
    gMiniMapTransformation.Apply(this->mPoint, theLocation);
    long theX = theLocation.GetX();
    long theY = theLocation.GetY();
    if (::gWorld.mMap->GetTile(theX, theY) == NULL) {
        theTile = GE3DPoint(theLocation.GetX(), theLocation.GetY(), 0.0f);
        ::gWorld.mMap->GetClosestTile(&theTile, &theX, &theY);
    }
    float theAngle = UMArcTan2(-(theLocation.GetX() - theCenter.GetX()), theLocation.GetY() - theCenter.GetY());
    long theCount = theGroup->CountUnitsOfKind(2);
    if (theCount == theGroup->GetNumUnits() && (theGroup->mKindFlags & kUnitKindBuilding)) {
        gCommunications->ProcessLocalUserInput(
            new EEMSetRallyGoal(theGroup->GetFirstUnit()->GetUnitID(), GE2DPoint(theX + 0.5f, theY + 0.5f), -1, theQueue),
            kSlotNone);
    } else {
        gCommunications->ProcessLocalUserInput(
            new EEMPathTo(theX + 0.5f, theY + 0.5f, theAngle, !theRun, theQueue), kSlotNone);
    }
}
