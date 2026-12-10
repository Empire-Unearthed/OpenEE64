// What a mod adds to the game's screens from its script: ee.ui (include/ee/EEModUI.h). Not the original's: the tables'
// side (a new form's and control's ids and places, the handlers' event rows) and the screens' side (the factory of the
// handlers' events, what a handler changes on a screen).
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <atomic>
#include <set>
#include <string>
#include <vector>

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
#include "lle/UIStretchedTiledBackground.h"
#include "lle/UIFontTable.h"
#include "lle/UIHotKey.h"
#include "lle/UIIMECandidate.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UIButton.h"
#include "lle/UIBlinkingButton.h"
#include "lle/UIBitmap.h"
#include "lle/UISlider.h"
#include "lle/UIAnchor.h"
#include "lle/UIControlsTable.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UITextLabel.h"
#include "lle/UResourceFile.h"
#include "lle/ISKeyCode.h"
#include "lle/GELine.h"
#include "lle/UICheckBox.h"
#include "lle/UIEditBox.h"
#include "lle/UIListBox.h"
#include "lle/UILBString.h"
#include "lle/UIComboBox.h"
#include "lle/UIRadioButton.h"

#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EmpireEarth.h"
#include "ee/EEButtonObject.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEModManager.h"
#include "ee/EEModUI.h"
#include "ee/EEModCommands.h"
#include "ee/EEModEvents.h"
#include "ee/EEScenarioEditorIDs.h"
#include "ee/EEUIFSEMainGroup.h"
#include "ee/EESEUnit.h"
#include "ee/EEUIFScenarioEditor.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEMap.h"
#include "ee/EEUnit.h"
#include "ee/EEAction.h"
#include "ee/EESEAPlaceUnitsAt.h"
#include "ee/EEUIEKeyboardScroll.h"

#include "EEModDatabase.h"
#include "EEModTable.h"

// ---- the handlers

static std::vector<EEModUIHandler> sHandlers;   // by place: the event id kModUIEventFirst + the place

struct EEModUITrigger {
    const char* mWord;
    unsigned long mTrigger;
};

static const EEModUITrigger kControlTriggers[] = {
    {"click", kControlTriggerButtonUp},
    {"press", kControlTriggerButtonDown},
    {"right_click", kControlTriggerRightButtonUp},
    {"double_click", kControlTriggerDoubleClicked},
    {"checked", kControlTriggerChecked},
    {"unchecked", kControlTriggerUnchecked},
    {"selected", kControlTriggerSelectionChanged},
    {"changed", kControlTriggerRangeChanged},
    {"enter", kControlTriggerEnterPressed},
    {"over", kControlTriggerMouseOver},
    {"out", kControlTriggerMouseOut},
};
// "command": no event of the game's tables. The interface's thread looks each pass (EEModUIRunCommandHandlers) and runs
// a form's handlers while the form is open, each after a command of its mod has run in the game (ee/EEModCommands.h)
static const unsigned long kModUIFormCommand = 0x1000;
// "tick": no event of the game's tables either. The same pass runs a form's handlers while the form is open, once after
// each pass in which the game ran a tick or more (EEModUITickEnded): what changes with time, drawn again
static const unsigned long kModUIFormTick = 0x1001;
static const EEModUITrigger kFormTriggers[] = {
    {"open", kUIEventFormOpen},
    {"close", kUIEventFormClose},
    {"command", kModUIFormCommand},
    {"tick", kModUIFormTick},
};
static std::atomic<unsigned long> sTicks(0);   // the game's ticks run (the simulation's thread counts them)

void EEModUITickEnded()
{
    sTicks++;
}

// The trigger of the word inWhat among inTriggers (inCount of them) -> false, their words added to ioWords
static bool EEModUIFindWord(const std::string& inWhat, const EEModUITrigger* inTriggers, size_t inCount,
                            unsigned long& outTrigger, std::string& ioWords)
{
    for (size_t i = 0; i < inCount; i++) {
        if (inWhat == inTriggers[i].mWord) {
            outTrigger = inTriggers[i].mTrigger;
            return true;
        }
        ioWords += std::string(ioWords.empty() ? "" : ", ") + inTriggers[i].mWord;
    }
    return false;
}

bool EEModUIFindTrigger(const std::string& inWhat, bool& outIsForm, unsigned long& outTrigger, std::string& outError)
{
    std::string theFormWords, theControlWords;
    outIsForm = EEModUIFindWord(inWhat, kFormTriggers, sizeof(kFormTriggers) / sizeof(kFormTriggers[0]), outTrigger,
                                theFormWords);
    if (outIsForm || EEModUIFindWord(inWhat, kControlTriggers, sizeof(kControlTriggers) / sizeof(kControlTriggers[0]),
                                     outTrigger, theControlWords))
        return true;
    outError = "there is no event \"" + inWhat + "\" (a control's: " + theControlWords + "; a form's: " + theFormWords
               + ")";
    return false;
}

unsigned long EEModUIAddHandler(const EEModUIHandler& inHandler)
{
    sHandlers.push_back(inHandler);
    return (unsigned long)sHandlers.size() - 1;
}

static void EEModUIClearLines();
static void EEModUIClearLists();
static void EEModUIClearArt();
static void EEModUIClearEditor();

void EEModUIClearHandlers()
{
    sHandlers.clear();
    EEModUIClearEditor();
    EEModUIClearLines();
    EEModUIClearLists();
    EEModUIClearArt();
}

// ---- the tables

static bool EEModUIGet(EEModTable* inTable, long inRow, const char* inField, double& outValue, std::string& outError)
{
    EEModValue theValue;
    if (!inTable->Get(inRow, inField, 0, theValue, outError))
        return false;
    outValue = theValue.mNumber;
    return true;
}

// A row's number that may be missing (a row without the field: false, no error)
static bool EEModUITryGet(EEModTable* inTable, long inRow, const char* inField, double& outValue)
{
    std::string theError;
    return EEModUIGet(inTable, inRow, inField, outValue, theError);
}

static bool EEModUISet(EEModTable* inTable, long inRow, const char* inField, double inValue, std::string& outError)
{
    return inTable->Set(inRow, inField, 0, EEModValue(inValue), outError);
}

// The highest value of inField over inTable's rows, below inBelow (0 and less: no bound) -> -1 for none
static long EEModUIHighest(EEModTable* inTable, const char* inField, long inBelow)
{
    long theHighest = -1;
    for (long i = 0; i < inTable->GetRowCount(); i++) {
        double theValue;
        if (EEModUITryGet(inTable, i, inField, theValue) && (inBelow <= 0 || theValue < inBelow))
            theHighest = (std::max)(theHighest, (long)theValue);
    }
    return theHighest;
}

// A mod's new form takes an id from here, far above the game's own (39 the highest; ee/EEUIManager.h)
static const long kFirstModFormID = 100;

bool EEModUIPlaceControl(const std::string& inControl, const std::string& inForm, std::string& outError)
{
    EEModTable* theControls = gModDatabase.GetTable("dbuicontrols", outError);
    EEModTable* theForms = theControls != NULL ? gModDatabase.GetTable("dbuiforms", outError) : NULL;
    if (theForms == NULL)
        return false;
    const long theRow = theControls->FindRow(inControl);
    if (theRow < 0) {
        outError = "there is no control \"" + inControl + "\"";
        return false;
    }
    double theFormID;
    if (inForm.empty()) {
        if (!EEModUIGet(theControls, theRow, "mFormID", theFormID, outError))
            return false;
    } else {
        const long theFormRow = theForms->FindRow(inForm);
        if (theFormRow < 0) {
            outError = "there is no form \"" + inForm + "\"";
            return false;
        }
        if (!EEModUIGet(theForms, theFormRow, "mFormID", theFormID, outError))
            return false;
    }
    long theFormRow = -1;
    for (long i = 0; i < theForms->GetRowCount() && theFormRow < 0; i++) {
        double theID;
        if (EEModUITryGet(theForms, i, "mFormID", theID) && theID == theFormID)
            theFormRow = i;
    }
    double theCount;
    if (theFormRow < 0 || !EEModUIGet(theForms, theFormRow, "mControlCount", theCount, outError)) {
        if (outError.empty())
            outError = "no form has the id the control names";
        return false;
    }
    // its group one the form has (a group past them is out of the form's list of groups)
    double theGroup, theGroups;
    if (!EEModUIGet(theControls, theRow, "mGroup", theGroup, outError)
        || !EEModUIGet(theForms, theFormRow, "mControlGroupCount", theGroups, outError))
        return false;
    if (theGroup < 0 || theGroup >= theGroups) {
        char theText[160];
        snprintf(theText, sizeof(theText), "its group is %ld, and its form has %ld groups (the form's "
                 "control_group_count)", (long)theGroup, (long)theGroups);
        outError = theText;
        return false;
    }
    // the place: above every control the form has, so that no control the game places by its number is met (the
    // form's controls are an array of its control count: nothing of the game's lies above it)
    long thePlace = (long)theCount;
    for (long i = 0; i < theControls->GetRowCount(); i++) {
        double theOtherForm, theOtherPlace;
        if (i != theRow && EEModUITryGet(theControls, i, "mFormID", theOtherForm) && theOtherForm == theFormID
            && EEModUITryGet(theControls, i, "mFormIndex", theOtherPlace))
            thePlace = (std::max)(thePlace, (long)theOtherPlace + 1);
    }
    // its id: the next below the Mods page's
    const long theID = EEModUIHighest(theControls, "mID", kModUIModsPageControlIDs) + 1;
    if (theID >= kModUIModsPageControlIDs) {
        outError = "no control id is free below the Mods page's";
        return false;
    }
    return EEModUISet(theControls, theRow, "mFormID", theFormID, outError) &&
           EEModUISet(theControls, theRow, "mFormIndex", (double)thePlace, outError) &&
           EEModUISet(theControls, theRow, "mID", (double)theID, outError) &&
           EEModUISet(theForms, theFormRow, "mControlCount", (double)(thePlace + 1), outError);
}

bool EEModUIMakeForm(const std::string& inForm, const std::string& inSource, std::string& outError)
{
    EEModTable* theForms = gModDatabase.GetTable("dbuiforms", outError);
    EEModTable* theBackgrounds = theForms != NULL ? gModDatabase.GetTable("dbuiback", outError) : NULL;
    if (theBackgrounds == NULL)
        return false;
    const long theRow = theForms->FindRow(inForm);
    const long theSourceRow = theForms->FindRow(inSource);
    double theSourceID;
    if (theRow < 0 || theSourceRow < 0 || !EEModUIGet(theForms, theSourceRow, "mFormID", theSourceID, outError)) {
        if (outError.empty())
            outError = "there is no form \"" + (theRow < 0 ? inForm : inSource) + "\"";
        return false;
    }
    // (the copy holds its source's id until now: the highest is the source's or another's)
    const long theID = (std::max)(EEModUIHighest(theForms, "mFormID", 0) + 1, kFirstModFormID);
    // a new form has no controls: ee.ui.control places them from 0
    if (!EEModUISet(theForms, theRow, "mFormID", (double)theID, outError) ||
        !EEModUISet(theForms, theRow, "mControlCount", 0.0, outError))
        return false;
    // its source's backgrounds, the frame it is drawn in
    const long theRows = theBackgrounds->GetRowCount();
    for (long i = 0; i < theRows; i++) {
        double theOwner;
        if (!EEModUIGet(theBackgrounds, i, "mFormID", theOwner, outError) || theOwner != theSourceID)
            continue;
        const long theCopy = theBackgrounds->AddRow(i, -1);
        const long theBackgroundID = EEModUIHighest(theBackgrounds, "mID", 0) + 1;
        const EEModValue theName(inForm + ": " + theBackgrounds->GetRowName(i));
        if (!theBackgrounds->Set(theCopy, "mName", 0, theName, outError)
            || !EEModUISet(theBackgrounds, theCopy, "mFormID", (double)theID, outError)
            || !EEModUISet(theBackgrounds, theCopy, "mID", (double)theBackgroundID, outError))
            return false;
    }
    return true;
}

// ---- the lines of the HUD the mods add to: the alerts above the mini map, the buttons of the top bar
//
// The game has two alerts side by side above the mini map, right to left: the scenario briefing's and the civilization
// builder's, shown only while raised (blinking). The mods' alerts go on in that line, to the left. The top bar has its
// buttons on the left, left to right: the options', the diplomacy screen's, the civilization builder's; the mods' go on
// to the right. In each line the mods' go in the order declared, at the game's spacing; a line holds four of the
// mods' at that spacing, and more than fit are drawn closer together (they overlap past about twice that many). Each
// line lies in a third of the HUD the widescreen layout holds to its side (lle/UIAnchor.h): the alerts' at the right
// edge, as the mini map, the top bar's at the left. The game's own controls keep their rows as they are.

struct EEModUILine {
    const char* mSource;       // the game's control a mod's is a copy of, the last of the game's in the line
    const char* mBefore;       // the game's control before it: the line's spacing
    double mDirection;         // the way the line goes on: -1 left, 1 right
};
static const EEModUILine kLines[] = {
    {"SRM Large Civ Builder Alert*", "SRM Large Scen Briefing Alert*", -1.0},   // kModUIAlert
    {"SRMCiv Selector/Builder*", "SRMDiplomacy(alliances)*", 1.0},              // kModUITopButton
};
static const long kLineFreeSlots = 4;   // the mods' controls a line holds at the game's spacing

struct EEModUILineControl {
    std::string mName;
    std::string mModID;
    long mLine;
    bool mRaised;                           // an alert's: shown and blinking (a top button is always shown)
};
static std::vector<EEModUILineControl> sLineControls;   // the lines' controls, in the order declared

const char* EEModUILineSource(long inLine)
{
    return kLines[inLine].mSource;
}

