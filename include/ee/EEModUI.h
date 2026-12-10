// What a mod adds to the game's screens from its script (ee.ui; Mods/EEModUI.cpp). A screen is a form of the UI tables
// and its controls are their rows, as the game's own: a script makes them as it makes any row (form "X" { based_on =
// ... }, control "Y" { based_on = ... }) and ee.ui.form / ee.ui.control give the new rows what the game needs to tell
// them apart: a form its own id and its source's backgrounds, a control its own id and a free place on its form.
//
// What a control or a form does is a handler of the script's (ee.ui.on). The game binds a control's events to C++ by an
// event id, through the control event factories of the UI manager (UIManager::CreateControlEvent); the mods' handlers
// are one more factory, after the game's, which answers only the ids from kModUIEventFirst. A control holds one event
// for each trigger and a form one for each of its events, so each trigger the mods ask for gets one event of theirs,
// which runs the game's own event of that trigger first, then every mod's handler in the order the mods ran. ee.ui.on
// writes the rows of dbuicontrolevents / dbuiformevents that give the control or the form such an id (the game's own
// row of the trigger names it, in place of the game's id), once every script has run (EEModUIWriteEvents).
//
// An alert (ee.ui.alert) is a mod's in the line of the game's alerts above the mini map: raised, it is shown and
// blinks, as the game's are; else hidden. A top button (ee.ui.top_button) is a mod's in the line of the top bar's
// buttons on its left, always there, as the game's civilization builder's is. EEModUIPlaceLines (in
// EEModUIWriteEvents) lays the lines out.
//
// The scenario editor (the section "the scenario editor" below) is laid out in code, not by the tables: a script
// declares its rows (ee.ui.editor_row), controls (ee.ui.editor_control, a kind and a place: a band row of a tab, or
// beside a control of the game's by its role name) and keys (ee.ui.editor_key) while the scripts first run, and the
// editor makes them each time it opens, mod by mod in load order, in its made events (ee/EEModEvents.h). The band of
// the bottom panel grows up by the rows (EESEPanelBand). A handler on an editor control is ee.ui.on with the control's
// name ("Name" its own, "modid:Name" a mod's loaded before it) or a role name ("units.unit_list"): it runs after the
// control's own event. ee.ui.value reads an editor control, ee.ui.text writes an edit box (and a label, a button, a
// check box), ee.ui.refill fills the unit list again (editor_unit_listed), ee.ui.create_map lets go of a map a mod's
// editor_create_map handler held back, ee.ui.editor_selection, editor_unit and editor_place read the editor's units and
// put them at places of the mod's (a formation on editor_right_drag), ee.ui.string reads a string by its number (a unit
// class's name) and ee.ui.scroll_camera scrolls as the arrow keys do. A native module does the same through the
// editor's own functions (EEUIFScenarioEditor::AddBandRow, AddModControl, AddBeside, AddTriggerEvent, AddModHotKey),
// from its handlers of the made events alone (an example: ee/EEModEvents.h, the scenario editor's events). The map
// sizes of the map tab's list are the game's and the mods' (ee/EEModMapSizes.h).
//
// A handler is the interface's, never the simulation's: it runs on the interface's thread (a form's "command" ones too:
// EEModUIRunCommandHandlers), on this machine alone, and changes nothing of the game (EEModIsOutsideSimulation). What
// it may change is what is on the screen (the functions below), and they are taken from such a handler alone: from the
// simulation's handlers the screens are another thread's.
#ifndef EE_EEMODUI_H
#define EE_EEMODUI_H

#include <string>
#include <vector>

class UIManager;

// The Mods page's controls take their ids from here (Mods/EEModSettingsPage.cpp): a mod's new control the next id below
const long kModUIModsPageControlIDs = 0x7e00;

// The first event id the mods' events take (one for each trigger the mods' handlers are on); the game's own ids end far
// below (dbuicontrolevents' and dbuiformevents' highest is 255)
const long kModUIEventFirst = 0x10000000;

// A handler of ee.ui.on: whose it is, and what it is on
struct EEModUIHandler {
    std::string mModID;                     // the mod that asked
    void* mState;                           // its script state (Mods/EEModScript.cpp)
    int mReference;                         // its function in that state's registry
    std::string mTarget;                    // the control's label, or the form's
    std::string mWhat;                      // the event's word: "click", "open", ...
    bool mIsForm;                           // on a form, not a control
    unsigned long mTrigger;                 // the control's trigger (UIControlTrigger) or the form's event type
};

