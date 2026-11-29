// C:\EEX\Empire Earth\UI Events\EEUIEScrollZoomEvents.cpp (file name inferred: no __FILE__; RTTI classes
// EEUIEGrabScroll, EEUIEKeyboardScroll, EEUIEHotKeyZoom). The camera's grab scroll, keyboard scroll and hot-key zoom
// events: 0x1d99ff..0x1d9d67. One unit, not three: their constants are one .rdata run right after the game settings
// unit's vtables (0x446480 0.05 keyboard, 0x446484 0.07 grab, 0x446488/0x44648c zoom), so the keyboard's constant
// precedes the grab's although the grab's code comes first (definition order in one object). Their ctors/??_G sit with
// their creators elsewhere. 0x1d9d67 (PlayerTypeFromMenu, called only by the lobby: 0x1db039, 0x1db068) is the first
// function of EEUIELobbyEvents.cpp, so this unit ends at 0x1d9d67. Unit flags: the exe module set.
#include <windows.h>
#include <mbstring.h>
#include <algorithm>
#include <atomic>
#include <chrono>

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

#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EECameraControl.h"
#include "ee/EEWorld.h"
#include "ee/EEMouse.h"
#include "ee/EEGameOptions.h"
#include "ee/EEGamePreferences.h"
#include "ee/EEUIEGrabScroll.h"
#include <math.h>
#include "lle/GE3DPoint.h"
#include "lle/GETransformation.h"
#include "lle/GETerrainMesh.h"
#include "lle/GE3DLine.h"
#include "lle/GEVector.h"
#include "ee/EEMap.h"   // DEVIATION: GetGrabScroll
#include "ee/EEUIEKeyboardScroll.h"
#include "ee/EEUIEHotKeyZoom.h"

static const float kKeyboardScrollFactor = 0.05f;
static const float kGrabScrollFactor = 0.07f;
static const float kZoomStepMinimum = 0.0035f;
static const float kZoomStepScale = 0.00649999967f;

// DEVIATION: not in the original. The grab scroll's camera move for a move of the mouse, in pixels: the ground is
// held where the pointer stands, so the ground that was the mouse's move away from the pointer comes under it, and
// what is seen moves as far as the mouse did. Gives EECameraControl::Scroll's arguments for that: Scroll moves the
// focus over the ground by its arguments' length, along the ground direction its view gives them, so they are that
// direction's screen delta, as long as the two ground points are apart. False when the pointer is not over the map
// (the caller scrolls by the original's factors then)
static bool GetGrabScroll(float inMoveX, float inMoveY, float& outDX, float& outDY)
{
    EEMap* theMap = gWorld.mMap;
    GE3DLine theLine;
    GE3DPoint theHeld;
    GE3DPoint theComing;
    GEVector theAcross;
    GEVector theUp;
    if (theMap == NULL)
        return false;
    theMap->GetScreenLine(gMouse->mPosition, theLine);
    if (theMap->GetLocationOnLine(theLine, theHeld, true) == NULL)
        return false;
    theMap->GetScreenLine(GE2DPoint(gMouse->mPosition.GetX() - inMoveX, gMouse->mPosition.GetY() - inMoveY), theLine);
    if (theMap->GetLocationOnLine(theLine, theComing, true) == NULL)
        return false;
    float theGroundX = theComing.GetX() - theHeld.GetX();
    float theGroundY = theComing.GetY() - theHeld.GetY();
    float theLength = (float)sqrt(theGroundX * theGroundX + theGroundY * theGroundY);
    gWorld.mCameraControl.mView.Apply(GEVector(1.0f, 0.0f, 0.0f), theAcross);
    gWorld.mCameraControl.mView.Apply(GEVector(0.0f, 1.0f, 0.0f), theUp);
    float theDeterminant = theAcross.GetX() * theUp.GetY() - theUp.GetX() * theAcross.GetY();
    if (theDeterminant > -0.000001f && theDeterminant < 0.000001f)
        return false;
    float theX = (theGroundX * theUp.GetY() - theUp.GetX() * theGroundY) / theDeterminant;
    float theY = (theAcross.GetX() * theGroundY - theGroundX * theAcross.GetY()) / theDeterminant;
    float theScreenLength = (float)sqrt(theX * theX + theY * theY);
    if (theScreenLength <= 0.0f) {
        outDX = 0.0f;
        outDY = 0.0f;
    } else {
        outDX = theX / theScreenLength * theLength;
        outDY = theY / theScreenLength * theLength;
    }
    return true;
}