void EEModUIAddToLine(long inLine, const std::string& inName, const std::string& inModID)
{
    EEModUILineControl theControl;
    theControl.mName = inName;
    theControl.mModID = inModID;
    theControl.mLine = inLine;
    theControl.mRaised = false;
    sLineControls.push_back(theControl);
}

// The mods' controls placed in their lines, once every script has run (how many there are sets their spacing)
static void EEModUIPlaceLines()
{
    if (sLineControls.empty())
        return;
    std::string theError;
    EEModTable* theControls = gModDatabase.GetTable("dbuicontrols", theError);
    if (theControls == NULL)
        return;
    for (long theLine = 0; theLine < (long)(sizeof(kLines) / sizeof(kLines[0])); theLine++) {
        const EEModUILine& theKind = kLines[theLine];
        long theCount = 0;
        for (size_t i = 0; i < sLineControls.size(); i++)
            theCount += sLineControls[i].mLine == theLine;
        if (theCount == 0)
            continue;
        const long theSource = theControls->FindRow(theKind.mSource);
        const long theBefore = theControls->FindRow(theKind.mBefore);
        double theSourceLeft, theBeforeLeft, theTop, theBottom;
        if (theSource < 0 || theBefore < 0
            || !EEModUIGet(theControls, theSource, "mLeftOffset", theSourceLeft, theError)
            || !EEModUIGet(theControls, theBefore, "mLeftOffset", theBeforeLeft, theError)
            || !EEModUIGet(theControls, theSource, "mTopOffset", theTop, theError)
            || !EEModUIGet(theControls, theSource, "mBottomOffset", theBottom, theError)) {
            gModManager.Log("the mods' controls after \"%s\" are not placed: the game's are not in dbuicontrols",
                            theKind.mSource);
            continue;
        }
        const double theStep = fabs(theSourceLeft - theBeforeLeft);
        const double theSpacing = (std::min)(theStep, theStep * (double)kLineFreeSlots / (double)theCount);
        long theNumber = 0;
        for (size_t i = 0; i < sLineControls.size(); i++) {
            if (sLineControls[i].mLine != theLine)
                continue;
            theNumber++;
            const long theRow = theControls->FindRow(sLineControls[i].mName);
            double theLeft, theRight;
            if (theRow < 0 || !EEModUIGet(theControls, theRow, "mLeftOffset", theLeft, theError)
                || !EEModUIGet(theControls, theRow, "mRightOffset", theRight, theError)) {
                gModManager.Log("\"%s\" is not placed: %s", sLineControls[i].mName.c_str(), theError.c_str());
                continue;
            }
            const double theWidth = theRight - theLeft;   // the source's
            const double theNewLeft = theSourceLeft + theKind.mDirection * theSpacing * (double)theNumber;
            if (!EEModUISet(theControls, theRow, "mLeftOffset", theNewLeft, theError)
                || !EEModUISet(theControls, theRow, "mRightOffset", theNewLeft + theWidth, theError)
                || !EEModUISet(theControls, theRow, "mTopOffset", theTop, theError)
                || !EEModUISet(theControls, theRow, "mBottomOffset", theBottom, theError))
                gModManager.Log("\"%s\" is not placed: %s", sLineControls[i].mName.c_str(), theError.c_str());
        }
        gModManager.Log("the mods' controls after \"%s\": %ld, %.4f apart (the game's spacing %.4f)", theKind.mSource,
                        theCount, theSpacing, theStep);
    }
}

static void EEModUIClearLines()
{
    sLineControls.clear();
}

// The alert's control shown and blinking, or hidden, as it is raised (its form not open: nothing to change)
static void EEModUIShowAlert(const EEModUILineControl& inAlert);

// ---- the HUD's lists a mod shows and hides items of
//
// The resource bar of the main game form: food, wood, stone, gold, iron, then the population, left to right at one
// spacing over the bar's strip. Each is two pieces: its amount, a number label (a control), and its icon, a piece of
// the form's background. A mod hides an item from its screen (ee.ui.show_item: what this machine's player sees, never
// what the game counts); the rest close up toward the bar's middle, as the bar is held at the window's middle: each
// takes the place of its rank among the shown, moved by half a spacing for each hidden item. The places are the
// game's own layout of the six, as the widescreen layout and the UI scale put them (lle/UIAnchor.h): taken each time
// the form is laid out (its open, a new window size), before anything moves, so with every item shown no piece moves
// at all. The bar's strip is one piece under all six, its tile (an item's stone and number box) repeated
// (DB\dbuiback.dat): for each hidden item it ends half a spacing sooner at each end, its tiles moved with the items,
// the strip beside it (kAnchorFill, plain stone) showing past its ends. Its tiles are its width over a count
// (UIStretchedTiledBackground): the count is cut with the width, so each tile keeps its width and fewer are shown.

struct EEModUIListItem {
    const char* mName;
    unsigned long mControl;                 // the main game form's control of the item: its place on the form
    unsigned long mBackground;              // the form's background piece of the item: its id
};
static const EEModUIListItem kResourceItems[] = {
    {"food", 6, 121}, {"wood", 7, 120}, {"stone", 8, 118}, {"gold", 9, 119}, {"iron", 10, 122},
    {"population", kMainGamePopulation, 123},
};
static const unsigned long kResourceItemCount = sizeof(kResourceItems) / sizeof(kResourceItems[0]);
static const unsigned long kResourceStrip = 117;           // the bar's strip, the background piece under the items

struct EEModUIListPlace {
    GERectangle mControl;
    GERectangle mBackground;
};
static bool sResourceHidden[kResourceItemCount];          // as the mods asked: kept while the game runs
static bool sResourceWasHidden[kResourceItemCount];       // hidden here: shown again here once the mods ask (an item
                                                          // never hidden is left as the game has it)
static EEModUIListPlace sResourcePlaces[kResourceItemCount];
static GERectangle sResourceStripPlace;
static float sResourceStripCount;                          // its tiles over its whole width, as the game made it
static const UIBackground* sResourceStripCut;              // the strip whose count this changed (a layout of the
                                                           // form puts back its width, never its count)
static bool sHaveResourcePlaces;                           // taken since the form was last laid out

// The main game form's pieces of an item -> false when the form is not open
static bool EEModUIListPieces(UIForm* inForm, unsigned long inItem, UIControl*& outControl,
                              UIBackground*& outBackground)
{
    outControl = kResourceItems[inItem].mControl < inForm->GetControlCount()
                     ? inForm->GetControl(kResourceItems[inItem].mControl) : NULL;
    outBackground = inForm->GetBackgroundByID(kResourceItems[inItem].mBackground);
    return outControl != NULL && outBackground != NULL;
}

// The places taken from the form as it was just laid out (its open, its relayout: before the items move)
static void EEModUITakeListPlaces(UIForm* inForm)
{
    sHaveResourcePlaces = false;
    for (unsigned long i = 0; i < kResourceItemCount; i++) {
        UIControl* theControl;
        UIBackground* theBackground;
        if (!EEModUIListPieces(inForm, i, theControl, theBackground))
            return;
        sResourcePlaces[i].mControl = theControl->GetRectangle();
        sResourcePlaces[i].mBackground = theBackground->GetRectangle();
    }
    UIBackground* theStrip = inForm->GetBackgroundByID(kResourceStrip);
    if (theStrip == NULL)
        return;
    UIStretchedTiledBackground* theTiles = dynamic_cast<UIStretchedTiledBackground*>(theStrip);
    if (theTiles == NULL)
        return;
    if (theStrip != sResourceStripCut)
        sResourceStripCount = theTiles->GetHorizontalCount();
    sResourceStripPlace = theStrip->GetRectangle();
    sHaveResourcePlaces = true;
}

// A place moved right by inDistance
static void EEModUIMoveAcross(GERectangle& ioPlace, float inDistance)
{
    ioPlace.SetLeft(ioPlace.GetLeft() + inDistance);
    ioPlace.SetRight(ioPlace.GetRight() + inDistance);
}

// The items shown or hidden, the shown ones each at the place of its rank among them, moved toward the bar's middle
static void EEModUILayOutLists(UIForm* inForm)
{
    if (!sHaveResourcePlaces)
        return;
    // half a spacing for each hidden item, in whole pixels (the items' own spacing, as the layout put them)
    unsigned long theHiddenCount = 0;
    for (unsigned long i = 0; i < kResourceItemCount; i++)
        theHiddenCount += sResourceHidden[i] ? 1 : 0;
    const float theSpacing = sResourcePlaces[1].mControl.GetLeft() - sResourcePlaces[0].mControl.GetLeft();
    const float theShift = floorf(theSpacing * (float)theHiddenCount / 2.0f + 0.5f);
    unsigned long theRank = 0;
    for (unsigned long i = 0; i < kResourceItemCount; i++) {
        UIControl* theControl;
        UIBackground* theBackground;
        if (!EEModUIListPieces(inForm, i, theControl, theBackground))
            return;
        if (sResourceHidden[i]) {
            theControl->SetDisplayMode(kDisplayModeHidden);
            theBackground->SetVisibility(false);
            sResourceWasHidden[i] = true;
            continue;
        }
        if (sResourceWasHidden[i]) {
            theControl->SetDisplayMode(kDisplayModeShown);
            theBackground->SetVisibility(true);
            sResourceWasHidden[i] = false;
        }
        GERectangle theControlPlace = sResourcePlaces[theRank].mControl;
        GERectangle theIconPlace = sResourcePlaces[theRank].mBackground;
        EEModUIMoveAcross(theControlPlace, theShift);
        EEModUIMoveAcross(theIconPlace, theShift);
        if (theControl->GetRectangle() != theControlPlace)
            theControl->SetRectangle(theControlPlace);
        if (theBackground->GetRectangle() != theIconPlace)
            theBackground->SetRectangle(theIconPlace);
        theRank++;
    }
    // the strip shortened by the hidden items' spacing, its left end moved as the items were
    UIStretchedTiledBackground* theStrip =
        dynamic_cast<UIStretchedTiledBackground*>(inForm->GetBackgroundByID(kResourceStrip));
    if (theStrip != NULL && sResourceStripPlace.GetWidth() > 0.0f) {
        GERectangle thePlace = sResourceStripPlace;
        thePlace.SetLeft(thePlace.GetLeft() + theShift);
        thePlace.SetRight(thePlace.GetRight() - theSpacing * (float)theHiddenCount + theShift);
        theStrip->SetHorizontalCount(sResourceStripCount * thePlace.GetWidth() / sResourceStripPlace.GetWidth());
        sResourceStripCut = theStrip;
        if (theStrip->GetRectangle() != thePlace)
            theStrip->SetRectangle(thePlace);
    }
    if (gUIManager->IsFormOnStack(inForm))
        inForm->SetAllControlsDirty();
}

// The main game form laid out again (a new window size, a new UI scale): the places taken again, the items moved
class EEModUIListRelayoutEvent : public UIEvent {
public:
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        EEModUITakeListPlaces(inForm);
        EEModUILayOutLists(inForm);
        return kErrorOK;
    }
};

void EEModUIApplyHUDLists()
{
    UIForm* theForm = gUIManager != NULL ? gUIManager->GetFormByID(kFormMainGame) : NULL;
    if (theForm != NULL && gUIManager->IsFormOnStack(theForm))
        EEModUILayOutLists(theForm);
}

bool EEModUIShowItem(const std::string& inList, const std::string& inItem, bool inShown, std::string& outError)
{
    if (inList != "resources") {
        outError = "there is no list \"" + inList + "\" (the lists: resources)";
        return false;
    }
    for (unsigned long i = 0; i < kResourceItemCount; i++)
        if (inItem == kResourceItems[i].mName) {
            if (sResourceHidden[i] == !inShown)
                return true;
            sResourceHidden[i] = !inShown;
            EEModUIApplyHUDLists();
            return true;
        }
    std::string theNames;
    for (unsigned long i = 0; i < kResourceItemCount; i++)
        theNames += std::string(i == 0 ? "" : ", ") + kResourceItems[i].mName;
    outError = "the list \"" + inList + "\" has no item \"" + inItem + "\" (its items: " + theNames + ")";
    return false;
}

static void EEModUIClearLists()
{
    for (unsigned long i = 0; i < kResourceItemCount; i++)
        sResourceHidden[i] = sResourceWasHidden[i] = false;
    sHaveResourcePlaces = false;
    sResourceStripCut = NULL;
}

// (by the thread that made the game ready: under the interface's lock, as the interface reads them)
void EEModUIGameBegins()
{
    if (gUIManager != NULL)
        gUIManager->LockUIForCopyData();
    for (unsigned long i = 0; i < kResourceItemCount; i++)
        sResourceHidden[i] = false;
    sResourceStripCut = NULL;
    for (size_t i = 0; i < sLineControls.size(); i++)
        sLineControls[i].mRaised = false;
    if (gUIManager != NULL)
        gUIManager->UnlockUIForCopyData();
}

// ---- the events
//
// A control holds one event for each of its triggers, a form one for each of its events: the game's own row and a
// mod's would put each other out, and so would two mods'. So each trigger a mod asks for has one event of ours, which
// runs the game's own first (its row then names ours, the game's kept here), then every mod's handler, in the order
// the mods ran. The main game form's open puts the alerts as they are raised (its controls are made anew each time).

struct EEModUIEventGroup {
    bool mIsForm = false;
    double mOwner = 0;                    // the control's id, the form's id
    unsigned long mTrigger = 0;
    unsigned long mGameEvent = 0;         // the game's own event id, 0 for none
    bool mAlerts = false;                 // the main game form's open: the alerts put as raised
    long mCommandGroup = -1;              // a form's open: the place of its "command" group, -1 for none
    bool mLists = false;                  // the main game form's open: the HUD's lists laid out (below)
    std::vector<unsigned long> mHandlers; // places in sHandlers
    std::vector<unsigned long> mSeen;     // a "command" group's, by handler: its mod's count of commands when it last
                                          // ran (or its form last opened)
    unsigned long mTicks = 0;             // a "tick" group's: the count of ticks when it last ran
};
static std::vector<EEModUIEventGroup> sGroups;   // by place: the event id kModUIEventFirst + the place

