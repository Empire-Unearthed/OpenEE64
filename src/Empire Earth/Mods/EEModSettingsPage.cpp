// EEModSettingsPage: the Mods page of the Game Settings screen (new unit, not in the original game;
// EEModSettingsPage.h).
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "platform/PlatPath.h"
#include "platform/PlatMessage.h"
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
#include "lle/UICheckBox.h"
#include "lle/UIRadioButton.h"
#include "lle/UISlider.h"
#include "lle/UIScrollButton.h"
#include "lle/UIScrollBar.h"
#include "lle/UIControlsTable.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UITextLabel.h"
#include "lle/UIListBox.h"
#include "lle/UILBString.h"
#include "lle/UIEditBox.h"
#include "lle/UIComboBox.h"
#include "lle/UResourceFile.h"

#include "ee/EmpireEarth.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIManager.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModManager.h"
#include "ee/EEModUI.h"

#include "EEModDatabase.h"
#include "EEModSettingsPage.h"
#include "EEModTable.h"

// ---- the table's side: the page's controls as rows of dbuicontrols

static const char* const kSettingsForm = "Game Settings Screen";
// the screen's own controls the page's are copies of
static const char* const kTabRows[3] = {"GS Video Tab", "GS Audio Tab", "GS Interface Tab"};
static const char* const kTitleModel = "GS Video Settings Title";
static const char* const kHeadingModel = "GS Music Volume Label";              // bold, centred
static const char* const kTextModel = "GS Autosave Freq. Number Label";        // plain, centred
static const char* const kLabelModel = "GS Best Performance Label1";           // plain, from the left
static const char* const kHelpModel = "GS Can't Change Res in Game Warning";   // several lines
static const char* const kCheckModel = "GS Ambient Sounds Check Box";
static const char* const kButtonModel = "GS Sound Volume Test Button";
static const char* const kSliderModel = "GS Music Volume Slider";
static const char* const kComboModel = "GS Adaptor Seletion Combo Box";
static const char* const kListModel = "GS Screen Res List Box";
static const long kFirstControlID = kModUIModsPageControlIDs;   // (the table's own ids end far below)

// The page in the form's 0..1 design. A control's text is sized from its height, so a copy keeps its model's height.
static const float kTabsLeft = 0.224f;        // the four tabs share the width the three had
static const float kTabsRight = 0.776f;
static const float kTextHeight = 0.025f;
static const float kComboHeight = 0.129f;     // (the closed box and the room its list opens into)
static const float kListLeft = 0.160f;        // the mods' list, in its frame
static const float kListRight = 0.370f;
static const float kListTop = 0.155f;
static const float kListBottom = 0.915f;     // (the frame's foot)
static const float kArrowLeft = 0.375f;       // beside it: arrow up, arrow down, the check box
static const float kArrowWidth = 20.0f / 1024.0f;   // (the scroll bars' arrows: 20 pixels of the design)
static const float kArrowHeight = 20.0f / 768.0f;
static const float kPaneLeft = 0.420f;        // the chosen mod
static const float kPaneRight = 0.840f;
static const float kOptionRight = 0.812f;     // its settings end, their scroll bar begins
static const float kScrollLeft = 0.820f;
static const float kPaneMiddle = 0.620f;      // a setting's name ends, its control begins
static const float kOptionTop = 0.270f;
static const float kOptionStep = 0.050f;

// The scroll bars' arrows in the controls' texture (UIManager's constructor)
static const char* const kArrowTexture = "textures\\UIControls";
static const long kArrowUpNormal[4] = {40, 20, 60, 40};      // left, top, right, bottom
static const long kArrowUpPressed[4] = {60, 20, 80, 40};
static const long kArrowDownNormal[4] = {100, 20, 120, 40};
static const long kArrowDownPressed[4] = {80, 20, 100, 40};

// The field read or set -> false with outError, which names the table and the row (the table's own message names the
// field)
static bool EEModGetField(EEModTable* inTable, long inRow, const char* inField, EEModValue& outValue,
                          std::string& outError)
{
    if (inTable->Get(inRow, inField, 0, outValue, outError))
        return true;
    outError = inTable->GetName() + " " + inTable->GetRowName(inRow) + ": " + outError;
    return false;
}

static bool EEModSetField(EEModTable* inTable, long inRow, const char* inField, const EEModValue& inValue,
                          std::string& outError)
{
    if (inTable->Set(inRow, inField, 0, inValue, outError))
        return true;
    outError = inTable->GetName() + " " + inTable->GetRowName(inRow) + ": " + outError;
    return false;
}

static bool EEModSetNumber(EEModTable* inTable, long inRow, const char* inField, double inValue, std::string& outError)
{
    return EEModSetField(inTable, inRow, inField, EEModValue(inValue), outError);
}

// The page's places as the form has them, set when the page is added to the tables (EEModSettingsPage.h): its tab
// beside the screen's three tabs, its other controls at their places of the layout moved by sPlaceOffset, and its
// entity group. sTabPlace is -1 while the tables have no page.
static long sTabPlace = -1;
static long sPlaceOffset = 0;
static long sPageGroup = kModPageGroup;

// A place of the page's layout -> its place among the form's controls
static long EEModPagePlace(long inPlace)
{
    return inPlace == kModPageTab ? sTabPlace : inPlace + sPlaceOffset;
}

// The places of the page's layout but its tab's
static void EEModPageLayout(std::vector<long>& outPlaces)
{
    static const long kSingle[] = {kModPageTitle, kModPageModName, kModPageModInfo, kModPageHelp,
                                   kModPageList, kModPageUp, kModPageDown, kModPageEnabled, kModPageScroll};
    outPlaces.assign(kSingle, kSingle + sizeof(kSingle) / sizeof(kSingle[0]));
    for (long i = kModPageFirstOption; i < kModPageControlCount; i++)
        outPlaces.push_back(i);
}

// A copy of the row inModel as a control of the page at the layout's place inIndex, in the page's group (its serial
// in ioAdded) -> false with outError. The copy keeps the model's text: the game's own code makes a check box or a
// radio button without a text label when its record names no string, and the page writes every text when the screen
// opens anyway. It does not keep the model's tool tip: a control of the page has none but a setting's own Help.
static bool EEModAddPageControl(EEModTable* inTable, const char* inModel, const char* inLabel, long inIndex, float inLeft,
                                float inRight, float inTop, float inHeight, std::vector<unsigned long>& ioAdded,
                                std::string& outError)
{
    long theModel = inTable->FindRow(inModel);
    if (theModel < 0) {
        outError = std::string("the screen has no control \"") + inModel + "\"";
        return false;
    }
    long theRow = inTable->AddRow(theModel, -1);
    ioAdded.push_back(inTable->GetRowSerial(theRow));
    return EEModSetField(inTable, theRow, "label", EEModValue(std::string(inLabel)), outError) &&
           EEModSetNumber(inTable, theRow, "mID", kFirstControlID + inIndex, outError) &&
           EEModSetNumber(inTable, theRow, "mFormIndex", EEModPagePlace(inIndex), outError) &&
           EEModSetNumber(inTable, theRow, "mGroup", inIndex == kModPageTab ? 0 : sPageGroup, outError) &&
           EEModSetNumber(inTable, theRow, "mStartChecked", 0, outError) &&
           EEModSetNumber(inTable, theRow, "mIsVisible", 1, outError) &&
           EEModSetNumber(inTable, theRow, "mStringTableID", 0, outError) &&
           EEModSetNumber(inTable, theRow, "mLeftOffset", inLeft, outError) &&
           EEModSetNumber(inTable, theRow, "mRightOffset", inRight, outError) &&
           EEModSetNumber(inTable, theRow, "mTopOffset", inTop, outError) &&
           EEModSetNumber(inTable, theRow, "mBottomOffset", inTop + inHeight, outError);
}