// ---- while the scripts first run

// The event word inWhat -> whether it is a form's event (outIsForm; else a control's) and its event type or trigger
// (outTrigger); false with the words there are in outError
bool EEModUIFindTrigger(const std::string& inWhat, bool& outIsForm, unsigned long& outTrigger, std::string& outError);
// A handler kept -> its place among the handlers
unsigned long EEModUIAddHandler(const EEModUIHandler& inHandler);
// The lines of the HUD a mod's control goes on in
const long kModUIAlert = 0;       // the alerts above the mini map, right to left
const long kModUITopButton = 1;   // the top bar's buttons on its left, left to right
// The game's control a mod's in the line inLine is a copy of (the civilization builder's alert, or its top button: its
// size, its blinking, its sound)
const char* EEModUILineSource(long inLine);
// The control inName (made, and on the main game form) one of the line inLine's, of the mod inModID, after the ones
// made before
void EEModUIAddToLine(long inLine, const std::string& inName, const std::string& inModID);
// Every handler, line control and hidden item forgotten (the scripts' states close: EEModCloseScripts)
void EEModUIClearHandlers();
// The control inControl given its own id and the next free place on the form inForm ("": the form it is on) -> false
// with outError
bool EEModUIPlaceControl(const std::string& inControl, const std::string& inForm, std::string& outError);
// The form inForm, a copy of inSource's row, given its own id, and copies of inSource's backgrounds -> false with
// outError
bool EEModUIMakeForm(const std::string& inForm, const std::string& inSource, std::string& outError);
// The alerts placed in their line, and the events' rows written, each on the control or form its handlers' label names
// as the tables end: after every script has run, before the game reads the UI tables (EEModDatabase::RunScripts). A
// handler of a mod whose script failed, or whose label names nothing, is logged and left out
void EEModUIWriteEvents();

// ---- the game's side

// The mods' factories added to the game's (EEUIManager's constructor)
void EEModUIRegisterFactories(UIManager* inManager);
// The HUD's lists laid out again as the mods asked, after the game showed every piece of the HUD
// (EEUIFMainGame::ShowAllBackgrounds, as a cinematic ends)
void EEModUIApplyHUDLists();
// The "command" handlers of each open form run, each once a command of its mod has run since it last looked: on the
// interface's thread, each pass of it (EEUserInterface::RunPass)
void EEModUIRunCommandHandlers();
// A game begins (game_started, game_loaded: ee/EEModEvents.h): every alert lowered and every item of the HUD's lists
// shown, as the mods' handlers find them in a new game (its main game form's "open" sets them as the game has it)
void EEModUIGameBegins();

// ---- from a handler of ee.ui.on (each -> false with outError)

// The form inForm shown over the screens open now (as the game shows its diplomacy screen). inPause: a single-player
// game paused while it is open, as the civilization builder pauses it (EEWorld::PauseGame: nothing in a multiplayer
// game, or when the game is paused already); the game goes on once the form is no longer open, however it was closed
// (EEModUIRunCommandHandlers looks each pass)
bool EEModUIOpen(const std::string& inForm, bool inPause, std::string& outError);
// The form inForm closed, when it is the one in front (else false with no error)
bool EEModUIClose(const std::string& inForm, std::string& outError);
// The text of the string inKey (a key of the game's strings or a mod's new one) in the player's language, UTF-8, with
// {1}, {2} ... in it each the value of that place in inValues (UTF-8; a place with no value is left as it is, so that a
// translation's slip shows, never fails) -> false with outError when no string has the key
bool EEModUIFormat(const std::string& inKey, const std::vector<std::string>& inValues, std::string& outText,
                   std::string& outError);