static EEModUIEventGroup& EEModUIGroupFor(bool inIsForm, double inOwner, unsigned long inTrigger)
{
    for (size_t i = 0; i < sGroups.size(); i++)
        if (sGroups[i].mIsForm == inIsForm && sGroups[i].mOwner == inOwner && sGroups[i].mTrigger == inTrigger)
            return sGroups[i];
    EEModUIEventGroup theGroup;
    theGroup.mIsForm = inIsForm;
    theGroup.mOwner = inOwner;
    theGroup.mTrigger = inTrigger;
    sGroups.push_back(theGroup);
    return sGroups.back();
}

// The id of the control or form a handler's label names
static bool EEModUIOwner(const EEModUIHandler& inHandler, double& outOwner, std::string& outError)
{
    EEModTable* theOwners = gModDatabase.GetTable(inHandler.mIsForm ? "dbuiforms" : "dbuicontrols", outError);
    if (theOwners == NULL)
        return false;
    const long theRow = theOwners->FindRow(inHandler.mTarget);
    if (theRow < 0) {
        outError = std::string("there is no ") + (inHandler.mIsForm ? "form" : "control") + " \"" + inHandler.mTarget
                   + "\"";
        return false;
    }
    return EEModUIGet(theOwners, theRow, inHandler.mIsForm ? "mFormID" : "mID", outOwner, outError);
}

// The group's event row: the game's own row of that owner and trigger, named ours now, or a new one
static bool EEModUIWriteGroup(EEModUIEventGroup& ioGroup, unsigned long inPlace, std::string& outError)
{
    EEModTable* theEvents = gModDatabase.GetTable(ioGroup.mIsForm ? "dbuiformevents" : "dbuicontrolevents", outError);
    if (theEvents == NULL)
        return false;
    const double theOurs = (double)(kModUIEventFirst + (long)inPlace);
    for (long i = 0; i < theEvents->GetRowCount(); i++) {
        double theOwner, theType, theID;
        if (EEModUITryGet(theEvents, i, "mOwnerID", theOwner) && theOwner == ioGroup.mOwner
            && EEModUITryGet(theEvents, i, "mEventType", theType) && (unsigned long)theType == ioGroup.mTrigger
            && EEModUITryGet(theEvents, i, "mEventID", theID) && theID < (double)kModUIEventFirst) {
            ioGroup.mGameEvent = (unsigned long)theID;
            return EEModUISet(theEvents, i, "mEventID", theOurs, outError);
        }
    }
    if (theEvents->GetRowCount() == 0) {
        outError = "the table of events has no row to copy";
        return false;
    }
    const long theRow = theEvents->AddRow(0, -1);
    char theLabel[80];
    snprintf(theLabel, sizeof(theLabel), "mods: event %lu", inPlace);
    return theEvents->Set(theRow, "label", 0, EEModValue(std::string(theLabel)), outError) &&
           EEModUISet(theEvents, theRow, "mEventID", theOurs, outError) &&
           EEModUISet(theEvents, theRow, "mOwnerID", ioGroup.mOwner, outError) &&
           EEModUISet(theEvents, theRow, "mEventType", (double)ioGroup.mTrigger, outError);
}

static bool EEModUIIsEditorName(const std::string& inModID, const std::string& inName);

void EEModUIWriteEvents()
{
    sGroups.clear();
    EEModUIPlaceLines();
    for (unsigned long i = 0; i < sHandlers.size(); i++) {
        const EEModUIHandler& theHandler = sHandlers[i];
        const EEMod* theMod = gModManager.FindActive(theHandler.mModID);
        if (theMod == NULL || !gModDatabase.GetFailure(theHandler.mModID).empty())
            continue;
        // (a handler on a scenario editor's control is put on it as the editor is made: EEModUIMakeEditorKeys)
        if (!theHandler.mIsForm && EEModUIIsEditorName(theHandler.mModID, theHandler.mTarget))
            continue;
        std::string theError;
        double theOwner;
        if (!EEModUIOwner(theHandler, theOwner, theError)) {
            gModManager.Log("%s: ee.ui.on(\"%s\", \"%s\") is left out: %s", theMod->mFolder.c_str(),
                            theHandler.mTarget.c_str(), theHandler.mWhat.c_str(), theError.c_str());
            continue;
        }
        EEModUIGroupFor(theHandler.mIsForm, theOwner, theHandler.mTrigger).mHandlers.push_back(i);
    }
    for (size_t i = 0; i < sLineControls.size(); i++)
        if (sLineControls[i].mLine == kModUIAlert) {
            EEModUIGroupFor(true, (double)kFormMainGame, kUIEventFormOpen).mAlerts = true;
            break;
        }
    // (a mod's handler may hide an item of the HUD's lists: the main game form's open lays them out again)
    if (!sHandlers.empty())
        EEModUIGroupFor(true, (double)kFormMainGame, kUIEventFormOpen).mLists = true;
    // (a form's "command" handlers are set going by its open: its update event is ours from then on)
    for (unsigned long i = 0; i < sGroups.size(); i++)
        if (sGroups[i].mIsForm && sGroups[i].mTrigger == kModUIFormCommand) {
            const double theOwner = sGroups[i].mOwner;
            EEModUIGroupFor(true, theOwner, kUIEventFormOpen).mCommandGroup = (long)i;
        }
    for (unsigned long i = 0; i < sGroups.size(); i++) {
        std::string theError;
        if (sGroups[i].mIsForm && (sGroups[i].mTrigger == kModUIFormCommand || sGroups[i].mTrigger == kModUIFormTick))
            continue;   // (no row: a "command" group its form's open group names, a "tick" group the pass looks for)
        if (!EEModUIWriteGroup(sGroups[i], i, theError)) {
            gModManager.Log("the mods' event %lu (%s %.0f) is left out: %s", i, sGroups[i].mIsForm ? "form" : "control",
                            sGroups[i].mOwner, theError.c_str());
            sGroups[i].mHandlers.clear();
            sGroups[i].mAlerts = false;
            sGroups[i].mCommandGroup = -1;
            sGroups[i].mLists = false;
            continue;
        }
        for (size_t j = 0; j < sGroups[i].mHandlers.size(); j++) {
            const EEModUIHandler& theHandler = sHandlers[sGroups[i].mHandlers[j]];
            const EEMod* theMod = gModManager.FindActive(theHandler.mModID);
            gModManager.Log("%s: ee.ui.on(\"%s\", \"%s\") is in the mods' event %lu%s", theMod->mFolder.c_str(),
                            theHandler.mTarget.c_str(), theHandler.mWhat.c_str(), i,
                            sGroups[i].mGameEvent != 0 ? ", after the game's own" : "");
        }
    }
}

// ---- the screens

// A "command" group's handlers: each sees its mod's count of commands as it is now (its form opens: only the
// commands after are new to it)
static void EEModUISeeCommands(EEModUIEventGroup& ioGroup)
{
    ioGroup.mSeen.clear();
    for (size_t i = 0; i < ioGroup.mHandlers.size(); i++)
        ioGroup.mSeen.push_back(EEModCommandsRun(sHandlers[ioGroup.mHandlers[i]].mModID));
}

// The interface's lock held while in scope, as the game's own events run under it (UIManager::UpdateUI): the graphics
// thread copies the screens for drawing under it (UIManager::CopyData), and a handler changes what it copies
struct EEModUILocked {
    EEModUILocked() { gUIManager->LockUIForCopyData(); }
    ~EEModUILocked() { gUIManager->UnlockUIForCopyData(); }
};

static void EEModUIEndPause();

void EEModUIRunCommandHandlers()
{
    if (gUIManager == NULL)
        return;
    EEModUILocked theLock;
    EEModUIEndPause();
    for (size_t g = 0; g < sGroups.size(); g++) {
        EEModUIEventGroup& theGroup = sGroups[g];
        if (theGroup.mIsForm && theGroup.mTrigger == kModUIFormTick) {
            UIForm* theForm = gUIManager->GetFormByID((unsigned long)theGroup.mOwner);
            const unsigned long theTicks = sTicks;
            if (theForm == NULL || !gUIManager->IsFormOnStack(theForm) || theTicks == theGroup.mTicks)
                continue;
            theGroup.mTicks = theTicks;
            for (size_t i = 0; i < theGroup.mHandlers.size(); i++)
                EEModCallUIHandler(sHandlers[theGroup.mHandlers[i]]);
            continue;
        }
        if (!theGroup.mIsForm || theGroup.mTrigger != kModUIFormCommand
            || theGroup.mSeen.size() != theGroup.mHandlers.size())
            continue;
        UIForm* theForm = gUIManager->GetFormByID((unsigned long)theGroup.mOwner);
        if (theForm == NULL || !gUIManager->IsFormOnStack(theForm))
            continue;
        for (size_t i = 0; i < theGroup.mHandlers.size(); i++) {
            const EEModUIHandler& theHandler = sHandlers[theGroup.mHandlers[i]];
            const unsigned long theRun = EEModCommandsRun(theHandler.mModID);
            if (theRun == theGroup.mSeen[i])
                continue;
            theGroup.mSeen[i] = theRun;
            EEModCallUIHandler(theHandler);
        }
    }
}

// What a control's event gives its handlers beyond its name and word: an art control's area clicked, a slider's value
static EEModUIEventValue EEModUIValueOf(UIEntity* inEntity);

// The mods' event of a trigger: the game's own event first, then the handlers
class EEModUIEvent : public UIEvent {
public:
    EEModUIEvent(unsigned long inPlace, UIEvent* inGame) : mPlace(inPlace), mGame(inGame) {}
    virtual ~EEModUIEvent()
    {
        if (this->mGame != NULL)
            this->mGame->Dereference();
    }
    virtual long InitializeEvent()
    {
        if (this->mGame != NULL)
            this->mGame->Initialize();
        return kErrorOK;
    }
    virtual long UninitializeEvent()
    {
        if (this->mGame != NULL)
            this->mGame->Uninitialize();
        return kErrorOK;
    }
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        long theResult = kErrorOK;
        if (this->mGame != NULL)
            theResult = this->mGame->ProcessEvent(inForm, inEntity);
        if (this->mPlace >= sGroups.size())
            return theResult;
        const EEModUIEventGroup& theGroup = sGroups[this->mPlace];
        if (theGroup.mLists && inForm != NULL) {
            // (the form's pieces as its open laid them out: the places, before anything moves. The main game form's
            // relayout event is this one's: the game sets none on it)
            UIEvent* theRelayout = new EEModUIListRelayoutEvent;
            inForm->SetFormRelayoutEvent(theRelayout);
            theRelayout->Dereference();
            EEModUITakeListPlaces(inForm);
        }
        if (theGroup.mCommandGroup >= 0)
            EEModUISeeCommands(sGroups[(size_t)theGroup.mCommandGroup]);
        if (theGroup.mAlerts)
            for (size_t i = 0; i < sLineControls.size(); i++)
                if (sLineControls[i].mLine == kModUIAlert)
                    EEModUIShowAlert(sLineControls[i]);
        const EEModUIEventValue theValue = theGroup.mIsForm ? EEModUIEventValue() : EEModUIValueOf(inEntity);
        for (size_t i = 0; i < theGroup.mHandlers.size(); i++)
            if (theGroup.mHandlers[i] < sHandlers.size())
                EEModCallUIHandler(sHandlers[theGroup.mHandlers[i]], theValue);
        // (after the handlers: what they asked of the lists while the form opens is laid out here, the form not yet
        // on the stack, where ee.ui.show_item lays it out at once)
        if (theGroup.mLists && inForm != NULL)
            EEModUILayOutLists(inForm);
        return theResult;
    }

    unsigned long mPlace;
    UIEvent* mGame;   // (referenced) the game's own event of the trigger, NULL for none
};

// The group of an id ours took -> its place, -1 for any other id (the game's factories answer those)
static long EEModUIGroupPlace(unsigned long inID)
{
    if (inID < (unsigned long)kModUIEventFirst || inID - (unsigned long)kModUIEventFirst >= sGroups.size())
        return -1;
    return (long)(inID - (unsigned long)kModUIEventFirst);
}

static UIEvent* EEModCreateUIControlEvent(UIForm* inForm, unsigned long inID)
{
    const long thePlace = EEModUIGroupPlace(inID);
    if (thePlace < 0)
        return NULL;
    const unsigned long theGame = sGroups[thePlace].mGameEvent;
    return new EEModUIEvent((unsigned long)thePlace,
                            theGame != 0 ? inForm->GetManager()->CreateControlEvent(inForm, theGame) : NULL);
}

static UIEvent* EEModCreateUIFormEvent(UIManager* inManager, unsigned long inID)
{
    const long thePlace = EEModUIGroupPlace(inID);
    if (thePlace < 0)
        return NULL;
    const unsigned long theGame = sGroups[thePlace].mGameEvent;
    return new EEModUIEvent((unsigned long)thePlace, theGame != 0 ? inManager->CreateFormEvent(theGame) : NULL);
}

void EEModUIRegisterFactories(UIManager* inManager)
{
    inManager->RegisterControlEventCallback(EEModCreateUIControlEvent);
    inManager->RegisterFormEventCallback(EEModCreateUIFormEvent);
}