// The page's control inLabel is a button without text that shows the texture's parts inNormal and inPressed (left,
// top, right, bottom) -> false with outError
static bool EEModSetArrowArt(EEModTable* inTable, const char* inLabel, const long* inNormal, const long* inPressed,
                             std::string& outError)
{
    static const char* const kStates[3] = {"Normal", "Pressed", "Focused"};
    static const char* const kSides[4] = {"Left", "Top", "Right", "Bottom"};
    long theRow = inTable->FindRow(inLabel);
    bool theOK = theRow >= 0 && EEModSetNumber(inTable, theRow, "mStringTableBegin", 0, outError) &&
                 EEModSetNumber(inTable, theRow, "mBorderThickness", 0, outError);
    for (int i = 0; i < 3 && theOK; i++) {
        const long* theRect = i == 1 ? inPressed : inNormal;
        std::string theField = std::string("m") + kStates[i];
        theOK = EEModSetField(inTable, theRow, (theField + "FileName").c_str(), EEModValue(std::string(kArrowTexture)),
                              outError) &&
                EEModSetNumber(inTable, theRow, (theField + "HasAlpha").c_str(), 0, outError);
        for (int k = 0; k < 4 && theOK; k++)
            theOK = EEModSetNumber(inTable, theRow, (theField + kSides[k]).c_str(), theRect[k], outError);
    }
    return theOK;
}

// The places the form's controls take, as the tables stand (the mods' scripts have run), and the highest -> false with
// outError
static bool EEModFormPlaces(EEModTable* inControls, std::set<long>& outTaken, long& outHighest, std::string& outError)
{
    EEModValue theForm, theOther;
    std::string theUnused;
    long theModel = inControls->FindRow(kTitleModel);
    if (theModel < 0) {
        outError = std::string("the screen has no control \"") + kTitleModel + "\"";
        return false;
    }
    if (!EEModGetField(inControls, theModel, "mFormID", theForm, outError))
        return false;
    outHighest = -1;
    for (long i = 0; i < inControls->GetRowCount(); i++) {
        if (inControls->Get(i, "mFormID", 0, theOther, theUnused) && theOther.mNumber == theForm.mNumber &&
            inControls->Get(i, "mFormIndex", 0, theOther, theUnused)) {
            outTaken.insert((long)theOther.mNumber);
            outHighest = (std::max)(outHighest, (long)theOther.mNumber);
        }
    }
    return true;
}

