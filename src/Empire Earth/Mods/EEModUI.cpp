// What a mod adds to the game's screens from its script: ee.ui (include/ee/EEModUI.h). Not the original's: the tables'
// side (a new form's and control's ids and places, the handlers' event rows) and the screens' side (the factory of the
// handlers' events, what a handler changes on a screen).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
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
#include "lle/UIFontTable.h"
#include "lle/UIHotKey.h"
#include "lle/UIIMECandidate.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UIButton.h"
#include "lle/UIBlinkingButton.h"
#include "lle/UIBitmap.h"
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
static const EEModUITrigger kFormTriggers[] = {
    {"open", kUIEventFormOpen},
    {"close", kUIEventFormClose},
};

bool EEModUIFindTrigger(const std::string& inWhat, bool inIsForm, unsigned long& outTrigger, std::string& outError)
{
    const EEModUITrigger* theTriggers = inIsForm ? kFormTriggers : kControlTriggers;
    const size_t theCount = inIsForm ? sizeof(kFormTriggers) / sizeof(kFormTriggers[0])
                                     : sizeof(kControlTriggers) / sizeof(kControlTriggers[0]);
    std::string theWords;
    for (size_t i = 0; i < theCount; i++) {
        if (inWhat == theTriggers[i].mWord) {
            outTrigger = theTriggers[i].mTrigger;
            return true;
        }
        theWords += std::string(i == 0 ? "" : ", ") + theTriggers[i].mWord;
    }
    outError = std::string("a ") + (inIsForm ? "form" : "control") + " has no event \"" + inWhat + "\" (its events: " +
               theWords + ")";
    return false;
}

unsigned long EEModUIAddHandler(const EEModUIHandler& inHandler)
{
    sHandlers.push_back(inHandler);
    return (unsigned long)sHandlers.size() - 1;
}

static void EEModUIClearAlerts();

void EEModUIClearHandlers()
{
    sHandlers.clear();
    EEModUIClearAlerts();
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
        if (!theBackgrounds->Set(theCopy, "mName", 0, EEModValue(inForm + ": " + theBackgrounds->GetRowName(i)), outError)
            || !EEModUISet(theBackgrounds, theCopy, "mFormID", (double)theID, outError)
            || !EEModUISet(theBackgrounds, theCopy, "mID", (double)theBackgroundID, outError))
            return false;
    }
    return true;
}

// ---- the alerts above the mini map
//
// The game has two, side by side above the mini map, right to left: the scenario briefing's and the civilization
// builder's, shown only while raised (blinking). The mods' alerts go on in that line, to the left, in the order the
// mods declared them, at the game's spacing; the line is as wide as six of them, and more alerts than fit are drawn
// closer together (they overlap past about twice that many). Every alert is held at the window's right edge, as the
// mini map is (the HUD's rule for what lies in its right third, lle/UIAnchor.h): the line keeps its place by the mini
// map. The game's two keep their rows as they are.

static const char* const kGameAlerts[] = {"SRM Large Scen Briefing Alert*", "SRM Large Civ Builder Alert*"};
static const long kAlertLineSlots = 6;   // the line's width, in alerts at the game's spacing

struct EEModUIAlert {
    std::string mName;
    std::string mModID;
    bool mRaised;
};
static std::vector<EEModUIAlert> sAlerts;   // in the order declared

const char* EEModUIAlertSource()
{
    return kGameAlerts[1];
}

void EEModUIAddAlert(const std::string& inName, const std::string& inModID)
{
    EEModUIAlert theAlert;
    theAlert.mName = inName;
    theAlert.mModID = inModID;
    theAlert.mRaised = false;
    sAlerts.push_back(theAlert);
}