// A control's text (a label's, a button's; inText UTF-8), shown or hidden, blinking or not (a blinking button). A
// control of a form not open has none to change: false with no error (its form's "open" handler sets it)
bool EEModUISetText(const std::string& inControl, const std::string& inText, std::string& outError);
bool EEModUIShow(const std::string& inControl, bool inShown, std::string& outError);
bool EEModUIBlink(const std::string& inControl, bool inBlinking, std::string& outError);
// A group of a form's controls (a control's group field) switched on or off: its controls are drawn and answer the
// pointer only while it is on. A form starts with group 0 on and the others off, as the game's pages and tabs are; the
// pointer finds a higher group's control first. The form keeps it as set, closed or open, game after game (its "open"
// handler sets what it needs)
bool EEModUIGroup(const std::string& inForm, long inGroup, bool inOn, std::string& outError);
// A mod's alert raised (shown, blinking) or not (hidden). It stays so while the game runs (a new game begins with it
// lowered): the main game form's controls, made anew each time it opens, are put so
bool EEModUIRaise(const std::string& inAlert, bool inRaised, std::string& outError);
// An item of a list of the HUD shown or hidden on this machine's screen; the rest close up toward the list's middle
// (the list "resources": food, wood, stone, gold, iron, population). It stays so while the game runs, its form closed
// or open; a new game begins with every item shown
bool EEModUIShowItem(const std::string& inList, const std::string& inItem, bool inShown, std::string& outError);
// An image control (control_type 0) shows the picture of the game's button inButton (a row of dbbuttons: what a
// unit's or a technology's mButton names), cut from its texture as the game cuts it for its own buttons
bool EEModUIPicture(const std::string& inControl, long inButton, std::string& outError);
// The number of the player this machine watches -> -1 when no game is in play
long EEModUIWatchingPlayer();
// A tick of the game has run (the simulation's thread, EEModAnnounceTickEnd): a form's "tick" handlers run on the
// interface's next pass
void EEModUITickEnded();

// ---- art: a control a mod draws from pieces of textures (ee.ui.control's art; EEModUIArt in Mods/EEModUI.cpp)
//
// A control made with art (its row's control_type kModUIArtControl) draws a list of layers, in order, each a rectangle
// of a texture put at a place of the control: the game's art cut and laid out as the mod's define says, with nothing of
// it baked. A layer is drawn at the size it is given (none: the rectangle's own), in pixels of its form's design (a
// screen's 1024 x 768), or with the control's pixels option in the screen's own (the art at its size, whatever the
// form's scale), so the mod scales it evenly or not at all. A rectangle whose left is beyond its right is drawn
// mirrored, and one whose top is below its bottom upside down.
//
// What is drawn is what of the layers falls inside the control: they are cut at its edges, so a control shows a part of
// a larger picture, which the mod moves by scrolling it (EEModUIScroll). A layer may be a text (drawn in the control's
// font, its row's font_table_index) or an area (nothing drawn: a place that answers the pointer, its tip shown under
// the pointer). A click on the control is its "click", given the area clicked (EEModUIEventValue). The control's wheel option names a slider the mouse wheel moves
// while the pointer is over the control, as if the slider were dragged (its "changed").

const unsigned long kModUIArtControl = 0x7e01;   // a row's control_type (not an id): the art control, above the game's
                                                 // own types

struct EEModUIArtLayer {
    std::string mName;                      // what ee.ui.fill names it by (may be empty)
    std::string mTexture;                   // a texture, as a row names one ("textures\x"), or empty with mButton
    long mButton = -1;                      // else the picture of a game's button (dbbuttons), its whole cell
    float mRect[4] = {0, 0, 0, 0};          // the texture's pixels: left, top, right, bottom (right and bottom past it)
    float mAt[2] = {0, 0};                  // its top left, from the control's
    float mSize[2] = {-1, -1};              // its width and height (-1: the rectangle's)
    float mColor[3] = {1, 1, 1};            // its colour multiplied (1, 1, 1: as it is)
    float mOpacity = 1;
    float mSaturation = 1;                  // 1 as it is, 0 grey
    float mFill = 1;                        // the part of its width drawn, from the left (the art's right end at its edge)
    bool mIsRound = false;                  // only the ellipse inside it drawn (a picture in a ring)
    std::string mPart;                      // the part of the art it is of: EEModUISetArt's inPart, as it was given
    std::string mText;                      // a text (UTF-8) drawn at mAt in mColor, in place of a texture
    std::string mArea;                      // an area of mAt and mSize, in place of a texture: what a click on it gives
    std::string mTip;                       // an area's tip (UTF-8), shown under the pointer
};

struct EEModUIArtOptions {
    bool mIsPixels = false;                 // its layers in the screen's pixels, not its form's design's
    std::string mWheel;                     // the slider the mouse wheel moves over it (empty: none)
};

// The art of the control inControl as made: kept by its id until the mods are loaded again
void EEModUISetArtDefine(const std::string& inControl, const EEModUIArtOptions& inOptions,
                         const std::vector<EEModUIArtLayer>& inLayers);