bool EEModSettingsAddControls(EEModDatabase& inDatabase)
{
    std::string theError;
    char theLabel[64];
    sTabPlace = -1;
    EEModTable* theControls = inDatabase.GetTable("dbuicontrols", theError);
    EEModTable* theForms = theControls != NULL ? inDatabase.GetTable("dbuiforms", theError) : NULL;
    bool theOK = theForms != NULL;
    long theForm = -1;
    EEModValue theCount, theGroups;
    if (theOK) {
        theForm = theForms->FindRow(kSettingsForm);
        theOK = theForm >= 0;
        if (!theOK)
            theError = std::string("there is no form \"") + kSettingsForm + "\"";
        theOK = theOK && EEModGetField(theForms, theForm, "mControlCount", theCount, theError) &&
                EEModGetField(theForms, theForm, "mControlGroupCount", theGroups, theError);
    }
    // the screen's three tabs, and the controls the page's are copies of
    long theTabs[3] = {-1, -1, -1};
    EEModValue theTabLeft[3], theTabRight[3];
    for (int i = 0; i < 3 && theOK; i++) {
        theTabs[i] = theControls->FindRow(kTabRows[i]);
        theOK = theTabs[i] >= 0;
        if (!theOK)
            theError = std::string("the screen has no control \"") + kTabRows[i] + "\"";
        theOK = theOK && EEModGetField(theControls, theTabs[i], "mLeftOffset", theTabLeft[i], theError) &&
                EEModGetField(theControls, theTabs[i], "mRightOffset", theTabRight[i], theError);
    }
    static const char* const kModels[] = {kTitleModel, kHeadingModel, kTextModel, kLabelModel, kHelpModel,
                                          kCheckModel, kButtonModel, kSliderModel, kComboModel, kListModel};
    for (size_t i = 0; i < sizeof(kModels) / sizeof(kModels[0]) && theOK; i++) {
        theOK = theControls->FindRow(kModels[i]) >= 0;
        if (!theOK)
            theError = std::string("the screen has no control \"") + kModels[i] + "\"";
    }
    // the page's places, among the form's controls as the mods' scripts left them: its tab the place after the
    // screen's three, a tab unchecking its neighbours; the rest at the layout's places where they are all free (the
    // page among Empire Earth's own controls, as it was made), else above every control the form has, so that a mod's
    // controls and the page's never share a place
    std::set<long> theTaken;
    long theHighest = -1;
    theOK = theOK && EEModFormPlaces(theControls, theTaken, theHighest, theError);
    EEModValue theTabPlace;
    theOK = theOK && EEModGetField(theControls, theTabs[2], "mFormIndex", theTabPlace, theError);
    std::vector<long> theLayout;
    EEModPageLayout(theLayout);
    long thePageEnd = 0;
    if (theOK) {
        const long theTab = (long)theTabPlace.mNumber + 1;
        theOK = theTaken.count(theTab) == 0;
        if (!theOK) {
            char theText[96];
            sprintf(theText, "the screen's control place %ld, beside its tabs, is taken", theTab);
            theError = theText;
        }
        bool theFree = true;
        for (size_t i = 0; i < theLayout.size() && theFree; i++)
            theFree = theLayout[i] != theTab && theTaken.count(theLayout[i]) == 0;
        sTabPlace = theTab;
        sPlaceOffset = theFree ? 0 : (std::max)(theHighest, theTab) + 1 - *std::min_element(theLayout.begin(), theLayout.end());
        sPageGroup = (std::max)((long)kModPageGroup, (long)theGroups.mNumber);
        thePageEnd = (std::max)(theTab, EEModPagePlace(*std::max_element(theLayout.begin(), theLayout.end()))) + 1;
        if (!theOK)
            sTabPlace = -1;
    }
    if (!theOK) {
        gModManager.Log("the Mods page is not shown: %s", theError.c_str());
        return false;
    }
    if (sPlaceOffset != 0)
        gModManager.Log("the Mods page: the Game Settings screen's controls take its places, so its controls are at the "
                        "places %ld and up", EEModPagePlace(kModPageTitle));
    // the form holds the page's places and its group (what a mod's script gave it stays when it is more)
    std::vector<unsigned long> theAdded;
    if (theCount.mNumber < thePageEnd)
        theOK = EEModSetNumber(theForms, theForm, "mControlCount", thePageEnd, theError);
    if (theOK && theGroups.mNumber < sPageGroup + 1)
        theOK = EEModSetNumber(theForms, theForm, "mControlGroupCount", sPageGroup + 1, theError);
    // the three tabs make room for a fourth
    const float theTabWidth = (kTabsRight - kTabsLeft) / 4.0f;
    for (int i = 0; i < 3 && theOK; i++) {
        theOK = EEModSetNumber(theControls, theTabs[i], "mLeftOffset", kTabsLeft + theTabWidth * i, theError) &&
                EEModSetNumber(theControls, theTabs[i], "mRightOffset", kTabsLeft + theTabWidth * (i + 1) - 0.001f, theError);
    }
    EEModValue theTop, theBottom;
    theOK = theOK && EEModGetField(theControls, theTabs[2], "mTopOffset", theTop, theError) &&
            EEModGetField(theControls, theTabs[2], "mBottomOffset", theBottom, theError);
    theOK = theOK && EEModAddPageControl(theControls, kTabRows[2], "GS Mods Tab", kModPageTab, kTabsLeft + theTabWidth * 3,
                                         kTabsRight, (float)theTop.mNumber, (float)(theBottom.mNumber - theTop.mNumber),
                                         theAdded, theError);
    theOK = theOK && EEModAddPageControl(theControls, kTitleModel, "GS Mods Title", kModPageTitle, 0.020f, 0.980f, 0.091f,
                                         0.045f, theAdded, theError);
    // the list, and beside it the chosen mod's arrows and check box
    theOK = theOK && EEModAddPageControl(theControls, kListModel, "GS Mods List Box", kModPageList, kListLeft, kListRight,
                                         kListTop, kListBottom - kListTop, theAdded, theError);
    theOK = theOK && EEModAddPageControl(theControls, kButtonModel, "GS Mod Up Button", kModPageUp, kArrowLeft,
                                         kArrowLeft + kArrowWidth, kListTop, kArrowHeight, theAdded, theError) &&
            EEModSetArrowArt(theControls, "GS Mod Up Button", kArrowUpNormal, kArrowUpPressed, theError);
    theOK = theOK && EEModAddPageControl(theControls, kButtonModel, "GS Mod Down Button", kModPageDown, kArrowLeft,
                                         kArrowLeft + kArrowWidth, kListTop + kArrowHeight + 0.004f, kArrowHeight,
                                         theAdded, theError) &&
            EEModSetArrowArt(theControls, "GS Mod Down Button", kArrowDownNormal, kArrowDownPressed, theError);
    theOK = theOK && EEModAddPageControl(theControls, kCheckModel, "GS Mod Enabled Check Box", kModPageEnabled, kArrowLeft,
                                         kArrowLeft + 0.028f, kListTop + (kArrowHeight + 0.004f) * 2.0f, kTextHeight,
                                         theAdded, theError);
    // the chosen mod
    theOK = theOK && EEModAddPageControl(theControls, kHeadingModel, "GS Mod Name", kModPageModName, kPaneLeft, kPaneRight,
                                         kListTop, kTextHeight, theAdded, theError);
    theOK = theOK && EEModAddPageControl(theControls, kHelpModel, "GS Mod Info", kModPageModInfo, kPaneLeft, kPaneRight,
                                         kListTop + 0.030f, 0.065f, theAdded, theError);
    for (long i = 0; i < kModPageOptions && theOK; i++) {
        float theRowTop = kOptionTop + kOptionStep * i;
        long theFirst = kModPageFirstOption + kModPageParts * i;
        sprintf(theLabel, "GS Mod Setting %ld Label", i + 1);
        theOK = EEModAddPageControl(theControls, kLabelModel, theLabel, theFirst + kModPagePartLabel, kPaneLeft,
                                    kPaneMiddle - 0.005f, theRowTop + 0.003f, kTextHeight, theAdded, theError);
        sprintf(theLabel, "GS Mod Setting %ld Slider", i + 1);
        theOK = theOK && EEModAddPageControl(theControls, kSliderModel, theLabel, theFirst + kModPagePartSlider, kPaneMiddle,
                                             kOptionRight - 0.060f, theRowTop + 0.003f, kTextHeight - 0.001f, theAdded,
                                             theError);
        sprintf(theLabel, "GS Mod Setting %ld Number", i + 1);
        theOK = theOK && EEModAddPageControl(theControls, kTextModel, theLabel, theFirst + kModPagePartNumber,
                                             kOptionRight - 0.055f, kOptionRight, theRowTop + 0.003f, kTextHeight, theAdded,
                                             theError);
        sprintf(theLabel, "GS Mod Setting %ld Check Box", i + 1);
        theOK = theOK && EEModAddPageControl(theControls, kCheckModel, theLabel, theFirst + kModPagePartCheck, kPaneLeft,
                                             kOptionRight, theRowTop + 0.003f, kTextHeight, theAdded, theError);
        sprintf(theLabel, "GS Mod Setting %ld Combo Box", i + 1);
        theOK = theOK && EEModAddPageControl(theControls, kComboModel, theLabel, theFirst + kModPagePartCombo, kPaneMiddle,
                                             kOptionRight, theRowTop + 0.002f, kComboHeight, theAdded, theError);
        sprintf(theLabel, "GS Mod Setting %ld Heading", i + 1);
        theOK = theOK && EEModAddPageControl(theControls, kHeadingModel, theLabel, theFirst + kModPagePartHeading, kPaneLeft,
                                             kOptionRight, theRowTop + 0.003f, kTextHeight, theAdded, theError);
        // a heading's fold arrows, an arrow's width further right a depth: buttons without text, background or art of
        // their own, given the scroll bars' arrows when the screen opens (EEModSetFoldArt), drawn at the row's height
        // as a scroll bar draws them at its width (EEModScaleFoldArt)
        for (long theDepth = 0; theDepth < kModPageDeepest && theOK; theDepth++) {
            sprintf(theLabel, "GS Mod Setting %ld Fold %ld", i + 1, theDepth + 1);
            float theLeft = kPaneLeft + kArrowWidth * theDepth;
            long theRow = -1;
            theOK = EEModAddPageControl(theControls, kButtonModel, theLabel, theFirst + kModPagePartFold + theDepth,
                                        theLeft, theLeft + kArrowWidth, theRowTop, kArrowHeight, theAdded, theError) &&
                    (theRow = theControls->FindRow(theLabel)) >= 0 &&
                    EEModSetNumber(theControls, theRow, "mStringTableBegin", 0, theError) &&
                    EEModSetNumber(theControls, theRow, "mBorderThickness", 0, theError) &&
                    EEModSetNumber(theControls, theRow, "mBackgroundOpacity", 0, theError);
        }
    }
    float theBelow = kOptionTop + kOptionStep * kModPageOptions;
    // the settings' scroll bar: a row of the slider's made a vertical scroll bar, as long as the rows are high
    theOK = theOK && EEModAddPageControl(theControls, kSliderModel, "GS Mod Settings Scroll Bar", kModPageScroll, kScrollLeft,
                                         kPaneRight, kOptionTop, kOptionStep * kModPageOptions - 0.010f, theAdded, theError);
    if (theOK) {
        long theScroll = theControls->FindRow("GS Mod Settings Scroll Bar");
        theOK = EEModSetNumber(theControls, theScroll, "mControlType", kDbControlVerticalScrollBar, theError) &&
                EEModSetNumber(theControls, theScroll, "mStartRange", 0, theError) &&
                EEModSetNumber(theControls, theScroll, "mEndRange", 1, theError) &&
                EEModSetNumber(theControls, theScroll, "mCurrentRange", 0, theError);
    }
    theOK = theOK && EEModAddPageControl(theControls, kHelpModel, "GS Mod Help", kModPageHelp, kPaneLeft, kPaneRight,
                                         theBelow + 0.002f, 0.043f, theAdded, theError);
    if (!theOK) {
        // nothing of a page that could not be made whole stays in the tables, and what the mods' scripts made there
        // does (the tables are not read again)
        std::string theUnused;
        for (size_t i = theAdded.size(); i > 0; i--) {
            long theRow = theControls->FindRowBySerial(theAdded[i - 1]);
            if (theRow >= 0)
                theControls->TakeBackRow(theRow);
        }
        for (int i = 0; i < 3; i++) {
            theControls->Set(theTabs[i], "mLeftOffset", 0, theTabLeft[i], theUnused);
            theControls->Set(theTabs[i], "mRightOffset", 0, theTabRight[i], theUnused);
        }
        theForms->Set(theForm, "mControlCount", 0, theCount, theUnused);
        theForms->Set(theForm, "mControlGroupCount", 0, theGroups, theUnused);
        sTabPlace = -1;
        gModManager.Log("the Mods page is not shown: %s", theError.c_str());
    }
    return theOK;
}

