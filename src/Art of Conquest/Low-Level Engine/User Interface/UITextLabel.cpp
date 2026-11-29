// Art of Conquest's functions of Low-Level Engine/User Interface/UITextLabel.cpp (tools/game_switch.py): Art of
// Conquest's text labels
#include <windows.h>
#include <mbstring.h>
#include <stdlib.h>
#include <string.h>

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

// The margin a fitted label keeps around its text (0x10099b54, 6.0f; a named const: CopyData multiplies it by 0.5f
// at run time) (provisional name).
const float kTextLabelMargin = 6.0f;

// FUNCTION: LLE 0x1007e9cb
// Creates, updates or marks for removal the scroll bar depending on whether the lines overflow the visible rows
void UITextLabel::CheckScrollBar()
{
    if (this->mScrollBar != NULL && !this->mScrollBarRemoved) {
        if (this->mLines.size() <= this->mNumberLinesDisplayed) {
            this->mScrollBarRemoved = true;
            this->SetDirty(true);
            this->SetBgRectangle(this->mRectangle);
        } else
            this->mScrollBar->SetRange(0, this->mLines.size() - this->mNumberLinesDisplayed);
    } else if (this->mLines.size() > this->mNumberLinesDisplayed) {
        if (this->mScrollBar == NULL) {
            this->mScrollBar = new UIScrollBar(this->mId, this->mScrollBarRectangle.GetTopLeft(),
                                         this->mScrollBarRectangle.GetBottom() + 1.0f - this->mScrollBarRectangle.GetTop(), 1,
                                         this->mForm, this->mIndex, this->GetBorderThickness());
            this->mScrollBar->SetRange(0, this->mLines.size() - this->mNumberLinesDisplayed);
            this->mScrollBar->SetPageSize(this->mNumberLinesDisplayed > 1 ? this->mNumberLinesDisplayed - 1 : this->mNumberLinesDisplayed);
            this->mScrollBar->SetBgColor(this->mScrollBarBgColor);
            this->mScrollBar->SetBgOpacity(this->mScrollBarBgOpacity);
            this->SetBgRectangle(GERectangle(this->mRectangle.GetLeft(), this->mRectangle.GetTop(),
                                       this->mScrollBar->GetRectangle().GetLeft() - 1.0f, this->mRectangle.GetBottom()));
        } else
            this->mScrollBar->SetRange(0, this->mLines.size() - this->mNumberLinesDisplayed);
        this->mScrollBarRemoved = false;
    }
    this->ComputeTextLabelRect();
}

// FUNCTION: LLE 0x1007ebf2
// With fit-to-text on, shrinks the label rectangle around its (visible) lines and marks it dirty when it changed
void UITextLabel::ComputeTextLabelRect()
{
    GERectangle theRectangle = this->mOriginalRectangle;
    if (!this->mFitRectToText)
        return;
    float theWidth;
    float theHeight;
    if (this->mLabelType == 0 && this->mLines.size() > 0) {
        this->mText->SetText(*this->mLines[0]);
        theWidth = this->mText->GetTextExtent().GetWidth();
        theHeight = this->mText->GetTextExtent().GetHeight();
        if (this->mAlignment == kTextAlignCenter)
            theRectangle.SetLeft(theRectangle.GetWidth() * 0.5f + theRectangle.GetLeft() - theWidth * 0.5f);
        else if (this->mAlignment == kTextAlignRight)
            theRectangle.SetLeft(theRectangle.GetRight() - theWidth);
        theRectangle.SetTop(theRectangle.GetHeight() * 0.5f + theRectangle.GetTop() - theHeight * 0.5f);
    } else {
        theHeight = 0.0f;
        theWidth = 0.0f;
        unsigned long i;
        unsigned long theEnd;
        if (this->mScrollBar != NULL && !this->mScrollBarRemoved) {
            i = this->mScrollBar->GetSlider()->GetCurrentRangeValue();
            theEnd = this->mNumberLinesDisplayed + i;
        } else {
            i = 0;
            theEnd = this->mLines.size();
        }
        for (; i < theEnd; i++) {
            this->mText->SetText(*this->mLines[i]);
            theHeight += this->mText->GetTextExtent().GetHeight();
            if (this->mText->GetTextExtent().GetWidth() > theWidth)
                theWidth = this->mText->GetTextExtent().GetWidth();
        }
    }
    theRectangle.SetRight(theRectangle.GetLeft() + kTextLabelMargin + theWidth);
    theRectangle.SetBottom(theRectangle.GetTop() + theHeight);
    theRectangle.RoundToNearest();
    if (theRectangle != this->mRectangle) {
        // Fixed (SetRectangle): the rectangle the text is fitted in is kept over this call, which gives the fitted one
        GERectangle theOriginalRectangle = this->mOriginalRectangle;
        this->SetRectangle(theRectangle);
        this->mOriginalRectangle = theOriginalRectangle;
        this->SetDirty(true);
    }
}
