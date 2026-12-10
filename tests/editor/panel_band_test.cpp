// Tests of the scenario editor's band of the mods' rows (include/ee/EESEPanelBand.h, src/Empire Earth/Scenario
// Editor/EESEPanelBand.cpp), the same source on every system: built and run by `python -I tools/xbuild.py editortest`
// with the band's unit alone. Prints one line per failed check and a summary; the exit code is the number of failed
// checks (capped at 100).
#include <stdio.h>

#include "ee/EESEPanelBand.h"

static int sChecks;
static int sFailures;
static const char* sSection = "";

#define CHECK(c) Check((c), #c, __LINE__)

static void Check(bool inOk, const char* inText, int inLine)
{
    sChecks++;
    if (!inOk) {
        sFailures++;
        printf("FAIL [%s] line %d: %s\n", sSection, inLine, inText);
    }
}

// The panel's top in the design (the editor's bottom panel, EEUIFScenarioEditor::CreateBackground)
static const float kPanelTop = 438.0f;
// A row's ends (the panel's left + 5, its right - 4)
static const float kLeft = 5.0f;
static const float kRight = 795.0f;

static void TestEmpty()
{
    sSection = "empty";
    EESEPanelBand theBand;
    CHECK(theBand.GetHeight() == 0.0f);
    CHECK(theBand.GetRowCount() == 0);
    float theLeft = -1.0f;
    CHECK(theBand.TakePlace(0, 10.0f, 4.0f, kLeft, kRight, theLeft) == kSENoBandRow);
}

static void TestStacking()
{
    sSection = "stacking";
    EESEPanelBand theBand;
    // the report's terrain block: three rows of 22 with 4 between
    CHECK(theBand.AddRow(22.0f, 4.0f) == 0);
    CHECK(theBand.AddRow(22.0f, 4.0f) == 1);
    CHECK(theBand.AddRow(22.0f, 4.0f) == 2);
    CHECK(theBand.GetHeight() == 78.0f);
    float theTop, theBottom;
    theBand.GetRow(0, kPanelTop, theTop, theBottom);
    CHECK(theBottom == kPanelTop - 4.0f && theTop == kPanelTop - 26.0f);
    theBand.GetRow(2, kPanelTop, theTop, theBottom);
    CHECK(theBottom == kPanelTop - 56.0f && theTop == kPanelTop - 78.0f);
    // a row of its own height and gap
    CHECK(theBand.AddRow(30.0f, 2.0f) == 3);
    CHECK(theBand.GetHeight() == 110.0f);
    theBand.GetRow(3, kPanelTop, theTop, theBottom);
    CHECK(theBottom == kPanelTop - 80.0f && theTop == kPanelTop - 110.0f);
    theBand.Clear();
    CHECK(theBand.GetHeight() == 0.0f && theBand.GetRowCount() == 0);
}

static void TestFlow()
{
    sSection = "flow";
    EESEPanelBand theBand;
    const unsigned long theRow = theBand.AddRow(22.0f, 4.0f);
    float theLeft = -1.0f;
    CHECK(theBand.TakePlace(theRow, 300.0f, 4.0f, kLeft, kRight, theLeft) == theRow && theLeft == kLeft);
    CHECK(theBand.TakePlace(theRow, 300.0f, 4.0f, kLeft, kRight, theLeft) == theRow && theLeft == 309.0f);
    // wider than a row: refused, nothing taken
    CHECK(theBand.TakePlace(theRow, 791.0f, 4.0f, kLeft, kRight, theLeft) == kSENoBandRow);
    CHECK(theBand.GetRowCount() == 1);
    // the row is full: one continuation on top
    CHECK(theBand.TakePlace(theRow, 300.0f, 4.0f, kLeft, kRight, theLeft) == 1 && theLeft == kLeft);
    CHECK(theBand.GetRowCount() == 2 && theBand.GetHeight() == 52.0f);
    // a second flow into the full row lands in that continuation after the last control, not a new row nor back in
    // the first row
    CHECK(theBand.TakePlace(theRow, 100.0f, 4.0f, kLeft, kRight, theLeft) == 1 && theLeft == 309.0f);
    CHECK(theBand.GetRowCount() == 2);
    // a bad row
    CHECK(theBand.TakePlace(7, 10.0f, 4.0f, kLeft, kRight, theLeft) == kSENoBandRow);
}

static void TestTwoMods()
{
    sSection = "two mods";
    EESEPanelBand theBand;
    // the first mod's two rows, then the second's: disjoint, the first mod's the lowest
    const unsigned long theFirstA = theBand.AddRow(22.0f, 4.0f);
    const unsigned long theFirstB = theBand.AddRow(22.0f, 4.0f);
    const unsigned long theSecond = theBand.AddRow(18.0f, 4.0f);
    CHECK(theFirstA == 0 && theFirstB == 1 && theSecond == 2);
    float theTopA, theBottomA, theTopB, theBottomB, theTop2, theBottom2;
    theBand.GetRow(theFirstA, kPanelTop, theTopA, theBottomA);
    theBand.GetRow(theFirstB, kPanelTop, theTopB, theBottomB);
    theBand.GetRow(theSecond, kPanelTop, theTop2, theBottom2);
    CHECK(theBottomB <= theTopA && theBottom2 <= theTopB);
    CHECK(theBand.GetHeight() == 74.0f);
}

int main()
{
    TestEmpty();
    TestStacking();
    TestFlow();
    TestTwoMods();
    printf("panel band: %d checks, %d failed\n", sChecks, sFailures);
    return sFailures > 100 ? 100 : sFailures;
}