// The control's layers replaced (inPart not empty: only that part's, the new ones in their place), its layers of that
// name (in the part inPart, or empty: anywhere) filled to inFill (0 .. 1), or the whole control tinted (inColor multiplied, inSaturation: 1 as it is, 0 grey)
// over its layers' own. -> false with no error when its form is not open
bool EEModUISetArt(const std::string& inControl, const std::vector<EEModUIArtLayer>& inLayers,
                   const std::string& inPart, std::string& outError);
// The control's layers moved left and up by inX, inY (its units: the layers'); its width and height in those units
bool EEModUIScroll(const std::string& inControl, float inX, float inY, std::string& outError);
bool EEModUISize(const std::string& inControl, float& outWidth, float& outHeight, std::string& outError);
// A slider's range and value (inStep: what a page and a turn of the wheel move it), and its value
bool EEModUIRange(const std::string& inControl, long inMin, long inMax, long inValue, long inStep,
                  std::string& outError);
bool EEModUIValue(const std::string& inControl, long& outValue, std::string& outError);
bool EEModUIFill(const std::string& inControl, const std::string& inLayer, const std::string& inPart, float inFill,
                 std::string& outError);
bool EEModUITint(const std::string& inControl, const float inColor[3], float inSaturation, std::string& outError);
// The set of HUD art (1 .. 5: ingamebackground_01 .. _05) the watching player's age shows -> 0 when no game is in play
// or the HUD shows another
long EEModUIAge();
// The control the factory makes for a row of kModUIArtControl (EEUIManager::CreateUserDefinedControl)
class UIControl;
class UIControlsTable;
class UIForm;
class GERectangle;
UIControl* EEModUICreateArtControl(const UIControlsTable& inTable, const GERectangle& inRectangle, UIForm* inForm);

// What a control's event gives its handlers after its name and word: an art control's click, the area clicked (none
// for the control outside its areas); a slider's "changed", its value
struct EEModUIEventValue {
    enum { kNone, kText, kWhole } mKind = kNone;
    std::string mText;
    long mWhole = 0;
};
// The handler inHandler run (Mods/EEModScript.cpp): its mod's script state locked, outside the simulation
void EEModCallUIHandler(const EEModUIHandler& inHandler, const EEModUIEventValue& inValue = EEModUIEventValue());

// ---- the scenario editor (ee/EEUIFScenarioEditor.h; the editor events of ee/EEModEvents.h)
//
// The editor is built in code, not from the UI tables, so a script declares what it adds to it while it first runs
// (ee.ui.editor_row, editor_control, editor_key) and the editor makes it in the mod's turn of its made walk: rows and
// controls in the tab's made moment, keys and the handlers of ee.ui.on on editor controls in editor_made's; the editor
// deletes a script's controls in the tab's closed walk. Nothing of one editor is kept for the next: each opening makes
// them anew from the declarations, which stay until the scripts run again.
//
// The names: the editor's own controls by role ("map.seed", "units.unit_list", "editor.mini_map":
// EEUIFScenarioEditor::GetRoleControl); a mod's rows and controls by the name it gave, its own ("Search"), or a mod's
// loaded before it as "modid:Name" (a native module's too). ee.ui.show, text, value, open, close and ee.ui.on reach
// them by these names, from an editor event's handler or ee.ui.on's.
//
// A whole small mod (its script; the string keys are its own strings'):
//
//     -- a row above the unit tab's panel, with a search box and a check box in it
//     ee.ui.editor_row("Tools", { tab = "units" })
//     ee.ui.editor_control("Search", { kind = "edit_box", width = 120, row = "Tools" })
//     ee.ui.editor_control("OnlyMine", { kind = "check_box", text = "only_mine", width = 140, row = "Tools" })
//     -- a button beside the game's own unit list, on its free top side
//     ee.ui.editor_control("Refresh", { kind = "button", text = "refresh", width = 60, height = 18,
//                                     beside = "units.unit_list", side = "top" })
//     ee.ui.editor_key("ctrl+f9", "press", function(key, what) ee.ui.show("Search", true) end)
//
//     ee.ui.on("Search", "enter", function(name, what) ee.ui.refill("units.unit_list") end)
//     ee.ui.on("OnlyMine", "checked", function(name, what) ee.ui.refill("units.unit_list") end)
//     ee.ui.on("Refresh", "click", function(name, what) ee.ui.refill("units.unit_list") end)
//     ee.ui.on("map.random_map", "click", function(name, what) ee.ui.text("map.seed", "seed_default") end)
//     ee.on("editor_unit_listed", function(unit_class, palette, owner, listed)
//         return listed and (ee.ui.value("OnlyMine") ~= true or owner == 1)
//     end)
//     -- the map held back for a question of the mod's form, then let go
//     ee.on("editor_create_map", function(kind, size, create)
//         if size < 6 then return create end   -- the game's own sizes
//         ee.ui.open("WideMapAsk")
//         return false
//     end)
//     ee.ui.on("WideMapAskYes", "click", function(name, what) ee.ui.close("WideMapAsk") ee.ui.create_map() end)