// ---- the screen's side

static UIForm* sForm;           // the Game Settings form while its Mods page is filled
static bool sIsFilling;         // the page is setting its controls: their events are not the player's
static bool sIsInGame;          // the screen was opened from a game in play
static bool sOtherRestart;      // another page's choice takes a new start (EEModSettingsSetOtherRestart)
static bool sIsShown;           // the Mods tab is the one shown
static unsigned long sMod;      // the chosen mod (its place in the list)
static unsigned long sFirst;    // the first of its settings shown
static std::string sHelp;       // the note under the settings
// The chosen mod's settings the rows show, in order: every one no shut heading holds (EEModFindShown). A row's
// setting is sShown[sFirst + the row]
static std::vector<unsigned long> sShown;
// The player's folds: for each mod (its folder), the keys of the headings he folded the other way than their
// config.ini starts them (Open). Kept while the game runs: across mods chosen and the screen opened again
static std::map<std::string, std::set<std::string> > sFolded;
// The fold arrows' art: the scroll bars' arrows (right shut, down open; normal, pressed) as pictures of the page's own,
// drawn at a row's height, evenly, as a scroll bar draws its arrows at its width (EEModScaleFoldArt)
enum { kFoldRightNormal, kFoldRightPressed, kFoldDownNormal, kFoldDownPressed, kFoldArts };
static GEBitmap* sFoldArt[kFoldArts];
// (The tool tips of the settings shown are strings of the page's own, one for each row, given the Help of the setting
// the row shows: a control's tool tip is a string's id, UIControl::GetHelpString; EEModSetInterfaceText)

// The page's control at the layout's place inIndex (EEModPagePlace)
static UIControl* EEModPageControl(long inIndex)
{
    const long thePlace = EEModPagePlace(inIndex);
    return (sForm != NULL && thePlace >= 0 && (unsigned long)thePlace < sForm->GetControlCount()) ? sForm->GetControl(thePlace)
                                                                                                   : NULL;
}

static void EEModShow(long inIndex, bool inShown)
{
    UIControl* theControl = EEModPageControl(inIndex);
    if (theControl != NULL)
        theControl->SetDisplayMode(inShown ? kDisplayModeShown : kDisplayModeHidden);
}

static void EEModSetLabel(long inIndex, const std::string& inText)
{
    UITextLabel* theLabel = static_cast<UITextLabel*>(EEModPageControl(inIndex));
    if (theLabel != NULL)
        theLabel->SetText(UWideString(inText.empty() ? " " : inText.c_str()));
}

// The font the page's small texts are written in
static GEFont* EEModPageFont()
{
    return static_cast<UICheckBox*>(EEModPageControl(kModPageEnabled))->GetTextLabel()->GetGEText()->GetFont();
}

// The settings' scroll bar's own slider, which holds its place and announces its changes
static UISlider* EEModScrollSlider()
{
    UIScrollBar* theBar = static_cast<UIScrollBar*>(EEModPageControl(kModPageScroll));
    return theBar != NULL ? const_cast<UISlider*>(theBar->GetSlider()) : NULL;
}

// A row's tool tip: the setting's Help, and that it waits for the game to start again; none for a setting that says
// neither
static void EEModSetRowTip(long inRow, const EEModOption* inOption)
{
    std::string theText;
    if (inOption != NULL && inOption->mType != EEModOption::kHeader) {
        theText = inOption->mHelp;
        if (inOption->mIsStartup)
            theText += (theText.empty() ? "" : " ") + std::string("(Takes effect when the game starts again.)");
    }
    long theID = 0;
    if (!theText.empty()) {
        char theKey[48];
        sprintf(theKey, "mods_page_setting_tip_%ld", inRow + 1);
        theID = EEModSetInterfaceText(theKey, theText);
        if (theID < 0)
            theID = 0;   // (no id left: no tool tip)
    }
    long theFirst = kModPageFirstOption + kModPageParts * inRow;
    for (long thePart = 0; thePart < kModPageParts; thePart++) {
        UIControl* theControl = EEModPageControl(theFirst + thePart);
        if (theControl != NULL)
            theControl->SetStringTableID((unsigned long)theID);
    }
}

// Whether a heading of the chosen mod is open: as its config.ini starts it, unless the player folded it the other way
static bool EEModHeadingIsOpen(const EEMod& inMod, const EEModOption& inHeading)
{
    std::map<std::string, std::set<std::string> >::const_iterator theFolded = sFolded.find(inMod.mFolder);
    bool theTurned = theFolded != sFolded.end() && theFolded->second.count(inHeading.mKey) != 0;
    return inHeading.mIsOpen != theTurned;
}

// Finds the chosen mod's settings the rows show (sShown): a shut heading's rows are left out, up to the next heading
// of its depth or less
static void EEModFindShown()
{
    sShown.clear();
    if (sMod >= gModManager.GetModCount())
        return;
    const EEMod& theMod = gModManager.GetMod(sMod);
    long theShut = 0;   // the depth of the shut heading the settings are in (0: none)
    for (size_t i = 0; i < theMod.mOptions.size(); i++) {
        const EEModOption& theOption = theMod.mOptions[i];
        const bool theIsHeading = theOption.mType == EEModOption::kHeader;
        if (theIsHeading && theShut > 0 && theOption.mLevel <= theShut)
            theShut = 0;
        if (theShut > 0)
            continue;
        sShown.push_back((unsigned long)i);
        if (theIsHeading && !EEModHeadingIsOpen(theMod, theOption))
            theShut = theOption.mLevel;
    }
}

// The furthest the rows scroll: the last row shows the last setting shown
static unsigned long EEModLastFirst()
{
    return sShown.size() > kModPageOptions ? (unsigned long)sShown.size() - kModPageOptions : 0;
}

// The chosen mod's setting a row shows (its place among the mod's settings) -> -1 for an empty row
static long EEModRowIndex(long inRow)
{
    unsigned long theShown = sFirst + inRow;
    return sMod < gModManager.GetModCount() && theShown < sShown.size() &&
                   sShown[theShown] < gModManager.GetMod(sMod).mOptions.size()
               ? (long)sShown[theShown]
               : -1;
}

// The chosen mod's setting a row shows -> NULL for an empty row
static const EEModOption* EEModRowOption(long inRow)
{
    long theIndex = EEModRowIndex(inRow);
    return theIndex >= 0 ? &gModManager.GetMod(sMod).mOptions[theIndex] : NULL;
}

// A heading's fold arrow: the scroll bars' arrow to the right when its rows are shut, down when they are open. The
// game's own bitmaps, drawn at their own size where the button's corner is (UIButton::DrawPolygons)
// The fold arrows' art at the fold buttons' height, the same scale across and down (the scroll bars' arrows are 20
// pixels square: UIScrollButton::DrawPolygons scales them so to its button). Again as the window changes size
static void EEModScaleFoldArt()
{
    UIControl* theFold = EEModPageControl(kModPageFirstOption + kModPagePartFold);
    UIManager* theManager = sForm != NULL ? sForm->GetManager() : NULL;
    if (theFold == NULL || theManager == NULL)
        return;
    const float theScale = (theFold->GetRectangle().GetHeight() + 1.0f) * 0.05f;
    GEBitmap* const theSources[kFoldArts] = {theManager->GetSBBitmapRightNormal(), theManager->GetSBBitmapRightPressed(),
                                             theManager->GetSBBitmapDownNormal(), theManager->GetSBBitmapDownPressed()};
    for (int i = 0; i < kFoldArts; i++)
        if (sFoldArt[i] != NULL && theSources[i] != NULL)
            sFoldArt[i]->SetXYScale(theSources[i]->GetXScale() * theScale, theSources[i]->GetYScale() * theScale);
}