// FUNCTION: EXE 0x5d99ff
// Middle-button grab scroll: while held, scrolls the camera by the mouse motion (scaled by zoom and grab speed)
// and takes over mouse-move events with the cursor frozen; release restores them
// DEVIATION: the camera is scrolled so that the ground moves under the pointer as far as the mouse moved
// (GetGrabScroll; was the mouse's motion times the zoom and the "Grab Scroll Speed" setting, in the same direction
// as the motion: the camera went the mouse's way and the ground the other, at a speed of its own)
long EEUIEGrabScroll::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    ISEntity* theX;
    ISEntity* theY;
    ISEntity* theButton;
    gISMouse->GetEntity(kMouseXAxis, theX);
    gISMouse->GetEntity(kMouseYAxis, theY);
    gISMouse->GetEntity(kMouseMiddleButton, theButton);
    if (!theButton)
        return kErrorOK;
    if (this->mIsGrabbing) {
        float theSpeed = gGamePreferences.mSettings.GetGrabScrollSpeed();
        float theZoom = gWorld.mCameraControl.GetZoom();
        float theDX = theX->GetValue() * (theZoom + 0.5f) * (theSpeed + 0.5f) * kGrabScrollFactor;
        float theDY = -(theY->GetValue() * (gGamePreferences.mSettings.GetGrabScrollSpeed() + 0.5f)
                        * (gWorld.mCameraControl.GetZoom() + 0.5f) * kGrabScrollFactor);
        if (theX->GetValue() != 0 || theY->GetValue() != 0)   // DEVIATION: the ground held under the pointer
            GetGrabScroll((float)theX->GetValue(), (float)theY->GetValue(), theDX, theDY);
        if (theDX != 0.0f || theDY != 0.0f)
            gWorld.mCameraControl.Scroll(theDX, theDY);
        if (theButton->GetValue() == 0) {
            this->mIsGrabbing = false;
            inForm->SetMouseMoveEvent(this->mSavedMouseMoveEvent);
            if (this->mSavedMouseMoveEvent) {
                this->mSavedMouseMoveEvent->Dereference();
                this->mSavedMouseMoveEvent = NULL;
            }
            gMouse->mIsFrozen = false;
        }
    } else if (theButton->GetValue() == 1) {
        this->mIsGrabbing = true;
        this->mSavedMouseMoveEvent = inForm->GetMouseMoveEvent();
        if (this->mSavedMouseMoveEvent)
            this->mSavedMouseMoveEvent->Reference();
        inForm->SetMouseMoveEvent(this);
        gMouse->mIsFrozen = true;
    }
    return kErrorOK;
}

// DEVIATION: not in the original. The held arrow keys: the direction's key and when the hotkey last fired it
// (EEUIEKeyboardScroll::ProcessEvent), for EEScrollHeldKeys. The original scrolled one step a pass of the interface
// thread, so its speed was the passes' rate (about 470 a second) and the view moved by the passes each frame saw; the
// renderer scrolls one step for each kKeyboardScrollPass seconds, the speed it had at that rate
static const double kKeyboardScrollPass = 1.0 / 470.0;
// a direction is held while its key is down and the hotkey fired it within this (a chat line or a menu over the game
// takes the keys from it)
static const long long kKeyboardScrollHeld = 100000;   // microseconds
static ISEntity* volatile sHeldKeys[4];
static std::atomic<long long> sHeldSince[4];

static long long HeldNow()
{
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

// FUNCTION: EXE 0x5d9b6f
// Scrolls the camera one step up, down, left or right, scaled by zoom and the grab scroll speed setting
// DEVIATION: marks the direction as held instead: the renderer scrolls it at each frame (EEScrollHeldKeys)
long EEUIEKeyboardScroll::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    unsigned long theDirection = this->mDirection & 3;
    UIHotKey* theHotKey = dynamic_cast<UIHotKey*>(inEntity);
    sHeldKeys[theDirection] = theHotKey != NULL ? theHotKey->GetKey() : NULL;
    sHeldSince[theDirection].store(HeldNow(), std::memory_order_relaxed);
    return kErrorOK;
}

// DEVIATION: not in the original. The original's step of each held direction (EEUIEKeyboardScroll::ProcessEvent's) for
// the seconds given, at kKeyboardScrollPass seconds a step, in one scroll
void EEScrollHeldKeys(float inSeconds)
{
    long long theNow = HeldNow();
    float theDX = 0.0f;
    float theDY = 0.0f;
    float theSpeed = gGamePreferences.mSettings.GetGrabScrollSpeed() + 0.5f;
    float theZoom = gWorld.mCameraControl.GetZoom() + 0.5f;
    float theSteps = (float)(inSeconds / kKeyboardScrollPass);
    for (unsigned long theDirection = 0; theDirection < 4; theDirection++) {
        ISEntity* theKey = sHeldKeys[theDirection];
        if (theKey == NULL || theNow - sHeldSince[theDirection].load(std::memory_order_relaxed) > kKeyboardScrollHeld ||
            theKey->GetValue() == 0)
            continue;
        switch (theDirection) {
        case 0:
            theDY += theSpeed * theZoom * kKeyboardScrollFactor * theSteps;
            break;
        case 1:
            theDY -= theZoom * (theSpeed * kKeyboardScrollFactor) * theSteps;
            break;
        case 2:
            theDX -= theZoom * (theSpeed * kKeyboardScrollFactor) * theSteps;
            break;
        case 3:
            theDX += theSpeed * theZoom * kKeyboardScrollFactor * theSteps;
            break;
        }
    }
    if (theDX != 0.0f || theDY != 0.0f)
        gWorld.mCameraControl.Scroll(theDX, theDY);
}

// FUNCTION: EXE 0x5d9c3b
// Zooms the camera one step in or out (step grows with zoom), clamped to 0..1; in camera mode 3 (outside a
// cinematic) returns to mode 0 at the default zoom instead; nothing when zooming is disabled
long EEUIEHotKeyZoom::ProcessEvent(UIForm* inForm, UIEntity* inEntity)
{
    float theZoom = gWorld.mCameraControl.GetZoom();
    float theAngle = theZoom * 1.5707964f;
    float theStep = min(max(UMCos(1.5707964f - theAngle), 0.0f), 1.0f);
    if (gGamePreferences.mSettings.mZoomEnabled) {
        if (!gWorld.mInCinematic && gWorld.mCameraControl.mMode == 3) {
            gWorld.mCameraControl.SetMode(0);
            gWorld.mCameraControl.ResetZoom();
            gWorld.mCameraControl.SetChanged();
        } else {
            theStep = theStep * kZoomStepScale + kZoomStepMinimum;
            if (this->mDirection == 0)
                theZoom = theZoom - theStep;
            else
                theZoom = theZoom + theStep;
            theZoom = min(max(theZoom, 0.0f), 1.0f);
            gWorld.mCameraControl.SetZoom(theZoom);
        }
    }
    return kErrorOK;
}