class EEMod;
class EEUIFScenarioEditor;

struct EEModUIEditorRow {
    std::string mModID;
    std::string mName;
    long mTab = -1;                         // kEditorTab* (ee/EEScenarioEditorIDs.h): map .. units
    float mHeight = 0;                      // 0: the tab's font's height + 4
    float mGap = 4;
};

struct EEModUIEditorControl {
    std::string mModID;
    std::string mName;
    std::string mKind;                      // "button", "check_box", "edit_box", "label", "combo_box"
    std::string mText;                      // its text's string key (empty: none)
    std::vector<std::string> mItems;        // a combo box's lines' string keys
    std::string mRow;                       // the row it flows in ("Row", "modid:Row"), or
    std::string mBeside;                    // the control it is placed beside (a role name, "Name", "modid:Name")
    unsigned long mSide = 0;                // beside's side (kAnchorLeft, kAnchorRight, kAnchorTop, kAnchorBottom)
    long mTab = -1;                         // the row's or the reference's tab, or the one the script named
    float mWidth = 0;
    float mHeight = 0;                      // 0: the row's height, or the tab's font's height + 4 beside
    float mGap = -1;                        // -1: 4 in a row, 2 beside
    float mAlong = 0;
};

// A key of ee.ui.editor_key: its handler (mTarget the key's words, "ctrl+f9"; mWhat "press", "held" or "release")
struct EEModUIEditorKey {
    EEModUIHandler mHandler;
    unsigned long mKey = 0;                 // lle/ISKeyCode.h
    unsigned long mModifiers[3] = {0x7fff, 0x7fff, 0x7fff};   // kKeyNone for none
};

// Each declaration kept (while the scripts first run) -> false with outError: a name the mod declared already, a tab
// or a word that is none
bool EEModUIAddEditorRow(const EEModUIEditorRow& inRow, std::string& outError);
bool EEModUIAddEditorControl(const EEModUIEditorControl& inControl, std::string& outError);
bool EEModUIAddEditorKey(const EEModUIEditorKey& inKey, std::string& outError);
// The key words "ctrl+shift+f9" -> the key and its modifiers (kKeyNone for none); false with outError
bool EEModUIFindKey(const std::string& inWords, unsigned long& outKey, unsigned long outModifiers[3],
                    std::string& outError);
// A tab's word ("map", "elevation", "terrain", "units") -> its kEditorTab*, -1 for another
long EEModUIFindEditorTab(const std::string& inWord);
// A side's word ("left", "right", "top", "bottom") -> its anchor side (lle/UIAnchor.h); false for another
bool EEModUIFindSide(const std::string& inWord, unsigned long& outSide);
// Whether a script declared anything for the editor, or put a handler on one of its controls (the editor's made and
// closed moments are announced then, though no mod has a handler of the event)
bool EEModUIHasEditorDeclarations();
// The editor being made while in scope (its made walk: gUIManager has it only once its constructor returned)
struct EEModUIEditorWalk {
    explicit EEModUIEditorWalk(EEUIFScenarioEditor* inEditor);
    ~EEModUIEditorWalk();
    EEUIFScenarioEditor* mOuter;
};
// The walk's steps (Mods/EEModEvents.cpp): what inMod's scripts declared for the tab inTab made (rows and controls),
// and its keys and its handlers on editor controls put on the editor
void EEModUIMakeEditorTab(const EEMod& inMod, long inTab, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex);
void EEModUIMakeEditorKeys(const EEMod& inMod, EEUIFScenarioEditor* inEditor);
// From a handler: the list inList filled again ("units.unit_list": EESEUnit::RefillUnitList), the Create Map the
// running mod held back let go (EEModResumeEditorCreateMap) -> false, no error, when the editor is not open
bool EEModUIRefill(const std::string& inList, std::string& outError);
bool EEModUICreateMap(std::string& outError);
// What ee.ui.value gives for an editor control: a check box's state, an edit box's text, a list's or a combo box's
// selected line from 0 (nil for none), a slider's value; mKind kNotEditor for a name that is not the editor's
struct EEModUIEditorRead {
    enum { kNotEditor, kNil, kYesNo, kText, kWhole } mKind = kNotEditor;
    bool mYes = false;
    std::string mText;                      // UTF-8
    long mWhole = 0;
};
void EEModUIReadEditorControl(const std::string& inControl, EEModUIEditorRead& outRead);

