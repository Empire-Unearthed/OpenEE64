// C:\EEX\Low-Level Engine\User Interface\UITLScrolling.cpp
// Unit flags (calibrated, docs/CALIBRATION.md "lle"): -O1 -G6 -MD -GR -DLOWLEVELENGINE_EXPORTS
//
// 0x1007fd7d..0x100805c4: the ctor, the dtor, then the out-of-line members in alphabetical order. No key init chains
// (the unit does not include the rasterizer header) and no COMDATs: the inline members, the implicit copy members
// and ??_E are emitted by UIControlsTable.cpp. UITriStateCheckBox.cpp starts at 0x100805c4.
#include <windows.h>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GEBitmap.h"
#include "lle/GERhombus.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/TSCriticalSection.h"
#include "lle/UILayoutUtility.h"
#include "lle/UIEntity.h"
#include "lle/UIEntityGroup.h"
#include "lle/UIControl.h"
#include "lle/UIFormManager.h"
#include "lle/UIForm.h"
#include "lle/UITextLabel.h"
#include "lle/UITLScrolling.h"

// FUNCTION: LLE 0x1007fd7d
// Creates a scrolling text label with a text area inset by the border; not scrolling
UITLScrolling::UITLScrolling(const UWideString& inText, GEFont* inFont, unsigned long inId,
                             const GERectangle& inRectangle, UIForm* inForm, unsigned long inIndex,
                             unsigned long inBorderThickness)
    : UITextLabel(inText, inFont, inId, inRectangle, inForm, 1, inIndex, inBorderThickness)
{
    this->mDrawText = new GEText(inFont);
    this->mTime = 0;
    this->mEndDelay = 0;
    this->mElapsed = 0;
    this->mLastTime = 0;
    this->mPaused = false;
    this->mStartingLine = 0;
    this->mDrawStartingLine = 0;
    this->mDrawLineCount = 0;
    this->mScrolling = false;
    this->mPixelStartingOffset = UMFloor(this->mRectangle.GetTop() + this->GetLayoutBorder() + 1.0f);
    this->mDrawPixelOffset = 0;
    this->SetTextRectangle(GERectangle(this->mRectangle.GetLeft() + this->GetLayoutBorder() + 1.0f,
                                 this->mRectangle.GetTop() + this->GetLayoutBorder() + 1.0f,
                                 this->mRectangle.GetRight() - this->GetLayoutBorder() - 1.0f,
                                 this->mRectangle.GetBottom() - this->GetLayoutBorder() - 1.0f));
}

// FUNCTION: LLE 0x1007ff1b
// Destroys the scrolling label with its draw text
UITLScrolling::~UITLScrolling()
{
    if (this->mDrawText)
        delete this->mDrawText;
}

// DEVIATION: not in the original (live window resize), where the label kept the lines it was made with. The font,
// then the lines wrapped again in the control's rectangle (UITextLabel does that with its next draw copy, which this
// class has its own of)
void UITLScrolling::ChangeFont(GEFont* inFont)
{
    UITextLabel::ChangeFont(inFont);
    this->RecomputeDisplayRange();
}

// DEVIATION: not in the original. The scrolling's clock: adds the time since it was last read to the time the
// scrolling has run for, unless the scrolling is paused
void UITLScrolling::AdvanceClock()
{
    unsigned long theNow = TMGetTime();
    if (this->mScrolling && !this->mPaused)
        this->mElapsed += theNow - this->mLastTime;
    this->mLastTime = theNow;
}

// DEVIATION: not in the original. The pixels the lines have scrolled up by now, for lines of a height. The text has
// mTime: lines that all fit stay where they are; of more lines than fit the first ones stand for a start delay (the
// original's: the time's share of half the lines that fit), then the lines scroll at the original's 2 seconds a
// line, or as much faster as it takes to have the last line in the rectangle when the time is up. It is worked out
// from the time passed and the lines as they are wrapped now, so a text wrapped again (another rectangle or font)
// is where it would be had it always been wrapped so, and its time is the same
long UITLScrolling::GetScrolledPixels(unsigned long inLineHeight) const
{
    if (!(this->GetLineCount() > this->GetNumberLinesDisplayed()))
        return 0;
    unsigned long theStartDelay =
        UMFloatToLong(this->mTime / this->GetLineCount() * (this->GetNumberLinesDisplayed() * 0.5f));
    float theDistance = (float)(this->GetLineCount() * inLineHeight) - this->GetTextRectangle().GetHeight();
    float theScrollTime = (std::min)((float)(theDistance / inLineHeight * 2000.0f), (float)(this->mTime - theStartDelay));
    if (!(this->mElapsed > theStartDelay))
        return 0;
    if (!(this->mElapsed - theStartDelay < theScrollTime))
        return UMFloor(theDistance);
    return UMFloor(theDistance * (this->mElapsed - theStartDelay) / theScrollTime);
}

