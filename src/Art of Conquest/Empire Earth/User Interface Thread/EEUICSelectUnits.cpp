// Art of Conquest's functions of Empire Earth/User Interface Thread/EEUICSelectUnits.cpp (tools/game_switch.py): the
// drag box kept in whole pixels and rebuilt as the mouse moves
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
#include "ee/EEMouse.h"
#include "ee/EEUnitPicker.h"
#include "ee/EEAction.h"
#include "ee/EEAMouseClick.h"
#include "ee/EEALasso.h"
#include "lle/GELine.h"
#include "ee/EEUICSelectUnits.h"

// FUNCTION: EXE 0x659775
// Snapshots the box for drawing while dragging, clipped to the game view, and redraws what it covers
long EEUICSelectUnits::CopyData()
{
    if (this->mDragging) {
        this->mRA0 = this->GetRectangle();
        this->mRA0.And(gViewport.GetViewRectangle());
        this->GetForm()->GetManager()->AddDirtyRectangle(this->mRA0, this->GetForm());
        this->GetForm()->RedrawIntersectControls(this->mRA0);
        this->mD1 = true;
    } else
        this->mD1 = false;
    return UIControl::CopyData();
}

// FUNCTION: EXE 0x659cfc
// Extends the drag box to the mouse, clamped to the game view; dragging starts after 10 pixels
long EEUICSelectUnits::MouseMove(const GE2DPoint& inLocation)
{
    GERectangle theRectangle;
    GE2DPoint theOld = this->mDragEnd;
    if (gViewport.GetViewRectangle().Contains(inLocation)) {
        this->mDragEnd = inLocation;
        this->mDragEnd.SetX((float)UMFloatToLong(this->mDragEnd.GetX()));
        this->mDragEnd.SetY((float)UMFloatToLong(this->mDragEnd.GetY()));
    } else {
        float theY;
        float theX;
        if (inLocation.GetY() < gViewport.GetViewRectangle().GetTop())
            theY = gViewport.GetViewRectangle().GetTop();
        else if (inLocation.GetY() > gViewport.GetViewRectangle().GetBottom() - 1.0f)
            theY = gViewport.GetViewRectangle().GetBottom() - 1.0f;
        else
            theY = inLocation.GetY();
        if (inLocation.GetX() < gViewport.GetViewRectangle().GetLeft())
            theX = gViewport.GetViewRectangle().GetLeft();
        else if (inLocation.GetX() > gViewport.GetViewRectangle().GetRight())
            theX = gViewport.GetViewRectangle().GetRight();
        else
            theX = inLocation.GetX();
        this->mDragEnd.SetX((float)UMFloatToLong(theX));
        this->mDragEnd.SetY((float)UMFloatToLong(theY));
    }
    if (!this->mDragging && this->GetDisplayMode() == kDisplayModeShown && this->mDragStart.DistanceTo(this->mDragEnd) >= 10.0f)
        this->mDragging = true;
    if (theOld == this->mDragEnd)
        return 0;
    if (this->mDragStart.GetX() < this->mDragEnd.GetX()) {
        theRectangle.SetLeft(this->mDragStart.GetX());
        theRectangle.SetRight(this->mDragEnd.GetX());
    } else {
        theRectangle.SetRight(this->mDragStart.GetX());
        theRectangle.SetLeft(this->mDragEnd.GetX());
    }
    if (this->mDragStart.GetY() < this->mDragEnd.GetY()) {
        theRectangle.SetTop(this->mDragStart.GetY());
        theRectangle.SetBottom(this->mDragEnd.GetY());
    } else {
        theRectangle.SetBottom(this->mDragStart.GetY());
        theRectangle.SetTop(this->mDragEnd.GetY());
    }
    this->SetRectangle(theRectangle);
    this->GetForm()->GetManager()->AddDirtyRectangle(this->GetRectangle(), this->GetForm());
    this->GetForm()->RedrawIntersectControls(this->GetRectangle());
    return 0;
}

// FUNCTION: EXE 0x659ec5
// Starts a drag selection at a point, confining the mouse to the game view
void EEUICSelectUnits::StartSelection(const GE2DPoint& inLocation)
{
    this->mDragStart = inLocation;
    this->mDragStart.SetX((float)UMFloatToLong(this->mDragStart.GetX()));
    this->mDragStart.SetY((float)UMFloatToLong(this->mDragStart.GetY()));
    gMouse->SetBounds(gViewport.GetViewRectangle());
    this->SetRectangle(GERectangle(this->mDragStart, this->mDragStart));
    this->CaptureKeyboard();
    this->CaptureMouse();
    this->ReleaseCapturedKeyboard();
    this->SetDisplayMode(kDisplayModeShown);
    this->UpdateMouse(inLocation);
}