// The fold arrows' art made again for the screen's opening: copies of the scroll bars' arrows (the game's own, which
// its scroll bars scale as they draw them), the old ones let go (the buttons that showed them are the screen's last)
static void EEModMakeFoldArt()
{
    UIManager* theManager = sForm->GetManager();
    GEBitmap* const theSources[kFoldArts] = {theManager->GetSBBitmapRightNormal(), theManager->GetSBBitmapRightPressed(),
                                             theManager->GetSBBitmapDownNormal(), theManager->GetSBBitmapDownPressed()};
    for (int i = 0; i < kFoldArts; i++) {
        if (sFoldArt[i] != NULL)
            sFoldArt[i]->Dereference();
        // (a 20 by 20 rectangle: the copy at the source's own scale, scaled by EEModScaleFoldArt)
        sFoldArt[i] = theSources[i] != NULL
                          ? theManager->CreateBitmapForScaledControl(theSources[i], GERectangle(0.0f, 0.0f, 20.0f, 20.0f))
                          : NULL;
    }
    EEModScaleFoldArt();
}

static void EEModSetFoldArt(UIButton* inFold, bool inIsOpen)
{
    if (inFold == NULL)
        return;
    GEBitmap* theNormal = sFoldArt[inIsOpen ? kFoldDownNormal : kFoldRightNormal];
    inFold->SetNormalBitmap(theNormal);
    inFold->SetFocusedBitmap(theNormal);
    inFold->SetPressedBitmap(sFoldArt[inIsOpen ? kFoldDownPressed : kFoldRightPressed]);
}

// A slider's positions: the setting's steps (at most 1000)
static long EEModSliderSteps(const EEModOption& inOption)
{
    double theSteps = inOption.mStep > 0.0 ? floor((inOption.mMax - inOption.mMin) / inOption.mStep + 0.5) : 100.0;
    return (long)(theSteps < 1.0 ? 1.0 : theSteps > 1000.0 ? 1000.0 : theSteps);
}

// The OK button reads Restart while the page would run other mods, or other settings, than this start runs
static void EEModShowOKText()
{
    UIButton* theOK = sForm != NULL ? static_cast<UIButton*>(sForm->GetControl(kGameSettingsOKButton)) : NULL;
    if (theOK == NULL || EEModPageControl(kModPageEnabled) == NULL)
        return;
    UWideString theText;
    if ((gModManager.NeedsRestart() || sOtherRestart) && !sIsInGame)
        theText = "Restart";
    else
        sForm->GetManager()->GetStringTable()->GetString(IDS_MENU_OK, theText);
    theOK->SetText(theText, EEModPageFont());
}

// Whether a setting of the chosen mod can be changed now: not a simulation mod's while a game is in play, where every
// player has to keep the values the game began with; a cosmetic one always can (it is each player's own)
static bool EEModOptionIsLocked(const EEModOption& inOption)
{
    return sIsInGame && sMod < gModManager.GetModCount() && gModManager.GetMod(sMod).mIsSimulation &&
           !inOption.mIsCosmetic && inOption.mType != EEModOption::kHeader;
}

// Whether any setting of the chosen mod is locked now (EEModOptionIsLocked)
static bool EEModAnyOptionLocked()
{
    if (sMod >= gModManager.GetModCount())
        return false;
    const EEMod& theMod = gModManager.GetMod(sMod);
    for (size_t i = 0; i < theMod.mOptions.size(); i++) {
        if (EEModOptionIsLocked(theMod.mOptions[i]))
            return true;
    }
    return false;
}

// Sets one row of the chosen mod's settings
static void EEModFillOption(long inRow)
{
    long theFirst = kModPageFirstOption + kModPageParts * inRow;
    for (long thePart = 0; thePart < kModPageParts; thePart++)
        EEModShow(theFirst + thePart, false);
    const EEModOption* theOption = EEModRowOption(inRow);
    EEModSetRowTip(inRow, theOption);
    if (theOption == NULL)
        return;
    if (EEModOptionIsLocked(*theOption)) {
        // shown, not changeable: its name and its value as text
        EEModSetLabel(theFirst + kModPagePartLabel, theOption->mLabel);
        EEModSetLabel(theFirst + kModPagePartNumber,
                      theOption->mType == EEModOption::kToggle ? (theOption->mValue == "1" ? "On" : "Off") : theOption->mValue);
        EEModShow(theFirst + kModPagePartLabel, true);
        EEModShow(theFirst + kModPagePartNumber, true);
        return;
    }
    switch (theOption->mType) {
    case EEModOption::kHeader: {
        long theFold = theFirst + kModPagePartFold + (theOption->mLevel - 1);
        EEModSetFoldArt(static_cast<UIButton*>(EEModPageControl(theFold)),
                        EEModHeadingIsOpen(gModManager.GetMod(sMod), *theOption));
        EEModSetLabel(theFirst + kModPagePartHeading, theOption->mLabel);
        EEModShow(theFirst + kModPagePartHeading, true);
        EEModShow(theFold, true);
        break;
    }
    case EEModOption::kSlider: {
        UISlider* theSlider = static_cast<UISlider*>(EEModPageControl(theFirst + kModPagePartSlider));
        long theSteps = EEModSliderSteps(*theOption);
        double theRange = theOption->mMax - theOption->mMin;
        double thePlace = theRange > 0.0 ? (atof(theOption->mValue.c_str()) - theOption->mMin) / theRange * theSteps : 0.0;
        theSlider->SetRange(0, theSteps);
        theSlider->SetPageSize(1);
        theSlider->SetCurrentRangeValue((long)floor(thePlace + 0.5));
        EEModSetLabel(theFirst + kModPagePartLabel, theOption->mLabel);
        EEModSetLabel(theFirst + kModPagePartNumber, theOption->mValue);
        EEModShow(theFirst + kModPagePartLabel, true);
        EEModShow(theFirst + kModPagePartSlider, true);
        EEModShow(theFirst + kModPagePartNumber, true);
        break;
    }
    case EEModOption::kToggle: {
        UICheckBox* theCheck = static_cast<UICheckBox*>(EEModPageControl(theFirst + kModPagePartCheck));
        theCheck->SetText(UWideString(theOption->mLabel.c_str()), EEModPageFont());
        theCheck->SetChecked(theOption->mValue == "1");
        EEModShow(theFirst + kModPagePartCheck, true);
        break;
    }
    case EEModOption::kChoice: {
        UIComboBox* theCombo = static_cast<UIComboBox*>(EEModPageControl(theFirst + kModPagePartCombo));
        theCombo->DeleteAllEntries();
        unsigned long theChosen = 0;
        for (size_t i = 0; i < theOption->mChoices.size(); i++) {
            theCombo->AppendLine(UWideString(theOption->mChoices[i].c_str()));
            if (theOption->mChoices[i] == theOption->mValue)
                theChosen = (unsigned long)i;
        }
        if (!theOption->mChoices.empty())
            theCombo->SetCurrentSelection(theChosen);
        EEModSetLabel(theFirst + kModPagePartLabel, theOption->mLabel);
        EEModShow(theFirst + kModPagePartLabel, true);
        EEModShow(theFirst + kModPagePartCombo, true);
        break;
    }
    }
}

