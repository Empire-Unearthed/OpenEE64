// EESEPanelBand: a tab's band of the scenario editor, the rows mods add above its bottom panel (new unit, not in the
// original game; EEUIFScenarioEditor::AddBandRow). Plain arithmetic in the design's pixels, so that it is tested alone
// (tests/editor/panel_band_test.cpp, tools/xbuild.py editortest).
//
// The band stands on the bottom panel's top and grows upward: its lowest row is its gap above the panel, each next row
// its gap above the one below. The panel is drawn from the band's top (EEUIFScenarioEditor::GetPanelRectangle), so the
// rows lie inside the panel. A row's pitch is its height plus its gap; the band's height is the sum of the pitches. An
// empty band is 0 high.
#ifndef EE_EESEPANELBAND_H
#define EE_EESEPANELBAND_H

#include <vector>

// No row: a row asked for that could not be given, a control wider than a row
const unsigned long kSENoBandRow = 0xffffffff;

class EESEPanelBand {
public:
    EESEPanelBand() : mHeight(0.0f) {}
    // A row of inHeight design pixels, inGap above the band so far -> its number (0 the lowest)
    unsigned long AddRow(float inHeight, float inGap);
    unsigned long GetRowCount() const { return (unsigned long)this->mRows.size(); }
    // The row's top and bottom, the band standing on inPanelTop
    void GetRow(unsigned long inRow, float inPanelTop, float& outTop, float& outBottom) const;
    float GetHeight() const { return this->mHeight; }
    // The next place for a control inWidth wide, inGap after the last one, between inLeft and inRight, in the row or,
    // when it is full, in its continuation rows (a new one added on top of the band when the last is full: the same
    // height and gap) -> the row it went in and its left; kSENoBandRow when it is wider than a row
    unsigned long TakePlace(unsigned long inRow, float inWidth, float inGap, float inLeft, float inRight,
                            float& outLeft);
    // Every row taken away: the band is 0 high again
    void Clear();

private:
    struct EESEBandRow {
        float mBottom;              // above the panel's top: the band's height below it plus its gap
        float mHeight;
        float mGap;
        float mNext;                // where the next control goes, from the left (0: none yet)
        unsigned long mContinuation;    // the row a full row's controls go on in (kSENoBandRow: none yet)
    };
    std::vector<EESEBandRow> mRows;
    float mHeight;                  // the sum of the rows' pitches
};

#endif