// The editor's units, from a handler (ee.ui.editor_selection, editor_unit, editor_place: a formation a mod lays out on
// editor_right_drag). Each -> false when the editor does not edit its world (not open, or testing its scenario).
// A script's line formation, and the arrow keys' scroll held by a mod's key:
//
//     ee.on("editor_right_drag", function(x, y, facing)
//         local ids, places = ee.ui.editor_selection(), {}
//         for i, id in ipairs(ids or {}) do
//             local unit = ee.ui.editor_unit(id)
//             local along = (i - (#ids + 1) / 2) * unit.size * 2.5   -- a line through the press point
//             places[i] = { id = id, x = x - math.sin(facing) * along, y = y + math.cos(facing) * along,
//                           facing = facing }
//         end
//         ee.ui.editor_place(places)        -- one action: one editor_action of place_units_at
//     end)
//     ee.ui.editor_key("shift+up", "held", function(key, what) ee.ui.scroll_camera(0, 1) end)
//
// A native module's, the same with these functions (from its handler of editor_right_drag, registered with
// inHost->mOn in its EEModMain):
//
//     std::vector<unsigned long> theIDs;
//     std::vector<EEModUIUnitPlace> thePlaces;
//     EEModUIEditorUnit theUnit;
//     std::string theError;
//     if (EEModUIEditorSelection(theIDs)) {
//         for (size_t i = 0; i < theIDs.size(); i++) {
//             if (!EEModUIReadEditorUnit(theIDs[i], theUnit))
//                 continue;
//             EEModUIUnitPlace thePlace;
//             thePlace.mUnit = theIDs[i];
//             ...                          // thePlace.mX, mY, mFacing
//             thePlaces.push_back(thePlace);
//         }
//         EEModUIPlaceEditorUnits(thePlaces, theError);
//     }
//
// The ids of the selected units, in the editor's order
bool EEModUIEditorSelection(std::vector<unsigned long>& outUnits);
// A unit of the editor's world: where it stands, its facing (yaw), its class, its owner, and its class's inner
// collision sphere (what LayOutFormation spaces a group's units by) -> false too when there is no unit of the id, or
// it is none that stands on its own (EEUnit::mComplexUnit: the units the editor moves and turns)
struct EEModUIEditorUnit {
    float mX = 0;
    float mY = 0;
    float mFacing = 0;
    long mUnitClass = 0;
    long mPlayer = 0;
    float mSize = 0;
};
bool EEModUIReadEditorUnit(unsigned long inUnit, EEModUIEditorUnit& outUnit);
// The units that can turn put at their places on the ground, each facing its yaw, by one action the editor runs as its
// own (EESEAPlaceUnitsAt: editor_action's place_units_at; as the right drag's turn, a unit that cannot turn, such as a
// building, stays where it is, and a unit is not pitched to the slope nor the ground levelled) -> false with outError
// when an id is no unit's or a place is off the map (nothing is placed)
struct EEModUIUnitPlace {
    unsigned long mUnit = 0;
    float mX = 0;
    float mY = 0;
    float mFacing = 0;
};
bool EEModUIPlaceEditorUnits(const std::vector<EEModUIUnitPlace>& inPlaces, std::string& outError);

// The string of the number inID in the player's language, UTF-8 (a unit class's name_id) -> false when it has none
bool EEModUIString(long inID, std::string& outText);

// The camera scrolled as the arrow keys scroll it (EEScrollHeldKeys: the keyboard's step, the player's scroll speed,
// the zoom), the editor's and a game's alike: inX -1 left, 1 right; inY -1 down, 1 up; 0 none. Each direction asked
// counts as its key held, for as long as it is asked again in time (a key a handler holds: ee.ui.editor_key's "held").
// A native module's too (the request is the exe's: ee.ui.scroll_camera's)
void EEModScrollCamera(long inX, long inY);

#endif
