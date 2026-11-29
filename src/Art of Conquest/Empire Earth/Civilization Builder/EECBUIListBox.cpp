// Art of Conquest's functions of Empire Earth/Civilization Builder/EECBUIListBox.cpp (tools/game_switch.py): the
// civilization builder list box's special powers: the bold category, the powers' names without values, and the sort
// that puts them first
#include <windows.h>
#include <mbstring.h>
#include <algorithm>
#include <map>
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
#include "lle/GEText.h"
#include "lle/UISlider.h"
#include "lle/UIScrollBar.h"
#include "lle/UIListBox.h"
#include "lle/UILBString.h"
#include "lle/GEText.h"
#include "lle/UIControlsTable.h"
#include "lle/UResourceFile.h"

#include "ee/EmpireEarth.h"
#include "ee/EECivilizationManager.h"
#include "ee/EECBEditableCivilization.h"

#include "ee/EECBUIListBox.h"
#include "ee/EEStringIDs.h"

static const UWideString kIndent("       ");
static const UWideString kSpacer("  ");
static const GEColor kBlack(0.0f, 0.0f, 0.0f);
static const GEColor kDarkBlue(0.0f, 0.0f, 0.39f);

// the line order of SortLines: lines that start with the "unassigned" string (resource 0x8052) first, then the
// rest case-insensitively (provisional name)
class EECBLineSorter {
public:
    // emitted with the sort instantiation (0x67e9ac)
    bool operator()(const UWideString& inLeft, const UWideString& inRight) const
    {
        UWideString theUnassigned;
        UWideString theLeft(inLeft);
        UWideString theRight(inRight);
        bool theResult;
        gResource->GetString(IDS_SPECIAL_POWERS, theUnassigned);
        theUnassigned.ToLower();
        theLeft.ToLower();
        theRight.ToLower();
        if (theLeft.GetIndexedSubstring(0, theUnassigned.GetLength() - 1) == theUnassigned
            && theRight.GetIndexedSubstring(0, theUnassigned.GetLength() - 1) != theUnassigned)
            theResult = true;
        else if (theLeft.GetIndexedSubstring(0, theUnassigned.GetLength() - 1) != theUnassigned
                 && theRight.GetIndexedSubstring(0, theUnassigned.GetLength() - 1) == theUnassigned)
            theResult = false;
        else
            theResult = PlatMbsICmp(reinterpret_cast<const unsigned char*>((const char*)inLeft),
                                 reinterpret_cast<const unsigned char*>((const char*)inRight)) < 0;
        return theResult;
    }
};

// FUNCTION: EXE 0x67d761
// Draws a category header line (the special powers category in bold)
long EECBUIListBox::DrawCategoryLine(const GERectangle& inRectangle, GEText* inText, const UWideString& inLine)
{
    UWideString theCategory;
    UWideString theCost;
    UWideString theUnassigned;
    bool theBold = false;
    long theResult = 3;
    if (EECBUIListBox::GetToken(inLine, kCivTokenCategory, theCategory)
        && EECBUIListBox::GetToken(inLine, kCivTokenUpgradeName, theCost)) {
        gResource->GetString(IDS_SPECIAL_POWERS, theUnassigned);
        if (theCategory == theUnassigned) {
            inText->SetFont(UIFontTable::FindOrCreateFont(inText->GetFont()->GetFontName(),
                                                          inText->GetFont()->GetFontStyle() | kFontStyleBold,
                                                          inText->GetFont()->GetFontQuality(),
                                                          inText->GetFont()->GetFontSize()));
            theBold = true;
        }
        inText->SetAlignment(kTextAlignLeft);
        inText->SetText(theCategory);
        inText->SetFgColor(this->mC148);
        inText->SetLocation(inRectangle.GetTopLeft());
        theResult = this->GetForm()->DrawClippedText(inRectangle, inText, this);
        if (theBold)
            inText->SetFont(UIFontTable::FindOrCreateFont(inText->GetFont()->GetFontName(),
                                                          inText->GetFont()->GetFontStyle() & ~kFontStyleBold,
                                                          inText->GetFont()->GetFontQuality(),
                                                          inText->GetFont()->GetFontSize()));
    }
    return theResult;
}

