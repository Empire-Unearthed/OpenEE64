// C:\EEX\Empire Earth\User Interface Thread\EEUIFMGStatusBar.cpp (__FILE__ 0x4cdcb0, ESVERIFY lines 125/148). An
// improvement button drawn as an icon, a status bar and two value labels (RTTI EEUIFMGStatusBar > EEUIBUpgrade;
// vtable 0x44acc4): 0x2691b2..0x269ca8 (ctor, ??_G, GEFontBitmap's local ??_G, dtor, the overrides, MoveIcon).
// Unit flags: the exe module set.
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
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEAction.h"
#include "ee/EEAUpgradeImprovement.h"
#include "ee/EECivilization.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIBUpgrade.h"
#include "ee/EEUIBUpgrade.h"
#include "lle/UIBitmap.h"
#include "lle/UIStatusBar.h"
#include "lle/GEFontBitmap.h"
#include "ee/EEUIFMGStatusBar.h"

const float kScenarioEditorInset = 0.43f;
const float kInset = 0.46f;

// FUNCTION: EXE 0x6691b2
// Creates an improvement button drawn as an icon, a green status bar and two value labels (and a queued
// count), laid out for the main game or the scenario editor
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth.exe 0x6526e7): inArg10 kept (false
// from Empire Earth's callers), and its two verification lines
EEUIFMGStatusBar::EEUIFMGStatusBar(unsigned long inId, unsigned long inIndex, UILayoutUtility* inLayout,
                                   unsigned long inScreenWidth, unsigned long inScreenHeight, const GERectangle& inRectangle,
                                   UIForm* inForm, bool inScenarioEditor, bool inEnabled, bool inArg10)
    : EEUIBUpgrade(inId, inRectangle.GetTopLeft(), (unsigned long)inRectangle.GetWidth(),
                   (unsigned long)inRectangle.GetHeight(), inForm, inIndex, inScenarioEditor, inScenarioEditor == true),
      mEnabled(inEnabled)
{
    GERectangle theIcon;
    GERectangle theBar;
    GERectangle theValue;
    GERectangle theValue2;
    this->mPressed = false;
    this->mArg10 = inArg10;   // DEVIATION: kept for SetRectangle
    // DEVIATION: the parts' rectangles and the labels' fonts come from GetPartRectangles and CreateValueFont, and the
    // count's place from PlaceCount, where this constructor's arithmetic is now, so that SetRectangle lays the parts
    // out the same way (live window resize)
    this->GetPartRectangles(inRectangle, theIcon, theBar, theValue, theValue2);
    this->mIcon = new UIBitmap(this->GetId(), NULL, theIcon, inForm, this->GetIndex());
    this->mBar = new UIStatusBar(this->GetId(), theBar, inForm, this->GetIndex(), 0);
    ESVERIFY_AT(this->mBar, 125);

    this->mBar->SetStatusBarColor(GEColor(0.0f, 1.0f, 0.0f));
    this->mBar->SetBgColor(GEColor(0.5f, 0.5f, 0.5f));
    this->mBar->SetBgOpacity(1.0f);
    GEFont* theFont = this->CreateValueFont(theValue);
    this->mValue = new UITextLabel(UWideString("888"), theFont, this->GetId(), theValue, inForm, 0, this->GetIndex(),
                             0);
    ESVERIFY_AT(this->mValue, 148);
    this->mValue->SetAlignment(kTextAlignRight);
    GEText* theText = this->mValue->GetGEText();
    theText->SetFgColor(GEColor(1.0f, 1.0f, 1.0f));
    theText->SetIsTransparent(true);
    theFont = this->CreateValueFont(theValue2);
    this->mValue2 = new UITextLabel(UWideString("888"), theFont, this->GetId(), theValue2, inForm, 0, this->GetIndex(),
                              0);
    theFont->Dereference();
    this->mValue2->SetAlignment(kTextAlignRight);
    theText = this->mValue2->GetGEText();
    theText->SetFgColor(GEColor(1.0f, 1.0f, 1.0f));
    theText->SetIsTransparent(true);
    this->mBitmap140 = new GEBitmap();
    this->mBitmap144 = new GEBitmap();
    this->mCount = new GEText(theFont);
    this->PlaceCount(this->mCount);
    this->mCount->SetFgColor(GEColor(1.0f, 1.0f, 1.0f));
    this->mCount->SetIsTransparent(true);
    this->mShowCount = false;
    if (inScenarioEditor) {
        this->SetBgColor(GEColor(0.0f, 0.0f, 0.0f));
        this->SetBgOpacity(1.0f);
    }
}

// SYNTHETIC: EXE 0x6697cf
// (the scalar deleting destructor, emitted with the vtable; slot EEUIFMGStatusBar+0x0)

// SYNTHETIC: EXE 0x6697eb
// (GEFontBitmap's scalar deleting destructor, emitted with the exe's copy of its vtable)

// FUNCTION: EXE 0x669808
// Destroys the status bar button and its parts
EEUIFMGStatusBar::~EEUIFMGStatusBar()
{
    delete this->mBar;
    delete this->mIcon;
    delete this->mValue;
    delete this->mValue2;
    this->mBitmap140->Dereference();
    this->mBitmap144->Dereference();
    delete this->mCount;
}

// FUNCTION: EXE 0x669896
// Snapshots the button and its parts for drawing; shows the number of queued improvements
long EEUIFMGStatusBar::CopyData()
{
    EEUIBUpgrade::CopyData();
    this->mBar->CopyData();
    this->mIcon->CopyData();
    this->mValue->CopyData();
    long theResult = this->mValue2->CopyData();
    if (this->mNumQueued > 0) {
        char theBuffer[32];
        PlatIToA(this->mNumQueued, theBuffer, 10);
        this->mCount->SetText(UWideString(theBuffer));
        this->mShowCount = true;
    } else
        this->mShowCount = false;
    this->mCopiedEnabled = this->mEnabled;
    return theResult;
}

// FUNCTION: EXE 0x66993f
// Draws the button face (when enabled), the icon, the bar and the labels
long EEUIFMGStatusBar::DrawPolygons()
{
    if (this->mCopiedEnabled)
        UIButton::DrawPolygons();
    this->mIcon->DrawPolygons();
    this->mBar->DrawPolygons();
    this->mValue->DrawPolygons();
    return this->mValue2->DrawPolygons();
}

// FUNCTION: EXE 0x66997f
// Draws the parts' texts, the second label when it has text, and the queued count
// NEAR: the original copies the count's location y first and stores the rectangle's top later (schedule only)
long EEUIFMGStatusBar::DrawTextA()
{
    GE2DPoint theBottomRight = this->mCount->GetLocation();
    theBottomRight.mY += this->GetHeight();
    theBottomRight.mX += this->GetWidth();
    GERectangle theRectangle(this->mCount->GetLocation(), theBottomRight);
    UIControl::DrawTextA();
    this->mBar->DrawTextA();
    this->mIcon->DrawTextA();
    long theResult = this->mValue->DrawTextA();
    if (this->mValue2->GetText(0).GetLength() > 0)
        theResult = this->mValue2->DrawTextA();
    if (this->mShowCount)
        theResult = this->mForm->DrawClippedText(theRectangle, this->mCount, this);
    return theResult;
}

// FUNCTION: EXE 0x669a40
// On a left press inside an enabled button, nudges the icon down-right as pressed
long EEUIFMGStatusBar::MouseLButtonDown()
{
    GE2DPoint theOffset(1.0f, 1.0f);
    long theResult = 0;
    if (this->mEnabled) {
        if (this->GetRectangle().Contains(this->mForm->GetMouseLocation()) && !this->mPressed) {
            this->MoveIcon(theOffset);
            this->mPressed = true;
        }
        theResult = UIButton::MouseLButtonDown();
    }
    return theResult;
}

// FUNCTION: EXE 0x669a9c
// On a left release inside an enabled button, moves the icon back
long EEUIFMGStatusBar::MouseLButtonUp()
{
    GE2DPoint theOffset(-1.0f, -1.0f);
    long theResult = 0;
    if (this->mEnabled) {
        if (this->GetRectangle().Contains(this->mForm->GetMouseLocation()) && this->mPressed) {
            this->MoveIcon(theOffset);
            this->mPressed = false;
        }
        theResult = UIButton::MouseLButtonUp();
    }
    return theResult;
}

// FUNCTION: EXE 0x669afa
// While the mouse is captured, presses or releases the icon as it enters or leaves the button
// NEAR: ours hoists the imported GERectangle::Contains into a register (one more callee-saved register)
long EEUIFMGStatusBar::MouseMove(const GE2DPoint& inLocation)
{
    if (this->GetHasMouseCapture()) {
        const GERectangle& theRectangle = this->GetRectangle();
        if (theRectangle.Contains(inLocation) && !this->mPressed) {
            GE2DPoint theOffset(1.0f, 1.0f);
            this->MoveIcon(theOffset);
            this->mPressed = true;
        } else if (!theRectangle.Contains(inLocation) && this->mPressed) {
            GE2DPoint theOffset(-1.0f, -1.0f);
            this->MoveIcon(theOffset);
            this->mPressed = false;
        }
    }
    return EEUIBUpgrade::MouseMove(inLocation);
}

// FUNCTION: EXE 0x669b8b
// On a right press inside an enabled button, nudges the icon down-right as pressed
long EEUIFMGStatusBar::MouseRButtonDown()
{
    GE2DPoint theOffset(1.0f, 1.0f);
    long theResult = 0;
    if (this->mEnabled) {
        if (this->GetRectangle().Contains(this->mForm->GetMouseLocation()) && !this->mPressed) {
            this->MoveIcon(theOffset);
            this->mPressed = true;
        }
        theResult = EEUIBUpgrade::MouseRButtonDown();
    }
    return theResult;
}

// FUNCTION: EXE 0x669be6
// On a right release inside an enabled button, moves the icon back
long EEUIFMGStatusBar::MouseRButtonUp()
{
    GE2DPoint theOffset(-1.0f, -1.0f);
    long theResult = 0;
    if (this->mEnabled) {
        if (this->GetRectangle().Contains(this->mForm->GetMouseLocation()) && this->mPressed) {
            this->MoveIcon(theOffset);
            this->mPressed = false;
        }
        theResult = EEUIBUpgrade::MouseRButtonUp();
    }
    return theResult;
}

// FUNCTION: EXE 0x669c43
// Moves the icon by an offset when the improvement can be bought
void EEUIFMGStatusBar::MoveIcon(const GE2DPoint& inOffset)
{
    EEUnit* theUnit = NULL;
    GE2DPoint theLocation = this->GetRectangle().GetTopLeft();
    if (!this->GetCanUpgrade(theUnit, NULL))
        return;
    GE2DPoint theTopLeft = this->mIcon->GetRectangle().GetTopLeft();
    theLocation.SetXY(theTopLeft.GetX() + inOffset.mX, theTopLeft.GetY() + inOffset.mY);
    this->mIcon->SetLocation(theLocation);
}

// DEVIATION: not in the original (live window resize). Works out where the button's parts go in a rectangle: the
// icon, the bar, the value label under the bar and the second label over it. The constructor's arithmetic, moved
// here so that SetRectangle places the parts the same way. The border is the one the button is made with
// (kUpgradeBorderThickness, which was this->GetBorderThickness() in the constructor)
void EEUIFMGStatusBar::GetPartRectangles(const GERectangle& inRectangle, GERectangle& outIcon, GERectangle& outBar,
                                         GERectangle& outValue, GERectangle& outValue2) const
{
    float theInset;
    float theIconSize;
    float theBarLeft;
    if (this->mScenarioEditor) {
        theIconSize = theInset = inRectangle.GetHeight() * kScenarioEditorInset;
        theBarLeft = inRectangle.GetLeft() + kUpgradeBorderThickness;
    } else if (this->mArg10) {
        theIconSize = theInset = inRectangle.GetHeight() * kInset;
        theBarLeft = inRectangle.GetLeft() + kUpgradeBorderThickness;
    } else {
        theInset = inRectangle.GetHeight() * kInset;
        theIconSize = min(inRectangle.GetWidth(), inRectangle.GetHeight());
        theIconSize -= kUpgradeBorderThickness * 2.0f + 0.125f;
        theBarLeft = inRectangle.GetLeft() + theIconSize;
    }
    float theLeft = inRectangle.GetLeft() + kUpgradeBorderThickness;
    outIcon.SetLeft(theLeft);
    outIcon.SetTop(inRectangle.GetTop() + kUpgradeBorderThickness);
    outIcon.SetRight(theLeft + theIconSize);
    outIcon.SetBottom(outIcon.GetTop() + theIconSize);
    outBar.SetLeft(theBarLeft);
    outBar.SetTop(inRectangle.GetTop() + theInset);
    outBar.SetRight(inRectangle.GetRight() - (kUpgradeBorderThickness + 2.0f));
    outBar.SetBottom(inRectangle.GetBottom() - theInset);
    outValue.SetLeft(inRectangle.GetLeft() + kUpgradeBorderThickness);
    outValue.SetTop(outBar.GetBottom() + 2.0f);
    outValue.SetRight(inRectangle.GetRight() - kUpgradeBorderThickness);
    outValue.SetBottom(inRectangle.GetBottom() - kUpgradeBorderThickness);
    outValue2.SetLeft(inRectangle.GetLeft() + kUpgradeBorderThickness);
    outValue2.SetTop(inRectangle.GetTop() + kUpgradeBorderThickness + 2.0f);
    outValue2.SetRight(inRectangle.GetRight() - kUpgradeBorderThickness);
    outValue2.SetBottom(outBar.GetTop());
}

// DEVIATION: not in the original (live window resize). Returns the font of a value label that has a rectangle: font
// 1 at the rectangle's height, with its glyph bitmap where the form does not draw its text with GDI. The
// constructor's lines, moved here so that SetRectangle picks the fonts the same way. The reference is the caller's
GEFont* EEUIFMGStatusBar::CreateValueFont(const GERectangle& inRectangle) const
{
    GEFont* theFont = UIFontTable::CreateClosestFont(1, (unsigned long)inRectangle.GetHeight());
    if (theFont && !theFont->GetFontBitmap() && !this->GetForm()->GetUseGDIForText()) {
        GEFontBitmap* theBitmap = new GEFontBitmap(this->GetForm()->GetManager()->GetRasterizer(), theFont,
                                                   this->GetForm()->GetManager()->GetScreen());
        theBitmap->Dereference();
    }
    return theFont;
}

// DEVIATION: not in the original (live window resize). Gives the button a new rectangle and lays its parts out in it
// as the constructor does: the icon, the bar, the two value labels with fonts of their new heights, and the queued
// count in the second label's font. The original moves only the button's own rectangle, so the parts stay where the
// button was made. The icon is back where it is when not pressed. Its picture stays stretched to the old size
// until the status box fills again (EEUIFMGStatusBox::Fill), which the main game form asks for after a relayout
void EEUIFMGStatusBar::SetRectangle(const GERectangle& inRectangle)
{
    GERectangle theIcon;
    GERectangle theBar;
    GERectangle theValue;
    GERectangle theValue2;
    EEUIBUpgrade::SetRectangle(inRectangle);
    this->GetPartRectangles(inRectangle, theIcon, theBar, theValue, theValue2);
    this->mIcon->SetRectangle(theIcon);
    this->mPressed = false;
    this->mBar->SetRectangle(theBar);
    this->mValue->SetRectangle(theValue);
    GEFont* theFont = this->CreateValueFont(theValue);
    this->mValue->ChangeFont(theFont);
    theFont->Dereference();
    this->mValue2->SetRectangle(theValue2);
    theFont = this->CreateValueFont(theValue2);
    this->mValue2->ChangeFont(theFont);
    this->mCount->SetFont(theFont);
    theFont->Dereference();
    this->PlaceCount(this->mCount);
}