// FUNCTION: LLE 0x1007ff7c
// Places the lines by the time the scrolling has run for and snapshots the visible ones; fires scrolling-finished
// when the text's time and the end delay are over
// DEVIATION: the lines' place is worked out from the clock (GetScrolledPixels). The original moved them a pixel a
// tick and went from the scroll to the end delay by where the last line had come to, so how long a text took
// depended on how it was wrapped
long UITLScrolling::CopyData()
{
    *this->mDrawText = *this->GetGEText();
    unsigned long theHeight = this->mDrawText->GetFont()->GetHeight();
    float theLineHeight = theHeight;
    long theLines = UMFloor((this->mRectangle.GetHeight() - 2 * this->GetLayoutBorder()) / theLineHeight) + 2;
    if (this->mDrawLines.size() != theLines)
        this->mDrawLines.resize(theLines);
    this->mDrawRectangle = this->GetTextRectangle();
    this->AdvanceClock();
    if (this->mScrolling) {
        this->mStartingLine = 0;
        this->mPixelStartingOffset = UMFloor(this->mRectangle.GetTop() + this->GetLayoutBorder() + 1.0f) -
                                     this->GetScrolledPixels(theHeight);
    }
    while (this->mPixelStartingOffset < this->mRectangle.GetTop() + this->GetLayoutBorder() + 1.0f - theLineHeight) {
        this->mPixelStartingOffset += theHeight;
        this->mStartingLine++;
    }
    if (this->mStartingLine < this->GetLineCount()) {
        this->mDrawPixelOffset = this->mPixelStartingOffset;
        this->mDrawStartingLine = this->mStartingLine;
        unsigned long i = 0;
        long theBottom = UMFloor(this->mRectangle.GetBottom() - this->GetLayoutBorder());
        for (unsigned long y = this->mPixelStartingOffset; y < theBottom; y += theHeight) {
            if (this->mStartingLine + i >= this->GetLineCount())
                break;
            this->mDrawLines[i] = this->GetText(this->mStartingLine + i);
            i++;
        }
        this->mDrawLineCount = i;
    }
    long theResult = UIControl::CopyData();
    if (this->mScrolling && !(this->mElapsed < this->mTime + this->mEndDelay)) {
        this->mScrolling = false;
        this->FireTriggerEvent(kControlTriggerScrollingFinished);
    } else if (this->mScrolling == true)
        this->SetDirty(true);
    return theResult;
}

// FUNCTION: LLE 0x10080261
// Draws the snapshotted lines one font height apart, clipped to the text area
long UITLScrolling::DrawTextA()
{
    long theResult = UIControl::DrawTextA();
    unsigned long theOffset = this->mDrawPixelOffset;
    for (unsigned long i = 0; i < this->mDrawLineCount; i++) {
        this->mDrawText->SetText(this->mDrawLines[i]);
        this->mDrawText->SetLocation(GE2DPoint(this->mDrawRectangle.GetLeft(), this->mDrawText->GetFont()->GetHeight() * i + theOffset));
        theResult = this->GetForm()->DrawClippedText(this->mDrawRectangle, this->mDrawText, this);
    }
    return theResult;
}

// FUNCTION: LLE 0x10080306
// Pauses the scrolling's clock
void UITLScrolling::PauseScrolling()
{
    if (!this->mScrolling)
        return;
    this->AdvanceClock();
    this->mPaused = true;
}

// FUNCTION: LLE 0x10080345
// Lets the paused clock run again and redraws
void UITLScrolling::ResumeScrolling()
{
    if (!this->mScrolling)
        return;
    this->AdvanceClock();
    this->mPaused = false;
    this->SetDirty(true);
}

// FUNCTION: LLE 0x1008048d
// Starts the scrolling: the text has inTime to be read and scrolled in, then inEndDelay passes before the
// scrolling-finished trigger
// DEVIATION: the two times are kept and the clock started (CopyData places the lines by it). The original worked
// out a start delay, a scroll at half a line a second and an end delay here, from the lines as they were wrapped
// then (0x10080383, the other ScrollText, set its three polls by them): a text of more lines than fit lost
// inEndDelay, and one whose lines took longer to scroll than inTime had an end delay below zero, which as an
// unsigned number is 49 days, so its scrolling never finished
void UITLScrolling::ScrollText(unsigned long inTime, unsigned long inEndDelay)
{
    this->mTime = inTime;
    this->mEndDelay = inEndDelay;
    this->mElapsed = 0;
    this->mLastTime = TMGetTime();
    this->mPaused = false;
    this->mScrolling = true;
    this->SetDirty(true);
}

// DEVIATION: not in the original (live window resize). The first line's place is a pixel of the window, taken from
// the control's top when the scrolling starts: it moves with the top of a new rectangle
void UITLScrolling::SetRectangle(const GERectangle& inRectangle)
{
    this->mPixelStartingOffset += UMFloor(inRectangle.GetTop() - this->mRectangle.GetTop());
    UITextLabel::SetRectangle(inRectangle);
}

// FUNCTION: LLE 0x10080590
// Stops scrolling and fires the scrolling-finished trigger
void UITLScrolling::StopScrolling()
{
    if (!this->mScrolling)
        return;
    this->mScrolling = false;
    this->FireTriggerEvent(kControlTriggerScrollingFinished);
}