static UIForm* EEModUIFindForm(const std::string& inForm, std::string& outError)
{
    EEModTable* theForms = gModDatabase.GetTable("dbuiforms", outError);
    if (theForms == NULL)
        return NULL;
    const long theRow = theForms->FindRow(inForm);
    double theID;
    if (theRow < 0 || !EEModUIGet(theForms, theRow, "mFormID", theID, outError)) {
        if (outError.empty())
            outError = "there is no form \"" + inForm + "\"";
        return NULL;
    }
    UIForm* theForm = gUIManager != NULL ? gUIManager->GetFormByID((unsigned long)theID) : NULL;
    if (theForm == NULL)
        outError = "the form \"" + inForm + "\" was not made (the interface had not started)";
    return theForm;
}

static bool EEModUIFindEditorControl(const std::string& inControl, UIControl*& outControl);

// The control the label inControl names, when its form is open (outControl NULL, no error, when it is not); its row's
// font for a text. A name of the scenario editor's (a role name, a mod's control there) is its control while it is open
static bool EEModUIFindControl(const std::string& inControl, UIControl*& outControl, long& outFont,
                               std::string& outError);
static bool EEModUIFindControl(const std::string& inControl, UIControl*& outControl, std::string& outError)
{
    long theFont;
    return EEModUIFindControl(inControl, outControl, theFont, outError);
}
static bool EEModUIFindControl(const std::string& inControl, UIControl*& outControl, long& outFont,
                               std::string& outError)
{
    outControl = NULL;
    // (a name of the scenario editor's: its control while the editor is open)
    outFont = -1;
    if (EEModUIFindEditorControl(inControl, outControl))
        return true;
    EEModTable* theControls = gModDatabase.GetTable("dbuicontrols", outError);
    if (theControls == NULL)
        return false;
    const long theRow = theControls->FindRow(inControl);
    double theFormID, thePlace, theFont;
    if (theRow < 0 || !EEModUIGet(theControls, theRow, "mFormID", theFormID, outError)
        || !EEModUIGet(theControls, theRow, "mFormIndex", thePlace, outError)
        || !EEModUIGet(theControls, theRow, "mFontTableIndex", theFont, outError)) {
        if (outError.empty())
            outError = "there is no control \"" + inControl + "\"";
        return false;
    }
    outFont = (long)theFont;
    UIForm* theForm = gUIManager != NULL ? gUIManager->GetFormByID((unsigned long)theFormID) : NULL;
    if (theForm != NULL && thePlace >= 0 && (unsigned long)thePlace < theForm->GetControlCount())
        outControl = theForm->GetControl((unsigned long)thePlace);
    return true;
}

// The form a mod opened with the game paused for it (EEModUIOpen's inPause), while the pause is its: NULL for none
static UIForm* sPausingForm = NULL;

// The game goes on when the form that paused it is no longer open (closed by its mod, by the game, by a new game)
static void EEModUIEndPause()
{
    if (sPausingForm == NULL || gUIManager->IsFormOnStack(sPausingForm))
        return;
    sPausingForm = NULL;
    gWorld.UnpauseGame();
}

bool EEModUIOpen(const std::string& inForm, bool inPause, std::string& outError)
{
    UIForm* theForm = EEModUIFindForm(inForm, outError);
    if (theForm == NULL)
        return false;
    if (!gUIManager->IsFormOnStack(theForm)) {
        // as the civilization builder: the pause is the form's only when the game was not paused already
        if (inPause && sPausingForm == NULL && gWorld.PauseGame() == 0)
            sPausingForm = theForm;
        gUserInterface->SwitchToForm(theForm);
    }
    return true;
}

bool EEModUIClose(const std::string& inForm, std::string& outError)
{
    UIForm* theForm = EEModUIFindForm(inForm, outError);
    if (theForm == NULL)
        return false;
    if (gUIManager->GetCurrentForm() != theForm)
        return false;
    gUIManager->Pop();
    EEModUIEndPause();
    return true;
}

bool EEModUIFormat(const std::string& inKey, const std::vector<std::string>& inValues, std::string& outText,
                   std::string& outError)
{
    const long theID = EEModFindString(inKey);
    UWideString theString;
    if (theID < 0 || gResource->GetString(theID, theString) != kErrorOK || (const char*)theString == NULL) {
        outError = "no string has the key \"" + inKey + "\" (a mod gives one in its Strings\\0409.txt, or ee.text)";
        return false;
    }
    const std::string theTemplate = EEModScriptText(theString);
    outText.clear();
    for (size_t i = 0; i < theTemplate.size(); i++) {
        // {n}: the value of place n, when there is one
        if (theTemplate[i] == '{') {
            size_t theEnd = i + 1;
            unsigned long thePlace = 0;
            while (theEnd < theTemplate.size() && theTemplate[theEnd] >= '0' && theTemplate[theEnd] <= '9'
                   && thePlace <= inValues.size())
                thePlace = thePlace * 10 + (unsigned long)(theTemplate[theEnd++] - '0');
            if (theEnd > i + 1 && theEnd < theTemplate.size() && theTemplate[theEnd] == '}' && thePlace >= 1
                && thePlace <= inValues.size()) {
                outText += inValues[thePlace - 1];
                i = theEnd;
                continue;
            }
        }
        outText += theTemplate[i];
    }
    return true;
}

bool EEModUISetText(const std::string& inControl, const std::string& inText, std::string& outError)
{
    UIControl* theControl;
    long theFont;
    if (!EEModUIFindControl(inControl, theControl, theFont, outError) || theControl == NULL)
        return false;
    // (the game's text is its code page's: EEModGameText)
    UWideString theText(inText.empty() ? " " : EEModGameText(inText).c_str());
    // (a check box's and a radio button's text is their label's: UIButton::SetText is not virtual)
    if (UICheckBox* theBox = dynamic_cast<UICheckBox*>(theControl)) {
        UITextLabel* theLabel = theBox->GetTextLabel();
        GEFont* theGEFont = theLabel != NULL && theLabel->GetGEText() != NULL ? theLabel->GetGEText()->GetFont() : NULL;
        if (theGEFont == NULL && theFont >= 0)
            theGEFont = gUIManager->GetFont((unsigned long)theFont);
        theBox->SetText(theText, theGEFont);
        return true;
    }
    if (UIRadioButton* theRadio = dynamic_cast<UIRadioButton*>(theControl)) {
        UITextLabel* theLabel = theRadio->GetTextLabel();
        GEFont* theGEFont = theLabel != NULL && theLabel->GetGEText() != NULL ? theLabel->GetGEText()->GetFont() : NULL;
        if (theGEFont == NULL && theFont >= 0)
            theGEFont = gUIManager->GetFont((unsigned long)theFont);
        theRadio->SetText(theText, theGEFont);
        return true;
    }
    if (UIButton* theButton = dynamic_cast<UIButton*>(theControl)) {
        GEFont* theGEFont = theButton->GetGEText() != NULL ? theButton->GetGEText()->GetFont() : NULL;
        if (theGEFont == NULL && theFont >= 0)
            theGEFont = gUIManager->GetFont((unsigned long)theFont);
        theButton->SetText(theText, theGEFont);
        return true;
    }
    if (UITextLabel* theLabel = dynamic_cast<UITextLabel*>(theControl)) {
        theLabel->SetText(theText);
        return true;
    }
    // (an edit box's text: the scenario editor's own boxes and a mod's there)
    if (UIEditBox* theBox = dynamic_cast<UIEditBox*>(theControl)) {
        theBox->SetText(inText.empty() ? UWideString("") : theText);
        return true;
    }
    outError = "the control \"" + inControl + "\" shows no text (a label's, a button's or an edit box's)";
    return false;
}

bool EEModUIShow(const std::string& inControl, bool inShown, std::string& outError)
{
    UIControl* theControl;
    if (!EEModUIFindControl(inControl, theControl, outError) || theControl == NULL)
        return false;
    theControl->SetDisplayMode(inShown ? kDisplayModeShown : kDisplayModeHidden);
    return true;
}

bool EEModUIBlink(const std::string& inControl, bool inBlinking, std::string& outError)
{
    UIControl* theControl;
    if (!EEModUIFindControl(inControl, theControl, outError) || theControl == NULL)
        return false;
    UIBlinkingButton* theButton = dynamic_cast<UIBlinkingButton*>(theControl);
    if (theButton == NULL) {
        outError = "the control \"" + inControl + "\" is not a blinking button";
        return false;
    }
    theButton->SetIsBlinking(inBlinking);
    return true;
}

bool EEModUIGroup(const std::string& inForm, long inGroup, bool inOn, std::string& outError)
{
    UIForm* theForm = EEModUIFindForm(inForm, outError);
    if (theForm == NULL)
        return false;
    if (inGroup < 0 || (unsigned long)inGroup >= theForm->GetControlGroupCount()) {
        outError = "the form \"" + inForm + "\" has groups 0 to "
            + std::to_string((long)theForm->GetControlGroupCount() - 1) + " (its control_group_count)";
        return false;
    }
    UIEntityGroup* theGroup = theForm->GetEntityGroup((unsigned long)inGroup);
    if (inOn == theGroup->GetIsEnabled())
        return true;
    if (inOn)
        theGroup->Enable();
    else
        theGroup->Disable();
    // (Enable redraws a group's buttons alone, and a control shown while its group was off was never drawn: the
    // form's controls are drawn again, all of them)
    if (gUIManager->IsFormOnStack(theForm))
        theForm->SetAllControlsDirty();
    return true;
}

// A game button's picture held for the mods (ee.ui.picture, an art layer's): loaded the first time a mod shows it, on
// the interface's thread, and kept loaded while the game runs (the game loads a button with the player's units,
// EEPlayer: one no player has would be unloaded under the picture) -> false when it did not load (asked again next time)
static bool EEModUIHoldButton(long inButton)
{
    static std::set<long> sHeld;
    EEButtonObject* theButton = inButton >= 0 ? EEButtonObject::Get((unsigned long)inButton) : NULL;
    if (theButton == NULL)
        return false;
    if (sHeld.count(inButton) == 0 && theButton->Acquire() == 0 && theButton->GetTexture() != NULL)
        sHeld.insert(inButton);
    return theButton->GetTexture() != NULL;
}

bool EEModUIPicture(const std::string& inControl, long inButton, std::string& outError)
{
    UIControl* theControl;
    if (!EEModUIFindControl(inControl, theControl, outError) || theControl == NULL)
        return false;
    UIBitmap* theImage = dynamic_cast<UIBitmap*>(theControl);
    if (theImage == NULL) {
        outError = "the control \"" + inControl + "\" is not an image (control_type 0)";
        return false;
    }
    EEButtonObject* theButton = inButton >= 0 ? EEButtonObject::Get((unsigned long)inButton) : NULL;
    if (theButton == NULL) {
        outError = "there is no button " + std::to_string(inButton);
        return false;
    }
    if (!EEModUIHoldButton(inButton)) {
        outError = "the picture of button " + std::to_string(inButton) + " did not load";
        return false;
    }
    GEBitmap* theBitmap = new GEBitmap;
    theButton->SetFaceBitmap(theBitmap, theImage->GetRectangle(), gScreenIndex);   // (the game's cut of the cell)
    theImage->SetBitmap(theBitmap);
    theBitmap->Dereference();
    return true;
}

static void EEModUIShowAlert(const EEModUILineControl& inAlert)
{
    UIControl* theControl;
    std::string theError;
    if (!EEModUIFindControl(inAlert.mName, theControl, theError) || theControl == NULL)
        return;
    UIBlinkingButton* theButton = dynamic_cast<UIBlinkingButton*>(theControl);
    if (theButton == NULL)
        return;
    // as the game raises its own (EESetCivBuilderButtonBlinking): shown and blinking, or hidden
    theButton->SetDisplayMode(inAlert.mRaised ? kDisplayModeShown : kDisplayModeHidden);
    theButton->SetIsBlinking(inAlert.mRaised);
}

bool EEModUIRaise(const std::string& inAlert, bool inRaised, std::string& outError)
{
    for (size_t i = 0; i < sLineControls.size(); i++)
        if (sLineControls[i].mName == inAlert && sLineControls[i].mLine == kModUIAlert) {
            sLineControls[i].mRaised = inRaised;
            EEModUIShowAlert(sLineControls[i]);
            return true;
        }
    outError = "there is no alert \"" + inAlert + "\" (ee.ui.alert makes one)";
    return false;
}

long EEModUIWatchingPlayer()
{
    EEPlayer* thePlayer = gWorld.GetNumPlayers() == 0 ? NULL : gWorld.GetCurrentPlayer();
    return thePlayer != NULL ? (long)thePlayer->GetPlayerID() : -1;
}

// ---- art: a control a mod draws from pieces of textures (include/ee/EEModUI.h)

struct EEModUIArtDefine {
    long mID;                               // the control's id
    EEModUIArtOptions mOptions;
    std::vector<EEModUIArtLayer> mLayers;
};
static std::vector<EEModUIArtDefine> sArtDefines;

void EEModUISetArtDefine(const std::string& inControl, const EEModUIArtOptions& inOptions,
                         const std::vector<EEModUIArtLayer>& inLayers)
{
    std::string theError;
    EEModTable* theControls = gModDatabase.GetTable("dbuicontrols", theError);
    const long theRow = theControls != NULL ? theControls->FindRow(inControl) : -1;
    double theID;
    if (theRow < 0 || !EEModUIGet(theControls, theRow, "mID", theID, theError))
        return;
    EEModUIArtDefine theDefine;
    theDefine.mID = (long)theID;
    theDefine.mOptions = inOptions;
    theDefine.mLayers = inLayers;
    for (size_t i = 0; i < sArtDefines.size(); i++)
        if (sArtDefines[i].mID == theDefine.mID) {
            sArtDefines[i] = theDefine;
            return;
        }
    sArtDefines.push_back(theDefine);
}

static void EEModUIClearArt()
{
    sArtDefines.clear();
}