// The mods' alerts placed in the line, once every script has run (how many there are sets their spacing)
static void EEModUIPlaceAlerts()
{
    if (sAlerts.empty())
        return;
    std::string theError;
    EEModTable* theControls = EEModUITable("dbuicontrols", theError);
    if (theControls == NULL)
        return;
    const long theFirst = theControls->FindRow(kGameAlerts[0]);
    const long theSecond = theControls->FindRow(kGameAlerts[1]);
    double theFirstLeft, theSecondLeft, theSecondRight, theTop, theBottom;
    if (theFirst < 0 || theSecond < 0 || !EEModUIGet(theControls, theFirst, "mLeftOffset", theFirstLeft, theError)
        || !EEModUIGet(theControls, theSecond, "mLeftOffset", theSecondLeft, theError)
        || !EEModUIGet(theControls, theSecond, "mRightOffset", theSecondRight, theError)
        || !EEModUIGet(theControls, theSecond, "mTopOffset", theTop, theError)
        || !EEModUIGet(theControls, theSecond, "mBottomOffset", theBottom, theError)) {
        gModManager.Log("the mods' alerts are not placed: the game's alerts are not in dbuicontrols");
        return;
    }
    const double theStep = theFirstLeft - theSecondLeft;
    const double theWidth = theSecondRight - theSecondLeft;
    const double theLineLeft = theFirstLeft - theStep * (kAlertLineSlots - 1);   // the leftmost slot's left edge
    const long theCount = (long)sAlerts.size();
    const double theSpacing = (std::min)(theStep, (theSecondLeft - theLineLeft) / (double)theCount);
    for (long i = 0; i < theCount; i++) {
        const long theRow = theControls->FindRow(sAlerts[i].mName);
        const double theLeft = theSecondLeft - theSpacing * (double)(i + 1);
        if (theRow < 0 || !EEModUISet(theControls, theRow, "mLeftOffset", theLeft, theError)
            || !EEModUISet(theControls, theRow, "mRightOffset", theLeft + theWidth, theError)
            || !EEModUISet(theControls, theRow, "mTopOffset", theTop, theError)
            || !EEModUISet(theControls, theRow, "mBottomOffset", theBottom, theError))
            gModManager.Log("the alert \"%s\" is not placed: %s", sAlerts[i].mName.c_str(), theError.c_str());
    }
    gModManager.Log("the mods' alerts: %ld, %.4f apart (the game's spacing %.4f)", theCount, theSpacing, theStep);
}

static void EEModUIClearAlerts()
{
    sAlerts.clear();
}

// The alert's control shown and blinking, or hidden, as it is raised (its form not open: nothing to change)
static void EEModUIShowAlert(const EEModUIAlert& inAlert);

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
    std::vector<unsigned long> mHandlers; // places in sHandlers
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
        outError = std::string("there is no ") + (inHandler.mIsForm ? "form" : "control") + " \"" + inHandler.mTarget + "\"";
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
    EEModUIPlaceAlerts();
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
    if (!sAlerts.empty())
        EEModUIGroupFor(true, (double)kFormMainGame, kUIEventFormOpen).mAlerts = true;
    for (unsigned long i = 0; i < sGroups.size(); i++) {
        std::string theError;
        if (!EEModUIWriteGroup(sGroups[i], i, theError)) {
            gModManager.Log("the mods' event %lu (%s %.0f) is left out: %s", i, sGroups[i].mIsForm ? "form" : "control",
                            sGroups[i].mOwner, theError.c_str());
            sGroups[i].mHandlers.clear();
            sGroups[i].mAlerts = false;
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
        if (theGroup.mAlerts)
            for (size_t i = 0; i < sAlerts.size(); i++)
                EEModUIShowAlert(sAlerts[i]);
        for (size_t i = 0; i < theGroup.mHandlers.size(); i++)
            if (theGroup.mHandlers[i] < sHandlers.size())
                EEModCallUIHandler(sHandlers[theGroup.mHandlers[i]]);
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
static bool EEModUIFindControl(const std::string& inControl, UIControl*& outControl, long& outFont, std::string& outError)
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

bool EEModUISetText(const std::string& inControl, const std::string& inText, std::string& outError)
{
    UIControl* theControl;
    long theFont;
    if (!EEModUIFindControl(inControl, theControl, theFont, outError) || theControl == NULL)
        return false;
    UWideString theText(inText.empty() ? " " : inText.c_str());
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

static void EEModUIShowAlert(const EEModUIAlert& inAlert)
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
    for (size_t i = 0; i < sAlerts.size(); i++)
        if (sAlerts[i].mName == inAlert) {
            sAlerts[i].mRaised = inRaised;
            EEModUIShowAlert(sAlerts[i]);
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