// Writes the mods' list as it stands, a mod that is switched off in red, and marks the chosen one
static void EEModFillList()
{
    UILBString* theList = static_cast<UILBString*>(EEModPageControl(kModPageList));
    if (theList == NULL)
        return;
    sIsFilling = true;
    unsigned long theCount = gModManager.GetModCount();
    if (sMod >= theCount)
        sMod = 0;
    theList->DeleteAllEntries();
    for (unsigned long i = 0; i < theCount; i++) {
        const EEMod& theMod = gModManager.GetMod(i);
        // (a mod that is switched off: a marked line, written in red)
        theList->AppendLine(UWideString((theMod.mIsEnabled ? theMod.mName : kUILBMarkedLine + theMod.mName).c_str()));
    }
    if (sMod < theCount)
        theList->ChangeSelectionIndex(sMod, false, true);
    sIsFilling = false;
}

// Sets the rows of the chosen mod's settings from sFirst on
static void EEModFillOptions()
{
    sIsFilling = true;
    for (long i = 0; i < kModPageOptions; i++)
        EEModFillOption(i);
    sIsFilling = false;
}

// Sets the page's side of the chosen mod: its arrows and check box, its name and description, its settings and their
// scroll bar
static void EEModFillMod()
{
    if (sForm == NULL)
        return;
    sIsFilling = true;
    unsigned long theCount = gModManager.GetModCount();
    if (sMod >= theCount)
        sMod = 0;
    EEModShow(kModPageUp, sMod > 0 && sMod < theCount);
    EEModShow(kModPageDown, sMod + 1 < theCount);
    EEModShow(kModPageEnabled, sMod < theCount);
    EEModFindShown();
    if (sMod < theCount) {
        const EEMod& theMod = gModManager.GetMod(sMod);
        static_cast<UICheckBox*>(EEModPageControl(kModPageEnabled))->SetChecked(theMod.mIsEnabled);
        EEModSetLabel(kModPageModName, theMod.mName + (theMod.mVersion.empty() ? "" : " " + theMod.mVersion) +
                                           (theMod.mIsSimulation ? "  (simulation)" : "  (cosmetic)"));
        EEModSetLabel(kModPageModInfo, theMod.mDescription);
        if (sHelp.empty() && theMod.mOptions.empty())
            sHelp = "This mod has no settings.";
        else if (sHelp.empty() && EEModAnyOptionLocked())
            sHelp = "Settings that change the game cannot be changed while one is in play.";
    }
    // the scroll bar: there when more settings are shown (no shut heading holds them) than the page has rows, a step
    // a row
    unsigned long theLast = EEModLastFirst();
    if (sFirst > theLast)
        sFirst = theLast;
    UIScrollBar* theBar = static_cast<UIScrollBar*>(EEModPageControl(kModPageScroll));
    if (theBar != NULL) {
        theBar->SetRange(0, theLast > 0 ? theLast : 1);
        theBar->SetPageSize(theLast > kModPageOptions - 1 ? kModPageOptions - 1 : 1);
        theBar->SetCurrentRangeValue(sFirst);
    }
    EEModShow(kModPageScroll, theLast > 0);
    for (long i = 0; i < kModPageOptions; i++)
        EEModFillOption(i);
    EEModSetLabel(kModPageHelp, sHelp);
    EEModShow(kModPageHelp, !sHelp.empty());
    sIsFilling = false;
    EEModShowOKText();
}

// Sets the page from the mods' list as it stands: the list, the chosen mod and its settings
static void EEModFillPage()
{
    if (sForm == NULL)
        return;
    EEModFillList();
    EEModFillMod();
}

// The Mods tab was pressed: its page shown, the other three hidden
class EEModTabEvent : public UIEvent {
public:
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        inForm->GetEntityGroup(1)->Disable();
        inForm->GetEntityGroup(2)->Disable();
        inForm->GetEntityGroup(3)->Disable();
        inForm->GetEntityGroup(sPageGroup)->Enable();
        inForm->GetBackgroundByID(0x8c)->SetVisibility(false);
        sIsShown = true;
        EEModFillPage();
        return kErrorOK;
    }
};

// What the list and the controls beside it do: a mod chosen in the list; the chosen mod switched on or off, moved
class EEModListEvent : public UIEvent {
public:
    enum Kind { kChoose, kOn, kOff, kUp, kDown };

    EEModListEvent(Kind inKind) : mKind(inKind) {}
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        const unsigned long theCount = gModManager.GetModCount();
        if (sIsFilling || sForm == NULL)
            return kErrorOK;
        switch (this->mKind) {
        case kChoose: {
            // (the list itself stays as it is: it is the one telling)
            unsigned long theChosen = 0;
            UILBString* theList = static_cast<UILBString*>(EEModPageControl(kModPageList));
            if (theList->GetCurrentSelection(theChosen) != kErrorOK || theChosen >= theCount || theChosen == sMod)
                return kErrorOK;
            sMod = theChosen;
            sFirst = 0;
            sHelp.clear();
            EEModFillMod();
            return kErrorOK;
        }
        case kOn:
        case kOff:
            if (sMod >= theCount)
                return kErrorOK;
            gModManager.SetEnabled(sMod, this->mKind == kOn);
            EEModFillList();
            EEModShowOKText();
            return kErrorOK;
        case kUp:
        case kDown: {
            if (sMod >= theCount || (this->mKind == kUp ? sMod == 0 : sMod + 1 >= theCount))
                return kErrorOK;
            unsigned long theTo = this->mKind == kUp ? sMod - 1 : sMod + 1;
            gModManager.Move(sMod, theTo);
            sMod = theTo;   // the chosen mod stays the chosen one
            break;
        }
        }
        EEModFillPage();
        return kErrorOK;
    }

    Kind mKind;
};

// A setting's control was changed
class EEModOptionEvent : public UIEvent {
public:
    EEModOptionEvent(long inRow) : mRow(inRow) {}
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        const EEModOption* theOption = EEModRowOption(this->mRow);
        if (sIsFilling || theOption == NULL || EEModOptionIsLocked(*theOption))
            return kErrorOK;
        long theFirst = kModPageFirstOption + kModPageParts * this->mRow;
        std::string theValue = theOption->mValue;
        switch (theOption->mType) {
        case EEModOption::kSlider: {
            long thePlace = static_cast<UISlider*>(EEModPageControl(theFirst + kModPagePartSlider))->GetCurrentRangeValue();
            char theText[64];
            sprintf(theText, "%.6f",
                    theOption->mMin + (theOption->mMax - theOption->mMin) * thePlace / EEModSliderSteps(*theOption));
            theValue = theText;
            break;
        }
        case EEModOption::kToggle:
            theValue = static_cast<UICheckBox*>(EEModPageControl(theFirst + kModPagePartCheck))->GetIsChecked() ? "1" : "0";
            break;
        case EEModOption::kChoice: {
            unsigned long theChosen = 0;
            if (static_cast<UIComboBox*>(EEModPageControl(theFirst + kModPagePartCombo))->GetCurrentSelection(theChosen) ==
                    kErrorOK && theChosen < theOption->mChoices.size())
                theValue = theOption->mChoices[theChosen];
            break;
        }
        default:
            break;
        }
        gModManager.SetOption(sMod, (unsigned long)EEModRowIndex(this->mRow), theValue);
        theOption = EEModRowOption(this->mRow);
        if (theOption->mType == EEModOption::kSlider)
            EEModSetLabel(theFirst + kModPagePartNumber, theOption->mValue);
        EEModShowOKText();
        return kErrorOK;
    }

    long mRow;
};

