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
#include "lle/UIAnchor.h"
#include "lle/UIControlsTable.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UITextLabel.h"
#include "lle/UResourceFile.h"

#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EmpireEarth.h"
#include "ee/EEButtonObject.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIManager.h"
#include "ee/EEModManager.h"
#include "ee/EEModUI.h"
#include "ee/EEModCommands.h"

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

void EEModUIClearHandlers()
{
    sHandlers.clear();
    EEModUIClearLines();
    EEModUIClearLists();
    EEModUIClearArt();
}

// ---- the tables

static EEModTable* EEModUITable(const char* inName, std::string& outError)
{
    return gModDatabase.GetTable(inName, outError);
}

static bool EEModUIGet(EEModTable* inTable, long inRow, const char* inField, double& outValue, std::string& outError)
{
    EEModValue theValue;
    if (!inTable->Get(inRow, inField, 0, theValue, outError))
        return false;
    outValue = theValue.mNumber;
    return true;
}

static bool EEModUISet(EEModTable* inTable, long inRow, const char* inField, double inValue, std::string& outError)
{
    return inTable->Set(inRow, inField, 0, EEModValue(inValue), outError);
}

// The highest value of inField over inTable's rows, below inBelow (0 and less: no bound) -> -1 for none
static long EEModUIHighest(EEModTable* inTable, const char* inField, long inBelow)
{
    long theHighest = -1;
    std::string theError;
    for (long i = 0; i < inTable->GetRowCount(); i++) {
        double theValue;
        if (EEModUIGet(inTable, i, inField, theValue, theError) && (inBelow <= 0 || theValue < inBelow))
            theHighest = (std::max)(theHighest, (long)theValue);
    }
    return theHighest;
}

// The Mods page's controls take their ids from here, after the scripts (Mods/EEModSettingsPage.cpp kFirstControlID): a
// mod's new control takes the next id below
static const long kModsPageControlIDs = 0x7e00;
// A mod's new form takes an id from here, far above the game's own (39 the highest; ee/EEUIManager.h)
static const long kFirstModFormID = 100;

bool EEModUIPlaceControl(const std::string& inControl, const std::string& inForm, std::string& outError)
{
    EEModTable* theControls = EEModUITable("dbuicontrols", outError);
    EEModTable* theForms = theControls != NULL ? EEModUITable("dbuiforms", outError) : NULL;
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
        if (EEModUIGet(theForms, i, "mFormID", theID, outError) && theID == theFormID)
            theFormRow = i;
    }
    outError.clear();   // (a row without the field is no form of that id)
    double theCount;
    if (theFormRow < 0 || !EEModUIGet(theForms, theFormRow, "mControlCount", theCount, outError)) {
        if (outError.empty())
            outError = "no form has the id the control names";
        return false;
    }
    // the place: above every control the form has, so that no control the game places by its number is met (the
    // form's controls are an array of its control count: nothing of the game's lies above it)
    long thePlace = (long)theCount;
    for (long i = 0; i < theControls->GetRowCount(); i++) {
        double theOtherForm, theOtherPlace;
        if (i != theRow && EEModUIGet(theControls, i, "mFormID", theOtherForm, outError) && theOtherForm == theFormID
            && EEModUIGet(theControls, i, "mFormIndex", theOtherPlace, outError))
            thePlace = (std::max)(thePlace, (long)theOtherPlace + 1);
    }
    const long theID = EEModUIHighest(theControls, "mID", kModsPageControlIDs) + 1;
    outError.clear();
    return EEModUISet(theControls, theRow, "mFormID", theFormID, outError) &&
           EEModUISet(theControls, theRow, "mFormIndex", (double)thePlace, outError) &&
           EEModUISet(theControls, theRow, "mID", (double)theID, outError) &&
           EEModUISet(theForms, theFormRow, "mControlCount", (double)(thePlace + 1), outError);
}