// The control: an image control with no bitmap of its own, which draws a bitmap or a text for each of its layers. Its
// layers are the interface's (changed by the handlers); a layer changed is made anew (a bitmap, a text) the next time
// the control is copied for drawing (CopyData), every layer when the control moved or scrolled, and the draw takes
// what was made then, as an image control takes its one bitmap
class EEModUIArt : public UIBitmap {
public:
    EEModUIArt(unsigned long inID, const GERectangle& inRectangle, UIForm* inForm, unsigned long inIndex,
               const EEModUIArtOptions& inOptions, const std::vector<EEModUIArtLayer>& inLayers, GEFont* inFont)
        : UIBitmap(inID, NULL, inRectangle, inForm, inIndex), mOptions(inOptions), mFont(inFont)
    {
        this->mTint[0] = this->mTint[1] = this->mTint[2] = 1.0f;
        this->mTintSaturation = 1.0f;
        this->mScroll[0] = this->mScroll[1] = 0.0f;
        this->mLayers = inLayers;   // (not SetLayers: it marks the control dirty, which its form cannot yet)
        this->mBuilt.resize(inLayers.size());
        this->Load(inLayers);
    }
    virtual ~EEModUIArt()
    {
        for (size_t i = 0; i < this->mBuilt.size(); i++)
            EEModUIArt::Release(this->mBuilt[i]);
        EEModUIArt::Release(this->mCopied);
        for (size_t i = 0; i < this->mCopiedTexts.size(); i++)
            delete this->mCopiedTexts[i];
        for (size_t i = 0; i < this->mTextures.size(); i++)
            if (this->mTextures[i].second)
                this->mTextures[i].second->Dereference();
        if (this->mFont)
            this->mFont->Dereference();
    }
    // The layers replaced: all of them, or inPart's alone (the new ones where its first was, else after the rest)
    void SetLayers(const std::vector<EEModUIArtLayer>& inLayers, const std::string& inPart)
    {
        size_t thePlace = 0;
        if (inPart.empty()) {
            for (size_t i = 0; i < this->mBuilt.size(); i++)
                EEModUIArt::Release(this->mBuilt[i]);
            this->mLayers.clear();
            this->mBuilt.clear();
        } else {
            thePlace = this->mLayers.size();
            for (size_t i = this->mLayers.size(); i-- > 0;)
                if (this->mLayers[i].mPart == inPart) {
                    EEModUIArt::Release(this->mBuilt[i]);
                    this->mLayers.erase(this->mLayers.begin() + i);
                    this->mBuilt.erase(this->mBuilt.begin() + i);
                    thePlace = i;
                }
        }
        std::vector<EEModUIArtLayer> theLayers = inLayers;
        for (size_t i = 0; i < theLayers.size() && !inPart.empty(); i++)
            theLayers[i].mPart = inPart;
        this->mLayers.insert(this->mLayers.begin() + thePlace, theLayers.begin(), theLayers.end());
        this->mBuilt.insert(this->mBuilt.begin() + thePlace, theLayers.size(), Built());
        this->Load(theLayers);
        this->SetDirty(true);
    }
    // Its layers of that name (in the part inPart, or empty: in any) filled -> false when it has none
    bool Fill(const std::string& inLayer, const std::string& inPart, float inFill)
    {
        bool theFound = false;
        for (size_t i = 0; i < this->mLayers.size(); i++)
            if (this->mLayers[i].mName == inLayer && (inPart.empty() || this->mLayers[i].mPart == inPart)) {
                if (this->mLayers[i].mFill != inFill) {
                    this->mLayers[i].mFill = inFill;
                    this->mBuilt[i].mIsDirty = true;
                    this->SetDirty(true);
                }
                theFound = true;
            }
        return theFound;
    }
    void Tint(const float inColor[3], float inSaturation)
    {
        memcpy(this->mTint, inColor, sizeof(this->mTint));
        this->mTintSaturation = inSaturation;
        this->AllChanged();
    }
    void Scroll(float inX, float inY)
    {
        if (inX == this->mScroll[0] && inY == this->mScroll[1])
            return;
        this->mScroll[0] = inX;
        this->mScroll[1] = inY;
        this->AllChanged();
    }
    // Its size in its layers' units
    void GetSize(float& outWidth, float& outHeight) const
    {
        const float theScale = this->GetUnit();
        outWidth = this->GetRectangle().GetWidth() / theScale;
        outHeight = this->GetRectangle().GetHeight() / theScale;
    }
    const std::string& GetClicked() const { return this->mClicked; }

    virtual long CopyData()
    {
        long theResult = UIControl::CopyData();
        const GERectangle& theRectangle = this->GetRectangle();
        if (theRectangle.GetLeft() != this->mBuiltAt.GetLeft() || theRectangle.GetTop() != this->mBuiltAt.GetTop()
            || theRectangle.GetWidth() != this->mBuiltAt.GetWidth()
            || theRectangle.GetHeight() != this->mBuiltAt.GetHeight()) {
            for (size_t i = 0; i < this->mBuilt.size(); i++)
                this->mBuilt[i].mIsDirty = true;
            this->mBuiltAt = theRectangle;
        }
        EEModUIArt::Release(this->mCopied);
        size_t theTexts = 0;
        for (size_t i = 0; i < this->mLayers.size(); i++) {
            Built& theBuilt = this->mBuilt[i];
            if (theBuilt.mIsDirty) {
                EEModUIArt::Release(theBuilt);
                this->Build(this->mLayers[i], theBuilt);
                theBuilt.mIsDirty = false;
            }
            if (theBuilt.mBitmap) {
                theBuilt.mBitmap->Reference();
                this->mCopied.push_back(theBuilt.mBitmap);
            }
            if (theBuilt.mText) {
                if (theTexts == this->mCopiedTexts.size())
                    this->mCopiedTexts.push_back(new GEText(this->mFont));
                *this->mCopiedTexts[theTexts++] = *theBuilt.mText;
            }
        }
        this->mCopiedTextCount = theTexts;
        return theResult;
    }
    virtual long DrawPolygons()
    {
        long theResult = UIControl::DrawPolygons();
        for (size_t i = 0; i < this->mCopied.size(); i++)
            theResult = this->GetRasterizer()->Draw(this->mCopied[i], this->GetScreenIndex());
        return theResult;
    }
    virtual long DrawTextA()
    {
        long theResult = UIControl::DrawTextA();
        for (size_t i = 0; i < this->mCopiedTextCount; i++)
            this->GetForm()->DrawClippedText(this->mCopiedDrawRectangle, this->mCopiedTexts[i], this);
        return theResult;
    }
    // The pointer on its areas: the one it is over (its tip), the one pressed, the one clicked (pressed and let go on).
    // (The pointer's place is the form's, GetMouseLocation, as its other events have it)
    virtual long MouseMove(const GE2DPoint& /*inLocation*/)
    {
        const std::string theOver = this->AreaAt(this->GetMouseLocation());
        if (theOver != this->mOver) {
            this->mOver = theOver;
            if (this->GetForm()->GetMouseOverControl() == this)
                this->GetForm()->RefreshMouseOverControl();
        }
        return kErrorOK;
    }
    virtual long MouseLButtonDown()
    {
        this->mPressed = this->AreaAt(this->GetMouseLocation());
        this->mIsPressed = true;
        return kErrorOK;
    }
    // A click: let go on what it was pressed on, an area or the control outside them ("" then)
    virtual long MouseLButtonUp()
    {
        const std::string theArea = this->AreaAt(this->GetMouseLocation());
        const bool theClicked = this->mIsPressed && theArea == this->mPressed && this->IsOver(this->GetMouseLocation());
        this->mPressed.clear();
        this->mIsPressed = false;
        if (theClicked) {
            this->mClicked = theArea;
            this->FireTriggerEvent(kControlTriggerButtonUp);
        }
        return kErrorOK;
    }
    virtual bool GetHelpString(UWideString& outString) const
    {
        const std::string theArea = this->AreaAt(this->GetMouseLocation());
        for (size_t i = this->mLayers.size(); i-- > 0 && !theArea.empty();)
            if (this->mLayers[i].mArea == theArea && !this->mLayers[i].mTip.empty()) {
                outString = UWideString(EEModGameText(this->mLayers[i].mTip).c_str());
                return true;
            }
        return false;
    }
    // The wheel moves the slider its option names, a page a turn (forward: toward its least), as a drag does
    virtual long MouseWheelTurned(long inDelta)
    {
        UIControl* theControl;
        std::string theError;
        if (this->mOptions.mWheel.empty()
            || !EEModUIFindControl(this->mOptions.mWheel, theControl, theError) || theControl == NULL)
            return kErrorFailed;
        UISlider* theSlider = dynamic_cast<UISlider*>(theControl);
        if (theSlider == NULL)
            return kErrorFailed;
        const long theStep = (std::max)(1L, (long)theSlider->GetPageSize());
        const long theValue = theSlider->GetCurrentRangeValue();
        theSlider->SetCurrentRangeValue(theValue + inDelta * theStep);
        if (theSlider->GetCurrentRangeValue() != theValue) {
            theSlider->SetDirty(true);
            theSlider->FireTriggerEvent(kControlTriggerRangeChanged);
        }
        return kErrorOK;
    }

private:
    struct Built {
        GEBitmap* mBitmap = NULL;
        GEText* mText = NULL;
        bool mIsDirty = true;
    };
    static void Release(std::vector<GEBitmap*>& ioBitmaps)
    {
        for (size_t i = 0; i < ioBitmaps.size(); i++)
            ioBitmaps[i]->Dereference();
        ioBitmaps.clear();
    }
    static void Release(Built& ioBuilt)
    {
        if (ioBuilt.mBitmap)
            ioBuilt.mBitmap->Dereference();
        delete ioBuilt.mText;
        ioBuilt.mBitmap = NULL;
        ioBuilt.mText = NULL;
        ioBuilt.mIsDirty = true;
    }
    void AllChanged()
    {
        for (size_t i = 0; i < this->mBuilt.size(); i++)
            this->mBuilt[i].mIsDirty = true;
        this->SetDirty(true);
    }
    // Screen pixels to a unit of its layers
    float GetUnit() const
    {
        return this->mOptions.mIsPixels ? 1.0f : UIAnchor::GetScale(this->GetForm());
    }
    // A place of inWidth x inHeight at inAt in the screen's pixels, its edges on whole pixels (so pieces laid edge to
    // edge still meet): left, top, right, bottom
    void Place(const float inAt[2], float inWidth, float inHeight, float outPlace[4]) const
    {
        const GERectangle& theRectangle = this->GetRectangle();
        const float theUnit = this->GetUnit();
        const float theX = inAt[0] - this->mScroll[0];
        const float theY = inAt[1] - this->mScroll[1];
        outPlace[0] = floorf(theRectangle.GetLeft() + theX * theUnit + 0.5f);
        outPlace[1] = floorf(theRectangle.GetTop() + theY * theUnit + 0.5f);
        outPlace[2] = floorf(theRectangle.GetLeft() + (theX + inWidth) * theUnit + 0.5f);
        outPlace[3] = floorf(theRectangle.GetTop() + (theY + inHeight) * theUnit + 0.5f);
    }
    // Whether the point is on the control
    bool IsOver(const GE2DPoint& inPoint) const
    {
        const GERectangle& theRectangle = this->GetRectangle();
        return inPoint.GetX() >= theRectangle.GetLeft() && inPoint.GetX() < theRectangle.GetRight()
               && inPoint.GetY() >= theRectangle.GetTop() && inPoint.GetY() < theRectangle.GetBottom();
    }
    // The area under the point, the last laid over it ("" none); only what of an area is inside the control
    std::string AreaAt(const GE2DPoint& inPoint) const
    {
        if (!this->IsOver(inPoint))
            return std::string();
        for (size_t i = this->mLayers.size(); i-- > 0;) {
            const EEModUIArtLayer& theLayer = this->mLayers[i];
            if (theLayer.mArea.empty())
                continue;
            float thePlace[4];
            this->Place(theLayer.mAt, (std::max)(0.0f, theLayer.mSize[0]), (std::max)(0.0f, theLayer.mSize[1]),
                        thePlace);
            if (inPoint.GetX() >= thePlace[0] && inPoint.GetX() < thePlace[2] && inPoint.GetY() >= thePlace[1]
                && inPoint.GetY() < thePlace[3])
                return theLayer.mArea;
        }
        return std::string();
    }
    // The layers' textures and pictures loaded (by the interface's thread, as its layers are set: CopyData, under the
    // interface's lock on the graphics thread, only finds them)
    void Load(const std::vector<EEModUIArtLayer>& inLayers)
    {
        for (size_t i = 0; i < inLayers.size(); i++) {
            if (inLayers[i].mButton >= 0)
                EEModUIHoldButton(inLayers[i].mButton);
            else if (!inLayers[i].mTexture.empty())
                this->LoadTexture(inLayers[i].mTexture);
        }
    }
    // A texture loaded already (Load) -> NULL when it did not load
    GETexture* FindTexture(const std::string& inName) const
    {
        for (size_t i = 0; i < this->mTextures.size(); i++)
            if (this->mTextures[i].first == inName)
                return this->mTextures[i].second;
        return NULL;
    }
    // A texture as the image controls load theirs (UIControlsTable::CreateBitmap), each loaded once and referenced
    GETexture* LoadTexture(const std::string& inName)
    {
        for (size_t i = 0; i < this->mTextures.size(); i++)
            if (this->mTextures[i].first == inName)
                return this->mTextures[i].second;
        GETextureDescription theDescription;
        theDescription.mIs3DRenderable = false;
        theDescription.mIsTransparencyEnabled = false;
        theDescription.mNumMipLevelsToDrop = 0;
        theDescription.mSurfaceVolatility = 1;
        theDescription.mFrameFormat = 0;
        theDescription.mHasAlpha = true;
        theDescription.mCreateMIPMaps = true;
        UIManager* theManager = this->GetForm()->GetManager();
        theDescription.mPixelDepth = theManager->GetUITextureBitDepth();
        GETexture* theTexture = theManager->GetRasterizer()->GetTextureManager(theManager->GetScreen())->LoadTexture(
            UString(inName.c_str()), theDescription);
        if (theTexture) {
            theTexture->SetStageAlphaMode(kStageOpModulate, -1);
            theTexture->SetStageColorMode(kStageOpModulate, -1);
            theTexture->SetStageMinFilterMode(1, -1);
            theTexture->SetStageMagFilterMode(1, -1);
            theTexture->SetStageMipFilterMode(kMipFilterPoint, -1);
            theTexture->SetStageMipMapBias(-0.75f, -1);
            theTexture->SetStageTextureAddressingMode(kAddressingClamp, -1);
            // held while the control is: the manager lets a texture go with the last reference outside it, which
            // the layers' bitmaps give up each time they are made anew
            theTexture->Reference();
        }
        this->mTextures.push_back(std::make_pair(inName, theTexture));
        return theTexture;
    }
    // A layer made: a text, at its place in its colour; or a bitmap, its texture coordinates its rectangle's (the part
    // filled: the rectangle's right end), at its place, what of it is outside the control cut away (a round one keeps
    // its whole ellipse), in its colour and tone. Nothing for an area, or for a layer wholly outside
    void Build(const EEModUIArtLayer& inLayer, Built& outBuilt)
    {
        const GERectangle& theRectangle = this->GetRectangle();
        if (!inLayer.mArea.empty())
            return;
        if (!inLayer.mText.empty()) {
            if (this->mFont == NULL)
                return;
            GEText* theText = new GEText(this->mFont);
            theText->SetText(UWideString(EEModGameText(inLayer.mText).c_str()));
            theText->SetFgColor(GEColor(inLayer.mColor[0] * this->mTint[0], inLayer.mColor[1] * this->mTint[1],
                                        inLayer.mColor[2] * this->mTint[2]));
            theText->SetIsTransparent(true);
            float thePlace[4];
            this->Place(inLayer.mAt, theText->GetTextExtent().GetWidth() / this->GetUnit(),
                        theText->GetTextExtent().GetHeight() / this->GetUnit(), thePlace);
            theText->SetLocation(thePlace[0], thePlace[1]);
            if (thePlace[2] <= theRectangle.GetLeft() || thePlace[0] >= theRectangle.GetRight()
                || thePlace[3] <= theRectangle.GetTop() || thePlace[1] >= theRectangle.GetBottom()) {
                delete theText;
                return;
            }
            outBuilt.mText = theText;
            return;
        }
        const float theFill = (std::max)(0.0f, (std::min)(1.0f, inLayer.mFill));
        if (theFill <= 0.0f)
            return;
        const unsigned long theScreen = this->GetForm()->GetManager()->GetScreen();
        float theWidth = inLayer.mSize[0] >= 0.0f ? inLayer.mSize[0] : fabsf(inLayer.mRect[2] - inLayer.mRect[0]);
        const float theHeight = inLayer.mSize[1] >= 0.0f ? inLayer.mSize[1] : fabsf(inLayer.mRect[3] - inLayer.mRect[1]);
        theWidth *= theFill;
        float thePlace[4];
        this->Place(inLayer.mAt, theWidth, theHeight, thePlace);
        const float theCut[4] = {(std::max)(thePlace[0], theRectangle.GetLeft()),
                                 (std::max)(thePlace[1], theRectangle.GetTop()),
                                 (std::min)(thePlace[2], theRectangle.GetRight()),
                                 (std::min)(thePlace[3], theRectangle.GetBottom())};
        if (thePlace[2] <= thePlace[0] || thePlace[3] <= thePlace[1] || theCut[2] <= theCut[0] || theCut[3] <= theCut[1])
            return;
        GEBitmap* theBitmap = new GEBitmap;
        float theUV[4];   // the texture coordinates of the place's left, top, right and bottom
        if (inLayer.mButton >= 0) {
            // the button's picture (held by Load), its whole cell as the game cuts it (EEButtonObject::SetFaceBitmap)
            EEButtonObject* theButton = EEButtonObject::Get((unsigned long)inLayer.mButton);
            if (theButton == NULL || theButton->GetTexture() == NULL) {
                theBitmap->Dereference();
                return;
            }
            theButton->SetFaceBitmap(theBitmap, theRectangle, theScreen);
            GETextureCoordinate theCorners[4];   // in the bitmap's order: top left, top right, bottom left, bottom right
            theBitmap->GetTextureCoordinatesPerVertex(theCorners[0], theCorners[1], theCorners[2], theCorners[3]);
            theUV[0] = theCorners[0].GetU();   // the top left's, the bottom right's
            theUV[1] = theCorners[0].GetV();
            theUV[2] = theCorners[3].GetU();
            theUV[3] = theCorners[3].GetV();
        } else {
            GETexture* theTexture = this->FindTexture(inLayer.mTexture);
            if (theTexture == NULL) {
                theBitmap->Dereference();
                return;
            }
            theBitmap->SetTexture(theTexture, theScreen);
            const float theTextureWidth = (float)(theTexture->GetWidth() << theTexture->GetNumMipLevelsToDrop());
            const float theTextureHeight = (float)(theTexture->GetHeight() << theTexture->GetNumMipLevelsToDrop());
            theUV[0] = inLayer.mRect[0] / theTextureWidth;
            theUV[1] = inLayer.mRect[1] / theTextureHeight;
            theUV[2] = inLayer.mRect[2] / theTextureWidth;
            theUV[3] = inLayer.mRect[3] / theTextureHeight;
        }
        theUV[0] = theUV[2] - (theUV[2] - theUV[0]) * theFill;   // the art's right end at the fill's edge
        const float theRound[4] = {(std::min)(theUV[0], theUV[2]), (std::min)(theUV[1], theUV[3]),
                                   (std::max)(theUV[0], theUV[2]), (std::max)(theUV[1], theUV[3])};
        float theCutUV[4];
        for (int i = 0; i < 4; i++) {
            const int theAxis = i & 1;
            const float theAt = (theCut[i] - thePlace[theAxis]) / (thePlace[theAxis + 2] - thePlace[theAxis]);
            theCutUV[i] = theUV[theAxis] + (theUV[theAxis + 2] - theUV[theAxis]) * theAt;
        }
        GETextureCoordinate theTopLeft(theCutUV[0], theCutUV[1]);
        GETextureCoordinate theTopRight(theCutUV[2], theCutUV[1]);
        GETextureCoordinate theBottomLeft(theCutUV[0], theCutUV[3]);
        GETextureCoordinate theBottomRight(theCutUV[2], theCutUV[3]);
        // (the corners in the bitmap's order, as EEButtonObject::SetFaceBitmap gives them)
        theBitmap->SetTextureCoordinates(theTopLeft, theTopRight, theBottomLeft, theBottomRight);
        theBitmap->SetXYScale(1.0f, 1.0f);
        theBitmap->SetXYScale((theCut[2] - theCut[0]) / theBitmap->GetWidth(),
                              (theCut[3] - theCut[1]) / theBitmap->GetHeight());
        theBitmap->SetLocation(GE2DPoint(theCut[0], theCut[1]));
        theBitmap->SetColor(GEColor(inLayer.mColor[0] * this->mTint[0], inLayer.mColor[1] * this->mTint[1],
                                    inLayer.mColor[2] * this->mTint[2]));
        theBitmap->SetOpacity(inLayer.mOpacity);
        theBitmap->SetSaturation(inLayer.mSaturation * this->mTintSaturation);
        theBitmap->SetIsRound(inLayer.mIsRound, theRound);
        outBuilt.mBitmap = theBitmap;
    }