// The settings' scroll bar was moved: the rows show the settings from its place on
class EEModScrollEvent : public UIEvent {
public:
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        UISlider* theSlider = EEModScrollSlider();
        if (sIsFilling || sForm == NULL || theSlider == NULL)
            return kErrorOK;
        long thePlace = theSlider->GetCurrentRangeValue();
        if (thePlace < 0 || (unsigned long)thePlace == sFirst)
            return kErrorOK;
        sFirst = (unsigned long)thePlace;
        EEModFillOptions();
        return kErrorOK;
    }
};

// The screen's mouse wheel event while it has a Mods page: the form's own (UIEMouseWheelScroll: the control under the
// mouse is given the wheel), and, when that control does not take it (a list does, and a combo box's open list), the
// wheel over the chosen mod's settings moves them a row, as their scroll bar does
class EEModWheelEvent : public UIEvent {
public:
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        long theAmount = UIManager::GetMouseWheelScrollAmount();
        UIControl* theOver = inForm->GetMouseOverControl();
        if (theOver != NULL && theOver->MouseWheelTurned(theAmount) == kErrorOK)
            return kErrorOK;
        UIControl* theFirstRow = EEModPageControl(kModPageFirstOption + kModPagePartLabel);
        UIScrollBar* theBar = static_cast<UIScrollBar*>(EEModPageControl(kModPageScroll));
        if (sForm != inForm || !sIsShown || theAmount == 0 || theFirstRow == NULL || theBar == NULL ||
            sMod >= gModManager.GetModCount())
            return kErrorOK;
        // the settings' part of the page: from the first row's corner to the scroll bar's foot
        GERectangle thePane(theFirstRow->GetRectangle().GetLeft(), theFirstRow->GetRectangle().GetTop(),
                            theBar->GetRectangle().GetRight(), theBar->GetRectangle().GetBottom());
        if (!thePane.Contains(inForm->GetMouseLocation()))
            return kErrorOK;
        long theLast = (long)EEModLastFirst();
        long thePlace = (long)sFirst + theAmount;
        thePlace = thePlace < 0 ? 0 : thePlace > theLast ? theLast : thePlace;
        if ((unsigned long)thePlace != sFirst)
            theBar->SetCurrentRangeValue((unsigned long)thePlace);   // (its slider announces it: EEModScrollEvent)
        return kErrorOK;
    }
};

// Folds a heading's rows shut or open: the heading stays on the row it was clicked on where the rows can still scroll
// that far, the rows after it close up or open out, and the scroll bar follows (EEModFillMod)
static void EEModFoldRow(long inRow)
{
    const EEModOption* theOption = EEModRowOption(inRow);
    if (theOption == NULL || theOption->mType != EEModOption::kHeader)
        return;
    const long theIndex = EEModRowIndex(inRow);
    std::set<std::string>& theFolded = sFolded[gModManager.GetMod(sMod).mFolder];
    if (theFolded.erase(theOption->mKey) == 0)
        theFolded.insert(theOption->mKey);
    EEModFindShown();
    size_t thePlace = std::find(sShown.begin(), sShown.end(), (unsigned long)theIndex) - sShown.begin();
    sFirst = thePlace >= (size_t)inRow ? (unsigned long)(thePlace - inRow) : 0;
    EEModFillMod();
}

// A heading's fold arrow was pressed
class EEModFoldButtonEvent : public UIEvent {
public:
    EEModFoldButtonEvent(long inRow) : mRow(inRow) {}
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        if (!sIsFilling && sForm != NULL)
            EEModFoldRow(this->mRow);
        return kErrorOK;
    }

    long mRow;
};

// The heading the left button went down on (its mod and its setting's index; -1: none). The form tells of a press only
// when no control holds the mouse, so a press on the scroll bar, a slider or an open list leaves none
static unsigned long sPressedMod;
static long sPressedOn = -1;

// The row of the heading at the point, its text (or its arrow where the text, not the arrow, took the mouse) -> -1:
// none. Not the arrow's own click, which its event folds, nor one on a control over the row (a combo box's list)
static long EEModHeadingAt(UIForm* inForm, const GE2DPoint& inPoint)
{
    if (sMod >= gModManager.GetModCount())
        return -1;
    UIControl* theOver = inForm->GetMouseOverControl();
    for (long theRow = 0; theRow < kModPageOptions; theRow++) {
        const EEModOption* theOption = EEModRowOption(theRow);
        if (theOption == NULL || theOption->mType != EEModOption::kHeader)
            continue;
        long theFirst = kModPageFirstOption + kModPageParts * theRow;
        UIControl* theHeading = EEModPageControl(theFirst + kModPagePartHeading);
        UIControl* theFold = EEModPageControl(theFirst + kModPagePartFold + (theOption->mLevel - 1));
        bool theIn = (theHeading != NULL && theHeading->GetRectangle().Contains(inPoint)) ||
                     (theFold != NULL && theFold->GetRectangle().Contains(inPoint));
        if (theIn && theOver != theFold && (theOver == NULL || theOver == theHeading))
            return theRow;
    }
    return -1;
}

// The screen's left button pressed or let go while it has a Mods page: what the form did before (a mod's script may
// have given it an event), then the heading pressed noted, or folded when the button is let go on the heading it went
// down on (a drag let go over a heading, or the click that shuts a list over it, folds nothing)
class EEModFoldEvent : public UIEvent {
public:
    EEModFoldEvent(UIEvent* inBefore, bool inIsPress) : mBefore(inBefore), mIsPress(inIsPress)
    {
        if (this->mBefore != NULL)
            this->mBefore->Reference();
    }
    virtual ~EEModFoldEvent()
    {
        if (this->mBefore != NULL)
            this->mBefore->Dereference();
    }
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        long theResult = this->mBefore != NULL ? this->mBefore->ProcessEvent(inForm, inEntity) : kErrorOK;
        long thePressed = sPressedOn;
        sPressedOn = -1;
        if (sForm != inForm || !sIsShown || sIsFilling)
            return theResult;
        long theRow = EEModHeadingAt(inForm, inForm->GetMouseLocation());
        if (theRow < 0)
            return theResult;
        if (this->mIsPress) {
            sPressedMod = sMod;
            sPressedOn = EEModRowIndex(theRow);
        } else if (thePressed >= 0 && sPressedMod == sMod && EEModRowIndex(theRow) == thePressed)
            EEModFoldRow(theRow);
        return theResult;
    }

    UIEvent* mBefore;
    bool mIsPress;
};

// Puts the page's own event on one of the form's left button events, after what the form had (the event of the screen's
// last opening is not taken in twice)
static void EEModChainFold(UIForm* inForm, bool inIsPress)
{
    UIEvent* theBefore =
        inIsPress ? inForm->GetMouseLeftButtonPressedEvent() : inForm->GetMouseLeftButtonUnpressedEvent();
    EEModFoldEvent* theOld = dynamic_cast<EEModFoldEvent*>(theBefore);
    UIEvent* theFold = new EEModFoldEvent(theOld != NULL ? theOld->mBefore : theBefore, inIsPress);
    if (inIsPress)
        inForm->SetMouseLeftButtonPressedEvent(theFold);
    else
        inForm->SetMouseLeftButtonUnpressedEvent(theFold);
    theFold->Dereference();
}