bool EEModUIMakeForm(const std::string& inForm, const std::string& inSource, std::string& outError)
{
    EEModTable* theForms = EEModUITable("dbuiforms", outError);
    EEModTable* theBackgrounds = theForms != NULL ? EEModUITable("dbuiback", outError) : NULL;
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
    EEModTable* theControls = EEModUITable("dbuicontrols", theError);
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

void EEModUIGameBegins()
{
    for (unsigned long i = 0; i < kResourceItemCount; i++)
        sResourceHidden[i] = false;
    for (size_t i = 0; i < sLineControls.size(); i++)
        sLineControls[i].mRaised = false;
}

// ---- the events
//
// A control holds one event for each of its triggers, a form one for each of its events: the game's own row and a
// mod's would put each other out, and so would two mods'. So each trigger a mod asks for has one event of ours, which
// runs the game's own first (its row then names ours, the game's kept here), then every mod's handler, in the order
// the mods ran. The main game form's open puts the alerts as they are raised (its controls are made anew each time).

struct EEModUIEventGroup {
    bool mIsForm;
    double mOwner;                        // the control's id, the form's id
    unsigned long mTrigger;
    unsigned long mGameEvent;             // the game's own event id, 0 for none
    bool mAlerts;                         // the main game form's open: the alerts put as raised
    long mCommandGroup;                   // a form's open: the place of its "command" group, -1 for none
    bool mLists;                          // the main game form's open: the HUD's lists laid out (below)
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
    theGroup.mGameEvent = 0;
    theGroup.mAlerts = false;
    theGroup.mCommandGroup = -1;
    theGroup.mLists = false;
    sGroups.push_back(theGroup);
    return sGroups.back();
}

// The id of the control or form a handler's label names
static bool EEModUIOwner(const EEModUIHandler& inHandler, double& outOwner, std::string& outError)
{
    EEModTable* theOwners = EEModUITable(inHandler.mIsForm ? "dbuiforms" : "dbuicontrols", outError);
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
    EEModTable* theEvents = EEModUITable(ioGroup.mIsForm ? "dbuiformevents" : "dbuicontrolevents", outError);
    if (theEvents == NULL)
        return false;
    const double theOurs = (double)(kModUIEventFirst + (long)inPlace);
    for (long i = 0; i < theEvents->GetRowCount(); i++) {
        double theOwner, theType, theID;
        if (EEModUIGet(theEvents, i, "mOwnerID", theOwner, outError) && theOwner == ioGroup.mOwner
            && EEModUIGet(theEvents, i, "mEventType", theType, outError) && (unsigned long)theType == ioGroup.mTrigger
            && EEModUIGet(theEvents, i, "mEventID", theID, outError) && theID < (double)kModUIEventFirst) {
            ioGroup.mGameEvent = (unsigned long)theID;
            return EEModUISet(theEvents, i, "mEventID", theOurs, outError);
        }
    }
    outError.clear();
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

void EEModUIWriteEvents()
{
    sGroups.clear();
    EEModUIPlaceLines();
    for (unsigned long i = 0; i < sHandlers.size(); i++) {
        const EEModUIHandler& theHandler = sHandlers[i];
        const EEMod* theMod = gModManager.FindActive(theHandler.mModID);
        if (theMod == NULL || !gModDatabase.GetFailure(theHandler.mModID).empty())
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

void EEModUIRunCommandHandlers()
{
    if (gUIManager == NULL)
        return;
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
            // (the form's pieces as its open laid them out: the places, before anything moves)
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
        for (size_t i = 0; i < theGroup.mHandlers.size(); i++)
            if (theGroup.mHandlers[i] < sHandlers.size())
                EEModCallUIHandler(sHandlers[theGroup.mHandlers[i]]);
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
    EEModTable* theForms = EEModUITable("dbuiforms", outError);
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

// The control the label inControl names, when its form is open (outControl NULL, no error, when it is not); its row's
// font for a text
static bool EEModUIFindControl(const std::string& inControl, UIControl*& outControl, long& outFont,
                               std::string& outError)
{
    outControl = NULL;
    EEModTable* theControls = EEModUITable("dbuicontrols", outError);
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

bool EEModUIOpen(const std::string& inForm, std::string& outError)
{
    UIForm* theForm = EEModUIFindForm(inForm, outError);
    if (theForm == NULL)
        return false;
    if (!gUIManager->IsFormOnStack(theForm))
        gUserInterface->SwitchToForm(theForm);
    return true;
}

bool EEModUIClose(const std::string& inForm, std::string& outError)
{
    UIForm* theForm = EEModUIFindForm(inForm, outError);
    if (theForm == NULL)
        return false;
    if (gUIManager->GetCurrentForm() != theForm) {
        outError = "the form \"" + inForm + "\" is not the one in front";
        return false;
    }
    gUIManager->Pop();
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
    outError = "the control \"" + inControl + "\" shows no text (a label's or a button's)";
    return false;
}

bool EEModUIShow(const std::string& inControl, bool inShown, std::string& outError)
{
    UIControl* theControl;
    long theFont;
    if (!EEModUIFindControl(inControl, theControl, theFont, outError) || theControl == NULL)
        return false;
    theControl->SetDisplayMode(inShown ? kDisplayModeShown : kDisplayModeHidden);
    return true;
}

bool EEModUIBlink(const std::string& inControl, bool inBlinking, std::string& outError)
{
    UIControl* theControl;
    long theFont;
    if (!EEModUIFindControl(inControl, theControl, theFont, outError) || theControl == NULL)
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

bool EEModUIPicture(const std::string& inControl, long inButton, std::string& outError)
{
    UIControl* theControl;
    long theFont;
    if (!EEModUIFindControl(inControl, theControl, theFont, outError) || theControl == NULL)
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
    // the button's texture, loaded the first time a mod shows it, stays loaded while the game runs (the game loads a
    // button with the player's units, EEPlayer: one no player has would be unloaded under the image)
    static std::set<long> sHeld;
    if (sHeld.insert(inButton).second)
        theButton->Acquire();
    if (theButton->GetTexture() == NULL) {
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
    long theFont;
    std::string theError;
    if (!EEModUIFindControl(inAlert.mName, theControl, theFont, theError) || theControl == NULL)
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

static std::vector<std::pair<long, std::vector<EEModUIArtLayer> > > sArtDefines;   // by the control's id

void EEModUISetArtDefine(const std::string& inControl, const std::vector<EEModUIArtLayer>& inLayers)
{
    std::string theError;
    EEModTable* theControls = EEModUITable("dbuicontrols", theError);
    const long theRow = theControls != NULL ? theControls->FindRow(inControl) : -1;
    double theID;
    if (theRow < 0 || !EEModUIGet(theControls, theRow, "mID", theID, theError))
        return;
    for (size_t i = 0; i < sArtDefines.size(); i++)
        if (sArtDefines[i].first == (long)theID) {
            sArtDefines[i].second = inLayers;
            return;
        }
    sArtDefines.push_back(std::make_pair((long)theID, inLayers));
}

static void EEModUIClearArt()
{
    sArtDefines.clear();
}

// The control: an image control with no bitmap of its own, which draws a bitmap for each of its layers. Its layers are
// the interface's (changed by the handlers); each time it is copied for drawing (CopyData) they are made into bitmaps
// anew if they or its place changed, and the draw takes those, as an image control takes its one
class EEModUIArt : public UIBitmap {
public:
    EEModUIArt(unsigned long inID, const GERectangle& inRectangle, UIForm* inForm, unsigned long inIndex,
               const std::vector<EEModUIArtLayer>& inLayers)
        : UIBitmap(inID, NULL, inRectangle, inForm, inIndex), mLayers(inLayers), mChanged(true)
    {
        this->mTint[0] = this->mTint[1] = this->mTint[2] = 1.0f;
        this->mTintSaturation = 1.0f;
    }
    virtual ~EEModUIArt()
    {
        EEModUIArt::Release(this->mPieces);
        EEModUIArt::Release(this->mCopied);
    }
    void SetLayers(const std::vector<EEModUIArtLayer>& inLayers)
    {
        this->mLayers = inLayers;
        this->Changed();
    }
    bool Fill(const std::string& inLayer, float inFill)
    {
        bool theFound = false;
        for (size_t i = 0; i < this->mLayers.size(); i++)
            if (this->mLayers[i].mName == inLayer) {
                this->mLayers[i].mFill = inFill;
                theFound = true;
            }
        if (theFound)
            this->Changed();
        return theFound;
    }
    void Tint(const float inColor[3], float inSaturation)
    {
        memcpy(this->mTint, inColor, sizeof(this->mTint));
        this->mTintSaturation = inSaturation;
        this->Changed();
    }
    virtual long CopyData()
    {
        long theResult = UIControl::CopyData();
        const GERectangle& theRectangle = this->GetRectangle();
        if (this->mChanged || theRectangle.GetLeft() != this->mBuiltAt.GetLeft()
            || theRectangle.GetTop() != this->mBuiltAt.GetTop()) {
            this->Build();
            this->mBuiltAt = theRectangle;
            this->mChanged = false;
        }
        EEModUIArt::Release(this->mCopied);
        this->mCopied = this->mPieces;
        for (size_t i = 0; i < this->mCopied.size(); i++)
            this->mCopied[i]->Reference();
        return theResult;
    }
    virtual long DrawPolygons()
    {
        long theResult = UIControl::DrawPolygons();
        for (size_t i = 0; i < this->mCopied.size(); i++)
            theResult = this->GetRasterizer()->Draw(this->mCopied[i], this->GetScreenIndex());
        return theResult;
    }

private:
    static void Release(std::vector<GEBitmap*>& ioBitmaps)
    {
        for (size_t i = 0; i < ioBitmaps.size(); i++)
            ioBitmaps[i]->Dereference();
        ioBitmaps.clear();
    }
    void Changed()
    {
        this->mChanged = true;
        this->SetDirty(true);
    }
    // A texture as the image controls load theirs (UIControlsTable::CreateBitmap)
    GETexture* LoadTexture(const std::string& inName)
    {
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
        }
        return theTexture;
    }
    // Each layer a bitmap: its texture coordinates its rectangle's (the part filled: the rectangle's right end), its
    // edges on whole pixels of the window (so pieces laid edge to edge still meet), its colour and tone
    void Build()
    {
        EEModUIArt::Release(this->mPieces);
        const GERectangle& theRectangle = this->GetRectangle();
        const float theScale = UIAnchor::GetScale(this->GetForm());
        const unsigned long theScreen = this->GetForm()->GetManager()->GetScreen();
        for (size_t i = 0; i < this->mLayers.size(); i++) {
            const EEModUIArtLayer& theLayer = this->mLayers[i];
            const float theFill = (std::max)(0.0f, (std::min)(1.0f, theLayer.mFill));
            if (theFill <= 0.0f)
                continue;
            GEBitmap* theBitmap = new GEBitmap;
            float theRect[4];
            memcpy(theRect, theLayer.mRect, sizeof(theRect));
            float theTextureWidth, theTextureHeight;
            if (theLayer.mButton >= 0) {
                // the button's picture, its whole cell as the game cuts it (EEButtonObject::SetFaceBitmap)
                static std::set<long> sHeld;
                EEButtonObject* theButton = EEButtonObject::Get((unsigned long)theLayer.mButton);
                if (theButton == NULL) {
                    theBitmap->Dereference();
                    continue;
                }
                if (sHeld.insert(theLayer.mButton).second)
                    theButton->Acquire();
                if (theButton->GetTexture() == NULL) {
                    theBitmap->Dereference();
                    continue;
                }
                theButton->SetFaceBitmap(theBitmap, theRectangle, theScreen);
                GETextureCoordinate theCorners[4];
                theBitmap->GetTextureCoordinatesPerVertex(theCorners[0], theCorners[1], theCorners[2], theCorners[3]);
                theTextureWidth = theTextureHeight = 1.0f;
                theRect[0] = theCorners[0].GetU();
                theRect[1] = theCorners[0].GetV();
                theRect[2] = theCorners[2].GetU();
                theRect[3] = theCorners[2].GetV();
            } else {
                GETexture* theTexture = this->LoadTexture(theLayer.mTexture);
                if (theTexture == NULL) {
                    theBitmap->Dereference();
                    continue;
                }
                theBitmap->SetTexture(theTexture, theScreen);
                theTextureWidth = (float)(theTexture->GetWidth() << theTexture->GetNumMipLevelsToDrop());
                theTextureHeight = (float)(theTexture->GetHeight() << theTexture->GetNumMipLevelsToDrop());
            }
            float theWidth = theLayer.mSize[0] >= 0.0f ? theLayer.mSize[0] : fabsf(theLayer.mRect[2] - theLayer.mRect[0]);
            float theHeight = theLayer.mSize[1] >= 0.0f ? theLayer.mSize[1] : fabsf(theLayer.mRect[3] - theLayer.mRect[1]);
            theRect[0] = theRect[2] - (theRect[2] - theRect[0]) * theFill;   // the art's right end at the fill's edge
            theWidth *= theFill;
            const float theLeft = floorf(theRectangle.GetLeft() + theLayer.mAt[0] * theScale + 0.5f);
            const float theTop = floorf(theRectangle.GetTop() + theLayer.mAt[1] * theScale + 0.5f);
            const float theRight = floorf(theRectangle.GetLeft() + (theLayer.mAt[0] + theWidth) * theScale + 0.5f);
            const float theBottom = floorf(theRectangle.GetTop() + (theLayer.mAt[1] + theHeight) * theScale + 0.5f);
            if (theRight <= theLeft || theBottom <= theTop) {
                theBitmap->Dereference();
                continue;
            }
            GETextureCoordinate theTopLeft(theRect[0] / theTextureWidth, theRect[1] / theTextureHeight);
            GETextureCoordinate theTopRight(theRect[2] / theTextureWidth, theRect[1] / theTextureHeight);
            GETextureCoordinate theBottomLeft(theRect[0] / theTextureWidth, theRect[3] / theTextureHeight);
            GETextureCoordinate theBottomRight(theRect[2] / theTextureWidth, theRect[3] / theTextureHeight);
            theBitmap->SetTextureCoordinates(theTopLeft, theTopRight, theBottomLeft, theBottomRight);
            theBitmap->SetXYScale(1.0f, 1.0f);
            theBitmap->SetXYScale((theRight - theLeft) / theBitmap->GetWidth(),
                                  (theBottom - theTop) / theBitmap->GetHeight());
            theBitmap->SetLocation(GE2DPoint(theLeft, theTop));
            theBitmap->SetColor(GEColor(theLayer.mColor[0] * this->mTint[0], theLayer.mColor[1] * this->mTint[1],
                                        theLayer.mColor[2] * this->mTint[2]));
            theBitmap->SetOpacity(theLayer.mOpacity);
            theBitmap->SetSaturation(theLayer.mSaturation * this->mTintSaturation);
            theBitmap->SetIsRound(theLayer.mIsRound);
            this->mPieces.push_back(theBitmap);
        }
    }

    std::vector<EEModUIArtLayer> mLayers;
    float mTint[3];
    float mTintSaturation;
    bool mChanged;
    GERectangle mBuiltAt;
    std::vector<GEBitmap*> mPieces;         // the layers' bitmaps (the interface's)
    std::vector<GEBitmap*> mCopied;         // as of the last CopyData (the draw's)
};

UIControl* EEModUICreateArtControl(const UIControlsTable& inTable, const GERectangle& inRectangle, UIForm* inForm)
{
    std::vector<EEModUIArtLayer> theLayers;
    for (size_t i = 0; i < sArtDefines.size(); i++)
        if (sArtDefines[i].first == inTable.GetID())
            theLayers = sArtDefines[i].second;
    return new EEModUIArt((unsigned long)inTable.GetID(), inRectangle, inForm, (unsigned long)inTable.GetFormIndex(),
                          theLayers);
}

// The art control inControl names, when its form is open
static bool EEModUIFindArt(const std::string& inControl, EEModUIArt*& outArt, std::string& outError)
{
    UIControl* theControl;
    long theFont;
    outArt = NULL;
    if (!EEModUIFindControl(inControl, theControl, theFont, outError) || theControl == NULL)
        return false;
    outArt = dynamic_cast<EEModUIArt*>(theControl);
    if (outArt == NULL) {
        outError = "the control \"" + inControl + "\" has no art (ee.ui.control's art makes one)";
        return false;
    }
    return true;
}

bool EEModUISetArt(const std::string& inControl, const std::vector<EEModUIArtLayer>& inLayers, std::string& outError)
{
    EEModUIArt* theArt;
    if (!EEModUIFindArt(inControl, theArt, outError))
        return false;
    theArt->SetLayers(inLayers);
    return true;
}

bool EEModUIFill(const std::string& inControl, const std::string& inLayer, float inFill, std::string& outError)
{
    EEModUIArt* theArt;
    if (!EEModUIFindArt(inControl, theArt, outError))
        return false;
    if (!theArt->Fill(inLayer, inFill)) {
        outError = "the art of \"" + inControl + "\" has no layer \"" + inLayer + "\"";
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

// The HUD's art by the age's media (EEUIFMainGame::UpdateBackgroundMedia: the player's technologies' mMediaID)
long EEModUIAge()
{
    static const long kMedia[5] = {365, 366, 490, 634, 637};   // ingamebackground_01 .. _05
    EEPlayer* thePlayer = gWorld.GetNumPlayers() == 0 ? NULL : gWorld.GetCurrentPlayer();
    if (thePlayer == NULL || thePlayer->mTechnologies == NULL)
        return 0;
    for (long i = 0; i < 5; i++)
        if (thePlayer->mTechnologies->mMediaID == kMedia[i])
            return i + 1;
    return 0;
}