    EEModUIArtOptions mOptions;
    std::vector<EEModUIArtLayer> mLayers;
    std::vector<Built> mBuilt;              // each layer's bitmap or text, by its place in mLayers
    GEFont* mFont;                          // its texts' (referenced), NULL: it shows none
    float mTint[3];
    float mTintSaturation;
    float mScroll[2];
    GERectangle mBuiltAt;
    std::vector<std::pair<std::string, GETexture*> > mTextures;   // loaded, each referenced
    std::vector<GEBitmap*> mCopied;         // the layers' bitmaps as of the last CopyData (the draw's)
    std::vector<GEText*> mCopiedTexts;      // its texts as of then, the first mCopiedTextCount of them
    size_t mCopiedTextCount = 0;
    std::string mOver;                      // the area under the pointer
    std::string mPressed;                   // the area the left button went down on
    bool mIsPressed = false;                // the left button went down on it
    std::string mClicked;                   // the area last clicked ("" the control outside them)
};

static EEModUIEventValue EEModUIValueOf(UIEntity* inEntity)
{
    EEModUIEventValue theValue;
    if (EEModUIArt* theArt = dynamic_cast<EEModUIArt*>(inEntity)) {
        theValue.mKind = theArt->GetClicked().empty() ? EEModUIEventValue::kNone : EEModUIEventValue::kText;
        theValue.mText = theArt->GetClicked();
    } else if (UISlider* theSlider = dynamic_cast<UISlider*>(inEntity)) {
        theValue.mKind = EEModUIEventValue::kWhole;
        theValue.mWhole = theSlider->GetCurrentRangeValue();
    }
    return theValue;
}

UIControl* EEModUICreateArtControl(const UIControlsTable& inTable, const GERectangle& inRectangle, UIForm* inForm)
{
    EEModUIArtDefine theDefine;
    theDefine.mID = inTable.GetID();
    for (size_t i = 0; i < sArtDefines.size(); i++)
        if (sArtDefines[i].mID == inTable.GetID()) {
            theDefine = sArtDefines[i];
            break;
        }
    // its texts' font, its row's: at its size in the screen's pixels, else scaled with its form as the game's are
    // (UIControlsTable::SetupFont)
    GEFont* theFont = NULL;
    if (inTable.GetFontTableIndex() > 0) {
        theFont = UIFontTable::GetFont(inTable.GetFontTableIndex());
        const float theScale = UIAnchor::GetScale(inForm);
        if (theFont != NULL && !theDefine.mOptions.mIsPixels && theScale != 1.0f) {
            GEFont* theScaled = UIFontTable::CreateClosestFont(inTable.GetFontTableIndex(),
                                                               UMFloor((float)theFont->GetHeight() * theScale));
            theFont->Dereference();
            theFont = theScaled;
        }
    }
    return new EEModUIArt((unsigned long)inTable.GetID(), inRectangle, inForm, (unsigned long)inTable.GetFormIndex(),
                          theDefine.mOptions, theDefine.mLayers, theFont);
}

// The art control inControl names, when its form is open
static bool EEModUIFindArt(const std::string& inControl, EEModUIArt*& outArt, std::string& outError)
{
    UIControl* theControl;
    outArt = NULL;
    if (!EEModUIFindControl(inControl, theControl, outError) || theControl == NULL)
        return false;
    outArt = dynamic_cast<EEModUIArt*>(theControl);
    if (outArt == NULL) {
        outError = "the control \"" + inControl + "\" has no art (ee.ui.control's art makes one)";
        return false;
    }
    return true;
}

bool EEModUISetArt(const std::string& inControl, const std::vector<EEModUIArtLayer>& inLayers,
                   const std::string& inPart, std::string& outError)
{
    EEModUIArt* theArt;
    if (!EEModUIFindArt(inControl, theArt, outError))
        return false;
    theArt->SetLayers(inLayers, inPart);
    return true;
}

bool EEModUIFill(const std::string& inControl, const std::string& inLayer, const std::string& inPart, float inFill,
                 std::string& outError)
{
    EEModUIArt* theArt;
    if (!EEModUIFindArt(inControl, theArt, outError))
        return false;
    if (!theArt->Fill(inLayer, inPart, inFill)) {
        outError = "the art of \"" + inControl + "\" has no layer \"" + inLayer + "\""
            + (inPart.empty() ? std::string() : " in its part \"" + inPart + "\"");
        return false;
    }
    return true;
}

bool EEModUITint(const std::string& inControl, const float inColor[3], float inSaturation, std::string& outError)
{
    EEModUIArt* theArt;
    if (!EEModUIFindArt(inControl, theArt, outError))
        return false;
    theArt->Tint(inColor, inSaturation);
    return true;
}

bool EEModUIScroll(const std::string& inControl, float inX, float inY, std::string& outError)
{
    EEModUIArt* theArt;
    if (!EEModUIFindArt(inControl, theArt, outError))
        return false;
    theArt->Scroll(inX, inY);
    return true;
}

bool EEModUISize(const std::string& inControl, float& outWidth, float& outHeight, std::string& outError)
{
    EEModUIArt* theArt;
    if (!EEModUIFindArt(inControl, theArt, outError))
        return false;
    theArt->GetSize(outWidth, outHeight);
    return true;
}

// The slider inControl names, when its form is open
static bool EEModUIFindSlider(const std::string& inControl, UISlider*& outSlider, std::string& outError)
{
    UIControl* theControl;
    outSlider = NULL;
    if (!EEModUIFindControl(inControl, theControl, outError) || theControl == NULL)
        return false;
    outSlider = dynamic_cast<UISlider*>(theControl);
    if (outSlider == NULL) {
        outError = "the control \"" + inControl + "\" is not a slider";
        return false;
    }
    return true;
}

bool EEModUIRange(const std::string& inControl, long inMin, long inMax, long inValue, long inStep,
                  std::string& outError)
{
    UISlider* theSlider;
    if (!EEModUIFindSlider(inControl, theSlider, outError))
        return false;
    theSlider->SetRange((unsigned long)inMin, (unsigned long)inMax);
    theSlider->SetPageSize((unsigned long)inStep);
    theSlider->SetCurrentRangeValue(inValue);
    // (SetRange moves the thumb only for a value it clamps, and SetCurrentRangeValue none for the value it has: the
    // slider placed again where it is puts the thumb at its value in the new range)
    theSlider->SetLocation(theSlider->GetRectangle().GetTopLeft());
    theSlider->SetDirty(true);
    return true;
}