// The form laid out again for the window's new size: what the form did before, then the fold arrows' art at the rows'
// new height
class EEModRelayoutEvent : public UIEvent {
public:
    EEModRelayoutEvent(UIEvent* inBefore) : mBefore(inBefore)
    {
        if (this->mBefore != NULL)
            this->mBefore->Reference();
    }
    virtual ~EEModRelayoutEvent()
    {
        if (this->mBefore != NULL)
            this->mBefore->Dereference();
    }
    // (the form initializes the event it holds: the one before is held through this one)
    virtual long InitializeEvent() { return this->mBefore != NULL ? this->mBefore->Initialize() : kErrorOK; }
    virtual long UninitializeEvent() { return this->mBefore != NULL ? this->mBefore->Uninitialize() : kErrorOK; }
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        long theResult = this->mBefore != NULL ? this->mBefore->ProcessEvent(inForm, inEntity) : kErrorOK;
        if (sForm == inForm)
            EEModScaleFoldArt();
        return theResult;
    }

    UIEvent* mBefore;
};

static void EEModSetEvent(long inIndex, unsigned long inTrigger, UIEvent* inEvent)
{
    UIControl* theControl = EEModPageControl(inIndex);
    if (theControl != NULL)
        theControl->SetTriggerEvent(inTrigger, inEvent);
    inEvent->Dereference();
}

void EEModSettingsOpen(UIForm* inForm)
{
    sForm = NULL;
    sIsShown = false;
    sOtherRestart = false;
    if (sTabPlace < 0)
        return;   // no Mods page: no mod folder, or its controls could not be added
    std::vector<long> theNeeded;
    EEModPageLayout(theNeeded);
    theNeeded.push_back(kModPageTab);
    for (size_t i = 0; i < theNeeded.size(); i++) {
        const long thePlace = EEModPagePlace(theNeeded[i]);
        if ((unsigned long)thePlace >= inForm->GetControlCount() || inForm->GetControl(thePlace) == NULL)
            return;
    }
    sForm = inForm;
    sMod = 0;
    sFirst = 0;
    sHelp.clear();
    gModManager.ReloadLoadOrder();
    UIRadioButton* theTab = static_cast<UIRadioButton*>(EEModPageControl(kModPageTab));
    theTab->SetText(UWideString("Mods"), theTab->GetTextLabel()->GetGEText()->GetFont());
    EEModSetEvent(kModPageTab, kControlTriggerButtonUp, new EEModTabEvent);
    EEModSetLabel(kModPageTitle, "Mods");
    static_cast<UICheckBox*>(EEModPageControl(kModPageEnabled))->SetText(UWideString(" "), EEModPageFont());
    EEModSetEvent(kModPageList, kControlTriggerSelectionChanged, new EEModListEvent(EEModListEvent::kChoose));
    EEModSetEvent(kModPageEnabled, kControlTriggerChecked, new EEModListEvent(EEModListEvent::kOn));
    EEModSetEvent(kModPageEnabled, kControlTriggerUnchecked, new EEModListEvent(EEModListEvent::kOff));
    EEModSetEvent(kModPageUp, kControlTriggerButtonUp, new EEModListEvent(EEModListEvent::kUp));
    EEModSetEvent(kModPageDown, kControlTriggerButtonUp, new EEModListEvent(EEModListEvent::kDown));
    UIEvent* theWheel = new EEModWheelEvent;
    inForm->SetMouseWheelMoveEvent(theWheel);
    theWheel->Dereference();
    sPressedOn = -1;
    EEModChainFold(inForm, true);
    EEModChainFold(inForm, false);
    // (the screen's last opening's event is not taken in twice)
    UIEvent* theOldRelayout = inForm->GetFormRelayoutEvent();
    EEModRelayoutEvent* theOurs = dynamic_cast<EEModRelayoutEvent*>(theOldRelayout);
    UIEvent* theRelayout = new EEModRelayoutEvent(theOurs != NULL ? theOurs->mBefore : theOldRelayout);
    inForm->SetFormRelayoutEvent(theRelayout);
    theRelayout->Dereference();
    EEModMakeFoldArt();
    // (a scroll bar's changes are its slider's to announce)
    UISlider* theScroll = EEModScrollSlider();
    if (theScroll != NULL) {
        UIEvent* theEvent = new EEModScrollEvent;
        theScroll->SetTriggerEvent(kControlTriggerRangeChanged, theEvent);
        theEvent->Dereference();
    }
    for (long i = 0; i < kModPageOptions; i++) {
        long theFirst = kModPageFirstOption + kModPageParts * i;
        EEModSetEvent(theFirst + kModPagePartSlider, kControlTriggerRangeChanged, new EEModOptionEvent(i));
        EEModSetEvent(theFirst + kModPagePartCheck, kControlTriggerChecked, new EEModOptionEvent(i));
        EEModSetEvent(theFirst + kModPagePartCheck, kControlTriggerUnchecked, new EEModOptionEvent(i));
        EEModSetEvent(theFirst + kModPagePartCombo, kControlTriggerSelectionChanged, new EEModOptionEvent(i));
        for (long theDepth = 0; theDepth < kModPageDeepest; theDepth++)
            EEModSetEvent(theFirst + kModPagePartFold + theDepth, kControlTriggerButtonUp, new EEModFoldButtonEvent(i));
    }
    EEModFillPage();
    inForm->GetEntityGroup(sPageGroup)->Disable();
}

void EEModSettingsSetOtherRestart(bool inNeeded)
{
    sOtherRestart = inNeeded;
    EEModShowOKText();
}

void EEModSettingsSetInGame(bool inInGame)
{
    sIsInGame = inInGame;
    EEModShowOKText();
}

void EEModSettingsHide(UIForm* inForm)
{
    if (sForm != NULL && sForm == inForm) {
        inForm->GetEntityGroup(sPageGroup)->Disable();
        sIsShown = false;
    }
}

bool EEModSettingsApply()
{
    if (sForm == NULL)
        return false;
    sForm = NULL;
    sIsShown = false;
    gModManager.SaveLoadOrder();
    gModManager.SaveOptions();
    // the settings that apply at once reach the running mods now (no part of the mods' checksum: ee/EEModJoin.h)
    gModManager.ApplyLiveOptions();
    return gModManager.NeedsRestart() && !sIsInGame;
}

void EEModSettingsCancel()
{
    if (sForm == NULL)
        return;
    sForm = NULL;
    sIsShown = false;
    gModManager.ReloadLoadOrder();
}

bool EEModSettingsReset(UIForm* inForm)
{
    if (sForm == NULL || sForm != inForm || !sIsShown)
        return false;
    gModManager.ResetOptions(sMod);
    sHelp.clear();
    EEModFillPage();
    return true;
}

// The longest a copy of the game a Restart started waits for the closing one (EEModWaitForRestart)
static const uint32_t kRestartWait = 60000;

void EEModRestartGame()
{
    // the window goes at once: the player sees the game close where they pressed, not the menu under the form. A
    // full-screen one leaves full screen first, and the call returns once the system has finished (the setting stays
    // as it is: the new copy starts full screen). macOS closes a full-screen Space with an animation that outlasts
    // a process quitting from it, and would refuse the new copy full screen until it ended
    PlatWindow* theWindow = gGameWindow->GetOSRepresentation();
    if (PlatWindowIsFullscreen(theWindow))
        PlatWindowSetFullscreen(theWindow, 0);
    PlatWindowShow(theWindow, 0);
    // the game refuses a second copy of itself while the first is still closing: the new one is started now, with
    // this one's arguments, and waits for this one to end (EEModWaitForRestart)
    if (PlatSystemStartAgain())
        gModManager.Log("the game starts again");
    else
        gModManager.Log("the game could not be started again");
    gUserInterface->PostQuit();
}

void EEModWaitForRestart()
{
    PlatSystemWaitForPrevious(kRestartWait);
}