// FUNCTION: EXE 0x67d8c7
// Draws an upgrade line: value and name on the left (no value for civ powers), its points on the right
long EECBUIListBox::DrawUpgradeLine(const GERectangle& inRectangle, GEText* inText, const UWideString& inLine)
{
    UWideString theValue;
    UWideString theName;
    UWideString thePoints;
    long theResult = 3;
    unsigned long theUpgrade;
    unsigned long theCategory;
    unsigned long theIndex;
    if (EECBUIListBox::GetToken(inLine, kCivTokenUpgradeName, theName)
        && EECBUIListBox::GetToken(inLine, kCivTokenValue, theValue)
        && EECBUIListBox::GetToken(inLine, kCivTokenPoints, thePoints)) {
        theValue += " ";
        inText->SetAlignment(kTextAlignLeft);
        if (EECBUIListBox::GetNumber(inLine, kCivTokenUpgrade, &theUpgrade)) {
            gCivilizationManager.SplitAttribute((unsigned short)theUpgrade, &theCategory, &theIndex);
            if (theIndex >= 0x26)
                theValue.Clear();
        }
        inText->SetText(kIndent + theValue + theName);
        inText->SetLocation(inRectangle.GetTopLeft());
        inText->SetFgColor(kBlack);
        theResult = this->GetForm()->DrawClippedText(inRectangle, inText, this);
        if (theResult == kErrorOK && this->mCopiedShowPoints) {
            inText->SetAlignment(kTextAlignRight);
            inText->SetLocation(inRectangle.GetTopRight());
            inText->SetText(thePoints + kSpacer);
            inText->SetFgColor(kDarkBlue);
            theResult = this->GetForm()->DrawClippedText(inRectangle, inText, this);
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x67e50f
// Sorts the lines (special powers first, then case-insensitively) when sorting is on
void EECBUIListBox::SortLines()
{
    if (this->mSortLines)
        USort(this->mData.begin(), this->mData.end(), EECBLineSorter());
}

// FUNCTION: EXE 0x67e65f
// Sorts the list lines with the line sorter (std::sort, template COMDAT)

// FUNCTION: EXE 0x67e77e
// Insertion-sorts the list lines (std::_Insertion_sort, template COMDAT of sort)

// FUNCTION: EXE 0x67e7a7
// Introsorts the list lines (std::_Sort, template COMDAT of sort)

// FUNCTION: EXE 0x67e880
// Insertion-sorts a sorted-prefix range of lines (std::_Unguarded_insertion_sort, template COMDAT of sort)

// FUNCTION: EXE 0x67e8e3
// Insertion-sorts a range of lines (std::_Insertion_sort_1, template COMDAT of sort)

// FUNCTION: EXE 0x67e9ac
// Orders two list lines: special powers lines first, then case-insensitively (the sort predicate)

// FUNCTION: EXE 0x67eaff
// Builds a heap of list lines (std::make_heap, template COMDAT of sort)

// FUNCTION: EXE 0x67eb3c
// Sorts a heap of list lines (std::sort_heap, template COMDAT of sort)

// FUNCTION: EXE 0x67eb7b
// Partitions list lines around a pivot (std::_Unguarded_partition, template COMDAT of sort)

// FUNCTION: EXE 0x67eca5
// Inserts a line into its sorted place (std::_Unguarded_insert, template COMDAT of sort)

// FUNCTION: EXE 0x67ecf9
// Builds a heap of list lines (std::_Make_heap, template COMDAT of sort)

// FUNCTION: EXE 0x67ed57
// Pops the top of a heap of list lines (std::pop_heap, template COMDAT of sort)

// FUNCTION: EXE 0x67ed80
// Sifts a line down a heap (std::_Adjust_heap, template COMDAT of sort)

// FUNCTION: EXE 0x67ee26
// Pops the top of a heap of list lines (std::_Pop_heap_0, template COMDAT of sort)

// FUNCTION: EXE 0x67ee95
// Sifts a line up a heap (std::_Push_heap, template COMDAT of sort)

// FUNCTION: EXE 0x67ef08
// Pops the top of a heap of list lines into a slot (std::_Pop_heap, template COMDAT of sort)
