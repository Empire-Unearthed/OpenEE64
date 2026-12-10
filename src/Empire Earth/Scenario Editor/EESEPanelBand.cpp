// EESEPanelBand: a tab's band of the scenario editor, the rows mods add above its bottom panel (new unit, not in the
// original game; ee/EESEPanelBand.h).
#include "ee/EESEPanelBand.h"

unsigned long EESEPanelBand::AddRow(float inHeight, float inGap)
{
    EESEBandRow theRow;
    theRow.mBottom = this->mHeight + inGap;
    theRow.mHeight = inHeight;
    theRow.mGap = inGap;
    theRow.mNext = 0.0f;
    theRow.mContinuation = kSENoBandRow;
    this->mRows.push_back(theRow);
    this->mHeight += inHeight + inGap;
    return (unsigned long)this->mRows.size() - 1;
}

void EESEPanelBand::GetRow(unsigned long inRow, float inPanelTop, float& outTop, float& outBottom) const
{
    const EESEBandRow& theRow = this->mRows[inRow];
    outBottom = inPanelTop - theRow.mBottom;
    outTop = outBottom - theRow.mHeight;
}

unsigned long EESEPanelBand::TakePlace(unsigned long inRow, float inWidth, float inGap, float inLeft, float inRight,
                                       float& outLeft)
{
    if (inRow >= this->mRows.size() || inWidth > inRight - inLeft)
        return kSENoBandRow;
    // (a full row's controls go on in its continuation, and that one's when it is full too: a control goes after the
    // last one placed, in the last row of the chain, never back into a row before it)
    unsigned long theRow = inRow;
    while (this->mRows[theRow].mContinuation != kSENoBandRow)
        theRow = this->mRows[theRow].mContinuation;
    while (true) {
        const float theLeft = this->mRows[theRow].mNext == 0.0f ? inLeft : this->mRows[theRow].mNext + inGap;
        if (theLeft + inWidth <= inRight) {
            outLeft = theLeft;
            this->mRows[theRow].mNext = theLeft + inWidth;
            return theRow;
        }
        if (this->mRows[theRow].mContinuation == kSENoBandRow) {
            const unsigned long theNew = this->AddRow(this->mRows[theRow].mHeight, this->mRows[theRow].mGap);
            this->mRows[theRow].mContinuation = theNew;
        }
        theRow = this->mRows[theRow].mContinuation;
    }
}

void EESEPanelBand::Clear()
{
    this->mRows.clear();
    this->mHeight = 0.0f;
}