bool EEModUIValue(const std::string& inControl, long& outValue, std::string& outError)
{
    UISlider* theSlider;
    if (!EEModUIFindSlider(inControl, theSlider, outError))
        return false;
    outValue = theSlider->GetCurrentRangeValue();
    return true;
}

// The HUD's art by the media the main game form shows (EEUIFMainGame::UpdateBackgroundMedia: the player's age's, or
// Art of Conquest's carbon, another set)
long EEModUIAge()
{
    static const long kAgeMedia[5] = {365, 366, 490, 634, 637};   // dbgraphics: ingamebackground_01 .. _05
    EEUIFMainGame* theForm = gUIManager != NULL && gWorld.GetNumPlayers() != 0
        ? dynamic_cast<EEUIFMainGame*>(gUIManager->GetFormByID(kFormMainGame)) : NULL;
    for (long i = 0; theForm != NULL && i < 5; i++)
        if (theForm->mMediaID == kAgeMedia[i])
            return i + 1;
    return 0;
}

// ---- the scenario editor (ee/EEModUI.h): what the scripts declared for it, made in its made walk

static std::vector<EEModUIEditorRow> sEditorRows;
static std::vector<EEModUIEditorControl> sEditorControls;
static std::vector<EEModUIEditorKey> sEditorKeys;
static EEUIFScenarioEditor* sWalkEditor;   // the editor its made walk is making (EEModUIEditorWalk)

// The keys' words: each enumerator of lle/ISKeyCode.h but kKeyNone, its name without kKey in lower case (the table
// tools/mod_events.py check holds against the header: one line for each)
struct EEModUIKeyWord {
    const char* mWord;
    unsigned long mKey;
};
static const EEModUIKeyWord kKeyWords[] = {
    // (the key words: start)
    {"escape", kKeyEscape}, {"1", kKey1}, {"2", kKey2}, {"3", kKey3}, {"4", kKey4}, {"5", kKey5}, {"6", kKey6},
    {"7", kKey7}, {"8", kKey8}, {"back", kKeyBack}, {"tab", kKeyTab}, {"q", kKeyQ}, {"w", kKeyW}, {"r", kKeyR},
    {"t", kKeyT}, {"y", kKeyY}, {"u", kKeyU}, {"i", kKeyI}, {"lbracket", kKeyLBracket}, {"rbracket", kKeyRBracket},
    {"return", kKeyReturn}, {"a", kKeyA}, {"s", kKeyS}, {"d", kKeyD}, {"f", kKeyF}, {"g", kKeyG}, {"h", kKeyH},
    {"l", kKeyL}, {"semicolon", kKeySemicolon}, {"grave", kKeyGrave}, {"backslash", kKeyBackslash}, {"z", kKeyZ},
    {"x", kKeyX}, {"c", kKeyC}, {"v", kKeyV}, {"b", kKeyB}, {"n", kKeyN}, {"m", kKeyM}, {"comma", kKeyComma},
    {"period", kKeyPeriod}, {"slash", kKeySlash}, {"space", kKeySpace}, {"f1", kKeyF1}, {"f2", kKeyF2},
    {"f3", kKeyF3}, {"f4", kKeyF4}, {"f5", kKeyF5}, {"f9", kKeyF9}, {"f10", kKeyF10}, {"numpad7", kKeyNumpad7},
    {"numpad8", kKeyNumpad8}, {"subtract", kKeySubtract}, {"numpad4", kKeyNumpad4}, {"numpad6", kKeyNumpad6},
    {"add", kKeyAdd}, {"numpad1", kKeyNumpad1}, {"numpad2", kKeyNumpad2}, {"decimal", kKeyDecimal}, {"f11", kKeyF11},
    {"numpadenter", kKeyNumpadEnter}, {"home", kKeyHome}, {"up", kKeyUp}, {"prior", kKeyPrior}, {"left", kKeyLeft},
    {"right", kKeyRight}, {"end", kKeyEnd}, {"down", kKeyDown}, {"insert", kKeyInsert}, {"delete", kKeyDelete},
    {"control", kKeyControl}, {"shift", kKeyShift}, {"alt", kKeyAlt},
    // (the key words: end)
};
// The modifiers' words before a key ("ctrl+shift+f9")
static const EEModUIKeyWord kModifierWords[] = {{"ctrl", kKeyControl}, {"shift", kKeyShift}, {"alt", kKeyAlt}};
// ee.ui.editor_key's moments, by their place in the editor's three events of a key (press, held, release)
static const char* const kKeyMoments[3] = {"press", "held", "release"};

static void EEModUIClearEditor()
{
    sEditorRows.clear();
    sEditorControls.clear();
    sEditorKeys.clear();
}

long EEModUIFindEditorTab(const std::string& inWord)
{
    return EEUIFScenarioEditor::GetTabByName(inWord.c_str());
}

bool EEModUIFindSide(const std::string& inWord, unsigned long& outSide)
{
    static const EEModUIKeyWord kSides[] = {
        {"left", kAnchorLeft}, {"right", kAnchorRight}, {"top", kAnchorTop}, {"bottom", kAnchorBottom}};
    for (size_t i = 0; i < sizeof(kSides) / sizeof(kSides[0]); i++)
        if (inWord == kSides[i].mWord) {
            outSide = kSides[i].mKey;
            return true;
        }
    return false;
}

// Whether the mod inModID declared the name inName for the editor already (a row's or a control's)
static bool EEModUIIsEditorNameTaken(const std::string& inModID, const std::string& inName)
{
    for (size_t i = 0; i < sEditorRows.size(); i++)
        if (sEditorRows[i].mModID == inModID && sEditorRows[i].mName == inName)
            return true;
    for (size_t i = 0; i < sEditorControls.size(); i++)
        if (sEditorControls[i].mModID == inModID && sEditorControls[i].mName == inName)
            return true;
    return false;
}

// Whether a name a script writes is one of the editor's: a role name, another mod's ("modid:Name"), or a control the
// mod declared
static bool EEModUIIsEditorName(const std::string& inModID, const std::string& inName)
{
    if (EEUIFScenarioEditor::GetIsRoleName(inName.c_str()) || inName.find(':') != std::string::npos)
        return true;
    for (size_t i = 0; i < sEditorControls.size(); i++)
        if (sEditorControls[i].mModID == inModID && sEditorControls[i].mName == inName)
            return true;
    return false;
}

static bool EEModUICheckEditorName(const std::string& inModID, const std::string& inName, std::string& outError)
{
    if (inName.empty() || inName.find(':') != std::string::npos) {
        outError = "a name is not empty and has no ':' (\"modid:Name\" names another mod's)";
        return false;
    }
    if (EEModUIIsEditorNameTaken(inModID, inName) || EEUIFScenarioEditor::GetIsRoleName(inName.c_str())) {
        outError = "the name \"" + inName + "\" is the mod's already, or one of the editor's own";
        return false;
    }
    return true;
}

bool EEModUIAddEditorRow(const EEModUIEditorRow& inRow, std::string& outError)
{
    if (!EEModUICheckEditorName(inRow.mModID, inRow.mName, outError))
        return false;
    if (inRow.mTab < 0) {
        outError = "a row is on a tab with the bottom panel: map, elevation, terrain or units";
        return false;
    }
    sEditorRows.push_back(inRow);
    return true;
}

bool EEModUIAddEditorControl(const EEModUIEditorControl& inControl, std::string& outError)
{
    if (!EEModUICheckEditorName(inControl.mModID, inControl.mName, outError))
        return false;
    EEModUIEditorControl theControl = inControl;
    // (its tab: the one named, else its row's, else its reference's: a role name's tab word, or a control of the mod's)
    for (size_t i = 0; theControl.mTab < 0 && !theControl.mRow.empty() && i < sEditorRows.size(); i++)
        if (sEditorRows[i].mModID == theControl.mModID && sEditorRows[i].mName == theControl.mRow)
            theControl.mTab = sEditorRows[i].mTab;
    if (theControl.mTab < 0 && !theControl.mBeside.empty()) {
        const size_t theDot = theControl.mBeside.find('.');
        if (theDot != std::string::npos && EEUIFScenarioEditor::GetIsRoleName(theControl.mBeside.c_str()))
            theControl.mTab = EEModUIFindEditorTab(theControl.mBeside.substr(0, theDot));
        for (size_t i = 0; theControl.mTab < 0 && i < sEditorControls.size(); i++)
            if (sEditorControls[i].mModID == theControl.mModID && sEditorControls[i].mName == theControl.mBeside)
                theControl.mTab = sEditorControls[i].mTab;
    }
    if (theControl.mTab < 0) {
        outError = "its tab is none of map, elevation, terrain and units: give tab, or a row or a control of a tab";
        return false;
    }
    // (the game moves the unit list's bottom: EESEUnit::LayOutPane)
    if (theControl.mRow.empty() && theControl.mBeside == "units.unit_list" && theControl.mSide == kAnchorBottom) {
        outError = "nothing goes below units.unit_list: the game moves its bottom side";
        return false;
    }
    sEditorControls.push_back(theControl);
    return true;
}

bool EEModUIAddEditorKey(const EEModUIEditorKey& inKey, std::string& outError)
{
    for (long i = 0; i < 3; i++)
        if (inKey.mHandler.mWhat == kKeyMoments[i]) {
            sEditorKeys.push_back(inKey);
            return true;
        }
    outError = "there is no moment \"" + inKey.mHandler.mWhat + "\" of a key (press, held, release)";
    return false;
}

bool EEModUIFindKey(const std::string& inWords, unsigned long& outKey, unsigned long outModifiers[3],
                    std::string& outError)
{
    for (long i = 0; i < 3; i++)
        outModifiers[i] = kKeyNone;
    std::string theRest = inWords;
    long theCount = 0;
    for (size_t thePlus = theRest.find('+'); thePlus != std::string::npos && thePlus + 1 < theRest.size();
         thePlus = theRest.find('+')) {
        const std::string theWord = theRest.substr(0, thePlus);
        bool theFound = false;
        for (size_t i = 0; i < sizeof(kModifierWords) / sizeof(kModifierWords[0]) && !theFound; i++)
            if (theWord == kModifierWords[i].mWord) {
                // (each modifier once, so three at most: a hot key's slots)
                bool theRepeated = false;
                for (long j = 0; j < theCount; j++)
                    if (outModifiers[j] == kModifierWords[i].mKey)
                        theRepeated = true;
                if (theRepeated || theCount >= 3)
                    break;
                outModifiers[theCount++] = kModifierWords[i].mKey;
                theFound = true;
            }
        if (!theFound) {
            outError = "\"" + theWord + "\" is no modifier (ctrl, shift, alt, each once)";
            return false;
        }
        theRest = theRest.substr(thePlus + 1);
    }
    for (size_t i = 0; i < sizeof(kKeyWords) / sizeof(kKeyWords[0]); i++)
        if (theRest == kKeyWords[i].mWord) {
            outKey = kKeyWords[i].mKey;
            return true;
        }
    outError = "\"" + theRest + "\" is no key (its name in lle/ISKeyCode.h without kKey, in lower case: f9, home, "
               "lbracket, ...)";
    return false;
}

bool EEModUIHasEditorDeclarations()
{
    if (!sEditorRows.empty() || !sEditorControls.empty() || !sEditorKeys.empty())
        return true;
    for (size_t i = 0; i < sHandlers.size(); i++)
        if (!sHandlers[i].mIsForm && EEModUIIsEditorName(sHandlers[i].mModID, sHandlers[i].mTarget))
            return true;
    return false;
}

EEModUIEditorWalk::EEModUIEditorWalk(EEUIFScenarioEditor* inEditor) : mOuter(sWalkEditor)
{
    sWalkEditor = inEditor;
}

EEModUIEditorWalk::~EEModUIEditorWalk()
{
    sWalkEditor = this->mOuter;
}

// The editor open now: the one its made walk is making, else the UI manager's (NULL for none)
static EEUIFScenarioEditor* EEModUIEditor()
{
    if (sWalkEditor != NULL)
        return sWalkEditor;
    return gUIManager != NULL ? static_cast<EEUIManager*>(gUIManager)->GetScenarioEditorForm() : NULL;
}

// The text of a string's key, in the game's own (none: inDefault as it is)
static UWideString EEModUIEditorText(const std::string& inKey, const std::string& inDefault)
{
    UWideString theText;
    const long theID = inKey.empty() ? -1 : EEModFindString(inKey);
    if (theID < 0 || gResource->GetString(theID, theText) != kErrorOK || (const char*)theText == NULL)
        theText = UWideString(EEModGameText(inKey.empty() ? inDefault : inKey).c_str());
    return theText;
}

