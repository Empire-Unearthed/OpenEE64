// Art of Conquest's functions of Empire Earth/User Interface Thread/EEUICCommandUnits.cpp (tools/game_switch.py): the
// space units that can face, the command point in whole pixels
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
#include "lle/UResourceFile.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UIScrollBar.h"
#include "lle/UITextLabel.h"
#include "lle/UIEditBox.h"
#include "ee/EmpireEarth.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGraphics.h"
#include "lle/GEModel.h"
#include "lle/GEModelManager.h"
#include "lle/GEMaterial.h"
#include "lle/GEPolygonArray.h"
#include "lle/GE3DLine.h"
#include "ee/EEAction.h"
#include "ee/EEAMouseClick.h"
#include "ee/EEUICCommandUnits.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA unsigned long& gTexturePixelDepth;    // 0x5308b4
extern GEViewport gU4E8F08;                 // 0x4e8f08 the game view viewport (provisional name)
extern float& gCameraZoom;                   // 0x5317f0 (the arrow scale less 0.5) (provisional name)

// FUNCTION: EXE 0x65829c
// Starts a right-drag command at the point under the mouse, noting whether any selected unit can face; with
// no unit or tile there it sends the command at once without a target
void EEUICCommandUnits::StartCommand(const GE2DPoint& inLocation)
{
    EESelectedGroup* theGroup = gWorld.GetCurrentPlayer()->mSelectedGroup;
    unsigned long theModifiers = gISKeyboard->GetModifierState();
    unsigned long theCount = theGroup->GetNumUnits();
    bool theCanFace = false;
    EETile* theLocation;
    if (EEPointUnitOrTile(inLocation, theLocation, this->mPosition, true)) {
        for (unsigned long i = 0; i < theCount && !theCanFace; i++) {
            long theKind = theGroup->GetUnit(i)->GetUnitClass()->mCategory;
            if (theKind == kUnitCategoryNaval || theKind == kUnitCategoryLand || theKind == kUnitCategoryLandCitizen || theKind == kUnitCategoryHelicopter || theKind == kUnitCategorySubmergedNaval || theKind == kUnitCategoryLandPriest ||
                theKind == kUnitCategoryNavalPriest || theKind == kUnitCategoryNavalCitizen || theKind == kUnitCategoryLand8 || theKind == kUnitCategoryLand15 || theKind == kUnitCategoryLandMilitaryHero || theKind == kUnitCategoryLandTransport ||
                theKind == kUnitCategoryHelicopterTransport || theKind == kUnitCategoryNavalTransport || theKind == kUnitCategorySpaceTransport || theKind == kUnitCategorySpaceship || theKind == kUnitCategoryHelicopterPriest || theKind == kUnitCategoryNavalBuilding)
                theCanFace = true;
            else
                theCanFace = false;
        }
        this->mCanFace = theCanFace;
        this->mHasFacing = false;
        this->mDownLocation = inLocation;
        this->mDownLocation.SetX((float)UMFloatToLong(this->mDownLocation.GetX()));
        this->mDownLocation.SetY((float)UMFloatToLong(this->mDownLocation.GetY()));
        this->SetRectangle(GERectangle(this->mDownLocation, this->mDownLocation));
        this->GetForm()->RedrawIntersectControls(this->GetRectangle());
        this->CaptureKeyboard();
        this->CaptureMouse();
        this->ReleaseCapturedKeyboard();
        this->UpdateMouse(inLocation);
        this->SetDisplayMode(kDisplayModeShown);
    } else
        this->mListener->Execute(0.0f, 0.0f, false, theModifiers, false, 0.0f, false);
}