// The control a declaration asks for, as the tabs' own look: their font, yellow text on the panel, a 0.4 background
static UIControl* EEModUIMakeEditorControl(const EEModUIEditorControl& inControl, EEUIFScenarioEditor* inEditor,
                                           float inHeight, unsigned long inIndex)
{
    GEFont* theFont = inEditor->GetTabFont(inControl.mTab);
    const GERectangle theRectangle(GE2DPoint(0.0f, 0.0f), inControl.mWidth, inHeight);
    const unsigned long theID = inEditor->NewControlID();
    const GEColor theYellow(254.0f / 255.0f, 247.0f / 255.0f, 32.0f / 255.0f);
    const UWideString theText = EEModUIEditorText(inControl.mText, inControl.mText.empty() ? " " : inControl.mText);
    GEText* theGEText = NULL;
    UIControl* theMade = NULL;
    if (inControl.mKind == "button") {
        UIButton* theButton = new UIButton(theID, NULL, NULL, NULL, theRectangle, inEditor, inIndex, 2);
        theButton->SetText(theText, theFont);
        theGEText = theButton->GetGEText();
        theMade = theButton;
    } else if (inControl.mKind == "check_box") {
        UICheckBox* theBox = new UICheckBox(theID, theText, theFont, theRectangle, inEditor, inIndex, 0, false);
        theGEText = theBox->GetTextLabel()->GetGEText();
        theMade = theBox;
    } else if (inControl.mKind == "edit_box") {
        UIEditBox* theBox = new UIEditBox(theID, theFont, 255, false, theRectangle, inEditor, inIndex, 2, false, false);
        theBox->GetGEText()->SetIsTransparent(true);
        theBox->GetGEText()->SetFgColor(GEColor(1.0f, 1.0f, 1.0f));
        theBox->SetBgOpacity(1.0f);
        if (!inControl.mText.empty())
            theBox->SetText(theText);
        return theBox;
    } else if (inControl.mKind == "label") {
        UITextLabel* theLabel = new UITextLabel(theText, theFont, theID, theRectangle, inEditor, 0, inIndex, 0);
        theLabel->SetAlignment(kTextAlignLeft);
        theGEText = theLabel->GetGEText();
        theMade = theLabel;
    } else if (inControl.mKind == "combo_box") {
        std::vector<UWideString> theLines;
        for (size_t i = 0; i < inControl.mItems.size(); i++)
            theLines.push_back(EEModUIEditorText(inControl.mItems[i], inControl.mItems[i]));
        UIComboBox* theBox = new UIComboBox(theID, 1, theLines, theFont, theRectangle, 0x12c, inEditor, inIndex, 0xff,
                                            0);
        theBox->SetListBoxAlwaysDirty(true);
        theBox->SetTextBoxBgOpacity(0.4f);
        theBox->SetListBoxSelectedBgColor(GEColor(0.0f, 0.0f, 1.0f));
        theGEText = theBox->GetGEText();
        theMade = theBox;
    } else
        return NULL;
    theMade->SetBgOpacity(0.4f);
    if (theGEText != NULL) {
        theGEText->SetFgColor(theYellow);
        theGEText->SetIsTransparent(true);
    }
    return theMade;
}

void EEModUIMakeEditorTab(const EEMod& inMod, long inTab, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex)
{
    EEModUIEditorWalk theWalk(inEditor);
    GEFont* theFont = inEditor->GetTabFont(inTab);
    const float theFontHeight = (float)theFont->GetHeight() + 4.0f;
    for (size_t i = 0; i < sEditorRows.size(); i++) {
        const EEModUIEditorRow& theRow = sEditorRows[i];
        if (theRow.mTab == inTab && PlatStrICmp(theRow.mModID.c_str(), inMod.mID.c_str()) == 0)
            inEditor->AddBandRow(inMod, theRow.mName.c_str(), inTab, theRow.mHeight > 0.0f ? theRow.mHeight
                                                                                         : theFontHeight, theRow.mGap);
    }
    for (size_t i = 0; i < sEditorControls.size(); i++) {
        const EEModUIEditorControl& theControl = sEditorControls[i];
        if (theControl.mTab != inTab || PlatStrICmp(theControl.mModID.c_str(), inMod.mID.c_str()) != 0)
            continue;
        unsigned long theRow = kSENoBandRow;
        const UIControl* theReference = NULL;
        if (!theControl.mRow.empty())
            theRow = inEditor->FindBandRow(inMod, theControl.mRow.c_str(), inTab);
        else
            theReference = inEditor->FindModControl(inMod, theControl.mBeside.c_str());
        if (theRow == kSENoBandRow && theReference == NULL) {
            gModManager.Log("%s: ee.ui.editor_control(\"%s\") is left out: no row \"%s\" on its tab, nor a control "
                            "\"%s\" made before it", inMod.mFolder.c_str(), theControl.mName.c_str(),
                            theControl.mRow.c_str(), theControl.mBeside.c_str());
            continue;
        }
        float theHeight = theControl.mHeight;
        if (!(theHeight > 0.0f))
            theHeight = theRow != kSENoBandRow ? inEditor->GetBandRow(inTab, theRow).GetHeight() : theFontHeight;
        UIControl* theMade = EEModUIMakeEditorControl(theControl, inEditor, theHeight, ioIndex);
        if (theMade == NULL)
            continue;
        // (placed before it is added: one the editor will not place is never on the form; added, it keeps the anchor
        // its place gave it)
        const bool thePlaced =
            theRow != kSENoBandRow
                ? inEditor->FlowInBandRow(inTab, theRow, theMade, theControl.mGap >= 0.0f ? theControl.mGap : 4.0f)
                : inEditor->AddBeside(theMade, theReference, theControl.mSide,
                                      theControl.mGap >= 0.0f ? theControl.mGap : 2.0f, theControl.mAlong);
        if (!thePlaced || !inEditor->AddModControl(inMod, theControl.mName.c_str(), theMade, inTab, true)) {
            gModManager.Log("%s: ee.ui.editor_control(\"%s\") is left out: the editor refused its place or the "
                            "control (the line above says why)", inMod.mFolder.c_str(), theControl.mName.c_str());
            delete theMade;
            continue;
        }
        ioIndex++;
    }
}

// A script's handler on an editor control's trigger or a key's moment (EEUIFScenarioEditor::AddTriggerEvent,
// AddModHotKey)
class EEModUIEditorEvent : public UIEvent {
public:
    EEModUIEditorEvent(const EEModUIHandler& inHandler, bool inIsKey) : mHandler(inHandler), mIsKey(inIsKey) {}
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity)
    {
        EEModCallUIHandler(this->mHandler, this->mIsKey ? EEModUIEventValue() : EEModUIValueOf(inEntity));
        return kErrorOK;
    }

    EEModUIHandler mHandler;
    bool mIsKey;
};

void EEModUIMakeEditorKeys(const EEMod& inMod, EEUIFScenarioEditor* inEditor)
{
    EEModUIEditorWalk theWalk(inEditor);
    for (size_t i = 0; i < sEditorKeys.size(); i++) {
        const EEModUIEditorKey& theKey = sEditorKeys[i];
        if (PlatStrICmp(theKey.mHandler.mModID.c_str(), inMod.mID.c_str()) != 0)
            continue;
        UIEvent* theEvents[3] = {NULL, NULL, NULL};
        for (long j = 0; j < 3; j++)
            if (theKey.mHandler.mWhat == kKeyMoments[j])
                theEvents[j] = new EEModUIEditorEvent(theKey.mHandler, true);
        inEditor->AddModHotKey(theKey.mKey, theKey.mModifiers[0], theKey.mModifiers[1], theKey.mModifiers[2],
                               theEvents[0], theEvents[1], theEvents[2]);
    }
    for (size_t i = 0; i < sHandlers.size(); i++) {
        const EEModUIHandler& theHandler = sHandlers[i];
        if (theHandler.mIsForm || PlatStrICmp(theHandler.mModID.c_str(), inMod.mID.c_str()) != 0
            || !EEModUIIsEditorName(theHandler.mModID, theHandler.mTarget))
            continue;
        UIControl* theControl = inEditor->FindModControl(inMod, theHandler.mTarget.c_str());
        if (theControl == NULL) {
            gModManager.Log("%s: ee.ui.on(\"%s\", \"%s\") is left out: the scenario editor has no such control",
                            inMod.mFolder.c_str(), theHandler.mTarget.c_str(), theHandler.mWhat.c_str());
            continue;
        }
        inEditor->AddTriggerEvent(theControl, theHandler.mTrigger, new EEModUIEditorEvent(theHandler, false));
    }
}

// The editor's control of a name the running mod writes -> false when the name is not the editor's; outControl NULL
// when the editor is not open
static bool EEModUIFindEditorControl(const std::string& inControl, UIControl*& outControl)
{
    outControl = NULL;
    const EEMod* theMod = EEModScriptRunningMod();
    if (theMod == NULL || !EEModUIIsEditorName(theMod->mID, inControl))
        return false;
    EEUIFScenarioEditor* theEditor = EEModUIEditor();
    if (theEditor != NULL)
        outControl = theEditor->FindModControl(*theMod, inControl.c_str());
    return true;
}

bool EEModUIRefill(const std::string& inList, std::string& outError)
{
    if (inList != "units.unit_list") {
        outError = "only units.unit_list is filled again (its question: editor_unit_listed)";
        return false;
    }
    EEUIFScenarioEditor* theEditor = EEModUIEditor();
    if (theEditor == NULL || theEditor->GetUnitScreen() == NULL)
        return false;
    return theEditor->GetUnitScreen()->RefillUnitList();
}

bool EEModUICreateMap(std::string& outError)
{
    const EEMod* theMod = EEModScriptRunningMod();
    if (theMod == NULL || EEModUIEditor() == NULL)
        return false;
    return EEModResumeEditorCreateMap(*theMod);
}

void EEModUIReadEditorControl(const std::string& inControl, EEModUIEditorRead& outRead)
{
    outRead = EEModUIEditorRead();
    UIControl* theControl;
    if (!EEModUIFindEditorControl(inControl, theControl))
        return;
    outRead.mKind = EEModUIEditorRead::kNil;
    unsigned long theLine = 0;
    if (UICheckBox* theBox = dynamic_cast<UICheckBox*>(theControl)) {
        outRead.mKind = EEModUIEditorRead::kYesNo;
        outRead.mYes = theBox->GetIsChecked();
    } else if (UIRadioButton* theButton = dynamic_cast<UIRadioButton*>(theControl)) {
        outRead.mKind = EEModUIEditorRead::kYesNo;
        outRead.mYes = theButton->GetIsChecked();
    } else if (UIEditBox* theEditBox = dynamic_cast<UIEditBox*>(theControl)) {
        outRead.mKind = EEModUIEditorRead::kText;
        outRead.mText = theEditBox->GetLineCount() != 0 ? EEModScriptText(theEditBox->GetText(0)) : std::string();
    } else if (UISlider* theSlider = dynamic_cast<UISlider*>(theControl)) {
        outRead.mKind = EEModUIEditorRead::kWhole;
        outRead.mWhole = theSlider->GetCurrentRangeValue();
    } else if (EEUIFScenarioEditor::GetListSelection(theControl, theLine)) {
        outRead.mKind = EEModUIEditorRead::kWhole;
        outRead.mWhole = (long)theLine;
    }
}

bool EEModUIEditorSelection(std::vector<unsigned long>& outUnits)
{
    outUnits.clear();
    EEUIFScenarioEditor* theEditor = EEModUIEditor();
    if (theEditor == NULL || !EEModIsEditingScenario())
        return false;
    for (unsigned long i = 0; i < theEditor->GetSelectedUnitCount(); i++)
        outUnits.push_back(theEditor->GetSelectedUnit(i)->mUnitID);
    return true;
}

bool EEModUIReadEditorUnit(unsigned long inUnit, EEModUIEditorUnit& outUnit)
{
    if (!EEModIsEditingScenario())
        return false;
    EEUnit* theUnit = gWorld.GetUnit(inUnit);
    if (theUnit == NULL || theUnit->mComplexUnit == NULL)
        return false;
    const GETransformation& theLocation = theUnit->mComplexUnit->mPhysicalModel.GetLocation();
    outUnit.mX = theLocation.GetX();
    outUnit.mY = theLocation.GetY();
    outUnit.mFacing = (float)theLocation.GetYaw();
    outUnit.mUnitClass = theUnit->mUnitClass->GetUnitType();
    outUnit.mPlayer = theUnit->mPlayer->mPlayerID;
    outUnit.mSize = theUnit->mUnitClass->GetInnerCollisionSphere();
    return true;
}

bool EEModUIPlaceEditorUnits(const std::vector<EEModUIUnitPlace>& inPlaces, std::string& outError)
{
    if (!EEModIsEditingScenario())
        return false;
    std::vector<EESEAPlaceUnitsAtEntry> theEntries;
    for (size_t i = 0; i < inPlaces.size(); i++) {
        if (gWorld.GetUnit(inPlaces[i].mUnit) == NULL) {
            outError = "the editor's world has no unit " + std::to_string(inPlaces[i].mUnit);
            return false;
        }
        if (gWorld.GetMap()->GetTile(UMFloor(inPlaces[i].mX), UMFloor(inPlaces[i].mY)) == NULL) {
            outError = "the place of the unit " + std::to_string(inPlaces[i].mUnit) + " is off the map";
            return false;
        }
        EESEAPlaceUnitsAtEntry theEntry;
        theEntry.mUnitID = inPlaces[i].mUnit;
        theEntry.mX = inPlaces[i].mX;
        theEntry.mY = inPlaces[i].mY;
        theEntry.mYaw = inPlaces[i].mFacing;
        theEntries.push_back(theEntry);
    }
    EESEAPlaceUnitsAt* theAction = new EESEAPlaceUnitsAt(theEntries);
    theAction->Dereference();
    return true;
}

bool EEModUIString(long inID, std::string& outText)
{
    UWideString theString;
    if (inID < 0 || gResource->GetString(inID, theString) != kErrorOK || (const char*)theString == NULL)
        return false;
    outText = EEModScriptText(theString);
    return true;
}

void EEModScrollCamera(long inX, long inY)
{
    // (EEUIEKeyboardScroll's directions: 0 up, 1 down, 2 left, 3 right)
    if (inY > 0)
        EEHoldScrollDirection(0);
    else if (inY < 0)
        EEHoldScrollDirection(1);
    if (inX < 0)
        EEHoldScrollDirection(2);
    else if (inX > 0)
        EEHoldScrollDirection(3);
}
